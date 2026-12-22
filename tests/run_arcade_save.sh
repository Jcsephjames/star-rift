#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
prefix="${RAYLIB_PREFIX:-$(brew --prefix raylib)}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
strip=(-ffunction-sections -Wl,--gc-sections)
if [[ "$(uname -s)" == Darwin ]]; then strip=(-Wl,-dead_strip); fi
c++ -std=c++17 tests/arcadeSave_test.cpp "${strip[@]}" \
    src/core/{difficulty,globals,saveData,textures}.cpp src/gameplay/{background,game,player,ship}.cpp \
    src/meta/{metaProgression,runHistory,runModifiers,unlocks}.cpp src/ui/shipSelection.cpp \
    -Iheader/core -Iheader/ui -Iheader/gameplay -Iheader/meta \
    -I"$prefix/include" -L"$prefix/lib" -Wl,-rpath,"$prefix/lib" -lraylib -o "$work/save"
(cd "$work" && ./save)
