#!/usr/bin/env bash
# Rebuild the silent Wave 4 comparison clips on a Mac with raylib and FFmpeg.
set -euo pipefail
cd "$(dirname "$0")/../.."
out="$PWD/concepts/wave-backgrounds"
work=$(mktemp -d "${TMPDIR:-/tmp}/rift-skies.XXXXXXXX")
trap 'rm -rf "$work"' EXIT
prefix="${RAYLIB_PREFIX:-$(brew --prefix raylib)}"
sources=()
for file in src/{core,gameplay,fusions,meta,ui}/*.cpp; do
    case "$file" in
        src/gameplay/enemies.cpp|src/gameplay/background.cpp) continue ;;
    esac
    sources+=("$file")
done
c++ -std=c++17 -O1 -Iheader/core -Iheader/gameplay -Iheader/meta -Iheader/ui -Isrc/gameplay \
    -I"$prefix/include" tools/wave-backgrounds/capture.cpp "${sources[@]}" \
    -L"$prefix/lib" -Wl,-rpath,"$prefix/lib" -lraylib -o "$work/record"
ln -s "$PWD/assets" "$work/assets"
ln -s "$PWD/texture" "$work/texture"
ln -s "$out/art" "$work/art"
cd "$work"
touch .preview-workdir

names=(low-orbit carrier-pass glass-tide cinder-gate orbital-convoy starfield)
mkdir -p "$out/posters"
for i in "${!names[@]}"; do
    name=${names[i]}
    echo "Rendering $name"
    ./record "$i" | ffmpeg -nostdin -loglevel error -f rawvideo -pixel_format rgba \
        -video_size 1920x1080 -framerate 60 -i pipe:0 -vf vflip -an -c:v libx264 \
        -pix_fmt yuv420p -crf 15 -preset veryfast -g 60 -movflags +faststart "$name.mp4"
    ffmpeg -nostdin -loglevel error -ss 3.77 -i "$name.mp4" -frames:v 1 \
        -vf scale=480:270:flags=lanczos -q:v 2 "$name.jpg"
done

ffmpeg -nostdin -loglevel error -i carrier-pass.mp4 -i low-orbit.mp4 -i glass-tide.mp4 -i cinder-gate.mp4 \
    -filter_complex '[0:v]scale=960:540[a];[1:v]scale=960:540[b];[2:v]scale=960:540[c];[3:v]scale=960:540[d];
    [a][b][c][d]xstack=inputs=4:layout=0_0|964_0|0_544|964_544:fill=0x334456,scale=1920:1080[out]' \
    -map '[out]' -an -c:v libx264 -crf 16 -preset fast -pix_fmt yuv420p -movflags +faststart comparison.mp4
mv ./*.mp4 "$out/"
mv ./*.jpg "$out/posters/"
