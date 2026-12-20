//! 字景 in the companion (FINAL.md §2): the Rust 字景 engine's pictures, handed to the page as raw pixels.
//!
//! The page asks, this module draws, nothing is kept but the object the engine itself wants kept (a `Scroll` with
//! the pictures of the places it drew lately). Four families of command:
//!
//! * **The scroll** (行旅): [`scroll_open`] lays the scroll out for a window and answers with its geometry and where
//!   each day is; [`scroll_tile`] draws a stretch of it; [`scroll_roller`] one of the two rollers; [`scroll_share`]
//!   the picture of 截一段.
//! * **The lead** (引首): [`lead_info`] (the counts the pictures are made from) and [`lead_picture`].
//! * **The rooms**: [`road`] (行旅's lanterns and its board) and [`place_picture`] (the candidate window's small land).
//! * **The first run**: [`guide_picture`].
//!
//! Every picture comes back as one binary reply, not JSON: a header of sixteen little-endian `u32` words (the first
//! two are the width and the height in device pixels, the rest depend on the command), then straight RGBA, row by
//! row, ready for `ImageData`. Nothing is base64.

use meowpuut_glyph::board::{self, Board};
use meowpuut_glyph::guide;
use meowpuut_glyph::journey::{self, Journey};
use meowpuut_glyph::lead::{self, CatStat};
use meowpuut_glyph::page::Tokens;
use meowpuut_glyph::raster::Canvas;
use meowpuut_glyph::scenes::ALL;
use meowpuut_glyph::vignette::{self, Act, Vignette};
use meowpuut_glyph::scroll::{Day, Lens, Scroll, Side, Skin, View};
use meowpuut_pets::codec::PetState;
use meowpuut_pets::Pet;
use serde::{Deserialize, Serialize};
use std::sync::{Mutex, MutexGuard};
use std::time::Instant;
use tauri::ipc::Response;

/// Words in the header of every picture reply.
pub const HEADER_WORDS: usize = 16;

/// What the engine keeps between calls.
#[derive(Default)]
pub struct Glyph {
    scroll: Mutex<Option<Scroll>>,
}

fn lock<T>(m: &Mutex<T>) -> MutexGuard<'_, T> {
    m.lock().unwrap_or_else(|e| e.into_inner())
}

/// The ledger's days as the scroll's [`Day`]s (the place is the ledger's, `None` for a day recorded before places).
#[must_use]
pub fn days_of(state: &PetState) -> Vec<Day> {
    state
        .book
        .marks()
        .map(|m| Day { day: m.day, size: m.size, who: m.who, part: m.part, place: m.place_index(), fest: None })
        .collect()
}

fn pack_canvas(canvas: &Canvas, words: &[u32]) -> Response {
    raw(canvas.width, canvas.height, words, canvas.to_rgba8())
}

/// A reply with a header and no pixels (nothing to draw).
fn pack_empty(words: &[u32]) -> Response {
    let mut out = Vec::with_capacity(HEADER_WORDS * 4);
    out.extend_from_slice(&0u32.to_le_bytes());
    out.extend_from_slice(&0u32.to_le_bytes());
    for i in 0..HEADER_WORDS - 2 {
        out.extend_from_slice(&words.get(i).copied().unwrap_or(0).to_le_bytes());
    }
    Response::new(out)
}

// ---- the scroll ------------------------------------------------------------------------------------------------------

#[derive(Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct ScrollAsk {
    pub lens: String,
    /// The window's width and the scroll's height, in the engine's points.
    pub width: f64,
    pub height: f64,
    pub dark: bool,
    pub today: u32,
}

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
pub struct DaySpan {
    pub day: u32,
    pub size: u8,
    pub who: u8,
    pub place: Option<u8>,
    /// Where the day is along the scroll (left, right); none for a rolled-up day.
    pub span: Option<(f64, f64)>,
}

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
pub struct ScrollView {
    pub total: f64,
    pub lead: (f64, f64),
    pub painting: (f64, f64),
    pub rolled: Option<(f64, f64)>,
    pub days_at: (f64, f64),
    pub tail: (f64, f64),
    pub top: f64,
    pub height: f64,
    pub col: f64,
    pub rolled_days: usize,
    pub days: Vec<DaySpan>,
}

