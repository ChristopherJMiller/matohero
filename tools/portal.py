#!/usr/bin/env python3
"""tools/portal.py: boot, wait in the hub, walk to Piraka Bluff's portal, shoot it and say whether the level
loaded or the screen stayed black (docs/running.md, "Known: a black screen at a level change"; wine1, wine2).

  tools/portal.py [--linux] [--exe EXE] [--entries N] [--hub-wait S[,S...]] [--out DIR] [--enter-stuck]
                  [--after-lit SECS] [-- ARGS]

Each entry is a session of its own (tools/playgame start --wait, under the game lock for Wine, the Linux lock
with --linux): the boot by screens (tools/smoke.py's boot_by_screens: the title music, then each key checked
on a screenshot; the save screen is cancelled with Escape, Up, Yes, Return), the hub wait (the Toa stands at
the spawn), wine1's route to the portal and a visual servo until the shoot icon shows under the "Piraka
Bluff" caption (a full turn first when the walk has drifted out of sight of it; no icon at all restarts the
session: "lost"), the shot, then a screenshot every 2 s and the game's CPU load until the level shows (dark,
then lit) or --watch seconds pass (a black screen: the last shot is kept). Then the session is stopped.
Arguments after -- go to the game (playgame start -- ARGS), for example the original's NOBGLOAD with its
whole default list (docs/running.md, "Known: a black screen at a level change").

BGProc (TheDownloadManager->BGProc, the pointer the race leaves stale) is read all along where it can be:
under Wine with tools/winpeek (ReadProcessMemory through the session's wineserver, no debugger; the addresses
are the original's, or from the exe's map file: build/Bionicle.map, build-clang/Bionicle.map), on Linux from
/proc/PID/mem (this tool makes itself the session's subreaper, so the game is its descendant and Yama allows
the read; addresses from build-linux/bionicle.map, plus the load address of a PIE build; not on an x86_64 exe,
build-linux64/bionicle, whose fields are elsewhere: its entries are not checked for a stale BGProc). Stuck means
BGProc non-NULL with BGAction 0 (and the loader's bg_active NULL where it is known) in 3 samples running: the next
level change would hang. When it is stuck before the portal the tool says so and restarts the session instead
of entering (the workaround for the original; the port builds have the fix, docs/linux.md 1.20); --enter-stuck
enters anyway.

--hub-wait takes one value or a list cycled over the entries (seconds; default 30). OUT (default
build/scratch/portal/<time>) gets one folder per entry: run.log, peek.log or mem.log (the samples), the boot
screens, the route's shots, black.png or lit.png (and with --after-lit SECS a shot every 2 s for SECS after it,
after-NNN.png: the level's opening cutscene). stdout gets one line per entry and a summary. Exit status: 0
every entry loaded, 1 a black screen, 2 an entry that never got in (missed the portal, boot failed).

Set PLAYGAME_OWNER (default "portal") and, with --linux, BH_PLAY_DIR to a folder of your own (in a workspace,
playgame's default: build/scratch/NAME/play-linux). The game runs
headless and muted; anything this tool starts under Wine gets the software-GPU variables tools/playgame sets.
"""
import argparse
import ctypes
import getpass
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import threading
import time
import uuid

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import smoke  # noqa: E402

ROOT = smoke.ROOT                      # the main tree: run/game, run/prefix, run/play
BASE = os.path.dirname(HERE)           # this tree
PLAYGAME = os.path.join(HERE, "playgame")
ORIGINAL = os.path.join(ROOT, "run/game/Bionicle.exe")
HZ = os.sysconf("SC_CLK_TCK")
_LVP64 = "/run/opengl-driver/share/vulkan/icd.d/lvp_icd.x86_64.json"
SOFTWARE_GPU = {"LIBGL_ALWAYS_SOFTWARE": "1", "GALLIUM_DRIVER": "llvmpipe",
                "VK_DRIVER_FILES": _LVP64 if os.path.exists(_LVP64) else "/nonexistent/bh-no-vulkan.json"}
SOFTWARE_GPU["VK_ICD_FILENAMES"] = SOFTWARE_GPU["VK_DRIVER_FILES"]

