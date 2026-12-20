#!/bin/bash
# The download of the desktop App (Meowpuut Companion) for people without Steam:
#   .build/releases/Meowpuut-Companion-<build>-universal.dmg
# The App carries Meowpuut Desk.app, which it starts when the cats go out. The input method is not in it: no page of the
# App installs one (the Steam version's scripts/package-steam-macos.sh does carry it), so it comes from the .pkg or .dmg.
#
#   DMG_PYTHON=.build/dmg-tools/bin/python bash scripts/package-companion-macos.sh
#
# Run scripts/build-desk.sh first.
# Not signed with a Developer ID (docs/INSTALL.md); signed ad hoc as a whole, or macOS calls a download damaged.
set -euo pipefail
cd "$(dirname "$0")/.."
: "${DMG_PYTHON:?set DMG_PYTHON to a Python with dmgbuild}"
DESK="$PWD/.build/desk/Meowpuut Desk.app"
BUILD=$(/usr/libexec/PlistBuddy -c 'Print :CFBundleVersion' Resources/Info.plist)
LABEL="$(printf 'Sill-26A%03d' "$BUILD")${MEOWPUUT_DEV_PACKAGE:+-dev}"
codesign --verify --strict "$DESK"

(cd Companion && npm run tauri build -- --target universal-apple-darwin --bundles app --config '{"productName":"Meowpuut Companion"}')

STAGE="$PWD/.build/companion-mac"
APP="$STAGE/Meowpuut Companion.app"
rm -rf "$STAGE"
mkdir -p "$STAGE"
ditto --noextattr --norsrc "Companion/src-tauri/target/universal-apple-darwin/release/bundle/macos/Meowpuut Companion.app" "$APP"
ditto --noextattr --norsrc "$DESK" "$APP/Contents/Resources/Meowpuut Desk.app"
python3 scripts/skins.py copy "$APP/Contents/Resources"
[ -n "${MEOWPUUT_DEV_PACKAGE:-}" ] || python3 scripts/skins.py check "$APP/Contents/Resources"
codesign --force --sign - --entitlements Companion/src-tauri/Entitlements.plist "$APP"
codesign --verify --strict --deep "$APP"

OUT="$PWD/.build/releases"
mkdir -p "$OUT"
"$DMG_PYTHON" - "$APP" "$OUT/Meowpuut-Companion-$LABEL-universal.dmg" <<'PY'
import sys
import dmgbuild
app, dmg = sys.argv[1:]
dmgbuild.build_dmg(dmg, '喵撲 Meowpuut', settings={
    'files': [app], 'symlinks': {'應用程式': '/Applications'}, 'format': 'UDZO', 'default_view': 'icon-view',
    'window_rect': ((160, 120), (640, 400)), 'icon_size': 96, 'text_size': 13,
    'icon_locations': {'Meowpuut Companion.app': (170, 180), '應用程式': (470, 180)},
})
PY
(cd "$OUT" && shasum -a 256 "Meowpuut-Companion-$LABEL-universal.dmg")
