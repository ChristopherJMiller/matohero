#!/usr/bin/env python3
"""The original's binary data blobs, extracted at build time into build/gen/ for the sources that
include them (tools/build.py runs this first).

Some of the exe's data is opaque bytes rather than a table worth writing out as source: the
compiled D3DX effects, the built-in font, the shader builder's HLSL text. Like the game's other
files (orig/, gitignored), they stay out of git: each source defines its global with an
initialiser that includes build/gen/<name>.inc by a path relative to itself, and this script
writes those files from orig/Bionicle.exe (the same bytes, as a C initialiser list).

  tools/blobs.py             write any missing or stale build/gen/*.inc
  tools/blobs.py --out DIR   write them into DIR instead
  tools/blobs.py --check     list the blobs and whether each is up to date

The .inc files are plain C, the same for every compiler and object format. The clang build
(CMakeLists.txt) writes its own into build-clang/gen and serves them at the path the sources
include (build/gen/<name>.inc) through a VFS overlay, so it never writes to build/.
"""
import argparse
import hashlib
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ORIG = ROOT / "orig" / "Bionicle.exe"
GEN = ROOT / "build" / "gen"

# name, original address, size in bytes. The names are the globals' (the .inc is named after it).
BLOBS = [
    ("pc_effect_1_data", 0x5e35b0, 0xeb0),
    ("pc_effect_3_data", 0x5e4460, 0xedc),
    ("pc_effect_8_data", 0x5e5340, 0x6c8),
    ("pc_effect_5_data", 0x5e5a08, 0xb64),
    ("pc_effect_4_data", 0x5e6570, 0x22a4),
    ("pc_effect_6_data", 0x5e8818, 0xaf4),
    ("sysfont", 0x611d90, 18736),
    ("nu_shader_source", 0x61a958, 116226),
    # Unreferenced .data after pc_quality_table_b, which PCSetQualityLevel reads past its tables (port builds,
    # docs/linux.md 1.22): 12 shorts and 17 floats.
    ("pc_quality_after", 0x618c6c, 0x5c),
]


def sections(data):
    """(virtual address, raw offset, raw size, virtual size) of each section of a PE image."""
    pe = int.from_bytes(data[0x3c:0x40], "little")
    nsec = int.from_bytes(data[pe + 6:pe + 8], "little")
    opt = int.from_bytes(data[pe + 20:pe + 22], "little")
    base = int.from_bytes(data[pe + 24 + 28:pe + 24 + 32], "little")
    out = []
    for i in range(nsec):
        s = pe + 24 + opt + 40 * i
        vsize, va, rsize, roff = (int.from_bytes(data[s + o:s + o + 4], "little") for o in (8, 12, 16, 20))
        out.append((base + va, roff, rsize, vsize))
    return out


def read(data, secs, va, size):
    for sva, roff, rsize, vsize in secs:
        if sva <= va and va + size <= sva + max(rsize, vsize):
            off = va - sva
            chunk = data[roff + off:roff + min(off + size, rsize)]
            return chunk + b"\0" * (size - len(chunk))
    sys.exit(f"tools/blobs.py: {va:#x}+{size:#x} is not inside one section of {ORIG}")


def render(blob):
    lines = []
    for i in range(0, len(blob), 16):
        lines.append(",".join(f"0x{b:02x}" for b in blob[i:i + 16]) + ",")
    return "\n".join(lines) + "\n"


def generate(check=False, gen=GEN):
    if not ORIG.exists():
        sys.exit(f"tools/blobs.py: {ORIG} missing (tools/extract_orig.py)")
    data = ORIG.read_bytes()
    secs = sections(data)
    gen = Path(gen)
    gen.mkdir(parents=True, exist_ok=True)
    for name, va, size in BLOBS:
        text = render(read(data, secs, va, size))
        out = gen / f"{name}.inc"
        fresh = out.exists() and out.read_text() == text
        if check:
            print(f"{name:20} {va:#x} {size:6} {'ok' if fresh else 'stale'} "
                  f"{hashlib.sha1(text.encode()).hexdigest()[:12]}")
        elif not fresh:
            out.write_text(text)


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--out", type=Path, default=GEN, help="the directory to write (default build/gen)")
    args = ap.parse_args()
    generate(args.check, args.out)
