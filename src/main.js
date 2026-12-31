import './style.css';
import {
  WebGLRenderer, Scene, PerspectiveCamera, Color, Fog, Mesh, SphereGeometry, ShaderMaterial, InstancedMesh, Object3D,
  PMREMGenerator, BackSide, NeutralToneMapping, Vector3,
} from 'three';
import { RoomEnvironment } from 'three/examples/jsm/environments/RoomEnvironment.js';
import { MAPS, SIZE, CELL, rng } from './maps.js';
import { buildWorld } from './world.js';
import { palm, makeImpostor } from './models.js';
import { createGame } from './game.js';
import { createFx } from './fx.js';
import { createAudio } from './audio.js';
import { createHud } from './hud.js';
import { createInput } from './input.js';

const $ = (s) => document.querySelector(s);
const canvas = $('#game');
const renderer = new WebGLRenderer({ canvas, antialias: true, powerPreference: 'high-performance' });
renderer.toneMapping = NeutralToneMapping;
renderer.info.autoReset = false;
const camera = new PerspectiveCamera(75, 1, .08, 400), viewCamera = new PerspectiveCamera(58, 1, .02, 5);

const settings = { sensitivity: 1.2, fov: 75, volume: .8, assist: true, autoFire: false, autoStrafe: true, perf: false, quality: 'high' };
try { Object.assign(settings, JSON.parse(localStorage.getItem('settings'))); } catch { /* storage unavailable */ }
const save = () => { try { localStorage.setItem('settings', JSON.stringify(settings)); } catch { /* storage unavailable */ } };

let session = null, paused = false, audio = null, input = null;
const env = new PMREMGenerator(renderer).fromScene(new RoomEnvironment(), .04).texture;
const hud = createHud(() => { paused = true; document.exitPointerLock?.(); });

function resize() {
  renderer.setPixelRatio(Math.min(devicePixelRatio, settings.quality === 'high' ? 1.75 : 1));
  renderer.setSize(innerWidth, innerHeight, false);
  camera.aspect = viewCamera.aspect = innerWidth / innerHeight;
  camera.updateProjectionMatrix(); viewCamera.updateProjectionMatrix();
}
addEventListener('resize', resize);

function sky(theme) {
  const sunDir = new Vector3(...theme.sunDir).normalize();
  const mesh = new Mesh(new SphereGeometry(300, 32, 16), new ShaderMaterial({
    side: BackSide, depthWrite: false, fog: false,
    uniforms: { top: { value: new Color(theme.sky[0]) }, low: { value: new Color(theme.sky[1]) }, sunDir: { value: sunDir } },
    vertexShader: 'varying vec3 d; void main(){ d = normalize(position); gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.0); }',
    // gradient, sun disc and procedural clouds
    fragmentShader: `uniform vec3 top, low, sunDir; varying vec3 d;
      float h(vec2 p){ return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
      float n(vec2 p){ vec2 i = floor(p), f = fract(p); f = f*f*(3.0-2.0*f);
        return mix(mix(h(i), h(i+vec2(1,0)), f.x), mix(h(i+vec2(0,1)), h(i+vec2(1,1)), f.x), f.y); }
      void main(){
        vec3 v = normalize(d);
        vec3 c = mix(low, top, pow(clamp(v.y, 0.0, 1.0), 0.6));
        vec2 p = v.xz / (v.y + 0.25) * 2.2;
        float cl = n(p) * 0.55 + n(p * 2.3) * 0.3 + n(p * 5.1) * 0.15;
        c = mix(c, vec3(1.0, 0.97, 0.93), smoothstep(0.52, 0.8, cl) * clamp(v.y * 5.0, 0.0, 1.0) * 0.8);
        float s = max(dot(v, sunDir), 0.0);
        c += vec3(1.0, 0.82, 0.55) * (pow(s, 900.0) * 3.0 + pow(s, 8.0) * 0.18);
        gl_FragColor = vec4(c, 1.0);
        #include <colorspace_fragment>
      }`,
  }));
  mesh.renderOrder = -1;
  return mesh;
}

// Trees ring the outside of the map, drawn as billboard impostors.
function skyline(map) {
  const imp = makeImpostor(renderer, palm(map.theme.tree), { width: 6, height: 10, views: 1, res: 256 });
  const r = rng(map.seed + 1), edge = SIZE * CELL, spots = [];
  for (let k = 0; k < 64; k++) {
    const along = r() * (edge + 16) - 8, out = 3 + r() * 14, side = k % 4;
    spots.push({ x: side < 2 ? along : side === 2 ? -out : edge + out, z: side >= 2 ? along : side === 0 ? -out : edge + out, s: .8 + r() * .6 });
  }
  const mesh = new InstancedMesh(imp.geometry(), imp.material, spots.length), o = new Object3D();
  mesh.frustumCulled = false;
  let lastX = 1e9, lastZ = 1e9;
  return {
    mesh,
    update(cam) {
      if (Math.hypot(cam.x - lastX, cam.z - lastZ) < 1) return;
      lastX = cam.x; lastZ = cam.z;
      spots.forEach((p, i) => {
        o.position.set(p.x, 0, p.z);
        o.rotation.y = Math.atan2(cam.x - p.x, cam.z - p.z);
        o.scale.setScalar(p.s);
        o.updateMatrix();
        mesh.setMatrixAt(i, o.matrix);
      });
      mesh.instanceMatrix.needsUpdate = true;
    },
    dispose() { imp.target.dispose(); imp.material.dispose(); },
  };
}

