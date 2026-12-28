#!/usr/bin/env python3
"""The integrator's checks after main moves up to staging (CONTRIBUTING.md, "Merging").

  tools/verify_merge.py save         in the main tree, before `git merge --ff-only staging`: keep
                                     build/Bionicle.exe as the pre-merge exe (in --dir)
  tools/verify_merge.py [run]        after it: rebuild and check, each step logged in --dir:
      msvc       tools/build.py in this tree, then the new build/Bionicle.exe against the pre-merge exe:
                 .text and .data must be byte-identical (tools/seccmp.py; only the debug directory's
                 timestamp may differ) unless --msvc-changes (a merge that changes decompiled code on purpose)
      linux      cmake (if build-linux/ is not configured yet) and ninja -C build-linux
      syntax64   tools/syntax64.py --check (the 64-bit ratchet)
      scan64     tools/scan64.py --check (the raw-offset ratchet, docs/64bit.md 5)
      smoke      tools/smoke_linux.py --wait on the new Linux build (about 10 minutes; the Linux game lock,
                 queued) unless --no-smoke
      title64    where build-linux64 is configured (the x86_64 build, docs/64bit.md): ninja -C build-linux64, then
                 tools/title_linux.py --wait on build-linux64/bionicle, the title drawn and not black (about 15 s
                 once built; the Linux game lock, queued) unless --no-title64; skipped, with a line saying so,
                 where it isn't
      replays    each reference replay, tests/replays/*.bhr.xz, on the new Linux build (tools/replay.py play
                 --linux --run: one `playgame run --linux` each, on a private Xvfb, with no Linux lock, so the
                 check doesn't queue behind a tester's Linux session; their files in --dir's replays/; 10 to 30
                 minutes for the three): each must be IDENTICAL (tests/replays/README.md), unless --no-replays

  --dir DIR         the pre-merge exe and the logs (default build/scratch/verify)
  --msvc-changes    report the MSVC exe's differences without failing on them
  --no-smoke        skip tools/smoke_linux.py
  --no-replays      skip the reference replays
  --no-title64      skip the x86_64 title check
  -j N              build jobs (default 2)

Run it in the dev shell, in the tree whose build/ the merge should leave as it was (the main tree). The
smoke run, the title check and the replays need BH_PLAY_DIR and PLAYGAME_OWNER set as for any game run. Exit
status: 0 every step passed, 1 a check failed, 2 a step could not run.
"""
import argparse
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

import softgpu  # noqa: E402  software rendering only, for every program this tool starts
softgpu.apply()

ROOT = Path(__file__).resolve().parent.parent


def rel(p):
    return p.relative_to(ROOT) if p.is_relative_to(ROOT) else p


def step(label, cmd, log, env=None):
    t0 = time.time()
    with open(log, "w") as f:
        r = subprocess.run(cmd, cwd=ROOT, stdout=f, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, env=env)
    print(f"{label:9} exit {r.returncode} ({time.time() - t0:.0f} s; {rel(log)})", flush=True)
    return r.returncode


def tail(log, n):
    return log.read_text(errors="replace").splitlines()[-n:]


def replays(out, failed, broken):
    """The reference replays on the new Linux build: tools/replay.py play must say IDENTICAL for each. Each is one
    `playgame run --linux` (replay.py's --run, replay5): no session and no Linux lock, so the merge check doesn't
    wait behind a tester's session; the runs' files go in OUT/replays/run."""
    recs = sorted((ROOT / "tests" / "replays").glob("*.bhr.xz"))
    if not recs:
        print("replays   skipped: no tests/replays/*.bhr.xz")
        broken.append("replays (none in tests/replays)")
        return
    if not os.environ.get("PLAYGAME_OWNER") or not os.environ.get("BH_PLAY_DIR"):
        print("replays   skipped: set PLAYGAME_OWNER and BH_PLAY_DIR for the Linux session")
        broken.append("replays (no PLAYGAME_OWNER/BH_PLAY_DIR)")
        return
    env = {k: v for k, v in os.environ.items() if k not in ("DISPLAY", "WAYLAND_DISPLAY")}
    work = out / "replays"
    for rec in recs:
        name = rec.name.removesuffix(".bhr.xz")
        log = out / f"replay-{name}.log"
        rc = step(f"replay {name}", [sys.executable, "tools/replay.py", "play", "--linux", "--run", "--exe",
                                     "build-linux/bionicle", "--work", str(work), str(rec)], log, env=env)
        text = log.read_text(errors="replace").splitlines()
        result = [line for line in text if line.startswith(("# RESULT", "IDENTICAL", "DIFFER", "debug lines", "no RESULT"))]
        print("\n".join(f"  {line}" for line in (result or text[-3:])))
        if rc == 0 and any(line.startswith("IDENTICAL") for line in text):
            continue
        if rc == 3 or rc == 0:
            failed.append(f"the replay of {rec.name} (not IDENTICAL)")
        elif any(line.startswith("no RESULT") for line in text):
            failed.append(f"the replay of {rec.name} (the game did not reach the recording's end)")
        else:
            broken.append(f"the replay of {rec.name} (exit {rc})")


