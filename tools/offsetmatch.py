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
name. (Corrected 2026-12-22: the scored exe links /OPT:ICF now, its copies of NuMtxCopy fold
into one, and reccmp pairs that one with 0x414140; the rest of this paragraph describes the
NOICF link, and the rule stays for a header static whose copies do not all fold.) reccmp finds a function by the line of its marker; with two copies that line has two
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

R8, calls to identical code (2026-11-29): a differing call whose original target has no
function in Ghidra's list (an out-of-line copy of an inline, e.g. the copy of GUIInput's
accessor at 0x4b5210 that GUIButton::Update calls; `call <OFFSETnn>` in the report) counts
when FoldedCallees.equal accepts it against the function our call reaches. The original's
extent is bounded by decoding (bounded_extent): only direct jumps inside the function, no
indirect jump, no int3/undecodable byte, ending at the first ret after the farthest branch
target, at most 0x400 bytes; otherwise the call is not explained. The bodies must then be
instruction-for-instruction equal with the existing normalisation (calls through
same_target/equal, fields through field_ok). One addition, only inside an R8 callee: a
float/double read from the constant pool (pool_constant) where ours is a `__real@...`
symbol, the instruction reads exactly that width at an absolute address, and the original's
bytes there are the same value (neither build has an annotation for these). Since our link is
/OPT:ICF (2026-12-22), the `__real@` symbol can be one of several names the linker put at one
address (`__real@00000000` with a CRT wide string and std's int constants), listed in the map in
no fixed order: any name there that is a `__real@` constant of that width with those bytes
qualifies, the same evidence as before.

R7, the final 4-byte cleanup (2026-11-30): the function's last two instructions are our
`pop ecx; ret` against the original's `add esp, 4; ret` straight after the last shared
instruction (a call). Both release the same 4 bytes. They differ only in ecx, which receives
the dead argument, and in the flags `add` sets; both are dead at `ret` in every MSVC x86
convention. Our build uses no /GL, so no caller assumes a callee preserves ecx. reccmp reads
the original only over our length, so the report shows just our two instructions.
The original's bytes are checked directly: `83 c4 04 c3` must start right after the last
shared instruction and end the original function (its Ghidra extent, or int3/nop padding
follows). The block must be the last one in the diff.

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

import softgpu  # noqa: E402  software rendering only, for every program this tool starts
softgpu.apply()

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
        if cached.get("pdb_mtime") == stamp and cached.get("version") == 3:
            return cached["vars"]
    # This tree's prefix even if the caller set another (e.g. run/prefix for the game).
    os.environ["WINEPREFIX"] = str(ROOT / "toolchain" / "wineprefix")
    os.environ.setdefault("WINEDEBUG", "-all")
    os.chdir(ROOT)
    import argparse
    import logging
    from reccmp.compare import Compare
    from reccmp.project.detect import argparse_parse_project_target
    sys.path.insert(0, str(ROOT / "tools"))
    import reccmp_fixes
    reccmp_fixes.install()
    logging.disable(logging.CRITICAL)
    target = argparse_parse_project_target(argparse.Namespace(target="BIONICLE", paths_target=None))
    compare = Compare.from_target(target)
    # Annotated vtables too: a destructor the original's linker folded stores its class's
    # vtable address, which differs between the builds like any global's (version 2); version 3: function-local statics paired by tools/reccmp_fixes.py.
    out = [(m.orig_addr, m.recomp_addr, m.name) for m in compare.get_variables()]
    out += [(m.orig_addr, m.recomp_addr, m.name) for m in compare.get_vtables()]
    json.dump({"pdb_mtime": stamp, "version": 3, "vars": out}, open(VARS, "w"))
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

    def in_text(self, va):
        sec = self.section(va)
        return bool(sec) and sec[0] == ".text"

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
    R2's and R3's (FoldedCallees.field_ok).

    A hit inside a global's extent (no tag) wins over a closer tagged one: `NuRainOld + 0x30`
    is also `NuRainUTL - 0x10` in both builds, and the field of the global that holds the
    address is the real anchor (2026-12-04: the closer negative anchor made dfequiv, which
    refuses tagged anchors, reject NuRainProcess)."""
    best = None
    for orig, recomp, name in gvars:
        d = v_ours - recomp
        near = -MAX_DELTA < d <= ext[(orig, recomp)] + MAX_DELTA
        if near and v_orig - orig == d:
            if d != 0 and "vftable" in name:
                continue
            tag = "negative offset" if d < 0 else "past the end" if d > 0 and d >= ext[(orig, recomp)] else ""
            if best is None or (tag == "", abs(d) * -1) > (best[2] == "", abs(best[0]) * -1):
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
        self.names_at = collections.defaultdict(list)  # -> every name (ICF folds put several at one)
        if MAP.exists():
            for line in open(MAP, encoding="latin-1"):
                m = re.match(r"^\s*000[1-9a-f]:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s", line)
                if m:
                    self.syms.setdefault(int(m.group(2), 16), m.group(1))
                    self.names_at[int(m.group(2), 16)].append(m.group(1))
        self.sym_addrs = sorted(self.syms)
        self.hits = {}
        self.extent_cache = {}
        self.in_r8 = 0
        self.r8 = set()  # (orig, ours) callee pairs equal() accepted by R8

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
        if ok:
            # The original's vtable must not be longer than ours (a virtual we lack): the dword
            # after our last slot is not code, or it starts another vtable some code refers to
            # (vtables lie back to back without RTTI). Second dfequiv audit, 2026-12-03.
            nxt = struct.unpack("<I", self.orig_img.read(v_o + 4 * n, 4))[0]
            if self.orig_img.in_text(nxt) and (v_o + 4 * n) not in self.orig_text_refs():
                ok = False
        self.vcache[key] = ok
        return ok

    def orig_text_refs(self):
        """Every 4-aligned .rdata address the original's code holds as a 32-bit value (cached)."""
        if getattr(self, "_text_refs", None) is None:
            start, end = 0x401000, 0x5B4A34
            text = self.orig_img.read(start, end - start)
            refs = set()
            for i in range(len(text) - 3):
                v = struct.unpack_from("<I", text, i)[0]
                if v % 4 == 0 and self.orig_img.in_rdata(v):
                    refs.add(v)
            self._text_refs = refs
        return self._text_refs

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

    def bounded_extent(self, va):
        """R8: the size of the original's code at va, which Ghidra's list doesn't have (an
        out-of-line copy of an inline), or None when it can't be bounded soundly. Decode
        linearly; every branch must be a rel8/rel32 jcc or jmp landing inside [va, end) (no
        indirect jump, no tail jump out), and every call a rel32 or an indirect call through
        memory (calls return). The end is the first ret / ret N after the farthest forward
        branch target, with no undecodable byte, int3 or padding before it."""
        if va in self.extent_cache:
            return self.extent_cache[va]
        import capstone
        self.extent_cache[va] = None
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        md.detail = True
        dec = lambda a: next(md.disasm(self.orig_img.read(a, 16), a), None)
        pc, far, jumps = va, va, []
        try:
            while pc - va <= 0x400:
                insn = dec(pc)
                if insn is None or insn.mnemonic in ("int3", "hlt", "ud2", "int", "in", "out", "retf", "iret"):
                    return None
                pc += insn.size
                if insn.mnemonic == "ret":
                    if pc > far:
                        break
                    continue
                if capstone.CS_GRP_JUMP in insn.groups:
                    ops = insn.operands
                    if len(ops) != 1 or ops[0].type != capstone.x86.X86_OP_IMM:
                        return None  # indirect (a jump table, a tail call)
                    t = ops[0].imm
                    if t < va or t > va + 0x400:
                        return None
                    jumps.append(t)
                    far = max(far, t)
            else:
                return None
        except Exception:
            return None
        end = pc
        if any(not (va <= t < end) for t in jumps):
            return None
        # Every branch target must be an instruction boundary of the linear decode.
        starts, a = set(), va
        while a < end:
            starts.add(a)
            a += dec(a).size
        if any(t not in starts for t in jumps) or a != end:
            return None
        self.extent_cache[va] = end - va
        return end - va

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
        r8_scope = False
        if not size:
            size = self.bounded_extent(to)  # R8: an address Ghidra has no function at
            if size:
                r8_scope = True
                self.in_r8 += 1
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
                             or (self.in_r8 and self.pool_constant(oi, v_o, v_r))
                             for _, v_o, v_r in fields(ob, rb))
            off += oi.size
        if r8_scope:
            self.in_r8 -= 1
            if ok:
                self.r8.add((to, tr))
                self.stats["R8"] += 1
        self.cache[key] = ok
        return ok

    def pool_constant(self, oi, v_o, v_r):
        """Inside an R8 callee: a float/double read from the compiler's constant pool. Ours
        is a `__real@...` symbol (8 hex digits for a dword, 16 for a qword) in .rdata, the
        instruction reads exactly that many bytes from the absolute address, and the
        original's bytes there are the same value. Read-only data with equal contents. Any of the
        names ICF put at the address can be the `__real@` one."""
        if not (self.orig_img.in_rdata(v_o) and self.ours_img.in_rdata(v_r)):
            return False
        for name in self.names_at.get(v_r, ()):
            m = re.fullmatch(r"__real@([0-9a-f]+)", name)
            if not m:
                continue
            width = len(m.group(1)) // 2
            if width not in (4, 8) or f"{'dword' if width == 4 else 'qword'} ptr [{v_o:#x}]" not in oi.op_str:
                continue
            if self.orig_img.read(v_o, width) == bytes.fromhex(m.group(1))[::-1] \
                    and self.ours_img.read(v_r, width) == bytes.fromhex(m.group(1))[::-1]:
                return True
        return False


