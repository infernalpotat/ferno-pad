# PLAN-001 · Linux Notepad

**Approved for local implementation · 22 December 2026.** Production. The owner chose the offline plain-text scope, direct autosave with recovery and external-change checks, and packaging across Linux distributions as a priority. The owner approved this enhanced plan, local Git sequence, stated residual risks and [technology and design](ADR-001.md) on 22 December 2026. Authority covers local work through this plan only. This proposal grants no authority to edit personal files during development, install system packages, integrate branches or publish anything.

## Outcome

Open the editor and start typing immediately. Switch between notes without losing work. Return after a restart, choose a permanent file for a draft and keep editing it. The interface should feel familiar to users of modern Notepad.

The project and initial build are both substantial. They combine a desktop interface, text editing, durable storage and recovery. Both carry high data risk because automatic writes can propagate mistakes to existing documents.

Scope follows the owner's plain-text decision. Exclude Markdown rendering, spellchecking, autocorrect, cloud AI, telemetry and account integration. English UI. Target local Linux desktop files and ordinary notes, excluding concurrent collaborative editing and network filesystems.

## Acceptance scenarios

| Workflow | Observable result |
| --- | --- |
| Start and resume | Restore the previous tabs in order and select the last active document. Start with one focused blank tab when none can be opened. Report inaccessible files without creating replacements. |
| Work in tabs | Create, open, reorder, switch and close documents with mouse and keyboard. Opening the same file twice selects its tab. Distinguish files with identical names. Keep selections and undo histories separate. |
| Edit | Support undo, redo, cut, copy, paste, delete, select all, date and time insertion, go to line, zoom and familiar shortcuts. Show line, column, character count, zoom, encoding, line ending and save state. Support page setup and printing. |
| Find and replace | Search forward and backward, match case or whole words, and optionally wrap around. Show no-match feedback. Replace one or all in the active tab. One undo reverses Replace All, including when the replacement contains the search text. |
| Set appearance | Toggle wrapping without changing file contents. Remember font family, style and size separately for each document. Provide light, charcoal, midnight, forest and warm paper palettes with coordinated menus, tabs, selections and focus. Remember the chosen theme. |
| Keep drafts | Each new document gets its own private temporary file. Queue a save on every edit, including undo and paste. Restore drafts after quitting. Require confirmation before discarding a nonempty draft on explicit tab close. |
| Autosave named files | Update the actual file after edits without waiting for Save or a pause in typing. Allow pending writes to combine while retaining the newest revision. Save flushes pending work. Offer Save All, recent files and an explicit way to recover the previous version. |
| Save As | Cancellation or failure keeps the current tab and its backing file. Confirm replacement of an existing destination. Switch future saves only after the new copy is durable. Retire a draft only after the session records the new location. Save As on a named file leaves its previous path intact. |
| Protect text | Round-trip Unicode, blank lines, tabs, trailing spaces and final newline presence. Preserve UTF-8 with or without BOM, BOM-marked UTF-16 and consistent LF, CRLF or CR endings. Detect unsupported or lossy inputs before editing and explain the limitation. |

## Storage and recovery proposal

