#!/usr/bin/env bash
# Verify using a fresh client and the exact public descriptor, redirected locally.
set -euo pipefail
home=$(mktemp -d)
trap 'rm -rf -- "$home"' EXIT
export HOME="$home" XDG_RUNTIME_DIR="$home" XDG_CONFIG_HOME="$home/config"
export XDG_STATE_HOME="$home/state" XDG_DATA_HOME="$home/data" XDG_CACHE_HOME="$home/cache"
export FLATPAK_USER_DIR="$home/installation" FLATPAK_SYSTEM_DIR="$home/system"
# Flatpak 1.14 also opens the system repo during catalog search.
mkdir -p "$FLATPAK_SYSTEM_DIR"
ostree --repo="$FLATPAK_SYSTEM_DIR/repo" init --mode=bare-user-only
sed "s|^Url=.*|Url=file://$PWD/site/repo/|" site/fernopad.flatpakrepo >"$home/test.flatpakrepo"
flatpak remote-add --user --from fernopad "$home/test.flatpakrepo"
flatpak remote-ls --user --app --columns=application fernopad | grep -Fx local.notepad.Editor
flatpak install --user --noninteractive --no-deps fernopad local.notepad.Editor
flatpak update --user --appstream fernopad
# Flatpak 1.14 passes the search term directly to AppStream's lowercase token index.
results=$(flatpak search --columns=application fernopad)
printf '%s\n' "$results"
grep -Fxq local.notepad.Editor <<<"$results"
commit=$(ostree --repo=site/repo rev-parse app/local.notepad.Editor/x86_64/master)
test "$(flatpak info --user --show-commit local.notepad.Editor)" = "$commit"
