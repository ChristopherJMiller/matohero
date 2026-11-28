#!/usr/bin/env python3
"""List functions whose stack frame differs in size from the original's.

  tools/frames.py [--min 0] [--max 99.999] [--all]      after tools/build.py and a reccmp --json run

A frame of another size shifts every `[esp+N]` after the prologue, so a function whose frame
is short or long scores low however close its code is (FireBullet, ClipQuadToBoxFace,
GetManifoldBoxBox on 2026-11-28). The prologue's frame is read from both exes: `sub esp, N`
(or `push ecx` for 4 bytes), with `and esp, -16` marking an aligned frame. Listed by the bytes
at stake (the original's size times the unmatched fraction), with the delta: a multiple of 16
is usually a missing or extra `VuVec`/`VuMtx` temporary or a PS2 local (orig/ps2proto/stdump/
functions.cpp lists the PS2's), 4 or 8 a scalar local or an aligned frame's padding; an
aligned frame on one side only is an unused PS2 `VuVec` local (docs/matching.md).

--all also lists functions whose frame matches (to check a fix)."""
import argparse
import csv
import json
from pathlib import Path

import capstone
import pefile

ROOT = Path(__file__).resolve().parent.parent
LIBRARY_START = 0x5B4A34


class Exe:
    def __init__(self, path):
        self.pe = pefile.PE(str(path), fast_load=True)
        self.base = self.pe.OPTIONAL_HEADER.ImageBase
        self.img = self.pe.get_memory_mapped_image()
        self.md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)

    def frame(self, addr):
        """(frame bytes, aligned) from the prologue's first instructions."""
        off = addr - self.base
        size, aligned = 0, False
        for i, ins in enumerate(self.md.disasm(self.img[off:off + 64], addr)):
            if i > 12 or ins.mnemonic in ("call", "ret", "jmp") or ins.mnemonic.startswith("j"):
                break
            if ins.mnemonic == "and" and ins.op_str.startswith("esp,"):
                aligned = True
            elif ins.mnemonic == "sub" and ins.op_str.startswith("esp,"):
                size = int(ins.op_str.split(",")[1], 0)
                break
            elif ins.mnemonic == "push" and ins.op_str == "ecx" and i == 0:
                size = 4
                break
        return size, aligned


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--min", type=float, default=0.0)
    ap.add_argument("--max", type=float, default=99.999)
    ap.add_argument("--all", action="store_true")
    args = ap.parse_args()
    orig, ours = Exe(ROOT / "orig" / "Bionicle.exe"), Exe(ROOT / "build" / "Bionicle.exe")
    sizes = {int(r["address"], 16): int(r["size"]) for r in csv.DictReader(open(ROOT / "ghidra" / "export" / "functions.csv"))}
    ident_path = ROOT / "build" / "offset_identical.json"
    ident = json.load(open(ident_path)) if ident_path.exists() else []
    ident = {int(a, 16) if isinstance(a, str) else a for a in (ident if isinstance(ident, list) else ident)}
    rows = []
    for e in json.load(open(ROOT / "build" / "report.json"))["data"]:
        a = int(e["address"], 16)
        pct = 100 * e.get("matching", 0)
        if (a >= LIBRARY_START or not e.get("recomp") or e.get("stub") or e.get("effective") or a in ident
                or not args.min <= pct <= args.max):
            continue
        fo, ao = orig.frame(a)
        fr, ar = ours.frame(int(e["recomp"], 16))
        if fo == fr and ao == ar and not args.all:
            continue
        stake = int(sizes.get(a, 0) * (1 - e.get("matching", 0)))
        rows.append((stake, e["address"], pct, e["name"], fo, ao, fr, ar))
    rows.sort(reverse=True)
    for stake, addr, pct, name, fo, ao, fr, ar in rows:
        delta = fr - fo
        al = "" if ao == ar else f"  aligned: orig {'yes' if ao else 'no'}, ours {'yes' if ar else 'no'}"
        print(f"{addr} {pct:5.1f}% {stake:5d}B  orig {fo:#x} ours {fr:#x} ({delta:+#x}){al}  {name}")
    print(f"{len(rows)} functions; {sum(r[0] for r in rows)} unmatched bytes in them")


if __name__ == "__main__":
    main()
