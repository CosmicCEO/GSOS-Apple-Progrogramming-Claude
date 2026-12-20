# Toolbox decisions and facts

Tags as in `SKILL.md`. Facts marked `[doc]` come from Apple IIGS Toolbox Reference Volume 3 (chapter 49, TextEdit), "Toolbox Changes for System Software 6.0", and Byte Works "Toolbox Programming in C" (1992), Lessons 11 and 12. Nothing was copied from them.

## What the Toolbox already gives you

QuickDraw II, Window, Menu, Control and Dialog Managers, LineEdit, TextEdit, Font Manager, Print Manager, Scrap Manager, Standard File, Resource Manager; SANE for floating point. The work in a productivity app is the document engines, not a widget toolkit.

## TextEdit (tool 0x22): do not use it for a rich document body `[doc]`

- One ruler per record. `rulerList`: "only the first ruler is currently used". `fSingleFormat` must be 1. So alignment, indents, spacing and tabs cannot differ per paragraph.
- No horizontal scrolling. No wrapping around pictures.
- No undo call. Edits in TextEdit cannot reach an app-level undo stack.
- No tables (one record per cell would be needed).
- Left tabs only.
- Keeps its own text and style lists, so a second model to convert to and from.
- The System 6.0 TextEdit update lists only small fixes (scrolling past 64 KB, printable control characters, Command keys no longer swallowed). The limits above still apply in 6.0.1 `[doc]`; no sign that multiple rulers were added. Still `[verify]` on a real system.

Fine for small single-format areas (a notes pane).

## Use the standard tools for what they do well

| Job | Tool | Notes |
|---|---|---|
| Cut/copy/paste | Scrap Manager | Plain text in the public text scrap (type 0) so other IIgs programs can paste from you; styled data in a private scrap type. |
| Single-line fields | LineEdit | Grid formula bar, cell entry, dialog fields. |
| Open/save | Standard File | `SFGetFile` worked after `startdesk(640)` `[emu]` (L-013). |
| Edit menu ids | — | Undo 250, Cut 251, Copy 252, Paste 253, Clear 254 `[doc]`. |

## Behaviour to copy from TextEdit instead of inventing `[doc]`

Mouse selection with double click (word) and triple click (line); Command-arrow word, Option-arrow line start/end, Shift extends; delete and forward delete; smart cut and paste; caret blink from idle/null events, drawn in XOR; the dirty flag cleared on save.

## Window and drawing facts `[emu]`

- Frame `0xD5E4` + `SetDataSize` + `TaskMaster` → title, close, zoom, grow, vertical scroll, move all work (L-011).
- Underline: draw it yourself (L-010).
- Video: 640 mode. Colour in 640 is dithered pairs, so a UI of black, white and two grays is by design.
- Names that collide with Toolbox macros: `family`, `ok`, `topMost`, `NULL` (L-009).

## UI defaults that worked for a document app (a starting point, not a rule)

640 only; no toolbar (menu bar + Apple-key shortcuts); no printing in v1 (convert on a modern machine); slide list instead of thumbnails (titles in a left pane, Move Up/Down in a menu).
