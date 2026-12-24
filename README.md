# FernoPad

A local, tabbed plain-text editor for Linux with an optional Markdown preview. Direct autosave changes the file you opened. Use disposable examples while evaluating the project.

## Development and verification

Use a Linux system with a C++20 compiler, Linux headers with `STATX_MNT_ID`, Make, Qt 6.8+ development files for Core, GUI, Widgets, Print Support and Test, and qmake6. The preview and its tests use the Markdown reader in Qt GUI. Run `./verify.sh` from the checkout for the Standard checks. These also use Bash, Python 3, jq for the offline release checks and clang-format. Run `./verify.sh full` with Clang and LLVM for coverage. Inspect results under `build/`. No credentials or system installation needed on the development machine. The build depends on distribution libraries and has no downloaded modules or package lock.

See [the implementation plan](docs/PLAN-001.md) for scope and test evidence and [the design](docs/ADR-001.md) for dependency and packaging decisions.

## Run

From the checkout, run `./verify.sh` then `./build/app/linux-notepad`. Optional file arguments open in tabs. Start with a blank draft and type a short note. Quit and reopen to verify that the note returns. Use **File → Save as** to choose a new path. After that, every edit updates that file. Keep separate backups for important work.

Draft tabs show the first line as you type. **Save As** suggests that line as an editable filename with a `.txt` extension. Long headings are shortened and path separators become spaces. A blank first line keeps the numbered **Untitled** label and suggests a name like `Untitled 1.txt`. After saving, the tab and **Save As** use the current filename.

- **Ctrl+T** and **Ctrl+O** create or open tabs. **Ctrl+Tab** and **Ctrl+Shift+Tab** switch tabs in either direction. **Ctrl+W** explicitly closes a tab. Quitting retains the session.
- **Ctrl+S** saves, **Ctrl+Shift+S** chooses a different destination, **Ctrl+Alt+S** flushes all tabs. An unnamed tab stays private until assigned a path.
- **Ctrl+F** finds, **F3** and **Shift+F3** step through matches, **Ctrl+H** replaces and **Ctrl+G** goes to a line. Undo reverses an entire Replace All.
- **View** controls the document font, zoom and word wrap. Formatting choices leave file bytes alone. **Ctrl+P** opens the print dialog.

## Markdown preview

Type a heading like `# Field notes` and a line with `**bold text**`. Click the **M↓** icon at the right of the menu row to see the formatted note. Click the **lines** icon to edit again. **Ctrl+Shift+M** switches either way. Each tab keeps its own view until you restart, when all tabs open in Text.

- Preview works with drafts and any supported plain-text file. For a Markdown file, enter a name ending in `.md` or `.markdown` in Save As. Switching views leaves the file untouched. Autosave and Save As always write the original text, including Markdown punctuation.
- Preview is read-only. Copy gives you plain text from the visible selection. Print uses the visible view. Find, Replace and Go to Line return to the source. Zoom and document font apply to both views.
- Qt renders headings, emphasis, lists, quotes, code blocks and tables. Formatting can differ from GitHub. HTML rendering, opening links and loading images are disabled. Image descriptions appear as text when available.
- Large or complex notes may take time to render. Above 262,144 UTF-16 code units, the note stays in Text. Most characters use one unit and some, such as emoji, use two. Text editing is also available on Qt builds without Markdown support.

## File safety and recovery

Edit ordinary local files in trusted directories. Support covers UTF-8, optionally with a byte order mark, and marked UTF-16, with consistent LF, CRLF or CR endings. Mixed endings, binary content, links and protected metadata may require a separate copy. Autosave checks for conflicting changes. A simultaneous write in another program can still race the final check. Forced termination can lose the last pending edit.

If you see **Not saved**, close the affected tab or quit to see recovery options. The same options apply to plain text and Markdown.

- **Keep as Draft** saves the current text in a new private file without writing to the original again. When closing a tab, this keeps it open as a draft. When quitting, the draft reopens next time. Use **Save As** to give it a filename.
- **Retry** tries the same path. **Save As** lets you choose another file. If either fails, the tab stays open. **Cancel** or Escape returns to editing.
- **Discard Unsaved Edits** requires a second confirmation for that tab. It leaves previously saved files alone. This cannot undo edits that autosave already wrote. An older private draft may also reopen.

