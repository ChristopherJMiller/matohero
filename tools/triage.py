#!/usr/bin/env python3
"""One work queue: every function not yet matched, biggest first, tagged with the fixable signals
the cheap detectors find, so a pass can go straight to functions with a lead.

  tools/triage.py [--min 50] [--max 99.999] [--signal] [--files src/game]

Progress counts a function only when it matches, so a big function close to 100% is worth most.
Signals (each a source-level lead; see each tool's docstring):
  frame±N    the prologue frame differs from the original's (tools/frames.py): a missing or
             extra temporary or local
  op:KIND    a distinctive instruction on one side only (tools/opdiff.py): a type, cast, copy,
             select or divide form
  args       a call's constant arguments differ (tools/pushdiff.py): often a logic bug
  permuted   a call's constant arguments in another order (pushdiff.permuted_arguments)
Functions with no signal are likely register, slot-tie or scheduling residue (docs/matching.md:
check with tools/slots.py before spending time). --signal lists only those with a signal."""
import argparse
import collections
import csv
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import frames  # noqa: E402
import opdiff  # noqa: E402
import pushdiff  # noqa: E402

LIBRARY_START = 0x5B4A34


def source_files():
    loc = {}
    for f in (ROOT / "src").rglob("*"):
        if f.suffix in (".c", ".cpp"):
            for m in re.finditer(r"//\s*FUNCTION:\s*BIONICLE\s+0x([0-9a-f]+)", f.read_text(errors="replace")):
                loc[int(m.group(1), 16)] = str(f.relative_to(ROOT))
    return loc


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--min", type=float, default=50.0)
    ap.add_argument("--max", type=float, default=99.999)
    ap.add_argument("--signal", action="store_true", help="only functions with a signal")
    ap.add_argument("--files", default="", help="only sources under this prefix")
    args = ap.parse_args()
    sizes = {int(r["address"], 16): int(r["size"]) for r in csv.DictReader(open(ROOT / "ghidra" / "export" / "functions.csv"))}
    ident = json.load(open(ROOT / "build" / "offset_identical.json"))
    ident = {int(a, 16) if isinstance(a, str) else a for a in (ident if isinstance(ident, list) else ident)}
    loc = source_files()
    orig, ours = frames.Exe(ROOT / "orig" / "Bionicle.exe"), frames.Exe(ROOT / "build" / "Bionicle.exe")
    rows = []
    for e in json.load(open(ROOT / "build" / "report.json"))["data"]:
        a = int(e["address"], 16)
        pct = 100 * e.get("matching", 0)
        if (a >= LIBRARY_START or e.get("stub") or e.get("effective") or a in ident or not e.get("recomp")
                or not args.min <= pct <= args.max):
            continue
        f = loc.get(a, "?")
        if args.files and not f.startswith(args.files):
            continue
        tags = []
        fo, ao, po = orig.frame(a)
        fr, ar, pr = ours.frame(int(e["recomp"], 16))
        if not ((fo == fr or fo + 4 * po == fr + 4 * pr) and ao == ar):
            tags.append(f"frame{(fr + 4 * pr) - (fo + 4 * po):+#x}" + ("/align" if ao != ar else ""))
        if e.get("diff"):
            so, sr = opdiff.sequences(e["diff"])
            co, cr = opdiff.count(so), opdiff.count(sr)
            tags += [f"op:{k}" for k in sorted(set(co) | set(cr)) if co[k] != cr[k]]
            if pushdiff.permuted_arguments(e):
                tags.append("permuted")
            po_, pr_ = pushdiff.sequences(e["diff"])
            calls_o, calls_r = pushdiff.calls(po_), pushdiff.calls(pr_)
            for callee in set(calls_o) & set(calls_r):
                sig = lambda lst: collections.Counter(
                    tuple(pushdiff.kind(p) for p in a if pushdiff.kind(p)[0] in ("imm", "str")) for a in lst)
                if len(calls_o[callee]) == len(calls_r[callee]) and sig(calls_o[callee]) != sig(calls_r[callee]):
                    tags.append("args")
                    break
        if args.signal and not tags:
            continue
        rows.append((sizes.get(a, 0), pct, e["address"], e["name"], f, tags))
    rows.sort(key=lambda r: -r[0] * (r[1] / 100) ** 4)  # big and close first
    for size, pct, addr, name, f, tags in rows:
        print(f"{addr} {pct:5.1f}% {size:5d}B  {' '.join(tags) or '-'}  {name}  [{f}]")
    with_sig = [r for r in rows if r[5]]
    print(f"{len(rows)} functions ({sum(r[0] for r in rows)} bytes); {len(with_sig)} with a signal "
          f"({sum(r[0] for r in with_sig)} bytes)")


if __name__ == "__main__":
    main()
