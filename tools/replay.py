#!/usr/bin/env python3
"""tools/replay.py: record a session, replay it, and compare the state lines (docs/replay.md).

The harness is in the port builds (port/replay): BH_REPLAY_RECORD=FILE records the keyboard, the mouse and the pads
(XInput and DirectInput, since version 2: drive them with `tools/playgame --linux pad`) as the game reads them and
one state line a frame, at a fixed step; BH_REPLAY_PLAY=FILE feeds a recording back and compares each frame's
state line with the recording's. This drives it through tools/playgame:

  tools/replay.py record [--linux] [--exe EXE] [--step HZ] [--end N] [--route FILE] [--run] OUT
      Starts a playgame session that records into OUT. With --route, runs FILE's lines as playgame commands
      (`keys "Return wait:2"`, `hold "Up" 3`, `shot NAME`, `wait 5`, `mouse rel 40 0 5`; # comments), then
      stops the session; without it, drive the game yourself with tools/playgame and `tools/playgame stop`.
      With --linux --run (and --route, or --end), one `playgame run --linux --route FILE` instead of a session: no
      lock, the route's shots in WORK/run/, the run stopped after the route's last line.
  tools/replay.py play [--linux] [--exe EXE] [--log LOG] [--after N] REC
      Replays REC in a playgame session, waits for the game to exit at the recording's end (or after the first
      difference and N more frames), and reports the first frame whose state line differs from the recording's.
  tools/replay.py compare A B
      Compares the F lines of two recordings or logs (two replays, or two builds): the first frame where they
      differ, and the fields that differ there; and BH_REPLAY_DEBUG's "# dbg" lines when both have them.
  tools/replay.py refresh [--linux] [--exe EXE] REC OUT
      Replays REC to its end on the current build and writes OUT: REC's header and inputs, with each frame's
      state line taken from the replay. For a reference recording whose stored state lines are older than a
      deliberate change to the game's behaviour (tests/replays/README.md); check the change first.
  tools/replay.py test-plugins [--linux] [--exe EXE] --plugins DIR [--out DIR] [--base LOG] REC
      The plugin test (docs/plugins.md 7.4): replays REC, which must reach damage, on a BH_PLUGINS=ON exe twice,
      without plugins (BH_NO_PLUGINS=1; or --base, such a replay's log) and with DIR's (sdk/stage.sh TARGET DIR
      halve-damage event-logger), and checks plugins.log (both plugins loaded, level_start and level_exit,
      creatures spawned, the player's hits halved with the carry, the shutdown's totals) and that the state lines
      differ only in the player's health, which is never lower with the plugins, and only after the first hit,
      with the same rand() state (BH_REPLAY_DEBUG's crand; the replays set BH_REPLAY_DEBUG=1 unless it is set).
      If DIR also has test-api (sdk/stage.sh TARGET DIR test-api; and gui-demo gui-mod, optional), a third
      replay runs it with event-logger (and those two) and checks its "ok:" lines (stale creature and
      shootable handles, text, level things), no "FAIL:", the cancelling filter (the player's first hit
      without plugins takes no health with it), its deliberate panic disabling only it (the replay reaches its
      end, event-logger logs on), and gui-demo's action called by gui-mod's script.
      Each replay gets its own copy of the plugins it loads (OUT/pass2, OUT/pass3), with its plugins.log.
      Fails (status 3) on any difference.

Without --linux the session is the Wine one (the clang-cl exe: --exe build-clang/Bionicle.exe), under the game
lock (always --wait); paths go to the game as Z:\\... names. With --linux, set BH_PLAY_DIR to a folder of your own.
Exit status of play and compare: 0 identical, 3 a difference, 2 an error.

A recording's header notes what of the user folder changes play: its Mappings.dat (replay4) and nuconfig.txt's
mouse, widescreen and texture settings (replay6). record prints the notes (a warning for a Mappings.dat); a replay
warns in its # lines, which play prints, where this machine's differ, and goes on. While recording or replaying, the
game's writes of both files go to the null device (docs/replay.md, "Pads" and "nuconfig.txt").

A recording (REC, A, B) may be xz-compressed (NAME.bhr.xz, as tests/replays/ keeps them): play, refresh and
test-plugins unpack it into --work (default build/scratch/replay/ of this tree) for the game, and put their
logs there too unless --log or --out says otherwise; compare reads it directly. OUT ending in .xz is written
compressed (xz -9).
"""
import argparse
import lzma
import os
import re
import shlex
import shutil
import struct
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


