#!/usr/bin/env bash
# Use the desktop audio callback at zero output volume and a disposable profile.
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ -n "${RAYLIB_PREFIX:-}" ]]; then
    prefix="$RAYLIB_PREFIX"
elif command -v brew >/dev/null; then
    prefix="$(brew --prefix raylib)"
else
    prefix="$(pkg-config --variable=prefix raylib)"
fi
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
ln -s "$PWD/assets" "$work/assets"
touch "$work/.jukebox-test"
c++ -std=c++17 -O2 -Wall -Wextra -Wno-missing-field-initializers tests/jukebox_test.cpp \
    -Iheader/core -Iheader/ui -Iheader/gameplay -Iheader/meta \
    -isystem "$prefix/include" -L"$prefix/lib" -Wl,-rpath,"$prefix/lib" -lraylib -o "$work/verify"
(cd "$work" && ./verify)
