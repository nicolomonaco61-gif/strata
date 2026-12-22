#!/bin/bash
# Builds dist/STRATA-<version>.pkg from the build artefacts. Run from repo root.
set -euxo pipefail
VERSION=$(cat VERSION)
ART=build/STRATA_artefacts/Release
ROOT=pkgroot
rm -rf "$ROOT"; mkdir -p "$ROOT/Library/Audio/Plug-Ins/VST3" "$ROOT/Library/Audio/Plug-Ins/Components" dist
cp -R "$ART/VST3/STRATA.vst3" "$ROOT/Library/Audio/Plug-Ins/VST3/"
cp -R "$ART/AU/STRATA.component" "$ROOT/Library/Audio/Plug-Ins/Components/"
codesign --force --deep --sign - "$ROOT/Library/Audio/Plug-Ins/VST3/STRATA.vst3"
codesign --force --deep --sign - "$ROOT/Library/Audio/Plug-Ins/Components/STRATA.component"
lipo -info "$ROOT/Library/Audio/Plug-Ins/VST3/STRATA.vst3/Contents/MacOS/STRATA" || true
# never let the installer "relocate" the bundles: always overwrite the same files
pkgbuild --analyze --root "$ROOT" components.plist
python3 - <<'PY'
import plistlib
with open('components.plist','rb') as f: items = plistlib.load(f)
for it in items:
    it['BundleIsRelocatable'] = False
    it['BundleOverwriteAction'] = 'upgrade'
    it['BundleIsVersionChecked'] = False
with open('components.plist','wb') as f: plistlib.dump(items, f)
print(items)
PY
chmod +x packaging/scripts/postinstall packaging/scripts/preinstall
pkgbuild --root "$ROOT" --component-plist components.plist \
  --identifier com.strataaudio.strata.pkg --version "$VERSION" \
  --install-location / --scripts packaging/scripts STRATA-core.pkg
productbuild --distribution packaging/distribution.xml --package-path . \
  --resources packaging/resources "dist/STRATA-$VERSION.pkg"
ls -la dist
