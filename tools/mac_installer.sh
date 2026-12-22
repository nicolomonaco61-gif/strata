#!/bin/bash
# STRATA - make a universal installer (.pkg) on this Mac, saved on the Desktop
# usage:  curl -fsSL https://raw.githubusercontent.com/nicolomonaco61-gif/strata/main/tools/mac_installer.sh | bash
set -e
say() { printf "\n\033[1;35m== %s\033[0m\n" "$1"; }

say "STRATA: creo l'installer per Mac (Apple Silicon + Intel)"
if ! xcode-select -p >/dev/null 2>&1; then
  xcode-select --install >/dev/null 2>&1 || true
  echo "Installa gli strumenti di Apple dalla finestra che si è aperta, poi rilancia questo comando."
  exit 0
fi

W="$HOME/STRATA-build"
mkdir -p "$W"; cd "$W"
CMAKE="$(command -v cmake || true)"
[ -z "$CMAKE" ] && [ -x "$W/cmake/CMake.app/Contents/bin/cmake" ] && CMAKE="$W/cmake/CMake.app/Contents/bin/cmake"
if [ -z "$CMAKE" ]; then
  say "Scarico CMake"
  curl -fL --progress-bar -o cmake.tgz "https://github.com/Kitware/CMake/releases/download/v3.30.5/cmake-3.30.5-macos-universal.tar.gz"
  mkdir -p cmake && tar -xzf cmake.tgz -C cmake --strip-components=1 && rm cmake.tgz
  CMAKE="$W/cmake/CMake.app/Contents/bin/cmake"
fi

say "Aggiorno il codice"
if [ -d strata/.git ]; then
  git -C strata fetch -q --depth 1 origin main && git -C strata reset -q --hard origin/main
else
  git clone -q --depth 1 https://github.com/nicolomonaco61-gif/strata.git strata
fi
[ -d strata/JUCE ] || git -c advice.detachedHead=false clone -q --depth 1 --branch 8.0.4 https://github.com/juce-framework/JUCE.git strata/JUCE
cd strata
VERSION="$(cat VERSION)"

say "Compilo STRATA $VERSION per Apple Silicon e Intel (qualche minuto)"
"$CMAKE" -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 >/dev/null
"$CMAKE" --build build --config Release --target STRATA_VST3 STRATA_AU -j"$(sysctl -n hw.ncpu)" 2>&1 | grep -E "error|Built target STRATA_(VST3|AU)" || true

say "Creo l'installer"
bash packaging/make_pkg.sh >/tmp/strata-pkg.log 2>&1 || { tail -20 /tmp/strata-pkg.log; echo "Creazione installer non riuscita: copia le righe qui sopra a Claude."; exit 1; }
cd dist && rm -f "STRATA-$VERSION-Mac.zip" && zip -q -X "STRATA-$VERSION-Mac.zip" "STRATA-$VERSION.pkg"
cp "STRATA-$VERSION-Mac.zip" "$HOME/Desktop/"

say "FATTO: sulla Scrivania trovi STRATA-$VERSION-Mac.zip (installer per Mac, da mandare a chi vuoi)."
