#!/bin/sh
set -eu

pi_host=${1:-192.168.0.11}
ssh -T "root@$pi_host" '
    root=/storage/star-rift
    printf "\n--- Selected STAR RIFT build ---\n"
    if [ -r "$root/active-build" ]; then cat "$root/active-build"; else echo "Original install"; fi

    printf "\n--- Last game log ---\n"
    if [ -r "$root/last-run.log" ]; then
        ls -l "$root/last-run.log"
        tail -n 75 "$root/last-run.log"
    else
        echo "No game log was written."
    fi

    printf "\n--- Launcher exit status ---\n"
    journalctl -u star-rift-game.service -n 32 --no-pager -o short 2>&1

    printf "\n--- Kernel crash messages ---\n"
    journalctl -k -b --no-pager -o short 2>/dev/null |
        grep -Ei "star-rift|out of memory|oom-kill|segfault|gpu hang|gpu reset|v3d.*(fault|reset)" |
        tail -n 18

    printf "\n--- Kodi launcher messages ---\n"
    for log in /storage/.kodi/temp/kodi.log /storage/.kodi/temp/kodi.old.log; do
        if [ -r "$log" ]; then
            grep -Ei "STAR RIFT|starrift|star-rift" "$log" | tail -n 15
        fi
    done
'
