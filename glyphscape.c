#include "glyphscape.h"

#include <math.h>
#include <string.h>

static const double near_z = 0.1;

typedef struct { double x, y, inv_z; } ScreenVertex;

typedef struct { double cy, sy, cp, sp, distance; GlyphVertex target; } Camera;
typedef struct {
    GlyphLights lights;
    const GlyphSunPass *shadow;
    GlyphRGB *rgb;
    Camera camera;
    GlyphVertex normal;
} Shading;

static double dot(GlyphVertex a, GlyphVertex b) {
    return a.x*b.x + a.y*b.y + a.z*b.z;
}

static GlyphVertex sub(GlyphVertex a, GlyphVertex b) {
    return (GlyphVertex){a.x-b.x, a.y-b.y, a.z-b.z};
}

static GlyphVertex cross(GlyphVertex a, GlyphVertex b) {
    return (GlyphVertex){a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x};
}

static GlyphVertex unit(GlyphVertex v) {
    double length = sqrt(dot(v, v));
    return length ? (GlyphVertex){v.x/length, v.y/length, v.z/length} : v;
}

static ScreenVertex sun_project(const GlyphSunPass *s, GlyphVertex p) {
    double half = s->map.size * 0.5, scale = half / s->map.extent;
    return (ScreenVertex){half + dot(s->right,p)*scale,
                          half + dot(s->up,p)*scale, dot(s->sun,p)};
}

static int shadowed(const GlyphSunPass *s, GlyphVertex p, GlyphVertex n, double cosine) {
    ScreenVertex q = sun_project(s, p);
    int size = s->map.size;
    if (!(q.x >= 0 && q.x < size && q.y >= 0 && q.y < size)) return 0;
    int x = (int)q.x, y = (int)q.y;
    /* Evaluate receiver depth at the sampled texel center, not at p. */
    double step = 2 * s->map.extent / size;
    double dz = step * ((x + 0.5 - q.x)*dot(n,s->right) +
                        (y + 0.5 - q.y)*dot(n,s->up)) / cosine;
    return s->map.depth[(size_t)y * size + x] > q.inv_z - dz + 0.002;
}

static char shade(GlyphFrame f, const Shading *s, int x, int y, double depth, size_t i) {
    Camera c = s->camera;
    double scale = 2 / (f.height * depth);
    double vx = (x + 0.5 - f.width * 0.5) * f.cell_aspect * scale;
    double vy = (f.height * 0.5 - y - 0.5) * scale;
    double vz = 1 / depth - c.distance;
    double ry = c.cp*vy + c.sp*vz, rz = c.cp*vz - c.sp*vy;
    GlyphVertex p = {c.cy*vx - c.sy*rz + c.target.x, ry + c.target.y,
                     c.sy*vx + c.cy*rz + c.target.z};
    double cosine = dot(s->normal, s->lights.sun);
    double direct = fmax(0, cosine) * s->lights.direct;
    if (direct > 0 && s->shadow && shadowed(s->shadow, p, s->normal, cosine)) direct = 0;
    double lamp = 0;
    if (s->lights.lamp_power > 0) {
        GlyphVertex l = sub(s->lights.lamp, p);
        double d2 = dot(l,l);
        if (d2 > 0) lamp = s->lights.lamp_power * fmax(0, dot(s->normal,l)) /
                          (sqrt(d2) * (1 + d2));
    }
    double base = s->lights.ambient + direct;
    if (s->rgb) s->rgb[i] = (GlyphRGB){255*fmin(1, 0.25 + base + lamp),
                                      255*fmin(1, 0.30 + base + 0.6*lamp),
                                      255*fmin(1, 0.40 + base + 0.25*lamp)};
    if (s->lights.glyph_ramp)
        return s->lights.glyph_ramp[(int)(fmin(1, base + lamp) * 255 + 0.5)];
    const char ramp[] = ".:-=+*#%@";
    return ramp[(int)(fmin(1, base + lamp) * (sizeof ramp - 2) + 0.5)];
}

void glyph_clear(GlyphFrame frame) {
    size_t count = (size_t)frame.width * (size_t)frame.height;
    memset(frame.glyphs, ' ', count);
    for (size_t i = 0; i < count; ++i) frame.depth[i] = 0;
}

static int clip_near(const GlyphVertex tri[3], GlyphVertex out[4]) {
    int count = 0;
    for (int i = 0; i < 3; ++i) {
        GlyphVertex a = tri[i], b = tri[(i + 1) % 3];
        if (a.z >= near_z) out[count++] = a;
        if ((a.z < near_z && b.z > near_z) || (b.z < near_z && a.z > near_z)) {
            if (a.z > b.z) { GlyphVertex tmp = a; a = b; b = tmp; }
            double t = (near_z - a.z) / (b.z - a.z);
            out[count++] = (GlyphVertex){a.x + t * (b.x - a.x),
                                        a.y + t * (b.y - a.y), near_z};
        }
    }
    return count;
}

static ScreenVertex project(GlyphFrame f, GlyphVertex v) {
    double inv_z = 1 / v.z;
    double scale = f.height * 0.5 * inv_z;
    return (ScreenVertex){f.width * 0.5 + v.x * scale / f.cell_aspect,
                          f.height * 0.5 - v.y * scale, inv_z};
}

static double edge(ScreenVertex a, ScreenVertex b, double x, double y) {
    return (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x);
}

static int covers(double value, ScreenVertex a, ScreenVertex b) {
    return value > 0 || (value == 0 && (b.y < a.y || (b.y == a.y && b.x > a.x)));
}