# The original's addresses (docs/running.md): TheDownloadManager (a pointer), and in it BGProc and
# BGInfo.BGAction; bgproc_pc.c's bg_active.
ORIG_ADDRS = {"dm": 0x64ce84, "bg_active": 0x34c428c, "posted": 0x64cecc}
BGPROC_OFF, BGACTION_OFF = 0x40c0, 0x40e4
MAP_SYMS = {"dm": ("?TheDownloadManager@@3PAUDownloadManager@@A", "TheDownloadManager"),
            "bg_active": ("_bg_active", "bg_active"), "posted": ("?BGRequestsPosted@@3HA", "BGRequestsPosted")}

# wine1's route from the spawn (play3's, calibrated under Wine), then approach()'s servo.
ROUTE = [
    ("hold", "Up", 4), ("hold", "Up", 4), ("hold", "Up", 4), ("shot", "w1"),
    ("hold", "Up Right", 1.5), ("hold", "Up", 2), ("shot", "w4"),
    ("mouse", 25, 0, 4), ("sleep", 2), ("hold", "Up", 3), ("shot", "w8"),
    ("hold", "Up Right", 1.5), ("hold", "Up", 3), ("shot", "w9"),
    ("hold", "Down", 1), ("mouse", -60, 0, 6), ("sleep", 2), ("shot", "w10"),
]
ICON_CROP = "110x80+460+630"       # the shoot icon under the caption: orange, 0.11 shown, 0.00 not
CAPTION_CROP = "260x40+380+600"    # the portal's caption when in range: white text
# "Piraka Bluff"'s white pixels in CAPTION_CROP: 15.4% in a 235x30 box at +13+9 in every Wine run of wine1's;
# "Shattered Wreck" (the next portal) fills the crop's width (252x30+0+9, 13.7%).
CAPTION_BOX = (235, 30, 13, 9)


class Entry:
    def __init__(self, a, n, out, hub_wait):
        self.a, self.n, self.out, self.hub_wait = a, n, out, hub_wait
        self.t0 = time.time()
        self.mark = uuid.uuid4().hex
        self.pid = None
        self.reader = None
        self.race = None
        os.makedirs(out, exist_ok=True)

    def log(self, msg):
        with open(os.path.join(self.out, "run.log"), "a") as f:
            f.write("%s %7.1f %s\n" % (time.strftime("%H:%M:%S"), time.time() - self.t0, msg))

    def pg(self, *args, check=True, timeout=180):
        cmd = [PLAYGAME] + (["--linux"] if self.a.linux else []) + list(args)
        r = subprocess.run(cmd, capture_output=True, text=True, timeout=timeout)
        if check and r.returncode != 0:
            raise RuntimeError("playgame %s: %s" % (" ".join(args), (r.stdout + r.stderr).strip()[-300:]))
        return r.stdout.strip()

    def shot(self, path):
        if not os.path.isabs(path):
            path = os.path.join(self.out, path + ".png")
        self.pg("shot", path)
        return path


# ------------------------------------------------------------------ images

def mean(png):
    try:
        return float(smoke.im(png, "-colorspace", "gray", "-format", "%[fx:mean]", "info:") or 0)
    except ValueError:
        return -1.0


def icon(png):
    try:
        return float(smoke.im(png, "-crop", ICON_CROP, "+repage", "-fx", "(r-b>0.3&&r>0.45&&g>0.15)?1:0",
                              "-format", "%[fx:mean]", "info:") or 0)
    except ValueError:
        return 0.0


def caption(png):
    """True when the caption is "Piraka Bluff": its white text's box in CAPTION_CROP (a few pixels' slack)."""
    out = smoke.im(png, "-crop", CAPTION_CROP, "+repage", "-fx", "(r>0.9&&g>0.9&&b>0.9)?1:0",
                   "-format", "%@", "info:")
    m = re.search(r"(\d+)x(\d+)\+(\d+)\+(\d+)\s*$", out)
    if not m:
        return False
    w, h, x, y = (int(v) for v in m.groups())
    W, H, X, Y = CAPTION_BOX
    return abs(w - W) <= 8 and abs(h - H) <= 5 and abs(x - X) <= 6 and abs(y - Y) <= 5


def portal(png):
    """(coverage, centroid x 0..1) of the portal's blue glow in the top 480 rows."""
    base = [png, "-crop", "1024x480+0+0", "+repage", "-resize", "256x120!", "-fx",
            "(b>0.5&&b-r>0.25&&b-g>0.08)?1:0", "-colorspace", "gray"]
    try:
        cov = float(smoke.im(*base, "-format", "%[fx:mean]", "info:") or 0)
    except ValueError:
        cov = 0.0
    if cov < 0.002:
        return cov, None
    out = smoke.im(*base, "-define", "identify:moments=true", "-verbose", "info:")
    m = re.search(r"Centroid: ([0-9.]+),", out)
    return cov, (float(m.group(1)) / 256 if m else None)


