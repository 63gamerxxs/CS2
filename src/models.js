// All models are built in code: detailed viewmodel guns and arms, rigged soldiers, palms and billboard impostors.
import {
  Group, Mesh, LOD, BoxGeometry, CylinderGeometry, SphereGeometry, CapsuleGeometry, TorusGeometry, ExtrudeGeometry, PlaneGeometry,
  Shape, Vector3, Color, BufferAttribute, MeshStandardMaterial, MeshLambertMaterial, MeshBasicMaterial, CanvasTexture,
  WebGLRenderTarget, OrthographicCamera, Scene, HemisphereLight, DirectionalLight, SRGBColorSpace, RepeatWrapping, DoubleSide,
} from 'three';
import { mergeGeometries } from 'three/examples/jsm/utils/BufferGeometryUtils.js';
import { rng } from './maps.js';

function canvasTex(draw, size = 512, color = true) {
  const c = document.createElement('canvas');
  c.width = c.height = size;
  draw(c.getContext('2d'), size, rng(size + 3));
  const t = new CanvasTexture(c);
  t.wrapS = t.wrapT = RepeatWrapping;
  if (color) t.colorSpace = SRGBColorSpace;
  t.anisotropy = 8;
  return t;
}
const speckle = (base, amount, scratches = 0) => canvasTex((ctx, s, r) => {
  ctx.fillStyle = base; ctx.fillRect(0, 0, s, s);
  for (let i = 0; i < 9000; i++) {
    ctx.fillStyle = `rgba(${r() < .5 ? '0,0,0' : '255,255,255'},${r() * amount})`;
    ctx.fillRect(r() * s, r() * s, 1 + r() * 2, 1 + r() * 2);
  }
  ctx.strokeStyle = 'rgba(255,255,255,.25)';
  for (let i = 0; i < scratches; i++) {
    const x = r() * s, y = r() * s;
    ctx.beginPath(); ctx.moveTo(x, y); ctx.lineTo(x + r() * 30 - 15, y + r() * 8 - 4); ctx.stroke();
  }
});

let mats;
function materials() {
  if (mats) return mats;
  const std = (o) => new MeshStandardMaterial(o);
  const wood = canvasTex((ctx, s, r) => {
    ctx.fillStyle = '#8a4a1e'; ctx.fillRect(0, 0, s, s);
    for (let i = 0; i < 260; i++) {
      ctx.strokeStyle = `rgba(${r() < .7 ? '50,20,5' : '210,140,70'},${.15 + r() * .35})`;
      ctx.lineWidth = .5 + r() * 3;
      const y = r() * s;
      ctx.beginPath(); ctx.moveTo(0, y); ctx.bezierCurveTo(s * .3, y + r() * 30 - 15, s * .6, y + r() * 30 - 15, s, y); ctx.stroke();
    }
  });
  wood.repeat.set(3, 3);
  const metalTex = speckle('#8d9096', .16, 90), polyTex = speckle('#ffffff', .12);
  metalTex.repeat.set(4, 4); polyTex.repeat.set(6, 6);
  mats = {
    steel: std({ map: metalTex, color: 0x6a6d74, metalness: .85, roughness: .34 }),
    black: std({ map: polyTex, color: 0x1b1c1f, metalness: .25, roughness: .55 }),
    wood: std({ map: wood, metalness: .05, roughness: .42 }),
    tan: std({ map: polyTex, color: 0x8b7752, metalness: .15, roughness: .6 }),
    green: std({ map: polyTex, color: 0x46533a, metalness: .2, roughness: .55 }),
    brass: std({ color: 0xc9a24a, metalness: .9, roughness: .3 }),
    glass: std({ color: 0x1d4a66, metalness: .9, roughness: .08 }),
    glove: std({ map: polyTex, color: 0x26282b, roughness: .85 }),
    skin: std({ map: polyTex, color: 0xb98263, roughness: .7 }),
    T: std({ map: polyTex, color: 0x8a7448, roughness: .9 }),
    CT: std({ map: polyTex, color: 0x27374f, roughness: .9 }),
  };
  return mats;
}

