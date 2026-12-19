# Workflow: host → staged image → ORCA shell

Source of truth: the GSX repo (`Makefile`, `tools/`, `ondevice/README.md`). Commands below are the ones that were run.

## 1. Host checks (fast, run first)

```bash
make check          # 4+ suites under ASan/UBSan, incl. random-byte and mutation fuzzing of loaders and the formula parser
make check-host     # bridge (docx/xlsx/pptx/csv) and ProDOS image tests (python3, stdlib only)
make disk           # build/gsx-office.po and .2mg with sample documents
```

## 2. Stage sources for ORCA/C

```bash
python3 tools/mkorca_src.py --out build/orca --image build/gsx-src.2mg
```

The script renames files for ProDOS (no `_`, upper case, `.CC` / `.H` / `.INC`, ≤15 characters), rewrites `#include`, converts to CR line endings, asserts ASCII, adds `segment` statements (L-005), types files `$B0`, and builds an image with `/SRC`. It reads nothing from ORCA.

## 3. Run on the device (emulator)

Needs a **complete** ORCA/C install. The ORCA/C 2.3 update package alone is not enough: it goes on top of an ORCA/C 2.1.x or 2.2.x install. Mount the staged image next to it, set the prefix to the `SRC` folder (for example `:GSX.SEG7:SRC`), then in the ORCA shell:

```
execute compall          compile the core and link gsxsmoke.exe
gsxsmoke.exe             expect: 37 checks, 0 failed
execute testall          compile and link tword, tgrid, tdeck
tword.exe                expect 364, 0 failed
tgrid.exe                expect 304, 0 failed
tdeck.exe                expect 53, 0 failed
```

Remember L-007 (`EXEC`) and L-008 (run `.exe` by name). Emulated runs are slow (L-014).

## 4. Read the result

Pass means the counts above with zero failures. Anything else: classify it as compiler (L-001 to L-005, L-009), ProDOS (L-006, L-012), shell (L-007, L-008) or logic (go back to the host and reproduce there).

## Known-unknowns in this workflow

- A headless driver now exists (`cidergs-headless`, see L-022 and L-023) and reaches the ORCA shell banner. Driving `compall` and `testall` end to end, on ORCA 2.3.0 B1, is not done yet `[verify]`. Until it is, the user mounts images and reports PASS or FAIL.
- The README table lists host Grid at 279 checks and device Grid at 304 while claiming "same counts as the host". Reconcile before quoting either number.
- Images are only self-consistency tested; mount one in GS/OS or read it with an independent ProDOS tool to close this.