# ------------------------------------------------------------------ BGProc

def map_addrs(mapfile):
    """{"dm": address of TheDownloadManager, "bg_active": ...} from a map: MSVC's and lld-link's (the
    "Rva+Base" column, after the symbol) or lld's ELF map (the VMA, first)."""
    want = {name: key for key, names in MAP_SYMS.items() for name in names}
    found = {}
    try:
        lines = open(mapfile, errors="replace")
    except OSError:
        return found
    for line in lines:
        f = line.split()
        if len(f) < 3:
            continue
        if ":" in f[0] and f[1] in want:                          # 0003:02977e28  ?Sym  02f7ce28  obj
            found.setdefault(want[f[1]], int(f[2], 16))
        elif f[-1] in want and re.fullmatch(r"[0-9a-f]+", f[0]):  # VMA LMA Size Align Sym
            found.setdefault(want[f[-1]], int(f[0], 16))
    return found


def addrs_for(e, exe_copy):
    if not e.a.linux and (not e.a.exe or os.path.realpath(e.a.exe) == os.path.realpath(ORIGINAL)):
        return dict(ORIG_ADDRS), "the original's"
    cands = [os.path.splitext(exe_copy)[0] + ".map", exe_copy + ".map"] if exe_copy else []
    if e.a.exe:
        cands += [os.path.splitext(e.a.exe)[0] + ".map", e.a.exe + ".map"]
    for m in cands:
        if os.path.exists(m):
            d = map_addrs(m)
            if "dm" in d:
                return d, os.path.relpath(m, BASE) if m.startswith(BASE) else m
    return None, "no map file"


class Sampler(threading.Thread):
    """Samples (t, BGProc, BGAction, bg_active, BGRequestsPosted; None where unknown) about every `every`
    seconds into self.samples and LOG."""

    def __init__(self, log, every=2.0):
        super().__init__(daemon=True)
        self.samples, self.done, self.every, self.logpath = [], False, every, log
        self.error = None

    def read(self):
        raise NotImplementedError

    def run(self):
        with open(self.logpath, "a") as f:
            while not self.done:
                t = time.time()
                try:
                    s = self.read()
                except Exception as ex:  # noqa: BLE001 - a session going away
                    self.error = repr(ex)
                    s = None
                if s is not None:
                    self.add(f, t, s)
                time.sleep(max(0.2, self.every - (time.time() - t)))

    def add(self, f, t, s):
        self.samples.append((t,) + s)
        f.write("%.1f BGProc=%s BGAction=%s bg_active=%s posted=%s\n" % (
            t, hexs(s[0]), "?" if s[1] is None else s[1], hexs(s[2]), "?" if s[3] is None else s[3]))
        f.flush()

    def stop(self):
        self.done = True

    def stuck(self, n=3, since=0.0):
        """The first sample of n running with BGProc set, no action, the loader idle (where known)."""
        run = []
        for s in self.samples:
            if s[0] < since:
                continue
            t, proc, action, active = s[:4]
            if proc and action == 0 and not active:
                run.append(s)
                if len(run) >= n:
                    return run[0]
            else:
                run = []
        return None


def hexs(v):
    return "?" if v is None else "%#x" % v


def pie_base(pid):
    """Where the kernel loaded a PIE exe (ELF type ET_DYN): the start of its first mapping in /proc/PID/maps;
    0 for a fixed-address exe (ET_EXEC), whose map addresses are absolute."""
    try:
        exe = os.readlink("/proc/%d/exe" % pid)
        with open(exe, "rb") as f:
            if struct.unpack_from("<H", f.read(18), 16)[0] != 3:
                return 0
        for line in open("/proc/%d/maps" % pid):
            f = line.split()
            if len(f) >= 6 and f[5] == exe:
                return int(f[0].split("-")[0], 16)
    except (OSError, struct.error):
        pass
    return 0


