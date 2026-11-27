#!/usr/bin/env python3
"""List near-miss functions whose set of called functions differs from the original's.

reccmp's diff pairs instructions by position, so a call-target mismatch there is usually a
pairing artifact. This compares, for every annotated function below 100%, the multiset of
named functions it calls in the original against ours, by name (our callees mapped to the
original's names through report.json). A callee only one side calls is a lead: missing or
extra code (a logic bug), a helper inlined on one side only, a /GS cookie
(`__security_check_cookie`: the original has a local char array ours lacks), a float-to-int
conversion (`_ftol2`), or a linker fold (the original calls another function's identical copy;
docs/roadmap.md "Waiting for Chris"). Callees without an original address on our side (our
own statics, folded copies) and unknown original targets are left out.

  tools/callsets.py [--min 0] [--max 99.999]      after tools/build.py and a reccmp --json run

Disassembles both exes with llvm-objdump (a minute or two; output cached under build/ by exe
modification time). Function boundaries: our link map; an original function spans our copy's
size plus a margin, capped at the next annotated function. 
"""
import argparse
import bisect
import collections
import json
import re
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "build"
LIBRARY_START = 0x5B4A34
MAP_LINE = re.compile(r"^\s*([0-9a-f]{4}):([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s+(f\s+)?(?:i\s+)?(\S+)\s*$")
CALL = re.compile(r"^\s*([0-9a-f]+):\s+calll\s+0x([0-9a-f]+)")


def disassembly(exe, name):
    cache = BUILD / f"callsets-{name}.dis"
    if not cache.exists() or cache.stat().st_mtime < exe.stat().st_mtime:
        with open(cache, "w") as f:
            subprocess.run(["llvm-objdump", "-d", "--no-show-raw-insn", str(exe)], stdout=f,
                           stderr=subprocess.DEVNULL, check=False)
    return cache


def calls_by_function(path, starts, sizes=None):
    """Calls grouped by the function they sit in; `sizes` caps a function's extent (Ghidra's
    next function start can lie past padding or an unlisted function)."""
    out = collections.defaultdict(list)
    for line in open(path):
        m = CALL.match(line)
        if m:
            addr = int(m.group(1), 16)
            i = bisect.bisect_right(starts, addr) - 1
            if i >= 0 and (sizes is None or not sizes.get(starts[i]) or addr < starts[i] + sizes[starts[i]]):
                out[starts[i]].append(int(m.group(2), 16))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--min", type=float, default=0.0)
    ap.add_argument("--max", type=float, default=99.999)
    args = ap.parse_args()
    report = [e for e in json.load(open(BUILD / "report.json"))["data"] if e.get("recomp")]
    orig_name = {int(e["address"], 16): e["name"] for e in report}
    recomp_to_orig = {int(e["recomp"], 16): int(e["address"], 16) for e in report}
    ident = json.load(open(BUILD / "offset_identical.json"))
    ident = {int(a, 16) if isinstance(a, str) else a for a in (ident if isinstance(ident, list) else ident)}
    ours = {}
    for line in open(BUILD / "Bionicle.map", errors="replace"):
        m = MAP_LINE.match(line)
        if m and m.group(5) and m.group(1) == "0001":
            ours.setdefault(int(m.group(4), 16), m.group(3))
    our_starts = sorted(set(ours) | set(recomp_to_orig))
    # An original function's extent: our copy's size (the next symbol in our map) plus a
    # margin, capped at the next annotated original function. Ghidra's boundaries are not
    # used: it splits some functions at a jump (`ProcessDebugStuff` at 41 of ~900 bytes) and
    # misses others, which attributes a neighbour's calls.
    extent = {}
    for e in report:
        r = int(e["recomp"], 16)
        i = bisect.bisect_right(our_starts, r)
        if i < len(our_starts):
            extent[int(e["address"], 16)] = (our_starts[i] - r) * 5 // 4 + 16
    orig_calls = calls_by_function(disassembly(ROOT / "orig" / "Bionicle.exe", "orig"),
                                   sorted(orig_name), extent)
    our_calls = calls_by_function(disassembly(BUILD / "Bionicle.exe", "ours"), our_starts)
    rows = []
    for e in report:
        addr = int(e["address"], 16)
        pct = e["matching"] * 100
        if addr >= LIBRARY_START or addr in ident or e.get("stub") or not args.min <= pct <= args.max:
            continue
        o = collections.Counter(orig_name[t] for t in orig_calls.get(addr, []) if t in orig_name)
        r = collections.Counter(orig_name[recomp_to_orig[t]] for t in our_calls.get(int(e["recomp"], 16), [])
                                if t in recomp_to_orig)
        if o != r:
            rows.append((pct, e["address"], e["name"], dict(o - r), dict(r - o)))
    rows.sort(reverse=True)
    for pct, addr, name, only_orig, only_ours in rows:
        print(f"{addr}\t{pct:.1f}\t{name}\n    orig only: {only_orig}\n    ours only: {only_ours}")
    print(f"{len(rows)} functions call a different set of functions")


if __name__ == "__main__":
    main()
