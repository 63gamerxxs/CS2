// Grid navigation, collision boxes, ray casting and precomputed visibility. Pure.
import { CELL, SIZE, WALL_H, ROOF_H } from './maps.js';

export const PROP_H = { c: 1.15, C: 2.4, k: 2.6, b: 1.15, s: .95, m: 1, F: .9 };
export const walkable = (map, i, j) => i >= 0 && j >= 0 && i < SIZE && j < SIZE && '.rABL'.includes(map.grid[j][i]);
export const center = (i, j) => [(i + .5) * CELL, (j + .5) * CELL];
export const cellOf = (x, z) => [Math.floor(x / CELL), Math.floor(z / CELL)];

export function boxesFor(map) {
  const boxes = [];
  const add = (x0, y0, z0, x1, y1, z1) => boxes.push({ x0, y0, z0, x1, y1, z1 });
  for (let j = 0; j < SIZE; j++) for (let i = 0; i < SIZE; i++) {
    const ch = map.grid[j][i], x = i * CELL, z = j * CELL;
    if (ch === '#') add(x, 0, z, x + CELL, WALL_H, z + CELL);
    else if (ch === 'r') add(x, ROOF_H, z, x + CELL, ROOF_H + .3, z + CELL);
    else if (ch === 'c' || ch === 'C') add(x + .35, 0, z + .35, x + CELL - .35, PROP_H[ch], z + CELL - .35);
    else if (ch === 'k') add(x, 0, z, x + CELL, PROP_H.k, z + CELL);
    else if (ch === 'b') add(x + .25, 0, z + .25, x + CELL - .25, PROP_H.b, z + CELL - .25);
    else if (ch === 'm') add(x + .1, 0, z + .5, x + CELL - .1, PROP_H.m, z + CELL - .5);
    else if (ch === 'F') add(x, 0, z, x + CELL, PROP_H.F, z + CELL);
    else if (ch === 's') add(x, 0, z + .6, x + CELL, PROP_H.s, z + CELL - .6);
    else if (ch === 'L') add(x + .9, 0, z + .9, x + 1.1, 3, z + 1.1);
  }
  // Spatial hash so rays only test boxes along their path.
  const cells = Array.from({ length: SIZE * SIZE }, () => []);
  boxes.forEach((b) => {
    for (let j = Math.floor(b.z0 / CELL); j <= Math.min(SIZE - 1, Math.floor((b.z1 - .001) / CELL)); j++)
      for (let i = Math.floor(b.x0 / CELL); i <= Math.min(SIZE - 1, Math.floor((b.x1 - .001) / CELL)); i++)
        cells[j * SIZE + i].push(b);
  });
  return { boxes, cells };
}

function slab(b, ox, oy, oz, ix, iy, iz) {
  let a = (b.x0 - ox) * ix, c = (b.x1 - ox) * ix;
  let tmin = Math.min(a, c), tmax = Math.max(a, c), axis = 0;
  a = (b.y0 - oy) * iy; c = (b.y1 - oy) * iy;
  let lo = Math.min(a, c);
  if (lo > tmin) { tmin = lo; axis = 1; }
  tmax = Math.min(tmax, Math.max(a, c));
  a = (b.z0 - oz) * iz; c = (b.z1 - oz) * iz;
  lo = Math.min(a, c);
  if (lo > tmin) { tmin = lo; axis = 2; }
  tmax = Math.min(tmax, Math.max(a, c));
  return tmax >= Math.max(tmin, 0) ? [Math.max(tmin, 0), axis] : null;
}

/** Nearest hit of a unit-direction ray against the boxes and the ground, or null. */
export function raycast(world, ox, oy, oz, dx, dy, dz, maxDist) {
  dx ||= 1e-9; dy ||= 1e-9; dz ||= 1e-9; // axis-parallel rays must still step the grid correctly
  const ix = 1 / dx, iy = 1 / dy, iz = 1 / dz;
  let best = maxDist, axis = -1;
  if (dy < 0 && -oy * iy < best) { best = -oy * iy; axis = 1; }
  let i = Math.floor(ox / CELL), j = Math.floor(oz / CELL);
  const si = dx > 0 ? 1 : -1, sj = dz > 0 ? 1 : -1;
  let tx = ((i + (dx > 0)) * CELL - ox) * ix, tz = ((j + (dz > 0)) * CELL - oz) * iz;
  const ddx = Math.abs(CELL * ix), ddz = Math.abs(CELL * iz);
  let entry = 0;
  while (entry <= best) {
    if (i >= 0 && j >= 0 && i < SIZE && j < SIZE) {
      for (const b of world.cells[j * SIZE + i]) {
        const h = slab(b, ox, oy, oz, ix, iy, iz);
        if (h && h[0] < best) [best, axis] = h;
      }
    }
    if (tx < tz) { entry = tx; tx += ddx; i += si; } else { entry = tz; tz += ddz; j += sj; }
  }
  if (axis < 0) return null;
  const n = [0, 0, 0];
  n[axis] = -Math.sign([dx, dy, dz][axis]);
  return { dist: best, normal: n };
}

