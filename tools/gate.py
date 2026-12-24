#!/usr/bin/env python3
"""The MSVC gate, as every unit runs it before handing back (CONTRIBUTING.md, "The gate").

  tools/gate.py save                 before you change anything: keep build/report.json and build/Bionicle.exe
                                     as the baseline (in --dir, default build/scratch/gate/)
  tools/gate.py [check] [options]    tools/build.py, reccmp into build/report.json, tools/regress.py against the
                                     baseline; with --same-exe also the exe's .text and .data against the saved
                                     exe (tools/seccmp.py), with --syntax64 the 64-bit ratchet

  --before REPORT   the baseline report (default: the saved one, else build/report.base.json, which
                    tools/workspace.py create writes)
  --no-build        reuse build/ as it is (after a build you ran yourself)
  --same-exe        the change must leave the MSVC exe's code and data byte-identical (port code, seams
                    that are empty under MSVC): .text and .data against the saved exe
  --syntax64        also tools/syntax64.py --check (the merge gate runs it after reccmp)
  --dir DIR         where the baseline and the logs go (default build/scratch/gate)

Each step's output goes to a log in DIR; the summary prints regress's changes (lines starting <, -, ! and
the exact count). Exit status: 0 the gate passes, 1 it fails, 2 a step could not run. Run it in the dev
shell (tools/build.py compiles under Wine). BH_ALLOW_DROP is passed to regress as always.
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
BUILD = ROOT / "build"


def rel(p):
    return p.relative_to(ROOT) if p.is_relative_to(ROOT) else p


def step(label, cmd, log, stdin_null=False):
    t0 = time.time()
    with open(log, "w") as f:
        r = subprocess.run(cmd, cwd=ROOT, stdout=f, stderr=subprocess.STDOUT,
                           stdin=subprocess.DEVNULL if stdin_null else None)
    print(f"{label:9} exit {r.returncode} ({time.time() - t0:.0f} s; {rel(log)})", flush=True)
    return r.returncode


def tail(log, n):
    lines = log.read_text(errors="replace").splitlines()
    return lines[-n:]


def cmd_save(args, out):
    out.mkdir(parents=True, exist_ok=True)
    rep, exe = BUILD / "report.json", BUILD / "Bionicle.exe"
    if not rep.exists() or not exe.exists():
        print("gate.py: build/report.json or build/Bionicle.exe missing: build and run reccmp first "
              "(tools/gate.py check --before build/report.base.json)", file=sys.stderr)
        return 2
    shutil.copy2(rep, out / "report.before.json")
    shutil.copy2(exe, out / "Bionicle.before.exe")
    print(f"saved {rel(out / 'report.before.json')} and {rel(out / 'Bionicle.before.exe')}")
    return 0


def cmd_check(args, out):
    out.mkdir(parents=True, exist_ok=True)
    if args.before:
        before = Path(args.before).resolve()
    elif (out / "report.before.json").exists():
        before = out / "report.before.json"
    else:
        before = BUILD / "report.base.json"
    if not before.exists():
        print(f"gate.py: no baseline report ({before}): run `tools/gate.py save` before changing anything, "
              "or give --before", file=sys.stderr)
        return 2
    saved_exe = out / "Bionicle.before.exe"
    if args.same_exe and not saved_exe.exists():
        print(f"gate.py: --same-exe needs {rel(saved_exe)} (tools/gate.py save)", file=sys.stderr)
        return 2
    py = sys.executable
    failed = []
    if not args.no_build:
        if step("build", [py, "tools/build.py"], out / "build.log"):
            print("\n".join(tail(out / "build.log", 15)))
            return 2
    if step("reccmp", [str(ROOT / "tools" / "reccmp"), "reccmp", "--target", "BIONICLE", "--silent", "--json",
                       "build/report.json"], out / "reccmp.log", stdin_null=True):
        print("\n".join(tail(out / "reccmp.log", 15)))
        return 2
    rc = step("regress", [py, "tools/regress.py", str(before), "build/report.json"], out / "regress.log")
    changes = [line for line in (out / "regress.log").read_text(errors="replace").splitlines()
               if line[:2] in ("< ", "- ", "! ", "> ", "+ ", "= ") or line.startswith("exact:")]
    for line in changes[-40:]:
        print(f"  {line}")
    if rc:
        failed.append("regress (a drop, or a function gone from the report)")
    if args.same_exe:
        rc = step("seccmp", [py, "tools/seccmp.py", "--only", ".text,.data", str(saved_exe), "build/Bionicle.exe"],
                  out / "seccmp.log")
        for line in (out / "seccmp.log").read_text(errors="replace").splitlines():
            print(f"  {line}")
        if rc:
            failed.append("the MSVC exe's .text or .data changed")
    if args.syntax64:
        rc = step("syntax64", [py, "tools/syntax64.py", "--check", "-j", str(args.jobs)], out / "syntax64.log")
        print("\n".join(f"  {line}" for line in tail(out / "syntax64.log", 4)))
        if rc:
            failed.append("the 64-bit ratchet (tools/syntax64.py --check)")
    if failed:
        print("GATE FAIL: " + "; ".join(failed))
        return 1
    print(f"GATE PASS (against {rel(before)})")
    return 0


def main():
    ap = argparse.ArgumentParser(prog="tools/gate.py", description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("cmd", nargs="?", default="check", choices=("check", "save"))
    ap.add_argument("--before", help="the baseline report")
    ap.add_argument("--no-build", action="store_true", help="don't run tools/build.py first")
    ap.add_argument("--same-exe", action="store_true", help=".text and .data must equal the saved exe's")
    ap.add_argument("--syntax64", action="store_true", help="also tools/syntax64.py --check")
    ap.add_argument("-j", "--jobs", type=int, default=2, help="jobs for syntax64 (default 2)")
    ap.add_argument("--dir", default=str(BUILD / "scratch" / "gate"), help="baseline and logs")
    args = ap.parse_args()
    out = Path(args.dir).resolve()
    os.chdir(ROOT)
    return cmd_save(args, out) if args.cmd == "save" else cmd_check(args, out)


if __name__ == "__main__":
    sys.exit(main())
