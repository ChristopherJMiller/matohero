#!/usr/bin/env python3
"""The Linux build's title screen, checked: boot to the title, screenshots, their brightness and the logo against a
reference (docs/running.md, "The title check"; docs/64bit.md 5, step 11). Made for the x86_64 build, whose title once
drew black (steps 9b and 10: a fade that read the front end at cl's offsets); any Linux exe works.

    tools/title_linux.py [--exe build-linux64/bionicle] [--out DIR] [--ref DIR] [--wait] [--movies]

One `tools/playgame start --linux` session (the Linux lock: --wait queues behind another session; set PLAYGAME_OWNER
and BH_PLAY_DIR as for any game run): the game starts with its default command line less "fmv attractfmv" (as
playgame's --level does), so the intro movies don't play and the title comes up 3 to 4 s after the start
(--movies: the default line, the movies and all, about 150 s). The title's music (Titles.wgt, opened by this run's
game: smoke.MusicWatch) is the anchor; SHOTS seconds after it, three screenshots (the title fades in over its first
seconds); then the session stops. About 15 s in all (once the Linux lock is free). A screenshot passes if

  - it is lit: its mean gray is at least MEAN_MIN (the title over its scene: 0.19 to 0.33 at the original's and our
    builds' titles; the black title, 947b1f0e built for x86_64, 0.000), and its standard deviation at least SD_MIN
    (not a flat screen);
  - it shows the title: the logo's region (LOGO_CROP of the 320x240 reduction, "BIONICLE HEROES") against the
    reference's, by normalised cross-correlation (ImageMagick's NCC distortion, 0 the same, 0.5 unrelated; it ignores
    brightness and contrast): at most LOGO_MAX. The title over the hub at other times of day and camera angles scores
    0.02 to 0.20, the intro movie's frames and a black screen 0.38 to 0.50.

The check passes if one of the three does. The reference is smoke.py's 17-title.png (the original's title under
Wine) in --ref (default this tree's build/smoke-ref, as tools/smoke_linux.py's; missing: refused, exit 2). OUT (default
build/title-linux) gets the screenshots, cmp.png (the best shot left, the reference right), steps.log, music.log and
results.txt. Exit status: 0 pass, 1 fail (or no title music: the game never reached the title), 2 refused or could
not start. tools/verify_merge.py runs it on build-linux64/bionicle when build-linux64 is configured.
"""
import argparse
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
# biomain.cpp's DefaultArgv less the program's name and "fmv attractfmv" (tools/playgame's LEVEL_DEFAULT_ARGS)
NO_MOVIES_ARGS = ["_noconsole", "newstatus", "path", ".\\", "Hints", "DFS", "bionicle.dat", "mouse", "music", "cfgc",
                  "noambsfx", "stream_ext", ".wgt"]
SHOTS = (6.0, 7.0, 8.0)
MEAN_MIN, SD_MIN = 0.06, 0.02
LOGO_CROP, LOGO_MAX = "150x70+85+12", 0.3
REF_NAME = "17-title.png"
ANCHOR_TIMEOUT = {False: 150, True: 420}  # seconds from the start to the title music: without and with the movies


def pg(*args, check=True):
    r = subprocess.run([PLAYGAME, args[0], "--linux", *args[1:]], capture_output=True, text=True)
    if check and r.returncode != 0:
        raise RuntimeError("playgame %s: %s" % (" ".join(args), (r.stdout + r.stderr).strip()))
    return r.stdout.strip()


def logo_distance(png, ref):
    """The logo region's NCC distortion against the reference's (0 the same, 0.5 unrelated; 1.0 if unreadable)."""
    args = []
    for p in (png, ref):
        args += ["(", p, "-resize", "320x240!", "-crop", LOGO_CROP, "+repage", "-colorspace", "gray", ")"]
    r = smoke.im(*args, "-metric", "NCC", "-compare", "-format", "%[distortion]", "info:")
    try:
        return float(r.split()[0])
    except (ValueError, IndexError):
        return 1.0


