import {look, metricWalk, move, observatoryGround} from './walk.mjs?v=3';
import {contours, observatoryFloor, samplesX, samplesY} from './contours.mjs';

const view = document.querySelector('#view');
const canvas = document.querySelector('#canvas');
const ctx = canvas.getContext('2d', {alpha: false});
const bgCanvas = document.createElement('canvas');
const bgCtx = bgCanvas.getContext('2d');
let bgImg = null, bgU32 = null, bgW = 0, bgH = 0;
const mapCanvas = document.createElement('canvas');
const mapCtx = mapCanvas.getContext('2d');
let mapOpen = false, mapBounds = null;
const hud = document.querySelector('.hud');
const measure = document.createElement('canvas').getContext('2d');
const scene = document.querySelector('#scene');
const modeSelect = document.querySelector('#mode');
const codecSelect = document.querySelector('#codec');
const densitySelect = document.querySelector('#density');
const presetSelect = document.querySelector('#preset');
const weatherSelect = document.querySelector('#weather');
const paletteSelect = document.querySelector('#palette');
const ditherCheck = document.querySelector('#dither');
const vibeSelect = document.querySelector('#vibe');
const styleSlider = document.querySelector('#style');
const styleMixSlider = document.querySelector('#styleMix');
const atmoCheck = document.querySelector('#atmo');
const giCheck = document.querySelector('#neuralGi');
const anchorCheck = document.querySelector('#anchor');
const taaCheck = document.querySelector('#taa');
const teleportSelect = document.querySelector('#teleport');
const telText = document.querySelector('#telText');
const toggleHudBtn = document.querySelector('#toggleHud');
const closeHudBtn = document.querySelector('#closeHud');
const mouseLookBtn = document.querySelector('#mouseLookBtn');
const shotBtn = document.querySelector('#shotBtn');
const copyAsciiBtn = document.querySelector('#copyAsciiBtn');
const crosshair = document.querySelector('#crosshair');
const keybar = document.querySelector('#keybar');
const file = document.querySelector('#file');
const status = document.querySelector('#status');
const keysHelp = document.querySelector('#keys');
const lineHeight = 16;

const PURDUE_LANDMARKS = [
  { id: 'bell',     pin: 'B', name: 'Bell Tower',           x: 0.0,    z: -0.8,   tx: 0.0,    ty: 1.75, tz: -42.0,  yaw: 0.0,   pitch: 0.16, fly: false },
  { id: 'fountain', pin: 'F', name: 'Engineering Fountain', x: 23.8,   z: 151.2,  tx: 23.8,   ty: 1.75, tz: 128.0,  yaw: 0.0,   pitch: 0.08, fly: false },
  { id: 'loeb',     pin: 'L', name: 'Loeb Fountain',        x: -150.0, z: -253.4, tx: -150.0, ty: 1.75, tz: -276.0, yaw: 0.0,   pitch: 0.08, fly: false },
  { id: 'chauncey', pin: 'C', name: 'Chauncey Village',     x: 340.0,  z: -180.0, tx: 315.0,  ty: 2.2,  tz: -180.0, yaw: -1.57, pitch: 0.06, fly: false },
  { id: 'mackey',   pin: 'M', name: 'Mackey Arena',         x: -174.2, z: 671.8,  tx: -174.2, ty: 3.0,  tz: 585.0,  yaw: 0.0,   pitch: 0.14, fly: false },
  { id: 'aerial',   pin: '',  name: 'Aerial Campus',        x: 0.0,    z: 0.0,    tx: 0.0,    ty: 95.0, tz: -180.0, yaw: 0.0,   pitch: -0.38, fly: true },
];
let fpsSmooth = 60, lastFpsTime = performance.now(), lastTelUpdate = 0, lastCols = 0, lastRows = 0;
let shapedCellPx = Number(densitySelect?.value) || 10;
let timePreset = presetSelect ? Number(presetSelect.value) : 3;
let weatherMode = weatherSelect ? Number(weatherSelect.value) : -1;
let paletteMode = Number(paletteSelect?.value) || 0;
let ditherEnabled = ditherCheck ? ditherCheck.checked : true;
let atmoEnabled = atmoCheck ? atmoCheck.checked : true;
let giEnabled = giCheck ? giCheck.checked : true;
let anchorEnabled = anchorCheck ? anchorCheck.checked : true;
let taaEnabled = taaCheck ? taaCheck.checked : true;
let useNeural = Number(codecSelect?.value) || 0;
let stylePos = Number(styleSlider?.value) || 0;
let styleMix = Number(styleMixSlider?.value) || 0;
let floor;

const probe = globalThis.ttyworldProbe;
const now = () => performance.now();
let renderMode = probe ? 'contours' : (new URLSearchParams(location.search).get('mode') || 'hybrid2x');
modeSelect.value = renderMode;
function isCanvasMode(m) { return m !== 'contours'; }
function presentCodeFor(m) {
  if (m === 'pixels2x') return 2;
  if (m === 'pure_ascii') return 3;
  return 1;
}
function syncSurface() {
  const useCanvas = isCanvasMode(renderMode);
  view.hidden = useCanvas;
  canvas.hidden = !useCanvas;
}
syncSurface();

