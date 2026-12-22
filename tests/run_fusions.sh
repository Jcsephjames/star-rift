#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
prefix="${RAYLIB_PREFIX:-$(brew --prefix raylib)}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
# Build with no player, enemy, input, or game implementation linked.
flags=(-std=c++17 -Wall -Wextra -Wno-missing-field-initializers -Iheader/core -Iheader/gameplay -Iheader/ui -isystem "$prefix/include")
for source in src/fusions/*.cpp; do
    "${CXX:-c++}" "${flags[@]}" -c "$source" -o "$work/$(basename "$source" .cpp).o"
done
for test in tests/fusion{Rack,Carrier,Utility,Weapons,Deck}_test.cpp; do
    "${CXX:-c++}" "${flags[@]}" "$test" "$work"/*.o -L"$prefix/lib" -Wl,-rpath,"$prefix/lib" -lraylib -o "$work/test"
    "$work/test"
    echo "PASS $test"
done