// ---- primitives -------------------------------------------------------------
// Side profile in (forward, up) metres, extruded to `width` with a small chamfer.
function profile(points, width, bevel = .004) {
  const s = new Shape();
  points.forEach(([f, u], i) => (i ? s.lineTo(f, u) : s.moveTo(f, u)));
  const g = new ExtrudeGeometry(s, { depth: width - bevel * 2, bevelThickness: bevel, bevelSize: bevel, bevelOffset: -bevel, bevelSegments: 2, curveSegments: 8 });
  g.translate(0, 0, -(width - bevel * 2) / 2);
  g.rotateY(Math.PI / 2); // forward becomes -Z
  return g;
}
const boxAt = (w, h, d, x, y, z) => new BoxGeometry(w, h, d).translate(x, y, z);
const tube = (radius, len, x, y, f, seg = 16) => new CylinderGeometry(radius, radius, len, seg).rotateX(Math.PI / 2).translate(x, y, -f);

/** Merge [material, geometry] pairs into one mesh per material (fewer draw calls). */
function batched(list) {
  const m = materials(), byMat = {};
  for (const [name, g] of list) (byMat[name] ??= []).push(g.index ? g.toNonIndexed() : g);
  const group = new Group();
  for (const [name, geos] of Object.entries(byMat)) group.add(new Mesh(mergeGeometries(geos), m[name]));
  return group;
}

const rail = (f0, f1, u) => Array.from({ length: Math.round((f1 - f0) / .022) }, (_, i) => ['black', boxAt(.026, .008, .012, 0, u, -(f0 + i * .022))]);
const screws = (pts, halfW) => pts.flatMap(([f, u]) => [-1, 1].map((s) => ['black', new CylinderGeometry(.006, .006, .004, 8).rotateZ(Math.PI / 2).translate(s * halfW, u, -f)]));
const trigger = (f) => [['black', new TorusGeometry(.032, .0045, 6, 14, Math.PI).rotateY(Math.PI / 2).rotateZ(Math.PI).translate(0, -.035, -f)], ['steel', profile([[f, -.005], [f + .008, -.005], [f - .006, -.048], [f - .012, -.046]], .006, .001)]];

