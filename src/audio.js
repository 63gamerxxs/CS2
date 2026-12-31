// Audio synthesis: every sound is generated sample by sample at start-up. No audio files.
import { rng } from './maps.js';

const env = (t, decay) => Math.exp(-t / decay);
const sine = (f, t) => Math.sin(2 * Math.PI * f * t);

// name: [seconds, (t, noise, lowpassedNoise) => sample]
const shot = (len, crack, body, f, tail) => [len, (t, n, lp) =>
  n * env(t, crack) * .8 + lp() * env(t, body) * 2.2 + sine(f * (1 - t * 1.5), t) * env(t, body * .7) * .7 + lp() * env(t, tail) * .35];
const click = (at, f) => (t, n) => (t < at ? 0 : (n * .5 + sine(f, t - at) * .5) * env(t - at, .012));
const clicks = (len, list) => [len, (t, n) => list.reduce((s, [at, f]) => s + click(at, f)(t, n), 0) * .8];

const SOUNDS = {
  p9: shot(.35, .012, .04, 180, .12), magnum: shot(.6, .016, .09, 95, .22), smg: shot(.25, .01, .03, 210, .08),
  vk47: shot(.5, .016, .07, 110, .18), cr4: shot(.45, .013, .055, 145, .16), shotgun: shot(.7, .03, .12, 75, .25),
  lr50: shot(1.3, .02, .16, 60, .5),
  knife: [.22, (t, n, lp) => (n - lp()) * Math.sin(Math.PI * Math.min(1, t / .22)) ** 3 * .35],
  dry: clicks(.08, [[0, 2400]]),
  reload: clicks(1.4, [[.15, 900], [.21, 600], [.8, 700], [1.15, 1800], [1.24, 1100]]),
  draw: clicks(.3, [[.02, 800], [.14, 1500]]),
  step: [.14, (t, n, lp) => lp() * env(t, .025) * 1.3],
  land: [.25, (t, n, lp) => lp() * env(t, .05) * 2 + sine(80, t) * env(t, .06) * .5],
  jump: [.12, (t, n, lp) => lp() * env(t, .04)],
  hit: [.07, (t, n) => (sine(1500, t) + n * .4) * env(t, .012) * .6],
  head: [.4, (t) => (sine(2350, t) + sine(3520, t) * .5) * env(t, .08) * .45],
  hurt: [.2, (t, n, lp) => (lp() * 2 + sine(120, t)) * env(t, .05) * .7],
  beep: [.09, (t) => sine(1850, t) * env(t, .06) * .5],
  plant: clicks(.7, [[0, 1300], [.15, 1500], [.3, 1700], [.45, 2100]]),
  defuse: clicks(.5, [[0, 2600], [.12, 2000], [.3, 2800]]),
  explode: [2.4, (t, n, lp) => Math.tanh((lp() * 5 + sine(48, t) * 1.5 + n * env(t, .08)) * env(t, .55))],
  flash: [2, (t, n) => n * env(t, .03) + sine(3900, t) * env(t, .8) * .25],
  smoke: [1.6, (t, n, lp) => (n - lp()) * Math.min(1, t * 8) * env(t, .6) * .3],
  bounce: clicks(.1, [[0, 1700]]),
  buy: clicks(.2, [[0, 2200], [.06, 3000]]),
  win: [1.1, (t) => [523, 659, 784, 1046].reduce((s, f, i) => (t > i * .14 ? s + sine(f, t) * env(t - i * .14, .25) * .2 : s), 0)],
  lose: [1.1, (t) => [440, 370, 311, 220].reduce((s, f, i) => (t > i * .18 ? s + sine(f, t) * env(t - i * .18, .25) * .25 : s), 0)],
};

export function createAudio() {
  const AC = globalThis.AudioContext ?? globalThis.webkitAudioContext;
  if (!AC) return { play() {}, listen() {}, resume() {}, volume() {} };
  const ctx = new AC(), master = ctx.createDynamicsCompressor(), out = ctx.createGain(), r = rng(1);
  master.connect(out); out.connect(ctx.destination);

  const buffers = {};
  for (const [name, [len, fn]] of Object.entries(SOUNDS)) {
    const buf = ctx.createBuffer(1, Math.ceil(len * ctx.sampleRate), ctx.sampleRate), d = buf.getChannelData(0);
    let low = 0, n = 0;
    const lp = () => low;
    for (let i = 0; i < d.length; i++) {
      n = r() * 2 - 1;
      low += (n - low) * .08;
      d[i] = Math.max(-1, Math.min(1, fn(i / ctx.sampleRate, n, lp))) * Math.min(1, (d.length - i) / 200);
    }
    buffers[name] = buf;
  }

  // Object pool of panner voices; the oldest is reused.
  const voices = Array.from({ length: 24 }, () => {
    const gain = ctx.createGain(), pan = ctx.createStereoPanner();
    gain.connect(pan); pan.connect(master);
    return { gain, pan, src: null };
  });
  let next = 0, ear = { x: 0, z: 0, yaw: 0 };
  return {
    resume: () => ctx.state === 'suspended' && ctx.resume(),
    volume: (v) => { out.gain.value = v; },
    listen: (x, z, yaw) => { ear = { x, z, yaw }; },
    play(name, { at, vol = 1, rate = 1, range = 40 } = {}) {
      let gain = vol, pan = 0;
      if (at) {
        const dx = at.x - ear.x, dz = at.z - ear.z, d = Math.hypot(dx, dz);
        gain *= Math.max(0, 1 - d / range) ** 2;
        if (d > .5) pan = Math.max(-1, Math.min(1, (dx * Math.cos(ear.yaw) - dz * Math.sin(ear.yaw)) / d)) * .8;
      }
      if (gain < .01) return;
      const v = voices[next++ % voices.length];
      v.src?.stop();
      v.src = ctx.createBufferSource();
      v.src.buffer = buffers[name];
      v.src.playbackRate.value = rate * (.96 + Math.random() * .08);
      v.gain.gain.value = gain;
      v.pan.pan.value = pan;
      v.src.connect(v.gain);
      v.src.start();
    },
  };
}
