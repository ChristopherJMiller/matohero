#!/usr/bin/env python3
"""List calls whose constant arguments differ from the original's: likely logic bugs.

  tools/pushdiff.py [--zero] [report.json]      after a reccmp --json run

For every function below 100%, the pushes before each call are paired with the original's by
callee, and each callee's set of argument lists is compared as a whole (so calls that merely
sit in a different order on each side don't count). Reported:

  - a constant or string argument that differs (`push 1` against `push 0`, `"lighthouse_jump"`
    against `"lighthouse_idle"`): a wrong constant, literal or argument order, or a call
    belonging to another arm;
  - an original string address against our literal: a missing `// STRING:` marker when the
    bytes agree;
  - with --zero, a literal 0 on one side against a register or memory operand on the other:
    usually a zero the compiler kept in a register, but `AIScriptCheckReferenceScripts`'
    `NULL` against the original's `aicondition->nextstate` was a bug of this kind.

Check each against the original before changing anything."""
import argparse
import collections
import json
import re

IMM = re.compile(r"^push (-?0x[0-9a-f]+|-?\d+)$")
STR = re.compile(r'^push (".*") \(STRING\)$')


def clean(ins):
    return ins.split("\t")[0].strip()


def sequences(diff):
    orig, ours = [], []
    for hunk in diff:
        for part in hunk[1]:
            if "both" in part:
                for ins in part["both"]:
                    orig.append(clean(ins[1]))
                    ours.append(clean(ins[1]))
            else:
                orig += [clean(i[1]) for i in part.get("orig", [])]
                ours += [clean(i[1]) for i in part.get("recomp", [])]
    return orig, ours


def calls(seq):
    """callee -> list of argument push lists (first argument first)."""
    out = collections.defaultdict(list)
    pushes = []
    for ins in seq:
        if ins.startswith("push"):
            pushes.append(ins)
        elif ins.startswith("call"):
            out[ins[5:]].append(pushes[::-1])
            pushes = []
        elif ins.startswith(("add esp", "ret", "jmp")):
            pushes = []
    return out


def kind(push):
    m = IMM.match(push)
    if m:
        return ("imm", int(m.group(1), 0))
    m = STR.match(push)
    if m:
        return ("str", m.group(1))
    return ("mem" if "ptr [" in push else "reg", None)


def permuted_arguments(entry):
    """True when some call has the original's constant arguments in another order: reccmp's
    effective match accepts relocated pushes, so a call with swapped arguments
    (`edpartSoundsMenu`'s width and height) would count as matched (tools/progress.py;
    approved by Chris on 2026-11-28)."""
    if not entry.get("diff"):
        return False
    orig, ours = sequences(entry["diff"])
    co, cr = calls(orig), calls(ours)
    for callee in set(co) & set(cr):
        for a, b in zip(co[callee], cr[callee]):
            ca = [kind(p) for p in a if kind(p)[0] in ("imm", "str")]
            cb = [kind(p) for p in b if kind(p)[0] in ("imm", "str")]
            if len(a) == len(b) and ca != cb and sorted(map(str, ca)) == sorted(map(str, cb)):
                return True
    return False


def show(k):
    if k[0] == "imm":
        return hex(k[1]) if k[1] > 0xffff else str(k[1])
    return k[1] if k[0] == "str" else k[0]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("report", nargs="?", default="build/report.json")
    ap.add_argument("--zero", action="store_true", help="also a literal 0 against a register or memory operand")
    args = ap.parse_args()
    rows = []
    for e in json.load(open(args.report))["data"]:
        if e.get("matching", 1) >= 1.0 or not e.get("diff"):
            continue
        orig, ours = sequences(e["diff"])
        co, cr = calls(orig), calls(ours)
        for callee in sorted(set(co) & set(cr)):
            if "OFFSET" in callee:
                continue
            so = collections.Counter(tuple(kind(p) if kind(p)[0] in ("imm", "str") else (kind(p)[0], None)
                                           for p in a) for a in co[callee])
            sr = collections.Counter(tuple(kind(p) if kind(p)[0] in ("imm", "str") else (kind(p)[0], None)
                                           for p in a) for a in cr[callee])
            if sum(so.values()) != sum(sr.values()) or so == sr:
                continue
            for a, b in zip((so - sr).elements(), (sr - so).elements()):
                if len(a) != len(b):
                    continue
                diffs = [(i + 1, x, y) for i, (x, y) in enumerate(zip(a, b)) if x != y]
                strong = [d for d in diffs if d[1][0] in ("imm", "str") and d[2][0] in ("imm", "str")]
                zero = [d for d in diffs if d not in strong and (d[1] == ("imm", 0) or d[2] == ("imm", 0))]
                picked = strong + (zero if args.zero else [])
                if picked and len(picked) == len(diffs):
                    rows.append((e["address"], e["name"], 100 * e["matching"], callee,
                                 "; ".join(f"arg{i}: orig {show(x)} / ours {show(y)}" for i, x, y in picked)))
    for addr, name, pct, callee, what in rows:
        print(f"{addr} {pct:5.1f}% {name}\n    {callee}: {what}")
    print(f"{len(rows)} calls in {len({r[0] for r in rows})} functions")


if __name__ == "__main__":
    main()
