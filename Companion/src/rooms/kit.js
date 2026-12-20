// The drawing tools of the six rooms: type, dots, land, weather and the two cats. The same tools draw the phones' rooms.
import { CATS } from "./cats.js";

export function RoomKit(DARK, W, H, DPR, weather) {
const PAL = DARK
  ? { paper: "#151413", ink: "#E9E4D6", red: "#E2573A", blue: "#6FA9E6", gold: "#F3C64E", green: "#7CC08A", orange: "#F39A4A", pink: "#F29DB3", cream: "#F4F1E8" }
  : { paper: "#ECE8DC", ink: "#1E1C1A", red: "#C4402A", blue: "#2F6DA8", gold: "#D29A22", green: "#4E8B57", orange: "#DD7A2B", pink: "#DE7C95", cream: "#F4F1E8" };
const POOL = {
  pinyin: "aoeiuübpmfdtnlgkhjqxzcsrywāáǎàēéěèīíǐìōóǒòūúǔù",
  hira: "あいうえおかきくけこさしすせそたちつてとなにぬねのはひふへほまみむめもやゆよらりるれろわをん",
  kata: "アイウエオカキクケコサシスセソタチツテトナニヌネノハヒフヘホマミムメモヤユヨラリルレロワヲン",
  dust: "˙・ˊˋ", rise: "ノ／ㄥ∕ˊ", fall: "ヽ＼ㄟ∖ˋ", flat: "ー＿‾ㄧ￣‐", grass: "ㄐㄑψｗｖˇヾㄩ",
  leaf: "○◦。のㄛ◯゜●", wave: "〜～∽≈ㄙしつ⌒", cloud: "⌒︵∽へのっつ", star: "・˙∗＊✦⁺✧", window: "ㅁロ□◻▢",
  rock: "∧ヘㄙ∠ㄏへ人入ㄟ", bit: "01",
};
const FONT = '"Meowpuut Pixel A","PingFang TC","Hiragino Sans",sans-serif';

// ---- small tools ----
function hash(x, y, s = 0) { let h = (x * 374761393 + y * 668265263 + s * 2147483647) | 0; h = (h ^ (h >>> 13)) * 1274126177 | 0; return ((h ^ (h >>> 16)) >>> 0) / 4294967296; }
function vnoise(x, s) { const i = Math.floor(x), f = x - i, u = f * f * (3 - 2 * f); return hash(i, 7, s) * (1 - u) + hash(i + 1, 7, s) * u; }
function fbm(x, s) { return vnoise(x, s) * 0.6 + vnoise(x * 2.3, s + 9) * 0.28 + vnoise(x * 5.1, s + 17) * 0.12; }
const hex = c => [1, 3, 5].map(i => parseInt(c.slice(i, i + 2), 16));
function mix(a, b, k) { const p = hex(a), q = hex(b); return "#" + p.map((v, i) => Math.round(v + (q[i] - v) * k).toString(16).padStart(2, "0")).join(""); }
const tone = (k, col = PAL.ink) => mix(PAL.paper, col, k);
const chars = {}; for (const k in POOL) chars[k] = [...POOL[k]];
const pick = (pool, h) => chars[pool][Math.floor(h * chars[pool].length) % chars[pool].length];
const typeSize = cell => cell >= 12 ? 12 : cell >= 8 ? 8 : cell * 2;
const wrap = (v, m) => ((v % m) + m) % m;
const smooth = k => k * k * (3 - 2 * k);

// ---- the pen: a glyph cache so a frame of thousands of characters stays cheap ----
const cache = new Map();
function glyphImg(ch, size, col, bold) {
  const key = ch + "|" + size + "|" + col + "|" + bold;
  let c = cache.get(key);
  if (!c) {
    c = document.createElement("canvas"); c.width = c.height = Math.ceil(size * DPR * 1.25);
    const g = c.getContext("2d"); g.scale(DPR, DPR); g.fillStyle = col; g.textBaseline = "middle"; g.textAlign = "center";
    g.font = (bold ? "bold " : "") + size + "px " + FONT; g.fillText(ch, size * 0.625, size * 0.66);
    cache.set(key, c);
  }
  return c;
}
function makePen(g) {
  return {
    g,
    // cx, cy: the cell's top left in points (fractions allowed: things that move glide by device pixels)
    glyph(ch, cx, cy, cell, col, bold, a = 1) {
      if (a <= 0.01) return;
      const size = typeSize(cell), img = glyphImg(ch, size, col, bold);
      if (a < 1) g.globalAlpha = a;
      g.drawImage(img, Math.round((cx + cell / 2 - size * 0.625) * DPR), Math.round((cy + cell / 2 - size * 0.625) * DPR));
      if (a < 1) g.globalAlpha = 1;
    },
    // a glyph that turns into the next one by cross-fading over `dur` seconds, never a hard swap
    turning(pool, seed, period, t, cx, cy, cell, col, bold, a = 1) {
      const n = Math.floor(t / period), f = smooth(Math.min(1, (t / period - n) * period / 0.45));
      this.glyph(pick(pool, hash(seed, n, 3)), cx, cy, cell, col, bold, a * f);
      this.glyph(pick(pool, hash(seed, n - 1, 3)), cx, cy, cell, col, bold, a * (1 - f));
    },
    block(x, y, w, h, col, a = 1) {
      if (a < 1) g.globalAlpha = a;
      g.fillStyle = col; g.fillRect(Math.round(x * DPR), Math.round(y * DPR), Math.round(w * DPR), Math.round(h * DPR));
      if (a < 1) g.globalAlpha = 1;
    },
  };
}
// a disc in 2-point mosaic, with a halo of thinning dots
function disc(p, cx, cy, r, col, halo) {
  const u = 2;
  for (let y = cy - r - halo; y <= cy + r + halo; y += u) for (let x = cx - r - halo; x <= cx + r + halo; x += u) {
    const d = Math.hypot(x - cx, y - cy);
    if (d <= r) p.block(x, y, u, u, col);
    else if (d <= r + halo) { const k = 1 - (d - r) / halo; if (hash(x, y, 5) < k * 0.55 && (x / u + y / u) % 2 === 0) p.block(x, y, u, u, mix(PAL.paper, col, 0.35 + 0.4 * k)); }
  }
}
// the print's screen: 2-point dots in an ordered (Bayer) pattern, so a tone reads as an even grey of dots
const BAYER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5].map(v => (v + 0.5) / 16);
const bayer = (x, y) => BAYER[((x / 2) & 3) * 4 + ((y / 2) & 3)];
function screenFill(p, ox, speed, ridge, floor, col, k0, k1) {
  const u = 2, sx = Math.round(ox * speed / 2) * 2;
  for (let x = 0; x < W; x += u) {
    const wx = x + sx, top = ridge(wx);
    for (let y = Math.ceil(top / u) * u; y < floor; y += u) if (bayer(wx, y) < k0 + (k1 - k0) * Math.min(1, (y - top) / 40)) p.block(x, y, u, u, col);
  }
}
// a far range of distinct peaks: each a cone at a fixed place in the world, a little rough
function peaks(seed, base, hmax, span) {
  return x => {
    let top = 0;
    const i0 = Math.floor(x / span);
    for (let i = i0 - 2; i <= i0 + 2; i++) {
      const px = (i + hash(i, 1, seed)) * span, h = hmax * (0.45 + 0.55 * hash(i, 2, seed)), w = span * (0.7 + 0.6 * hash(i, 3, seed));
      top = Math.max(top, h * Math.max(0, 1 - Math.abs(x - px) / w));
    }
    return base - top - 4 * vnoise(x * 0.05, seed);
  };
}
// a band of land set in one pool at one cell size; the outline in its own pool
function land(p, ox, L) {
  const c = L.cell, sx = Math.round(ox * L.speed);
  for (let wx = Math.floor(sx / c) - 1; wx * c - sx < W + c; wx++) {
    const x = wx * c - sx, top = L.ridge(wx * c);
    for (let y = Math.floor(top / c) * c; y < L.floor; y += c) {
      const depth = (y - top) / Math.max(1, L.floor - top), h = hash(wx, y / c | 0, L.seed), edge = y - top < c * 1.2;
      if (!edge && h > L.fill * (1 - depth * (L.fade || 0))) continue;
      const k = edge ? L.edgeTone : L.tone * (0.75 + 0.35 * hash(wx, y, L.seed + 3));
      p.glyph(pick(edge && L.edgePool ? L.edgePool : L.pool, hash(wx, y / c | 0, L.seed + 1)), x, y, c, tone(k, L.col || PAL.ink), edge && L.bold);
    }
  }
}
function trees(p, ox, speed, ridge, seed) {
  const c = 6, sx = Math.round(ox * speed);
  for (let wx = Math.floor(sx / c); wx * c - sx < W; wx++) {
    if (hash(wx, 0, seed + 40) > 0.16) continue;
    const x = wx * c - sx, y = Math.floor(ridge(wx * c) / c) * c, tall = 1 + (hash(wx, 1, seed) * 2 | 0);
    for (let k = 1; k <= tall; k++) p.glyph("｜", x, y - k * c, c, tone(0.55));
    p.glyph(pick("leaf", hash(wx, 2, seed)), x, y - (tall + 1) * c, c, DARK ? PAL.green : tone(0.7, PAL.green));
  }
}
function dust(p, ox, top, bottom, seed) {   // the still specks of the sky, on paper by day
  if (DARK) return;
  const c = 6, sx = Math.round(ox * 0.12);
  for (let wx = Math.floor(sx / c); wx * c - sx < W; wx++) for (let y = top; y < bottom; y += c) if (hash(wx, y / c | 0, seed) < 0.012) p.glyph(pick("dust", hash(wx, y, 2)), wx * c - sx, y, c, tone(0.22));
}

