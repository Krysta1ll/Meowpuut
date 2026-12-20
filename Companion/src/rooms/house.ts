// The app's six rooms in a row: 首頁 行旅 衣櫥 書架 小貓 設定. One picture of each room is drawn by rooms.js; this file
// lays the page's controls over it, slides between the rooms, and answers the keys. No side menu: the rooms are next to
// each other, ⌘1–6 goes to one, ⌘K finds anything. Long pages (the book, the scroll, the photos, …) are main.ts's.

import "./app.css";
import { api, type AchievementCatalogItem, type Change, type CompanionPatch, type FestivalKey, type PhotosView, type Settings, type SkinKey } from "../api";
import { dayOf, daysInMonth, ymd } from "../dates";
import { esc, fmt, monthName, t, tt } from "../i18n";
import type { LoungeView } from "../lounge_types";
import { nav } from "../nav";
import { BANDS, PARTS } from "../pages/journey";
import { resolveIcon } from "../pages/trophies";
import { figure, fill, lightbox, onPhotosUpdated, todaysPhotos, waiting } from "../photos";
import { PALETTES, PALETTE_KEYS, SHAPES, isDark, paletteName } from "../skins";
import { reloadLedger, store, today } from "../store";
import { candidates, land, modeHint, typed, type Look, type Mode, type Sample } from "./cand";
import { garment } from "./dressing.js";
import { flight } from "./flight";
import { ROOMS as DRAWN, Rooms } from "./rooms.js";

interface Box {
  x: number;
  y: number;
  w: number;
  h: number;
}

/** The rooms in order; the same order rooms.js draws them in. */
const ROOMS: { id: string; name: [string, string] }[] = [
  { id: "home", name: ["首頁", "首页"] },
  { id: "road", name: ["行旅", "行旅"] },
  { id: "closet", name: ["衣櫥", "衣橱"] },
  { id: "shelf", name: ["書架", "书架"] },
  { id: "cats", name: ["小貓", "小猫"] },
  { id: "settings", name: ["設定", "设置"] },
];
export const ROOM_IDS = ROOMS.map((r) => r.id);
const [HOME, ROAD, CLOSET, SHELF, , SETTINGS] = [0, 1, 2, 3, 4, 5];
const LAST = ROOMS.length - 1;

const FRAME_MS = 31;
/** The cats fall asleep, then nothing is drawn until someone is here again. */
const ASLEEP_S = 14;
const STILL_MS = 20_000;
const SAY_MS = 6000;

const reduce = (): boolean => matchMedia("(prefers-reduced-motion: reduce)").matches;
const px = (text: string | number, size: 12 | 24 = 12): string => `<span class="px p${size}">${text}</span>`;
const more = '<span class="mo">›</span>';
const knob = (on: boolean): string => `<span class="swi${on ? " on" : ""}"></span>`;
const rw = (name: string, value: string, data = ""): string =>
  data ? `<button class="rw" ${data}><span>${name}</span><span class="val">${value}</span></button>` : `<div class="rw"><span>${name}</span><span class="val">${value}</span></div>`;
const pr = (name: string, value: string): string => `<div class="pr"><span>${name}</span><span class="val">${value}</span></div>`;
const buildName = (build: number): string => `26A${String(build).padStart(3, "0")}`;
const DOWNLOAD = (): string => `<button class="bt main" data-download>${t("打開下載頁", "打开下载页")}</button>`;
const PAW = (color: string): string =>
  `<svg width="24" height="24" viewBox="0 0 12 12" shape-rendering="crispEdges"><path fill="${color}" d="M2 1h2v2H2zM8 1h2v2H8zM0 4h2v2H0zM10 4h2v2h-2zM4 4h4v1H4zM3 5h6v1H3zM2 6h8v3H2zM3 9h2v1H3zM7 9h2v1H7z"/></svg>`;

// ---- the settings the rooms turn ---------------------------------------------------------------------------------------

interface Setting {
  name: [string, string];
  options?: [string, [string, string]][];
  /** null: this platform does not have it. */
  get: (s: Settings) => string | boolean | null;
  change?: (v: never) => Change;
}

const SETTINGS_OF = {
  way: { name: ["輸入方式", "输入方式"], options: [["pinyin", ["拼音", "拼音"]], ["zhuyin", ["注音", "注音"]]], get: (s) => s.inputMode, change: (value: string) => ({ key: "inputMode", value }) },
  script: { name: ["文字", "文字"], options: [["hant", ["繁體", "繁体"]], ["hans", ["簡體", "简体"]]], get: (s) => (s.simplified ? "hans" : "hant"), change: (v: string) => ({ key: "simplified", value: v === "hans" }) },
  mix: { name: ["中日混打", "中日混打"], get: (s) => s.mixJapanese, change: (value: boolean) => ({ key: "mixJapanese", value }) },
  count: { name: ["數量", "数量"], options: [["5", ["5", "5"]], ["7", ["7", "7"]], ["9", ["9", "9"]]], get: (s) => String(s.candidateCount), change: (v: string) => ({ key: "candidateCount", value: Number(v) as 5 | 7 | 9 }) },
  way2: { name: ["方向", "方向"], options: [["row", ["橫式", "横式"]], ["column", ["直式", "竖式"]]], get: (s) => s.candidateDirection, change: (value: "row" | "column") => ({ key: "candidateDirection", value }) },
  size: { name: ["大小", "大小"], options: [["small", ["小", "小"]], ["standard", ["標準", "标准"]], ["large", ["大", "大"]]], get: (s) => s.candidateTextSize, change: (value: Settings["candidateTextSize"]) => ({ key: "candidateTextSize", value }) },
  face: { name: ["字體", "字体"], options: [["clear", ["清楚", "清楚"]], ["pixel", ["像素", "像素"]]], get: (s) => s.candidateFace, change: (value: "clear" | "pixel") => ({ key: "candidateFace", value }) },
  tone: { name: ["明暗", "明暗"], options: [["system", ["跟系統", "跟系统"]], ["light", ["淺", "浅"]], ["dark", ["深", "深"]]], get: (s) => s.tone, change: (value: "system" | "light" | "dark") => ({ key: "tone", value }) },
  shape: { name: ["外形", "外形"], options: Object.entries(SHAPES), get: (s) => s.glassShape, change: (value: string) => ({ key: "glassShape", value }) },
  picture: { name: ["風景和小貓", "风景和小猫"], get: (s) => s.candidatePicture, change: (value: boolean) => ({ key: "candidatePicture", value }) },
  hint: { name: ["換中英時提示", "切换中英时提示"], get: (s) => s.modeHint, change: (value: boolean) => ({ key: "modeHint", value }) },
  festival: { name: ["節日自動換裝", "节日自动换装"], get: (s) => s.festivalOutfits, change: (value: boolean) => ({ key: "festivalOutfits", value }) },
  walk: { name: ["打字時", "打字时"], options: [["split", ["陪走", "陪走"]], ["glass", ["坐著", "坐着"]]], get: (s) => s.typingSeat, change: (value: Settings["typingSeat"]) => ({ key: "typingSeat", value }) },
  // Written by the desk's own command (`turn`).
  pets: { name: ["在桌面上", "在桌面上"], get: (s) => s.deskPets },
} satisfies Record<string, Setting>;
type Key = keyof typeof SETTINGS_OF;
const settingOf = (k: Key): Setting => SETTINGS_OF[k] as Setting;
const now = (): Settings => store.settings.settings;
const valueOf = (k: Key): string | boolean | null => settingOf(k).get(now());
const has = (k: Key): boolean => valueOf(k) !== null;

const seg = (k: Key): string =>
  `<span class="sg">${settingOf(k).options!.map(([v, name]) => `<span data-opt="${v}" class="${valueOf(k) === v ? "on" : ""}">${tt(name)}</span>`).join("")}</span>`;
/** A setting as one line: a switch, or its choices side by side. Nothing where the platform does not have it. */
function control(k: Key, name = tt(settingOf(k).name)): string {
  if (!has(k)) return "";
  if (!settingOf(k).options) return `<button class="rw" data-set="${k}" role="switch" aria-checked="${valueOf(k)}"><span>${name}</span><span class="val">${knob(!!valueOf(k))}</span></button>`;
  return `<div class="pr" data-set="${k}" tabindex="0" role="group" aria-label="${name}"><span>${name}</span>${seg(k)}</div>`;
}

// ---- the skins in the closet -------------------------------------------------------------------------------------------

/** A package's id; `zi` is 字景; `glass:<palette>` the glass in one colour family (Windows draws it in one only); else a festival's. */
type SkinId = string;
const GLASS = "glass:";
/** The cut of the garment a package hangs in the wardrobe as (dressing.js); the plain one when it has none of its own. */
const CUTS: Record<string, string> = { soft_gel: "soft" };
const packOf = (id: SkinId) => store.packs.find((p) => p.id === id);
const glassIds = (): SkinId[] => (now().palette === null ? [`${GLASS}rose`] : PALETTE_KEYS.map((k) => GLASS + k));
const skinIds = (): SkinId[] => [...store.packs.map((p) => p.id), ...glassIds(), "zi"];
/** What the person chose; a festival's skin goes over it for its days. */
const ownId = (): SkinId => {
  const skin = now().candidateSkin;
  if (skin === "glass") return GLASS + (now().palette ?? "rose");
  // A package that is gone: the candidate window is 字景 too.
  return feastOf(skin) || packOf(skin) ? skin : "zi";
};
const skipped = (): boolean => now().festivalsSkipped.includes(store.festival?.id ?? "");
const wornId = (): SkinId => (store.festival && now().festivalOutfits && !skipped() ? store.festival.skin : ownId());
const paletteOf = (id: SkinId): string => id.slice(GLASS.length);

