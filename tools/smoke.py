#!/usr/bin/env python3
"""Scripted gameplay smoke test: boot, play into the first level, move/fight/pause, and
check what the screen and the hook trace show.  See docs/running.md ("Smoke route").

    tools/smoke.py [--also LIST] [--skip LIST] [--original | --exe PATH] [--out DIR] [--no-retry]
    tools/smoke.py --route route.json --explore       (development: trace snapshots)

How it drives the game: tools/rungame (headless, muted, under tools/gamelock) is the
launcher.  Its --keys option only taps keys at whole seconds, so this script puts a shim
`xdotool` first on PATH.  rungame's key slots "1:S0 2:S1 ..." each run one route step
(the shim, a mode of this file): hold keys or mouse buttons for a given time, wait until a
hook-trace counter has risen (the game reached a state), sleep, or grab a checkpoint
screenshot.  The slots are only the order: a step that waits delays the later ones, so the
route follows the game's real speed (a loaded machine stretches the intro by 20 s).

Checkpoints compare screenshots (the game's picture: tools/gamesettings.py's resolution, which fills
the virtual desktop) against references
in build/smoke-ref/ (made by `--original --update-ref`, the unhooked exe) by mean absolute
pixel difference on a 64x48 reduction, and against simple conditions (a level frame
is not blank; the HUD hearts are there); scene frames also by colour (4x3 cells, COLOUR_MAX:
the hub's day/night cycle makes the boot timing matter, see BOOT_KEYS_AT).  Exit status 0 = all
pass.  `--exe PATH` runs another exe (our build/Bionicle.exe) unhooked the same way.

A hooked run first makes sure the main tree's build/counted.json, what tools/hook.py may hook,
counts the current build, and reruns tools/progress.py --no-write (about 8 minutes) when it
doesn't (refresh_counted; its output in OUT-counted.log).
"""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import time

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


# name -> (kind, args): what each checkpoint screenshot must show.
#   "scene": a rendered 3D frame (not blank: standard deviation and mean in range)
#   "menu":  a menu screen: its bright text pixels match the reference's (needs build/smoke-ref)
CHECKPOINTS = {}


def CP(name, kind):
    CHECKPOINTS[name] = kind
    return SHOT(name)


def SHOP(name):
    # CShopRoom::Process (once per frame in the shop). The trace counts calls between hooked
    # functions too (hook.py routes the DLL's own call sites through the counters, 2026-12-04),
    # so a wait's function may have hooked callers; it must not be inlined into them.
    return W("CShopRoom::Process", 30, timeout=20, fallback=10, abs=False)


