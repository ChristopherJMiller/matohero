#!/usr/bin/env python3
"""Start a tools/playgame session and boot it to the hub, then leave it running for you to drive.

  tools/playboot.py [--linux] [--exe EXE] [--prefix DIR] [--out DIR] [--ref DIR] [--timeout SECS] [--keep]

The boot is tools/smoke.py's (boot_by_screens): the movies play out, and the keys for the title, New Game,
Escape on the save screen and Yes to "cancel the Save?" come at their times after the title music starts,
each sent only when a screenshot shows the screen it is meant for, so a key never lands on a save slot (and
nothing is saved: Escape, never Return, on the save screens). It takes about 3 to 4 minutes on an idle
machine. Then drive the session with `tools/playgame [--linux] ...` and `tools/playgame [--linux] stop` it.

  --linux        the native Linux build's session (set BH_PLAY_DIR to a folder of your own)
  --exe EXE      the exe (playgame's default otherwise: the original under Wine, build-linux/bionicle)
  --prefix DIR   Wine only: a copy of run/prefix (playgame start --prefix)
  --out DIR      the boot's screens and logs (default build/scratch/playboot)
  --ref DIR      the boot screens' references (default build/smoke-ref, this tree's or the main tree's)
  --timeout S    give up after S seconds (default 420)
  --keep         leave the session running when the boot fails (default: stop it)

start always queues (--wait) behind another session under the same lock. Set PLAYGAME_OWNER (in a workspace
playgame defaults it to the workspace's name, and BH_PLAY_DIR for --linux: docs/running.md). Exit status:
0 the hub is up, 1 the boot failed, 2 the session did not start.
"""
import argparse
import os
import subprocess
import sys
import time
import uuid
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import smoke  # noqa: E402

PLAYGAME = str(HERE / "playgame")


def main_tree():
    r = subprocess.run(["git", "-C", str(HERE), "rev-parse", "--path-format=absolute", "--git-common-dir"],
                       capture_output=True, text=True)
    return Path(r.stdout.strip()).parent if r.returncode == 0 else HERE.parent


def in_workspace():
    """The working directory is in a tools/workspace.py worktree: playgame takes its defaults there."""
    try:
        from workspace import current
        return current() is not None
    except Exception:  # noqa: BLE001
        return False


def main():
    ap = argparse.ArgumentParser(prog="tools/playboot.py", description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--linux", action="store_true")
    ap.add_argument("--exe")
    ap.add_argument("--prefix")
    ap.add_argument("--out", default=str(HERE.parent / "build" / "scratch" / "playboot"))
    ap.add_argument("--ref")
    ap.add_argument("--timeout", type=float, default=420)
    ap.add_argument("--keep", action="store_true")
    a = ap.parse_args()
    if not os.environ.get("PLAYGAME_OWNER") and not in_workspace():
        sys.exit("playboot.py: set PLAYGAME_OWNER (the session's owner)")
    if a.linux and a.prefix:
        sys.exit("playboot.py: --prefix is for Wine sessions")
    for var in ("DISPLAY", "WAYLAND_DISPLAY"):
        os.environ.pop(var, None)
    ref = a.ref
    if not ref:
        ref = next((str(t / "build" / "smoke-ref") for t in (HERE.parent, main_tree())
                    if (t / "build" / "smoke-ref").is_dir()), None)
    if not ref or not os.path.isdir(ref):
        sys.exit("playboot.py: no boot references: give --ref (build/smoke-ref, made by tools/smoke.py "
                 "--original --update-ref)")
    smoke.REFDIR = ref
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    mode = ["--linux"] if a.linux else []

    def pg(*args, check=True):
        r = subprocess.run([PLAYGAME, *mode, *args], capture_output=True, text=True)
        if check and r.returncode:
            raise RuntimeError("playgame %s: %s" % (" ".join(args), (r.stdout + r.stderr).strip()))
        return r.stdout.strip()

    t0 = time.time()

    def log(msg):
        with open(os.path.join(out, "steps.log"), "a") as f:
            f.write("%7.1f %s\n" % (time.time() - t0, msg))

    mark = uuid.uuid4().hex
    os.environ["BH_RUN_MARK"] = mark  # the game inherits it: MusicWatch counts only this session's opens
    music = os.path.join(out, "music.log")
    if os.path.exists(music):
        os.unlink(music)
    watch = smoke.MusicWatch(music, "BH_RUN_MARK=" + mark)
    watch.start()
    start = ["start", "--wait"] + (["--exe", a.exe] if a.exe else []) + (["--prefix", a.prefix] if a.prefix else [])
    r = subprocess.run([PLAYGAME, *mode, *start], text=True)
    if r.returncode:
        watch.stop()
        print(f"playboot.py: playgame start failed ({r.returncode})", file=sys.stderr)
        return 2
    t0 = time.time()
    try:
        t_last = smoke.boot_by_screens(lambda: smoke.title_anchor(music), lambda path: pg("shot", path),
                                       lambda key: pg("key", key), log, ref, a.timeout, out)
    finally:
        watch.stop()
    if t_last is None:
        print(f"playboot.py: the boot failed ({os.path.join(out, 'steps.log')})", file=sys.stderr)
        if not a.keep:
            pg("stop", check=False)
        return 1
    time.sleep(max(0.0, t_last + smoke.BOOT_SETTLE - time.time()))
    hub = os.path.join(out, "hub.png")
    pg("shot", hub)
    print(f"the hub is up after {time.time() - t0:.0f} s ({hub}); drive it with tools/playgame"
          f"{' --linux' if a.linux else ''}, and stop it when done")
    return 0


if __name__ == "__main__":
    sys.exit(main())