async function openRenderer() {
  const start = probe && now();
  const response = await fetch(new URL('ttyworld.wasm?v=17', import.meta.url));
  if (!response.ok) throw new Error(`Renderer HTTP ${response.status}`);
  const bytes = await response.arrayBuffer();
  const fetched = probe && now();
  const {instance} = await WebAssembly.instantiate(bytes, {
    env: {sin: Math.sin, cos: Math.cos, pow: Math.pow},
  });
  if (probe) probe.renderer = {fetchMs: fetched - start, instantiateMs: now() - fetched};
  return instance.exports;
}

function loadMesh(wasm, bytes, builtIn) {
  if (bytes.length > wasm.input_limit()) throw new Error('OBJ exceeds 24 MiB');
  new Uint8Array(wasm.memory.buffer, wasm.input_ptr(), bytes.length).set(bytes);
  const line = wasm.load(bytes.length, Number(builtIn));
  if (line) throw new Error(`Invalid or unsupported OBJ at line ${line}`);
}

let wasm, selected = 'purdue_hd', request = 0, pending = 0;
let camera, currentTime, pointer;
let metricScene, ground;
let floorY = 0, velX = 0, velY = 0, velZ = 0, onGround = true, jumpsUsed = 0, flying = false;
let sprinting = false, lastWTap = 0;
const WALK_SPEED = 4.8, SPRINT_SPEED = 9.2, FLY_SPEED = 14.0, FLY_SPRINT_SPEED = 26.0;
const GRAVITY = 22.0, JUMP_VEL_1 = 6.4, JUMP_VEL_2 = 6.0;
const keys = new Set(), commands = new Set(['w','a','s','d',' ','Shift','ArrowLeft','ArrowRight','ArrowUp','ArrowDown']);

function bakeMinimap() {
  if (!wasm) return;
  const n = wasm.vertex_count();
  if (!n) { mapBounds = null; return; }
  const verts = new Float64Array(wasm.memory.buffer, wasm.vertices_ptr(), n * 3);
  let minX = Infinity, maxX = -Infinity, minZ = Infinity, maxZ = -Infinity, minY = Infinity, maxY = -Infinity;
  const stride = n > 60000 ? Math.floor(n / 60000) : 1;
  for (let i = 0; i < n; i += stride) {
    const vx = verts[i * 3], vy = verts[i * 3 + 1], vz = verts[i * 3 + 2];
    if (vx < minX) minX = vx; if (vx > maxX) maxX = vx;
    if (vy < minY) minY = vy; if (vy > maxY) maxY = vy;
    if (vz < minZ) minZ = vz; if (vz > maxZ) maxZ = vz;
  }
  const span = Math.max(maxX - minX, maxZ - minZ, 1);
  const cx = (minX + maxX) * 0.5, cz = (minZ + maxZ) * 0.5;
  const half = span * 0.54;
  mapBounds = { cx, cz, half };
  const S = 220;
  mapCanvas.width = S;
  mapCanvas.height = S;
  mapCtx.fillStyle = 'rgba(10, 14, 22, 0.90)';
  mapCtx.fillRect(0, 0, S, S);
  const invY = 1 / Math.max(1, maxY - minY);
  const step = n > 140000 ? 2 : 1;
  for (let i = 0; i < n; i += step) {
    const vx = verts[i * 3], vy = verts[i * 3 + 1], vz = verts[i * 3 + 2];
    const h = (vy - minY) * invY;
    const px = ((vx - (cx - half)) / (2 * half)) * S;
    const py = S - ((vz - (cz - half)) / (2 * half)) * S;
    if (px < 0 || px >= S || py < 0 || py >= S) continue;
    if (h < 0.015) {
      mapCtx.fillStyle = 'rgba(56, 92, 64, 0.35)';
    } else if (h < 0.25) {
      mapCtx.fillStyle = 'rgba(178, 134, 98, 0.72)';
    } else {
      mapCtx.fillStyle = 'rgba(244, 198, 120, 0.92)';
    }
    mapCtx.fillRect(px, py, h > 0.25 ? 2 : 1.5, h > 0.25 ? 2 : 1.5);
  }
}

