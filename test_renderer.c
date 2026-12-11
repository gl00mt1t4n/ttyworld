#include "ttyworld.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static int rendering;
void *__real_malloc(size_t size);
void *__real_calloc(size_t count, size_t size);
void *__real_realloc(void *ptr, size_t size);
void *__wrap_malloc(size_t size) { assert(!rendering); return __real_malloc(size); }
void *__wrap_calloc(size_t count, size_t size) { assert(!rendering); return __real_calloc(count, size); }
void *__wrap_realloc(void *ptr, size_t size) { assert(!rendering); return __real_realloc(ptr, size); }

static void draw(TtyFrame f, const TtyVertex *v, const TtyTriangle *t, size_t count) {
    rendering = 1;
    tty_clear(f);
    tty_draw(f, (TtyMesh){v, t, count}, (TtyView){0});
    rendering = 0;
}

int main(void) {
    char cells[66], forward[64];
    double depths[66];
    TtyFrame f = {8, 8, 1, cells + 1, depths + 1, NULL};
    cells[0] = cells[65] = '!';
    depths[0] = depths[65] = -1;
    const TtyVertex crossing[] = {
        {-0.75,-0.5,1}, {3,-2,4}, {-0.75,0.75,1},
        {-3,-2,4}, {0.75,-0.5,1}, {-3,3,4},
    };
    TtyTriangle order[] = {{0,1,2,'A'}, {3,4,5,'B'}};
    draw(f, crossing, order, 2);
    assert(f.glyphs[5 * 8 + 2] == 'A' && f.glyphs[5 * 8 + 5] == 'B');
    memcpy(forward, f.glyphs, sizeof forward);
    TtyTriangle tmp = order[0]; order[0] = order[1]; order[1] = tmp;
    draw(f, crossing, order, 2);
    assert(memcmp(forward, f.glyphs, sizeof forward) == 0);

    const TtyVertex square[] = {{-1,-1,2}, {1,-1,2}, {1,1,2}, {-1,1,2}};
    TtyTriangle halves[] = {{0,1,2,'L'}, {0,2,3,'R'}};
    draw(f, square, halves, 2);
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x)
            assert((f.glyphs[y * 8 + x] != ' ') == (x >= 2 && x < 6 && y >= 2 && y < 6));
    memcpy(forward, f.glyphs, sizeof forward);
    tmp = halves[0]; halves[0] = halves[1]; halves[1] = tmp;
    draw(f, square, halves, 2);
    assert(memcmp(forward, f.glyphs, sizeof forward) == 0);

    const TtyTriangle one[] = {{0,1,2,'#'}};
    const TtyVertex clipped[] = {{-0.5,-0.5,1}, {0.5,-0.5,1}, {0,0.7,-1}};
    draw(f, clipped, one, 1);
    assert(f.glyphs[4 * 8 + 4] == '#' && f.glyphs[7 * 8 + 4] == ' ');
    const TtyVertex hidden[] = {{-1,-1,-1}, {1,-1,-1}, {0,1,-1}};
    draw(f, hidden, one, 1);
    assert(memchr(f.glyphs, '#', 64) == NULL);
    const TtyVertex outside[] = {{-100,-100,1}, {-10,-10,1}, {-10,100,1}};
    draw(f, outside, one, 1);
    assert(memchr(f.glyphs, '#', 64) == NULL);
    const TtyVertex partial[] = {{-100,-100,1}, {0,-10,1}, {0,100,1}};
    draw(f, partial, one, 1);
    for (int y = 0; y < 8; ++y) {
        assert(f.glyphs[y * 8] == '#');
        assert(f.glyphs[y * 8 + 4] == ' ');
    }
    const TtyVertex ground[] = {{-2,0,-2}, {2,0,-2}, {2,0,2}, {-2,0,2},
                                   {-.75,1,-.75}, {.75,1,-.75}, {.75,1,.75}, {-.75,1,.75}};
    const TtyTriangle scene[] = {{0,1,2,'.'}, {0,2,3,'.'}, {4,5,6,'#'}, {4,6,7,'#'}};
    TtyMesh mesh = {ground, scene, 4};
    TtyView overhead = {.pitch = -1.5707963267948966, .distance = 4};
    double shadow_depth[128 * 128];
    TtyShadow map = {shadow_depth, 128, 4};
    TtyRGB rgb[64];
    TtyLights light = {.sun = {-1.5,4,0}, .ambient = 0.05, .direct = 1};
    rendering = 1;
    TtySunPass sun = tty_shadow(mesh, light.sun, map);
    tty_clear(f);
    tty_light(f, mesh, overhead, light, &sun, rgb);
    assert(f.glyphs[3*8+5] == '@' && f.glyphs[3*8+4] == '@');
    memcpy(forward, f.glyphs, sizeof forward);
    light.sun.y = 1;
    sun = tty_shadow(mesh, light.sun, map);
    tty_clear(f);
    tty_light(f, mesh, overhead, light, &sun, NULL);
    assert(f.glyphs[3*8+5] == '.' && f.glyphs[3*8+2] != '.');
    for (size_t i = 0; i < sizeof forward; ++i)
        assert((f.glyphs[i] == ' ') == (forward[i] == ' '));
    light.direct = 0;
    tty_clear(f);
    tty_light(f, mesh, overhead, light, NULL, NULL);
    assert(f.glyphs[3*8+5] == '.' && f.glyphs[3*8+2] == '.');
    light.lamp = (TtyVertex){1.5,1,.5};
    light.lamp_power = 2;
    tty_clear(f);
    tty_light(f, mesh, overhead, light, NULL, rgb);
    assert(f.glyphs[3*8+5] == '@' && rgb[3*8+5].r > rgb[3*8+5].b);
    memcpy(forward, f.glyphs, sizeof forward);
    TtyVertex shifted[8];
    for (size_t i = 0; i < 8; ++i)
        shifted[i] = (TtyVertex){ground[i].x + 8, ground[i].y + 2, ground[i].z - 3};
    mesh.vertices = shifted;
    light.lamp = (TtyVertex){9.5,3,-2.5};
    overhead.target = (TtyVertex){8,2,-3};
    tty_clear(f);
    tty_light(f, mesh, overhead, light, NULL, rgb);
    assert(memcmp(forward, f.glyphs, sizeof forward) == 0);
    rendering = 0;
    assert(cells[0] == '!' && cells[65] == '!' && depths[0] == -1 && depths[65] == -1);
    puts("PASS: depth, shared edges, clipping, bounds, sun shadows, night lamp, and no heap calls");
}
