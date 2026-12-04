#!/bin/bash
# Puts the Windows build of MAGE Omen into "dist/MAGE Omen". Runs on GitHub's Windows computers (git bash).
# Usage: packaging/package-windows.sh [build dir]
set -euo pipefail
BUILD="${1:-build}"
OUT="dist/MAGE Omen"
rm -rf "$OUT" && mkdir -p "$OUT"
app="$(find "$BUILD" -type f -name 'MAGE Omen.exe' -print -quit)"
plugin="$(find "$BUILD" -type d -name 'MAGE Omen.vst3' -print -quit)"
[[ -n "$app" && -n "$plugin" ]] || { echo "The app or the VST3 wasn't built." >&2; exit 1; }
cp "$app" "$OUT/"
cp -R "$plugin" "$OUT/"
cp "packaging/README-Windows.txt" "$OUT/README.txt"
test -f "$OUT/MAGE Omen.vst3/Contents/x86_64-win/MAGE Omen.vst3"
echo "Packed:"; find "$OUT" -type f
