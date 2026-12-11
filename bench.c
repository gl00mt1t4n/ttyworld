#define _POSIX_C_SOURCE 200809L
#include "glyphscape.h"

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static double now_ms(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t) != 0) {
        perror("clock_gettime");
        exit(EXIT_FAILURE);
    }
    return 1000.0 * (double)t.tv_sec + 1e-6 * (double)t.tv_nsec;
}

static int compare(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

static void measure(GlyphMesh mesh, int clear_only, const GlyphLights *lights, int shadows) {
    enum { width = 160, height = 90, samples = 120, warmup = 20 };
    char glyphs[width * height];
    double depth[width * height], times[samples];
    double shadow_depth[128 * 128], shadow_times[samples];
    GlyphFrame frame = {width, height, 0.5, glyphs, depth, NULL};
    for (int i = -warmup; i < samples; ++i) {
        GlyphView view = {.yaw = 0.03 * i, .pitch = 0.32, .distance = 4.5};
        double start = now_ms();
        glyph_clear(frame);
        GlyphSunPass sun;
        double shadow_elapsed = 0;
        if (shadows) {
            double shadow_start = now_ms();
            sun = glyph_shadow(mesh, lights->sun, (GlyphShadow){shadow_depth,128,7});
            shadow_elapsed = now_ms() - shadow_start;
        }
        if (!clear_only) {
            if (lights) glyph_light(frame, mesh, view, *lights, shadows ? &sun : NULL, NULL);
            else glyph_draw(frame, mesh, view);
        }
        double elapsed = now_ms() - start;
        if (i >= 0) {
            times[i] = elapsed;
            shadow_times[i] = shadow_elapsed;
        }
    }
    qsort(times, samples, sizeof *times, compare);
    printf("%s %dx%d, %zu triangles: p95 %.3f ms (%d samples)\n",
           clear_only ? "clear only" : shadows ? "lit + shadows" : lights ? "lit" : "render",
           width, height,
           clear_only ? (size_t)0 : mesh.count, times[(samples * 95 + 99) / 100 - 1], samples);
    if (shadows) {
        qsort(shadow_times, samples, sizeof *shadow_times, compare);
        printf("128x128 shadow depth pass: p95 %.3f ms\n", shadow_times[(samples * 95 + 99) / 100 - 1]);
    }
}

void benchmark(GlyphMesh mesh, int clear_only, const GlyphLights *lights) {
    measure(mesh, clear_only, clear_only ? NULL : lights, 0);
    if (!clear_only && lights && lights->direct > 0) measure(mesh, 0, lights, 1);
}