fn lens_of(name: &str) -> Lens {
    match name {
        "month" => Lens::Month,
        "day" => Lens::Day,
        _ => Lens::Year,
    }
}

/// The view of a scroll as the page asked for it.
fn view_of(ask: &ScrollAsk) -> View {
    View { dark: ask.dark, skin: Skin::Glyph, ..View::new(lens_of(&ask.lens), ask.width, ask.height) }
}

pub fn open_scroll(slot: &mut Option<Scroll>, state: &PetState, ask: &ScrollAsk) -> ScrollView {
    let scroll = Scroll::new(&days_of(state), ask.today, view_of(ask));
    let geo = scroll.geometry();
    let days = scroll
        .days()
        .iter()
        .enumerate()
        .map(|(i, d)| DaySpan { day: d.day, size: d.size, who: d.who, place: d.place, span: scroll.day_span(i) })
        .collect();
    let view = ScrollView {
        total: geo.total,
        lead: geo.lead,
        painting: geo.painting,
        rolled: geo.rolled,
        days_at: geo.days,
        tail: geo.tail,
        top: geo.top,
        height: geo.height,
        col: geo.col,
        rolled_days: scroll.rolled_days(),
        days,
    };
    *slot = Some(scroll);
    view
}

#[tauri::command]
pub fn scroll_open(app: tauri::State<'_, crate::AppState>, ask: ScrollAsk) -> Result<ScrollView, String> {
    let reading = app.reading_for_glyph()?;
    Ok(open_scroll(&mut lock(&app.glyph.scroll), &reading.state, &ask))
}

/// A stretch of the scroll at `k`: header words `[x]`, the stretch's left edge in points as asked.
#[tauri::command]
pub async fn scroll_tile(app: tauri::State<'_, crate::AppState>, x: i32, w: u32, k: u32) -> Result<Response, String> {
    let t = Instant::now();
    let mut guard = lock(&app.glyph.scroll);
    let Some(scroll) = guard.as_mut() else { return Err("no scroll".to_owned()) };
    let (width, height, rgba) = scroll.tile_rgba(x, w, k);
    drop(guard);
    log_tile("tile", x, t);
    Ok(raw(width, height, &[], rgba))
}

/// The roller of one side (`left` / `right`), `wound` points of the scroll wound on it; empty when it is not there.
#[tauri::command]
pub async fn scroll_roller(app: tauri::State<'_, crate::AppState>, right: bool, wound: f64, k: u32) -> Result<Response, String> {
    let guard = lock(&app.glyph.scroll);
    let Some(scroll) = guard.as_ref() else { return Err("no scroll".to_owned()) };
    Ok(match scroll.roller(if right { Side::Right } else { Side::Left }, wound, k) {
        Some(cv) => pack_canvas(&cv, &[]),
        None => pack_empty(&[]),
    })
}

pub(crate) fn raw(width: u32, height: u32, words: &[u32], rgba: Vec<u8>) -> Response {
    let mut out = Vec::with_capacity(HEADER_WORDS * 4 + rgba.len());
    out.extend_from_slice(&width.to_le_bytes());
    out.extend_from_slice(&height.to_le_bytes());
    for i in 0..HEADER_WORDS - 2 {
        out.extend_from_slice(&words.get(i).copied().unwrap_or(0).to_le_bytes());
    }
    out.extend_from_slice(&rgba);
    Response::new(out)
}

/// 截一段: days `from..=to` as one picture.
#[tauri::command]
pub async fn scroll_share(app: tauri::State<'_, crate::AppState>, from: usize, to: usize, k: u32) -> Result<Response, String> {
    let guard = lock(&app.glyph.scroll);
    let Some(scroll) = guard.as_ref() else { return Err("no scroll".to_owned()) };
    Ok(pack_canvas(&scroll.share(from, to, k).canvas, &[]))
}

