#!/bin/sh
# VitaSDK (with SDL2/vitaGL and GLSL support), CMake, Git, patch, Python 3 with soundfile >= 0.13 and numpy, FFmpeg.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
out="$root/build/vita"
mkdir -p "$out"
cd "$out"
export VITASDK="${VITASDK:-$out/vitasdk}"
export PATH="$VITASDK/bin:$PATH"
if [ ! -x "$VITASDK/bin/arm-vita-eabi-g++" ]; then
    echo "Set VITASDK to a VitaSDK installation with SDL2 and vitaGL." >&2
    exit 1
fi
revision=5a5deb4dde2b794f47d85fef5f0ffd4d3dfd44f1
if [ ! -d upstream/.git ]; then
    git clone -q --no-checkout https://github.com/Rinnegatamante/raylib-5.5-vita.git upstream
fi
if [ ! -f raylib/.ready ] || [ "$here/raylib.patch" -nt raylib/.ready ] ||
   [ "$(cat raylib/.ready)" != "$revision" ]; then
    mkdir -p raylib
    git -C upstream archive --format=tar -o "$out/raylib.tar" "$revision" src
    tar -xf raylib.tar -C raylib
    patch -s -d raylib -p1 -F0 < "$here/raylib.patch"
    echo "$revision" > raylib/.ready
fi
build_id=$(sh "$root/tools/playtest-build-id.sh")
cmake -S "$here" -B . -DCMAKE_TOOLCHAIN_FILE="$VITASDK/share/vita.toolchain.cmake" -DPLAYTEST_BUILD_ID="$build_id"
cmake --build . -j6
vita-mksfoex -s APP_VER=01.02 -s TITLE_ID=STRF00001 "Rift Wars" param.sfo
PYTHONPATH="$out/audio-tools${PYTHONPATH:+:$PYTHONPATH}" python3 "$here/package.py" "$root" "$out"