/** The skins made for a festival: the first year of each, the day it was first put on, and its first and last day each year. */
interface Feast {
  name: [string, string];
  mark: [string, string];
  year: number;
  since: number;
  from: [number, number];
  until: [number, number];
}
const FEASTS: Record<FestivalKey, Feast> = {
  christmas: { name: ["聖誕", "圣诞"], mark: ["聖誕", "圣诞"], year: 2026, since: dayOf(2026, 12, 10), from: [12, 10], until: [12, 27] },
  home: { name: ["回家", "回家"], mark: ["跨年", "跨年"], year: 2027, since: dayOf(2026, 12, 28), from: [12, 28], until: [1, 1] },
};
const feastOf = (id: SkinId): Feast | undefined => (FEASTS as Record<string, Feast | undefined>)[id];
/** The ones that have had their first day, the newest first. */
const feastIds = (): FestivalKey[] => (Object.keys(FEASTS) as FestivalKey[]).filter((k) => today() >= FEASTS[k].since || k === store.festival?.skin).reverse();
/** The mark of a festival's skin: a small red pennant with the festival's name, on every picture of it and beside its name. */
const flag = (id: SkinId): string => (feastOf(id) ? `<b class="flag">${tt(feastOf(id)!.mark)}</b>` : "");
const onDay = ([m, d]: [number, number]): string => t(`${m} 月 ${d} 日`, `${m} 月 ${d} 日`);

const nameOf = (id: SkinId): string => (feastOf(id) ? tt(feastOf(id)!.name) : packOf(id) ? tt(packOf(id)!.name) : id === "zi" ? t("字景", "字景") : now().palette === null ? t("日常玻璃", "日常玻璃") : paletteName(paletteOf(id)));
/** 「回家」's flight, unless it is turned off from afar. */
const flies = () => !store.updates.off.includes("home-scene");
const lookOf = (id: SkinId): Look => {
  const s = now();
  return {
    skin: packOf(id) ?? (id === "zi" ? "glyph" : feastOf(id) ? (id as FestivalKey) : "glass"), palette: id.startsWith(GLASS) ? paletteOf(id) : "rose", shape: s.glassShape ?? "capsule", count: s.candidateCount, column: s.candidateDirection === "column",
    size: s.candidateTextSize, pixel: s.candidateFace === "pixel", picture: s.candidatePicture && (id !== "home" || flies()), place: store.road?.here ?? 0,
  };
};
const PAGE = { light: ["#FFFEFA", "#1E1C1A"], dark: ["#1D1B19", "#E9E4D6"] };

// ---- what can be found with ⌘K -----------------------------------------------------------------------------------------

interface Find {
  name: string;
  at: string;
  run: () => void;
}

export class House {
  private readonly root = document.createElement("section");
  private readonly mac = store.info.platform === "mac";
  private art!: ReturnType<typeof Rooms>;
  private canvas!: HTMLCanvasElement;
  private W = 0;
  private H = 0;
  private pos = 0;
  /** Two rooms that are not neighbours, joined directly while going from one to the other. */
  private jump: [number, number, number] | null = null;
  private slide = 0;
  private hand = false;
  private dragged = false;
  private shown = false;
  private beating = false;
  private last = performance.now();
  private T = 3;
  private text = "";
  private day = today();
  private look: SkinId = wornId();
  private hover: SkinId | null = null;
  private mirrored: SkinId | null = null;
  private before: { skin: SkinKey; palette: string | null; skipped: string[] } | null = null;
  /** The sky outside the window during 「回家」, and the minute it is of. */
  private sky: HTMLCanvasElement | null = null;
  private skyAt = 0;
  private sayTimer = 0;
  private panel: string | null = null;
  /** What opened the panel: the focus goes back there. */
  private opener: string | null = null;
  private peek: number | null = null;
  private readonly moment = { typed: -1e9, happy: -1e9, gone: -1e9, pat: -1e9 };
  private pat: "mimi" | "momo" = "momo";
  private photos: PhotosView = { photos: [], haveManifest: false };
  private medals: AchievementCatalogItem[] = [];
  private lounge: LoungeView | null = null;
  private stopPhotos = (): void => {};

  constructor(host: HTMLElement) {
    this.root.tabIndex = -1;
    this.root.innerHTML = `<canvas class="art"></canvas>
      <div class="rooms">${ROOMS.map((r, i) => `<section class="room r-${DRAWN[i][0]}" aria-label="${tt(r.name)}"><h1 class="px p24">${i ? tt(r.name) : t("喵撲", "喵扑")}</h1><div class="page"></div></section>`).join("")}</div>
      <button class="edge l" aria-label="${t("上一個房間", "上一个房间")}"></button><button class="edge r" aria-label="${t("下一個房間", "下一个房间")}"></button>
      <button class="lf"></button>
      <nav class="tabs">${ROOMS.map((r, i) => `<button data-to="${i}"><span>${tt(r.name)}</span>${px(this.key(i + 1))}</button>`).join("")}<button data-find><span>${t("找", "找")}</span>${px(this.key("K"))}</button></nav>`;
    this.canvas = this.q<HTMLCanvasElement>(".art")!;
    host.append(this.root);
    this.listen();
    onPhotosUpdated(() => void this.loadPhotos());
  }

  /** Shows a room. Coming back from a long page it is simply there; between rooms it slides. */
  show(id: string): void {
    const to = ROOM_IDS.indexOf(id);
    if (!this.shown) {
      this.shown = true;
      this.pos = to;
      this.refresh();
      this.arrive();
      this.arrived();
      this.news();
      void this.load();
      void this.checkUpdates(false);
    } else if (to !== this.at) this.go(to);
  }

  /** A long page is in front: nothing is drawn behind it. */
  leave(): void {
    this.shown = false;
    this.beating = false;
    cancelAnimationFrame(this.slide);
    this.jump = null;
    this.shut();
  }

  /** Draws everything again (the appearance, the script, the settings or the ledger changed). */
  refresh(): void {
    this.root.className = `house${isDark() ? " dark" : ""} os-${store.info.platform}`;
    if (this.shown) this.size();
  }

  private async load(): Promise<void> {
    const [medals, lounge] = await Promise.all([
      api.achievementsCatalog().catch(() => []),
      api.loungeView().catch(() => null),
      reloadLedger(),
    ]);
    Object.assign(this, { medals, lounge });
    if (this.shown) this.fillAll();
    await this.loadPhotos();
  }

  private async loadPhotos(): Promise<void> {
    this.photos = await todaysPhotos().catch(() => this.photos);
    if (this.shown) this.fill(SHELF);
  }

  // ---- the frame ----------------------------------------------------------------------------------------------------

  private get at(): number {
    return Math.round(this.pos);
  }
  private q<T extends HTMLElement>(s: string): T | null {
    return this.root.querySelector<T>(s);
  }
  private qa<T extends HTMLElement>(s: string): T[] {
    return [...this.root.querySelectorAll<T>(s)];
  }
  private key(n: number | string): string {
    return this.mac ? `⌘${n}` : `Ctrl ${n}`;
  }

  /** A new size or appearance: the rooms are composed again for it. */
  private size(): void {
    if (!this.root.clientWidth) return;
    const even = (v: number) => Math.round(v / 2) * 2;
    this.W = Math.max(1000, even(this.root.clientWidth));
    this.H = Math.max(660, even(this.root.clientHeight));
    this.canvas.style.width = `${this.W}px`;
    this.canvas.style.height = `${this.H}px`;
    this.art = Rooms(this.canvas, { W: this.W, H: this.H, dpr: Math.max(1, devicePixelRatio), dark: isDark(), look: () => this.mood() });
    this.fillAll();
    this.place();
    this.wake();
  }

  private mood() {
    const n = performance.now();
    const road = store.road;
    return {
      typing: n - this.moment.typed < 1400, happy: n - this.moment.happy < 1000, gone: n - this.moment.gone < 700, away: (n - this.last) / 1000 > ASLEEP_S, pets: true,
      met: road ? road.visits.filter((v) => v > 0).length : 0, at: road ? road.order.indexOf(road.here) : 0, peek: this.peek, pat: n - this.moment.pat < 1600 ? this.pat : null, busy: false, outside: this.outside(),
    };
  }

  private outside(): HTMLCanvasElement | null {
    if (wornId() !== "home" || !flies()) return (this.sky = null);
    const minute = Math.floor(Date.now() / 60_000);
    if (!this.sky || this.skyAt !== minute) {
      const { x0, x1, y0, y1 } = this.art.plan.home.win;
      this.skyAt = minute;
      const next = flight(x1 - x0, y1 - y0, { scale: 2, painted: () => (this.sky = next) });
      this.sky ??= next;
    }
    return this.sky;
  }

  private place(): void {
    const f = this.pos - Math.floor(this.pos);
    this.qa(".room").forEach((room, i) => {
      const d = i - this.pos;
      room.style.visibility = Math.abs(d) < 1 ? "visible" : "hidden";
      room.style.transform = `translateX(${d * this.W}px)`;
      room.inert = i !== this.at;
    });
    this.root.classList.toggle("moving", f > 0.002 && f < 0.998);
    this.q(".lf")!.innerHTML = `${px(`${this.at + 1}/${ROOMS.length}`)}<svg width="12" height="10" viewBox="0 0 12 10"><path d="M1 1.500h10M1 5h10M1 8.500h10" stroke="currentColor" stroke-width="1.5"/></svg>`;
    for (const b of this.qa(".tabs [data-to]")) b.toggleAttribute("aria-current", Number(b.dataset.to) === this.at);
    this.q(".edge.l")!.hidden = this.at === 0;
    this.q(".edge.r")!.hidden = this.at === LAST;
    this.paint();
  }