/// The name of the last place of a stretch of days (截一段's location for Steam, FINAL.md §6.4); empty when none of
/// its days has a known place.
#[tauri::command]
pub fn scroll_last_place(app: tauri::State<'_, crate::AppState>, from: usize, to: usize) -> String {
    let guard = lock(&app.glyph.scroll);
    let Some(scroll) = guard.as_ref() else { return String::new() };
    last_place_name(scroll.days(), from, to).to_owned()
}

/// The name of the last known place among days `from..=to` (either order).
#[must_use]
pub fn last_place_name(days: &[Day], from: usize, to: usize) -> &'static str {
    let (a, b) = (from.min(to), from.max(to).min(days.len().saturating_sub(1)));
    days.get(a..=b)
        .and_then(|run| run.iter().rev().find_map(|d| d.place))
        .and_then(|p| ALL.get(usize::from(p)))
        .map_or("", |s| s.name)
}

fn log_tile(what: &str, x: i32, since: Instant) {
    if std::env::var_os("MEOWPUUT_TILE_LOG").is_some() {
        eprintln!("glyph: {what} x={x} {:.1} ms", since.elapsed().as_secs_f64() * 1000.0);
    }
}

// ---- the lead -------------------------------------------------------------------------------------------------------------

/// The numbers the lead's pictures and words are made from.
#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
pub struct LeadInfo {
    pub characters: u64,
    /// The places come to (the one the cats are in included).
    pub stop: usize,
    /// How many times each of the twelve places was reached on the journey.
    pub visits: [u32; 12],
    pub places_met: usize,
    pub names: Vec<&'static str>,
    pub here: usize,
    /// Each cat's level (the height of its mountain) and its pets (the tally): `Snapshot::progress` and the contacts.
    pub mimimo: CatPair,
    pub momo: CatPair,
}

#[derive(Serialize)]
pub struct CatPair {
    pub level: u32,
    pub pets: u64,
}

#[must_use]
pub fn lead_info_of(state: &PetState) -> LeadInfo {
    let characters = state.snapshot.committed_graphemes;
    let mut journey = Journey::new();
    let places = journey::places(journey::distance_of(i64::try_from(characters).unwrap_or(i64::MAX)), &mut journey);
    let cat = |pet: Pet, pets: u64| CatPair { level: u32::from(state.snapshot.progress(pet).level), pets };
    LeadInfo {
        characters,
        stop: places.stop,
        visits: places.visits,
        places_met: places.visits.iter().filter(|&&v| v > 0).count(),
        names: ALL.iter().map(|s| s.name).collect(),
        here: places.here,
        mimimo: cat(Pet::Mimimo, state.snapshot.mimimo.pets),
        momo: cat(Pet::Momo, state.snapshot.momo.pets),
    }
}

#[tauri::command]
pub fn lead_info(app: tauri::State<'_, crate::AppState>) -> Result<LeadInfo, String> {
    Ok(lead_info_of(&app.reading_for_glyph()?.state))
}

/// 行旅's road: what the twelve lanterns and the board beside it say.
#[derive(Serialize, Debug, PartialEq, Eq)]
#[serde(rename_all = "camelCase")]
pub struct Road {
    pub names: Vec<&'static str>,
    /// The twelve places, nearest lantern first: the ones reached in the order they were first reached, then the ones
    /// still to come in the order the road comes to them.
    pub order: Vec<usize>,
    /// How many times each place was reached.
    pub visits: [u32; 12],
    pub here: usize,
    pub next: usize,
    /// Characters left to the next place.
    pub left: i64,
}

#[must_use]
pub fn road_of(characters: u64) -> Road {
    let distance = journey::distance_of(i64::try_from(characters).unwrap_or(i64::MAX));
    let mut journey = Journey::new();
    let places = journey::places(distance, &mut journey);
    let (n, from) = journey.at(distance);
    let here = journey.place_at(n);
    let mut order = Vec::with_capacity(ALL.len());
    for k in 0.. {
        if order.len() == ALL.len() {
            break;
        }
        let scene = journey.place_at(k).scene;
        if !order.contains(&scene) {
            order.push(scene);
        }
    }
    let per = journey::distance_of(1);
    Road {
        names: ALL.iter().map(|s| s.name).collect(),
        order,
        visits: places.visits,
        here: here.scene,
        next: journey.place_at(n + 1).scene,
        left: (from + i64::from(here.len) - distance + per - 1) / per,
    }
}

