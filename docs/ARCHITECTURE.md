# FernoPad architecture

[ADR-001](ADR-001.md) records the approved design. [PLAN-001](PLAN-001.md) holds the roadmap, risk decisions, verification and debt status. The [README](../README.md) combines development, user guidance and recovery so setup and file locations have one source.

## Dependencies and deployment

The arrows show source dependencies. The desktop executable links the distribution's shared Qt libraries. The Flatpak recipe targets a separate KDE runtime. The app has no network client or update service.

```mermaid
flowchart TD
    Main[main.cpp] --> Window[Window, menus and themes]
    Window --> Strip[TitleStrip]
    Window --> Search[SearchBar]
    Window --> Page[Page and Writer]
    Window --> Markdown[MarkdownPreview]
    Window --> Session[Session]
    Session --> Storage[File operations]
    Page --> Storage
    Page --> Format[Text conversion]
    Search --> Widgets[Qt Widgets]
    Storage --> Linux[Linux filesystem]
```

- **Window** owns the tabs, actions, appearance, status and print settings. Qt parents own visual controls. Search uses the active page and groups Replace All in one undo block.
- **TitleStrip** hosts the tab bar, new-tab action and window buttons. The editor uses Qt's system move and resize requests so the Linux compositor performs these gestures. The tab bar and page stack share indices. Window updates the stack on tab moves before recording session order. The View menu contains the appearance controls.
- **Page** owns a document buffer, format, font, zoom, undo stack and last confirmed file version. A version combines bytes with device, inode, mode and group. A draft is an unnamed document backed by a private file. A pre-edit copy is the previous content of a named destination.
- **MarkdownPreview** is a shared read-only view. Each Page holds its mode in memory. Window renders the active source on entry to Markdown or return to a preview tab, and clears the preview on entry to Text. Commands that edit text are disabled during preview. Source searches return to Text. Only Page supplies save snapshots. See [ADR-003](ADR-003.md) and [PLAN-003](PLAN-003.md).
- **Writer** owns one worker thread. Only immutable snapshots travel to the worker. The page holds its outstanding result. While the worker is busy a dirty flag represents the newest edit in the live buffer. An explicit save or normal shutdown drains outstanding work. File loading, explicit Save As and metadata updates are synchronous. This design targets ordinary local notes and keeps full documents in memory.
- **Session** owns the lock and versioned JSON files. Storage roots are provided at construction. A second launch reports the lock. A missing draft reference can be recovered by enumerating private draft files. Never treat a missing named document as permission to recreate it.

## Save lifecycle

```mermaid
stateDiagram-v2
    [*] --> Saved : load or create
    Saved --> Writing : edit
    Writing --> Pending : newer edit
    Pending --> Writing : commit and schedule latest
    Writing --> Saved : verified durable save
    Writing --> Blocked : error or conflict
    Pending --> Blocked : error or conflict
    Blocked --> Writing : explicit retry
    Blocked --> Saved : save to another file or new private draft
    Blocked --> [*] : confirmed discard and successful close
    Saved --> [*] : close
```

The editor records a pre-edit copy before the first named write. Storage stages a sibling, compares bytes and identities, applies required permissions, syncs, replaces the target and syncs the directory. A post-replacement sync failure retains the observed version for reconciliation. A failure on the backup cannot replace the document's identity. A failed Save As keeps the prior path until file commitment. If session recording then fails, the new file exists and the old draft stays recoverable. Close requires confirmed discard for a nonempty draft. Cleanup checks the saved version before removing that private file.

## Verification and diagnostics

Use `./verify.sh full` from the repository root. It stages the binary, desktop file and icon under a temporary home. It uses the offscreen Qt platform and synthetic fixtures. The coverage report is `build/coverage/coverage.json`. File storage, text format, session and page autosave each require 95% line and 90% branch coverage. Window and menu interactions use workflow tests, including keyboard input, save cancellation, partial failure, discarded drafts, a forced process exit and PDF printing. The offscreen dialog harness omits desktop layout size negotiation. Review actual window placement, assistive tools, native dialogs, clipboard and printers separately on a real desktop.

For UI previews run `NOTEPAD_TEST_PREVIEWS=1 ./verify.sh`. Each theme renders a synthetic note under `build/`. The narrow preview checks tab overflow. For scaling run `QT_SCALE_FACTOR=1.5 ./verify.sh`. The check script exits nonzero on errors. Keep test outputs local.

The editor shows affected paths and actionable errors in the current session only. To avoid retaining user filenames and text in additional files, it has no persistent application log or telemetry. Development evidence comes from isolated test output and debugger runs on synthetic data. For a report include the build revision, Qt version, desktop, operation and a synthetic reproduction. Keep documents, actual paths, session files and dumps private. See the README for recovery.

## Close and recovery

Tab and window close drain each affected page before deciding whether to prompt. Recovery uses the same exclusive creation, encoding and verification as Save As at a fresh private path. Neither the previous file nor its backup is retired by this conversion. A previously saved draft can therefore reappear through orphan discovery. A failed recovery write leaves the text available. A successful one rebinds the page to the private draft.

Confirming discard during quit leaves that page in memory until the whole window closes. Cancelling any later decision preserves it. Only after every page has been resolved can the owner explicitly quit without recording the tab list. A failed session update never suppresses a later retry. An individual tab still requires a successful session update before removal.

## Flatpak file replacement

On Linux the document portal can add a virtual host-path attribute to every file it exposes. The storage check accepts that name only when it is the entire attribute list and the descriptor's mount ID identifies a `fuse.portal` mount. No host-path value is read. Building requires Linux headers with statx and STATX_MNT_ID. Other attributes and unknown mount identities still block replacement, including when the kernel cannot report the ID or the mount table is inaccessible. See [PLAN-004](PLAN-004.md).

For an optional integration test, use `python3 -IB tests/portal/check.py` on a Linux desktop with a running document portal, dbus-python, a C++20 compiler and Qt6Core development files available via pkg-config. This compiles a temporary storage probe and grants the synthetic application ID `org.example.FernoPadTest` access to three disposable documents. The test revokes those temporary exports on exit. It runs separately from the isolated offscreen suite.