class ProcMem(Sampler):
    """/proc/PID/mem of the Linux game (a descendant of this process: see subreaper())."""

    def __init__(self, log, pid, addrs):
        super().__init__(log)
        base = pie_base(pid)  # the map's addresses are the exe's own: a PIE build (s64c) loads elsewhere
        self.pid, self.addrs = pid, {k: v + base for k, v in addrs.items()}

    def u32(self, f, addr):
        f.seek(addr)
        b = f.read(4)
        return struct.unpack("<I", b)[0] if len(b) == 4 else None

    def read(self):
        with open("/proc/%d/mem" % self.pid, "rb", buffering=0) as f:
            dm = self.u32(f, self.addrs["dm"])
            if not dm:
                return None
            proc = self.u32(f, dm + BGPROC_OFF)
            action = self.u32(f, dm + BGACTION_OFF)
            active = self.u32(f, self.addrs["bg_active"]) if "bg_active" in self.addrs else None
            posted = self.u32(f, self.addrs["posted"]) if "posted" in self.addrs else None
            return proc, action, active, posted


class WinePeek(Sampler):
    """tools/winpeek's peek.exe in a loop, under the session's wineserver."""

    def __init__(self, log, peek, winpid, addrs, env):
        super().__init__(log)
        toks = ["*%x+%x" % (addrs["dm"], BGPROC_OFF), "*%x+%x" % (addrs["dm"], BGACTION_OFF)]
        self.keys = ["bg_active", "posted"]
        toks += ["%x" % addrs.get(k, 0) for k in self.keys]   # address 0 reads as "?"
        self.ntok = len(toks)
        self.proc = subprocess.Popen(["wine", peek, winpid, "-n", "1000000", "-i", "1000"] + toks,
                                     stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                                     env=env, start_new_session=True, text=True)

    def run(self):
        with open(self.logpath, "a") as f:
            for line in self.proc.stdout:
                p = line.split()
                if self.done:
                    break
                if len(p) != self.ntok + 1 or not p[0].startswith("t="):
                    continue
                v = [int.from_bytes(bytes.fromhex(x), "little") if x != "?" else None for x in p[1:]]
                self.add(f, time.time(), tuple(v))

    def stop(self):
        self.done = True
        try:
            os.killpg(self.proc.pid, 15)
        except ProcessLookupError:
            pass


def subreaper():
    """PR_SET_CHILD_SUBREAPER: playgame's supervisor (started in a session of its own by `playgame start`,
    which then exits) is reparented to this process, so the Linux game is this process's descendant and
    /proc/PID/mem is readable under Yama's ptrace_scope 1, without a debugger."""
    libc = ctypes.CDLL(None, use_errno=True)
    return libc.prctl(36, 1, 0, 0, 0) == 0


def reap():
    try:
        while os.waitpid(-1, os.WNOHANG)[0] > 0:
            pass
    except ChildProcessError:
        pass


def wine_env(prefix):
    env = dict(os.environ, WINEPREFIX=prefix, WINEDEBUG="-all", **SOFTWARE_GPU)
    env.pop("BH_RUN_MARK", None)
    env.pop("DISPLAY", None)
    return env


def winpid(env):
    r = subprocess.run(["winedbg"], input="info process\nquit\n", capture_output=True, text=True, env=env,
                       timeout=90)
    for line in r.stdout.splitlines():
        m = re.match(r"\s*([0-9a-f]{8})\s+\d+\s+.*bionicle\.exe", line, re.I)
        if m:
            return m.group(1)
    return None


def peek_exe():
    for d in (BASE, ROOT):
        p = os.path.join(d, "build/winpeek/peek.exe")
        if os.path.exists(p):
            return p
    return None


# ------------------------------------------------------------------ the session

def session_file(a):
    if a.linux:
        return os.path.join(os.environ.get("BH_PLAY_DIR") or os.path.join(ROOT, "run/play-linux"), "session.json")
    return os.path.join(ROOT, "run/play/session.json")


def wine_game_pid(mark):
    for d in os.listdir("/proc"):
        if not d.isdigit():
            continue
        try:
            cmd = open("/proc/%s/cmdline" % d, "rb").read().replace(b"\0", b" ").decode("latin-1").lower()
            if "bionicle.exe" not in cmd or "playgame" in cmd or "explorer" in cmd:
                continue
            if ("BH_RUN_MARK=" + mark).encode() in open("/proc/%s/environ" % d, "rb").read().split(b"\0"):
                return int(d)
        except OSError:
            continue
    return None


