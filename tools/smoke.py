#!/usr/bin/env python3
"""Scripted gameplay smoke test: boot, play into the first level, move/fight/pause, and
check what the screen and the hook trace show.  See docs/running.md ("Smoke route").

    tools/smoke.py [--also LIST] [--skip LIST] [--original | --exe PATH] [--out DIR] [--no-retry] [--quick]
    tools/smoke.py --route route.json --explore       (development: trace snapshots)

How it drives the game: tools/rungame (headless, muted, under tools/gamelock) is the
launcher.  Its --keys option only taps keys at whole seconds, so this script puts a shim
`xdotool` first on PATH, and rungame's first key slot ("1:ALL") runs the whole route in the
shim (a mode of this file): the boot (keys at fixed times after the title music, each checked
from a screenshot: boot_by_screens), then each step on its schedule (schedule()): hold keys or
mouse buttons for a given time, move the mouse, turn until the shop's prompt shows (FACE),
sleep, or grab a checkpoint screenshot.  The schedule pins the hub's day/night phase at every
checkpoint (docs/running.md, "What drives it").

Checkpoints compare screenshots (the game's picture: tools/gamesettings.py's resolution, which fills
the virtual desktop) against references
in build/smoke-ref/ (made by `--original --update-ref`, the unhooked exe, in the main tree only: refused where
build/smoke-ref is a symlink, as in a workspace) by mean absolute
pixel difference on a 64x48 reduction, and against simple conditions (a level frame
is not blank; the HUD hearts are there); scene frames also by colour (4x3 cells, COLOUR_MAX:
the hub's day/night cycle makes the boot timing matter, see TITLE_MUSIC), and 02-hub-shop-back by
Jaller's red (HUE_CHECKS: the share of red pixels where he stands, against the reference's).  Exit status 0 = all
pass.  `--exe PATH` runs another exe (our build/Bionicle.exe) unhooked the same way: every mode
plays the same route at the same times (boot_by_screens; no trace waits).

A hooked run first makes sure the main tree's build/counted.json, what tools/hook.py may hook,
counts the current build, and reruns tools/progress.py --no-write (about 8 minutes) when it
doesn't (refresh_counted; its output in OUT-counted.log).
"""
import argparse
import ctypes
import json
import os
import re
import select
import shutil
import struct
import subprocess
import sys
import threading
import time
import uuid

HERE = os.path.dirname(os.path.abspath(__file__))


def find_root():
    """The main tree (run/ and the game live there; rungame refuses worker workspaces)."""
    top = os.path.dirname(HERE)
    git = subprocess.run(["git", "-C", top, "rev-parse", "--git-common-dir"],
                         capture_output=True, text=True).stdout.strip()
    if git:
        git = os.path.abspath(os.path.join(top, git))
        return os.path.dirname(git)
    return top


ROOT = find_root()
sys.path.insert(0, HERE)
from gamesettings import WIDTH as GAME_W, HEIGHT as GAME_H  # noqa: E402
TRACE = os.path.join(ROOT, "run/game/bhhook-trace.txt")
XDOTOOL = os.environ.get("BH_XDOTOOL") or shutil.which("xdotool") or "xdotool"

# --------------------------------------------------------------------------------------
# The route.  Step kinds (dicts):
#   {"k": "key", "keys": ["w", "d"], "ms": 1500}      hold keys (mouse buttons: "mouse1")
#   {"k": "tap", "keys": ["Return"]}                  hold 300 ms
#   {"k": "wait", "f": "FPSPlayer::ProcessCharInst", "n": 300, "timeout": 120, "fallback": 20}
#         wait until the trace counter of f has risen by n since the step began (hooked
#         runs); without a trace (the unhooked reference) sleep `fallback` seconds
#   {"k": "sleep", "s": 3}
#   {"k": "shot", "name": "level"}                    checkpoint screenshot
#   {"k": "snap", "name": "x"}                        trace snapshot (needs a 5 s flush)
#   {"k": "at", "t": 90}                              sleep until t seconds after start
# --------------------------------------------------------------------------------------


def T(*keys):
    return {"k": "tap", "keys": list(keys)}


def H(keys, ms):
    return {"k": "key", "keys": keys.split("+"), "ms": ms}


def W(f, n, timeout=120, fallback=20, abs=True):
    """Wait until the trace counter of f is >= n (abs) or has risen by n."""
    return {"k": "wait", "f": f, "n": n, "timeout": timeout, "fallback": fallback, "abs": abs}


def S(s):
    return {"k": "sleep", "s": s}


def SHOT(name):
    return {"k": "shot", "name": name}


def MV(dx, dy, n):
    return {"k": "move", "dx": dx, "dy": dy, "n": n}


def FACE():
    """Turn until the "Enter Shop" prompt shows (face_prompt)."""
    return {"k": "face"}


# name -> (kind, args): what each checkpoint screenshot must show.
#   "scene": a rendered 3D frame (not blank: standard deviation and mean in range)
#   "menu":  a menu screen: its bright text pixels match the reference's (needs build/smoke-ref)
CHECKPOINTS = {}


def CP(name, kind):
    CHECKPOINTS[name] = kind
    return SHOT(name)


