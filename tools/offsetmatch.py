#!/usr/bin/env python3
"""Find functions whose code is identical to the original except for addresses reccmp
can't name.

reccmp maps an address to a symbol only when it falls inside one, so code that indexes
an array from 1 (`table[i - 1]`, compiled as `table - 4 + i * 4`) shows the raw original
address against our `other_symbol[n]`, and an identical function scores 90-97%. This tool
reads reccmp's JSON report (with diffs) and, for every function below 100%, checks each
differing instruction pair: same length and opcode, differing only in one 4-byte field,
whose two values sit at the same offset from the same annotated global (within 64 KB of
its start or past its end, e.g. one past the last element plus a field offset), or from
the function itself (jump and data tables), in the two builds. Functions where every difference passes are written to
build/offset_identical.json; tools/progress.py counts them as effective and tools/hook.py
hooks them.

  tools/offsetmatch.py [build/report.json]

Global addresses come from reccmp's own matching (the PDB and the GLOBAL markers),
cached in build/variables.json per PDB timestamp.

Header statics folded by the original's linker (/OPT:ICF): a function annotated with
FUNCTION in a header (numtx.h's `static NuMtxCopy`, 0x414140) is compiled into every
object that calls it, and the original's linker folded all copies into one that the whole
game calls. We link /OPT:NOICF, so each object keeps its own copy, all with the same
name. reccmp finds a function by the line of its marker; with two copies that line has two
functions ("Debug data out of sync"), so it drops the match: the function disappears from
the report, and every caller shows our copy's address against the original's raw
0x414140. Here, for each such function (the map lists the copies), the copies whose code
is byte-identical to the original count as the original function:
  * a differing `call`/`jmp rel32` pair is explained when the original target is the
    annotated address and ours is any copy;
  * the function itself, missing from the report, is added to the output as identical
    (its entry has "folded": true), so progress.py counts it and one copy is enough.
Callers rescued this way are counted by progress.py, hooked by hook.py (a hooked caller
runs its own object's copy, which has identical code) and accepted by regress.py.

Constants reccmp names in our build: neither exe has relocations, so reccmp names an
immediate whenever its value falls inside a known symbol. Our build's data sits at
addresses the original's annotated data doesn't, so a bit mask such as `and eax, 0x700000`
shows as a raw number in the original and as `part_emits[19].sounds (OFFSET)` in ours:
same bytes, different text. Such pairs count as identical (named_constant), and
regress.py accepts a drop whose new differences are all of this kind
(only_naming_artifacts).

Rules that replace name and offset coincidences with mechanical checks (2026-11-28):
  * R1, private statics (a static-local guard such as CalcPoiMtx's): a differing value pair in
    a writable data section of each exe, where each value appears as an imm32/disp32 only
    inside the paired function in its own exe (the whole code of each exe is scanned) and the
    referencing instructions pair one-to-one, and the two start with the same contents.
  * R2, vtables by contents: both values in .rdata and ours is a vtable (the map's `??_7`
    symbol; its slot count is the distance to the next symbol / 4): every slot pair must be a
    reccmp-matched pair or a folded callee with the same code (FoldedCallees.equal, which
    recurses into R2 for a vtable stored in a compared callee).
  * R3, function-relative tables (`__sehtable$`): a .rdata object (up to our next symbol)
    whose dwords are equal or shifted by exactly (our function's address - the original's).
  * equivalent() (same offset from the same annotated global) no longer takes .rdata values
    (R2/R3 do) and anchors on a vtable only at offset 0. Negative and past-the-end offsets
    are tagged in the explanation; `offsetmatch.py --explain` lists them.
"""

import bisect
import collections
import csv
import json
import os
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "build"
ORIG = ROOT / "orig" / "Bionicle.exe"
RECOMP = BUILD / "Bionicle.exe"
PDB = BUILD / "Bionicle.pdb"
VARS = BUILD / "variables.json"
OUT = BUILD / "offset_identical.json"
MAP = BUILD / "Bionicle.map"
FUNCS = ROOT / "ghidra" / "export" / "functions.csv"
MAX_DELTA = 0x10000
MAP_LINE = re.compile(r"^\s*0001:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s+f\s+(?:i\s+)?(\S+)\s*$")
MARKER = re.compile(r"^\s*// FUNCTION: BIONICLE (0x[0-9a-fA-F]+)")
SIGNATURE = re.compile(r"\b(\w+)\s*\(")


