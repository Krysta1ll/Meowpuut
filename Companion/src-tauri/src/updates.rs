//! The signed list of what is new (design-preview/skins-2027/自動更新.md, format 1; the phones read the same file). The
//! app asks for it while its window is open, at most once an hour, and says when there is a newer 喵撲. It installs
//! no program: the download page opens in the browser. New skin packages it downloads. The input method never goes online.

use crate::{files, packs::Packs, photos};
use ring::digest;
use ring::signature::{UnparsedPublicKey, ED25519};
use serde::{Deserialize, Serialize};
use std::io;
use std::path::{Path, PathBuf};
use std::sync::Mutex;

const FORMAT: u64 = 1;
const MAX_BYTES: u64 = 256 * 1024;
const HOST: &str = "https://dl.meowpuut.com/";
const LIST_URL: &str = "https://dl.meowpuut.com/updates-v1.json";
pub const DOWNLOAD_PAGE: &str = "https://meowpuut.com/#/download";
const EVERY_MS: i64 = 3_600_000;

/// This 喵撲's build, the number after 26A (build.rs reads it where the packages do).
pub const BUILD: &str = env!("MEOWPUUT_BUILD");

/// Debug builds trust the published test key of the shared cases; a release trusts `update-key.pub`, and without that
/// file it trusts nobody and never asks.
#[cfg(debug_assertions)]
const KEY: Option<[u8; 32]> = Some([
    0xb9, 0xf2, 0xb4, 0x2e, 0x8b, 0x89, 0xc3, 0xa0, 0xdb, 0xba, 0x12, 0xa0, 0x6b, 0xc2, 0x8c, 0xaa, 0x76, 0xdc, 0x0e, 0x72, 0x7d, 0xec, 0x06, 0x19, 0x68, 0xe4, 0xb8, 0x7c, 0xb8, 0x1a, 0x2b, 0xe2,
]);
#[cfg(not(debug_assertions))]
const KEY: Option<[u8; 32]> = include!(concat!(env!("OUT_DIR"), "/update_key.rs"));

/// Bullet lines in both Chinese scripts.
#[derive(Clone, Debug, PartialEq, Eq, Serialize, Deserialize)]
pub struct Notes {
    #[serde(rename(deserialize = "zh-Hant", serialize = "hant"))]
    hant: Vec<String>,
    #[serde(rename(deserialize = "zh-Hans", serialize = "hans"))]
    hans: Vec<String>,
}

#[derive(Clone, Debug, PartialEq, Eq, Serialize, Deserialize)]
pub struct Release {
    pub version: String,
    pub build: u32,
    pub notes: Notes,
}

#[derive(Deserialize)]
struct Android {
    url: String,
    sha256: String,
}

#[derive(Default, Deserialize)]
#[serde(default)]
struct Apps {
    macos: Option<Release>,
    windows: Option<Release>,
    android: Option<Android>,
}

/// A skin package. The list may hold other kinds of `packs` too; those are the phones'.
#[derive(Deserialize)]
#[serde(rename_all = "camelCase")]
struct Skin {
    id: String,
    rev: u32,
    url: String,
    size: u64,
    sha256: String,
    min_build: MinBuild,
    from: Option<String>,
    until: Option<String>,
}

/// A platform that is not named does not get the package.
#[derive(Deserialize)]
struct MinBuild {
    macos: Option<u32>,
    windows: Option<u32>,
}

impl Skin {
    fn holds(&self) -> bool {
        crate::packs::is_id(&self.id) && is_ours(&self.url, &self.sha256) && [&self.from, &self.until].into_iter().flatten().all(|t| time(t).is_some())
    }

    fn is_for(&self, windows: bool, build: u32, now_ms: i64) -> bool {
        let at = |t: &Option<String>| t.as_deref().and_then(time);
        (if windows { self.min_build.windows } else { self.min_build.macos }).is_some_and(|b| b <= build) && at(&self.from).is_none_or(|t| t <= now_ms) && at(&self.until).is_none_or(|t| now_ms < t)
    }
}