ROUTE = [
    {"k": "boot", "timeout": 420},   # the movies, the title, New Game, cancel the save prompt (boot_by_screens)
    S(2), CP("01-level", "scene"),
    # The level is the hub, the Toa at its spawn.  Nothing before the shop turns or moves the Toa except
    # the walk itself (route1, 2026-12-23): at 1024x768 the old tour of the ledges (timed holds and mouse
    # turns, shooting on the way) drifted, and the original itself left it.  In place first: the
    # canister HUD and a change of Toa.
    T("Control_R"), S(2), T("KP_0"), S(3),
    # The shop is straight behind the spawn: walk backwards, no turn (so no mouse error: Wine's and the
    # port's turns differ by tens of degrees for the same moves), 12 s, into the "Enter Shop" spot.
    H("Down", 12000), CP("02-hub-shop-back", "scene"),
    # Face the shop, about 180 degrees.  The "Enter Shop" prompt (fire: the shop) shows only when the Toa
    # faces it: FACE turns in small steps until it does.
    MV(20, 0, 30), FACE(),
    # the shop: fire enters it, then browse: arrows move, mouse1 selects (on an item the studs cannot pay
    # for: runs CanBuy and the refusal; nothing is bought, nothing saved), Esc leaves
    CP("03-shop-door", "scene"),
    H("mouse1", 1500), S(6), CP("04-shop", "scene"),
    T("Right"), S(1), T("Right"), S(1), T("mouse1"), S(2), T("Down"), S(1), T("Left"), S(1),
    T("Down"), S(1), T("Up"), S(1), T("Right"), S(1), T("Up"), S(1),
    # Leaving the shop puts the Toa at a fixed place facing it, whatever happened before.
    T("Escape"), S(3), CP("05-shop-left", "scene"),
    # back in the hub: change Toa, construct, wheel, shoot
    T("KP_0"), S(1), T("mouse3"), T("mouse4"), T("mouse5"), H("mouse1", 1500),
    # pause menu: Options -> Video, Audio, Controls (Actions, Movements), back, Resume
    CP("06-fought", "scene"),
    T("Escape"), S(2), CP("07-pause", "menu"),
    T("Down"), T("Return"), S(2), CP("08-options", "menu"),
    T("Return"), S(2), T("Down"), T("Down"), CP("09-video", "menu"), T("Escape"), S(1),
    T("Down"), T("Return"), S(2), T("Down"), CP("10-audio", "menu"), T("Escape"), S(1),
    T("Down"), T("Down"), T("Return"), S(2), CP("11-controls", "menu"),
    T("Return"), S(2), CP("12-actions", "menu"), T("Escape"), S(2),
    # A pause before and after the Down: a lost Down once shot the Actions page here (0.055, the Actions page's own
    # score against this reference; endings1). The pause menu stops the day/night clock, so no scene shot moves.
    T("Down"), S(1), T("Return"), S(2), CP("13-movements", "menu"), T("Escape"), S(1),
    T("Escape"), S(1), T("Escape"), S(2), CP("14-pause-again", "menu"),
    T("Return"), S(3), CP("15-resumed", "scene"),
    # The ledges beside the shop, for the code they run (shooting things, constructing, changing Toa,
    # strafing, the canister HUD, studs; hooked runs count it): no checkpoint depends on where it ends.
    MV(20, 0, 20), H("Up+mouse1", 3000), T("mouse3"), H("Up", 2000), T("KP_0"),
    H("Left+mouse1", 3000), T("Control_R"), H("Right+mouse1", 3000), H("Down+mouse1", 3000),
    T("mouse4"), H("Down", 2000), T("mouse3"), H("mouse1", 1500),
    # quit to the title (the prompt's default is Cancel: Up selects Quit)
    T("Escape"), S(2), T("Down"), T("Down"), T("Return"), S(2), CP("16-quit-prompt", "menu"),
    T("Up"), T("Return"), S(10), CP("17-title", "menu"),
    T("Return"), S(5), CP("18-main-menu", "menu"),
    S(7),  # let the trace flush
]


# --------------------------------------------------------------------------------------
# trace, screenshots
# --------------------------------------------------------------------------------------
def read_trace(path=TRACE):
    """name -> total calls (functions sharing a name are summed)."""
    out = {}
    try:
        with open(path) as f:
            for line in f:
                p = line.split(None, 2)
                if len(p) == 3 and p[0].isdigit():
                    out[p[2].strip()] = out.get(p[2].strip(), 0) + int(p[0])
    except OSError:
        pass
    return out


def trace_called(path=TRACE):
    """The number of hooked functions (trace lines) with nonzero calls."""
    n = total = 0
    try:
        with open(path) as f:
            for line in f:
                p = line.split(None, 2)
                if len(p) == 3 and p[0].isdigit():
                    total += 1
                    n += int(p[0]) > 0
    except OSError:
        pass
    return n, total


def grab(path):
    """Screenshot of the Xvfb root, cropped to the game's picture (top left; tools/gamesettings.py's
    resolution, the whole virtual desktop)."""
    cmd = "xwd -root -silent | magick xwd:- -crop %dx%d+0+0 +repage '%s'" % (GAME_W, GAME_H, path)
    subprocess.run(cmd, shell=True, check=False)


# --------------------------------------------------------------------------------------
# the shim: runs inside rungame's Xvfb as `xdotool`
# --------------------------------------------------------------------------------------
def log(msg):
    out = os.environ.get("BH_OUT", "/tmp")
    with open(os.path.join(out, "steps.log"), "a") as f:
        f.write("%7.1f %s\n" % (time.time() - float(os.environ.get("BH_T0", time.time())), msg))


def fresh(timeout=9):
    """Counters from the trace file's next rewrite (the DLL rewrites it every 5 s)."""
    m = os.path.getmtime(TRACE) if os.path.exists(TRACE) else 0
    end = time.time() + timeout
    while time.time() < end:
        time.sleep(0.5)
        if os.path.exists(TRACE) and os.path.getmtime(TRACE) != m:
            time.sleep(0.3)
            break
    return read_trace()


# The hub's day/night cycle (the level's DAY_NIGHT: 160 s of day, sunset, night and dawn tints and
# lights) colours every scene checkpoint.  Its timer (DayNightStuff::StateTimers, counted down by
# FRAMETIME, the real frame time, in DayNightStuff::Process) starts when the hub loads behind the title
# (DayNightStuff::Init from the LevelManager's constructor); New Game's soft reset keeps it running; it
# runs at the title (DemoPan) and stops in blocking menus (Game.Field3c0).  So the phase at a
# checkpoint is the time since the title came up, less the time in blocking menus.  Every run pins it
# the same way (route1, 2026-12-23): the boot's keys at fixed times after the title's music starts
# (TITLE_MUSIC, the anchor: MusicWatch), the route's first step BOOT_SETTLE s after the last key, and a
# route without waits that depend on the mode (no trace waits).
TITLE_MUSIC = "Titles.wgt"
# (seconds after the anchor, the screen it must be on, key): title -> main menu -> New Game -> the save
# screen -> Escape: "cancel the save?" -> Up (Yes) -> Return: the hub.  The title's attract movie starts
# about 28 s after the title; Return on a save slot would save, so the boot never presses Return there.
BOOT_PLAN = [(6, "title", "Return"), (10, "menu", "Return"), (15, "save", "Escape"), (18, "cancel", "Up"),
             (20, "cancel-yes", "Return")]
BOOT_SETTLE = 14
MUSIC_DIR = os.path.join(ROOT, "run/game/Audio/_Music")


