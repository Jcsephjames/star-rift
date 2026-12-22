#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
prefix="${RAYLIB_PREFIX:-$(brew --prefix raylib)}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
strip=(-ffunction-sections -Wl,--gc-sections)
if [[ "$(uname -s)" == Darwin ]]; then strip=(-Wl,-dead_strip); fi
# Inspect Command's private page and selection without adding game-only test hooks.
c++ -std=c++17 -fno-access-control "${strip[@]}" tests/campaignMenu_test.cpp \
    src/ui/{campaign,bridge,campaignFleet,hangarSystems,flightDeck,researchMenu,marketMenu,sectorMap,fleetMove,territoryChart,combatOrders}.cpp \
    src/meta/{campaignProfile,warMap}.cpp src/gameplay/{background,campaignFlight,fighterAI}.cpp \
    -Iheader/core -Iheader/ui -Iheader/gameplay -Iheader/meta \
    -I"$prefix/include" -L"$prefix/lib" -Wl,-rpath,"$prefix/lib" -lraylib -o "$work/campaignMenu"
mkdir "$work/saves"
(cd "$work/saves" && ../campaignMenu)
