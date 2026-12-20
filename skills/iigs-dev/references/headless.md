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

with Cgh(rom=ROM, disks={"s7d1": BOOT, "s7d2": BYTEWORKS, "s7d3": SRC_IMG}   # s7d3: your staged image, speed=3) as m:
    o = Orca(m).start()                    # boot, launch ORCA.Sys16, open the shell window
    m.speed(3, zip_mhz=128)                # required (L-024)
    o.run("prefix :MYPROJ:SRC")
    out = o.run("compile mylib.cc keep=mylib")     # returns the output text
    assert "0 errors found" in out
    m.png("after.png")                     # look at it when text is not enough
```

Disks are mounted as copies, so builds do not change your images (L-026). To test a new commit: stage it into a new image with the project's staging script, then pass that image as `--src-disk`.

## Rules that save time

1. **ZipGS 128, not Unlimited**, for ORCA (L-024). `status.limit_speed` must read 3 and `status.zip_mhz` 128.
2. **Never rely on type-ahead or on a result line to know a command finished** (L-025). `Orca.run` handles it. If you drive the shell by hand, use a unique `echo` marker inside an EXEC file.
3. **Commands that prompt block the run.** Give `prefix` an argument; `compile` takes names, not prompts.
4. **The shell window is not on the text screen.** Use `Orca.run` (reads RAM), or `m.png(path)` and look at the picture.
5. **Check `status`** after a surprise: `fatal` non-zero means the core stopped; `speed_flips_blocked` counts speed changes the guard undid; `code_red` has read 2 since boot and should not grow.
6. Launch coordinates (`ORCA.Sys16` at screen `(101, 116)`) fit the 6.0.1 Harddisk image. Another image: take a screenshot (`m.png`) after the Finder is up and pass `Orca(m, launcher=(x, y))`.
7. A desktop program needs clicks: `m.click(x, y)`, `m.hotkey("o", apple=True)`, `m.type("text")`, then `m.png(...)` (L-028). Wait for a slow link or compile before typing (L-025, L-031).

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