/// An emergency switch: `feature` is off in the builds from `min_build` to `max_build`. It can only send a feature back to
/// something this build already has; whatever the person set counts again when the switch is gone.
#[derive(Deserialize)]
#[serde(rename_all = "camelCase")]
struct Off {
    feature: String,
    platform: String,
    min_build: Option<u32>,
    max_build: Option<u32>,
}

/// Every skin package; without them 字景.
pub const PACKS: &str = "signed-skins";
/// 「回家」's flight in the candidate window; without it the same window with no picture.
const HOME_SCENE: &str = "home-scene";

/// One revision of one package, taken back.
pub fn taken_back(id: &str, revision: u32) -> String {
    format!("skin/{id}@{revision}")
}

impl Off {
    /// The names this platform has. The phones' others mean nothing here.
    fn is_known(&self) -> bool {
        let skin = self.feature.strip_prefix("skin/").and_then(|s| s.split_once('@'));
        [PACKS, HOME_SCENE].contains(&self.feature.as_str()) || skin.is_some_and(|(id, rev)| crate::packs::is_id(id) && rev.parse().is_ok_and(|r: u32| taken_back(id, r) == self.feature))
    }

    fn range(&self) -> (u32, u32) {
        (self.min_build.unwrap_or(0), self.max_build.unwrap_or(u32::MAX))
    }
}

/// Only the skins of `packs`; what another kind holds is not looked at.
fn skins<'de, D: serde::Deserializer<'de>>(from: D) -> Result<Vec<Skin>, D::Error> {
    let all = Vec::<serde_json::Value>::deserialize(from)?;
    all.into_iter().filter(|p| p["kind"] == "skin").map(|p| serde_json::from_value(p).map_err(serde::de::Error::custom)).collect()
}

#[derive(Deserialize)]
struct List {
    serial: u64,
    expires: String,
    rollout: u8,
    #[serde(default)]
    apps: Apps,
    #[serde(default, deserialize_with = "skins")]
    packs: Vec<Skin>,
    #[serde(default)]
    off: Vec<Off>,
}

impl List {
    fn off(&self, windows: bool) -> impl Iterator<Item = &Off> {
        let platform = if windows { "windows" } else { "macos" };
        self.off.iter().filter(move |o| o.platform == platform && o.is_known())
    }
}

/// Why a list is not used; the names are the shared cases'.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum Refusal {
    Signature,
    Format,
    Malformed,
    Expired,
    Rollback,
}

/// `2027-01-31T00:00:00Z`, the one spelling the format allows, in ms since 1970.
fn time(text: &str) -> Option<i64> {
    (text.len() == 20).then(|| chrono::NaiveDateTime::parse_from_str(text, "%Y-%m-%dT%H:%M:%SZ").ok())?.map(|t| t.and_utc().timestamp_millis())
}

fn is_ours(url: &str, sha256: &str) -> bool {
    let path = url.strip_prefix(HOST).unwrap_or_default();
    !path.is_empty() && !path.contains(['?', '#']) && sha256.len() == 64 && sha256.bytes().all(|b| matches!(b, b'0'..=b'9' | b'a'..=b'f'))
}

fn hex(bytes: &[u8]) -> String {
    bytes.iter().map(|b| format!("{b:02x}")).collect()
}

