#!/usr/bin/env python3
"""Compare two builds section by section: PE exes and DLLs, ELF files, COFF objects, or trees of objects.

  tools/seccmp.py A.exe B.exe        each PE section: same, or how many bytes differ; differences inside the
                                     debug directory and the records it points to (the link's timestamp, the
                                     PDB's GUID and age) are ignored, so two links of the same code compare same
  tools/seccmp.py A.elf B.elf        each allocated ELF section (an executable, a shared library or an object)
  tools/seccmp.py A.obj B.obj        a COFF object (clang-cl): code and data bytes per section, and relocations
  tools/seccmp.py OLD_DIR NEW_DIR    every .o/.obj under OLD_DIR against the same path under NEW_DIR (a build
                                     tree's CMakeFiles/, copied before a change): bytes per section, then
                                     relocations (offset and type; a renamed target symbol is reported apart)

  --only .text,.data   fail only when one of these sections differs (PE and ELF files)
  --names              with objects: list each renamed relocation target

Exit status: 0 the same (code and data; for objects, relocation layout too), 1 a difference, 2 an error.

Typical uses: a change meant to leave the MSVC build alone (port code, a seam that is empty under MSVC):
`tools/seccmp.py saved/Bionicle.exe build/Bionicle.exe` must say same for .text and .data (tools/gate.py
--same-exe does it); a source change that should be value-neutral on the port builds: copy the objects
first (`rsync -a --include='*/' --include='*.o' --exclude='*' build-linux/CMakeFiles/ OLD/`) and compare.
"""
import argparse
import struct
import sys
from pathlib import Path


def fail(msg):
    print(f"seccmp.py: {msg}", file=sys.stderr)
    sys.exit(2)


# PE ------------------------------------------------------------------------------------------------------

