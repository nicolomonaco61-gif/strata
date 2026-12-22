#!/bin/bash
# Builds Briciola on this Mac and installs the VST3 for the current user. No Xcode, no password.
# Needs only Apple's Command Line Tools. Everything is built in ~/Briciola-build.
set -euo pipefail
main() {
  [ "$(uname)" = Darwin ] || { echo "Questo script va eseguito su un Mac."; exit 1; }
  if ! xcode-select -p >/dev/null 2>&1 || ! xcrun --find clang++ >/dev/null 2>&1; then
    xcode-select --install >/dev/null 2>&1 || true
    echo "Mancano gli strumenti di Apple. Nella finestra che si apre premi Installa,"
    echo "aspetta la fine e poi incolla di nuovo lo stesso comando."
    exit 1
  fi
  echo "macOS $(sw_vers -productVersion), $(uname -m), $(xcrun clang --version | head -1)"
  W="$HOME/Briciola-build"; mkdir -p "$W"; cd "$W"
  if [ ! -x cmake/CMake.app/Contents/bin/cmake ]; then
    echo "1/4 Scarico CMake"
    curl -fL# -o cmake.tgz https://github.com/Kitware/CMake/releases/download/v3.28.3/cmake-3.28.3-macos10.10-universal.tar.gz
    echo "5541339751cb96d1b03eb3244df7e750cd4e1dcb361ebbd68a179493dfccc5bf  cmake.tgz" | shasum -a 256 -c - >/dev/null
    mkdir -p cmake; tar xzf cmake.tgz -C cmake --strip-components 1
  fi
  echo "2/4 Scarico Briciola e JUCE"
  [ -d JUCE/.git ] || git clone -q --depth 1 --branch 8.0.4 https://github.com/juce-framework/JUCE.git JUCE
  if [ -d src/.git ]; then git -C src fetch -q --depth 1 origin briciola; git -C src reset -q --hard FETCH_HEAD
  else git clone -q --depth 1 --branch briciola https://github.com/nicolomonaco61-gif/strata.git src; fi
  echo "3/4 Compilo, ci vogliono alcuni minuti"
  C="$W/cmake/CMake.app/Contents/bin/cmake"; LOG="$W/log.txt"
  if ! { "$C" -S src -B build -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release -DJUCE_DIR="$W/JUCE" && "$C" --build build -j"$(sysctl -n hw.ncpu)" --target Briciola_VST3 engine_test; } >"$LOG" 2>&1; then
    grep -E "error|Error" "$LOG" | head -20 || true
    echo "La compilazione si e fermata. Mandami le righe qui sopra e il file $LOG"; exit 1
  fi
  ./build/engine_test | tail -1
  echo "4/4 Installo"
  D="$HOME/Library/Audio/Plug-Ins/VST3"; mkdir -p "$D"; rm -rf "$D/Briciola.vst3"
  cp -R build/Briciola_artefacts/Release/VST3/Briciola.vst3 "$D/"
  codesign --force --deep --sign - "$D/Briciola.vst3"
  echo "Fatto: Briciola $(cat src/VERSION) e installato. In FL Studio: Options, Manage plugins, Find installed plugins."
}
main "$@"