export function lineOfSight(world, a, b) {
  const dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z, d = Math.hypot(dx, dy, dz);
  return d < .01 || !raycast(world, a.x, a.y, a.z, dx / d, dy / d, dz / d, d - .05);
}

/** A* over walkable cells (8-connected, no corner cutting). Returns world-space points. */
export function findPath(map, from, to) {
  const [si, sj] = cellOf(from.x, from.z), [ti, tj] = cellOf(to.x, to.z);
  const start = sj * SIZE + si, goal = tj * SIZE + ti;
  const open = [[0, start]], came = new Map(), cost = new Map([[start, 0]]);
  while (open.length) {
    let k = 0;
    for (let n = 1; n < open.length; n++) if (open[n][0] < open[k][0]) k = n;
    const [, cur] = open.splice(k, 1)[0];
    if (cur === goal) break;
    const ci = cur % SIZE, cj = (cur / SIZE) | 0;
    for (let dj = -1; dj <= 1; dj++) for (let di = -1; di <= 1; di++) {
      if (!di && !dj) continue;
      const ni = ci + di, nj = cj + dj;
      if (!walkable(map, ni, nj) || (di && dj && (!walkable(map, ci + di, cj) || !walkable(map, ci, cj + dj)))) continue;
      const next = nj * SIZE + ni, c = cost.get(cur) + (di && dj ? 1.414 : 1);
      if (c < (cost.get(next) ?? Infinity)) {
        cost.set(next, c); came.set(next, cur);
        open.push([c + Math.hypot(ti - ni, tj - nj), next]);
      }
    }
  }
  if (!came.has(goal) && goal !== start) return [];
  const path = [];
  for (let n = goal; n !== start; n = came.get(n)) {
    const [x, z] = center(n % SIZE, (n / SIZE) | 0);
    path.unshift({ x, z });
  }
  return path;
}

export const CHUNK = 8, CHUNKS = SIZE / CHUNK;
export const chunkAt = (x, z) => {
  const c = (v) => Math.max(0, Math.min(CHUNKS - 1, Math.floor(v / (CHUNK * CELL))));
  return c(z) * CHUNKS + c(x);
};

/**
 * Potentially visible set for occlusion culling: which chunks can be seen from a grid cell,
 * tested with 2D sight lines against full-height walls. Computed on first use, then cached.
 */
export function createPVS(map) {
  const solid = (i, j) => map.grid[j][i] === '#';
  const clear = (ax, az, bx, bz) => {
    const steps = Math.ceil(Math.hypot(bx - ax, bz - az) * 4);
    for (let s = 1; s < steps; s++) {
      const x = ax + ((bx - ax) * s) / steps, z = az + ((bz - az) * s) / steps, u = x % 1, v = z % 1;
      // Ignore grazes within 4cm of a wall face, so exact corner sight lines are never culled.
      if (u > .02 && u < .98 && v > .02 && v < .98 && solid(x | 0, z | 0)) return false;
    }
    return true;
  };
  const points = (i, j) => [.5, .03, .97].flatMap((u) => [.5, .03, .97].map((v) => [i + u, j + v]));
  const n = CHUNKS * CHUNKS;
  const targets = Array.from({ length: n }, () => []);
  for (let j = 0; j < SIZE; j++) for (let i = 0; i < SIZE; i++)
    if (!solid(i, j)) targets[((j / CHUNK) | 0) * CHUNKS + ((i / CHUNK) | 0)].push(...points(i, j));
  const cache = new Map();
  return (x, z) => {
    const [i, j] = cellOf(x, z), key = j * SIZE + i;
    let vis = cache.get(key);
    if (!vis) {
      const from = points(i, j), own = chunkAt(x, z);
      vis = Uint8Array.from({ length: n }, (_, b) => {
        const near = Math.abs((own % CHUNKS) - (b % CHUNKS)) <= 1 && Math.abs(((own / CHUNKS) | 0) - ((b / CHUNKS) | 0)) <= 1;
        return near || targets[b].some((q) => from.some((p) => clear(p[0], p[1], q[0], q[1]))) ? 1 : 0;
      });
      cache.set(key, vis);
    }
    return vis;
  };
}