// Each gun: body / mag / bolt part lists, muzzle distance and hand positions (forward, up).
const GUNS = {
  vk47: () => ({
    body: [
      ['steel', profile([[-.06, -.01], [.26, -.01], [.26, .05], [.2, .062], [-.03, .062], [-.06, .04]], .044)],
      ['steel', profile([[-.05, .055], [.16, .055], [.15, .082], [-.035, .08]], .036, .012)],
      ['wood', profile([[-.06, .045], [-.33, .012], [-.34, -.095], [-.3, -.1], [-.17, -.035], [-.06, -.012]], .034, .009)],
      ['black', profile([[-.34, .015], [-.355, .012], [-.356, -.096], [-.34, -.098]], .036)],
      ['wood', profile([[.262, -.008], [.45, -.004], [.45, .035], [.262, .04]], .05, .012)],
      ['wood', profile([[.27, .048], [.43, .045], [.43, .072], [.27, .076]], .036, .012)],
      ['black', profile([[-.01, -.008], [.038, -.008], [.008, -.118], [-.042, -.108]], .03, .008)],
      ['steel', tube(.011, .24, 0, .022, .56)], ['steel', tube(.008, .22, 0, .056, .54)],
      ['black', tube(.016, .05, 0, .022, .69)], ['black', boxAt(.014, .075, .018, 0, .065, -.64)],
      ['black', boxAt(.028, .022, .02, 0, .092, -.22)], ['steel', boxAt(.003, .03, .09, .024, .025, -.11)],
      ...trigger(.075), ...screws([[0, .01], [.11, .012], [.22, .02]], .023),
    ],
    mag: [
      ['steel', profile([[.105, -.01], [.175, -.01], [.19, -.09], [.228, -.165], [.268, -.215], [.21, -.245], [.168, -.19], [.128, -.105]], .028, .006)],
      ['black', profile([[.13, -.02], [.14, -.02], [.205, -.2], [.195, -.205]], .032, .001)],
    ],
    bolt: [['steel', boxAt(.028, .012, .012, .034, .045, -.09)], ['steel', boxAt(.006, .018, .07, .025, .045, -.08)]],
    muzzle: .72, sight: .094, left: [.34, -.02], grip: [-.01, -.055],
  }),
  cr4: () => ({
    body: [
      ['black', profile([[-.05, -.02], [.09, -.02], [.1, .012], [.23, .012], [.23, .06], [-.05, .06]], .042)],
      ['black', profile([[.1, -.06], [.175, -.06], [.17, .012], [.095, .012]], .038)],
      ['black', tube(.019, .16, 0, .028, -.13)],
      ['black', profile([[-.14, .05], [-.3, .048], [-.305, -.085], [-.27, -.09], [-.2, -.01], [-.14, .006]], .036, .007)],
      ['tan', profile([[.23, -.012], [.47, -.006], [.47, .058], [.23, .064]], .052, .013)],
      ...[0, 1, 2, 3].flatMap((i) => [-1, 1].map((s) => ['black', boxAt(.004, .016, .032, s * .027, .024, -(.27 + i * .05))])),
      ['black', profile([[-.008, -.018], [.04, -.018], [.006, -.125], [-.042, -.113]], .028, .008)],
      ['steel', tube(.01, .2, 0, .025, .56)], ['black', tube(.022, .13, 0, .025, .7, 20)],
      ['black', boxAt(.012, .06, .016, 0, .078, -.43)], ['black', boxAt(.032, .03, .02, 0, .082, .01)],
      ['black', tube(.022, .07, 0, .108, .09, 20)], ['black', boxAt(.02, .026, .05, 0, .078, -.09)],
      ['glass', tube(.018, .004, 0, .108, .127, 20)], ['glass', tube(.018, .004, 0, .108, .053, 20)],
      ...rail(-.04, .46, .066), ...trigger(.065), ...screws([[-.02, .02], [.08, .03], [.2, .03]], .022),
    ],
    mag: [['steel', profile([[.105, -.055], [.17, -.055], [.185, -.15], [.205, -.215], [.142, -.228], [.12, -.155]], .026, .005)]],
    bolt: [['steel', boxAt(.05, .012, .016, 0, .055, .045)], ['steel', boxAt(.004, .02, .06, .023, .032, -.12)]],
    muzzle: .77, sight: .108, left: [.34, -.02], grip: [-.01, -.065],
  }),
  lr50: () => ({
    body: [
      ['green', profile([[-.34, .04], [-.34, -.1], [-.27, -.11], [-.13, -.05], [-.06, -.055], [-.075, -.12], [-.02, -.125], [.045, -.03], [.42, -.022], [.44, .028], [.16, .03], [.05, .05], [-.18, .032], [-.2, .055], [-.3, .055]], .05, .012)],
      ['steel', tube(.022, .28, 0, .042, .09)], ['steel', tube(.014, .5, 0, .042, .66)], ['black', tube(.022, .08, 0, .042, .93)],
      ['black', tube(.022, .24, 0, .12, .06, 20)], ['black', tube(.034, .09, 0, .12, .22, 20)], ['black', tube(.028, .06, 0, .12, -.08, 20)],
      ['glass', tube(.029, .004, 0, .12, .266, 20)], ['black', boxAt(.02, .05, .02, 0, .085, -.01)], ['black', boxAt(.02, .05, .02, 0, .085, -.14)],
      ['black', new CylinderGeometry(.012, .012, .03, 10).translate(0, .15, -.07)],
      ...[-1, 1].map((s) => ['black', tube(.007, .2, s * .028, -.02, .52)]),
      ...trigger(.04), ...screws([[0, -.01], [.2, 0], [.36, 0]], .027),
    ],
    mag: [['black', profile([[.06, -.02], [.14, -.02], [.14, -.095], [.07, -.095]], .032)]],
    bolt: [['steel', tube(.007, .06, .03, .045, 0)], ['steel', new CylinderGeometry(.007, .007, .06, 8).rotateZ(-1).translate(.05, .025, 0)], ['steel', new SphereGeometry(.017, 12, 8).translate(.078, .008, 0)]],
    muzzle: .98, sight: .12, left: [.3, -.035], grip: [-.04, -.07],
  }),
  smg: () => ({
    body: [
      ['black', profile([[-.07, -.012], [.24, -.012], [.25, .055], [-.05, .06], [-.07, .04]], .048, .01)],
      ['black', profile([[-.01, -.01], [.04, -.01], [.012, -.12], [-.038, -.11]], .03, .008)],
      ['steel', profile([[-.07, .045], [-.24, .045], [-.25, -.07], [-.23, -.07], [-.22, .022], [-.07, .018]], .024)],
      ['black', tube(.017, .1, 0, .025, .29)], ['steel', tube(.008, .06, 0, .025, .36)],
      ['black', profile([[.19, -.012], [.235, -.012], [.225, -.085], [.195, -.08]], .028)],
      ['black', boxAt(.028, .03, .03, 0, .082, .02)], ['black', boxAt(.012, .035, .012, 0, .08, -.21)],
      ...rail(-.04, .2, .064), ...trigger(.06), ...screws([[0, .02], [.18, .02]], .025),
    ],
    mag: [['steel', profile([[.085, -.012], [.135, -.012], [.148, -.2], [.102, -.205]], .026)]],
    bolt: [['steel', boxAt(.028, .014, .014, -.032, .042, -.15)]],
    muzzle: .39, sight: .095, left: [.2, -.055], grip: [-.01, -.06],
  }),
  shotgun: () => ({
    body: [
      ['steel', profile([[-.07, -.02], [.17, -.02], [.17, .055], [-.02, .06], [-.07, .035]], .046, .009)],
      ['black', profile([[-.07, .035], [-.34, .0], [-.35, -.11], [-.3, -.115], [-.15, -.05], [-.07, -.022]], .038, .01)],
      ['steel', tube(.016, .48, 0, .038, .41)], ['steel', tube(.014, .42, 0, .002, .38)],
      ['black', boxAt(.05, .06, .02, 0, .02, -.56)], ['brass', new SphereGeometry(.006, 8, 6).translate(0, .062, -.63)],
      ...trigger(.04), ...screws([[0, .01], [.11, .01]], .024),
    ],
    mag: [['brass', tube(.011, .05, .03, -.005, .05)]],
    bolt: [['black', profile([[.25, -.028], [.41, -.028], [.41, .02], [.25, .02]], .052, .014)],
      ...[0, 1, 2, 3, 4].map((i) => ['steel', boxAt(.055, .03, .006, 0, -.004, -(.27 + i * .03))])],
    muzzle: .66, sight: .065, left: [.33, -.02], grip: [-.05, -.055],
  }),
  p9: () => ({
    body: [
      ['black', profile([[-.04, .012], [.135, .012], [.135, -.01], [.05, -.012], [.035, -.03], [.012, -.03], [-.018, -.125], [-.068, -.115], [-.04, -.012]], .03, .007)],
      ...trigger(.035).map(([m, g]) => [m, g.translate(0, .012, 0)]), ...screws([[-.02, -.03]], .016),
    ],
    mag: [['steel', profile([[-.018, -.118], [-.066, -.108], [-.07, -.128], [-.022, -.138]], .032)]],
    bolt: [['steel', profile([[-.045, .012], [.145, .012], [.145, .05], [.13, .058], [-.045, .058]], .032, .006)],
      ['black', boxAt(.022, .012, .012, 0, .064, .035)], ['black', boxAt(.006, .012, .01, 0, .064, -.135)],
      ...[0, 1, 2, 3].map((i) => ['black', boxAt(.034, .03, .004, 0, .034, .03 - i * .009)])],
    muzzle: .16, sight: .068, left: [-.02, -.085], grip: [-.035, -.065],
  }),
  magnum: () => ({
    body: [
      ['black', profile([[-.03, .02], [.05, .01], [.05, -.03], [.015, -.035], [-.02, -.14], [-.08, -.128], [-.05, -.02]], .034, .009)],
      ['steel', profile([[-.05, .02], [.09, .02], [.09, .072], [-.02, .075]], .032)],
      ['steel', tube(.028, .075, 0, .036, .035, 6)], ['steel', profile([[.09, .03], [.28, .03], [.28, .068], [.09, .072]], .024, .006)],
      ['black', boxAt(.006, .016, .02, 0, .08, -.27)], ...trigger(.045),
    ],
    mag: [['brass', tube(.008, .02, .022, .045, -.008)]],
    bolt: [['steel', boxAt(.01, .03, .02, 0, .08, .045)]],
    muzzle: .29, sight: .082, left: [-.02, -.09], grip: [-.045, -.075],
  }),
  knife: () => ({
    body: [
      ['steel', profile([[.03, -.012], [.19, -.01], [.235, .03], [.17, .024], [.03, .026]], .006, .0025)],
      ['black', profile([[.015, -.028], [.032, -.028], [.032, .04], [.015, .04]], .024)],
      ['black', profile([[-.1, -.014], [.015, -.016], [.015, .026], [-.1, .022]], .024, .009)],
      ...screws([[-.07, .004], [-.02, .005]], .012),
    ],
    mag: [], bolt: [], muzzle: .2, sight: .03, left: null, grip: [-.045, 0],
  }),
  grenade: () => ({
    body: [['green', new SphereGeometry(.042, 18, 14).scale(1, 1.2, 1)], ['steel', new CylinderGeometry(.018, .022, .03, 12).translate(0, .062, 0)], ['steel', boxAt(.012, .07, .006, 0, .045, -.04)]],
    mag: [], bolt: [['brass', new TorusGeometry(.016, .003, 6, 16).translate(.026, .07, 0)]], muzzle: 0, sight: 0, left: [.02, .02], grip: [-.02, -.02],
  }),
};

