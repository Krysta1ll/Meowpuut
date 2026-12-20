use std::path::{Path, PathBuf};

fn main() {
    steam_redistributable();
    build_number();
    update_key();
    tauri_build::build()
}

/// With the `steam` feature: steamworks-rs links `libsteam_api.dylib` / `steam_api64.dll` dynamically but does not put
/// it anywhere the binary can find it at run time (its install name is `@loader_path/libsteam_api.dylib`, so it must
/// sit next to the executable). This copies Valve's redistributable for the target
///
/// - next to the binary in `target/<profile>/` (so `cargo run` and `tauri dev` start), and
/// - into `steam-redist/` beside this file (git-ignored), where `tauri.steam-macos.conf.json` and
///   `tauri.steam-windows.conf.json` bundle it from: the Mac bundle's `Contents/MacOS/`, the Windows install folder.
///
/// The source is `STEAM_SDK_LOCATION` (the Steamworks SDK's `sdk/` folder, as steamworks-sys itself reads it; use the
/// SDK downloaded from partner.steamgames.com for release builds), otherwise the copy of SDK 1.64's redistributable
/// that ships inside the steamworks-sys crate in cargo's registry.
fn steam_redistributable() {
    println!("cargo:rerun-if-env-changed=STEAM_SDK_LOCATION");
    if std::env::var_os("CARGO_FEATURE_STEAM").is_none() {
        return;
    }
    let target = std::env::var("TARGET").unwrap_or_default();
    let (folder, file) = if target.contains("windows") {
        if target.contains("i686") {
            ("", "steam_api.dll")
        } else {
            ("win64", "steam_api64.dll")
        }
    } else if target.contains("darwin") {
        ("osx", "libsteam_api.dylib")
    } else {
        ("linux64", "libsteam_api.so")
    };
    let sdk_dirs: Vec<PathBuf> = match std::env::var_os("STEAM_SDK_LOCATION") {
        Some(sdk) => vec![PathBuf::from(sdk)],
        None => {
            let home = std::env::var_os("CARGO_HOME")
                .map(PathBuf::from)
                .or_else(|| std::env::var_os("HOME").or_else(|| std::env::var_os("USERPROFILE")).map(|h| PathBuf::from(h).join(".cargo")));
            let mut found = Vec::new();
            if let Some(Ok(registries)) = home.map(|h| std::fs::read_dir(h.join("registry").join("src"))) {
                for registry in registries.flatten() {
                    if let Ok(crates) = std::fs::read_dir(registry.path()) {
                        for c in crates.flatten() {
                            if c.file_name().to_string_lossy().starts_with("steamworks-sys-0.13.") {
                                found.push(c.path().join("lib").join("steam"));
                            }
                        }
                    }
                }
            }
            found.sort();
            found.reverse();
            found
        }
    };
    let Some(source) = sdk_dirs.iter().map(|d| d.join("redistributable_bin").join(folder).join(file)).find(|p| p.is_file()) else {
        println!("cargo:warning=steam: Valve's {file} not found; set STEAM_SDK_LOCATION to the Steamworks SDK's sdk/ folder");
        return;
    };
    println!("cargo:rerun-if-changed={}", source.display());
    let copy = |dir: &Path| {
        if std::fs::create_dir_all(dir).is_ok() {
            let _ = std::fs::copy(&source, dir.join(file));
        }
    };
    // OUT_DIR is target/<profile>/build/<crate>-<hash>/out: three levels up is the folder holding the binary.
    if let Some(profile_dir) = std::env::var_os("OUT_DIR").map(PathBuf::from).and_then(|o| o.ancestors().nth(3).map(Path::to_path_buf)) {
        copy(&profile_dir);
    }
    if let Some(manifest) = std::env::var_os("CARGO_MANIFEST_DIR") {
        copy(&PathBuf::from(manifest).join("steam-redist"));
    }
}

/// 喵撲's build number, from the one place each platform's package takes it.
fn build_number() {
    let windows = std::env::var("CARGO_CFG_TARGET_OS").as_deref() == Ok("windows");
    let (file, before) = if windows { ("../../scripts/package-windows.sh", "BUILD_ID=26A") } else { ("../../Resources/Info.plist", "<key>CFBundleVersion</key>\n\t<string>") };
    println!("cargo:rerun-if-changed={file}");
    let text = std::fs::read_to_string(file).unwrap_or_else(|e| panic!("{file}: {e}"));
    let digits: String = text.split_once(before).map(|(_, rest)| rest.chars().take_while(char::is_ascii_digit).collect()).unwrap_or_default();
    let build: u32 = digits.parse().unwrap_or_else(|_| panic!("{file}: no build number after {before:?}"));
    println!("cargo:rustc-env=MEOWPUUT_BUILD={build}");
}

/// `update-key.pub`: the owner's Ed25519 public key as one line of base64, the same file the phones have. Without it a
/// release never checks for updates. The test key is public, so a release must not trust it.
fn update_key() {
    const FILE: &str = "update-key.pub";
    const TEST: &str = "ufK0LouJw6DbuhKga8KMqnbcDnJ97AYZaOS4fLgaK+I=";
    println!("cargo:rerun-if-changed={FILE}");
    let key = match std::fs::read_to_string(FILE) {
        Ok(text) => {
            let text = text.trim();
            assert!(text != TEST, "{FILE} holds the public test key");
            let bytes = base64(text).filter(|b| b.len() == 32).unwrap_or_else(|| panic!("{FILE} is not 32 bytes in base64"));
            format!("Some({bytes:?})")
        }
        Err(e) if e.kind() == std::io::ErrorKind::NotFound => "None".to_owned(),
        Err(e) => panic!("{FILE}: {e}"),
    };
    let out = PathBuf::from(std::env::var_os("OUT_DIR").expect("cargo sets it"));
    std::fs::write(out.join("update_key.rs"), key).expect("OUT_DIR is writable");
}

fn base64(text: &str) -> Option<Vec<u8>> {
    const ALPHABET: &[u8] = b"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    let (mut out, mut held, mut bits) = (Vec::new(), 0u32, 0);
    for c in text.trim_end_matches('=').bytes() {
        held = held << 6 | ALPHABET.iter().position(|&a| a == c)? as u32;
        bits += 6;
        if bits >= 8 {
            bits -= 8;
            out.push((held >> bits) as u8);
        }
    }
    Some(out)
}
