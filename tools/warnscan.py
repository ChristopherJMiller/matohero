#!/usr/bin/env python3
"""Compile every source into build/scratch/warnscan/ and list the compiler's warnings that
usually mean a logic bug: a local read before any assignment (C4700), and with --all the
other flow and conversion warnings worth a look (C4701 maybe-uninitialised needs /W4, so it
is not reported).

  tools/warnscan.py [--all]

Our build's objects are untouched (objects go to scratch), so it can run beside a build; it
takes a few minutes (each project compiles in batches of 40 under one cl run).

A C4700 is a bug in our source unless the original reads the same garbage: check the
original's code at that point before fixing (`ProcessShootable` read an uninitialised
`NUVEC *Pos` where the original calls `Obj->GetPosition()` first; `SetForceShieldInvisible`'s
`unset` is deliberate, as the original's unset register)."""
import argparse
import collections
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import build  # noqa: E402

PATTERNS = {"C4700": r"warning C4700"}
ALL = {"C4702": r"warning C4702", "C4715": r"warning C4715", "C4552": r"warning C4552",
       "C4553": r"warning C4553", "C4805": r"warning C4805"}


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--all", action="store_true", help="also unreachable code, missing returns, "
                    "operators without effect, unsafe bool mixes")
    args = ap.parse_args()
    patterns = {**PATTERNS, **(ALL if args.all else {})}
    groups = collections.defaultdict(list)
    for proj, _, src in build.sources():
        if proj != "stubs":
            groups[(proj, src.suffix.lower())].append(src)
    out = (ROOT / "build" / "scratch" / "warnscan").resolve()
    hits = set()
    for (proj, _), srcs in sorted(groups.items()):
        for i in range(0, len(srcs), 40):
            text = build.compile_many(srcs[i:i + 40], out / proj.replace("/", "_"), project=proj)
            for line in text.splitlines():
                if any(re.search(p, line) for p in patterns.values()):
                    path = re.sub(r"^.*?\\src\\", lambda m: "src\\", line.strip(), flags=re.I)
                    hits.add(f"{proj}: {path}")
    for h in sorted(hits):
        print(h)
    print(f"{len(hits)} warnings ({', '.join(patterns)})")


if __name__ == "__main__":
    main()
