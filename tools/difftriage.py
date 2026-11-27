#!/usr/bin/env python3
"""Classify each near-miss function's remaining differences, from reccmp's JSON report.

Many functions at 85-99.9% differ only in register allocation or stack-slot numbering,
which the source rarely steers (docs/matching.md); others have one or two real differences
(a store order, a branch, a constant) that one targeted fix can finish. This reads the diff
rows reccmp already stored in build/report.json (no per-function reccmp runs) and, for each
differing instruction pair, decides whether it is
  reg   - the same instruction with only register names changed,
  slot  - the same instruction with only [esp+N]/[ebp+N] offsets changed,
  other - anything else (a different instruction, operand, constant, or an unpaired line).
Functions with few `other` pairs are the best candidates for a targeted fix.

  tools/difftriage.py [--min 85] [--max 99.99] [--other 3] [build/report.json]
"""
import argparse
import csv
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LIBRARY_START = 0x5B4A34
REG = re.compile(r"\b(e?[abcd]x|[abcd][lh]|e?[sd]i|e?[sb]p|st\(\d\))\b")
SLOT = re.compile(r"\[(esp|ebp)\s*[+-]\s*(0x[0-9a-f]+|\d+)\]")


def norm(text, what):
    text = text.split("\t")[0].strip()
    if what == "reg":
        return REG.sub("R", text)
    return REG.sub("R", SLOT.sub(r"[\1+N]", text))  # slots first: REG would rename esp/ebp


def classify(entry):
    counts = {"reg": 0, "slot": 0, "other": 0}
    for hunk in entry.get("diff", []):
        for blk in hunk[1]:
            if "orig" not in blk:
                continue
            orig = [l[1] for l in blk["orig"]]
            ours = [l[1] for l in blk["recomp"]]
            for a, b in zip(orig, ours):
                if norm(a, "reg") == norm(b, "reg"):
                    counts["reg"] += 1
                elif norm(a, "slot") == norm(b, "slot"):
                    counts["slot"] += 1
                else:
                    counts["other"] += 1
            counts["other"] += abs(len(orig) - len(ours))
    return counts


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("report", nargs="?", default=str(ROOT / "build" / "report.json"))
    ap.add_argument("--min", type=float, default=85.0)
    ap.add_argument("--max", type=float, default=99.999)
    ap.add_argument("--other", type=int, default=3, help="list functions with at most this many 'other' pairs")
    args = ap.parse_args()
    sizes = {int(r["address"], 16): int(r["size"])
             for r in csv.DictReader(open(ROOT / "ghidra" / "export" / "functions.csv"))}
    ident = json.load(open(ROOT / "build" / "offset_identical.json"))
    ident = {int(a, 16) if isinstance(a, str) else a for a in (ident if isinstance(ident, list) else ident)}
    rows = []
    for e in json.load(open(args.report))["data"]:
        addr = int(e["address"], 16)
        pct = e["matching"] * 100
        if (addr >= LIBRARY_START or e.get("stub") or e.get("effective") or addr in ident
                or not args.min <= pct <= args.max):
            continue
        c = classify(e)
        if c["other"] <= args.other:
            rows.append((sizes.get(addr, 0), addr, pct, c, e["name"]))
    rows.sort(reverse=True)
    for size, addr, pct, c, name in rows:
        print(f"{addr:#x}\t{pct:6.2f}\t{size}\tother={c['other']} reg={c['reg']} slot={c['slot']}\t{name}")
    print(f"{len(rows)} functions with at most {args.other} other differences "
          f"({sum(r[0] for r in rows)} bytes)")


if __name__ == "__main__":
    main()