def title64(out, jobs, failed, broken):
    """The x86_64 build's title (docs/64bit.md 5, step 11): where build-linux64 is configured, build it and run
    tools/title_linux.py on it (the title drawn, not black); else a line saying it was skipped."""
    lin64 = ROOT / "build-linux64"
    if not (lin64 / "build.ninja").exists():
        print("title64   skipped: build-linux64 is not configured (cmake -S . -B build-linux64 -G Ninja --toolchain "
              "cmake/clang-linux-x86_64.cmake -DBH_TRY_X86_64=ON)")
        return
    if step("linux64", ["ninja", "-C", "build-linux64", f"-j{jobs}"], out / "linux64-build.log"):
        print("\n".join(tail(out / "linux64-build.log", 10)))
        failed.append("the x86_64 build (build-linux64)")
        return
    if not os.environ.get("PLAYGAME_OWNER") or not os.environ.get("BH_PLAY_DIR"):
        print("title64   skipped: set PLAYGAME_OWNER and BH_PLAY_DIR for the Linux session")
        broken.append("title64 (no PLAYGAME_OWNER/BH_PLAY_DIR)")
        return
    env = {k: v for k, v in os.environ.items() if k not in ("DISPLAY", "WAYLAND_DISPLAY")}
    rc = step("title64", [sys.executable, "tools/title_linux.py", "--exe", "build-linux64/bionicle", "--out",
                          str(out / "title-linux64"), "--wait"], out / "title-linux64.log", env=env)
    print("\n".join(f"  {line}" for line in tail(out / "title-linux64.log", 6) if not line.startswith("output in")))
    if rc == 1:
        failed.append("the x86_64 title (tools/title_linux.py)")
    elif rc:
        broken.append(f"tools/title_linux.py (exit {rc})")


def main():
    ap = argparse.ArgumentParser(prog="tools/verify_merge.py", description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("cmd", nargs="?", default="run", choices=("run", "save"))
    ap.add_argument("--dir", default=str(ROOT / "build" / "scratch" / "verify"))
    ap.add_argument("--msvc-changes", action="store_true", help="don't fail on a changed MSVC exe")
    ap.add_argument("--no-smoke", action="store_true", help="skip tools/smoke_linux.py")
    ap.add_argument("--no-replays", action="store_true", help="skip the reference replays (tests/replays)")
    ap.add_argument("--no-title64", action="store_true", help="skip the x86_64 title check (tools/title_linux.py)")
    ap.add_argument("-j", "--jobs", type=int, default=2)
    args = ap.parse_args()
    out = Path(args.dir).resolve()
    out.mkdir(parents=True, exist_ok=True)
    os.chdir(ROOT)
    exe, pre = ROOT / "build" / "Bionicle.exe", out / "Bionicle.pre.exe"
    if args.cmd == "save":
        if not exe.exists():
            print("verify_merge.py: no build/Bionicle.exe to save (tools/build.py first)", file=sys.stderr)
            return 2
        shutil.copy2(exe, pre)
        print(f"saved {rel(pre)}")
        return 0
    if not pre.exists():
        print(f"verify_merge.py: no pre-merge exe {rel(pre)}: `tools/verify_merge.py save` before the merge",
              file=sys.stderr)
        return 2
    py = sys.executable
    failed, broken = [], []
    if step("msvc", [py, "tools/build.py"], out / "msvc-build.log"):
        print("\n".join(tail(out / "msvc-build.log", 10)))
        broken.append("tools/build.py")
    else:
        rc = step("seccmp", [py, "tools/seccmp.py", "--only", ".text,.data", str(pre), str(exe)], out / "seccmp.log")
        for line in (out / "seccmp.log").read_text(errors="replace").splitlines():
            print(f"  {line}")
        if rc == 1 and not args.msvc_changes:
            failed.append("the MSVC exe's .text or .data changed (--msvc-changes if the merge meant to)")
        elif rc == 2:
            broken.append("tools/seccmp.py")
    lin = ROOT / "build-linux"
    ok_linux = True
    if not (lin / "build.ninja").exists():
        if step("cmake", ["cmake", "-S", ".", "-B", "build-linux", "-G", "Ninja", "--toolchain",
                          "cmake/clang-linux-i686.cmake"], out / "linux-cmake.log"):
            print("\n".join(tail(out / "linux-cmake.log", 10)))
            broken.append("cmake for build-linux")
            ok_linux = False
    if ok_linux and step("linux", ["ninja", "-C", "build-linux", f"-j{args.jobs}"], out / "linux-build.log"):
        print("\n".join(tail(out / "linux-build.log", 10)))
        failed.append("the Linux build")
        ok_linux = False
    if step("syntax64", [py, "tools/syntax64.py", "--check", "-j", str(args.jobs)], out / "syntax64.log"):
        print("\n".join(f"  {line}" for line in tail(out / "syntax64.log", 4)))
        failed.append("the 64-bit ratchet")
    if step("scan64", [py, "tools/scan64.py", "--check"], out / "scan64.log"):
        print("\n".join(f"  {line}" for line in tail(out / "scan64.log", 4)))
        failed.append("the raw-offset ratchet")
    if ok_linux and not args.no_smoke:
        if not os.environ.get("PLAYGAME_OWNER") or not os.environ.get("BH_PLAY_DIR"):
            print("smoke     skipped: set PLAYGAME_OWNER and BH_PLAY_DIR for the Linux session")
            broken.append("smoke (no PLAYGAME_OWNER/BH_PLAY_DIR)")
        else:
            env = {k: v for k, v in os.environ.items() if k not in ("DISPLAY", "WAYLAND_DISPLAY")}
            rc = step("smoke", [py, "tools/smoke_linux.py", "--exe", "build-linux/bionicle", "--out",
                                str(out / "smoke-linux"), "--wait"], out / "smoke-linux.log", env=env)
            print("\n".join(f"  {line}" for line in tail(out / "smoke-linux.log", 3)))
            if rc:
                failed.append("tools/smoke_linux.py")
    if not args.no_title64:
        title64(out, args.jobs, failed, broken)
    if ok_linux and not args.no_replays:
        replays(out, failed, broken)
    if failed or broken:
        print("VERIFY FAIL: " + "; ".join(failed + [f"could not run {b}" for b in broken]))
        return 1 if failed else 2
    print("VERIFY PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
