// The candidate window as the rooms show it: the same sizes, order and shapes the input methods draw
// (Engine/crates/meowpuut-candidates, Sources/CandidateView.swift, Sources/GlassShapes.swift for the glass), filled with a fixed word.
// A picture to choose by; typing for real happens in the screen on 首頁, with the real input method.

import { CAT } from "../art";
import type { FestivalKey, SkinPack, TextSize } from "../api";
import { dpr, float, hasEngine, picture } from "../glyph";
import { isSimplified } from "../i18n";
import { PALETTES } from "../skins";
import { flight } from "./flight";

export type Mode = "light" | "dark";

const INK = {
  light: { paper: "#FFFCF4", ink: "#1E1C1A", mute: "#605C54", red: "#C4402A", on: "#FFFAF0", rule: "#B5AFA2" },
  dark: { paper: "#1B1917", ink: "#F0EBDD", mute: "#ACA797", red: "#E2573A", on: "#151413", rule: "#57534B" },
};
/** Font size and row height. */
const SIZES: Record<TextSize, [number, number]> = { small: [14, 34], standard: [16, 40], large: [19, 46] };
const PIXEL = "'Meowpuut Pixel A','PingFang TC','Microsoft JhengHei UI',monospace";
const UI = "-apple-system,'Segoe UI Variable Text','Segoe UI','PingFang TC','Microsoft JhengHei UI',sans-serif";
const MAX_WIDTH = 720;
/** The strip of land over the words, the rule under it included, and the steps it grows in. */
const LAND = 52;
const LAND_STEP = 40;
const OPEN_ROWS = 5;
/** Over a card's row, for the cats on its edge (Windows/UI/CandidateLayout.h `kPackMargin`). */
const OVER = 36;

/** What is typed in the previews, and what comes of it. `*` marks the Japanese word. */
const SAMPLES = {
  nihao: {
    pinyin: "nihao", zhuyin: "ㄋㄧˇㄏㄠˇ",
    hant: "你好 妳好 你號 李浩 李豪 你 倪浩 擬好 尼浩 倪昊 尼號 尼好 泥好 尼豪 膩 尼 逆 妮 泥 溺 倪 暱 匿 霓 睨 鯢",
    hans: "你好 你号 李浩 李豪 你 倪浩 拟好 尼浩 倪昊 尼号 尼好 泥好 尼豪 腻 尼 逆 妮 泥 溺 倪 昵 匿 霓 睨 鲵",
  },
  sushi: {
    pinyin: "sushi", zhuyin: "ㄙㄨˋㄕˊ",
    hant: "蘇軾 素食 舒適 蘇氏 速食 蘇 寿司* 屬實 現實 俗世 俗事 素史 宿食 素詩 蘇仕 素 速 酥 宿 塑 俗 訴 粟",
    hans: "苏轼 素食 舒适 苏氏 速食 苏 寿司* 属实 现实 俗世 俗事 素史 宿食 素诗 苏仕 素 速 酥 宿 塑 俗 诉 粟",
  },
};
export type Sample = keyof typeof SAMPLES;
export const typed = (sample: Sample, zhuyin: boolean): string => SAMPLES[sample][zhuyin ? "zhuyin" : "pinyin"];
const wordsOf = (sample: Sample): string[] => SAMPLES[sample][isSimplified() ? "hans" : "hant"].split(" ");

export interface Look {
  /** `glass` is the glass in this colour family. */
  skin: "glyph" | "glass" | FestivalKey | SkinPack;
  palette: string;
  shape: string;
  count: number;
  column: boolean;
  size: TextSize;
  pixel: boolean;
  picture: boolean;
  place: number;
}

const measurer = document.createElement("canvas").getContext("2d")!;
const widthOf = (text: string, font: string): number => {
  measurer.font = font;
  return Math.ceil(measurer.measureText(text).width);
};
const plain = (word: string): string => word.replace("*", "");
const paw = (color: string): string =>
  `<svg width="9" height="8" viewBox="0 0 9 8" shape-rendering="crispEdges" style="margin-left:4px;flex:none"><path fill="${color}" d="M2 0h2v2H2zM5 0h2v2H5zM0 2h2v2H0zM7 2h2v2H7zM3 3h3v1H3zM2 4h5v3H2z"/></svg>`;