function drawMinimap(width) {
  if (!mapOpen || !mapBounds || !camera) return;
  const S = mapCanvas.width;
  const pad = 16;
  const x0 = width - S - pad, y0 = pad;
  ctx.save();
  ctx.drawImage(mapCanvas, x0, y0);
  ctx.strokeStyle = 'rgba(180, 210, 255, 0.55)';
  ctx.lineWidth = 1.5;
  ctx.strokeRect(x0, y0, S, S);

  /* Compass N */
  ctx.fillStyle = '#ffd479';
  ctx.font = '700 11px monospace';
  ctx.textAlign = 'center';
  ctx.textBaseline = 'top';
  ctx.fillText('N', x0 + S * 0.5, y0 + 4);

  /* Landmark pins on Purdue minimap */
  if (selected === 'purdue_hd') {
    ctx.font = '700 9px monospace';
    ctx.textAlign = 'center';
    ctx.textBaseline = 'middle';
    for (const lm of PURDUE_LANDMARKS) {
      if (!lm.pin) continue;
      const lx = x0 + ((lm.x - (cx - half)) / (2 * half)) * S;
      const ly = y0 + S - ((lm.z - (cz - half)) / (2 * half)) * S;
      if (lx < x0 + 6 || lx > x0 + S - 6 || ly < y0 + 14 || ly > y0 + S - 24) continue;
      ctx.fillStyle = 'rgba(255, 212, 121, 0.92)';
      ctx.beginPath();
      ctx.arc(lx, ly, 5.5, 0, Math.PI * 2);
      ctx.fill();
      ctx.fillStyle = '#0a0e16';
      ctx.fillText(lm.pin, lx, ly + 0.5);
    }
  }

  /* Player dot + live heading cone */
  const { cx, cz, half } = mapBounds;
  const px = x0 + Math.max(4, Math.min(S - 4, ((camera.x - (cx - half)) / (2 * half)) * S));
  const py = y0 + Math.max(4, Math.min(S - 4, S - ((camera.z - (cz - half)) / (2 * half)) * S));
  const fx = -Math.sin(camera.yaw), fz = Math.cos(camera.yaw);
  ctx.strokeStyle = '#5cf2ff';
  ctx.lineWidth = 2;
  ctx.beginPath();
  ctx.moveTo(px, py);
  ctx.lineTo(px + fx * 14, py - fz * 14);
  ctx.stroke();
  ctx.fillStyle = '#ff4f5e';
  ctx.beginPath();
  ctx.arc(px, py, 3.8, 0, Math.PI * 2);
  ctx.fill();

  /* Footer telemetry + live 120x clock & weather */
  const wNames = ['CLEAR', 'CLOUDY', 'RAIN', 'STORM', 'SNOW'];
  const h24 = wasm.sim_hour();
  const hh = Math.floor(h24), mm = Math.floor((h24 - hh) * 60);
  const ampm = hh >= 12 ? 'PM' : 'AM';
  const h12 = (hh % 12) || 12;
  const clk = `${String(h12).padStart(2, '0')}:${String(mm).padStart(2, '0')}${ampm}`;
  const wTag = wNames[wasm.sim_weather()] || 'CLEAR';
  const tag = flying ? (sprinting ? 'FLY+' : 'FLY') : (sprinting ? 'RUN' : 'WALK');
  ctx.fillStyle = 'rgba(10, 14, 22, 0.88)';
  ctx.fillRect(x0, y0 + S - 20, S, 20);
  ctx.fillStyle = '#d8e8ff';
  ctx.font = '600 10px monospace';
  ctx.textAlign = 'left';
  ctx.textBaseline = 'middle';
  ctx.fillText(`${tag} ${clk} ${wTag} (${camera.x.toFixed(0)},${camera.z.toFixed(0)})`, x0 + 5, y0 + S - 10);
  ctx.restore();
}

function resetView() {
  if (metricScene) {
    camera = {...metricScene.spawn};
  } else if (selected === 'observatory' || selected === 'observatory_hd') {
    camera = {yaw: 0, pitch: .04, distance: 0, x: 0, y: 1.65, z: -8};
  } else if (selected === 'purdue_hd') {
    camera = {yaw: 0, pitch: .16, distance: 0, x: 0, y: 1.75, z: -42.0};
  } else if (selected === 'sponza') {
    camera = {yaw: -1.57, pitch: .06, distance: 0, x: -8.5, y: 2.95, z: 0};
  } else if (selected === 'taj_mahal_hd') {
    camera = {yaw: 0, pitch: .10, distance: 0, x: 0, y: 2.15, z: -20.0};
  } else if (selected === 'taj_mahal') {
    camera = {yaw: -.34, pitch: -.11, distance: 0, x: -.65, y: .21, z: -1.83};
  } else {
    camera = {yaw: -.65, pitch: -.22, distance: 0, x: -2.0, y: .8, z: -2.6};
  }
  floorY = camera.y;
  velX = 0;
  velY = 0;
  velZ = 0;
  onGround = true;
  jumpsUsed = 0;
  flying = false;
  sprinting = false;
  keysHelp.textContent = 'WASD: walk | 2xW: sprint | Space(1/2/3=fly) | Shift: descend | F: drop | M: map | H: HUD';
  redraw();
}

