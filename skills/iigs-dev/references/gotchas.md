# Gotchas and lessons

Format: `L-nnn` · tag · symptom → cause → fix. Tags are defined in `SKILL.md`. Add new entries at the end; never renumber.
All `[emu]` items come from ORCA/C 2.3.0 B1 on GS/OS 6.0.1 in CiderGS. Project-specific detail (names, commits, counts) belongs in the project's own repo, not here.

## Compiler and numbers

**L-001 · `[emu]` · `double` is SANE extended, not IEEE.**
Symptom: bytes at `&v` for 1.0 print as `00 00 00 00 00 00 00 80`. Cause: ORCA/C passes `double` in SANE extended form. A byte copy of a double is wrong when you store IEEE binary64.
Fix: encode and decode arithmetically (`frexp`, `ldexp`, `floor`) and test the codec against `memcpy` on the host over many values `[host]`.

**L-002 · `[emu]` · Decimal literals live in extended precision.**
Symptom: `double == 1.01` is false after a correct round trip. Fix: compare against a `double` variable, not a literal.

**L-003 · `[emu]` · No `memmem`.**
Symptom: "type conflict" errors in test code. Cause: GNU extension, absent from ORCA's `string.h`. Fix: provide your own.

**L-004 · `[emu]` · `int` 16 bits, `long` 32 bits.**
Explicit-width types (`u8/u16/u32`) held with no changes. Keep using them for anything stored or exchanged.

## Linker and segments

**L-005 · `[emu]` · A code segment cannot pass 64 KB.**
Symptom: "Code exceeds code bank size" on a 200 KB segment. Fix: one `segment "NAME";` per file after the leading `#include` lines; split the largest files at function boundaries (a line `}` followed by a non-indented line). Object code of 50–60 KB per file is near the practical limit. Segment names stay ≤10 characters (a 9-character stem plus a digit works for split files).

## ProDOS and the ORCA shell

**L-006 · `[emu]` · Root directory holds at most 51 entries.**
Symptom: "Error writing ...root" during compile. Cause: compiler output fills the volume root. Fix: keep sources and output in a `/SRC` subdirectory, which can grow.

**L-007 · `[emu]` · `EXEC` only changes the shell's current language.**
Symptom: `exec compall` → "unknown parameters on line". Fix: run `compall`, or `execute compall`.

**L-008 · `[emu]` · Run executables by name.**
Linked programs (`mytest.exe`, …) are run by typing their names, not with `EXEC`.

## Toolbox headers

**L-009 · `[emu]` · Toolbox macros collide with your identifiers.**
Symptom: 345 compile errors after adding a struct field `family`. Cause: `control.h` has `#define family 0x007F`. Fix: rename the field. Also watch `ok` (`dialog.h`), `topMost`, `NULL`. Rule: grep the Toolbox headers before naming an identifier in portable code.

## UI behaviour

**L-010 · `[emu]` · Underline face bit did not show.**
Fix: draw the underline yourself (`GetPen` then `LineTo`).

**L-011 · `[emu]` · Window frame `0xD5E4` + `SetDataSize` + `TaskMaster`.**
Gives title, close, zoom, grow, vertical scroll and move with working scroll, resize, zoom and move. Add `0x0800` (`fBScroll`) for a bottom scroll bar (`0xDDE4`). Your own layout width must follow the window if you want reflow on resize.

**L-012 · `[host]` · ProDOS source naming (staging rules).**
Names ≤15 characters, no `_`; `my_long_name.h` → `MYLONGNAME.H`. Rewrite `#include` lines to match. Text uses CR line endings and ASCII only. File type `$B0` (source) with aux `$0008` = C, `$0006` = shell EXEC script; plain text `$04`.

**L-013 · `[emu]` · `SFGetFile` works after `startdesk(640)`.**
No separate Standard File startup was needed.

## Speed

**L-014 · `[emu]` · Emulated runs are slow.**
A test with thousands of random edits takes minutes at 1 MHz or on a stock emulator. Headless at ZipGS 128 a whole suite takes seconds (L-022). Shorten loops on device through a header switch. Do not read slowness as a hang until you have waited.

## Editing front end (a text editor on the Toolbox)

