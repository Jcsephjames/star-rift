#!/bin/sh
set -eu

here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
pi_host=${1:-192.168.0.11}
package=$(mktemp)
trap 'rm -f "$package"' EXIT
COPYFILE_DISABLE=1 tar -czf "$package" --exclude=__pycache__ --exclude=.DS_Store -C "$here/kodi" plugin.games.starrift

printf 'Installing the STAR RIFT tile on %s…\n' "$pi_host"
ssh -T -o "BatchMode=${STAR_RIFT_SSH_BATCH_MODE:-no}" "root@$pi_host" '
    set -eu
    data=/storage/.kodi
    addon="$data/addons/plugin.games.starrift"
    if [ ! -f "$addon/addon.xml" ]; then
        echo "Install the STAR RIFT Kodi shortcut before adding its tile." >&2
        exit 1
    fi
    if systemctl is-active --quiet star-rift-game.service star-rift-trace.service; then
        echo "Exit STAR RIFT to Kodi before updating the tile." >&2
        exit 1
    fi

    stage=$(mktemp -d "$data/.star-rift-tile-XXXXXX")
    kodi_was_running=no
    cleanup() {
        if [ ! -d "$addon" ] && [ -d "$stage/previous" ]; then
            mv "$stage/previous" "$addon"
        fi
        rm -rf "$stage"
        if [ "$kodi_was_running" = yes ]; then
            systemctl start kodi.service
        fi
    }
    trap cleanup EXIT
    trap "exit 129" HUP
    trap "exit 130" INT
    trap "exit 143" TERM
    tar -xzf - -C "$stage"
    fresh="$stage/plugin.games.starrift"
    test -s "$fresh/addon.xml"
    test -s "$fresh/main.py"
    test -s "$fresh/launch.sh"
    test -s "$fresh/resources/icon.png"

    if systemctl is-active --quiet kodi.service; then
        kodi_was_running=yes
        systemctl stop kodi.service
    fi
    mv "$addon" "$stage/previous"
    mv "$fresh" "$addon"
    echo "STAR RIFT tile installed. Open Games in Kodi to see it."
' < "$package"