function draw(time) {
  pending = 0;
  if (!camera) return;
  const start = probe?.record && now();
  const movingHoriz = Math.hypot(velX, velZ) > 0.02;
  const physicsActive = keys.size > 0 || !onGround || movingHoriz;
  if (physicsActive) {
    const seconds = currentTime === undefined ? 0 : Math.min(.05, (time-currentTime)/1000);
    const active = key => Number(keys.has(key));
    look(camera, (active('ArrowLeft')-active('ArrowRight'))*seconds*1.6,
                 (active('ArrowUp')-active('ArrowDown'))*seconds*1.6);
    const fwd = active('w') - active('s');
    const side = active('d') - active('a');
    const flyVert = flying ? (active(' ') - active('Shift')) : 0;
    const maxSpeed = flying ? (sprinting ? FLY_SPRINT_SPEED : FLY_SPEED)
                            : (sprinting ? SPRINT_SPEED : WALK_SPEED);
    if (metricScene) {
      move(camera, fwd, side, seconds, ground, flyVert);
      if (!flying) {
        velY -= GRAVITY * seconds;
        camera.y += velY * seconds;
        if (camera.y <= floorY) {
          camera.y = floorY;
          velY = 0;
          onGround = true;
          jumpsUsed = 0;
        }
      } else if (camera.y <= floorY && flyVert < 0) {
        camera.y = floorY;
        flying = false;
        onGround = true;
        jumpsUsed = 0;
      }
    } else {
      /* True Minecraft horizontal acceleration, air control, and crisp ground friction. */
      const mag = Math.hypot(fwd, side);
      const s = Math.sin(camera.yaw), c = Math.cos(camera.yaw);
      const wishX = mag > 0 ? ((side * c - fwd * s) / mag) * maxSpeed : 0;
      const wishZ = mag > 0 ? ((fwd * c + side * s) / mag) * maxSpeed : 0;
      const blend = Math.min(1, (onGround ? 18.0 : (flying ? 9.0 : 5.5)) * seconds);
      velX += (wishX - velX) * blend;
      velZ += (wishZ - velZ) * blend;
      if (mag === 0 && Math.hypot(velX, velZ) < 0.02) { velX = 0; velZ = 0; }
      const dx = velX * seconds;
      const dz = velZ * seconds;
      let dy = 0;
      if (flying) {
        const wishY = flyVert * maxSpeed * 0.85;
        velY += (wishY - velY) * Math.min(1, 10.0 * seconds);
        dy = velY * seconds;
      } else {
        velY -= GRAVITY * seconds;
        dy = velY * seconds;
      }
      if (dx || dy || dz) {
        const prevY = camera.y;
        wasm.move_player(camera.x, camera.y, camera.z, dx, dy, dz, 0.26, flying ? 0.0 : 0.45);
        camera.x = wasm.moved_x();
        let ny = wasm.moved_y();
        camera.z = wasm.moved_z();
        if (ny < floorY) {
          ny = floorY;
          if (flying && dy < 0) {
            flying = false;
            status.textContent = 'Landed (gravity on)';
          }
          velY = 0;
          onGround = true;
          jumpsUsed = 0;
        } else if (dy < 0 && ny > prevY + dy + 1e-4) {
          /* Touched down onto any solid mesh floor/roof/balcony -> land & restore gravity. */
          if (flying) {
            flying = false;
            status.textContent = 'Landed (gravity on)';
          }
          velY = 0;
          onGround = true;
          jumpsUsed = 0;
        } else if (!flying) {
          if (dy > 0 && ny < prevY + dy - 1e-4) {
            velY = 0;
          } else if (Math.abs(ny - floorY) > 1e-4) {
            onGround = false;
          }
        }
        camera.y = ny;
      }
    }
    currentTime = time;
  } else currentTime = undefined;
  const surface = isCanvasMode(renderMode) ? canvas : view;
  const width = surface.clientWidth || window.innerWidth;
  const height = surface.clientHeight || window.innerHeight;
  if (!width || !height) return;
  const fontFamily = getComputedStyle(view).fontFamily;
  measure.font = `${lineHeight}px ${fontFamily}`;
  const advance = measure.measureText('-').width;
  const {yaw, pitch, distance, x, y, z} = camera;

  if (isCanvasMode(renderMode)) {
    const outLimit = wasm.out_cell_limit();
    measure.font = `600 ${shapedCellPx}px ${fontFamily}`;
    const baseAdvance = measure.measureText('M').width;
    const stride = Math.max(1, Math.sqrt(width * height / (outLimit * baseAdvance * shapedCellPx)));
    const fontPx = Math.max(8, Math.round(shapedCellPx * stride));
    measure.font = `600 ${fontPx}px ${fontFamily}`;
    const cellW = measure.measureText('M').width;
    const cellH = fontPx;
    const cols = Math.max(1, Math.floor(width / cellW));
    const rows = Math.max(1, Math.floor(height / cellH));
    if (cols * rows > outLimit) return;
    lastCols = cols; lastRows = rows;
    const dpr = Math.min(2, window.devicePixelRatio || 1);
    const pw = Math.round(width * dpr), ph = Math.round(height * dpr);
    if (canvas.width !== pw || canvas.height !== ph) {
      canvas.width = pw;
      canvas.height = ph;
    }
    wasm.render_shaped(cols, rows, cellW / cellH, yaw, pitch, distance, x, y, z,
                       timePreset, Number(atmoEnabled), 1, 1,
                       Number(anchorEnabled), (time || performance.now()) * 0.001,
                       Number(taaEnabled), useNeural, stylePos, styleMix,
                       0, presentCodeFor(renderMode), paletteMode, Number(ditherEnabled), weatherMode, Number(giEnabled));
    const buf = wasm.memory.buffer;
    const count = cols * rows;
    const glyphs = new Uint8Array(buf, wasm.glyphs_ptr(), count);
    const fg = new Uint8Array(buf, wasm.fg_ptr(), count * 3);
    const bg = new Uint8Array(buf, wasm.bg_ptr(), count * 3);
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    ctx.fillStyle = '#000';
    ctx.fillRect(0, 0, width, height);
    const ox = Math.floor((width - cols * cellW) * 0.5);
    const oy = Math.floor((height - rows * cellH) * 0.5);

    /* Pass 1: Single GPU blit for ALL cell backgrounds + ALL 2x half-block pixels.
       Stays ~0.15ms even with per-cell Bayer 4x4 dithering (zero fillRect thrash). */
    const subH = rows * 2;
    if (bgW !== cols || bgH !== subH) {
      bgCanvas.width = cols;
      bgCanvas.height = subH;
      bgImg = bgCtx.createImageData(cols, subH);
      bgU32 = new Uint32Array(bgImg.data.buffer);
      bgW = cols;
      bgH = subH;
    }
    for (let r = 0, rowOff = 0, topRow = 0; r < rows; r++, rowOff += cols, topRow += cols * 2) {
      const botRow = topRow + cols;
      for (let c = 0; c < cols; c++) {
        const idx = rowOff + c;
        const j = idx * 3;
        const g0 = glyphs[idx];
        const bgPx = 0xFF000000 | (bg[j + 2] << 16) | (bg[j + 1] << 8) | bg[j];
        if (g0 === 1) {
          bgU32[topRow + c] = 0xFF000000 | (fg[j + 2] << 16) | (fg[j + 1] << 8) | fg[j];
          bgU32[botRow + c] = bgPx;
        } else if (g0 === 2) {
          bgU32[topRow + c] = bgPx;
          bgU32[botRow + c] = 0xFF000000 | (fg[j + 2] << 16) | (fg[j + 1] << 8) | fg[j];
        } else {
          bgU32[topRow + c] = bgPx;
          bgU32[botRow + c] = bgPx;
        }
      }
    }
    bgCtx.putImageData(bgImg, 0, 0);
    ctx.imageSmoothingEnabled = false;
    ctx.drawImage(bgCanvas, ox, oy, cols * cellW, rows * cellH);

    /* Pass 2: Horizontal run-batched monospace ASCII glyphs (half-blocks already drawn above). */
    if (renderMode !== 'pixels2x') {
      ctx.font = `600 ${fontPx}px ${fontFamily}`;
      ctx.textAlign = 'left';
      ctx.textBaseline = 'middle';
      const midY = cellH * 0.52;
      const fgTol = ditherEnabled ? 28 : 0;
      let lastStyle = '';
      for (let r = 0, rowOff = 0; r < rows; r++, rowOff += cols) {
        const py = oy + r * cellH + midY;
        let c = 0;
        while (c < cols) {
          const g0 = glyphs[rowOff + c];
          if (g0 === 32 || g0 === 1 || g0 === 2) { c++; continue; }
          const j = (rowOff + c) * 3;
          const fr = fg[j], fgc = fg[j + 1], fb = fg[j + 2];
          const style = `rgb(${fr},${fgc},${fb})`;
          if (style !== lastStyle) { ctx.fillStyle = style; lastStyle = style; }
          let run = String.fromCharCode(g0);
          let end = c + 1;
          while (end < cols) {
            const g = glyphs[rowOff + end];
            if (g === 32 || g === 1 || g === 2) break;
            const k = (rowOff + end) * 3;
            const dr = fg[k] - fr, dg = fg[k + 1] - fgc, db = fg[k + 2] - fb;
            if ((dr < 0 ? -dr : dr) + (dg < 0 ? -dg : dg) + (db < 0 ? -db : db) > fgTol) break;
            run += String.fromCharCode(g);
            end++;
          }
          ctx.fillText(run, ox + c * cellW, py);
          c = end;
        }
      }
    }
    drawMinimap(width);
    const tNowFps = performance.now();
    const dtMs = tNowFps - lastFpsTime;
    if (dtMs > 0 && dtMs < 500) fpsSmooth = fpsSmooth * 0.88 + (1000 / dtMs) * 0.12;
    lastFpsTime = tNowFps;
    if (telText && tNowFps - lastTelUpdate > 180) {
      lastTelUpdate = tNowFps;
      const wNames = ['Clear', 'Cloudy', 'Rain', 'Storm', 'Snow'];
      const h24 = wasm.sim_hour();
      const hh = Math.floor(h24), mm = Math.floor((h24 - hh) * 60);
      const ampm = hh >= 12 ? 'PM' : 'AM';
      const h12 = (hh % 12) || 12;
      const clk = `${String(h12).padStart(2, '0')}:${String(mm).padStart(2, '0')} ${ampm}`;
      const wTag = wNames[wasm.sim_weather()] || 'Clear';
      let lmStr = '';
      if (selected === 'purdue_hd') {
        let best = PURDUE_LANDMARKS[0], bestD = Infinity;
        for (const lm of PURDUE_LANDMARKS) {
          if (!lm.pin) continue;
          const d = Math.hypot(camera.x - lm.x, camera.z - lm.z);
          if (d < bestD) { bestD = d; best = lm; }
        }
        lmStr = ` · ${best.name} ${Math.round(bestD)}m`;
      }
      const modeTag = flying ? 'FLY' : (sprinting ? 'RUN' : 'WALK');
      telText.textContent = `${clk} ${wTag}${lmStr} · ${modeTag} · ${Math.round(fpsSmooth)} fps`;
    }
    const liveAnim = !probe && (timePreset === 3 || weatherMode !== 0);
    if (keys.size || !onGround || Math.hypot(velX, velZ) > 0.02 || liveAnim) redraw();
    return;
  }

  const stride = Math.max(1, Math.sqrt(width * height * samplesX * samplesY /
                                      (wasm.cell_limit() * advance * lineHeight)));
  const cols = probe ? 120 : Math.max(1, Math.floor(width / (advance * stride)));
  const rows = probe ? 40 : Math.max(1, Math.floor(height / (lineHeight * stride)));
  const sw = cols * samplesX, sh = rows * samplesY, count = sw * sh;
  if (count > wasm.cell_limit()) return;
  const size = `${lineHeight * stride}px`;
  if (view.style.fontSize !== size) view.style.fontSize = size;
  const submitted = probe?.record && now();
  wasm.render(sw, sh, advance * samplesY / (lineHeight * samplesX), yaw, pitch, distance, x, y, z);
  const rasterized = probe?.record && now();
  const buffer = wasm.memory.buffer;
  const frame = contours(new Float64Array(buffer, wasm.depth_ptr(), count),
                         new Uint32Array(buffer, wasm.face_ptr(), count), cols, rows, floor);
  const contoured = probe?.record && now();
  const changed = view.textContent !== frame;
  if (changed) view.textContent = frame;
  if (probe && changed && probe.firstFrameMs === undefined) probe.firstFrameMs = now();
  if (probe?.record) probe.record({
    preparationMs: submitted - start, rasterMs: rasterized - submitted,
    contourMs: contoured - rasterized, assignmentMs: now() - contoured,
    triangles: wasm.triangle_count(), samples: count, changed,
  });
  if (keys.size || !onGround || Math.hypot(velX, velZ) > 0.02) redraw();
}

