#!/usr/bin/env python3
"""Apply the gains of finished tools/permute.py batches to this tree, with the checks a human did by hand.

  tools/permbatch.py apply WORKSPACE [WORKSPACE...] [--dry-run]

Acts on the tree it lives in (like tools/permapply.py's ROOT); each WORKSPACE is a batch's tree
(its build/scratch/permute-results.txt and the body files it names are only read). Steps:
  1. Un-held gains (tools/permapply.py's plan(): functions changed here since the batch started
     are skipped, ones already equal to the best are left alone) are written into src. Gains
     using cache-read or inline-local are listed as REVIEW: read their diff.
  2. Held gains (a `bracket-sum` move: MSVC 7.1 picks a float sum's grouping itself and the
     variant may have moved it from the original's): with the un-held gains built,
     `tools/fgroup.py --all --fresh ADDR` is run for each (before); they are applied, the tree is
     built once and fgroup run again (after). A variant is restored from git HEAD when any sum
     the original and our build grouped SAME is no longer SAME afterwards (DIFFERENT or no
     longer paired), or when fgroup pairs fewer than half the function's sums (paired plus the
     original's unpaired ones). The tree is rebuilt if any were restored.
  3. reccmp runs (`--silent --json build/report.json`) and tools/regress.py compares it with
     build/report.prev.json (copied from report.json first if absent: refresh it before the run to
     judge against a known state). Any applied function that lost score (`<`, `-` or `!` lines) has
     its body restored from git HEAD, then build, reccmp and regress run again, until clean.
  4. A summary: applied (before -> after), held-rejected (why), held-applied (fgroup counts),
     restored for regressions, REVIEW list, and any regression that wasn't an applied function
     (left alone: look at it).
--dry-run lists what would be applied and held, and changes nothing. It never commits, pushes,
runs the game or touches docs: the integrator does that. Needs the build (tools/build.py) and a
report (build/report.json) of the tree as it is."""
import argparse
import json
import re
import subprocess
import sys
from collections import Counter
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import permapply  # noqa: E402

ROOT = permapply.ROOT
TOOLS = ROOT / "tools"
REPORT, PREV = ROOT / "build" / "report.json", ROOT / "build" / "report.prev.json"


def run(*cmd, check=False):
    cmd = [str(c) for c in cmd]
    if cmd[0].endswith(".py"):
        cmd.insert(0, sys.executable)  # not every tool is executable
    r = subprocess.run(cmd, capture_output=True, text=True, cwd=ROOT)
    if check and r.returncode:
        sys.exit(f"{' '.join(map(str, cmd))} failed:\n{r.stdout[-2000:]}{r.stderr[-2000:]}")
    return re.sub(r"\x1b\[[0-9;]*m", "", r.stdout), r.returncode


def build_and_report():
    run(TOOLS / "build.py", check=True)
    run(TOOLS / "reccmp", "reccmp", "--target", "BIONICLE", "--silent", "--json", REPORT, check=True)


def scores(path):
    return {e["address"]: e.get("matching", 0.0) for e in json.load(open(path))["data"] if not e.get("stub")}


def span(text, addr):
    """(start, end) of the body (between the braces) of the function marked addr in text."""
    i = text.index("{", text.index(f"// FUNCTION: BIONICLE {addr}"))
    depth, j = 0, i
    while True:
        depth += {"{": 1, "}": -1}.get(text[j], 0)
        if depth == 0:
            return i + 1, j
        j += 1


def restore_from_head(addr):
    """Put the body git HEAD has for the function back (exactly, indentation included)."""
    marker = f"// FUNCTION: BIONICLE {addr}"
    hits = [f for f in (ROOT / "src").rglob("*") if f.suffix in (".c", ".cpp", ".h")
            and marker in f.read_text(errors="replace")]
    if len(hits) != 1:
        return False
    where = str(hits[0].relative_to(ROOT))
    head, rc = run("git", "show", f"HEAD:{where}")
    if rc or f"// FUNCTION: BIONICLE {addr}" not in head:
        return False
    a, b = span(head, addr)
    f = ROOT / where
    t = f.read_text()
    c, d = span(t, addr)
    f.write_text(t[:c] + head[a:b] + t[d:])
    return True


def fgroup(addr):
    """({orig tree: Counter of SAME/DIFFERENT}, paired, orig-unpaired) for one function."""
    out, _ = run(TOOLS / "fgroup.py", addr, "--all", "--fresh")
    m = re.search(r"(\d+) sums paired, \d+ SAME, \d+ DIFFERENT, (\d+)\+\d+ unpaired", out)
    paired, unpaired = (int(m.group(1)), int(m.group(2))) if m else (0, 0)
    sums, state = {}, None
    for line in out.splitlines():
        s = re.match(r"^  (SAME|DIFFERENT) ", line)
        if s:
            state = s.group(1)
        elif state and line.startswith("    orig: "):
            sums.setdefault(line[10:], Counter())[state] += 1
            state = None
    return sums, paired, unpaired


