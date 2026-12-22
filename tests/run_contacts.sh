#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
raylib_prefix="$(brew --prefix raylib)"
test_bin="$(mktemp /tmp/star-rift-contacts.XXXXXX)"
trap 'rm -f "$test_bin"' EXIT
sources=(src/core/*.cpp src/ui/*.cpp src/fusions/*.cpp src/meta/*.cpp)
for source in src/gameplay/*.cpp; do
    [[ "$source" == src/gameplay/enemies.cpp || "$source" == src/gameplay/asteroids.cpp ]] || sources+=("$source")
done
c++ -std=c++17 tests/contact_test.cpp "${sources[@]}" \
    -Iheader/core -Iheader/ui -Iheader/gameplay -Iheader/meta \
    -I"$raylib_prefix/include" -L"$raylib_prefix/lib" -lraylib \
    -Wl,-rpath,"$raylib_prefix/lib" -o "$test_bin"
"$test_bin"
