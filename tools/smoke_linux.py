#!/usr/bin/env python3
"""tools/smoke.py's route on the native Linux build, through `tools/playgame --linux`
(docs/running.md, "Smoke route on Linux"; docs/linux.md 7, L4).

    tools/smoke_linux.py [--exe build-linux/bionicle] [--out DIR] [--ref DIR] [--wait]

The route, its checkpoints and their checks are tools/smoke.py's (imported, so they follow it);
only the driver differs.  There is no hook trace on Linux, so the route's trace waits sleep their
`fallback` seconds, as the unhooked reference run does, and the boot keeps the original's timing
(the hub's day/night cycle colours every scene checkpoint, docs/running.md): the logo plays out,
the intro (which the Wine install lacks: run/game has it only in Movies/files_EFIGSD) is skipped as
soon as it opens, and the original's fixed key sequence starts TITLE_TO_KEYS seconds after the
title shows (BOOT_KEYS_AT 112 less the title's 80 s there), each screen checked from a screenshot
before the next key (title and main menu by their text band against the references, the save
screens by being dark): a lost key is pressed again instead of sending the route into the save
slots.  The save prompt is cancelled as in the original's timeline (Down to Cancel, Return, Up to
Yes, Return); the session discards saves anyway (BH_NO_SAVES).

Each checkpoint is compared with the references (default the main tree's build/smoke-ref: the
original under Wine) by smoke.check(); OUT gets the screenshots, steps.log, results.txt and
cmp/NAME.png (Linux left, reference right).  Exit status 0 = all pass.
"""
import argparse
import os
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import smoke  # noqa: E402

PLAYGAME = os.path.join(HERE, "playgame")
TITLE_AT = 80          # the original under Wine: the title is up about 80 s after the start
KEYS_AT = getattr(smoke, "BOOT_KEYS_AT", 112)
SETTLE = getattr(smoke, "BOOT_SETTLE", 14)
TITLE_TO_KEYS = KEYS_AT - TITLE_AT
TITLE_CROP = "120x60+100+110"  # the title's text band in the 320x240 reduction (smoke.MENU_CROP)


def title_distance(png, ref):
    """smoke.menu_distance on the title's text band only (the hub behind it outweighs the text)."""
    masks = []
    for src in (png, ref):
        masks.append(src + ".band.png")
        smoke.im(src, "-resize", "320x240!", "-crop", TITLE_CROP, "+repage", "-colorspace", "gray", "-lat",
                 "7x7-8%", masks[-1])
    diff = float(smoke.im("compare", "-metric", "AE", masks[0], masks[1], "null:").split()[0])
    total = smoke.white(masks[0]) + smoke.white(masks[1])
    return diff / total if total else 1.0


def pg(*args, check=True):
    r = subprocess.run([PLAYGAME, *args[:1], "--linux", *args[1:]], capture_output=True, text=True)
    if check and r.returncode != 0:
        raise RuntimeError("playgame %s: %s" % (" ".join(args), (r.stdout + r.stderr).strip()))
    return r.stdout.strip()


class Run:
    def __init__(self, out):
        self.out = out
        self.t0 = time.time()

    def log(self, msg):
        with open(os.path.join(self.out, "steps.log"), "a") as f:
            f.write("%7.1f %s\n" % (time.time() - self.t0, msg))

    def alive(self):
        return pg("status", check=False).startswith("running")

    def shot(self, name):
        path = os.path.join(self.out, name + ".png")
        pg("shot", path)
        return path

    def gamelog(self):
        play = os.environ.get("BH_PLAY_DIR") or os.path.join(smoke.ROOT, "run/play-linux")
        try:
            with open(os.path.join(play, "game.log"), errors="replace") as f:
                return f.read()
        except OSError:
            return ""

    def screen(self, name="boot"):
        """What the screen shows: dark (the save screens), title, menu (the main menu), or other."""
        png = self.shot(name)
        mean, sd = smoke.stats(png)
        if mean < 0.06:
            return "dark"
        d = {k: title_distance(png, os.path.join(REFDIR, ref)) for k, ref in
             (("title", "17-title.png"), ("menu", "18-main-menu.png")) if os.path.exists(os.path.join(REFDIR, ref))}
        best = min(d, key=d.get) if d else None
        return best if best and d[best] <= 0.08 else "other"

    def boot(self, step):
        """Logo, intro skipped, title, then the original's keys at the original's pace, each screen checked
        before the next key (a lost key must not send the route into the save slots)."""
        deadline = time.time() + step.get("timeout", 300)
        while time.time() < deadline and "Bionicle_IntroV3" not in self.gamelog():
            time.sleep(0.5)
        for _ in range(10):  # skip the intro (the Wine install has none: the original goes straight on)
            pg("key", "Return", "0.2")
            time.sleep(1.5)
            if "BinkClose" in self.gamelog().split("Bionicle_IntroV3", 1)[-1]:
                break
        self.log("boot: intro skipped")
        t_title = None
        while time.time() < deadline and t_title is None:
            if self.screen() == "title":
                t_title = time.time()
            else:
                time.sleep(1)
        self.log("boot: title" if t_title else "boot: title not seen (TIMEOUT)")
        time.sleep(max(0.0, (t_title or time.time()) + TITLE_TO_KEYS - time.time()))
        # Press any button (again if the attract movie had started, or the key was lost), then New Game.
        for want, key, gap in (("menu", "Return", 4), ("dark", "Return", 6)):
            for attempt in range(4):
                pg("key", key)
                self.log("boot: %s" % key)
                time.sleep(gap)
                seen = self.screen()
                if seen == want:
                    break
                self.log("boot: %s, not %s" % (seen, want))
        # The save screen: Down to Cancel, Return; the prompt: Up to Yes, Return.
        for key, gap in (("Down", 1), ("Return", 3), ("Up", 1), ("Return", 0)):
            pg("key", key)
            self.log("boot: %s" % key)
            time.sleep(gap)
        t_last = time.time()
        while time.time() < t_last + 40 and self.screen() == "dark":
            time.sleep(1)
        self.log("boot: level" if self.screen() != "dark" else "boot: still dark (TIMEOUT)")
        time.sleep(max(0.0, t_last + SETTLE - time.time()))

    def step(self, i, step):
        k = step["k"]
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


def main():
    global REFDIR
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--exe", help="default: this tree's build-linux/bionicle")
    ap.add_argument("--out", default=os.path.join(smoke.BASE, "build/smoke-linux"))
    ap.add_argument("--ref", default=os.path.join(smoke.ROOT, "build/smoke-ref"))
    ap.add_argument("--wait", action="store_true", help="queue for the Linux session lock")
    a = ap.parse_args()
    REFDIR = smoke.REFDIR = os.path.abspath(a.ref)
    out = os.path.abspath(a.out)
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(out)
    run = Run(out)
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
    results = smoke.check(out)
    compare_images(out, smoke.CHECKPOINTS)
    lines = ["route steps done: %d of %d; %s" % (reached, len(smoke.ROUTE), status)]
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
