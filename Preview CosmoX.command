#!/bin/bash
set -eu
cd "$(dirname "$0")"
prefix="${RAYLIB_PREFIX:-/opt/homebrew/opt/raylib}"
if [[ ! -f "$prefix/include/raylib.h" ]]; then
    prefix="$(brew --prefix raylib)"
fi
mkdir -p build/cosmox
binary=build/cosmox/workshop
for source in tools/cosmox/* tools/hangar/*.hpp header/ui/fusion/*.hpp "Preview CosmoX.command" header/{gameplay,core,meta,ui}/*.hpp "$prefix/lib/libraylib.dylib"; do
    if [[ ! -x "$binary" || "$source" -nt "$binary" ]]; then
        echo "Building the CosmoX workshop..."
        scratch=$(mktemp build/cosmox/workshop.XXXXXX)
        trap 'rm -f "$scratch"' EXIT
        c++ -std=c++17 -O2 -Wall -Wextra -Wno-missing-field-initializers tools/cosmox/main.cpp -Iheader/gameplay -Iheader/meta -Iheader/core -Iheader/ui -I"$prefix/include" \
            -L"$prefix/lib" -Wl,-rpath,"$prefix/lib" -lraylib -o "$scratch"
        mv -f "$scratch" "$binary"
        trap - EXIT
        break
    fi
done
exec "$binary" "$@"
