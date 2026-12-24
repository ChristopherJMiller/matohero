"""Score a compiled variant of one function exactly as reccmp would, without linking.

reccmp compares the original's bytes with the linked exe's bytes, both sanitised by its own
ParseAsm (addresses replaced by entity names from its database, or numbered placeholders),
then takes difflib's ratio. A bare object has unresolved relocations, so this module links
the function by hand:

  * the baseline object (build/obj/..., the one the exe was linked from) tells, for every
    relocation in the function, which linked address its symbol has: the exe's bytes at the
    relocation site minus the in-place addend (REL32 calls add the site's address);
  * a variant's relocations are patched with those addresses (same symbol, same address);
    a symbol the baseline doesn't use is looked up in the link map, else gets a fresh
    address no entity covers (so it shows as a numbered placeholder, as an unnamed one does);
  * references into the function's own range (jump tables, labels) go to recomp_addr + offset;
  * the patched bytes are parsed and diffed with reccmp's own ParseAsm / name lookup /
    SequenceMatcher / effective-match code, against the original's bytes read the same way.

Loading reccmp's database takes a few seconds; a Scorer does it once.
"""
import argparse
import logging
import os
import sys
import re
import struct
from pathlib import Path

import softgpu  # noqa: E402  software rendering only, for every program this tool starts
softgpu.apply()

ROOT = Path(__file__).resolve().parent.parent
IMAGE_REL_I386_DIR32 = 6
IMAGE_REL_I386_REL32 = 0x14
FAKE_BASE = 0x7E000000


class Obj:
    """The parts of a COFF object needed to cut one function out."""

    def __init__(self, path):
        self.data = data = Path(path).read_bytes()
        nsect = struct.unpack_from("<H", data, 2)[0]
        opt = struct.unpack_from("<H", data, 16)[0]
        sym_ptr, nsyms = struct.unpack_from("<II", data, 8)
        self.sections = []  # (name, ptr, size, rptr, nrel, flags)
        strtab = sym_ptr + nsyms * 18
        for s in range(nsect):
            hdr = 20 + opt + s * 40
            name = data[hdr:hdr + 8].rstrip(b"\0").decode("latin-1")
            size, ptr, rptr = struct.unpack_from("<III", data, hdr + 16)
            nrel = struct.unpack_from("<H", data, hdr + 32)[0]
            flags = struct.unpack_from("<I", data, hdr + 36)[0]
            self.sections.append((name, ptr, size, rptr, nrel, flags))
        self.syms = {}  # index -> (name, value, section, type, storage)
        i = 0
        while i < nsyms:
            off = sym_ptr + i * 18
            raw = data[off:off + 8]
            if raw[:4] == b"\0\0\0\0":
                so = struct.unpack_from("<I", raw, 4)[0]
                name = data[strtab + so:data.index(b"\0", strtab + so)].decode("latin-1")
            else:
                name = raw.rstrip(b"\0").decode("latin-1")
            value, section, typ, storage, naux = struct.unpack_from("<IhHBB", data, off + 8)
            self.syms[i] = (name, value, section, typ, storage)
            i += 1 + naux
        self.by_name = {}
        for i, (name, value, section, typ, storage) in self.syms.items():
            if section > 0:
                self.by_name.setdefault(name, i)

    def find(self, names, short=None):
        for n in names:
            if n in self.by_name:
                return self.by_name[n]
        if short:
            cands = [i for n, i in self.by_name.items()
                     if self.syms[i][3] == 0x20 and (n.startswith(f"?{short}@") or n.startswith(f"_{short}@")
                                                     or n in (short, "_" + short))]
            if len(cands) == 1:
                return cands[0]
        return None

    def function(self, index):
        """(code bytes, [(offset, symbol name, reloc type, addend)], section, start, end)
        for the function symbol at this index. The extent ends at the next function symbol
        of the section or the section's end, minus int3 padding."""
        name, value, sec, typ, storage = self.syms[index]
        sname, ptr, size, rptr, nrel, flags = self.sections[sec - 1]
        end = size
        for n, v, s, t, st in self.syms.values():
            if s == sec and t == 0x20 and v > value:
                end = min(end, v)
        code = self.data[ptr + value:ptr + end]
        code = code.rstrip(b"\xcc")
        end = value + len(code)
        relocs = []
        for r in range(nrel):
            off, symi, rtype = struct.unpack_from("<IIH", self.data, rptr + r * 10)
            if value <= off < end:
                addend = struct.unpack_from("<I", self.data, ptr + off)[0]
                relocs.append((off - value, symi, rtype, addend))
        return code, relocs, sec, value, end


