#ifndef TTYWORLD_H
#define TTYWORLD_H

#include <stddef.h>

typedef struct { double x, y, z; } TtyVertex;
typedef struct { unsigned a, b, c; char glyph; } TtyTriangle;
typedef struct {
    const TtyVertex *vertices;
    const TtyTriangle *triangles;
    size_t count;
} TtyMesh;
typedef struct {
    int width, height;
    double cell_aspect; /* Cell width / height. */
    char *glyphs;
    double *depth;
    unsigned *faces; /* Optional triangle indices; read only where depth is nonzero. */
} TtyFrame;
typedef struct {
    double yaw, pitch, distance;
    TtyVertex target; /* distance == 0 makes target the eye position. */
} TtyView;

/* Buffers hold width * height cells. Dimensions and aspect are positive. */
void tty_clear(TtyFrame frame);
/* Input positions are finite; mesh indices refer to valid vertices. */
void tty_draw(TtyFrame frame, TtyMesh mesh, TtyView view);

typedef struct { unsigned char r, g, b; } TtyRGB;
typedef struct {
    TtyVertex sun, lamp; /* Direction toward sun; position of lamp. */
    double ambient, direct, lamp_power; /* Nonnegative. */
    const char *glyph_ramp; /* Optional 256-entry brightness lookup. */
} TtyLights;
typedef struct {
    double *depth; /* Caller-owned size * size cells. */
    int size;
    double extent; /* Half-width of the light view centered at world origin. */
} TtyShadow;
typedef struct {
    TtyShadow map;
    TtyVertex right, up, sun;
} TtySunPass;

/* Nonzero sun direction and positive shadow size and extent. */
TtySunPass tty_shadow(TtyMesh mesh, TtyVertex sun, TtyShadow map);
/* Shadow pass and width * height RGB buffer are independently optional.
   RGB is written only for occupied cells. */
void tty_light(TtyFrame frame, TtyMesh mesh, TtyView view,
               TtyLights lights, const TtySunPass *shadow, TtyRGB *rgb);

/* Supersampled 2x4 sub-cell shape matching and joint FG/BG color (PR-7). */
#define TTY_SUB_X 2
#define TTY_SUB_Y 4

typedef struct {
    double *depth;   /* Caller-owned (width*2) * (height*4) cells. */
    unsigned *faces; /* Optional (width*2) * (height*4) triangle indices. */
    TtyRGB *rgb;     /* Caller-owned (width*2) * (height*4) sub-sample RGB. */
} TtySubBuffer;

typedef struct {
    int dual_color;   /* 1: solve joint (glyph, fg, bg); 0: fixed bg_color. */
    int crease_boost; /* 1: reinforce depth/face silhouettes with strokes. */
    TtyRGB bg_color;  /* Background / empty-cell color. */
} TtyShapeOptions;

/* Resolve caller-owned 2x4 sub-cell buffers into frame.glyphs, frame.depth,
   and optional width * height fg_rgb / bg_rgb buffers. Zero allocations. */
void tty_solve_shapes(TtyFrame frame, TtySubBuffer sub,
                      TtyRGB *fg_rgb, TtyRGB *bg_rgb,
                      const TtyShapeOptions *opts);

/* Rasterize at 2x4 sub-cell resolution with lighting/shadows and solve shapes. */
void tty_render_shaped(TtyFrame frame, TtyMesh mesh, TtyView view,
                       TtyLights lights, const TtySunPass *shadow,
                       TtySubBuffer sub, TtyRGB *fg_rgb, TtyRGB *bg_rgb,
                       const TtyShapeOptions *opts);

#endif
