"""Client for cidergs-headless (build/cgh). Python 3 stdlib only.

    with Cgh(rom="ROM.03", disks={"s5d1": "System.po"}) as m:
        m.run(seconds=20)
        m.wait_text("Finder", max_frames=1800)
        print(m.screen())
"""
import json, os, shutil, subprocess, sys, tempfile

DEFAULT_BIN = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "build", "cgh")


class CghError(RuntimeError):
    pass


class Cgh:
    def __init__(self, rom=None, disks=None, binary=DEFAULT_BIN, cwd=None, realtime=False, speed=None, accurate=False, extra=(), copy_disks=True):
        # Each machine gets a fresh work dir (and so a fresh config) unless cwd is given.
        self._tmp = None if cwd else tempfile.TemporaryDirectory(prefix="cgh-")
        cwd = os.path.abspath(cwd or self._tmp.name)
        args = [os.path.abspath(binary)]
        if rom: args += ["--rom", os.path.abspath(rom)]
        if speed is not None: args += ["--speed", str(speed)]
        if realtime: args += ["--realtime"]
        if accurate: args += ["--accurate"]
        self.disk_copies = {}
        for slot, path in (disks or {}).items():          # e.g. {"s7d1": "disk.po"}
            path = os.path.abspath(path)
            if copy_disks:
                # The emulator writes straight into mounted images (compiler output, Finder window state).
                # Work on copies so the originals stay untouched. APFS makes this copy-on-write and instant.
                dst = os.path.join(cwd, "%s-%s" % (slot, os.path.basename(path)))
                if subprocess.call(["cp", "-c", path, dst], stderr=subprocess.DEVNULL):
                    shutil.copyfile(path, dst)
                self.disk_copies[slot] = dst
                path = dst
            args += ["-" + slot, path]
        args += list(extra)
        self.log = open(os.devnull, "w") if os.environ.get("CGH_QUIET", "1") == "1" else sys.stderr
        self.p = subprocess.Popen(args, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=self.log,
                                  cwd=cwd, text=True, bufsize=1)
        try:
            hello = self._read()
            if not hello.get("ready"):
                raise CghError(hello)
        except Exception:
            self.p.kill(); self.p.wait()
            if self._tmp: self._tmp.cleanup()
            raise

    def _read(self):
        line = self.p.stdout.readline()
        if not line:
            raise CghError("cgh exited (rc=%s)" % self.p.poll())
        r = json.loads(line)
        if not r.get("ok"):
            raise CghError(r.get("error", r))
        return r

    def cmd(self, name, **kw):
        self.p.stdin.write(json.dumps(dict(cmd=name, **kw)) + "\n")
        self.p.stdin.flush()
        return self._read()

    def run(self, frames=None, seconds=None):
        return self.cmd("run", **({"seconds": seconds} if seconds is not None else {"frames": frames or 1}))

    def type(self, text, nowait=False):
        """Type ASCII (\\r = Return). nowait=True queues the keys (type-ahead) and returns at once."""
        return self.cmd("type", text=text, **({"nowait": True} if nowait else {}))
    def key(self, code, down=None): return self.cmd("key", code=code, **({} if down is None else {"down": down}))
    def hotkey(self, key, apple=False, option=False, ctrl=False, shift=False):
        return self.cmd("hotkey", key=key, apple=apple, option=option, ctrl=ctrl, shift=shift)
    def peek(self, addr, length=16): return bytes.fromhex(self.cmd("peek", addr=addr, len=length)["hex"])
    def find(self, text, after=200, max=8, high=False):
        return self.cmd("find", text=text, after=after, max=max, **({"high": True} if high else {}))["matches"]
    def screen(self): return self.cmd("screen")["text"]
    def status(self): return self.cmd("status")
    def png(self, path): return self.cmd("png", path=os.path.abspath(path))
    def mark(self): return self.cmd("mark")
    def watch(self, max=3600, quiet=120, ignore=60):
        """Run until the picture stops changing. first/last: frames since mark() to the first/last change, -1 if none."""
        return self.cmd("watch", max=max, quiet=quiet, ignore=ignore)
    def mount(self, path, slot=7, drive=1): return self.cmd("mount", path=os.path.abspath(path), slot=slot, drive=drive)
    def speed(self, value, zip_mhz=None):
        return self.cmd("speed", value=value, **({} if zip_mhz is None else {"zip_mhz": zip_mhz}))
    def click(self, x, y, count=1): return self.cmd("click", x=x, y=y, count=count)
    def reset(self): return self.cmd("reset")

    def wait_text(self, text, max_frames=3600):
        """Run until `text` is on the 80-column text screen. Returns the reply; check ['found']."""
        return self.cmd("wait_text", text=text, max_frames=max_frames)

    def close(self):
        if self.p.poll() is None:
            try:
                self.cmd("quit")
            except Exception:
                self.p.kill()
            self.p.wait(timeout=10)
        if self._tmp:
            self._tmp.cleanup(); self._tmp = None

    def __enter__(self): return self
    def __exit__(self, *a): self.close()
