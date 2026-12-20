#!/usr/bin/env python3
"""Build and test a project on-device, headless: ORCA/C on GS/OS 6.x in cidergs-headless.

Prints one JSON line per step and a summary; exit status 0 when every step passed.

    python3 tools/run_suites.py --rom ROM03 --boot-disk HARDDISK.2mg --orca-disk Byteworks.po \
        --src-disk MYPROJ.2mg --src-volume MYPROJ \
        --build "execute compall" --suite smoke.exe=37 --suite tests.exe=120

--build  a shell command to run in the prefix (repeatable). It passes when the output has no "N errors found" with N > 0.
--suite  PROGRAM=COUNT (repeatable). Runs PROGRAM and expects the last "<n> checks, 0 failed" line to say n == COUNT.
         Change --pattern if your programs print their totals differently (two capture groups: checks, failed).
Needs a bootable GS/OS image with ORCA/C installed. Disks are mounted as copies (the originals stay untouched).
"""
import argparse, json, os, re, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from cgh import Cgh
from orca import Orca


def say(**kw):
    print(json.dumps(kw), flush=True)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--rom", required=True)
    ap.add_argument("--boot-disk", required=True, help="GS/OS 6.0.x hard disk image that has ORCA installed (s7d1)")
    ap.add_argument("--orca-disk", help="extra volume holding ORCA files (s7d2)")
    ap.add_argument("--src-disk", required=True, help="image with the project sources (s7d3)")
    ap.add_argument("--src-volume", required=True, help="volume name inside --src-disk")
    ap.add_argument("--src-dir", default="SRC", help="folder inside the volume that holds the sources (default SRC)")
    ap.add_argument("--extra-disk", help="one more image, e.g. sample documents (s7d4)")
    ap.add_argument("--build", action="append", default=[], help="shell command to run first (repeatable)")
    ap.add_argument("--suite", action="append", default=[], help="PROGRAM=COUNT (repeatable)")
    ap.add_argument("--pattern", default=r"(\d+) checks, (\d+) failed")
    ap.add_argument("--verbose", action="store_true", help="heartbeat on stderr every 30 s")
    ap.add_argument("--png-dir", help="write a final screenshot here")
    a = ap.parse_args()

    disks = {"s7d1": a.boot_disk}
    if a.orca_disk: disks["s7d2"] = a.orca_disk
    disks["s7d3"] = a.src_disk
    if a.extra_disk: disks["s7d4"] = a.extra_disk
    t0 = time.time(); results = []
    with Cgh(rom=a.rom, disks=disks, speed=3) as m:
        o = Orca(m, verbose=a.verbose).start()
        m.speed(3, zip_mhz=128)        # ZipGS 128 MHz: the fastest setting ORCA runs correctly on (speed 0 corrupts it)
        o.run("prefix :%s:%s" % (a.src_volume, a.src_dir))
        for cmd in a.build:
            out = o.run(cmd, timeout_s=1800)
            ok = not re.search(r"[1-9]\d* errors? found", out) and "Error" not in out
            results.append(ok); say(step=cmd, ok=ok, seconds=round(time.time() - t0), tail=out[-300:])
        for spec in a.suite:
            prog, _, want = spec.partition("=")
            out = o.run(prog, timeout_s=1800)
            mm = re.findall(a.pattern, out)
            ok = bool(mm) and mm[-1] == (want, "0")
            results.append(ok); say(step=prog, ok=ok, summary=mm[-1] if mm else None, expected=want, seconds=round(time.time() - t0))
        if a.png_dir:
            os.makedirs(a.png_dir, exist_ok=True); m.png(os.path.join(a.png_dir, "final.png"))
        st = m.status()
        say(summary=True, ok=all(results), sim_mhz=st["sim_mhz"], flips_blocked=st["speed_flips_blocked"], total_seconds=round(time.time() - t0))
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
