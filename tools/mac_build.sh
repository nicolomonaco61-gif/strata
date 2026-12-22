#!/bin/bash
# STRATA - build and install on this Mac (no GitHub queue needed)
# usage:  curl -fsSL https://raw.githubusercontent.com/nicolomonaco61-gif/strata/main/tools/mac_build.sh | bash
set -e
say() { printf "\n\033[1;35m== %s\033[0m\n" "$1"; }

say "STRATA: compilazione sul tuo Mac"

# 1. Apple command line tools
if ! xcode-select -p >/dev/null 2>&1; then
  say "Mancano gli strumenti di Apple: si apre una finestra, premi 'Installa'."
  xcode-select --install >/dev/null 2>&1 || true
  echo "Quando l'installazione è finita, rilancia questo stesso comando."
  exit 0
fi

W="$HOME/STRATA-build"
mkdir -p "$W"
cd "$W"

# 2. CMake (local copy, nothing installed system-wide)
CMAKE="$(command -v cmake || true)"
if [ -z "$CMAKE" ] && [ -x "$W/cmake/CMake.app/Contents/bin/cmake" ]; then CMAKE="$W/cmake/CMake.app/Contents/bin/cmake"; fi
if [ -z "$CMAKE" ]; then
  say "Scarico CMake (serve solo la prima volta)"
  curl -fL --progress-bar -o cmake.tgz "https://github.com/Kitware/CMake/releases/download/v3.30.5/cmake-3.30.5-macos-universal.tar.gz"
  mkdir -p cmake && tar -xzf cmake.tgz -C cmake --strip-components=1 && rm cmake.tgz
  CMAKE="$W/cmake/CMake.app/Contents/bin/cmake"
fi

# 3. source code
say "Scarico il codice di STRATA"
if [ -d strata/.git ]; then
  git -C strata fetch -q --depth 1 origin main && git -C strata reset -q --hard origin/main
else
  git clone -q --depth 1 https://github.com/nicolomonaco61-gif/strata.git strata
fi
if [ ! -d strata/JUCE ]; then
  say "Scarico JUCE (serve solo la prima volta)"
  git -c advice.detachedHead=false clone -q --depth 1 --branch 8.0.4 https://github.com/juce-framework/JUCE.git strata/JUCE
fi
VERSION="$(cat strata/VERSION)"

# 4. build (native architecture = fastest)
say "Compilo STRATA $VERSION (la prima volta ci vogliono alcuni minuti)"
"$CMAKE" -S strata -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="$(uname -m)" >/dev/null
"$CMAKE" --build build --config Release --target STRATA_VST3 STRATA_AU -j"$(sysctl -n hw.ncpu)" 2>&1 | grep -E "error|Built target STRATA_(VST3|AU)" || true
ART="build/STRATA_artefacts/Release"
[ -d "$ART/VST3/STRATA.vst3" ] && [ -d "$ART/AU/STRATA.component" ] || { echo "Compilazione non riuscita: copia le righe qui sopra a Claude."; exit 1; }
codesign --force --deep --sign - "$ART/VST3/STRATA.vst3" >/dev/null 2>&1
codesign --force --deep --sign - "$ART/AU/STRATA.component" >/dev/null 2>&1

# 5. install (replaces any previous version)
say "Installo: ti chiede la password del Mac (mentre la scrivi non si vede niente, è normale)"
sudo rm -rf "/Library/Audio/Plug-Ins/VST3/STRATA.vst3" "/Library/Audio/Plug-Ins/Components/STRATA.component"
rm -rf "$HOME/Library/Audio/Plug-Ins/VST3/STRATA.vst3" "$HOME/Library/Audio/Plug-Ins/Components/STRATA.component"
sudo mkdir -p "/Library/Audio/Plug-Ins/VST3" "/Library/Audio/Plug-Ins/Components"
sudo cp -R "$ART/VST3/STRATA.vst3" "/Library/Audio/Plug-Ins/VST3/"
sudo cp -R "$ART/AU/STRATA.component" "/Library/Audio/Plug-Ins/Components/"
killall -9 AudioComponentRegistrar >/dev/null 2>&1 || true

say "FATTO: STRATA $VERSION installato. Chiudi FL Studio con Cmd+Q e riaprilo."