def cpu_ticks(pid):
    try:
        f = open("/proc/%d/stat" % pid).read().rsplit(")", 1)[1].split()
        return int(f[11]) + int(f[12])
    except (OSError, IndexError, TypeError):
        return None


def start(e):
    a = e.a
    os.environ["BH_RUN_MARK"] = e.mark
    watch = smoke.MusicWatch(os.path.join(e.out, "music.log"), "BH_RUN_MARK=" + e.mark)
    watch.start()
    args = ["start", "--wait", "--timeout", str(a.timeout)] + (["--exe", a.exe] if a.exe else [])
    if a.game_args:
        args += ["--"] + a.game_args
    e.log("start: playgame %s%s" % ("--linux " if a.linux else "", " ".join(args)))
    r = subprocess.run([PLAYGAME] + (["--linux"] if a.linux else []) + args, capture_output=True, text=True)
    e.log("start rc %d: %s" % (r.returncode, (r.stdout + r.stderr).strip()[-400:]))
    if r.returncode:
        watch.stop()
        return None
    s = json.load(open(session_file(a)))
    for _ in range(60):
        e.pid = s.get("game") if a.linux else wine_game_pid(e.mark)
        if e.pid:
            break
        time.sleep(0.5)
        s = json.load(open(session_file(a)))
    e.log("session: supervisor %s, game pid %s, exe %s" % (s.get("supervisor"), e.pid, s.get("exe")))
    if not a.linux and e.pid:
        try:
            genv = dict(l.split("=", 1) for l in open("/proc/%d/environ" % e.pid).read().split("\0") if "=" in l)
        except OSError:
            genv = {}
        bad = [k for k, v in SOFTWARE_GPU.items() if genv.get(k) != v]
        if bad:
            e.log("the game lacks the software-GPU variables %s: stopping" % bad)
            watch.stop()
            e.pg("stop", check=False)
            raise SystemExit("portal.py: the Wine game lacks %s: stopped" % bad)
    try:
        refdir = a.ref
        t_last = smoke.boot_by_screens(lambda: smoke.title_anchor(os.path.join(e.out, "music.log")), e.shot,
                                       lambda key: e.pg("key", key), e.log, refdir, 480, e.out)
    finally:
        watch.stop()
    if t_last is None:
        return None
    start_reader(e, s)
    time.sleep(6)
    e.shot("hub0")
    e.log("boot: the hub")
    return t_last


def elf64(path):
    """An x86_64 exe (ELFCLASS64): the 64-bit build (docs/64bit.md), where TheDownloadManager's fields are not at
    BGPROC_OFF and BGACTION_OFF (cl's offsets) and its pointers are 8 bytes."""
    try:
        with open(path, "rb") as f:
            h = f.read(5)
        return h[:4] == b"\x7fELF" and h[4] == 2
    except (OSError, TypeError):
        return False


def start_reader(e, s):
    a = e.a
    if a.linux and elf64(s.get("exe")):
        e.log("BGProc: not read (an x86_64 exe: the offsets are the 32-bit builds')")
        return
    addrs, where = addrs_for(e, s.get("exe"))
    if not addrs:
        e.log("BGProc: not read (%s)" % where)
        return
    if a.linux:
        if not e.pid:
            return
        e.reader = ProcMem(os.path.join(e.out, "mem.log"), e.pid, addrs)
        try:
            e.reader.read()
        except OSError as ex:
            e.log("BGProc: /proc/%d/mem not readable (%s)" % (e.pid, ex))
            e.reader = None
            return
    else:
        peek = peek_exe()
        env = wine_env(s.get("prefix") or os.path.join(ROOT, "run/prefix"))
        wp = winpid(env) if peek else None
        if not wp:
            e.log("BGProc: not read (%s)" % ("no Windows pid" if peek else "no build/winpeek/peek.exe: "
                                             "tools/winpeek/build.sh"))
            return
        e.reader = WinePeek(os.path.join(e.out, "peek.log"), peek, wp, addrs, env)
    e.reader.start()
    e.log("BGProc: reading (%s addresses: TheDownloadManager %#x, bg_active %s)" % (
        where, addrs["dm"], hexs(addrs.get("bg_active"))))


