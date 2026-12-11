# Glyphscape

A C17 software rasterizer that renders indexed 3D triangles. The browser runs the same renderer and OBJ parser in WebAssembly, then draws contours as copyable ASCII text. The native demo also supports lighting and color.

```sh
make && make test
./glyphscape --scene cube --sun low --color
./glyphscape --obj web/scenes/beacon.obj
```

For the browser, use Clang with the wasm32 target and `wasm-ld`. The Wasm build needs no WASI sysroot or Emscripten. The native build needs neither Clang nor web tooling.

```sh
make serve
```

Open <http://127.0.0.1:8046/>. The viewport draws visible silhouettes and overlapping contours using `/`, `\`, `|`, and `-`. Blank surfaces stay blank. Press **H** to toggle the HUD. Focus the view and use **WASD** to walk the observatory courtyard, or orbit **Taj Mahal**, **Beacon**, and local OBJ files (**A/D** orbits, **W/S** zooms). Use the **arrow keys** or drag to look around. **Reset view** restores the initial camera.

The OBJ subset accepts `v x y z` and `f a b c` with positive position-only indices into already declared vertices. Export triangles without texture or normal indices. The parser ignores comments and `o`, `g`, `s`, `mtllib`, `usemtl`, `vt`, and `vn` records. The limits are 1 MiB, 20,000 positions, 20,000 triangles, and coordinates between −1e9 and +1e9. Files stay local. Browser picks tagged as local are centered and scaled to fit the orbit camera; the authored observatory keeps its world coordinates.

If port 8046 is occupied, use `make serve PORT=8047` and open <http://127.0.0.1:8047/>. Courtyard collision uses flat ground and simple footprints, so steps and the observatory interior aren’t traversable.

## Browser diagnostics

Run `make smoke-browser` to load both scenes and check their pinned ASCII frames. It uses the same Chromium setup as the benchmark, without timing runs or output artifacts.

Run `make bench-browser` with Node 22+ and Chromium `152.0.7977.82`. Set `CHROMIUM` to the browser executable if it is not at `/opt/google/chrome/chrome`. The command starts a local server on port 8052 and writes JSON, traces, and screenshots under `/tmp/glyphscape-bench`. Set `BENCH_OUT` to change the output prefix.

Compare runs only when the browser, host, build, scene and route hashes, viewport, and grid match, except for the input you intend to change. The 120×40 grid is diagnostic only. Cold time ends at the first ASCII text assignment with the HTTP cache disabled. Transfer bytes include HTTP overhead. Warm stage timings end at DOM assignment, not paint. Inspect the separate trace for layout, paint, and frame presentation. Logical mesh bytes exclude unused slots. Staging input bytes count the OBJ copy, and reserved Wasm pages include both allocated mesh slots and scratch buffers. Reserved pages are not resident process memory.

`tools/bench/routes.json` pins camera poses and ASCII checkpoints. Set `BENCH_FIXTURE` to replay another fixture in the same format. The format keeps poses independent of Chromium so a future native terminal viewer over SSH can replay them. Measure terminal output separately from rendering. The native build does not require the browser benchmark.

## Purdue pilot bake

Run `uv run tools/campus/bake.py` to build `web/scenes/purdue/pilot.obj` and `scene.json` from the pinned Bell Tower to Engineering Fountain route. Pass `--out DIRECTORY` to write elsewhere. The bake uses metre coordinates with east as X, up as Y, and north as Z. OBJ walls and collision footprints share the same input geometry. `campus/purdue/pilot-review.json` records the estimated path width and flat-ground assumption.

Inspect the baked geometry with `./glyphscape --obj web/scenes/purdue/pilot.obj`. This native preview centers and orbits the model; it does not play the walk. No browser scene or new renderer dependency is required to bake the pilot.

To walk the route, run `make serve` and open <http://127.0.0.1:8046/?scene=purdue>, or choose **Purdue pilot** in the HUD. **WASD** walks at 1.4 m/s, arrows or dragging look around, and **Reset view** returns to the Bell Tower. The viewer loads the mesh at metre scale without centering. Walking is limited to the modeled pavement.

Run `BENCH_FIXTURE=tools/bench/purdue-route.json make smoke-browser` to verify the Purdue replay. Use the same fixture with `make bench-browser` to measure it.