function arm(team, side) {
  // Built around the hand (origin); the forearm runs back and down out of view.
  const list = [
    ['glove', boxAt(.055, .075, .085, side * .018, -.005, .005)],
    ...[0, 1, 2, 3].map((i) => ['glove', new CapsuleGeometry(.0105, .045, 4, 8).rotateZ(Math.PI / 2).translate(-side * .004, .024 - i * .022, -.04)]),
    ['glove', new CapsuleGeometry(.012, .04, 4, 8).rotateX(1.2).translate(-side * .022, .036, -.008)],
    ['black', new CylinderGeometry(.037, .037, .035, 12).rotateX(Math.PI / 2).translate(side * .024, -.012, .062)],
  ];
  const from = new Vector3(side * .028, -.02, .08), to = new Vector3(side * .17, -.2, .42);
  const dir = to.clone().sub(from), len = dir.length();
  const limb = (mat, r0, r1, a, b) => {
    const g = new CylinderGeometry(r1, r0, len * (b - a), 14);
    g.translate(0, len * (a + b) / 2, 0);
    g.rotateX(Math.acos(dir.y / len)).rotateY(Math.atan2(dir.x, dir.z)).translate(from.x, from.y, from.z);
    list.push([mat, g]);
  };
  limb('skin', .033, .04, 0, .18); limb(team, .046, .062, .15, 1); limb('black', .05, .051, .15, .2);
  return batched(list);
}

