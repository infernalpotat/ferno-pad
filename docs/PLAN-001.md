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

Baseline on 22 December 2026 was an empty repository on unborn master, no remotes, commits, other worktrees, tracked files, checks or CI. There was no develop branch. Approved local Git sequence is a planning baseline on develop after approval, then codex/linux-notepad from that baseline for verified work. No merge, release or push.

| Approved increment | Evidence required before completion | Status |
| --- | --- | --- |
| docs(plan) · Record approved scope and design | Inspect links, approval boundaries and clean baseline | Recorded in `6294c60` on develop. |
| feat(storage) · Preserve files, drafts and sessions | Test-first round trips, generated Unicode cases, format rejection, metadata, conflict detection, permissions, write and sync faults, interrupted saves, damaged state, lock contention and rollback | `b1c868d` verified locally with GCC 16 and Clang 23. Nine Qt Test results including setup and teardown. Format 100% lines and branches, session 100% and 91.89%, storage 98.81% and 98.18%. Synthetic faults include failed writes and sync before and after replacement. |
| feat(editor) · Edit and recover tabbed documents | Test launch, new tab, switching, close, forced termination, in-flight saves, Save As cancellation and failure, multi-file partial failures, recovery, undo and search boundaries | `04d88ce` verified native build and 19 passing Qt Test results. Page autosave 98.46% lines and 90.91% branches. Independent review identified stale draft removal, permissions before verification, nontext overwrite and post-rename retry. Addressed with version checks, private staging, format validation and retry reconciliation. |
| feat(desktop) · Complete appearance and Linux integration | Exercise themes, fonts, zoom, accessibility, keyboard, scaling, printing to an isolated file, staged install, launcher and packaging checks | Native staging and offscreen workflow checks passed. Flatpak recipe supplied, runtime unverified. |

Run focused checks per change. Provide one automated Standard command for a clean build, formatting, analysis, structure, unit, integration, regression and documentation checks. Full adds coverage per critical component (95% lines and 90% branches), contracts, architecture, security and end-to-end checks. Add stress, crash and fault injection for integrity. Review implementation and tests separately and obtain read-only independent review. Record observations and any unverified native sessions, distributions or tools. No lowering of gates.

## Local review · 22 December 2026

The approved local build is implemented. The roadmap above doubles as the project progress record. The [architecture overview](ARCHITECTURE.md) combines the glossary, runtime and diagnostic notes. No approved debt or changes to global standards. No integration or publication.

- Ran `./verify.sh full` on CachyOS x86-64. Both GCC and Clang builds produced 26 passing Qt Test results each, including setup and teardown. Repeated Standard checks at 150% scaling, also 26 passing. The Qt offscreen backend was used. Appearance tests generated previews with synthetic notes. Keyboard selection, search, focus, save cancellation, explicit discard, partial Save All, tab order, separate fonts, recovery after an abrupt child exit, 150 rapid edits and print-to-PDF passed.
- LLVM source coverage across measured src files was 87.82% lines and 81.22% branches. Critical format was 100% and 100%, storage 98.00% and 93.44%, session 100% and 91.89%, page 98.53% and 90.91%. The Full script enforces each floor on those components. Presentation and menu actions use additional scenario checks. Entry point coverage is separate from these numbers.
- Independent review and targeted re-review led to draft cleanup guards, staging metadata checks, format guards and post-replacement retry handling. A backup directory sync failure originally poisoned retry by returning the backup identity. A failing regression reproduced this. The corrected worker distinguishes that error from the destination failure. The separate source and test reviews retained regression protection.
- A standalone Clang analyzer flagged Qt callback ownership under the original invocation. Replaced it with a context-bound zero-delay Qt task on the same serial thread. Re-analysis was clean. The 26-result GCC AddressSanitizer, LeakSanitizer and UndefinedBehaviorSanitizer run passed with an isolated home outside the sandbox after sandbox restrictions prevented leak inspection. A subsequent appearance-only palette adjustment was covered by the final Full run. No warning suppressions. Automated dedicated secret scanning was unavailable. Used staged pattern checks and manual review.
- Desktop entry validation, SVG parsing, manifest JSON parsing, native staged installation and a fresh build using only files in the Flatpak recipe passed. The staged executable opened a synthetic Unicode filename and left its CRLF bytes intact. No personal files were used. A second distribution, Flatpak Builder and KDE SDK, real Wayland or X11 interaction, native portals, screen reader and physical printing remain unverified. Do not infer distribution readiness from native staging.
- Remaining risks are the accepted autosave timing, external writer race, unencrypted recovery copies and limits of ordinary local file handling. Reconcile the checkout and approvals before expanding scope.

## Follow-up · Integrated tab and title bar · 22 December 2026

The owner chose a single row for tabs and custom Linux window controls. This standard, moderate-risk UI change continues on `codex/linux-notepad` from `5cd3fa6`. The project remains substantial with high data risk. No file, preference schema, dependency or recovery policy changes. Kept existing theme choices and visible autosave feedback. A separate native title bar would have retained compositor-provided controls at the cost of another row.