def header_functions():
    """{original address: name} for every function annotated with FUNCTION in a header."""
    out = {}
    for path in (ROOT / "src").rglob("*.h"):
        lines = path.read_text(errors="replace").splitlines()
        for i, line in enumerate(lines):
            m = MARKER.match(line)
            if not m:
                continue
            for nxt in lines[i + 1:i + 4]:
                sig = SIGNATURE.search(nxt)
                if sig and not nxt.lstrip().startswith(("//", "/*", "*")):
                    out[int(m.group(1), 16)] = sig.group(1)
                    break
    return out


def folded_functions(orig_img, ours_img):
    """{original address: (name, [our copies])} for header functions the map lists, keeping
    only the copies whose bytes equal the original's (code without addresses to fix up).
    Functions with one copy are left to reccmp; with none identical, left out."""
    if not MAP.exists() or not FUNCS.exists():
        return {}
    sizes = {int(r["address"], 16): int(r["size"]) for r in csv.DictReader(open(FUNCS))}
    publics = collections.defaultdict(list)  # name -> [address]
    for line in open(MAP, encoding="latin-1"):
        m = MAP_LINE.match(line)
        if m:
            publics[m.group(1)].append(int(m.group(2), 16))
    out = {}
    for addr, name in header_functions().items():
        mangled = [a for sym, addrs in publics.items() for a in addrs
                   if sym == "_" + name or sym.startswith((f"?{name}@@", f"@{name}@"))]
        if len(mangled) < 2 or addr not in sizes:
            continue
        want = orig_img.read(addr, sizes[addr])
        copies = [a for a in mangled if ours_img.read(a, sizes[addr]) == want]
        if copies:
            out[addr] = (name, sorted(copies))
    return out


def variables():
    """[(orig, recomp, name)] for every global reccmp matched, cached per PDB."""
    stamp = PDB.stat().st_mtime
    if VARS.exists():
        cached = json.load(open(VARS))
        if cached.get("pdb_mtime") == stamp and cached.get("version") == 2:
            return cached["vars"]
    # This tree's prefix even if the caller set another (e.g. run/prefix for the game).
    os.environ["WINEPREFIX"] = str(ROOT / "toolchain" / "wineprefix")
    os.environ.setdefault("WINEDEBUG", "-all")
    os.chdir(ROOT)
    import argparse
    import logging
    from reccmp.compare import Compare
    from reccmp.project.detect import argparse_parse_project_target
    logging.disable(logging.CRITICAL)
    target = argparse_parse_project_target(argparse.Namespace(target="BIONICLE", paths_target=None))
    compare = Compare.from_target(target)
    # Annotated vtables too: a destructor the original's linker folded stores its class's
    # vtable address, which differs between the builds like any global's (version 2).
    out = [(m.orig_addr, m.recomp_addr, m.name) for m in compare.get_variables()]
    out += [(m.orig_addr, m.recomp_addr, m.name) for m in compare.get_vtables()]
    json.dump({"pdb_mtime": stamp, "version": 2, "vars": out}, open(VARS, "w"))
    return out


class Image:
    def __init__(self, path):
        import pefile
        self.pe = pefile.PE(str(path), fast_load=True)
        self.base = self.pe.OPTIONAL_HEADER.ImageBase
        self.sections = [(sec.Name.rstrip(b"\0").decode("latin-1"), self.base + sec.VirtualAddress,
                          self.base + sec.VirtualAddress + max(sec.Misc_VirtualSize, sec.SizeOfRawData),
                          sec.Characteristics) for sec in self.pe.sections]

    def read(self, va, n):
        return self.pe.get_data(va - self.base, n)

    def section(self, va):
        for sec in self.sections:
            if sec[1] <= va < sec[2]:
                return sec
        return None

    def in_rdata(self, va):
        sec = self.section(va)
        return bool(sec) and sec[0] == ".rdata"

    def in_writable_data(self, va):
        sec = self.section(va)
        return bool(sec) and bool(sec[3] & 0x80000000) and not sec[3] & 0x20000000  # write, not code