def open_text(path):
    """A recording or log, xz-compressed (.xz) or not."""
    if str(path).endswith(".xz"):
        return lzma.open(path, "rt", errors="replace")
    return open(path, errors="replace")


def rec_stem(rec):
    """hub1 for hub1.bhr, hub1.bhr.xz."""
    name = rec.name[:-3] if rec.name.endswith(".xz") else rec.name
    return name[:-4] if name.endswith(".bhr") else Path(name).stem


def plain_recording(rec, work):
    """A file the game can read: REC itself, or REC.xz unpacked into WORK."""
    if not rec.name.endswith(".xz"):
        return rec
    work.mkdir(parents=True, exist_ok=True)
    out = work / rec.name[:-3]
    with lzma.open(rec) as f, open(out, "wb") as g:
        shutil.copyfileobj(f, g)
    return out


def read_lines(path):
    """F lines: {frame: (line, fields)}, and the order of frames; plus the # lines."""
    frames, notes = {}, []
    with open_text(path) as f:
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


def read_debug(path):
    """BH_REPLAY_DEBUG's lines: {frame: {field: value}} ("# dbg N: k=v ...")."""
    out = {}
    with open_text(path) as f:
        for line in f:
            if not line.startswith("# dbg "):
                continue
            head, _, rest = line.rstrip("\n").partition(": ")
            fields = {}
            for kv in rest.split():
                k, _, v = kv.partition("=")
                fields[k] = v
            out[int(head.split()[2])] = fields
    return out


def compare_debug(a, b):
    da, db = read_debug(a), read_debug(b)
    common = sorted(set(da) & set(db))
    if not common:
        return 0
    for n in common:
        # Only the fields both have (a log from an older build has fewer); ability targets (a<i>) as they come.
        keys = sorted(k for k in set(da[n]) | set(db[n]) if k in da[n] and k in db[n] or k.startswith("a")
                      and k[1:].isdigit())
        diff = [k for k in keys if da[n].get(k) != db[n].get(k)]
        if diff:
            print(f"debug lines DIFFER at frame {n} of {len(common)} common: {', '.join(diff)}")
            for k in diff:
                print(f"  {k}: {da[n].get(k)}  vs  {db[n].get(k)}")
            return 3
    print(f"debug lines IDENTICAL: {len(common)} frames")
    return 0


def compare(a, b, quiet=False):
    fa, _ = read_lines(a)
    fb, _ = read_lines(b)
    common = sorted(set(fa) & set(fb))
    if not common:
        print(f"no common frames ({len(fa)} in {a}, {len(fb)} in {b})")
        return 2
    rc_debug = compare_debug(a, b)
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
    return rc_debug


def header_note(rec, key):
    """A note in the recording's header: "mappings" (replay4: the user folder's Mappings.dat, "none" or "N bytes fnv1a
    H"), "nuconfig" (replay6: nuconfig.txt's settings that change play, "NAME=V ..."); None if it has none (made before
    the note)."""
    with open_text(rec) as f:
        for line in f:
            line = line.rstrip("\r\n")
            if line == "start":
                break
            if line.startswith(key + " "):
                return line[len(key) + 1:]
    return None


def say_notes(rec):
    """After a recording: its header's notes, and a warning for a Mappings.dat (custom bindings)."""
    if not Path(rec).exists():
        return
    note = header_note(rec, "mappings")
    if note and note != "none":
        print(f"warning: {rec} was recorded with a Mappings.dat in the user folder ({note}): custom controller "
              "bindings; a replay needs the same file (docs/replay.md, \"Pads\")")
    note = header_note(rec, "nuconfig")
    if note:
        print(f"noted: nuconfig.txt's settings that change play, {note} (a replay warns where its machine's differ)")


