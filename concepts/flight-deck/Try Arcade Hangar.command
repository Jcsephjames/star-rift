#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.."
export PATH="$PATH:/opt/homebrew/bin:/usr/local/bin"
if pkg-config --exists raylib 2>/dev/null; then
    include_dir=$(pkg-config --variable=includedir raylib)
    lib_dir=$(pkg-config --variable=libdir raylib)
elif prefix=$(brew --prefix raylib 2>/dev/null) && [[ -f "$prefix/include/raylib.h" ]]; then
    include_dir="$prefix/include"
    lib_dir="$prefix/lib"
else
    echo "Install raylib with Homebrew to run the Arcade hangar." >&2
    exit 1
fi

# Keep this preview independent of the normal game executable.
build=build/hangar-preview
mkdir -p "$build"
sources=(tools/hangar/main.cpp src/core/{difficulty,globals,saveData,textures}.cpp
    src/gameplay/{background,game,player,ship}.cpp
    src/meta/{metaProgression,runHistory,runModifiers,unlocks}.cpp src/ui/{shipSelection,flightDeck,fusionDeck}.cpp)
if [[ ! -x "$build/game" || "concepts/flight-deck/Try Arcade Hangar.command" -nt "$build/game" ]] ||
    [[ -n "$(find "${sources[@]}" header tools/hangar tools/fusion/studio.hpp -type f -newer "$build/game" -print)" ]]; then
    echo "Building the Arcade hangar preview…"
    output=$(mktemp "$build/preview.XXXXXXXX")
    trap 'rm -f "$output"' EXIT
    clang++ -std=c++17 -Wl,-dead_strip "${sources[@]}" \
        -Iheader/gameplay -Iheader/core -Iheader/ui -Iheader/meta -I"$include_dir" \
        -L"$lib_dir" -Wl,-rpath,"$lib_dir" -lraylib -o "$output"
    mv -f "$output" "$build/game"
fi
exec "$build/game" "$@"