class MusicWatch(threading.Thread):
    """Logs this run's game opening music streams (MUSIC_DIR's .wgt files) to `path`, one line each:
    "UNIX-TIME NAME".  Titles.wgt opens when the title comes up (the boot's anchor); Hub_Day/Hub_Night
    follow the hub's day/night cycle (a check on the phase).  Another unit's game (a Wine session, a Linux
    one) reads the same files, so an open counts only when a process that has the file open carries
    `mark` (NAME=VALUE) in its environment; the others are logged with "?" (owner unknown: closed
    again before the look) or "other"."""
    IN_OPEN = 0x20

    def __init__(self, path, mark, folder=MUSIC_DIR):
        super().__init__(daemon=True)
        self.path, self.mark, self.folder = path, mark.encode(), folder
        self.libc = ctypes.CDLL(None, use_errno=True)
        self.fd = self.libc.inotify_init1(os.O_NONBLOCK | os.O_CLOEXEC)
        if self.fd < 0 or self.libc.inotify_add_watch(self.fd, folder.encode(), self.IN_OPEN) < 0:
            raise OSError(ctypes.get_errno(), "inotify on " + folder)
        self.done = False

    def owner(self, name):
        target = os.path.join(self.folder, name)
        other = False
        for pid in os.listdir("/proc"):
            if not pid.isdigit():
                continue
            try:
                fds = os.listdir("/proc/%s/fd" % pid)
                if not any(os.readlink("/proc/%s/fd/%s" % (pid, fd)) == target for fd in fds):
                    continue
                with open("/proc/%s/environ" % pid, "rb") as f:
                    if self.mark in f.read().split(b"\0"):
                        return "ours"
                other = True
            except OSError:
                continue
        return "other" if other else "?"

    def run(self):
        while not self.done:
            if not select.select([self.fd], [], [], 0.5)[0]:
                continue
            try:
                buf = os.read(self.fd, 65536)
            except BlockingIOError:
                continue
            t = time.time()
            off = 0
            while off + 16 <= len(buf):
                _, mask, _, n = struct.unpack_from("iIII", buf, off)
                name = buf[off + 16:off + 16 + n].split(b"\0")[0].decode(errors="replace")
                off += 16 + n
                if name:
                    with open(self.path, "a") as f:
                        f.write("%.3f %s %s\n" % (t, name, self.owner(name)))

    def stop(self):
        self.done = True
        self.join(2)
        os.close(self.fd)


def music_events(path):
    """[(unix time, name, owner)] from a MusicWatch log."""
    out = []
    try:
        with open(path) as f:
            for line in f:
                p = line.split()
                if len(p) == 3:
                    out.append((float(p[0]), p[1], p[2]))
    except OSError:
        pass
    return out


def title_anchor(path):
    """When this run's title music started (unix time), or None.  An open nobody could be seen holding
    ("?") counts when no other game's was seen."""
    ev = [e for e in music_events(path) if e[1].lower() == TITLE_MUSIC.lower()]
    ours = [t for t, _, who in ev if who == "ours"]
    if ours:
        return ours[0]
    if ev and all(who == "?" for _, _, who in ev):
        return ev[0][0]
    return None


# The "Enter Shop" prompt: white text at a fixed place on the screen, compared thresholded with the
# reference 03-shop-door.png's (0.000 with the prompt over any background, Wine or Linux; 0.16-0.45
# without).
PROMPT_CROP, PROMPT_REF = "218x38+401+558", "03-shop-door.png"
FACE_STEP, FACE_TRIES = 40, 7       # px per try (about 12 degrees); tries: 0, +1, -1, +2, -2, +3, -3 steps


def prompt_shown(png, refdir):
    ref = os.path.join(refdir, PROMPT_REF)
    d = mae(png, ref, "%dx%d!" % (GAME_W, GAME_H), PROMPT_CROP, "90%") if os.path.exists(ref) else 1.0
    return d < 0.05, d


