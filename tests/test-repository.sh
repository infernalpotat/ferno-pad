#!/usr/bin/env bash
# Always create a private test installation, including on the hosted runner.
set -euo pipefail
root=$PWD
bundle=$(realpath "$1")
previous=
if [[ $# == 2 ]]; then previous=$(realpath "$2"); fi
export LC_ALL=C.UTF-8
home=$(mktemp -d)
export HOME="$home" XDG_RUNTIME_DIR="$home" XDG_CONFIG_HOME="$home/config"
export XDG_STATE_HOME="$home/state" XDG_DATA_HOME="$home/data" XDG_CACHE_HOME="$home/cache"
export FLATPAK_USER_DIR="$home/installation" GNUPGHOME="$home/key"
mkdir -m 700 "$GNUPGHOME"
cleanup() {
    local status=$?
    gpgconf --homedir "$home/key" --kill gpg-agent || status=1
    gpgconf --kill gpg-agent || status=1
    rm -rf -- "$home" || status=1
    exit "$status"
}
trap cleanup EXIT
cd "$home"
gpg --batch --pinentry-mode loopback --passphrase '' --quick-generate-key 'FernoPad disposable fixture' rsa2048 cert 1d
fingerprint=$(gpg --with-colons --list-keys | awk -F: '$1=="fpr" {print $10; exit}')
gpg --batch --pinentry-mode loopback --passphrase '' --quick-add-key "$fingerprint" rsa2048 sign 1d
gpg --armor --export "$fingerprint" > public.asc
sign() {
    FLATPAK_SIGNING_SUBKEY=$(gpg --batch --armor --export-secret-subkeys "$fingerprint") \
        bash "$root/packaging/sign-repository.sh" "$bundle" "$1" public.asc "file://$home/site"
}
if sign 0000000000000000000000000000000000000000; then
    echo "Unexpected signing key accepted" >&2
    exit 1
fi
sign "$fingerprint"
export GNUPGHOME="$home/client"
mkdir -m 700 "$GNUPGHOME"
gpg --batch --pinentry-mode loopback --passphrase '' --quick-generate-key 'Unknown fixture key' rsa2048 sign 1d
gpg --export >other.gpg
if flatpak remote-add --user --gpg-import=other.gpg wrong "file://$home/site/repo/" >wrong.log 2>&1 &&
   flatpak remote-ls --user wrong >>wrong.log 2>&1; then
    echo "Untrusted repository accepted" >&2
    exit 1
fi
grep -Eiq "signature|public key" wrong.log
if flatpak remotes --user --columns=name | grep -Fxq wrong; then flatpak remote-delete --user wrong; fi
bash "$root/packaging/check-repository.sh"
commit=$(ostree --repo=site/repo rev-parse app/local.notepad.Editor/x86_64/master)
# A new client must reject an altered app even when the summary is still valid.
export FLATPAK_USER_DIR="$home/tamper"
flatpak remote-add --user --from fernopad site/fernopad.flatpakrepo
object="site/repo/objects/${commit:0:2}/${commit:2}.commit"
cp "$object" original
chmod u+w "$object"
printf 'x' >>"$object"
if flatpak install --user --noninteractive --no-deps fernopad local.notepad.Editor >tamper.log 2>&1; then
    echo "Tampered app accepted" >&2
    exit 1
fi
grep -Eiq "signature|checksum" tamper.log
mv original "$object"
echo "Verified clean install, catalog and rejection of wrong keys and tampering"

if [[ -n $previous ]]; then
    export FLATPAK_USER_DIR="$home/bundle-install"
    flatpak install --user --no-deps --noninteractive --bundle "$previous"
    origin=$(flatpak info --user --show-origin local.notepad.Editor)
    flatpak remote-modify --user --enable --enumerate --title=FernoPad --url="file://$home/site/repo/" \
        --gpg-import=site/fernopad.gpg --gpg-verify "$origin"
    flatpak remote-ls --user --updates --columns=application "$origin" | grep -Fx local.notepad.Editor
    flatpak update --user --noninteractive --no-deps local.notepad.Editor
    test "$(flatpak info --user --show-commit local.notepad.Editor)" = "$commit"
    echo "Verified conversion of previous bundle origin and update"
fi
