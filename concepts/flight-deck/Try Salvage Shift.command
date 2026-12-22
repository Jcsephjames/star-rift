#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
exec "./Try Victory Row.command" --salvage "$@"
