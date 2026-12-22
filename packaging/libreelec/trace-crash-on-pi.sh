#!/bin/sh
set -eu

pi_host=${1:-192.168.0.11}
printf 'Starting STAR RIFT under a one-run crash trace on %s…\n' "$pi_host"
ssh -T "root@$pi_host" 'systemd-run --quiet --wait --pipe --collect --unit=star-rift-trace --property=LimitCORE=infinity /bin/sh -s' <<'REMOTE'
set -eu
root=/storage/star-rift
game_dir=$root
if [ -r "$root/active-build" ]; then
    active=$(cat "$root/active-build")
    case "$active" in ""|*[!a-z0-9-]*) echo "Invalid STAR RIFT build selector." >&2; exit 1 ;; esac
    game_dir="$root/builds/$active"
fi
cd "$game_dir"
[ -x ./star-rift ]
mkdir -p /storage/.cache/cores "$root/crash-dumps"
printf 'Crash dump limit: %s\n' "$(ulimit -c)"

if [ -r "$root/hdmi-alsa.conf" ]; then
    export ALSA_CONFIG_PATH="$root/hdmi-alsa.conf"
    export STAR_RIFT_ALSA_PCM=star_rift
elif [ -r ./hdmi-alsa.conf ]; then
    export ALSA_CONFIG_PATH="$PWD/hdmi-alsa.conf"
    export STAR_RIFT_ALSA_PCM=star_rift
fi

kodi_was_running=no
restore_kodi() {
    if [ "$kodi_was_running" = yes ]; then
        echo "Returning to Kodi…"
        systemctl start --no-block kodi.service
    fi
}
trap restore_kodi EXIT
if systemctl is-active --quiet kodi.service; then
    kodi_was_running=yes
    systemctl stop kodi.service
fi

echo "Play until you hit the crash or press Start at the main menu to exit."
status=0
if command -v gdb >/dev/null 2>&1; then
    echo "Capturing a live debugger backtrace."
    gdb -nx -batch -iex "set auto-load off" \
        -ex "set disable-randomization off" \
        -ex "run >/storage/star-rift/last-run.log 2>&1" \
        -ex "thread apply all bt 16" ./star-rift </dev/null || status=$?
else
    echo "Capturing a core dump if the game crashes."
    ./star-rift </dev/null >"$root/last-run.log" 2>&1 || status=$?
    printf 'STAR RIFT exited with status %s.\n' "$status"
    encoded=$(printf "%s" "$PWD/star-rift" | tr "/" "!")
    for core in /storage/.cache/cores/core."$encoded".*; do
        [ -f "$core" ] || continue
        # LibreELEC clears its core directory when Kodi starts.
        saved="$root/crash-dumps/${core##*/}"
        mv "$core" "$saved"
        ls -lh "$saved"
    done
fi
exit "$status"
REMOTE
