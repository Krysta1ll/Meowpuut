//! Skin packages (`.mpskinb`) the candidate window can wear: what is in `Skins/`, the small pictures of the closet and the
//! download from the update list ([`crate::updates`]). Core checks a package each time it is opened, here as in the input
//! method, so a file that does not hold is the same as none.

use crate::{files, glyph, updates};
use chrono::{Datelike, Local, Timelike};
use meowpuut_ffi::candidate_skin::{MPCandSkin, MPCandSkinColors, MPCandSkinLook, Plate, MP_CAND_SKIN_BLEED};
use serde::{Deserialize, Serialize};
use std::io;
use std::path::{Path, PathBuf};
use tauri::ipc::Response;

/// The folder in the app's data folder, for downloads, and in what is installed; the input methods look in both too.
pub const FOLDER: &str = "Skins";
pub const MAX_BYTES: u64 = 4 << 20;

/// Who opens a package: the input method of the same version, not this app.
const CLIENT: &str = if cfg!(windows) { "windows/0.9" } else { "macos/0.9" };

/// The shape of an id; it becomes part of a file name.
pub fn is_id(id: &str) -> bool {
    (1..=64).contains(&id.len()) && id.bytes().all(|b| b.is_ascii_lowercase() || b.is_ascii_digit() || b == b'_')
}

pub fn open(bytes: &[u8]) -> Option<MPCandSkin> {
    MPCandSkin::open(bytes, CLIENT)
}

pub struct Packs {
    /// Where downloads are kept.
    dir: PathBuf,
    /// The ones that came with the app.
    bundled: PathBuf,
}

/// `Skins/` in the app's resources: beside the program on Windows.
pub fn bundled() -> PathBuf {
    let program = std::env::current_exe().expect("a running program has a path");
    let folder = program.parent().expect("a program is in a folder");
    if cfg!(windows) { folder.join(FOLDER) } else { folder.join("../Resources").join(FOLDER) }
}

/// `<id>-<revision>-<first 16 of the SHA-256>.mpskinb`.
fn parts(file: &Path) -> Option<(String, u32)> {
    let mut name = file.file_name()?.to_str()?.strip_suffix(".mpskinb")?.split('-');
    let (id, revision) = (name.next()?, name.next()?.parse().ok()?);
    (is_id(id) && name.next().is_some() && name.next().is_none()).then(|| (id.to_owned(), revision))
}

impl Packs {
    pub fn new(data_dir: &Path, bundled: PathBuf) -> Self {
        Self { dir: data_dir.join(FOLDER), bundled }
    }

    /// Every package there is but for those `off`, the newest of each.
    fn newest(&self, off: &[String]) -> Vec<(String, u32, PathBuf)> {
        let mut all: Vec<_> = [&self.dir, &self.bundled].into_iter().flat_map(std::fs::read_dir).flatten().flatten().filter_map(|e| parts(&e.path()).map(|(id, rev)| (id, rev, e.path()))).collect();
        all.retain(|(id, rev, _)| !off.iter().any(|f| f == updates::PACKS || *f == updates::taken_back(id, *rev)));
        all.sort_by(|a, b| (&a.0, b.1).cmp(&(&b.0, a.1)));
        all.dedup_by(|b, a| a.0 == b.0);
        all
    }

    fn named(&self, id: &str, off: &[String]) -> Option<MPCandSkin> {
        let (.., file) = self.newest(off).into_iter().find(|p| p.0 == id)?;
        open(&files::read_limited(&file, MAX_BYTES).ok()?)
    }

    pub fn revision(&self, id: &str) -> Option<u32> {
        self.newest(&[]).into_iter().find(|p| p.0 == id).map(|p| p.1)
    }

    pub fn views(&self, off: &[String]) -> Vec<PackView> {
        let seen = self.newest(off).into_iter().filter_map(|(id, ..)| {
            let skin = self.named(&id, off)?;
            let [hant, hans, ..] = skin.names().map(str::to_owned);
            Some(PackView { id, name: [hant, hans], colors: skin.colors().map(Colors::from) })
        });
        seen.collect()
    }