def pe_sections(b):
    """(sections [(name, vaddr, vsize, raw bytes)], ranges of rvas to ignore: the debug directory and its
    records)."""
    pe = struct.unpack_from("<I", b, 0x3c)[0]
    nsec = struct.unpack_from("<H", b, pe + 6)[0]
    optsz = struct.unpack_from("<H", b, pe + 20)[0]
    opt = pe + 24
    magic = struct.unpack_from("<H", b, opt)[0]
    ddir = opt + (96 if magic == 0x10b else 112)  # PE32 or PE32+
    dbg_rva, dbg_size = struct.unpack_from("<II", b, ddir + 6 * 8)
    secs = []
    off = opt + optsz
    for _ in range(nsec):
        name = b[off:off + 8].rstrip(b"\0").decode(errors="replace")
        vsize, vaddr, rsize, raddr = struct.unpack_from("<IIII", b, off + 8)
        secs.append((name, vaddr, vsize, b[raddr:raddr + rsize]))
        off += 40
    ignore = []
    if dbg_rva and dbg_size:
        ignore.append((dbg_rva, dbg_rva + dbg_size))
        for name, vaddr, vsize, raw in secs:
            if vaddr <= dbg_rva < vaddr + len(raw):
                for k in range(dbg_size // 28):
                    e = dbg_rva - vaddr + 28 * k
                    if e + 28 > len(raw):
                        break
                    size, rva = struct.unpack_from("<II", raw, e + 16)
                    if rva:
                        ignore.append((rva, rva + size))
    return secs, ignore


def compare_pe(a, b, only):
    sa, ia = pe_sections(a)
    sb, ib = pe_sections(b)
    ignore = ia + ib
    da = {s[0]: s for s in sa}
    db = {s[0]: s for s in sb}
    bad = False
    for name in [s[0] for s in sa] + [s[0] for s in sb if s[0] not in da]:
        if name not in da or name not in db:
            print(f"{name:8} only in {'A' if name in da else 'B'}")
            bad = bad or not only or name in only
            continue
        _, va1, vs1, r1 = da[name]
        _, va2, vs2, r2 = db[name]
        if r1 == r2 and va1 == va2 and vs1 == vs2:
            print(f"{name:8} same ({len(r1)} bytes)")
            continue
        if va1 != va2 or len(r1) != len(r2):
            print(f"{name:8} DIFF: at {va1:#x}/{va2:#x}, {len(r1)}/{len(r2)} bytes")
            bad = bad or not only or name in only
            continue
        diff = [i for i in range(len(r1)) if r1[i] != r2[i]]
        outside = [va1 + i for i in diff if not any(lo <= va1 + i < hi for lo, hi in ignore)]
        if not outside:
            print(f"{name:8} same but the debug directory's records ({len(diff)} bytes: timestamp, PDB GUID)")
            continue
        print(f"{name:8} DIFF: {len(outside)} bytes, the first at rva {outside[0]:#x}")
        bad = bad or not only or name in only
    return bad


# ELF and COFF ----------------------------------------------------------------------------------------------

def elf_parse(b):
    """{section: bytes} for allocated PROGBITS sections, {section: [(offset, type, symbol)]} for their REL
    relocations (ELF32 and ELF64, little-endian)."""
    is64 = b[4] == 2
    if is64:
        shoff = struct.unpack_from("<Q", b, 0x28)[0]
        shentsize, shnum, shstrndx = struct.unpack_from("<HHH", b, 0x3a)
    else:
        shoff = struct.unpack_from("<I", b, 0x20)[0]
        shentsize, shnum, shstrndx = struct.unpack_from("<HHH", b, 0x2e)
    secs = []
    for i in range(shnum):
        o = shoff + i * shentsize
        if is64:
            name, typ, flags, _, off, size, link, info = struct.unpack_from("<IIQQQQII", b, o)
        else:
            name, typ, flags, _, off, size, link, info = struct.unpack_from("<8I", b, o)
        secs.append((name, typ, flags, off, size, link, info))
    strtab = secs[shstrndx] if shstrndx < len(secs) else None

    def nm(o, tab):
        s = tab[3] + o
        return b[s:b.index(b"\0", s)].decode(errors="replace")

    syms = []
    symtab = next((s for s in secs if s[1] == 2), None)
    if symtab and not is64:
        st = secs[symtab[5]]
        for k in range(symtab[4] // 16):
            sname, _, _, info, _, shndx = struct.unpack_from("<IIIBBH", b, symtab[3] + k * 16)
            n = nm(sname, st) if sname else ""
            if not n and (info & 0xf) == 3 and shndx < len(secs):
                n = "[" + nm(secs[shndx][0], strtab) + "]"
            syms.append(n)
    data, rels = {}, {}
    for s in secs:
        name = nm(s[0], strtab) if strtab else str(len(data))
        if s[1] == 1 and s[2] & 2:  # PROGBITS, ALLOC
            data[name] = b[s[3]:s[3] + s[4]]
        elif s[1] == 9 and not is64 and s[6] < len(secs) and secs[s[6]][2] & 2:  # REL of an ALLOC section
            target = nm(secs[s[6]][0], strtab)
            out = []
            for k in range(s[4] // 8):
                off, info = struct.unpack_from("<II", b, s[3] + k * 8)
                out.append((off, info & 0xff, syms[info >> 8] if (info >> 8) < len(syms) else "?"))
            rels[target] = out
    return data, rels


def coff_parse(b):
    """The same for a COFF object, without debug, discardable and directive sections."""
    _, nsec, _, symptr, nsym, optsz, _ = struct.unpack_from("<HHIIIHH", b, 0)
    strbase = symptr + nsym * 18

    def sname(raw):
        if raw[:4] == b"\0\0\0\0":
            s = strbase + struct.unpack_from("<I", raw, 4)[0]
            return b[s:b.index(b"\0", s)].decode(errors="replace")
        return raw.rstrip(b"\0").decode(errors="replace")

    syms = []
    k = 0
    while k < nsym:
        raw = b[symptr + k * 18:symptr + k * 18 + 18]
        syms.append(sname(raw[:8]))
        syms.extend([""] * raw[17])
        k += 1 + raw[17]
    data, rels = {}, {}
    for i in range(nsec):
        o = 20 + optsz + i * 40
        name = sname(b[o:o + 8])
        _, _, rsize, rptr, relptr, _, nrel, _, ch = struct.unpack_from("<IIIIIIHHI", b, o + 8)
        if name.startswith(".debug") or ch & 0x02000000 or name.startswith(".drectve") or name == ".llvm_addrsig":
            continue
        key = f"{name}#{i}"
        data[key] = b[rptr:rptr + rsize] if rptr else b""
        rels[key] = [(struct.unpack_from("<I", b, relptr + j * 10)[0], struct.unpack_from("<H", b, relptr + j * 10 + 8)[0],
                      syms[struct.unpack_from("<I", b, relptr + j * 10 + 4)[0]]) for j in range(nrel)]
    return data, rels


def obj_parse(path):
    b = path.read_bytes()
    return elf_parse(b) if b[:4] == b"\x7fELF" else coff_parse(b)


def compare_objects(pa, pb, names):
    """('bytes' | 'symbols' | None, lines) for two objects."""
    da, ra = obj_parse(pa)
    db, rb = obj_parse(pb)
    diffs = [s for s in sorted(set(da) | set(db)) if da.get(s) != db.get(s)]
    if diffs:
        return "bytes", [f"BYTES {', '.join(diffs[:8])}"]
    out, layout = [], False
    for s in sorted(set(ra) | set(rb)):
        a, c = ra.get(s, []), rb.get(s, [])
        if [x[:2] for x in a] != [x[:2] for x in c]:
            layout = True
            out.append(f"relocation layout differs in {s}")
            continue
        out += [f"{s}+{x[0]:#x}: {x[2]} -> {y[2]}" for x, y in zip(a, c) if x[2] != y[2]]
    if layout:
        return "bytes", out
    if out:
        return "symbols", [f"SYMBOLS {len(out)}"] + (["    " + r for r in out] if names else [])
    return None, []


def compare_elf_files(a, b, only):
    da, _ = elf_parse(a)
    db, _ = elf_parse(b)
    bad = False
    for name in list(da) + [n for n in db if n not in da]:
        x, y = da.get(name), db.get(name)
        if x == y:
            print(f"{name:20} same ({len(x)} bytes)")
            continue
        if x is None or y is None:
            print(f"{name:20} only in {'A' if y is None else 'B'}")
        elif len(x) != len(y):
            print(f"{name:20} DIFF: {len(x)}/{len(y)} bytes")
        else:
            n = sum(1 for i in range(len(x)) if x[i] != y[i])
            print(f"{name:20} DIFF: {n} bytes")
        bad = bad or not only or name in only
    return bad


def compare_trees(old, new, names):
    objs = sorted(p.relative_to(old) for p in old.rglob("*") if p.suffix in (".o", ".obj"))
    if not objs:
        fail(f"no .o or .obj files under {old}")
    bad, renamed, missing = False, 0, 0
    for rel in objs:
        if not (new / rel).exists():
            print(f"missing in new: {rel}")
            missing += 1
            continue
        kind, lines = compare_objects(old / rel, new / rel, names)
        if kind == "bytes":
            bad = True
        elif kind == "symbols":
            renamed += 1
        if lines:
            print(f"{rel}: " + "\n".join(lines))
    print(f"{len(objs)} objects compared; {'bytes differ' if bad else 'code and data the same'}; "
          f"{renamed} with renamed symbols; {missing} missing in new")
    return bad or missing


def main():
    ap = argparse.ArgumentParser(prog="tools/seccmp.py", description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("a")
    ap.add_argument("b")
    ap.add_argument("--only", default="", help="comma-separated sections whose difference fails (default: any)")
    ap.add_argument("--names", action="store_true", help="objects: list renamed relocation targets")
    args = ap.parse_args()
    a, b = Path(args.a), Path(args.b)
    only = {s for s in args.only.split(",") if s}
    for p in (a, b):
        if not p.exists():
            fail(f"{p}: no such file or folder")
    if a.is_dir() != b.is_dir():
        fail("give two files or two folders")
    if a.is_dir():
        return 1 if compare_trees(a, b, args.names) else 0
    ba, bb = a.read_bytes(), b.read_bytes()
    if ba[:2] == b"MZ" and bb[:2] == b"MZ":
        return 1 if compare_pe(ba, bb, only) else 0
    if ba[:4] == b"\x7fELF" and bb[:4] == b"\x7fELF":
        et = struct.unpack_from("<H", ba, 16)[0]
        if et == 1:  # relocatable: relocations too
            kind, lines = compare_objects(a, b, args.names)
            print("\n".join(lines) if lines else "code, data and relocations the same")
            return 1 if kind == "bytes" else 0
        return 1 if compare_elf_files(ba, bb, only) else 0
    if ba[:2] == bb[:2] and ba[:2] in (b"\x4c\x01", b"\x64\x86"):  # COFF object, i386 or x86-64
        kind, lines = compare_objects(a, b, args.names)
        print("\n".join(lines) if lines else "code, data and relocations the same")
        return 1 if kind == "bytes" else 0
    fail("not two PE, ELF or COFF files of the same kind")


if __name__ == "__main__":
    sys.exit(main())
