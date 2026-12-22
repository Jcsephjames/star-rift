#!/bin/sh
set -eu

cd "$1"
[ -x ./star-rift ]
if [ -r /storage/star-rift/hdmi-alsa.conf ]; then
    export ALSA_CONFIG_PATH=/storage/star-rift/hdmi-alsa.conf
elif [ -r ./hdmi-alsa.conf ]; then
    export ALSA_CONFIG_PATH="$PWD/hdmi-alsa.conf"
fi
if [ -n "${ALSA_CONFIG_PATH:-}" ]; then
    export STAR_RIFT_ALSA_PCM=star_rift
fi

game_pid=
kodi_was_running=no
cleanup() {
    if [ -n "$game_pid" ]; then
        kill "$game_pid" 2>/dev/null || :
        wait "$game_pid" 2>/dev/null || :
    fi
    if [ "$kodi_was_running" = yes ]; then
        systemctl start --no-block kodi.service
    fi
}
trap cleanup EXIT
trap "exit 130" INT
trap "exit 143" TERM
trap "exit 129" HUP

if systemctl is-active --quiet kodi.service; then
    kodi_was_running=yes
    systemctl stop kodi.service
fi
./star-rift </dev/null >/storage/star-rift/last-run.log 2>&1 &
game_pid=$!
status=0
wait "$game_pid" || status=$?
game_pid=
exit "$status"