#[tauri::command]
pub fn road(app: tauri::State<'_, crate::AppState>) -> Result<Road, String> {
    Ok(road_of(app.reading_for_glyph()?.state.snapshot.committed_graphemes))
}

#[derive(Deserialize)]
pub struct VignetteAsk {
    pub place: usize,
    pub dark: bool,
    pub hour: f32,
    pub w: usize,
    pub h: usize,
}

/// The small picture of a place, the one the candidate window shows at its right end. One pixel is one point.
#[tauri::command]
pub fn place_picture(ask: VignetteAsk) -> Result<Response, String> {
    if ask.w == 0 || ask.w > 1024 || ask.h < 16 || ask.h > 1024 {
        return Err("no such size".to_owned());
    }
    let mut out = vec![0u32; ask.w * ask.h];
    vignette::draw(&Vignette { place: ask.place, dark: ask.dark, hour: ask.hour, time: 4.0, act: Act::Rest, age: 0.0 }, &mut out, ask.w, ask.h);
    Ok(raw(ask.w as u32, ask.h as u32, &[], out.iter().flat_map(|c| [(c >> 16) as u8, (c >> 8) as u8, *c as u8, 255]).collect()))
}

#[derive(Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct LeadAsk {
    /// `place`, `parts`, `bands`, `cats`.
    pub kind: String,
    pub w: u32,
    pub h: u32,
    pub index: usize,
    pub dark: bool,
    pub k: u32,
}

#[tauri::command]
pub async fn lead_picture(app: tauri::State<'_, crate::AppState>, ask: LeadAsk) -> Result<Response, String> {
    let state = app.reading_for_glyph()?.state;
    let k = ask.k.clamp(1, 8);
    let cv = match ask.kind.as_str() {
        "place" => {
            let info = lead_info_of(&state);
            let index = ask.index.min(ALL.len() - 1);
            lead::place(index, info.visits[index] > 0, ask.w, ask.h, ask.dark, k)
        }
        "parts" => lead::parts(&days_of(&state), ask.w, ask.dark, k),
        "bands" => lead::bands(&days_of(&state), ask.w, ask.dark, k),
        "cats" => {
            let info = lead_info_of(&state);
            lead::cats(CatStat { level: info.mimimo.level, pets: info.mimimo.pets }, CatStat { level: info.momo.level, pets: info.momo.pets }, ask.w, ask.dark, k)
        }
        other => return Err(format!("no lead picture {other}")),
    };
    Ok(pack_canvas(&cv, &[]))
}

// ---- the skin's colours, and photos in type ---------------------------------------------------------------------------------

/// 字景's paper tokens as `#RRGGBB`, the engine's own (`page::Tokens::glyph`), so the page and the picture are one paper.
#[derive(Serialize)]
pub struct GlyphTokens {
    pub paper: String,
    pub paper2: String,
    pub ink: String,
    pub mute: String,
    pub red: String,
}

#[must_use]
pub fn tokens_hex(dark: bool) -> GlyphTokens {
    let t = Tokens::glyph(dark);
    let hex = |c: u32| format!("#{:06X}", c & 0x00FF_FFFF);
    GlyphTokens { paper: hex(t.paper), paper2: hex(t.paper2), ink: hex(t.ink), mute: hex(t.mute), red: hex(t.red) }
}

#[tauri::command]
pub fn glyph_tokens() -> [GlyphTokens; 2] {
    [tokens_hex(false), tokens_hex(true)]
}

/// 生活照 in 字景: the photograph (`w × h` straight RGBA, the raw body, decoded by the page) set in type
/// (`page::photo_type`) at `out_w × out_h` points. Headers: `w`, `h`, `out-w`, `out-h`, `k`, `dark` (`1`/`0`).
#[tauri::command]
pub async fn photo_type(request: tauri::ipc::Request<'_>) -> Result<Response, String> {
    let tauri::ipc::InvokeBody::Raw(rgba) = request.body() else { return Err("expected the photograph's pixels".to_owned()) };
    let num = |name: &str| request.headers().get(name).and_then(|v| v.to_str().ok()).and_then(|v| v.parse::<u32>().ok()).ok_or_else(|| format!("no {name}"));
    let canvas = meowpuut_glyph::page::photo_type(rgba, num("w")?, num("h")?, num("out-w")?, num("out-h")?, num("k")?.clamp(1, 8), num("dark")? == 1);
    Ok(pack_canvas(&canvas, &[]))
}

