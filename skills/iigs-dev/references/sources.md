# Reference sources

Names and roles only. None of these are stored in this repository. ORCA, Apple and Byte Works material is private-use licensed; keep it local.

## Documentation

| Source | Use |
|---|---|
| Apple IIGS Toolbox Reference, Vols 1–3 | Tool call numbers, records, error codes. Vol 3 ch. 49 = TextEdit. |
| "Toolbox Changes for System Software 6.0" | Deltas from earlier Toolbox docs. Check before trusting Vol 1–3 on 6.0.1 behaviour. |
| Byte Works, *Toolbox Programming in C* (1992) | ORCA/C Toolbox patterns, event loops. Lessons 11–12 cover TextEdit. |
| ORCA/C manual (Byte Works) | Compiler options, segments, shell commands. |
| GS/OS Reference | File system calls, FSTs, device drivers. |
| 65816 programming manual | Instruction set, banks, direct page. |

## Local collections (names, as kept on the author's machine)

- A "The Software" tree: Byte Works (ORCA, Design.Master, Marinetti, …), Documentation (ASCII, PDF, RTF, Word), Disk Images, and a Byteworks.po for emulators.
- IIgs 6.0.1 source tree (GS.OS, GSToolbox, GSFirmware, Debugger and others) as a tarball. Read-only reference.
- System 6.0.x updates (6.0.2 to 6.0.4).
- IIgs ROM images (ROM01, ROM03) for emulators. Never redistribute.
- TOSEC Apple II GS software image collection.
- An ORCA/C 2.3.0 B1 image and an Opus ][ ORCA/C 2.1.1 B3 disc image: the 2.3 update goes on top of an older complete install.
- JuicedGS GSoft PDF issues.

## Tools

| Tool | Role |
|---|---|
| ORCA/C 2.3.0 B1 on GS/OS 6.0.1 | Target compiler and OS. |
| CiderGS | Emulator used for all device runs so far. |
| Python 3 stdlib | `mkprodos.py`, `mkorca_src.py`, bridge. |
| gcc/clang with ASan/UBSan | Host core tests (`make check`). |

## How to cite

When a lesson comes from a book, name the book and chapter in the lesson. When it comes from a run, name the compiler, OS and emulator versions.
