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
    echo "Install raylib with Homebrew to run the Crew Hall preview."
    exit 1
fi

app=build/hangar-preview/crew-hall
mkdir -p "$(dirname "$app")"
sources=(tools/hangar/studies/hallway.cpp src/gameplay/ship.cpp src/meta/unlocks.cpp)
if [[ ! -x "$app" || "concepts/flight-deck/Try Crew Hall.command" -nt "$app" ||
      -n "$(find tools/hangar header tools/fusion/studio.hpp "${sources[@]}" -type f -newer "$app" -print -quit)" ]]; then
    clang++ -std=c++17 -Wl,-dead_strip "${sources[@]}" -Iheader/core -Iheader/gameplay \
        -Iheader/meta -Iheader/ui -I"$include_dir" -L"$lib_dir" -Wl,-rpath,"$lib_dir" -lraylib -o "$app"
fi
exec "$app" "$@"
