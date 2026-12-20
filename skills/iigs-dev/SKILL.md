---
name: iigs-dev
description: Use when writing, compiling, testing or debugging code for the Apple IIgs (65816, GS/OS, System 6.x) — ORCA/C, the IIgs Toolbox (QuickDraw II, Window/Menu/Dialog/Control/TextEdit/Standard File), ProDOS disk images, CiderGS or other IIgs emulators. Holds hard-won gotchas with evidence levels, the host-to-device build/test workflow, a headless emulator an agent can run itself (compile, link, test and drive desktop programs on ORCA/C), and a map of reference sources.
---

# iigs-dev

General know-how for developing software for the Apple IIgs and GS/OS. It is project-neutral: a project keeps its own status, architecture and project-specific lessons in its own repo and points here for the rest. Read this first, then open only the reference you need.

## Evidence levels (always keep them)

Every lesson carries one tag. Never upgrade a tag without new evidence.

| Tag | Meaning |
|---|---|
| `[hw]` | Observed on real IIgs hardware. **None exist yet.** |
| `[emu]` | Observed in an emulator (CiderGS). Real hardware may differ. |
| `[host]` | Observed in host tests (ASan/UBSan, fuzzing) on a modern machine. |
| `[doc]` | Read in IIgs documentation, not run. |
| `[verify]` | Assumed or unchecked. Do not build on it without checking. |

When you learn something new: add it to `references/gotchas.md` with the next `L-nnn` id, the tag, the symptom, the cause and the fix. If hardware later contradicts an `[emu]` entry, change the tag and say what differed.

## Ground rules

1. **Target:** ORCA/C 2.3.0 B1, GS/OS 6.0.1, 65816. `int` is 16 bits, `long` 32 bits. Use explicit-width types (`u8/u16/u32`) for anything stored or exchanged.
2. **Portable core first.** Keep logic in plain C that also builds on a host (tests under ASan/UBSan). Keep the Toolbox layer thin. Prove on the host, then on the device.
3. **Test on the device, not just the host.** Host-green does not mean ORCA-green (see L-001 to L-003, L-006). **You can run the device yourself**: `tools/cidergs-headless` boots GS/OS, drives ORCA/C and returns test counts in seconds. Do that before asking the user to mount an image (`references/headless.md`).
4. **Code segments cannot pass 64 KB.** Put each file in its own `segment "NAME";`; split big files.
5. **ProDOS naming:** 15 characters max, no `_`. Rewrite `#include` names when staging.
6. **Never commit or publish ORCA, Apple or Byte Works files.** They are private-use licensed. Reference by name; keep them local.
7. **Name collisions with Toolbox headers are silent and huge.** Check identifiers against `control.h`, `dialog.h`, etc. before naming core fields (L-009).
8. **Say what was not checked:** real hardware, Memory Manager use, speed.

## Where to look

| Need | File |
|---|---|
| Compiler, linker, shell, ProDOS and number-format traps | `references/gotchas.md` |
| Stage sources, build an image, run the ORCA shell, read results | `references/workflow.md` |
| Run the emulator headless: compile and test on ORCA/C without the user | `references/headless.md`, code in `tools/cidergs-headless/` |
| Toolbox decisions: TextEdit limits, Scrap/LineEdit/Standard File, window and menu facts | `references/toolbox.md` |
| Books, source trees, disk images, emulators, where each lives | `references/sources.md` |

## Working method

1. State the target and the evidence level you need before changing code.
2. Reproduce on the host if the bug is logic; on the emulator if it is compiler, linker, Toolbox or OS behaviour.
3. Change one thing, rebuild, re-run the suites, compare counts with the last good run. Headless: `python3 tools/cidergs-headless/tools/run_suites.py ...` (`references/headless.md`).
4. Record any new surprise as a lesson before moving on.
5. At every milestone or key learning, update the project repo's docs, and add anything that applies to *any* IIgs project to this skill (a numbered lesson, written without project names). Project-specific detail stays in the project repo. Commit and push.
6. In the final report list what was verified (and at which level) and what was not.
