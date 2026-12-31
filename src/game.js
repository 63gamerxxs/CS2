// Match flow, combat, grenades, bomb and bot AI.
import { Group, Mesh, LOD, BoxGeometry, SphereGeometry, MeshLambertMaterial, MeshBasicMaterial, HemisphereLight, DirectionalLight, Color, Vector3, Scene } from 'three';
import { SPAWNS, SIZE, rng } from './maps.js';
import { walkable, center, cellOf, raycast, lineOfSight, findPath } from './nav.js';
import { move, MOVE } from './movement.js';
import { WEAPONS, GEAR, T, HALF, START_MONEY, damage, clampMoney, lossBonus, winReward, matchWinner } from './rules.js';
import { soldier, animateSoldier, viewModel, makeImpostor } from './models.js';

const LEVELS = {
  easy: { react: .75, error: .09, turn: 4, burst: 3 },
  normal: { react: .45, error: .055, turn: 7, burst: 4 },
  hard: { react: .24, error: .03, turn: 11, burst: 6 },
};
const NAMES = ['Vega', 'Rook', 'Mako', 'Juno', 'Flint', 'Sable', 'Orin', 'Dax', 'Nyx'];
export const SIDE_NAME = { T: 'Attackers', CT: 'Defenders' };
const angleDiff = (a, b) => Math.atan2(Math.sin(a - b), Math.cos(a - b));
const dirFrom = (yaw, pitch) => new Vector3(-Math.sin(yaw) * Math.cos(pitch), Math.sin(pitch), -Math.cos(yaw) * Math.cos(pitch));
const dist2d = (a, b) => Math.hypot(a.x - b.x, a.z - b.z);

