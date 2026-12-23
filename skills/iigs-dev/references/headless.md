# Run the emulator yourself: `cidergs-headless`

Lives in this repository at `tools/cidergs-headless/` (GPL-3.0, own `README.md`, `PATCHES.md`, tests). It is the C core of CiderGS (KEGS 1.38) without a window, driven over JSON lines. Evidence level: `[emu]`.

## What you need from the user (once)

Ask for the paths if you do not already know them. Never copy these into a repository.

| Item | Notes |
|---|---|
| ROM 03 image | the user's own file |
| Boot disk | a GS/OS 6.0.x hard-disk image with ORCA/Desktop and ORCA/C in `:Developer:`. The TOSEC "System Software 6.0.1 Harddisk" image works (volume `HARDDISK`, `ORCA.Sys16` is the first icon in the Developer window) |
| Byte Works volume | `Byteworks.po` (volume `BYTEWORKS`), mounted as a second disk |
| Source image | your project's staged image (and any extra data image, e.g. sample files) |

The ORCA/C compiler on that image reports `ORCA/C 2.3.0 B1`. Do not commit or copy ORCA, Apple or Byte Works files. They are API reference and runtime only.

## Build and test a project

```bash
cd tools/cidergs-headless
make                                        # needs clang or gcc and make; no other dependency
python3 tools/run_suites.py --rom ROM03 --boot-disk HARDDISK.2mg --orca-disk Byteworks.po \
    --src-disk MYPROJ.2mg --src-volume MYPROJ --extra-disk SAMPLES.2mg \
    --build "execute compall" --build "execute testall" \
    --suite smoke.exe=37 --suite tests.exe=364 --verbose
```

One JSON line per `--build` command and per `--suite` program, then a summary. A build passes when its output has no "N errors found" with N > 0; a suite passes when the last "`<n> checks, <f> failed`" line equals the expected count with 0 failures (change `--pattern` for other formats). Exit status 0 means every step passed. A whole project suite of a few hundred checks ran in about 12 s wall. `--src-dir` changes the source folder (default `SRC`); `--png-dir DIR` saves a final screenshot. A project can wrap this runner with its own defaults.

## Run any ORCA command

```python
import sys; sys.path.insert(0, "tools/cidergs-headless/tools")
from cgh import Cgh
from orca import Orca

# ROM, BOOT, BYTEWORKS, SRC_IMG: paths to your files
disks = {"s7d1": BOOT, "s7d2": BYTEWORKS, "s7d3": SRC_IMG}   # s7d3: your staged image
with Cgh(rom=ROM, disks=disks, speed=3) as m:
    o = Orca(m).start()                    # boot, launch ORCA.Sys16, open the shell window
    m.speed(3, zip_mhz=128)                # required (L-024)
    o.run("prefix :MYPROJ:SRC")
    out = o.run("execute build")                   # returns the output text; `build` is an EXEC file on your image (L-060)
    assert "0 errors found" in out
    m.png("after.png")                     # look at it when text is not enough
```

Disks are mounted as copies, so builds do not change your images (L-026). To test a new commit: stage it into a new image with the project's staging script, then pass that image as `--src-disk`.

## Rules that save time

1. **ZipGS 128, not Unlimited**, for ORCA (L-024). `status.limit_speed` must read 3 and `status.zip_mhz` 128.
2. **Never rely on type-ahead or on a result line to know a command finished** (L-025). `Orca.run` handles it. If you drive the shell by hand, use a unique `echo` marker inside an EXEC file.
3. **Commands that prompt block the run.** Give `prefix` an argument. Put `compile` and `link` lines in an EXEC file and run `execute <file>`; a `compile` given straight to `Orca.run` crashes into the monitor (L-060).
4. **The shell window is not on the text screen.** Use `Orca.run` (reads RAM), or `m.png(path)` and look at the picture.
5. **Check `status`** after a surprise: `fatal` non-zero means the core stopped; `speed_flips_blocked` counts speed changes the guard undid; `code_red` has read 2 since boot and should not grow.
6. Launch coordinates (`ORCA.Sys16` at screen `(101, 116)`) fit the 6.0.1 Harddisk image. Another image: take a screenshot (`m.png`) after the Finder is up and pass `Orca(m, launcher=(x, y))`.
7. A desktop program needs clicks: `m.click(x, y)`, `m.hotkey("o", apple=True)`, `m.type("text")`, then `m.png(...)` (L-028). Wait for a slow link or compile before typing (L-025, L-031).

## Build triage

A failed build mostly shows up as a timeout. Work down this list.