def decode(image, va):
    import capstone
    md = getattr(decode, "md", None)
    if md is None:
        md = decode.md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    insn = next(md.disasm(image.read(va, 16), va), None)
    return insn


def fields(a, b):
    """The 4-byte windows covering every byte where two equal-length encodings differ:
    [(offset, a_val, b_val)]. When the values share their top bytes several windows fit;
    the caller takes the first one that explains the difference."""
    diff = [i for i in range(len(a)) if a[i] != b[i]]
    if not diff or diff[-1] - diff[0] >= 4:
        return []
    return [(start, struct.unpack_from("<I", a, start)[0], struct.unpack_from("<I", b, start)[0])
            for start in range(max(0, diff[-1] - 3), diff[0] + 1) if start + 4 <= len(a)]


def text_field(otext, rtext):
    """(None, a, b) when reccmp's two texts differ in exactly one token, a hex number."""
    ot = re.split(r"[\s,\[\]]+", otext.split("\t")[0].strip())
    rt = re.split(r"[\s,\[\]]+", rtext.split("\t")[0].strip())
    if len(ot) != len(rt):
        return None
    diff = [(a, b) for a, b in zip(ot, rt) if a != b]
    if len(diff) != 1 or not all(re.fullmatch(r"0x[0-9a-f]+", x) for x in diff[0]):
        return None
    return None, int(diff[0][0], 16), int(diff[0][1], 16)


def named_constant(oi, ri, otext, rtext):
    """The same instruction bytes, shown as a raw number in the original and as a symbol in
    ours: a constant (a bit mask such as 0x700000) that happens to fall inside one of our
    globals. Neither exe has relocations, so reccmp names an immediate whenever it lands
    in a known symbol, and our build's data covers addresses the original's doesn't.
    Relative branches are excluded: equal bytes at different places are different targets."""
    if bytes(oi.bytes) != bytes(ri.bytes) or oi.mnemonic.startswith("j") or oi.mnemonic in ("call", "loop"):
        return False
    ours, theirs = rtext.split("\t")[0], otext.split("\t")[0]
    if "(OFFSET)" in ours and "(OFFSET)" not in theirs:
        return re.search(r"0x[0-9a-f]+", theirs)
    # A constant equal to the start of one of our symbols is tagged (DATA) or (FUNCTION)
    # instead (`or eax, 0x808080` shown as `or eax, __pioinfo (DATA)`; `or edx, 0x428020` as
    # `Creature::ProcessPlayer (FUNCTION)`), and the original side may show the same value as
    # a raw number or as a placeholder (`<OFFSET9>`). Only as an immediate: inside [...] it
    # would be a memory reference.
    for tag in ("(DATA)", "(FUNCTION)"):
        if tag in ours and tag not in theirs and not re.search(r"\[[^\]]*" + re.escape(tag), ours):
            return re.search(r"0x[0-9a-f]+|<OFFSET\d*>", theirs)
    return False


def pairs(entry):
    """[(orig address, orig text, recomp address, recomp text)] for each differing
    instruction pair of a report entry's diff; None for an unaligned block."""
    out = []
    for _, blocks in entry.get("diff", []):
        for block in blocks:
            if "both" in block:
                continue
            o, r = block.get("orig", []), block.get("recomp", [])
            if len(o) != len(r):
                out.extend((oa, otext, None, None) for oa, otext in o)
                continue
            out.extend((oa, otext, ra, rtext) for (oa, otext), (ra, rtext) in zip(o, r))
    return out