def judge(png, ref):
    """(ok, detail) for one screenshot."""
    mean, sd = smoke.stats(png)
    logo = logo_distance(png, ref)
    ok = mean >= MEAN_MIN and sd >= SD_MIN and logo <= LOGO_MAX
    return ok, "mean %.3f (min %.2f) sd %.3f (min %.2f) logo %.3f (max %.2f)" % (mean, MEAN_MIN, sd, SD_MIN, logo,
                                                                               LOGO_MAX)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--exe", default="build-linux64/bionicle", help="default: this tree's build-linux64/bionicle")
    ap.add_argument("--out", default=os.path.join(smoke.BASE, "build/title-linux"))
    ap.add_argument("--ref", default=smoke.REFDIR, help="the folder with %s (default: this tree's build/smoke-ref)"
                    % REF_NAME)
    ap.add_argument("--wait", action="store_true", help="queue for the Linux session lock")
    ap.add_argument("--movies", action="store_true", help="the default command line: the intro movies play first")
    a = ap.parse_args()
    t_start = time.time()
    ref = os.path.join(os.path.abspath(a.ref), REF_NAME)
    if not os.path.isfile(ref):
        print("title_linux.py: refused: no reference %s (the main tree's build/smoke-ref has it: --ref DIR, or "
              "tools/workspace.py link-ref)" % ref, file=sys.stderr)
        return 2
    exe = os.path.abspath(a.exe)
    if not os.path.isfile(exe):
        print("title_linux.py: no exe %s" % exe, file=sys.stderr)
        return 2
    out = os.path.abspath(a.out)
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(out)

    def log(msg):
        with open(os.path.join(out, "steps.log"), "a") as f:
            f.write("%7.1f %s\n" % (time.time() - t_start, msg))

    mark = uuid.uuid4().hex
    os.environ["BH_RUN_MARK"] = mark  # the game inherits it: MusicWatch counts only its opens
    os.environ.pop("DISPLAY", None)
    os.environ.pop("WAYLAND_DISPLAY", None)
    music = os.path.join(out, "music.log")
    watch = smoke.MusicWatch(music, "BH_RUN_MARK=" + mark)
    watch.start()
    start = [PLAYGAME, "start", "--linux", "--exe", exe] + (["--wait"] if a.wait else []) + \
        ([] if a.movies else ["--"] + NO_MOVIES_ARGS)
    while True:
        r = subprocess.run(start, capture_output=True, text=True)
        if r.returncode == 75 and a.wait:  # another Linux session: wait for it
            time.sleep(30)
            continue
        if r.returncode:
            watch.stop()
            print("title_linux.py: playgame start --linux: " + (r.stdout + r.stderr).strip(), file=sys.stderr)
            return 2
        break
    t0 = time.time()
    log("started%s: %s" % ("" if a.movies else " (no intro movies)", r.stdout.strip().splitlines()[-1:]))
    shots, anchor, status, crash = [], None, "", ""
    try:
        deadline = t0 + ANCHOR_TIMEOUT[a.movies]
        n = 0
        while time.time() < deadline and anchor is None:
            anchor = smoke.title_anchor(music)
            if anchor is None:
                n += 1
                if n % 10 == 0 and not pg("status", check=False).startswith("running"):
                    break  # the game ended (a crash: its report below)
                time.sleep(0.5)
        if anchor is None:
            log("no title music")
        else:
            log("title music at %.1f s after the start" % (anchor - t0))
            for i, at in enumerate(SHOTS, 1):
                time.sleep(max(0.0, anchor + at - time.time()))
                path = os.path.join(out, "title-%d.png" % i)
                pg("shot", path)
                shots.append((at, path))
                log("shot title-%d (+%.1f s)" % (i, time.time() - anchor))
    finally:
        status = pg("status", check=False)
        crash = pg("log", "1", check=False)
        pg("stop", check=False)
        watch.stop()
    lines = []
    best = None
    passed = False
    for at, path in shots:
        ok, detail = judge(path, ref)
        lines.append("  %s %s (+%.0f s): %s" % ("PASS" if ok else "FAIL", os.path.basename(path), at, detail))
        if ok and not passed:
            best, passed = path, True
        elif best is None:
            best = path
    if best:
        smoke.im(best, ref, "-resize", "512x384!", "+append", os.path.join(out, "cmp.png"))
    took = time.time() - t_start
    head = ("title music %.1f s after the start" % (anchor - t0)) if anchor else "no title music (the title never came)"
    lines.insert(0, "%s; %s; %s" % (os.path.relpath(exe, smoke.BASE) if exe.startswith(smoke.BASE) else exe, head,
                                    status.splitlines()[0] if status else ""))
    if "--- crash" in crash:
        lines.append(crash[crash.index("--- crash"):])
    lines.append("TITLE-LINUX %s (%.0f s)" % ("PASS" if passed else "FAIL", took))
    with open(os.path.join(out, "results.txt"), "w") as f:
        f.write("\n".join(lines) + "\n")
    print("\n".join(lines))
    print("output in", out)
    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main())
