#!/bin/bash
# Puts the Windows build of MAGE Omen into "dist/MAGE Omen". Runs on GitHub's Windows computers (git bash).
# Usage: packaging/package-windows.sh [build dir]
set -euo pipefail
BUILD="${1:-build}"
OUT="dist/MAGE Omen"
rm -rf "$OUT" && mkdir -p "$OUT"
# JUCE also makes a Debug folder with nothing but an icon in it, so ask for Release.
app="$(find "$BUILD" -type f -path '*/Release/Standalone/MAGE Omen.exe' -print -quit)"
plugin="$(find "$BUILD" -type d -path '*/Release/VST3/MAGE Omen.vst3' -print -quit)"
[[ -n "$app" && -n "$plugin" ]] || { echo "The app or the VST3 wasn't built." >&2; exit 1; }
cp "$app" "$OUT/"
cp -R "$plugin" "$OUT/"
cp "packaging/README-Windows.txt" "$OUT/README.txt"
test -f "$OUT/MAGE Omen.vst3/Contents/x86_64-win/MAGE Omen.vst3"
echo "Packed:"; find "$OUT" -type f