def only_naming_artifacts(old_entry, new_entry, callees=None):
    """True when every instruction that differs in new_entry but didn't in old_entry is a
    named_constant, or (given a FoldedCallees) a call to our copy of a function the original's
    linker folded: a score drop from a data-layout shift or a marker moving between two folded
    copies in our build, not a code change (tools/regress.py; `NormaliseRow`'s marker moving to
    player.cpp left jiggy.cpp's calls unnamed)."""
    old = {oa for oa, _, _, _ in pairs(old_entry or {})}
    orig_img, ours_img = Image(ORIG), Image(RECOMP)
    fresh = [p for p in pairs(new_entry) if p[0] not in old]
    if not fresh:
        return False
    for oa, otext, ra, rtext in fresh:
        if ra is None or not (oa.startswith("0x") and ra.startswith("0x")):
            return False
        oi, ri = decode(orig_img, int(oa, 16)), decode(ours_img, int(ra, 16))
        if oi is None or ri is None:
            return False
        if named_constant(oi, ri, otext, rtext):
            continue
        ob, rb = bytes(oi.bytes), bytes(ri.bytes)
        if (callees is not None and oi.mnemonic == ri.mnemonic == "call" and oi.size == ri.size == 5
                and ob[0] == rb[0] == 0xe8):
            t_o = oi.address + 5 + struct.unpack_from("<i", ob, 1)[0]
            t_r = ri.address + 5 + struct.unpack_from("<i", rb, 1)[0]
            if callees.same_target(t_o, t_r) or callees.equal(t_o, t_r):
                continue
        return False
    return True


def folded_callees(report):
    """A FoldedCallees for the build next to report (for only_naming_artifacts)."""
    entries = json.load(open(report))["data"]
    gvars = variables()
    orig_img, ours_img = Image(ORIG), Image(RECOMP)
    return FoldedCallees(orig_img, ours_img, gvars, extents(gvars), folded_functions(orig_img, ours_img), entries)


def extents(gvars):
    """Each global's extent in both builds, as far as known: up to the next annotated
    global (the size of a big array, e.g. a material store of 1800 entries)."""
    def gaps(addrs):
        addrs = sorted(set(addrs))
        return {a: b - a for a, b in zip(addrs, addrs[1:])}
    go, gr = gaps(o for o, _, _ in gvars), gaps(r for _, r, _ in gvars)
    return {(o, r): min(go.get(o, 0), gr.get(r, 0)) for o, r, _ in gvars}


def equivalent(v_orig, v_ours, gvars, ext):
    """Some annotated global S has v_orig at the same offset from S's original address as
    v_ours from ours, the offset being within MAX_DELTA or inside S (up to one past its
    end, for loops over a big array). The two builds lay globals out differently, so an
    equal offset from the same symbol isn't a coincidence; the closest such S is
    reported as (offset, name, tag), the tag naming a negative or past-the-end offset for
    review (`--explain`). A vtable is an anchor only at offset 0 (the vtables of two
    classes can sit the same distance apart in both builds by chance); .rdata values are
    R2's and R3's (FoldedCallees.field_ok)."""
    best = None
    for orig, recomp, name in gvars:
        d = v_ours - recomp
        near = -MAX_DELTA < d <= ext[(orig, recomp)] + MAX_DELTA
        if near and v_orig - orig == d and (best is None or abs(d) < abs(best[0])):
            if d != 0 and "vftable" in name:
                continue
            tag = "negative offset" if d < 0 else "past the end" if d > 0 and d >= ext[(orig, recomp)] else ""
            best = (d, name, tag)
    return best