**L-015 · `[emu]` · The Toolbox click count did not give double and triple clicks.**
Symptom: double-click and triple-click both acted as single clicks. Fix: count clicks yourself from `when` and `where` (within `GetDblTime()` ticks and about 4 pixels), cycling 1, 2, 3.

**L-016 · `[emu]` · Scrap Manager works after `startdesk(640)`.**
`ZeroScrap` / `PutScrap(len, 0, ptr)` / `GetScrapSize(0)` / `GetScrapHandle(0)` (under `HLock`) round-tripped plain text. No separate Scrap startup was needed (compare L-013).

**L-017 · `[emu]` · Per-keystroke full repaint makes typing unusable.**
Cause: relayout and repaint of the whole page on every key. Fix in three steps, each tested: a per-face character width cache (a Toolbox width call per character is far too slow), repaint only the lines whose start, length, x, y or height changed, and an incremental layout in the text engine (re-lay out only the touched paragraphs and shift the rest). Prove the incremental layout on the host by comparing it with a full layout over tens of thousands of random edits `[host]`. Multi-byte edits (selection delete, paste) can use a full repaint.

**L-018 · `[emu]` · Caret and selection by XOR.**
`InvertRect` draws and erases the caret and the selection. Hide it before any edit or scroll; every full repaint ends by drawing it again. Text inside table cells needs its own cell geometry, and the caret there works on that cell's text, not the body.

**L-019 · `[emu]` · Style commands and Save.**
Toggling a face and setting alignment work on body and cells; a face change needs a width-cache and face-cache reset and a full repaint. `SFPutFile` works for Save As; a file written with `fopen("wb")` gets whatever ProDOS type ORCA assigns `[verify]`. Keep a bundled sample read-only and route Save to Save As.

**L-020 · `[emu]` · Shift-Tab did nothing.**
The Shift bit did not arrive with Tab in the emulator (cause not found; it may be the emulator host). Option-Tab and Apple-Tab work as "previous cell". Test any shifted special key on the target emulator before relying on it.

**L-021 · process · Test image per build.**
Give each build a fresh volume name; the emulator caches writes to an image, so eject the volume before reading saved shell output on the host. A `.po` and a `.2mg` of the same name are different files; save to the one you mounted.

**L-022 · `[emu]` · An agent can run the emulator: `cidergs-headless`.**
`tools/cidergs-headless/` (a headless build of the CiderGS/KEGS core, GPL-3.0) boots GS/OS 6.0.x, clicks, types, reads RAM and the text page, and writes PNG screenshots, driven over JSON lines (`tools/cgh.py`, `tools/orca.py`). Verified end to end with ORCA/C 2.3.0 B1: compile, link and run a test suite of several hundred checks in seconds at ZipGS 128. Setup and commands: `references/headless.md`. The earlier rule "no agent can run the emulator, only the user mounts images and reports PASS or FAIL" no longer holds. Real hardware is still unchecked.

**L-023 · `[emu]` · Emulator speed can silently fall to 1 MHz.**
In KEGS the right mouse button and F6 cycle the speed mode (Unlimited, 1, 2.8, ZipGS), software clearing the fast bit in `$C036` slows the CPU, and an active disk motor throttles it unless fast-disk emulation is on. `cidergs-headless` re-asserts the mode before every frame and ignores the other slow-downs; check `status.speed_flips_blocked`, `status.sim_mhz` and `status.limit_speed`. Also: ADB mouse button bit 1 (middle) halts the core; the status line "Code: RED" counts ignored halts (2 seen on the 6.0.1 hard disk, also with `--accurate`, not growing during builds).

**L-024 · `[emu]` · ORCA corrupts itself at speed mode 0 (Unlimited). Use ZipGS 128.**
With `speed 0`, `compall` then `testall` left the ORCA shell window full of garbage, command lines arrived mangled (`File not found` for names that exist) and the next command never finished. The same corruption appears with `--accurate`, so the force-fast patch is not the cause. At `speed 3`, zip 128 the same sequence ran clean and `compall` took 2 s wall instead of 13 s. Cause not found. Fix: after boot, `m.speed(3, zip_mhz=128)`.

