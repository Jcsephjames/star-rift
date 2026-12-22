#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ -n "${RAYLIB_PREFIX:-}" ]]; then
    include="$RAYLIB_PREFIX/include"
elif command -v brew >/dev/null; then
    include="$(brew --prefix raylib)/include"
else
    include="$(pkg-config --variable=includedir raylib)"
fi
binary="$(mktemp /tmp/star-rift-audio-mix.XXXXXX)"
trap 'rm -f "$binary"' EXIT
c++ -std=c++17 -O2 -Wall -Wextra -Wno-missing-field-initializers \
    tests/audioMix_test.cpp src/core/audio.cpp src/core/score.cpp \
    -Iheader/core -Iheader/ui -Iheader/gameplay -Iheader/meta -isystem "$include" -o "$binary"
"$binary"