// ---- the engine's cats: sprite rows, a paper margin, the engine's colours, its faces (they blink) ----
function catRows(who, pose, face) {
  const rows = CATS[who][pose].map(r => [...r]);
  for (const [r, c, s] of (face && CATS.faces[who][face]) || []) [...s].forEach((k, i) => { if (rows[r] && rows[r][c + i] !== undefined) rows[r][c + i] = k; });
  return rows;
}
function sprite(p, rows, x, y, px, inkOf, edge) {
  const Hh = rows.length, Ww = rows[0].length, at = (cx, cy) => cy >= 0 && cy < Hh && cx >= 0 && cx < Ww && rows[cy][cx] !== ".";
  for (let cy = -2; cy < Hh + 2; cy++) for (let cx = -2; cx < Ww + 2; cx++) {
    if (at(cx, cy)) continue;
    let near = false; for (let dy = -2; dy <= 2 && !near; dy++) for (let dx = -2; dx <= 2; dx++) if (Math.abs(dx) + Math.abs(dy) <= 2 && at(cx + dx, cy + dy)) { near = true; break; }
    if (near) p.block(x + cx * px, y + cy * px, px, px, PAL.paper);
  }
  if (edge) for (let cy = -1; cy <= Hh; cy++) for (let cx = -1; cx <= Ww; cx++) if (!at(cx, cy) && (at(cx + 1, cy) || at(cx - 1, cy) || at(cx, cy + 1) || at(cx, cy - 1))) p.block(x + cx * px, y + cy * px, px, px, edge);
  for (let cy = 0; cy < Hh; cy++) for (let cx = 0; cx < Ww; cx++) if (rows[cy][cx] !== ".") p.block(x + cx * px, y + cy * px, px, px, inkOf(rows[cy][cx]));
}
// t drives the blink: each cat closes its eyes for a sixth of a second, every few seconds, out of step with the other
function cat(p, who, pose, x, y, px, t, o = {}) {
  const period = who === "momo" ? 3.7 : 4.6, blink = !o.visor && pose !== "back" && pose !== "sleep" && wrap(t + (who === "momo" ? 0 : 1.9), period) < 0.16;
  const rows = catRows(who, pose, blink ? "blink" : o.face);
  if (o.flip) rows.forEach(r => r.reverse());
  const edge = who === "mimi" && DARK ? mix(PAL.paper, PAL.ink, 0.55) : who === "momo" && !DARK ? "#5c3d2e" : null;
  sprite(p, rows, Math.round(x), Math.round(y), px, k => CATS.pal[k], edge);
  if (o.visor) {   // a welding visor over the eyes: a dark band with a glint
    const [r0, cols] = who === "mimi" ? [5, [11, 21]] : [6, [10, 18]], wd = rows[0].length;
    const a = o.flip ? wd - 1 - cols[1] : cols[0], b = o.flip ? wd - 1 - cols[0] : cols[1];
    p.block(Math.round(x) + a * px, Math.round(y) + (r0 - 1) * px, (b - a + 1) * px, 3 * px, DARK ? "#3B4652" : "#2E3640");
    p.block(Math.round(x) + (a + 1) * px, Math.round(y) + r0 * px, px, px, "#9FD3F2");
  }
}

