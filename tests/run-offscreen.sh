#!/usr/bin/env bash
set -euo pipefail

home=$(mktemp -d)
trap 'rm -rf -- "$home"' EXIT
export HOME=$home XDG_CONFIG_HOME=$home/config XDG_DATA_HOME=$home/data
export XDG_STATE_HOME=$home/state XDG_CACHE_HOME=$home/cache XDG_RUNTIME_DIR=$home
export QT_QPA_PLATFORM=offscreen
unset NOTEPAD_CRASH_FIXTURE NOTEPAD_TEST_PREVIEWS
ulimit -c 0
"$@"
