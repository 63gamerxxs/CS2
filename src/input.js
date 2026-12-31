// Touch controls (multi-touch) with keyboard and mouse for desktop.
const $ = (s) => document.querySelector(s);

export function createInput(canvas) {
  const keys = new Set(), held = {}, state = { lookX: 0, lookY: 0, events: [], crouchOn: false };
  const stickZone = $('#stickZone'), stick = $('#stick'), nub = stick.firstElementChild;
  let stickId = null, origin, joy = { x: 0, y: 0 }, pressed = false;
  const looks = new Map();

  const capture = (el, e) => { try { el.setPointerCapture(e.pointerId); } catch { /* pointer already gone */ } };
  function drag(el, e) { looks.set(e.pointerId, [e.clientX, e.clientY]); capture(el, e); }
  function dragMove(e) {
    const last = looks.get(e.pointerId);
    if (!last) return;
    state.lookX += e.clientX - last[0]; state.lookY += e.clientY - last[1];
    looks.set(e.pointerId, [e.clientX, e.clientY]);
  }
  const look = $('#look');
  look.addEventListener('pointerdown', (e) => { if (e.pointerType !== 'mouse') drag(look, e); });
  look.addEventListener('pointermove', dragMove);
  for (const type of ['pointerup', 'pointercancel']) look.addEventListener(type, (e) => looks.delete(e.pointerId));

  stickZone.addEventListener('pointerdown', (e) => {
    stickId = e.pointerId; capture(stickZone, e);
    origin = [e.clientX, e.clientY];
    const r = stickZone.getBoundingClientRect();
    stick.style.left = `${e.clientX - r.left - 55}px`;
    stick.style.bottom = `${r.bottom - e.clientY - 55}px`;
  });
  stickZone.addEventListener('pointermove', (e) => {
    if (e.pointerId !== stickId) return;
    let dx = (e.clientX - origin[0]) / 50, dy = (e.clientY - origin[1]) / 50;
    const d = Math.hypot(dx, dy);
    if (d > 1) { dx /= d; dy /= d; }
    joy = { x: dx, y: -dy };
    nub.style.translate = `${dx * 40}px ${dy * 40}px`;
  });
  for (const type of ['pointerup', 'pointercancel']) stickZone.addEventListener(type, (e) => {
    if (e.pointerId !== stickId) return;
    stickId = null; joy = { x: 0, y: 0 }; nub.style.translate = '0 0';
  });

  for (const b of document.querySelectorAll('#controls button')) {
    const { hold, tap, toggle } = b.dataset;
    b.addEventListener('pointerdown', (e) => {
      e.preventDefault();
      if (tap) state.events.push(tap);
      else if (toggle) { state.crouchOn = !state.crouchOn; b.classList.toggle('on', state.crouchOn); }
      else {
        (held[hold] ??= new Set()).add(e.pointerId);
        b.classList.add('on');
        if (hold === 'fire') pressed = true;
        if (hold !== 'use') drag(b, e); // fire and jump buttons also steer, needed for spraying and air strafing
        else capture(b, e);
      }
    });
    b.addEventListener('pointermove', dragMove);
    for (const type of ['pointerup', 'pointercancel']) b.addEventListener(type, (e) => {
      looks.delete(e.pointerId);
      if (hold) { held[hold]?.delete(e.pointerId); b.classList.remove('on'); }
    });
  }

  const KEYS = { KeyR: 'reload', KeyQ: 'switch', KeyF: 'inspect', KeyG: 'he', KeyH: 'flash', KeyJ: 'smoke', Digit1: 'slot0', Digit2: 'slot1', Digit3: 'slot2' };
  addEventListener('keydown', (e) => {
    keys.add(e.code);
    if (KEYS[e.code] && !e.repeat) state.events.push(KEYS[e.code]);
    if (e.code === 'Space') e.preventDefault();
  });
  addEventListener('keyup', (e) => keys.delete(e.code));
  addEventListener('blur', () => { keys.clear(); for (const s of Object.values(held)) s.clear(); });
  look.addEventListener('mousedown', (e) => {
    if (e.sourceCapabilities?.firesTouchEvents) return;
    if (!document.pointerLockElement) { canvas.requestPointerLock?.()?.catch?.(() => {}); return; }
    if (e.button === 2) state.events.push('scope');
  });
  addEventListener('mousedown', (e) => { if (document.pointerLockElement && e.button === 0) { keys.add('Mouse0'); pressed = true; } });
  addEventListener('mouseup', (e) => { if (e.button === 0) keys.delete('Mouse0'); });
  addEventListener('mousemove', (e) => { if (document.pointerLockElement) { state.lookX += e.movementX * .6; state.lookY += e.movementY * .6; } });
  addEventListener('contextmenu', (e) => e.preventDefault());

  const down = (...c) => c.some((k) => keys.has(k));
  return {
    /** Snapshot for one frame; consumes look deltas and one-shot events. */
    read() {
      const out = {
        moveX: joy.x + (down('KeyD') ? 1 : 0) - (down('KeyA') ? 1 : 0),
        moveY: joy.y + (down('KeyW') ? 1 : 0) - (down('KeyS') ? 1 : 0),
        lookX: state.lookX, lookY: state.lookY, events: state.events,
        fire: down('Mouse0') || !!held.fire?.size, firePressed: pressed,
        jump: down('Space') || !!held.jump?.size,
        crouch: down('ControlLeft', 'KeyC', 'ShiftLeft') || state.crouchOn,
        use: down('KeyE') || !!held.use?.size,
      };
      state.lookX = state.lookY = 0; state.events = []; pressed = false;
      return out;
    },
    reset() {
      state.crouchOn = false; state.events = []; looks.clear();
      for (const s of Object.values(held)) s.clear();
      document.querySelectorAll('#controls button.on').forEach((b) => b.classList.remove('on'));
    },
  };
}
