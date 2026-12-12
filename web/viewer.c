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
static float bloom_r[out_cells];
static float bloom_g[out_cells];
static float bloom_b[out_cells];
static char prev_glyphs[out_cells];
static double prev_depth[out_cells];
static TtyRGB prev_fg[out_cells];
static TtyRGB prev_bg[out_cells];
static TtyTemporalHistory temporal_hist = {
    .prev_glyphs = prev_glyphs,
    .prev_depth = prev_depth,
    .prev_fg = prev_fg,
    .prev_bg = prev_bg,
    .prev_width = 0,
    .prev_height = 0,
};
static TtyScenePreset active_preset;
static int has_preset;
static TtyVertex moved_pos;
static double shadow_depth[128 * 128];
static ObjMesh models[2];
static TtyChunk chunk_buf[2][TTY_MAX_CHUNKS];
static unsigned chunk_tris[2][OBJ_ITEMS];
static TtyProjVert vert_cache_buf[OBJ_ITEMS];
static unsigned vert_stamp_buf[OBJ_ITEMS];
static TtyChunkGrid chunk_grids[2];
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
EXPORT(vertices_ptr) const TtyVertex *vertices_ptr(void) { return models[active].vertices; }
EXPORT(vertex_count) size_t vertex_count(void) { return models[active].vertices_used; }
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
    int slot = active ^ 1;
    model_extent[slot] = fmin(200.0, ext * 1.25);
    chunk_grids[slot] = (TtyChunkGrid){
        .chunks = chunk_buf[slot],
        .chunk_cap = TTY_MAX_CHUNKS,
        .chunk_count = 0,
        .tri_indices = chunk_tris[slot],
        .tri_cap = OBJ_ITEMS,
        .vert_cache = vert_cache_buf,
        .vert_stamp = vert_stamp_buf,
        .vert_cap = OBJ_ITEMS,
        .frame_stamp = 0,
    };
    memset(vert_stamp_buf, 0, next->vertices_used * sizeof *vert_stamp_buf);
    tty_build_chunks((TtyMesh){next->vertices, next->triangles, next->triangles_used}, &chunk_grids[slot]);
    active = slot;
    ++mesh_version;
    temporal_hist.prev_width = 0;
    temporal_hist.prev_height = 0;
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

EXPORT(load_preset) int load_preset(size_t bytes) {
    if (bytes > sizeof input) return 0;
    if (!tty_parse_preset(&active_preset, input, bytes)) return 0;
    has_preset = 1;
    shadow_version = 0;
    return 1;
}

EXPORT(clear_preset) void clear_preset(void) {
    has_preset = 0;
    shadow_version = 0;
}

EXPORT(move_player) void move_player(double x, double y, double z,
                                     double dx, double dy, double dz,
                                     double radius, double step_h) {
    moved_pos = tty_collide_player(current(), &chunk_grids[active], (TtyVertex){x, y, z},
                                   (TtyVertex){dx, dy, dz}, radius, 1.60, step_h);
}
EXPORT(moved_x) double moved_x(void) { return moved_pos.x; }
EXPORT(moved_y) double moved_y(void) { return moved_pos.y; }
EXPORT(moved_z) double moved_z(void) { return moved_pos.z; }

