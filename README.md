# GS/OS Apple IIgs Programming with Claude

A Claude skill that keeps what we learn about programming the Apple IIgs (65816, GS/OS, System 6.x, ORCA/C, the Toolbox), plus a headless emulator driver for compiling and testing on ORCA/C. It is project-neutral: project-specific notes belong in each project's own repository.

The skill is `skills/iigs-dev`. A future MCP server is planned below; it is not built yet, on purpose.

## Contents

```
skills/iigs-dev/
  SKILL.md                 entry point: rules, evidence levels, method
  references/
    gotchas.md             numbered lessons L-001… with evidence tags
    workflow.md            host checks → staged ProDOS image → ORCA shell
    toolbox.md             Toolbox decisions (TextEdit limits, Scrap, LineEdit, windows)
    sources.md             books, source trees, images, emulators (names only)
    headless.md            run the emulator yourself: compile and test on ORCA/C
  templates/
    settings.local.example.json   opt-in permission rules for the headless tools
tools/cidergs-headless/    headless CiderGS/KEGS core + Python driver for ORCA (GPL-3.0)
```

## Install

Personal skill (all projects):

```bash
git clone https://github.com/CosmicCEO/GSOS-Apple-Progrogramming-Claude
ln -s "$PWD/GSOS-Apple-Progrogramming-Claude/skills/iigs-dev" ~/.claude/skills/iigs-dev
```

Or copy `skills/iigs-dev` into a project's `.claude/skills/`. Claude loads it when a task involves IIgs, GS/OS, ORCA/C, ProDOS images or IIgs emulators.

## Projects using this skill

- [GSX Office](https://github.com/CosmicCEO/GSX-Office-Suite-for-GSOS): Word / Grid / Slides suite for GS/OS. Its project notes, its own lessons and its test wrapper live in that repository.

Why a skill and not a server: the knowledge is mostly prose and tables a model should read, not operations it should call. A skill costs nothing to run and loads only when relevant.

## Lessons (summary)

Full text and evidence tags are in `skills/iigs-dev/references/gotchas.md`. All device findings are emulator-only.

| Id | Lesson |
|---|---|
| L-001 | ORCA/C `double` is SANE extended, not IEEE. Never byte-copy a double; encode it arithmetically. |
| L-002 | Decimal literals are extended precision. Compare against a `double` variable. |
| L-003 | No `memmem` in ORCA's `string.h`. |
| L-005 | A code segment cannot pass 64 KB. One `segment` per file; split big ones. |
| L-006 | ProDOS root holds 51 entries. Work in a subdirectory. |
| L-007/008 | `EXEC` only switches language. Use `execute name` or the name; run `.exe` by name. |
| L-009 | Toolbox headers `#define` common words (`family`, `ok`, `topMost`). Check before naming fields. |
| L-010/011 | Draw underlines yourself. Frame `0xD5E4` + `SetDataSize` + `TaskMaster` gives scroll, resize, zoom, move. |
| L-012 | ProDOS names ≤15 characters, no `_`; CR line endings; `$B0` source. |
| L-014 | Emulated runs are slow. Shorten loops for device tests. |
| L-015-034 | Own click counting; Scrap Manager works; layout caches for typing speed; XOR caret; Shift-Tab not delivered; fresh volume per build; `QuitGS` needs an S16 file type. See `gotchas.md`. |

Design lessons: TextEdit has one ruler per record, no undo, no tables and left tabs only, so Word body text uses the app's own story engine and the standard tools for scrap, single-line fields and file dialogs. Details in `references/toolbox.md`.

Process lessons:

1. Portable core, thin UI layer. Prove on the host, then on the device.
2. Tag every claim `[hw] [emu] [host] [doc] [verify]` and never upgrade a tag without evidence.
3. Keep one canonical repo under git; diverged copies cost time.
4. A README can contradict its own table. Reconcile numbers before quoting them.

## References

Names and roles only; see `references/sources.md`. Nothing from Apple, Byte Works or ORCA is stored here (private-use licences).

- Apple IIGS Toolbox Reference, Vols 1–3 (Vol 3 ch. 49: TextEdit)
- "Toolbox Changes for System Software 6.0"
- Byte Works, *Toolbox Programming in C* (1992), Lessons 11–12
- ORCA/C manual; GS/OS Reference; 65816 programming manual
- ORCA/C 2.3.0 B1 on top of a complete 2.1.x/2.2.x install
- Bernie Unleased emulator; Python 3 stdlib tools; gcc/clang with ASan/UBSan

## Future state: MCP server `iigs-mcp`

**Trigger.** Promote a manual step to an MCP tool only after it has been done by hand three or more times and the result is checkable. Until then the skill plus scripts are enough.

**Principles.** Local only (stdio). Read-only by default; writes go to a build directory. Never uploads or republishes ORCA, Apple, ROM or disk-image content. Returns structured results (counts, paths, diffs), not logs. Every tool states its evidence level in the result.

| Phase | Tools | Gate to start |
|---|---|---|
| 1. Build wrappers | `iigs_stage`, `iigs_image_build`, `iigs_image_verify`, `iigs_image_list` (wrap a project's staging and ProDOS image scripts) | Scripts already exist and are stable. Low risk, start here. |
| 2. Lessons store | `iigs_lessons_query(topic)`, `iigs_lessons_add(tag, symptom, cause, fix, source)`; backed by one structured file generated from `gotchas.md` | Lessons exceed what fits comfortably in a skill, or a second project needs them. |
| 3. Doc and source search | `iigs_toolbox_lookup(tool, function)` returning tool number, call number, header and registers; `iigs_docs_search(query)` over a locally built index of the user's own documentation and 6.0.1 source tree (excerpts only, with file and page) | The local corpora are indexed and a plain `grep` skill step has failed repeatedly. |
| 4. Emulator driver | `iigs_run(image, commands)` → `{suite, checks, failed, seconds}`; screenshot capture | **Prototype done and verified (`[emu]`):** `tools/cidergs-headless` drives ORCA/C 2.3.0 B1 and returns a project's suite counts (about 750 checks, 12 s wall). Remaining: wrap `Orca.run` / `run_suites.py` as an `iigs_run` tool with structured output, and cover UI checks. |
| 5. Hardware loop | Same tool against a real IIgs via serial or a file-transfer bridge; flips `[emu]` lessons to `[hw]` | A working hardware path exists. |

**Open design questions.**

1. Language and SDK: Python with the official MCP SDK, or stdlib only like the existing tools.
2. Where the lessons file lives: this repo, so the skill and server share one source.
3. How to index documentation without redistributing it: store only offsets and short excerpts locally.
4. ~~Which emulator can be driven headlessly~~ Answered: CiderGS/KEGS, `tools/cidergs-headless`. Decided: it stays vendored in this repository, with the skill. It is not split into its own repository.

**Definition of done for phase 1.** `iigs_stage` and `iigs_image_verify` reproduce the current `make disk` and staging output byte for byte, with tests, and the skill's `workflow.md` is updated to call them.

## Contributing a lesson

1. Add to `references/gotchas.md`: next `L-nnn`, tag, symptom, cause, fix, source.
2. If it changes a rule, update `SKILL.md`.
3. If it contradicts an older lesson, keep the old one and edit its tag and note.

## Not included / to decide

- No licence file for the skill itself yet; the owner should choose one. `tools/cidergs-headless/` is GPL-3.0 (derived from KEGS and CiderGS) and keeps its own `COPYING`; that licence covers that folder only.
- The emulator needs a ROM and disk images that are not in this repository and must not be added.