// ---- the first run --------------------------------------------------------------------------------------------------------

fn os_of(windows: bool) -> board::Os {
    if windows {
        board::Os::Windows
    } else {
        board::Os::Mac
    }
}

#[derive(Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct GuideAsk {
    /// 0–6: the seven steps.
    pub step: usize,
    pub windows: bool,
    pub dark: bool,
    pub zhuyin: bool,
    /// Step 2: the keys pressed so far (`KeyboardEvent.code`).
    pub pressed: Vec<String>,
    pub k: u32,
}

/// A step's picture. Header words: `[boards]` then, for each board, four float bits `x y w h` in points.
#[tauri::command]
pub async fn guide_picture(ask: GuideAsk) -> Result<Response, String> {
    let step = *guide::Step::ALL.get(ask.step).ok_or("no such step")?;
    let os = if ask.windows { guide::Os::Windows } else { guide::Os::Mac };
    // The engine wants 'static key codes: the board owns them.
    let keys = Board::new(os_of(ask.windows), board::Ime::Pinyin, 44.0);
    let pressed = ask.pressed.iter().filter_map(|c| keys.keys().iter().map(|k| k.code).find(|k| k == c)).collect();
    let options = guide::Options { pressed, zhuyin: ask.zhuyin };
    let picture = guide::render_with(step, os, ask.dark, &guide::Copy::of(step, os), &options, ask.k.clamp(1, 8));
    let mut words = vec![picture.boards.len().min(3) as u32];
    for b in picture.boards.iter().take(3) {
        words.extend([b.0, b.1, b.2, b.3].map(|v| (v as f32).to_bits()));
    }
    Ok(pack_canvas(&picture.canvas, &words))
}

#[cfg(test)]
mod tests {
    use super::*;
    use meowpuut_pets::codec::Delta;

    fn state() -> PetState {
        let mut s = PetState { epoch: 1, ..PetState::default() };
        for (i, day) in (20_300u32..20_330).enumerate() {
            let place = if i < 5 { 0 } else { (i / 5) as u8 };
            s.apply_delta(&Delta { epoch: 1, graphemes: 400, day, day_graphemes: 400, who: 3, part: 0b10, place, ..Delta::default() });
        }
        s.snapshot.committed_graphemes = 60_000;
        s
    }

    fn ask(lens: &str) -> ScrollAsk {
        ScrollAsk {
            lens: lens.to_owned(),
            width: 1280.0,
            height: 600.0,
            dark: false,
            today: 20_329,
        }
    }

    #[test]
    fn ledger_places_reach_the_scroll_and_days_before_them_are_rolled_up() {
        let mut slot = None;
        let view = open_scroll(&mut slot, &state(), &ask("year"));
        assert_eq!(view.days.len(), 30);
        assert_eq!(view.days[0].place, None, "place 0 is 'none' in the delta: the day is rolled up");
        assert_eq!(view.days[29].place, Some(4), "the ledger stores index + 1");
        assert_eq!(view.rolled_days, 5);
        assert!(view.total > 1280.0 || view.total > view.painting.0 + view.painting.1 - 1.0);
        assert!(view.days[10].span.is_some() && view.days[0].span.is_none());
        assert_eq!(view.top, 0.0, "字景 is the whole page");
    }

    #[test]
    fn a_tile_is_straight_rgba_of_the_size_asked() {
        let mut slot = None;
        let _ = open_scroll(&mut slot, &state(), &ask("year"));
        let scroll = slot.as_mut().unwrap();
        let g = scroll.geometry();
        let (w, h, rgba) = scroll.tile_rgba(g.painting.0 as i32, 256, 2);
        assert_eq!((w, h), (512, g.height as u32 * 2));
        assert_eq!(rgba.len(), (w * h * 4) as usize);
        assert!(rgba.chunks(4).any(|p| p[3] == 255), "the painting is opaque where it is");
    }

