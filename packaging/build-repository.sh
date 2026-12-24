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
flatpak build-import-bundle "$repo" "$bundle"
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
