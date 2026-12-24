#!/usr/bin/env python3
"""Check that the C the clang builds compile in place of the game's inline asm gives the asm's results
(docs/64bit.md 3.1, step 3). i686 Linux, in the dev shell; writes only under --out.

  tools/asmeq.py [--out DIR] [--quick] [--only mag,xform,cpuid]

Each test program (tools/asmeq/) is built twice with the Linux build's game flags (cmake/linux.cmake),
once as the clang builds compile the source (the C) and once with __clang__ undefined after the system
headers (cl's branch of each seam: the asm, which clang's -fms-extensions compiles too), and the two
outputs are compared record by record:

  mag     VuVec::Magnitude (src/gameapi/DynoSDK/VuVec.cpp). Its C is VuVec.h's bh_vu_magnitude, which
          every VU_MAGNITUDE macro and VuVecLength-style inline of the clang builds calls, and the asm is
          the sequence each of them has. 256 x 1024 vectors of every kind of float (game-sized, any bit
          pattern, tiny, huge, specials), each under 7 MXCSR modes (the four roundings, FTZ, DAZ, both).
  xform   NuVecMtxTransformOutcodePC (src/nu2api/nu3d/pc/nurndr.c, cut out with its outcode tables):
          the transformed points and the outcodes, 8192 cases (1 to 8 points; matrices, points, near
          clip, zx, zy and the farclip lanes of every kind; one in eight in place) x 7 MXCSR modes.
  cpuid   CpuDetectFeatures (src/nu2api/nuwin32/cpuid.cpp): on this CPU, and on made-up ones (Intel, AMD,
          Cyrix, another vendor and near misses of the three, each with 8 leaf-0 maxima, 7 leaf-0x80000000
          maxima and 64 random leaf-1 and -0x80000001 answers; and no CPUID): every global it writes.

A result word that differs only in a NaN's payload or sign (both words NaN) is counted apart: LLVM may
swap the operands of a commutative add or multiply, and SSE returns the first operand's NaN when both are
NaN. Anything else is a difference, and so are inputs that don't match (the harness's own check).
--quick runs an eighth of the cases; --c-flags adds flags to the C builds only (`--c-flags="-mfma
-ffp-contract=fast"` shows what fused multiply-adds would change). Exit status: 0 identical (NaN payloads apart), 1 a difference, 2 a
build or run failed.
"""
import argparse
import re
import shutil
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HARNESS = ROOT / "tools" / "asmeq"

# cmake/linux.cmake's BH_LINUX_LANG_FLAGS and BH_GAME_FLAGS, as the game's objects are compiled
# (position-independent, clang's default). The asm builds add ASM_FLAGS: the asm addresses globals
# absolutely, which only links without PIC; the programs are linked -no-pie.
FLAGS = ["-O2", "-fms-extensions", "-fwrapv", "-fno-delete-null-pointer-checks", "-fno-strict-aliasing",
         "-fno-threadsafe-statics", "-march=pentium4", "-mfpmath=sse", "-malign-double",
         "-mms-bitfields", "-mno-implicit-float", "-Wno-ignored-pragmas", "-Wno-ignored-attributes",
         "-Wno-unknown-pragmas", "-Wno-incompatible-ms-struct", "-Wno-builtin-macro-redefined",
         "-include", str(ROOT / "port/include/bh-linux.h")]
ASM_FLAGS = ["-fno-pic"]
CFLAGS = ["-std=gnu89", "-Wno-error=implicit-function-declaration"]
CXXFLAGS = ["-std=gnu++14", "-fno-rtti"]
INCLUDES = [f"-I{ROOT / d}" for d in ("tools/asmeq", "src/gameapi/DynoSDK", "src/gameapi", "src/nu2api/nucore",
                                      "src/nu2api/numath", "src/nu2api/nu3d", "port/include")]

# Included first in an asm build: the system headers the files use, then __clang__ goes, so each
# seam takes cl's branch (undefining it on the command line breaks glibc's and libstdc++'s headers).
PRE_ASM = """#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>
#undef __clang__
"""


class Fail(Exception):
    pass


