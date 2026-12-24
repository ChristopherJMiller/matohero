#!/usr/bin/env python3
"""Compare two reccmp JSON reports (reccmp --json) and list what changed.

  tools/regress.py before.json after.json

Prints functions that lost an exact match (<), dropped in similarity (-), left the report
(!), newly matched exactly (>) or improved (+). Exits 1 if anything got worse, so a loop iteration can't miss
a regression that isn't a lost 100% (e.g. 97% -> 60%).

A drop that was reviewed and is intended (a behaviour fix: the original's float grouping or logic,
at a lower score) is allowed by naming its address in BH_ALLOW_DROP (comma- or space-separated):
it is still printed, marked "allowed", and doesn't count as worse. A function leaving the report
is never allowed."""
import json
import os
import re
import sys
from pathlib import Path

import softgpu  # noqa: E402  software rendering only, for every program this tool starts
softgpu.apply()


def load(path):
    out = {}
    for e in json.load(open(path))["data"]:
        if e.get("stub"):
            continue
        out[e["address"]] = (e.get("name"), e.get("matching", 0.0))
    return out


def entries(path):
    return {e["address"]: e for e in json.load(open(path))["data"]}


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    # Functions identical apart from addresses reccmp can't name (tools/offsetmatch.py, e.g.
    # a call to a header static the original's linker folded) can score below 100% without
    # being a regression.
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    import offsetmatch
    try:
        identical = offsetmatch.find(sys.argv[2])
    except Exception as exc:  # no build next to the report: plain scores
        print(f"(offsetmatch skipped: {exc})", file=sys.stderr)
        identical = {}
    before, after = load(sys.argv[1]), load(sys.argv[2])
    full_before, full_after = entries(sys.argv[1]), entries(sys.argv[2])

    callees = []

    def artifacts_only(addr):
        # A drop whose newly differing instructions are all constants our build's data
        # layout makes reccmp name (offsetmatch.named_constant), or calls to our copy of a
        # function the original's linker folded: not a code change.
        try:
            if not callees:
                callees.append(offsetmatch.folded_callees(sys.argv[2]))
            return offsetmatch.only_naming_artifacts(full_before.get(addr), full_after[addr], callees[0])
        except Exception:
            return False

    allowed = {a.lower() for a in re.split(r"[,\s]+", os.environ.get("BH_ALLOW_DROP", "")) if a}
    worse = False
    for addr in sorted(set(before) | set(after), key=lambda a: int(a, 16)):
        name, old = before.get(addr, (None, None))
        new_name, new = after.get(addr, (None, None))
        name = new_name or name
        if old is not None and new is None:
            # Usually a broken marker (a comment between `// FUNCTION:` and the function made
            # reccmp drop `Action_CreateVisual` unnoticed): count it as a regression.
            print(f"! {addr} {name} {old:.2%} -> gone from the report")
            worse = True
            continue
        if old is None or new is None:
            continue
        if addr in identical and new < old:
            print(f"= {addr} {name} {old:.2%} -> {new:.2%} (identical apart from unnamed addresses)")
        elif new < old and artifacts_only(addr):
            print(f"= {addr} {name} {old:.2%} -> {new:.2%} (only addresses our layout names: constants, folded callees)")
        elif old == 1.0 and new < 1.0:
            print(f"< {addr} {name} {old:.2%} -> {new:.2%}" + (" (allowed: BH_ALLOW_DROP)" if addr in allowed else ""))
            worse = worse or addr not in allowed
        elif new < old - 0.005:
            print(f"- {addr} {name} {old:.2%} -> {new:.2%}" + (" (allowed: BH_ALLOW_DROP)" if addr in allowed else ""))
            worse = worse or addr not in allowed
        elif new == 1.0 and old < 1.0:
            print(f"> {addr} {name} {old:.2%} -> 100%")
        elif new > old + 0.005:
            print(f"+ {addr} {name} {old:.2%} -> {new:.2%}")
    new_exact = [a for a in after if after[a][1] == 1.0 and a not in before]
    for addr in new_exact:
        print(f"> {addr} {after[addr][0]} (new)")
    exact = lambda d: sum(1 for _, m in d.values() if m == 1.0)
    print(f"exact: {exact(before)} -> {exact(after)}")
    return 1 if worse else 0


if __name__ == "__main__":
    sys.exit(main())
