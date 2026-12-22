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
    echo "Install raylib with Homebrew to run the flight crew preview." >&2
    exit 1
fi
app=build/arcade-preview/flight-crew
mkdir -p "$(dirname "$app")"
src=(tools/hangar/studies/crew.cpp src/gameplay/ship.cpp src/meta/unlocks.cpp)
if [[ ! -x "$app" || "concepts/crew-design/Try Flight Crew.command" -nt "$app" ||
      -n "$(find tools/hangar header tools/fusion/studio.hpp "${src[@]}" -type f -newer "$app" -print -quit)" ]]; then
    clang++ -std=c++17 -Wl,-dead_strip "${src[@]}" -Iheader/core -Iheader/gameplay \
        -Iheader/meta -Iheader/ui -I"$include_dir" -L"$lib_dir" -Wl,-rpath,"$lib_dir" -lraylib -o "$app"
fi
exec "$app" "$@"
