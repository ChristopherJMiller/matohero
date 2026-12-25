#!/usr/bin/env python3
"""tools/smoke.py's route on the native Linux build, through `tools/playgame --linux`
(docs/running.md, "Smoke route on Linux"; docs/linux.md 7, L4).

    tools/smoke_linux.py [--exe build-linux/bionicle] [--out DIR] [--ref DIR] [--wait]

The route, its checkpoints and their checks are tools/smoke.py's (imported, so they follow it);
only the driver differs.  The boot is smoke.boot_by_screens, as in the Wine runs: the movies play
out, the keys come at fixed times after the title's music starts (smoke.MusicWatch on run/game's music
folder, counting only this session's game: BH_RUN_MARK in its environment), each sent only when a
screenshot shows the screen it is meant for, so the hub's day/night cycle (docs/running.md) is in the
references' phase at every checkpoint and a lost key cannot reach a save slot (the session discards
saves anyway: BH_NO_SAVES).

Each checkpoint is compared with the references (default this tree's build/smoke-ref, as smoke.py's: the
original under Wine) by smoke.check(); OUT gets the screenshots, steps.log, results.txt and
cmp/NAME.png (Linux left, reference right).  Exit status 0 = all pass, 1 = a failure, 2 = refused before
starting anything: the references are missing (each checkpoint's and the boot's screens: boot-*.png), so the
boot could not find its screens and every checkpoint would fail.  They are the main tree's build/smoke-ref
(`tools/smoke.py --original --update-ref`); a workspace links it (`tools/workspace.py create`, or
`tools/workspace.py link-ref` for an older one), or give --ref DIR.
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
import time
import uuid

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import smoke  # noqa: E402

PLAYGAME = os.path.join(HERE, "playgame")
SETTLE = smoke.BOOT_SETTLE


def pg(*args, check=True):
    r = subprocess.run([PLAYGAME, *args[:1], "--linux", *args[1:]], capture_output=True, text=True)
    if check and r.returncode != 0:
        raise RuntimeError("playgame %s: %s" % (" ".join(args), (r.stdout + r.stderr).strip()))
    return r.stdout.strip()


class Run:
    def __init__(self, out):
        self.out = out
        self.t0 = time.time()
        self.route0 = None

    def log(self, msg):
        with open(os.path.join(self.out, "steps.log"), "a") as f:
            f.write("%7.1f %s\n" % (time.time() - self.t0, msg))

    def alive(self):
        return pg("status", check=False).startswith("running")

    def shot(self, name):
        path = os.path.join(self.out, name + ".png")
        pg("shot", path)
        return path

    def boot(self, step):
        """smoke.boot_by_screens through playgame, then BOOT_SETTLE after the last key."""
        t_last = smoke.boot_by_screens(lambda: smoke.title_anchor(os.path.join(self.out, "music.log")),
                                       lambda path: pg("shot", path), lambda key: pg("key", key), self.log,
                                       REFDIR, step.get("timeout", 420), self.out)
        with open(os.path.join(self.out, "anchor.json"), "w") as f:
            json.dump({"t0": self.t0, "title": smoke.title_anchor(os.path.join(self.out, "music.log"))}, f)
        if t_last is None:
            self.log("boot: TIMEOUT")
            return
        time.sleep(max(0.0, t_last + SETTLE - time.time()))
        self.route0 = t_last + SETTLE
        self.log("boot: done")

    def step(self, i, step):
        k = step["k"]
        smoke.on_schedule(smoke.ROUTE, i, self.route0)  # the Wine runs' times after the boot
        if k == "boot":
            self.boot(step)
        elif k == "tap":
            for key in step["keys"]:
                pg("key", key, "0.3")
            self.log("%d tap %s" % (i, "+".join(step["keys"])))
        elif k == "key":
            pg("hold", " ".join(step["keys"]), "%.3f" % (step["ms"] / 1000.0))
            self.log("%d key %s %dms" % (i, "+".join(step["keys"]), step["ms"]))
        elif k == "move":
            pg("mouse", "rel", str(step["dx"]), str(step["dy"]), str(step.get("n", 1)))
            self.log("%d move %s,%s x%s" % (i, step["dx"], step["dy"], step.get("n", 1)))
        elif k == "sleep":
            time.sleep(step["s"])
        elif k == "face":
            smoke.face_prompt(lambda path: pg("shot", path), lambda dx, n: pg("mouse", "rel", str(dx), "0", str(n)),
                              lambda m: self.log("%d %s" % (i, m)), REFDIR, self.out)
        elif k == "at":
            time.sleep(max(0.0, self.t0 + step["t"] - time.time()))
        elif k == "wait":  # no hook trace on Linux: the unhooked run's fallback
            time.sleep(step["fallback"])
            self.log("%d wait %s (no trace: slept %ss)" % (i, step["f"], step["fallback"]))
        elif k in ("shot", "snap"):
            self.shot(step["name"])
            self.log("%d shot %s" % (i, step["name"]))


def compare_images(out, names):
    os.makedirs(os.path.join(out, "cmp"), exist_ok=True)
    for name in names:
        a, b = os.path.join(out, name + ".png"), os.path.join(REFDIR, name + ".png")
        if os.path.exists(a) and os.path.exists(b):
            smoke.im(a, b, "-resize", "512x384!", "+append", os.path.join(out, "cmp", name + ".png"))


def missing_refs(refdir):
    """The references smoke.py's route needs (the screenshots `smoke.py --update-ref` writes) not in refdir."""
    names = list(smoke.CHECKPOINTS) + ["boot-" + k for k in smoke.BOOT_DARK]
    return [n + ".png" for n in names if not os.path.isfile(os.path.join(refdir, n + ".png"))]


