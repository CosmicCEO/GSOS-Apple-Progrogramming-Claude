"""Drive the ORCA shell inside cidergs-headless.

Launches ORCA.Sys16 from the Finder, opens Windows > Shell Window, runs commands, and reads their output
back out of emulated RAM (the window is drawn in super-hires, so the text screen does not show it).
Coordinates are 640x400 screen pixels and match the "System Software 6.0.1 Harddisk" image, whose Developer
window shows ORCA.Sys16 first; pass others if your image differs.

Use the machine at ZipGS 128 MHz (`m.speed(3, zip_mhz=128)`) after start(). Speed 0 ("unlimited") makes ORCA
corrupt its own window after a few big compiles. See README, "Lessons".
"""
import itertools, re, sys, time
from cgh import Cgh

_ids = itertools.count(1)


class OrcaTimeout(TimeoutError):
    pass


class OrcaBuildError(RuntimeError):
    """The compiler or linker reported errors; the message holds the end of the shell output."""


class Orca:
    def __init__(self, m, launcher=(101, 116), windows_menu=(160, 8), shell_item=(180, 82), boot_seconds=90, verbose=False, script=":HARDDISK:CGHW.EXEC"):
        self.m, self.launcher, self.windows_menu, self.shell_item = m, launcher, windows_menu, shell_item
        self.boot_seconds = boot_seconds
        self.verbose = verbose
        self.script = script          # scratch EXEC file, on the boot volume

    # --- start up -------------------------------------------------------------------------------
    def start(self):
        """Boot to the Finder (current speed), launch ORCA.Sys16, open the shell window."""
        m = self.m
        m.run(seconds=self.boot_seconds)
        m.click(*self.launcher, count=2); m.run(seconds=20)
        m.cmd("mouse", x=self.windows_menu[0], y=self.windows_menu[1]); m.run(frames=4)
        m.cmd("mouse", x=self.windows_menu[0], y=self.windows_menu[1], button=True); m.run(frames=6)
        m.cmd("mouse", x=self.shell_item[0], y=self.shell_item[1]); m.run(frames=4)
        m.cmd("mouse", x=self.shell_item[0], y=self.shell_item[1], button=False); m.run(seconds=3)
        return self

    # --- commands -------------------------------------------------------------------------------
    def _peek_range(self, a, b):
        return b"".join(self.m.peek(x, min(4096, b - x)) for x in range(a, b, 4096))

    @staticmethod
    def _text(raw):
        return raw.replace(b"\r", b"\n").decode("latin1")

    def clear(self):
        """Empty the shell window (Cmd-A, Delete). Needed: after a few hundred KB of compiler output the window's
        text buffer overflows and the window shows garbage, after which commands stop completing."""
        self.m.hotkey("a", apple=True); self.m.run(frames=20)
        self.m.key(0x33); self.m.run(frames=60)       # ADB 0x33 = Delete

    def _errors(self):
        """Where RAM says "<n> errors found" with n > 0, as {(address, count)}. The shell stops a script there, so
        the END marker never prints and, without this, a broken build only times out."""
        out = set()
        for word in ("error found", "errors found"):
            for h in self.m.find(word, after=0, max=32):
                mm = re.search(rb"\r *([1-9]\d*) $", self.m.peek(h["addr"] - 8, 8))   # line start: the compiler holds "1 error found." too
                if mm: out.add((h["addr"], int(mm.group(1))))
        return out

    def run(self, cmd, timeout_s=300.0, poll_frames=30, max_bytes=200000):
        """Run one shell command, wait for it to finish, return its output text.

        The command is written into a one-line EXEC script together with `echo ENDnX` (n counts up), and the script is
        executed. The shell prints ENDnX only when the command is done, and ENDnX is unique, so stale copies of old
        window text in RAM cannot be mistaken for it. (Typing the marker after the command does not work: the
        compiler and `execute` flush the keyboard buffer. Matching the command's own last line, such as "done",
        does not work either, because the same text is already in RAM from earlier runs.)
        Side effects of cmd (prefix, files) are real, the script is only a carrier.
        timeout_s is wall-clock seconds."""
        m = self.m
        self.clear()
        k = next(_ids); end = "END%dX" % k; w = self.script
        for line in ("delete %s" % w, "echo %s >%s" % (cmd, w), "echo echo %s >>%s" % (end, w), "filetype %s $B0 6" % w):
            m.type(line + "\r"); m.run(frames=30)       # one at a time: a warning line makes the shell drop typed-ahead keys
        old = self._errors()              # stale copies of an earlier failure stay in RAM
        m.type("execute %s\r" % w)
        pat = "\r%s" % end          # not ...\r: echo keeps the space before ">>" in the file
        t0 = time.monotonic(); next_beat = 30
        while True:
            hits = [h["addr"] for h in m.find(pat, after=0, max=16)]
            if hits: break
            bad = self._errors() - old
            if bad:
                m.run(frames=120)         # let the message finish
                a = min(x for x, _ in bad)
                tail = self._text(self._peek_range(max(0, a - 1500), a + 16))
                raise OrcaBuildError("%r failed:\n%s" % (cmd, tail))
            if time.monotonic() - t0 > timeout_s:
                raise OrcaTimeout("%r did not finish within %ss" % (cmd, timeout_s))
            m.run(frames=poll_frames)
            if self.verbose and time.monotonic() - t0 > next_beat:
                next_beat += 30
                print("[orca] %ds waiting for %r, vbl %d" % (time.monotonic() - t0, cmd, m.status()["vbl"]), file=sys.stderr, flush=True)
        e = max(hits)
        text = self._text(self._peek_range(max(0, e - max_bytes), e))
        cut = text.rfind("execute %s\n" % w)
        return text[cut + len("execute %s\n" % w):] if cut >= 0 else text