**L-025 · `[emu]` · ORCA/Desktop shell output is only in RAM, and "finished" needs a unique marker.**
The shell window is super-hires, so it is not on the 80-column text page. Read it from emulated RAM (`find`, `peek`): ASCII, CR line ends, with stale copies of old text elsewhere. Typed-ahead keys are dropped by the compiler, by `execute` and by any command that prints a warning, and result lines like `done` or `0 failed` are already in RAM from earlier runs, so neither a typed marker nor a result line can signal completion. What works (`tools/orca.py`): clear the window (Cmd-A, Delete; the buffer overflows after a few hundred KB), write the command and `echo ENDnX` into a one-line EXEC file (`filetype f $B0 6`), `execute` it, wait for `\rENDnX` (the echo keeps a space before `>>`, so do not require a trailing CR). Commands that prompt (`prefix` with no argument) block the script.

**L-026 · `[emu]` · The emulated GS/OS writes into mounted images.**
Finder window state, compiler output and scratch files all land in the image file. `cidergs-headless` mounts copies by default (`copy_disks=True`). Pass `copy_disks=False` only to keep build output on purpose, and expect the `.po` and `.2mg` copies to diverge (L-021).

**L-027 · `[emu]` · The headless driver runs a project's whole check on the user's Mac.**
`tools/run_suites.py` builds a project and runs its test programs, comparing the counts. It runs from a Mac checkout of this repo with the user's ROM 03, the TOSEC 6.0.1 hard disk, `Byteworks.po` and the staged project image; `make` in `tools/cidergs-headless` needs only the Xcode tools. Fetch this repo as a `codeload.github.com` tarball into a new folder on the Mac.

**L-028 · `[emu]` · Scripted UI runs work.**
Build a desktop program with `Orca.run("execute <build script>")`, start it by typing its name, wait, `m.png`, and read the picture. Clicks use 640x400 screen coordinates; in a screenshot add about (32, 32) for the border (a point at screenshot (165, 187) is click (133, 155)). Apple-key shortcuts through `m.hotkey("n", apple=True)` reach menu items. Treat the first run of any new desktop program as a test of the program, not of the harness.

**L-029 · process · A fast loop changes the rule: test before reporting.**
Stage the commit, run the headless suites and the scripted UI run, then hand the user only the checks that need a human (feel, speed, long documents, real hardware).

**L-030 · `[emu]` · After a very large link, the ORCA shell session can stop finding files; run the program in a fresh emulator session.**
A freshly linked S16 answered `File not found` in the same session that built it, and so did unrelated files and even the driver's scratch file. The program was fine: a new emulator session started on the built image ran it normally. Build in one session, run in another, and build the largest program last. Cause of the shell failure unknown (one untested lead: a 117 KB `.sym` file). Resets, remounting and slot changes did not help.

**L-031 · `[emu]` · After `m.reset()` typed text can come out garbled.**
`m.type("catalog abc=\r")` after a reset and a second `Orca.start()` produced `catalog_abc=` and a syntax error; `=` (and sometimes the space before it) was mistyped. `Orca.run(...)` types reliably, but `catalog` through it times out (the EXEC script aborts, so the END marker never prints). Read a directory from the image file on the host (a small ProDOS reader) after the run, or run `catalog` with a plain name and read the screenshot.

**L-032 · check · Mount slot and ProDOS block count.**
A volume that lands on a floppy slot stops at 800 KB. Mount build disks as `s7dN` (the harness does: `m.status()["disks"]` lists them) and read the block count at offset 0x29 of the volume directory key block (block 2) to confirm the volume is as big as the image.

**L-033 · host · Check files you write for other programs with independent readers.**
Output in a third-party format (.docx, .xlsx, .pptx) was verified by reading it with three independent readers: the project's own reader, python-docx / openpyxl / python-pptx, and LibreOffice (PDF). That found three bugs in the project's own reader (transitions inside `mc:AlternateContent`, the empty paragraph Word needs after a final table, column-width truncation). A round trip through your own writer and reader proves nothing about the third party.

**L-034 · `[emu]` · `QuitGS` needs an S16, not the linker's EXE.**
A launcher starting another program with `QuitGS` (pathname, flags `$8000` = restartable) printed `Loader: Not found` until the target was typed `$B3` (S16). ORCA's `link keep=x` writes a shell executable (`$B5`), which the shell runs by name but GS/OS will not quit-and-run. End the build script with `filetype x S16`. Verified: launcher to program, Apple-Q back to the launcher, click to a second program. Shell launches by name keep working with S16.