def check(entry, orig_img, ours_img, gvars, ext, folded, callees, defer=None):
    """None if not identical modulo offsets, else the list of explained differences. With a
    list as defer, a differing pair of jumps (raw displacements) or of esp-slot operands is
    not judged here: its original address goes into defer, for aligned_rules (R4-R6)."""
    explained = []
    statics = collections.defaultdict(list)  # R1: (v_o, v_r) -> [(oa, ra, v_o, v_r)]
    static_at = {}
    fo, fr = int(entry["address"], 16), int(entry.get("recomp", "0"), 16)
    hunks = entry.get("diff", [])
    last_both = None
    for hi, (_, blocks) in enumerate(hunks):
        for bi, block in enumerate(blocks):
            if "both" in block:
                if block["both"]:
                    last_both = block["both"][-1]
                continue
            o, r = block.get("orig", []), block.get("recomp", [])
            if (not o and len(r) == 2 and hi == len(hunks) - 1 and bi == len(blocks) - 1
                    and last_both is not None):
                why = final_cleanup(last_both, r, orig_img, ours_img, fo)
                if why is None:
                    return None
                explained.append(why)
                continue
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
                if defer is not None and (
                        (JUMP_TEXT.match(otext.split("\t")[0].strip()) and JUMP_TEXT.match(rtext.split("\t")[0].strip()))
                        or (SLOT_TEXT.search(otext) and SLOT_TEXT.search(rtext))):
                    defer.append(int(oa, 16))
                    explained.append(f"{oa}: deferred")
                    continue
                if oi.mnemonic in ("call", "jmp") and oi.size == 5 and oi.bytes[0] in (0xe8, 0xe9):
                    # A call to a header static the original's linker folded.
                    to, tr = oi.address + 5 + struct.unpack_from("<i", oi.bytes, 1)[0], \
                        ri.address + 5 + struct.unpack_from("<i", ri.bytes, 1)[0]
                    if to in folded and tr in folded[to][1]:
                        explained.append(f"{oa}: {folded[to][0]} (folded copy)")
                        continue
                    if callees.equal(to, tr):
                        if (to, tr) in callees.r8:
                            explained.append(f"{oa}: R8: call {to:#x} (no marker) has the same code as {tr:#x}")
                        else:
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