class FoldedCallees:
    """Calls whose target the original's linker folded (/OPT:ICF) into another function's
    identical code: the original calls X (say `~EdStream`, or `BoxesOverlap`), ours calls our
    own Y (`~EdFileInputStream`, `BoxesOverlapTC`) whose code is the same as X's. Y counts as
    X when the two bodies decode to the same instructions, of the same sizes, over X's whole
    extent, differing only where an address differs for a known reason: a rel32 call/jmp to
    a matched pair of functions (reccmp's own match, or a header static's copy), or a 4-byte
    field at the same offset from the same annotated global (`equivalent`). Approved by
    Chris on 2026-11-27, like the header-static case above."""

    def __init__(self, orig_img, ours_img, gvars, ext, folded, entries):
        self.orig_img, self.ours_img, self.gvars, self.ext, self.folded = orig_img, ours_img, gvars, ext, folded
        self.sizes = {int(r["address"], 16): int(r["size"]) for r in csv.DictReader(open(FUNCS))} \
            if FUNCS.exists() else {}
        self.orig_of = {int(e["recomp"], 16): int(e["address"], 16)
                        for e in entries if e.get("recomp") and not e.get("stub")}
        self.cache = {}
        self.vcache = {}
        self.stats = collections.Counter()
        self.syms = {}  # our map's symbol addresses (code and data) -> first name
        if MAP.exists():
            for line in open(MAP, encoding="latin-1"):
                m = re.match(r"^\s*000[1-9a-f]:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s", line)
                if m:
                    self.syms.setdefault(int(m.group(2), 16), m.group(1))
        self.sym_addrs = sorted(self.syms)
        self.hits = {}

    def next_symbol(self, va):
        i = bisect.bisect_right(self.sym_addrs, va)
        return self.sym_addrs[i] if i < len(self.sym_addrs) else None

    def field_ok(self, v_o, v_r, fo, fr):
        """Why a 4-byte field v_o in the original and v_r in ours are the same thing (a
        string), or None. fo and fr: the two functions the field is in."""
        rd_o, rd_r = self.orig_img.in_rdata(v_o), self.ours_img.in_rdata(v_r)
        if rd_o or rd_r:
            if not (rd_o and rd_r):
                return None
            for orig, recomp, name in self.gvars:  # annotated pair, at offset 0
                if orig == v_o and recomp == v_r:
                    return f"{name}+0x0"
            if self.syms.get(v_r, "").startswith("??_7") and self.vtable_equal(v_o, v_r):
                self.stats["R2"] += 1
                return f"R2: vtable {self.syms[v_r]} slot by slot"
            if fr and fo and self.table_shifted(v_o, v_r, fr - fo):
                self.stats["R3"] += 1
                return f"R3: table {self.syms.get(v_r, hex(v_r))} equal or shifted by {fr - fo:+#x}"
            return None
        hit = equivalent(v_o, v_r, self.gvars, self.ext)
        if hit is None:
            return None
        return f"{hit[1]}{hit[0]:+#x}" + (f" [{hit[2]}]" if hit[2] else "")

    def vtable_equal(self, v_o, v_r):
        """R2: every slot of our vtable at v_r is the original's slot at v_o: a matched pair
        of functions, or a function with the same code (a folded one)."""
        key = (v_o, v_r)
        if key in self.vcache:
            return self.vcache[key]
        self.vcache[key] = False  # no recursion through the pair itself
        end = self.next_symbol(v_r)
        n = (end - v_r) // 4 if end else 0
        ok = 0 < n <= 256
        for i in range(n if ok else 0):
            o = struct.unpack("<I", self.orig_img.read(v_o + 4 * i, 4))[0]
            r = struct.unpack("<I", self.ours_img.read(v_r + 4 * i, 4))[0]
            if not (self.same_target(o, r) or self.equal(o, r)):
                ok = False
                break
        self.vcache[key] = ok
        return ok

    def table_shifted(self, v_o, v_r, delta):
        """R3: our .rdata object at v_r (up to the next symbol) against the original's at
        v_o: dwords equal, or shifted by delta (our function's address less the original's),
        with at least one shifted (addresses inside the function)."""
        end = self.next_symbol(v_r)
        if not end or not 4 <= end - v_r <= 0x1000 or (end - v_r) % 4 or not self.orig_img.in_rdata(v_o + end - v_r - 1):
            return False
        o = struct.unpack(f"<{(end - v_r) // 4}I", self.orig_img.read(v_o, end - v_r))
        r = struct.unpack(f"<{(end - v_r) // 4}I", self.ours_img.read(v_r, end - v_r))
        return all(a == b or b - a == delta for a, b in zip(o, r)) and any(a != b for a, b in zip(o, r))

    def code_hits(self, img, value):
        """Every address in img's code where the 4 bytes of value occur (bytes, not just
        instruction fields: more hits only make R1 stricter)."""
        key = (id(img), value)
        if key not in self.hits:
            pat, out = struct.pack("<I", value), []
            for name, start, end, chars in img.sections:
                if chars & 0x20000000:
                    data = img.read(start, end - start)
                    i = data.find(pat)
                    while i >= 0:
                        out.append(start + i)
                        i = data.find(pat, i + 1)
            self.hits[key] = out
        return self.hits[key]

    def private_static(self, group, fo, fr):
        """R1 for one value pair: group is [(orig insn address, our insn address, v_o, v_r)]
        for the instructions that carry it. Both values are in writable data, each occurs in
        its exe's code only inside the paired function, and the occurrences are the group's
        instructions, one to one. They also start with the same contents (a private static
        with an initialiser behaves differently if ours starts with another value; static
        guards and other zero-initialised statics are zero in both)."""
        v_o, v_r = group[0][2], group[0][3]
        size = self.sizes.get(fo)
        if not size or not (self.orig_img.in_writable_data(v_o) and self.ours_img.in_writable_data(v_r)):
            return False
        if self.orig_img.read(v_o, 4).ljust(4, b"\0") != self.ours_img.read(v_r, 4).ljust(4, b"\0"):
            return False
        for img, v, base, col in ((self.orig_img, v_o, fo, 0), (self.ours_img, v_r, fr, 1)):
            hits = self.code_hits(img, v)
            insns = set()
            for h in hits:
                if not base <= h < base + size:
                    return False
                insns.add(next((a for a in (g[col] for g in group) if a <= h < a + 10), None))
            if None in insns or len(hits) != len(group):
                return False
            if insns != {g[col] for g in group}:
                return False
        return True

    def same_target(self, to, tr):
        if self.orig_of.get(tr) == to:
            return True
        return to in self.folded and tr in self.folded[to][1]

    def equal(self, to, tr):
        """True when our function at tr has the same code as the original's at to."""
        key = (to, tr)
        if key in self.cache:
            return self.cache[key]
        self.cache[key] = False  # no recursion through the pair itself
        size = self.sizes.get(to)
        ok = bool(size) and size <= 0x400
        off = 0
        while ok and off < size:
            oi, ri = decode(self.orig_img, to + off), decode(self.ours_img, tr + off)
            if oi is None or ri is None or oi.size != ri.size or oi.mnemonic != ri.mnemonic:
                ok = False
                break
            ob, rb = bytes(oi.bytes), bytes(ri.bytes)
            if ob != rb:
                if oi.mnemonic in ("call", "jmp") and oi.size == 5 and ob[0] in (0xe8, 0xe9):
                    t_o = oi.address + 5 + struct.unpack_from("<i", ob, 1)[0]
                    t_r = ri.address + 5 + struct.unpack_from("<i", rb, 1)[0]
                    ok = self.same_target(t_o, t_r) or self.equal(t_o, t_r)
                else:
                    ok = any(self.field_ok(v_o, v_r, to, tr) is not None
                             for _, v_o, v_r in fields(ob, rb))
            off += oi.size
        self.cache[key] = ok
        return ok