**L-035 · `[emu]` · Reset the menu bar after a `QuitGS` launch.**
A program started with `QuitGS` kept the previous program's menus (wrong titles, garbled text). Call `SetSysBar(NewMenuBar(NULL)); SetMenuBar(NULL);` right after starting the desktop, then build your own menus.

**L-036 · host · A relative `cwd` for the emulator driver mounts nothing.**
The driver wrote relative disk paths for a relative `cwd`, so no disk mounted. Pass an absolute `cwd`.

**L-037 · `[emu]` · Do not read a length after freeing its buffer.**
A write-buffer free helper cleared `len`, so `fwrite(...) == w.len` was always false and every Save reported failure. Save `want = w.len` first.

**L-038 · `[emu]` · Headless relaunch after QuitGS is flaky.**
The shell prefix resets to `/` after a quit and typing the next command can fail with "keyboard did not accept all text". Do all UI checks in one session.

**L-039 · `[emu]` · Option-arrow via `hotkey` types a stray character.**
Send raw key codes: Option 0x3A down, arrow 0x3B down/up, Option up.

**L-040 · `[emu]` · Menu item ids 250-254 are reserved system-edit ids.**
Use other ids for your own Undo/Redo. (Whether this alone fixes Undo is unconfirmed.)

**L-041 · `[emu]` · A nested event loop clobbers the event record you still need.**
A menu handler opened a modal window with its own `TaskMaster` loop, then passed `wmTaskData >> 16` from the same record to `HiliteMenu`; the junk menu id drew garbage over the menu bar. Copy what you need from the event record before anything that can poll events.

**L-042 · `[emu]` · Count undo snapshots per user action.**
Insert followed by format (a pending style) made two snapshots per keystroke, so Undo appeared to do nothing. Join them into one step, and test undo after every compound action.

**L-043 · `[emu]` · Build one large program per emulator session.**
After a link of about 250 KB the ORCA shell can hang or lose files (see L-030). Start a fresh session on the built disk for each further build.

**L-044 · `[emu]` · A local that shadows a typedef name does not compile.**
With a typedef `E` in a header, `const char *E[]` inside a function gave `':' expected` and `type conflict`, though host compilers accept it. Use long, prefixed typedef names.

**L-045 · `[emu]` · A compile error looks like a hang to the headless driver.**
The shell waits after `N errors found`, so the run only times out. Screenshot on timeout, and read the messages from emulated RAM: search for `errors found` and print the preceding lines that start with a caret.

**L-046 · `[emu]` · Stack overflow shows up as `Detected trashed memory`, and not every time.**
The default stack is 4 KB. Recursion over data (or one large local array inside a recursive function) passes on the host and can even pass once on the device. Put big arrays on the heap, replace data-depth recursion with a work list, and run each test program in a fresh session.

**L-047 · `[emu]` · An identifier that the Toolbox headers already use fails with a misleading error.**
`ok` gave `identifier expected`; a `Line` typedef or a repeated file-scope name gave `duplicate symbol`. Host compilers are silent. Rename, and suspect a name clash first when only ORCA/C complains.

**L-048 · `[emu]` · 640-mode `SetForeColor`/`SetSolidPenPat` keep only two bits.**
For any of the sixteen screen colours, draw text black on white and repaint the run with a 32-byte pattern (`SetPenPat`, byte = colour × 17): `modeOR` colours the ink, `modeBIC` with the complement colours the background.

**L-049 · `[emu]` · A menu longer than about 15 items runs off the 200-line screen.**
The lower items cannot be chosen. Split the menu; count items when adding one.

**L-050 · `[emu]` · `black` and `white` are QuickDraw macros.**
Variables with those names hung the build under the headless driver (see L-045, L-047). Use other names.

**L-051 · `[emu]` · `long` math on a per-character path drops keystrokes.**
One 32-bit multiply and divide per measured character was enough for a fast typist to lose characters at 2.8 MHz. Skip it in the common case, and keep a typing test in the release checks.

**L-052 · `[emu]` · XOR with a black pen draws nothing.**
Frames and carets drawn with `modeXOR` and the default pen are invisible on a black background. Use a white pen (`SetSolidPenPat(15)`) there.

