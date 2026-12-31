// Every texture is generated at load: one trim sheet per map theme, shared by all static geometry.
import { CanvasTexture, SRGBColorSpace, RepeatWrapping, LinearMipmapLinearFilter } from 'three';
import { rng } from './maps.js';

export const STRIPS = 8;
export const STRIP = { ground: 0, floor: 1, wall: 2, brick: 3, base: 4, metal: 5, wood: 6, trim: 7 };
export const STRIP_LEN = 8; // metres covered by one horizontal repeat (strips are 1 m tall)

function noise(ctx, r, y, w, h, count, size, alpha) {
  for (let k = 0; k < count; k++) {
    const v = r() < .5 ? 0 : 255;
    ctx.fillStyle = `rgba(${v},${v},${v},${r() * alpha})`;
    const s = size * (.3 + r());
    ctx.fillRect(r() * w, y + r() * Math.max(1, h - s), s, s);
  }
}

function cracks(ctx, r, y, w, h, n) {
  ctx.strokeStyle = 'rgba(0,0,0,.28)';
  ctx.lineWidth = 1.2;
  for (let k = 0; k < n; k++) {
    let x = r() * w, cy = y + r() * h;
    ctx.beginPath(); ctx.moveTo(x, cy);
    for (let s = 0; s < 8; s++) {
      x += (r() - .5) * 26; cy = Math.max(y + 2, Math.min(y + h - 2, cy + (r() - .5) * 22));
      ctx.lineTo(x, cy);
    }
    ctx.stroke();
  }
}

// A raised block: highlight on top/left, shadow bottom/right (bakes relief into the albedo).
function bevel(ctx, x, y, w, h, d = 3) {
  ctx.fillStyle = 'rgba(255,255,255,.22)'; ctx.fillRect(x, y, w, d); ctx.fillRect(x, y, d, h);
  ctx.fillStyle = 'rgba(0,0,0,.32)'; ctx.fillRect(x, y + h - d, w, d); ctx.fillRect(x + w - d, y, d, h);
}

function blocks(ctx, r, y, W, H, rows, cols, gap, color) {
  const bw = W / cols, bh = H / rows;
  ctx.fillStyle = 'rgba(0,0,0,.35)'; ctx.fillRect(0, y, W, H);
  for (let j = 0; j < rows; j++) for (let i = -1; i < cols; i++) {
    const x = i * bw + (j % 2) * bw * .5, by = y + j * bh;
    const draw = (px) => {
      ctx.fillStyle = color; ctx.fillRect(px + gap, by + gap, bw - gap, bh - gap);
      ctx.fillStyle = shade; ctx.fillRect(px + gap, by + gap, bw - gap, bh - gap);
      bevel(ctx, px + gap, by + gap, bw - gap, bh - gap);
    };
    const shade = `rgba(${r() < .5 ? '0,0,0' : '255,240,220'},${r() * .16})`;
    draw(x);
    if (x < 0) draw(x + W); // wrap so the strip tiles in U
  }
}

