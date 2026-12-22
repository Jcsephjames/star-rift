#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
prefix="${RAYLIB_PREFIX:-$(brew --prefix raylib)}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
flags=(-std=c++17 -Wall -Wextra -Wno-missing-field-initializers -Iheader/core -Iheader/ui -Iheader/gameplay -Iheader/meta -isystem "$prefix/include")
c++ "${flags[@]}" tests/arcadeMotion_test.cpp -o "$work/motion"
c++ "${flags[@]}" -DSTAR_RIFT_VITA=1 tests/arcadeMotion_test.cpp -o "$work/vitaMotion"
"$work/motion"
"$work/vitaMotion"
c++ "${flags[@]}" tests/arcadeTrail_test.cpp src/gameplay/arcadeTrail.cpp -o "$work/trail"
"$work/trail"
c++ "${flags[@]}" tests/arcadeFittings_test.cpp src/gameplay/arcadeFittings.cpp -o "$work/fittings"
"$work/fittings"
echo "Arcade fittings, weapon deployment and fusion rigs passed"
c++ "${flags[@]}" tests/arcadeDrones_test.cpp src/gameplay/{arcadeDrones,arcadeSolids}.cpp -o "$work/drones"
"$work/drones"
c++ "${flags[@]}" tests/arcadeScrap_test.cpp src/gameplay/{arcadeScrap,arcadeSolids}.cpp -o "$work/scrap"
"$work/scrap"
echo "Arcade scrap rotation, visibility, fading and wrapping passed"
c++ "${flags[@]}" tests/asteroidSurface_test.cpp -L"$prefix/lib" -Wl,-rpath,"$prefix/lib" -lraylib -o "$work/rocks"
"$work/rocks"

# Optional integration pass for a host with a window server and OpenGL.
if [[ "${1:-}" == --render ]]; then
    ln -s "$PWD/assets" "$work/assets"
    ln -s "$PWD/texture" "$work/texture"
    c++ "${flags[@]}" tests/arcadeRender_test.cpp src/{core,ui,gameplay,meta,fusions}/*.cpp \
        -L"$prefix/lib" -Wl,-rpath,"$prefix/lib" -lraylib -o "$work/render"
    (cd "$work" && ./render)
fi