/// The signature over the exact bytes first; nothing is parsed before it holds.
fn open(bytes: &[u8], signature: &[u8], key: &[u8; 32], now_ms: i64, last_serial: u64) -> Result<List, Refusal> {
    UnparsedPublicKey::new(&ED25519, key).verify(bytes, signature).map_err(|_| Refusal::Signature)?;
    // The version alone first: a later format may change every other field.
    #[derive(Deserialize)]
    struct Version {
        format: u64,
    }
    let version: Version = serde_json::from_slice(bytes).map_err(|_| Refusal::Malformed)?;
    if version.format != FORMAT {
        return Err(Refusal::Format);
    }
    let list: List = serde_json::from_slice(bytes).map_err(|_| Refusal::Malformed)?;
    let expires = time(&list.expires).ok_or(Refusal::Malformed)?;
    // Another platform's entry is of no use here, but a list one platform refuses is refused by all.
    if list.rollout > 100 || !list.apps.android.as_ref().is_none_or(|a| is_ours(&a.url, &a.sha256)) || !list.packs.iter().all(Skin::holds) {
        return Err(Refusal::Malformed);
    }
    if expires <= now_ms {
        return Err(Refusal::Expired);
    }
    if list.serial < last_serial {
        return Err(Refusal::Rollback);
    }
    Ok(list)
}

/// The list and its signature; `Ok(None)`: no list is published.
type Fetched = Result<Option<(Vec<u8>, Vec<u8>)>, &'static str>;

/// `find` gives `Ok(None)` for a 404. Only the list's own means none is published; a list without its signature is a failure.
fn fetch(find: impl Fn(&str, u64) -> Result<Option<Vec<u8>>, &'static str>) -> Fetched {
    let Some(list) = find(LIST_URL, MAX_BYTES)? else { return Ok(None) };
    let signature = find(&format!("{LIST_URL}.sig"), 64)?.ok_or("no signature")?;
    Ok(Some((list, signature)))
}

#[derive(Clone, Debug, Default, Serialize, Deserialize)]
#[serde(rename_all = "camelCase", default)]
struct State {
    /// The newest list ever accepted.
    serial: u64,
    /// 0 to 99, drawn once on this computer and never sent: a list with a smaller `rollout` is not for it yet.
    draw: Option<u8>,
    checked_ms: i64,
    /// The last check did not get a list.
    failed: bool,
    /// The build whose news was shown.
    told: u32,
}

/// What the window shows.
#[derive(Clone, Debug, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct UpdatesView {
    /// This build can check at all.
    checks: bool,
    build: u32,
    checked_ms: i64,
    failed: bool,
    /// A newer 喵撲.
    newer: Option<Release>,
    /// What this build brought.
    this: Option<Notes>,
    /// It has not been shown since the update.
    fresh: bool,
    /// What is turned off from afar in this build.
    off: Vec<String>,
}

pub struct Updates {
    dir: PathBuf,
    windows: bool,
    lock: Mutex<()>,
}

impl Updates {
    pub fn new(data_dir: &Path, windows: bool) -> Self {
        Self { dir: data_dir.join("Updates"), windows, lock: Mutex::new(()) }
    }

    fn file(&self, name: &str) -> PathBuf {
        self.dir.join(name)
    }

    fn state(&self) -> State {
        std::fs::read(self.file("state.json")).ok().and_then(|b| serde_json::from_slice(&b).ok()).unwrap_or_default()
    }

    fn save(&self, state: &State) -> io::Result<()> {
        std::fs::create_dir_all(&self.dir)?;
        files::replace(&self.file("state.json"), &serde_json::to_vec(state)?)
    }

    /// The list on disk, checked again as if it had just come.
    fn kept(&self, now_ms: i64, serial: u64) -> Option<List> {
        let (bytes, signature) = (std::fs::read(self.file("list.json")).ok()?, std::fs::read(self.file("list.json.sig")).ok()?);
        open(&bytes, &signature, &KEY?, now_ms, serial).ok()
    }

    /// The switches of the last list that held, also after it expired and whatever its `rollout`; `None`: there was none yet.
    fn switches(&self) -> Option<List> {
        self.kept(0, self.state().serial)
    }

