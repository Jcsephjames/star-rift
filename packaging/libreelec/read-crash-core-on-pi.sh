#!/bin/sh
set -eu

project=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
output="$project/build/libreelec"
mkdir -p "$output"
pi_host=${1:-192.168.0.11}

echo "Looking for the existing STAR RIFT crash dump on ${pi_host}…"
ssh -T "root@$pi_host" '
    set -eu
    root=/storage/star-rift
    game_dir=$root
    if [ -r "$root/active-build" ]; then
        active=$(cat "$root/active-build")
        case "$active" in ""|*[!a-z0-9-]*) exit 1 ;; esac
        game_dir="$root/builds/$active"
    fi
    binary="$game_dir/star-rift"
    if [ ! -x "$binary" ]; then
        echo "The selected STAR RIFT executable is missing." >&2
        exit 1
    fi
    encoded=$(printf "%s" "$binary" | tr "/" "!")
    core=
    for candidate in "$root"/crash-dumps/core."$encoded".* /storage/.cache/cores/core."$encoded".* "$game_dir"/core "$game_dir"/core.[0-9]*; do
        [ -f "$candidate" ] || continue
        if [ -z "$core" ] || [ "$candidate" -nt "$core" ]; then
            core=$candidate
        fi
    done
    if [ -z "$core" ]; then
        printf "TEXT\nNo existing crash dump found for %s.\n" "$binary"
        if [ -r /proc/sys/kernel/core_pattern ]; then
            printf "Core pattern: "
            cat /proc/sys/kernel/core_pattern
        fi
        exit 0
    fi
    printf "Found crash dump %s\n" "$core" >&2
    if command -v gdb >/dev/null 2>&1; then
        printf "TEXT\n"
        gdb -nx -batch -iex "set auto-load off" \
            -ex "info sharedlibrary" -ex "thread apply all bt 12" "$binary" "$core" 2>&1
    else
        printf "CORE\n"
        gzip -1 -c "$core"
    fi
' | {
    if ! IFS= read -r kind; then
        echo "The Pi did not return a crash report." >&2
        exit 1
    fi
    case "$kind" in
        TEXT) cat ;;
        CORE)
            temporary=$(mktemp "$output/.star-rift-core-XXXXXX")
            trap 'rm -f "$temporary"' EXIT
            cat > "$temporary"
            gzip -t "$temporary"
            mv "$temporary" "$output/star-rift-crash.core.gz"
            printf "Saved the STAR RIFT crash dump locally at %s\n" "$output/star-rift-crash.core.gz"
            ;;
        *) echo "Unexpected output from the Pi: $kind" >&2; exit 1 ;;
    esac
}
