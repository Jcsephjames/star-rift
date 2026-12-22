#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ -n "${RAYLIB_PREFIX:-}" ]]; then
    prefix="$RAYLIB_PREFIX"
elif command -v brew >/dev/null; then
    prefix="$(brew --prefix raylib)"
else
    prefix="$(pkg-config --variable=prefix raylib)"
fi
binary="$(mktemp /tmp/star-rift-music.XXXXXX)"
trap 'rm -f "$binary"' EXIT
c++ -std=c++17 -O2 -Wall -Wextra -Wno-missing-field-initializers tests/riftMusic_test.cpp src/core/score.cpp \
    -Iheader/core -Iheader/ui -Iheader/gameplay -Iheader/meta \
    -isystem "$prefix/include" -L"$prefix/lib" -Wl,-rpath,"$prefix/lib" -lraylib -o "$binary"
"$binary"