  private paint(): void {
    const lo = this.jump ? this.jump[0] : Math.floor(this.pos);
    this.art.draw(lo, this.jump ? this.jump[1] : lo + 1, this.jump ? this.jump[2] : this.pos - lo, this.T, reduce());
  }

  /** To another room. Next door it slides; further off the two are joined directly, so the ones between do not flash past. */
  private go(to: number): void {
    to = Math.max(0, Math.min(LAST, to));
    this.shut();
    this.opener = null;
    cancelAnimationFrame(this.slide);
    this.wake();
    const from = this.pos;
    const settle = () => {
      this.jump = null;
      this.pos = to;
      this.place();
      this.arrive();
      history.replaceState(null, "", `#/${ROOM_IDS[to]}`);
    };
    if (Math.abs(to - from) < 0.001 || reduce()) return settle();
    const start = performance.now();
    const far = Math.abs(to - from) > 1.01;
    const a = Math.round(from);
    const ms = far ? 360 : 240 + 120 * Math.abs(to - from);
    const run = (n: number) => {
      const k = Math.min(1, (n - start) / ms);
      const e = 1 - (1 - k) ** 3;
      if (far) {
        const on = to > a;
        this.jump = on ? [a, to, e] : [to, a, 1 - e];
        const [left, , f] = this.jump;
        this.qa(".room").forEach((room, i) => {
          const there = i === a || i === to;
          room.style.visibility = there ? "visible" : "hidden";
          if (there) room.style.transform = `translateX(${(i === left ? -f : 1 - f) * this.W}px)`;
        });
        this.root.classList.add("moving");
        this.paint();
      } else {
        this.pos = from + (to - from) * e;
        this.place();
      }
      if (k < 1) this.slide = requestAnimationFrame(run);
      else settle();
    };
    this.slide = requestAnimationFrame(run);
  }

  private arrive(): void {
    const opener = this.opener && this.q(this.opener);
    this.opener = null;
    (opener || (this.at === HOME && this.q(".field")) || this.root).focus({ preventScroll: true });
  }

  /** Midnight passed with the window open: a festival may have begun or ended. */
  private async newDay(): Promise<void> {
    this.day = today();
    store.festival = await api.festivalNow();
    this.look = wornId();
    if (this.shown) this.fillAll();
    this.arrived();
  }

  /** The first time the rooms are opened with a festival's skin on, its panel says until when, and how to go back. */
  private arrived(): void {
    const f = store.festival;
    if (!f || wornId() !== f.skin || ownId() === f.skin || localStorage.getItem("festival") === f.id) return;
    localStorage.setItem("festival", f.id);
    this.open("fest");
  }

  /** Someone is here: the cats wake and the picture moves. */
  private wake(): void {
    this.last = performance.now();
    if (this.day !== today()) void this.newDay();
    if (this.beating || !this.shown) return;
    this.beating = true;
    let drawn = performance.now();
    const tick = (n: number) => {
      if (!this.beating) return;
      if (document.hidden || !document.hasFocus() || (n - this.last > STILL_MS && !this.hand)) {
        this.beating = false;
        return;
      }
      if (n - drawn > FRAME_MS) {
        const dt = Math.min(0.1, (n - drawn) / 1000);
        drawn = n;
        if (!reduce()) this.T += dt;
        this.art.step(dt);
        if (!this.root.classList.contains("moving")) this.paint();
      }
      requestAnimationFrame(tick);
    };
    requestAnimationFrame(tick);
  }

  // ---- the pages ----------------------------------------------------------------------------------------------------

  private fillAll(): void {
    ROOMS.forEach((_, i) => this.fill(i));
  }

  /** Lays a room's page again, keeping the keyboard where it was. */
  private fill(i: number): void {
    const page = this.qa(".page")[i];
    const focus = page.contains(document.activeElement) ? this.selectorOf(document.activeElement as HTMLElement) : null;
    const made = [() => this.home(), () => this.road(), () => this.closet(), () => this.shelf(), () => this.cats(), () => this.settings()][i]();
    page.replaceChildren(...made);
    if (i === SETTINGS) this.live(page.querySelector("[data-live]")!);
    if (i === SHELF) {
      this.stopPhotos();
      this.stopPhotos = fill(page);
    }
    if (focus) page.querySelector<HTMLElement>(focus)?.focus({ preventScroll: true });
  }

  private selectorOf(n: HTMLElement): string | null {
    if (n.classList.contains("field")) return ".field";
    const [name, value] = Object.entries(n.dataset)[0] ?? [];
    return name ? `[data-${name.replace(/[A-Z]/g, (c) => `-${c.toLowerCase()}`)}="${CSS.escape(value!)}"]` : null;
  }

  private box(r: Box, html: string, cls = ""): HTMLElement {
    const n = document.createElement("div");
    n.className = cls;
    n.style.cssText = `left:${r.x}px;top:${r.y}px;width:${r.w}px;height:${r.h}px`;
    n.innerHTML = html;
    return n;
  }

  /** A thing in the picture that can be pressed. */
  private spot(r: Box, title: string, data: Record<string, string>, cls = ""): HTMLElement {
    const n = document.createElement("button");
    n.className = `spot ${cls}`;
    n.style.cssText = `left:${r.x}px;top:${r.y}px;width:${r.w}px;height:${r.h}px`;
    n.title = title;
    n.setAttribute("aria-label", title);
    Object.assign(n.dataset, data);
    return n;
  }

  private home(): HTMLElement[] {
    const { scr: S, cab: B, rug } = this.art.plan.home;
    const s = store.summary;
    const screen = this.box(S, `<div class="sbar"><i></i><i></i><span>${nameOf(wornId())}</span>${this.term(wornId())}<button data-to="${CLOSET}">${t("換裝", "换装")} ›</button></div>`, "scr");
    const field = document.createElement("textarea");
    field.className = "field";
    field.value = this.text;
    field.spellcheck = false;
    field.placeholder = t("在這裡試打", "在这里试打");
    field.setAttribute("aria-label", t("試打", "试打"));
    field.addEventListener("input", (e) => {
      this.moment[(e as InputEvent).inputType.startsWith("delete") ? "gone" : "typed"] = performance.now();
      this.text = field.value;
      this.wake();
    });
    field.addEventListener("compositionend", () => (this.moment.happy = performance.now()));
    screen.append(field);
    const drawers = [control("mix"), control("pets", t("桌面上的小貓", "桌面上的小猫")), control("festival"), rw(t("全部設定", "全部设置"), (store.updates.newer && store.companion.updatesOn ? `<b class="flag">${t("有新版本", "有新版本")}</b>` : "") + more, `data-to="${SETTINGS}"`)];
    const typedToday = s.dailyDay === today() ? s.dailyCharacters : 0;
    return [
      screen,
      this.box({ x: B.x + 8, y: B.y + 4, w: B.w - 16, h: 164 }, drawers.join(""), "drawers"),
      this.box({ x: rug.x - 230, y: rug.y - 22, w: 460, h: 44 }, `<button data-to="${ROAD}">${px(fmt(typedToday), 24)}<span>${t("字　今天", "字　今天")}</span></button><button data-to="${SHELF}">${px(fmt(s.characters), 24)}<span>${t("字　累計", "字　累计")}</span></button>`, "rug"),
      this.spot({ x: B.x + 10, y: B.y - 46, w: 96, h: 38 }, t("書架", "书架"), { to: String(SHELF) }),
      this.spot({ x: S.x + 54, y: S.y - 60, w: 52, h: 36 }, t("莫莫", "莫莫"), { pat: "momo" }, "cat"),
    ];
  }

  private placeName(i: number): string {
    return esc(store.road!.names[i]);
  }

  private road(): HTMLElement[] {
    const road = store.road;
    const rows = road
      ? [rw(t("現在", "现在"), this.placeName(road.here)), rw(t("下一站", "下一站"), this.placeName(road.next)), rw(t("還要", "还要"), px(t(`${fmt(road.left)} 字`, `${fmt(road.left)} 字`)))]
      : [];
    const sign = this.box(this.art.plan.trip.sign, [...rows, rw(t("走過", "走过"), px(t(`${fmt(store.summary.characters)} 字`, `${fmt(store.summary.characters)} 字`)) + more, 'data-page="journey"')].join(""), "rows");
    return [
      sign,
      ...this.art.places.map((s: { i: number; x: number; y: number; s: number }) =>
        this.spot({ x: s.x - 10, y: s.y - s.s * 5 - 8, w: 22 + s.s, h: s.s * 5 + 14 }, road ? road.names[road.order[s.i]] : "", { peek: String(s.i) }),
      ),
    ];
  }

  /** A lantern pointed at: the place, as the candidate window draws it. */
  private peekAt(i: number | null): void {
    if (this.peek === i) return;
    this.peek = i;
    this.q(".card")?.remove();
    const road = store.road;
    if (i === null || !road) return;
    const place = road.order[i];
    const s = this.art.places[i];
    const card = this.box({ x: s.x + (s.x < this.art.plan.C ? -190 : 34), y: Math.max(96, Math.min(this.H - 130, s.y - 100)), w: 170, h: 118 }, "", "card");
    const state = place === road.here ? t("現在", "现在") : road.visits[place] ? t(`${road.visits[place]} 次`, `${road.visits[place]} 次`) : t("還沒到", "还没到");
    card.append(land(place, isDark() ? "dark" : "light", 168, 84), this.box({ x: 0, y: 84, w: 168, h: 32 }, `<span>${this.placeName(place)}</span>${px(state)}`, "cap"));
    this.qa(".page")[ROAD].append(card);
  }