def cmd_record(args):
    out = Path(args.out).resolve()
    out.parent.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, BH_REPLAY_RECORD=game_path(out, args.linux), BH_REPLAY_STEP=str(args.step))
    env.pop("BH_REPLAY_PLAY", None)
    if args.end:
        env["BH_REPLAY_END"] = str(args.end)
    if args.log:
        env["BH_REPLAY_LOG"] = game_path(args.log, args.linux)
    if args.run:
        # One `playgame run --linux --route FILE` (replay4): no session and no lock; the route drives the run, which
        # ends after its last line (or with BH_REPLAY_END), so a route that should let the game end itself ends with a
        # long `wait`.
        if not args.linux:
            die("--run is for the Linux build (--linux)")
        if not args.route and not args.end:
            die("record --run needs --route FILE or --end N: nothing else would drive or end the run")
        work = Path(args.work) / "run"
        cmd = ["run", "--timeout", str(int(args.timeout * 60)), "--out", str(work)] + \
            (["--route", str(Path(args.route).resolve())] if args.route else []) + (["--exe", args.exe] if args.exe else [])
        print(f"recording into {out} (playgame run --linux, folder {work})", flush=True)
        rc = pg(args, *cmd, env=env)
        frames, _ = read_lines(out) if out.exists() else ({}, [])
        print(f"recorded {len(frames)} frames into {out} (playgame run: status {rc})")
        say_notes(out)
        return 0 if rc == 0 and frames else 2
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
        say_notes(out)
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
    say_notes(out)
    return 0


def replay(args, rec, log, extra=None, drop=()):
    """Replays REC in a playgame session into LOG; returns the log's # lines."""
    log.unlink(missing_ok=True)
    env = dict(os.environ, BH_REPLAY_PLAY=game_path(rec, args.linux), BH_REPLAY_LOG=game_path(log, args.linux),
               BH_REPLAY_AFTER=str(args.after))
    env.pop("BH_REPLAY_RECORD", None)
    for k in drop:
        env.pop(k, None)
    env.update(extra or {})
    t0 = time.time()
    if args.linux and getattr(args, "run", False):
        # One `playgame run --linux`: no session and no lock, so it may run beside another Linux session.
        out = Path(args.work) / "run"
        cmd = ["run", "--timeout", str(int(args.limit)), "--out", str(out)] + (["--exe", args.exe] if args.exe else [])
        rc, text = pg(args, *cmd, env=env, capture=True)
        (Path(args.work) / "run.log").write_text(text)
        print(f"replay took {time.time() - t0:.0f} s (playgame run: status {rc}); log {log}")
        if not log.exists():
            die(f"the game wrote no log (playgame run's output: {Path(args.work) / 'run.log'})")
        return read_lines(log)[1]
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
    return notes


def cmd_play(args):
    rec = Path(args.rec).resolve()
    if not rec.exists():
        die(f"no recording {rec}")
    work = Path(args.work).resolve()
    if args.log:
        log = Path(args.log).resolve()
    elif rec.name.endswith(".xz"):
        log = work / f"{rec_stem(rec)}.replay.log"
    else:
        log = rec.with_suffix(".replay.log")
    notes = replay(args, plain_recording(rec, work), log)
    for n in notes:
        print(n)
    result = [n for n in notes if "RESULT" in n]
    rc = compare(rec, log)
    if not result:
        print("no RESULT line: the game didn't reach the recording's end")
        return 2 if rc == 0 else rc
    return rc


HIT = re.compile(r"\[halve-damage\] info: player hit (\d+): damage (-?\d+) -> (-?\d+)")
PERCENT = re.compile(r"\[halve-damage\] info: the player takes (\d+)% of each hit")
SHUTDOWN = re.compile(r"\[halve-damage\] info: shut down: (\d+) hits on the player, damage (-?\d+) -> (-?\d+)")
EVENT = re.compile(r"\[event-logger\] info: frame (\d+): (\S+)")