    /// Keeps a package that was downloaded, if it opens, in place of the older ones of the same skin.
    pub fn keep(&self, id: &str, revision: u32, sha256: &str, bytes: &[u8]) -> io::Result<bool> {
        if !is_id(id) || open(bytes).is_none_or(|s| s.id() != (id, revision)) {
            return Ok(false);
        }
        std::fs::create_dir_all(&self.dir)?;
        files::replace(&self.dir.join(format!("{id}-{revision}-{}.mpskinb", &sha256[..16])), bytes)?;
        for old in std::fs::read_dir(&self.dir)?.flatten().map(|e| e.path()) {
            if parts(&old).is_some_and(|(i, r)| i == id && r < revision) {
                std::fs::remove_file(old)?;
            }
        }
        Ok(true)
    }
}

#[derive(Serialize)]
pub struct Colors {
    paper: String,
    edge: String,
    ink: String,
    mute: String,
    pill: [String; 2],
    on: String,
    accent: String,
}

impl From<MPCandSkinColors> for Colors {
    fn from(c: MPCandSkinColors) -> Self {
        let hex = |v: u32| format!("#{v:06X}");
        Self { paper: hex(c.paper), edge: hex(c.paper2), ink: hex(c.ink), mute: hex(c.ink_secondary), pill: c.pill.map(hex), on: hex(c.pill_text), accent: hex(c.accent) }
    }
}

#[derive(Serialize)]
pub struct PackView {
    id: String,
    /// 繁體中文, 简体中文.
    name: [String; 2],
    /// By day, by night.
    colors: [Colors; 2],
}

#[tauri::command]
pub fn skin_packs(state: tauri::State<'_, crate::AppState>) -> Vec<PackView> {
    state.packs.views(&state.updates.off())
}

#[derive(Deserialize)]
pub struct Ask {
    id: String,
    part: Part,
    w: f32,
    h: f32,
    dark: bool,
    scale: f32,
}

#[derive(Clone, Copy, Deserialize, PartialEq)]
#[serde(rename_all = "lowercase")]
enum Part {
    Row,
    Mark,
    Panel,
    Cats,
}

#[tauri::command]
pub async fn pack_picture(state: tauri::State<'_, crate::AppState>, ask: Ask) -> Result<Response, String> {
    picture(&state.packs, &ask, &state.updates.off())
}

/// One picture of the closet's candidate window. A plate goes `MP_CAND_SKIN_BLEED` past its `w` × `h` box on every side; for the
/// cats `h` is the row's height, and the header says where they go: their right edge from the row's, their top from its top.
pub fn picture(packs: &Packs, ask: &Ask, off: &[String]) -> Result<Response, String> {
    if !(1.0..=2000.0).contains(&ask.w) || !(1.0..=2000.0).contains(&ask.h) || !(0.5..=4.0).contains(&ask.scale) {
        return Err("no such size".to_owned());
    }
    let mut skin = packs.named(&ask.id, off).ok_or("no such skin")?;
    let now = Local::now();
    let look = MPCandSkinLook {
        dark: i32::from(ask.dark), hour: now.hour() as f32 + now.minute() as f32 / 60.0, year: now.year() as u32, month: now.month(), day: now.day(), scale: ask.scale,
    };
    let plate = match ask.part {
        Part::Cats => {
            let at = skin.cats(0, ask.h, look, 0.0).ok_or("no cats")?;
            return Ok(glyph::raw(skin.cat.width, skin.cat.height, &[at.right.to_bits(), at.top.to_bits()], straight(skin.cat.pixels.iter().copied())));
        }
        Part::Row => Plate::Bar,
        Part::Mark => Plate::Pill,
        Part::Panel => Plate::Panel,
    };
    let (p, stretches) = skin.plate(plate, ask.w, ask.h, look).ok_or("nothing drawn")?;
    let wanted = |side: f32, drawn: u32| if stretches { (((side + 2.0 * MP_CAND_SKIN_BLEED) * ask.scale).round() as u32).max(drawn) } else { drawn };
    let (w, h) = (wanted(ask.w, p.width), if plate == Plate::Panel { wanted(ask.h, p.height) } else { p.height });
    let pixels = (0..h).flat_map(|y| (0..w).map(move |x| (x, y))).map(|(x, y)| p.pixels[(from(y, h, p.height) * p.width + from(x, w, p.width)) as usize]);
    Ok(glyph::raw(w, h, &[], straight(pixels)))
}

