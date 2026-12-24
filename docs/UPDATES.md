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

## Maintaining the channel

The [updates workflow](../.github/workflows/pages.yml) follows the successful Flatpak release build. Publish the newest stable release as latest, tagged `vX.Y.Z` at the current `release` branch tip. Update the app and catalog versions together. Prereleases keep their download assets but never reach the stable channel. Keep the default branch and both deployment environments restricted to `release`.

The workflow checks the exact Actions artifact against both GitHub downloads, imports the app without executing it, signs a fresh repository, verifies a clean installation and catalog, and deploys a complete Pages snapshot. It checks for a newer release before deployment. If publication fails, inspect both Actions runs. Retry the failed job while the original seven-day build artifact and Pages artifact are available. If the Pages artifact expires, rerun the updates workflow while the build is available. Do not replace published binaries or move tags. For a defect, publish a higher corrected version. Check the live HTTPS source with a fresh client and an isolated previous installation. Cached files can briefly delay updates.

Keep the certification key and revocation certificate backed up securely offline. Only the signing subkey belongs in the `flatpak-signing` environment secret `FLATPAK_SIGNING_SUBKEY`. Plan renewal **before 23 December 2028**. Distribute and verify the updated public key and checksum with existing clients before switching signers. On suspected exposure, stop publication and arrange a reviewed key revocation and trust reset.
