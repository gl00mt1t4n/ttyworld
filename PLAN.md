# Glyphscape: native ASCII 3D renderer

For the next track, see the [Purdue campus plan](CAMPUS_PLAN.md). This file records the renderer milestones.

Build a C17 software renderer that turns indexed 3D meshes into a grid of ASCII glyphs and, when enabled, colors. Prove that the same renderer handles unrelated models. The finished demo opens an imported model in a browser and lets you move the camera and scrub from day to night. A campus is one possible scene, not a renderer requirement.

**Stack.** C17 and the standard library, with `libm` where the toolchain requires it. A small Makefile drives the native build. Start with a native executable that writes one plain ASCII frame. Build the browser target with Clang and `wasm-ld`, and draw the glyphs with Canvas 2D and plain JavaScript. No graphics framework, editor, or engine runtime. Web tooling must not become a native build dependency.

**Core contract.** The caller owns an indexed triangle mesh, instance transforms, camera, cell dimensions and aspect ratio, and output/scratch buffers. The renderer writes a frame into those buffers without allocating during steady-state rendering. It owns visibility and shading, not windowing, input, or file I/O. Empty cells and shadowed surfaces are distinct. Add color output when PR-2 needs it.

## Landing order

| PR | Branch from | Files it may touch | Operator review before merge |
|---|---|---|---|
| PR-1: Native rasterizer | Trunk; independent | `Makefile`, `glyphscape.h`, `glyphscape.c`, `demo.c`, `test_renderer.c`, `bench.c` | Yes: first native frames |
| PR-2: Lighting and color | Trunk after PR-1 | PR-1 files | Yes: visible lighting and shadow |
| PR-3: External meshes | Trunk after PR-2 | `Makefile`, `mesh.h`, `mesh.c`, `demo.c`, `test_mesh.c`, `tests/fixtures/` | Yes: model input and errors |
| PR-4: Browser viewer | Trunk after PR-3 | `Makefile`, `web/`, `README.md` | Yes: grid density and legibility |
| PR-5: Explore and relight | Trunk after PR-4 | `web/`, `README.md` | Yes: navigation and time controls |

Dependencies: `trunk → PR-1 → PR-2 → PR-3 → PR-4 → PR-5`. Each PR needs its unit, live, and performance checks plus operator review. Open each PR with the result that the user can inspect. Do not begin implementation until the operator approves the relevant phase.

## Measurement rules

Run reference checks on the same Linux machine, with release flags and the compiler version recorded. Use a fixed 160×90 grid and a deterministic camera path. Time 120 frames after 20 warm-up frames. Record p95, triangle count, and grid dimensions. Use a monotonic clock. Time native rendering without I/O; measure file import and browser drawing separately. Record the trunk result first, or state when no equivalent baseline exists. The thresholds below are acceptance targets, not measured results. Do not silently change the workload or threshold to make a PR pass.

## PR-1: Native rasterizer

- [ ] **Depends on:** trunk only. Files: `Makefile`, `glyphscape.h`, `glyphscape.c`, `demo.c`, `test_renderer.c`, `bench.c`.
- [ ] **Build:** transform indexed triangles into camera space. Clip at the near plane before projection. Rasterize at cell centers with a consistent shared-edge rule, bounded writes, and reciprocal-depth interpolation. Use caller-owned character and depth buffers. Supply a cube and a distinct sloped mesh in the demo, not in renderer code.
- [ ] **Result:** `make` builds the renderer and `./glyphscape --scene cube` and `./glyphscape --scene wedge` print different rectangular ASCII frames through the same renderer. Redirecting stdout produces plain text.
- [ ] **Unit:** `make test` checks intersecting triangles whose visible winner changes across the frame, reversed submission order, a triangle crossing the near plane, a triangle fully behind the camera, off-screen triangles, and a shared edge with no holes. On reference Linux, make the test fail on heap allocation inside a render call after buffers are ready.
- [ ] **Live:** inspect both meshes in a terminal and pipe a frame to a file. Pass if their silhouettes differ, the projected surfaces are filled, and the file has one rectangular frame with no escape codes. Terminal output is a correctness check, not the final presentation.
- [ ] **Perf:** trunk has no C renderer. Measure the same grid clear as a reference floor, then measure the rasterizer on the two built-in meshes at 160×90. Fail above 8 ms p95. Separately report clean build and incremental rebuild after changing one C translation unit; provisional reference-machine caps are 5 s and 2 s, respectively.

## PR-2: Lighting and color