def check_plugins_log(text, problems):
    """plugins.log of a run with halve-damage and event-logger: what each plugin logged, checked."""
    for pid in ("event-logger", "halve-damage"):
        if f"host: loaded {pid} " not in text:
            problems.append(f"plugins.log: {pid} wasn't loaded")
    for line in text.splitlines():
        if line.startswith("host: disabled "):
            problems.append(f"plugins.log: {line}")
    events = {}
    for m in EVENT.finditer(text):
        events[m.group(2)] = events.get(m.group(2), 0) + 1
    for ev in ("level_start", "level_exit", "creature_spawned", "damage_applied"):
        if not events.get(ev):
            problems.append(f"plugins.log: event-logger logged no {ev}")
    m = PERCENT.search(text)
    percent = int(m.group(1)) if m else 50
    carry = hits = asked = taken = 0
    for line in text.splitlines():
        if line.startswith("[halve-damage] info: level "):
            carry = 0
            continue
        m = HIT.match(line)
        if not m:
            continue
        n, a, b = int(m.group(1)), int(m.group(2)), int(m.group(3))
        hits += 1
        total = a * percent + carry
        want, carry = total // 100, total % 100
        if n != hits or b != want:
            problems.append(f"plugins.log: hit {n} (the {hits}th): damage {a} -> {b}, expected -> {want}")
        asked += a
        taken += b
    if hits == 0:
        problems.append("plugins.log: halve-damage saw no hit on the player (the recording must reach damage)")
    m = SHUTDOWN.search(text)
    if m and (int(m.group(1)), int(m.group(2)), int(m.group(3))) != (hits, asked, taken):
        problems.append(f"plugins.log: shutdown says {m.group(0)}; the hits add up to {hits}, {asked} -> {taken}")
    summary = (f"{hits} hits on the player, damage {asked} -> {taken} ({percent}%); events: " +
               ", ".join(f"{k} {v}" for k, v in sorted(events.items())))
    return summary


def hp_value(field):
    return struct.unpack("<f", struct.pack("<I", int(field, 16)))[0]


def check_states(base, withp, problems):
    """Every F line the same but the player's health (and the hash): that higher or equal with the plugins, and
    only once the player has been hit; the C library's rand() state (BH_REPLAY_DEBUG's crand) the same too."""
    fa, _ = read_lines(base)
    fb, _ = read_lines(withp)
    if sorted(fa) != sorted(fb):
        problems.append(f"state lines: {len(fa)} frames without the plugins, {len(fb)} with them")
    common = sorted(set(fa) & set(fb))
    first_hit = None
    prev = None
    hp_frames = 0
    for n in common:
        a, b = fa[n][1], fb[n][1]
        # The first hit without the plugins: health going down in a level, the player there in both frames (a
        # level's end makes the player 0, position and health).
        if (first_hit is None and prev is not None and prev.get("lvl") == a.get("lvl") and
                prev.get("p", "").strip("0,") and a.get("p", "").strip("0,") and
                hp_value(a["hp"]) < hp_value(prev["hp"])):
            first_hit = n
        prev = a
        diff = [k for k in FIELDS[1:] if a.get(k) != b.get(k)]
        others = [k for k in diff if k != "hp"]
        if others:
            problems.append(f"state lines differ at frame {n} in " + ", ".join(
                f"{k} ({a.get(k)} vs {b.get(k)})" for k in others))
            break
        if "hp" in diff:
            hp_frames += 1
            if first_hit is None:
                problems.append(f"frame {n}: the player's health differs before the player was hit")
                break
            if hp_value(b["hp"]) < hp_value(a["hp"]):
                problems.append(f"frame {n}: health {hp_value(b['hp'])} with the plugins, {hp_value(a['hp'])} "
                                "without: lower with halved damage")
                break
    da, db = read_debug(base), read_debug(withp)
    both = sorted(n for n in set(da) & set(db) if "crand" in da[n] and "crand" in db[n])
    if not both:
        problems.append("no BH_REPLAY_DEBUG lines with crand in both logs: the rand() state wasn't compared")
    for n in both:
        if da[n].get("crand") != db[n].get("crand"):
            problems.append(f"frame {n}: the C library's rand() state differs (crand {da[n].get('crand')} vs "
                            f"{db[n].get('crand')}): something drew from the game's random numbers")
            break
    return (f"{len(common)} frames; the first hit at frame {first_hit}; health differs on {hp_frames} frames, "
            f"nothing else; the rand() state compared on {len(both)} frames")


