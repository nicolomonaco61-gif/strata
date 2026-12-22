#!/bin/bash
# Builds dist/Briciola-<version>.pkg. Run from the repo root after the build.
set -euxo pipefail
VERSION=$(cat VERSION); ART=build/Briciola_artefacts/Release; ROOT=pkgroot; LIB="$ROOT/Library/Audio/Plug-Ins"
rm -rf "$ROOT"; mkdir -p "$LIB/VST3" "$LIB/Components" dist
cp -R "$ART/VST3/Briciola.vst3" "$LIB/VST3/"; cp -R "$ART/AU/Briciola.component" "$LIB/Components/"
codesign --force --deep --sign - "$LIB/VST3/Briciola.vst3"; codesign --force --deep --sign - "$LIB/Components/Briciola.component"
lipo -info "$LIB/VST3/Briciola.vst3/Contents/MacOS/Briciola"
pkgbuild --analyze --root "$ROOT" components.plist
python3 - <<'PY'
import plistlib
items = plistlib.load(open('components.plist','rb'))
for it in items: it.update(BundleIsRelocatable=False, BundleOverwriteAction='upgrade', BundleIsVersionChecked=False)
plistlib.dump(items, open('components.plist','wb'))
PY
chmod +x packaging/scripts/postinstall
pkgbuild --root "$ROOT" --component-plist components.plist --identifier com.nicolomonaco.briciola.pkg --version "$VERSION" --install-location / --scripts packaging/scripts "dist/Briciola-$VERSION.pkg"
