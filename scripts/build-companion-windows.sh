#!/bin/bash
# Builds the desktop App for Windows on a machine without Windows, without Steam:
#
#   MINGW_BIN=/path/to/llvm-mingw/bin bash scripts/build-companion-windows.sh
#
#   .build/companion-windows/{x64,arm64}/meowpuut-companion.exe, WebView2Loader.dll and libunwind.dll
#
# scripts/package-windows.sh puts them into the packages.
set -euo pipefail
cd "$(dirname "$0")/.."
ROOT="$PWD"
: "${MINGW_BIN:?set MINGW_BIN to the bin directory of llvm-mingw}"
export PATH="$MINGW_BIN:$HOME/.cargo/bin:$PATH"
# Its own folders, so that it can run beside the Mac build.
export CARGO_TARGET_DIR="$ROOT/.build/companion-win-target"
cd Companion
npx vite build --outDir "$ROOT/.build/companion-dist-win" --emptyOutDir
for ARCH in x64 arm64; do
  case "$ARCH" in x64) CPU=x86_64 ;; arm64) CPU=aarch64 ;; esac
  TARGET="$CPU-pc-windows-gnullvm"
  npm run tauri build -- --target "$TARGET" --no-bundle \
    --config "{\"build\":{\"beforeBuildCommand\":\"\",\"frontendDist\":\"$ROOT/.build/companion-dist-win\"}}"
  OUT="$ROOT/.build/companion-windows/$ARCH"
  mkdir -p "$OUT"
  cp "$CARGO_TARGET_DIR/$TARGET/release/meowpuut-companion.exe" "$CARGO_TARGET_DIR/$TARGET/release/WebView2Loader.dll" \
    "$MINGW_BIN/../$CPU-w64-mingw32/bin/libunwind.dll" "$OUT/"
done