- [ ] **Depends on:** PR-1 landed. Files: PR-1 files only.
- [ ] **Build:** map face brightness to a glyph ramp and add optional RGB output. Add ambient light, a directional sun, and an optional point light for night. Use a directional-light depth pass for hard sun shadows, reusing triangle coverage and depth logic. Keep the shadow buffer caller-owned. Point lights do not cast shadows in this phase. Leave plain ASCII stdout as the default, with explicit ANSI color for a terminal preview.
- [ ] **Result:** `./glyphscape --scene cube --sun high|low|night` shows meaningful changes in lighting. Low sun casts a longer shadow than high sun without turning ground into empty space. `--color` adds color without changing visibility.
- [ ] **Unit:** assert that high and low sun change the shadow classification of a known ground cell while its surface stays visible. Check that the edge and underside of a lit mesh do not shadow themselves on the test fixture, that night has no direct sun, and that rendering still allocates nothing after setup.
- [ ] **Live:** compare high, low, and night frames in the same terminal, in plain text and with `--color`. Pass if the floor and the shadow are distinguishable without color, the low shadow extends farther, and color output resets the terminal style.
- [ ] **Perf:** measure PR-1 on the same camera path and meshes first. Record the added cost of lighting and the directional depth pass separately. At 160×90 with a 128×128 shadow map, fail above 12 ms render p95 or if unlit rendering regresses by more than 20% on the reference machine.

## PR-3: External meshes

- [ ] **Depends on:** PR-2 landed. Files: `Makefile`, `mesh.h`, `mesh.c`, `demo.c`, `test_mesh.c`, `tests/fixtures/`.
- [ ] **Build:** parse a documented OBJ subset: vertex positions and triangle faces with positive, one-based position indices. Validate finite coordinates, index bounds, numeric overflow, and input size at load time. Recognize non-geometry metadata separately from unsupported geometry. Parse and allocate outside rendering. No modeling editor, texture pipeline, or implicit triangulation.
- [ ] **Result:** `./glyphscape --obj PATH` renders a centered external mesh using the existing transform and lighting path. An invalid or unsupported model fails with a useful diagnostic and no partial frame.
- [ ] **Unit:** exercise a valid triangle-only model, index zero, out-of-range and overflowing indices, non-finite coordinates, non-triangle faces, oversized input, and a partial final record. Check that rejected input leaves no loaded mesh.
- [ ] **Live:** render two unrelated OBJ files with one binary and no source change. Use a malformed file and check the exit status and error. Pass if the models produce distinct silhouettes and the rejected file writes no frame.
- [ ] **Perf:** trunk has no importer; record file-reading time for the fixed fixture as a floor. Compare the built-in render probe with PR-2 to catch accidental work in the frame loop. For a deterministic 10,000-triangle OBJ fixture, fail above 100 ms p95 to read and parse on the reference machine or above 20% regression on built-in render p95.

## PR-4: Browser viewer

- [ ] **Depends on:** PR-3 landed. Files: `Makefile`, `web/`, `README.md`.
- [ ] **Build:** use `make web` to compile the same C renderer and OBJ parser to WebAssembly. Use a static Canvas 2D page to present the frame, with local OBJ selection and two selectable grid densities. Keep grid dimensions and cell aspect separate from device pixel ratio. No JavaScript implementation of the rendering math and no server-side model upload.
- [ ] **Result:** open the viewer from a local static server, select either shipped fixture or a local OBJ, and compare two densities at the same display size.
- [ ] **Unit:** compare a small browser render with the native frame for a fixture whose geometry avoids coverage and glyph thresholds. Check cell aspect after resize and verify that loading an invalid model leaves the current frame usable.
- [ ] **Live:** use both density settings in a real browser at the same displayed size. Pass if the higher density reveals geometry without sacrificing readable glyphs, the shadow does not look like a hole, and the lower density remains available. If neither looks good, stop for operator review instead of adding movement.
- [ ] **Perf:** record PR-3's native result on the same scene and camera path first. Browser baseline is absent. At 160×90, time WebAssembly rendering and Canvas drawing separately in a foreground tab. Fail if combined CPU submission p95 exceeds 25 ms on the reference browser. Do not label this visible display latency.

## PR-5: Explore and relight

- [ ] **Depends on:** PR-4 landed. Files: `web/`, `README.md`.
- [ ] **Build:** add keyboard movement, camera look, and a time-of-day slider. Use the viewer's camera and light parameters rather than encoding knowledge of specific objects. A walkable reference scene can use flat ground and simple collision bounds; arbitrary models can use free camera movement. Keep the import path and both grid densities.
- [ ] **Result:** walk through a small reference scene, then open an unrelated model without rebuilding. Scrubbing from day to night changes sun direction and ambient lighting, and reveals a warm local light where one is configured.
- [ ] **Unit:** check that moving changes the camera instead of the model, solid test bounds stop the walking camera, and scrubbing time changes light parameters without reloading or modifying the geometry.
- [ ] **Live:** follow a short route, turn back, scrub to night, and load a different mesh. Pass if landmarks and the ground stay distinguishable after the light change, camera controls remain usable, and the second mesh uses the same viewer.
- [ ] **Perf:** record PR-4 at the same grid size and on the same fixture before adding controls. Replay a deterministic camera and time sequence; fail if combined render and Canvas CPU submission p95 exceeds 25 ms at 160×90 or if controls push the fixed PR-4 probe more than 20% slower. Record browser version and triangle count.

**Unproven:** native and browser timings, shadow-map quality, and readability at larger grids. The native kernel and a small browser comparison must earn any move to tiling, SIMD, or a GPU. Do not add campus-specific logic to the renderer.
