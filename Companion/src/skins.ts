// The skins. The pages are always the rooms of 字景 (store.ts `dress`); 日常玻璃 dresses the first-run guide, and its colour
// families are what the closet offers for the glass. Pages read CSS variables (the tokens) and a few classes.
//
//   tokens   --paper --paper2 --ink --mute --accent --on --pa --pb (the chosen candidate) --tint --gold --r --line --face
//   world    w-paper: 日常玻璃      w-glyph: 字景
//   material mat-glass, mat-glyph: what cards and keycaps are made of
//
// 日常玻璃 follows the six colour families of the paper tokens (assets/brand/paper/paper-tokens.json, as generated
// into Sources/PaperTokens.swift); the other values are the c-porch prototype's (design-preview/pc/c-porch).

/** The two that dress pages; a festival's skin is the candidate window's alone. */
export type PageSkin = "daily" | "glyph";
import { t } from "./i18n";

interface Tokens {
  paper: string;
  paper2: string;
  ink: string;
  mute: string;
  accent: string;
  on: string;
  pa: string;
  pb: string;
  tint: string;
  gold: string;
}

export interface Skin {
  key: PageSkin;
  no: string;
  name: [string, string];
  note: [string, string];
  world: "paper" | "glyph";
  mat: "glass" | "glyph";
  face: "round" | "pixel";
  r: number;
  line: number;
  light: Tokens;
  dark: Tokens;
}

export const SKINS: Record<PageSkin, Skin> = {
  daily: {
    key: "daily", no: "No.01", name: ["日常玻璃", "日常玻璃"], note: ["預設・六個色系", "默认・六个色系"],
    world: "paper", mat: "glass", face: "round", r: 20, line: 1,
    light: { paper: "#FAF2E6", paper2: "#EFE0CE", ink: "#3A3334", mute: "#6B5F60", accent: "#B82E1F", on: "#FFFFFF", pa: "#AB8689", pb: "#946D71", tint: "#91453D", gold: "#B82E1F" },
    dark: { paper: "#2A2326", paper2: "#201A1D", ink: "#F5EFE9", mute: "#B9AEAA", accent: "#FF917A", on: "#FFFFFF", pa: "#A88D8C", pb: "#8C716F", tint: "#E69687", gold: "#FF917A" },
  },
  glyph: {
    key: "glyph", no: "No.04", name: ["字景", "字景"], note: ["字的風景，一鍵一步", "字的风景，一键一步"],
    world: "glyph", mat: "glyph", face: "pixel", r: 0, line: 2,
    light: { paper: "#ECE8DC", paper2: "#E0DBCC", ink: "#1E1C1A", mute: "#605C54", accent: "#C4402A", on: "#FFFAF0", pa: "#C4402A", pb: "#C4402A", tint: "#C4402A", gold: "#C4402A" },
    dark: { paper: "#151413", paper2: "#2A2724", ink: "#E9E4D6", mute: "#ACA797", accent: "#E2573A", on: "#151413", pa: "#E2573A", pb: "#E2573A", tint: "#E2573A", gold: "#E2573A" },
  },
};

