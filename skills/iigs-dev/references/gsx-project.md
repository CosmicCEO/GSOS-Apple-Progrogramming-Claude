# GSX project snapshot

A concept for a native office suite for the Apple IIgs: Word, Grid (spreadsheet) and Deck (slides) sharing one document core and one compact chunked file format, plus a host-side bridge to docx/xlsx/pptx/csv.

## Status (as of this snapshot)

- Portable C core compiles with ORCA/C 2.3.0 B1; suites pass in CiderGS: smoke 37/37, Word 364/364, Grid 304/304, Deck 53/53 `[emu]`. Real hardware untested.
- GSX View (`platform/gsxview.c`) runs in the emulator: Standard File open, styled text and tables, scroll bar, resize, zoom. Viewer only. Font sizes ignored. No editing `[emu]`.
- `platform/gsxword.c` is an old sketch that was never compiled. Treat as superseded.
- Host bridge (Python stdlib): docx, xlsx, pptx, csv, txt ↔ GSX with a loss report; cross-checked by reading output with python-docx, openpyxl, python-pptx `[host]`.
- ProDOS image builder (`.po`/`.hdv`/`.2mg`, up to 32 MiB) and verifier: self-consistency tests only.

## Scope (locked)

| Module | In | Out |
|---|---|---|
| Word | styled text, paragraph/character styles, tables, headers/footers, footnotes | charts, equations, floating layout, text wrap, track changes |
| Spreadsheet | grid, number formats, core functions on SANE, sorting, tables shared with Word | charts, pivots, macros |
| Slides | masters/layouts, text and image placeholders, few shapes, transitions only, full-screen show | animations, SmartArt, audio/video |

Dropped: draw/art, page layout, telecom, database, OpenType/outline fonts. No OS modifications.

## Architecture

1. Portable C core: document model, one story engine, calc engine, undo (snapshot-based, shared blocks), command table, display-list layout.
2. Thin Toolbox UI layer.
3. GSX interchange format: small chunked file, one for all three apps (`docs/gsx-interchange-spec.md`).
4. Host bridge.

Story = text run with paragraph and character formatting; used for Word bodies, table cells, footnotes, headers, slide text. Tables share one grid structure between Word and Grid. Every action is a registered command.

Core files: `gsx_base`, `gsx_story`, `gsx_common`, `gsx_word`, `gsx_layout`, `gsx_grid`, `gsx_formula`, `gsx_deck`, `gsx_macroman.inc`. Tools: `gsxconv` (GSX ↔ `gsxt` text), `mkprodos.py`, `mkorca_src.py`, `gen_macroman.py`.

## Open items (carry forward)

- Incremental layout (re-lay out only the edited paragraph and what moves).
- Selection, Cut/Copy/Paste/Clear through Scrap Manager; caret in table cells; style commands; Save.
- Reflow on window resize (width fixed at 600 px).
- Real-hardware run; Memory Manager measurements; speed.
- Independent mount of the ProDOS image.
- Estimate: about 0.9–1.5 person-years (10–14 months, team of two). `[verify]`

## Repository hygiene problem

Eighteen working copies exist (`gsx-repo` … `gsx-repo18`) with diverged docs: two versions of `on-device-notes.md` (the later adds the Toolbox findings). The latest copy (`gsx-repo18`) is the best base. Pick one canonical repo, put it under git, and archive the rest.