    /// What the input method keeps (`remoteOff` in docs/SETTINGS.md): `feature:min:max`. It compares its own build, so an
    /// update that mends a feature has it back before this app is opened.
    pub fn off_rules(&self) -> Option<Vec<String>> {
        let rule = |o: &Off| format!("{}:{}:{}", o.feature, o.range().0, o.range().1);
        Some(self.switches()?.off(self.windows).map(rule).collect())
    }

    /// What is off in this build.
    pub fn off(&self) -> Vec<String> {
        self.off_of(BUILD.parse().expect("build.rs wrote a number"))
    }

    fn off_of(&self, build: u32) -> Vec<String> {
        let off = |list: List| list.off(self.windows).filter(|o| (o.range().0..=o.range().1).contains(&build)).map(|o| o.feature.clone()).collect();
        self.switches().map(off).unwrap_or_default()
    }

    pub fn view(&self, now_ms: i64) -> UpdatesView {
        let build: u32 = BUILD.parse().expect("build.rs wrote a number");
        self.view_of(build, now_ms)
    }

    fn view_of(&self, build: u32, now_ms: i64) -> UpdatesView {
        let state = self.state();
        let (release, reached) = match self.kept(now_ms, state.serial) {
            Some(list) => (if self.windows { list.apps.windows } else { list.apps.macos }, state.draw.is_some_and(|d| d < list.rollout)),
            None => (None, false),
        };
        let this = release.as_ref().filter(|r| r.build == build).map(|r| r.notes.clone());
        UpdatesView {
            checks: KEY.is_some(),
            build,
            checked_ms: state.checked_ms,
            failed: state.failed,
            fresh: this.is_some() && state.told != 0 && state.told < build,
            this,
            newer: release.filter(|r| r.build > build && reached),
            off: self.off_of(build),
        }
    }

    /// Asks for the list when the last check is an hour old, or at once. Blocks on the network.
    pub fn check(&self, at_once: bool, now_ms: i64) -> io::Result<()> {
        let _one = self.lock.lock().unwrap_or_else(|e| e.into_inner());
        let checked = self.state().checked_ms;
        if KEY.is_none() || (!at_once && (checked..checked + EVERY_MS).contains(&now_ms)) {
            return Ok(());
        }
        self.take(fetch(|url, cap| photos::find(url, None, cap)), now_ms)
    }

    /// Keeps a list that holds; anything else leaves the last one in place.
    fn take(&self, got: Fetched, now_ms: i64) -> io::Result<()> {
        let mut state = self.state();
        state.checked_ms = now_ms;
        if state.draw.is_none() {
            let mut byte = [0u8; 2];
            getrandom::fill(&mut byte).map_err(|e| io::Error::other(e.to_string()))?;
            state.draw = Some((u16::from_le_bytes(byte) % 100) as u8);
        }
        std::fs::create_dir_all(&self.dir)?;
        let none_published = matches!(got, Ok(None));
        let got = got.ok().flatten();
        let list = got.as_ref().zip(KEY).and_then(|((bytes, signature), key)| open(bytes, signature, &key, now_ms, state.serial).ok());
        state.failed = list.is_none() && !none_published;
        if let Some((list, (bytes, signature))) = list.zip(got) {
            state.serial = list.serial;
            files::replace(&self.file("list.json"), &bytes)?;
            files::replace(&self.file("list.json.sig"), &signature)?;
        }
        self.save(&state)
    }

    /// Downloads the skins that are new or newer than those here, and gives the ids of the new ones. Blocks on the network.
    pub fn skins(&self, packs: &Packs, now_ms: i64) -> io::Result<Vec<String>> {
        self.skins_of(BUILD.parse().expect("build.rs wrote a number"), packs, now_ms, |url, size| photos::get(url, None, size))
    }