const chevron = (color: string, up = false): string =>
  `<svg width="12" height="12" viewBox="0 0 12 12" style="display:block${up ? ";transform:rotate(180deg)" : ""}"><path d="M2 4l4 4 4-4" fill="none" stroke="${color}" stroke-width="1.7"/></svg>`;

const box = (css: string, html = ""): HTMLElement => {
  const n = document.createElement("div");
  n.style.cssText = css;
  n.innerHTML = html;
  return n;
};

const lands = new Map<string, Promise<ImageData>>();
/** The land of a place, one pixel a point. The engine draws it; without one (a browser) the paper stays plain. */
export function land(place: number, mode: Mode, w: number, h: number): HTMLCanvasElement {
  const cv = document.createElement("canvas");
  [w, h] = [Math.round(w), Math.round(h)];
  cv.width = w;
  cv.height = h;
  cv.style.cssText = `display:block;width:${w}px;height:${h}px;image-rendering:pixelated;background:${INK[mode].paper}`;
  if (!hasEngine) return cv;
  const now = new Date();
  const hour = now.getHours() + now.getMinutes() / 60;
  const key = `${place} ${mode} ${w} ${h} ${now.getHours()}`;
  let drawn = lands.get(key);
  if (!drawn) {
    drawn = picture("place_picture", { ask: { place, dark: mode === "dark", hour, w, h } }).then((p) => new ImageData(p.rgba, p.w, p.h));
    lands.set(key, drawn);
  }
  void drawn.then((data) => cv.getContext("2d")!.putImageData(data, 0, 0));
  return cv;
}

/** A candidate window, as wide as its words (at most `fit`: then it shows fewer of them). */
export function candidates(look: Look, mode: Mode, sample: Sample, o: { open?: boolean; fit?: number } = {}): HTMLElement {
  for (let count = look.count; ; count--) {
    const one = { ...look, count };
    const made = typeof look.skin === "object" ? packWindow(one, look.skin, mode, sample, !!o.open) : look.skin === "glass" ? glassWindow(one, mode, sample) : look.skin === "christmas" ? christmasWindow(one, mode, sample) : glyphWindow(one, look.skin === "home" ? "dark" : mode, sample, !!o.open);
    if (!o.fit || count <= 3 || parseFloat(made.style.width) <= o.fit) return made;
  }
}

