// The app's six rooms, side by side, drawn for a desktop window. The drawing tools are the phone's (rooms-kit.js); the rooms
// are composed again for a wide window and leave a place for what each page does: the monitor, the wardrobe, the shelves, the vault door.
import { RoomKit } from "./kit.js";
import { Dressing, dressingPlan } from "./dressing.js";

export const ROOMS = [['home', '首頁'], ['trip', '行旅'], ['closet', '衣櫥'], ['shelf', '書架'], ['cats', '小貓'], ['set', '設定']];
/** Where things are, for a window W by H: the pictures and the page laid over them both read this. C is the middle, F the line the wall meets the floor. */
function settingPlan(C, H) {
  const e2 = (v) => Math.round(v / 2) * 2, g = 12, x0 = C - 372, w3 = e2((744 - 2 * g) / 3), y0 = 88, y1 = H - 114, h = y1 - y0 - 2 * g, r = [e2(h * .37), e2(h * .37)], r3 = h - r[0] - r[1], ya = y0 + r[0] + g, yb = ya + r[1] + g, at = (c, y, hh, n = 1) => ({ x: x0 + c * (w3 + g), y, w: w3 * n + g * (n - 1), h: hh });
  return { x0, x1: C + 372, y0, y1, bx0: C - 388, bx1: C + 388, panels: [at(0, y0, r[0], 2), at(2, y0, r[0]), at(0, ya, r[1]), at(1, ya, r[1]), at(2, ya, r[1]), at(0, yb, r3), at(1, yb, r3), at(2, yb, r3)] };
}
function roomPlan(W, H) {
  const C = Math.round(W / 4) * 2, F = H - 118, desk = F - 88, left = Math.max(6, C - 548 - Math.max(0, Math.min(130, C - 556))), top = 108;
  const hz = Math.round(H * .36 / 2) * 2, v0 = 116, v1 = H - 112, far = Math.round(Math.max(0, Math.min(130, C - 556)) / 2) * 2, gap = Math.round(far * .3) * 2;
  return { W, H, C, F,
    home: { desk, left, scr: { x: C - 472 - far, y: 156, w: 560 + far + gap, h: desk - 34 - 156 }, win: { x0: C + 168 + gap, x1: C + 462 + gap, y0: 112, y1: F - 206 }, cab: { x: C + 140 + gap, y: F - 172, w: 350, h: 172 }, rug: { x: C - 60, y: H - 54, rx: 270, ry: 40 }, gap, cushion: { x: C + 330 + gap, y: F + 34, rx: 40, ry: 10 } },
    trip: { hz, sign: { x: C + 196, y: hz + 112, w: 290, h: 196 } },
    closet: dressingPlan(W, H),
    shelf: { x0: C - 470, x1: C + 470, top, rows: [top + 14, top + 14 + Math.round((F - top - 30) * .42 / 2) * 2, top + 14 + Math.round((F - top - 30) * .715 / 2) * 2, F - 12] },
    cats: { ground: F - 40, hx: C - 190, sign: { x: C + 130, y: F - 270, w: 320, h: 196 } },
set: settingPlan(C, H) };
}
/** o: dark, W, H, dpr, weather; look(): { typing, happy, gone, away, pets, met, at, peek, pat, busy, outside } read every frame; outside: a picture the size of the window in place of the view; met: how many of the twelve lanterns are lit, at: the one the cats stand by. Returns draw(pos pair, seconds). */
export function Rooms(canvas, o) {
  const { W, H } = o, DPR = o.dpr || 2, DARK = o.dark, K = RoomKit(DARK, W, H, DPR, o.weather), plan = roomPlan(W, H), { C, F } = plan;
  const { PAL, OAK, WX, SNOWY, bayer, birds, blob, cat, clouds, disc, dust, fbm, hash, land, makePen, meteor, mix, offscreen, oval, overcast, peaks, pick, plank, precip, ripple, screenFill, smooth, snowLine, stars, tone, vnoise, weatherStep, wrap } = K;
  const EDGE = tone(.85), WOOD = mix(PAL.paper, PAL.orange, DARK ? .2 : .16), CASE = DARK ? { body: '#2C2A27', lit: '#3A3732', shade: '#23211F' } : { body: '#DDD6C4', lit: '#EEE8D8', shade: '#C9C1AC' }, SHEETC = DARK ? mix(PAL.paper, PAL.ink, .06) : '#F8F5EC', R = Math.round, e2 = (v) => R(v / 2) * 2;
  const shadow = (p, x0, x1, y, h, k = .5) => { const col = DARK ? mix(PAL.paper, '#000000', .72) : tone(.6); for (let yy = y; yy < y + h; yy += 2) for (let x = x0; x < x1; x += 2) if (bayer(x, yy) < k * (1 - (yy - y) / h)) p.block(x, yy, 2, 2, col); };
  const line = (p, x0, y0, x1, y1, col, s = 2) => { const n = Math.max(1, Math.ceil(Math.hypot(x1 - x0, y1 - y0) / 2)); for (let k = 0; k <= n; k++) p.block(e2(x0 + (x1 - x0) * k / n), e2(y0 + (y1 - y0) * k / n), s, s, col); };
  function boards(p, top) {
    for (let y = top; y < H; y += 2) for (let x = 0; x < W; x += 2) if (bayer(x, y) < .16) p.block(x, y, 2, 2, WOOD);
    const vy = top - 300; for (let xb = C - 1800; xb <= C + 1800; xb += 62) for (let y = top; y < H; y += 2) { const x = e2(C + (xb - C) * (y - vy) / (H - vy)); if (x < -60 || x >= W) continue; p.block(x, y, 2, 2, tone(.3, PAL.orange)); if (hash(xb, y, 3) < .012) p.block(x, y, 38 * (y - vy) / (H - vy), 2, tone(.3, PAL.orange)); }
  }
  const wall = (p, cell = 14) => { for (let y = 16, r = 0; y < F - 8; y += cell, r++) for (let x = (r % 2) * cell / 2; x < W; x += cell) p.glyph('・', x, y, 6, tone(.12)); };
  const wainscot = (p) => { p.block(0, F - 62, W, 2, tone(.3)); for (let x = C % 48 - 48; x < W; x += 48) { p.block(x, F - 54, 38, 44, tone(.12)); p.block(x + 2, F - 52, 34, 40, PAL.paper); } p.block(0, F - 6, W, 6, tone(.35)); };
  const z = (p, x, y, t) => { for (let i = 0; i < 2; i++) { const k = wrap(t * .25 + i / 2, 1); p.glyph('z', x + k * 10, y - k * 28, 6 + (k > .5 ? 2 : 0), tone(.5), false, Math.sin(Math.PI * k) * .8); } };
  // A cat with its weight on something: a short contact shadow, then the cat. Black cat, dark room: cat() gives him his pale rim.
  const sit = (p, who, pose, x, y, t, q = {}) => { cat(p, who, pose, x, y - (who === 'mimi' ? 32 : 30), 2, t, q); const w = who === 'mimi' ? 44 : 40; for (let a = 2; a < w - 2; a += 2) for (let b = 0; b < 6; b += 2) if (b === 0 && a > 3 && a < w - 5 || bayer(a + R(x), b + R(y)) < 1 - b * .16 - Math.max(0, Math.abs(a - w / 2) / w - .3) * 2) p.block(R(x) + a, y + b, 2, 2, DARK ? '#000000' : PAL.ink, DARK ? .7 : b ? .45 : .8); };

  // ── 首頁 · 書房 ── a desk, a window, a cabinet. The monitor's glass is where the page puts a live place to type.
  const HM = plan.home, { scr: S, win: N, cab: B } = HM, rod = N.y0 - 14, tie = R((N.y0 + N.y1) / 2) + 30, mon = { x0: S.x - 14, x1: S.x + S.w + 14, y0: S.y - 14, y1: S.y + S.h + 26, top: S.y - 26 };
  let VIEW, BEAM; const whz = N.y0 + R((N.y1 - N.y0) * .62);
  function view() {
    if (VIEW) return VIEW; VIEW = offscreen(); const p = makePen(VIEW.getContext('2d')), hz = whz, far = peaks(23, hz, 118, 74), mid = peaks(29, hz, 62, 58), near = (x) => hz - 3 - 26 * fbm(x * .03, 7);
    p.block(0, 0, W, H, PAL.paper); disc(p, N.x1 - 74, N.y0 + 56, 20, DARK ? PAL.cream : PAL.red, 14);
    screenFill(p, 0, 0, far, hz, tone(DARK ? .4 : .42, PAL.blue), .55, .22);
    for (let x = N.x0; x < N.x1; x += 2) { const y = far(x); if (y < hz - 60) for (let d = 0; d < 10; d += 2) if (bayer(x, y + d) < .8 - d / 14) p.block(x, Math.ceil(y / 2) * 2 + d, 2, 2, DARK ? PAL.cream : '#FFFFFF'); }
    screenFill(p, 0, 0, mid, hz, tone(DARK ? .55 : .6, PAL.blue), .6, .3); screenFill(p, 0, 0, near, hz, tone(DARK ? .42 : .55), .5, .3);
    for (let x = N.x0; x < N.x1; x += 4) if (hash(x, 0, 45) < .3) { const y = Math.floor(near(x) / 4) * 4; p.glyph('｜', x, y - 4, 4, tone(.55)); p.glyph(pick('leaf', hash(x, 2, 5)), x, y - 8, 4, DARK ? PAL.green : tone(.7, PAL.green)); }
    for (let x = N.x0; x < N.x1; x += 2) { const b = 2 * hz - far(x); for (let y = hz + 2; y < Math.min(b, N.y1); y += 4) if (bayer(x, y) < .5 - .3 * (y - hz) / (b - hz)) p.block(x, y, 2, 2, tone(DARK ? .38 : .42, PAL.blue)); } return VIEW;
  }
  function homeBg(p) {
    wall(p); p.block(0, F - 8, W, 8, PAL.paper); for (let x = 0; x < W; x += 6) p.glyph('＿', x, F - 8, 6, tone(.7)); boards(p, F);
    plank(p, N.x0 - 10, N.y0 - 10, N.x1 + 10, N.y0); plank(p, N.x0 - 10, N.y0, N.x0, N.y1); plank(p, N.x1, N.y0, N.x1 + 10, N.y1); plank(p, N.x0 - 22, N.y1, N.x1 + 22, N.y1 + 8); shadow(p, N.x0 - 20, N.x1 + 20, N.y1 + 8, 8);
    p.block(N.x0 - 42, rod, N.x1 - N.x0 + 84, 4, OAK.line); for (const x of [N.x0 - 46, N.x1 + 42]) { p.block(x - 2, rod - 4, 8, 12, OAK.line); p.block(x, rod - 2, 2, 2, OAK.lit); }
    // At night the glass and the lamp light the wall.
    if (DARK) { for (let y = mon.top - 30; y < HM.desk; y += 2) for (let x = mon.x0 - 30; x < mon.x1 + 30; x += 2) { const d = Math.max(mon.x0 - x, x - mon.x1, mon.top - y, 0); if (d > 0 && bayer(x, y) < .42 * (1 - d / 30)) p.block(x, y, 2, 2, mix(PAL.paper, PAL.blue, .35)); } for (let y = HM.desk - 150; y < HM.desk; y += 2) for (let x = 0; x < mon.x0; x += 2) { const d = Math.hypot(x - HM.left - 34, (y - HM.desk + 44) * .8) / 86; if (d < 1 && bayer(x, y) < .4 * (1 - d)) p.block(x, y, 2, 2, mix(PAL.paper, PAL.gold, .42)); } }
    shadow(p, HM.left + 120, C + 100 + HM.gap, HM.desk + 32, 46, .26); oval(p, HM.rug, (x, y, d) => p.block(x, y, 2, 2, d > .92 ? ((x + y) % 8 < 4 ? tone(.34, PAL.blue) : tone(.2, PAL.blue)) : d > .88 || d < .82 ? PAL.paper : x % 4 ? tone(.16, PAL.blue) : PAL.paper));
    const q = HM.cushion; oval(p, { ...q, y: q.y + 6 }, (x, y) => { if (bayer(x, y) < .5) p.block(x, y, 2, 2, DARK ? '#000000' : tone(.35)); }); oval(p, q, (x, y, d) => p.block(x, y, 2, 2, d > .86 ? mix(PAL.paper, PAL.red, .45) : y < q.y - 2 && bayer(x, y) < .5 ? mix(PAL.paper, PAL.red, .16) : mix(PAL.paper, PAL.red, DARK ? .3 : .26)));
  }
  function curtain(p, t, side) {
    const at = side < 0 ? N.x0 - 40 : N.x1 + 40, body = mix(PAL.paper, PAL.blue, DARK ? .2 : .14), fold = tone(DARK ? .42 : .4, PAL.blue), lit = mix(PAL.paper, PAL.blue, DARK ? .3 : .05);
    for (let y = rod + 4; y < N.y1 + 30; y += 2) {
      let w; if (y < tie) { const s = (y - rod) / (tie - rod); w = 32 + 44 * Math.cos(s * Math.PI / 2) + Math.sin(Math.PI * s) * Math.sin(t * .55 + y * .03) * 2; } else { const s = (y - tie) / (N.y1 + 30 - tie); w = 32 + 16 * s ** .7 + s * Math.sin(t * .7 + y * .04) * 2; }
      const a = side < 0 ? at : at - w; p.block(a, y, w, 2, body); for (const f of [.16, .36, .58, .8]) { const x = e2(side < 0 ? a + w * f : a + w * (1 - f)); p.block(x, y, 2, 2, fold); p.block(x - 2 * side, y, 2, 2, lit); } p.block(side < 0 ? a + w - 2 : a, y, 2, 2, fold);
    }
    for (let x = 0; x < 76; x += 10) p.block(side < 0 ? at + x : at - x - 4, rod - 2, 4, 8, OAK.line); const x = side < 0 ? at : at - 34; p.block(x, tie - 2, 34, 6, mix(PAL.paper, PAL.gold, .55)); p.block(x, tie + 2, 34, 2, mix(PAL.paper, PAL.gold, .85));
  }
  function homeFx(p, t, L) {
    const g = p.g; g.save(); g.beginPath(); g.rect(N.x0 * DPR, N.y0 * DPR, (N.x1 - N.x0) * DPR, (N.y1 - N.y0) * DPR); g.clip(); const far = L.outside; if (far) { g.imageSmoothingEnabled = false; g.drawImage(far, N.x0 * DPR, N.y0 * DPR, (N.x1 - N.x0) * DPR, (N.y1 - N.y0) * DPR); g.restore(); } else {
    g.drawImage(view(), 0, 0);
    if (DARK) { for (let i = 0; i < 26; i++) p.glyph(pick('star', hash(i, 4, 8)), N.x0 + hash(i, 1, 8) * (N.x1 - N.x0), N.y0 + hash(i, 2, 8) * 90, 6, tone(.4 + .5 * hash(i, 5, 8)), false, .35 + .65 * (.5 + .5 * Math.sin(t * (.6 + hash(i, 3, 8)) + i * 1.7))); }
    g.save(); g.translate((N.x0 - 120) * DPR, 0); clouds(p, 0, t, N.y0 + 16, 7, 11); if (!DARK) birds(p, 0, t, 3, N.y0 + 20); g.restore();
    for (let i = 0; i < 36; i++) { const sp = .3 + hash(i, 4, 61) * .5; p.turning(hash(i, 3, 61) < .25 ? 'wave' : 'flat', i, 5 + sp * 4, t, N.x0 + hash(i, 2, 61) * (N.x1 - N.x0) + Math.sin(t * sp + i) * 2, whz + 4 + hash(i, 1, 61) ** 1.3 * (N.y1 - whz - 10), 6, tone(.32, PAL.blue), false, .55 + .45 * Math.sin(t * sp * 1.3 + i)); }
    for (let y = whz + 4, j = 0; y < N.y1; y += 6, j++) p.glyph('ー', N.x1 - 78 + Math.sin(t * .8 + j) * 5, y, 6, DARK ? PAL.cream : PAL.red, true, .35 + .55 * (.5 + .5 * Math.sin(t * 1.6 + j * .9)));
    overcast(p, 0, t, N.y0, whz - 10, 29); precip(p, 0, t, N.y0, N.y1); g.restore(); } if (!far && WX.k.snow > .02) snowLine(p, N.x0, N.x1, N.y1, 6);
    const my = N.y0 + R((N.y1 - N.y0) * .3), mx = R((N.x0 + N.x1) / 4) * 2; p.block(mx - 2, N.y0, 4, N.y1 - N.y0, OAK.line); p.block(mx - 1, N.y0, 2, N.y1 - N.y0, OAK.body); p.block(N.x0, my, N.x1 - N.x0, 4, OAK.line); p.block(N.x0, my + 1, N.x1 - N.x0, 2, OAK.body);
    curtain(p, t, -1); curtain(p, t, 1);
    if (!far && !DARK && WX.k.cloud < .99) { if (!BEAM) { BEAM = offscreen(); const b = makePen(BEAM.getContext('2d')); for (let y = F + 4; y < H - 10; y += 2) { const k = (y - F) / 108, x0 = N.x0 - 30 - k * 70, x1 = N.x1 - 60 - k * 40; for (let x = e2(x0); x < x1; x += 2) if (Math.abs(x - (x0 + x1) / 2) > 5 && bayer(x, y) < .42 * (1 - k * .7)) b.block(x, y, 2, 2, '#FFFDF4'); } } g.globalAlpha = 1 - WX.k.cloud; g.drawImage(BEAM, 0, 0); g.globalAlpha = 1; for (let i = 0; i < 18; i++) { const k = wrap(t * .02 * (.5 + hash(i, 1, 9)) + hash(i, 2, 9), 1); p.block(R(N.x0 - 20 + hash(i, 3, 9) * 210 - k * 50 + Math.sin(t * .4 + i) * 8), R(F - 40 + k * 130), 2, 2, tone(.5, PAL.gold), Math.max(0, Math.sin(t * .7 + i * 1.3)) * .8 * (1 - WX.k.cloud)); } }
    const q = HM.cushion; if (L.pets) { if (L.happy) sit(p, 'mimi', 'sit', q.x - 22, q.y - 2, t, { face: 'happy' }); else { sit(p, 'mimi', 'sleep', q.x - 24, q.y - 2, t); z(p, q.x + 18, q.y - 24, t); } }
    if (L.pets) sit(p, 'momo', L.away ? 'sleep' : L.typing ? 'sit' : wrap(t, 14) > 10.5 ? 'back' : 'sit', S.x + 60, mon.top, t, { face: L.gone ? 'wide' : L.happy ? 'happy' : L.typing ? 'focus' : undefined });
  }
  function homeFront(p) {
    const { x0, x1, y0, y1, top } = mon, desk = HM.desk, x9 = C + 128 + HM.gap;
    for (let y = top; y < y0; y += 2) { const inset = e2((y0 - y) * 1.8); p.block(x0 + inset, y, x1 - x0 - 2 * inset, 2, y === top ? EDGE : CASE.lit); p.block(x0 + inset, y, 2, 2, EDGE); p.block(x1 - inset - 2, y, 2, 2, EDGE); }
    for (let y = y0; y < y1; y += 2) for (let x = x0; x < x1; x += 2) {
      if ((x - x0 < 4 || x1 - x <= 4) && (y - y0 < 4 || y1 - y <= 4)) continue; if (x >= S.x - 2 && x < S.x + S.w + 2 && y >= S.y - 2 && y < S.y + S.h + 2) { p.block(x, y, 2, 2, '#1E1C1A'); continue; }
      const rim = x - x0 < 2 || x1 - x <= 2 || y - y0 < 2 || y1 - y <= 2 || ((x - x0 < 6 || x1 - x <= 6) && (y - y0 < 6 || y1 - y <= 6)), bev = Math.max(S.x - 4 - x, x - S.x - S.w - 2, S.y - 4 - y, y - S.y - S.h - 2) < 0, low = y > S.y + S.h || x > S.x + S.w, sh = Math.max((x - x1 + 16) / 16, (y - y1 + 12) / 12, 0);
      p.block(x, y, 2, 2, rim ? EDGE : bev ? (low ? CASE.lit : CASE.shade) : sh > 0 && bayer(x, y) < sh * .5 ? CASE.shade : y - y0 < 6 ? CASE.lit : CASE.body);
    }
    for (let x = x0 + 24; x < x0 + 92; x += 4) p.block(x, y1 - 16, 2, 6, CASE.shade); for (let y = y0 + 6; y < y1; y += 2) for (let x = x1; x < x1 + 6; x += 2) if (bayer(x, y) < .5) p.block(x, y, 2, 2, EDGE);
    const cx = e2((x0 + x1) / 2); 
    // the desk, its top seen a little from above
    for (let y = desk - 8; y < desk + 12; y += 2) for (let x = HM.left; x < x9; x += 2) { p.block(x, y, 2, 2, y === desk - 8 ? OAK.line : bayer(x, y) < .25 + (y - desk) / 60 ? OAK.body : OAK.lit); }
    for (let i = 0; i < 26; i++) { const x = e2(HM.left + 8 + hash(i, 1, 7) * (x9 - HM.left - 60)); p.block(x, desk - 4 + (i % 7) * 2, 12 + e2(hash(i, 2, 7) * 26), 2, OAK.body); } p.block(cx - 40, y1, 80, 4, EDGE); p.block(cx - 36, y1, 72, 2, CASE.shade); p.block(cx - 64, y1 + 4, 128, 4, EDGE); p.block(cx - 62, y1 + 4, 124, 2, CASE.lit); shadow(p, cx - 60, cx + 70, y1 + 8, 6, .6);
    plank(p, HM.left, desk + 12, x9, desk + 24); for (const [a, b] of [[desk + 24, desk + 56], [desk + 56, F]]) { plank(p, HM.left + 10, a, HM.left + 124, b); p.block(HM.left + 58, (a + b) / 2 - 2, 16, 4, OAK.line); p.block(HM.left + 60, (a + b) / 2 - 2, 12, 2, PAL.gold); } plank(p, x9 - 22, desk + 24, x9 - 8, F);
    shadow(p, HM.left + 8, HM.left + 130, F, 10); shadow(p, x9 - 26, x9 - 4, F, 10);
    // a keyboard, a mug, the lamp
    const kx = cx - 118, ky = desk - 2; p.block(kx, ky, 236, 12, EDGE); p.block(kx + 2, ky, 232, 10, CASE.body); for (let r = 0; r < 3; r++) for (let x = kx + 6 + r * 2; x < kx + 228; x += 10) if (!(r === 2 && x > kx + 60 && x < kx + 160)) p.block(x, ky + 1 + r * 3, 8, 2, DARK ? tone(.5) : '#FFFDF6'); p.block(kx + 66, ky + 7, 94, 2, DARK ? tone(.5) : '#FFFDF6'); shadow(p, kx, kx + 240, ky + 12, 4, .6);
    const mx = x9 - 30; p.block(mx, desk - 14, 18, 18, EDGE); p.block(mx + 2, desk - 12, 14, 14, PAL.cream); p.block(mx + 2, desk - 12, 14, 2, tone(.6, PAL.orange)); p.block(mx + 12, desk - 10, 2, 10, tone(.2)); p.block(mx + 18, desk - 10, 4, 2, EDGE); p.block(mx + 20, desk - 10, 2, 8, EDGE); p.block(mx + 18, desk - 4, 4, 2, EDGE); shadow(p, mx, mx + 22, desk + 4, 4, .6);
    const lx = HM.left + 22, lc = DARK ? tone(.6) : tone(.75), hx = lx + 8, hy = desk - 86; p.block(lx - 14, desk - 2, 28, 4, lc); p.block(lx - 10, desk - 4, 20, 2, tone(.4)); line(p, lx, desk - 4, lx - 8, desk - 52, lc); line(p, lx - 8, desk - 52, hx, hy, lc); p.block(lx - 10, desk - 54, 6, 6, lc);
    for (let y = 0; y < 16; y += 2) { const h = 4 + y * .9, c = hx + 2 + y * .5; p.block(e2(c - h), hy + y, e2(h * 2), 2, y > 12 ? tone(.75) : mix(PAL.paper, PAL.red, (DARK ? .5 : .55) + (y % 6 === 0 ? .1 : 0))); p.block(e2(c - h) + 2, hy + y, 2, 2, mix(PAL.paper, PAL.red, .25)); } p.block(hx + 4, hy + 16, 12, 2, DARK ? PAL.cream : tone(.4));
    if (DARK) for (let y = desk - 6; y < desk + 12; y += 2) for (let x = HM.left + 2; x < HM.left + 110; x += 2) if (bayer(x, y) < .55 * (1 - Math.abs(x - hx - 10) / 60)) p.block(x, y, 2, 2, PAL.gold, .65);
    // the cabinet under the window: four drawers, each one a switch; a plant, books and a photo frame on it
    plank(p, B.x - 6, B.y - 10, B.x + B.w + 6, B.y); plank(p, B.x, B.y, B.x + B.w, B.y + B.h - 4); for (let i = 0; i < 4; i++) { const y = B.y + 4 + i * 41; plank(p, B.x + 8, y, B.x + B.w - 8, y + 38); } shadow(p, B.x - 4, B.x + B.w + 6, F - 4, 12);
    const bx = B.x + 18, by = B.y - 10; for (const [a, b, c, d, col] of [[0, 74, -12, 0, PAL.blue], [6, 68, -22, -12, PAL.red], [2, 72, -32, -22, PAL.gold]]) { p.block(bx + a, by + c, b - a, d - c, tone(.7, col)); p.block(bx + a + 2, by + c + 2, b - a - 4, d - c - 4, mix(PAL.paper, col, .45)); p.block(bx + b - 10, by + c + 2, 8, d - c - 4, PAL.cream); p.block(bx + a + 10, by + c + 2, 2, d - c - 4, mix(PAL.paper, col, .8)); }
    const px = B.x + B.w - 46; for (let y = 0; y < 24; y += 2) { const w = y < 6 ? 34 : 30 - y * .4; p.block(e2(px - w / 2), by - 24 + y, e2(w), 2, y < 6 ? tone(.72, PAL.orange) : bayer(y, y * 3) < .5 ? tone(.55, PAL.orange) : tone(.6, PAL.orange)); p.block(e2(px - w / 2), by - 24 + y, 4, 2, tone(.4, PAL.orange)); }
  }
  function homeOver(p, t) {
    const a = .45 + .55 * (.5 + .5 * Math.sin(t * 1.3)); p.block(mon.x1 - 30, mon.y1 - 15, 4, 4, PAL.green, a); p.block(mon.x1 - 32, mon.y1 - 17, 8, 8, PAL.green, a * .18);
    const px = B.x + B.w - 46, by = B.y - 34, lf = DARK ? PAL.green : tone(.75, PAL.green); for (let i = 0; i < 15; i++) { const c = i % 5, r = Math.floor(i / 5); p.glyph(c % 2 ? 'の' : 'ψ', px - 18 + c * 8 + Math.sin(t * .8 + i) * .8 * (1 + r), by - 8 - r * 9 + Math.abs(c - 2) * 2, 8, r === 0 && c % 2 ? tone(.5, PAL.green) : lf); }
    const mx = C + 106 + HM.gap; for (let i = 0; i < 4; i++) { const k = wrap(t * .22 + i / 4, 1); p.turning('cloud', i + 20, 2.2, t, mx - 2 + Math.sin(t * .9 + k * 5) * (2 + k * 4), HM.desk - 22 - k * 38, 6, tone(.4), false, (1 - k) * Math.min(1, k * 5) * .8); }
    if (DARK) { const a2 = t * 1.7, hx = HM.left + 30, hy = HM.desk - 70; p.glyph(Math.sin(t * 22) > 0 ? 'ˇ' : 'ˉ', hx + 4 + Math.cos(a2) * 16, hy + 8 + Math.sin(a2) * 8, 6, PAL.cream, false, .85); }
  }

  // ── 行旅 · 長路 ── the road runs to the hills, twelve lanterns beside it; a board by the road says what is next.
  const T = plan.trip, hz = T.hz, half = (y) => 4 + (y - hz) * .3, hills = peaks(31, hz, 84, 130), hills2 = peaks(37, hz, 40, 84);
  const PLACES = Array.from({ length: 12 }, (_, j) => { const k = j / 11, y = R(H - 40 - k ** .55 * (H - 48 - hz)), d = (y - hz) / (H - hz), s = d < .2 ? 4 : d < .5 ? 6 : 8; return { i: j, y, s, x: C + (j % 2 ? -1 : 1) * (half(y) + 16 + d * 18) }; });
  function field(p, x, y, c, d, hf, wx, row, dep) {
    const Lq = (Math.abs(d) - hf) / (.2 * (y - hz) + 4), col = Math.floor(Lq / 2.4), lg = Math.log(y - hz + 6) * 3.4, band = Math.floor(lg), id = hash(d < 0 ? 1 : 2, col * 31 + band, 61), fl = Lq / 2.4 - col, h = hash(wx, row, 31), k = .25 + dep * .4;
    if (fl < .06 || lg - band < .12) { if (h < .5) p.glyph('・', x, y, c, tone(.3)); return; }
    if (id < .3) { if (Math.floor(Lq * 5) % 2 === 0 && h < .75) p.glyph(pick('grass', hash(wx, row, 32)), x, y, c, tone(k + .1, PAL.green)); }
    else if (id < .48) { if (h < .3) p.glyph(h < .08 ? '〜' : 'ー', x, y, c, tone(k, PAL.blue)); else if (h > .92) p.glyph('ψ', x, y, c, tone(k, PAL.green)); }
    else if (id < .62) { if (h < .22) p.glyph(h < .07 ? '✿' : '・', x, y, c, h < .11 ? PAL.pink : h < .15 ? PAL.gold : tone(k, PAL.green)); }
    else if (id < .78) { if (wx % 3 === 0 && row % 3 === 0) { p.glyph('の', x, y - c, c, tone(k + .15, PAL.green), true); p.glyph('｜', x, y, c, tone(k + .1)); } }
    else if (h < .16 + dep * .2) p.glyph(pick(dep > .5 && h < .07 ? 'grass' : 'flat', hash(wx, row, 32)), x, y, c, tone(k, dep > .3 ? PAL.green : PAL.ink));
  }
  /** A wooden board on two posts: the page writes on its paper. */
  function board(p, q, ground) { for (const x of [q.x + 26, q.x + q.w - 36]) { plank(p, x, q.y + q.h - 6, x + 10, ground + 4); shadow(p, x - 6, x + 18, ground + 4, 6); } plank(p, q.x - 10, q.y - 10, q.x + q.w + 10, q.y + q.h + 10); p.block(q.x, q.y, q.w, q.h, SHEETC); for (let x = q.x; x < q.x + q.w; x += 2) if (bayer(x, 0) < .6) p.block(x, q.y, 2, 2, tone(.4)); for (const [x, y] of [[q.x + 4, q.y + 4], [q.x + q.w - 8, q.y + 4], [q.x + 4, q.y + q.h - 8], [q.x + q.w - 8, q.y + q.h - 8]]) { p.block(x, y, 4, 4, PAL.red); p.block(x, y, 2, 2, mix(PAL.paper, PAL.red, .4)); } }
  function tripBg(p) {
    dust(p, 0, 90, hz - 60, 42); disc(p, C + 6, hz - 46, 46, DARK ? PAL.cream : PAL.gold, 30); for (let x = 0; x < W; x += 2) { const y = e2(hills(x)); p.block(x, y, 2, hz - y, PAL.paper); }
    screenFill(p, 0, 0, hills, hz, tone(DARK ? .4 : .4, PAL.blue), .5, .18); screenFill(p, 0, 0, hills2, hz, tone(DARK ? .5 : .55, PAL.blue), .55, .35); land(p, 0, { cell: 4, speed: 0, pool: 'pinyin', edgePool: 'rock', tone: .18, edgeTone: .6, col: PAL.blue, fill: .16, fade: .5, seed: 31, floor: hz, ridge: hills });
    p.block(0, hz, W, H - hz, PAL.paper);
    for (let y = hz; y < H;) { const c = y < hz + 70 ? 4 : y < hz + 220 ? 6 : 8, dep = (y - hz) / (H - hz), row = y / c | 0; for (let wx = 0; wx * c < W; wx++) { const x = wx * c, d = x + c / 2 - C, hf = half(y); if (Math.abs(d) < hf) { if (hash(wx, row, 77) < .02 + dep * .02) p.glyph('・', x, y, c, tone(.3, PAL.orange)); continue; } if (Math.abs(Math.abs(d) - hf) < c) { p.glyph(pick(d < 0 ? 'rise' : 'fall', hash(wx, row, 1)), x, y, c, tone(.7), true); continue; } field(p, x, y, c, d, hf, wx, row, dep); } y += c; }
    for (let x = 0; x < W; x += 4) { p.glyph('ー', x, hz + 14, 4, tone(.55)); p.glyph('ー', x, hz + 18, 4, tone(.55)); if (x % 8 === 0) p.block(x, hz + 16, 2, 4, tone(.4)); }
    for (let i = 0; i < 18; i++) { const sd = i % 2 ? 1 : -1, x = e2(C + sd * (90 + hash(i, 1, 71) * (C - 120))), w = 10 + e2(hash(i, 3, 71) * 8), h = 8 + (i % 3) * 2, y = hz - h; p.block(x, y, w, h, tone(.65)); p.block(x + 2, y + 2, w - 4, h - 2, PAL.paper); for (let k = 0; k <= w / 2 + 2; k += 2) p.block(x - 2 + k, y - k * .6 - 1, w + 4 - 2 * k, 2, i % 4 === 0 ? tone(.6, PAL.red) : tone(.75)); p.block(x + 4, y + 4, 2, 2, DARK ? PAL.gold : tone(.5, PAL.blue)); }
    let Q = { x: C - 34, y: hz + 4, h: 6 }; for (const k of [.06, .16, .3, .5, .8]) { const y = hz + 6 + k * (H - hz - 90), P = { x: C - half(y) - (y - hz) * 1.05 - 34, y, h: 12 + (y - hz) * .46 }, s = Math.max(2, e2(P.h / 34)); const top = y - P.h; p.block(R(P.x), R(top), s, R(P.h), tone(.8)); p.block(R(P.x - P.h * .15), R(top + s + 2), R(P.h * .3) + s, s, tone(.8)); for (const f of [-.12, .12]) for (let a = 0; a <= 1; a += .008) p.block(R(Q.x + f * Q.h + (P.x + f * P.h - Q.x - f * Q.h) * a), R(Q.y - Q.h + 2 + (top + s - Q.y + Q.h) * a + Math.sin(Math.PI * a) * (2 + P.h * .08)), 1, 1, tone(.6)); Q = P; }
    board(p, T.sign, Math.min(H - 60, T.sign.y + T.sign.h + 66));
    for (const s of PLACES) { for (let k = 1; k <= 3; k++) p.glyph('｜', s.x, s.y - k * s.s, s.s, tone(.75), true); p.block(e2(s.x) - 2, e2(s.y - 4.6 * s.s), s.s + 4, s.s + 4, tone(.75)); p.block(e2(s.x), e2(s.y - 4.6 * s.s) + 2, s.s, s.s, PAL.paper); }
  }
  function tripFx(p, t, L) {
    if (DARK) { stars(p, 0, t, 20, hz - 90, 70, 9); meteor(p, t, 13, 5); } clouds(p, 0, t, 84, 8, 4); if (!DARK) birds(p, 0, t, 4, 100);
    { const k = wrap(t / 26, 1) * 1.5 - .25; for (let c = 0; c < 8; c++) { const x = R(k * (W + 200) - 200 + c * 24); if (x < -24 || x > W) continue; p.block(x, hz + 4, 22, 12, tone(.8)); p.block(x + 2, hz + 6, 18, 8, c ? PAL.paper : tone(.6, PAL.red)); for (let w = 0; w < 3; w++) p.block(x + 4 + w * 6, hz + 8, 2, 4, DARK ? PAL.gold : tone(.5, PAL.blue)); } }
    for (let j = 0; j < 14; j++) { const k = wrap(j / 14 + t * .035, 1), y = hz + k ** 1.9 * (H - hz), c = y < hz + 70 ? 4 : y < hz + 220 ? 6 : 8; p.glyph('ー', C - c / 2, y, c, tone(.45), false, Math.min(1, k * 6)); }
    for (const s of PLACES) { const on = s.i < L.met, y = e2(s.y - 4.6 * s.s) + 2, a = .5 + .5 * Math.sin(t * 1.8 + s.i); if (on) { p.block(e2(s.x), y, s.s, s.s, PAL.gold); p.block(e2(s.x) - s.s, y - s.s, s.s * 3, s.s * 3, PAL.gold, .1 + a * .14); } if (s.i === L.peek) { p.block(e2(s.x) - 6, y - 6, s.s + 12, 2, PAL.red); p.block(e2(s.x) - 6, y + s.s + 4, s.s + 12, 2, PAL.red); } }
    const f = PLACES[L.at], g = L.away ? 0 : Math.floor(t * 3) % 2; if (L.pets) { sit(p, 'mimi', 'back', C - 52, f.y - g * 2, t); sit(p, 'momo', 'back', C + 4, f.y - 2 + g * 2, t); }
    { const x = R(C + half(f.y) + 2); for (let k = 0; k < 34; k += 2) p.block(x, f.y - k, 2, 2, PAL.ink); for (let q = 0; q < 8; q++) p.block(x + 2 + q * 2, f.y - 34 + R(Math.sin(t * 3.2 + q * .7) * 1.5), 2, 10, q < 2 ? mix(PAL.red, PAL.ink, .2) : PAL.red); }
    for (let i = 0; i < (DARK ? 22 : 8); i++) { const x = wrap(hash(i, 1, 93) * W + Math.sin(t * .33 + i * 4) * 30, W), y = hz + 120 + hash(i, 2, 93) * 200 + Math.cos(t * .5 + i * 2) * 12; if (Math.abs(x - C) < half(y) + 6 || (x > T.sign.x - 20 && x < T.sign.x + T.sign.w + 20 && y < T.sign.y + T.sign.h + 20)) continue; if (DARK) p.glyph('・', x, y, 8, PAL.gold, true, .2 + .8 * Math.max(0, Math.sin(t * 1.3 + i * 2.3))); else p.glyph(Math.sin(t * 9 + i) > 0 ? 'ｖ' : 'ー', x, y, 8, i % 2 ? PAL.pink : PAL.gold, false, .9); }
    for (let i = 0; i < 44; i++) { const x = hash(i, 1, 33) * W, y = H - 90 + hash(i, 2, 33) * 84; if (Math.abs(x + 4 - C) < half(y) + 10) continue; p.glyph(pick('grass', hash(i, 3, 33)), x + Math.sin(t * 1.2 + i) * 1.5, y, 8, tone(.6, PAL.green)); }
    overcast(p, 0, t, 60, hz, 27); precip(p, 0, t, 40, H);
  }

  // ── 衣櫥 · 衣櫃 ── a wide wardrobe, doors open. What is being looked at hangs from the rail; the rest lean on the shelf.
  const ROBE = Dressing(K, plan.closet, { W, H, DARK, F, wall, wainscot, boards, shadow, line, sit, z });

  // ── 書架 ── photos on the top shelf, a year of paw books, then what has been earned.
  const Q = plan.shelf;
  function shelfBg(p) {
    wall(p); wainscot(p); boards(p, F); plank(p, Q.x0 - 10, Q.top - 8, Q.x1 + 10, Q.top + 2); plank(p, Q.x0 - 4, Q.top + 2, Q.x1 + 4, Q.top + 14); p.block(Q.x0 + 12, Q.top + 14, Q.x1 - Q.x0 - 24, F - Q.top - 14, OAK.inside);
    plank(p, Q.x0, Q.top + 14, Q.x0 + 12, F); plank(p, Q.x1 - 12, Q.top + 14, Q.x1, F); for (const y of Q.rows.slice(0, 3)) for (let yy = y; yy < y + 26; yy += 2) for (let x = Q.x0 + 12; x < Q.x1 - 12; x += 2) if (bayer(x, yy) < .65 * (1 - (yy - y) / 26)) p.block(x, yy, 2, 2, OAK.shade);
    for (const y of Q.rows.slice(1)) plank(p, Q.x0 + 12, y - 12, Q.x1 - 12, y); shadow(p, Q.x0 - 6, Q.x1 + 8, F, 12, .6); oval(p, { x: C, y: H - 50, rx: 300, ry: 38 }, (x, y, d) => p.block(x, y, 2, 2, d > .9 ? ((x - y + 8000) % 8 < 4 ? tone(.34, PAL.green) : tone(.22, PAL.green)) : d > .86 ? PAL.paper : mix(PAL.paper, PAL.green, .1)));
    // a stack of books and a yarn basket fill the ends of the lower shelf
    const y = Q.rows[2] - 12; for (let i = 0; i < 9; i++) { const h = 50 + (i * 23 % 22), x = Q.x1 - 160 + i * 15, col = [PAL.red, PAL.blue, PAL.gold, PAL.green, PAL.pink, PAL.orange][i % 6]; p.block(x, y - h, 14, h, tone(.75, col)); p.block(x + 2, y - h + 2, 10, h - 2, mix(PAL.paper, col, .42)); p.block(x + 2, y - h + 2, 2, h - 2, mix(PAL.paper, col, .2)); p.block(x + 2, y - h + 10, 10, 2, mix(PAL.paper, col, .8)); p.block(x + 2, y - 12, 10, 2, mix(PAL.paper, col, .8)); }
  }
  function shelfFx(p, t, L) { if (!L.pets) return; sit(p, 'mimi', 'sleep', Q.x0 + 150, Q.top - 8, t); z(p, Q.x0 + 194, Q.top - 30, t); sit(p, 'momo', L.away ? 'loaf' : wrap(t, 16) > 12 ? 'back' : 'sit', C - 60, H - 46, t, { face: L.happy ? 'happy' : 'up' }); for (let y = -12; y <= 12; y += 2) for (let x = -12; x <= 12; x += 2) { const d = Math.hypot(x, y); if (d <= 12) p.block(C + 14 + x, H - 54 + y, 2, 2, d > 10.5 ? tone(.8, PAL.red) : (x + y * 2 + 48) % 8 < 2 || (x * 2 - y + 48) % 12 < 2 ? mix(PAL.red, PAL.ink, .25) : x + y < -4 ? mix(PAL.paper, PAL.red, .6) : PAL.red); } shadow(p, C + 4, C + 28, H - 42, 4, .6); line(p, C - 14, H - 42, C + 6, H - 42, PAL.red); }

  // ── 小貓 · 小屋 ──
  const A = plan.cats, gnd = A.ground, hx = A.hx, eave = gnd - 190, ridge = eave - 120, roofH = (y) => 14 + (y - ridge) * 1.2, ROOF = DARK ? { lit: mix(PAL.paper, PAL.red, .46), shade: mix(PAL.paper, PAL.red, .3), line: mix(PAL.paper, PAL.red, .62) } : { lit: mix(PAL.paper, PAL.red, .5), shade: mix(PAL.paper, PAL.red, .68), line: mix(PAL.paper, PAL.ink, .75) };
  const WINS = [[hx - 106, eave + 48], [hx + 58, eave + 48]], DR = { x0: hx - 16, x1: hx + 16, y0: gnd - 76 }, lampX = C + 500 < W - 20 ? C + 494 : W - 30;
  function catsBg(p) {
    dust(p, 0, 90, gnd - 120, 43); const far = (x) => gnd - 96 - 60 * fbm(x * .006, 3), mid = (x) => gnd - 34 - 50 * fbm(x * .011, 8); screenFill(p, 0, 0, far, gnd, tone(DARK ? .35 : .36, PAL.blue), .34, .22); screenFill(p, 0, 0, mid, gnd, tone(DARK ? .45 : .5, PAL.green), .34, .5);
    for (let x = 0; x < W; x += 6) if (hash(x, 1, 88) < .22) { const y = mid(x); p.glyph(pick('leaf', hash(x, 2, 5)), x, y - 8, 8, tone(.6, PAL.green)); p.glyph('｜', x, y - 2, 6, tone(.5)); }
    p.block(0, gnd, W, H - gnd, PAL.paper); for (let x = 0; x < W; x += 2) p.block(x, gnd, 2, 2, tone(.6, PAL.green));
    for (let y = gnd + 6; y < H; y += 8) for (let x = 0; x < W; x += 8) { const h = hash(x, y, 51); if (h < .16) p.glyph(pick(h < .1 ? 'grass' : 'flat', hash(x, y, 52)), x, y, 8, tone(.35 + (y - gnd) / 300, PAL.green)); else if (h > .985) p.glyph('✿', x, y, 8, h > .993 ? PAL.gold : PAL.pink); }
    const leaf = DARK ? [mix(PAL.paper, PAL.green, .7), mix(PAL.paper, PAL.green, .45), mix(PAL.paper, PAL.green, .28)] : [mix(PAL.paper, PAL.green, .45), mix(PAL.paper, PAL.green, .7), mix(mix(PAL.paper, PAL.green, .8), PAL.ink, .35)], tx = hx - 250; plank(p, tx - 8, gnd - 130, tx + 8, gnd + 2); line(p, tx, gnd - 110, tx + 34, gnd - 146, OAK.line, 4); blob(p, tx - 34, gnd - 166, 48, 38, 1, leaf); blob(p, tx + 38, gnd - 176, 50, 40, 2, leaf); blob(p, tx, gnd - 216, 50, 40, 3, leaf); shadow(p, tx - 40, tx + 50, gnd + 2, 10, .4);
    p.block(hx + 66, ridge + 4, 30, 80, ROOF.line); for (let y = ridge + 6; y < ridge + 84; y += 8) { p.block(hx + 68, y, 26, 6, tone(DARK ? .34 : .42, PAL.red)); p.block(hx + 78 + (y % 16 ? 6 : -4), y, 2, 6, ROOF.line); } p.block(hx + 62, ridge, 38, 8, ROOF.line);
    const x0 = hx - 138, x1 = hx + 138, wl = DARK ? mix(PAL.paper, PAL.ink, .08) : mix(PAL.paper, PAL.orange, .1); p.block(x0, eave, x1 - x0, gnd - eave, ROOF.line); p.block(x0 + 2, eave, x1 - x0 - 4, gnd - eave, wl); for (let y = eave + 8; y < gnd; y += 8) { p.block(x0 + 2, y, x1 - x0 - 4, 2, tone(DARK ? .2 : .2)); for (let k = 0; k < 4; k++) p.block(e2(x0 + 6 + hash(y, k, 3) * (x1 - x0 - 14)), y - 6, 2, 6, tone(.14)); } for (let y = eave; y < eave + 16; y += 2) for (let x = x0 + 2; x < x1 - 2; x += 2) if (bayer(x, y) < .7 - (y - eave) / 22) p.block(x, y, 2, 2, tone(.5)); for (let y = eave; y < gnd; y += 2) for (let x = x1 - 26; x < x1 - 2; x += 2) if (bayer(x, y) < (x - x1 + 26) / 60) p.block(x, y, 2, 2, tone(.45));
    for (let y = ridge; y < eave; y += 2) { const h = roofH(y), r = Math.floor((y - ridge) / 10); for (let x = e2(hx - h); x < hx + h; x += 2) { const gap = (y - ridge) % 10 >= 8 || wrap(x + (r % 2) * 8, 16) < 2; p.block(x, y, 2, 2, Math.abs(x - hx) > h - 4 || gap ? ROOF.line : x < hx ? (hash(Math.floor((x + (r % 2) * 8) / 16), r, 6) < .2 ? mix(ROOF.lit, PAL.paper, .18) : ROOF.lit) : ROOF.shade); } } p.block(e2(hx - roofH(eave)), eave, e2(2 * roofH(eave)), 4, ROOF.line);
    for (let y = -18; y <= 18; y += 2) for (let x = -18; x <= 18; x += 2) { const d = Math.hypot(x, y); if (d <= 18) p.block(hx + x, ridge + 68 + y, 2, 2, d > 15 || !x || !y ? ROOF.line : PAL.gold); }
    for (const [a, b] of WINS) { p.block(a - 4, b - 4, 56, 56, ROOF.line); for (let y = 0; y < 48; y += 2) for (let x = 0; x < 48; x += 2) p.block(a + x, b + y, 2, 2, x === 22 || x === 24 || y === 22 || y === 24 ? ROOF.line : bayer(x, y) < .3 + (y - 10) / 90 ? mix(PAL.gold, PAL.orange, .25) : PAL.gold); for (let y = 0; y < 26; y += 2) { const w = e2(12 - y / 3); p.block(a, b + y, w, 2, mix(PAL.paper, PAL.pink, .6)); p.block(a + 48 - w, b + y, w, 2, mix(PAL.paper, PAL.pink, .6)); } p.block(a - 8, b + 52, 64, 6, ROOF.line); for (let k = 0; k < 7; k++) { p.glyph('ψ', a - 4 + k * 8, b + 42, 8, tone(.7, PAL.green)); if (k % 2) p.glyph('✿', a - 4 + k * 8, b + 38, 6, k % 4 === 1 ? PAL.red : PAL.pink); } }
    p.block(DR.x0 - 4, DR.y0 - 4, 40, gnd - DR.y0 + 4, ROOF.line); p.block(DR.x0, DR.y0, 32, gnd - DR.y0, PAL.gold); plank(p, DR.x0 - 2, DR.y0, DR.x0 + 12, gnd); for (let y = 0; y < 16; y += 2) { const h = 10 + y * 1.4; p.block(e2(hx - h), DR.y0 - 22 + y, e2(2 * h), 2, y > 10 ? ROOF.line : ROOF.shade); }
    for (const [a, b, rx, ry] of [[x0 - 8, gnd - 12, 26, 16], [x0 + 26, gnd - 8, 20, 11], [x1 - 26, gnd - 10, 22, 13], [x1 + 12, gnd - 8, 20, 11]]) blob(p, a, b, rx, ry, a, leaf); shadow(p, x0 - 20, x1 + 24, gnd + 2, 8, .5);
    for (const [a, b, r] of [[0, 14, 18], [-12, 34, 22], [4, 58, 27], [-14, 88, 32]]) for (let y = -r / 3; y <= r / 3; y += 2) for (let x = -r; x <= r; x += 2) { const d = Math.hypot(x / r, y / (r / 3)); if (d <= 1) p.block(e2(hx + a + x), e2(gnd + b + y), 2, 2, d > .84 ? tone(.55) : y < 0 && x < 4 ? tone(DARK ? .4 : .14) : tone(DARK ? .25 : .3)); }
    for (let x = x1 + 40; x < W; x += 22) { if (x > lampX - 14 && x < lampX + 10) continue; p.block(e2(x), gnd - 34, 10, 36, tone(.5)); p.block(e2(x) + 2, gnd - 36, 6, 38, DARK ? tone(.3) : '#FFFDF6'); } p.block(x1 + 40, gnd - 26, W, 4, tone(.5)); p.block(x1 + 40, gnd - 12, W, 4, tone(.5));
    board(p, A.sign, gnd + 10); p.block(lampX, gnd - 130, 4, 142, tone(.8)); p.block(lampX - 6, gnd + 8, 16, 6, tone(.8)); p.block(lampX - 10, gnd - 152, 24, 4, tone(.8)); p.block(lampX - 8, gnd - 148, 20, 18, tone(.8)); p.block(lampX - 4, gnd - 144, 12, 12, PAL.gold);
  }
  function catsFx(p, t, L) {
    const clear = 1 - WX.k.cloud; if (clear > .01) { disc(p, C + 330, 110, 24, DARK ? PAL.cream : PAL.red, 14); if (DARK) stars(p, 0, t, 20, gnd - 180, 60, 10); else birds(p, 0, t, 3, 120); } clouds(p, 0, t, 70, 7, 31); overcast(p, 0, t, 56, ridge - 14, 31);
    const BL = 29; for (let i = 0; i < BL; i++) { const k = i / (BL - 1), up = k < .5, q = up ? k * 2 : (k - .5) * 2, y = up ? eave - q * (eave - ridge) : ridge + q * (eave - ridge), x = e2(hx + (up ? -1 : 1) * (roofH(y) - 4)), br = .75 + .25 * Math.sin(t * 1.7 + i * .9); p.block(x, e2(y) + 6, 4, 4, PAL.gold); p.block(x - 4, e2(y) + 2, 12, 12, PAL.gold, .16 * br); p.block(x, e2(y) + 6, 2, 2, PAL.cream, br); }
    for (const [a] of [...WINS, [DR.x0 - 8]]) for (let y = gnd + 4; y < gnd + 50; y += 2) for (let x = a - 8; x < a + 56; x += 2) if (bayer(x, y) < .34 * (1 - (y - gnd) / 50)) p.block(x, y, 2, 2, mix(PAL.paper, PAL.gold, .6));
    for (let i = 0; i < 9; i++) { const k = wrap(t * .1 + i / 9, 1); p.turning('cloud', i, 2.5, t, hx + 76 + Math.sin(t * .8 + k * 6) * (4 + k * 16) + k * 20, ridge - 10 - k * 90, 8, tone(.4), false, (1 - k) * Math.min(1, k * 5)); }
    for (let y = -40; y < 40; y += 2) for (let x = -40; x < 40; x += 2) { const d = Math.hypot(x, y) / 40; if (d < 1 && d > .26 && bayer(x + 80, y + 80) < (1 - d) * (DARK ? .4 : .16)) p.block(lampX + 2 + x, gnd - 138 + y, 2, 2, PAL.gold, .7); }
    if (L.pets) { const y = gnd + 34, f = (who) => ({ face: L.pat === who ? 'love' : L.happy ? 'happy' : undefined }); sit(p, 'momo', L.away ? 'loaf' : 'sit', hx + 60, y, t, f('momo')); sit(p, 'mimi', L.away ? 'sleep' : 'sit', hx - 110, y + 8, t, { ...f('mimi'), flip: true }); if (L.pat) for (let i = 0; i < 3; i++) { const k = wrap(t * .8 + i / 3, 1), x = (L.pat === 'momo' ? hx + 74 : hx - 94) + i * 8; p.glyph('♥', x, y - 40 - k * 20, 8, PAL.red, true, 1 - k); } }
    for (let i = 0; i < (DARK ? 16 : 6); i++) { const x = wrap(hash(i, 1, 95) * W + Math.sin(t * .4 + i * 3) * 26, W), y = gnd - 30 + hash(i, 2, 95) * 120; if (x > A.sign.x - 20 && x < A.sign.x + A.sign.w + 20 && y < gnd) continue; p.glyph(DARK ? '・' : Math.sin(t * 9 + i) > 0 ? 'ｖ' : 'ー', x, y, 8, DARK || i % 2 ? PAL.gold : PAL.pink, true, DARK ? .2 + .8 * Math.max(0, Math.sin(t * 1.3 + i * 2)) : .9); }
    if (WX.k.snow > .02) { snowLine(p, hx - 170, hx + 170, eave + 2, 6); snowLine(p, 0, W, gnd + 2, 10); } precip(p, 0, t, 40, H);
  }

  // ── 設定 · 機房 ── an aisle of racks; the settings are behind the vault door at its end, two welders at its feet.
  const V = plan.set, vy = R((V.y0 + V.y1) / 2), by0 = 72, by1 = H - 92, UN = 18, wy = (x, yb) => vy + (yb - vy) * Math.abs(C - x) / (C - V.bx0), RK = DARK ? { body: tone(.16), face: tone(.24), bay: tone(.42), edge: tone(.6) } : { body: tone(.8), face: tone(.7), bay: tone(.45), edge: tone(.95) }, kind = (s, u) => { const h = hash(s, u, 17); return h < .4 ? 'disk' : h < .65 ? 'vent' : h < .85 ? 'ports' : 'blank'; };
  const rack = (x, f) => { const a = wy(x, by0), b = wy(x, by1); return a + (b - a) * (.06 + f * .9); };
  function setBg(p) {
    const { bx0, bx1 } = V; for (let y = 0; y < H; y += 2) for (let x = 0; x < W; x += 2) { const back = x >= bx0 && x < bx1; if (y < (back ? by0 : wy(x, by0)) && bayer(x, y) < .1) p.block(x, y, 2, 2, tone(.5)); if (y >= (back ? by1 : wy(x, by1)) && bayer(x, y) < .14) p.block(x, y, 2, 2, tone(.5)); }
    for (const [a, b, w] of [[8, 18, 190], [34, 42, 130], [54, 58, 96]]) { p.block(C - w - 2, a - 2, 2 * w + 4, b - a + 4, tone(.6)); p.block(C - w, a, 2 * w, b - a, DARK ? mix(PAL.paper, PAL.cream, .85) : '#FFFFFF'); }
    p.block(bx0, by0, bx1 - bx0, 2, tone(.6)); p.block(bx0, by1 - 2, bx1 - bx0, 2, tone(.6)); for (let x = bx0 + 44; x < bx1; x += 88) for (let y = by0; y < by1; y += 2) p.block(x, y, 2, 2, tone(.14));
    for (const s of [-1, 1]) { const a = s < 0 ? 0 : bx1, b = s < 0 ? bx0 : W, post = (x) => { const d = s < 0 ? x : W - x; return [0, .34, .64, .86, 1].some((f) => Math.abs(d - f * (bx0 - 2)) < 2); }; for (let x = a; x < b; x += 2) { const k = Math.abs(C - x) / (C - bx0), yb = wy(x, by0); for (const [d, col] of [[-12, RK.edge], [-4, RK.edge], [-10, tone(.7, PAL.blue)], [-8, tone(.7, PAL.gold)], [-6, tone(.7, PAL.red)]]) p.block(x, R(yb + d * k), 2, 2, col); p.block(x, e2(rack(x, 0)) - 4, 2, e2(rack(x, 1) - rack(x, 0)) + 8, post(x) ? RK.edge : RK.body); if (post(x)) continue; const n = R(Math.abs(x - (s < 0 ? 0 : W)) / 2); for (let u = 0; u < UN; u++) { const y0 = R(rack(x, u / UN)), y1 = R(rack(x, (u + 1) / UN)), kd = kind(s, u), m = (y0 + y1) / 2; p.block(x, y0, 2, 2, RK.edge); if (kd === 'disk' && n % 5 < 4) p.block(x, R(m - (y1 - y0) * .22), 2, R((y1 - y0) * .5), RK.bay); if (kd === 'vent' && n % 2) for (let y = y0 + 4; y < y1 - 2; y += 4) p.block(x, y, 2, 2, RK.face); if (kd === 'ports' && n % 4 < 2) p.block(x, R(m - 2), 2, 4, n % 4 ? RK.bay : PAL.paper); } } }
    const rows = [by1, by1 + 14, by1 + 34, by1 + 62, H]; for (const y of rows) for (let x = 0; x < W; x += 2) if (x >= bx0 && x < bx1 || y >= wy(x, by1)) p.block(x, y, 2, 2, tone(.35)); for (let xb = C - 2000; xb < C + 2000; xb += 110) for (let y = by1; y < H; y += 2) { const x = e2(C + (xb - C) * (y - vy) / (H - vy)); if (x >= bx0 && x < bx1 || y >= wy(x, by1)) p.block(x, y, 2, 2, tone(.35)); }
    for (let r = 0; r < 4; r++) for (let c = -12; c < 12; c++) if ((r + c + 30) % 3 === 0) for (let y = rows[r] + 4; y < rows[r + 1] - 2; y += 4) { const f = (y - vy) / (H - vy), a = C + c * 110 * f, b = a + 110 * f; for (let x = a + 4; x < b - 4; x += 6) if (x >= 0 && x < W && (x >= bx0 && x < bx1 || y >= wy(x, by1))) p.block(e2(x), y, 4, 2, tone(.3, PAL.blue)); }
    // instruments bolted to the back wall, one for each kind of setting; the cables between them run behind
    for (const x of [V.x0 + 60, C, V.x1 - 64]) for (let y = by0; y < V.y1 + 10; y += 2) p.block(x, y, 4, 2, y % 8 < 2 ? tone(.75) : tone(.5));
    for (const q of V.panels) { const x1 = q.x + q.w, y1 = q.y + q.h; shadow(p, q.x + 4, x1 + 4, y1, 8, .7);
      for (let y = q.y; y < y1; y += 2) for (let x = q.x; x < x1; x += 2) { const d = Math.min(x - q.x, x1 - 2 - x, y - q.y, y1 - 2 - y); if (d < 8) p.block(x, y, 2, 2, d < 2 || d === 6 ? tone(.95) : x - q.x < 4 || y - q.y < 4 ? tone(.6) : hash(x, y, 4) < .05 ? tone(.62) : tone(.8)); }
      p.block(q.x + 8, q.y + 8, q.w - 16, q.h - 16, SHEETC); p.block(q.x + 8, q.y + 8, q.w - 16, 28, DARK ? mix(PAL.paper, PAL.ink, .14) : mix(PAL.paper, PAL.ink, .08)); p.block(q.x + 8, q.y + 36, q.w - 16, 2, tone(.55));
      for (const [x, y] of [[q.x + 2, q.y + 2], [x1 - 6, q.y + 2], [q.x + 2, y1 - 6], [x1 - 6, y1 - 6]]) { p.block(x, y, 4, 4, tone(.3)); p.block(x, y, 2, 2, PAL.paper); } }
  }
  function setFx(p, t, L) {
    for (const s of [-1, 1]) for (let u = 0; u < UN; u++) for (const at of [.1, .24, .48, .56, .74, .93]) { const h = hash(s * 7 + u, at * 100, 23); if (h > .62) continue; const x = e2(s < 0 ? V.bx0 * at : W - V.bx0 * at), y = e2(rack(x, (u + .5) / UN)); if (x < 140 && y < 100) continue; const col = PAL[h < .03 ? 'red' : h < .12 ? 'orange' : h < .2 ? 'blue' : 'green'], z2 = at < .3 ? 4 : 2, a = h < .03 ? (Math.sin(t * 1.2 + h * 40) > .4 ? 1 : .2) : kind(s, u) === 'disk' ? Math.max(0, Math.sin(t * (1 + h * 4) * 4 + u) * Math.sin(t * (1 + h) + u)) : .55 + .45 * Math.sin(t * (1 + h * 3) + h * 40); p.block(x, y, z2, z2, col, .25 + .75 * a); p.block(x - z2, y - z2, z2 * 3, z2 * 3, col, .12 * a); }
    for (const s of [-1, 1]) for (let i = 0; i < 4; i++) { const k = wrap(t * .3 + i / 4 + (s > 0 ? .5 : 0), 1), x = s < 0 ? V.bx0 * k : W - V.bx0 * k, y = wy(x, by0) - 8 * Math.abs(C - x) / (C - V.bx0); p.block(e2(x), R(y), 6, 2, i % 2 ? PAL.gold : PAL.cream, Math.sin(Math.PI * k)); }
    V.panels.forEach((q, i) => { const a = i === 2 && L.busy ? (Math.sin(t * 6) > 0 ? 1 : .25) : .7 + .3 * Math.sin(t * 1.3 + i * 2); p.block(q.x + q.w - 22, q.y + 19, 6, 6, i === 2 && L.busy ? PAL.orange : PAL.green, a); });
    const y = V.y1 + 34; if (L.pets) { sit(p, 'momo', L.away ? 'loaf' : 'sit', V.x0 + 20, y, t, { visor: !L.away }); sit(p, 'mimi', L.away ? 'sleep' : 'sit', V.x1 - 66, y, t, { visor: !L.away, flip: true }); }
    if (L.pets && !L.away) for (const [tx, dir] of [[V.x0 + 4, -1], [V.x1 - 8, 1]]) { const ty = V.y1 - 8, fl = .6 + .4 * Math.sin(t * 23 + dir); p.block(tx - 4, ty - 4, 12, 12, PAL.gold, .35 * fl); p.block(tx, ty, 4, 4, PAL.cream, fl); for (let i = 0; i < 22; i++) { const life = .7 + hash(i, 1, 66) * .6, age = wrap(t + hash(i, 4, 66) * life, life), x = tx + dir * (30 + hash(i, 2, 66) * 80) * age * .7, yy = ty - (40 + hash(i, 3, 66) * 90) * age + 170 * age * age; if (yy < H - 46) p.glyph(age < .15 ? '✦' : '・', x, yy, 6, [PAL.gold, PAL.orange, PAL.red][Math.floor(hash(i, 5, 66) * 3)], age < .15, 1 - age / life); } }
  }

  const SC = [{ bg: homeBg, fx: homeFx, front: homeFront, over: homeOver }, { bg: tripBg, fx: tripFx }, ROBE, { bg: shelfBg, fx: shelfFx }, { bg: catsBg, fx: catsFx }, { bg: setBg, fx: setFx }];
  canvas.width = W * DPR; canvas.height = H * DPR; const g = canvas.getContext('2d'), pen = makePen(g), kept = [], offA = offscreen(), offB = offscreen(), pa = makePen(offA.getContext('2d')), pb = makePen(offB.getContext('2d'));
  function keep(i) { if (kept[i]) return kept[i]; const k = { bg: offscreen(), front: SC[i].front ? offscreen() : null }, p = makePen(k.bg.getContext('2d')); p.block(0, 0, W, H, PAL.paper); SC[i].bg(p); for (let y = 0; y < 86; y += 2) for (let x = 0; x < 136; x += 2) { const d = Math.hypot(Math.max(0, 22 - x, x - 92), Math.max(0, y - 74)); if (d < 4 || bayer(x, y) < 1 - (d - 4) / 18) p.block(x, y, 2, 2, PAL.paper); } if (k.front) SC[i].front(makePen(k.front.getContext('2d'))); return (kept[i] = k); }
  function paint(p, i, shift, t) { const k = keep(i), c = p.g; c.save(); c.setTransform(1, 0, 0, 1, R(shift * DPR), 0); c.drawImage(k.bg, 0, 0); SC[i].fx(p, t, o.look()); if (k.front) c.drawImage(k.front, 0, 0); SC[i].over?.(p, t, o.look()); c.restore(); }
  // Between two rooms the seam breaks into bands, as on the phone; strongest mid-way, gone at rest.
  function seam(from, k, step) {
    const band = (src, a, b, y, h, dx) => { a = Math.max(0, a); b = Math.min(W, b); if (b > a) g.drawImage(src, Math.max(0, Math.min(W - (b - a), a - dx)) * DPR, y * DPR, (b - a) * DPR, h * DPR, a * DPR, y * DPR, (b - a) * DPR, h * DPR); };
    for (let y = 0, b = 0; y < H; b++) { const h = Math.min(H - y, 4 + Math.floor(hash(step, b, 41) * 7) * 4), r = hash(step, b, 42), torn = r < .55 * k, x = Math.max(0, Math.min(W, from + (torn ? e2((hash(step, b, 43) - .5) * 180 * k) : 0))); if (x < from) band(offB, x, from, y, h, 0); band(offB, x, W, y, h, r < .3 * k ? e2((hash(step, b, 45) - .5) * 30 * k) : 0); if (torn) { p2(x - 2, y, h, PAL.red, k); p2(x, y, h, PAL.blue, k); } if (r < .12 * k) for (let j = 0; j < 8; j++) pen.glyph(pick('bit', hash(step, b * 9 + j, 46)), x + (hash(step, b * 9 + j, 47) - .5) * 240, y + (h - 8) / 2, 8, tone(.75, j % 2 ? PAL.red : PAL.blue), true, k); y += h; }
  }
  const p2 = (x, y, h, col, k) => pen.block(x, y, 2, h, col, .85 * k);
  return { plan, places: PLACES, WX, step: weatherStep, draw(lo, hi, f, t, still) { if (f < .001) { paint(pen, lo, 0, t); for (const [x, on] of [[W - 14, lo < 5], [6, lo > 0]]) if (on) for (let y = H * .34; y < H * .7; y += 24) pen.turning('kata', y + x, 2.2, t, x, y, 8, tone(.5), false, Math.max(0, Math.sin(t * .6 + y * .05)) * .5); return; } paint(pa, lo, -f * W, t); paint(pb, hi, (1 - f) * W, t); g.drawImage(offA, 0, 0); seam(R((1 - f) * W), still ? 0 : Math.sin(Math.PI * f), Math.floor(t * 20)); } };
}
