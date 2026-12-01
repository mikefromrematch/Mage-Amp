#!/bin/sh
# Re-signs (ad hoc) each bundle given whose signature no longer verifies.
# Run by the sign_bundles build target; see CMakeLists.txt.
status=0
for bundle in "$@"; do
  [ -e "$bundle" ] || continue
  if ! codesign --verify --deep --strict "$bundle" 2>/dev/null; then
    echo "re-signing $bundle"
    codesign --force --deep --sign - "$bundle" && codesign --verify --deep --strict "$bundle" || status=1
  fi
done
exit $status