/** First-person weapon with gloved arms. Parts are separate so they can be animated. */
export function viewModel(id, team) {
  const spec = (GUNS[id] ?? GUNS.grenade)();
  const root = new Group(), gun = new Group();
  const body = batched(spec.body), mag = batched(spec.mag), bolt = batched(spec.bolt);
  gun.add(body, mag, bolt);
  const at = ([f, u]) => new Vector3(0, u, -f);
  const right = arm(team, 1);
  right.position.copy(at(spec.grip));
  const left = spec.left ? arm(team, -1) : null;
  if (left) { left.position.copy(at(spec.left)).add(new Vector3(-.015, -.015, 0)); gun.add(left); }
  gun.add(right);
  root.add(gun);
  return { root, gun, mag, bolt, left, leftHome: left?.position.clone(), muzzle: at([spec.muzzle, .03]), sight: spec.sight };
}

// ---- soldiers ---------------------------------------------------------------
let camoMats;
function soldierMaterial(team) {
  camoMats ??= Object.fromEntries(['T', 'CT'].map((side) => [side, new MeshLambertMaterial({
    vertexColors: true,
    map: canvasTex((ctx, s, r) => { // camouflage blotches + weave, multiplied with vertex colours
      ctx.fillStyle = '#d8d8d8'; ctx.fillRect(0, 0, s, s);
      const tones = side === 'T' ? ['#fff4d6', '#9a8a68', '#c4ae80'] : ['#eef2ff', '#8b93a8', '#b9c0d2'];
      for (let i = 0; i < 90; i++) {
        ctx.fillStyle = tones[i % 3];
        ctx.beginPath(); ctx.ellipse(r() * s, r() * s, 6 + r() * 26, 4 + r() * 12, r() * 3, 0, 7); ctx.fill();
      }
      ctx.fillStyle = 'rgba(0,0,0,.08)';
      for (let y = 0; y < s; y += 3) ctx.fillRect(0, y, s, 1);
    }, 256),
  })]));
  return camoMats[team];
}

