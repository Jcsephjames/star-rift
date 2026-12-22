#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
prefix="${RAYLIB_PREFIX:-$(brew --prefix raylib)}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
profile=(src/meta/campaignProfile.cpp src/meta/warMap.cpp)
flight=(src/gameplay/campaignFlight.cpp src/gameplay/fighterAI.cpp)
flags=(-std=c++17 -Wall -Wextra -Iheader/core -Iheader/meta -Iheader/gameplay -isystem "$prefix/include")
raylib=(-L"$prefix/lib" -Wl,-rpath,"$prefix/lib" -lraylib)
# Check every Arcade and campaign skin against the baked geometry before running the simulations.
c++ "${flags[@]}" tests/campaignHullArt_test.cpp "${raylib[@]}" -o "$work/hullArt"
if [[ "${1:-}" == --update-hulls ]]; then
    "$work/hullArt" --update-hulls
    exit 0
fi
"$work/hullArt"
c++ "${flags[@]}" tests/campaignHull_test.cpp -o "$work/hulls"
"$work/hulls"
# Exercise both flight cameras on the host without opening a window.
c++ "${flags[@]}" tests/flightView_test.cpp "${raylib[@]}" -o "$work/view"
c++ "${flags[@]}" -DSTAR_RIFT_VITA=1 tests/flightView_test.cpp "${raylib[@]}" -o "$work/vitaView"
"$work/view"
"$work/vitaView"
# Test the real camera and map geometry without linking the game's drawing and audio code.
strip=(-ffunction-sections -Wl,--gc-sections)
if [[ "$(uname -s)" == Darwin ]]; then strip=(-Wl,-dead_strip); fi
c++ "${flags[@]}" tests/campaignFlight_test.cpp "${flight[@]}" -o "$work/flight"
c++ "${flags[@]}" tests/fighterAI_test.cpp src/gameplay/fighterAI.cpp -o "$work/fighters"
c++ "${flags[@]}" tests/finale_test.cpp "${flight[@]}" -o "$work/finale"
c++ "${flags[@]}" tests/aetherMine_test.cpp "${flight[@]}" -o "$work/mine"
c++ "${flags[@]}" tests/outcastFlight_test.cpp "${flight[@]}" -o "$work/outcasts"
c++ "${flags[@]}" tests/campaignProfile_test.cpp "${profile[@]}" "${flight[@]}" -o "$work/profile"
c++ "${flags[@]}" -Iheader/ui -DSTAR_RIFT_VITA=1 tests/vitaSaves_test.cpp "${profile[@]}" "${flight[@]}" -o "$work/vitaSaves"
mkdir "$work/vitaFiles"
(cd "$work/vitaFiles" && ../vitaSaves)
c++ "${flags[@]}" tests/strategy_test.cpp "${profile[@]}" "${flight[@]}" -o "$work/strategy"
c++ "${flags[@]}" tests/warMap_test.cpp "${profile[@]}" "${flight[@]}" -o "$work/war"
c++ "${flags[@]}" tests/research_test.cpp "${profile[@]}" "${flight[@]}" -o "$work/research"
c++ "${flags[@]}" -Iheader/ui tests/flightInput_test.cpp src/ui/combatOrders.cpp "${flight[@]}" \
    "${raylib[@]}" -o "$work/input"
c++ "${flags[@]}" -Iheader/ui tests/hangar_test.cpp "${profile[@]}" \
    src/ui/bridge.cpp src/ui/campaignFleet.cpp src/ui/hangarSystems.cpp src/ui/flightDeck.cpp \
    src/ui/fusionDeck.cpp src/ui/researchMenu.cpp src/ui/marketMenu.cpp \
    "${strip[@]}" "${raylib[@]}" -o "$work/hangar"
c++ "${flags[@]}" -Iheader/ui tests/fleetMove_test.cpp "${profile[@]}" \
    src/ui/fleetMove.cpp src/ui/territoryChart.cpp \
    "${strip[@]}" "${raylib[@]}" -o "$work/fleetMove"
c++ "${flags[@]}" -Iheader/ui tests/orbitHud_test.cpp -o "$work/orbit"
(cd "$work" && ./input && ./fighters && ./flight && ./mine && ./finale && ./outcasts && ./profile && ./strategy && ./war && ./research && ./orbit && ./hangar && ./fleetMove)