**L-053 · `[emu]` · `wmClickCount` stays low unless the task mask asks for multi-clicks.**
With `wmTaskMask = 0x1FFF` double-clicks were not counted. Count them from `when`, `where` and `GetDblTime()`.

**L-054 · `[emu]` · Characters can vanish right after a scripted Shift-Return in the headless driver.**
The same loss happens in a build that ignores Shift, so do not read it as an app bug. Compare against a known-good build before debugging.

**L-055 · `[emu]` · `StartDrawing` leaves the window's port origin at the scroll position.**
A later dialog, scroll or data-size change then computes visRgn in the wrong place and the window stops drawing. Call `SetOrigin(0,0)` after `StartDrawing` before any Window Manager call (`TaskMaster`, `NewWindow`, Standard File, `SetContentOrigin`, `SetDataSize`).

**L-056 · `[emu]` · An identifier that collides with a Toolbox constant or type (`ok`, `Region`) fails to compile.**
Under a headless driver the failed build can look like a hang or timeout. Read the compiler output before raising timeouts.

**L-057 · `[emu]` · Defining one function name twice, or calling a helper you removed, can hang ORCA/C in a headless build.**
The compiler stops in the editor or monitor, so the driver only reports a timeout. A screen showing a COP or BRK dump is not proof of a compiler bug. Before bisecting, grep every new identifier for an existing definition and every removed one for remaining callers. Then bisect by building only that app with a short timeout; a good build takes seconds.

**L-058 · `[emu]` · A load segment's code and static data may not pass 64 KB; going over looks like a hang.**
The linker reports `Code exceeds code bank size`, then often many `Address is not in current bank`. Under a headless driver the build script stops before its end marker, so only a timeout shows. Give a large file several `segment` names, and allocate big buffers at run time instead of declaring them static. Test programs grow too: split them before adding checks.

**L-059 · `[emu]` · The ORCA linker can write references to load segments that do not exist.**
The build reports success, but the program stops at launch with system error `$1101`. Seen on a large multi-segment program; relinking and reordering did not help, reducing the number of symbols did (the trigger is not confirmed). Check the linked file's segment references after every build and fail the build on a bad one.

## Unchecked (do not rely on)

`[verify]` real hardware; Memory Manager use under heavy load; speed; a ProDOS image built by your own tool and read only by your own tool (check it with an independent reader or by mounting it in GS/OS); Print Manager.

**L-060 · `[emu]` · `compile` run straight from the headless driver crashes into the monitor.**
`Orca.run("compile x.cc keep=x")` showed `COP 92` then `BRK 00` and timed out, for a one-function library and for a `main` program, on 800 KB and 8 MB volumes. The same line in an EXEC file on the source volume, run as `Orca.run("execute build")`, compiled with 0 errors. Cause not traced. Always build through a script.

**L-061 · `[emu]` · `#pragma optimize -1` can miscompile; mask 21 is a safe start (ORCA/C 2.3.0 B1).**
On a large program, `-1` hung a test suite at run time. Bit 32 (loop invariants) and bit 8 (no stack repair) each did so on their own; bit 2 (native peephole) has a documented `%` bug and some masks with it failed with "Relative address out of range". `#pragma optimize 21` (intermediate peephole, registers, common subexpressions) passed every suite, ran 8 to 16 % faster and made code about 19 % smaller. Run the device tests with whatever mask you pick.

**L-062 · `[emu]` · A `double` in a variable is IEEE binary64; only parameters travel as SANE extended.**
Encoding or decoding doubles by arithmetic (`frexp`, `ldexp`) is very slow. Copy the 8 bytes through a `static union { double d; unsigned char b[8]; }` instead. Assign a parameter to the union member first. NaN, -0 and subnormals were not tested on the device.

**L-063 · `[emu]` · A stack overflow can show up as a window that stops drawing, with every test passing.**
A desktop program on the default 4 KB stack had little margin. One extra level of calls (with a small struct local) left the window undrawn after a full repaint; no error, and the test programs, which have their own stacks, passed. `#pragma stacksize 8192` in the main file fixed it. After a change that deepens a call chain, look at the screen after a full repaint, and keep a screenshot test of one.