function painted(list, material) {
  const geos = list.map(([color, g]) => {
    const geo = g.index ? g.toNonIndexed() : g, c = new Color(color), n = geo.attributes.position.count;
    const col = new Float32Array(n * 3);
    for (let i = 0; i < n; i++) col.set([c.r, c.g, c.b], i * 3);
    geo.setAttribute('color', new BufferAttribute(col, 3));
    return geo;
  });
  return new Mesh(mergeGeometries(geos), material);
}

const KIT = {
  T: { suit: '#a8905c', vest: '#5d4a2c', pants: '#77684a', boot: '#3a2c1e', head: '#2e2a24', accent: '#b23a28' },
  CT: { suit: '#38507a', vest: '#1d2636', pants: '#2c3a55', boot: '#15171c', head: '#1c2432', accent: '#4aa3ff' },
};
const cap = (r, len, x, y, z, seg = 10) => new CapsuleGeometry(r, len, 3, seg).translate(x, y, z);

function soldierParts(team, seg) {
  const k = KIT[team], skin = '#b98263', gunmetal = '#222427';
  const thigh = [[k.pants, cap(.09, .27, 0, -.22, 0, seg)], [k.vest, boxAt(.1, .14, .06, 0, -.2, -.08)]];
  const shin = [[k.pants, cap(.072, .3, 0, -.19, 0, seg)], [k.vest, boxAt(.13, .09, .07, 0, -.02, -.05)], [k.boot, boxAt(.15, .13, .27, 0, -.41, -.04)]];
  const torso = [
    [k.suit, cap(.19, .28, 0, .3, 0, seg).scale(1.08, 1, .72)],
    [k.pants, boxAt(.36, .14, .22, 0, .05, 0)], [gunmetal, boxAt(.38, .05, .24, 0, .12, 0)],
    [k.vest, boxAt(.38, .32, .3, 0, .34, 0)], [k.vest, boxAt(.09, .12, .06, -.11, .24, -.17)], [k.vest, boxAt(.09, .12, .06, 0, .24, -.17)], [k.vest, boxAt(.09, .12, .06, .11, .24, -.17)],
    [k.vest, boxAt(.28, .34, .12, 0, .33, .19)], [k.accent, boxAt(.07, .05, .01, -.12, .46, -.155)],
    [skin, new CylinderGeometry(.055, .065, .09, seg).translate(0, .57, 0)],
    [team === 'T' ? k.head : skin, new SphereGeometry(.12, seg + 4, seg).translate(0, .7, 0)],
  ];
  if (team === 'T') torso.push(
    [skin, boxAt(.16, .04, .03, 0, .715, -.11)], ['#111111', boxAt(.035, .018, .01, -.04, .716, -.128)], ['#111111', boxAt(.035, .018, .01, .04, .716, -.128)],
    [k.accent, new TorusGeometry(.085, .035, 6, seg + 4).rotateX(Math.PI / 2).translate(0, .59, 0)],
    [k.suit, boxAt(.12, .2, .05, .04, .5, .26)],
  );
  else torso.push(
    [k.vest, new SphereGeometry(.142, seg + 4, seg, 0, Math.PI * 2, 0, Math.PI / 1.9).translate(0, .72, .005)],
    ['#0c1c2c', boxAt(.19, .055, .03, 0, .71, -.118)], [k.head, boxAt(.15, .08, .03, 0, .64, -.105)],
    [gunmetal, boxAt(.04, .1, .08, -.135, .69, 0)], [gunmetal, boxAt(.04, .1, .08, .135, .69, 0)],
    [k.vest, cap(.075, .05, -.25, .47, 0, seg)], [k.vest, cap(.075, .05, .25, .47, 0, seg)],
  );
  // Arms and rifle, pivoting at shoulder height.
  const limb = (color, r, a, b) => {
    const d = new Vector3(...b).sub(new Vector3(...a)), len = d.length();
    const g = new CapsuleGeometry(r, len, 3, seg).translate(0, len / 2, 0);
    g.rotateX(Math.acos(d.y / len)).rotateY(Math.atan2(d.x, d.z)).translate(...a);
    return [color, g];
  };
  const arms = [
    limb(k.suit, .062, [.24, 0, 0], [.25, -.22, -.02]), limb(k.suit, .052, [.25, -.22, -.02], [.09, -.14, -.2]),
    limb(k.suit, .062, [-.24, 0, 0], [-.21, -.2, -.18]), limb(k.suit, .052, [-.21, -.2, -.18], [0, -.09, -.42]),
    ['#1c1c1e', boxAt(.07, .075, .08, .08, -.14, -.22)], ['#1c1c1e', boxAt(.08, .07, .08, 0, -.1, -.44)],
    [gunmetal, boxAt(.055, .09, .36, .05, -.06, -.3)], [team === 'T' ? '#7a3f1c' : '#1a1b1e', boxAt(.04, .085, .2, .05, -.085, -.04)],
    [team === 'T' ? '#7a3f1c' : '#7d6c4a', boxAt(.06, .065, .18, .05, -.05, -.55)], [gunmetal, tube(.012, .22, .05, -.045, .74, 8)],
    [gunmetal, boxAt(.035, .17, .07, .05, -.17, -.36)],
  ];
  return { thigh, shin, torso, arms };
}

