#ifndef GLYPH_MESH_H
#define GLYPH_MESH_H

#include "glyphscape.h"

#define OBJ_BYTES (1024u * 1024u)
#define OBJ_ITEMS 20000u

typedef struct {
    GlyphVertex vertices[OBJ_ITEMS];
    GlyphTriangle triangles[OBJ_ITEMS];
    size_t vertices_used, triangles_used;
} ObjMesh;

/* Returns zero on success, or the offending line (one-based). */
size_t obj_parse(ObjMesh *mesh, const char *text, size_t size);
void obj_center(ObjMesh *mesh);

#endif