  // ---- 衣櫥 ----

  private closet(): HTMLElement[] {
    const P = this.art.plan.closet;
    const worn = wornId();
    const cls = (id: SkinId) => `${id === (this.hover ?? this.look) ? " on" : ""}${id === worn ? ` worn${performance.now() - this.moment.happy < 500 ? " swing" : ""}` : ""}`;
    const out: HTMLElement[] = [];
    const packs = store.packs.map((p) => p.id);
    const glass = glassIds();
    // Each line of skins on a rail of its own; the glass has both while it is the only one.
    const up = packs.length ? packs : glass.slice(0, 3);
    const rails = [[P.ward.rail1, P.mid, up], [P.ward.rail2, P.low, packs.length ? glass : glass.slice(3)]] as const;
    const hook = isDark() ? "#B9B4A6" : "#4A443C";
    for (const [rail, floor, ids] of rails) {
      if (!ids.length) continue;
      const step = (P.ward.x1 - P.ward.x0 - 20) / ids.length;
      const tag = Math.max(...ids.map((id) => nameOf(id).length)) * 14 + 10;
      const h = Math.min(124, Math.floor((floor - rail - tag) / 2) * 2);
      ids.forEach((id, i) => {
        const coat = this.spot({ x: P.ward.x0 + 10 + Math.round(step * i + (step - 44) / 2), y: rail - 4, w: 44, h: Math.min(floor - rail, h + tag - 14) }, nameOf(id), { skin: id }, `coat${cls(id)}`);
        const cloth = (mode: Mode) => {
          const own = packOf(id)?.colors[mode === "dark" ? 1 : 0];
          if (own) return { p: own.paper, k: own.ink, m: own.mute, a: own.pill[1] };
          const [p, , k, m, a] = PALETTES[paletteOf(id)][mode];
          return { p, k, m, a };
        };
        coat.append(garment({ id: packOf(id) ? (CUTS[id] ?? "simple") : "glass", c: { light: cloth("light"), dark: cloth("dark") } }, h, hook));
        coat.insertAdjacentHTML("beforeend", `<span class="tagv px p12" style="top:${h - 14}px">${nameOf(id)}</span>`);
        out.push(coat);
      });
    }
    const plate = packs.length ? t("標準　玻璃", "标准　玻璃") : t("玻璃", "玻璃");
    out.push(this.box({ x: P.ward.x0, y: P.top + 4, w: P.ward.x1 - P.ward.x0, h: 18 }, plate, "plq px p12"));
    const f = P.frame;
    const picture = this.spot({ x: f.x + 8, y: f.y + 2, w: f.w - 16, h: f.h - 10 }, nameOf("zi"), { skin: "zi" }, `pict${cls("zi")}`);
    picture.append(land(store.road?.here ?? 0, isDark() ? "dark" : "light", f.w - 16, f.h - 10));
    out.push(picture, this.box({ x: f.x, y: f.y + f.h + 6, w: f.w, h: 18 }, nameOf("zi"), "under px p12"));
    const trunk = this.spot({ x: P.right.x0 + 56, y: P.trunk.y0 + 24, w: P.right.x1 - P.right.x0 - 112, h: 40 }, t("節日", "节日"), { panel: "fest" }, "label");
    trunk.innerHTML = px(t("節日", "节日"));
    out.push(trunk);
    feastIds().slice(0, 2).forEach((id, i) => {
      const card = this.spot({ x: P.right.x0 + 14 + i * 94, y: P.trunk.y0 - 54, w: 88, h: 60 }, nameOf(id), { skin: id }, `fcard${cls(id)}`);
      card.append(this.swatch(id, 88, 58));
      card.insertAdjacentHTML("beforeend", flag(id));
      out.push(card);
    });
    const T = P.table;
    const half = (T.x1 - T.x0) / 2;
    const drawer = (i: number, html: string) => this.box({ x: T.x0 + (i ? half + 6 : 10), y: T.y + 20, w: half - 16, h: 34 }, html, "drawers");
    out.push(drawer(0, control("festival")), drawer(1, rw(t("候選窗", "候选窗"), more, 'data-panel="look"')), this.mirror());
    return out;
  }

  /** A small picture of a festival's skin. */
  private swatch(id: SkinId, w: number, h: number): HTMLElement {
    if (id === "home" && flies()) return flight(w, h);
    const n = document.createElement("span");
    n.className = "swatch";
    n.style.cssText = `width:${w}px;height:${h}px`;
    const c = candidates({ ...lookOf(id), column: false, picture: id !== "home", size: "standard", count: 5 }, isDark() ? "dark" : "light", "sushi");
    // In the small one the cats sit right of the flag over its corner.
    c.style.cssText += `;position:absolute;right:${w > 120 ? 16 : -34}px;bottom:2px;transform:scale(${Math.min(1, (h - 2) / parseFloat(c.style.height))});transform-origin:100% 100%`;
    n.append(c);
    return n;
  }

  /** The festival whose skin is on, and its last day. */
  private term(id: SkinId): string {
    const f = store.festival;
    return flag(id) + (f?.skin === id && ownId() !== id ? `<span class="mute">${t("到", "到")} ${onDay(f.until)}</span>` : "");
  }

  /** What can be done with a skin: put it on; or, with a festival's over it, keep that on or go back. */
  private acts(id: SkinId): string {
    if (id !== wornId()) return `<button class="bt main" data-wear="${id}">${t("換上", "换上")}</button>`;
    if (id !== store.festival?.skin) return `<span class="mute">${t("使用中", "使用中")}</span>`;
    const kept = ownId() === id;
    return `${kept ? `<span class="mute">${t("過後繼續穿", "过后继续穿")}</span>` : `<button class="bt main" data-keep>${t("留著穿", "留着穿")}</button>`}<button class="bt" data-back>${t("換回", "换回")}${nameOf(kept ? "zi" : ownId())}</button>`;
  }

  /** The mirror: the skin under the mouse, or the chosen one, by day and by night. */
  private mirror(): HTMLElement {
    const M = this.art.plan.closet.mirror;
    const id = this.hover ?? this.look;
    const [w, h, bar] = [M.x1 - M.x0 - 32, M.y1 - M.y0 - 20, 52];
    const n = this.box({ x: M.x0 + 16, y: M.y0 + 16, w, h }, "", this.mirrored === id ? "glass" : this.hover ? "glass see" : "glass turnin");
    this.mirrored = id;
    for (const mode of ["light", "dark"] as const) n.append(this.tryOn(id, mode, w, (h - bar) / 2));
    const worn = id === wornId();
    const state = worn ? t("使用中", "使用中") : id.startsWith(GLASS) ? t("玻璃", "玻璃") : packOf(id) ? t("標準", "标准") : "";
    n.insertAdjacentHTML(
      "beforeend",
      `<div class="gbar" style="height:${bar}px"><b>${nameOf(id)}</b>${this.term(id)}<span class="mute">${state}</span><span class="act"><button class="bt" data-panel="detail:${id}">${t("細節", "细节")}</button>${worn ? "" : `<button class="bt main" data-wear="${id}">${t("換上", "换上")}</button>`}</span></div>`,
    );
    return n;
  }

  private tryOn(id: SkinId, mode: Mode, w: number, h: number): HTMLElement {
    const [paper, ink] = PAGE[mode];
    const n = document.createElement("div");
    n.style.cssText = `position:relative;overflow:hidden;width:${w}px;height:${h}px;background:${paper};color:${ink};font-size:15px`;
    const c = candidates({ ...lookOf(id), column: false }, mode, "sushi", { fit: w - 28 });
    const top = Math.round((h - parseFloat(c.style.height)) / 2) + 12;
    n.innerHTML = `<span class="typed" style="left:18px;top:${top - (id.startsWith(GLASS) || packOf(id) || id === "christmas" ? 12 : 30)}px">${typed("sushi", valueOf("way") === "zhuyin")}</span>`;
    c.style.position = "absolute";
    c.style.left = "14px";
    c.style.top = `${top}px`;
    n.append(c);
    return n;
  }

  private reflect(id: SkinId, hover: boolean): void {
    this.hover = hover ? id : null;
    if (!hover) this.look = id;
    this.q(".glass")!.replaceWith(this.mirror());
    for (const b of this.qa(".r-closet [data-skin]")) b.classList.toggle("on", b.dataset.skin === (this.hover ?? this.look));
  }

  private async wear(id: SkinId): Promise<void> {
    const f = store.festival;
    // On its own days a festival's skin only has to be let back on; another one chosen then stands instead of it.
    if (f?.skin === id && now().festivalOutfits) await this.change(now().candidateSkin, now().palette, false);
    else if (id.startsWith(GLASS)) await this.change("glass", paletteOf(id), true);
    else await this.change(id === "zi" ? "glyph" : id, null, id !== f?.skin);
    this.say(t(`換上${nameOf(id)}了`, `换上${nameOf(id)}了`), true);
  }

  /** The festival's skin stays on after its days, or comes off today. */
  private async keep(): Promise<void> {
    await this.change(store.festival!.skin, null, false);
    this.say(t("過後也留著穿", "过后也留着穿"), true);
  }