def load_map(path):
    """{public symbol: address} from the linker's map file."""
    out = {}
    pat = re.compile(r"^ [0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\b")
    for line in Path(path).read_text(errors="replace").splitlines():
        m = pat.match(line)
        if m:
            out.setdefault(m.group(1), int(m.group(2), 16))
    return out


_compare = None


def load_compare():
    global _compare
    if _compare is not None:
        return _compare
    os.environ["WINEPREFIX"] = str(ROOT / "toolchain" / "wineprefix")
    os.environ.setdefault("WINEDEBUG", "-all")
    from reccmp.compare import Compare
    sys.path.insert(0, str(ROOT / "tools"))
    import reccmp_fixes
    reccmp_fixes.install()
    from reccmp.project.detect import argparse_add_project_target_args, argparse_parse_project_target
    logging.disable(logging.CRITICAL)
    ap = argparse.ArgumentParser()
    argparse_add_project_target_args(ap)
    args = ap.parse_args(["--target", "BIONICLE"])
    cwd = os.getcwd()
    os.chdir(ROOT)
    try:
        target = argparse_parse_project_target(args)
        _compare = Compare.from_target(target)
    finally:
        os.chdir(cwd)
    return _compare


_csv = None


def _csv_sizes():
    """{address: size} of the original's functions from ghidra/export/functions.csv."""
    global _csv
    if _csv is None:
        _csv = {}
        path = ROOT / "ghidra" / "export" / "functions.csv"
        if path.exists():
            for line in path.read_text().splitlines()[1:]:
                parts = line.split(",")
                try:
                    _csv[int(parts[0], 16)] = int(parts[1])
                except (ValueError, IndexError):
                    pass
    return _csv


