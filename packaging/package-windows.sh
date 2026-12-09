#!/bin/bash
# Puts the Windows build of the MAGE suite into "dist/MAGE for Windows". Runs on GitHub's Windows computers (git bash).
# Usage: packaging/package-windows.sh [build dir]
set -euo pipefail
BUILD="${1:-build}"
OUT="dist/MAGE for Windows"
rm -rf "$OUT" && mkdir -p "$OUT/VST3"
for NAME in "MAGE" "MAGE Spell" "MAGE Attuner" "MAGE Orb" "MAGE Omen" "MAGE Familiar" "MAGE Hex"; do
  # JUCE also makes Debug folders with nothing but an icon in them, so ask for Release.
  app="$(find "$BUILD" -type f -path "*/Release/Standalone/$NAME.exe" -print -quit)"
  plugin="$(find "$BUILD" -type d -path "*/Release/VST3/$NAME.vst3" -print -quit)"
  [[ -n "$app" && -n "$plugin" ]] || { echo "$NAME wasn't built." >&2; exit 1; }
  cp "$app" "$OUT/"
  cp -R "$plugin" "$OUT/VST3/"
  test -f "$OUT/VST3/$NAME.vst3/Contents/x86_64-win/$NAME.vst3"
done
cp "packaging/README-Windows.txt" "$OUT/README.txt"
echo "Packed:"; find "$OUT" -type f