  private async back(): Promise<void> {
    const kept = now().candidateSkin === store.festival!.skin;
    await this.change(kept ? "glyph" : now().candidateSkin, null, true);
    this.say(t(`換回${nameOf(wornId())}了`, `换回${nameOf(wornId())}了`), true);
  }

  /** Puts a skin on in a way that can be taken back. `skip`: today's festival is not worn this time. */
  private async change(skin: SkinKey, palette: string | null, skip: boolean): Promise<void> {
    const { festivalsSkipped: list } = now();
    this.before = { skin: now().candidateSkin, palette: now().palette, skipped: list };
    const id = store.festival?.id;
    await this.dressIn(skin, palette, id ? [...list.filter((v) => v !== id), ...(skip ? [id] : [])] : list);
  }

  private async dressIn(skin: SkinKey, palette: string | null, skipped: string[]): Promise<void> {
    if (skipped.join() !== now().festivalsSkipped.join()) await api.writeSetting({ key: "festivalsSkipped", value: skipped });
    if (palette && now().palette !== null && now().palette !== palette) await api.writeSetting({ key: "palette", value: palette });
    store.settings = await api.writeSetting({ key: "candidateSkin", value: skin });
    this.look = wornId();
    this.hover = null;
    this.moment.happy = performance.now();
    this.fillAll();
    if (this.panel) this.open(this.panel);
    this.wake();
  }

  private async undo(): Promise<void> {
    const b = this.before;
    if (!b) return;
    this.before = null;
    this.q(".say")?.remove();
    await this.dressIn(b.skin, b.palette, b.skipped);
  }

  /** One line at the foot of the window: what just happened, and the way back when there is one. */
  say(text: string, back = false): void {
    this.q(".say")?.remove();
    clearTimeout(this.sayTimer);
    const n = document.createElement("div");
    n.className = "say";
    n.setAttribute("role", "status");
    n.innerHTML = `<span>${text}</span>${back ? `<button data-undo>${t("復原", "撤销")}<i>${this.key("Z")}</i></button>` : ""}`;
    this.root.append(n);
    this.sayTimer = window.setTimeout(() => n.remove(), SAY_MS);
  }

  // ---- 書架 ----

  private shelf(): HTMLElement[] {
    const P = this.art.plan.shelf;
    const [a, b, c, d] = P.rows as number[];
    const out: HTMLElement[] = [];
    const h = b - a - 34;
    const shots = this.photos.photos.slice(0, 3);
    const widths = shots.map((p) => Math.round(h * Math.max(0.8, Math.min(1.5, p.width / p.height))));
    const gap = 44;
    let x = this.art.plan.C - (widths.reduce((u, v) => u + v, 0) + gap * (shots.length - 1)) / 2;
    shots.forEach((p, i) => {
      out.push(this.box({ x, y: b - 12 - h, w: widths[i], h }, figure(p, h), "shot"));
      x += widths[i] + gap;
    });
    if (!shots.length) out.push(this.box({ x: P.x0 + 24, y: b - 60, w: P.x1 - P.x0 - 48, h: 40 }, waiting(this.photos.haveManifest), "none"));
    const { y, m } = ymd(today());
    const tall = c - b - 34;
    for (let i = 0; i < 12; i++) {
      const at = new Date(Date.UTC(y, m - 12 + i, 1));
      const month = at.getUTCMonth() + 1;
      const bh = Math.round(tall * (0.86 + (0.14 * ((month * 7) % 5)) / 4));
      const n = this.spot({ x: P.x0 + 44 + i * 50, y: c - 12 - bh, w: 46, h: bh }, `${t("爪印本", "爪印本")}　${monthName(month)}`, { book: `${at.getUTCFullYear()}-${month}` });
      n.className = `bk${i === 11 ? " nowr" : ""}`;
      n.style.setProperty("--c", ["#C4402A", "#2F6DA8", "#D29A22", "#4E8B57"][month % 4]);
      n.innerHTML = px(`${month}月`);
      out.push(n);
    }
    const w = (P.x1 - P.x0 - 48) / 8;
    [...this.medals].sort((p, q) => Number(q.unlocked) - Number(p.unlocked)).filter((i) => i.unlocked || !i.hidden).slice(0, 8).forEach((item, i) => {
      const n = document.createElement("button");
      n.className = "medal";
      n.dataset.page = "trophies";
      n.title = tt(item.desc);
      n.style.cssText = `left:${P.x0 + 24 + i * w}px;top:${c + Math.max(4, (d - 12 - c - 80) / 2)}px;width:${w}px`;
      const icon = resolveIcon(item);
      n.innerHTML = `${icon ? `<img src="${icon}" alt="">` : ""}<span>${esc(tt(item.name))}</span>`;
      out.push(n);
    });
    return out;
  }

  /** A month of the 爪印本, taken off the shelf. */
  private inBook(ym: string): string {
    const [y, m] = ym.split("-").map(Number);
    const first = dayOf(y, m, 1);
    const marks = new Map(store.summary.marks.map((k) => [k.day, k]));
    const days = Array.from({ length: daysInMonth(y, m) }, (_, i) => first + i);
    const week = t("日一二三四五六", "日一二三四五六");
    return `<div><h2 class="px p24">${m}月</h2><div class="mon">${[...week].map((d) => `<span class="px p12 mute">${d}</span>`).join("")}${"<span></span>".repeat(ymd(first).w)}${days
      .map((d) => `<button class="day" data-day="${d}"><small class="px p12">${ymd(d).d}</small>${marks.has(d) ? PAW(d === today() ? "var(--red)" : "var(--ink)") : ""}</button>`)
      .join("")}</div></div><div class="rows"><div data-note></div><div class="summ">${pr(t("打字的天數", "打字的天数"), px(days.filter((d) => marks.has(d)).length))}${rw(t("整本爪印本", "整本爪印本"), more, `data-page="book?month=${y}-${m}"`)}</div></div>`;
  }

  private sayDay(day: number): void {
    const note = this.q("[data-note]");
    if (!note) return;
    const mark = store.summary.marks.find((k) => k.day === day);
    const who = mark ? [mark.who & 1 ? "米米莫" : "", mark.who & 2 ? "莫莫" : ""].filter(Boolean).join("、") : "";
    note.innerHTML =
      `<h2 class="px p24">${ymd(day).d}日</h2>` +
      (mark
        ? pr(t("山勢", "山势"), tt(BANDS[mark.size].name)) + (mark.place !== null && store.road ? pr(t("走到", "走到"), this.placeName(mark.place)) : "") + pr(t("陪走", "陪走"), who) + pr(t("時段", "时段"), PARTS.filter((_, i) => mark.part & (1 << i)).map((p) => tt(p)).join("、"))
        : pr(day > today() ? t("還沒到", "还没到") : t("沒有打字", "没有打字"), ""));
  }

  // ---- 小貓 ----

  private cats(): HTMLElement[] {
    const { hx, ground: g, sign } = this.art.plan.cats;
    const trips = (this.lounge?.state.expeditionSlots ?? []).slice(0, this.lounge?.unlockedSlots).slice(0, 2);
    // The places nobody has gone to are one row between them.
    const rows = trips.filter((slot, i) => slot || i === trips.indexOf(slot)).map((slot) => {
      const place = slot && this.lounge!.places.find((p) => p.id === slot.placeId);
      return slot && place
        ? rw(`${t("遠征", "远征")}　${esc(tt(place.name))}`, px(t(`還要 ${fmt(Math.max(0, slot.needChars - slot.walkedChars))} 字`, `还要 ${fmt(Math.max(0, slot.needChars - slot.walkedChars))} 字`)))
        : rw(t("遠征", "远征"), t("派出門", "派出门") + more, 'data-page="lounge"');
    });
    return [
      this.box(sign, [control("pets"), control("walk"), ...rows].join(""), "rows"),
      this.spot({ x: hx - 20, y: g - 82, w: 40, h: 84 }, t("進客廳", "进客厅"), { page: "lounge" }),
      this.spot({ x: hx + 54, y: g - 2, w: 52, h: 40 }, t("莫莫", "莫莫"), { pat: "momo" }, "cat"),
      this.spot({ x: hx - 116, y: g + 6, w: 56, h: 40 }, t("米米莫", "米米莫"), { pat: "mimi" }, "cat"),
    ];
  }

  // ---- 設定 ---- every kind of setting is an instrument on the wall: its state, and the switches used most.

