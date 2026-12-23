# cidergs-headless

A headless Apple IIgs emulator for scripts and agents. It is the CiderGS / KEGS 1.38 core with no window, no sound and no GUI, driven over JSON lines on stdin and stdout. It exists so a coding agent can build and test IIgs software (ORCA/C, GS/OS, ProDOS) without a person watching the screen.

Status: **working prototype.** Boots GS/OS 6.0.x to the Finder, launches ProDOS BASIC from the Finder, types, clicks, reads the 80-column text screen and takes screenshots. About 60 times faster than real time. Also builds with ORCA/C and runs test programs and desktop programs from the ORCA shell (needs a complete ORCA install image). **Not yet checked:** real-hardware parity, sound, serial.

## Build

```bash
make            # build/cgh, needs clang and make only
make check      # runs tests/test_headless.py
```

You supply a **ROM** (ROM 01 or ROM 03) and a bootable GS/OS disk. Neither is included and both are in `.gitignore`.

```bash
CGH_ROM=/path/to/ROM03 CGH_SYSTEM_DISK=/path/to/System.Disk.po make check
```

Without those variables the ROM-dependent tests are skipped.

## Use from Python

```python
import sys; sys.path.insert(0, "tools")
from cgh import Cgh

with Cgh(rom="ROM03", disks={"s5d1": "System.Disk.po", "s7d1": "work.po"}) as m:
    m.run(seconds=45)                       # boot to the Finder
    m.click(570, 60)                        # 640x400 screen pixels
    m.hotkey("o", apple=True)               # Open-Apple O
    m.click(90, 153, count=2)               # double-click BASIC.System
    m.wait_text("]", max_frames=3600)       # 80-column text screen
    m.type("PRINT 2+3\r")
    print(m.wait_text("\n5\n", max_frames=600)["text"])
    m.png("screen.png")
```

Each `Cgh` gets a fresh temporary work directory and a fresh config. Nothing is read from or written to `~/config.kegs`.

## Protocol

One JSON object per line in, one per line out. Replies always contain `"ok"`; on failure `{"ok": false, "error": "..."}`. The core's own log goes to **stderr**. The first line out is `{"ok":true,"ready":true}`.

| `cmd` | Fields | Does |
|---|---|---|
| `run` | `frames` (default 1) or `seconds` | Run N video frames (60 per emulated second). Reply: `frames`, `vbl`, `fatal`. |
| `type` | `text`, optional `nowait` | Type ASCII. `\r` is Return. Waits until the keyboard buffer drains and the program has had 4 frames to read it. `nowait` queues the keys and returns at once. |
| `hotkey` | `key`, `apple`, `option`, `ctrl`, `shift` | Press a key with modifiers held. |
| `key` | `code` (ADB code), optional `down` | Raw key event. Without `down` it is a tap. Apple 0x37, Option 0x3a, Ctrl 0x36, Shift 0x38. |
| `click` | `x`, `y`, `count` | Move, then press and release button 1. Coordinates are 640x400 screen pixels. |
| `mouse` | `x`, `y`, optional `button`, or raw `buttons` | Move, optionally set button 1 state. Raw `buttons` is a bit mask: bit 0 left, bit 2 right. Bit 1 (middle) is masked out because it halts the core. |
| `screen` | | `text` (80-column text page, 24 lines), `shr` (super-hires on), `text_mode`. |
| `wait_text` | `text`, `max_frames` (3600) | Run until `text` is on the text screen. Reply has `found` and the last screen. |
| `png` | `path` | Screenshot (704x528, RGB). |
| `mark`, `watch` | `max`, `quiet`, `ignore` | `mark` saves the picture. `watch` runs until it is still for `quiet` frames and replies `first` and `last` change in frames since the mark (-1 if none). Changes of `ignore` pixels or fewer do not count. |
| `mount` / `eject` | `slot` (5-7), `drive` (1-), `path` | Insert or remove a disk image while running. |
| `reset` | | Hard reset (RAM cleared, BRAM kept). |
| `peek` | `addr`, `len` (max 4096) | Read emulated RAM (fast RAM below the installed size, or `$E00000-$E1FFFF`). Reply `hex`. |
| `find` | `text`, `after` (chars returned after each match), `max`, `high` | Search RAM for ASCII text. Reply `matches: [{addr, text}]`, CR shown as `\n`. `high` matches Apple II text with the high bit set. |
| `speed` | `value` 0-3, optional `zip_mhz` (8-128) | Change the speed target: 0 Unlimited, 1 1 MHz, 2 2.8 MHz, 3 ZipGS. The guard enforces whatever target is set. |
| `status` | | `sim_mhz`, `projected_mhz`, `limit_speed`, `speed_target`, `speed_flips_blocked`, `force_fast`, `cpu_fast`, `vbl`, `fatal`, mounted disks. |
| `quit` | | Exit. |

