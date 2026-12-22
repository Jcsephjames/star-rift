#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.."

# Finder can launch Terminal without Homebrew on PATH.
export PATH="$PATH:/opt/homebrew/bin:/usr/local/bin"
if pkg-config --exists raylib 2>/dev/null; then
    include_dir=$(pkg-config --variable=includedir raylib)
    lib_dir=$(pkg-config --variable=libdir raylib)
elif prefix=$(brew --prefix raylib 2>/dev/null) && [[ -f "$prefix/include/raylib.h" ]]; then
    include_dir="$prefix/include"
    lib_dir="$prefix/lib"
else
    echo "The preview requires the same raylib installation as STAR RIFT." >&2
    exit 1
fi

build=$(mktemp -d "${TMPDIR:-/tmp}/star-rift-fusion.XXXXXXXX")
trap 'rm -f "$build/preview"; rmdir "$build"' EXIT
echo "Building the equipment fusion preview…"
clang++ -std=c++17 -O2 tools/fusion/main.cpp -Iheader/gameplay -Iheader/core -I"$include_dir" \
    -L"$lib_dir" -Wl,-rpath,"$lib_dir" -lraylib \
    -framework OpenGL -framework Cocoa -framework IOKit -framework CoreVideo \
    -framework CoreAudio -o "$build/preview"
"$build/preview" "$@"
