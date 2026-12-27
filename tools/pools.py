#!/usr/bin/env python3
"""Reserve the memory of the big pools whose first element is all the source declares (and fill
the gaps of a block laid out as the original).

The renderer's and the debris code's pools (nurndr_itemdata: 0x4000 entries, 7 MB; nurndr_dwa_pool:
31 MB; ...) are declared with one element: reccmp reads any immediate that falls inside a declared
array as an offset into it, so full-size declarations would cost matches (nurndr.c's comments).
The code indexes far past that first element, so a runnable exe needs the rest reserved right after
it, invisible to reccmp. Each pool's head is put in its own uninitialised section by
`#pragma bss_seg(".bhp$NNa")` in its source; this script writes build/gen/pools.obj, a COFF object
with an uninitialised section ".bhp$NNb" of the pool's remaining size and no symbols (nor debug
information, so nothing in the PDB). The linker sorts the grouped sections by name, so each rest
follows its head in the image's .bhp section. tools/build.py links the object.

The clang builds don't do the same. clang ignores bss_seg for C's tentative definitions (they are
completed at the end of the file, after `#pragma bss_seg()`), and a section it is given, by the
pragma (C++) or by attribute, is an initialised one: lld-link keys output sections by name and
characteristics, so such a head never lands next to an uninitialised rest (clang2 checked the map:
heads in .data, rests and fillers in sections of their own). Nothing reads the source's one-element
declarations there, so under __clang__ each pool is declared whole, sized from this table:
--header writes it as `#define BH_POOL_BYTES_<name> <extent>`, which both clang builds force-include
(CMakeLists.txt, cmake/linux.cmake), the same for every object format. The feature block is cleared
global by global under __clang__ (PCInitGraphicsCaps). So no clang build links an object from here.
The header also gives each pool's element count in the original (`BH_POOL_COUNT_<name>`, the extent
over cl's element size, rounded up) and `BH_POOL(name, type)`, the declared length: the extent over
the element's size where pointers are 4 bytes, the count where they are 8, since elements holding
pointers grow there and the code indexes by count (0x4000 render items; docs/64bit.md 5, step 9).

  tools/pools.py                 write build/gen/pools.obj
  tools/pools.py --out PATH      write the object to PATH instead
  tools/pools.py --header PATH   write the pools' extents as a C header
  tools/pools.py --list          the pools and their sizes
"""
import argparse
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "build" / "gen" / "pools.obj"

# index (the NN of .bhp$NNa/.bhp$NNb), the pool's head, the original's extent in bytes (from its
# address to the next global), which is reserved after the head (one element more than needed), and
# the size of its element in the original (cl's layout).
POOLS = [
    (1, "nurndr_items", 0xe0000, 0x38),       # 0x4000 NURNDRITEMs (nu3d/pc/nurndr.c)
    (2, "nurndr_itemdata", 0x6c0090, 0x1b0),  # 0x4000 NURNDRITEMGEOMs
    (3, "nurndr_mtx_pool", 0x60000, 0x40),    # 0x1800 NUMTXs
    (4, "nurndr_alpha_pool", 0xc000, 4),      # floats
    (5, "nurndr_dwa_pool", 0x1e57800, 1),     # 0xef00 elements of 0x208 bytes, indexed in bytes
    (6, "debris_verts", 0x258000, 0x18),      # 100000 DEBRISVTXs (gamelib/pc/debris_pc.c)
    (7, "debris_batches", 0x45000, 0x228),    # up to 0x200 DEBRISBATCHes
    (8, "pc_faceon_verts", 0x23280, 0x18),    # the sprites' vertices (nu3d/pc/nurndritem.cpp)
]

# The same object also fills the gaps of a block that code clears or copies whole but the source
# declares as separate globals: PCInitGraphicsCaps (nuwin32/pcapi.cpp) memsets the 0x98 bytes from
# pc_hw_feature_5 (0x3513da8). Each of the block's globals is put in a section named after its
# original address (`#pragma bss_seg(".bhf$da8")`), so the linker lays them out in the original's
# order; these uninitialised sections stand for the words between them no source declares yet.
# (section, size in bytes)
FILLERS = [
    (".bhf$dd4", 0x14),
    (".bhf$df0", 0x18),
    (".bhf$e10", 0x4),
]

IMAGE_FILE_MACHINE_I386 = 0x14c
# uninitialised data, read/write; aligned to 16 (the pools) or 4 bytes (the block's ints)
CHARACTERISTICS_BSS = 0x00000080 | 0x40000000 | 0x80000000
ALIGN_4, ALIGN_16 = 0x00300000, 0x00500000


def coff(sections):
    out = struct.pack("<HHIIIHH", IMAGE_FILE_MACHINE_I386, len(sections), 0, 0, 0, 0, 0)
    for name, size, align in sections:
        name = name.encode()
        assert len(name) <= 8
        out += struct.pack("<8sIIIIIIHHI", name.ljust(8, b"\0"), 0, 0, size, 0, 0, 0, 0, 0,
                           CHARACTERISTICS_BSS | align)
    return out


def write(out, data):
    out = Path(out)
    out.parent.mkdir(parents=True, exist_ok=True)
    if not out.exists() or out.read_bytes() != data:
        out.write_bytes(data)
    return out


def generate(out=OUT):
    return write(out, coff([(f".bhp${idx:02d}b", size, ALIGN_16) for idx, _, size, _ in POOLS] +
                           [(name, size, ALIGN_4) for name, size in FILLERS]))


def header():
    lines = ["/* Generated by tools/pools.py: each pool's extent in the original, in bytes, for the builds",
             " * that declare the pools whole (__clang__). */", "#pragma once"]
    lines += [f"#define BH_POOL_BYTES_{name} {size:#x}" for _, name, size, _ in POOLS]
    lines += ["/* Each pool's element count in the original: the extent over cl's element size, rounded up. */"]
    lines += [f"#define BH_POOL_COUNT_{name} {-(-size // elem):#x}" for _, name, size, elem in POOLS]
    lines += ["/* A pool's declared length: the original's extent where pointers are 4 bytes, its element count",
              " * where they are 8 (elements holding pointers grow; the code indexes by count). */",
              "#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ != 4",
              "#define BH_POOL(name, type) BH_POOL_COUNT_##name",
              "#else",
              "#define BH_POOL(name, type) (BH_POOL_BYTES_##name / sizeof(type))",
              "#endif"]
    return ("\n".join(lines) + "\n").encode()


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--list", action="store_true")
    ap.add_argument("--out", type=Path, default=OUT, help="the object to write (default build/gen/pools.obj)")
    ap.add_argument("--header", type=Path, help="write the pools' extents as a C header to this path instead")
    args = ap.parse_args()
    if args.header:
        print(write(args.header, header()))
    elif args.list:
        for idx, name, size, elem in POOLS:
            print(f".bhp${idx:02d}a/b {name:20} {size:#x} ({-(-size // elem):#x} elements of {elem:#x})")
        for name, size in FILLERS:
            print(f"{name:9} filler {size:#x}")
    else:
        print(generate(args.out))
