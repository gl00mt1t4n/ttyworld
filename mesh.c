#include "mesh.h"

#include <math.h>

typedef struct { const char *p, *end; } Span;

static int digit(char c) { return c >= '0' && c <= '9'; }
static int space(char c) { return c == ' ' || c == '\t' || c == '\r'; }

static Span word(Span *line) {
    while (line->p < line->end && space(*line->p)) ++line->p;
    const char *start = line->p;
    while (line->p < line->end && !space(*line->p) && *line->p != '#') ++line->p;
    return (Span){start, line->p};
}

static int equals(Span s, const char *text) {
    while (s.p < s.end && *text && *s.p == *text) { ++s.p; ++text; }
    return s.p == s.end && !*text;
}

static int sign(Span *s) {
    if (s->p < s->end && (*s->p == '-' || *s->p == '+')) return *s->p++ == '-' ? -1 : 1;
    return 1;
}

static int number(Span s, double *out) {
    if (s.end - s.p > 64) return 0;
    int negative = sign(&s), count = 0, exponent = 0;
    double value = 0, place = 1;
    while (s.p < s.end && digit(*s.p)) { value = 10*value + (*s.p++-'0'); ++count; }
    if (s.p < s.end && *s.p == '.') {
        ++s.p;
        while (s.p < s.end && digit(*s.p)) { place *= .1; value += place*(*s.p++-'0'); ++count; }
    }
    if (s.p < s.end && (*s.p == 'e' || *s.p == 'E')) {
        ++s.p;
        int direction = sign(&s);
        if (s.p == s.end || !digit(*s.p)) return 0;
        while (s.p < s.end && digit(*s.p)) {
            exponent = 10*exponent + (*s.p++-'0');
            if (exponent > 300) return 0;
        }
        exponent *= direction;
    }
    if (!count || s.p != s.end) return 0;
    if (exponent) value *= pow(10, exponent);
    if (!(value <= 1e9)) return 0;
    *out = negative*value;
    return 1;
}

static int index_for(Span s, size_t count, unsigned *out) {
    unsigned i = 0;
    while (s.p < s.end && digit(*s.p)) {
        i = 10*i + (unsigned)(*s.p++-'0');
        if (i > OBJ_ITEMS) return 0;
    }
    if (!i || i > count || s.p != s.end) return 0;
    *out = i - 1;
    return 1;
}

size_t obj_parse(ObjMesh *mesh, const char *text, size_t size) {
    mesh->vertices_used = mesh->triangles_used = 0;
    if (size > OBJ_BYTES) return 1;
    size_t line_no = 1, nv = 0, nt = 0;
    Span input = {text, text + size};
    while (input.p < input.end) {
        const char *start = input.p;
        while (input.p < input.end && *input.p != '\n') ++input.p;
        Span line = {start, input.p};
        if (input.p < input.end) ++input.p;
        Span kind = word(&line);
        if (equals(kind, "v")) {
            if (nv == OBJ_ITEMS) return line_no;
            GlyphVertex *v = &mesh->vertices[nv++];
            if (!number(word(&line), &v->x) || !number(word(&line), &v->y) ||
                !number(word(&line), &v->z) || !equals(word(&line), "")) return line_no;
        } else if (equals(kind, "f")) {
            if (nt == OBJ_ITEMS) return line_no;
            GlyphTriangle *t = &mesh->triangles[nt++];
            if (!index_for(word(&line), nv, &t->a) || !index_for(word(&line), nv, &t->b) ||
                !index_for(word(&line), nv, &t->c) || !equals(word(&line), "")) return line_no;
            t->glyph = '#';
        } else if (!equals(kind, "") && !equals(kind, "o") && !equals(kind, "g") &&
                   !equals(kind, "s") && !equals(kind, "mtllib") && !equals(kind, "usemtl") &&
                   !equals(kind, "vt") && !equals(kind, "vn")) return line_no;
        ++line_no;
    }
    if (!nt) return line_no;
    mesh->vertices_used = nv;
    mesh->triangles_used = nt;
    return 0;
}

void obj_center(ObjMesh *mesh) {
    GlyphVertex lo = mesh->vertices[0], hi = lo;
    for (size_t i = 1; i < mesh->vertices_used; ++i) {
        GlyphVertex v = mesh->vertices[i];
        lo = (GlyphVertex){fmin(lo.x,v.x), fmin(lo.y,v.y), fmin(lo.z,v.z)};
        hi = (GlyphVertex){fmax(hi.x,v.x), fmax(hi.y,v.y), fmax(hi.z,v.z)};
    }
    double extent = fmax(hi.x-lo.x, fmax(hi.y-lo.y, hi.z-lo.z));
    if (extent == 0) return;
    for (size_t i = 0; i < mesh->vertices_used; ++i) {
        GlyphVertex v = mesh->vertices[i];
        mesh->vertices[i] = (GlyphVertex){2*(v.x-(hi.x+lo.x)*.5)/extent,
                                          2*(v.y-(hi.y+lo.y)*.5)/extent,
                                          2*(v.z-(hi.z+lo.z)*.5)/extent};
    }
}
