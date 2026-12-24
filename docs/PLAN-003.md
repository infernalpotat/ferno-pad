# PLAN-003 · Switch between text and Markdown

**Approved for local implementation by the owner on 23 December 2026.** Includes the preview limits and residual risks below. The project is substantial and carries high data risk due to direct autosave. This is a standard UI feature with high-risk boundaries because it renders untrusted documents and changes how commands target the editor. It expands [PLAN-001](PLAN-001.md) and requires the narrow design change in [ADR-003](ADR-003.md).

## What the user will see

- A pair of icons for **Text** and **Markdown** on the right of the existing menu row and **Ctrl+Shift+M** toggle the active tab. Every tab starts in Text, including after restart. Opening a file never triggers rendering. Mode follows the tab when switching or reordering.
- Text remains the editable source. Markdown shows a selectable, read-only preview of the current buffer, including headings, emphasis, lists, quotes, code and tables. Use the existing themes, zoom and document font. Return to the same selection, scroll position and undo history. No separate toolbar.
- Copy and Select All work in the visible document. Print the visible view. Find, Replace and Go to Line return to Text before targeting the source. Close any active search panel on entering preview. Disable editing commands in preview. Preserve keyboard access, visible mode and save feedback.
- Any tab, including a draft, can be previewed. Save, Save As and autosave always use the original source, encoding and line endings. Existing filename suggestions and session format stay unchanged. Add a Markdown file filter for .md and .markdown alongside the existing filters.

## Safeguards and limits

Render a separate snapshot using shared Qt. Disable HTML interpretation, navigation, inline images and external resource loading, including local files and data URLs. Display image descriptions where available. Keep link labels readable. No network access, new packages, editor conversion, live split view or changes to storage, permissions or session preferences.

Source remains available if rendering is unsupported or fails. Qt formatting can differ from GitHub and complex input can be slow or consume memory. Render only on request, use a bounded input size with a clear message for oversized notes, and test large and malformed documents. Preview is disposable. Switching must never trigger a write or discard pending changes. Preserve existing conflict and recovery handling. Reverting to the previous build requires no data migration.

## Work and verification

Start a local codex/markdown-preview branch from develop. One verified feature commit covers tests, implementation, documentation and the approved decision. No push, integration, release or deployment.

1. Establish a failing test for the missing switch. Check preview rendering and inert resources, including file, network and embedded images, links, HTML and malformed input. Verify safety during display, copying and printing.
2. Test independent tabs and focus, keyboard and menu actions, edits between previews, undo, selection, scroll, drafts, Save As, pending writes, conflicts and byte preservation with disposable fixtures only. Verify restart and switching with no edits.
3. Run focused checks, then `./verify.sh full`, check critical floors, all themes, narrow layouts, Breeze and Fusion at normal and enlarged scale. Review source and tests separately, including independent read-only review. Document any gaps.

Baseline 23 December 2026 · Clean release 051e71a and develop eeacfbe have identical trees. Qt 6.12.1 has Markdown reading enabled. The unchanged Standard suite passed all 31 results in an isolated home. Work started on codex/markdown-preview.

## Local verification · 23 December 2026

The owner subsequently requested icons in place of text labels. The lines and M↓ icons have accessible names, hover hints and distinct checked backgrounds. The preview limit is 262,144 UTF-16 units, excluding the editor’s implicit final separator. It bounds input, without guaranteeing render time on complex documents.

The switch test first failed on the absent controls and then on missing icons. Independent source and test review identified two issues, both reproduced locally. Adjacent identical images shared one formatting span, and Ctrl+wheel in Qt’s read-only view changed the font independently of the editor. Preserve each description and use ordinary scroll handling. Qt can also insert an empty leading paragraph in a header after fenced code. Removing only that empty paragraph and applying header formatting fixed alignment. Regression tests cover all three cases. Qt may omit an image with no description entirely.

Full GCC and Clang suites each passed 36 results with isolated homes and synthetic notes. LLVM initially reported a mismatched profile for the generated Window translation helper. Using the existing explicit translation context resolved it. The clean run measured 90.56% lines and 83.62% branches overall, with 99.14% lines and 90.62% branches for markdown.cpp. All critical floors passed. Preview tests include local file access monitoring, inert links and images, plain clipboard output offscreen, PDF printing, pending autosave, external changes, Save As, draft restoration and malformed and oversized notes.

Breeze and Fusion each passed all 36 results at normal and 150% scaling. The Markdown and layout scenarios passed in an isolated virtual KWin Wayland session with Breeze. The previous portal registration warning recurred. Native portals, physical printing, screen readers, versions of Qt other than 6.12.1, builds without Markdown and the Flatpak runtime were not tested for this change. No new dependencies, accepted debt, installation, integration or publication.
