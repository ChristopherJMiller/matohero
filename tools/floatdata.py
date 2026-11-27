#!/usr/bin/env python3
"""List near-miss functions where the original reads a float from data and ours a constant.

Some float "constants" in the original are writable data globals (`.data`), not compiler
constants: `RenderFootPrints` multiplies by the float at 0x604af0 (5.0) where the source had
written `5.0f`, and `ProcessComplexShadows` divides 0x604aa4 by 0x604aa0 at run time instead
of a folded `25.0f / 4.0f` (docs/matching.md). In reccmp's diff such a site is an x87
operand that is `(DATA)`, `<OFFSETn>` or a raw address on the original's side, against
`(FLOAT)`/`(DOUBLE)` on ours, in the same hunk. The fix is an annotated global (its value
from the exe) used in the expression the way the original computes it.

  tools/floatdata.py [build/report.json]     after a reccmp run with --json
"""
import json
import re
import sys

LIBRARY_START = 0x5B4A34
X87 = re.compile(r"^f(ld|add|sub|subr|mul|div|divr|com|comp|st|stp) (dword|qword) ptr \[(.*)\]")


def main():
    report = sys.argv[1] if len(sys.argv) > 1 else "build/report.json"
    found = 0
    for r in json.load(open(report))["data"]:
        if r["matching"] >= 1.0 or r.get("stub") or int(r["address"], 16) >= LIBRARY_START:
            continue
        for hunk in r.get("diff", []):
            for blk in hunk[1]:
                if "orig" not in blk:
                    continue
                orig = [l[1].split("\t")[0].strip() for l in blk["orig"]]
                ours = [l[1].split("\t")[0].strip() for l in blk["recomp"]]
                data = [x for x in orig if X87.match(x) and ("DATA" in x or re.search(r"\[0x[0-9a-f]+\]|OFFSET", x))]
                const = [x for x in ours if X87.match(x) and ("FLOAT" in x or "DOUBLE" in x)]
                if data and const:
                    print(f"{r['matching'] * 100:5.1f}% {r['address']} {r['name']}\n   orig: {data}\n   ours: {const}")
                    found += 1
    print(f"{found} hunks")


if __name__ == "__main__":
    main()
