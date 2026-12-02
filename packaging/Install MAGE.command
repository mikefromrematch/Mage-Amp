#!/bin/bash
# Installs the MAGE suite on this Mac:
#   the apps         -> /Applications (or ~/Applications if that isn't writable)
#   the VST3 plugins -> ~/Library/Audio/Plug-Ins/VST3
#   the AAX plugins  -> /Library/Application Support/Avid/Audio/Plug-Ins (Pro Tools; asks
#                       for your Mac password, because that folder is shared by all users)
# and clears macOS's download quarantine so the apps open and your DAW loads the plugins.
# Running it again replaces the installed copies with the ones next to this script.
set -euo pipefail

cd "$(dirname "$0")"

APPS_DIR="${MAGE_APPS_DIR:-/Applications}"
if [[ ! -w "$APPS_DIR" ]]; then
  APPS_DIR="$HOME/Applications"
fi
VST3_DIR="${MAGE_VST3_DIR:-$HOME/Library/Audio/Plug-Ins/VST3}"
AAX_DIR="${MAGE_AAX_DIR:-/Library/Application Support/Avid/Audio/Plug-Ins}"
mkdir -p "$APPS_DIR" "$VST3_DIR"

LSREGISTER=/System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/Support/lsregister

# install_bundle <bundle> <folder> [command prefix, e.g. sudo]
install_bundle() {
  local source="$1" target_dir="$2"
  local -a run=( "${@:3}" )
  local name
  name="$(basename "$source")"
  ${run[@]+"${run[@]}"} rm -rf "$target_dir/$name"
  ${run[@]+"${run[@]}"} ditto "$source" "$target_dir/$name"
  ${run[@]+"${run[@]}"} xattr -dr com.apple.quarantine "$target_dir/$name" 2>/dev/null || true
  # ditto keeps the bundle's old date, and Finder / the Dock key their saved icons on
  # it, so an updated app could keep showing its previous icon. Stamp it as new.
  ${run[@]+"${run[@]}"} touch "$target_dir/$name"
  if [[ "$name" == *.app ]]; then
    "$LSREGISTER" -f "$target_dir/$name" 2>/dev/null || true
  fi
  echo "  $name  ->  $target_dir"
}

shopt -s nullglob
apps=( *.app )
plugins=( VST3/*.vst3 )
aax=( AAX/*.aaxplugin )
if (( ${#apps[@]} == 0 && ${#plugins[@]} == 0 && ${#aax[@]} == 0 )); then
  echo "Nothing to install: put this script next to the MAGE apps and the VST3 / AAX folders."
  exit 1
fi

echo "Installing MAGE..."
for app in "${apps[@]}"; do
  install_bundle "$app" "$APPS_DIR"
done
for plugin in "${plugins[@]}"; do
  install_bundle "$plugin" "$VST3_DIR"
done

if (( ${#aax[@]} > 0 )); then
  if [[ ! -d "$AAX_DIR" ]]; then
    echo "  (Pro Tools isn't installed on this Mac, so the AAX plugins were skipped.)"
  else
    prefix=()
    if [[ ! -w "$AAX_DIR" ]]; then
      echo
      echo "Pro Tools plugins go in a folder shared by all users."
      echo "Type your Mac password if asked (nothing shows while you type), then press Return."
      prefix=( sudo )
    fi
    for plugin in "${aax[@]}"; do
      install_bundle "$plugin" "$AAX_DIR" ${prefix[@]+"${prefix[@]}"}
    done
  fi
fi

echo
echo "Done. Rescan plug-ins in your DAW (or restart it) to see the VST3s."
echo "The first time you open each app, allow microphone / audio input access when macOS asks."
