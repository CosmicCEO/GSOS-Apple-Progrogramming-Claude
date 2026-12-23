#!/usr/bin/env python3
"""Integration tests for cidergs-headless. Needs a user-supplied ROM and a GS/OS 6.0.x system disk:

    CGH_ROM=/path/to/ROM03 CGH_SYSTEM_DISK=/path/to/System.Disk.po python3 tests/test_headless.py

Without them the ROM-dependent tests are skipped (the no-ROM error test still runs). The ORCA test also needs
CGH_ORCA_BOOT_DISK (a GS/OS 6.0.x hard disk with ORCA/Desktop in :Developer:) and optionally CGH_ORCA_VOLUME.
"""
import os, struct, sys, tempfile, unittest, zlib
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from cgh import Cgh, CghError

ROM = os.environ.get("CGH_ROM")
SYS = os.environ.get("CGH_SYSTEM_DISK")
need = unittest.skipUnless(ROM and SYS and os.path.exists(ROM) and os.path.exists(SYS), "CGH_ROM / CGH_SYSTEM_DISK not set")


def decode_png(path):
    d = open(path, "rb").read()
    assert d[:8] == b"\x89PNG\r\n\x1a\n"
    pos, idat, w, h = 8, b"", 0, 0
    while pos < len(d):
        n, = struct.unpack(">I", d[pos:pos + 4]); typ = d[pos + 4:pos + 8]; body = d[pos + 8:pos + 8 + n]
        crc, = struct.unpack(">I", d[pos + 8 + n:pos + 12 + n])
        assert crc == zlib.crc32(typ + body) & 0xffffffff, "bad crc in " + typ.decode()
        if typ == b"IHDR": w, h = struct.unpack(">II", body[:8])
        if typ == b"IDAT": idat += body
        pos += 12 + n
    raw = zlib.decompress(idat)
    assert len(raw) == h * (1 + 3 * w)
    return w, h, raw


class NoRom(unittest.TestCase):
    def test_missing_rom_reports_error(self):
        with tempfile.TemporaryDirectory() as d, self.assertRaises(CghError):
            Cgh(rom=os.path.join(d, "nope"), cwd=d)


@need
class Boot(unittest.TestCase):
    def machine(self):
        # speed 3 (ZipGS 16 MHz) keeps idle waits short; the Speed tests use the default Unlimited mode.
        return Cgh(rom=ROM, disks={"s5d1": SYS}, speed=3)

    def test_boot_reaches_finder_and_png_is_valid(self):
        with self.machine() as m:
            self.assertIn("s5d1", m.status()["disks"])
            m.run(seconds=45)
            s = m.cmd("screen")
            self.assertTrue(s["shr"], "expected super-hires Finder")
            with tempfile.TemporaryDirectory() as d:
                p = os.path.join(d, "s.png"); m.png(p)
                w, h, raw = decode_png(p)
                self.assertGreater(w, 600); self.assertGreater(h, 400)
                self.assertGreater(len(set(raw[:200000:7])), 4, "screenshot looks blank")

    def test_runs_much_faster_than_real_time(self):
        import time
        with self.machine() as m:
            t = time.time(); m.run(seconds=30)
            self.assertLess(time.time() - t, 15, "30 emulated seconds should not take 15 s")

    def test_basic_prompt_type_and_read_text_screen(self):
        with self.machine() as m:
            m.run(seconds=45)
            m.click(570, 60); m.hotkey("o", apple=True); m.run(seconds=6)   # open System.Disk window
            m.click(90, 153, count=2)                                       # double-click BASIC.System
            self.assertTrue(m.wait_text("]", max_frames=3600)["found"], "no BASIC prompt")
            m.type("PRINT 2+3\r")
            r = m.wait_text("\n5\n", max_frames=600)
            self.assertTrue(r["found"], r["text"])

    def test_watch_times_changes_from_the_mark(self):
        with self.machine() as m:
            m.run(seconds=5)
            m.mark(); still = m.watch(max=60, quiet=30, ignore=640 * 400)    # nothing can exceed the whole picture
            self.assertEqual((still["first"], still["last"], still["settled"]), (-1, -1, True))
            m.mark(); r = m.watch(max=30, quiet=30, ignore=-1)               # everything counts: first frame
            self.assertEqual((r["first"], r["frames"], r["settled"]), (1, 30, False))

    def test_hard_reset_reboots(self):
        with self.machine() as m:
            m.run(seconds=45); m.reset(); m.run(seconds=45)
            self.assertTrue(m.cmd("screen")["shr"])

    def test_bad_commands_do_not_kill_it(self):
        with self.machine() as m:
            for bad in ({"cmd": "nope"}, {"cmd": "type"}, {"cmd": "mount", "path": "/does/not/exist"}):
                with self.assertRaises(CghError): m.cmd(bad.pop("cmd"), **bad)
            m.p.stdin.write("this is not json\n"); m.p.stdin.flush()
            with self.assertRaises(CghError): m._read()
            self.assertEqual(m.status()["fatal"], 0)


