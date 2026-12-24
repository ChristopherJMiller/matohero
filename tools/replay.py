#!/usr/bin/env python3
"""tools/replay.py: record a session, replay it, and compare the state lines (docs/replay.md).

The harness is in the port builds (port/replay): BH_REPLAY_RECORD=FILE records the keyboard and the mouse as the
game reads them and one state line a frame, at a fixed step; BH_REPLAY_PLAY=FILE feeds a recording back and
compares each frame's state line with the recording's. This drives it through tools/playgame:

  tools/replay.py record [--linux] [--exe EXE] [--step HZ] [--end N] [--route FILE] OUT
      Starts a playgame session that records into OUT. With --route, runs FILE's lines as playgame commands
      (`keys "Return wait:2"`, `hold "Up" 3`, `shot NAME`, `wait 5`, `mouse rel 40 0 5`; # comments), then
      stops the session; without it, drive the game yourself with tools/playgame and `tools/playgame stop`.
  tools/replay.py play [--linux] [--exe EXE] [--log LOG] [--after N] REC
      Replays REC in a playgame session, waits for the game to exit at the recording's end (or after the first
      difference and N more frames), and reports the first frame whose state line differs from the recording's.
  tools/replay.py compare A B
      Compares the F lines of two recordings or logs (two replays, or two builds): the first frame where they
      differ, and the fields that differ there.

Without --linux the session is the Wine one (the clang-cl exe: --exe build-clang/Bionicle.exe), under the game
lock (always --wait); paths go to the game as Z:\\... names. With --linux, set BH_PLAY_DIR to a folder of your own.
Exit status of play and compare: 0 identical, 3 a difference, 2 an error.
"""
import argparse
import os
import shlex
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FIELDS = ("hash", "lvl", "lt", "rnd", "p", "hp", "cr", "gui", "ft")


def die(msg):
    print(f"replay.py: {msg}", file=sys.stderr)
    sys.exit(2)


def game_path(p, linux):
    p = str(Path(p).resolve())
    return p if linux else "Z:" + p.replace("/", "\\")


def pg(args, *cmd, env=None, capture=False):
    full = [args.playgame] + (["--linux"] if args.linux else []) + list(cmd)
    r = subprocess.run(full, env=env, text=True, capture_output=capture)
    if capture:
        return r.returncode, r.stdout + r.stderr
    return r.returncode


def start(args, env):
    cmd = ["start", "--wait"]
    if args.exe:
        cmd += ["--exe", args.exe]
    if args.timeout:
        cmd += ["--timeout", str(args.timeout)]
    rc = pg(args, *cmd, env=env)
    if rc != 0:
        die(f"playgame start failed ({rc})")


def running(args):
    _, out = pg(args, "status", capture=True)
    return out.startswith("running") or out.startswith("starting")


def wait_exit(args, limit):
    end = time.time() + limit
    while time.time() < end:
        pg(args, "wait", "30", capture=True)
        if not running(args):
            return True
    return False


def read_lines(path):
    """F lines: {frame: (line, fields)}, and the order of frames; plus the # lines."""
    frames, notes = {}, []
    with open(path, errors="replace") as f:
        for line in f:
            line = line.rstrip("\n")
            if line.startswith("#"):
                notes.append(line)
            if not line.startswith("F "):
                continue
            parts = line.split()
            if len(parts) < 3:
                continue
            fields = {"hash": parts[2]}
            for kv in parts[3:]:
                k, _, v = kv.partition("=")
                fields[k] = v
            frames[int(parts[1])] = (line, fields)
    return frames, notes


def compare(a, b, quiet=False):
    fa, _ = read_lines(a)
    fb, _ = read_lines(b)
    common = sorted(set(fa) & set(fb))
    if not common:
        print(f"no common frames ({len(fa)} in {a}, {len(fb)} in {b})")
        return 2
    for n in common:
        if fa[n][0] != fb[n][0]:
            diff = [k for k in FIELDS[1:] if fa[n][1].get(k) != fb[n][1].get(k)]
            print(f"DIFFER at frame {n} of {len(common)} common frames: {', '.join(diff) or 'hash'}")
            for k in diff:
                print(f"  {k}: {fa[n][1].get(k)}  vs  {fb[n][1].get(k)}")
            print(f"  A {fa[n][0]}\n  B {fb[n][0]}")
            if n - 1 in fa:
                print(f"  frame {n - 1} (same in both): {fa[n - 1][0]}")
            return 3
    extra = ""
    if len(fa) != len(fb):
        extra = f" ({len(fa)} frames in A, {len(fb)} in B)"
    print(f"IDENTICAL: {len(common)} frames, every state line the same{extra}")
    return 0


