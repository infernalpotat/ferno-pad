# PLAN-005 · Signed FernoPad updates on GitHub Pages

**Owner approved local implementation, disposable signing tests, the task PR and 0.3.1 preparation on 24 December 2026.** Substantial production project. This is a substantial high-risk distribution change. Signing grants trust over software delivered to users. App permissions, user files and local system installations stay unchanged. The baseline is develop 6906bdb, with the same files as release c6d43f9. Standard passed 46 results. Pages is off. No deployment environments exist.

## Outcome

Publish a signed x86-64 Flatpak repository on the project's GitHub Pages site. Keep local.notepad.Editor, master, KDE 6.11, the GitHub bundle and SHA-256, app sandbox, draft paths and preferences. Include AppStream metadata and a small install page with the repository descriptor, public key fingerprint, install link and one-time migration instructions. Test clean install, a switch from a bundle, detection and upgrade through a remote, including a private draft and theme. A system-level remote is needed for CachyOS Package Installer. Do not modify the owner's installation.

The approved policy is one stable channel for new non-prerelease versions vX.Y.Z published through the existing reviewed release process. Keep prerelease assets off that channel. Seed with a 0.3.1 packaging release to include catalog metadata, leaving 0.3.0 unchanged. No new standalone download should be required after switching. Keep the existing manual download usable.

## Scope and approval boundaries

1. Approve [ADR-005](ADR-005.md), local work, temporary isolated test identities and synthetic data. Use disposable homes, temporary repositories and a loopback server. No real signing key in PR tests.
2. Separately authorise the task branch push and PR into develop, including verified fixes. Require fresh integration approvals. Keep all environment secrets and Pages access disabled for PRs.
3. Obtain separate permission for live Pages configuration and credential handling. Recommended setup is a dedicated GPG primary key and a signing subkey. Keep the owner-only backup outside the project. Provide only the signing subkey to a GitHub environment restricted to the release branch. Pin the public identity independently. Never display private material. Confirm storage choices before creating any production credential.
4. Require separate approval for the exact release/tag, public GitHub publication, and initial and recurring signed Pages deployments. Authorised future release publication is the update trigger. No general push or deployment rights. Local computer migration needs separate authority.

## Implementation and evidence

- feat(flatpak) · Add catalog metadata and a signed repository builder. Test on real disposable Flatpak remotes with a temporary test key. Reject invalid signatures, wrong keys, mismatched hashes, version and app identity. Verify byte preservation and metadata.
- ci(flatpak) · Keep PRs read-only. Gate publishing on successful release verification. Separate signing and deployment. Validate workflow policy, event filtering, retries and out-of-order versions. Pin action revisions and review permissions. Document installation, operations and rollback. Run Standard and Full checks, hosted PR tests and independent review.
- Activation · Check the actual merged tree and release. Verify anonymous HTTPS access, signatures, catalog, release content and upgrade behavior after deployment. Record the last successful version, public fingerprint and verification. No signing of historical releases by default.

## Failure and recovery

Abort before deployment on missing credentials, invalid input or failed verification. Serialize deployments and recheck freshness. Failed builds must leave prior updates available. If deployment succeeds but checks fail, report partial publication immediately. Retry the verified current release after correcting infrastructure. Use a newer corrective release for defects. Cache propagation may temporarily delay updates. Never disable signature checks to work around failures. If signing material is suspected exposed, stop, notify the owner and arrange a separately approved trust reset. Keep known-good bundles and protect drafts before switching. No application data migration, telemetry, new app network access or accepted debt.

## Implementation checkpoint

The owner separately authorised a dedicated owner-only GnuPG home, public key pin, signing-subkey transfer, Pages configuration and release-only deployment environments. The certification key stays local. Only the signing subkey went to the signing environment. Both environments restrict deployments to the release branch. Pages is configured for Actions. No deployment or release publication is authorised by this setup.

Standard passed 46 results. A disposable local repack of the previous bundle with new catalog metadata passed installation, search, rejection of a mismatched pin, untrusted signer and altered app, and an update through the converted bundle origin. The hosted SDK must still build and verify the actual new binary. AppStream validation passed with informational notes on the existing ID and absent content rating.

Seven offline publication checks passed. A local Python trace exercised 75 of 76 statement lines and both outcomes of each internal decision and loop, including implicit returns. The CLI entry was separately exercised in a read-only check against actual 0.3.0 GitHub records. Actionlint 1.7.12 passed. Both local builds passed all 46 results with the existing coverage gates. Independent review led to deployment-only concurrency, robust temporary key cleanup, file type checks before reads and readable public site permissions. The isolated repository tests passed again. Hosted tests, the production signing path, live Pages delivery and interactive software manager checks remain separate.