# ---- R4-R6: whole-function alignment (2026-11-29) -------------------------------------

JUMP_TEXT = re.compile(r"^(j\w+|loop\w*) (-?0x[0-9a-f]+)$")
SLOT_TEXT = re.compile(r"\[esp(?: [+-] (?:0x[0-9a-f]+|\d+))?\]")
OP_REG, OP_IMM, OP_MEM = 1, 2, 3  # capstone operand types


def decode_detail(image, va):
    import capstone
    md = getattr(decode_detail, "md", None)
    if md is None:
        md = decode_detail.md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        md.detail = True
    return next(md.disasm(image.read(va, 16), va), None)


def callee_pop(image, target, cache={}):
    """Bytes the function at target pops from its caller's stack (`ret N`): every ret
    reachable through its direct branches (at most 400 instructions, a tail `jmp rel32`
    followed) has the same operand; None if there are none, they differ, or an indirect
    jump or a decoding failure is in the way."""
    key = (id(image), target)
    if key in cache:
        return cache[key]
    rets, seen, work, bad = set(), set(), [target], False
    while work and not bad and len(seen) < 400:
        va = work.pop()
        while va not in seen and len(seen) < 400:
            seen.add(va)
            try:
                ins = decode_detail(image, va)
            except Exception:
                ins = None
            if ins is None or ins.bytes[0] == 0xcc:
                bad = True
                break
            m = ins.mnemonic
            if m == "ret":
                rets.add(ins.operands[0].imm if ins.operands else 0)
                break
            if m.startswith(("j", "loop")):
                if not ins.operands or ins.operands[0].type != OP_IMM:
                    bad = True
                    break
                work.append(ins.operands[0].imm)
                if m == "jmp":
                    break
            va += ins.size
    out = next(iter(rets)) if len(rets) == 1 and not bad and not work else None
    cache[key] = out
    return out


