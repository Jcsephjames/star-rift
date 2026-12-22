#!/bin/bash
set -euo pipefail
exec "$(dirname "$0")/Try Arcade Hangar.command" --fleet "$@"