def stop(e):
    if e.reader:
        e.reader.stop()
    out = e.pg("stop", check=False, timeout=120)
    e.log("stop: %s" % out)
    reap()
    if e.a.linux:
        try:
            glog = open(os.path.join(os.path.dirname(session_file(e.a)), "game.log"), errors="replace").read()
        except OSError:
            glog = ""
        if e.a.race:
            e.race = "switch on" if "sync: test switch BH_TEST_SETEVENT_WAIT" in glog else "switch NOT seen in game.log"
            n = glog.count("no waiter came back")
            if n:
                e.race += ", %d waits gave up" % n
            e.log("race: %s" % e.race)
    if not e.a.linux:
        # Never a save under Wine: the shared prefix's save folder holds nuconfig.txt alone.
        saves = os.path.join(ROOT, "run/prefix/drive_c/users", getpass.getuser(), "AppData/Local/EIDOS/BIONICLE Heroes")
        extra = [f for f in (os.listdir(saves) if os.path.isdir(saves) else []) if f.lower() != "nuconfig.txt"]
        if extra:
            e.log("WARNING: the prefix's save folder holds %s" % extra)
            print("portal.py: WARNING: the Wine prefix's save folder holds %s" % extra, file=sys.stderr)


# ------------------------------------------------------------------ the route

def run_steps(e, steps):
    for st in steps:
        k = st[0]
        if k == "hold":
            e.pg("hold", st[1], str(st[2]))
        elif k == "mouse":
            e.pg("mouse", "rel", str(st[1]), str(st[2]), str(st[3]))
        elif k == "sleep":
            time.sleep(st[1])
        elif k == "shot":
            e.shot(st[1])
    e.log("route: %d steps" % len(steps))


