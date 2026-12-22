#!/usr/bin/env bash
# Isolated telemetry, ranking, playback and menu tests. No display required.
set -euo pipefail
cd "$(dirname "$0")/.."
prefix="${RAYLIB_PREFIX:-$(brew --prefix raylib)}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
includes=(-Iheader/core -Iheader/gameplay -Iheader/meta -Iheader/ui -I"$prefix/include")
for suite in flightAnalysis buildProgression flightCareer blackBoxFocus; do
    c++ -std=c++17 "tests/${suite}_test.cpp" "${includes[@]}" \
        -L"$prefix/lib" -Wl,-rpath,"$prefix/lib" -lraylib -o "$work/$suite"
    (cd "$work" && "./$suite")
done
