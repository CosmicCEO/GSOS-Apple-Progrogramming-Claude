# Workflow: host → staged image → ORCA shell

A project keeps its own build scripts (`Makefile`, a staging script, an on-device README). The steps below are the general shape that worked.

## 1. Host checks (fast, run first)

Build the portable core and its tests on the host with ASan/UBSan, plus fuzzing for loaders and parsers. Anything that is logic and not compiler, linker or OS behaviour is cheaper to reproduce here.

## 2. Stage sources for ORCA/C

A staging script should:

- rename files for ProDOS (no `_`, upper case, `.CC` / `.H` / `.INC`, ≤15 characters) and rewrite `#include` lines to match (L-012);
- convert to CR line endings and assert ASCII;
- add a `segment "NAME";` per file and split big files (L-005);
- type the files `$B0` (source) with aux `$0008` (C) or `$0006` (shell EXEC script);
- build an image with a `/SRC` folder (L-006) and a fresh volume name per build (L-021).

It reads nothing from ORCA. Mount the image as `s7dN`, never on a floppy slot (L-032).

## 3. Run on the device (emulator)

Needs a **complete** ORCA/C install. The ORCA/C 2.3 update package alone is not enough: it goes on top of an ORCA/C 2.1.x or 2.2.x install. Mount the staged image next to it, set the prefix to the `SRC` folder (for example `:MYVOL:SRC`), then in the ORCA shell:

```
execute compall          compile and link your build script (a CR-line EXEC file)
mytests.exe              run a test program by name; expect "N checks, 0 failed"
```

Remember L-007 (`EXEC` only switches language) and L-008 (run linked programs by name). Emulated runs are slow at 1 MHz (L-014), fast headless (L-022). A desktop program that another program starts with `QuitGS` must be typed S16 (L-034).

### 3a. Run it yourself, headless

An agent can do step 3 without the user. Full setup in `references/headless.md`. Short form:

```bash
cd tools/cidergs-headless && make          # builds build/cgh
python3 tools/run_suites.py --rom <ROM03> --boot-disk <GS/OS 6.0.1 hard disk with ORCA> --orca-disk <Byte Works volume> \
    --src-disk <your staged image> --src-volume <VOLUME> --build "execute compall" --suite mytests.exe=120
```

It prints one JSON line per step and exits 0 only if every count matches. Ask the user once for the ROM and image paths if you do not know them; never copy them into a repository.

## 4. Read the result

Pass means the expected counts with zero failures. Anything else: classify it as compiler (L-001 to L-005, L-009), ProDOS (L-006, L-012), shell (L-007, L-008), emulator (L-023 to L-026, L-031) or logic (go back to the host and reproduce there).

## Known-unknowns in this workflow

- Everything here is `[emu]`; nothing has run on real hardware.
- Desktop programs need a person or a scripted click path to check (L-028).
- A ProDOS image built by your own tool is only self-consistency tested; mount one in GS/OS or read it with an independent ProDOS tool to close this.