/** 日常玻璃's colour families: paper, paper2, ink, quieter ink, pill (the chosen candidate), stamp (the accent). */
export const PALETTES: Record<string, { name: [string, string]; light: string[]; dark: string[] }> = {
  rose: { name: ["玫瑰奶茶", "玫瑰奶茶"], light: ["#FAF2E6", "#EFE0CE", "#3A3334", "#6B5F60", "#8E6468", "#B82E1F"], dark: ["#2A2326", "#201A1D", "#F5EFE9", "#B9AEAA", "#8A6E6C", "#FF917A"] },
  ocean: { name: ["海鹽藍", "海盐蓝"], light: ["#EEF2F2", "#DCE5E8", "#22313B", "#586873", "#47688A", "#C0392B"], dark: ["#1E2830", "#161E25", "#EAF1F5", "#A9B8C2", "#587894", "#FF9A86"] },
  sage: { name: ["鼠尾草綠", "鼠尾草绿"], light: ["#F2F1E3", "#E2E3D0", "#2B382D", "#5A675B", "#4F6B57", "#B5432A"], dark: ["#222B25", "#192019", "#EEF2E8", "#AEBBAF", "#5F7A64", "#FF9F7F"] },
  lavender: { name: ["霧紫", "雾紫"], light: ["#F3EEF4", "#E4DCE8", "#2E2838", "#62586E", "#765C98", "#B5352E"], dark: ["#272230", "#1D1927", "#F1ECF6", "#B8AEC4", "#7F6C9C", "#FF917A"] },
  amber: { name: ["琥珀蜜", "琥珀蜜"], light: ["#F4E8D1", "#E7D5B5", "#3A2D1D", "#6A5A44", "#7E5F32", "#B23A22"], dark: ["#2C251C", "#211B14", "#F7EDDA", "#BDB09A", "#8C714D", "#FF9A74"] },
  graphite: { name: ["石墨", "石墨"], light: ["#EFEEEA", "#DEDDD8", "#2A2D31", "#586067", "#59636F", "#B8392B"], dark: ["#25272A", "#1B1D20", "#ECEEF0", "#AEB4BA", "#68717C", "#FF917A"] },
};
export const PALETTE_KEYS = Object.keys(PALETTES);
export const paletteName = (key: string): string => t(...(PALETTES[key]?.name ?? PALETTES.rose.name));
export const paletteSwatch = (key: string, dark: boolean): string => (PALETTES[key] ?? PALETTES.rose)[dark ? "dark" : "light"][4];
export const SHAPES: Record<string, [string, string]> = { capsule: ["膠囊", "胶囊"], wave: ["波浪", "波浪"], cloud: ["雲朵", "云朵"] };

export const isDark = (): boolean => matchMedia("(prefers-color-scheme: dark)").matches;

function mix(a: string, b: string, k: number): string {
  const p = (h: string) => [1, 3, 5].map((i) => parseInt(h.slice(i, i + 2), 16));
  const [x, y] = [p(a), p(b)];
  return "#" + x.map((v, i) => Math.round(v + (y[i] - v) * k).toString(16).padStart(2, "0")).join("");
}

export function tokensOf(key: PageSkin, palette: string | null, dark: boolean): Tokens {
  const base = SKINS[key][dark ? "dark" : "light"];
  if (key !== "daily" || !palette || palette === "rose" || !PALETTES[palette]) return base;
  const [paper, paper2, ink, mute, pill, stamp] = PALETTES[palette][dark ? "dark" : "light"];
  return { paper, paper2, ink, mute, accent: stamp, on: "#FFFFFF", pa: mix(pill, "#FFFFFF", 0.18), pb: pill, tint: pill, gold: stamp };
}

// The system's face for the script: one that lacks characters would leave a line in two weights.
const round = (): string => `ui-rounded, "SF Pro Rounded", -apple-system, BlinkMacSystemFont, ${t('"PingFang TC", "Microsoft JhengHei UI", "Microsoft JhengHei"', '"PingFang SC", "Microsoft YaHei UI", "Microsoft YaHei"')}, sans-serif`;
const PIXEL = '"Meowpuut Pixel A", ui-monospace, monospace';

/** Dresses `target` (the page, or one preview card) in a skin. */
export function applySkin(target: HTMLElement, key: PageSkin, palette: string | null = null, dark = isDark()): void {
  const s = SKINS[key];
  const tk = tokensOf(key, palette, dark);
  const st = target.style;
  for (const [name, value] of Object.entries(tk)) st.setProperty(`--${name}`, value);
  st.setProperty("--r", `${s.r}px`);
  st.setProperty("--line", `${s.line}px`);
  st.setProperty("--face", s.face === "pixel" ? PIXEL : round());
  target.classList.remove("sk-daily", "sk-glyph", "w-paper", "w-glyph", "f-pixel", "f-round", "mat-glass", "mat-glyph");
  target.classList.add(`sk-${key}`, `w-${s.world}`, `f-${s.face}`, `mat-${s.mat}`);
}

/** 字景's paper tokens from the engine (`page::Tokens::glyph`), so the page and the pictures are one paper. Outside the app
 *  the values above stand. */
export function adoptGlyphTokens(both: { paper: string; paper2: string; ink: string; mute: string; red: string }[]): void {
  (["light", "dark"] as const).forEach((mode, i) => {
    const g = both[i];
    if (!g) return;
    SKINS.glyph[mode] = { paper: g.paper, paper2: g.paper2, ink: g.ink, mute: g.mute, accent: g.red, on: g.paper, pa: g.red, pb: g.red, tint: g.red, gold: g.red };
  });
}