def check(entry, orig_img, ours_img, gvars, ext, folded, callees):
    """None if not identical modulo offsets, else the list of explained differences."""
    explained = []
    statics = collections.defaultdict(list)  # R1: (v_o, v_r) -> [(oa, ra, v_o, v_r)]
    static_at = {}
    fo, fr = int(entry["address"], 16), int(entry.get("recomp", "0"), 16)
    for _, blocks in entry.get("diff", []):
        for block in blocks:
            if "both" in block:
                continue
            o, r = block.get("orig", []), block.get("recomp", [])
            if len(o) != len(r):
                return None
            for (oa, otext), (ra, rtext) in zip(o, r):
                if not (oa.startswith("0x") and ra.startswith("0x")):
                    return None  # not code: a vtable entry's slots ("vtable0x04")
                oi, ri = decode(orig_img, int(oa, 16)), decode(ours_img, int(ra, 16))
                if oi is None or ri is None or oi.mnemonic != ri.mnemonic or oi.size != ri.size:
                    return None
                if named_constant(oi, ri, otext, rtext):
                    explained.append(f"{oa}: a constant ours names")
                    continue
                if oi.mnemonic in ("call", "jmp") and oi.size == 5 and oi.bytes[0] in (0xe8, 0xe9):
                    # A call to a header static the original's linker folded.
                    to, tr = oi.address + 5 + struct.unpack_from("<i", oi.bytes, 1)[0], \
                        ri.address + 5 + struct.unpack_from("<i", ri.bytes, 1)[0]
                    if to in folded and tr in folded[to][1]:
                        explained.append(f"{oa}: {folded[to][0]} (folded copy)")
                        continue
                    if callees.equal(to, tr):
                        explained.append(f"{oa}: {to:#x}'s code (folded by the original's linker)")
                        continue
                cands = fields(bytes(oi.bytes), bytes(ri.bytes))
                if not cands:
                    # Two fields differ (e.g. a store of `global + offset` to another
                    # global): reccmp has already named the other one, so its text differs
                    # only in the raw immediate.
                    f = text_field(otext, rtext)
                    cands = [f] if f else []
                why = None
                for _, v_orig, v_ours in cands:
                    if fr and v_orig - fo == v_ours - fr and 0 <= v_orig - fo < 0x10000:
                        # The same place in the function itself: a jump or data table.
                        why = f"function{v_orig - fo:+#x}"
                        break
                    why = callees.field_ok(v_orig, v_ours, fo, fr)
                    if why is not None:
                        break
                if why is None:
                    # R1: a private static, checked once the whole function is seen.
                    for _, v_orig, v_ours in cands:
                        if orig_img.in_writable_data(v_orig) and ours_img.in_writable_data(v_ours):
                            statics[(v_orig, v_ours)].append((int(oa, 16), int(ra, 16), v_orig, v_ours))
                            static_at[oa] = (v_orig, v_ours)
                            why = "R1"
                            break
                if why is None:
                    return None
                explained.append(f"{oa}: {why}")
    for (v_o, v_r), group in statics.items():
        if not callees.private_static(group, fo, fr):
            return None
        callees.stats["R1"] += 1
    explained = [f"{e.split(':')[0]}: R1: private static {static_at[e.split(':')[0]][0]:#x} -> "
                 f"{static_at[e.split(':')[0]][1]:#x}, referenced only here" if e.endswith(": R1") else e
                 for e in explained]
    return explained or None