static void raster(GlyphFrame f, ScreenVertex a, ScreenVertex b, ScreenVertex c,
                   char glyph, const Shading *shading, unsigned face) {
    double area = edge(a, b, c.x, c.y);
    if (area == 0 || !isfinite(area)) return;
    if (area < 0) { ScreenVertex tmp = b; b = c; c = tmp; area = -area; }
    int left = (int)fmax(0, fmin(f.width, floor(fmin(a.x, fmin(b.x, c.x)))));
    int top = (int)fmax(0, fmin(f.height, floor(fmin(a.y, fmin(b.y, c.y)))));
    int right = (int)fmax(0, fmin(f.width, ceil(fmax(a.x, fmax(b.x, c.x)))));
    int bottom = (int)fmax(0, fmin(f.height, ceil(fmax(a.y, fmax(b.y, c.y)))));
    double inv_area = 1 / area;
    for (int y = top; y < bottom; ++y) {
        for (int x = left; x < right; ++x) {
            double u = edge(b, c, x + 0.5, y + 0.5);
            double v = edge(c, a, x + 0.5, y + 0.5);
            double w = edge(a, b, x + 0.5, y + 0.5);
            if (!covers(u, b, c) || !covers(v, c, a) || !covers(w, a, b)) continue;
            double depth = (u * a.inv_z + v * b.inv_z + w * c.inv_z) * inv_area;
            size_t i = (size_t)y * (size_t)f.width + (size_t)x;
            if (depth > f.depth[i]) {
                f.depth[i] = depth;
                if (f.faces) f.faces[i] = face;
                if (f.glyphs) f.glyphs[i] = shading ? shade(f, shading, x, y, depth, i) : glyph;
            }
        }
    }
}

static void draw(GlyphFrame frame, GlyphMesh mesh, Camera camera, Shading *shading) {
    double cy = camera.cy, sy = camera.sy, cp = camera.cp, sp = camera.sp;
    GlyphVertex t0 = camera.target;
    double z0 = cy*t0.z - sy*t0.x;
    double tx = -(cy*t0.x + sy*t0.z), ty = -(cp*t0.y - sp*z0);
    double tz = camera.distance - (sp*t0.y + cp*z0);
    GlyphVertex eye = {t0.x + sy*cp*camera.distance, t0.y - sp*camera.distance,
                       t0.z - cy*cp*camera.distance};
    for (size_t i = 0; i < mesh.count; ++i) {
        GlyphTriangle t = mesh.triangles[i];
        GlyphVertex tri[3] = {mesh.vertices[t.a], mesh.vertices[t.b], mesh.vertices[t.c]};
        if (shading) {
            GlyphVertex n = unit(cross(sub(tri[1], tri[0]), sub(tri[2], tri[0])));
            if (dot(n, sub(eye, tri[0])) < 0) n = (GlyphVertex){-n.x,-n.y,-n.z};
            shading->normal = n;
        }
        for (int j = 0; j < 3; ++j) {
            GlyphVertex v = tri[j];
            double z = cy * v.z - sy * v.x;
            tri[j] = (GlyphVertex){cy * v.x + sy * v.z + tx, cp * v.y - sp * z + ty,
                                   sp * v.y + cp * z + tz};
        }
        GlyphVertex clipped[4];
        int n = clip_near(tri, clipped);
        if (n < 3) continue;
        ScreenVertex a = project(frame, clipped[0]);
        ScreenVertex b = project(frame, clipped[1]);
        for (int j = 2; j < n; ++j) {
            ScreenVertex c = project(frame, clipped[j]);
            raster(frame, a, b, c, t.glyph, shading, (unsigned)i);
            b = c;
        }
    }
}

static Camera camera_for(GlyphView view) {
    return (Camera){cos(view.yaw), sin(view.yaw), cos(view.pitch), sin(view.pitch),
                    view.distance, view.target};
}

void glyph_draw(GlyphFrame frame, GlyphMesh mesh, GlyphView view) {
    draw(frame, mesh, camera_for(view), NULL);
}

GlyphSunPass glyph_shadow(GlyphMesh mesh, GlyphVertex sun, GlyphShadow map) {
    GlyphSunPass s = {.map = map, .sun = unit(sun)};
    GlyphVertex axis = fabs(s.sun.y) < 0.9 ? (GlyphVertex){0,1,0} : (GlyphVertex){1,0,0};
    s.right = unit(cross(axis, s.sun));
    s.up = cross(s.sun, s.right);
    GlyphFrame f = {.width = map.size, .height = map.size, .depth = map.depth};
    for (size_t i = 0; i < (size_t)map.size * map.size; ++i) map.depth[i] = -INFINITY;
    for (size_t i = 0; i < mesh.count; ++i) {
        GlyphTriangle t = mesh.triangles[i];
        raster(f, sun_project(&s, mesh.vertices[t.a]), sun_project(&s, mesh.vertices[t.b]),
               sun_project(&s, mesh.vertices[t.c]), 0, NULL, 0);
    }
    return s;
}

void glyph_light(GlyphFrame frame, GlyphMesh mesh, GlyphView view,
                 GlyphLights lights, const GlyphSunPass *shadow, GlyphRGB *rgb) {
    lights.sun = shadow ? shadow->sun : unit(lights.sun);
    Shading s = {.camera = camera_for(view), .lights = lights, .shadow = shadow, .rgb = rgb};
    draw(frame, mesh, s.camera, &s);
}
