// 衣櫥 on the desktop: a dressing room. A wardrobe of a wardrobe's own proportions, a dressing table whose mirror shows the skin,
// a picture on the wall, a trunk. Every line of skins has its own piece of furniture.
/** Where each piece stands in a window W by H. At 1000 wide everything just fits; wider windows give the table and the gaps room. */
export function dressingPlan(W, H) {
  const F = H - 118, e = W - 1000, e2 = (v) => Math.round(v / 2) * 2, tw = e2(404 + Math.min(170, e * .42)), gap = Math.max(0, (e - (tw - 404)) / 4);
  const wx = e2(54 + gap * .8), tx = e2(wx + 252 + 46 + gap), rx = e2(tx + tw + 22 + gap * 1.1), top = Math.max(108, F - 620), base = F - 12, low = base - 38;
  const mid = e2((top + 22 + low) / 2) + 6, desk = F - 178, fy = Math.max(98, e2(desk - 330));
  return { F, top, base, low, mid, desk,
    ward: { x0: wx, x1: wx + 252, rail1: top + 34, rail2: mid + 28 }, table: { x0: tx, x1: tx + tw, y: desk },
    mirror: { x0: tx + 10, x1: tx + tw - 10, y0: Math.max(62, e2(desk - 430)), y1: desk - 18 },
    right: { x0: rx, x1: rx + 206 }, frame: { x: rx + 4, y: fy, w: 198, h: Math.min(170, e2(F - 122 - 62 - 34 - fy)) }, trunk: { y0: F - 122, y1: F + 6 } };
}
export function Dressing(K, D, u) {
  const { PAL, OAK, bayer, hash, mix, oval, plank, tone, wrap, cat } = K, { W, H, DARK, F, wall, wainscot, boards, shadow, line, sit, z } = u, R = Math.round, e2 = (v) => R(v / 2) * 2;
  const { ward: A, table: T, mirror: M, right: G } = D, BRASS = mix(PAL.paper, PAL.gold, DARK ? .75 : .85), DEEP = mix(OAK.line, PAL.ink, DARK ? .0 : .3);
  const frame = (p, x0, y0, x1, y1, n) => { plank(p, x0 - n, y0 - n, x1 + n, y0); plank(p, x0 - n, y1, x1 + n, y1 + n); plank(p, x0 - n, y0, x0, y1); plank(p, x1, y0, x1 + n, y1); };
  const knob = (p, x, y) => { p.block(x - 3, y - 3, 6, 6, DEEP); p.block(x - 2, y - 2, 4, 4, BRASS); };
  const pull = (p, x, y) => { p.block(x - 14, y, 28, 4, DEEP); p.block(x - 12, y, 24, 2, BRASS); };
  const panel = (p, x0, y0, x1, y1) => { p.block(x0, y0, x1 - x0, 2, OAK.shade); p.block(x0, y0, 2, y1 - y0, OAK.shade); p.block(x0, y1 - 2, x1 - x0, 2, OAK.lit); p.block(x1 - 2, y0, 2, y1 - y0, OAK.lit); };

  function wardrobe(p) {
    // two doors, opened towards us: narrow, because we see them nearly edge on; a long mirror inside each
    for (const sd of [-1, 1]) { const hinge = sd < 0 ? A.x0 : A.x1, dw = 40; for (let x = 0; x < dw; x += 2) { const k = x / dw, a = D.top + 14 - k * 10, b = D.base + k * 14; for (let y = a; y < b; y += 2) { const yy = e2(y), edge = x < 2 || x >= dw - 4 || y - a < 2 || b - y <= 2, gl = x > 9 && x < dw - 10 && y > a + 26 && y < b - 34, rim = x > 5 && x < dw - 6 && y > a + 22 && y < b - 30; p.block(sd < 0 ? hinge - x - 2 : hinge + x, yy, 2, 2, edge ? OAK.line : gl ? mix(PAL.paper, PAL.blue, (DARK ? .16 : .1) + (bayer(x, yy) < .2 + .5 * (y - a) / (b - a) ? .12 : 0)) : rim ? OAK.shade : bayer(x, yy) < .25 ? OAK.shade : OAK.body); } } shadow(p, sd < 0 ? hinge - dw : hinge, sd < 0 ? hinge : hinge + dw, D.base + 14, 8, .5); }
    p.block(A.x0 + 10, D.top + 20, A.x1 - A.x0 - 20, D.low - D.top - 20, OAK.inside);
    for (let x = A.x0 + 30; x < A.x1 - 12; x += 28) for (let y = D.top + 20; y < D.low; y += 2) if (bayer(x, y) < .5) p.block(x, y, 2, 2, OAK.shade);
    for (const [y0, n] of [[D.top + 20, 44], [D.mid + 16, 30]]) for (let y = y0; y < y0 + n; y += 2) for (let x = A.x0 + 10; x < A.x1 - 10; x += 2) if (bayer(x, y) < .75 * (1 - (y - y0) / n)) p.block(x, y, 2, 2, DEEP);
    plank(p, A.x0 - 14, D.top - 10, A.x1 + 14, D.top - 2); plank(p, A.x0 - 8, D.top - 2, A.x1 + 8, D.top + 4); plank(p, A.x0 - 2, D.top + 4, A.x1 + 2, D.top + 22);
    for (let x = A.x0 + 4; x < A.x1 - 4; x += 8) p.block(x, D.top - 1, 4, 3, OAK.shade);   // a toothed moulding
    plank(p, A.x0, D.top + 20, A.x0 + 10, D.base); plank(p, A.x1 - 10, D.top + 20, A.x1, D.base); plank(p, A.x0 + 10, D.mid, A.x1 - 10, D.mid + 18);
    for (const y of [A.rail1, A.rail2]) { p.block(A.x0 + 10, y, A.x1 - A.x0 - 20, 4, tone(.72)); p.block(A.x0 + 10, y, A.x1 - A.x0 - 20, 2, tone(.4)); for (const x of [A.x0 + 10, A.x1 - 16]) p.block(x, y - 3, 6, 10, BRASS); }
    const c = e2((A.x0 + A.x1) / 2); for (const [a, b] of [[A.x0 + 10, c], [c, A.x1 - 10]]) { plank(p, a, D.low, b, D.base); panel(p, a + 8, D.low + 8, b - 8, D.base - 6); knob(p, e2((a + b) / 2), D.low + 19); }
    plank(p, A.x0 - 6, D.base, A.x1 + 6, D.base + 8); for (const x of [A.x0, A.x1 - 14]) { p.block(x, D.base + 8, 14, 10, OAK.line); p.block(x + 2, D.base + 8, 10, 6, OAK.shade); } shadow(p, A.x0 - 8, A.x1 + 10, F + 6, 10, .7);
    // on top: a hat box, a rolled blanket
    const y = D.top - 10, hb = A.x1 - 70; p.block(hb, y - 30, 54, 30, OAK.line); p.block(hb + 2, y - 28, 50, 28, mix(PAL.paper, PAL.pink, DARK ? .45 : .42)); for (let x = hb + 6; x < hb + 52; x += 8) p.block(x, y - 20, 2, 20, mix(PAL.paper, PAL.pink, DARK ? .65 : .7)); p.block(hb - 4, y - 34, 62, 10, OAK.line); p.block(hb - 2, y - 32, 58, 6, mix(PAL.paper, PAL.pink, DARK ? .6 : .62)); p.block(hb + 24, y - 34, 6, 34, mix(PAL.paper, PAL.red, .7));
  }
  function table(p) {
    const y = T.y, x0 = T.x0, x1 = T.x1, c = e2((x0 + x1) / 2), dr = y + 12, db = y + 62, leg = 20;
    shadow(p, x0 - 6, x1 + 8, F + 6, 14, .6); shadow(p, x0 + 20, x1 - 20, db + 2, 26, .5);
    for (const x of [x0 + 6, x1 - 26]) { for (let yy = db; yy < F + 6; yy += 2) { const k = (yy - db) / (F + 6 - db), w = leg - e2(k * 10); p.block(x + (leg - w) / 2, yy, w, 2, OAK.line); p.block(x + (leg - w) / 2 + 2, yy, w - 4, 2, k < .06 ? OAK.shade : OAK.body); } }
    plank(p, x0, dr, x1, db); for (const [a, b] of [[x0 + 8, c - 4], [c + 4, x1 - 8]]) { plank(p, a, dr + 6, b, db - 6); }
    plank(p, x0 - 10, y, x1 + 10, y + 12); shadow(p, x0, x1, y + 12, 6, .6);
    // the mirror: a wide glass in a carved frame, on two posts, bulbs down its sides
    const q = M; for (const x of [q.x0 + 26, q.x1 - 34]) plank(p, x, q.y1 + 12, x + 8, y); frame(p, q.x0 + 12, q.y0 + 12, q.x1 - 12, q.y1, 12); p.block(q.x0 + 12, q.y0 + 12, q.x1 - q.x0 - 24, q.y1 - q.y0 - 12, mix(PAL.paper, PAL.blue, DARK ? .14 : .1));
    for (let k = 0; k < 5; k++) { const w = 60 - k * 12; p.block(c - w, q.y0 - 2 - k * 3, w * 2, 4, OAK.line); if (w > 12) p.block(c - w + 2, q.y0 - k * 3, w * 2 - 4, 2, OAK.lit); } knob(p, c, q.y0 - 12);
    // things on the table: a lamp would hide the glass, so small ones at each end
    const bottle = (x, w, h, col, cap) => { p.block(x, y - h, w, h, tone(.75, col)); p.block(x + 2, y - h + 2, w - 4, h - 4, mix(PAL.paper, col, .42)); p.block(x + 2, y - h + 2, 2, h - 6, mix(PAL.paper, col, .12)); p.block(x + w / 2 - 3, y - h - 6, 6, 6, cap); };
    bottle(x0 + 2, 14, 22, PAL.blue, BRASS); bottle(x0 + 20, 10, 14, PAL.pink, tone(.6)); bottle(x0 + 46, 18, 12, PAL.green, BRASS);
    p.block(x1 - 74, y - 4, 44, 4, DEEP); p.block(x1 - 70, y - 4, 36, 2, BRASS); for (const [i, col] of [[0, PAL.red], [1, PAL.blue], [2, PAL.cream]]) { p.block(x1 - 66 + i * 10, y - 10, 8, 6, tone(.7, col)); p.block(x1 - 64 + i * 10, y - 8, 4, 2, mix(PAL.paper, col, .4)); }   // a dish of buttons
  }
  function rightWall(p) {
    const { frame: f, trunk: t } = D, x = f.x;
    line(p, x + f.w / 2 - 2, f.y - 22, x + 34, f.y - 8, tone(.6)); line(p, x + f.w / 2 - 2, f.y - 22, x + f.w - 38, f.y - 8, tone(.6)); p.block(x + f.w / 2 - 4, f.y - 24, 4, 4, BRASS); frame(p, x + 8, f.y + 2, x + f.w - 8, f.y + f.h - 8, 8); shadow(p, x + 2, x + f.w + 2, f.y + f.h, 8, .5);
    // the trunk: its lid leans back, leather straps, brass corners
    const lid = t.y0 - 62, lx0 = G.x0 + 6, lx1 = G.x1 - 6, LE = { b: mix(PAL.paper, mix(PAL.orange, PAL.red, .45), DARK ? .34 : .48), d: mix(mix(PAL.orange, PAL.red, .5), PAL.ink, DARK ? .0 : .42), s: mix(mix(PAL.paper, PAL.orange, .5), PAL.ink, DARK ? .0 : .22) };
    p.block(lx0, lid, lx1 - lx0, t.y0 - lid + 4, LE.d); p.block(lx0 + 4, lid + 4, lx1 - lx0 - 8, t.y0 - lid, mix(PAL.paper, PAL.blue, DARK ? .2 : .24)); for (let y = lid + 8; y < t.y0; y += 8) for (let x = lx0 + 8 + (y / 8 % 2) * 6; x < lx1 - 8; x += 12) p.block(x, y, 2, 2, mix(PAL.paper, PAL.blue, .5));
    p.block(lx0 + 4, t.y0 - 10, lx1 - lx0 - 8, 14, DARK ? '#0B0A09' : mix(PAL.ink, PAL.paper, .2));
    u.trunkFront = (p) => {
      p.block(G.x0, t.y0, G.x1 - G.x0, t.y1 - t.y0, LE.d); for (let y = t.y0 + 2; y < t.y1 - 2; y += 2) for (let x = G.x0 + 2; x < G.x1 - 2; x += 2) p.block(x, y, 2, 2, y < t.y0 + 8 || bayer(x, y) < .06 + .5 * Math.max(0, (y - t.y1 + 44) / 44) ? LE.s : LE.b);
      for (const x of [G.x0 + 34, G.x1 - 50]) { p.block(x, t.y0, 16, t.y1 - t.y0, LE.d); p.block(x + 2, t.y0, 12, t.y1 - t.y0, mix(LE.d, PAL.paper, .22)); p.block(x + 4, t.y0 + 30, 8, 12, BRASS); p.block(x + 6, t.y0 + 33, 4, 6, LE.d); }
      for (const [x, y] of [[G.x0, t.y0], [G.x1 - 12, t.y0], [G.x0, t.y1 - 12], [G.x1 - 12, t.y1 - 12]]) { p.block(x, y, 12, 12, DEEP); p.block(x + 2, y + 2, 8, 8, BRASS); p.block(x + 4, y + 4, 2, 2, PAL.cream); }
      shadow(p, G.x0 - 4, G.x1 + 6, t.y1, 10, .8);
    };
  }
  function bg(p) {
    wall(p); wainscot(p); boards(p, F);
    const c = (T.x0 + T.x1) / 2; oval(p, { x: c, y: H - 54, rx: Math.min(300, (T.x1 - T.x0) * .62), ry: 40 }, (x, y, d) => p.block(x, y, 2, 2, d > .93 ? ((x + y) % 8 < 4 ? tone(.4, PAL.red) : tone(.26, PAL.red)) : d > .89 || d < .84 && d > .8 ? PAL.paper : mix(PAL.paper, PAL.red, .12)));
    if (DARK) for (let y = M.y0 - 40; y < M.y1 + 20; y += 2) for (let x = M.x0 - 46; x < M.x1 + 46; x += 2) { const d = Math.max(M.x0 - x, x - M.x1, M.y0 - y, 0); if (d > 0 && bayer(x, y) < .34 * (1 - d / 46)) p.block(x, y, 2, 2, mix(PAL.paper, PAL.gold, .4)); }
    wardrobe(p); rightWall(p);
  }
  function front(p) { u.trunkFront(p); table(p); }
  function fx(p, t, L) {
    // the glint on the door mirrors; the cats
    { const k = wrap(t / 9, 1) * 1.8 - .4; for (const a of [A.x0 - 32, A.x1 + 10]) for (let y = D.top + 50; y < D.base - 30; y += 2) { const x = e2(a + k * 110 - (y - D.top) * .12); if (x >= a && x < a + 20) p.block(x, y, 2, 2, PAL.cream, .7); } }
    if (L.pets) sit(p, 'momo', L.away ? 'sleep' : 'loaf', A.x0 + 104, D.top - 10, t, { face: L.happy ? 'happy' : undefined });
  }
  function over(p, t, L) {
    const n = Math.max(4, Math.floor((M.y1 - M.y0 - 30) / 54)); for (const x of [M.x0 + 6, M.x1 - 6]) for (let i = 0; i < n; i++) { const y = M.y0 + 30 + i * (M.y1 - M.y0 - 48) / (n - 1); p.block(e2(x) - 4, e2(y) - 4, 8, 8, DEEP); p.block(e2(x) - 2, e2(y) - 4, 4, 8, DARK ? PAL.cream : '#FFFFFF'); p.block(e2(x) - 4, e2(y) - 2, 8, 4, DARK ? PAL.cream : '#FFFFFF'); if (DARK) p.block(e2(x) - 8, e2(y) - 8, 16, 16, PAL.gold, .14 + .03 * Math.sin(t * 2 + i)); }
    const c = e2((T.x0 + T.x1) / 2) + 20, y = F + 26;   // a padded stool, Mimi on it
    for (const x of [c - 30, c + 24]) { p.block(x, y - 34, 6, 36, OAK.line); p.block(x + 2, y - 34, 2, 34, OAK.body); } shadow(p, c - 36, c + 38, y + 2, 8, .6); p.block(c - 38, y - 48, 76, 16, mix(PAL.paper, PAL.red, .75)); p.block(c - 36, y - 46, 72, 12, mix(PAL.paper, PAL.red, DARK ? .42 : .44)); p.block(c - 34, y - 46, 68, 3, mix(PAL.paper, PAL.red, .25)); p.block(c - 38, y - 34, 76, 4, BRASS);
    for (const [dx, dy] of [[-104, 2], [-82, 6]]) { const x = c + dx, yy = y + dy, B1 = mix(PAL.paper, PAL.blue, .8), B2 = mix(PAL.paper, PAL.blue, .45), B3 = mix(PAL.paper, PAL.blue, .2); p.block(x + 2, yy - 10, 12, 22, B1); p.block(x, yy - 8, 16, 18, B1); p.block(x + 2, yy - 8, 12, 18, B3); p.block(x + 2, yy + 0, 12, 10, B2); p.block(x + 2, yy + 0, 12, 2, B1); p.block(x + 6, yy + 3, 4, 4, PAL.cream); }   // slippers, left on the rug
    if (L.pets) { cat(p, 'mimi', L.away ? 'sleep' : 'sit', c - 24, y - 78, 2, t, { face: L.happy ? 'sparkle' : undefined }); if (L.away) z(p, c + 20, y - 76, t); }
  }
  return { bg, fx, front, over };
}
/** A skin as something to wear. Each has its own cut and cloth; the left half is the skin by day, the right half by night. Drawn on the room's 2 px grid. */
const CUT = {
  // sleeve: share of the length, width; hem: how the bottom ends; less: rows shorter than the longest
  simple: { sleeve: .5, hem: 'flat', less: 4 }, soft: { sleeve: .54, hem: 'round', less: 8, puff: 1 }, cut: { sleeve: .3, hem: 'zig', less: 2 }, water: { sleeve: 0, hem: 'wave', less: 0 }, line: { sleeve: .56, hem: 'flat', less: 0 },
  glass: { sleeve: .26, hem: 'wave', less: 2 }, sakura: { sleeve: .46, hem: 'flat', less: 0, wide: 1 }, cent: { sleeve: .5, hem: 'tail', less: 3 }, cloud: { sleeve: .5, hem: 'scallop', less: 8, puff: 1 }, pixel: { sleeve: .28, hem: 'step', less: 6 },
};
export function garment(s, h, ui) {
  const W = 22, H = Math.floor(h / 2), c = document.createElement('canvas'); c.width = W; c.height = H; c.style.cssText = `position:absolute;left:0;top:0;width:${W * 2}px;height:${H * 2}px;image-rendering:pixelated`;
  const g = c.getContext('2d'), dot = (x, y, col, w = 1, t = 1) => { g.fillStyle = col; g.fillRect(x, y, w, t); }, mixc = (a, b, k) => { const q = (v) => [1, 3, 5].map((i) => parseInt(v.slice(i, i + 2), 16)), A = q(a), B = q(b); return '#' + A.map((v, i) => Math.round(v + (B[i] - v) * k).toString(16).padStart(2, '0')).join(''); };
  const U = CUT[s.id], top = 5, n = H - top - 1 - U.less, sl = Math.round(n * U.sleeve), P = [s.c.light, s.c.dark];
  // k: cells from the middle, 0 to 10; y: rows from the collar
  const hem = (k) => ({ flat: 0, round: k > 4 ? k - 4 : 0, zig: k % 4 < 2 ? k % 2 : 2 - k % 2, wave: Math.round(1 + Math.sin(k * 1.1)), tail: k < 2 ? 5 : k < 4 ? 2 : 0, scallop: k % 4 === 3 ? 2 : k % 4 === 1 ? 0 : 1, step: Math.floor(k / 2) % 2 * 2 })[U.hem];
  const body = (y) => Math.min(8, (U.sleeve ? 5 : 4) + Math.floor(y / (n / (U.sleeve ? 3 : 4.5)))), inside = (k, y) => { if (y < 0 || k > 10) return false; if (y < 5 && k > 3 + y * 1.7) return false; if (y < 2 && k < 2 - y) return false; if (k <= body(y) && y < n - hem(k)) return true; return k > body(y) && k > 6 - (y < 6 ? 2 : 0) && y < sl + (U.wide ? (k > 8 ? 0 : 1) : 0); };
  const cloth = (k, y, p, i) => {   // what is printed or woven there, or nothing
    const low = n - y, slv = k > body(y) || (k > 6 && y < sl);
    switch (s.id) {
      case 'simple': if (k === 0 && y > 4) return y % 5 === 0 ? p.k : mixc(p.p, p.k, .18); if (k >= 3 && k <= 5 && y >= 11 && y <= 14) return y === 11 ? p.a : mixc(p.p, p.k, .1); return slv && y > sl - 3 ? p.a : 0;
      case 'soft': if (y % 6 === 5) return mixc(p.p, p.k, .2); if (y % 6 === 0) return mixc(p.p, '#FFFFFF', i ? .12 : .7); if (k === 0) return p.a; return y < 4 && k < 4 ? p.a : 0;
      case 'cut': { const a = Math.floor((y + (k > 4 ? 3 : 0)) / 8), q = (a + (k > 4 ? 1 : 0)) % 3; return (y + (k > 4 ? 3 : 0)) % 8 === 0 || k === 4 ? mixc(p.p, p.k, .25) : q === 0 ? p.a : q === 1 ? (i ? p.c : '#2450C0') : 0; }
      case 'water': { const v = Math.sin(k * .7 + y * .42) + Math.sin(y * .2 - k * .5); if (low < 5) return p.a; return v > 1.25 ? mixc(p.p, i ? '#9FD0E6' : '#FFFFFF', i ? .55 : .9) : v < -1.2 ? mixc(p.p, '#5E8FA6', .3) : 0; }
      case 'line': if (k === 0) return p.k; return k % 3 === 2 ? mixc(p.p, p.k, .5) : y === sl - 2 && slv ? p.k : 0;
      case 'glass': { const v = (k * (i ? -1 : 1) + y + 40) % 18; return v < 3 ? mixc(p.p, '#FFFFFF', i ? .28 : .75) : v === 5 ? mixc(p.p, '#FFFFFF', i ? .16 : .5) : low < 6 ? p.a : 0; }
      case 'sakura': if (y >= 17 && y < 23) return y === 19 || y === 20 ? mixc(p.a, '#FFFFFF', .55) : p.a; { const X = (k + Math.floor(y / 9) * 5) % 9, Y = y % 9; return (X === 4 && Y > 2 && Y < 6) || (Y === 4 && X > 2 && X < 6) ? mixc(p.p, p.a, .75) : 0; }
      case 'cent': if (y < 5 && k > 5) return '#D6A544'; if (k === 2 && y > 6 && y < n - 8 && y % 4 < 2) return '#D6A544'; if (k >= 4 && k <= 6 && y >= 12 && y <= 16) return k === 5 && y === 14 ? '#8A6420' : (k === 5 || (y > 12 && y < 16)) ? '#E3B654' : 0; return slv && y > sl - 4 ? '#D6A544' : 0;
      case 'cloud': { if (low < 6 || (slv && y > sl - 4) || (y < 3)) return i ? '#DDE8F2' : '#FFFFFF'; const X = (k + Math.floor(y / 11) * 4) % 10, Y = y % 11; return (Y === 5 && X > 1 && X < 8) || (Y === 4 && X > 2 && X < 7) || (Y === 3 && X > 3 && X < 6) ? (i ? '#8FA9BF' : '#FFFFFF') : 0; }
      case 'pixel': if (y >= 9 && y < 15) { const heart = ['11001', '11111', '11111', '01110', '00100'][y - 9]; return k < 5 && y < 14 && (['111100', '111111', '111111', '111110', '111000'][y - 9] || '')[k] === '1' && k < 4 + (y < 12 ? 1 : 0) - (y > 12 ? 2 : 0) && !(y === 9 && k < 1) ? p.a : 0; } return low < 9 ? ((Math.floor(k / 2) + Math.floor(y / 2)) % 2 ? p.a : p.m) : slv && y > sl - 3 ? p.a : 0;
    } return 0;
  };
  for (const i of [0, 1]) { const p = P[i], edge = i ? mixc(p.p, '#FFFFFF', .42) : mixc(p.p, p.k, .66), at = (k) => i ? 11 + k : 10 - k;
    for (let y = 0; y < n; y++) for (let k = 0; k < 11; k++) { if (!inside(k, y)) continue; const rim = !inside(k + 1, y) || !inside(k, y - 1) || !inside(k, y + 1), seam = k === body(y) + (body(y) < 6 ? 1 : 0) && y > 6 && y < sl; dot(at(k), y + top, rim || (seam && !U.puff) ? edge : cloth(k, y, p, i) || (k === body(y) - 1 && y > sl && y % 2 ? mixc(p.p, p.k, .14) : p.p)); }
    // the lapel, in the skin's accent
    if (!['soft', 'cloud', 'pixel', 'water'].includes(s.id)) for (let y = 1; y < 7; y++) dot(at(Math.max(0, Math.round(3.4 - y * .55))), y + top, s.id === 'line' ? p.k : s.id === 'cent' ? '#D6A544' : p.a); }
  dot(10, 0, ui, 3); dot(13, 1, ui, 1, 2); dot(11, 3, ui, 2); dot(10, 4, ui, 2, 2);   // the hook
  return c;
}
