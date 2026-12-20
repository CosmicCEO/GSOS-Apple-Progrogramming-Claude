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
`test_edit` (3000 random edits) takes minutes at 1 MHz or on a stock emulator. Headless at ZipGS 128 the whole suite takes seconds (L-022). Shorten loops on device through a test header switch (`ondevice/t.h`). Do not read slowness as a hang until you have waited.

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
`tools/cidergs-headless/` (a headless build of the CiderGS/KEGS core, GPL-3.0) boots GS/OS 6.0.x, clicks, types, reads RAM and the text page, and writes PNG screenshots, driven over JSON lines (`tools/cgh.py`, `tools/orca.py`). Verified end to end on `GSX.SEG19` (commit `00f2733`): `execute compall` 0 errors, `gsxsmoke.exe` 37/0, `tword.exe` 364/0, `tgrid.exe` 304/0, `tdeck.exe` 53/0, 12 s wall in total at ZipGS 128. Compiler banner: `ORCA/C 2.3.0 B1`. Setup and commands: `references/headless.md`. The earlier rule "no agent can run the emulator, only the user mounts images and reports PASS or FAIL" no longer holds. Real hardware is still unchecked.

**L-023 · `[emu]` · Emulator speed can silently fall to 1 MHz.**
In KEGS the right mouse button and F6 cycle the speed mode (Unlimited, 1, 2.8, ZipGS), software clearing the fast bit in `$C036` slows the CPU, and an active disk motor throttles it unless fast-disk emulation is on. `cidergs-headless` re-asserts the mode before every frame and ignores the other slow-downs; check `status.speed_flips_blocked`, `status.sim_mhz` and `status.limit_speed`. Also: ADB mouse button bit 1 (middle) halts the core; the status line "Code: RED" counts ignored halts (2 seen on the 6.0.1 hard disk, also with `--accurate`, not growing during builds).

**L-024 · `[emu]` · ORCA corrupts itself at speed mode 0 (Unlimited). Use ZipGS 128.**
With `speed 0`, `compall` then `testall` left the ORCA shell window full of garbage, command lines arrived mangled (`File not found` for names that exist) and the next command never finished. The same corruption appears with `--accurate`, so the force-fast patch is not the cause. At `speed 3`, zip 128 the same sequence ran clean and `compall` took 2 s wall instead of 13 s. Cause not found. Fix: after boot, `m.speed(3, zip_mhz=128)`.

**L-025 · `[emu]` · ORCA/Desktop shell output is only in RAM, and "finished" needs a unique marker.**
The shell window is super-hires, so it is not on the 80-column text page. Read it from emulated RAM (`find`, `peek`): ASCII, CR line ends, with stale copies of old text elsewhere. Typed-ahead keys are dropped by the compiler, by `execute` and by any command that prints a warning, and result lines like `done` or `0 failed` are already in RAM from earlier runs, so neither a typed marker nor a result line can signal completion. What works (`tools/orca.py`): clear the window (Cmd-A, Delete; the buffer overflows after a few hundred KB), write the command and `echo ENDnX` into a one-line EXEC file (`filetype f $B0 6`), `execute` it, wait for `\rENDnX` (the echo keeps a space before `>>`, so do not require a trailing CR). Commands that prompt (`prefix` with no argument) block the script.

**L-026 · `[emu]` · The emulated GS/OS writes into mounted images.**
Finder window state, compiler output and scratch files all land in the image file. `cidergs-headless` mounts copies by default (`copy_disks=True`). Pass `copy_disks=False` only to keep build output on purpose, and expect the `.po` and `.2mg` copies to diverge (L-021).

**L-027 · `[emu]` · Headless driver runs the whole GSX check on the Mac.**
`tools/run_gsx.py` on `GSX.SEG19` (`00f2733`): compall and testall pass; smoke 37/0, Word 364/0, Grid 304/0, Deck 53/0 in 12 s. It runs from a Mac checkout of this repo with the user's ROM 03, the TOSEC 6.0.1 hard disk, `Byteworks.po` and the staged images; `make` in `tools/cidergs-headless` needs only the Xcode tools. Fetch the repo as a `codeload.github.com` tarball into a new folder on the Mac.

**L-028 · `[emu]` · Scripted UI runs work.**
`Orca.run("execute buildview")` and `execute buildgrid` compile and link the front ends (0 errors). Then `m.type("gsxgrid\r")`, wait 15 s, `m.png`, and read the picture. Clicks use 640x400 screen coordinates; in a screenshot add about (32, 32) for the border (a cell at screenshot (165, 187) is click (133, 155)). Apple-key shortcuts through `m.hotkey("n", apple=True)` reach menu items. `tools/gsx_headless_ui.py` in the GSX repo does this for Grid and View. GSX Grid 0.1 worked on its first device run: headers, right-aligned numbers, entry, recalculation, and the Save dialog.

**L-029 · process · A fast loop changes the rule: test before reporting.**
Stage the commit, run the headless suites and the scripted UI run, then hand the user only the checks that need a human (feel, speed, long documents, real hardware).

**L-030 · `[emu]` · Restarting the emulator between phases does not cure a missing link output.**
For GSX Slides (`cb3c710`): `execute buildslides` prints "12 segments ... done" yet the shell then answers "File not found" for the exe, while `buildgrid` run in the same session works. A `m.reset()` and a fresh `Orca.start()` between `compall` and the link changed nothing, the image had 7.8 MB free, and the volume header said 16384 blocks. Still open: what the link wrote. Do not repeat these probes.

**L-031 · `[emu]` · After `m.reset()` typed text can come out garbled.**
`m.type("catalog gsx=\r")` after a reset and a second `Orca.start()` produced `catalog_gsx=` and a syntax error. `Orca.run(...)` types reliably, but `catalog` through it times out (the EXEC script aborts, so the END marker never prints). To see a directory, use a cheaper route than the shell.

**L-032 · check · Mount slot and ProDOS block count.**
A volume that lands on a floppy slot stops at 800 KB. Mount build disks as `s7dN` (the harness does: `m.status()["disks"]` lists them) and read the block count at offset 0x29 of the volume directory key block (block 2) to confirm the volume is as big as the image (GSX images: 16384 blocks = 8 MB).

**L-033 · host · Cross-check with independent readers.**
Writing .docx/.xlsx/.pptx through craft-libs (`gsx-craft gsxt2docx|xlsx|pptx`, GSX `685129f`) was verified by reading the output with three independent readers: the Python bridge, python-docx / openpyxl / python-pptx, and LibreOffice (PDF). That found three reader bugs in our own Python bridge (transitions inside `mc:AlternateContent`, the empty paragraph Word needs after a final table, column-width truncation). A round trip through your own writer and reader proves nothing about the third party.

**L-034 · `[emu]` · `QuitGS` needs an S16, not the linker's EXE.**
A launcher app starting another with `QuitGS` (pathname, flags `$8000` = restartable) printed `Loader: Not found` until the target was typed `$B3` (S16). ORCA's `link keep=x` writes a shell executable (`$B5`), which the shell runs by name but GS/OS will not quit-and-run. End the build script with `filetype x S16`. Verified in GSX `cfbe059`: start screen to Grid, Apple-Q back, click to Word. Shell launches by name keep working with S16.

## Unchecked (do not rely on)

`[verify]` real hardware; Memory Manager use under a long document; speed; a ProDOS image read by an independent tool or by GS/OS itself (the image builder only has self-consistency tests); Print Manager.
