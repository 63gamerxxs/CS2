// DOM heads-up display: score, radar, feed, buy menu and scoreboard.
import { WEAPONS, GEAR } from './rules.js';
import { CELL, SIZE } from './maps.js';

const $ = (s) => document.querySelector(s);
const text = (el, v) => { if (el.textContent !== v) el.textContent = v; };

export function createHud(onFinish) {
  const radar = $('#radar').getContext('2d'), shop = $('#shop'), cross = $('#cross'), banner = $('#banner');
  let bannerTimer = 0, hitTimer = 0, hurt = 0, buyFn = () => {}, last = null, mapImage = null, mapFor = null, radarTick = 0;

  const items = [...Object.entries(WEAPONS).filter(([, w]) => w.price), ...Object.entries(GEAR)];
  function renderShop() {
    if (!last) return;
    const p = last.player;
    text($('#buyMoney'), `$${p.money}`);
    shop.replaceChildren(...items.filter(([, it]) => !it.side || it.side === p.team).map(([id, it]) => {
      const b = document.createElement('button'), price = document.createElement('small');
      b.textContent = it.name;
      price.textContent = `$${it.price}`;
      b.append(price);
      b.disabled = p.money < it.price;
      b.onclick = () => { if (buyFn(id)) renderShop(); };
      return b;
    }));
  }
  $('#buyBtn').onclick = () => { $('#buy').hidden = !$('#buy').hidden; renderShop(); };
  $('[data-close]').onclick = () => { $('#buy').hidden = true; };

  // Scoreboard opens by tapping the score.
  const board = $('#board');
  function renderBoard() {
    if (!last) return;
    const rows = [...last.actors].sort((a, b) => a.team.localeCompare(b.team) || b.kills - a.kills);
    board.querySelector('table').replaceChildren(...[null, ...rows].map((a) => {
      const tr = document.createElement('tr');
      for (const v of a ? [a.name, a.team === 'T' ? 'Attackers' : 'Defenders', a.kills, a.deaths, a.alive ? '' : '✝'] : ['Player', 'Team', 'K', 'D', '']) {
        const td = document.createElement(a ? 'td' : 'th');
        td.textContent = v;
        tr.append(td);
      }
      return tr;
    }));
  }
  $('#top').style.pointerEvents = 'auto';
  $('#top').onclick = () => { board.hidden = !board.hidden; renderBoard(); };
  board.onclick = () => { board.hidden = true; };
  addEventListener('keydown', (e) => {
    if (e.code === 'Tab') { e.preventDefault(); board.hidden = false; renderBoard(); }
    if (e.code === 'KeyB' && last?.canBuy) $('#buyBtn').click();
  });
  addEventListener('keyup', (e) => { if (e.code === 'Tab') board.hidden = true; });

  function drawRadar(s) {
    if (mapFor !== s.map) { // static layout drawn once
      mapFor = s.map;
      mapImage = document.createElement('canvas');
      mapImage.width = mapImage.height = 160;
      const c = mapImage.getContext('2d'), k = 160 / SIZE;
      s.map.grid.forEach((row, j) => row.forEach((ch, i) => {
        if (ch === '#') return;
        c.fillStyle = ch === 'A' || ch === 'B' ? '#a8743c' : ch === 'r' ? '#59606b' : '.L'.includes(ch) ? '#848b95' : '#4a4038';
        c.fillRect(i * k, j * k, k + .5, k + .5);
      }));
      c.fillStyle = '#fff'; c.font = 'bold 18px sans-serif';
      for (const letter of ['A', 'B']) {
        const j = s.map.grid.findIndex((r) => r.includes(letter));
        c.fillText(letter, (s.map.grid[j].indexOf(letter) + 1.5) * k, (j + 3.5) * k);
      }
    }
    radar.clearRect(0, 0, 160, 160);
    radar.drawImage(mapImage, 0, 0);
    const k = 160 / (SIZE * CELL);
    const dot = (p, color, r = 3) => { radar.fillStyle = color; radar.beginPath(); radar.arc(p.x * k, p.z * k, r, 0, 7); radar.fill(); };
    for (const a of s.actors) if (a.alive && a.team === s.player.team && a !== s.player) dot(a.pos, '#5ab8ff');
    for (const a of s.spotted) dot(a.pos, '#ff4a3d');
    if (s.bombAt) dot(s.bombAt, '#ffdd33', 4);
    const p = s.player.pos, y = s.player.yaw;
    radar.strokeStyle = '#fff'; radar.lineWidth = 2;
    radar.beginPath(); radar.moveTo(p.x * k, p.z * k); radar.lineTo(p.x * k - Math.sin(y) * 10, p.z * k - Math.cos(y) * 10); radar.stroke();
    dot(p, '#7dff9b', 3.5);
  }

  return {
    onBuy: (fn) => { buyFn = fn; },
    openBuy() { $('#board').hidden = true; },
    message(title, sub) { text(banner.firstElementChild, title); text(banner.lastElementChild, sub); bannerTimer = 2.6; },
    feed(killer, victim, weapon, head, team) {
      const div = document.createElement('div');
      div.textContent = `${killer}  [${weapon}${head ? ' ⌖' : ''}]  ${victim}`;
      div.style.color = team === 'T' ? '#ffc08a' : '#9fd4ff';
      const feed = $('#feed');
      feed.append(div);
      while (feed.children.length > 4) feed.firstChild.remove();
      setTimeout(() => div.remove(), 5000);
    },
    hit(head) { hitTimer = .18; $('#hitmark').style.color = head ? '#ff4a3d' : '#fff'; },
    damage(angle) { hurt = 1; $('#hurt').style.rotate = `${-angle}rad`; },
    finish(title, sub) {
      const f = $('#finish');
      text(f.querySelector('h1'), title); text(f.querySelector('p'), sub);
      f.hidden = false;
      onFinish();
    },
    reset() { $('#feed').replaceChildren(); $('#buy').hidden = $('#board').hidden = true; bannerTimer = hurt = 0; last = null; mapFor = null; },
    fade(dt) {
      bannerTimer -= dt; hitTimer -= dt; hurt = Math.max(0, hurt - dt * 1.4);
      banner.style.opacity = bannerTimer > 0 ? 1 : 0;
      $('#hitmark').style.opacity = hitTimer > 0 ? 1 : 0;
      $('#vignette').style.opacity = hurt * .7;
      $('#hurt').style.opacity = hurt;
    },
    update(s) {
      last = s;
      const p = s.player, them = p.team === 'T' ? 'CT' : 'T';
      text($('#scoreUs'), `${s.score[p.team]}`); text($('#scoreThem'), `${s.score[them]}`);
      text($('#timer'), `${(s.time / 60) | 0}:${String((s.time | 0) % 60).padStart(2, '0')}`);
      $('#timer').classList.toggle('planted', s.planted);
      text($('#hp'), `✚ ${p.hp}`); text($('#armor'), `⛨ ${p.armor}`); text($('#money'), `$${p.money}`);
      text($('#weapon'), s.weapon);
      text($('#ammo'), s.ammo ? `${s.ammo.mag} / ${s.ammo.reserve}` : '—');
      text($('#prompt'), s.spectating ? `Spectating ${s.spectating}` : s.prompt);
      text($('#speed'), s.speed > 5.2 ? `${Math.round(s.speed / .01905)} u/s` : '');
      $('#progress').hidden = !s.progress;
      $('#progress i').style.width = `${s.progress * 100}%`;
      $('#scope').hidden = !s.scope;
      cross.hidden = !!s.scope || !p.alive || s.weapon.includes('Sniper');
      cross.style.setProperty('--gap', `${3 + s.spread * 220}px`);
      $('#flashbang').style.opacity = Math.min(1, p.blind / 1.6);
      $('.scopeBtn').hidden = !s.weapon.includes('Sniper');
      $('.use').hidden = !s.prompt.startsWith('Hold');
      for (const b of $('#nades').children) b.hidden = !p.nades[b.dataset.tap];
      $('#buyBtn').hidden = !s.canBuy;
      if (!s.canBuy) $('#buy').hidden = true;
      if ((radarTick = (radarTick + 1) % 6) === 0 || mapFor !== s.map) drawRadar(s);
    },
  };
}