/** A rigged soldier: full detail up close, a merged low-poly mesh further out. */
export function soldier(team) {
  const mat = soldierMaterial(team), full = soldierParts(team, 10), low = soldierParts(team, 4);
  const rig = new Group(), hips = new Group(), torso = new Group(), aim = new Group();
  hips.position.y = .95;
  torso.add(painted(full.torso, mat));
  aim.position.y = .46;
  aim.add(painted(full.arms, mat));
  torso.add(aim);
  hips.add(torso);
  const legs = [-1, 1].map((s) => {
    const hip = new Group(), knee = new Group();
    hip.position.set(s * .11, 0, 0);
    knee.position.y = -.45;
    hip.add(painted(full.thigh, mat), knee);
    knee.add(painted(full.shin, mat));
    hips.add(hip);
    return { hip, knee };
  });
  rig.add(hips);

  const parts = [...low.torso.map(([c, g]) => [c, g.translate(0, .95, 0)]), ...low.arms.map(([c, g]) => [c, g.translate(0, 1.41, 0)])];
  for (const s of [-1, 1]) {
    for (const [c, g] of soldierParts(team, 4).thigh) parts.push([c, g.translate(s * .11, .95, 0)]);
    for (const [c, g] of soldierParts(team, 4).shin) parts.push([c, g.translate(s * .11, .5, 0)]);
  }
  return { rig, hips, torso, aim, legs, low: painted(parts, mat) };
}