STATS = collections.Counter()


def find(report):
    """Orig addresses (as in the report, "0x...") of functions identical apart from
    addresses reccmp can't name, with the explanation of each difference. Also written to
    build/offset_identical.json."""
    entries = json.load(open(report))["data"]
    candidates = [e for e in entries if not e.get("stub") and e.get("matching", 0) < 1.0
                  and not e.get("effective") and e.get("diff")]
    gvars = variables()
    ext = extents(gvars)
    orig_img, ours_img = Image(ORIG), Image(RECOMP)
    folded = folded_functions(orig_img, ours_img)
    callees = FoldedCallees(orig_img, ours_img, gvars, ext, folded, entries)
    found = {}
    callees.stats.clear()
    for e in candidates:
        why = check(e, orig_img, ours_img, gvars, ext, folded, callees)
        if why:
            found[e["address"]] = {"name": e["name"], "matching": e["matching"], "offsets": why}
    # The folded functions themselves: reccmp drops them when there are several copies.
    scored = {e["address"] for e in entries if e.get("recomp") and not e.get("stub")}
    for addr, (name, copies) in folded.items():
        if f"{addr:#x}" not in scored:
            found[f"{addr:#x}"] = {"name": name, "matching": 1.0, "folded": True,
                                   "offsets": [f"identical to the copy at {copies[0]:#x}"]}
    STATS.clear()
    STATS.update(callees.stats)
    json.dump(found, open(OUT, "w"), indent=1)
    return found


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    explain = "--explain" in sys.argv
    report = Path(args[0]) if args else BUILD / "report.json"
    found = find(report)
    for addr, info in found.items():
        if explain:
            # Acceptances to review: negative or past-the-end offsets from an annotated global.
            for line in info["offsets"]:
                if "[negative offset]" in line or "[past the end]" in line:
                    print(f"{addr} {info['name']}: {line}")
        else:
            print(f"{addr} {info['name']} ({info['matching']:.2%}): {', '.join(info['offsets'])}")
    rules = collections.Counter()
    for info in found.values():
        text = " ".join(info["offsets"])
        for rule in ("R1", "R2", "R3"):
            rules[rule] += f"{rule}:" in text
    print(f"{len(found)} functions identical apart from unnamed addresses; functions using "
          f"R1 {rules['R1']}, R2 {rules['R2']}, R3 {rules['R3']}")


if __name__ == "__main__":
    main()