def run(cmd, log):
    log.write("$ " + " ".join(str(c) for c in cmd) + "\n")
    p = subprocess.run([str(c) for c in cmd], capture_output=True, text=True)
    log.write(p.stdout + p.stderr)
    if p.returncode:
        raise Fail(f"failed ({p.returncode}): {' '.join(str(c) for c in cmd)}\n{p.stderr[-3000:]}")


def tools():
    cc, cxx = shutil.which("i686-linux-gnu-clang"), shutil.which("i686-linux-gnu-clang++")
    if not cc or not cxx:
        raise Fail("i686-linux-gnu-clang(++) not on PATH: run in the dev shell")
    return cc, cxx


def cut_xform(out):
    """nurndr.c's outcode tables and NuVecMtxTransformOutcodePC, as they are in the source."""
    lines = (ROOT / "src/nu2api/nu3d/pc/nurndr.c").read_text().splitlines()
    start = next(i for i, l in enumerate(lines) if l.startswith("typedef __declspec(align(16)) union pcvu4_s"))
    fn = next(i for i, l in enumerate(lines) if l.startswith("void NuVecMtxTransformOutcodePC("))
    end = next(i for i in range(fn, len(lines)) if lines[i] == "}")
    (out / "nurndr_xform.inc").write_text("\n".join(lines[start:end + 1]) + "\n")


def nan(w):
    return (w & 0x7f800000) == 0x7f800000 and (w & 0x7fffff) != 0


class Tally:
    def __init__(self, name):
        self.name, self.records, self.nan, self.diffs, self.bad_input = name, 0, 0, [], 0

    def word(self, a, b, where):
        if a == b:
            return
        if nan(a) and nan(b):
            self.nan += 1
        else:
            self.diffs.append(f"{where}: asm {a:08x} C {b:08x}")

    def report(self):
        ok = not self.diffs and not self.bad_input
        s = f"{self.name}: {self.records} records, " + ("IDENTICAL" if ok else "DIFFERENT")
        if self.nan:
            s += f" ({self.nan} result words differ only in a NaN's payload or sign)"
        if self.bad_input:
            s += f"; {self.bad_input} records whose inputs differ (harness error)"
        if self.diffs:
            s += f"; {len(self.diffs)} words differ:\n" + "\n".join("  " + d for d in self.diffs[:20])
        return ok, s


