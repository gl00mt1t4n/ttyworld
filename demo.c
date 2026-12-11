#include "glyphscape.h"
#include "mesh.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const GlyphVertex cube_vertices[] = {
    {-1,-1,-1}, {1,-1,-1}, {1,1,-1}, {-1,1,-1},
    {-1,-1, 1}, {1,-1, 1}, {1,1, 1}, {-1,1, 1},
};
static const GlyphTriangle cube_faces[] = {
    {0,1,2,'#'}, {0,2,3,'#'}, {4,5,6,'#'}, {4,6,7,'#'},
    {0,4,7,'+'}, {0,7,3,'+'}, {1,5,6,'+'}, {1,6,2,'+'},
    {0,1,5,'='}, {0,5,4,'='}, {3,2,6,'='}, {3,6,7,'='},
};
static const GlyphVertex wedge_vertices[] = {
    {-1,-1,-1}, {1,-1,-1}, {1,1,-1}, {-1,-1,1}, {1,-1,1}, {1,1,1},
};
static const GlyphTriangle wedge_faces[] = {
    {0,1,2,'#'}, {3,4,5,'#'}, {0,1,4,'='}, {0,4,3,'='},
    {1,2,5,'+'}, {1,5,4,'+'}, {0,2,5,'='}, {0,5,3,'='},
};

void benchmark(GlyphMesh mesh, int clear_only, const GlyphLights *lights);

static ObjMesh *load_obj(const char *path) {
    FILE *file = fopen(path, "rb");
    if (!file) { perror(path); return NULL; }
    char *text = malloc(OBJ_BYTES + 1);
    ObjMesh *mesh = malloc(sizeof *mesh);
    if (!text || !mesh) {
        fprintf(stderr, "%s: out of memory\n", path);
        fclose(file);
        free(text);
        free(mesh);
        return NULL;
    }
    size_t size = fread(text, 1, OBJ_BYTES + 1, file);
    size_t line = 0;
    if (ferror(file)) fprintf(stderr, "%s: read failed\n", path);
    else if (size > OBJ_BYTES) fprintf(stderr, "%s: exceeds 1 MiB OBJ limit\n", path);
    else if ((line = obj_parse(mesh, text, size)) != 0)
        fprintf(stderr, "%s:%zu: invalid or unsupported OBJ\n", path, line);
    else {
        fclose(file);
        free(text);
        obj_center(mesh);
        return mesh;
    }
    fclose(file);
    free(text);
    free(mesh);
    return NULL;
}

int main(int argc, char **argv) {
    GlyphMesh mesh = {cube_vertices, cube_faces, sizeof cube_faces / sizeof *cube_faces};
    int bench = 0;
    int color = 0, lit = 0;
    const char *path = NULL;
    GlyphLights lights = {.ambient = 0.08, .direct = 0.9, .sun = {-2,4,1}};
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--scene") && i + 1 < argc) {
            ++i;
            if (!strcmp(argv[i], "cube"))
                mesh = (GlyphMesh){cube_vertices, cube_faces, sizeof cube_faces / sizeof *cube_faces};
            else if (!strcmp(argv[i], "wedge"))
                mesh = (GlyphMesh){wedge_vertices, wedge_faces, sizeof wedge_faces / sizeof *wedge_faces};
            else goto usage;
        } else if (!strcmp(argv[i], "--bench")) bench = 1;
        else if (!strcmp(argv[i], "--bench-clear")) bench = 2;
        else if (!strcmp(argv[i], "--obj") && i + 1 < argc) path = argv[++i];
        else if (!strcmp(argv[i], "--color")) color = 1;
        else if (!strcmp(argv[i], "--sun") && i + 1 < argc) {
            const char *mode = argv[++i];
            lit = 1;
            if (!strcmp(mode, "low")) lights.sun.y = 1;
            else if (!strcmp(mode, "night"))
                lights = (GlyphLights){.ambient = 0.06, .lamp = {-2,2,-2}, .lamp_power = 6};
            else if (strcmp(mode, "high")) goto usage;
        } else goto usage;
    }
    lit |= color;
    ObjMesh *loaded = path ? load_obj(path) : NULL;
    if (path && !loaded) return 1;
    if (loaded) mesh = (GlyphMesh){loaded->vertices, loaded->triangles, loaded->triangles_used};
    GlyphVertex vertices[12];
    GlyphTriangle faces[14];
    if (lit && !loaded) {
        unsigned n = mesh.vertices == cube_vertices ? 8 : 6;
        memcpy(vertices, mesh.vertices, n * sizeof *vertices);
        memcpy(faces, mesh.triangles, mesh.count * sizeof *faces);
        vertices[n] = (GlyphVertex){-5,-1,-4};
        vertices[n+1] = (GlyphVertex){5,-1,-4};
        vertices[n+2] = (GlyphVertex){5,-1,4};
        vertices[n+3] = (GlyphVertex){-5,-1,4};
        faces[mesh.count] = (GlyphTriangle){n,n+1,n+2,'.'};
        faces[mesh.count+1] = (GlyphTriangle){n,n+2,n+3,'.'};
        mesh = (GlyphMesh){vertices, faces, mesh.count + 2};
    }
    if (bench) {
        benchmark(mesh, bench == 2, lit ? &lights : NULL);
        free(loaded);
        return 0;
    }
    enum { width = 48, height = 20 };
    char glyphs[width * height];
    double depth[width * height];
    GlyphFrame frame = {width, height, 0.5, glyphs, depth, NULL};
    glyph_clear(frame);
    GlyphRGB rgb[width * height];
    GlyphView view = {.yaw = -0.48, .pitch = -0.6, .distance = lit && !loaded ? 7 : 3.6};
    if (lit) {
        double depth_map[128 * 128];
        GlyphSunPass sun;
        if (lights.direct > 0)
            sun = glyph_shadow(mesh, lights.sun, (GlyphShadow){depth_map,128,7});
        glyph_light(frame, mesh, view, lights, lights.direct > 0 ? &sun : NULL,
                    color ? rgb : NULL);
    } else glyph_draw(frame, mesh, view);
    free(loaded);
    for (int y = 0; y < height; ++y) {
        if (!color) fwrite(glyphs + y * width, 1, width, stdout);
        else {
            for (int x = 0; x < width; ++x) {
                int i = y * width + x;
                if (glyphs[i] != ' ')
                    printf("\033[38;2;%u;%u;%um", (unsigned)rgb[i].r,
                           (unsigned)rgb[i].g, (unsigned)rgb[i].b);
                putchar(glyphs[i]);
            }
            fputs("\033[0m", stdout);
        }
        putchar('\n');
    }
    return fflush(stdout) == EOF;
usage:
    fputs("usage: glyphscape [--scene cube|wedge | --obj PATH] [--sun high|low|night] [--color] [--bench|--bench-clear]\n", stderr);
    return 2;
}
