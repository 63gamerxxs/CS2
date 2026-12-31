// Pooled effects: tracers, bullet holes, sparks, shell casings, muzzle flashes, smoke and explosions.
import {
  Group, Mesh, InstancedMesh, Sprite, SpriteMaterial, BoxGeometry, PlaneGeometry, CylinderGeometry, MeshBasicMaterial,
  Object3D, Vector3, AdditiveBlending,
} from 'three';
import { glowTexture } from './textures.js';

function pool(n, make) {
  const items = Array.from({ length: n }, make);
  let next = 0;
  return { items, take: () => items[next++ % n] };
}

export function createFx(scene) {
  const group = new Group();
  scene.add(group);
  const soft = glowTexture(), star = glowTexture(6), dummy = new Object3D();

  const tracerGeo = new BoxGeometry(.015, .015, 1), tracerMat = new MeshBasicMaterial({ color: 0xffd98a, transparent: true, opacity: .8, blending: AdditiveBlending, depthWrite: false });
  const tracers = pool(32, () => { const m = new Mesh(tracerGeo, tracerMat); m.visible = false; group.add(m); return { m, life: 0, from: new Vector3(), dir: new Vector3(), len: 0, t: 0 }; });

  const sprite = (tex, color, additive) => {
    const s = new Sprite(new SpriteMaterial({ map: tex, color, depthWrite: false, transparent: true, blending: additive ? AdditiveBlending : 1 }));
    s.visible = false; group.add(s);
    return { m: s, life: 0, max: 1, vel: new Vector3(), grow: 0, alpha: 1, gravity: 0 };
  };
  const sparks = pool(90, () => sprite(soft, 0xffffff, false));
  const flashes = pool(10, () => sprite(star, 0xffc766, true));
  const clouds = pool(90, () => sprite(soft, 0xb8b8b4, false));

  const holes = new InstancedMesh(new PlaneGeometry(.09, .09), new MeshBasicMaterial({ map: soft, color: 0x000000, transparent: true, depthWrite: false, polygonOffset: true, polygonOffsetFactor: -4 }), 80);
  const casings = new InstancedMesh(new CylinderGeometry(.007, .007, .032, 6), new MeshBasicMaterial({ color: 0xc9a24a }), 40);
  dummy.scale.setScalar(0); dummy.updateMatrix();
  for (const im of [holes, casings]) {
    for (let i = 0; i < im.count; i++) im.setMatrixAt(i, dummy.matrix);
    im.frustumCulled = false;
    group.add(im);
  }
  dummy.scale.setScalar(1);
  let hole = 0, casing = 0;
  const shells = Array.from({ length: 40 }, () => ({ pos: new Vector3(), vel: new Vector3(), life: 0, rot: 0 }));

  function puff(p, at, { color, size, life, vel = [0, 0, 0], grow = 0, alpha = 1, gravity = 0 }) {
    const s = p.take();
    s.m.position.set(at.x, at.y, at.z);
    s.m.material.color.set(color);
    s.m.material.rotation = Math.random() * 6;
    s.m.scale.setScalar(size);
    s.m.visible = true;
    s.life = s.max = life;
    s.vel.set(...vel);
    s.grow = grow; s.alpha = alpha; s.gravity = gravity;
  }
  const jitter = (k) => (Math.random() - .5) * k;

  return {
    group,
    tracer(from, to) {
      const t = tracers.take();
      t.from.copy(from);
      t.dir.subVectors(to, from);
      t.len = t.dir.length();
      t.dir.normalize();
      t.t = 0; t.life = t.len / 140;
      t.m.visible = t.len > 2;
    },
    flash(at, size = .35) { puff(flashes, at, { color: 0xffc766, size, life: .05 }); },
    impact(at, n) {
      dummy.position.set(at.x + n[0] * .012, at.y + n[1] * .012, at.z + n[2] * .012);
      dummy.lookAt(at.x + n[0], at.y + n[1], at.z + n[2]);
      dummy.updateMatrix();
      holes.setMatrixAt(hole++ % holes.count, dummy.matrix);
      holes.instanceMatrix.needsUpdate = true;
      for (let i = 0; i < 4; i++) puff(sparks, at, { color: 0xc8b088, size: .05 + Math.random() * .08, life: .35, vel: [n[0] * 2 + jitter(2), n[1] * 2 + 1 + jitter(2), n[2] * 2 + jitter(2)], gravity: 8, grow: .1 });
    },
    blood(at) {
      for (let i = 0; i < 6; i++) puff(sparks, at, { color: 0x8e0f0f, size: .08 + Math.random() * .08, life: .3, vel: [jitter(2.5), jitter(2), jitter(2.5)], gravity: 7 });
    },
    casing(at, right) {
      const s = shells[casing++ % shells.length];
      s.pos.copy(at);
      s.vel.set(right.x * 2 + jitter(.6), 2 + jitter(.6), right.z * 2 + jitter(.6));
      s.life = 1.6;
    },
    smoke(at) {
      for (let i = 0; i < 30; i++) {
        const p = { x: at.x + jitter(4), y: .4 + Math.random() * 2.2, z: at.z + jitter(4) };
        puff(clouds, p, { color: i % 2 ? 0xb4b4b0 : 0xc6c6c2, size: 2.4, life: 15, vel: [jitter(.08), jitter(.02), jitter(.08)], grow: .03, alpha: .93 });
      }
    },
    explosion(at) {
      puff(flashes, at, { color: 0xffaa44, size: 6, life: .25, grow: 8 });
      for (let i = 0; i < 30; i++) puff(sparks, at, { color: i % 3 ? 0xff8a2a : 0x554a40, size: .25 + Math.random() * .5, life: .8, vel: [jitter(12), Math.random() * 7, jitter(12)], gravity: 9, grow: .8 });
    },
    clear() {
      for (const p of [sparks, flashes, clouds]) for (const s of p.items) { s.life = 0; s.m.visible = false; }
      for (let i = 0; i < holes.count; i++) holes.setMatrixAt(i, dummy.matrix.makeScale(0, 0, 0));
      holes.instanceMatrix.needsUpdate = true;
    },
    update(dt) {
      for (const t of tracers.items) {
        if (!t.m.visible) continue;
        t.t += dt;
        const head = Math.min(t.len, t.t * 140), tail = Math.max(0, head - 4);
        t.m.position.copy(t.from).addScaledVector(t.dir, (head + tail) / 2);
        t.m.lookAt(t.from.x + t.dir.x * 1000, t.from.y + t.dir.y * 1000, t.from.z + t.dir.z * 1000);
        t.m.scale.z = Math.max(.01, head - tail);
        if (t.t > t.life) t.m.visible = false;
      }
      for (const p of [sparks, flashes, clouds]) for (const s of p.items) {
        if (s.life <= 0) continue;
        s.life -= dt;
        s.vel.y -= s.gravity * dt;
        s.m.position.addScaledVector(s.vel, dt);
        if (s.m.position.y < .03) s.m.position.y = .03;
        s.m.scale.addScalar(s.grow * dt);
        s.m.material.opacity = s.alpha * Math.min(1, s.life / Math.min(1.5, s.max));
        if (s.life <= 0) s.m.visible = false;
      }
      shells.forEach((s, i) => {
        if (s.life <= 0) return;
        s.life -= dt;
        s.vel.y -= 12 * dt;
        s.pos.addScaledVector(s.vel, dt);
        if (s.pos.y < .01) { s.pos.y = .01; s.vel.multiplyScalar(.4); s.vel.y = Math.abs(s.vel.y); }
        s.rot += dt * 12 * Math.min(1, s.vel.length());
        dummy.position.copy(s.pos);
        dummy.rotation.set(s.rot, 0, Math.PI / 2);
        dummy.scale.setScalar(s.life > 0 ? 1 : 0);
        dummy.updateMatrix();
        casings.setMatrixAt(i, dummy.matrix);
        casings.instanceMatrix.needsUpdate = true;
      });
    },
  };
}
