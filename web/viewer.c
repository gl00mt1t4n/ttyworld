#include "../mesh.h"

#include <math.h>
#include <string.h>

#ifdef __wasm__
#define EXPORT(name) __attribute__((export_name(#name)))
#else
#define EXPORT(name)
#endif
enum { cells = 196608, out_cells = 24576 };
static char input[OBJ_BYTES];
static double depth[cells];
static unsigned faces[cells];
static TtyRGB sub_rgb[cells];
static char out_glyphs[out_cells];
static double out_depth[out_cells];
static TtyRGB out_fg[out_cells];
static TtyRGB out_bg[out_cells];
static double shadow_depth[128 * 128];
static ObjMesh models[2];
static double model_extent[2] = {7.0, 7.0};
static unsigned active;
static unsigned mesh_version;
static unsigned shadow_version;
static double shadow_sun_x, shadow_sun_y, shadow_sun_z;
static TtySunPass cached_sun;


void *memset(void *dst, int value, size_t n) {
    unsigned char *p = dst;
    for (size_t i = 0; i < n; ++i) p[i] = (unsigned char)value;
    return dst;
}

EXPORT(input_ptr) char *input_ptr(void) { return input; }
EXPORT(input_limit) size_t input_limit(void) { return sizeof input; }
EXPORT(cell_limit) int cell_limit(void) { return cells; }
EXPORT(out_cell_limit) int out_cell_limit(void) { return out_cells; }
EXPORT(depth_ptr) double *depth_ptr(void) { return depth; }
EXPORT(face_ptr) unsigned *face_ptr(void) { return faces; }
EXPORT(glyphs_ptr) char *glyphs_ptr(void) { return out_glyphs; }
EXPORT(fg_ptr) TtyRGB *fg_ptr(void) { return out_fg; }
EXPORT(bg_ptr) TtyRGB *bg_ptr(void) { return out_bg; }
EXPORT(triangles_ptr) const TtyTriangle *triangles_ptr(void) { return models[active].triangles; }
EXPORT(triangle_count) size_t triangle_count(void) { return models[active].triangles_used; }
EXPORT(live_bytes) size_t live_bytes(void) {
    const ObjMesh *m = &models[active];
    return m->vertices_used * sizeof *m->vertices + m->triangles_used * sizeof *m->triangles;
}
_Static_assert(sizeof(TtyTriangle) == 16, "Wasm triangle layout");
_Static_assert(sizeof(TtyRGB) == 3, "Wasm RGB layout");

static TtyMesh current(void) {
    ObjMesh *m = &models[active];
    return (TtyMesh){m->vertices, m->triangles, m->triangles_used};
}

EXPORT(load) size_t load(size_t bytes, int built_in) {
    ObjMesh *next = &models[active ^ 1];
    size_t line = obj_parse(next, input, bytes);
    if (line) return line;
    if (!built_in) obj_center(next);
    double ext = 1.5;
    for (size_t i = 0; i < next->vertices_used; ++i) {
        TtyVertex v = next->vertices[i];
        double r = fmax(fabs(v.x), fmax(fabs(v.y), fabs(v.z)));
        if (r > ext) ext = r;
    }
    model_extent[active ^ 1] = fmin(200.0, ext * 1.25);
    active ^= 1;
    ++mesh_version;
    return 0;
}

EXPORT(render) void render(int width, int height, double aspect, double yaw, double pitch,
                            double distance, double x, double y, double z) {
    if (width <= 0 || height <= 0 || width > cells / height || !(aspect > 0)) return;
    TtyFrame frame = {.width = width, .height = height, .cell_aspect = aspect,
                        .depth = depth, .faces = faces};
    TtyView view = {yaw, pitch, distance, {x,y,z}};
    memset(depth, 0, (size_t)width * height * sizeof *depth);
    tty_draw(frame, current(), view);
}

EXPORT(render_shaped) void render_shaped(int cols, int rows, double aspect,
                                         double yaw, double pitch, double distance,
                                         double x, double y, double z,
                                         double sun_x, double sun_y, double sun_z,
                                         int dual_color, int crease_boost) {
    if (cols <= 0 || rows <= 0 || cols > out_cells / rows || !(aspect > 0)) return;
    if (cols * TTY_SUB_X > cells / (rows * TTY_SUB_Y)) return;
    TtyMesh mesh = current();
    TtyFrame frame = {.width = cols, .height = rows, .cell_aspect = aspect,
                      .glyphs = out_glyphs, .depth = out_depth, .faces = NULL};
    TtyView view = {yaw, pitch, distance, {x, y, z}};
    TtyLights lights = {.sun = {sun_x, sun_y, sun_z}, .ambient = 0.06, .direct = 0.60};
    if (shadow_version != mesh_version ||
        shadow_sun_x != sun_x || shadow_sun_y != sun_y || shadow_sun_z != sun_z) {
        cached_sun = tty_shadow(mesh, lights.sun,
                                (TtyShadow){shadow_depth, 128, model_extent[active]});
        shadow_version = mesh_version;
        shadow_sun_x = sun_x;
        shadow_sun_y = sun_y;
        shadow_sun_z = sun_z;
    }
    TtySubBuffer sub = {depth, faces, sub_rgb};
    TtyShapeOptions opts = {
        .dual_color = dual_color,
        .crease_boost = crease_boost,
        .bg_color = {0, 0, 0},
    };
    tty_render_shaped(frame, mesh, view, lights, &cached_sun, sub, out_fg,
                      dual_color ? out_bg : NULL, &opts);
}
