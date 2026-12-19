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

## Editing front end (GSX View, stages 1 to 4)

**L-015 · `[emu]` · The Toolbox click count did not give double and triple clicks.**
Symptom: double-click and triple-click both acted as single clicks. Fix: count clicks yourself from `when` and `where` (within `GetDblTime()` ticks and about 4 pixels), cycling 1, 2, 3. Worked in the emulator.

**L-016 · `[emu]` · Scrap Manager works after `startdesk(640)`.**
`ZeroScrap` / `PutScrap(len, 0, ptr)` / `GetScrapSize(0)` / `GetScrapHandle(0)` (under `HLock`) round-tripped plain text between the body and table cells. No separate Scrap startup was needed (compare L-013).

**L-017 · `[emu]` · Per-keystroke full repaint makes typing unusable.**
Cause: relayout and repaint of the whole page on every key. Fix in three steps, each tested: a per-face character width cache (a Toolbox width call per character is far too slow), repaint only the lines whose start, length, x, y or height changed, and an incremental layout in the core (`gx_layout_update`: re-lay out only the touched paragraphs and shift the rest). The host test compares every incremental result with a full layout over about 25,000 random edits `[host]`. Multi-byte edits (selection delete, paste) use a full repaint.

**L-018 · `[emu]` · Caret and selection by XOR.**
`InvertRect` draws and erases the caret and the selection. Hide it before any edit or scroll; every full repaint ends by drawing it again. Table text needs its own cell geometry (cell box from the row heights), and the caret in a cell works on that cell's story, not the body.

**L-019 · `[emu]` · Style commands and Save.**
Face toggling through `gx_story_format(GP_FACE)` and alignment through `gx_story_par_prop(GP_ALIGN)` work on body and cells; face changes need a width-cache and face-cache reset and a full repaint. `SFPutFile` works for Save As; written with `fopen("wb")`, so the ProDOS file type is whatever ORCA assigns `[verify]`. The built-in sample opens as read-only for Save (Save As instead).

**L-020 · `[emu]` · Shift-Tab did nothing.**
The Shift bit did not arrive with Tab in the emulator (cause not found; it may be the emulator host). Option-Tab and Apple-Tab work as "previous cell". Test any shifted special key on the target emulator before relying on it.

**L-021 · process · Test image per build.**
Each build gets a fresh volume (`GSX.SEGn`) from `mkorca_src.py --volume`; the emulator caches writes to an image, so eject the volume before reading saved shell output on the host. A `.po` and a `.2mg` of the same name are different files; save to the one you mounted.

**L-022 · `[emu]` · An agent can run the emulator: `cidergs-headless`.**
A headless build of the CiderGS/KEGS core (separate repo, local at `/Volumes/Mingus/Developer/cidergs-headless`) boots GS/OS 6.0.x, clicks, types, reads the text page and writes PNG screenshots, driven over JSON lines (`tools/cgh.py`). Verified: System 6.0 disk to Finder, Finder to ProDOS BASIC, `PRINT 2+3` read back as `5`; System Software 6.0.1 Harddisk (`s7d1`) plus the `BYTEWORKS` volume (`s7d2`), double-click `ORCA.Sys16` in the Developer window gives "ORCA/Shell 2.0.6, ORCA/C Disk Version 2.1.0". That is **not** 2.3.0 B1: the update package still has to be applied. No GSX build has been compiled this way yet.

**L-023 · `[emu]` · Emulator speed can silently fall to 1 MHz.**
In KEGS the right mouse button and F6 cycle the speed mode (Unlimited, 1, 2.8, ZipGS), software clearing the fast bit in `$C036` slows the CPU, and an active disk motor throttles it unless fast-disk emulation is on. `cidergs-headless` defaults to Unlimited (about 1060 simulated MHz measured), re-asserts the mode before every frame and ignores the other slow-downs; check `status.speed_flips_blocked` and `sim_mhz`. Also: ADB mouse button bit 1 (middle) halts the core; the status line "Code: RED" counts ignored halts (2 seen on the 6.0.1 hard disk, also with `--accurate`).

## Unchecked (do not rely on)

`[verify]` real hardware; Memory Manager use under a long document; speed; a ProDOS image read by an independent tool or by GS/OS itself (the image builder only has self-consistency tests); Print Manager.