/** Pose a soldier from its state. */
export function animateSoldier(s, { time, phase, speed, crouch, pitch, shot, reload, air, dead }) {
  const move = Math.min(1, speed / 3.5);
  s.hips.position.y = .95 - crouch * .34 + Math.abs(Math.sin(phase)) * .045 * move + Math.sin(time * 1.7) * .004;
  s.legs.forEach(({ hip, knee }, i) => {
    const t = phase + i * Math.PI;
    hip.rotation.x = Math.sin(t) * .75 * move + crouch * (i ? .7 : 1.25) + air * (i ? .5 : .9);
    knee.rotation.x = -(Math.max(0, Math.cos(t)) * 1.1 * move + crouch * (i ? 1.7 : 1.3) + air * 1.1);
  });
  s.torso.rotation.x = -.07 * move - crouch * .18;
  s.torso.rotation.y = Math.sin(phase) * .08 * move;
  s.aim.rotation.x = pitch * .8 + shot * .09 - reload * .7 - s.torso.rotation.x;
  s.aim.rotation.z = reload * .25 * Math.sin(time * 9);
  s.aim.position.z = shot * .03;
  // Death: fall backwards over 0.6 s.
  const f = Math.min(1, dead / .6);
  s.rig.rotation.x = s.low.rotation.x = f * f * 1.5;
  s.rig.position.y = s.low.position.y = f * .12;
}

// ---- impostors and scenery --------------------------------------------------
/** Render `object` from `views` yaw angles into a horizontal texture atlas. */
export function makeImpostor(renderer, object, { width, height, views = 8, res = 128 }) {
  const h = Math.round((res * height) / width);
  const target = new WebGLRenderTarget(res * views, h);
  const scene = new Scene();
  const sun = new DirectionalLight(0xfff0d8, 1.8);
  sun.position.set(2, 4, 3);
  scene.add(new HemisphereLight(0xcfe0ff, 0x80705a, 1.6), sun, object);
  const cam = new OrthographicCamera(-width / 2, width / 2, height / 2, -height / 2, .1, 40);
  cam.position.set(0, height / 2, 20);
  cam.lookAt(0, height / 2, 0);
  const prev = renderer.getClearAlpha();
  renderer.setClearAlpha(0);
  target.scissorTest = true;
  for (let v = 0; v < views; v++) {
    object.rotation.y = (v / views) * Math.PI * 2;
    target.viewport.set(v * res, 0, res, h);
    target.scissor.set(v * res, 0, res, h);
    renderer.setRenderTarget(target);
    renderer.render(scene, cam);
  }
  renderer.setRenderTarget(null);
  renderer.setClearAlpha(prev);
  object.rotation.y = 0;
  const material = new MeshBasicMaterial({ map: target.texture, alphaTest: .5, side: DoubleSide });
  const geometry = () => new PlaneGeometry(width, height).translate(0, height / 2, 0);
  const setView = (geo, v) => {
    const uv = geo.attributes.uv;
    for (let i = 0; i < 4; i++) uv.setX(i, (v + (i % 2)) / views);
    uv.needsUpdate = true;
  };
  return { material, geometry, setView, target, views };
}

export function palm(kind) {
  const list = [], add = (c, g) => list.push([c, g]);
  if (kind === 'palm') {
    for (let i = 0; i < 9; i++) add(i % 2 ? '#8a6a44' : '#76593a', new CylinderGeometry(.19 - i * .008, .22 - i * .008, .82, 9).translate(Math.sin(i * .25) * .35, .4 + i * .8, 0));
    const top = [Math.sin(2) * .35, 7.4];
    for (let f = 0; f < 11; f++) for (let s = 0; s < 5; s++) {
      const a = (f / 11) * Math.PI * 2, d = .35 + s * .45, droop = .55 - s * s * .12;
      add(s % 2 ? '#4f7a2a' : '#5f8c30', new BoxGeometry(.52, .04, .62 - s * .09).rotateZ(.35 - s * .25).rotateY(-a).translate(top[0] + Math.cos(a) * d, top[1] + droop, Math.sin(a) * d));
    }
  } else {
    add('#5a4030', new CylinderGeometry(.18, .28, 2.2, 8).translate(0, 1.1, 0));
    for (let i = 0; i < 6; i++) add(i % 2 ? '#2f4f3a' : '#284433', new CylinderGeometry(.05, 1.9 - i * .25, 1.5, 11).translate(0, 2 + i * .95, 0));
  }
  return painted(list, new MeshLambertMaterial({ vertexColors: true }));
}