- The original 26 results passed before the change. Both new layout and title-control tests failed against the old interface. Existing tab tests now target the visible tab bar. The layout checks also exercise reordering, overflow, closing another tab, reverse keyboard navigation and status text.
- Full checks passed with 28 Qt Test results on both builds. Overall measured coverage was 88.79% lines and 81.84% branches, with all critical thresholds met. Standard checks at 150% scale passed. Inspected five theme previews and the narrow layout.
- In an isolated virtual KWin Wayland session, initial keyboard input preceded activation. Added an explicit window activation check before key input. The layout, window-control, keyboard and appearance scenarios passed on rerun. Maximize, restore, minimize, close with a pending edit and resize cursor regions were exercised. Physical dragging, compositor snap behavior, X11 and assistive software remain unverified.

## Follow-up · Draft tab titles

The owner requested live first-line titles until Save As. This small, low-risk UI change uses the same title in the tab and close prompt. Blank first lines keep their numbered fallback. Draft text stays out of the desktop window title. Storage and session formats are unchanged.

The new test failed on the previous numbered title, then passed for editing, undo, Unicode, long and blank lines, reordered tabs, restoration and Save As. All 29 Qt Test results passed with GCC, Clang and at 150% scaling. Critical coverage thresholds passed. Inspected the Charcoal preview offscreen.

## Follow-up · Save As suggestions and status bar

The owner requested first-line filename suggestions and a flat status bar. These small UI changes leave storage and overwrite confirmation unchanged. Drafts suggest an editable text filename from up to 80 UTF-16 code units of the first line, independent of tab width. The dialog treats path separators as spaces. Named files retain their current path. Removed the top border across all five themes.

Both new checks failed before implementation. All 30 Qt Test results passed with GCC, Clang and at 150% scaling. Critical coverage thresholds passed. Checked cancellation, an edited destination, Unicode, blank and long headings, path-like text, restoration of the named path in the picker and the top edge of every theme. Inspected the Forest preview. Tests used Qt's offscreen dialog. Desktop portals remain unverified.

An additional offscreen run with the Breeze style passed the suggestion and appearance checks. The unrelated tab-position assertion in `streamlinedLayout` failed both on the unchanged baseline `2a74c15` and with these changes. Kept the assertion and recorded this for separate investigation.

## Follow-up · Breeze tab position

Reproduced on `ff866f2`. Breeze requested an empty default menu bar above the custom title strip. Shared menu padding gave that bar four pixels of height. The test also measured the empty bar. Requesting the same bar with Fusion reproduced the offset. Scoped padding to the visible command row and targeted that row in menu tests. The layout test checks the top edge before and after requesting the default bar, along with the existing tab, menu and editor order.

All 30 results passed with Breeze on GCC and Clang, with the default style, and at 150% with Breeze and Fusion. Critical coverage thresholds passed. Inspected the Breeze preview. Layout, title controls, keyboard navigation and appearance passed in an isolated virtual KWin Wayland session with Breeze. The temporary session reported desktop portal and PipeWire warnings. These checks did not use the file portal.

## Pre-release file and session review

The owner approved two scoped corrections from independent review. Tests reproduced both issues with disposable files. A mix of CRLF and lone CR survived the encoding round trip, allowing Save As to replace a destination that the editor could not reopen reliably. Reject residual CR after normalization before creating the backup or writing the destination. A failed directory sync could leave an outdated active tab on disk. A pending session write now bypasses the unchanged-state shortcut until it succeeds. No storage format changed.

The new tests failed before the fixes. Both builds passed 31 Qt Test results with all critical coverage floors met. The offscreen test checks the modal warning and skips its unsupported native sizing event. The actual dialog, file guards and UI also passed in an isolated virtual KWin session. The same host portal registration warning occurred during keyboard testing.

## First public source candidate

The owner chose the MIT license, a source-only v0.1.0 release on GitHub and a permanent default branch named `release` in the production role. The task PR targets `develop`. After approved squash integration, create `release` at the identical reviewed commit and apply an annotated tag only with release approval. Publication needs separate approval. There is no binary deployment or Flatpak publication in scope.

The nine original commits were preserved locally. Their public equivalents use the GitHub no-reply identity and have identical file trees. The earlier commit references above use the public IDs. Independent re-review cleared both pre-release findings. The application version comes from `notepad.pro`.

## More theme presets

The owner requested all ten additional palettes. This small, low-risk appearance change adds five light and five dark choices to the existing View → Theme menu. The original five palettes, Light default, saved names, document handling and preference format stay unchanged. The menu lists the lighter backgrounds first. The same choice applies to Text and Markdown. No new setting or dependency.

The original 45 results passed before the change. The expanded tests caught the missing Lavender action before implementation. Full passed 46 results under both compilers. The 46 also passed under Breeze and Fusion at 100% and 150% scaling. Checked the fifteen distinct backgrounds, swatches, selection state, restoration, Markdown palette and flat status bar. The offscreen keyboard check selected the last entry at both scales. Captured both views for all fifteen presets. For the ten additions, calculated minimum contrast exceeded 5:1 for main and muted text on canvas, surface, hover and title colours, 4.8:1 for white on accent and 3:1 for accent against canvas, surface and title. These are palette checks only. Screen reader interaction and packaged desktop rendering remain unverified.
