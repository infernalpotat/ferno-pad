#!/usr/bin/env bash
# Only run on an isolated runner. Never write an exported private key to disk.
set -euo pipefail
umask 077
key=${FLATPAK_SIGNING_SUBKEY:?Missing signing subkey}
unset FLATPAK_SIGNING_SUBKEY
export GNUPGHOME
GNUPGHOME=$(mktemp -d)
cleanup() {
    local status=$?
    gpgconf --kill gpg-agent || status=1
    rm -rf -- "$GNUPGHOME" || status=1
    exit "$status"
}
trap cleanup EXIT
printf '%s' "$key" | gpg --batch --quiet --import
unset key
bash "$(dirname "$0")/build-repository.sh" "$@"
