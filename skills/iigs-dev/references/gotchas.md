# Gotchas and lessons

Format: `L-nnn` · tag · symptom → cause → fix. Tags are defined in `SKILL.md`. Add new entries at the end; never renumber.
All `[emu]` items come from ORCA/C 2.3.0 B1 on GS/OS 6.0.1 in CiderGS.

## Compiler and numbers

**L-001 · `[emu]` · `double` is SANE extended, not IEEE.**
Symptom: bytes at `&v` for 1.0 print as `00 00 00 00 00 00 00 80`. Cause: ORCA/C passes `double` in SANE extended form. A byte copy of a double is wrong when you store IEEE binary64.
Fix: encode and decode arithmetically (`frexp`, `ldexp`, `floor`). The GSX helpers are `gx_wb_f64` / `gx_rb_f64`; tested against `memcpy` for about 600k values on the host `[host]`.

**L-002 · `[emu]` · Decimal literals live in extended precision.**
Symptom: `double == 1.01` is false after a correct round trip. Fix: compare against a `double` variable, not a literal.

**L-003 · `[emu]` · No `memmem`.**
Symptom: "type conflict" errors in test code. Cause: GNU extension, absent from ORCA's `string.h`. Fix: provide your own (GSX: `ondevice/t.h`).

**L-004 · `[emu]` · `int` 16 bits, `long` 32 bits.**
The core's explicit-width types held with no changes. Keep using them.

## Linker and segments

**L-005 · `[emu]` · A code segment cannot pass 64 KB.**
Symptom: "Code exceeds code bank size" on a 200 KB segment. Fix: one `segment "NAME";` per file after the leading `#include` lines; split the largest files at function boundaries (a line `}` followed by a non-indented line). Object code per file was about 50–60 KB for the two biggest. Segment names stay ≤10 characters (the script uses a 9-character stem plus a digit).

## ProDOS and the ORCA shell

**L-006 · `[emu]` · Root directory holds at most 51 entries.**
Symptom: "Error writing ...root" during compile. Cause: compiler output fills the volume root. Fix: keep sources and output in a `/SRC` subdirectory, which can grow.

**L-007 · `[emu]` · `EXEC` only changes the shell's current language.**
Symptom: `exec compall` → "unknown parameters on line". Fix: run `compall`, or `execute compall`.

**L-008 · `[emu]` · Run executables by name.**
`gsxsmoke.exe`, `tword.exe`, … are run by typing their names, not with `EXEC`.

**L-012 · `[host]` · ProDOS source naming (staging rules).**
Names ≤15 characters, no `_`; `gsx_grid_int.h` → `GSXGRIDINT.H`. Rewrite `#include` lines to match. Text uses CR line endings and ASCII only. File type `$B0` (source) with aux `$0008` = C, `$0006` = shell EXEC script; plain text `$04`.

## Toolbox headers

**L-009 · `[emu]` · Toolbox macros collide with your identifiers.**
Symptom: 345 compile errors after adding a struct field `family`. Cause: `control.h` has `#define family 0x007F`. Fix: renamed to `fam`. Also watch `ok` (`dialog.h`), `topMost`, `NULL`. Rule: grep the Toolbox headers before naming a core identifier.

## UI behaviour

**L-010 · `[emu]` · Underline face bit did not show.**
Fix: draw the underline yourself (`GetPen` then `LineTo`).

**L-011 · `[emu]` · Window frame `0xD5E4` + `SetDataSize` + `TaskMaster`.**
Gives title, close, zoom, grow, vertical scroll and move with working scroll, resize, zoom and move. The core layout width was fixed at 600 px, so there is no reflow on resize yet.

**L-013 · `[emu]` · `SFGetFile` works after `startdesk(640)`.**
No separate Standard File startup was needed.

## Speed

**L-014 · `[emu]` · Emulated runs are slow.**
`test_edit` (3000 random edits) takes minutes. Shorten loops on device through a test header switch (`ondevice/t.h`). Do not read slowness as a hang until you have waited.

## Unchecked (do not rely on)

`[verify]` real hardware; Memory Manager use under a long document; speed; a ProDOS image read by an independent tool or by GS/OS itself (the image builder only has self-consistency tests); Print Manager.