Use the Linux [XDG directories](https://specifications.freedesktop.org/basedir/latest/) for private drafts under data, session metadata under state and preferences under config. A draft is temporary in ownership, but must survive logout and reboot. Restrict directories to the current user and files to owner read/write. Text and session paths remain local and unencrypted. Keep font choices out of text files. Validate versioned metadata before use and preserve unknown or damaged records. Find unreferenced drafts after interruption and offer recovery without overwriting originals.

| Failure or interruption | Safeguard and recovery |
| --- | --- |
| Disk full, permission denied, missing directory | Preserve the previous file and current buffer. Show which tab could not save. Allow retry or Save As. Block a normal close that would lose work. |
| Two instances or competing writes | Lock the session. Serialize writes, track revisions and never report a newer edit saved on an older completion. Check the destination again before committing. On conflict, keep both versions and offer Save As. |
| Broken links, special files or unsafe permissions | Require regular files in trusted local directories. Refuse unsafe replacement, including symlinks, hard links and metadata that cannot be preserved safely. Offer a separate file. |
| Crash during a write | Prepare and sync a private sibling, verify it, use atomic replacement and sync the directory. If durability is uncertain after replacement, reconcile against disk before retrying. Retain recovery evidence. |
| Quit during editing | Finish pending writes before exit. A forced kill can lose edits still waiting for disk. On restart distinguish the last confirmed save from recoverable content. |
| Faulty upgrade or damaged session | Stop writes to incompatible records. Keep source files and drafts independently readable. Roll back by stopping the app, retaining data and opening copies in another editor. Never silently reset a session. |

Testing uses isolated homes, synthetic documents and temporary destinations. No real document, printer, clipboard or live desktop settings are needed for automated checks.

## Decision and residual risks

The owner approved this scope and roadmap, the proposed storage design, dependency and packaging choices in ADR-001 and these remaining risks. Direct autosave replaces the contents of files opened for editing. Undo helps with accidental edits while a tab is open. Keep a private pre-edit copy for each edited named file until its tab closes or the next editing session supersedes it. Make recovery open a distinct draft. Save As over an existing destination requires explicit in-app confirmation. Never use an existing personal document as a test.

The owner chose direct saves over saving only session copies. Other programs can see intermediate text. Checking for changes cannot exclude another program writing between the last check and replacement. Local copies use disk space and are readable by the same account. A recent edit may still be in memory at power loss. The proposed safeguards reduce these risks without claiming version history or a backup service.

## Implementation roadmap and evidence

Baseline on 22 December 2026 was an empty repository on unborn master, no remotes, commits, other worktrees, tracked files, checks or CI. No develop branch exists. Approved local Git sequence is a planning baseline on develop after approval, then codex/linux-notepad from that baseline for verified work. No merge, release or push.

| Approved increment | Evidence required before completion | Status |
| --- | --- | --- |
| docs(plan) · Record approved scope and design | Inspect links, approval boundaries and clean baseline | Approved |
| feat(storage) · Preserve files, drafts and sessions | Test-first round trips, generated Unicode cases, format rejection, metadata, conflict detection, permissions, write and sync faults, interrupted saves, damaged state, lock contention and rollback | Verified locally with GCC 16 and Clang 23. Nine Qt Test results including setup and teardown. Format 100% lines and branches, session 100% and 91.89%, storage 98.81% and 98.18%. Synthetic faults include failed writes and sync before and after replacement. |
| feat(editor) · Edit and recover tabbed documents | Test launch, new tab, switching, close, forced termination, in-flight saves, Save As cancellation and failure, multi-file partial failures, recovery, undo and search boundaries | Verified native build and 19 passing Qt Test results. Page autosave 98.46% lines and 90.91% branches. Independent review identified stale draft removal, permissions before verification, nontext overwrite and post-rename retry. Addressed with version checks, private staging, format validation and retry reconciliation. |
| feat(desktop) · Complete appearance and Linux integration | Exercise themes, fonts, zoom, accessibility, keyboard, scaling, printing to an isolated file, staged install, launcher and packaging checks | Pending |

Run focused checks per change. Provide one automated Standard command for a clean build, formatting, analysis, structure, unit, integration, regression and documentation checks. Full adds coverage per critical component (95% lines and 90% branches), contracts, architecture, security and end-to-end checks. Add stress, crash and fault injection for integrity. Review implementation and tests separately and obtain read-only independent review. Record observations and any unverified native sessions, distributions or tools. No lowering of gates.

## Resume point

Owner approval recorded. On resumption reconcile the working tree, approvals, dependencies and tests. A failed phase stays uncommitted until corrected. Record actual checks, deviations, risks, commits and final review here.
