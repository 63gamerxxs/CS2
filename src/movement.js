// Source-engine style movement: ground friction, air strafing and bunny hopping. Pure (unit-tested).
import { CELL, SIZE } from './maps.js';

export const MOVE = {
  run: 4.8, accel: 5.5, friction: 5.2, stop: 1.5, airAccel: 14, airCap: .6,
  gravity: 15.2, jump: 6.1, step: .35, radius: .35, height: 1.8, crouch: 1.3, maxHop: 9.5,
};

function accelerate(v, wx, wz, wishSpeed, accel, frameSpeed, dt) {
  const add = wishSpeed - (v.x * wx + v.z * wz);
  if (add <= 0) return;
  const gain = Math.min(add, accel * frameSpeed * dt);
  v.x += wx * gain; v.z += wz * gain;
}

export function overlaps(world, x, y, z, height, r = MOVE.radius) {
  const i0 = Math.max(0, Math.floor((x - r) / CELL)), i1 = Math.min(SIZE - 1, Math.floor((x + r) / CELL));
  const j0 = Math.max(0, Math.floor((z - r) / CELL)), j1 = Math.min(SIZE - 1, Math.floor((z + r) / CELL));
  for (let j = j0; j <= j1; j++) for (let i = i0; i <= i1; i++) for (const b of world.cells[j * SIZE + i])
    if (x + r > b.x0 && x - r < b.x1 && z + r > b.z0 && z - r < b.z1 && y + height > b.y0 && y < b.y1) return b;
  return null;
}

/**
 * Advance a body {pos, vel, ground, height} by dt. input: {wx, wz} unit wish direction (or zero),
 * speed (target ground speed), jump (held/queued), crouch.
 */
export function move(body, input, world, dt) {
  const { pos, vel } = body;
  const wish = Math.hypot(input.wx, input.wz);
  const wx = wish ? input.wx / wish : 0, wz = wish ? input.wz / wish : 0;
  const speed = input.speed * Math.min(1, wish);

  const target = input.crouch ? MOVE.crouch : MOVE.height;
  if (target < body.height || !overlaps(world, pos.x, pos.y, pos.z, target)) body.height = target;

  let jumped = false;
  if (body.ground && input.jump) { // jumping on the landing tick skips friction: the bunny hop
    vel.y = MOVE.jump; body.ground = false; jumped = true;
  }
  if (body.ground) {
    const v = Math.hypot(vel.x, vel.z);
    if (v > 0) {
      const scale = Math.max(0, v - Math.max(v, MOVE.stop) * MOVE.friction * dt) / v;
      vel.x *= scale; vel.z *= scale;
    }
    accelerate(vel, wx, wz, speed, MOVE.accel, Math.max(speed, MOVE.stop), dt);
  } else {
    accelerate(vel, wx, wz, Math.min(speed, MOVE.airCap), MOVE.airAccel, speed, dt);
  }
  const flat = Math.hypot(vel.x, vel.z);
  if (flat > MOVE.maxHop) { vel.x *= MOVE.maxHop / flat; vel.z *= MOVE.maxHop / flat; }

  vel.y -= MOVE.gravity * dt;
  const wasGround = body.ground;
  body.ground = false;

  for (const axis of ['x', 'z']) {
    const d = vel[axis] * dt;
    if (!d) continue;
    pos[axis] += d;
    const hit = overlaps(world, pos.x, pos.y, pos.z, body.height);
    if (!hit) continue;
    const up = hit.y1 - pos.y;
    if (wasGround && !jumped && up > 0 && up <= MOVE.step && !overlaps(world, pos.x, hit.y1 + .001, pos.z, body.height)) {
      pos.y = hit.y1 + .001;
    } else {
      pos[axis] -= d; vel[axis] = 0;
    }
  }

  pos.y += vel.y * dt;
  const hit = overlaps(world, pos.x, pos.y, pos.z, body.height);
  let landed = 0;
  if (hit || pos.y <= 0) {
    if (vel.y <= 0) {
      landed = -vel.y;
      pos.y = hit ? hit.y1 + .001 : 0;
      body.ground = true;
    } else pos.y = hit.y0 - body.height - .001;
    vel.y = 0;
  }
  return { jumped, landed: wasGround ? 0 : landed };
}
