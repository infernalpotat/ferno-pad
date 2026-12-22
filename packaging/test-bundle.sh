#!/usr/bin/env bash
# Run on a disposable CI runner with the KDE runtime already installed.
set -euo pipefail
app=local.notepad.Editor
flatpak install --user --noninteractive --bundle "$1"
flatpak info --user --show-metadata "$app" | grep -x 'command=linux-notepad'
flatpak run --user --command=sh --env=QT_QPA_PLATFORM=offscreen "$app" -eu -c '
    test -x /app/bin/linux-notepad
    test -s /app/share/applications/local.notepad.Editor.desktop
    test -s /app/share/icons/hicolor/scalable/apps/local.notepad.Editor.svg
    home=$(mktemp -d)
    export XDG_STATE_HOME="$home/state" XDG_CONFIG_HOME="$home/config" XDG_DATA_HOME="$home/data"
    /app/bin/linux-notepad &
    editor=$!
    for n in $(seq 1 100); do
        kill -0 "$editor"
        if test -s "$XDG_STATE_HOME/linux-notepad/session.json" &&
           test -f "$XDG_DATA_HOME/linux-notepad/"*.draft; then
            kill "$editor"
            wait "$editor" || test "$?" = 143
            exit 0
        fi
        sleep 0.1
    done
    echo "The installed editor did not create its initial session and draft" >&2
    exit 1
'
