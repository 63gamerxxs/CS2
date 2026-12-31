import { test } from 'node:test';
import assert from 'node:assert/strict';
import { move, MOVE } from '../src/movement.js';
import { boxesFor } from '../src/nav.js';
import { MAPS } from '../src/maps.js';

const flat = { cells: Array.from({ length: 1024 }, () => []) };
const body = () => ({ pos: { x: 32, y: 0, z: 32 }, vel: { x: 0, y: 0, z: 0 }, ground: true, height: 1.8 });
const speed = (b) => Math.hypot(b.vel.x, b.vel.z);

test('running settles at run speed', () => {
  const b = body();
  for (let i = 0; i < 120; i++) move(b, { wx: 1, wz: 0, speed: MOVE.run }, flat, 1 / 60);
  assert.ok(Math.abs(speed(b) - MOVE.run) < .15, `${speed(b)}`);
});

test('air strafing while bunny hopping gains speed', () => {
  const b = body();
  b.vel.x = MOVE.run;
  for (let i = 0; i < 180; i++) {
    // wish direction stays perpendicular to velocity, as when turning into a strafe
    const s = speed(b);
    move(b, { wx: -b.vel.z / s, wz: b.vel.x / s, speed: MOVE.run, jump: true }, flat, 1 / 60);
    b.pos.x = 32; b.pos.z = 32;
  }
  assert.ok(speed(b) > MOVE.run * 1.3, `${speed(b)}`);
  assert.ok(speed(b) <= MOVE.maxHop + 1e-6);
});

test('walls stop the player', () => {
  const world = boxesFor(MAPS.saffron), b = body();
  b.pos = { x: 32, y: 0, z: 58 };
  for (let i = 0; i < 600; i++) move(b, { wx: 0, wz: 1, speed: MOVE.run }, world, 1 / 60);
  assert.ok(b.pos.z < 62);
});
