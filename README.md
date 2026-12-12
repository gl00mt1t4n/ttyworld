# ttyworld

A native-first C17 software 3D renderer for terminal and browser ASCII/pixel presentation. Zero external runtime dependencies, caller-owned buffers, and zero steady-state heap allocations.

## Build & Run

```sh
make && make test && make check
```

### Live Interactive Terminal Viewer (best in Kitty)
```sh
./ttyworld --obj web/scenes/observatory_hd.obj --live
./ttyworld --obj web/scenes/taj_mahal_hd.obj --live
```
- **Controls:** `WASD` walk/strafe, `E/C` up/down, mouse-drag or Arrow/`IJKL` keys to look, `Tab` toggle Walk ↔ Orbit, `M` cycle **Hybrid 2× ASCII → Pure ASCII → 2× Pixels**, `1/2/3` Day/Sunset/Night, `X` cycle Style, `T` toggle TAA, `Q` quit.
- Uses **Kitty Keyboard Protocol** (`\033[>11u`) for zero-latency press/release keys, **SGR mouse tracking**, **dirty-cell diffing**, and **Synchronized Output** (`\033[?2026h`).

### Single-Frame CLI & Benchmarks
```sh
./ttyworld --scene cube --sun low --shaped --color --atmo --width 80 --height 30
./ttyworld --obj web/scenes/taj_mahal_hd.obj --sun high --shaped --bench
```

### Browser Viewer (WebAssembly + Canvas 2D)
Requires Clang with the `wasm32` target and `wasm-ld` (no Emscripten or WASI sysroot; native build does not need Clang or web tooling).

```sh
make serve
```
Open <http://127.0.0.1:8046/> (or `make serve PORT=8047`). Press **`H`** to toggle the HUD:
- **Scenes:** `Taj Mahal HD`, `Observatory HD`, `Taj Mahal (classic)`, `Purdue pilot`, `Observatory (classic)`, `Beacon`, or any local `.obj`.
- **Modes:** `Hybrid 2x ASCII` (default), `Pure ASCII` (vibrant glowing ink + creases), `2x Pixels` (half-block pixel art), and `Contours`.
- **Density:** `10px` (default), `12px`, `14px`.
- **Controls:** `Time` (`Day`/`Sunset`/`Night`), `Vibe` presets, `Style` + `Style Mix` morph sliders, `Atmosphere` (SSAO + fog + bloom), `Anchor` (material grammars + world anchoring), and `TAA` (anti-flicker + motion blur).

## OBJ Subset
Accepts `v x y z`, `f a b c` (positive 1-based position indices), and `usemtl <name>` (mapped to `stone`, `water`, `foliage`, `glass`, `atmo`). Limits: 4 MiB, 60,000 vertices, 60,000 triangles.

## Quality & Diagnostics
- `make check` — strict `-Wall -Wextra -Wpedantic -Wshadow -Wstrict-prototypes -Wmissing-prototypes -Wnull-dereference -Wformat=2 -Werror`, ASan + UBSan test runs, WASM build, and JS syntax check.
- `CHROMIUM=/usr/bin/google-chrome-stable make smoke-browser` — verifies pinned browser ASCII checkpoints.
- `node tools/diag/audit.mjs` — generates 4-panel visual comparison contact sheets.
