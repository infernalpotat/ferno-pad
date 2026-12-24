# Signed FernoPad updates

The [FernoPad repository](https://infernalpotat.github.io/ferno-pad/) serves stable x86-64 builds starting with 0.3.1. Once connected, refresh updates in KDE Discover with Flatpak support, or enable Flatpak in CachyOS Package Installer for a system installation. Release publication makes the update available. Your software manager controls when to install it.

## Already installed from a downloaded bundle

Close FernoPad and back up any important drafts. Keep the same installation scope and app ID. There is no need to uninstall or delete app data. First inspect the current source.

```sh
flatpak info --system --show-origin local.notepad.Editor
flatpak remotes --system --show-disabled --columns=name,url,options
```

If installed per user, use `--user` in place of **every** `--system` below and above. Continue only if the origin belongs solely to the old FernoPad bundle, is disabled and has no URL. If you see an existing repository URL, leave it alone. The following Bash commands verify the downloaded public key before enabling signature checks and updating the existing origin. Flatpak may ask for administrator approval.

```bash
(
  set -eu
  origin=$(flatpak info --system --show-origin local.notepad.Editor)
  test "$origin" = editor-origin
  key=$(mktemp)
  trap 'rm -f -- "$key"' EXIT
  curl --fail --silent --show-error https://infernalpotat.github.io/ferno-pad/fernopad.gpg -o "$key"
  echo "9851f0efe8fff4251d80f6567603b256e7fc5f9d79e354113eb66cb7f6b35a8e  $key" | sha256sum --check -
  flatpak remote-modify --system --enable --enumerate --title=FernoPad \
    --url=https://infernalpotat.github.io/ferno-pad/repo/ \
    --gpg-import="$key" --gpg-verify "$origin"
  flatpak update --system local.notepad.Editor
)
```

If your bundle uses another origin name, check that it is a dedicated empty bundle source before adapting the name check. If the key or signature check fails, stop and investigate. Never turn verification off. If the network fails after changing the source, retry the update. The repository can be paused with `flatpak remote-modify --system --disable editor-origin`.

## New installation

Open [Install FernoPad](https://infernalpotat.github.io/ferno-pad/fernopad.flatpakref) in your software manager. Alternatively, with Flathub enabled for the KDE runtime, run

```sh
flatpak remote-add --system --from fernopad https://infernalpotat.github.io/ferno-pad/fernopad.flatpakrepo
flatpak install --system fernopad local.notepad.Editor
```

Check the [public key](../packaging/fernopad-public.asc) fingerprint before trusting the source.

```text
B77E BEAB 8661 7000 73BA AB5F 3CB7 D0DF D843 C13D
```