function glyphWindow(look: Look, mode: Mode, sample: Sample, open: boolean): HTMLElement {
  const c = INK[mode];
  const [size, H] = SIZES[look.size];
  const fs = look.pixel ? (devicePixelRatio >= 1.5 ? 18 : 12) : size;
  const face = look.pixel ? PIXEL : UI;
  const of = (w: string, n: number) =>
    widthOf(plain(w), `${look.pixel ? 400 : 600} ${fs}px ${face}`) + (w.endsWith("*") ? 13 : 0) + widthOf(String(n), `12px ${PIXEL}`) + 23;
  const all = wordsOf(sample);
  // The Japanese word holds the last place of the closed row.
  const ja = all.findIndex((w) => w.endsWith("*"));
  if (ja >= 0) all.splice(look.count - 1, 0, ...all.splice(ja, 1));
  const first = all.slice(0, look.count);
  const body = box("");
  const list = box("position:absolute;inset:0");
  const put = (w: string, n: number, on: boolean, x: number, y: number, width: number, h: number) => {
    const css = `position:absolute;left:${x}px;top:${y}px;width:${width - 2}px;height:${h}px;`;
    const b = box(
      `${css}display:flex;align-items:center;padding-left:8px;white-space:nowrap;${on ? `background:${c.red};color:${c.on};clip-path:var(--step);` : ""}`,
      `<span style="font:12px ${PIXEL};-webkit-font-smoothing:none;margin-right:5px;min-width:6px;color:${on ? c.on : c.mute}">${n || ""}</span><span style="font:${on && !look.pixel ? 600 : 400} ${fs}px ${face}${look.pixel ? ";-webkit-font-smoothing:none" : ""}">${plain(w)}</span>${w.endsWith("*") ? paw(on ? c.on : c.mute) : ""}`,
    );
    list.append(b);
  };
  const row = first.reduce((sum, w, i) => sum + of(w, i + 1), 0);
  const pic = look.picture ? LAND : 0;
  let w: number;
  let h: number;
  const tall = look.column && !open;
  if (open) {
    w = Math.min(MAX_WIDTH, Math.max(row + 30, 420));
    const inner = w - 20;
    const unit = Math.max(44, ...all.slice(0, 40).filter((x) => [...plain(x)].length <= 2 && !x.endsWith("*")).map((x) => of(x, 1)));
    const cols = Math.min(9, Math.max(4, Math.floor(inner / unit)));
    const u = Math.floor(inner / cols);
    const rh = H - 6;
    let at = 0;
    let y = 0;
    for (const [i, word] of all.entries()) {
      const span = Math.min(cols, Math.ceil((of(word, 1) - 14) / u));
      if (at + span > cols) [at, y] = [0, y + 1];
      if (y >= OPEN_ROWS) break;
      put(word, y === 0 ? at + 1 : 0, i === 0, 4 + at * u, 31 + y * rh, span * u, rh - 3);
      at += span;
    }
    h = 30 + Math.min(OPEN_ROWS, y + 1) * rh + 6;
    const bar = box(`position:absolute;left:4px;top:0;width:${w - 8}px;height:28px;display:flex;align-items:center;font:12px ${PIXEL};-webkit-font-smoothing:none;color:${c.mute}`);
    const tabs = isSimplified() ? ["全部", "单字", "词组"] : ["全部", "單字", "詞組"];
    bar.innerHTML = tabs.map((name, i) => `<span style="height:28px;line-height:18px;padding:5px 8px${i ? "" : `;color:${c.ink};box-shadow:inset 0 -2px ${c.red}`}">${name}</span>`).join("") + `<span style="margin-left:auto;margin-right:26px">${all.length}</span>`;
    body.append(bar, box(`position:absolute;left:${w - 24}px;top:8px`, chevron(c.mute, true)));
  } else if (tall) {
    const rh = H - 6;
    w = Math.max(96, ...first.map((x, i) => of(x, i + 1) + 10));
    h = first.length * rh + 24;
    first.forEach((x, i) => put(x, i + 1, i === 0, 3, 3 + i * rh, w - 6, rh - 2));
    body.append(box(`position:absolute;left:${(w - 14) / 2}px;top:${first.length * rh + 6}px`, chevron(c.mute)));
  } else {
    h = H;
    w = row + 30;
    let x = 4;
    first.forEach((word, i) => {
      const q = of(word, i + 1);
      put(word, i + 1, i === 0, x, 3, q, H - 8);
      x += q;
    });
    body.append(box(`position:absolute;left:${w - 20}px;top:${(H - 14) / 2}px`, chevron(c.mute)));
  }
  const root = box(`position:relative;width:${w}px;height:${h + pic}px;filter:drop-shadow(0 1px 1px rgba(0,0,0,.18)) drop-shadow(0 5px 12px rgba(0,0,0,${mode === "dark" ? 0.5 : 0.16}));color:${c.ink}`);
  body.style.cssText = `position:absolute;left:0;right:0;top:${pic}px;bottom:0`;
  body.prepend(list);
  const sheet = box(`position:absolute;inset:1px;background:${c.paper};clip-path:var(--step);overflow:hidden`);
  if (pic) {
    // Its middle stays in the middle of the window: both ends are behind the frame.
    const pw = Math.ceil(w / LAND_STEP) * LAND_STEP;
    const v = box(`position:absolute;left:${Math.round((w - pw) / 2) - 1}px;top:0;border-bottom:1px solid ${c.rule}`);
    v.append(look.skin === "home" ? flight(pw, pic - 2, { cats: true }) : land(look.place, mode, pw, pic - 2));
    sheet.append(v);
  }
  sheet.append(body);
  root.append(box(`position:absolute;inset:0;background:${c.ink};clip-path:var(--step)`), sheet);
  return root;
}

const WINTER = {
  light: { paper: "#F8FAFC", edge: "#D3DCE5", ink: "#22324A", mute: "#5A6B80", pill: "#3E5872", on: "#FFFFFF" },
  dark: { paper: "#1D2836", edge: "#3A4656", ink: "#E7EDF4", mute: "#93A3B8", pill: "#C08A4A", on: "#1B1209" },
};
/** Width the two cats take, and how far their end is from the card's. */
const SEATS = 65;
const SEATS_IN = 40;

