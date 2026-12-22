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
    echo "The Open Deck preview needs raylib. Install it with brew install raylib." >&2
    exit 1
fi
app=build/hangar-preview/open-deck-interior
mkdir -p "$(dirname "$app")"
sources=(tools/hangar/studies/deckInterior.cpp src/core/{difficulty,globals,saveData,textures}.cpp
    src/gameplay/{background,game,player,ship,trapArt}.cpp
    src/meta/{cardDraft,metaProgression,runHistory,runModifiers,unlocks}.cpp src/ui/shipSelection.cpp)
if [[ ! -x "$app" || "$0" -nt "$app" ||
    -n "$(find "${sources[@]}" src/gameplay/arcadeFittings.cpp header tools/hangar tools/fusion/studio.hpp tools/cosmox -type f -newer "$app" -print -quit)" ]]; then
    echo "Building the Open Deck interior preview…"
    output=$(mktemp "$app.XXXXXXXX")
    trap 'rm -f "$output"' EXIT
    clang++ -std=c++17 -Wl,-dead_strip "${sources[@]}" \
        -Iheader/core -Iheader/meta -Iheader/ui -Iheader/gameplay -I"$include_dir" \
        -L"$lib_dir" -Wl,-rpath,"$lib_dir" -lraylib -o "$output"
    mv -f "$output" "$app"
fi
exec "$app" "$@"