TEST_API_OK = re.compile(r"\[test-api\] info: ok: (.*)")


def check_test_api(text, base, log3, problems, with_gui):
    """plugins.log and the replay of the third run (test-api, event-logger, maybe gui-demo and gui-mod)."""
    lines = text.splitlines()
    if not any(l.startswith("host: loaded test-api ") for l in lines):
        problems.append("pass 3: test-api didn't load")
        return "test-api not loaded"
    for l in lines:
        if l.startswith("[test-api] error: FAIL"):
            problems.append(f"pass 3: {l}")
    oks = [m.group(1) for m in map(TEST_API_OK.match, lines) if m]
    for what, pat in (("handles stale after level_exit", "are stale at level_start"),
                      ("a level_exit summary", "level_exit "),
                      ("level things", "shootables")):
        if not any(pat in o for o in oks):
            problems.append(f"pass 3: test-api logged no ok line for {what}")
    exits = [o for o in oks if o.startswith("level_exit ")]
    stale = [int(m.group(1)) for m in (re.search(r": (\d+) creature handles stale after creature_removed", o)
                                        for o in exits) if m]
    drawn = [int(m.group(1)) for m in (re.search(r", (\d+) lines drawn", o) for o in exits) if m]
    if not drawn or max(drawn) == 0:
        problems.append("pass 3: test-api drew no text")
    cancels = sum(1 for l in lines if l.startswith("[test-api] info: cancelled hit "))
    if cancels == 0:
        problems.append("pass 3: test-api cancelled no hit (the recording must reach damage)")
    dis = next((i for i, l in enumerate(lines) if l.startswith("host: disabled test-api: its frame callback "
                                                               "returned -1 (a panic)")), None)
    if dis is None or not any(l.startswith("[test-api] error: panic in frame: the deliberate panic") for l in lines):
        problems.append("pass 3: no deliberate panic of test-api, or the host didn't disable it")
    elif not any(l.startswith("[event-logger] info: frame ") for l in lines[dis + 1:]):
        problems.append("pass 3: event-logger logged nothing after test-api was disabled")
    if any(l.startswith("host: disabled ") and not l.startswith("host: disabled test-api:") for l in lines):
        problems.append("pass 3: another plugin was disabled")
    # The cancel, in the state lines: until the player's first hit the two runs are the same game; at that
    # frame the base loses health and the test-api run doesn't.
    fa, _ = read_lines(base)
    fc, _ = read_lines(log3)
    hit = None
    common = sorted(set(fa) & set(fc))
    for prev, n in zip(common, common[1:]):
        a0, a1 = fa[prev][1], fa[n][1]
        if (a0.get("lvl") == a1.get("lvl") and a0.get("p", "").strip("0,") and a1.get("p", "").strip("0,") and
                hp_value(a1["hp"]) < hp_value(a0["hp"])):
            hit = (prev, n)
            break
    if hit is None:
        problems.append("pass 3: the base run has no hit on the player to compare the cancel with")
    else:
        c0, c1 = fc[hit[0]][1], fc[hit[1]][1]
        if hp_value(c1["hp"]) < hp_value(c0["hp"]):
            problems.append(f"pass 3: the player lost health at frame {hit[1]} with the cancelling filter")
    gui = ""
    if with_gui:
        if not any(l == "host: GUI action gui_demo_opened: gui-demo" for l in lines):
            problems.append("pass 3: gui-demo's GUI action wasn't added to the game's")
        if not any(l.startswith("host: gui-mod's data: ") for l in lines):
            problems.append("pass 3: gui-mod's data wasn't overlaid")
        called = [l for l in lines if l.startswith("[gui-demo] info: gui_demo_opened called by the window ")]
        if not called:
            problems.append("pass 3: gui-mod's script never called gui-demo's action")
        gui = f"; gui-mod's script called gui-demo: {called[0][len('[gui-demo] info: '):] if called else 'no'}"
    return (f"{len(oks)} ok lines, {sum(stale)} creature handles stale after removal, {cancels} hits cancelled, "
            f"the panic {'disabled it' if dis is not None else 'missing'}; the first hit at frame "
            f"{hit[1] if hit else None}{gui}")


