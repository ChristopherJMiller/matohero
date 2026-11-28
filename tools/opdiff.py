#!/usr/bin/env python3
"""List functions where a distinctive instruction appears on one side only: a source-pattern lead.

  tools/opdiff.py [--min 0] [--max 99.999] [--kind idiv]      after a reccmp --json run

Register choice and scheduling don't change which kinds of instruction a function uses; a
source pattern does. For each function below 100%, counts distinctive instructions in the
original's and our code (from the report's diff) and lists the kinds that differ, with the
usual source pattern behind each:

  idiv/div      a `/` or `%` the original did by a magic-number multiply (`x - x / 6 * 6` for
                the remainder: CalcGamePendingCompletion), or the reverse
  imul (magic)  the original's magic divide (`mov eax, 0x2aaaaaab; imul`)
  rep stosd     a memset/array clear the original wrote as a loop or stores (or the reverse)
  rep movsd     a struct copy the original wrote field by field (or the reverse)
  setcc         a boolean computed into a register (`(a | b | (c != 0)) == 0`, `x = a < b`)
                where the other side branches
  fchs          a negation the other side folds (`a - b` against `-b + a`), or a `-x` hoisted
                once (HoldWeaponTwoHands)
  fabs          `fabsf` against the bit-mask fabs (`*(int *)&r = *(int *)&f & 0x7fffffff`)
  cdq/sar       a signed divide by a power of two against an unsigned one or a shift
  movsx/movzx   a signed against an unsigned char/short (field or local type)
  ftol          `(int)f` through `_ftol2` against `fistp` (a cast the other side avoids)
  cmov/sbb/neg  a branch-free select (`x ? a : b` with constants) against a branch

Kinds that move only with layout (push, mov, jcc, fld, fstp) aren't counted. Reports group
by kind with the functions' percent, so a whole kind can be taken as a unit."""
import argparse
import collections
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LIBRARY_START = 0x5B4A34
KINDS = {
    "idiv": r"^i?div ",
    "imul-magic": r"^imul .*0x[0-9a-f]{6,}|^mov e[a-d]x, 0x(2aaaaaab|55555556|66666667|92492493|38e38e39|2e8ba2e9|4ec4ec4f|ae4c415d)",
    "rep stos": r"^rep stos",
    "rep movs": r"^rep movs",
    "setcc": r"^set[a-z]+ ",
    "fchs": r"^fchs",
    "fabs": r"^fabs",
    "cdq": r"^cdq",
    "sar": r"^sar ",
    "movsx": r"^movsx ",
    "movzx": r"^movzx ",
    "ftol": r"call .*_ftol",
    "fistp": r"^fistp ",
    "sbb/neg": r"^(sbb|neg) ",
}


def sequences(diff):
    orig, ours = [], []
    for hunk in diff:
        for part in hunk[1]:
            if "both" in part:
                for ins in part["both"]:
                    text = ins[1].split("\t")[0].strip()
                    orig.append(text)
                    ours.append(text)
            else:
                orig += [i[1].split("\t")[0].strip() for i in part.get("orig", [])]
                ours += [i[1].split("\t")[0].strip() for i in part.get("recomp", [])]
    return orig, ours


def count(seq):
    c = collections.Counter()
    for ins in seq:
        for kind, rx in KINDS.items():
            if re.search(rx, ins):
                c[kind] += 1
    return c


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--min", type=float, default=0.0)
    ap.add_argument("--max", type=float, default=99.999)
    ap.add_argument("--kind", help="only this kind")
    ap.add_argument("report", nargs="?", default=str(ROOT / "build" / "report.json"))
    args = ap.parse_args()
    by_kind = collections.defaultdict(list)
    for e in json.load(open(args.report))["data"]:
        pct = 100 * e.get("matching", 0)
        if (int(e["address"], 16) >= LIBRARY_START or e.get("stub") or not e.get("diff")
                or not args.min <= pct <= args.max):
            continue
        orig, ours = sequences(e["diff"])
        co, cr = count(orig), count(ours)
        for kind in set(co) | set(cr):
            if co[kind] != cr[kind] and (not args.kind or kind == args.kind):
                by_kind[kind].append((pct, e["address"], e["name"], co[kind], cr[kind]))
    for kind in sorted(by_kind, key=lambda k: -len(by_kind[k])):
        rows = sorted(by_kind[kind], reverse=True)
        print(f"== {kind}: {len(rows)} functions (orig count / ours)")
        for pct, addr, name, o, r in rows:
            print(f"  {addr} {pct:5.1f}% {o:3d}/{r:<3d} {name}")
    print(f"{sum(len(v) for v in by_kind.values())} kind differences in "
          f"{len({r[1] for v in by_kind.values() for r in v})} functions")


if __name__ == "__main__":
    main()
