// Static level: procedural geometry on one trim sheet, baked lighting, quantized and batched per chunk.
import {
  Group, Mesh, BufferGeometry, BufferAttribute, Float16BufferAttribute, MeshBasicMaterial, DataTexture, RGBAFormat,
  LinearFilter, Vector3, CylinderGeometry, BoxGeometry, SphereGeometry, IcosahedronGeometry, TorusGeometry, Matrix4, Euler, Quaternion,
  Color, SRGBColorSpace, DoubleSide,
} from 'three';
import { CELL, SIZE, WALL_H, ROOF_H, rng } from './maps.js';
import { boxesFor, raycast, createPVS, CHUNK, CHUNKS, chunkAt, walkable, PROP_H } from './nav.js';
import { trimSheet, STRIP, STRIPS, STRIP_LEN } from './textures.js';

const LM = 1024; // lightmap atlas size
const LOD_DIST = 26;

export function buildWorld(map, quality = 'high') {
  const theme = map.theme, collide = boxesFor(map), r = rng(map.seed);
  const density = quality === 'high' ? 4 : 2.5; // lightmap texels per metre
  const sunDir = new Vector3(...theme.sunDir).normalize();
  const lamps = [];
  const lm = new Uint8Array(LM * LM * 4).fill(255);
  let shelfX = 4, shelfY = 0, shelfH = 4;
  // Texel (0..2, 0..2) is "unlit white" (encoded 128 = 1.0) for emissive surfaces.
  for (let y = 0; y < 3; y++) for (let x = 0; x < 3; x++) lm.fill(128, (y * LM + x) * 4, (y * LM + x) * 4 + 3);

  const chunks = Array.from({ length: CHUNKS * CHUNKS }, (_, i) => ({ i, base: batch(), hi: batch(), lo: batch() }));
  function batch() { return { pos: [], uv: [], uv1: [], col: [], idx: [] }; }

  // ---- lighting -------------------------------------------------------------
  const AO_DIRS = [[0, 1, 0], [.7, .7, 0], [-.7, .7, 0], [0, .7, .7], [0, .7, -.7], [.9, .1, .4], [-.4, .1, -.9]];
  function lightAt(p, n, out) {
    const [ox, oy, oz] = p;
    let open = 0, total = 0;
    for (const d of AO_DIRS) {
      let [x, y, z] = d;
      let k = x * n[0] + y * n[1] + z * n[2];
      if (k < 0) { x = -x; y = -y; z = -z; k = -k; }
      if (k < .05) continue;
      total += k;
      const h = raycast(collide, ox, oy, oz, x, y, z, 2.4);
      open += h ? k * (h.dist / 2.4) * .8 : k;
    }
    const ao = .35 + .65 * (total ? open / total : 1);
    const ndl = n[0] * sunDir.x + n[1] * sunDir.y + n[2] * sunDir.z;
    const sun = ndl > 0 && !raycast(collide, ox, oy, oz, sunDir.x, sunDir.y, sunDir.z, 90) ? ndl : 0;
    const roofed = oy < ROOF_H && map.grid[Math.min(SIZE - 1, (oz / CELL) | 0)]?.[Math.min(SIZE - 1, (ox / CELL) | 0)] === 'r';
    for (let c = 0; c < 3; c++) out[c] = theme.sun[c] * sun + theme.amb[c] * ao * (roofed ? .75 : 1);
    for (const l of lamps) {
      const dx = l[0] - ox, dy = l[1] - oy, dz = l[2] - oz, d2 = dx * dx + dy * dy + dz * dz;
      if (d2 > 64) continue;
      const d = Math.sqrt(d2), k = (dx * n[0] + dy * n[1] + dz * n[2]) / d;
      if (k <= 0 || raycast(collide, ox, oy, oz, dx / d, dy / d, dz / d, d - .35)) continue;
      const f = (k * (1 - d / 8) ** 2) * 2 / (1 + d2 * .12);
      for (let c = 0; c < 3; c++) out[c] += theme.lamp[c] * f;
    }
    return out;
  }

  function allocate(w, h) {
    if (shelfX + w > LM) { shelfX = 0; shelfY += shelfH; shelfH = 0; }
    if (shelfY + h > LM) return null;
    const at = [shelfX, shelfY];
    shelfX += w; shelfH = Math.max(shelfH, h);
    return at;
  }

  // Bake one rectangle (origin o, edges du/dv, normal n) into the atlas; returns its 4 lightmap uvs.
  function bake(o, du, dv, n) {
    const lu = Math.hypot(...du), lv = Math.hypot(...dv);
    const w = Math.max(2, Math.ceil(lu * density) + 1), h = Math.max(2, Math.ceil(lv * density) + 1);
    const at = allocate(w, h);
    if (!at) return [[1, 1], [1, 1], [1, 1], [1, 1]].map(() => [1.5 / LM, 1.5 / LM]);
    const tmp = [0, 0, 0], p = [0, 0, 0];
    for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
      // Edge texels are nudged 6 cm inward so rays don't start inside a neighbouring wall.
      const a = Math.min(1 - .06 / lu, Math.max(.06 / lu, x / (w - 1))), b = Math.min(1 - .06 / lv, Math.max(.06 / lv, y / (h - 1)));
      for (let c = 0; c < 3; c++) p[c] = o[c] + du[c] * a + dv[c] * b + n[c] * .03;
      lightAt(p, n, tmp);
      const q = ((at[1] + y) * LM + at[0] + x) * 4;
      for (let c = 0; c < 3; c++) lm[q + c] = Math.min(255, tmp[c] * 127.5);
    }
    const u0 = (at[0] + .5) / LM, v0 = (at[1] + .5) / LM, u1 = (at[0] + w - .5) / LM, v1 = (at[1] + h - .5) / LM;
    return [[u0, v0], [u1, v0], [u1, v1], [u0, v1]];
  }

  // ---- geometry -------------------------------------------------------------
  // Quad on a trim strip. o = origin, du = along the strip, dv = across it (towards strip top -> bottom).
  function quad(b, o, du, dv, strip, { u0 = 0, vFrac = 1, tint = 1 } = {}) {
    const n = new Vector3(...dv).cross(new Vector3(...du)).normalize().toArray();
    const light = bake(o, du, dv, n);
    const len = Math.hypot(...du) / STRIP_LEN, v0 = (strip + .02) / STRIPS, v1 = (strip + .02 + .96 * vFrac) / STRIPS;
    const base = b.pos.length / 3;
    [[0, 0], [1, 0], [1, 1], [0, 1]].forEach(([a, c], k) => {
      b.pos.push(o[0] + du[0] * a + dv[0] * c, o[1] + du[1] * a + dv[1] * c, o[2] + du[2] * a + dv[2] * c);
      b.uv.push(u0 + len * a, c ? v1 : v0);
      b.uv1.push(...light[k]);
      b.col.push(tint, tint, tint);
    });
    b.idx.push(base, base + 2, base + 1, base, base + 3, base + 2);
  }

  // Vertical face, sliced into 1 m trim rows from the top down.
  function wall(b, x0, z0, x1, z1, y0, y1, strips, tint) {
    const du = [x1 - x0, 0, z1 - z0];
    let row = 0;
    for (let top = y1; top > y0 + .001; top -= 1, row++) {
      const h = Math.min(1, top - y0);
      const strip = typeof strips === 'number' ? strips : strips(top - h - y0, top - y0 >= y1 - y0);
      quad(b, [x0, top, z0], du, [0, -h, 0], strip, { vFrac: h, u0: ((x0 + z0) / STRIP_LEN) % 1, tint });
    }
  }

  function box(b, x0, y0, z0, x1, y1, z1, strip, { top = strip, bottom = false, tint } = {}) {
    wall(b, x0, z1, x1, z1, y0, y1, strip, tint); wall(b, x1, z0, x0, z0, y0, y1, strip, tint);
    wall(b, x1, z1, x1, z0, y0, y1, strip, tint); wall(b, x0, z0, x0, z1, y0, y1, strip, tint);
    quad(b, [x0, y1, z0], [x1 - x0, 0, 0], [0, 0, z1 - z0], top, { tint });
    if (bottom) quad(b, [x0, y0, z1], [x1 - x0, 0, 0], [0, 0, z0 - z1], top, { tint });
  }

  // Curved / free-form props: a three geometry mapped onto one strip, lit per vertex.
  const m4 = new Matrix4(), q = new Quaternion(), eu = new Euler();
  function shape(b, geo, x, y, z, strip, { rot = [0, 0, 0], scale = [1, 1, 1], tint = [1, 1, 1], glow = false } = {}) {
    const g = geo.index ? geo.toNonIndexed() : geo;
    m4.compose(new Vector3(x, y, z), q.setFromEuler(eu.set(...rot)), new Vector3(...scale));
    g.applyMatrix4(m4);
    const P = g.attributes.position, N = g.attributes.normal, UV = g.attributes.uv, base = b.pos.length / 3;
    const out = [0, 0, 0], tmp = [0, 0, 0];
    for (let i = 0; i < P.count; i++) {
      const p = [P.getX(i), P.getY(i), P.getZ(i)], n = [N.getX(i), N.getY(i), N.getZ(i)];
      if (glow) out[0] = out[1] = out[2] = 1;
      else lightAt([p[0] + n[0] * .08, Math.max(.05, p[1] + n[1] * .08), p[2] + n[2] * .08], n, tmp).forEach((v, c) => { out[c] = v / 2; });
      b.pos.push(...p);
      b.uv.push(UV.getX(i) * .25, (strip + .05 + .9 * UV.getY(i)) / STRIPS);
      b.uv1.push(1.5 / LM, 1.5 / LM);
      // Vertex colours carry the baked light (white lightmap texel = 1.0).
      b.col.push(Math.min(1, out[0] * tint[0]), Math.min(1, out[1] * tint[1]), Math.min(1, out[2] * tint[2]));
      b.idx.push(base + i);
    }
    geo.dispose();
  }

  // ---- layout ---------------------------------------------------------------
  const G = map.grid;
  const each = (fn) => { for (let j = 0; j < SIZE; j++) for (let i = 0; i < SIZE; i++) fn(G[j][i], i, j, i * CELL, j * CELL); };
  each((ch, i, j, x, z) => { // lamps first: baking needs them all
    if (ch === 'L') lamps.push([x + 1, 3.1, z + 1]);
    if (ch === 'r' && i % 2 === 0 && j % 2 === 0) lamps.push([x + 1, ROOF_H - .2, z + 1]);
  });

  each((ch, i, j, x, z) => {
    if (ch === '#') return;
    const c = chunks[chunkAt(x + 1, z + 1)], b = c.base;
    const paved = ch === 'r' || ch === 'A' || ch === 'B' || (map.blurb.includes('yard') && ch === '.');
    const fs = paved ? STRIP.floor : STRIP.ground;
    for (let k = 0; k < CELL; k++) quad(b, [x, 0, z + k], [CELL, 0, 0], [0, 0, 1], fs, { u0: r() });

    // Walls facing this open cell.
    const faces = [[0, -1, x, z, x + CELL, z], [1, 0, x + CELL, z, x + CELL, z + CELL], [0, 1, x + CELL, z + CELL, x, z + CELL], [-1, 0, x, z + CELL, x, z]];
    for (const [di, dj, x0, z0, x1, z1] of faces) {
      if (G[j + dj]?.[i + di] !== '#') continue;
      const zone = (((i + di) >> 2) + ((j + dj) >> 2) * 3) % 3;
      const mid = zone === 1 ? STRIP.brick : STRIP.wall, roofed = ch === 'r', h = roofed ? ROOF_H : WALL_H;
      wall(b, x0, z0, x1, z1, 0, h, (from, isTop) => (from < .2 ? STRIP.base : isTop && !roofed ? STRIP.trim : zone === 2 && from < 1.5 ? STRIP.metal : mid));

      // Procedural wall dressing: ledges, windows, shutters, pipes, awnings, vents.
      const nx = -di, nz = -dj, cx = (x0 + x1) / 2, cz = (z0 + z1) / 2, yaw = Math.atan2(nx, nz);
      const at = (out, along = 0) => [cx + nx * out + Math.cos(yaw) * along, cz + nz * out - Math.sin(yaw) * along];
      const add = (geo, out, y, strip, along = 0, o = {}, layer = c.hi) => {
        const [px, pz] = at(out, along);
        shape(layer, geo, px, y, pz, strip, { ...o, rot: o.rot ?? [0, yaw, 0] });
      };
      add(new BoxGeometry(2, .12, .18), .09, roofed ? 2.9 : 4.55, STRIP.trim);
      add(new BoxGeometry(2, .12, .18), .09, roofed ? 2.9 : 4.55, STRIP.trim, 0, {}, c.lo);
      const pick = r();
      if (pick < .12 && !roofed) {
        add(new BoxGeometry(.95, 1.15, .06), .035, 2.7, STRIP.metal, 0, { tint: [.25, .32, .42] });
        for (const s of [-.6, .6]) add(new BoxGeometry(.3, 1.15, .07), .06, 2.7, STRIP.wood, s);
        add(new BoxGeometry(1.2, .1, .22), .11, 2.07, STRIP.base); add(new BoxGeometry(1.2, .12, .16), .08, 3.34, STRIP.base);
        add(new BoxGeometry(.06, 1.15, .04), .08, 2.7, STRIP.base);
      } else if (pick < .2) {
        add(new CylinderGeometry(.07, .07, h, 8), .12, h / 2, STRIP.metal, .7);
        for (const y of [.6, 1.8, 3]) add(new TorusGeometry(.08, .025, 5, 8), .12, y, STRIP.metal, .7, { rot: [Math.PI / 2, 0, 0] });
      } else if (pick < .24 && !roofed) {
        add(new BoxGeometry(1.8, .06, .9), .46, 3.05, STRIP.trim, 0, { rot: [.3, yaw, 0, 'YXZ'], tint: [1, .75, .6] });
        for (const s of [-.82, .82]) add(new CylinderGeometry(.025, .025, .9, 5), .42, 2.82, STRIP.metal, s, { rot: [-1, yaw, 0, 'YXZ'] });
      } else if (pick < .29) {
        add(new BoxGeometry(.6, .45, .25), .13, 2.4, STRIP.metal);
        for (let s = -.15; s <= .16; s += .1) add(new BoxGeometry(.5, .03, .03), .27, 2.4 + s, STRIP.base);
      }
      // Rubble and litter along the wall foot.
      if (r() < .3) for (let k = 0; k < 4; k++)
        add(new IcosahedronGeometry(.05 + r() * .09, 0), .12 + r() * .2, .05, STRIP.base, (r() - .5) * 1.8, { rot: [r() * 3, r() * 3, 0] });
    }

    if (ch === 'r') {
      quad(b, [x, ROOF_H, z + CELL], [CELL, 0, 0], [0, 0, -CELL], STRIP.wood);
      quad(b, [x, ROOF_H + .3, z], [CELL, 0, 0], [0, 0, CELL], STRIP.base);
      for (const [di, dj, x0, z0, x1, z1] of faces) // fascia where the roof ends
        if (!'r#'.includes(G[j + dj][i + di])) wall(b, x1, z1, x0, z0, ROOF_H, ROOF_H + .3, STRIP.trim);
      for (const [di, dj, x0, z0, x1, z1] of faces) if (!'r#'.includes(G[j + dj][i + di])) {
        const yaw = Math.atan2(di, dj);
        for (const l of [c.hi, c.lo]) shape(l, new TorusGeometry(1.05, .13, 6, l === c.hi ? 18 : 8, Math.PI), (x0 + x1) / 2, ROOF_H - 1.05, (z0 + z1) / 2, STRIP.brick, { rot: [0, yaw, 0] });
      }
      shape(c.hi, new BoxGeometry(CELL, .16, .16), x + 1, ROOF_H - .08, z + .1, STRIP.wood);
      if (i % 2 === 0 && j % 2 === 0) {
        for (const l of [c.hi, c.lo]) shape(l, new BoxGeometry(.5, .06, .5), x + 1, ROOF_H - .04, z + 1, STRIP.ground, { glow: true });
      }
    } else if (ch === 'c' || ch === 'C') {
      const h = PROP_H[ch], s = .35, lvl = ch === 'C' ? 2 : 1;
      for (let k = 0; k < lvl; k++) box(b, x + s, k * (h / lvl), z + s, x + CELL - s, (k + 1) * (h / lvl), z + CELL - s, STRIP.wood, { tint: k ? .9 : 1 });
    } else if (ch === 'k') {
      box(b, x, 0, z, x + CELL, PROP_H.k, z + CELL, STRIP.metal, { tint: ((i >> 2) % 2) ? .8 : 1 });
      for (const [px, pz] of [[0, 0], [CELL, 0], [0, CELL], [CELL, CELL]])
        shape(c.hi, new BoxGeometry(.12, PROP_H.k + .02, .12), x + px, PROP_H.k / 2, z + pz, STRIP.base);
    } else if (ch === 'b') {
      const tint = r() < .5 ? [1, .55, .45] : [.7, .9, 1];
      for (const [dx, dz] of [[.66, .66], [1.36, .75], [.92, 1.36]]) {
        shape(c.hi, new CylinderGeometry(.33, .33, 1.1, 16), x + dx, .55, z + dz, STRIP.metal, { tint });
        for (const y of [.04, .38, .72, 1.1]) shape(c.hi, new TorusGeometry(.33, .022, 5, 18), x + dx, y, z + dz, STRIP.base, { rot: [Math.PI / 2, 0, 0] });
        shape(c.lo, new CylinderGeometry(.34, .34, 1.1, 7), x + dx, .55, z + dz, STRIP.metal, { tint });
      }
    } else if (ch === 's') {
      for (let row = 0; row < 4; row++) for (let k = 0; k < 3 - (row % 2); k++) {
        const px = x + .36 + k * .64 + (row % 2) * .32;
        shape(c.hi, new SphereGeometry(.36, 10, 6), px, .13 + row * .23, z + 1, STRIP.ground, { scale: [1.05, .42, 1], rot: [0, (r() - .5) * .2, 0], tint: [.9, .85, .72] });
      }
      shape(c.lo, new BoxGeometry(CELL, .95, .75), x + 1, .47, z + 1, STRIP.ground, { tint: [.85, .8, .68] });
    } else if (ch === 'm') { // market stall: counter, posts, striped canopy, produce
      box(b, x + .1, 0, z + .5, x + CELL - .1, .9, z + CELL - .5, STRIP.wood);
      for (const px of [.15, CELL - .15]) for (const pz of [.5, CELL - .5]) shape(c.hi, new CylinderGeometry(.035, .035, 2.4, 6), x + px, 1.2, z + pz, STRIP.wood);
      for (let k = 0; k < 6; k++) for (const l of [c.hi, c.lo])
        shape(l, new BoxGeometry(.34, .03, 1.45), x + .15 + k * .34, 2.4, z + 1, STRIP.ground, { rot: [.16, 0, 0], tint: k % 2 ? [1, .95, .85] : [.95, .35, .22] });
      for (let k = 0; k < 14; k++) shape(c.hi, new IcosahedronGeometry(.09, 1), x + .3 + (k % 7) * .23, .98, z + .75 + ((k / 7) | 0) * .3, STRIP.ground,
        { tint: [[1, .5, .1], [.8, .15, .1], [.5, .75, .2]][(i + (k >> 2)) % 3] });
    } else if (ch === 'F') { // fountain basin with water and a centre column
      box(b, x, 0, z, x + CELL, .55, z + CELL, STRIP.base, { top: STRIP.floor });
      shape(b, new BoxGeometry(1.7, .02, 1.7), x + 1, .57, z + 1, STRIP.metal, { tint: [.5, .9, 1] });
      if (i % 2 === 0 && j % 2 === 0) for (const l of [c.hi, c.lo]) {
        shape(l, new CylinderGeometry(.22, .34, 1.3, 10), x + CELL, 1.2, z + CELL, STRIP.wall);
        shape(l, new CylinderGeometry(.62, .25, .28, 12), x + CELL, 1.95, z + CELL, STRIP.base);
        shape(l, new SphereGeometry(.2, 10, 8), x + CELL, 2.3, z + CELL, STRIP.trim);
      }
    } else if (ch === 'L') {
      for (const l of [c.hi, c.lo]) {
        shape(l, new CylinderGeometry(.06, .1, 3, 7), x + 1, 1.5, z + 1, STRIP.base);
        shape(l, new BoxGeometry(.34, .26, .34), x + 1, 3.1, z + 1, STRIP.ground, { glow: true, tint: [1, .9, .65] });
        shape(l, new BoxGeometry(.46, .06, .46), x + 1, 3.26, z + 1, STRIP.base);
      }
    }
    if (ch === 'A' || ch === 'B') { // painted site marking
      if (G[j][i - 1] !== ch) shape(b, new BoxGeometry(.14, .012, CELL), x + .07, .006, z + 1, STRIP.trim, { tint: [1, .85, .2] });
      if (G[j][i + 1] !== ch) shape(b, new BoxGeometry(.14, .012, CELL), x + CELL - .07, .006, z + 1, STRIP.trim, { tint: [1, .85, .2] });
      if (G[j - 1][i] !== ch) shape(b, new BoxGeometry(CELL, .012, .14), x + 1, .006, z + .07, STRIP.trim, { tint: [1, .85, .2] });
      if (G[j + 1][i] !== ch) shape(b, new BoxGeometry(CELL, .012, .14), x + 1, .006, z + CELL - .07, STRIP.trim, { tint: [1, .85, .2] });
    }
  });

  // Wall tops (seen over the roofline).
  each((ch, i, j, x, z) => {
    if (ch !== '#') return;
    if ([[1, 0], [-1, 0], [0, 1], [0, -1]].some(([a, b]) => walkable(map, i + a, j + b) || 'cCkbsmF'.includes(G[j + b]?.[i + a] ?? '#')))
      quad(chunks[chunkAt(x + 1, z + 1)].base, [x, WALL_H, z], [CELL, 0, 0], [0, 0, CELL], STRIP.base);
  });

  // ---- meshes ---------------------------------------------------------------
  const lightTex = new DataTexture(lm, LM, LM, RGBAFormat);
  lightTex.magFilter = lightTex.minFilter = LinearFilter;
  lightTex.channel = 1;
  lightTex.needsUpdate = true;
  const atlas = trimSheet(theme, quality === 'high' ? 2048 : 1024);
  // MeshBasicMaterial scales lightmaps by 1/PI; texel 128 = 1.0, so overbright reaches 2.0.
  const material = new MeshBasicMaterial({ map: atlas, lightMap: lightTex, lightMapIntensity: Math.PI * 2, vertexColors: true, side: DoubleSide });

  // Mesh quantization: 16-bit positions, half-float uvs, 16-bit lightmap uvs, 8-bit colours.
  function mesh(b) {
    if (!b.idx.length) return null;
    const min = [Infinity, Infinity, Infinity], max = [-Infinity, -Infinity, -Infinity];
    for (let i = 0; i < b.pos.length; i++) { min[i % 3] = Math.min(min[i % 3], b.pos[i]); max[i % 3] = Math.max(max[i % 3], b.pos[i]); }
    const mid = min.map((v, k) => (v + max[k]) / 2), half = Math.max(...max.map((v, k) => (v - min[k]) / 2), 1);
    const pos = new Int16Array(b.pos.length);
    for (let i = 0; i < pos.length; i++) pos[i] = Math.round(((b.pos[i] - mid[i % 3]) / half) * 32767);
    const g = new BufferGeometry();
    g.setAttribute('position', new BufferAttribute(pos, 3, true));
    g.setAttribute('uv', new Float16BufferAttribute(b.uv, 2));
    g.setAttribute('uv1', new BufferAttribute(Uint16Array.from(b.uv1, (v) => Math.round(v * 65535)), 2, true));
    g.setAttribute('color', new BufferAttribute(Uint8Array.from(b.col, (v) => Math.round(v * 255)), 3, true));
    const many = b.pos.length / 3 > 65535;
    g.setIndex(new BufferAttribute(many ? Uint32Array.from(b.idx) : Uint16Array.from(b.idx), 1));
    g.computeBoundingSphere(); // frustum culling per chunk
    const m = new Mesh(g, material);
    m.position.set(...mid);
    m.scale.setScalar(half);
    m.matrixAutoUpdate = false;
    m.updateMatrix();
    return m;
  }

  const group = new Group();
  const built = chunks.map((c) => {
    const g = new Group(), hi = mesh(c.hi), lo = mesh(c.lo), base = mesh(c.base);
    for (const m of [base, hi, lo]) if (m) g.add(m);
    group.add(g);
    const cx = ((c.i % CHUNKS) + .5) * CHUNK * CELL, cz = (((c.i / CHUNKS) | 0) + .5) * CHUNK * CELL;
    return { g, hi, lo, cx, cz };
  });

  const visibleFrom = createPVS(map);
  let visible = null;
  return {
    group, collide, lamps, sunDir, texels: shelfY + shelfH,
    /** Occlusion culling + level of detail, once per frame. */
    update(cam) {
      visible = visibleFrom(cam.x, cam.z);
      built.forEach((c, i) => {
        c.g.visible = !!visible[i];
        const near = Math.hypot(c.cx - cam.x, c.cz - cam.z) < (quality === 'high' ? LOD_DIST : LOD_DIST * .7);
        if (c.hi) c.hi.visible = near;
        if (c.lo) c.lo.visible = !near;
      });
    },
    canSee: (x, z) => !visible || !!visible[chunkAt(x, z)],
    /** Baked sun exposure at a point, for tinting dynamic objects. */
    shade(x, z) {
      return raycast(collide, x, 1.2, z, sunDir.x, sunDir.y, sunDir.z, 90) ? .45 : 1;
    },
    dispose() {
      group.traverse((o) => o.geometry?.dispose());
      atlas.dispose(); lightTex.dispose(); material.dispose();
    },
  };
}