def face_prompt(shot, move, log, refdir, out):
    """Turn (move(dx, n): n relative mouse moves of dx px) in FACE_STEP steps around the current heading
    until the shop's prompt shows.  Returns the offset in px, or None."""
    png = os.path.join(out, "face-now.png")
    at = 0
    for k in range(FACE_TRIES):
        want = ((k + 1) // 2) * FACE_STEP * (1 if k % 2 else -1)
        if want != at:
            d = want - at
            move(10 if d > 0 else -10, abs(d) // 10)
            at = want
            time.sleep(0.8)
        shot(png)
        ok, d = prompt_shown(png, refdir)
        log("face: %+d px: prompt %s (%.3f)" % (at, "shown" if ok else "not shown", d))
        if ok:
            return at
    log("face: no prompt (TIMEOUT)")
    return None


def xdo_move(dx, n):
    for _ in range(n):
        subprocess.run([XDOTOOL, "mousemove_relative", "--", str(dx), "0"])
        time.sleep(0.05)


def tap(key, ms=300):
    subprocess.run([XDOTOOL, "keydown", key])
    time.sleep(ms / 1000.0)
    subprocess.run([XDOTOOL, "keyup", key])


def boot_by_screens(anchor, shot, press, log, refdir, timeout, out=None):
    """Title -> New Game -> cancel the save prompt -> the hub, the same in every mode (Wine: original,
    hooked, --exe; Linux): wait for the title's music (`anchor()`: unix time or None), then BOOT_PLAN's
    keys at their times after it, each sent only if a screenshot shows the screen it is meant for
    (screen_state); anything else goes to recover(), which never presses Return on the save screens.
    `shot(path)` grabs the screen, `press(key)` taps a key, `log(msg)`.  Keeps each boot screen as
    out/boot-STATE.png (the templates `--update-ref` stores).  Returns the time of the last key."""
    deadline = time.time() + timeout
    t0 = None
    while time.time() < deadline and t0 is None:
        t0 = anchor()
        if t0 is None:
            time.sleep(0.5)
    if t0 is None:
        log("boot: no title music (TIMEOUT)")
        return None
    log("boot: title music at %+.1f s" % (t0 - time.time()))
    scratch = os.path.join(out or "/tmp", "boot-now.png")

    def state():
        shot(scratch)
        st, why = screen_state(scratch, refdir)
        if out and st not in ("other", "dark"):
            shutil.copy(scratch, os.path.join(out, "boot-%s.png" % st))
        return st, why

    t_last = None
    for at, want, key in BOOT_PLAN:
        time.sleep(max(0.0, t0 + at - 1.5 - time.time()))
        while True:
            st, why = state()
            ok = st == want or (want == "title" and st == "other")
            log("boot: %+.1f %s (%s), want %s" % (time.time() - t0, st, why, want))
            # a screen still changing (the prompt's highlight fades over about a second): look again
            if ok or time.time() > t0 + at - 0.5:
                break
            time.sleep(0.3)
        if not ok:
            return recover(state, press, log, deadline)
        if want == "title" and out:
            shutil.copy(scratch, os.path.join(out, "boot-title.png"))
        time.sleep(max(0.0, t0 + at - time.time()))
        press(key)
        t_last = time.time()
        log("boot: %+.1f %s" % (t_last - t0, key))
    time.sleep(2)
    st, why = state()
    log("boot: %+.1f %s (%s), want the hub" % (time.time() - t0, st, why))
    if st != "other":
        return recover(state, press, log, deadline)
    return t_last


def recover(state, press, log, deadline):
    """The boot off its plan: one key per look at the screen until the hub shows.  Return only on a
    screen that is not dark (title, attract movie, main menu) or on "cancel the save?" with Yes chosen."""
    left = False
    t_last = None
    while time.time() < deadline:
        st, why = state()
        if st == "other" and left:
            log("boot: recover: the hub")
            return t_last
        key, gap = {"other": ("Return", 3), "menu": ("Return", 4), "save": ("Escape", 2),
                    "confirm": ("Escape", 2), "cancel": ("Up", 1), "cancel-yes": ("Return", 2)}.get(st, (None, 1))
        log("boot: recover: %s (%s) -> %s" % (st, why, key))
        if key:
            press(key)
            t_last = time.time()
            left = st == "cancel-yes"
        time.sleep(gap)
    log("boot: recover TIMEOUT")
    return None


def boot_shim(i, step):
    """The route's boot step in a rungame run (the shim): boot_by_screens with xwd screenshots."""
    out = os.environ["BH_OUT"]
    scale = float(os.environ.get("BH_SCALE", "1"))
    t_last = boot_by_screens(lambda: title_anchor(os.path.join(out, "music.log")), grab, tap,
                             lambda m: log("%d %s" % (i, m)), REFDIR, step.get("timeout", 420) * scale, out)
    with open(os.path.join(out, "anchor.json"), "w") as f:
        json.dump({"t0": float(os.environ["BH_T0"]), "title": title_anchor(os.path.join(out, "music.log"))}, f)
    if t_last is None:
        with open(os.path.join(out, "timeouts"), "a") as fh:
            fh.write("%d boot\n" % i)
        return
    time.sleep(max(0.0, t_last + BOOT_SETTLE - time.time()))
    with open(os.path.join(out, "route0"), "w") as f:
        f.write("%.3f\n" % (t_last + BOOT_SETTLE))
    log("%d boot: done" % i)


# The route after the boot runs on a schedule (route1): step i starts STEP_GAP s after the previous step's
# own time (step_time) is up, counted from the boot's end, so the checkpoints meet the day/night cycle at
# the same moments whatever the driver (smoke.py's shim, playgame's commands for smoke_linux.py) or the
# load (a late step catches up at the next).  STEP_GAP covers a playgame command's start and a screenshot.
STEP_GAP = 2.0


def step_time(step):
    k = step["k"]
    return {"key": step.get("ms", 0) / 1000.0, "tap": 0.3, "move": 0.07 * step.get("n", 1), "sleep": step.get("s", 0),
            "shot": 0.6, "snap": 2.0, "wait": step.get("fallback", 0), "face": 1.5}.get(k, 0.0)


def schedule(route):
    """Seconds after the boot's end at which each step starts (the boot itself: None)."""
    out, t = [], STEP_GAP
    for step in route:
        if step["k"] == "boot":
            out.append(None)
            continue
        out.append(t)
        t += step_time(step) + STEP_GAP
    return out


def on_schedule(route, i, route0):
    """Sleep until step i's time (route0: when the boot ended, unix time; None: no schedule)."""
    at = schedule(route)[i]
    if route0 is not None and at is not None:
        time.sleep(max(0.0, route0 + at - time.time()))


def run_step(i, step, route=None):
    scale = float(os.environ.get("BH_SCALE", "1"))
    out = os.environ["BH_OUT"]
    k = step["k"]
    if route is not None and k != "boot":
        try:
            route0 = float(open(os.path.join(out, "route0")).read())
        except (OSError, ValueError):
            route0 = None
        on_schedule(route, i, route0)
    if k == "boot":
        boot_shim(i, step)
    elif k in ("tap", "key"):
        keys = step["keys"]
        ms = 300 if k == "tap" else step["ms"]
        for key in keys:
            if key.startswith("mouse"):
                subprocess.run([XDOTOOL, "mousedown", key[5:]])
            else:
                subprocess.run([XDOTOOL, "keydown", key])
        time.sleep(ms / 1000.0)
        for key in keys:
            if key.startswith("mouse"):
                subprocess.run([XDOTOOL, "mouseup", key[5:]])
            else:
                subprocess.run([XDOTOOL, "keyup", key])
        log("%d %s %s %dms" % (i, k, "+".join(keys), ms))
    elif k == "move":  # mouse look: relative moves, `n` steps of dx,dy
        for _ in range(step.get("n", 1)):
            subprocess.run([XDOTOOL, "mousemove_relative", "--", str(step["dx"]), str(step["dy"])])
            time.sleep(0.05)
        log("%d move %s,%s x%s" % (i, step["dx"], step["dy"], step.get("n", 1)))
    elif k == "sleep":
        time.sleep(step["s"])
        log("%d sleep %s" % (i, step["s"]))
    elif k == "face":
        if face_prompt(grab, xdo_move, lambda m: log("%d %s" % (i, m)), REFDIR, out) is None:
            with open(os.path.join(out, "timeouts"), "a") as fh:
                fh.write("%d face\n" % i)
    elif k == "at":
        t = float(os.environ["BH_T0"]) + step["t"]
        time.sleep(max(0.0, t - time.time()))
        log("%d at %s" % (i, step["t"]))
    elif k == "wait":
        if os.environ.get("BH_HOOKED") != "1":
            time.sleep(step["fallback"])
            log("%d wait %s (no trace: slept %ss)" % (i, step["f"], step["fallback"]))
            return
        f = step["f"]
        base = 0 if step.get("abs") else (read_trace().get(f) or 0)
        deadline = time.time() + step["timeout"] * scale
        while True:
            cur = read_trace().get(f)
            if cur is not None and base is None:
                base = 0
            if cur is not None and cur - base >= step["n"]:
                log("%d wait %s +%d ok" % (i, f, cur - base))
                return
            if time.time() > deadline:
                log("%d wait %s TIMEOUT (+%s)" % (i, f, None if cur is None else cur - base))
                with open(os.path.join(out, "timeouts"), "a") as fh:
                    fh.write("%d %s\n" % (i, f))
                return
            time.sleep(1)
    elif k == "shot":
        grab(os.path.join(out, step["name"] + ".png"))
        log("%d shot %s" % (i, step["name"]))
    elif k == "snap":
        m = os.path.getmtime(TRACE) if os.path.exists(TRACE) else 0
        for _ in range(8):
            if os.path.exists(TRACE) and os.path.getmtime(TRACE) != m:
                break
            time.sleep(1)
        if os.path.exists(TRACE):
            shutil.copy(TRACE, os.path.join(out, "snap-%s.txt" % step["name"]))
        grab(os.path.join(out, "snap-%s.png" % step["name"]))
        log("%d snap %s" % (i, step["name"]))


def shim_main(argv):
    if len(argv) >= 2 and argv[0] == "keydown" and argv[1] == "ALL":
        # The whole route in one process (route1): its steps keep their schedule to the frame, without
        # rungame's one-second slots or a Python start per step.
        with open(os.environ["BH_ROUTE"]) as f:
            route = json.load(f)
        for i, step in enumerate(route):
            try:
                run_step(i, step, route)
            except Exception as e:  # never let the shim break rungame's loop
                log("%d ERROR %r" % (i, e))
        return 0
    if len(argv) >= 2 and argv[0] == "keyup" and argv[1] == "ALL":
        return 0
    if len(argv) >= 2 and argv[0] == "keydown" and re.fullmatch(r"S\d+", argv[1]):
        with open(os.environ["BH_ROUTE"]) as f:
            route = json.load(f)
        i = int(argv[1][1:])
        try:
            run_step(i, route[i], route)
        except Exception as e:  # never let the shim break rungame's loop
            log("%d ERROR %r" % (i, e))
        return 0
    if len(argv) >= 2 and argv[0] == "keyup" and re.fullmatch(r"S\d+", argv[1]):
        return 0
    os.execv(XDOTOOL, [XDOTOOL] + argv)


# --------------------------------------------------------------------------------------
# the runner
# --------------------------------------------------------------------------------------
def refresh_counted(logpath):
    """tools/hook.py hooks only the functions tools/progress.py counts, from build/counted.json, and
    refuses a list written from another build/report.json (Chris's decision, 2026-12-23, "Align with
    the rule"). Build and run reccmp in the main tree as the install will, outside the game lock,
    and recount (tools/progress.py --no-write, about 8 minutes) only when the list is stale.
    Returns None, or what failed."""
    sys.path.insert(0, HERE)
    import progress
    report = os.path.join(ROOT, "build/report.json")
    counted = os.path.join(ROOT, "build/counted.json")
    os.makedirs(os.path.dirname(logpath), exist_ok=True)
    with open(logpath, "w") as f:
        def run(*cmd):
            f.flush()
            return subprocess.run(list(cmd), cwd=ROOT, stdout=f, stderr=subprocess.STDOUT,
                                  stdin=subprocess.DEVNULL).returncode
        for i in range(4):  # another build can hold build/Bionicle.exe (LNK1104), as in run_route
            if run("tools/build.py") == 0:
                break
            time.sleep(40)
        else:
            return "tools/build.py failed (see %s)" % logpath
        if run("tools/reccmp", "reccmp", "--target", "BIONICLE", "--silent", "--json", report):
            return "reccmp failed (see %s)" % logpath
        _, why = progress.read_counted(json.load(open(report)), counted)
        if why is None:
            print("counted list fresh:", counted)
            return None
        print("%s: running tools/progress.py --no-write (about 8 minutes)" % why, flush=True)
        if run("tools/progress.py", "--no-write"):
            return "tools/progress.py --no-write failed (see %s)" % logpath
    _, why = progress.read_counted(json.load(open(report)), counted)
    return why and "after tools/progress.py --no-write: " + why


def run_route(route, out, hooked=True, also="", skip="", scale=1.0, timeout=1200, exe=None):
    """One run of `route` under the game lock.  Returns the rungame exit status.  `timeout`
    bounds the run once it holds the game lock (hook install, boot, route) and scales with the
    waits."""
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(out)
    shim = os.path.join(out, "bin")
    os.makedirs(shim)
    with open(os.path.join(shim, "xdotool"), "w") as f:
        f.write('#!/bin/sh\nexec %s %s --shim "$@"\n' % (sys.executable, os.path.abspath(__file__)))
    os.chmod(os.path.join(shim, "xdotool"), 0o755)
    routefile = os.path.join(out, "route.json")
    with open(routefile, "w") as f:
        json.dump(route, f)
    keys = "1:ALL"  # rungame's first key slot runs the whole route (shim_main)
    env = dict(os.environ)
    mark = uuid.uuid4().hex
    watch = MusicWatch(os.path.join(os.path.abspath(out), "music.log"), "BH_RUN_MARK=" + mark)
    watch.start()
    env.update(BH_RUN_MARK=mark, BH_ROUTE=os.path.abspath(routefile), BH_OUT=os.path.abspath(out),
               BH_T0=str(time.time()), BH_SCALE=str(scale), BH_HOOKED="1" if hooked else "0", BH_XDOTOOL=XDOTOOL,
               PATH=os.path.abspath(shim) + os.pathsep + env["PATH"])
    if os.path.exists(TRACE):
        os.remove(TRACE)
    if os.path.exists(TRACE.replace("trace.txt", "offmain.txt")):
        os.remove(TRACE.replace("trace.txt", "offmain.txt"))
    hook = "tools/hook.py --trace --install"
    if also:
        hook += " --also " + also
    if skip:
        hook += " --skip " + skip
    # The install builds the exe; another worker's or the integrator's build can hold
    # build/Bionicle.exe at that moment (LNK1104), so retry a few times.
    hlog = os.path.join(out, "hook.log")
    pre = ("(for i in 1 2 3 4; do %s >%s 2>&1 && exit 0; sleep 40; done; exit 1)" % (hook, hlog)
           if hooked else "rm -f run/game/xinput1_1.dll")
    # BH_T0 (the shim's log times) starts with the game, not
    # before the lock wait or the hook install: a run queued behind another game pressed the boot
    # keys during the intro movies.
    inner = "%s && BH_T0=$(date +%%s.%%N) tools/rungame --headless=%d%s --keys '%s' >%s 2>&1" % (
        pre, 5, (" --exe '%s'" % exe) if exe else "", keys, os.path.join(out, "rungame.log"))
    cmd = ["tools/gamelock", "--wait", "sh", "-c", inner]
    # The timeout runs from when this run holds the game lock (gamelock writes its pid into the
    # lock file): a run queued behind another worker's game was killed in mid-route.
    lockfile = os.path.join(os.environ.get("BH_LOCK_DIR") or os.path.join(
        os.environ.get("XDG_RUNTIME_DIR") or "/tmp", "biheroes-locks"), "game")
    proc = subprocess.Popen(cmd, cwd=ROOT, env=env)
    started = None
    rc = None
    while rc is None:
        try:
            rc = proc.wait(timeout=2)
        except subprocess.TimeoutExpired:
            if started is None:
                try:
                    with open(lockfile) as f:
                        held = f.read(32).startswith("pid %d " % proc.pid)
                except OSError:
                    held = False
                if held:
                    started = time.time()
            elif time.time() - started > timeout * scale:
                proc.kill()
                proc.wait()
                rc = 124
    watch.stop()
    if os.path.exists(TRACE):
        shutil.copy(TRACE, os.path.join(out, "trace.txt"))
        if os.path.exists(TRACE.replace("trace.txt", "offmain.txt")):  # calls off the main thread
            shutil.copy(TRACE.replace("trace.txt", "offmain.txt"), os.path.join(out, "offmain.txt"))
    return rc


BASE = os.path.dirname(HERE)  # this tree: build/smoke-out and build/smoke-ref live here
REFDIR = os.path.join(BASE, "build/smoke-ref")
# Hooked functions with calls. Until 2026-12-04 the trace counted only calls entering through
# the original's entry point, so hooking a caller hid its callees and the count drifted down
# (1334 on 2026-11-28, 1252 on 2026-12-04). Calls between our own functions count since, and
# the route reaches 2772 (2026-12-04 22:40, the NaN-sweep --also set); a drop below this means
# the route stopped exercising code: compare the trace with build/scratch/smoke-trace-*.txt.
COVERAGE_MIN = 2700


def im(*args):
    r = subprocess.run(["magick"] + list(args), capture_output=True, text=True)
    return (r.stdout + r.stderr).strip()


def stats(png):
    """(mean, standard deviation) of the gray image, 0..1."""
    mean = float(im(png, "-colorspace", "gray", "-format", "%[fx:mean]", "info:"))
    sd = float(im(png, "-colorspace", "gray", "-format", "%[fx:standard_deviation]", "info:"))
    return mean, sd


def textmask(png, out, crop=None):
    # strokes brighter than their surroundings (local threshold): the text and ornaments of a
    # menu, whatever 3D frame is frozen behind it
    im(png, "-resize", "320x240!", *(["-crop", crop, "+repage"] if crop else []), "-colorspace", "gray",
       "-lat", "7x7-8%", out)


def white(png):
    return float(im(png, "-format", "%[fx:mean*w*h]", "info:"))


def menu_distance(a, b, crop=None):
    """How far apart two menu screens' bright (text) pixels are: 0 same, 1 disjoint.  `crop`: only
    that part of the 320x240 reduction."""
    ma, mb = a + ".mask.png", b + ".mask.png"
    textmask(a, ma, crop)
    textmask(b, mb, crop)
    diff = float(im("compare", "-metric", "AE", ma, mb, "null:").split()[0])
    total = white(ma) + white(mb)
    return diff / total if total else 1.0


MENU_MAX = 0.05  # a matching screen scores 0.00-0.03, a different one 0.05-0.07, a blank 1.0
# The title and the main menu are drawn over the hub itself, its camera panning and its day/night
# phase changing: at 1024x768 with High textures that background outweighed the text (two original
# runs: 0.078 and 0.104 on the whole screen), so they compare only the band with their text
# ("Press any button" blinks: 0.02-0.05 there, the other screen 0.064).
MENU_CROP = {"17-title": "120x60+100+110", "18-main-menu": "120x60+100+110"}


# Scene colour check: the largest per-cell (4x3) mean absolute RGB difference from the reference.
# Day against sunset in the same view is 0.35, a frame with no 3D (only the HUD and the tint) 0.43.  Since
# route1 (2026-12-23) every run pins the day/night phase to the title (TITLE_MUSIC) and the route's
# walk is re-anchored by walls, so the check is enforced again (BH_SMOKE_COLOUR=0: report only).
COLOUR_MAX = 0.2
# 05-shop-left falls at the end of the hub's fade from night into dawn (frontend_hub's DAY_NIGHT, a 160 s cycle of game
# time): its colour is 0.05-0.10 there, but a game clock running slower under load puts the shot in the night, which
# scores 0.200-0.221 against the dawn reference. 0.25 keeps a frame with no 3D (0.43) and day against sunset (0.35)
# failing (endings1, docs/clang.md; the maintainer's decision of 2026-12-28).
COLOUR_MAX_AT = {"05-shop-left": 0.25}
COLOUR_SKIP = set()
COLOUR_ENFORCED = os.environ.get("BH_SMOKE_COLOUR", "1") != "0"
# Hue check (s64r, the maintainer's decision of 2026-12-29): where a character stands in a scene checkpoint, the share
# of the pixels in its hue (an -fx test on each pixel of a region at the game's resolution) must be at least HUE_MIN
# of the reference's share. The x86_64 build drew every character with the wrong lights, Jaller dark grey instead of
# red (docs/64bit.md 5, step 17), and the 4x3 colour check passed it (02: 0.070). Jaller's helmet and body in 02, red
# where r - g > 0.12 (the hub's warm tint keeps r - g near 0.09 on the grey Toa): measured 0.850-0.861 of the region
# on the original, the MSVC and clang-cl exes and the Linux builds (the reference 0.850), 0.005 on x86_64 before
# the fix. BH_SMOKE_COLOUR=0 makes it report-only, as the colour check.
HUE_CHECKS = {"02-hub-shop-back": ("140x380+90+360", "r-g>0.12", "Jaller red")}
HUE_MIN = 0.5


# The boot's screens (boot_by_screens): the save screens are text on black, compared whole with the
# templates the reference run keeps (boot-STATE.png in REFDIR); the main menu by its bright text
# ("New Game") in MENU_TEXT against 18-main-menu.png.  Measured on the original (route1): a save screen
# against its own template 0.0000, against the others 0.0026 (confirm and cancel) to 0.013; the menu's
# text 0.007-0.008 against 0.035-0.06 for the title, the attract movie and the rest.
BOOT_DARK = ("save", "confirm", "cancel", "cancel-yes")
# the cancel prompt's Yes and No rows at the game's resolution, and the mean brightness of a lit row
# (lit 0.13-0.15, dim 0.05-0.07)
YES_NO_ROWS, YES_NO_LIT = ("70x30+477+640", "70x30+477+681"), 0.095
MENU_TEXT = "120x40+100+115"


def mae(a, b, geom, crop=None, thr=None):
    """Mean absolute gray difference (0..1) of two images resized to `geom`, optionally cropped and
    thresholded."""
    args = []
    for p in (a, b):
        args += ["(", p, "-resize", geom] + (["-crop", crop, "+repage"] if crop else []) + ["-colorspace", "gray"]
        args += (["-threshold", thr] if thr else []) + [")"]
    r = im(*args, "-metric", "MAE", "-compare", "-format", "%[distortion]", "info:")
    try:
        return float(r.split()[0])
    except (ValueError, IndexError):
        return 1.0


def screen_state(png, refdir):
    """(state, detail): one of BOOT_DARK, "dark" (another dark screen: a fade, loading), "menu" (the main
    menu) or "other" (the title, the attract movie, the hub)."""
    mean = float(im(png, "-colorspace", "gray", "-format", "%[fx:mean]", "info:") or 0)
    if mean < 0.06:
        d = {k: mae(png, os.path.join(refdir, "boot-%s.png" % k), "160x120!") for k in BOOT_DARK
             if os.path.exists(os.path.join(refdir, "boot-%s.png" % k))}
        if not d:
            return "dark", "mean %.3f, no templates" % mean
        best = min(d, key=d.get)
        detail = " ".join("%s %.4f" % kv for kv in sorted(d.items()))
        # "cancel the save?" must stand clear of "confirm save?" (Return is pressed on cancel-yes only)
        if d[best] < 0.008 and (not best.startswith("cancel") or d.get("confirm", 1) - d[best] >= 0.0012):
            if best.startswith("cancel"):
                # Yes or No: the chosen item blinks, and in its dim phase both items are dim and the two
                # templates equally near (0.0002 against 0.0003), so read the brighter row instead
                yes, no = (float(im(png, "-resize", "%dx%d!" % (GAME_W, GAME_H), "-crop", crop, "+repage",
                                    "-colorspace", "gray", "-format", "%[fx:mean]", "info:") or 0)
                           for crop in YES_NO_ROWS)
                detail += ", Yes %.3f No %.3f" % (yes, no)
                if max(yes, no) < YES_NO_LIT:
                    return "dark", detail + " (highlight dim)"
                best = "cancel-yes" if yes > no else "cancel"
            return best, detail
        return "dark", detail
    ref = os.path.join(refdir, "18-main-menu.png")
    if not os.path.exists(ref):
        return "other", "mean %.3f, no menu reference" % mean
    dm = mae(png, ref, "320x240!", MENU_TEXT, "70%")
    return ("menu" if dm < 0.02 else "other"), "menu text %.3f" % dm


def region_colours(png, cols=4, rows=3):
    """Mean colour of each cell of a cols x rows grid, row by row: [(r, g, b)] in 0..1."""
    txt = im(png, "-scale", "%dx%d!" % (cols, rows), "-depth", "16", "txt:-")
    out = []
    for line in txt.splitlines():
        m = re.match(r"(\d+),(\d+):\s*\(([\d.]+),([\d.]+),([\d.]+)", line)
        if m:
            out.append(tuple(float(v) / 65535 for v in m.groups()[2:5]))
    return out


def colour_distance(a, b):
    """How far apart two frames' colours are: the largest per-cell mean channel difference (0..1)
    over a coarse grid, and the cell."""
    ca, cb = region_colours(a), region_colours(b)
    if len(ca) != len(cb) or not ca:
        return 1.0, -1
    d = [sum(abs(x - y) for x, y in zip(p, q)) / 3 for p, q in zip(ca, cb)]
    i = max(range(len(d)), key=d.__getitem__)
    return d[i], i


def hue_share(png, crop, test):
    """The share (0..1) of the pixels of `crop` (at the game's resolution) for which the -fx `test` holds."""
    r = im(png, "-resize", "%dx%d!" % (GAME_W, GAME_H), "-crop", crop, "+repage", "-fx", "%s?1:0" % test,
           "-colorspace", "gray", "-format", "%[fx:mean]", "info:")
    try:
        return float(r.split()[0])
    except (ValueError, IndexError):
        return 0.0


def hue_check(name, png, ref):
    """(ok, detail) of HUE_CHECKS' check of a scene checkpoint, or None if it has none (or no reference)."""
    if name not in HUE_CHECKS or not os.path.exists(ref):
        return None
    crop, test, what = HUE_CHECKS[name]
    share, rshare = hue_share(png, crop, test), hue_share(ref, crop, test)
    ok = share >= HUE_MIN * rshare
    return ok, ", %s %.3f (reference %.3f, min %.3f%s)" % (
        what, share, rshare, HUE_MIN * rshare, "" if COLOUR_ENFORCED or ok else "; UNDER, report-only")


def check(out):
    """Evaluate the checkpoints of a finished run: list of (name, ok, detail)."""
    res = []
    for name, kind in CHECKPOINTS.items():
        png = os.path.join(out, name + ".png")
        if not os.path.exists(png):
            res.append((name, False, "no screenshot"))
            continue
        mean, sd = stats(png)
        if kind == "scene":
            ok = 0.01 < mean < 0.95 and sd > 0.02
            detail = "mean %.3f sd %.3f" % (mean, sd)
            ref = os.path.join(REFDIR, name + ".png")
            if os.path.exists(ref):
                cd, cell = colour_distance(png, ref)
                if name in COLOUR_SKIP:
                    detail += ", colour %.3f (not checked here)" % cd
                else:
                    cmax = COLOUR_MAX_AT.get(name, COLOUR_MAX)
                    if COLOUR_ENFORCED:
                        ok = ok and cd <= cmax
                    detail += ", colour %.3f (max %.2f; cell %d%s)" % (
                        cd, cmax, cell, "" if COLOUR_ENFORCED or cd <= cmax else "; OVER, report-only")
                hue = hue_check(name, png, ref)
                if hue:
                    ok = ok and (hue[0] or not COLOUR_ENFORCED)
                    detail += hue[1]
            res.append((name, ok, detail))
        else:
            ref = os.path.join(REFDIR, name + ".png")
            if not os.path.exists(ref):
                res.append((name, mean > 0.01, "no reference (mean %.3f)" % mean))
                continue
            d = menu_distance(png, ref, MENU_CROP.get(name))
            res.append((name, d <= MENU_MAX, "text distance %.3f (max %.2f)" % (d, MENU_MAX)))
    return res


def phase_summary(out):
    """When things happened after the title music (the day/night anchor): each scene checkpoint, and the
    hub's music opens (Hub_Day/Hub_Night follow the cycle), from steps.log, anchor.json and music.log."""
    try:
        anchor = json.load(open(os.path.join(out, "anchor.json")))
    except (OSError, ValueError):
        return "phase: no anchor"
    if anchor.get("title") is None:
        return "phase: no title music seen"
    t0, title = anchor["t0"], anchor["title"]
    parts = ["title music at %.1f s" % (title - t0)]
    for line in open(os.path.join(out, "steps.log")):
        m = re.match(r"\s*([\d.]+) \d+ shot (\S+)", line)
        if m and CHECKPOINTS.get(m.group(2)) == "scene":
            parts.append("%s +%.1f" % (m.group(2)[:2], float(m.group(1)) + t0 - title))
    for t, name, who in music_events(os.path.join(out, "music.log")):
        if who != "other" and name.lower().startswith("hub_"):
            parts.append("%s +%.1f" % (name[:-4], t - title))
    return "phase (s after the title music): " + ", ".join(parts)


def quick_route():
    """--quick: the boot and the first checkpoint (01-level), about 4 minutes; replaces the fixed-time
    `rungame --keys` checks, which the intro (route1) put out of step."""
    end = next(i for i, st in enumerate(ROUTE) if st["k"] == "shot" and st["name"] == "01-level")
    return ROUTE[:end + 1]


def one_run(a, scale):
    route = json.load(open(a.route)) if a.route else quick_route() if a.quick else ROUTE
    t0 = time.time()
    exe = None
    if a.exe:  # a copy, so a build can replace the file while the game runs
        exe = os.path.join(os.path.abspath(a.out) + "-exe", "Bionicle.exe")
        os.makedirs(os.path.dirname(exe), exist_ok=True)
        shutil.copy(a.exe, exe)
    rc = run_route(route, a.out, hooked=not (a.original or a.exe), also=a.also, skip=a.skip, scale=scale, exe=exe)
    problems = []
    if rc != 0:
        problems.append("rungame/install exit %d (see %s)" % (rc, os.path.join(a.out, "hook.log")))
    tf = os.path.join(a.out, "timeouts")
    if os.path.exists(tf):
        problems.append("waits timed out (the game did not reach the state): " +
                        ", ".join(l.strip() for l in open(tf)))
    results = check(a.out) if not a.route else []
    if a.quick:
        results = [r for r in results if r[0] == "01-level"]
    called, total = trace_called(os.path.join(a.out, "trace.txt"))
    return rc, problems, results, called, total, time.time() - t0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--shim", nargs=argparse.REMAINDER, help=argparse.SUPPRESS)
    ap.add_argument("--also", default="", help="hook these mismatching functions too (hook.py --also)")
    ap.add_argument("--skip", default="", help="leave these to the exe (hook.py --skip)")
    ap.add_argument("--original", action="store_true", help="run the unhooked exe (reference frames)")
    ap.add_argument("--exe", help="run this exe unhooked through the same route and schedule (our standalone "
                    "build/Bionicle.exe against the references)")
    ap.add_argument("--update-ref", action="store_true", help="store this run's screenshots as the references "
                    "(refused when build/smoke-ref is a symlink, as in a workspace: references are updated from the "
                    "main tree only)")
    ap.add_argument("--out", default=os.path.join(BASE, "build/smoke-out"))
    ap.add_argument("--route", help="a JSON route instead of the built-in one (development)")
    ap.add_argument("--no-retry", action="store_true", help="do not rerun once on failure")
    ap.add_argument("--quick", action="store_true", help="only the boot and 01-level (about 4 minutes; "
                    "no coverage check)")
    a = ap.parse_args()
    if a.shim is not None:
        return shim_main(a.shim)
    if a.update_ref and os.path.islink(REFDIR):
        # A workspace links the main tree's references (tools/workspace.py create, link-ref): writing through the
        # link would replace the main tree's (winlog1).
        print("smoke.py: --update-ref refused: %s is a symlink (to %s), as in a workspace; references are updated "
              "from the main tree only" % (REFDIR, os.path.realpath(REFDIR)), file=sys.stderr)
        return 2
    a.out = os.path.abspath(a.out)  # the run's shell works in the main tree
    if not a.original and not a.exe:
        problem = refresh_counted(os.path.abspath(a.out).rstrip("/") + "-counted.log")
        if problem:
            print("  PROBLEM", problem)
            print("SMOKE FAIL")
            return 1
    scale = 1.0
    for attempt in (1, 2):
        rc, problems, results, called, total, secs = one_run(a, scale)
        failed = bool(problems)
        print("run %d: %.0f s, hooked functions called: %d of %d" % (attempt, secs, called, total))
        print("  " + phase_summary(a.out))
        for pr in problems:
            print("  PROBLEM", pr)
        for name, ok, detail in results:
            print("  %s %s: %s" % ("PASS" if ok else "FAIL", name, detail))
            failed |= not ok
        if not a.original and not a.exe and not a.route and not a.quick:
            ok = called >= COVERAGE_MIN
            print("  %s coverage: %d hooked functions called (minimum %d)" % ("PASS" if ok else "FAIL", called, COVERAGE_MIN))
            failed |= not ok
        if not failed or a.no_retry or a.original or a.route:
            break
        print("retrying once with longer waits (a missed key or a slow boot is the usual cause)")
        scale = 1.6
    if a.update_ref and not a.quick:
        os.makedirs(REFDIR, exist_ok=True)
        for name in list(CHECKPOINTS) + ["boot-" + k for k in BOOT_DARK]:
            src = os.path.join(a.out, name + ".png")
            if os.path.exists(src):
                shutil.copy(src, os.path.join(REFDIR, name + ".png"))
        print("references written to", REFDIR)
        return 0
    if a.route or a.original:
        print("output in", a.out)
        return 0
    print("SMOKE", "FAIL" if failed else "PASS")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
