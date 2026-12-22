#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
prefix="${RAYLIB_PREFIX:-/opt/homebrew/opt/raylib}"
if [[ ! -f "$prefix/include/raylib.h" ]]; then prefix="$(brew --prefix raylib)"; fi
work="$(mktemp -d)"
trap 'rm -f "$work/trial"; rmdir "$work"' EXIT
c++ -std=c++17 -O2 -Wall -Wextra -Wno-missing-field-initializers \
    -Iheader/core -Iheader/gameplay -isystem "$prefix/include" tests/playtest/controller.cpp \
    -L"$prefix/lib" -Wl,-rpath,"$prefix/lib" -lraylib -o "$work/trial"
"$work/trial" "$@"