function redraw() { if (!pending) pending = requestAnimationFrame(draw); }

async function choose(name, localFile) {
  const id = ++request;
  try {
    const start = probe && now();
    let source = localFile;
    let nextMetricScene, manifestPath;
    let meshPath = `scenes/${name}.obj`;
    if (!source && name === 'purdue') {
      manifestPath = 'scenes/purdue/scene.json';
      const manifest = await fetch(manifestPath);
      if (!manifest.ok) throw new Error(`Scene manifest HTTP ${manifest.status}`);
      nextMetricScene = metricWalk(await manifest.json());
      meshPath = `scenes/purdue/${nextMetricScene.mesh}`;
    }
    if (!source) {
      source = await fetch(meshPath);
      if (!source.ok) throw new Error(`Scene HTTP ${source.status}`);
    } else if (source.size > wasm.input_limit()) throw new Error('OBJ exceeds 24 MiB');
    const bytes = new Uint8Array(await source.arrayBuffer());
    if (id !== request) return;
    const fetched = probe && now();
    const worldCoordinates = !localFile && (nextMetricScene !== undefined || name === 'observatory' || name === 'observatory_hd' || name === 'taj_mahal' || name === 'taj_mahal_hd' || name === 'sponza' || name === 'purdue_hd');
    loadMesh(wasm, bytes, worldCoordinates);
    bakeMinimap();
    const parsed = probe && now();
    floor = name === 'observatory' ? observatoryFloor(wasm) : null;
    selected = name;
    metricScene = nextMetricScene;
    ground = metricScene?.ground ?? (name === 'observatory' ? observatoryGround : null);
    keys.clear();
    currentTime = undefined;
    if (probe) probe.asset = {
      fetchMs: fetched - start, parseMs: parsed - fetched, prepareMs: now() - parsed,
      sourceBytes: bytes.length, liveBytes: wasm.live_bytes(), stagingInputBytes: bytes.length,
      meshPath, manifestPath,
      reservedWasmPages: wasm.memory.buffer.byteLength / 65536,
    };
    scene.value = name;
    const label = scene.selectedOptions[0]?.text ?? name;
    document.title = `ttyworld / ${label}`;
    resetView();
    status.textContent = localFile ? `Loaded ${localFile.name}` : `Viewing ${label}`;
  } catch (error) {
    if (id !== request) return;
    scene.value = selected;
    status.textContent = error.message;
    if (probe) probe.failure = error.message;
  }
}

