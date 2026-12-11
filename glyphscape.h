#ifndef GLYPHSCAPE_H
#define GLYPHSCAPE_H

#include <stddef.h>

typedef struct { double x, y, z; } GlyphVertex;
typedef struct { unsigned a, b, c; char glyph; } GlyphTriangle;
typedef struct {
    const GlyphVertex *vertices;
    const GlyphTriangle *triangles;
    size_t count;
} GlyphMesh;
typedef struct {
    int width, height;
    double cell_aspect; /* Cell width / height. */
    char *glyphs;
    double *depth;
    unsigned *faces; /* Optional triangle indices; read only where depth is nonzero. */
} GlyphFrame;
typedef struct {
    double yaw, pitch, distance;
    GlyphVertex target; /* distance == 0 makes target the eye position. */
} GlyphView;

/* Buffers hold width * height cells. Dimensions and aspect are positive. */
void glyph_clear(GlyphFrame frame);
/* Input positions are finite; mesh indices refer to valid vertices. */
void glyph_draw(GlyphFrame frame, GlyphMesh mesh, GlyphView view);

typedef struct { unsigned char r, g, b; } GlyphRGB;
typedef struct {
    GlyphVertex sun, lamp; /* Direction toward sun; position of lamp. */
    double ambient, direct, lamp_power; /* Nonnegative. */
    const char *glyph_ramp; /* Optional 256-entry brightness lookup. */
} GlyphLights;
typedef struct {
    double *depth; /* Caller-owned size * size cells. */
    int size;
    double extent; /* Half-width of the light view centered at world origin. */
} GlyphShadow;
typedef struct {
    GlyphShadow map;
    GlyphVertex right, up, sun;
} GlyphSunPass;

/* Nonzero sun direction and positive shadow size and extent. */
GlyphSunPass glyph_shadow(GlyphMesh mesh, GlyphVertex sun, GlyphShadow map);
/* Shadow pass and width * height RGB buffer are independently optional.
   RGB is written only for occupied cells. */
void glyph_light(GlyphFrame frame, GlyphMesh mesh, GlyphView view,
                 GlyphLights lights, const GlyphSunPass *shadow, GlyphRGB *rgb);

#endif