/// The place in a picture `drawn` long that `at` of `long` shows: both ends as they are, the middle one for all between.
fn from(at: u32, long: u32, drawn: u32) -> u32 {
    let (middle, more) = (drawn / 2, long - drawn);
    if at <= middle { at } else { middle.max(at.saturating_sub(more)) }
}

/// Premultiplied 0xAARRGGBB to the straight RGBA of `ImageData`.
fn straight(pixels: impl Iterator<Item = u32>) -> Vec<u8> {
    pixels
        .flat_map(|c| {
            let a = c >> 24;
            let of = |shift: u32| ((c >> shift & 255) * 255 + a / 2).checked_div(a).unwrap_or(0).min(255) as u8;
            [of(16), of(8), of(0), a as u8]
        })
        .collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_highest_revision_of_each_skin() {
        let tmp = tempfile::tempdir().unwrap();
        let packs = Packs::new(tmp.path(), tmp.path().join("app"));
        std::fs::create_dir_all(&packs.dir).unwrap();
        for name in ["soft_gel-2-00.mpskinb", "soft_gel-10-00.mpskinb", "line-1-00.mpskinb", "line-x-00.mpskinb", "Line-3-00.mpskinb", "line-4.mpskinb", "line-5-00.zip"] {
            std::fs::write(packs.dir.join(name), b"x").unwrap();
        }
        let found: Vec<_> = packs.newest(&[]).into_iter().map(|(id, rev, _)| (id, rev)).collect();
        assert_eq!(found, [("line".to_owned(), 1), ("soft_gel".to_owned(), 10)]);
        let off = |features: &[&str]| packs.newest(&features.iter().map(|f| f.to_string()).collect::<Vec<_>>()).into_iter().map(|(id, rev, _)| (id, rev)).collect::<Vec<_>>();
        assert_eq!(off(&["skin/soft_gel@10", "skin/line@2"]), [("line".to_owned(), 1), ("soft_gel".to_owned(), 2)], "only that revision");
        assert_eq!(off(&["signed-skins"]), []);
        std::fs::create_dir_all(&packs.bundled).unwrap();
        for name in ["soft_gel-9-00.mpskinb", "line-2-00.mpskinb", "riso-1-00.mpskinb"] {
            std::fs::write(packs.bundled.join(name), b"x").unwrap();
        }
        assert_eq!(off(&[]), [("line".to_owned(), 2), ("riso".to_owned(), 1), ("soft_gel".to_owned(), 10)], "the newer of the download and the app's own");
        // None of them is a package.
        assert!(packs.views(&[]).is_empty());
        assert!(!packs.keep("line", 9, &"0".repeat(64), b"x").unwrap() && packs.revision("line") == Some(2));
    }

    #[cfg(feature = "test-skins")]
    #[test]
    fn a_download_takes_the_place_of_the_older_one() {
        let tmp = tempfile::tempdir().unwrap();
        let packs = Packs::new(tmp.path(), tmp.path().join("app"));
        let bytes = include_bytes!("../../../Engine/crates/meowpuut-ffi/tests/skin/soft_gel.mpskinb");
        std::fs::create_dir_all(&packs.dir).unwrap();
        std::fs::write(packs.dir.join("soft_gel-0-00.mpskinb"), b"x").unwrap();
        assert!(!packs.keep("soft_gel", 2, &"0".repeat(64), bytes).unwrap(), "not the revision inside");
        assert!(packs.keep("soft_gel", 1, &"0".repeat(64), bytes).unwrap());
        assert_eq!(std::fs::read_dir(&packs.dir).unwrap().count(), 1);
        assert_eq!(packs.views(&[])[0].name, ["軟膠", "软胶"]);
    }

    #[test]
    fn a_stretched_picture_keeps_its_ends() {
        assert_eq!((0..8).map(|x| from(x, 8, 5)).collect::<Vec<_>>(), [0, 1, 2, 2, 2, 2, 3, 4]);
    }
}
