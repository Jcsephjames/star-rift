#!/bin/sh
set -eu

export DEBIAN_FRONTEND=noninteractive
apt-get update -qq
apt-get install -y --no-install-recommends build-essential ca-certificates ffmpeg git patch libdrm-dev libegl-dev libgles-dev libgbm-dev

source_dir=$(mktemp -d)
package_dir=$(mktemp -d)
raylib_dir=$(mktemp -d)
trap 'rm -rf "$source_dir" "$package_dir" "$raylib_dir"' EXIT

cp -R /work/main.cpp /work/header /work/src "$source_dir/"
mkdir -p "$source_dir/tools"
cp -R /work/tools/hangar "$source_dir/tools/"
patch --batch --fuzz=0 -p1 -d "$source_dir" < /work/packaging/libreelec/game.patch

git clone -q --depth 1 --branch 6.0 https://github.com/raysan5/raylib.git "$raylib_dir"
test "$(git -C "$raylib_dir" rev-parse HEAD)" = dbc56a87da87d973a9c5baa4e7438a9d20121d28
patch --batch --fuzz=0 -p1 -d "$raylib_dir" < /work/packaging/libreelec/raylib.patch
make -s -C "$raylib_dir/src" -j4 PLATFORM=PLATFORM_DRM RAYLIB_LIBTYPE=STATIC

mkdir -p "$package_dir/star-rift"
cp -R /work/assets /work/texture "$package_dir/star-rift/"
cp /work/packaging/libreelec/hdmi-alsa.conf "$package_dir/star-rift/"
for track in menu_music game_music; do
    ffmpeg -nostdin -v error -i "/work/assets/audio/$track.ogg" -c:a libmp3lame -q:a 3 \
        "$package_dir/star-rift/assets/audio/$track.mp3"
    rm "$package_dir/star-rift/assets/audio/$track.ogg"
done

cd "$source_dir"
g++ -std=c++17 -O2 -DSTAR_RIFT_KODI_BUILD -static-libstdc++ -static-libgcc \
    -I"$raylib_dir/src" -Iheader/core -Iheader/ui -Iheader/gameplay -Iheader/meta \
    main.cpp src/core/*.cpp src/ui/*.cpp src/gameplay/*.cpp src/fusions/*.cpp src/meta/*.cpp \
    "$raylib_dir/src/libraylib.a" -lGLESv2 -lEGL -ldrm -lgbm -pthread -lrt -lm -ldl -latomic \
    -o "$package_dir/star-rift/star-rift"
readelf -h "$package_dir/star-rift/star-rift" | grep 'Machine:.*AArch64'
tar -czf /out/star-rift-pi4-arm64.tar.gz -C "$package_dir" star-rift
