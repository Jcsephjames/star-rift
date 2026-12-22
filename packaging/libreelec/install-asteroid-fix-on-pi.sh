#!/bin/sh
set -eu

project=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
binary="$project/build/libreelec/star-rift-asteroid-fix"
pi_host=${1:-192.168.0.11}
hash=$(shasum -a 256 "$binary")
hash=${hash%% *}

printf 'Copying the STAR RIFT asteroid fix to %s…\n' "$pi_host"
ssh -T "root@$pi_host" "expected=$hash;" '
    set -eu
    root=/storage/star-rift
    version=local-00e76344ef42147216c62a20711f8a6102a0cbab
    if [ ! -r "$root/active-build" ] || [ "$(cat "$root/active-build")" != "$version" ]; then
        echo "This fix is for the installed STAR RIFT 00e7634 build." >&2
        exit 1
    fi
    if systemctl is-active --quiet star-rift-game.service star-rift-trace.service; then
        echo "Quit STAR RIFT before applying its fix." >&2
        exit 1
    fi
    build="$root/builds/$version"
    [ -x "$build/star-rift" ]
    incoming=$(mktemp "$build/.star-rift-fix-XXXXXX")
    trap "rm -f \"\$incoming\"" EXIT
    cat > "$incoming"
    printf "%s  %s\n" "$expected" "$incoming" | sha256sum -c -
    chmod 755 "$incoming"
    mv -f "$incoming" "$build/star-rift"
    echo "Asteroid collision fix installed. Open STAR RIFT from the Games section in Kodi."
' < "$binary"
