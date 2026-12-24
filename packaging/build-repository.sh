#!/usr/bin/env bash
# Build a new site in a clean work directory. The caller owns the isolated keyring.
set -euo pipefail
bundle=$1
fingerprint=$2
public=$3
base=$4
id=local.notepad.Editor
ref=app/$id/x86_64/master
repo=site/repo
[[ $fingerprint =~ ^[A-F0-9]{40}$ && $base =~ ^(https://|file:///)[^[:space:]]+$ ]]
[[ -d ${GNUPGHOME:?} && ! -e site ]]
test "$(gpg --batch --with-colons --show-keys "$public" | awk -F: '/^pub:/{p=1} /^fpr:/ && p {print $10; p=0}')" = "$fingerprint"
mkdir site
gpg --batch --dearmor --output site/fernopad.gpg "$public"
ostree --repo="$repo" init --mode=archive
# Flatpak 1.14's build-import-bundle passes a null remote to OSTree.
# Use the bundle client in isolation and copy its exact commit, without running it.
(
    home=$(mktemp -d)
    trap 'rm -rf -- "$home"' EXIT
    export HOME="$home" GNUPGHOME="$home/gpg" XDG_RUNTIME_DIR="$home"
    export XDG_DATA_HOME="$home/data" XDG_CONFIG_HOME="$home/config" XDG_CACHE_HOME="$home/cache"
    export FLATPAK_USER_DIR="$home/installation"
    flatpak install --user --noninteractive --no-deps --no-deploy --bundle "$bundle"
    source_repo="$FLATPAK_USER_DIR/repo"
    source_ref=$(ostree --repo="$source_repo" refs | grep ':')
    [[ $source_ref == *:"$ref" && $source_ref != *$'\n'* ]]
    commit=$(ostree --repo="$source_repo" rev-parse "$source_ref")
    ostree --repo="$repo" pull-local "$source_repo" "$commit"
    ostree --repo="$repo" refs --create="$ref" "$commit"
)
test "$(ostree --repo="$repo" refs)" = "$ref"
ostree --repo="$repo" fsck
ostree --repo="$repo" gpg-sign --gpg-homedir="$GNUPGHOME" "$ref" "$fingerprint"
flatpak build-update-repo --title=FernoPad --default-branch=master --homepage="$base/" \
    --gpg-sign="$fingerprint" --gpg-homedir="$GNUPGHOME" "$repo"
test -s "$repo/summary.sig"
ostree --repo="$repo" cat appstream/x86_64 appstream.xml.gz | gzip -dc > catalog.xml
python3 -IB - "$id" "$(basename "$bundle")" <<'PYTHON'
from sys import argv
from xml.etree import ElementTree
component = ElementTree.parse("catalog.xml").find(f"./component[id='{argv[1]}']")
if component.findtext("name") != "FernoPad":
    raise SystemExit("Unexpected catalog name")
version = component.find("releases/release").attrib["version"]
if argv[2] != f"ferno-pad-{version}-x86_64.flatpak":
    raise SystemExit("Catalog version differs from bundle")
PYTHON
key=$(base64 -w0 site/fernopad.gpg)
cat >site/fernopad.flatpakrepo <<REPO
[Flatpak Repo]
Title=FernoPad
Url=$base/repo/
Homepage=$base/
DefaultBranch=master
GPGKey=$key
REPO
cat >site/fernopad.flatpakref <<REF
[Flatpak Ref]
Name=$id
Title=FernoPad
Branch=master
Url=$base/repo/
SuggestRemoteName=fernopad
IsRuntime=false
RuntimeRepo=https://dl.flathub.org/repo/flathub.flatpakrepo
GPGKey=$key
REF
sed "s/@FINGERPRINT@/$fingerprint/g" "$(dirname "$0")/index.html" > site/index.html
# Pages archives follow symlinks. Refuse anything outside regular files and directories.
test -z "$(find site ! -type f ! -type d -print -quit)"
chmod -R a+rX site
