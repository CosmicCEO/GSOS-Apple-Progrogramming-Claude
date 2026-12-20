# Changes to the vendored KEGS core

`vendor/kegs/` is the C core of CiderGS (commit `f78deee`, "Version 1.0.1"), which is KEGS 1.38 by Kent Dickey, copied unchanged except for the list below. Copyright notices in each file are kept. License: GPL-3.0 (`COPYING`).

Left out on purpose: every window, sound-device and serial-port driver (`xdriver.c`, `windriver.c`, `macsnd_driver.c`, `pulseaudio_driver.c`, `win32snd_driver.c`, `scc_unixdriver.c`, `scc_socket_driver.c`, `scc_windriver.c`), the Swift/Metal front end, and `disas.c` (not needed to link). `src/nulldriver.c` provides empty versions of the hooks the core still calls.

## Patches

| File | Change | Why |
|---|---|---|
| `sim65816.c` | Added `int g_headless_nosleep`. `run_16ms()` skips `micro_sleep()` when it is set. | Without it each 1/60 s frame takes 1/60 s of wall time. |
| `sim65816.c` | Added `int g_headless_force_fast`. When set, the speed selection in `run_a2()` treats the CPU as fast regardless of `$C036` bit 7, treats ZipGS as enabled, and ignores the disk-motor slow-downs (`iwm_1`, `iwm_25`). | Keeps the emulated CPU out of the 1 MHz path. Off with `--accurate`. |

Finding while using these: the force-fast patch is not what breaks ORCA at speed mode 0. The same corruption appears with `--accurate`. See the README, "Speed".

To update from upstream: re-copy the files, re-apply the table above, run `make check`.
