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
    echo "The hangar previews need raylib. Install it with brew install raylib." >&2
    exit 1
fi

app=build/arcade-preview/career-deck
mkdir -p "$(dirname "$app")"
sources=(tools/hangar/studies/careerDeck.cpp src/core/{difficulty,globals,saveData,textures}.cpp
    src/gameplay/{background,game,player,ship}.cpp
    src/meta/{metaProgression,runHistory,runModifiers,unlocks}.cpp src/ui/shipSelection.cpp)
if [[ ! -x "$app" || "concepts/flight-deck/Try Victory Row.command" -nt "$app" ||
      -n "$(find tools/hangar tools/fusion/studio.hpp tools/cosmox header "${sources[@]}" -type f -newer "$app" -print -quit)" ]]; then
    echo "Building Victory Row and Salvage Shift…"
    output=$(mktemp "$app.XXXXXXXX")
    trap 'rm -f "$output"' EXIT
    clang++ -std=c++17 -Wl,-dead_strip "${sources[@]}" \
        -Iheader/core -Iheader/meta -Iheader/ui -Iheader/gameplay -I"$include_dir" \
        -L"$lib_dir" -Wl,-rpath,"$lib_dir" -lraylib -o "$output"
    mv -f "$output" "$app"
fi
exec "$app" "$@"