// ---- moving things shared by the scenes ----
function clouds(p, ox, t, y0, n, seed) {
  for (let i = 0; i < n; i++) {
    const w = 7 + Math.floor(hash(i, 1, seed) * 8), speed = 2.2 + hash(i, 4, seed) * 2.4;   // points a second: they creep
    const x0 = wrap(hash(i, 2, seed) * (W + 230) - ox * 0.2 - t * speed, W + 230) - 110, y = y0 + Math.floor(hash(i, 3, seed) * 5) * 12;
    for (let k = 0; k < w; k++) for (let r = 0; r < 2; r++) {
      if ((r === 0 && (k < 2 || k > w - 3)) || hash(i * 31 + k, r, seed) < 0.16) continue;
      const edge = Math.min(k, w - 1 - k) < 1 ? 0.55 : 1;
      p.turning("cloud", i * 97 + k * 7 + r, 3 + hash(k, r, i), t, x0 + k * 6, y + r * 6, 6, tone(DARK ? 0.3 : 0.34, DARK ? PAL.ink : PAL.blue), false, edge);
    }
  }
}
function birds(p, ox, t, n, y0) {
  for (let i = 0; i < n; i++) {
    const speed = 14 + hash(i, 5, 3) * 8, x = wrap(hash(i, 9, 3) * (W + 250) - t * speed - ox * 0.3, W + 310) - 70, y = y0 + hash(i, 4, 3) * 60 + Math.sin(t * 0.9 + i) * 5;
    const flap = Math.sin(t * 7 + i * 2);
    p.glyph(flap > 0 ? "へ" : "ノ", x, y, 6, tone(0.7), false, 0.9);
  }
}
function stars(p, ox, t, top, bottom, n, seed) {
  for (let i = 0; i < n; i++) {
    const x = wrap(hash(i, 1, seed) * W - ox * 0.12, W), y = top + hash(i, 2, seed) * (bottom - top), sp = 0.6 + hash(i, 3, seed) * 1.4;
    const a = 0.35 + 0.65 * (0.5 + 0.5 * Math.sin(t * sp + i * 1.7));
    p.glyph(pick("star", hash(i, 4, seed)), x, y, 6, tone(0.4 + 0.5 * hash(i, 5, seed)), false, a);
  }
}
// a shooting star once in a while: a short streak that fades as it goes
function meteor(p, t, every, seed) {
  const n = Math.floor(t / every), k = (t - n * every) / 1.1;
  if (k > 1) return;
  const x0 = 60 + hash(n, 1, seed) * (W - 130), y0 = 70 + hash(n, 2, seed) * 120;
  for (let j = 0; j < 7; j++) { const q = k - j * 0.035; if (q < 0) continue; p.glyph(j ? "・" : "✦", x0 + q * 120, y0 + q * 50, 6, PAL.cream, !j, (1 - k) * (1 - j / 7)); }
}
// a ring of dots spreading on water, then gone
function ripple(p, cx, cy, k, col) {
  const r = 3 + k * 26, a = (1 - k) * 0.8;
  for (let i = 0; i < 18; i++) { const ang = i / 18 * Math.PI * 2; p.block(Math.round(cx + Math.cos(ang) * r), Math.round(cy + Math.sin(ang) * r * 0.32), 2, 2, col, a); }
}

