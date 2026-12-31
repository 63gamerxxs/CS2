import { test } from 'node:test';
import assert from 'node:assert/strict';
import { MAPS, SPAWNS, SIZE } from '../src/maps.js';
import { walkable, findPath, center, boxesFor, raycast, createPVS, chunkAt, lineOfSight } from '../src/nav.js';
import { damage, lossBonus, matchWinner } from '../src/rules.js';

const pt = ([i, j]) => { const [x, z] = center(i, j); return { x, z }; };

test('every spawn can reach both bomb sites on every map', () => {
  for (const map of Object.values(MAPS)) {
    for (const spawn of [...SPAWNS.T, ...SPAWNS.CT]) {
      assert.ok(walkable(map, ...spawn), `${map.name} spawn ${spawn}`);
      for (const site of ['A', 'B']) {
        const cells = [];
        map.grid.forEach((row, j) => row.forEach((c, i) => c === site && cells.push([i, j])));
        assert.ok(cells.length > 8, `${map.name} site ${site} too small`);
        assert.ok(findPath(map, pt(spawn), pt(cells[0])).length, `${map.name} ${spawn} -> ${site}`);
      }
    }
  }
});

test('map borders are solid', () => {
  for (const { grid } of Object.values(MAPS)) for (let k = 0; k < SIZE; k++)
    for (const c of [grid[0][k], grid[SIZE - 1][k], grid[k][0], grid[k][SIZE - 1]]) assert.equal(c, '#');
});

test('rays stop at walls and visibility never hides what can be seen', () => {
  for (const map of Object.values(MAPS)) {
    const world = boxesFor(map), visible = createPVS(map), cells = [];
    for (let j = 0; j < SIZE; j++) for (let i = 0; i < SIZE; i++) if (walkable(map, i, j)) cells.push(pt([i, j]));
    for (let a = 0; a < cells.length; a += 7) for (let b = 3; b < cells.length; b += 11) {
      const p = { ...cells[a], y: 1.6 }, q = { ...cells[b], y: 1.6 };
      if (lineOfSight(world, p, q)) assert.ok(visible(p.x, p.z)[chunkAt(q.x, q.z)], `${map.name} culled a visible chunk`);
    }
    assert.ok(raycast(world, cells[0].x, 1.6, cells[0].z, 1, 0, 0, 200), 'ray escaped the map');
  }
});

test('damage, economy and match rules', () => {
  assert.ok(damage('vk47', 10, 'head', true) >= 100);
  assert.ok(damage('vk47', 10, 'body', true) < damage('vk47', 10, 'body', false));
  assert.ok(damage('lr50', 30, 'body', true) >= 100);
  assert.deepEqual([1, 2, 5, 9].map(lossBonus), [1400, 1900, 3400, 3400]);
  assert.equal(matchWinner({ CT: 9, T: 3 }), 'CT');
  assert.equal(matchWinner({ CT: 8, T: 8 }), 'DRAW');
  assert.equal(matchWinner({ CT: 8, T: 2 }), null);
});