    #[test]
    fn the_skin_tokens_are_the_pictures_colours_as_hex() {
        let [light, dark] = [tokens_hex(false), tokens_hex(true)];
        assert_eq!((light.paper.as_str(), light.red.as_str()), ("#ECE8DC", "#C4402A"));
        assert_eq!((dark.paper.as_str(), dark.ink.as_str()), ("#151413", "#E9E4D6"));
    }

    #[test]
    fn a_photograph_in_type_is_a_picture_of_the_size_asked_and_bad_input_is_paper() {
        let rgba: Vec<u8> = (0..32 * 24).flat_map(|i| [(i % 32 * 8) as u8, 90, 160, 255]).collect();
        let c = meowpuut_glyph::page::photo_type(&rgba, 32, 24, 120, 80, 2, false);
        assert_eq!((c.width, c.height), (240, 160));
        let paper = meowpuut_glyph::theme::Colors::of(false).paper;
        assert!(c.pixels.iter().any(|&p| p != paper), "a photograph leaves marks");
        let blank = meowpuut_glyph::page::photo_type(&[1, 2, 3], 32, 24, 120, 80, 2, false);
        assert!(blank.pixels.iter().all(|&p| p == paper));
    }

    #[test]
    fn the_last_place_of_a_stretch_names_the_share_for_steam() {
        let days = [
            Day { day: 1, place: Some(0), ..Day::default() },
            Day { day: 2, place: Some(8), ..Day::default() },
            Day { day: 3, place: None, ..Day::default() },
        ];
        assert_eq!(last_place_name(&days, 0, 1), ALL[8].name);
        assert_eq!(last_place_name(&days, 2, 0), ALL[8].name, "the last known one, either order");
        assert_eq!(last_place_name(&days, 2, 2), "", "no known place: no location");
        assert_eq!(last_place_name(&[], 0, 3), "");
    }

    #[test]
    fn the_lead_counts_come_from_the_journey_and_the_cats_rule() {
        let info = lead_info_of(&state());
        assert_eq!(info.characters, 60_000);
        assert!(info.stop > 100, "60,000 characters is a long road: {}", info.stop);
        assert_eq!(info.visits.iter().map(|&v| v as usize).sum::<usize>(), info.stop);
        let fresh = lead_info_of(&PetState::default());
        assert_eq!((fresh.stop, fresh.places_met, fresh.mimimo.level), (1, 1, 0));
        // 200 characters or 3 contacts make a level, as on the phones.
        assert_eq!(info.mimimo.level, 100, "60,000 characters is 300 levels, capped at the top");
    }

    #[test]
    fn the_road_lists_the_reached_places_first_and_counts_down_to_the_next() {
        let r = road_of(1_000);
        let mut sorted = r.order.clone();
        sorted.sort_unstable();
        assert_eq!(sorted, (0..ALL.len()).collect::<Vec<_>>());
        let met = r.visits.iter().filter(|&&v| v > 0).count();
        assert!(r.order.iter().enumerate().all(|(i, &p)| (r.visits[p] > 0) == (i < met)));
        assert!(r.left > 0);
        let there = road_of(1_000 + r.left as u64);
        assert_eq!(there.here, r.next);
        assert_eq!(road_of(999 + r.left as u64).here, r.here);
    }

    #[test]
    fn every_guide_step_draws_and_its_buttons_lie_inside_the_picture() {
        for (i, step) in guide::Step::ALL.iter().enumerate() {
            for windows in [false, true] {
                let os = if windows { guide::Os::Windows } else { guide::Os::Mac };
                let p = guide::render(*step, os, false, 1);
                assert_eq!((p.canvas.width, p.canvas.height), (guide::WIDTH, guide::HEIGHT), "step {i}");
                for b in &p.boards {
                    assert!(b.0 >= 0.0 && b.1 >= 0.0 && b.0 + b.2 <= f64::from(guide::WIDTH) && b.1 + b.3 <= f64::from(guide::HEIGHT), "step {i}: {b:?}");
                }
            }
        }
    }
}