def stage_pass(pdir, out, name, ids):
    """A copy of the plugin folders a replay loads, so that each replay loads only those."""
    d = out / name
    shutil.rmtree(d, ignore_errors=True)
    d.mkdir(parents=True)
    for pid in ids:
        shutil.copytree(pdir / pid, d / pid)
    return d


def cmd_refresh(args):
    """REC's header and inputs with the state lines of a replay on this build, into OUT."""
    rec = Path(args.rec).resolve()
    if not rec.exists():
        die(f"no recording {rec}")
    out = Path(args.out).resolve()
    if out == rec:
        die("OUT must not be REC")
    work = Path(args.work).resolve()
    log = Path(args.log).resolve() if args.log else work / f"{rec_stem(rec)}.refresh.log"
    args.after = -1
    notes = replay(args, plain_recording(rec, work), log)
    for n in notes:
        print(n)
    if not any("RESULT end-of-recording" in n for n in notes):
        die(f"the replay didn't reach the recording's end ({log}): nothing written")
    fresh, _ = read_lines(log)
    lines, replaced, missing = [], 0, []
    with open_text(rec) as f:
        for line in f:
            if line.startswith("F "):
                n = int(line.split()[1])
                if n not in fresh:
                    missing.append(n)
                    continue
                if fresh[n][0] != line.rstrip("\n"):
                    replaced += 1
                line = fresh[n][0] + "\n"
            lines.append(line)
    if missing:
        die(f"the replay log has no state line for {len(missing)} of the recording's frames (first {missing[0]}): "
            "nothing written")
    out.parent.mkdir(parents=True, exist_ok=True)
    text = "".join(lines)
    if out.name.endswith(".xz"):
        with lzma.open(out, "wt", preset=9) as f:
            f.write(text)
    else:
        out.write_text(text)
    total = sum(1 for line in lines if line.startswith("F "))
    print(f"wrote {out}: {total} frames, {replaced} state lines changed (inputs and header kept)")
    return 0