/** 聖誕: a plain card with snow on its edge, and the cats in their winter things on it. */
function christmasWindow(look: Look, mode: Mode, sample: Sample): HTMLElement {
  const c = WINTER[mode];
  const [size, H] = SIZES[look.size];
  const words = wordsOf(sample);
  const ja = words.findIndex((w) => w.endsWith("*"));
  if (ja >= 0) words.splice(look.count - 1, 0, ...words.splice(ja, 1));
  const shown = words.slice(0, look.count);
  const of = (w: string, n: number) => widthOf(plain(w), `600 ${size}px ${UI}`) + (w.endsWith("*") ? 13 : 0) + widthOf(String(n), `11px ${UI}`) + 23;
  const rh = H - 6;
  const w = look.column ? Math.max(96, ...shown.map((x, i) => of(x, i + 1) + 10)) : shown.reduce((sum, x, i) => sum + of(x, i + 1), 0) + 30;
  const h = look.column ? shown.length * rh + 24 : H;
  let x = 5;
  const cells = shown.map((word, i) => {
    const on = i === 0;
    const q = look.column ? w - 6 : of(word, i + 1);
    const cell = `<div style="position:absolute;left:${look.column ? 3 : x}px;top:${look.column ? 3 + i * rh : 4}px;width:${q - 2}px;height:${look.column ? rh - 2 : H - 8}px;border-radius:8px;display:flex;align-items:center;padding-left:8px;white-space:nowrap;font:${on ? 600 : 400} ${size}px ${UI};${on ? `background:${c.pill};color:${c.on}` : ""}"><span style="font:11px ${UI};margin-right:5px;color:${on ? c.on : c.mute}">${i + 1}</span>${plain(word)}${word.endsWith("*") ? paw(on ? c.on : c.mute) : ""}</div>`;
    x += q;
    return cell;
  });
  const glow = mode === "dark" ? "filter:drop-shadow(0 0 1.6px rgba(255,237,214,.42));" : "";
  // On the edge, their feet in the snow; on a narrow card in the middle.
  const left = Math.max((w - SEATS) / 2, w - SEATS_IN - SEATS);
  const cat = (src: string, at: number, more = "") => `<img src="${src}" alt="" style="position:absolute;left:${left + at}px;top:${OVER - 36}px;width:39px;height:39px;${more}">`;
  const root = box(`position:relative;width:${w}px;height:${h + OVER}px;color:${c.ink}`);
  root.innerHTML = `
    <div style="position:absolute;inset:${OVER}px 0 0;border-radius:13px;overflow:hidden;background:${c.paper};box-shadow:inset 0 0 0 .5px ${c.edge}">
      ${cells.join("")}
      <span style="position:absolute;${look.column ? `left:${(w - 12) / 2}px;bottom:3px` : `right:8px;top:${(h - 12) / 2}px`}">${chevron(c.mute)}</span>
    </div>
    ${look.picture ? cat(CAT.christmasMimimo, -5, glow) + cat(CAT.christmasMomo, 23) : ""}
    <div style="position:absolute;left:-1px;right:-1px;top:${OVER - 8}px;height:17px;border-style:solid;border-width:0 38px;border-image:url('${CAT.christmasSnow}') 0 76 fill stretch;pointer-events:none"></div>`;
  root.style.filter = `drop-shadow(0 1px 1px rgba(0,0,0,.14)) drop-shadow(0 5px 12px rgba(0,0,0,${mode === "dark" ? 0.5 : 0.16}))`;
  return root;
}

/** How far a package's picture goes past its box (`MP_CAND_SKIN_BLEED`). */
const BLEED = 12;