// ---- weather: one sky for every page that has one. Each kind sets how much cloud, rain and snow there is; a change eases
// over four seconds so nothing jumps. Pages under a roof without a window (衣櫥, 工坊, 機房) don't show it.
const WX_AIM = { clear: { cloud: 0, rain: 0, snow: 0 }, cloudy: { cloud: 1, rain: 0, snow: 0 }, rain: { cloud: 1, rain: 1, snow: 0 }, snow: { cloud: 0.8, rain: 0, snow: 1 } };
// The default weather is worked out on the device: no network, no location. The time zone stands for a city; that city's share
// of rainy and snowy days in this month, drawn with the date as the seed, gives one kind for the whole day. The figures below are
// rough ones: they only have to make the season feel right.
const CLIMATE = {   // [share of rainy days, share of snowy days] per month, January first
  "Asia/Taipei": { rain: [.45, .5, .5, .45, .45, .5, .35, .4, .4, .35, .35, .4] },
  "Asia/Hong_Kong": { rain: [.15, .2, .3, .35, .45, .55, .5, .5, .4, .2, .15, .12] },
  "Asia/Shanghai": { rain: [.3, .35, .4, .4, .4, .5, .4, .4, .35, .25, .25, .25], snow: [.05, .04, 0, 0, 0, 0, 0, 0, 0, 0, 0, .03] },
  "Asia/Tokyo": { rain: [.15, .2, .35, .35, .4, .45, .4, .3, .4, .35, .25, .15], snow: [.05, .06, .02, 0, 0, 0, 0, 0, 0, 0, 0, .02] },
  "Asia/Singapore": { rain: [.5, .35, .4, .45, .45, .4, .4, .45, .45, .5, .6, .6] },
};
function localWeather(d = new Date()) {
  const c = CLIMATE[Intl.DateTimeFormat().resolvedOptions().timeZone] || { rain: Array(12).fill(.3) }, m = d.getMonth();
  const day = d.getFullYear() * 400 + m * 32 + d.getDate(), r = hash(day, 1, 101);
  const snow = c.snow ? c.snow[m] : 0;
  return r < snow ? "snow" : r < snow + c.rain[m] ? "rain" : hash(day, 2, 101) < 0.35 ? "cloudy" : "clear";
}
const WX = { kind: weather || localWeather(), k: {} };
Object.assign(WX.k, WX_AIM[WX.kind]);
function setWeather(kind, now) { WX.kind = kind; if (now) Object.assign(WX.k, WX_AIM[kind]); }
function weatherStep(dt) { const aim = WX_AIM[WX.kind]; for (const n in aim) { const d = aim[n] - WX.k[n]; WX.k[n] += Math.sign(d) * Math.min(Math.abs(d), dt / 4); } }
// a lid of cloud over the sky between y0 and y1: the paper greys over (the sun goes behind it) and a bank of clouds drifts
function overcast(p, ox, t, y0, y1, seed) {
  const c = WX.k.cloud; if (c < 0.01) return;
  p.block(0, y0, W, y1 - y0, PAL.paper, c * 0.8);
  clouds(p, ox, t, y0 + 8, Math.round(7 * c), seed);
}
// rain or snow between y0 and y1: rain falls fast on a slant, snow drifts and sways
const PRECIP = Array.from({ length: Math.round(W * 0.41) }, (_, i) => ({ x: hash(i, 1, 57) * (W + 130), y: hash(i, 2, 57), near: hash(i, 3, 57) < 0.3, ph: hash(i, 4, 57) * 6.3 }));
function precip(p, ox, t, y0, y1, ownRain) {   // ownRain: the scene draws its rain itself
  const { rain, snow } = WX.k, len = y1 - y0 + 40, nr = ownRain ? 0 : Math.round(PRECIP.length * 0.75 * rain), ns = Math.round(PRECIP.length * snow);
  for (let i = 0; i < Math.max(nr, ns); i++) {
    const d = PRECIP[i];
    if (i < nr) { const y = y0 - 20 + wrap(d.y * len + t * (d.near ? 520 : 300), len), x = wrap(d.x - (y - y0) * 0.18 - ox * (d.near ? 1 : 0.6), W + 130) - 60; p.glyph(d.near ? "／" : "ノ", x, y, 6, tone(d.near ? 0.5 : 0.3, PAL.blue), false, d.near ? 0.8 : 0.6); }
    if (i < ns) { const y = y0 - 10 + wrap(d.y * len + t * (d.near ? 34 : 20), len), x = wrap(d.x + Math.sin(t * 0.7 + d.ph) * 10 - ox * (d.near ? 1 : 0.6), W + 130) - 60; p.glyph(d.near ? "＊" : "・", x, y, d.near ? 8 : 6, DARK ? PAL.cream : tone(0.55, PAL.blue), false, d.near ? 0.9 : 0.7); }
  }
}
const SNOWY = DARK ? PAL.cream : "#FFFFFF";
function snowLine(p, x0, x1, y, depth) {   // snow lying along an edge, deeper as it settles
  const s = WX.k.snow; if (s < 0.02) return;
  for (let x = Math.max(0, x0); x < Math.min(W, x1); x += 2) { const h = Math.round(depth * s * (0.6 + 0.4 * vnoise(x * 0.1, 4)) / 2) * 2; if (h > 0) p.block(x, y - h, 2, h, SNOWY, 0.9); }
}

