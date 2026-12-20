#!/bin/bash
# Smoke check of the Windows candidate window in a Parallels Desktop virtual machine that already has Windows.
# Downloads nothing and changes no licence or account.
#
#   bash scripts/windows-parallels.sh media          the disc image to run by hand: open it in Windows, start smoke.cmd
#   bash scripts/windows-parallels.sh run [<vm>]     attach the disc, run it through prlctl, fetch pictures and report
#
# Needs .build/windows-check/mingw (scripts/build-windows-check.sh). prlctl exec is not in every Parallels edition;
# without it `run` says so and leaves the disc attached. Results: .build/windows-parallels/results.
set -euo pipefail
cd "$(dirname "$0")/.."
BUILT=.build/windows-check/mingw
LEX="${MEOWPUUT_LEXICON_DIR:-.build/macos-lexicon}"
OUT="$PWD/.build/windows-parallels"
ISO="$OUT/meowpuut-smoke.iso"

media() {
  local stage="$OUT/disc"
  mkdir -p "$stage/preview/lexicon"
  cp "$BUILT"/MeowpuutCandidatePreview.exe "$BUILT"/meowpuut_layout_test.exe "$stage/preview/"
  cp -R "$BUILT/Assets" "$stage/preview/"
  cp "$LEX"/check-sources/native-{pinyin,zhuyin}.tsv "$LEX/native-japanese.tsv" "$stage/preview/lexicon/"
  # Windows PowerShell 5 reads a script without a byte order mark in the ANSI code page.
  { printf '\xef\xbb\xbf'; cat scripts/windows-vm/smoke.ps1; } > "$stage/smoke.ps1"
  printf '@powershell -NoProfile -ExecutionPolicy Bypass -File "%%~dp0smoke.ps1"\r\n@pause\r\n' > "$stage/smoke.cmd"
  hdiutil makehybrid -quiet -ov -iso -joliet -default-volume-name MEOWSMOKE -o "$ISO" "$stage"
  echo "$ISO"
}

by_hand() {
  echo "$1" >&2
  echo "Open the MEOWSMOKE disc in Windows and start smoke.cmd; the results are in Documents\\Meowpuut-Smoke." >&2
  exit 2
}

run() {
  local vm="${1:-}" status=0
  [ -n "$vm" ] || vm=$(prlctl list -a -o name -H | head -1)
  [ -n "$vm" ] || { echo "error: Parallels has no virtual machine" >&2; exit 1; }
  prlctl list -i "$vm" | grep -q "State: running" || { echo "error: $vm is not running" >&2; exit 1; }
  media
  prlctl set "$vm" --device-set cdrom0 --image "$ISO" --connect
  prlctl exec "$vm" --current-user cmd /c ver || by_hand "prlctl exec does not work here (edition, trial or Parallels Tools)."
  prlctl exec "$vm" --current-user powershell -NoProfile -ExecutionPolicy Bypass -Command \
    '& ((Get-Volume -FileSystemLabel MEOWSMOKE).DriveLetter + ":\smoke.ps1"); exit $LASTEXITCODE' || status=$?
  [ "$status" -ne 3 ] || by_hand "prlctl exec runs outside the signed-in desktop."
  mkdir -p "$OUT/results"
  prlctl exec "$vm" --current-user powershell -NoProfile -Command \
    '$d = [Environment]::GetFolderPath("MyDocuments") + "\Meowpuut-Smoke"; Compress-Archive "$d\*" "$env:TEMP\meow.zip" -Force; [Convert]::ToBase64String([IO.File]::ReadAllBytes("$env:TEMP\meow.zip"))' \
    | tr -d '\r\n ' | base64 -D > "$OUT/results.zip"
  unzip -qo "$OUT/results.zip" -d "$OUT/results"
  echo "$OUT/results"
  return "$status"
}

case "${1:-}" in
  media) media ;;
  run) run "${2:-}" ;;
  *) sed -n '2,10p' "$0"; exit 1 ;;
esac
