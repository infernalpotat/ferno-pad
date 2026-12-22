# PLAN-002 · Test and publish Ferno Pad Flatpaks

**State** — Owner-approved for implementation and verification on codex/flatpak-ci. Scoped pushes to a PR into develop and automatic future release uploads are authorized. Integration and promotion are separate decisions. Production, substantial project. This standard automation change is high risk because the release job can add public binaries. No previous workflows exist. The local baseline has 31 passing Qt Test results on develop and release at 1cd775b.

## Acceptance

Run on pull requests into develop and on every published GitHub release, including prereleases. Use a GitHub-hosted Linux x86-64 runner, the existing manifest, the KDE 6.11 runtime and SDK, the Qt suite, bundle installation and an offscreen launch check. PRs must never run publication. On release validate the exact commit, tag and application version, then attach the tested bundle and a verifiable SHA-256 sidecar to that same release. Preserve existing files. No publication to Flathub, unrelated releases, deployment or changes to v0.1.0.

## Design and risks

Use distribution Flatpak tools on a disposable Ubuntu runner. An official Flatpak action would add a privileged container. Pin GitHub-maintained checkout and artifact transfer actions to commit IDs. Only a separate release job can write repository contents. It must never execute project code. Fail closed on missing or mismatched outputs. Verify the uploaded bytes. On partial upload, retain identical assets and retry only missing files. Refuse replacements. Public releases may briefly have no assets while tests run. SHA-256 checks detect corruption, not publisher identity. Runner and SDK updates can change builds. No new personal access tokens.

## Verification and rollout

1. Commit the workflow, test integration and instructions on codex/flatpak-ci from develop after local checks. Review trigger, permissions, failure and retry behavior and run the native suite. Use synthetic fixtures only.
2. With explicit push authority, open a PR against develop. Inspect an actual hosted Flatpak build, correct scoped issues and rerun. Require independent review and fresh approval before merging.
3. Promotion to release requires separate approval. No test release. Exercise upload logic with isolated fixtures and verify the public path on the next authorized release. Revert the workflow through normal review to stop future automation.

## Checkpoint

See [ADR-002](ADR-002.md) for the tooling and permissions. The baseline lacked a workflow and manifest tests. Local reproduction of the manifest commands passed all 31 results. The offline upload fixture reproduced a checksum-only conflict that could cause a partial write. Independent review also identified mutable tags. The publisher now checks both assets before writing, checks the tag against the event commit and verifies both uploaded digests. The tag lookup was tested read-only against v0.1.0. Local workflow validation used actionlint 1.7.12 from a checksum-verified temporary installation. No live release was created for testing.

### Hosted verification

The first [PR build](https://github.com/infernalpotat/ferno-pad/actions/runs/50959573078) installed the KDE 6.11 SDK and runtime. The SDK could not find the native distribution command `qmake6`. The Flatpak recipe now uses `qmake` for the editor and tests, checking the major version before building. Local reproduction rejected Qt 5 as intended. The native build retains `qmake6`.

The [second build](https://github.com/infernalpotat/ferno-pad/actions/runs/50959960549) passed 31 tests inside the SDK with Qt 6.11.3. Export failed at SVG validation. Ubuntu installed the rendering library without its recommended GDK Pixbuf loader. The runner now explicitly installs `librsvg2-common`. The SVG and Flatpak validation remain unchanged.