class Aligned:
    """One function of one exe, decoded at the addresses of the lines reccmp compared."""

    def __init__(self, image, lines, table=()):
        self.image = image
        self.addrs = [a for a, _ in lines]
        self.index = {a: i for i, a in enumerate(self.addrs)}
        self.text = [t.split("\t")[0].strip() for _, t in lines]
        self.insns = [decode_detail(image, a) for a in self.addrs]
        # Jump table entries ("start + 0xNN"): the indices an indirect jmp can reach.
        offsets = [int(t.split("+")[1], 16) for t in table if t.startswith("start + ")]
        self.table = [self.index.get(self.addrs[0] + o) for o in offsets] if self.addrs else []
        self.ok = all(i is not None for i in self.insns) and None not in self.table and all(
            self.insns[k].address + self.insns[k].size == self.addrs[k + 1] for k in range(len(self.addrs) - 1))

    def successors(self, i):
        """Indices control can pass to after instruction i, or None when unknown (an indirect
        jump with no table, a jump out of the function)."""
        ins = self.insns[i]
        m, ops = ins.mnemonic, ins.operands
        if m == "ret":
            return []
        nxt = [] if m == "jmp" else [i + 1]
        if self.is_branch(i):
            if ops and ops[0].type == OP_IMM:
                t = self.target(i)
                if t is None:
                    return None
                nxt.append(t)
            elif self.table and ops and ops[0].type == OP_MEM:
                nxt += self.table
            else:
                return None
        return [j for j in nxt if j < len(self.insns)]

    def target(self, i):
        """Index of the in-function target of the direct jump at i, or None."""
        ins = self.insns[i]
        if ins.operands and ins.operands[0].type == OP_IMM:
            return self.index.get(ins.operands[0].imm)
        return None

    def is_branch(self, i):
        return self.insns[i].mnemonic.startswith(("j", "loop"))

    def depths(self):
        """([bytes pushed below the entry esp before each instruction], None), or (None, why).
        Followed along the direct branches from the entry (an entry is None where nothing
        reaches it, or after a call whose callee's `ret N` can't be found); two paths to an
        instruction must agree."""
        import capstone
        esp = capstone.x86.X86_REG_ESP
        n = len(self.insns)
        at = {0: 0}
        work = [0]
        while work:
            i = work.pop()
            depth = at[i]
            ins = self.insns[i]
            m, ops = ins.mnemonic, ins.operands
            if m == "push" and ops[0].size == 4:
                depth = None if depth is None else depth + 4
            elif m == "pop" and ops[0].size == 4:
                depth = None if depth is None else depth - 4
            elif m in ("sub", "add") and ops[0].type == OP_REG and ops[0].reg == esp and ops[1].type == OP_IMM:
                depth = None if depth is None else depth + ops[1].imm * (1 if m == "sub" else -1)
            elif m == "call":
                pop = callee_pop(self.image, ops[0].imm) if ins.bytes[0] == 0xe8 else None
                depth = None if depth is None or pop is None else depth - pop
            elif m == "ret" or self.text[i] == "lea esp, [esp]":
                pass
            elif esp in ins.regs_access()[1]:
                return None, f"{ins.address:#x}: {m} changes esp"
            nxt = self.successors(i) or []
            for j in nxt:
                if j not in at:
                    at[j] = depth
                    work.append(j)
                elif at[j] != depth:
                    if at[j] is None or depth is None:
                        if at[j] is not None:  # an unknown path taints the join
                            at[j] = None
                            work.append(j)
                        continue
                    return None, f"{self.addrs[j]:#x}: esp depth differs between paths ({at[j]} / {depth})"
        return [at.get(i) for i in range(n)], None