def cmd_test_plugins(args):
    rec = Path(args.rec).resolve()
    if not rec.exists():
        die(f"no recording {rec}")
    work = Path(args.work).resolve()
    pdir = Path(args.plugins).resolve()
    for pid in ("halve-damage", "event-logger"):
        if not (pdir / pid / "plugin.toml").exists():
            die(f"no {pid} in {pdir} (sdk/stage.sh TARGET {pdir} halve-damage event-logger)")
    if args.out:
        out = Path(args.out).resolve()
    elif rec.name.endswith(".xz"):
        out = work / f"{rec_stem(rec)}.plugtest"
    else:
        out = rec.parent / f"{rec.stem}.plugtest"
    out.mkdir(parents=True, exist_ok=True)
    rec = plain_recording(rec, work)
    args.after = -1
    problems = []
    # The debug lines carry the C library's rand() state, which check_states compares.
    debug = os.environ.get("BH_REPLAY_DEBUG", "1")
    if args.base:
        base = Path(args.base).resolve()
    else:
        base = out / "base.log"
        print("replay 1: without plugins (BH_NO_PLUGINS=1)", flush=True)
        replay(args, rec, base, {"BH_NO_PLUGINS": "1", "BH_REPLAY_DEBUG": debug}, drop=("BH_PLUGIN_DIR",))
    p2 = stage_pass(pdir, out, "pass2", ("halve-damage", "event-logger"))
    plog = p2 / "plugins.log"
    withp = out / "plugins.replay.log"
    print(f"replay 2: with halve-damage and event-logger ({p2})", flush=True)
    replay(args, rec, withp, {"BH_PLUGIN_DIR": game_path(p2, args.linux), "BH_REPLAY_DEBUG": debug},
           drop=("BH_NO_PLUGINS",))
    logs = [base, withp]
    api = None
    if (pdir / "test-api" / "plugin.toml").exists():
        with_gui = all((pdir / i / "plugin.toml").exists() for i in ("gui-demo", "gui-mod"))
        ids = ("test-api", "event-logger") + (("gui-demo", "gui-mod") if with_gui else ())
        p3 = stage_pass(pdir, out, "pass3", ids)
        log3 = out / "test-api.replay.log"
        print(f"replay 3: with {', '.join(ids)} ({p3})", flush=True)
        replay(args, rec, log3, {"BH_PLUGIN_DIR": game_path(p3, args.linux), "BH_REPLAY_DEBUG": debug},
               drop=("BH_NO_PLUGINS",))
        logs.append(log3)
        t3 = (p3 / "plugins.log").read_text(errors="replace") if (p3 / "plugins.log").exists() else ""
        (out / "test-api.plugins.log").write_text(t3)
        api = check_test_api(t3, base, log3, problems, with_gui)
    for log in logs:
        _, notes = read_lines(log)
        if not any("RESULT end-of-recording" in n for n in notes):
            problems.append(f"{log}: the replay didn't reach the recording's end")
    if not plog.exists():
        problems.append(f"no {plog}: no plugin was loaded")
        text = ""
    else:
        text = plog.read_text(errors="replace")
        (out / "plugins.log").write_text(text)
    summary = check_plugins_log(text, problems)
    states = check_states(base, withp, problems)
    print(f"plugins.log: {summary}")
    print(f"state lines: {states}")
    if api is not None:
        print(f"test-api: {api}")
    for p in problems:
        print(f"FAIL: {p}")
    print(f"TEST-PLUGINS {'PASS' if not problems else 'FAIL'} ({out})")
    return 0 if not problems else 3


def main():
    ap = argparse.ArgumentParser(prog="tools/replay.py", description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    common = argparse.ArgumentParser(add_help=False)
    common.add_argument("--linux", action="store_true", help="the native Linux build's session")
    common.add_argument("--exe", help="the exe (playgame's default otherwise)")
    common.add_argument("--playgame", default=str(ROOT / "tools" / "playgame"), help="tools/playgame to use")
    common.add_argument("--timeout", type=float, default=40, help="minutes before playgame ends the session")
    common.add_argument("--run", action="store_true", help="with --linux: one `playgame run --linux` for each replay "
                        "(or the recording: record --run --route FILE) instead of a session (no lock: it may run "
                        "beside another Linux session)")
    common.add_argument("--work", default=str(ROOT / "build" / "scratch" / "replay"),
                        help="where a .xz recording is unpacked, and its logs go (default build/scratch/replay)")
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
    p = sub.add_parser("refresh", parents=[common])
    p.add_argument("--log", help="the replay's state lines (default WORK/NAME.refresh.log)")
    p.add_argument("--limit", type=float, default=1800, help="seconds to wait for the replay to end")
    p.add_argument("rec")
    p.add_argument("out", help="the refreshed recording (.xz: compressed)")
    p = sub.add_parser("test-plugins", parents=[common])
    p.add_argument("--plugins", required=True, help="the staged plugins (sdk/stage.sh TARGET DIR halve-damage "
                   "event-logger [test-api gui-demo gui-mod]); each replay loads a copy in OUT/pass2, OUT/pass3")
    p.add_argument("--out", help="the logs (default REC's folder, REC.plugtest)")
    p.add_argument("--base", help="a replay log of REC without plugins, on the same exe (skips that replay)")
    p.add_argument("--limit", type=float, default=1800, help="seconds to wait for each replay to end")
    p.add_argument("rec")
    args = ap.parse_args()
    if args.cmd == "compare":
        sys.exit(compare(args.a, args.b))
    if args.cmd == "test-plugins":
        sys.exit(cmd_test_plugins(args))
    if args.cmd == "refresh":
        sys.exit(cmd_refresh(args))
    sys.exit(cmd_record(args) if args.cmd == "record" else cmd_play(args))


if __name__ == "__main__":
    main()
