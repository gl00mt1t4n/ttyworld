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

#endif