try {
  wasm = await openRenderer();
  scene.addEventListener('change', () => choose(scene.value));
  modeSelect.addEventListener('change', () => {
    renderMode = modeSelect.value;
    syncSurface();
    redraw();
  });
  densitySelect?.addEventListener('change', () => {
    shapedCellPx = Number(densitySelect.value) || 10;
    redraw();
  });
  presetSelect?.addEventListener('change', () => {
    timePreset = Number(presetSelect.value);
    redraw();
  });
  weatherSelect?.addEventListener('change', () => {
    weatherMode = Number(weatherSelect.value);
    redraw();
  });
  paletteSelect?.addEventListener('change', () => {
    paletteMode = Number(paletteSelect.value) || 0;
    redraw();
  });
  ditherCheck?.addEventListener('change', () => {
    ditherEnabled = ditherCheck.checked;
    redraw();
  });
  atmoCheck?.addEventListener('change', () => {
    atmoEnabled = atmoCheck.checked;
    redraw();
  });
  giCheck?.addEventListener('change', () => {
    giEnabled = giCheck.checked;
    redraw();
  });
  anchorCheck?.addEventListener('change', () => {
    anchorEnabled = anchorCheck.checked;
    redraw();
  });
  taaCheck?.addEventListener('change', () => {
    taaEnabled = taaCheck.checked;
    redraw();
  });
  codecSelect?.addEventListener('change', () => {
    useNeural = Number(codecSelect.value) || 0;
    redraw();
  });
  styleSlider?.addEventListener('input', () => {
    stylePos = Number(styleSlider.value) || 0;
    if (styleMix === 0 && styleMixSlider) {
      styleMix = 0.7;
      styleMixSlider.value = '0.7';
    }
    redraw();
  });
  styleMixSlider?.addEventListener('input', () => {
    styleMix = Number(styleMixSlider.value) || 0;
    redraw();
  });
  vibeSelect?.addEventListener('change', async () => {
    const v = vibeSelect.value;
    if (!v) {
      wasm.clear_preset();
      redraw();
      return;
    }
    try {
      const res = await fetch(`presets/${v}.json`);
      if (!res.ok) throw new Error(`Preset HTTP ${res.status}`);
      const bytes = new Uint8Array(await res.arrayBuffer());
      new Uint8Array(wasm.memory.buffer, wasm.input_ptr(), bytes.length).set(bytes);
      if (!wasm.load_preset(bytes.length)) throw new Error('Invalid preset JSON');
      status.textContent = `Applied vibe: ${vibeSelect.selectedOptions[0].text}`;
      redraw();
    } catch (err) {
      status.textContent = err.message;
    }
  });
  file.addEventListener('change', () => {
    if (file.files.length) choose('local', file.files[0]);
    file.value = '';
  });
  document.querySelector('#reset').addEventListener('click', resetView);
  const toggleHudFn = () => { hud.hidden = !hud.hidden; };
  toggleHudBtn?.addEventListener('click', toggleHudFn);
  closeHudBtn?.addEventListener('click', toggleHudFn);

  function teleportTo(id) {
    const lm = PURDUE_LANDMARKS.find(l => l.id === id);
    if (!lm || !camera) return;
    if (selected !== 'purdue_hd') return;
    camera.x = lm.tx; camera.y = lm.ty; camera.z = lm.tz;
    camera.yaw = lm.yaw; camera.pitch = lm.pitch;
    velX = 0; velY = 0; velZ = 0;
    flying = lm.fly;
    onGround = !lm.fly;
    jumpsUsed = lm.fly ? 3 : 0;
    status.textContent = `Teleported to ${lm.name}`;
    redraw();
  }
  teleportSelect?.addEventListener('change', () => {
    if (teleportSelect.value) {
      teleportTo(teleportSelect.value);
      teleportSelect.value = '';
    }
  });

  function saveScreenshot() {
    if (!isCanvasMode(renderMode)) return;
    const a = document.createElement('a');
    a.download = `ttyworld_${selected}_${Date.now()}.png`;
    a.href = canvas.toDataURL('image/png');
    a.click();
    status.textContent = 'Saved PNG screenshot';
  }
  async function copyAsciiArt() {
    if (!wasm || !lastCols || !lastRows) return;
    const glyphs = new Uint8Array(wasm.memory.buffer, wasm.glyphs_ptr(), lastCols * lastRows);
    const lines = [];
    for (let r = 0; r < lastRows; r++) {
      let s = '';
      for (let c = 0; c < lastCols; c++) {
        const g = glyphs[r * lastCols + c];
        s += g === 1 ? '▀' : (g === 2 ? '▄' : String.fromCharCode(g));
      }
      lines.push(s);
    }
    try {
      await navigator.clipboard.writeText(lines.join('\n'));
      status.textContent = `Copied ${lastCols}x${lastRows} ASCII art to clipboard`;
    } catch {
      status.textContent = 'Clipboard permission denied';
    }
  }
  shotBtn?.addEventListener('click', saveScreenshot);
  copyAsciiBtn?.addEventListener('click', copyAsciiArt);

  function toggleMouseLook() {
    if (document.pointerLockElement) {
      document.exitPointerLock?.();
    } else {
      (isCanvasMode(renderMode) ? canvas : view).requestPointerLock?.();
    }
  }
  mouseLookBtn?.addEventListener('click', toggleMouseLook);
  document.addEventListener('pointerlockchange', () => {
    const locked = Boolean(document.pointerLockElement);
    crosshair?.classList.toggle('active', locked);
    if (mouseLookBtn) mouseLookBtn.textContent = locked ? 'Unlock (Esc)' : 'Mouse Look';
  });
  document.addEventListener('mousemove', event => {
    if (!camera || !document.pointerLockElement) return;
    look(camera, -event.movementX * 0.0028, -event.movementY * 0.0028);
    redraw();
  });

  window.addEventListener('keydown', event => {
    const key = event.key.length === 1 ? event.key.toLowerCase() : event.key;
    if (key === 'h' && !event.ctrlKey && !event.altKey && !event.metaKey) {
      toggleHudFn();
      return;
    }
    if (key === 'c' && !event.ctrlKey && !event.altKey && !event.metaKey) {
      toggleMouseLook();
      return;
    }
    if (key === 'k' && !event.ctrlKey && !event.altKey && !event.metaKey) {
      if (event.shiftKey) copyAsciiArt();
      else saveScreenshot();
      return;
    }
    if (key === 'm' && !event.ctrlKey && !event.altKey && !event.metaKey) {
      mapOpen = !mapOpen;
      redraw();
      return;
    }
    if (key === 'f' && !event.ctrlKey && !event.altKey && !event.metaKey) {
      if (flying) {
        flying = false;
        onGround = false;
        velY = 0;
        status.textContent = 'Walking mode (gravity on)';
        redraw();
      }
      return;
    }
    if (keybar && !keybar.classList.contains('faded') && commands.has(key)) {
      keybar.classList.add('faded');
    }
    if (!commands.has(key) || event.ctrlKey || event.altKey || event.metaKey) return;
    if (document.activeElement && document.activeElement !== document.body &&
        document.activeElement !== view && document.activeElement !== canvas) {
      document.activeElement.blur();
    }
    event.preventDefault();
    if (key === 'w' && !event.repeat) {
      const tNow = performance.now();
      if (tNow - lastWTap < 280) sprinting = true;
      lastWTap = tNow;
    }
    if (key === ' ' && !event.repeat && !flying) {
      if (onGround) {
        velY = JUMP_VEL_1;
        onGround = false;
        jumpsUsed = 1;
      } else if (jumpsUsed === 1) {
        velY = JUMP_VEL_2;
        jumpsUsed = 2;
      } else {
        flying = true;
        velY = 0;
        jumpsUsed = 3;
        status.textContent = 'Flight mode ON (Space: up, Shift: down, F: drop)';
      }
    }
    if (!keys.size && onGround) currentTime = undefined;
    keys.add(key);
    redraw();
  });
  window.addEventListener('keyup', event => {
    const key = event.key.length === 1 ? event.key.toLowerCase() : event.key;
    if (key === 'w') sprinting = false;
    keys.delete(key);
  });
  window.addEventListener('blur', () => { keys.clear(); sprinting = false; });
  for (const el of [view, canvas]) {
    el.addEventListener('pointerdown', event => {
      if (pointer || event.button !== 0) return;
      el.focus();
      el.setPointerCapture(event.pointerId);
      pointer = {id: event.pointerId, x: event.clientX, y: event.clientY};
    });
    el.addEventListener('pointermove', event => {
      if (!camera || pointer?.id !== event.pointerId) return;
      look(camera, (pointer.x-event.clientX)*.005, (pointer.y-event.clientY)*.005);
      pointer.x = event.clientX;
      pointer.y = event.clientY;
      redraw();
    });
    el.addEventListener('lostpointercapture', () => { pointer = undefined; });
  }
  const initial = new URLSearchParams(location.search).get('scene') || 'purdue_hd';
  await choose(probe?.scene ?? initial);
  if (!probe) (isCanvasMode(renderMode) ? canvas : view).focus({preventScroll: true});
  if (probe) probe.draw = pose => {
    cancelAnimationFrame(pending);
    camera = {...pose};
    draw(0);
    return view.textContent;
  };
  const ro = new ResizeObserver(redraw);
  ro.observe(view);
  ro.observe(canvas);
} catch (error) {
  if (probe) probe.failure = error.message;
  status.textContent = error.message;
  if (telText) telText.textContent = `Error: ${error.message}`;
}