  private settings(): HTMLElement[] {
    const s = now();
    const f = store.festival;
    const walls: [string, string, string][] = [
      ["look", t("候選窗", "候选窗"), `<div class="live" data-live></div><div class="segs">${control("count")}${control("way2")}${control("size")}</div>`],
      ["input", t("輸入", "输入"), control("way", t("方式", "方式")) + control("script") + control("mix")],
      ["about", t("版本和更新", "版本和更新"), pr(t("版本", "版本"), px(buildName(store.updates.build))) + (store.updates.newer ? rw(t("有新版本", "有新版本"), px(buildName(store.updates.newer.build)) + more, 'data-panel="about"') : rw(t("第一次的介紹", "第一次的介绍"), more, 'data-page="setup"'))],
      ["fest", t("節日", "节日"), pr(f ? nameOf(f.skin) : t("現在", "现在"), f ? `${t("到", "到")} ${onDay(f.until)}` : t("沒有", "没有")) + control("festival", t("自動換裝", "自动换装"))],
      ["cats", t("小貓", "小猫"), control("pets") + control("walk")],
      ["privacy", t("隱私", "隐私"), pr(t("打過的字", "打过的字"), t("不記錄", "不记录")) + pr(t("時間花在哪裡", "时间花在哪里"), s.activityStats ? (s.activityPaused ? t("暫停", "暂停") : t("記錄中", "记录中")) : t("關", "关"))],
      ["sync", t("同步", "同步"), pr("Steam", store.steam?.connected ? t("已連上", "已连上") : t("沒有連上", "没有连上")) + pr(t("手機", "手机"), store.mobileSync?.hasMirror ? t("已合併", "已合并") : t("沒有", "没有"))],
      ["find", t("找設定", "找设置"), `<button class="seek" data-find>${px(this.key("K"))}<span>${t("輸入名稱", "输入名称")}</span></button>`],
    ];
    return (this.art.plan.set.panels as Box[]).map((q, i) => {
      const [k, title, body] = walls[i];
      const head = k === "find" ? `<div class="ph0">${px(title)}</div>` : `<button class="ph0" ${k === "sync" ? 'data-page="privacy?at=mobile-sync"' : `data-panel="${k}"`}>${px(title)}${more}</button>`;
      return this.box({ x: q.x + 8, y: q.y + 8, w: q.w - 16, h: q.h - 16 }, `${head}<div class="pb">${body}</div>`, `panel p-${k}`);
    });
  }

  /** The candidate window at work, as set now or with the choice under the mouse. */
  private live(b: HTMLElement, tryOut: Partial<Look> = {}, tone = now().tone): void {
    const mode: Mode = tone && tone !== "system" ? tone : isDark() ? "dark" : "light";
    const look = { ...lookOf(wornId()), ...tryOut };
    const [paper, ink] = PAGE[mode];
    b.style.background = paper;
    b.style.color = ink;
    const tall = b.clientHeight > 150;
    // The small instrument has no room for a column; the panel it opens does.
    const c = candidates(look.column ? { ...look, count: tall ? look.count : 2, picture: tall && look.picture, size: tall ? look.size : "small" } : look, mode, "nihao", { fit: 720 });
    const zoom = Math.min(1, (b.clientWidth - 24) / parseFloat(c.style.width), (b.clientHeight - 8) / parseFloat(c.style.height));
    c.style.transform = `scale(${zoom})`;
    c.style.transformOrigin = "0 0";
    const y = Math.max(4, (b.clientHeight - parseFloat(c.style.height) * zoom) / 2);
    c.style.position = "absolute";
    c.style.left = "12px";
    c.style.top = `${y}px`;
    b.replaceChildren(c);
    if (tall && now().modeHint) {
      const n = modeHint(mode, valueOf("way") === "zhuyin" ? "ㄅ" : t("拼", "拼"));
      n.style.position = "absolute";
      n.style.right = "12px";
      n.style.top = "10px";
      b.append(n);
    }
  }

  private async turn(k: Key, value?: string): Promise<void> {
    const s = settingOf(k);
    const v = value ?? !s.get(now());
    if (v === s.get(now())) return;
    try {
      if (k === "pets") {
        await api.deskSetOut(v as boolean);
        [store.settings, store.companion] = await Promise.all([api.settings(), api.companion()]);
      } else store.settings = await api.writeSetting((s.change as (v: string | boolean) => Change)(v));
    } catch (error) {
      this.notice(String(error));
      return;
    }
    this.fillAll();
    if (this.panel) this.open(this.panel);
    this.wake();
  }

  // ---- one panel held in front of the room. Esc or a click beside it puts it back. ----

  private open(what: string): void {
    const again = this.panel === what;
    const focus = again ? this.selectorOf(document.activeElement as HTMLElement) : null;
    if (!this.panel) this.opener = document.activeElement instanceof HTMLElement && this.root.contains(document.activeElement) ? this.selectorOf(document.activeElement) : null;
    this.shut();
    this.panel = what;
    const [kind, ...rest] = what.split(":");
    const arg = rest.join(":");
    const n = this.hold(kind);
    n.classList.add("large", `k-${kind}`);
    if (kind === "detail") n.append(...this.inDetail(arg));
    else if (kind === "book") {
      n.classList.replace("large", "spread");
      n.innerHTML = this.inBook(arg);
      const [y, m] = arg.split("-").map(Number);
      const day = today();
      this.sayDay(ymd(day).y === y && ymd(day).m === m ? day : dayOf(y, m, 1));
    } else n.innerHTML = this.inPanel(kind);
    for (const s of n.querySelectorAll<HTMLElement>("[data-swatch]")) s.replaceWith(this.swatch(s.dataset.swatch!, Number(s.dataset.w), Number(s.dataset.h)));
    n.insertAdjacentHTML("afterbegin", `<button class="x" data-shut aria-label="${t("關閉", "关闭")}">${px("×", 24)}</button>`);
    const live = n.querySelector<HTMLElement>("[data-live]");
    if (live) this.live(live);
    if (!again && !reduce()) n.animate([{ opacity: 0, transform: "translateY(10px)" }, { opacity: 1, transform: "none" }], { duration: 130, easing: "ease-out" });
    ((focus && n.querySelector<HTMLElement>(focus)) || n.querySelector<HTMLElement>(`[data-day="${today()}"]`) || n.querySelector<HTMLElement>(".bt.main, button:not(.x), [tabindex]") || n).focus({ preventScroll: true });
  }

  private hold(label: string): HTMLElement {
    const over = document.createElement("div");
    over.className = "over";
    over.dataset.shut = "";
    over.innerHTML = `<div class="held" role="dialog" aria-modal="true" aria-label="${esc(label)}" tabindex="-1"></div>`;
    this.root.append(over);
    return over.firstElementChild as HTMLElement;
  }

  private shut(): void {
    this.panel = null;
    this.q(".over")?.remove();
    this.root.classList.remove("menu");
    this.peekAt(null);
  }

  private notice(text: string): void {
    this.shut();
    this.hold(text).innerHTML = `<p style="max-width:420px;margin:0 0 16px">${esc(text)}</p><button class="bt" data-shut>${t("知道了", "知道了")}</button>`;
    this.q<HTMLElement>(".held .bt")!.focus();
  }

  /** A skin by day and by night, closed and open, with what it lets you choose. */
  private inDetail(id: SkinId): HTMLElement[] {
    const left = document.createElement("div");
    left.className = "stage2";
    // 「回家」 is always by night, whatever page it is over.
    for (const mode of ["light", "dark"] as const) {
      const [paper, ink] = PAGE[mode];
      const half = document.createElement("div");
      half.style.cssText = `background:${paper};color:${ink}`;
      half.innerHTML = `<span class="typed">${typed("sushi", valueOf("way") === "zhuyin")}</span>`;
      let y = 46;
      for (const open of id === "zi" || id === "home" || packOf(id) ? [false, true] : [false]) {
        const c = candidates({ ...lookOf(id), column: false }, mode, "sushi" satisfies Sample, { open, fit: 520 });
        c.style.position = "absolute";
        c.style.left = "20px";
        c.style.top = `${y}px`;
        y += parseFloat(c.style.height) + 18;
        half.append(c);
      }
      half.style.height = `${Math.max(200, y + 10)}px`;
      left.append(half);
    }
    const side = document.createElement("div");
    side.className = "side";
    side.innerHTML = `<h2 class="px p24">${nameOf(id)}${flag(id)}</h2><div class="acts">${this.acts(id)}</div><div class="rows">${id.startsWith(GLASS) ? control("shape") : id === "christmas" ? "" : packOf(id) ? control("picture", t("小貓", "小猫")) : control("face") + (id === "home" && !flies() ? "" : control("picture"))}${control("size")}</div>`;
    return [left, side];
  }

  /** The festival of today with its two buttons, the next one when it is close, and the skins of the years before. */
  private inFestivals(): string {
    const f = store.festival;
    const picture = (id: SkinId, w: number, h: number) => `<span data-swatch="${id}" data-w="${w}" data-h="${h}"></span>`;
    const about = (id: SkinId) => {
      if (id !== wornId()) return `${t("到", "到")} ${onDay(f!.until)}`;
      if (ownId() === id) return t("過後繼續穿", "过后继续穿");
      return t(`到 ${onDay(f!.until)}，之後換回${nameOf(ownId())}`, `到 ${onDay(f!.until)}，之后换回${nameOf(ownId())}`);
    };
    const today0 = f ? `<div class="fnow">${picture(f.skin, 240, 150)}<div><h2 class="px p24">${nameOf(f.skin)}${flag(f.skin)}</h2><div class="mute">${about(f.skin)}</div><div class="acts">${this.acts(f.skin)}</div></div></div>` : "";
    const next = f?.skin === "christmas" ? `<div class="fnow small">${picture("home", 96, 58)}<div><b>${nameOf("home")}</b>${flag("home")}<div class="mute">${t(`${onDay(FEASTS.home.from)}換上`, `${onDay(FEASTS.home.from)}换上`)}</div></div></div>` : "";
    const past = feastIds().filter((k) => k !== f?.skin);
    const years = past.map((k) => `<div class="year">${px(FEASTS[k].year, 24)}<button data-panel="detail:${k}">${picture(k, 88, 58)}${flag(k)}<span>${nameOf(k)}</span></button></div>`);
    return today0 + next + (years.length ? `<h3>${t("往年", "往年")}</h3>${years.join("")}` : "");
  }