function start() {
  const map = MAPS[document.querySelector('[name=map]:checked').value];
  settings.quality = $('#quality').value;
  save();
  $('#menu').hidden = true;
  $('#loading').hidden = false;
  audio ??= createAudio();
  audio.resume(); audio.volume(settings.volume);
  input ??= createInput(canvas);
  globalThis.screen.orientation?.lock?.('landscape').catch(() => {});
  if (!globalThis.Capacitor && matchMedia('(pointer: coarse)').matches) document.documentElement.requestFullscreen?.().catch(() => {});
  // Let the loading screen paint before the (synchronous) bake.
  setTimeout(() => {
    resize();
    const scene = new Scene();
    scene.userData.env = env;
    scene.fog = new Fog(map.theme.fog, 35, 150);
    const world = buildWorld(map, settings.quality), trees = skyline(map), dome = sky(map.theme), fx = createFx(scene);
    scene.add(dome, world.group, trees.mesh);
    hud.reset();
    const game = createGame({ map, world, renderer, scene, camera, fx, audio, hud, settings, side: $('#side').value, level: $('#level').value });
    hud.onBuy(game.buy);
    input.reset();
    session = { scene, world, game, fx, trees, dome };
    globalThis.__session = session; // used by the automated smoke test
    paused = false;
    $('#loading').hidden = true;
    $('#hud').hidden = false;
  }, 50);
}

function quit() {
  if (session) {
    session.game.dispose(); session.world.dispose(); session.trees.dispose();
    session = null;
    renderer.clear();
  }
  $('#hud').hidden = $('#settings').hidden = $('#finish').hidden = $('#buy').hidden = $('#board').hidden = true;
  $('#menu').hidden = false;
  document.exitPointerLock?.();
}

function showSettings(inGame) {
  paused = inGame;
  $('#settings').hidden = false;
  $('#menu').hidden = true;
  $('#quit').hidden = !inGame;
  $('#settingsTitle').textContent = inGame ? 'Paused' : 'Settings';
  document.exitPointerLock?.();
}

$('#maps').append(...Object.entries(MAPS).map(([id, m], i) => {
  const label = document.createElement('label'), radio = document.createElement('input'), blurb = document.createElement('small');
  Object.assign(radio, { type: 'radio', name: 'map', value: id, checked: i === 0 });
  blurb.textContent = m.blurb;
  label.append(radio, m.name, blurb);
  return label;
}));
$('#quality').value = settings.quality;
for (const el of document.querySelectorAll('[data-set]')) {
  const key = el.dataset.set, box = el.type === 'checkbox';
  el[box ? 'checked' : 'value'] = settings[key];
  el.oninput = () => { settings[key] = box ? el.checked : +el.value; audio?.volume(settings.volume); save(); };
}
$('#play').onclick = start;
$('#again').onclick = quit;
$('#quit').onclick = quit;
$('#settingsBtn').onclick = () => showSettings(false);
$('#pauseBtn').onclick = () => showSettings(true);
$('#back').onclick = () => {
  $('#settings').hidden = true;
  if (session) paused = false; else $('#menu').hidden = false;
};
addEventListener('keydown', (e) => { if (e.code === 'Escape' && session) showSettings(true); });
document.addEventListener('visibilitychange', () => { if (document.hidden && session && !paused) showSettings(true); });

let last = performance.now(), frames = 0, since = 0;
renderer.setAnimationLoop((now) => {
  const dt = Math.min(.05, Math.max(0, (now - last) / 1000));
  since += (now - last) / 1000;
  last = now;
  if (!session || paused) return;
  const { scene, world, game, fx, trees, dome } = session;
  game.update(input.read(), dt);
  hud.fade(dt);
  fx.update(dt);
  world.update(camera.position);
  trees.update(camera.position);
  dome.position.copy(camera.position);
  renderer.info.reset();
  renderer.autoClear = true;
  renderer.render(scene, camera);
  if (game.showView) { // weapon drawn on top so it never clips into walls
    renderer.autoClear = false;
    renderer.clearDepth();
    renderer.render(game.viewScene, viewCamera);
  }
  frames++;
  if (since > .5) {
    $('#perf').textContent = settings.perf ? `${Math.round(frames / since)} fps\n${renderer.info.render.calls} draws\n${(renderer.info.render.triangles / 1000).toFixed(0)}k tris` : '';
    frames = 0; since = 0;
  }
});
