#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
prefix="${RAYLIB_PREFIX:-$(brew --prefix raylib)}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
scenario=(tests/playtest/campaign.cpp src/meta/campaignProfile.cpp src/meta/warMap.cpp)
if [[ "${1:-}" == --assault ]]; then scenario=(tests/finale_test.cpp); fi
c++ -O2 -std=c++17 -Wall -Wextra -Wno-missing-field-initializers -Iheader/core -Iheader/meta -Iheader/gameplay -isystem "$prefix/include" \
    "${scenario[@]}" \
    src/gameplay/campaignFlight.cpp src/gameplay/fighterAI.cpp -o "$work/campaign"
(cd "$work" && ./campaign "$@")