ROUTE = [
    {"k": "boot", "timeout": 300},                       # title -> New Game -> cancel save -> level
    S(2), CP("01-level", "scene"),
    # The level is the hub.  Walk its ledges (the legs below are timed holds: the path is
    # repeatable to within a few metres), shooting, constructing, switching Toa and the canister
    # HUD on the way; Lego studs on the route are collected (HUD counter 50..600).
    H("Down+mouse1", 3000), H("Down+mouse1", 3000), T("Control_R"), H("Right+mouse1", 3000),
    H("Right", 3000), T("mouse3"), MV(20, 0, 20), H("Down+mouse1", 3000), H("Down", 3000),
    T("KP_0"), H("mouse1", 1500), MV(20, 0, 20), H("Down+mouse1", 3000), MV(20, 0, 20),
    H("Down", 3000), T("KP_0"), H("Left+mouse1", 3000), H("Left", 3000), T("Control_R"),
    CP("02-hub-ledges", "scene"),
    W("PickupManager::AddLegoCount", 4, timeout=30, fallback=1),
    H("Up", 3000), H("Up", 3000), MV(-20, 0, 20), H("Up", 3000), H("Up", 3000),
    H("Up+mouse1", 3000), H("Up", 3000), MV(20, 0, 20), H("Up", 3000), H("Up", 3000),
    MV(20, 0, 20), H("Up", 3000), H("Up", 3000), MV(-20, 0, 20), H("Up", 3000),
    H("Up+mouse1", 3000), MV(-20, 0, 20), H("Up", 3000), H("Up", 3000), MV(0, 10, 10),
    H("Up", 3000), H("Left", 3000),
    # the "Enter Shop" button: shoot it (a shoot icon shows), then browse the shop: arrows move,
    # mouse1 selects (on an item the 700 studs cannot pay for: runs CanBuy and the refusal;
    # nothing is bought, nothing saved), Esc leaves
    CP("03-shop-door", "scene"),
    H("mouse1", 1500), SHOP("shop"), S(3), CP("04-shop", "scene"),
    T("Right"), S(1), T("Right"), S(1), T("mouse1"), S(2), T("Down"), S(1), T("Left"), S(1),
    T("Down"), S(1), T("Up"), S(1), T("Right"), S(1), T("Up"), S(1),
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
    T("Return"), S(2), CP("12-actions", "menu"), T("Escape"), S(1),
    T("Down"), T("Return"), S(2), CP("13-movements", "menu"), T("Escape"), S(1),
    T("Escape"), S(1), T("Escape"), S(2), CP("14-pause-again", "menu"),
    T("Return"), S(3), CP("15-resumed", "scene"),
    H("Up+mouse1", 2500), MV(20, 0, 15), H("Up", 2000),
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


# The hub's day/night cycle (the level's DAY_NIGHT: 160 s of day, sunset, night and dawn tints
# and lights) colours every scene checkpoint, so all runs keep the original's boot timing: the
# first key BOOT_KEYS_AT s after rungame starts (the title is up at about 80 s), the route's first
# step BOOT_SETTLE s after the last key (Yes on the cancel prompt; the level is up ~2 s after it).
BOOT_KEYS_AT = 112
BOOT_SETTLE = 14


def tap(key, ms=300):
    subprocess.run([XDOTOOL, "keydown", key])
    time.sleep(ms / 1000.0)
    subprocess.run([XDOTOOL, "keyup", key])


def boot_to_level(i, step):
    """Title -> New Game -> cancel the save prompt -> the level, driven by what the trace shows
    (a missed key must never reach a save slot: the first slip wrote a save game).  Each loop
    classifies the screen from the per-frame counters of the menu code, then presses one key:
      level:    ProcessCharInst rising          done
      cancel:   MenuUpdateSaveCancel rising     Up (Yes), Return
      confirm:  MenuUpdateSaveConfirm rising    Escape (back out; never Return)
      save:     MenuUpdateSave rising           Escape (cancel prompt), then Down+Return if it didn't
      otherwise title/main menu: Return (Press any button, New Game)."""
    # The day/night timer also runs behind the title (its background is the hub), so the first key
    # comes no earlier than in the original's fixed timeline (BOOT_KEYS_AT); with BOOT_SETTLE
    # after the last key, a run that boots as fast as the original shoots its checkpoints in
    # the same phase.  A slower boot still goes by the trace.
    time.sleep(max(0.0, float(os.environ["BH_T0"]) + BOOT_KEYS_AT - time.time()))
    deadline = time.time() + step.get("timeout", 300) * float(os.environ.get("BH_SCALE", "1"))
    escapes = 0
    t_last = None
    c0 = fresh()
    while time.time() < deadline:
        c1 = fresh()

        def up(f, n=15):
            return c1.get(f, 0) - c0.get(f, 0) >= n
        if up("FPSPlayer::ProcessCharInst", 30):
            # The hub's day/night cycle colours every scene checkpoint: start the route as long
            # after the last key as the original's fixed timeline does (BOOT_SETTLE).
            wait = t_last + BOOT_SETTLE - time.time() if t_last else 0
            log("%d boot_to_level: level (settling %.1f s)" % (i, max(0.0, wait)))
            time.sleep(max(0.0, wait))
            return
        if up("MenuUpdateSaveCancel"):
            st, acts = "cancel", ["Up", "Return"]
        elif up("MenuUpdateSaveConfirm"):
            st, acts = "confirm", ["Escape"]
        elif up("MenuUpdateSave"):
            escapes += 1
            st, acts = "save", ["Escape"] if escapes % 3 else ["Down", "Return"]
        elif c1.get("GameSystem::LoadLoadingScreen", 0) == 0:
            st, acts = "booting", []
        else:
            st, acts = "title/menu", ["Return"]
        log("%d boot_to_level: %s -> %s" % (i, st, "+".join(acts)))
        for a in acts:
            tap(a)
            t_last = time.time()
            time.sleep(1.2)
        c0 = c1
        if st == "title/menu":
            time.sleep(4)
    log("%d boot_to_level TIMEOUT" % i)
    with open(os.path.join(os.environ["BH_OUT"], "timeouts"), "a") as fh:
        fh.write("%d boot_to_level\n" % i)


def run_step(i, step):
    scale = float(os.environ.get("BH_SCALE", "1"))
    out = os.environ["BH_OUT"]
    k = step["k"]
    if k == "boot":
        if os.environ.get("BH_HOOKED") == "1":
            boot_to_level(i, step)
        else:  # the unhooked reference run has no trace: the old fixed timeline
            time.sleep(max(0.0, float(os.environ["BH_T0"]) + BOOT_KEYS_AT - time.time()))
            for key, gap in (("Return", 4), ("Return", 6), ("Down", 1), ("Return", 3),
                             ("Up", 1), ("Return", BOOT_SETTLE)):
                tap(key)
                time.sleep(gap)
            log("%d boot (fixed timeline)" % i)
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
    if len(argv) >= 2 and argv[0] == "keydown" and re.fullmatch(r"S\d+", argv[1]):
        with open(os.environ["BH_ROUTE"]) as f:
            route = json.load(f)
        i = int(argv[1][1:])
        try:
            run_step(i, route[i])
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


def run_route(route, out, hooked=True, also="", skip="", scale=1.0, timeout=900, exe=None):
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
    keys = " ".join("%d:S%d" % (i + 1, i) for i in range(len(route)))
    env = dict(os.environ)
    env.update(BH_ROUTE=os.path.abspath(routefile), BH_OUT=os.path.abspath(out),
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
    # BH_T0 (the original's fixed timeline, the shim's log times) starts with the game, not
    # before the lock wait or the hook install: a run queued behind another game pressed the boot
    # keys during the intro movies.
    inner = "%s && BH_T0=$(date +%%s.%%N) tools/rungame --headless=%d%s --keys '%s' >%s 2>&1" % (
        pre, len(route) + 4, (" --exe '%s'" % exe) if exe else "", keys, os.path.join(out, "rungame.log"))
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
# Two original runs (2026-12-23) differ by at most 0.12 (05-shop-left) away from 02-hub-ledges;
# day against sunset in the same view is 0.35, a frame with no 3D (only the HUD and the tint) 0.43.
# 02-hub-ledges isn't repeatable enough for it: there the two original runs differed by 0.44, the
# camera facing another way and the cycle in another phase.
COLOUR_MAX = 0.2
COLOUR_SKIP = {"02-hub-ledges"}
# Report-only until the route is re-tuned for the 1024x768 settings (2026-12-23): at their frame rate
# the route's holds drift, and the unmodified original itself left the route in one of two runs, so
# a colour failure there says more about the route than the build. Set BH_SMOKE_COLOUR=1 to enforce.
COLOUR_ENFORCED = os.environ.get("BH_SMOKE_COLOUR") == "1"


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
                    if COLOUR_ENFORCED:
                        ok = ok and cd <= COLOUR_MAX
                    detail += ", colour %.3f (max %.2f; cell %d%s)" % (
                        cd, COLOUR_MAX, cell, "" if COLOUR_ENFORCED or cd <= COLOUR_MAX else "; OVER, report-only")
            res.append((name, ok, detail))
        else:
            ref = os.path.join(REFDIR, name + ".png")
            if not os.path.exists(ref):
                res.append((name, mean > 0.01, "no reference (mean %.3f)" % mean))
                continue
            d = menu_distance(png, ref, MENU_CROP.get(name))
            res.append((name, d <= MENU_MAX, "text distance %.3f (max %.2f)" % (d, MENU_MAX)))
    return res


def one_run(a, scale):
    route = json.load(open(a.route)) if a.route else ROUTE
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
    called, total = trace_called(os.path.join(a.out, "trace.txt"))
    return rc, problems, results, called, total, time.time() - t0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--shim", nargs=argparse.REMAINDER, help=argparse.SUPPRESS)
    ap.add_argument("--also", default="", help="hook these mismatching functions too (hook.py --also)")
    ap.add_argument("--skip", default="", help="leave these to the exe (hook.py --skip)")
    ap.add_argument("--original", action="store_true", help="run the unhooked exe (reference frames)")
    ap.add_argument("--exe", help="run this exe unhooked through the original's fixed timeline (our standalone "
                    "build/Bionicle.exe against the references)")
    ap.add_argument("--update-ref", action="store_true", help="store this run's screenshots as the references")
    ap.add_argument("--out", default=os.path.join(BASE, "build/smoke-out"))
    ap.add_argument("--route", help="a JSON route instead of the built-in one (development)")
    ap.add_argument("--no-retry", action="store_true", help="do not rerun once on failure")
    a = ap.parse_args()
    if a.shim is not None:
        return shim_main(a.shim)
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
        for pr in problems:
            print("  PROBLEM", pr)
        for name, ok, detail in results:
            print("  %s %s: %s" % ("PASS" if ok else "FAIL", name, detail))
            failed |= not ok
        if not a.original and not a.exe and not a.route:
            ok = called >= COVERAGE_MIN
            print("  %s coverage: %d hooked functions called (minimum %d)" % ("PASS" if ok else "FAIL", called, COVERAGE_MIN))
            failed |= not ok
        if not failed or a.no_retry or a.original or a.route:
            break
        print("retrying once with longer waits (a missed key or a slow boot is the usual cause)")
        scale = 1.6
    if a.update_ref:
        os.makedirs(REFDIR, exist_ok=True)
        for name in CHECKPOINTS:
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
