# ttyworld (`ttypurdue`)

A native-first C17 software 3D ASCII/pixel renderer and multiplayer SSH world — zero steady-state heap allocations, caller-owned buffers, and 100% Browser (WASM) ↔ Terminal (Native/SSH) parity.

## Play Live Right Now (Zero Install)

```sh
ssh -p 2222 ttypurdue.northcentralus.cloudapp.azure.com
```

Walk, sprint, jump, and fly across a real-scale **Purdue University + Chauncey Village** (1,180 buildings, 359K triangles, Bell Tower, Engineering & Loeb Fountains, Mackey Arena, 160 streetlamps, 4,392 trees) right in your terminal with live multiplayer 3D human avatars.

---

## Engine Highlights

- **Pure C17 Software Rasterizer (`ttyworld.c`):** 2048-chunk Minecraft-style spatial grid, frustum + depth culling, Juan Pineda float DDA rasterizer, shared vertex projection cache, 8-thread `pthreads` native band rasterizer, `-O3 -msimd128` freestanding WASM.
- **Visuals & Materials:** Sparse 3D-world-anchored material ASCII (`Hybrid 2x ASCII`), world-space procedural micro-texturing (brick courses, limestone seams, mowed lawns, asphalt), crease-preserving smooth vertex normals, procedural parallax glass interiors, 1-bit far-distance detail LOD, true 3D sky dome + moving sun disc, and 3D world-space projected rain/snow.
- **Trained PyTorch `int8` Neural Models:**
  - **PR-14 Perceptual Neural ASCII Codec** (`tools/neural_codec/train_pytorch.py` → `ttyworld_codec.h`, 5.6 KB `int8`, Gumbel-Softmax SSIM+Edge loss).
  - **PR-15 Real-Time Neural Global Illumination** (`tools/neural_gi/train_gi.py` → `ttyworld_gi.h`, 468 bytes `int8`, 2-bounce screen-space radiosity).
- **Multiplayer & 3D Human Avatars:** Depth-occluded animated 3D human characters (`TtyAvatar`) shared across both `ttyworld-ssh` (up to 64 players on one shared read-only mesh in ~26 MB RAM) and the Browser viewer (`/api/sync`).

---

## Controls

| Action | Browser | Terminal / SSH |
| :--- | :--- | :--- |
| Walk / Strafe | `WASD` | `WASD` |
| Sprint | Double-tap `W` | Double-tap `W` |
| Jump / Double-Jump / Fly | `Space` (3× to fly) | `Space` (3× to fly) |
| Descend / Drop Gravity | `Shift` / `F` | `C` / `F` |
| Look Around | Drag, Arrows, or `C` (Pointer Lock) | Drag, Arrows, or `IJKL` |
| Tactical Map (Ping / TP) | `M` (`LMB` ping, `RMB` TP, Wheel zoom) | `M` (live multiplayer minimap) |
| Purdue Landmark Jump | `WARP` menu | `5`–`9`, `0` (Aerial) |
| Time / Weather / Mode / GI | `H` Config Drawer | `1–4` Time · `U` Weather · `V` Mode · `O` GI · `P` Palette |
| Screenshot / Copy ASCII | `K` / `Shift+K` | — |
| Quit | — | `Q` |

---

## Build & Run Locally

```sh
make && make test && make check
```

### 1. Local Native Terminal Viewer (best in Kitty)
```sh
./ttyworld --live --obj web/scenes/purdue_hd.obj
```

### 2. Local Multi-Client SSH Server (`libssh`)
```sh
make ssh
./ttyworld-ssh --port 2222
# Connect: ssh -p 2222 localhost
```

### 3. Local Browser Viewer (WASM + Multiplayer `/api/sync`)
Requires Clang with `wasm32` target and `wasm-ld` (native build does not need Clang or web tooling).
```sh
make serve PORT=8047
# Open http://localhost:8047/
```

---

## Azure Production Deployment (`ttypurdue`)

- **Live SSH:** `ssh -p 2222 ttypurdue.northcentralus.cloudapp.azure.com` (`20.80.8.148`)
- **Host:** Azure for Students · `Standard_B2ats_v2` (2 vCPU AMD, 1 GiB RAM) · `northcentralus` (Chicago) · RG `ttypurdue-ncus-rg`
- **Service:** `ttypurdue.service` (`systemd`, ~26 MB RAM, auto-restarts on reboot/crash)
- **Auto-Teardown:** `ttypurdue-self-destruct.timer` (`Persistent=true`) deletes `ttypurdue-ncus-rg` automatically on **`2027-02-11 23:00 UTC`** (60 days) via scoped VM Managed Identity.

### Handy Server Admin Commands
```sh
# Pull latest main, rebuild, and restart live SSH server
ssh azureuser@20.80.8.148 "cd ~/ttyworld && git pull && make ssh && sudo systemctl restart ttypurdue"

# Watch live player join/leave logs
ssh azureuser@20.80.8.148 "journalctl -u ttypurdue -f"

# Check 60-day auto-teardown timer status
ssh azureuser@20.80.8.148 "systemctl list-timers ttypurdue-self-destruct.timer --no-pager"

# Tear down everything immediately (zero Azure credit usage)
az group delete --name ttypurdue-ncus-rg --yes
```

---

## Verification & Checks

- `make check` — strict `-Wall -Wextra -Wpedantic -Wshadow -Wstrict-prototypes -Wmissing-prototypes -Wnull-dereference -Wformat=2 -Werror`, ASan + UBSan + `--wrap=malloc` zero-alloc test, WASM build, JS syntax check, walk tests, and 100.00% Browser ↔ Kitty parity (`tools/test_parity.mjs`).
- `CHROMIUM=/usr/bin/google-chrome-stable make smoke-browser` — verifies pinned headless Chrome checkpoints.