_compare = []


def reccmp_compare():
    """reccmp's Compare for this tree (loaded once, ~5 s)."""
    if not _compare:
        os.environ["WINEPREFIX"] = str(ROOT / "toolchain" / "wineprefix")
        os.environ.setdefault("WINEDEBUG", "-all")
        os.chdir(ROOT)
        import argparse
        import logging
        from reccmp.compare import Compare
        from reccmp.project.detect import argparse_parse_project_target
        logging.disable(logging.CRITICAL)
        sys.path.insert(0, str(ROOT / "tools"))
        import reccmp_fixes
        reccmp_fixes.install()
        target = argparse_parse_project_target(argparse.Namespace(target="BIONICLE", paths_target=None))
        _compare.append(Compare.from_target(target))
    return _compare[0]


def aligned_prefilter(entry):
    """Cheap test on the report entry's diff: every differing block pairs its lines one to
    one, and some pair is a raw jump or an esp slot."""
    prs = pairs(entry)
    if not prs or any(ra is None for _, _, ra, _ in prs):
        return False
    return any(JUMP_TEXT.match(o.split("\t")[0].strip()) or "[esp" in o for _, o, _, _ in prs)


def aligned_rules(entry, orig_img, ours_img, trace=None, known=()):
    """R4, R5 and R6 on the whole function, instruction by instruction: reccmp's own full
    line lists (one line per instruction, as long on both sides), compared as it prints them
    (symbol names included) after two normalisations, each verified:
      * a jump with a raw-numbered target prints as a bare displacement. R5: fine when both
        jumps target the same index of the alignment (the displacement differs only because
        an earlier instruction's encoding is longer or shorter). R4: when they target
        different indices, both target sequences run without a branch to a `ret` and read
        the same line by line (the original jumps to one of two identical tails, ours to the
        other).
      * `[esp+N]` operands. R6: one injective map of frame bytes (address = N less the bytes
        pushed so far, known and equal on both sides) takes each original access to ours
        with the same size; caller-side addresses (return address, arguments) map to
        themselves; around an address-taking `lea` the accessed bytes (gaps up to 4) all
        move by the same delta; esp may appear nowhere else but push/pop/call/ret,
        add/sub esp,imm and the cookie xor.
    Mnemonics must agree at every index. Any other difference must be a register choice
    that reccmp's own find_effective_match accepts on the normalised lines (jump rules
    only). Returns the explanations, or None; trace(str) is told why not."""
    say = trace or (lambda s: None)
    result = reccmp_compare().compare_address(int(entry["address"], 16))
    if result is None or result.rdiff is None:
        return None
    # Jump tables follow the code in the listing: a marker line without an address, then one
    # `start + 0xNN` line per entry (offsets from the function's start). They are compared
    # as text, which is only meaningful when every instruction pair has the same size.
    def split(lines):
        for k, (a, t) in enumerate(lines):
            if not a or t.startswith("start + "):
                return [(int(x, 16), y) for x, y in lines[:k]], [y for _, y in lines[k:]]
        return [(int(x, 16), y) for x, y in lines], []
    (code_o, table_o), (code_r, table_r) = split(result.rdiff.orig_inst), split(result.rdiff.recomp_inst)
    if table_o != table_r:
        say("jump tables differ")
        return None
    O, R = Aligned(orig_img, code_o, table_o), Aligned(ours_img, code_r, table_r)
    if len(O.addrs) != len(R.addrs) or not O.ok or not R.ok:
        say("not decodable, or different instruction counts")
        return None
    n = len(O.addrs)
    if any(a.mnemonic != b.mnemonic for a, b in zip(O.insns, R.insns)):
        say("mnemonics differ at some index")
        return None
    if table_o and any(a.size != b.size for a, b in zip(O.insns, R.insns)):
        say("a jump table, and instruction sizes differ")
        return None
    why = []
    to, tr = O.text[:], R.text[:]
    for i in range(n):
        if O.addrs[i] in known:  # a difference the other rules explained
            to[i] = tr[i] = O.text[i]
    jumped = False
    for i in range(n):
        jo, jr = JUMP_TEXT.match(O.text[i]), JUMP_TEXT.match(R.text[i])
        if bool(jo) != bool(jr):
            say(f"index {i}: a raw jump against another form")
            return None
        if not jo:
            continue
        if O.addrs[i] in known:
            continue
        a, b = O.target(i), R.target(i)
        if a is None or b is None:
            say(f"{O.addrs[i]:#x}: a jump out of the function")
            return None
        to[i] = tr[i] = jo.group(1) + " J"
        if a == b:
            if O.text[i] != R.text[i]:
                jumped = True
                why.append(f"{O.addrs[i]:#x}: R5: {jo.group(1)} {jo.group(2)} / {jr.group(2)} both target "
                           f"instruction {a} of {n} (an earlier instruction's encoding length differs)")
            continue

        def tail(X, k):
            out = []
            for j in range(k, n):
                if X.is_branch(j):
                    return None
                out.append(j)
                if X.insns[j].mnemonic == "ret":
                    return out
            return None
        ta, tb = tail(O, a), tail(R, b)
        if not ta or not tb or len(ta) != len(tb):
            say(f"{O.addrs[i]:#x}: targets {a} and {b} aren't branch-free tails of one length ending in ret")
            return None
        for x, y in zip(ta, tb):
            if O.text[x] != R.text[y] or O.insns[x].size != R.insns[y].size or SLOT_TEXT.search(O.text[x]):
                say(f"{O.addrs[i]:#x}: the tails differ at {O.addrs[x]:#x} / {R.addrs[y]:#x}")
                return None
        jumped = True
        why.append(f"{O.addrs[i]:#x}: R4: {jo.group(1)} to the tail at {O.addrs[a]:#x}, ours to the identical tail at "
                   f"{R.addrs[b]:#x} ({len(ta)} instructions up to ret)")
    slots = any(SLOT_TEXT.search(O.text[i]) and O.text[i] != R.text[i] for i in range(n))
    if slots:
        res = slot_bijection(O, R, say)
        if res is None:
            return None
        why.append(res)
        to = [SLOT_TEXT.sub("[esp S]", t) for t in to]
        tr = [SLOT_TEXT.sub("[esp S]", t) for t in tr]
        if to != tr:
            say("other differences besides the esp slots")
            return None
    elif to != tr:
        from reccmp.compare.asm.fixes import find_effective_match
        from reccmp.compare.pinned_sequences import SequenceMatcherWithPins
        diff = SequenceMatcherWithPins(to, tr, [])
        if not jumped or not find_effective_match(diff.get_opcodes(), to, tr):
            say("the other differences aren't register choices")
            return None
        # reccmp's check also excuses relocated lines and positional renamings: they must pass
        # tools/relocsafe.py (dependences and consistent renaming), as in tools/progress.py
        # (Chris's decisions, 2026-12-22). The jump table entries go last, for their jump targets.
        import relocsafe
        rv = relocsafe.check(diff.get_opcodes(), list(zip(O.addrs, to)) + [(None, t) for t in table_o],
                             list(zip(R.addrs, tr)) + [(None, t) for t in table_r], orig_img.read, ours_img.read,
                             relocsafe.readonly(orig_img), relocsafe.readonly(ours_img),
                             relocsafe.ret_live_out(reccmp_compare(), orig_img, ours_img, result.orig_addr,
                                                    result.recomp_addr))
        if not rv.safe:
            say("tools/relocsafe.py does not prove it the same code: " + "; ".join(rv.rejects + rv.problems))
            return None
        import pushdiff
        if pushdiff.permuted_arguments(entry):
            say("permuted call arguments")
            return None
        why.append("other differences: register choices (reccmp's effective check, jumps normalised)")
    elif not jumped:
        return None
    return why