  private inPanel(kind: string): string {
    const title = (text: string) => `<h2 class="px p24">${text}</h2>`;
    const rows = (...items: string[]) => `<div class="rows">${items.filter(Boolean).join("")}</div>`;
    const go = (name: string, page: string, value = "") => rw(name, value + more, `data-page="${page}"`);
    const s = now();
    switch (kind) {
      case "look":
        return `${title(t("候選窗", "候选窗"))}<div class="live tall" data-live></div><div class="cols">${(["count", "way2", "size", "tone", "face", "shape", "picture", "hint"] as Key[]).map((k) => control(k)).join("")}</div>`;
      case "input":
        return title(t("輸入", "输入")) + rows(control("way"), control("script"), control("mix"));
      case "fest":
        return title(t("節日", "节日")) + rows(control("festival", t("節日到了自動換上", "节日到了自动换上"))) + this.inFestivals();
      case "cats":
        return title(t("小貓", "小猫")) + rows(control("pets"), control("walk"), go(t("客廳", "客厅"), "lounge"));
      case "privacy":
        return (
          title(t("隱私", "隐私")) +
          rows(
            pr(t("打過的字", "打过的字"), t("不記錄", "不记录")),
            go(t("時間花在哪裡", "时间花在哪里"), s.activityStats ? "time" : "privacy?at=activity", s.activityStats ? "" : t("關", "关")),
            go(t("不記錄的 App", "不记录的 App"), "privacy?at=activity", px(s.activityHidden.length)),
            go(t("帳本和清除紀錄", "账本和清除记录"), "privacy?at=privacy"),
          )
        );
      case "news": {
        const { newer, this: here } = store.updates;
        const notes = newer?.notes ?? here!;
        return `${title(newer ? buildName(newer.build) : t("更新了什麼", "更新了什么"))}<ul>${t(notes.hant.map(esc).join("\n"), notes.hans.map(esc).join("\n")).split("\n").map((line) => `<li>${line}</li>`).join("")}</ul><div class="acts" style="margin-top:18px">${newer ? DOWNLOAD() : ""}<button class="bt${newer ? "" : " main"}" data-shut>${t("知道了", "知道了")}</button></div>`;
      }
      default:
        return title(t("版本和更新", "版本和更新")) + rows(pr(t("版本", "版本"), px(buildName(store.updates.build))), ...this.inUpdates(), go("Steam", "privacy?at=steam"), go(t("第一次的介紹", "第一次的介绍"), "setup"), rw(t("離開喵撲", "退出喵扑"), "", "data-quit"));
    }
  }

  private inUpdates(): string[] {
    const { checks, newer, this: here, checkedMs, failed } = store.updates;
    if (!checks) return [pr(t("檢查更新", "检查更新"), t("這一版不會自動檢查更新", "这一版不会自动检查更新"))];
    const on = store.companion.updatesOn;
    const when = new Date(checkedMs);
    const clock = `${when.getMonth() + 1}/${when.getDate()} ${when.getHours()}:${String(when.getMinutes()).padStart(2, "0")}`;
    return [
      newer ? pr(`${t("有新版本", "有新版本")}　${px(buildName(newer.build))}`, DOWNLOAD()) : "",
      newer || here ? rw(t("更新了什麼", "更新了什么"), more, 'data-panel="news"') : "",
      pr(t("上次檢查", "上次检查"), `${failed ? t("沒有連上", "没有连上") : checkedMs ? px(clock) : t("還沒有", "还没有")}<button class="bt" style="margin-left:12px" data-check>${t("現在檢查", "现在检查")}</button>`),
      `<button class="rw" data-remind role="switch" aria-checked="${on}"><span>${t("有新版本時提醒", "有新版本时提醒")}</span><span class="val">${knob(on)}</span></button>`,
      `<button class="rw" data-skins role="switch" aria-checked="${store.companion.skinsOn}"><span>${t("皮膚自動更新", "皮肤自动更新")}</span><span class="val">${knob(store.companion.skinsOn)}</span></button>`,
    ];
  }

  /** Asks whether there is a newer 喵撲: by itself after the rooms are up, or at once when the person asks. */
  private async checkUpdates(atOnce: boolean): Promise<void> {
    const before = store.updates.off.join();
    const { skins, ...updates } = await api.checkUpdates(atOnce);
    store.updates = updates;
    const turned = updates.off.join() !== before;
    if (skins.length || turned) store.packs = await api.skinPacks();
    if (turned) {
      // The skin worn or looked at may be gone.
      this.look = wornId();
      this.fillAll();
    }
    if (skins.length) {
      this.fill(CLOSET);
      const names = skins.map(nameOf).join("、");
      this.say(t(`衣櫥裡多了${names}`, `衣橱里多了${names}`));
    }
    this.fill(HOME);
    this.fill(SETTINGS);
    if (this.panel === "about") this.open("about");
  }

  private async turnUpdates(patch: CompanionPatch): Promise<void> {
    store.companion = await api.updateCompanion(patch);
    this.fill(HOME);
    this.open("about");
  }

  /** The first open after an update says once what it brought, unless something else is already held up. */
  private news(): void {
    if (!store.updates.fresh || this.panel) return;
    this.open("news");
    void api.updatesTold();
  }

  // ---- 找 ----

  private findable(): Find[] {
    const open = (kind: string) => () => this.open(kind);
    const page = (p: string) => () => nav.go(p);
    const settings: [string, string, Key[]][] = [
      ["look", t("候選窗", "候选窗"), ["count", "way2", "size", "tone", "face", "shape", "picture", "hint"]],
      ["input", t("輸入", "输入"), ["way", "script", "mix"]],
      ["cats", t("小貓", "小猫"), ["pets", "walk"]],
      ["fest", t("節日", "节日"), ["festival"]],
      ["privacy", t("隱私", "隐私"), []],
      ["about", t("版本和更新", "版本和更新"), []],
    ];
    const shelf = t("書架", "书架");
    const about = t("版本和更新", "版本和更新");
    const privacy = t("隱私", "隐私");
    return [
      ...ROOMS.map((r, i) => ({ name: tt(r.name), at: this.key(i + 1), run: () => this.go(i) })),
      ...settings.flatMap(([kind, name, keys]) => [{ name, at: t("設定", "设置"), run: open(kind) }, ...keys.filter(has).map((k) => ({ name: tt(settingOf(k).name), at: name, run: open(kind) }))]),
      ...[...skinIds(), ...feastIds()].map((id) => ({ name: nameOf(id), at: t("皮膚", "皮肤"), run: () => { this.look = id; this.fill(CLOSET); this.go(CLOSET); } })),
      { name: t("爪印本", "爪印本"), at: shelf, run: page("book") },
      { name: t("生活照", "生活照"), at: shelf, run: page("photos") },
      { name: t("成就", "成就"), at: shelf, run: page("trophies") },
      { name: t("長卷", "长卷"), at: t("行旅", "行旅"), run: page("journey") },
      { name: t("客廳", "客厅"), at: t("小貓", "小猫"), run: page("lounge") },
      { name: t("時間花在哪裡", "时间花在哪里"), at: privacy, run: page("time") },
      { name: t("手機同步", "手机同步"), at: privacy, run: page("privacy?at=mobile-sync") },
      { name: t("清除紀錄", "清除记录"), at: privacy, run: page("privacy?at=privacy") },
      { name: t("離開喵撲", "退出喵扑"), at: about, run: () => void api.quitApp() },
    ];
  }

  find(): void {
    this.shut();
    const held = this.hold(t("找", "找"));
    held.style.cssText = "width:460px;padding:0";
    held.innerHTML = `<input placeholder="${t("找房間、設定、皮膚", "找房间、设置、皮肤")}" spellcheck="false" autocomplete="off"><div class="hits"></div>`;
    const input = held.querySelector("input")!;
    const hits = held.querySelector<HTMLElement>(".hits")!;
    const all = this.findable();
    let at = 0;
    const list = () => {
      const want = input.value.trim().toLowerCase();
      const found = all.filter((f) => f.name.toLowerCase().includes(want)).slice(0, 8);
      at = Math.max(0, Math.min(at, found.length - 1));
      hits.replaceChildren(
        ...found.map((f, i) => {
          const b = document.createElement("button");
          b.className = `rw${i === at ? " at" : ""}`;
          b.innerHTML = `<span>${esc(f.name)}</span><span class="val">${f.at}</span>`;
          b.addEventListener("click", () => {
            this.shut();
            f.run();
          });
          return b;
        }),
      );
    };
    input.addEventListener("input", () => {
      at = 0;
      list();
    });
    held.addEventListener("keydown", (e) => {
      if (e.isComposing) return;
      if (e.key === "ArrowDown" || e.key === "ArrowUp") {
        at += e.key === "ArrowDown" ? 1 : -1;
        list();
      } else if (e.key === "Enter") (hits.children[at] as HTMLElement | undefined)?.click();
      else return;
      e.preventDefault();
      e.stopPropagation();
    });
    list();
    input.focus();
  }

  // ---- the mouse and the keys ---------------------------------------------------------------------------------------