def approach(e, tries=40):
    """From the route's end: turn the portal's glow to the middle-right and step in until its caption shows,
    then sweep small turns until the shoot icon shows under it (the icon follows the Toa's facing)."""
    lost, sweep = 0, 0
    SWEEP = [8, 8, 8, 8, -40, -8, -8, -8, 32]
    for i in range(tries):
        png = e.shot("ap-%02d" % i)
        ic, cap = icon(png), caption(png)
        cov, cx = portal(png)
        e.log("approach %d: icon %.3f caption %s portal %.3f at %s" % (
            i, ic, "Piraka" if cap else "-", cov, "%.2f" % cx if cx is not None else "-"))
        if ic > 0.03 and cap:
            return True
        if cap:
            if sweep < len(SWEEP):
                e.pg("mouse", "rel", str(SWEEP[sweep] // 2), "0", "2")
                sweep += 1
                time.sleep(0.8)
            else:
                sweep = 0
                e.pg("hold", "Down", "0.3")
                time.sleep(1.2)
            continue
        if cx is None:
            # No glow in sight (the route drifted): a few small turns left, then a full turn right in about
            # 12-degree steps until the glow shows.
            lost += 1
            if lost <= 3:
                e.pg("mouse", "rel", "-10", "0", "3")
            else:
                e.pg("mouse", "rel", "10", "0", "4")
            time.sleep(1.5)
            continue
        if abs(cx - 0.6) > 0.1:
            dx = max(-60, min(60, int(round((cx - 0.6) * 170))))
            e.pg("mouse", "rel", str(dx // 3), "0", "3")
            time.sleep(1.8)
            continue
        e.pg("hold", "Up", "0.4")
        time.sleep(1.0)
    return False


def stuck_now(e, since=0.0):
    if not e.reader:
        return None
    return e.reader.stuck(since=since)


def hub_wait(e):
    """Stand at the spawn for the hub wait; return early with the sample when BGProc is stuck (unless
    --enter-stuck)."""
    if e.hub_wait <= 0:
        return None
    e.log("hub wait: %.0f s" % e.hub_wait)
    end = time.time() + e.hub_wait
    while time.time() < end:
        time.sleep(min(5, max(0.0, end - time.time())))
        s = stuck_now(e)
        if s and not e.a.enter_stuck:
            e.log("hub wait: BGProc %s stuck" % hexs(s[1]))
            return s
    return None


def after(e):
    """--after-lit: a shot every 2 s for that long once the level shows (the level's opening cutscene, s64f)."""
    t0, n = time.time(), 0
    while time.time() < t0 + e.a.after_lit:
        time.sleep(max(0.0, t0 + 2 * (n + 1) - time.time()))
        n += 1
        png = os.path.join(e.out, "after-%03d.png" % n)
        try:
            e.shot(png)
        except RuntimeError as err:
            e.log("after: +%.0f s no shot: %s" % (time.time() - t0, err))
            return
        e.log("after: +%.0f s mean %.3f %s" % (time.time() - t0, mean(png), os.path.basename(png)))


def fire_and_watch(e):
    """Shoot, then a shot every 2 s: (verdict, details)."""
    a = e.a
    e.shot("pre-fire")
    e.pg("hold", "mouse1", "1.5")
    t_fire = time.time()
    e.log("fire")
    tmp = os.path.join(e.out, "watch-now.png")
    dark, t_dark, n = False, None, 0
    last_ticks, last_t, cpu = cpu_ticks(e.pid), time.time(), -1
    while time.time() < t_fire + a.watch:
        time.sleep(max(0.0, t_fire + 2 * (n + 1) - time.time()))
        n += 1
        e.shot(tmp)
        m = mean(tmp)
        ticks, now = cpu_ticks(e.pid), time.time()
        if ticks is not None and last_ticks is not None:
            cpu = 100.0 * (ticks - last_ticks) / HZ / (now - last_t)
        last_ticks, last_t = ticks, now
        el = now - t_fire
        e.log("watch: +%.0f s mean %.3f cpu %.0f%%" % (el, m, cpu))
        if ticks is None:
            return "gone", {"why": e.pg("status", check=False)}
        if not dark and el > a.miss:
            return "missed", {}
        if m < 0.06:
            if not dark:
                t_dark = el
            dark = True
        elif dark:
            shutil.copy(tmp, os.path.join(e.out, "lit.png"))
            after(e)
            return "level", {"dark": t_dark, "lit": el}
    shutil.copy(tmp, os.path.join(e.out, "black.png"))
    return "black", {"dark": t_dark, "secs": time.time() - t_fire - (t_dark or 0), "cpu": cpu,
                     "shot": os.path.join(e.out, "black.png")}


def when(t, t_hub):
    return "%.0f s into the hub" % (t - t_hub) if t >= t_hub else "before the hub"


def bg_summary(e, since=0.0):
    if not e.reader:
        return "BGProc not read"
    smp = [s for s in e.reader.samples if s[0] >= since]
    st = e.reader.stuck(since=since)
    if st:
        return "BGProc %s stuck %s" % (hexs(st[1]), when(st[0], since))
    if not smp:
        return "BGProc: no samples%s" % (" (%s)" % e.reader.error if e.reader.error else "")
    busy = sum(1 for s in smp if s[1])
    posts = [s[4] for s in smp if s[4] is not None]
    return "BGProc clear (%d samples, %d busy%s)" % (
        len(smp), busy, ", %d downloads posted" % (posts[-1] - posts[0]) if len(posts) > 1 else "")


LAST = {}


def one_entry(a, n, out, hub):
    """One session: (verdict, line)."""
    e = Entry(a, n, out, hub)
    try:
        t_last = start(e)
        if t_last is None:
            return "error", "boot failed (see %s)" % os.path.join(out, "run.log")
        t_hub = time.time()
        s = hub_wait(e)
        if s is None or a.enter_stuck:
            run_steps(e, ROUTE)
            if not approach(e):
                return "lost", "lost on the way (no shoot icon under the caption after the servo): restarting"
            s = stuck_now(e)
        if s and not a.enter_stuck:
            return "stuck", "BGProc %s stuck %s (no job, loader idle): not entering" % (hexs(s[1]), when(s[0], t_hub))
        hub_secs = time.time() - t_hub
        verdict, d = fire_and_watch(e)
        for retry in range(2):
            if verdict != "missed":
                break
            e.log("missed: approach again (%d)" % (retry + 1))
            e.pg("hold", "Down", "1")
            approach(e)
            hub_secs = time.time() - t_hub
            verdict, d = fire_and_watch(e)
        bg = bg_summary(e, t_hub)
        if verdict == "level":
            return "level", "level, lit %.0f s after the shot; hub %.0f s; %s" % (d["lit"], hub_secs, bg)
        if verdict == "black":
            return "black", "BLACK SCREEN %.0f s, game CPU %.0f%%, %s; hub %.0f s; %s" % (
                d["secs"], d["cpu"], d["shot"], hub_secs, bg)
        if verdict == "gone":
            return "error", "the game went away: %s" % d.get("why")
        return "error", "missed the portal 3 times; %s" % bg
    finally:
        stop(e)
        LAST["race"] = e.race


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter,
                                 epilog=__doc__.split("\n\n", 1)[1])
    ap.add_argument("--linux", action="store_true", help="the native Linux build (playgame --linux)")
    ap.add_argument("--exe", help="the exe (default: the original under Wine, build-linux/bionicle with --linux)")
    ap.add_argument("--entries", type=int, default=1, help="entries, each a session of its own (default 1)")
    ap.add_argument("--hub-wait", default="30", help="seconds in the hub before the walk: S or S,S,... cycled")
    ap.add_argument("--out", help="default build/scratch/portal/<time>")
    ap.add_argument("--enter-stuck", action="store_true", help="enter even with BGProc stuck (to see the hang)")
    ap.add_argument("--race", action="store_true",
                    help="--linux: lose the BGProc race on purpose (BH_TEST_SETEVENT_WAIT=BGWorkToDo, port/shim/sync.c)")
    ap.add_argument("--restarts", type=int, default=3, help="restarts for a stuck BGProc per entry (default 3)")
    ap.add_argument("--watch", type=float, default=240, help="seconds after the shot before a black screen")
    ap.add_argument("--miss", type=float, default=40, help="not dark by then: missed the portal")
    ap.add_argument("--after-lit", type=float, default=0,
                    help="once the level shows, a shot every 2 s for this long (after-NNN.png; default 0: none)")
    ap.add_argument("--timeout", type=int, default=24, help="playgame's session timeout, minutes")
    ap.add_argument("--ref", help="boot screen templates (default build/smoke-ref, this tree's or the main one's)")
    ap.add_argument("game_args", nargs="*", help="after --: the game's arguments (playgame start -- ARGS)")
    a = ap.parse_args()
    for k in ("DISPLAY", "WAYLAND_DISPLAY"):
        os.environ.pop(k, None)
    os.environ.setdefault("PLAYGAME_OWNER", "portal")
    if a.linux and not os.environ.get("BH_PLAY_DIR"):
        # playgame's per-workspace default (docs/running.md), so that this tool reads the session playgame runs
        try:
            from workspace import current
            ws = current()
        except Exception:  # noqa: BLE001
            ws = None
        if ws:
            os.environ["BH_PLAY_DIR"] = os.path.join(str(ws[1]), "build", "scratch", ws[0], "play-linux")
    if a.exe:
        a.exe = os.path.abspath(a.exe)
    if not a.ref:
        a.ref = next((d for d in (os.path.join(BASE, "build/smoke-ref"), os.path.join(ROOT, "build/smoke-ref"))
                      if os.path.isdir(d)), os.path.join(ROOT, "build/smoke-ref"))
    waits = [float(x) for x in a.hub_wait.split(",")]
    out = os.path.abspath(a.out or os.path.join(BASE, "build/scratch/portal", time.strftime("%Y%m%d-%H%M%S")))
    os.makedirs(out, exist_ok=True)
    if a.race:
        if not a.linux:
            ap.error("--race needs --linux (the switch is in the Linux build's kernel32 shim)")
        os.environ["BH_TEST_SETEVENT_WAIT"] = "BGWorkToDo"
        a.enter_stuck = True
    if a.linux and not subreaper():
        print("portal.py: PR_SET_CHILD_SUBREAPER failed: BGProc won't be readable", file=sys.stderr)
    counts = {}
    for i in range(a.entries):
        hub = waits[i % len(waits)]
        for attempt in range(a.restarts + 1):
            sub = os.path.join(out, "e%d" % (i + 1) + ("" if attempt == 0 else "-r%d" % attempt))
            verdict, line = one_entry(a, i + 1, sub, hub)
            if LAST.get("race"):
                line += "; race test: " + LAST["race"]
            print("entry %d/%d (hub wait %.0f s)%s: %s" % (i + 1, a.entries, hub,
                                                        "" if attempt == 0 else " restart %d" % attempt, line),
                  flush=True)
            counts[verdict] = counts.get(verdict, 0) + 1
            if verdict not in ("stuck", "lost") or (verdict == "stuck" and a.enter_stuck):
                break
    print("summary: " + ", ".join("%s %d" % kv for kv in sorted(counts.items())) + "; " + out)
    if counts.get("black"):
        return 1
    if counts.get("error") or counts.get("stuck") or counts.get("lost"):
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