Command line: `cgh [--rom PATH] [--speed 0-3] [--realtime] [--accurate] [-s5d1 IMG ...] [-cfg FILE]`. Default speed is **0, Unlimited** (see below). A missing `--rom` path is an error (KEGS would otherwise silently fall back to `~/ROM.03`). Other KEGS options such as `-s7d1 image` pass through. The config file defaults to `./cgh.kegs` and is created if missing.

## Speed: unrestricted, and kept that way

The emulated CPU runs at the host's full capability: **speed mode 0, "Unlimited"**, the default. On the development Mac it measures **about 1060 simulated MHz** (`status.sim_mhz`, measured by the core; the CiderGS window showed about 145 MHz in earlier runs, so the test asserts at least 145). Three things keep it from dropping to 1 MHz, which is what the stock app can do:

1. **Speed guard.** Before every frame the runner compares the core's speed mode with the requested target and restores it if they differ. KEGS changes the mode on a right-button press and on F6, and the F4 panel can change it. `status.speed_flips_blocked` counts how often that happened; a test presses the right button and checks the mode is back to 0.
2. **Force fast** (`status.force_fast`, on by default, one core patch). KEGS also drops the emulated CPU to 1 MHz when software clears the fast bit in `$C036`, when a disk motor is on for a non-fast-emulated 5.25"/3.5" drive, and when software switches ZipGS off. Force fast ignores all three. `cpu_fast` still shows what the software asked for. Use `--accurate` to turn this off for timing-sensitive disk images (copy-protected or WOZ 5.25" disks).
3. **No real-time pacing** (`g_headless_nosleep`). Pass `--realtime` to bring the sleeps back.

What each mode costs in wall time, System 6.0 boot (45 emulated seconds), this Mac:

| Mode | Emulated CPU | Wall time | Use for |
|---|---|---|---|
| `--speed 0` (default) | host maximum, about 1000+ MHz | 45 s (each frame takes 1/60 s; the CPU does as much work as fits) | Plain programs and the Finder. **Not for ORCA builds**, see below |
| `--speed 3`, zip 128 MHz | 128 MHz | 5.5 s | **ORCA compile and test runs** (a project suite of ~750 checks, compile included, took 12 s wall) |
| `--speed 3`, zip 16 MHz | 16 MHz | 0.9 s | boot, menus, idle waits |
| `--speed 2` / `1` | 2.8 / 1 MHz | 0.25 / 0.14 s | timing-faithful runs |

Throughput (emulated cycles per wall second) is about the same in all of these, around 1 GHz. They differ in how much emulated time a job takes and how much wall time idle waiting burns. In Unlimited mode an idle Finder still costs a full wall second per emulated second.

**ORCA needs ZipGS 128, not Unlimited.** With `speed 0` ORCA/Shell corrupts its own window after a few big compiles (command lines turn into garbage, `File not found` for names that exist) and later commands never finish. `--accurate` does not change this, so it is the speed mode, not the force-fast patch. At `speed 3`, zip 128 the same sequence ran clean. 128 MHz is the top ZipGS setting and the nearest real-hardware figure to the 145 MHz the CiderGS window reports. Boot at any speed, then `m.speed(3, zip_mhz=128)` before driving ORCA. The speed guard keeps that target.

## Driving ORCA (compile and test on the emulated machine)

Needs, supplied by you: ROM 03, a bootable GS/OS 6.0.x hard-disk image with ORCA/Desktop and ORCA/C installed (the TOSEC "System Software 6.0.1 Harddisk" image has them in `:Developer:`), the Byte Works libraries volume if your image lacks them, and the disk image with your sources. None of these are in this repository.

```python
from cgh import Cgh
from orca import Orca

disks = {"s7d1": "HARDDISK.2mg", "s7d2": "Byteworks.po", "s7d3": "MYPROJ.2mg"}
with Cgh(rom="ROM03", disks=disks, speed=3) as m:     # disks are mounted as copies; originals are never written
    o = Orca(m).start()                               # boot, launch ORCA.Sys16, open Windows > Shell Window
    m.speed(3, zip_mhz=128)                           # required for ORCA, see "Speed"
    o.run("prefix :MYPROJ:SRC")
    print(o.run("execute compall"))                   # returns the output text; compile only through an EXEC file
    print(o.run("mytests.exe"))                       # "120 checks, 0 failed"
```

One-shot build-and-test runner, JSON line per step, exit status 0 if every step passed:

```
python3 tools/run_suites.py --rom ROM03 --boot-disk HARDDISK.2mg --orca-disk Byteworks.po \
    --src-disk MYPROJ.2mg --src-volume MYPROJ --build "execute compall" --suite mytests.exe=120
```

`--build` (repeatable) is a shell command that must print no compile errors; `--suite PROGRAM=COUNT` (repeatable) runs a linked program and expects "`<n> checks, 0 failed`" with n equal to COUNT. The compiler banner reads `ORCA/C 2.3.0 B1`.

How `Orca.run` works, and why it is built this way:

- Each call first empties the shell window (Cmd-A, Delete). The window's text buffer overflows after a few hundred KB of compiler output and then shows garbage.
- It writes the command into a one-line EXEC script (`:HARDDISK:CGHW.EXEC`, file type `$B0`, aux `$0006`) followed by `echo ENDnX`, and runs `execute` on it. `ENDnX` is unique per call, so it is the only reliable "finished" signal.
- Other signals fail. Typed-ahead keys are dropped by the compiler, by `execute` and by any command that prints a warning. A result line such as `done` or `0 failed` is already in RAM from earlier runs, so a search finds the old copy.
- Output is read from RAM with `find` and `peek` (the TE buffer is plain ASCII with CR line ends; stale copies of old window text stay elsewhere in RAM).
- Commands that prompt for input (`prefix` with no argument asks `Path name:`) block the script. Give them arguments.
- The scratch file lives on the boot volume. Disks are mounted as copies in the client's temporary directory (`copy_disks=True`), because the emulated GS/OS writes into the mounted image (Finder window state, compiler output). Pass `copy_disks=False` to write to the real image.
- Launch coordinates (`ORCA.Sys16` icon at screen `(101, 116)`, Windows menu, Shell Window item) match the 6.0.1 Harddisk image. Pass `launcher=`, `windows_menu=`, `shell_item=` for another layout.

## How it works

| Piece | File |
|---|---|
| Unmodified emulation core (KEGS 1.38 via CiderGS) | `vendor/kegs/` |
| Two patches: no real-time pacing, force fast | see `PATCHES.md` |
| Stubs for window, color, sound, serial hooks | `src/nulldriver.c` |
| JSON command loop, key and mouse injection | `src/headless.c` |
| Dependency-free PNG writer | `src/png.c` |
| Python client | `tools/cgh.py` |
| ORCA/Desktop shell driver | `tools/orca.py` |
| Build-and-test runner | `tools/run_suites.py` |

Reading results without OCR: ProDOS BASIC uses the text page, which the core exposes as a string (`screen`). Desktop programs, **including the ORCA shell window**, are super-hires, so the text page does not show them: use `png`, or read the text out of RAM with `find` and `peek` (`tools/orca.py` does this).

## Lessons from building it

- KEGS stops with a fatal error if its config file is missing. The runner creates one.
- Overriding the ROM on the command line triggers a second ROM load that **ejects disks mounted from the command line**. The ROM path therefore goes into the generated config file instead.
- ADB mouse button bits: button 1 is bit 0. Bit 1 is the "middle button" and **halts the core**. Bit 2 (right button) and F6 **cycle the speed mode**, which is why the speed guard exists.
- Modifier keys must stay down until the program has read the key. `type` and `hotkey` wait for this; raw `key` taps do not.
- The core prints heavily to stdout. The runner moves its own protocol to a duplicated stdout and points the core at stderr.
- Boot to a usable Finder takes about 45 emulated seconds for System 6.0 on ROM 03, at any speed mode.
- The ORCA shell window is super-hires. Its text is not on the 80-column page. Read it from RAM.
- ORCA corrupts its window and command line at speed mode 0 (Unlimited). Use ZipGS 128. Details under "Driving ORCA" and "Speed".
- The emulated GS/OS writes into mounted images. Mount copies.
- The status line "Code: RED Emulated state corrupt" counts halts that the runner ignores. It reads 2 after the 6.0.1 boot, also with `--accurate`. It did not grow during project build and test runs and is exposed as `status.code_red` / `code_yellow`. Cause not traced.

## Limits and roadmap

- The ORCA launch coordinates are for one image layout. A different image needs different coordinates (`Orca(launcher=...)`).
- Why speed mode 0 corrupts ORCA is not known. A guess is that host-adaptive pacing changes interrupt and timer timing under ORCA's shell. Not investigated.
- No sound, no serial (SCC calls are stubs). A socket-backed SCC would give a clean file and log channel.
- `peek` and `find` read RAM only. The core has a text debugger (`disas.c` is not vendored) that could be exposed.
- Runs are not bit-for-bit deterministic with respect to host time (the core samples the clock). Treat frame counts as approximate.
- Intended as phase 4 of the `iigs-mcp` plan in the iigs-dev skill repository: wrap this runner as an `iigs_run` tool that returns structured results.

## License

GPL-3.0 (see `COPYING`). The emulation core is Copyright Kent Dickey and the CiderGS authors; their notices are kept in each source file. `src/` and `tools/` are released under the same license. No ROM, disk image or Apple/Byte Works software is included.