| What you see | Check | Lesson |
|---|---|---|
| `OrcaTimeout` on a compile | `m.png` the screen, then `m.find("errors found", after=0)` and read the caret lines before it | L-045 |
| Compile error only under ORCA/C, host is clean | A name the Toolbox headers already use | L-047, L-050, L-056 |
| Compiler stops in the editor or monitor | A function defined twice, or a removed helper still called | L-057 |
| `Code exceeds code bank size`, then timeout | A load segment passed 64 KB | L-005, L-058 |
| Build succeeds, system error `$1101` at launch | References to segments that do not exist | L-059 |
| `File not found` for files that exist, after a large link | Start a fresh emulator session | L-030, L-043 |

Read the compiler output before raising a timeout.

## Measuring redraw time

Run at the speed you care about (`m.speed(2)` is 2.8 MHz), step a few frames at a time, and note the last frame on which the picture changed. Compare only the 640x400 picture: the status lines under it change on their own.

```python
import os, struct, tempfile, zlib

def picture(m):
    """The 640x400 screen as bytes. Relies on cgh's own PNG writer: one IDAT, no row filters."""
    p = os.path.join(tempfile.gettempdir(), "cgh-measure-%d.png" % os.getpid())
    m.png(p)
    d = open(p, "rb").read()
    i = d.index(b"IDAT")
    raw = zlib.decompress(d[i + 4:i + 4 + struct.unpack(">I", d[i - 4:i])[0]])
    row = 1 + 704 * 3
    return b"".join(raw[y * row + 1 + 32 * 3:y * row + 1 + 672 * 3] for y in range(32, 432))

def changed(a, b, more_than):
    """True if more than `more_than` pixels differ."""
    n = 0
    for y in range(0, len(a), 1920):                    # one 640-pixel row
        if a[y:y + 1920] != b[y:y + 1920]:
            n += sum(a[x:x + 3] != b[x:x + 3] for x in range(y, y + 1920, 3))
            if n > more_than: return True
    return False

def redraw_seconds(m, act, quiet=120, step=3, limit=3600, ignore=60):
    """Emulated seconds from act(m) to the last picture change. Resolution step/60 s."""
    before, frame, last = picture(m), 0, 0
    act(m)
    while frame < limit and frame - last < quiet:
        m.run(frames=step); frame += step
        now = picture(m)
        if changed(before, now, ignore):
            before, last = now, frame
    return last / 60.0

# m.speed(2); print(redraw_seconds(m, lambda m: m.type("a", nowait=True)))
```

Changes of 60 pixels or fewer are ignored, so a blinking caret does not keep the loop running, and a change that small reports 0: lower `ignore` for it with the caret hidden. Measure each action three times in a fresh session and report the median and spread. Disk access is instant in the emulator, so launch times are CPU and Toolbox time only.

## Screen tests

- Screenshot coordinates are click coordinates plus about (32, 32) (L-028).
- Wait for the picture to stop changing (the loop above) instead of a fixed `run(seconds=...)`.
- Hold a menu open with `m.cmd("mouse", x=X, y=Y, button=True)`, run, move to the item, then send `button=False`. Run a few frames between the steps.
- Do all UI checks in one session (L-038).
- Look at every picture you report on. A script that finished is not a screen that is right.

## Opting in to fewer permission prompts

An agent that runs the emulator will hit a permission prompt for every build and run command. The user can pre-approve the safe ones. A skill cannot grant permissions itself, so the user does it once per project.

1. Copy `skills/iigs-dev/templates/settings.local.example.json` to `.claude/settings.local.json` in the folder the agent's session starts from. That file is per-user and gitignored, so the opt-in stays on the user's machine. If the file already exists, merge the entries into its `allow` array instead of replacing it.
2. Replace `YOUR-ORG` with the GitHub organisation the sources are downloaded from. Change the `//Volumes/...` parent folder if the IIgs files live somewhere else. A leading `//` means an absolute path. A single `/` means relative to the project root.
3. Add the project's own helper scripts to the same file, for example `Bash(python3 tools/mkorca_src.py *)`. Do not allow a blanket `python3 tools/*.py *` unless the user owns every script in that folder.
4. Run one allowed command and confirm that no prompt appears. The wildcard syntax follows the current Claude Code permission rules. If a prompt still appears, adjust the pattern.

What the template allows: the headless tools and their `make` build, `mkdir`, downloading from one named GitHub organisation, reading anywhere under the IIgs folder, and editing only `work/` folders under it.

What it leaves out on purpose: `git push`, `rm`, a bare `python3`, and any project script. Those stay a decision for the user. The agent should not add rules to this file on its own.

## What to report

State which counts were observed and at which level: `[emu]` from this driver. Say what you did not check: real hardware, desktop-program behaviour (unless you drove and looked at it), Memory Manager under heavy load.

## Command reference

`tools/cidergs-headless/README.md`: protocol table (`run`, `type`, `hotkey`, `key`, `click`, `mouse`, `screen`, `wait_text`, `png`, `mount`, `eject`, `reset`, `speed`, `peek`, `find`, `status`, `quit`), speed guard, how it works, limits.
