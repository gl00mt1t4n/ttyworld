import {look, metricWalk, move, observatoryGround} from './walk.mjs';
import {contours, observatoryFloor, samplesX, samplesY} from './contours.mjs';

const view = document.querySelector('#view');
const hud = document.querySelector('.hud');
const measure = document.createElement('canvas').getContext('2d');
const scene = document.querySelector('#scene');
const file = document.querySelector('#file');
const status = document.querySelector('#status');
const keysHelp = document.querySelector('#keys');
const lineHeight = 16;
let floor;

const probe = globalThis.glyphscapeProbe;
const now = () => performance.now();

async function openRenderer() {
  const start = probe && now();
  const response = await fetch(new URL('glyphscape.wasm', import.meta.url));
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
  if (bytes.length > wasm.input_limit()) throw new Error('OBJ exceeds 1 MiB');
  new Uint8Array(wasm.memory.buffer, wasm.input_ptr(), bytes.length).set(bytes);
  const line = wasm.load(bytes.length, Number(builtIn));
  if (line) throw new Error(`Invalid or unsupported OBJ at line ${line}`);
}

let wasm, selected = 'taj_mahal', request = 0, pending = 0;
let camera, currentTime, pointer;
let metricScene, ground;
const keys = new Set(), commands = new Set(['w','a','s','d','ArrowLeft','ArrowRight','ArrowUp','ArrowDown']);

function resetView() {
  if (metricScene) {
    camera = {...metricScene.spawn};
  } else if (selected === 'observatory') {
    camera = {yaw: 0, pitch: .04, distance: 0, x: 0, y: 1.65, z: -8};
  } else if (selected === 'taj_mahal') {
    camera = {yaw: -.34, pitch: -.11, distance: 1.95, x: 0, y: 0, z: 0};
  } else {
    camera = {yaw: -.65, pitch: -.3, distance: 3.4, x: 0, y: 0, z: 0};
  }
  keysHelp.textContent = ground
    ? 'Focus the view. Walk with WASD. Look with arrows or drag. Press H for HUD.'
    : 'Focus the view. Orbit with A/D, arrows, or drag. Zoom with W / S. Press H for HUD.';
  redraw();
}

function draw(time) {
  pending = 0;
  if (!camera) return;
  const start = probe?.record && now();
  if (keys.size) {
    const seconds = currentTime === undefined ? 0 : Math.min(.05, (time-currentTime)/1000);
    const active = key => Number(keys.has(key));
    look(camera, (active('ArrowLeft')-active('ArrowRight'))*seconds*1.6,
                 (active('ArrowUp')-active('ArrowDown'))*seconds*1.6);
    move(camera, active('w')-active('s'), active('d')-active('a'), seconds, ground);
    currentTime = time;
  } else currentTime = undefined;
  const width = view.clientWidth, height = view.clientHeight;
  if (!width || !height) return;
  measure.font = `${lineHeight}px ${getComputedStyle(view).fontFamily}`;
  const advance = measure.measureText('-').width;
  const stride = Math.max(1, Math.sqrt(width * height * samplesX * samplesY /
                                      (wasm.cell_limit() * advance * lineHeight)));
  const cols = probe ? 120 : Math.max(1, Math.floor(width / (advance * stride)));
  const rows = probe ? 40 : Math.max(1, Math.floor(height / (lineHeight * stride)));
  const sw = cols * samplesX, sh = rows * samplesY, count = sw * sh;
  if (count > wasm.cell_limit()) return;
  const size = `${lineHeight * stride}px`;
  if (view.style.fontSize !== size) view.style.fontSize = size;
  const {yaw, pitch, distance, x, y, z} = camera;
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
  if (keys.size) redraw();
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
    } else if (source.size > wasm.input_limit()) throw new Error('OBJ exceeds 1 MiB');
    const bytes = new Uint8Array(await source.arrayBuffer());
    if (id !== request) return;
    const fetched = probe && now();
    const worldCoordinates = !localFile && (nextMetricScene !== undefined || name === 'observatory' || name === 'taj_mahal');
    loadMesh(wasm, bytes, worldCoordinates);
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
    document.title = `Glyphscape / ${scene.selectedOptions[0].text}`;
    resetView();
    status.textContent = localFile ? `Loaded ${localFile.name}` : `Viewing ${scene.selectedOptions[0].text}`;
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
  file.addEventListener('change', () => {
    if (file.files.length) choose('local', file.files[0]);
    file.value = '';
  });
  document.querySelector('#reset').addEventListener('click', resetView);
  window.addEventListener('keydown', event => {
    if (event.key.toLowerCase() === 'h' && !event.ctrlKey && !event.altKey && !event.metaKey)
      hud.hidden = !hud.hidden;
  });
  view.addEventListener('keydown', event => {
    const key = event.key.length === 1 ? event.key.toLowerCase() : event.key;
    if (!commands.has(key) || event.ctrlKey || event.altKey || event.metaKey) return;
    event.preventDefault();
    if (!keys.size) currentTime = undefined;
    keys.add(key);
    redraw();
  });
  view.addEventListener('keyup', event => keys.delete(event.key.length === 1 ? event.key.toLowerCase() : event.key));
  view.addEventListener('blur', () => keys.clear());
  view.addEventListener('pointerdown', event => {
    if (pointer || event.button !== 0) return;
    view.focus();
    view.setPointerCapture(event.pointerId);
    pointer = {id: event.pointerId, x: event.clientX, y: event.clientY};
  });
  view.addEventListener('pointermove', event => {
    if (!camera || pointer?.id !== event.pointerId) return;
    look(camera, (pointer.x-event.clientX)*.005, (pointer.y-event.clientY)*.005);
    pointer.x = event.clientX;
    pointer.y = event.clientY;
    redraw();
  });
  view.addEventListener('lostpointercapture', () => { pointer = undefined; });
  const initial = new URLSearchParams(location.search).get('scene') === 'purdue' ? 'purdue' : 'taj_mahal';
  await choose(probe?.scene ?? initial);
  if (!probe && selected === 'purdue') view.focus({preventScroll: true});
  if (probe) probe.draw = pose => {
    cancelAnimationFrame(pending);
    camera = {...pose};
    draw(0);
    return view.textContent;
  };
  new ResizeObserver(redraw).observe(view);
} catch (error) {
  if (probe) probe.failure = error.message;
  status.textContent = error.message;
}