    fn skins_of(&self, build: u32, packs: &Packs, now_ms: i64, get: impl Fn(&str, u64) -> Option<Vec<u8>>) -> io::Result<Vec<String>> {
        let _one = self.lock.lock().unwrap_or_else(|e| e.into_inner());
        let state = self.state();
        let Some(list) = self.kept(now_ms, state.serial).filter(|l| state.draw.is_some_and(|d| d < l.rollout)) else { return Ok(Vec::new()) };
        let off = self.off_of(build);
        if off.iter().any(|f| f == PACKS) {
            return Ok(Vec::new());
        }
        let mut new = Vec::new();
        for skin in list.packs.iter().filter(|s| s.size <= crate::packs::MAX_BYTES && s.is_for(self.windows, build, now_ms)) {
            let here = packs.revision(&skin.id);
            if here.is_some_and(|r| r >= skin.rev) || off.contains(&taken_back(&skin.id, skin.rev)) {
                continue;
            }
            let bytes = get(&skin.url, skin.size).filter(|b| b.len() as u64 == skin.size && hex(digest::digest(&digest::SHA256, b).as_ref()) == skin.sha256);
            if bytes.is_some_and(|b| packs.keep(&skin.id, skin.rev, &skin.sha256, &b).is_ok_and(|kept| kept)) && here.is_none() {
                new.push(skin.id.clone());
            }
        }
        Ok(new)
    }

    /// The news of this build was shown; on the first run ever there is none to show.
    pub fn told(&self) -> io::Result<()> {
        let _one = self.lock.lock().unwrap_or_else(|e| e.into_inner());
        let mut state = self.state();
        state.told = BUILD.parse().expect("build.rs wrote a number");
        self.save(&state)
    }