If only the tab list fails to save, **Quit without saving tab list** lets you exit after resolving all edits. You may need to reopen named files manually. FernoPad looks for private drafts on startup. If draft storage also fails, copy your text to a different editor and verify the copy before discarding anything.

**File → Open pre-edit copy** opens a separate draft of the named file before this session's first edit. Use it before closing the tab. Another session's first edit can replace this copy. Local data is unencrypted. Look under the following XDG roots, each in a `linux-notepad` subdirectory.

| Contents | Default parent |
| --- | --- |
| Temporary plain-text drafts and pre-edit copies | `~/.local/share` |
| Tab order, recent paths, active file and lock | `~/.local/state` |
| Document fonts, wrapping and theme | `~/.config` |

If the app reports incompatible state, stop it and preserve all three directories. Copy draft files elsewhere before opening them. Restore known-good metadata only after keeping the damaged files. If another instance owns the lock, use its File menu. Do not delete a live lock.

## Themes and packaging

Tabs share the title bar with the window controls. Click **+** beside the tabs to create a draft. Drag the empty area to move the window or double-click it to maximize or restore. Drag an edge or corner to resize. The window manager handles movement and resizing.

Choose **View → Theme** to change the editor and Markdown preview together. FernoPad starts in Light and remembers your last choice across restarts.

- **Light backgrounds** include Light, Paper, Lavender, Sea Glass, Rose, Sky and Sage.
- **Dark backgrounds** include Charcoal, Midnight, Forest, Plum, Espresso, Ember, Deep Ocean and OLED Black. OLED Black uses a pure black writing area.

Font choices are saved by file path and follow a draft through Save As.

For a native build without the test tools, start in the checkout and run the following commands.

```sh
mkdir -p build/app
cd build/app
qmake6 ../../notepad.pro PREFIX=/usr
make -j4
./linux-notepad
```

For a staging tree, run `make install INSTALL_ROOT="$PWD/stage"` from that build directory. Keep the staged files together. The binary depends on the local Qt libraries. Rebuild against the target distribution's development packages. The Standard checks also require `desktop-file-validate`. The [Red Shift icon](packaging/local.notepad.Editor.png) is embedded in the binary and installed under `share/icons/hicolor/512x512/apps` for the Linux launcher and software catalog.

## Flatpak builds and releases

For updates in Discover or CachyOS Package Installer, follow the [one-time setup for an existing bundle or a new installation](docs/UPDATES.md). Stable releases starting with 0.3.1 include catalog metadata. Manual downloads remain available.

The [Flatpak workflow](.github/workflows/flatpak.yml) builds on pull requests targeting `develop` and when a GitHub release or prerelease is published. It runs the Qt tests inside the KDE SDK, installs the x86-64 bundle and checks that the editor creates its first draft. The workflow stores the bundle and checksum in the Actions run for seven days. PRs have no release upload step.

For a release, set `VERSION` in [notepad.pro](notepad.pro) and add the matching newest release first in the [catalog metadata](packaging/local.notepad.Editor.metainfo.xml) before tagging. Use the matching tag, for example `v0.3.2` for `0.3.2`. Publish a mutable GitHub release from a commit containing this workflow. Use the GitHub website or an authenticated local GitHub CLI. Publishing with another workflow’s default token normally won't trigger this build. The two files appear after the build passes. For example, download both assets into one directory and run

```sh
sha256sum --check ferno-pad-0.3.2-x86_64.flatpak.sha256
flatpak install --user ./ferno-pad-0.3.2-x86_64.flatpak
flatpak run local.notepad.Editor
```

If publishing stops partway through, rerun only the failed job while its original artifact is available. It verifies existing assets and uploads missing ones. If an existing file differs, stop and investigate. The workflow never replaces a published asset. The original v0.1.0 release remains source-only.

For local builds, install Flatpak Builder and the KDE 6.11 SDK and runtime. From the repository root, use `flatpak-builder build/flatpak packaging/local.notepad.Editor.json` with an unused output directory. The [manifest](packaging/local.notepad.Editor.json) requests no general home or network access. The automated startup check does not cover interactive file portals, Save As, printing or other distributions.

See [architecture, testing and diagnostics](docs/ARCHITECTURE.md) for the save workflow and check details.

## License

The editor source is available under the [MIT License](LICENSE). Qt and other system libraries retain their own licenses.