const OAK = DARK ? { body: mix(PAL.paper, PAL.orange, 0.2), lit: mix(PAL.paper, PAL.orange, 0.27), shade: mix(PAL.paper, PAL.orange, 0.12), line: mix(PAL.paper, PAL.orange, 0.45), inside: mix(PAL.paper, PAL.orange, 0.08) }
  : { body: mix(mix(PAL.paper, PAL.orange, 0.2), PAL.ink, 0.06), lit: mix(PAL.paper, PAL.orange, 0.1), shade: mix(mix(PAL.paper, PAL.orange, 0.26), PAL.ink, 0.14), line: mix(mix(PAL.paper, PAL.orange, 0.4), PAL.ink, 0.35), inside: mix(mix(PAL.paper, PAL.orange, 0.2), PAL.ink, 0.2) };
// a board of wooden furniture: lit along the edge that faces the light (its top if it lies flat, else its left), shaded opposite
function plank(p, x0, y0, x1, y1) {
  const flat = x1 - x0 > 3 * (y1 - y0);
  for (let y = y0; y < y1; y += 2) for (let x = x0; x < x1; x += 2) {
    const k = flat ? (y - y0) / Math.max(1, y1 - y0) : (x - x0) / Math.max(1, x1 - x0);
    p.block(x, y, 2, 2, k < 0.12 && bayer(x, y) < 0.6 ? OAK.lit : k > 0.82 && bayer(x, y) < (k - 0.82) * 4 ? OAK.shade : OAK.body);
  }
  p.block(x0, y0, x1 - x0, 2, OAK.line); p.block(x0, y1 - 2, x1 - x0, 2, OAK.line); p.block(x0, y0, 2, y1 - y0, OAK.line); p.block(x1 - 2, y0, 2, y1 - y0, OAK.line);
}
function offscreen() { const c = document.createElement("canvas"); c.width = W * DPR; c.height = H * DPR; return c; }
function oval(p, c, fill) {   // fill(x, y, d): d is 0 at the middle, 1 at the rim
  for (let y = c.y - c.ry; y < c.y + c.ry; y += 2) for (let x = c.x - c.rx; x < c.x + c.rx; x += 2) { const d = Math.hypot((x - c.x) / c.rx, (y - c.y) / c.ry); if (d <= 1) fill(x, y, d); }
}
function blob(p, cx, cy, rx, ry, seed, cols) {   // a rounded mass in the print's dots: lit at the top left, darker underneath
  for (let y = cy - ry; y < cy + ry; y += 2) for (let x = cx - rx; x < cx + rx; x += 2) {
    const d = Math.hypot((x - cx) / rx, (y - cy) / ry) + (vnoise(x * 0.15 + y * 0.07, seed) - 0.5) * 0.35;
    if (d > 1) continue;
    const light = (cx - x) / rx * 0.4 + (cy - y) / ry * 0.6;
    p.block(x, y, 2, 2, light > 0.35 && bayer(x, y) < 0.6 ? cols[0] : light < -0.3 && bayer(x, y) < 0.7 ? cols[2] : cols[1]);
  }
}

return { BAYER, CLIMATE, FONT, OAK, PAL, POOL, PRECIP, SNOWY, WX, WX_AIM, bayer, birds, blob, cache, cat, catRows, chars, clouds, disc, dust, fbm, glyphImg, hash, hex, land, localWeather, makePen, meteor, mix, offscreen, oval, overcast, peaks, pick, plank, precip, ripple, screenFill, setWeather, smooth, snowLine, sprite, stars, tone, trees, typeSize, vnoise, weatherStep, wrap };
}