def held_verdict(addr, before):
    """None when the variant's grouping is acceptable, else the reason; plus a count string."""
    after, paired, unpaired = fgroup(addr)
    same = lambda d: sum(c["SAME"] for c in d.values())  # noqa: E731
    lost = sum(max(0, c["SAME"] - after.get(k, Counter())["SAME"]) for k, c in before[0].items())
    counts = f"{paired} paired of {paired + unpaired}, SAME {same(before[0])} -> {same(after)}"
    if lost:
        return f"{lost} sum(s) no longer SAME ({counts})", counts
    if paired * 2 < paired + unpaired:
        return f"fgroup pairs under half the sums ({counts})", counts
    return None, counts


def cmd_apply(args):
    todo, held = [], []
    for ws in args.workspaces:
        ws = ws.resolve()
        for g in permapply.plan(ws):
            g["ws"] = ws.name
            g["review"] = [m for m in g["review"] if m not in permapply.HELD_MOVES]  # fgroup judges those
            tag = f"{g['addr']} {g['name']} {g['before']:.4f} -> {g['best']:.4f} (moves {g['moves'] or '-'}; {ws.name})"
            if g["status"] == "applied":
                continue
            if g["status"] == "changed":
                print(f"skipped, changed here since the batch started: {tag}")
            else:
                (held if g["held"] else todo).append(g)
    print(f"{len(todo)} un-held and {len(held)} held gains to apply")
    review = [g for g in todo + held if g["review"]]
    if args.dry_run:
        for g in todo + held:
            print(f"  would apply{' (held: fgroup check)' if g['held'] else ''}: {g['addr']} {g['name']} "
                  f"{g['before']:.4f} -> {g['best']:.4f} moves {g['moves']}"
                  + (f"  REVIEW ({', '.join(g['review'])})" if g["review"] else ""))
        return 0
    if not PREV.exists():
        PREV.write_bytes(REPORT.read_bytes())
        print("(build/report.prev.json was missing: copied from report.json)")
    prev = scores(PREV)
    for g in todo:
        permapply.replace_body(g["addr"], g["body"].read_text())
    if todo or held:
        build_and_report()  # the state held variants are judged against
    rejected, kept_held = [], []
    if held:
        before = {g["addr"]: fgroup(g["addr"]) for g in held}
        for g in held:
            permapply.replace_body(g["addr"], g["body"].read_text())
        build_and_report()
        restored = False
        for g in held:
            why, counts = held_verdict(g["addr"], before[g["addr"]])
            if why:
                restore_from_head(g["addr"])
                rejected.append((g, why))
                restored = True
            else:
                kept_held.append((g, counts))
        if restored:
            build_and_report()
    # regressions: restore applied functions that lost score
    applied = {g["addr"]: g for g in todo + [g for g, _ in kept_held]}
    reg_restored, stray = [], []
    for _ in range(5):
        out, rc = run(TOOLS / "regress.py", PREV, REPORT)
        bad = [m for m in re.findall(r"(?m)^[<!-] (0x[0-9a-f]+) (\S.*)$", out)]
        mine = [(a, n) for a, n in bad if a in applied]
        stray = [(a, n) for a, n in bad if a not in applied]
        if not mine:
            break
        for a, n in mine:
            restore_from_head(a)
            reg_restored.append((applied.pop(a), n))
        build_and_report()
    now = scores(REPORT)

    print("\n== summary ==")
    held_ok = {g["addr"] for g, _ in kept_held}
    print(f"applied ({len(applied) - len(held_ok)}):")
    for a, g in applied.items():
        if a in held_ok:
            continue
        print(f"  {a} {g['name']}: {prev.get(a, 0):.4f} -> {now.get(a, 0):.4f} (batch predicted {g['best']:.4f}; {g['ws']})")
    print(f"held, applied ({len(kept_held)}):")
    for g, counts in kept_held:
        print(f"  {g['addr']} {g['name']}: {prev.get(g['addr'], 0):.4f} -> {now.get(g['addr'], 0):.4f}; fgroup {counts}")
    print(f"held, rejected ({len(rejected)}):")
    for g, why in rejected:
        print(f"  {g['addr']} {g['name']} ({g['before']:.4f} -> {g['best']:.4f} predicted): {why}")
    print(f"restored for regressions ({len(reg_restored)}):")
    for g, n in reg_restored:
        print(f"  {g['addr']} {g['name']} ({g['ws']})")
    print(f"REVIEW, read their diffs ({len([g for g in review if g['addr'] in applied])}):")
    for g in review:
        if g["addr"] in applied:
            print(f"  {g['addr']} {g['name']}: {', '.join(g['review'])}")
    if stray:
        print("regressions in functions this run did not apply (look at them):")
        for a, n in stray:
            print(f"  {a} {n}")
    print("not committed: git diff --stat, then tools/dupcheck.py, commit and push as usual")
    return 1 if stray else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    p = sub.add_parser("apply")
    p.add_argument("workspaces", nargs="+", type=Path)
    p.add_argument("--dry-run", action="store_true")
    args = ap.parse_args()
    return cmd_apply(args)


if __name__ == "__main__":
    sys.exit(main())
