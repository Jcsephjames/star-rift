#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
prefix="${RAYLIB_PREFIX:-$(brew --prefix raylib)}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
bash tests/run_black_box.sh
c++ -std=c++17 tests/raiderHunt_test.cpp src/{core,gameplay,fusions,meta,ui}/*.cpp \
    -Iheader/core -Iheader/gameplay -Iheader/meta -Iheader/ui \
    -I"$prefix/include" -L"$prefix/lib" -Wl,-rpath,"$prefix/lib" -lraylib -o "$work/hunt"
(cd "$work" && ./hunt)
