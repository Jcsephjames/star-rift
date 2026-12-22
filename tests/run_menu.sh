#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
prefix="${RAYLIB_PREFIX:-$(brew --prefix raylib)}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
strip=(-ffunction-sections -Wl,--gc-sections)
if [[ "$(uname -s)" == Darwin ]]; then strip=(-Wl,-dead_strip); fi
c++ -std=c++17 tests/mainMenu_test.cpp "${strip[@]}" \
    src/ui/{mainMenu,campaign,researchMenu,fleetMove,territoryChart}.cpp \
    src/meta/{campaignProfile,warMap,metaProgression}.cpp \
    src/gameplay/{background,campaignFlight,fighterAI}.cpp \
    -Iheader/core -Iheader/ui -Iheader/gameplay -Iheader/meta \
    -I"$prefix/include" -L"$prefix/lib" -Wl,-rpath,"$prefix/lib" -lraylib -o "$work/menu"
mkdir "$work/saves"
(cd "$work/saves" && ../menu)
bash tests/run_campaign_menu.sh