const drawn = new Map<string, ReturnType<typeof picture>>();
/** One of a package's pictures, laid over the box at x, y. Until it is there (and in a browser) `plain` shows. */
function packPicture(id: string, part: "row" | "mark" | "panel" | "cats", mode: Mode, [x, y, w, h]: [number, number, number, number], plain: string): HTMLElement {
  const n = box(`position:absolute;left:${x}px;top:${y}px;width:${w}px;height:${h}px;${plain}`);
  if (!hasEngine) return n;
  const scale = dpr();
  const key = [id, part, mode, w, h, scale, new Date().getHours()].join(" ");
  let got = drawn.get(key);
  if (!got) drawn.set(key, (got = picture("pack_picture", { ask: { id, part, w, h, dark: mode === "dark", scale } })));
  got.then(
    (p) => {
      const cv = document.createElement("canvas");
      [cv.width, cv.height] = [p.w, p.h];
      cv.getContext("2d")!.putImageData(new ImageData(p.rgba, p.w, p.h), 0, 0);
      const [pw, ph] = [p.w / scale, p.h / scale];
      const [left, top] = part === "cats" ? [w - float(p, 0) - pw, float(p, 1)] : [-BLEED, -BLEED];
      cv.style.cssText = `position:absolute;left:${left}px;top:${top}px;width:${pw}px;height:${ph}px`;
      n.style.background = "none";
      n.append(cv);
    },
    // The package has no picture of its own for this: the plain one stays.
    () => {},
  );
  return n;
}

/** A skin package: a card in its colours, with its own ground, its own chosen word and its cats on the card's edge. */
function packWindow(look: Look, skin: SkinPack, mode: Mode, sample: Sample, open: boolean): HTMLElement {
  const c = skin.colors[mode === "dark" ? 1 : 0];
  const [size, base] = SIZES[look.size];
  const H = base + 4;
  const all = wordsOf(sample);
  const ja = all.findIndex((w) => w.endsWith("*"));
  if (ja >= 0) all.splice(look.count - 1, 0, ...all.splice(ja, 1));
  const first = all.slice(0, look.count);
  const of = (w: string, n: number) => widthOf(plain(w), `600 ${size}px ${UI}`) + (w.endsWith("*") ? 13 : 0) + (n ? widthOf(String(n), `11px ${UI}`) + 5 : 0) + 18;
  const cells: [string, number, number, number, number, number][] = [];
  const row = first.reduce((sum, w, i) => sum + of(w, i + 1), 0) + 40;
  let [w, h] = [row, H];
  if (open) {
    w = Math.min(MAX_WIDTH, Math.max(row, 420));
    const cols = Math.min(9, Math.max(4, Math.floor((w - 24) / Math.max(44, ...all.filter((x) => [...plain(x)].length <= 2).map((x) => of(x, 1))))));
    const u = (w - 24) / cols;
    all.slice(0, cols * OPEN_ROWS).forEach((word, i) => cells.push([word, i < cols ? i + 1 : 0, 9 + (i % cols) * u, 32 + Math.floor(i / cols) * base, u, H - 8]));
    h = 32 + Math.ceil(Math.min(all.length, cols * OPEN_ROWS) / cols) * base + 6;
  } else if (look.column) {
    w = Math.max(96, ...first.map((x, i) => of(x, i + 1) + 18));
    first.forEach((word, i) => cells.push([word, i + 1, 9, 4 + i * (H - 6), w - 18, H - 8]));
    h = first.length * (H - 6) + 26;
  } else {
    let x = 9;
    first.forEach((word, i) => {
      cells.push([word, i + 1, x, 4, of(word, i + 1), H - 8]);
      x += of(word, i + 1);
    });
  }
  const root = box(`position:relative;width:${w}px;height:${h + OVER}px;color:${c.ink}`);
  const card = box(`position:absolute;left:0;top:${OVER}px;width:${w}px;height:${h}px;border-radius:12px;background:${c.paper};box-shadow:inset 0 0 0 .5px ${c.edge},0 1px 2px rgba(0,0,0,.14),0 5px 12px rgba(0,0,0,${mode === "dark" ? 0.5 : 0.16})`);
  const [, , mx, my, mw, mh] = cells[0];
  const top = open ? 30 : 0;
  card.append(
    open || look.column ? packPicture(skin.id, "panel", mode, [4, top + 4, w - 8, h - top - 8], "") : packPicture(skin.id, "row", mode, [0, 0, w, h], ""),
    packPicture(skin.id, "mark", mode, [mx, my, mw, mh], `border-radius:99px;background:linear-gradient(${c.pill.join()})`),
    ...cells.map(([word, n, x, y, q, qh], i) =>
      box(
        `position:absolute;left:${x}px;top:${y}px;width:${q}px;height:${qh}px;display:flex;align-items:center;padding-left:9px;white-space:nowrap;font:${i ? 400 : 600} ${size}px ${UI};${i ? "" : `color:${c.on}`}`,
        `${n ? `<span style="font:11px ${UI};margin-right:5px;color:${i ? c.mute : c.on}">${n}</span>` : ""}${plain(word)}${word.endsWith("*") ? paw(i ? c.mute : c.on) : ""}`,
      ),
    ),
    box(`position:absolute;${look.column && !open ? `left:${(w - 12) / 2}px;bottom:8px` : `right:14px;top:${open ? 9 : (H - 12) / 2}px`}`, chevron(c.mute, open)),
  );
  if (open) {
    const tabs = isSimplified() ? ["全部", "单字", "词组"] : ["全部", "單字", "詞組"];
    card.append(box(`position:absolute;left:9px;top:0;height:30px;display:flex;font:12px/30px ${UI};color:${c.mute}`, tabs.map((name, i) => `<span style="padding:0 9px${i ? "" : `;color:${c.ink};box-shadow:inset 0 -2px ${c.accent}`}">${name}</span>`).join("")));
  }
  if (look.picture) card.append(packPicture(skin.id, "cats", mode, [0, 0, w, H], ""));
  root.append(card);
  return root;
}