def slot_bijection(O, R, say):
    """R6 (see aligned_rules): the explanation, or None."""
    import capstone
    esp = capstone.x86.X86_REG_ESP
    n = len(O.addrs)
    for X in (O, R):
        for i, t in enumerate(X.text):
            plain = SLOT_TEXT.sub("", t)
            if re.search(r"\besp\b", plain) and not re.match(
                    r"^(add|sub) esp, (0x[0-9a-f]+|\d+)$|^xor \w+, esp$", plain) and t != "lea esp, [esp]":
                say(f"{X.addrs[i]:#x}: esp used as a plain register ({t})")
                return None
    do, why_o = O.depths()
    dr, why_r = R.depths()
    if do is None or dr is None:
        say(why_o or why_r)
        return None
    acc = []  # (index, orig bytes, our bytes, kind); kind: 'r', 'w', 'rw', 'lea'
    for i in range(n):
        if not SLOT_TEXT.search(O.text[i]) or O.text[i] == "lea esp, [esp]":  # (that one is a nop)
            continue
        if do[i] is None or dr[i] is None:
            say(f"{O.addrs[i]:#x}: slot used where the esp depth is unknown")
            return None
        if do[i] != dr[i]:
            say(f"{O.addrs[i]:#x}: esp depth {do[i]} against {dr[i]}")
            return None
        mo = [op for op in O.insns[i].operands if op.type == OP_MEM and op.mem.base == esp]
        mr = [op for op in R.insns[i].operands if op.type == OP_MEM and op.mem.base == esp]
        if len(mo) != 1 or len(mr) != 1 or mo[0].mem.index or mr[0].mem.index or mo[0].size != mr[0].size \
                or mo[0].access != mr[0].access:
            say(f"{O.addrs[i]:#x}: unusual esp operand")
            return None
        lea = O.insns[i].mnemonic == "lea"
        size = 4 if lea else mo[0].size
        if not size or not (lea or mo[0].access & 3):
            say(f"{O.addrs[i]:#x}: slot of unknown size or access")
            return None
        ao, ar = mo[0].mem.disp - do[i], mr[0].mem.disp - dr[i]
        if any(-1 < b < 4 for x in (ao, ar) for b in range(x, x + size)):
            say(f"{O.addrs[i]:#x}: access reaches the return address ({ao:+d} / {ar:+d})")
            return None
        access = mo[0].access & 3
        if O.insns[i].mnemonic.startswith(("fst", "fist", "fnst", "fbstp", "fnsave", "fsave")):
            access = 2  # capstone reports x87 stores as reads
        kind = "lea" if lea else {1: "r", 2: "w", 3: "rw"}[access]
        acc.append((i, [ao + k for k in range(size)], [ar + k for k in range(size)], kind))
    # Argument-area bytes: an access to one before it is written on any path is the incoming
    # value (it must be the same byte on both sides); once written on every path it is scratch
    # like a local. A byte written on only some paths at an access is refused.
    phase = {}
    for col, X in ((1, O), (2, R)):
        res = arg_phases(X, [(a[0], a[col], a[3]) for a in acc])
        if isinstance(res, str):
            say(res)
            return None
        phase[col] = res
    f, g, escapes, count, incoming = {}, {}, [], 0, 0
    for i, bo, br, kind in acc:
        po, pr = phase[1].get(i), phase[2].get(i)
        if po != pr:
            say(f"{O.addrs[i]:#x}: the argument bytes are the incoming value on one side only")
            return None
        if po == "incoming":
            if bo != br:
                say(f"{O.addrs[i]:#x}: an incoming argument moves ({bo[0]:+d} -> {br[0]:+d})")
                return None
            incoming += 1
            continue
        if kind == "lea":
            escapes.append(bo[0])
        for x, y in zip(bo[:1] if kind == "lea" else bo, br[:1] if kind == "lea" else br):
            if f.setdefault(x, y) != y or g.setdefault(y, x) != x:
                say(f"{O.addrs[i]:#x}: frame byte {x:+d} (ours {y:+d}) breaks the bijection: it is already "
                    f"{f.get(x, 0):+d} in ours, or ours is already the image of {g.get(y, 0):+d}")
                return None
        count += 1
    keys = sorted(f)
    clusters, cur = [], keys[:1]
    for b in keys[1:]:
        if b - cur[-1] <= 5:
            cur.append(b)
        else:
            clusters.append(cur)
            cur = [b]
    if cur:
        clusters.append(cur)
    for c in clusters:
        if any(c[0] <= e <= c[-1] for e in escapes) and len({f[b] - b for b in c}) != 1:
            say(f"an address-taken slot's neighbours ({c[0]:+d}..{c[-1]:+d}) don't move together")
            return None
    moves = sorted({(a, f[a]) for a in f if f[a] != a})
    return (f"R6: {count + incoming} esp-slot accesses; {count} under one bijection of frame bytes (esp depth equal "
            f"at each), {incoming} reading incoming arguments unmoved: "
            + ", ".join(f"{a:+#x}->{b:+#x}" for a, b in moves[:6]) + (" ..." if len(moves) > 6 else ""))