def cmd_record(args):
    out = Path(args.out).resolve()
    out.parent.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, BH_REPLAY_RECORD=game_path(out, args.linux), BH_REPLAY_STEP=str(args.step))
    env.pop("BH_REPLAY_PLAY", None)
    if args.end:
        env["BH_REPLAY_END"] = str(args.end)
    if args.log:
        env["BH_REPLAY_LOG"] = game_path(args.log, args.linux)
    start(args, env)
    print(f"recording into {out}")
    if not args.route and args.end:
        wait_exit(args, 3600)
        pg(args, "stop", capture=True)
    elif not args.route:
        print("drive the game with tools/playgame" + (" --linux" if args.linux else "") +
              "; `tools/playgame" + (" --linux" if args.linux else "") + " stop` ends the recording")
        return 0
    if not args.route:
        frames, _ = read_lines(out)
        print(f"recorded {len(frames)} frames into {out}")
        return 0
    for raw in Path(args.route).read_text().splitlines():
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        if not running(args):
            print(f"the game is gone before: {line}")
            break
        print(f"> {line}", flush=True)
        pg(args, *shlex.split(line))
    if args.end:
        wait_exit(args, 600)
    pg(args, "stop")
    frames, _ = read_lines(out)
    print(f"recorded {len(frames)} frames into {out}")
    return 0


def cmd_play(args):
    rec = Path(args.rec).resolve()
    if not rec.exists():
        die(f"no recording {rec}")
    log = Path(args.log).resolve() if args.log else rec.with_suffix(".replay.log")
    log.unlink(missing_ok=True)
    env = dict(os.environ, BH_REPLAY_PLAY=game_path(rec, args.linux), BH_REPLAY_LOG=game_path(log, args.linux),
               BH_REPLAY_AFTER=str(args.after))
    env.pop("BH_REPLAY_RECORD", None)
    t0 = time.time()
    start(args, env)
    if not wait_exit(args, args.limit):
        print(f"the replay hasn't ended after {args.limit} s: stopping it")
        pg(args, "stop")
    else:
        pg(args, "stop", capture=True)
    print(f"replay took {time.time() - t0:.0f} s; log {log}")
    if not log.exists():
        die("the game wrote no log")
    _, notes = read_lines(log)
    for n in notes:
        print(n)
    result = [n for n in notes if "RESULT" in n]
    rc = compare(rec, log)
    if not result:
        print("no RESULT line: the game didn't reach the recording's end")
        return 2 if rc == 0 else rc
    return rc


def main():
    ap = argparse.ArgumentParser(prog="tools/replay.py", description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    common = argparse.ArgumentParser(add_help=False)
    common.add_argument("--linux", action="store_true", help="the native Linux build's session")
    common.add_argument("--exe", help="the exe (playgame's default otherwise)")
    common.add_argument("--playgame", default=str(ROOT / "tools" / "playgame"), help="tools/playgame to use")
    common.add_argument("--timeout", type=float, default=40, help="minutes before playgame ends the session")
    p = sub.add_parser("record", parents=[common])
    p.add_argument("--step", type=int, default=30, help="the fixed step: 1/HZ seconds a frame")
    p.add_argument("--end", type=int, default=0, help="end the recording (and the game) after frame N")
    p.add_argument("--route", help="playgame commands to run, one a line")
    p.add_argument("--log", help="also write the state lines to LOG")
    p.add_argument("out")
    p = sub.add_parser("play", parents=[common])
    p.add_argument("--log", help="the replay's state lines (default REC with .replay.log)")
    p.add_argument("--after", type=int, default=30, help="frames to go on after the first difference (-1: all)")
    p.add_argument("--limit", type=float, default=1800, help="seconds to wait for the replay to end")
    p.add_argument("rec")
    p = sub.add_parser("compare")
    p.add_argument("a")
    p.add_argument("b")
    args = ap.parse_args()
    if args.cmd == "compare":
        sys.exit(compare(args.a, args.b))
    sys.exit(cmd_record(args) if args.cmd == "record" else cmd_play(args))


if __name__ == "__main__":
    main()