const smoothstep = (a: number, b: number, x: number): number => {
  const t = Math.min(1, Math.max(0, (x - a) / (b - a)));
  return t * t * (3 - 2 * t);
};
const smoothMin = (a: number, b: number, k: number): number => {
  const h = Math.max(k - Math.abs(a - b), 0) / k;
  return Math.min(a, b) - (h * h * k) / 4;
};

/** The glass bar's outline, `w` by `h`: the same curves as Sources/GlassShapes.swift. */
function outline(shape: string, w: number, h: number): string {
  if (shape !== "wave" && shape !== "cloud") return `M${h / 2} 0H${w - h / 2}A${h / 2} ${h / 2} 0 0 1 ${w - h / 2} ${h}H${h / 2}A${h / 2} ${h / 2} 0 0 1 ${h / 2} 0Z`;
  const lift = (shape === "wave" ? 0.065 : 0.16) * h;
  const r = shape === "wave" ? h / 2 - lift : (h - lift) / 2;
  const straight = Math.max(1, w - 2 * r);
  let top: (x: number) => number;
  let bottom: (x: number) => number;
  if (shape === "wave") {
    const waves = Math.max(2, Math.round(w / 170));
    const sway = (x: number) => {
      const u = (x - r) / straight;
      return -lift * Math.sin(2 * Math.PI * waves * u) * smoothstep(0, 0.12, u) * smoothstep(0, 0.12, 1 - u);
    };
    top = (x) => lift + sway(x);
    bottom = (x) => h - lift + sway(x);
  } else {
    const k = 0.1 * h;
    const circles = [[0.15, 0.58, 0], [0.47, 0.75, 0.05], [0.77, 0.56, 0.07]].map(([at, radius, peak]) => {
      const cr = radius * h;
      const cy = peak * h + cr;
      const reach = Math.sqrt(Math.max(0, cr * cr - (cy - lift) ** 2)) + k + 2;
      const [low, high] = [r + reach, w - r - reach];
      return { cx: high > low ? Math.min(Math.max(at * w, low), high) : w / 2, cr, cy };
    });
    top = (x) => circles.reduce((y, c) => (Math.abs(x - c.cx) < c.cr ? smoothMin(y, c.cy - Math.sqrt(c.cr * c.cr - (x - c.cx) ** 2), k) : y), lift);
    bottom = () => h;
  }
  const steps = 96;
  const along = (edge: (x: number) => number) => Array.from({ length: steps + 1 }, (_, i) => r + (straight * i) / steps).map((x) => `${x.toFixed(2)} ${edge(x).toFixed(2)}`);
  return `M${along(top).join("L")}A${r} ${r} 0 0 1 ${along(bottom).reverse().join("L")}A${r} ${r} 0 0 1 ${r} ${top(r).toFixed(2)}Z`;
}

const PEEK = 30;