def refs_hint(refdir):
    """How to get the references: the main tree's build/smoke-ref when it has them (linked into a workspace by
    tools/workspace.py), else how they are made."""
    r = subprocess.run(["git", "-C", HERE, "rev-parse", "--path-format=absolute", "--git-common-dir"],
                       capture_output=True, text=True)
    main = os.path.dirname(r.stdout.strip()) if r.returncode == 0 else None
    path = os.path.join(main, "build", "smoke-ref") if main else None
    if path and os.path.realpath(path) != os.path.realpath(refdir) and os.path.isdir(path) and not missing_refs(path):
        hint = "give --ref %s (the main tree's)" % path
        if os.path.realpath(main) != os.path.realpath(smoke.BASE):  # a worktree
            hint += ", or link it into this workspace: tools/workspace.py link-ref"
        return hint
    return ("give --ref DIR with the original's screenshots (the main tree's build/smoke-ref, made under Wine by "
            "tools/smoke.py --original --update-ref)")


def main():
    global REFDIR
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--exe", help="default: this tree's build-linux/bionicle")
    ap.add_argument("--out", default=os.path.join(smoke.BASE, "build/smoke-linux"))
    ap.add_argument("--ref", default=smoke.REFDIR, help="default: this tree's build/smoke-ref (smoke.py's; in a "
                    "workspace a link to the main tree's). Missing references: refused at once (exit 2)")
    ap.add_argument("--wait", action="store_true", help="queue for the Linux session lock")
    a = ap.parse_args()
    REFDIR = smoke.REFDIR = os.path.abspath(a.ref)
    missing = missing_refs(REFDIR)
    if missing:  # refuse at once: without them the boot can't tell its screens apart and every checkpoint fails
        print("smoke_linux.py: refused: %d of the route's %d references missing in %s (%s): %s" % (
            len(missing), len(smoke.CHECKPOINTS) + len(smoke.BOOT_DARK), REFDIR,
            ", ".join(missing[:4]) + (", ..." if len(missing) > 4 else ""), refs_hint(REFDIR)), file=sys.stderr)
        return 2
    out = os.path.abspath(a.out)
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(out)
    run = Run(out)
    mark = uuid.uuid4().hex
    os.environ["BH_RUN_MARK"] = mark  # the game inherits it: MusicWatch counts only its opens
    watch = smoke.MusicWatch(os.path.join(out, "music.log"), "BH_RUN_MARK=" + mark)
    watch.start()
    start = ["start"] + (["--exe", a.exe] if a.exe else []) + (["--wait"] if a.wait else [])
    while True:
        r = subprocess.run([PLAYGAME, "start", "--linux", *start[1:]], capture_output=True, text=True)
        if r.returncode == 75 and a.wait:  # another Linux session: wait for it
            time.sleep(30)
            continue
        if r.returncode:
            sys.exit("playgame start --linux: " + (r.stdout + r.stderr).strip())
        print(r.stdout.strip())
        break
    run.t0 = time.time()
    reached = 0
    try:
        for i, step in enumerate(smoke.ROUTE):
            if not run.alive():
                run.log("%d the game is not running: %s" % (i, pg("status", check=False)))
                break
            run.step(i, step)
            reached = i + 1
    finally:
        status = pg("status", check=False)
        crash = pg("log", "1", check=False)
        pg("stop", check=False)
        watch.stop()
    results = smoke.check(out)
    compare_images(out, smoke.CHECKPOINTS)
    lines = ["route steps done: %d of %d; %s" % (reached, len(smoke.ROUTE), status), "  " + smoke.phase_summary(out)]
    failed = reached < len(smoke.ROUTE)
    for name, ok, detail in results:
        if detail == "no screenshot":
            lines.append("  NOT REACHED %s" % name)
        else:
            lines.append("  %s %s: %s" % ("PASS" if ok else "FAIL", name, detail))
        failed |= not ok
    if "--- crash" in crash:
        lines.append(crash[crash.index("--- crash"):])
    lines.append("SMOKE-LINUX " + ("FAIL" if failed else "PASS"))
    with open(os.path.join(out, "results.txt"), "w") as f:
        f.write("\n".join(lines) + "\n")
    print("\n".join(lines))
    print("output in", out)
    return 1 if failed else 0


REFDIR = None

if __name__ == "__main__":
    sys.exit(main())
