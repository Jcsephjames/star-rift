#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
# The Vita packager collects textures automatically, even unused ones.
for art in texture/factions/{captain-,admiral-,wing-}*.png texture/factions/wing/*.png texture/ether-{crewman,skull-husk}.png; do
    if [[ -f "$art" ]]; then
        echo "Retired character artwork found at $art" >&2
        exit 1
    fi
done
prefix="$(brew --prefix raylib)"
binary="$(mktemp /tmp/star-rift-radio.XXXXXX)"
trap 'rm -f "$binary"' EXIT
c++ -std=c++17 tests/radio_test.cpp src/ui/radio.cpp src/gameplay/campaignFlight.cpp src/gameplay/fighterAI.cpp \
    -Iheader/core -Iheader/ui -Iheader/gameplay -Iheader/meta \
    -I"$prefix/include" -L"$prefix/lib" -lraylib -Wl,-rpath,"$prefix/lib" -o "$binary"
"$binary"