class Scorer:
    def __init__(self, addr, symbol_names=()):
        """addr: the original's address. symbol_names: extra object symbol names to try."""
        from reccmp.compare.asm.parse import ParseAsm
        from reccmp.compare.asm.fixes import find_effective_match, assert_fixup
        from reccmp.compare.functions import has_asserts
        from reccmp.compare.pinned_sequences import SequenceMatcherWithPins
        self._fx = (find_effective_match, assert_fixup, has_asserts, SequenceMatcherWithPins)
        self.cmp = load_compare()
        self.addr = addr
        self.match = self.cmp._db.get_one_match(addr)
        if self.match is None or self.match.recomp_addr is None:
            raise ValueError(f"{addr:#x}: not matched in the build")
        self.recomp_addr = self.match.recomp_addr
        self.recomp_size = self.match.size(2) if False else None
        from reccmp.types import ImageId
        self.ImageId = ImageId
        self.recomp_size = self.match.size(ImageId.RECOMP)
        self.orig_size = self.match.size(ImageId.ORIG)
        self.orig_max = self.match.max_size(ImageId.ORIG)
        sym = self.match.get("symbol")
        name = self.match.name
        self.names = [sym] if sym else []
        self.names += list(symbol_names) + ["_" + name, name]
        self.short = name.split("::")[-1] if "::" not in name else None
        fc = self.cmp.function_comparator
        self.fc = fc
        self.map = load_map(ROOT / "build" / "Bionicle.map")
        self.symtab = {}
        self.ParseAsm = ParseAsm
        self.fake = {}
        self.known_values = set()
        self.baseline_ok = None
        self.full_size = _csv_sizes().get(addr)

    # ---- linking by hand
    def _recomp_asm_of(self, obj, check=False):
        index = obj.find(self.names, self.short)
        if index is None:
            return None
        code, relocs, sec, start, end = obj.function(index)
        patched = bytearray(code)
        values = set()
        for off, symi, rtype, addend in relocs:
            name, value, ssec, typ, storage = obj.syms[symi]
            site = self.recomp_addr + off
            if ssec == sec and start <= value < end + 1 and storage != 105:
                target = self.recomp_addr + (value - start)
            elif name in self.symtab:
                target = self.symtab[name]
            elif name in self.map:
                target = self.map[name]
            else:
                target = self.fake.setdefault(name, FAKE_BASE + 0x1000 * len(self.fake))
            if rtype == IMAGE_REL_I386_DIR32:
                v = (target + addend) & 0xFFFFFFFF
                values.add(v)
            elif rtype == IMAGE_REL_I386_REL32:
                v = (target + addend - (site + 4)) & 0xFFFFFFFF
            else:
                continue
            struct.pack_into("<I", patched, off, v)
        return bytes(patched), values

    def set_baseline(self, obj_path):
        """Learn the linked address of every symbol the baseline object's function uses
        from the exe. Returns True when the object's code matches the exe's."""
        obj = Obj(obj_path)
        index = obj.find(self.names, self.short)
        if index is None:
            self.baseline_ok = False
            return False
        code, relocs, sec, start, end = obj.function(index)
        exe = self.cmp.recomp_bin.read(self.recomp_addr, len(code))
        self.symtab = {}
        for off, symi, rtype, addend in relocs:
            name, value, ssec, typ, storage = obj.syms[symi]
            if ssec == sec and start <= value < end + 1:
                continue
            (v,) = struct.unpack_from("<I", exe, off)
            if rtype == IMAGE_REL_I386_DIR32:
                target = (v - addend) & 0xFFFFFFFF
            elif rtype == IMAGE_REL_I386_REL32:
                target = (v + self.recomp_addr + off + 4 - addend) & 0xFFFFFFFF
            else:
                continue
            self.symtab.setdefault(name, target)
        patched, _ = self._recomp_asm_of(obj)
        self.baseline_ok = patched == exe and len(code) == self.recomp_size
        return self.baseline_ok

    def score_obj(self, obj_path):
        """(ratio, effective match flag, fraction of lines equal in place, ratio against the original's full extent), or None when the function isn't in the object."""
        obj = Obj(obj_path)
        got = self._recomp_asm_of(obj)
        if got is None:
            return None
        raw, values = got
        return self.score_bytes(raw, values)

    def score_bytes(self, recomp_raw, values=()):
        find_effective_match, assert_fixup, has_asserts, Seq = self._fx
        fc = self.fc
        recomp_size = len(recomp_raw)
        orig_size = self.orig_size
        if orig_size is None:
            orig_size = min(self.orig_max, recomp_size) if self.orig_max is not None else recomp_size
        orig_raw = fc.orig_bin.read(self.addr, orig_size)
        base_test = fc.recomp_sanitize.addr_test
        vals = set(values)
        recomp_parse = self.ParseAsm(
            addr_test=lambda a: a in vals or base_test(a),
            name_lookup=fc.recomp_sanitize.name_lookup,
            is_32bit=True,
        )
        orig_c = fc.orig_sanitize.parse_asm(orig_raw, self.addr)
        recomp_c = recomp_parse.parse_asm(recomp_raw, self.recomp_addr)
        if has_asserts(fc.orig_bin):
            assert_fixup(orig_c)
        if has_asserts(fc.recomp_bin):
            assert_fixup(recomp_c)
        a = [x[1] for x in orig_c]
        b = [x[1] for x in recomp_c]
        diff = Seq(a, b, [])
        ratio = diff.ratio()
        eff = ratio == 1.0 or bool(find_effective_match(diff.get_opcodes(), a, b))
        same = sum(1 for x, y in zip(a, b) if x == y) / max(len(a), len(b), 1)
        return ratio, eff, same, self._full_ratio(recomp_c, ratio, orig_size)

    def _full_ratio(self, recomp_c, ratio, orig_size):
        """For the search's ranking only: the ratio against the original's whole extent
        (functions.csv), not just as many bytes as ours has. reccmp cuts the original to our
        length, so a shorter variant loses the original's tail from the comparison and a
        length difference costs twice; this one doesn't. Equal to `ratio` when the extents
        agree or the match is exact."""
        full = self.full_size
        if ratio == 1.0 or not full or full == orig_size:
            return ratio
        find_effective_match, assert_fixup, has_asserts, Seq = self._fx
        fc = self.fc
        orig_c = fc.orig_sanitize.parse_asm(fc.orig_bin.read(self.addr, full), self.addr)
        if has_asserts(fc.orig_bin):
            assert_fixup(orig_c)
        a = [x[1] for x in orig_c]
        b = [x[1] for x in recomp_c]
        return Seq(a, b, []).ratio()