def arg_phases(X, acc):
    """{index: 'incoming' | 'scratch'} for the slot accesses acc [(index, bytes, kind)] of one
    side, or the reason it can't be told. Only bytes of the argument area (>= 4) can be the
    incoming value; the rest is scratch. Forward may/must analysis of "written on some/every
    path so far" over the branches."""
    n = len(X.addrs)
    tracked = {b for _, bytes_, _ in acc for b in bytes_ if b >= 4}
    by_index = collections.defaultdict(list)
    for i, bytes_, kind in acc:
        by_index[i].append((bytes_, kind))
    if not tracked:
        return {i: "scratch" for i, _, _ in acc}
    succ = []
    for i in range(n):
        nxt = X.successors(i)
        if nxt is None:
            return f"{X.addrs[i]:#x}: a jump the listing can't follow, with argument slots in use"
        succ.append(nxt)
    state = {0: (frozenset(), frozenset())}  # index -> (written on every path, on some path)
    work = [0]
    out = {}
    while work:
        i = work.pop()
        must, may = set(state[i][0]), set(state[i][1])
        for bytes_, kind in by_index.get(i, []):
            hit = [b for b in bytes_ if b in tracked]
            if kind != "w":  # a read, read-modify-write or an address taken
                if hit and any(b in must for b in hit) != all(b in must for b in hit) \
                        or any(b in may and b not in must for b in hit):
                    return f"{X.addrs[i]:#x}: an argument slot written on only some paths is read here"
                out[i] = "scratch" if hit and all(b in must for b in hit) or not hit else "incoming"
            else:
                out[i] = "scratch"
            if kind in ("w", "rw"):
                must.update(hit)
                may.update(hit)
        new = (frozenset(must), frozenset(may))
        for j in succ[i]:
            cur = state.get(j)
            nxt = new if cur is None else (cur[0] & new[0], cur[1] | new[1])
            if nxt != cur:
                state[j] = nxt
                work.append(j)
    for i, _, _ in acc:
        out.setdefault(i, "scratch")
    return out