EXPORT(render_shaped) void render_shaped(int cols, int rows, double aspect,
                                         double yaw, double pitch, double distance,
                                         double x, double y, double z,
                                         int preset, int atmo,
                                         int dual_color, int crease_boost,
                                         int world_anchor, double time_phase,
                                         int taa_enabled, int use_neural,
                                         double style_slider, double style_strength,
                                         int half_block, int present_mode,
                                         int palette, int dither) {
    if (cols <= 0 || rows <= 0 || cols > out_cells / rows || !(aspect > 0)) return;
    if (cols * TTY_SUB_X > cells / (rows * TTY_SUB_Y)) return;
    TtyMesh mesh = current();
    TtyFrame frame = {.width = cols, .height = rows, .cell_aspect = aspect,
                      .glyphs = out_glyphs, .depth = out_depth, .faces = NULL};
    TtyView view = {yaw, pitch, distance, {x, y, z}};

    /* preset: 0=day, 1=sunset (golden hour), 2=night; overridden when VLM preset loaded */
    double sun_x = -2.5, sun_y = 3.2, sun_z = -1.8;
    TtyLights lights = {.sun = {sun_x, sun_y, sun_z}, .ambient = 0.06, .direct = 0.60};
    TtyPointLight lanterns[4];
    double s_rad = model_extent[active] * 0.28;
    if (s_rad < 0.8) s_rad = 0.8;
    if (s_rad > 5.0) s_rad = 5.0;
    double flick0 = 0.90 + 0.10 * sin(time_phase * 5.2);
    double flick1 = 0.90 + 0.10 * sin(time_phase * 4.7 + 1.9);
    if (has_preset) {
        lights = active_preset.lights;
        sun_x = lights.sun.x; sun_y = lights.sun.y; sun_z = lights.sun.z;
    } else if (preset == 1) {
        sun_x = -4.0; sun_y = 1.05; sun_z = -2.2;
        lanterns[0] = (TtyPointLight){{-s_rad, 0.4, -s_rad}, 1.8 * flick0, {255, 175, 70}};
        lanterns[1] = (TtyPointLight){{ s_rad, 0.4, -s_rad}, 1.8 * flick1, {255, 175, 70}};
        lanterns[2] = (TtyPointLight){{-s_rad, 0.6,  s_rad * 0.5}, 1.4 * flick1, {255, 165, 65}};
        lanterns[3] = (TtyPointLight){{ s_rad, 0.6,  s_rad * 0.5}, 1.4 * flick0, {255, 165, 65}};
        lights = (TtyLights){.sun = {sun_x, sun_y, sun_z}, .ambient = 0.05, .direct = 0.56,
                             .lamp = {0.0, 0.8, 0.0}, .lamp_power = 0.8,
                             .extra_lamps = lanterns, .extra_lamp_count = 4};
    } else if (preset == 2) {
        lanterns[0] = (TtyPointLight){{-s_rad, 0.5, -s_rad}, 4.2 * flick0, {255, 170, 65}};
        lanterns[1] = (TtyPointLight){{ s_rad, 0.5, -s_rad}, 4.2 * flick1, {255, 170, 65}};
        lanterns[2] = (TtyPointLight){{-s_rad, 0.8,  s_rad * 0.5}, 3.6 * flick1, {255, 160, 60}};
        lanterns[3] = (TtyPointLight){{ s_rad, 0.8,  s_rad * 0.5}, 3.6 * flick0, {255, 160, 60}};
        lights = (TtyLights){.sun = {0.0, 1.0, 0.0}, .ambient = 0.04, .direct = 0.0,
                             .lamp = {0.0, 1.2, -0.8}, .lamp_power = 4.0,
                             .extra_lamps = lanterns, .extra_lamp_count = 4};
    }

    const TtySunPass *sun_ptr = NULL;
    if (lights.direct > 0.0) {
        if (shadow_version != mesh_version ||
            shadow_sun_x != sun_x || shadow_sun_y != sun_y || shadow_sun_z != sun_z) {
            cached_sun = tty_shadow(mesh, lights.sun,
                                    (TtyShadow){shadow_depth, 128, model_extent[active]});
            shadow_version = mesh_version;
            shadow_sun_x = sun_x;
            shadow_sun_y = sun_y;
            shadow_sun_z = sun_z;
        }
        sun_ptr = &cached_sun;
    }

    TtyRGB sky_top = has_preset ? active_preset.post.sky_top
                   : (preset == 2 ? (TtyRGB){4, 8, 22}
                    : preset == 1 ? (TtyRGB){34, 22, 48}
                                  : (TtyRGB){12, 26, 52});
    TtyRGB sky_horizon = has_preset ? active_preset.post.sky_horizon
                       : (preset == 2 ? (TtyRGB){14, 22, 46}
                        : preset == 1 ? (TtyRGB){142, 76, 48}
                                      : (TtyRGB){62, 92, 128});

    TtySubBuffer sub = {depth, faces, sub_rgb};
    TtyShapeOptions opts = {
        .dual_color = dual_color,
        .crease_boost = crease_boost,
        .bg_color = {0, 0, 0},
        .world_anchor = world_anchor,
        .time_phase = (float)time_phase,
        .use_neural = use_neural,
        .style_strength = (float)style_strength,
        .sky_gradient = atmo,
        .sky_top = sky_top,
        .sky_horizon = sky_horizon,
        .half_block = half_block,
        .present_mode = present_mode,
        .chunks = &chunk_grids[active],
        .render_dist = model_extent[active] > 80.0 ? 360.0f : 0.0f,
    };
    if (has_preset && style_strength <= 0.0) {
        for (int k = 0; k < 4; ++k) opts.style_weights[k] = active_preset.style_weights[k];
        opts.style_strength = active_preset.style_strength;
    } else {
        tty_style_weights_from_slider((float)style_slider, opts.style_weights);
    }
    tty_render_shaped(frame, mesh, view, lights, sun_ptr, sub, out_fg,
                      dual_color ? out_bg : NULL, &opts);

    if (atmo) {
        float ext = (float)model_extent[active];
        float fog_s = ext > 80.0f ? 90.0f : ext * 0.65f;
        float fog_e = ext > 80.0f ? 350.0f : ext * 4.5f;
        TtyPostBuffer pbuf = {bloom_r, bloom_g, bloom_b};
        TtyPostOptions popts;
        if (has_preset) {
            popts = active_preset.post;
            popts.ssao_radius = ext * 0.08f > 0.25f ? (ext * 0.08f < 3.0f ? ext * 0.08f : 3.0f) : 0.25f;
            popts.dither = dither;
            popts.palette = palette;
        } else {
            popts = (TtyPostOptions){
                .enable_ssao = 1,
                .enable_fog = 1,
                .enable_bloom = 1,
                .ssao_strength = 0.52f,
                .ssao_radius = ext * 0.08f > 0.25f ? (ext * 0.08f < 3.0f ? ext * 0.08f : 3.0f) : 0.25f,
                .fog_start = fog_s,
                .fog_end = fog_e,
                .sky_top = preset == 2 ? (TtyRGB){4, 8, 22}
                         : preset == 1 ? (TtyRGB){34, 22, 48}
                                       : (TtyRGB){12, 26, 52},
                .sky_horizon = preset == 2 ? (TtyRGB){14, 22, 46}
                             : preset == 1 ? (TtyRGB){142, 76, 48}
                                           : (TtyRGB){62, 92, 128},
                .sky_stars = (preset == 2),
                .bloom_threshold = preset == 2 ? 0.48f : 0.68f,
                .bloom_intensity = preset == 2 ? 0.80f : 0.45f,
                .dither = dither,
                .palette = palette,
            };
        }
        TtyRGB *post_bg = (dual_color && present_mode != TTY_PRESENT_PURE_ASCII) ? out_bg : NULL;
        tty_postprocess(frame, out_fg, post_bg, pbuf, &popts);
    }

    if (taa_enabled) {
        int is_pure = (present_mode == TTY_PRESENT_PURE_ASCII);
        TtyTemporalOptions topts = {
            .hysteresis = is_pure ? 0.0f : 0.45f,
            .color_blend = is_pure ? 0.18f : 0.40f,
            .motion_thresh = 3.2f,
            .enable_blur = (present_mode != TTY_PRESENT_PIXELS_2X && !is_pure),
        };
        TtyRGB *taa_bg = (dual_color && !is_pure) ? out_bg : NULL;
        tty_temporal(frame, view, out_fg, taa_bg, &temporal_hist, &topts);
    } else {
        temporal_hist.prev_width = 0;
        temporal_hist.prev_height = 0;
    }
}
