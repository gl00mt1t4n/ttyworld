#include "../mesh.h"

#include <math.h>
#include <string.h>

#ifdef __wasm__
#define EXPORT(name) __attribute__((export_name(#name)))
#else
#define EXPORT(name)
#endif
enum { cells = 131072 };
static char input[OBJ_BYTES];
static double depth[cells];
static unsigned faces[cells];
static ObjMesh models[2];
static unsigned active;


void *memset(void *dst, int value, size_t n) {
    unsigned char *p = dst;
    for (size_t i = 0; i < n; ++i) p[i] = (unsigned char)value;
    return dst;
}

EXPORT(input_ptr) char *input_ptr(void) { return input; }
EXPORT(input_limit) size_t input_limit(void) { return sizeof input; }
EXPORT(cell_limit) int cell_limit(void) { return cells; }
EXPORT(depth_ptr) double *depth_ptr(void) { return depth; }
EXPORT(face_ptr) unsigned *face_ptr(void) { return faces; }
EXPORT(triangles_ptr) const GlyphTriangle *triangles_ptr(void) { return models[active].triangles; }
EXPORT(triangle_count) size_t triangle_count(void) { return models[active].triangles_used; }
EXPORT(live_bytes) size_t live_bytes(void) {
    const ObjMesh *m = &models[active];
    return m->vertices_used * sizeof *m->vertices + m->triangles_used * sizeof *m->triangles;
}
_Static_assert(sizeof(GlyphTriangle) == 16, "Wasm triangle layout");

static GlyphMesh current(void) {
    ObjMesh *m = &models[active];
    return (GlyphMesh){m->vertices, m->triangles, m->triangles_used};
}

EXPORT(load) size_t load(size_t bytes, int built_in) {
    ObjMesh *next = &models[active ^ 1];
    size_t line = obj_parse(next, input, bytes);
    if (line) return line;
    if (!built_in) obj_center(next);
    active ^= 1;
    return 0;
}

EXPORT(render) void render(int width, int height, double aspect, double yaw, double pitch,
                            double distance, double x, double y, double z) {
    if (width <= 0 || height <= 0 || width > cells / height || !(aspect > 0)) return;
    GlyphFrame frame = {.width = width, .height = height, .cell_aspect = aspect,
                        .depth = depth, .faces = faces};
    GlyphView view = {yaw, pitch, distance, {x,y,z}};
    memset(depth, 0, (size_t)width * height * sizeof *depth);
    glyph_draw(frame, current(), view);
}