@need
class Speed(unittest.TestCase):
    def test_default_is_unlimited_and_far_above_stock_speed(self):
        with Cgh(rom=ROM, disks={"s5d1": SYS}) as m:
            st = m.status()
            self.assertEqual((st["limit_speed"], st["speed_target"], st["force_fast"]), (0, 0, True))
            m.run(seconds=3)
            st = m.status()
            self.assertEqual(st["limit_speed"], 0)
            self.assertTrue(st["cpu_fast"])
            self.assertGreater(st["sim_mhz"], 145, "simulated speed below the 145 MHz baseline: %r" % st)

    def test_right_click_cannot_drop_speed(self):
        with Cgh(rom=ROM, disks={"s5d1": SYS}) as m:
            m.run(seconds=2)
            m.cmd("mouse", x=300, y=200, buttons=4); m.cmd("mouse", x=300, y=200, buttons=0)   # KEGS: right button cycles speed
            m.run(frames=2)
            st = m.status()
            self.assertEqual(st["limit_speed"], 0)
            self.assertGreaterEqual(st["speed_flips_blocked"], 1)

    def test_speed_command_changes_target_and_is_then_enforced(self):
        with Cgh(rom=ROM, disks={"s5d1": SYS}) as m:
            m.speed(2); m.run(frames=30)
            st = m.status(); self.assertEqual((st["limit_speed"], st["speed_target"]), (2, 2))
            m.speed(0); m.run(frames=30)
            self.assertEqual(m.status()["limit_speed"], 0)


@need
class Memory(unittest.TestCase):
    def test_peek_and_find_read_screen_text(self):
        with Cgh(rom=ROM, disks={"s7d1": SYS}, speed=3) as m:
            m.run(seconds=60)
            h = m.find("GS/OS", after=8, max=4)
            self.assertTrue(h, "no GS/OS text found in RAM after boot")
            self.assertEqual(m.peek(h[0]["addr"], 5), b"GS/OS")


ORCA_DISK = os.environ.get("CGH_ORCA_BOOT_DISK")      # GS/OS 6.0.x hard disk with ORCA/Desktop (see README)
ORCA_LIB = os.environ.get("CGH_ORCA_VOLUME")          # optional second ORCA volume
need_orca = unittest.skipUnless(ROM and ORCA_DISK and os.path.exists(ORCA_DISK), "CGH_ORCA_BOOT_DISK not set")


@need_orca
class OrcaShell(unittest.TestCase):
    def test_commands_run_and_finish(self):
        from orca import Orca
        disks = {"s7d1": ORCA_DISK}
        if ORCA_LIB: disks["s7d2"] = ORCA_LIB
        with Cgh(rom=ROM, disks=disks, speed=3) as m:
            o = Orca(m).start(); m.speed(3, zip_mhz=128)
            self.assertIn("hello cgh", o.run("echo hello cgh", timeout_s=120))
            self.assertIn("HARDDISK", o.run("catalog :HARDDISK", timeout_s=120))   # a second command: the marker is unique per run


if __name__ == "__main__":
    unittest.main(verbosity=2)