def compare(name, a, b, words, inputs, fields):
    """Records of `words` u32: the first `inputs` must be equal, the rest are results (named by fields)."""
    t = Tally(name)
    size = words * 4
    if len(a) != len(b) or len(a) % size:
        raise Fail(f"{name}: outputs of {len(a)} and {len(b)} bytes")
    t.records = len(a) // size
    if a == b:
        return t
    for r in range(t.records):
        ra, rb = a[r * size:(r + 1) * size], b[r * size:(r + 1) * size]
        if ra == rb:
            continue
        wa, wb = struct.unpack(f"<{words}I", ra), struct.unpack(f"<{words}I", rb)
        if wa[:inputs] != wb[:inputs]:
            t.bad_input += 1
            continue
        for i in range(inputs, words):
            t.word(wa[i], wb[i], f"record {r} ({' '.join(f'{x:08x}' for x in wa[:min(inputs, 8)])}) {fields(i)}")
    return t


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--out", type=Path, default=ROOT / "build/scratch/asmeq", help="build folder (default build/scratch/asmeq)")
    ap.add_argument("--quick", action="store_true", help="an eighth of the cases")
    ap.add_argument("--only", default="mag,xform,cpuid", help="comma-separated tests (default all)")
    ap.add_argument("--c-flags", default="", help="extra compiler flags for the C builds only")
    args = ap.parse_args()
    only = set(args.only.split(","))
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    (out / "pre_asm.h").write_text(PRE_ASM)
    pre = ASM_FLAGS + ["-include", str(out / "pre_asm.h")]
    results = []
    with open(out / "build.log", "w") as log:
        try:
            cc, cxx = tools()
            base = FLAGS + INCLUDES
            cflags = args.c_flags.split()
            if "mag" in only:
                vv = ROOT / "src/gameapi/DynoSDK/VuVec.cpp"
                run([cxx] + base + CXXFLAGS + cflags + ["-c", vv, "-o", out / "vv_c.o"], log)
                run([cxx] + base + CXXFLAGS + pre + ["-c", vv, "-o", out / "vv_asm.o"], log)
                run([cxx] + base + CXXFLAGS + ["-c", HARNESS / "mag.cpp", "-o", out / "mag.o"], log)
                for v in ("c", "asm"):
                    run([cxx, "-no-pie", out / "mag.o", out / f"vv_{v}.o", "-o", out / f"mag_{v}"], log)
                n = "32" if args.quick else "256"
                a = subprocess.run([out / "mag_asm", n], capture_output=True, check=True).stdout
                b = subprocess.run([out / "mag_c", n], capture_output=True, check=True).stdout
                results.append(compare("mag", a, b, 6, 5, lambda i: "magnitude"))
            if "xform" in only:
                cut_xform(out)
                for v, extra in (("c", cflags), ("asm", ASM_FLAGS + ["-DASMEQ_ASM"])):
                    run([cc] + base + CFLAGS + [f"-I{out}"] + extra + ["-c", HARNESS / "xform.c", "-o", out / f"xform_{v}.o"], log)
                    run([cc, "-no-pie", out / f"xform_{v}.o", "-o", out / f"xform_{v}"], log)
                n = "1024" if args.quick else "8192"
                a = subprocess.run([out / "xform_asm", n], capture_output=True, check=True).stdout
                b = subprocess.run([out / "xform_c", n], capture_output=True, check=True).stdout

                def field(i):
                    i -= 51
                    return f"point {i % 4 + 4 * (i // 12)} {'xyz'[i // 4 % 3]}" if i < 24 else f"outcode {i - 24}"
                results.append(compare("xform", a, b, 83, 51, field))
            if "cpuid" in only:
                cp = ROOT / "src/nu2api/nuwin32/cpuid.cpp"
                fake_asm = ["-include", str(HARNESS / "fake_asm.h"), "-Dcpuid=call bh_fake_cpuid", "-Dpopfd=call bh_fake_popfd"]
                builds = {"c_real": cflags, "asm_real": pre, "c_fake": cflags + ["-include", str(HARNESS / "fake_c.h")],
                          "asm_fake": pre + fake_asm}
                run([cxx] + base + CXXFLAGS + ["-c", HARNESS / "cpuidt.cpp", "-o", out / "cpuidt.o"], log)
                for v, extra in builds.items():
                    run([cxx] + base + CXXFLAGS + extra + ["-c", cp, "-o", out / f"cpuid_{v}.o"], log)
                    run([cxx, "-no-pie", out / "cpuidt.o", out / f"cpuid_{v}.o", "-o", out / f"cpuid_{v}"], log)
                rounds = "8" if args.quick else "64"
                names = ("vendor amd_3dnow sse sse2 has_cpuid max_level type family model stepping fpu vme de pse tsc "
                         "msr pae mce cx8 apic mtrr pge mca cmov mmx detected ext_max ext_features brand_id").split()
                names += [f"vendor_string[{4 * k}]" for k in range(4)]
                for mode in ("real", "fake"):
                    a = subprocess.run([out / f"cpuid_asm_{mode}", mode, rounds], capture_output=True, check=True).stdout
                    b = subprocess.run([out / f"cpuid_c_{mode}", mode, rounds], capture_output=True, check=True).stdout
                    t = compare(f"cpuid ({'this CPU' if mode == 'real' else 'made-up CPUs'})", a, b, 33, 0,
                                lambda i: "cpu_" + names[i])
                    results.append(t)
        except (Fail, subprocess.CalledProcessError) as e:
            print(f"asmeq.py: {e}", file=sys.stderr)
            print(f"(log: {out / 'build.log'})", file=sys.stderr)
            return 2
    ok = True
    for t in results:
        good, s = t.report()
        ok &= good
        print(s)
    print("ASMEQ PASS" if ok else "ASMEQ FAIL")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
