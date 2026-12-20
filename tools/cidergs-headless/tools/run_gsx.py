#!/usr/bin/env python3
"""Compile and test the GSX core on-device, headless. Prints one JSON line per step and a final summary.

    python3 tools/run_gsx.py --rom ROM03 --boot-disk HARDDISK.2mg --orca-disk Byteworks.po \
        --src-disk GSX-SEG19.2mg --src-volume GSX.SEG19 [--office-disk GSX-OFFICE.2mg]

Exit status 0 when every step passed. Needs a bootable GS/OS image with ORCA/C installed.
"""
import argparse, json, os, re, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from cgh import Cgh
from orca import Orca

SUITES = [("gsxsmoke.exe", 37), ("tword.exe", 364), ("tgrid.exe", 304), ("tdeck.exe", 53)]


def say(**kw):
    print(json.dumps(kw), flush=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--rom", required=True)
    ap.add_argument("--boot-disk", required=True, help="GS/OS 6.0.x hard disk image that has ORCA installed")
    ap.add_argument("--orca-disk", help="extra volume holding ORCA files, mounted as s7d2")
    ap.add_argument("--src-disk", required=True, help="staged GSX image from tools/mkorca_src.py")
    ap.add_argument("--src-volume", required=True, help="volume name inside --src-disk, e.g. GSX.SEG19")
    ap.add_argument("--office-disk", help="GSX.OFFICE sample documents (s7d4)")
    ap.add_argument("--steps", default="compall,smoke,testall,tword,tgrid,tdeck", help="comma list")
    ap.add_argument("--verbose", action="store_true", help="heartbeat on stderr every 30 s")
    ap.add_argument("--png-dir", help="write a screenshot after each step")
    a = ap.parse_args()

    disks = {"s7d1": a.boot_disk}
    if a.orca_disk: disks["s7d2"] = a.orca_disk
    disks["s7d3"] = a.src_disk
    if a.office_disk: disks["s7d4"] = a.office_disk
    steps = a.steps.split(",")
    t0 = time.time(); results = []
    with Cgh(rom=a.rom, disks=disks, speed=3) as m:
        o = Orca(m, verbose=a.verbose).start()
        m.speed(3, zip_mhz=128)                       # ZipGS 128 MHz: fastest setting that ORCA runs correctly on (speed 0 corrupts, see PATCHES)
        o.run("prefix :%s:SRC" % a.src_volume)
        if "compall" in steps:
            out = o.run("execute compall", timeout_s=900)
            ok = " errors found" in out and not re.search(r"[1-9]\d* errors? found", out) and "Error" not in out
            results.append(("compall", ok)); say(step="compall", ok=ok, seconds=round(time.time() - t0), tail=out[-300:])
        if "testall" in steps:
            out = o.run("execute testall", timeout_s=1800)
            ok = not re.search(r"[1-9]\d* errors? found", out)
            results.append(("testall", ok)); say(step="testall", ok=ok, seconds=round(time.time() - t0), tail=out[-300:])
        if "smoke" in steps:
            out = o.run("gsxsmoke.exe", timeout_s=900)
            mm = re.findall(r"(\d+) checks, (\d+) failed", out)
            ok = bool(mm) and mm[-1] == ("37", "0")
            results.append(("smoke", ok)); say(step="gsxsmoke.exe", ok=ok, summary=mm[-1] if mm else None, seconds=round(time.time() - t0))
        for name, want in SUITES[1:]:
            key = name.split(".")[0]
            if key in steps:
                out = o.run(name, timeout_s=1800)
                mm = re.findall(r"(\d+) checks, (\d+) failed", out)
                ok = bool(mm) and mm[-1] == (str(want), "0")
                results.append((key, ok)); say(step=name, ok=ok, summary=mm[-1] if mm else None, expected=want, seconds=round(time.time() - t0))
        if a.png_dir:
            os.makedirs(a.png_dir, exist_ok=True); m.png(os.path.join(a.png_dir, "final.png"))
        st = m.status(); say(summary=True, ok=all(r for _, r in results), sim_mhz=st["sim_mhz"], flips_blocked=st["speed_flips_blocked"], total_seconds=round(time.time() - t0))
    return 0 if all(r for _, r in results) else 1


if __name__ == "__main__":
    sys.exit(main())
