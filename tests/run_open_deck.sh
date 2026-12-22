#!/usr/bin/env bash
# Requires the desktop window server and OpenGL, but never opens a visible window.
set -euo pipefail
cd "$(dirname "$0")/.."
prefix="${RAYLIB_PREFIX:-$(brew --prefix raylib)}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
ln -s "$PWD/assets" "$work/assets"
ln -s "$PWD/texture" "$work/texture"
touch "$work/.open-deck-test"
strip=(-ffunction-sections -Wl,--gc-sections)
if [[ "$(uname -s)" == Darwin ]]; then strip=(-Wl,-dead_strip); fi
c++ -std=c++17 tests/openDeck_test.cpp "${strip[@]}" \
    src/core/{difficulty,globals,saveData,textures,audio,score}.cpp \
    src/gameplay/{asteroids,background,game,player,salvageRush,ship}.cpp \
    src/meta/{metaProgression,runHistory,runModifiers,unlocks}.cpp \
    src/ui/{shipSelection,flightDeck,fusionDeck,arcadeHangar,cosmoXScreen}.cpp \
    -Iheader/core -Iheader/ui -Iheader/gameplay -Iheader/meta \
    -I"$prefix/include" -L"$prefix/lib" -Wl,-rpath,"$prefix/lib" -lraylib -o "$work/verify"
(cd "$work" && ./verify)