export function createGame({ map, world, renderer, scene, camera, fx, audio, hud, settings, side, level }) {
  const skill = LEVELS[level], random = rng(Date.now() & 0xffff);
  const pick = (list) => list[(random() * list.length) | 0];
  const root = new Group();
  scene.add(root);
  const hemi = new HemisphereLight(new Color(...map.theme.amb).multiplyScalar(2.2), 0x80705a, 1.5);
  const sun = new DirectionalLight(new Color(...map.theme.sun), 1.7);
  sun.position.copy(world.sunDir).multiplyScalar(50);
  root.add(hemi, sun);

  const cells = (test) => {
    const out = [];
    for (let j = 0; j < SIZE; j++) for (let i = 0; i < SIZE; i++) if (walkable(map, i, j) && test(map.grid[j][i], i, j)) out.push([i, j]);
    return out;
  };
  const sites = { A: cells((c) => c === 'A'), B: cells((c) => c === 'B') };
  const pointOf = ([i, j]) => { const [x, z] = center(i, j); return { x, z }; };
  const siteAt = (p) => { const [i, j] = cellOf(p.x, p.z), c = map.grid[j]?.[i]; return c === 'A' || c === 'B' ? c : null; };

  // Contact shadows ground the dynamic models in the baked scene.
  const blobGeo = new BoxGeometry(.7, .002, .7), blobMat = new MeshBasicMaterial({ color: 0, transparent: true, opacity: .28, depthWrite: false });

  const impostors = Object.fromEntries(['T', 'CT'].map((s) => [s, makeImpostor(renderer, soldier(s).low, { width: 1.6, height: 2 })]));

  function makeBody(actor) {
    if (actor.body) root.remove(actor.body.lod, actor.body.blob);
    const s = soldier(actor.team), imp = impostors[actor.team];
    const card = new Mesh(imp.geometry(), imp.material), lod = new LOD();
    s.rig.rotation.order = s.low.rotation.order = 'YXZ';
    lod.addLevel(s.rig, 0); lod.addLevel(s.low, 17); lod.addLevel(card, 36); // level of detail + billboard impostor
    const blob = new Mesh(blobGeo, blobMat);
    root.add(lod, blob);
    actor.body = { ...s, lod, card, blob, view: -1 };
  }

  // ---- actors ---------------------------------------------------------------
  const newActor = (i) => ({
    id: i, name: i === 0 ? 'You' : NAMES[i - 1], bot: i !== 0, team: i < 5 ? side : side === 'T' ? 'CT' : 'T',
    pos: { x: 0, y: 0, z: 0 }, vel: { x: 0, y: 0, z: 0 }, ground: true, height: MOVE.height, yaw: 0, pitch: 0,
    money: START_MONEY, kills: 0, deaths: 0, alive: false,
  });
  const actors = Array.from({ length: 10 }, (_, i) => newActor(i)), player = actors[0];

  function loadout(a) {
    a.primary = null; a.secondary = 'p9'; a.armor = 0; a.kit = false;
    a.nades = { he: 0, flash: 0, smoke: 0 }; a.ammo = {}; refill(a, 'p9');
  }
  const refill = (a, id) => { a.ammo[id] = { mag: WEAPONS[id].mag, reserve: WEAPONS[id].reserve }; };
  const current = (a) => (a.slot === 0 ? a.primary : a.slot === 1 ? a.secondary : 'knife');
  function equip(a, slot) {
    if (slot === 0 && !a.primary) return;
    a.slot = slot; a.reloading = 0; a.draw = .45; a.scope = 0; a.cool = .45;
    if (a === player) { showViewModel(current(a)); audio.play('draw', { vol: .5 }); }
  }

  // ---- viewmodel ------------------------------------------------------------
  const viewScene = new Scene();
  viewScene.environment = scene.userData.env;
  viewScene.environmentIntensity = .55;
  const viewSun = new DirectionalLight(new Color(...map.theme.sun), 2.2);
  viewSun.position.set(.5, 1, .4);
  const muzzleLight = new DirectionalLight(0xffb45a, 0);
  muzzleLight.position.set(0, .2, -1);
  viewScene.add(viewSun, muzzleLight, new HemisphereLight(0xdde8ff, 0x665844, .7));
  const views = new Map();
  let view = null, kick = 0, swing = 0, inspect = 0, throwing = 0, bob = 0, sway = { x: 0, y: 0 };
  function showViewModel(id) {
    const key = `${id}:${player.team}`;
    if (!views.has(key)) views.set(key, viewModel(id, player.team));
    if (view) viewScene.remove(view.root);
    view = views.get(key);
    viewScene.add(view.root);
    kick = swing = inspect = 0;
  }

  // ---- state ----------------------------------------------------------------
  const score = { T: 0, CT: 0 };
  let roundNo = 0, phase = 'freeze', clock = 0, time = 0, streak = { T: 0, CT: 0 }, bomb = {}, smokes = [], grenades = [], targetSite = 'A', done = false;

  const bombMesh = new Group();
  bombMesh.add(new Mesh(new BoxGeometry(.34, .1, .24), new MeshLambertMaterial({ color: 0x6b5a32 })));
  const led = new Mesh(new SphereGeometry(.025, 8, 6), new MeshBasicMaterial({ color: 0xff2020 }));
  led.position.set(.1, .07, 0);
  bombMesh.add(led);
  root.add(bombMesh);
  const nadeGeo = new SphereGeometry(.07, 8, 6), nadeMat = new MeshLambertMaterial({ color: 0x3c4a30 });

  function startRound() {
    roundNo++;
    if (roundNo === HALF + 1) {
      for (const a of actors) { a.team = a.team === 'T' ? 'CT' : 'T'; a.money = START_MONEY; a.alive = false; }
      [score.T, score.CT] = [score.CT, score.T];
      streak = { T: 0, CT: 0 };
      views.clear();
      hud.message('HALF TIME', 'Switching sides');
    }
    fx.clear();
    smokes = [];
    grenades.forEach((g) => root.remove(g.mesh));
    grenades = [];
    phase = 'freeze'; clock = T.freeze;
    targetSite = random() < .5 ? 'A' : 'B';
    const spawnIndex = { T: 0, CT: 0 };
    for (const a of actors) {
      if (!a.alive) loadout(a); // the dead lose their gear
      const [i, j] = SPAWNS[a.team][spawnIndex[a.team]++];
      Object.assign(a.pos, pointOf([i, j]), { y: 0 });
      Object.assign(a.vel, { x: 0, y: 0, z: 0 });
      a.ground = true; a.height = MOVE.height;
      a.hp = 100; a.alive = true; a.pitch = 0; a.yaw = a.team === 'T' ? 0 : Math.PI;
      for (const id of [a.primary, a.secondary]) if (id) refill(a, id);
      Object.assign(a, { cool: 0, reloading: 0, shots: 0, punchP: 0, punchY: 0, blind: 0, dead: 0, shotAnim: 0, phase: 0, scope: 0, target: null, seen: 0, path: [], think: random() * .2, using: 0, heard: null, stuck: 0 });
      a.slot = a.primary ? 0 : 1; a.draw = .45;
      if (a.bot) { makeBody(a); botBuy(a); }
    }
    assignPosts();
    showViewModel(current(player));
    const attackers = actors.filter((a) => a.team === 'T');
    bomb = { carrier: pick(attackers), dropped: null, planted: null, beep: 0 };
    hud.message(`ROUND ${roundNo}`, `${SIDE_NAME[player.team]}${bomb.carrier === player ? ' · you carry the bomb' : ''}`);
    hud.openBuy();
  }

  function assignPosts() {
    let k = 0;
    for (const a of actors) {
      if (!a.bot) continue;
      const site = a.team === 'CT' ? (k++ % 2 ? 'A' : 'B') : targetSite;
      a.post = pointOf(pick(sites[site]));
    }
  }

  // ---- economy --------------------------------------------------------------
  function buy(a, id) {
    if (!a.alive || (a === player && phase !== 'freeze' && !(phase === 'live' && clock > T.round - 15))) return false;
    const w = WEAPONS[id], g = GEAR[id], item = w ?? g;
    if (!item || item.price > a.money || (item.side && item.side !== a.team)) return false;
    if (w) {
      if (w.slot === 1) a.secondary = id; else a.primary = id;
      refill(a, id);
      a.money -= w.price;
      equip(a, w.slot);
    } else {
      if (id === 'armor') { if (a.armor >= 100) return false; a.armor = 100; }
      else if (id === 'kit') { if (a.kit) return false; a.kit = true; }
      else { if (a.nades[id] >= (id === 'flash' ? 2 : 1)) return false; a.nades[id]++; }
      a.money -= g.price;
    }
    if (a === player) audio.play('buy');
    return true;
  }
  function botBuy(a) {
    const rifle = a.team === 'T' ? 'vk47' : 'cr4';
    if (!a.primary) {
      if (a.money >= 5750 && random() < .2) buy(a, 'lr50');
      else if (a.money >= WEAPONS[rifle].price + 650) buy(a, rifle);
      else if (a.money >= 2000 && random() < .6) buy(a, random() < .7 ? 'smg' : 'shotgun');
    }
    if (a.money >= 1000 && a.armor < 100) buy(a, 'armor');
    if (a.team === 'CT' && a.money > 1500) buy(a, 'kit');
    if (a.money > 1200 && random() < .4) buy(a, pick(['he', 'flash', 'smoke']));
    a.slot = a.primary ? 0 : 1;
  }

  // ---- combat ---------------------------------------------------------------
  const eye = (a) => ({ x: a.pos.x, y: a.pos.y + a.height * .9, z: a.pos.z });
  function smoked(a, b) {
    const dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z, len2 = dx * dx + dy * dy + dz * dz || 1;
    return smokes.some((s) => {
      const t = Math.max(0, Math.min(1, ((s.x - a.x) * dx + (s.y - a.y) * dy + (s.z - a.z) * dz) / len2));
      return Math.hypot(a.x + dx * t - s.x, a.y + dy * t - s.y, a.z + dz * t - s.z) < 2.4;
    });
  }
  const canSee = (a, b) => { const p = eye(a), q = eye(b); return lineOfSight(world.collide, p, q) && !smoked(p, q); };

  // Ray against head sphere, then body and leg cylinders. Returns {dist, part} or null.
  function hitActor(a, o, d, max) {
    const h = a.height, hx = a.pos.x - o.x, hy = a.pos.y + h * .91 - o.y, hz = a.pos.z - o.z;
    const th = hx * d.x + hy * d.y + hz * d.z;
    if (th > 0 && th < max && hx * hx + hy * hy + hz * hz - th * th < .0256) return { dist: th, part: 'head' };
    const flat = d.x * d.x + d.z * d.z;
    if (flat < 1e-6) return null;
    const t = (hx * d.x + hz * d.z) / flat;
    if (t <= 0 || t >= max) return null;
    const off = Math.hypot(o.x + d.x * t - a.pos.x, o.z + d.z * t - a.pos.z), y = o.y + d.y * t - a.pos.y;
    if (y < 0 || y > h * .85 || off > (y > h * .5 ? .32 : .24)) return null;
    return { dist: t, part: y > h * .5 ? 'body' : 'legs' };
  }

  function hurt(victim, amount, attacker, weapon, part) {
    if (!victim.alive || phase === 'done') return;
    victim.hp -= amount;
    if (victim === player) {
      const a = attacker.pos;
      hud.damage(angleDiff(Math.atan2(-(a.x - player.pos.x), -(a.z - player.pos.z)), player.yaw));
      audio.play('hurt');
      player.punchP += .02;
    } else if (victim.bot && !victim.target) victim.heard = { x: attacker.pos.x, z: attacker.pos.z, t: 3 };
    if (victim.hp > 0) return;
    victim.hp = 0; victim.alive = false; victim.dead = 0; victim.deaths++; victim.scope = 0;
    if (attacker.team !== victim.team) {
      attacker.kills++;
      attacker.money = clampMoney(attacker.money + (WEAPONS[weapon]?.kill ?? 300));
    }
    hud.feed(attacker.name, victim.name, WEAPONS[weapon]?.name ?? 'Grenade', part === 'head', attacker.team);
    if (bomb.carrier === victim) { bomb.carrier = null; bomb.dropped = { x: victim.pos.x, z: victim.pos.z }; }
  }

  function fire(a) {
    const id = current(a), w = WEAPONS[id], ammo = a.ammo[id];
    if (a.cool > 0 || a.reloading > 0 || !a.alive || phase === 'freeze') return;
    if (!w.melee && ammo.mag <= 0) { reload(a); if (a === player) audio.play('dry'); a.cool = .2; return; }
    a.cool = 60 / w.rpm;
    a.shotAnim = 1;
    const mine = a === player, from = new Vector3().copy(eye(a));
    if (w.melee) { audio.play('knife', { at: a.pos }); if (mine) swing = 1; }
    else {
      ammo.mag--;
      audio.play(id, { at: mine ? undefined : a.pos, vol: mine ? .8 : 1, range: 70 });
      for (const o of actors) if (o.bot && o.alive && o.team !== a.team && !o.target && dist2d(o.pos, a.pos) < 28) o.heard = { x: a.pos.x, z: a.pos.z, t: 3 };
    }
    const moving = Math.hypot(a.vel.x, a.vel.z) / MOVE.run;
    const base = id === 'lr50' && a.scope ? w.scoped : w.spread;
    const spread = base + (w.melee ? 0 : (moving > .35 ? moving * .04 : 0) + (a.ground ? 0 : .09)) * (id === 'shotgun' ? .3 : 1);
    let hitSomeone = null;
    for (let p = 0; p < (w.pellets ?? 1); p++) {
      const dir = dirFrom(a.yaw + a.punchY, a.pitch + a.punchP);
      const s = spread * (a.height < MOVE.height ? .65 : 1) * Math.sqrt(random()), ang = random() * Math.PI * 2;
      const right = new Vector3().crossVectors(dir, new Vector3(0, 1, 0)).normalize(), up = new Vector3().crossVectors(right, dir);
      dir.addScaledVector(right, Math.cos(ang) * s).addScaledVector(up, Math.sin(ang) * s).normalize();
      const max = w.range ?? 120;
      const wall = raycast(world.collide, from.x, from.y, from.z, dir.x, dir.y, dir.z, max);
      let best = wall?.dist ?? max, victim = null, part = null;
      for (const o of actors) {
        if (!o.alive || o === a || o.team === a.team) continue;
        const h = hitActor(o, from, dir, best);
        if (h) { best = h.dist; victim = o; part = h.part; }
      }
      const end = from.clone().addScaledVector(dir, best);
      if (victim) {
        fx.blood(end);
        hurt(victim, damage(id, best, part, victim.armor > 0), a, id, part);
        if (victim.armor) victim.armor = Math.max(0, victim.armor - 9);
        hitSomeone = part === 'head' ? 'head' : hitSomeone ?? part;
      } else if (wall) fx.impact(end, wall.normal);
      if (!w.melee && (mine ? ammo.mag % 2 === 0 : p === 0)) fx.tracer(from.clone().addScaledVector(dir, 1.2).add(new Vector3(0, -.12, 0)), end);
    }
    if (hitSomeone && mine) { hud.hit(hitSomeone === 'head'); audio.play(hitSomeone === 'head' ? 'head' : 'hit'); }
    if (!w.melee) {
      const n = a.shots++;
      // Learnable spray pattern: climbs first, then sweeps side to side.
      a.punchP = Math.min(.22, a.punchP + w.recoil * (n < 9 ? 1 : .25));
      a.punchY += w.recoil * Math.sin(n * .45) * (n < 4 ? .2 : .8);
      const right = { x: Math.cos(a.yaw), z: -Math.sin(a.yaw) };
      const muzzle = from.clone().addScaledVector(dirFrom(a.yaw, a.pitch), .7).add(new Vector3(right.x * .16, -.14, right.z * .16));
      if (mine) { kick = Math.min(1.6, kick + 1); muzzleLight.intensity = 6; fx.casing(muzzle, right); if (id === 'lr50') a.scope = 0; }
      else { fx.flash(muzzle, .5); fx.casing(muzzle, right); }
    }
    inspect = mine ? 0 : inspect;
  }

  function reload(a) {
    const id = current(a), w = WEAPONS[id], ammo = a.ammo[id];
    if (w.melee || a.reloading > 0 || ammo.mag >= w.mag || ammo.reserve <= 0) return;
    a.reloading = w.reload; a.scope = 0;
    if (a === player) audio.play('reload', { rate: 1.4 / w.reload });
  }

  function throwNade(a, type) {
    if (!a.alive || a.nades[type] <= 0 || a.cool > 0) return;
    a.nades[type]--; a.cool = .8;
    const dir = dirFrom(a.yaw, a.pitch + .12), mesh = new Mesh(nadeGeo, nadeMat);
    const pos = new Vector3().copy(eye(a));
    mesh.position.copy(pos);
    root.add(mesh);
    grenades.push({ type, owner: a, pos, vel: dir.multiplyScalar(15), t: type === 'smoke' ? 2 : 1.6, mesh });
    if (a === player) throwing = 1;
  }

  function updateGrenades(dt) {
    for (const g of grenades) {
      g.t -= dt;
      g.vel.y -= MOVE.gravity * dt;
      const speed = g.vel.length(), d = g.vel.clone().divideScalar(speed || 1);
      const h = raycast(world.collide, g.pos.x, g.pos.y, g.pos.z, d.x, d.y, d.z, speed * dt + .08);
      if (h) {
        const n = new Vector3(...h.normal);
        g.vel.reflect(n).multiplyScalar(.45);
        if (speed > 2) audio.play('bounce', { at: g.pos, vol: .6 });
      } else g.pos.addScaledVector(g.vel, dt);
      g.pos.y = Math.max(.07, g.pos.y);
      g.mesh.position.copy(g.pos);
      if (g.t > 0) continue;
      root.remove(g.mesh);
      const at = { x: g.pos.x, y: g.pos.y + .3, z: g.pos.z };
      if (g.type === 'smoke') { fx.smoke(at); smokes.push({ x: at.x, y: 1.3, z: at.z, t: 14 }); audio.play('smoke', { at }); }
      else if (g.type === 'he') {
        fx.explosion(at); audio.play('explode', { at, range: 80 });
        for (const o of actors) {
          const d2 = Math.hypot(o.pos.x - at.x, o.pos.y + 1 - at.y, o.pos.z - at.z);
          if (o.alive && d2 < 8 && (o.team !== g.owner.team || o === g.owner) && lineOfSight(world.collide, at, eye(o)))
            hurt(o, Math.round(98 * (1 - d2 / 8) * (o.armor ? .6 : 1)), g.owner, 'he');
        }
      } else {
        fx.flash(at, 4); audio.play('flash', { at });
        for (const o of actors) {
          const e = eye(o);
          if (!o.alive || !lineOfSight(world.collide, at, e) || smoked(at, e)) continue;
          const to = Math.atan2(-(at.x - e.x), -(at.z - e.z)), facing = Math.abs(angleDiff(to, o.yaw)) < 1.2;
          const power = Math.max(0, 1 - dist2d(at, e) / 30) * (facing ? 1 : .25);
          o.blind = Math.max(o.blind, power * 3.5);
        }
      }
    }
    grenades = grenades.filter((g) => g.t > 0);
    smokes = smokes.filter((s) => (s.t -= dt) > 0);
  }

  // ---- bomb and rounds ------------------------------------------------------
  function endRound(winner, reason) {
    if (phase !== 'live') return;
    phase = 'over'; clock = T.over;
    score[winner]++;
    const loser = winner === 'T' ? 'CT' : 'T';
    streak[winner] = 0; streak[loser]++;
    for (const a of actors) a.money = clampMoney(a.money + (a.team === winner ? winReward(reason) : lossBonus(streak[loser])));
    const why = { elim: 'Enemy team eliminated', bomb: 'The bomb detonated', defuse: 'The bomb was defused', time: 'Time ran out' }[reason];
    hud.message(`${SIDE_NAME[winner].toUpperCase()} WIN`, why);
    audio.play(winner === player.team ? 'win' : 'lose');
  }

  const canPlant = (a) => bomb.carrier === a && !bomb.planted && a.ground && !!siteAt(a.pos);
  const canDefuse = (a) => a.team === 'CT' && !!bomb.planted && a.ground && dist2d(a.pos, bomb.planted.pos) < 1.8;

  function useBomb(a, held, dt) {
    const planting = canPlant(a), defusing = canDefuse(a);
    if (!held || (!planting && !defusing) || phase !== 'live') { a.using = 0; return 0; }
    if (!a.using) audio.play(planting ? 'plant' : 'defuse', { at: a.pos });
    a.using += dt;
    a.vel.x = a.vel.z = 0;
    const need = planting ? T.plant : a.kit ? T.defuseKit : T.defuse;
    if (a.using >= need) {
      a.using = 0;
      if (planting) {
        bomb.planted = { pos: { x: a.pos.x, z: a.pos.z }, site: siteAt(a.pos), t: T.bomb };
        bomb.carrier = null;
        clock = T.bomb;
        a.money = clampMoney(a.money + 300);
        hud.message('BOMB PLANTED', `Site ${bomb.planted.site}`);
        for (const o of actors) if (o.bot) o.path = [];
      } else { a.money = clampMoney(a.money + 300); endRound('CT', 'defuse'); }
      return 0;
    }
    return a.using / need;
  }

  function updateBomb(dt) {
    if (bomb.dropped) for (const a of actors) if (a.alive && a.team === 'T' && dist2d(a.pos, bomb.dropped) < 1.2) {
      bomb.carrier = a; bomb.dropped = null;
      if (a === player) hud.message('', 'You picked up the bomb');
      break;
    }
    const at = bomb.planted?.pos ?? bomb.dropped;
    bombMesh.visible = !!at;
    if (at) bombMesh.position.set(at.x, .06, at.z);
    led.visible = time % .8 < .4;
    if (!bomb.planted || phase !== 'live') return;
    bomb.planted.t -= dt;
    bomb.beep -= dt;
    if (bomb.beep <= 0) { bomb.beep = Math.max(.12, bomb.planted.t / T.bomb); audio.play('beep', { at, range: 70 }); }
    if (bomb.planted.t <= 0) {
      const p = { x: at.x, y: 1, z: at.z };
      fx.explosion(p); audio.play('explode', { vol: 1 });
      endRound('T', 'bomb');
      for (const o of actors) if (o.alive && Math.hypot(o.pos.x - at.x, o.pos.z - at.z) < 14) {
        o.hp = 0; o.alive = false; o.dead = 0; o.deaths++;
      }
    }
  }

  function checkRound() {
    const alive = (team) => actors.some((a) => a.alive && a.team === team);
    if (bomb.planted) { if (!alive('CT')) endRound('T', 'elim'); return; }
    if (!alive('CT')) endRound('T', 'elim');
    else if (!alive('T')) endRound('CT', 'elim');
    else if (clock <= 0) endRound('CT', 'time');
  }

  // ---- bots -----------------------------------------------------------------
  function botGoal(a) {
    if (a.heard?.t > 0 && !bomb.planted && bomb.carrier !== a) return a.heard;
    if (a.team === 'T') {
      if (bomb.planted) return { x: bomb.planted.pos.x + ((a.id % 3) - 1) * 4, z: bomb.planted.pos.z + ((a.id % 2) * 8 - 4) };
      if (bomb.dropped) return bomb.dropped;
      return a.post;
    }
    return bomb.planted ? bomb.planted.pos : a.post;
  }

  function botUpdate(a, dt) {
    a.think -= dt;
    if (a.heard) a.heard.t -= dt;
    if (a.think <= 0) {
      a.think = .15;
      let best = null, bestD = Infinity;
      for (const o of actors) {
        if (!o.alive || o.team === a.team) continue;
        const d = dist2d(a.pos, o.pos);
        const facing = Math.abs(angleDiff(Math.atan2(-(o.pos.x - a.pos.x), -(o.pos.z - a.pos.z)), a.yaw)) < 1.05;
        if (d < bestD && d < 55 && (facing || d < 5 || a.target === o) && a.blind < .5 && canSee(a, o)) { best = o; bestD = d; }
      }
      if (best !== a.target) { a.target = best; a.seen = 0; }
    }

    const input = { wx: 0, wz: 0, speed: MOVE.run * WEAPONS[current(a)].speed, jump: false, crouch: false };
    let wantYaw = a.yaw, wantPitch = 0;
    const t = a.target?.alive ? a.target : null;
    if (t) {
      a.seen += dt;
      const from = eye(a), aimY = t.pos.y + t.height * (level === 'hard' && a.seen > .8 ? .9 : .68);
      wantYaw = Math.atan2(-(t.pos.x - from.x), -(t.pos.z - from.z));
      wantPitch = Math.atan2(aimY - from.y, dist2d(from, t.pos));
      const err = skill.error * Math.max(.3, 1 - a.seen * .5);
      wantYaw += Math.sin(time * 5.3 + a.id * 7) * err;
      wantPitch += Math.cos(time * 4.1 + a.id * 3) * err * .6;
      if (a.seen > skill.react && Math.abs(angleDiff(wantYaw, a.yaw)) < .12) {
        const auto = WEAPONS[current(a)].auto;
        if (!auto || (a.shots % (skill.burst + 1)) < skill.burst) fire(a);
        else { a.shots++; a.cool = .28; }
      }
      if (level !== 'easy' && dist2d(a.pos, t.pos) > 14) input.crouch = a.id % 3 === 0;
    } else {
      a.shots = 0;
      const goal = botGoal(a);
      if (!a.path.length || !a.goal || dist2d(a.goal, goal) > 3) { a.goal = { x: goal.x, z: goal.z }; a.path = findPath(map, a.pos, goal); }
      while (a.path.length && dist2d(a.pos, a.path[0]) < .7) a.path.shift();
      const next = a.path[0];
      if (next && dist2d(a.pos, goal) > 1.3) {
        input.wx = next.x - a.pos.x; input.wz = next.z - a.pos.z;
        wantYaw = Math.atan2(-input.wx, -input.wz);
        const slow = Math.hypot(a.vel.x, a.vel.z) < 1;
        a.stuck = slow ? a.stuck + dt : 0;
        if (a.stuck > .4) { input.jump = true; input.wx += Math.sin(time * 3 + a.id) * 2; input.wz += Math.cos(time * 3 + a.id) * 2; }
        if (a.stuck > 1.5) { a.path = []; a.stuck = 0; }
      } else if (a.team === 'CT' && !bomb.planted) wantYaw = Math.PI + Math.sin(time * .5 + a.id) * 1.3;
      else wantYaw += dt * .8;
      if (a.ammo[current(a)].mag < WEAPONS[current(a)].mag * .4) reload(a);
      if (a.slot !== 2 && a.ammo[current(a)].mag === 0 && a.ammo[current(a)].reserve === 0) a.slot = a.slot === 0 ? 1 : 2;
    }
    const turn = Math.min(1, skill.turn * dt);
    a.yaw += angleDiff(wantYaw, a.yaw) * turn;
    a.pitch += (wantPitch - a.pitch) * turn;
    const busy = useBomb(a, (canPlant(a) && (!t || a.seen > 3)) || (canDefuse(a) && !t), dt);
    if (phase === 'freeze' || busy) { input.wx = input.wz = 0; input.jump = false; a.stuck = 0; }
    if (busy) input.crouch = true;
    move(a, input, world.collide, dt);
  }

  // ---- player ---------------------------------------------------------------
  let stepDist = 0, progress = 0;
  function playerUpdate(input, dt) {
    const a = player;
    const zoom = a.scope ? WEAPONS.lr50.zoom[a.scope - 1] / 75 : 1;
    let sens = settings.sensitivity * zoom;
    // Touch aim assist: slow the look speed over an enemy.
    const target = crosshairTarget();
    if (target && settings.assist) sens *= .6;
    a.yaw -= input.lookX * sens * .0042;
    a.pitch = Math.max(-1.45, Math.min(1.45, a.pitch - input.lookY * sens * .0042));
    sway.x += (Math.max(-1, Math.min(1, input.lookX / 25)) - sway.x) * Math.min(1, dt * 8);
    sway.y += (Math.max(-1, Math.min(1, input.lookY / 25)) - sway.y) * Math.min(1, dt * 8);

    for (const ev of input.events) {
      if (ev === 'reload') reload(a);
      else if (ev === 'scope' && current(a) === 'lr50' && !a.reloading) a.scope = (a.scope + 1) % 3;
      else if (ev === 'switch') { const order = [0, 1, 2].filter((s) => s !== 0 || a.primary); equip(a, order[(order.indexOf(a.slot) + 1) % order.length]); }
      else if (ev.startsWith?.('slot')) equip(a, +ev[4]);
      else if (ev === 'inspect') inspect = 2.4;
      else if (phase === 'live' && a.nades[ev] !== undefined) throwNade(a, ev);
    }

    const fx0 = -Math.sin(a.yaw), fz0 = -Math.cos(a.yaw), rx = Math.cos(a.yaw), rz = -Math.sin(a.yaw);
    let strafe = input.moveX, fwd = input.moveY;
    // Auto-strafe: in the air, turning the view supplies the sideways input that bunny hopping needs.
    if (!a.ground && input.jump && settings.autoStrafe && Math.abs(input.lookX) > .5 && Math.abs(strafe) < .3) { strafe = Math.sign(input.lookX); fwd = 0; }
    const scoped = a.scope ? .5 : 1;
    const inp = {
      wx: rx * strafe + fx0 * fwd, wz: rz * strafe + fz0 * fwd,
      speed: MOVE.run * WEAPONS[current(a)].speed * (input.crouch ? .36 : 1) * scoped,
      jump: input.jump, crouch: input.crouch,
    };
    if (phase === 'freeze') { inp.wx = inp.wz = 0; inp.jump = false; }
    const r = move(a, inp, world.collide, dt);
    if (r.jumped) audio.play('jump', { vol: .5 });
    if (r.landed > 3) audio.play('land', { vol: Math.min(1, r.landed / 8) });
    const speed = Math.hypot(a.vel.x, a.vel.z);
    if (a.ground && speed > 2.5) { stepDist += speed * dt; if (stepDist > 1.9) { stepDist = 0; audio.play('step', { vol: .5 }); } }

    progress = useBomb(a, input.use, dt);

    const w = WEAPONS[current(a)];
    const autoFire = settings.autoFire && target && !w.melee;
    if (phase !== 'freeze' && !progress && (input.fire || autoFire) && (w.auto || input.firePressed || autoFire)) { a.draw = 0; fire(a); }
  }

  function crosshairTarget() {
    if (!player.alive || player.blind > 1) return null;
    const o = eye(player), d = dirFrom(player.yaw, player.pitch);
    const wall = raycast(world.collide, o.x, o.y, o.z, d.x, d.y, d.z, 80)?.dist ?? 80;
    return actors.find((a) => a.alive && a.team !== player.team && hitActor(a, o, d, wall) && !smoked(o, eye(a))) ?? null;
  }

  function tickActor(a, dt) {
    a.cool -= dt;
    a.draw = Math.max(0, a.draw - dt);
    a.blind = Math.max(0, a.blind - dt);
    a.shotAnim = Math.max(0, a.shotAnim - dt * 8);
    const settle = Math.exp(-dt * (a.cool > -.05 ? 2 : 9));
    a.punchP *= settle; a.punchY *= settle;
    if (a.cool < -.3) a.shots = 0;
    if (a.reloading > 0 && (a.reloading -= dt) <= 0) {
      const id = current(a), ammo = a.ammo[id], n = Math.min(WEAPONS[id].mag - ammo.mag, ammo.reserve);
      ammo.mag += n; ammo.reserve -= n;
    }
  }

  function poseBot(a, dt) {
    const b = a.body, speed = Math.hypot(a.vel.x, a.vel.z);
    if (!a.alive) a.dead += dt; else a.phase += speed * dt * 2.3;
    const seen = world.canSee(a.pos.x, a.pos.z); // occlusion culling for dynamic objects
    b.lod.visible = b.blob.visible = seen;
    b.lod.position.set(a.pos.x, a.pos.y, a.pos.z);
    b.blob.position.set(a.pos.x, a.pos.y + .012, a.pos.z);
    b.rig.rotation.y = b.low.rotation.y = a.yaw;
    animateSoldier(b, {
      time, phase: a.phase, speed: a.alive ? speed : 0, crouch: (MOVE.height - a.height) / (MOVE.height - MOVE.crouch),
      pitch: a.pitch, shot: a.shotAnim, reload: a.reloading > 0 ? 1 : 0, air: a.ground ? 0 : 1, dead: a.dead,
    });
    const bearing = Math.atan2(camera.position.x - a.pos.x, camera.position.z - a.pos.z);
    b.card.rotation.y = bearing;
    b.card.visible = a.alive;
    const v = ((Math.round((angleDiff(a.yaw, bearing) / (Math.PI * 2)) * 8) % 8) + 8) % 8;
    if (v !== b.view) { b.view = v; impostors[a.team].setView(b.card.geometry, v); }
  }

  function poseViewModel(dt) {
    const a = player, id = current(a), w = WEAPONS[id], speed = Math.hypot(a.vel.x, a.vel.z);
    if (a.ground) bob += speed * dt * 1.9;
    const amp = a.ground ? Math.min(1, speed / MOVE.run) : 0;
    kick *= Math.exp(-dt * 14); swing = Math.max(0, swing - dt * 3.2); inspect = Math.max(0, inspect - dt); throwing = Math.max(0, throwing - dt * 2.5);
    muzzleLight.intensity *= Math.exp(-dt * 30);
    const g = view.gun, pistol = w.slot === 1 || id === 'knife';
    g.position.set(.15, pistol ? -.13 : id === 'lr50' ? -.21 : -.165, pistol ? -.42 : -.38);
    g.rotation.set(0, .045, 0);
    // idle breathing, walk bob and look sway
    g.position.x += Math.sin(bob) * .012 * amp - sway.x * .018;
    g.position.y += -Math.abs(Math.cos(bob)) * .012 * amp + Math.sin(time * 1.6) * .0022 + sway.y * .012 - a.vel.y * .003;
    g.rotation.y += sway.x * .05; g.rotation.x += sway.y * .04;
    // recoil
    g.position.z += kick * (pistol ? .035 : .045); g.rotation.x += kick * (pistol ? .11 : .045); g.rotation.z += kick * Math.sin(time * 60) * .015;
    // draw: rises from below
    const d = a.draw / .45;
    g.position.y -= d * d * .25; g.rotation.x -= d * d * .9; g.rotation.z += d * .3;
    // bolt / slide / pump cycles
    view.bolt.position.z = id === 'shotgun' ? Math.sin(Math.max(0, Math.min(1, (60 / w.rpm - a.cool - .15) / .45)) * Math.PI) * .09 : Math.min(1, a.shotAnim) * .035;
    view.mag.position.set(0, 0, 0);
    if (view.left) view.left.position.copy(view.leftHome);
    if (a.reloading > 0) {
      const t = 1 - a.reloading / w.reload, tilt = Math.sin(Math.min(1, t * 1.15) * Math.PI);
      g.rotation.z += tilt * .55; g.rotation.x += tilt * .16; g.position.y -= tilt * .03;
      // magazine out (0.15-0.4), fresh one in (0.45-0.7), then charge the bolt
      const out = t < .15 ? 0 : t < .4 ? (t - .15) / .25 : t < .45 ? 1 : t < .7 ? 1 - (t - .45) / .25 : 0;
      view.mag.position.set(0, -out * .24, out * .03);
      if (view.left && t > .08 && t < .72) view.left.position.copy(view.leftHome).lerp(new Vector3(-.02, -.1 - out * .24, -.1), Math.min(1, (t - .08) / .1, (.72 - t) / .1));
      if (t > .76 && t < .92) view.bolt.position.z = Math.sin(((t - .76) / .16) * Math.PI) * .07;
    } else if (inspect > 0) {
      const t = 1 - inspect / 2.4, e = Math.sin(t * Math.PI);
      g.rotation.y += e * .9; g.rotation.z += Math.sin(t * Math.PI * 2) * .7; g.position.x -= e * .07; g.position.y += e * .03;
    }
    if (id === 'knife') {
      g.rotation.y += .25 - Math.sin((1 - swing) * Math.PI) * (swing ? 1.5 : 0);
      g.rotation.x += Math.sin((1 - swing) * Math.PI) * (swing ? -.6 : 0);
      g.position.z -= swing ? Math.sin((1 - swing) * Math.PI) * .12 : 0;
    }
    if (throwing) { g.position.y -= throwing * .3; g.rotation.x -= throwing * .8; }
  }

  function update(input, dt) {
    if (done) return;
    time += dt;
    clock -= dt;
    if (phase === 'freeze' && clock <= 0) { phase = 'live'; clock = T.round; hud.message('', 'GO GO GO'); }
    else if (phase === 'over' && clock <= 0) {
      const winner = matchWinner(score);
      if (winner) {
        done = true; phase = 'done';
        hud.finish(winner === 'DRAW' ? 'DRAW' : winner === player.team ? 'VICTORY' : 'DEFEAT', `${score[player.team]} : ${score[player.team === 'T' ? 'CT' : 'T']}`);
        return;
      }
      startRound();
    }
    for (const a of actors) {
      if (!a.alive) continue;
      tickActor(a, dt);
      if (a.bot) botUpdate(a, dt); else playerUpdate(input, dt);
    }
    updateGrenades(dt);
    updateBomb(dt);
    if (phase === 'live') checkRound();

    // camera: first person, or spectating a team mate once dead
    let watch = player;
    if (!player.alive) watch = actors.find((a) => a.alive && a.team === player.team) ?? player;
    const y = watch.pos.y + (watch === player && !player.alive ? .35 : watch.height * .9);
    camera.position.set(watch.pos.x, y, watch.pos.z);
    camera.rotation.set(watch.pitch + watch.punchP * .6, watch.yaw + watch.punchY * .6, 0, 'YXZ');
    const fov = player.alive && player.scope ? WEAPONS.lr50.zoom[player.scope - 1] : settings.fov;
    if (camera.fov !== fov) { camera.fov = fov; camera.updateProjectionMatrix(); }
    audio.listen(watch.pos.x, watch.pos.z, watch.yaw);

    for (const a of actors) if (a.bot) { poseBot(a, dt); if (a === watch) a.body.lod.visible = false; }
    if (view) poseViewModel(dt);
    const shade = world.shade(watch.pos.x, watch.pos.z);
    viewSun.intensity += (2.4 * shade - viewSun.intensity) * Math.min(1, dt * 6);

    const carrying = bomb.carrier === player, w = WEAPONS[current(player)], ammo = player.ammo[current(player)];
    hud.update({
      time: phase === 'over' ? 0 : Math.max(0, clock), planted: !!bomb.planted, freeze: phase === 'freeze',
      score, player, weapon: w.name, ammo: w.melee ? null : ammo, progress,
      prompt: canPlant(player) ? 'Hold USE to plant' : canDefuse(player) ? 'Hold USE to defuse' : carrying ? 'You have the bomb' : '',
      scope: player.alive ? player.scope : 0, spectating: watch === player ? '' : watch.name,
      spread: w.spread + Math.hypot(player.vel.x, player.vel.z) * .004 + player.punchP * .2,
      speed: Math.hypot(player.vel.x, player.vel.z), actors, map,
      bombAt: bomb.planted?.pos ?? bomb.dropped, spotted: actors.filter((a) => a.alive && a.team !== player.team && watch.alive && canSee(watch, a)),
      canBuy: player.alive && (phase === 'freeze' || (phase === 'live' && clock > T.round - 15 && !bomb.planted)),
    });
  }

  startRound();
  return {
    update,
    buy: (id) => buy(player, id),
    player,
    viewScene,
    get showView() { return player.alive && !player.scope; },
    actors,
    get state() { return { phase, round: roundNo, score, planted: !!bomb.planted, done }; },
    dispose() {
      scene.remove(root);
      for (const i of Object.values(impostors)) { i.target.dispose(); i.material.dispose(); }
    },
  };
}
