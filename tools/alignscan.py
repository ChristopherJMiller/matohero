#!/usr/bin/env python3
"""List the clang exe's aligned SSE instructions whose memory operand is a global that isn't
16-aligned (docs/clang.md, "Alignment").

  tools/alignscan.py [build-clang/Bionicle.exe]

movaps and the legacy-encoded packed operations (mulps, andps, pxor, ...) fault unless their
memory operand is 16-aligned. clang emits them for `__declspec(align(16))` types (VuVec, VuMtx),
and the source reads plain NUMTXs and float[4] arrays through those types. This disassembles the
exe (llvm-objdump) and resolves every absolute address such an instruction names, alone or as
the displacement of an indexed operand, against the lld-link map beside it; a hit not 16-aligned
is a global the original kept 16-aligned and ours does not. Operands through a pointer show up
only at run time.
"""
import bisect
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OPS = ("movaps|movapd|movdqa|addps|subps|mulps|divps|andps|andnps|orps|xorps|minps|maxps|sqrtps|"
       "rcpps|rsqrtps|cmp\\w*ps|shufps|unpcklps|unpckhps|addpd|mulpd|subpd|paddd|pand|pandn|por|pxor|"
       "pshufd|cvtdq2ps|cvtps2dq|cvttps2dq|movntps|punpckldq|pcmpeqd|psubd|packssdw|pmaddwd")


def data_symbols(mapfile):
    syms = []
    for line in mapfile.read_text(errors="replace").splitlines():
        m = re.match(r"\s*([0-9a-f]{4}):[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{16})\s+(\S+)", line)
        if m and m.group(1) != "0001":
            syms.append((int(m.group(3), 16), m.group(2), m.group(4)))
    return sorted(syms)


def main():
    exe = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "build-clang" / "Bionicle.exe"
    syms = data_symbols(exe.with_suffix(".map"))
    addrs = [s[0] for s in syms]
    asm = subprocess.run(["llvm-objdump", "-d", "--no-show-raw-insn", str(exe)], capture_output=True,
                         text=True, check=True).stdout
    insn = re.compile(rf"^\s*([0-9a-f]+):\s+({OPS})\s+(.*)$")
    hits = {}
    for line in asm.splitlines():
        m = insn.match(line)
        if not m:
            continue
        for a, idx in re.findall(r"(?<![\w%-])0x([0-9a-f]{6,8})(\([^)]*\))?", m.group(3)):
            a = int(a, 16)
            k = bisect.bisect_right(addrs, a) - 1
            if a % 16 == 0 or k < 0:
                continue
            hits.setdefault(syms[k][1:], []).append(f"{m.group(1)} {m.group(2)} {a:#x}{idx}")
    for (name, obj), h in sorted(hits.items()):
        print(f"{name} ({obj}): {len(h)}: {', '.join(h[:3])}")
    print(f"{len(hits)} globals")


if __name__ == "__main__":
    main()