  private listen(): void {
    const r = this.root;
    const hit = (e: Event, s: string) => (e.target as HTMLElement).closest?.<HTMLElement>(s);
    new ResizeObserver(() => {
      if (this.shown && (r.clientWidth !== this.canvas.clientWidth || r.clientHeight !== this.canvas.clientHeight)) this.size();
    }).observe(r);
    r.addEventListener("click", (e) => {
      this.wake();
      if (this.dragged) {
        this.dragged = false;
        return;
      }
      const b = hit(e, "button, [data-opt], [data-shut], figure.ph");
      const d = b?.dataset;
      if (!b || !d) return this.root.classList.remove("menu");
      if (b.classList.contains("lf")) r.classList.toggle("menu");
      else if (b.classList.contains("edge")) this.go(this.at + (b.classList.contains("r") ? 1 : -1));
      else if (d.to !== undefined) this.go(Number(d.to));
      else if (d.find !== undefined) this.find();
      else if (d.page !== undefined) nav.go(d.page);
      else if (d.opt !== undefined) void this.turn(b.closest<HTMLElement>("[data-set]")!.dataset.set as Key, d.opt);
      else if (d.set !== undefined) void this.turn(d.set as Key);
      else if (d.wear !== undefined) void this.wear(d.wear);
      else if (d.keep !== undefined) void this.keep();
      else if (d.back !== undefined) void this.back();
      else if (d.undo !== undefined) void this.undo();
      else if (d.panel !== undefined) this.open(d.panel);
      else if (d.book !== undefined) this.open(`book:${d.book}`);
      else if (d.skin !== undefined) this.reflect(d.skin, false);
      else if (d.quit !== undefined) void api.quitApp();
      else if (d.download !== undefined) void api.openDownloadPage();
      else if (d.check !== undefined) void this.checkUpdates(true);
      else if (d.remind !== undefined) void this.turnUpdates({ updatesOn: !store.companion.updatesOn });
      else if (d.skins !== undefined) void this.turnUpdates({ skinsOn: !store.companion.skinsOn });
      else if (d.file !== undefined) {
        const photo = this.photos.photos.find((p) => p.file === d.file);
        if (photo) lightbox(photo);
      } else if (d.pat !== undefined) {
        this.pat = d.pat as "mimi" | "momo";
        this.moment.pat = this.moment.happy = performance.now();
      } else if (d.shut !== undefined && (b.matches("button") || e.target === b)) {
        this.shut();
        this.arrive();
      }
    });
    r.addEventListener("dblclick", (e) => {
      const id = hit(e, "[data-skin]")?.dataset.skin;
      if (id && id !== wornId()) void this.wear(id);
    });
    r.addEventListener("mouseover", (e) => {
      if (this.at === ROAD) this.peekAt(peekOf(hit(e, "[data-peek]")));
      const day = hit(e, "[data-day]")?.dataset.day;
      if (day) this.sayDay(Number(day));
      const live = this.q(".over [data-live]") ?? (this.at === SETTINGS ? this.q(".r-set [data-live]") : null);
      const option = hit(e, "[data-opt]");
      if (live) this.tryOption(live, option?.closest<HTMLElement>("[data-set]")?.dataset.set as Key | undefined, option?.dataset.opt);
      if (this.at !== CLOSET || this.q(".over")) return;
      const id = hit(e, "[data-skin]")?.dataset.skin;
      if (id && id !== this.hover) this.reflect(id, true);
      else if (!id && this.hover && !hit(e, ".glass")) this.reflect(this.look, false);
    });
    r.addEventListener("focusin", (e) => {
      if (this.at === ROAD) this.peekAt(peekOf(hit(e, "[data-peek]")));
      const day = hit(e, "[data-day]")?.dataset.day;
      if (day) this.sayDay(Number(day));
    });
    r.addEventListener("mousemove", () => {
      if (performance.now() - this.last > 500) this.wake();
    });
    addEventListener("focus", () => {
      if (!this.shown) return;
      this.wake();
      void reloadLedger().then(() => this.shown && [HOME, ROAD].forEach((i) => this.fill(i)));
      void this.follow();
    });
    this.listenToTheHand();
  }

  /** The input method's menu changes the same settings. */
  private async follow(): Promise<void> {
    const was = JSON.stringify(now());
    store.settings = await api.settings();
    if (!this.shown || JSON.stringify(now()) === was) return;
    this.look = wornId();
    this.fillAll();
  }

  /** What a setting would look like, shown while the mouse is on it. */
  private tryOption(live: HTMLElement, key?: Key, value?: string): void {
    const tries: Partial<Record<Key, (v: string) => Partial<Look>>> = {
      count: (v) => ({ count: Number(v) }), way2: (v) => ({ column: v === "column" }), size: (v) => ({ size: v as Look["size"] }), face: (v) => ({ pixel: v === "pixel" }), shape: (v) => ({ shape: v }),
    };
    this.live(live, key && value ? tries[key]?.(value) : {}, key === "tone" ? (value as Settings["tone"]) : undefined);
  }

  /** Sideways on a trackpad, or the empty part of a room dragged: the rooms follow the hand, then settle. */
  private listenToTheHand(): void {
    const r = this.root;
    let from = 0;
    let sum = 0;
    let idle = 0;
    let rest = 0;
    const follow = (d: number) => {
      if (!this.hand) {
        this.hand = true;
        from = this.pos;
        sum = 0;
        cancelAnimationFrame(this.slide);
        this.shut();
      }
      sum += d;
      this.pos = Math.max(0, Math.min(LAST, from + Math.max(-1, Math.min(1, sum / this.W))));
      this.wake();
      this.place();
    };
    const settle = (speed = 0) => {
      if (!this.hand) return;
      this.hand = false;
      const d = this.pos - from;
      this.go(Math.round(from) + (Math.abs(d) > 0.18 || Math.abs(speed) > 0.5 ? Math.sign(d || speed) : 0));
    };
    r.addEventListener(
      "wheel",
      (e) => {
        if (Math.abs(e.deltaX) <= Math.abs(e.deltaY) || (e.target as HTMLElement).closest(".over")) return;
        e.preventDefault();
        // The trackpad goes on sending after the fingers left: one sweep is one room.
        if (performance.now() < rest) return;
        follow(e.deltaX * 1.6);
        clearTimeout(idle);
        if (Math.abs(this.pos - from) > 0.45) {
          rest = performance.now() + 500;
          settle();
        } else idle = window.setTimeout(settle, 90);
      },
      { passive: false },
    );
    r.addEventListener("pointerdown", (e) => {
      if (e.button || (e.target as HTMLElement).closest("button, input, textarea, .over, .rows, .panel, .glass, figure")) return;
      const start = e.clientX;
      let [x, at, speed, on] = [start, e.timeStamp, 0, false];
      const move = (n: PointerEvent) => {
        if (!on && Math.abs(n.clientX - start) < 8) return;
        on = true;
        speed = (x - n.clientX) / Math.max(1, n.timeStamp - at);
        follow(x - n.clientX);
        [x, at] = [n.clientX, n.timeStamp];
      };
      const up = () => {
        removeEventListener("pointermove", move);
        removeEventListener("pointerup", up);
        if (!on) return;
        this.dragged = true;
        settle(speed);
        setTimeout(() => (this.dragged = false));
      };
      addEventListener("pointermove", move);
      addEventListener("pointerup", up);
    });
  }

  /** A key pressed while a room is shown. True when it was used. */
  onKey(e: KeyboardEvent, mod: boolean): boolean {
    this.wake();
    const k = e.key;
    const focus = document.activeElement as HTMLElement | null;
    const writing = !!focus?.matches("input, textarea");
    if (mod) {
      if (k === "z" && this.before && !(writing && (focus as HTMLTextAreaElement).value)) void this.undo();
      else return false;
      return true;
    }
    const held = this.q<HTMLElement>(".held");
    if (k === "Escape") {
      if (!held && !this.root.classList.contains("menu")) return false;
      this.shut();
      this.arrive();
      return true;
    }
    if (k === "Tab" && held) {
      const all = [...held.querySelectorAll<HTMLElement>("button, input, [tabindex='0']")];
      all[(all.indexOf(focus!) + (e.shiftKey ? -1 : 1) + all.length) % all.length]?.focus();
      return true;
    }
    if (writing) return false;
    const side = k === "ArrowRight" ? 1 : k === "ArrowLeft" ? -1 : 0;
    const set = focus?.dataset.set as Key | undefined;
    if (side && set && settingOf(set).options) {
      const all = settingOf(set).options!.map(([v]) => v);
      void this.turn(set, all[(all.indexOf(String(valueOf(set))) + side + all.length) % all.length]);
      return true;
    }
    if (held) {
      if (!side || !this.panel?.startsWith("detail:")) return false;
      const ids = [...skinIds(), ...feastIds()];
      this.look = ids[(ids.indexOf(this.panel.slice(7)) + side + ids.length) % ids.length];
      this.fill(CLOSET);
      this.open(`detail:${this.look}`);
      return true;
    }
    if (side && focus?.dataset.skin) {
      const ids = [...skinIds(), ...feastIds()];
      const id = ids[(ids.indexOf(this.look) + side + ids.length) % ids.length];
      this.reflect(id, false);
      this.q(`.r-closet [data-skin="${id}"]`)!.focus({ preventScroll: true });
      return true;
    }
    if (side) {
      this.go(this.at + side);
      return true;
    }
    if (k === "ArrowDown" || k === "ArrowUp") {
      const all = [...this.qa(".page")[this.at].querySelectorAll<HTMLElement>("button, [tabindex='0']")];
      const i = all.indexOf(focus!);
      all[(i + (k === "ArrowDown" ? 1 : i < 0 ? 0 : -1) + all.length) % all.length]?.focus({ preventScroll: true });
      return true;
    }
    if (k === "Enter" && focus?.dataset.skin && focus.dataset.skin !== wornId()) {
      void this.wear(focus.dataset.skin);
      return true;
    }
    return false;
  }

  /** ⌘1–6. */
  goTo(i: number): void {
    this.go(i);
  }
}

const peekOf = (n: HTMLElement | null | undefined): number | null => (n ? Number(n.dataset.peek) : null);