/** The glass itself has no colour (Sources/CatGlass.swift): the family shows on the chosen word and, in the dark, the rim. */
function glassWindow(look: Look, mode: Mode, sample: Sample): HTMLElement {
  const dark = mode === "dark";
  const [, , ink, mute, pill] = (PALETTES[look.palette] ?? PALETTES.rose)[mode];
  const [size, H] = SIZES[look.size];
  const words = wordsOf(sample);
  const ja = words.findIndex((w) => w.endsWith("*"));
  if (ja >= 0) words.splice(look.count - 1, 0, ...words.splice(ja, 1));
  const of = (w: string, n: number) => widthOf(plain(w), `500 ${size}px ${UI}`) + (w.endsWith("*") ? 13 : 0) + widthOf(String(n), `11px ${UI}`) + 24;
  const shown = words.slice(0, look.count);
  const rh = H - 8;
  const w = look.column ? Math.max(120, ...shown.map((x, i) => of(x, i + 1) + 20)) : shown.reduce((sum, x, i) => sum + of(x, i + 1), 0) + 44;
  const h = look.column ? shown.length * rh + 12 : H;
  const path = look.column ? `M18 0H${w - 18}A18 18 0 0 1 ${w} 18V${h - 18}A18 18 0 0 1 ${w - 18} ${h}H18A18 18 0 0 1 0 ${h - 18}V18A18 18 0 0 1 18 0Z` : outline(look.shape, w, h);
  let x = 10;
  const cells = shown.map((word, i) => {
    const q = look.column ? w - 20 : of(word, i + 1);
    const on = i === 0;
    const cell = `<div style="position:absolute;left:${look.column ? 10 : x}px;top:${look.column ? 6 + i * rh + 1 : 5}px;width:${q}px;height:${look.column ? rh - 2 : H - 10}px;border-radius:99px;display:flex;align-items:center;padding-left:10px;white-space:nowrap;font:${on ? 600 : 400} ${size}px ${UI};${on ? `background:${pill};color:#FFFFFF` : ""}"><span style="font:11px ${UI};margin-right:5px;color:${on ? "#FFFFFF" : mute}">${i + 1}</span>${plain(word)}${word.endsWith("*") ? paw(on ? "#FFFFFF" : mute) : ""}</div>`;
    x += q;
    return cell;
  });
  const id = `g${Math.random().toString(36).slice(2)}`;
  const root = box(`position:relative;width:${w}px;height:${h + PEEK}px;color:${ink}`);
  root.innerHTML = `
    <img src="${CAT.mimimoPeek}" alt="" style="position:absolute;left:22px;top:0;height:${PEEK + 8}px">
    <img src="${CAT.momoPeek}" alt="" style="position:absolute;right:34px;top:0;height:${PEEK + 8}px">
    <div style="position:absolute;left:0;top:${PEEK}px;width:${w}px;height:${h}px;filter:drop-shadow(0 4px 9px rgba(40,24,20,${dark ? 0.5 : 0.2}))">
      <svg width="${w}" height="${h}" style="position:absolute;inset:0;overflow:visible"><defs><linearGradient id="${id}" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#FFFFFF" stop-opacity="${dark ? 0.1 : 0.9}"/><stop offset="1" stop-color="#FFFFFF" stop-opacity="${dark ? 0 : 0.1}"/></linearGradient></defs>
        <path d="${path}" fill="${dark ? "#3A302C" : "#F1EFF3"}"/><path d="${path}" fill="url(#${id})"/><path d="${path}" fill="none" stroke="${dark ? `color-mix(in srgb, ${pill} 75%, #FFFFFF)` : "rgba(70,56,90,.2)"}"/></svg>
      ${cells.join("")}
      <span style="position:absolute;${look.column ? "display:none" : `right:14px;top:${(h - 12) / 2}px`}">${chevron(mute)}</span>
    </div>`;
  return root;
}

/** Shown at the caret when Chinese and English change over. */
export function modeHint(mode: Mode, small: string): HTMLElement {
  const c = INK[mode];
  const n = box(`display:inline-block;background:${c.ink};padding:1px;clip-path:var(--step)`);
  n.append(box(`display:flex;align-items:center;gap:7px;height:30px;padding:0 10px;background:${c.paper};color:${c.ink};clip-path:var(--step);font:600 16px ${UI}`, `中<span style="font-size:13px;font-weight:400;color:${c.mute}">${small}</span>`));
  return n;
}
