// The companion app's page. The six rooms (rooms/house.ts) are always there; the long pages (the book, the scroll, the
// photos, …) come in front of them and go back to the room they belong to. Keys are this window's own: shortcuts work
// only while it has focus.

import "./styles.css";
import "./lounge.css";
import { getCurrentWindow } from "@tauri-apps/api/window";
import { setScript, t, tt } from "./i18n";
import { nav } from "./nav";
import { api, onBackend } from "./api";
import { dress, loadAll, reloadLedger, reloadShare, reloadSteam, store } from "./store";
import { renderBook } from "./pages/book";
import { renderJourney } from "./pages/journey";
import { renderPrivacy } from "./pages/privacy";
import { renderSetup } from "./pages/setup";
import { renderTime } from "./pages/time";
import { renderPhotos } from "./pages/photos";
import { renderLounge } from "./pages/lounge";
import { renderTrophies } from "./pages/trophies";
import { PHOTOS_EVENT } from "./photos";
import { House, ROOM_IDS } from "./rooms/house";

type Cleanup = (() => void) | void;
interface Page {
  render: (app: HTMLElement, params: URLSearchParams) => Cleanup;
  /** The room it goes back to, and what the way back says. */
  back: string;
  to: [string, string];
}

const PAGES: Record<string, Page> = {
  book: { render: renderBook, back: "shelf", to: ["書架", "书架"] },
  photos: { render: renderPhotos, back: "shelf", to: ["書架", "书架"] },
  trophies: { render: renderTrophies, back: "shelf", to: ["書架", "书架"] },
  journey: { render: renderJourney, back: "road", to: ["行旅", "行旅"] },
  lounge: { render: renderLounge, back: "cats", to: ["小貓", "小猫"] },
  time: { render: renderTime, back: "settings", to: ["設定", "设置"] },
  privacy: { render: renderPrivacy, back: "settings", to: ["設定", "设置"] },
  setup: { render: renderSetup, back: "home", to: ["首頁", "首页"] },
};

let app = document.getElementById("app")!;
const rooms = document.getElementById("rooms")!;
const way = document.getElementById("back") as HTMLButtonElement;
let cleanup: Cleanup;
let current = "home";
let house: House;

function go(route: string): void {
  const next = `#/${route}`;
  if (location.hash === next) show();
  else location.hash = next;
}

function show(): void {
  const [name, query] = location.hash.replace(/^#\/?/, "").split("?");
  const page = PAGES[name];
  current = page || ROOM_IDS.includes(name) ? name : "home";
  if (typeof cleanup === "function") cleanup();
  cleanup = undefined;
  // A fresh element per page: the previous page's listeners go with the old one.
  const fresh = app.cloneNode(false) as HTMLElement;
  app.replaceWith(fresh);
  app = fresh;
  app.hidden = !page;
  rooms.hidden = !!page;
  way.hidden = !page || current === "setup";
  if (!page) {
    house.show(current);
    return;
  }
  house.leave();
  app.className = `page page-${current}`;
  way.textContent = `‹ ${tt(page.to)}`;
  cleanup = page.render(app, new URLSearchParams(query ?? ""));
}

/** Draws what is shown again (after a change of appearance, settings or the ledger). */
function refresh(): void {
  dress();
  if (PAGES[current]) show();
  else house.refresh();
}

function onKeyDown(e: KeyboardEvent): void {
  if (e.isComposing || e.keyCode === 229) return;
  if (current === "setup" || document.querySelector(".modal:not([hidden]), .explain:not([hidden]), .lightbox")) return;
  const mod = (store.info.platform === "mac" ? e.metaKey : e.ctrlKey) && !e.altKey && !e.shiftKey;
  const page = PAGES[current];
  if (mod) {
    const room = /^Digit([1-6])$/.exec(e.code)?.[1];
    const to = room ? ROOM_IDS[Number(room) - 1] : e.key === "," ? "settings" : null;
    if (to) {
      if (page) go(to);
      else house.goTo(ROOM_IDS.indexOf(to));
    } else if (e.code === "KeyK") {
      if (page) go(page.back);
      // Coming back from a page the rooms are shown first (the hash changes after this).
      setTimeout(() => house.find());
    } else if (e.code === "KeyW" && store.info.platform === "windows") void getCurrentWindow().close();
    else if (page || !house.onKey(e, true)) return;
    e.preventDefault();
    return;
  }
  if (e.metaKey || e.ctrlKey || e.altKey) return;
  if (!page) {
    if (house.onKey(e, false)) {
      e.preventDefault();
      e.stopPropagation();
    }
    return;
  }
  // A selection (截一段) takes the first Esc itself; the next one goes back.
  if (e.key === "Escape" && !document.querySelector(".jview.picking")) {
    e.preventDefault();
    go(page.back);
  }
}

nav.go = go;
nav.refresh = refresh;

async function start(): Promise<void> {
  try {
    await loadAll();
  } catch (error) {
    app.hidden = false;
    app.innerHTML = `<div class="fatal">${String(error)}</div>`;
    return;
  }
  setScript(store.info.script);
  document.title = t("喵撲", "喵扑");
  document.body.classList.add(`os-${store.info.platform}`);
  dress();
  house = new House(rooms);
  matchMedia("(prefers-color-scheme: dark)").addEventListener("change", refresh);
  way.addEventListener("click", () => go(PAGES[current].back));
  addEventListener("hashchange", show);
  addEventListener("keydown", onKeyDown, true);
  // The settlement on open finishes after the first paint; sharing can stop by itself (its time limit). Steam Cloud merges
  // the other computers' ledgers in on open: show the merged totals.
  void onBackend("steam-settled", async () => {
    await Promise.all([reloadSteam(), reloadLedger()]);
    if (!["setup", "journey", "lounge"].includes(current)) refresh();
    if (store.steam?.settlement?.sent.length) house.say(t("牠們出門時做到的事，現在補上了。", "它们出门时做到的事，现在补上了。"));
  });
  // The photo manifest is fetched in the background (the page never waits); a new one is cached: the photo spots refill.
  void onBackend("photos-updated", () => dispatchEvent(new Event(PHOTOS_EVENT)));
  void api.photosRefresh().catch(() => {});
  void onBackend("share-changed", async () => {
    await reloadShare();
    if (current === "privacy") refresh();
  });
  const first = store.info.start ?? (store.companion.firstRunDone ? null : "setup");
  if (first) go(first);
  else show();
}

void start();
