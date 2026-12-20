// What the pages read: loaded once when the window opens and again after each change. Every number comes from the
// backend; the pages compute nothing that is stored anywhere.

import { api, type AppInfo, type CompanionState, type FestivalSkin, type MobileSyncStatus, type Road, type SettingsView, type ShareStatus, type SkinPack, type SteamView, type Summary, type UpdatesView } from "./api";
import { todayIndex } from "./dates";
import { invoke } from "@tauri-apps/api/core";
import { hasEngine } from "./glyph";
import { adoptGlyphTokens, applySkin } from "./skins";

export const store = {
  info: null as unknown as AppInfo,
  summary: null as unknown as Summary,
  road: null as Road | null,
  settings: null as unknown as SettingsView,
  companion: null as unknown as CompanionState,
  /** The festival of today, whose skin goes on by itself. */
  festival: null as FestivalSkin | null,
  updates: null as unknown as UpdatesView,
  /** The skin packages there are. */
  packs: [] as SkinPack[],
  steam: null as unknown as SteamView,
  mobileSync: null as MobileSyncStatus | null,
  mobileSyncNote: "" as string,
  shareStatus: null as ShareStatus | null,
  error: "" as string,
};

export async function loadAll(): Promise<void> {
  store.info = await api.appInfo();
  if (hasEngine) adoptGlyphTokens(await invoke<Parameters<typeof adoptGlyphTokens>[0]>("glyph_tokens").catch(() => []));
  const [summary, road, settings, companion, steam, mobileSync, shareStatus, festival, updates, packs] = await Promise.all([
    api.ledger().catch((e) => fail(e, emptySummary())),
    api.road().catch(() => null),
    api.settings().catch((e) => fail(e, null as unknown as SettingsView)),
    api.companion(),
    api.steam(),
    api.mobileSyncStatus().catch(() => null),
    api.shareStatus().catch(() => null),
    api.festivalNow(),
    api.updates(),
    api.skinPacks(),
  ]);
  Object.assign(store, { summary, road, settings, companion, steam, mobileSync, shareStatus, festival, updates, packs });
}

export async function reloadSteam(): Promise<void> {
  const [steam, mobileSync] = await Promise.all([api.steam(), api.mobileSyncStatus().catch(() => null)]);
  Object.assign(store, { steam, mobileSync });
}

/** After a sharing switch changed (or the loop stopped by itself). */
export async function reloadShare(): Promise<void> {
  const [companion, shareStatus] = await Promise.all([api.companion(), api.shareStatus().catch(() => null)]);
  Object.assign(store, { companion, shareStatus });
}

export async function reloadLedger(): Promise<void> {
  const [summary, road] = await Promise.all([api.ledger().catch((e) => fail(e, emptySummary())), api.road().catch(() => null)]);
  Object.assign(store, { summary, road });
}

function fail<T>(error: unknown, fallback: T): T {
  store.error = String(error);
  return fallback;
}

function emptySummary(): Summary {
  return {
    characters: 0, days: 0, epoch: 0, dailyDay: 0, dailyCharacters: 0, mimimo: { pets: 0, falls: 0, plays: 0 }, momo: { pets: 0, falls: 0, plays: 0 },
    marks: [], status: { kind: "missing" }, file: "", fileBytes: 0, stateBytes: 2884, headerHex: "",
  };
}

export const today = (): number => todayIndex();

/** The pages are the rooms of 字景, whichever skin the candidate window wears. */
export function dress(): void {
  applySkin(document.body, "glyph");
}
