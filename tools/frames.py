#!/usr/bin/env python3
"""List functions whose stack frame differs in size from the original's.

  tools/frames.py [--min 0] [--max 99.999] [--all]      after tools/build.py and a reccmp --json run

A frame of another size shifts every `[esp+N]` after the prologue, so a function whose frame
is short or long scores low however close its code is (FireBullet, ClipQuadToBoxFace,
GetManifoldBoxBox on 2026-11-28). The prologue's frame is read from both exes: `sub esp, N`
(or `push ecx` for 4 bytes) plus 4 bytes per callee-saved register pushed (a frame 4 bytes
bigger with one register fewer saved leaves the locals at the same `[esp+N]`), with `and esp,
-16` marking an aligned frame. Listed by the bytes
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
        """(frame bytes, aligned, callee-saved pushes) from the prologue's first instructions."""
        off = addr - self.base
        size, aligned, pushes = 0, False, 0
        insns = list(self.md.disasm(self.img[off:off + 96], addr))
        for i, ins in enumerate(insns):
            if i > 16 or ins.mnemonic in ("call", "ret", "jmp") or ins.mnemonic.startswith("j"):
                break
            if ins.mnemonic == "and" and ins.op_str.startswith("esp,"):
                aligned = True
            elif ins.mnemonic == "sub" and ins.op_str.startswith("esp,") and not size:
                size = int(ins.op_str.split(",")[1], 0)
            elif ins.mnemonic == "push" and ins.op_str == "ecx" and i == 0:
                size = 4
            elif ins.mnemonic == "push" and ins.op_str in ("ebx", "esi", "edi", "ebp"):
                frame_pointer = (ins.op_str == "ebp" and i + 1 < len(insns)
                                 and insns[i + 1].mnemonic == "mov" and insns[i + 1].op_str == "ebp, esp")
                if not frame_pointer:
                    pushes += 1
        return size, aligned, pushes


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
        fo, ao, po = orig.frame(a)
        fr, ar, pr = ours.frame(int(e["recomp"], 16))
        # Listed when the frame itself differs and the saved registers don't make up for it:
        # a frame 4 bytes bigger with one register fewer saved puts the locals at the same
        # [esp+N] (GenWeapon::Render), and the same frame with another number of saved
        # registers is a register-allocation difference, not a missing or extra local.
        same = (fo == fr or fo + 4 * po == fr + 4 * pr) and ao == ar
        if same and not args.all:
            continue
        stake = int(sizes.get(a, 0) * (1 - e.get("matching", 0)))
        rows.append((stake, e["address"], pct, e["name"], fo, ao, po, fr, ar, pr))
    rows.sort(reverse=True)
    for stake, addr, pct, name, fo, ao, po, fr, ar, pr in rows:
        delta = (fr + 4 * pr) - (fo + 4 * po)
        al = "" if ao == ar else f"  aligned: orig {'yes' if ao else 'no'}, ours {'yes' if ar else 'no'}"
        sv = "" if po == pr else f"  saved regs: orig {po}, ours {pr}"
        print(f"{addr} {pct:5.1f}% {stake:5d}B  orig {fo:#x} ours {fr:#x} ({delta:+#x}){al}{sv}  {name}")
    print(f"{len(rows)} functions; {sum(r[0] for r in rows)} unmatched bytes in them")


if __name__ == "__main__":
    main()