    /// The first run remembers the build, so that only a later one counts as an update.
    pub fn first_run(&self) -> io::Result<()> {
        if self.state().told == 0 { self.told() } else { Ok(()) }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const CASES: &str = concat!(env!("CARGO_MANIFEST_DIR"), "/tests/update-list");

    #[derive(Deserialize)]
    #[serde(rename_all = "camelCase")]
    struct Case {
        name: String,
        last_serial: u64,
        now: String,
        expect: String,
    }
    #[derive(Deserialize)]
    struct Cases {
        cases: Vec<Case>,
    }

    fn signed(name: &str) -> (Vec<u8>, Vec<u8>) {
        let read = |end: &str| std::fs::read(format!("{CASES}/cases/{name}.json{end}")).unwrap();
        (read(""), read(".sig"))
    }

    #[test]
    fn the_cases_shared_with_the_phones() {
        let all: Cases = serde_json::from_slice(&std::fs::read(format!("{CASES}/cases.json")).unwrap()).unwrap();
        assert!(all.cases.len() >= 17);
        for case in all.cases {
            let (bytes, signature) = signed(&case.name);
            let result = match open(&bytes, &signature, &KEY.unwrap(), time(&case.now).unwrap(), case.last_serial) {
                Ok(_) => "accept".to_owned(),
                Err(why) => format!("{why:?}").to_lowercase(),
            };
            assert_eq!(result, case.expect, "{}", case.name);
        }
    }

    #[test]
    fn which_skins_are_for_this_computer() {
        let skin = |more: &str| serde_json::from_str::<Skin>(&format!(r#"{{"id":"soft_gel","rev":1,"url":"{HOST}a","size":1,"sha256":"{}","minBuild":{{"macos":38}}{more}}}"#, "0".repeat(64))).unwrap();
        let now = time("2026-12-20T00:00:00Z").unwrap();
        let mac = |more: &str, build| skin(more).is_for(false, build, now);
        assert!(mac("", 38) && !mac("", 37) && !skin("").is_for(true, 99, now));
        assert!(!mac(r#","from":"2026-12-20T00:00:01Z""#, 38) && mac(r#","from":"2026-12-20T00:00:00Z""#, 38));
        assert!(!mac(r#","until":"2026-12-20T00:00:00Z""#, 38));
        assert!(skin("").holds() && !skin(r#","until":"tomorrow""#).holds());
    }

    #[test]
    fn what_is_turned_off_from_afar() {
        let tmp = tempfile::tempdir().unwrap();
        let (windows, mac) = (Updates::new(tmp.path(), true), Updates::new(tmp.path(), false));
        let now = time("2026-12-20T00:00:00Z").unwrap();
        windows.take(Ok(Some(signed("bad-signature"))), now).unwrap();
        assert_eq!(windows.off_rules(), None, "nothing to hand on before the first list that holds");
        // At once, whatever the rollout; what this platform does not know is passed over.
        windows.take(Ok(Some(signed("off"))), now).unwrap();
        let rules = ["home-scene:4:5", "skin/soft_gel@1:0:4294967295"].map(str::to_owned).to_vec();
        assert_eq!(windows.off_rules(), Some(rules.clone()));
        assert_eq!((windows.off_of(5).len(), windows.off_of(6).len()), (2, 1));
        assert_eq!((mac.off_of(37), mac.off_of(38)), (vec!["signed-skins".to_owned(), "home-scene".to_owned()], vec!["home-scene".to_owned()]));
        // No network, a wrong signature, a wrong type and an expired list all leave it as it is.
        for got in [Err("no connection"), Ok(Some(signed("wrong-key"))), Ok(Some(signed("off-text")))] {
            windows.take(got, time("2027-03-01T00:00:00Z").unwrap()).unwrap();
            assert_eq!(windows.off_rules(), Some(rules.clone()));
        }
        // A newer list without them has them back.
        windows.take(Ok(Some(signed("off-none"))), now).unwrap();
        assert_eq!(windows.off_rules(), Some(vec![]));
    }

    #[test]
    fn no_list_published_is_not_a_failure() {
        let tmp = tempfile::tempdir().unwrap();
        let updates = Updates::new(tmp.path(), true);
        let now = time("2026-12-20T00:00:00Z").unwrap();
        updates.take(Ok(Some(signed("off"))), now).unwrap();
        let rules = updates.off_rules();
        let list = || Ok(Some(signed("off").0));
        let sig = |url: &str| url.ends_with(".sig");
        // What the server says, and whether the check failed.
        let answers: [(Fetched, bool); 4] = [
            (fetch(|_, _| Err("no connection")), true),
            (fetch(|_, _| Ok(None)), false),
            (fetch(|url, _| if sig(url) { Ok(None) } else { list() }), true),
            (fetch(|url, _| if sig(url) { Err("no connection") } else { list() }), true),
        ];
        for (at, (got, failed)) in (now + 1..).zip(answers) {
            updates.take(got, at).unwrap();
            let view = updates.view_of(4, now);
            assert_eq!((view.failed, view.checked_ms), (failed, at));
            assert_eq!(updates.off_rules(), rules, "the last list and its switches stay");
        }
    }

    #[test]
    fn a_list_that_fails_leaves_the_last_one() {
        let tmp = tempfile::tempdir().unwrap();
        let updates = Updates::new(tmp.path(), true);
        let now = time("2026-12-20T00:00:00Z").unwrap();
        updates.take(Ok(Some(signed("desktop"))), now).unwrap();
        let newer = |build| updates.view_of(build, now).newer.map(|r| r.build);
        assert_eq!((newer(4), newer(5), newer(6)), (Some(5), None, None));
        updates.take(Ok(Some(signed("bad-signature"))), now + 1).unwrap();
        assert_eq!(newer(4), Some(5));
        assert!(updates.view_of(4, now).failed);
        assert_eq!(updates.view_of(4, time("2027-02-01T00:00:00Z").unwrap()).newer, None, "expired");
        assert_eq!(updates.off_rules(), Some(vec![]));
        // After the update its notes are news once.
        updates.save(&State { told: 4, ..updates.state() }).unwrap();
        assert!(updates.view_of(5, now).fresh && !updates.view_of(4, now).fresh);
    }
}