export function trimSheet(theme, size = 2048) {
  const c = document.createElement('canvas');
  c.width = c.height = size;
  const ctx = c.getContext('2d'), r = rng(99);
  const H = size / STRIPS, W = size, k = size / 2048;
  const fill = (s, col) => { ctx.fillStyle = col; ctx.fillRect(0, s * H, W, H); };

  for (const [name, s] of Object.entries(STRIP)) {
    const y = s * H;
    ctx.save(); ctx.beginPath(); ctx.rect(0, y, W, H); ctx.clip();
    fill(s, theme[name]);
    if (name === 'ground') {
      noise(ctx, r, y, W, H, 9000, 4 * k, .22);
      noise(ctx, r, y, W, H, 120, 14 * k, .2);
    } else if (name === 'floor') {
      blocks(ctx, r, y, W, H, 2, 16, 3 * k, theme.floor);
      cracks(ctx, r, y, W, H, 14);
    } else if (name === 'wall') {
      noise(ctx, r, y, W, H, 500, 40 * k, .07);
      cracks(ctx, r, y, W, H, 9);
      for (let n = 0; n < 24; n++) { // water streaks
        const x = r() * W, g = ctx.createLinearGradient(0, y, 0, y + H);
        g.addColorStop(0, 'rgba(60,40,20,.2)'); g.addColorStop(1, 'rgba(60,40,20,0)');
        ctx.fillStyle = g; ctx.fillRect(x, y, (3 + r() * 14) * k, H * (.3 + r() * .7));
      }
    } else if (name === 'brick') blocks(ctx, r, y, W, H, 5, 24, 4 * k, theme.brick);
    else if (name === 'base') { blocks(ctx, r, y, W, H, 2, 10, 6 * k, theme.base); cracks(ctx, r, y, W, H, 6); }
    else if (name === 'metal') {
      for (let x = 0; x < W; x += W / 64) {
        const g = ctx.createLinearGradient(x, 0, x + W / 64, 0);
        g.addColorStop(0, 'rgba(0,0,0,.35)'); g.addColorStop(.45, 'rgba(255,255,255,.25)'); g.addColorStop(1, 'rgba(0,0,0,.3)');
        ctx.fillStyle = g; ctx.fillRect(x, y, W / 64, H);
      }
      for (let n = 0; n < 70; n++) { // rust
        ctx.fillStyle = `rgba(130,62,22,${r() * .45})`;
        ctx.beginPath(); ctx.ellipse(r() * W, y + r() * H, r() * 22 * k, r() * 12 * k, 0, 0, 7); ctx.fill();
      }
      ctx.fillStyle = 'rgba(0,0,0,.45)';
      for (let x = 8; x < W; x += W / 32) for (const ry of [14, H - 18]) ctx.fillRect(x, y + ry, 7 * k, 7 * k);
    } else if (name === 'wood') { // crate panels, one per metre
      const p = W / STRIP_LEN;
      for (let i = 0; i < STRIP_LEN; i++) {
        const x = i * p;
        for (let b = 0; b < 5; b++) {
          ctx.fillStyle = `rgba(0,0,0,${r() * .14})`; ctx.fillRect(x, y + (b * H) / 5, p, H / 5);
          ctx.fillStyle = 'rgba(0,0,0,.4)'; ctx.fillRect(x, y + (b * H) / 5, p, 3 * k);
        }
        ctx.strokeStyle = 'rgba(70,38,12,.25)'; ctx.lineWidth = 1;
        for (let n = 0; n < 60; n++) {
          const gy = y + r() * H, gx = x + r() * p;
          ctx.beginPath(); ctx.moveTo(gx, gy); ctx.bezierCurveTo(gx + 20, gy + 3, gx + 40, gy - 3, gx + 70, gy); ctx.stroke();
        }
        const f = 26 * k;
        ctx.save(); ctx.beginPath(); ctx.rect(x + f, y + f, p - 2 * f, H - 2 * f); ctx.clip();
        ctx.translate(x + p / 2, y + H / 2); ctx.rotate(Math.atan2(H, p));
        ctx.fillStyle = theme.wood; ctx.fillRect(-p, -f / 2, 2 * p, f); bevel(ctx, -p, -f / 2, 2 * p, f);
        ctx.restore();
        for (const [fx, fy, fw, fh] of [[0, 0, p, f], [0, H - f, p, f], [0, f, f, H - 2 * f], [p - f, f, f, H - 2 * f]]) {
          ctx.fillStyle = theme.wood; ctx.fillRect(x + fx, y + fy, fw, fh);
          ctx.fillStyle = 'rgba(0,0,0,.15)'; ctx.fillRect(x + fx, y + fy, fw, fh);
          bevel(ctx, x + fx, y + fy, fw, fh);
        }
        ctx.fillStyle = '#3a342c';
        for (const nx of [f / 2, p - f / 2]) for (const ny of [f / 2, H - f / 2]) {
          ctx.beginPath(); ctx.arc(x + nx, y + ny, 4 * k, 0, 7); ctx.fill();
        }
      }
    } else { // painted cornice / trim
      for (const [py, ph] of [[0, .18], [.22, .5], [.78, .22]]) bevel(ctx, 0, y + py * H, W, ph * H, 6 * k);
      noise(ctx, r, y, W, H, 700, 9 * k, .25);
    }
    noise(ctx, r, y, W, H, 5000, 2.5 * k, .16); // fine grain
    ctx.restore();
  }

  const tex = new CanvasTexture(c);
  tex.colorSpace = SRGBColorSpace;
  tex.wrapS = RepeatWrapping;
  tex.flipY = false; // V = strip index from the top of the canvas
  tex.minFilter = LinearMipmapLinearFilter;
  tex.anisotropy = 8;
  return tex;
}

/** Soft round sprite for particles, smoke and muzzle flashes. */
export function glowTexture(spikes = 0) {
  const c = document.createElement('canvas');
  c.width = c.height = 128;
  const ctx = c.getContext('2d');
  const g = ctx.createRadialGradient(64, 64, 0, 64, 64, 64);
  g.addColorStop(0, 'rgba(255,255,255,1)'); g.addColorStop(.35, 'rgba(255,255,255,.65)'); g.addColorStop(1, 'rgba(255,255,255,0)');
  ctx.fillStyle = g;
  if (spikes) {
    ctx.beginPath();
    for (let i = 0; i < spikes * 2; i++) {
      const a = (i / spikes) * Math.PI, d = i % 2 ? 16 : 64 - (i % 4) * 9;
      ctx.lineTo(64 + Math.cos(a) * d, 64 + Math.sin(a) * d);
    }
    ctx.fill();
  } else ctx.fillRect(0, 0, 128, 128);
  return new CanvasTexture(c);
}
