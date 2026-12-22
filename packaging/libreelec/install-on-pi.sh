#!/bin/sh
set -eu

project=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
bundle="$project/build/libreelec/star-rift-kodi-install.tar.gz"
pi_host=${1:-192.168.0.11}
printf "Installing STAR RIFT on %s…\n" "$pi_host"
ssh -T "root@$pi_host" '
    set -eu
    command -v systemd-run >/dev/null || { echo "LibreELEC is missing systemd-run." >&2; exit 1; }

    root=/storage/star-rift
    mkdir -p "$root/builds" /storage/downloads
    stage=$(mktemp -d "$root/builds/.install-XXXXXX")
    cleanup() { rm -rf "$stage"; }
    trap cleanup EXIT
    tar -xzf - -C "$stage"

    commit=$(cat "$stage/build-commit.txt")
    case "$commit" in
        ""|*[!0-9a-f]*) echo "The bundle has an invalid commit ID." >&2; exit 1 ;;
    esac
    if [ "${#commit}" -ne 40 ] || [ ! -x "$stage/star-rift/star-rift" ] || [ ! -d "$stage/star-rift/assets" ]; then
        echo "The STAR RIFT bundle is incomplete." >&2
        exit 1
    fi
    target="local-$commit"
    if [ ! -e "$root/builds/$target" ]; then
        ln -s "$root/starrift_save.txt" "$stage/star-rift/starrift_save.txt"
        mv "$stage/star-rift" "$root/builds/$target"
    else
        mv -f "$stage/star-rift/star-rift" "$root/builds/$target/star-rift"
    fi
    cp "$stage/plugin.games.starrift-1.0.2.zip" /storage/downloads/
    printf "%s\n" "$target" > "$stage/active-build"
    mv "$stage/active-build" "$root/active-build"

    printf "STAR RIFT %.7s is installed.\n" "$commit"
    echo "In Kodi, install plugin.games.starrift-1.0.2.zip from Home folder → downloads."
' < "$bundle"
