// Pure game data and rules (unit-tested, no DOM).
export const WEAPONS = {
  knife:   { name: 'Combat Knife', slot: 2, price: 0, dmg: 55, rpm: 100, mag: Infinity, reserve: 0, reload: 0, range: 2, spread: 0, recoil: 0, kill: 1500, melee: true, speed: 1.08 },
  p9:      { name: 'P-9', slot: 1, price: 200, dmg: 28, rpm: 380, mag: 17, reserve: 85, reload: 2.2, spread: .012, recoil: .014, pen: .5, kill: 300, speed: 1 },
  magnum:  { name: 'Hawk .50', slot: 1, price: 700, dmg: 63, rpm: 250, mag: 7, reserve: 35, reload: 2.2, spread: .011, recoil: .06, pen: .93, kill: 300, speed: .98 },
  smg:     { name: 'MX-9', slot: 0, price: 1250, dmg: 26, rpm: 850, mag: 30, reserve: 120, reload: 2.4, auto: true, spread: .022, recoil: .011, pen: .6, kill: 600, speed: .99 },
  shotgun: { name: 'Breacher 12', slot: 0, price: 1100, dmg: 22, pellets: 8, rpm: 70, mag: 8, reserve: 32, reload: 3, spread: .07, recoil: .08, pen: .5, falloff: .9, kill: 900, speed: .95 },
  vk47:    { name: 'VK-47', slot: 0, price: 2700, dmg: 36, rpm: 600, mag: 30, reserve: 90, reload: 2.5, auto: true, spread: .006, recoil: .022, pen: .775, kill: 300, speed: .9, side: 'T' },
  cr4:     { name: 'CR-4', slot: 0, price: 3100, dmg: 33, rpm: 666, mag: 30, reserve: 90, reload: 3, auto: true, spread: .005, recoil: .018, pen: .7, kill: 300, speed: .92, side: 'CT' },
  lr50:    { name: 'LR-50 Sniper', slot: 0, price: 4750, dmg: 115, rpm: 41, mag: 5, reserve: 30, reload: 3.6, spread: .08, scoped: .0006, recoil: .09, pen: .975, kill: 100, speed: .82, zoom: [40, 15] },
};
export const GEAR = {
  armor:  { name: 'Kevlar + Helmet', price: 1000 },
  kit:    { name: 'Defuse Kit', price: 400, side: 'CT' },
  he:     { name: 'HE Grenade', price: 300 },
  flash:  { name: 'Flashbang', price: 200 },
  smoke:  { name: 'Smoke Grenade', price: 300 },
};
export const T = { freeze: 10, round: 115, bomb: 40, plant: 3.2, defuse: 10, defuseKit: 5, over: 5 };
export const ROUNDS_TO_WIN = 9, HALF = 8, MAX_MONEY = 16000, START_MONEY = 800;

export function damage(weapon, dist, part, armored) {
  const w = WEAPONS[weapon];
  let d = w.dmg * Math.pow(w.falloff ?? .985, dist / (w.falloff ? 2 : 10));
  if (part === 'head') d *= w.melee ? 1.5 : 4;
  else if (part === 'legs') d *= .75;
  if (armored && part !== 'legs' && !w.melee) d *= w.pen ?? 1;
  return Math.round(d);
}

export const clampMoney = (m) => Math.max(0, Math.min(MAX_MONEY, m));
export const lossBonus = (streak) => 1400 + 500 * Math.min(Math.max(streak - 1, 0), 4);
export const winReward = (reason) => (reason === 'bomb' || reason === 'defuse' ? 3500 : 3250);
export function matchWinner(score) {
  if (score.CT >= ROUNDS_TO_WIN) return 'CT';
  if (score.T >= ROUNDS_TO_WIN) return 'T';
  if (score.CT + score.T >= HALF * 2) return 'DRAW';
  return null;
}
