#!/bin/sh
# Fingerprint the working-tree inputs, including files that are not committed yet.
set -eu
cd "$(dirname "$0")/.."
revision=$(git -c safe.directory="$(pwd)" rev-parse --short=12 HEAD 2>/dev/null || printf exported)
inputs=$(mktemp)
trap 'rm -f "$inputs"' EXIT
find main.cpp header src assets texture packaging tools/playtest-build-id.sh .venv/bin/build \
    -type f ! -name .DS_Store | LC_ALL=C sort > "$inputs"
contents=$(git hash-object --stdin-paths < "$inputs")
fingerprint=$({ cat "$inputs"; printf '%s\n' "$contents"; } | git hash-object --stdin)
printf '%s-%s\n' "$revision" "$(printf %.16s "$fingerprint")"