STATS = collections.Counter()


def final_cleanup(last_both, ours_tail, orig_img, ours_img, fo, sizes={}):
    """R7 (see the module docstring): the explanation, or None."""
    if not sizes:
        sizes.update({int(r["address"], 16): int(r["size"]) for r in csv.DictReader(open(FUNCS))})
    oa, ra = int(last_both[0], 16), int(last_both[2], 16)
    oi, ri = decode(orig_img, oa), decode(ours_img, ra)
    if oi is None or ri is None or oi.mnemonic != "call" or ri.mnemonic != "call":
        return None
    o_next, r_next = oa + oi.size, ra + ri.size
    if [int(x[0], 16) for x in ours_tail] != [r_next, r_next + 1]:
        return None
    if ours_img.read(r_next, 2) != b"\x59\xc3" or orig_img.read(o_next, 4) != b"\x83\xc4\x04\xc3":
        return None
    end = o_next + 4
    if sizes.get(fo) is not None and fo + sizes[fo] != end:
        if orig_img.read(end, 1) not in (b"\xcc", b"\x90"):
            return None
    return f"{o_next:#x}: R7: add esp, 4; ret against our pop ecx; ret (ecx and flags dead at ret)"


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
        defer = []
        why = check(e, orig_img, ours_img, gvars, ext, folded, callees, defer)
        if why and defer:
            # Differences the other rules explained, plus jumps and esp slots for R4-R6.
            known = {int(x.split(":")[0], 16) for x in why if not x.endswith(": deferred")}
            rest = aligned_rules(e, orig_img, ours_img, known=known)
            why = [x for x in why if not x.endswith(": deferred")] + rest if rest else None
        elif not why and aligned_prefilter(e):
            why = aligned_rules(e, orig_img, ours_img)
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
        for rule in ("R1", "R2", "R3", "R4", "R5", "R6", "R7"):
            rules[rule] += f"{rule}:" in text
    print(f"{len(found)} functions identical apart from unnamed addresses; functions using "
          f"R1 {rules['R1']}, R2 {rules['R2']}, R3 {rules['R3']}, R4 {rules['R4']}, R5 {rules['R5']}, "
          f"R6 {rules['R6']}, R7 {rules['R7']}")


if __name__ == "__main__":
    main()
