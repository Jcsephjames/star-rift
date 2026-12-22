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
    echo "Install raylib with Homebrew to run the hangar studies."
    exit 1
fi

# This preview only needs the game art and drawing helpers. It has no save code.
app=build/hangar-preview/extensions
mkdir -p "$(dirname "$app")"
if [[ ! -x "$app" || "$0" -nt "$app" || -n "$(find tools/hangar header -type f -newer "$app" -print -quit)" ]]; then
    clang++ -std=c++17 tools/hangar/studies/extensions.cpp -Iheader/core -Iheader/gameplay \
       -Iheader/meta -Iheader/ui -I"$include_dir" -L"$lib_dir" -Wl,-rpath,"$lib_dir" -lraylib -o "$app"
fi
exec "$app" "$@"
