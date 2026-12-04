#!/bin/bash
# Packs the built MAGE suite into dist/MAGE-macOS.zip:
#   MAGE/<the apps>, MAGE/VST3/ and MAGE/AAX/ <the plugins>, the installer and README.
# Usage: packaging/package.sh [build dir]   (run from the repo root; default build dir: build)
set -euo pipefail

BUILD="${1:-build}"
OUT="dist/MAGE"
rm -rf dist && mkdir -p "$OUT/VST3" "$OUT/AAX"

find_bundle() {
  local name="$1"
  local found
  found="$(find "$BUILD" -type d -name "$name" -not -path "*/_deps/*" -print -quit)"
  if [[ -z "$found" ]]; then
    echo "$name was not produced. Bundles in $BUILD:" >&2
    find "$BUILD" -maxdepth 7 \( -name '*.app' -o -name '*.vst3' -o -name '*.aaxplugin' \) -not -path "*/_deps/*" -print >&2
    exit 1
  fi
  echo "$found"
}

add_bundle() {
  local source="$1" target="$2"
  ditto "$source" "$target"
  # Keep a valid signature as it is (the AAX plugins will carry Avid/PACE signing
  # once that's set up, and re-signing would strip it). Otherwise ad-hoc sign the
  # whole bundle so macOS sees a valid (if unidentified) signature instead of
  # reporting it as "damaged".
  if ! codesign --verify --deep --strict "$target" 2>/dev/null; then
    codesign --force --deep --sign - "$target"
  fi
  codesign --verify --deep --strict --verbose=2 "$target"
}

for NAME in "MAGE" "MAGE Spell" "MAGE Attuner" "MAGE Orb" "MAGE Omen" "MAGE Familiar" "MAGE Hex"; do
  add_bundle "$(find_bundle "$NAME.app")" "$OUT/$NAME.app"
  add_bundle "$(find_bundle "$NAME.vst3")" "$OUT/VST3/$NAME.vst3"
  add_bundle "$(find_bundle "$NAME.aaxplugin")" "$OUT/AAX/$NAME.aaxplugin"
done

ditto "packaging/Install MAGE.command" "$OUT/Install MAGE.command"
chmod +x "$OUT/Install MAGE.command"
ditto "packaging/README.txt" "$OUT/README.txt"

# One zip holding a "MAGE" folder.
(cd dist && ditto -c -k --sequesterRsrc --keepParent MAGE MAGE-macOS.zip)
echo "Packed dist/MAGE-macOS.zip"
