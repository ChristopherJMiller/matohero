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

Unit rs9 (2026-12-31, after the audits aud16b and aud16a; tools/relocsafe.py's "Unit rs9" LW, SX, ES, SE):
  * Code only from read-only executable sections (in_code: one section with IMAGE_SCN_MEM_EXECUTE and without
    IMAGE_SCN_MEM_WRITE): decode() and decode_detail() give nothing for other bytes, so every walk here refuses them;
    R7 and the folded copies read code only.
  * listing_bytes_why takes relocsafe.listing_why's check of both listings first (branch targets at line starts, no
    overlap, no fall into a table).
  * _esp_step decides from the bytes: every register part of esp and ebp (sp, spl, bp, bpl), the operand and address
    size prefixes; it models push, pop, add and sub of an immediate, `mov esp, ebp`, leave, `lea esp, [ebp or esp +
    k]` and `and esp, imm` (lost) and refuses every other write (AUD16B_om_leave16: `66 c9`; AUD16B_om_sp16).
  * callee_pop_balanced walks sets of depths (a join their union), so a ret is checked against every path's depth;
    what its walk meets: lost (no pop; a direct caller's depth LOST) at a ret where esp may be other than its entry
    value, an esp write _esp_step refuses, a store to fs:[0] (seh_store; OFFSETMATCH_NO_SEH_REFUSED=1: off); the
    assumption's case (no pop; a direct caller's depth not known) at a tail call through a pointer (OFFSETMATCH_TAIL_
    LOST=1: unfollowed) and, as before, at a path it cannot follow (a switch table, a trap, the cap, a call into its
    own cycle; lost since unit rs10, OFFSETMATCH_NO_CALLEE_LOST=1: the assumption's case). OFFSETMATCH_ESP_ASSUMED=1:
    every depth not known taken, as before. Aligned.depths takes a call's pop only for a direct call, and every other
    instruction's step from _esp_step.
  * om_kind: ud0 and ud1 are traps, as ud2.

Unit rs10 (2026-12-31, the maintainer's decision 173 on unit rs9's question):
  * A readable callee that callee_pop_balanced's walk cannot follow (a switch table it does not follow, a decoding
    failure, a trap, its cap, a call into its own cycle) gives its callers no pop: OFFSETMATCH_CALLEE_LOST on by
    default (OFFSETMATCH_NO_CALLEE_LOST=1: as before, the assumption's case). Only a callee the check cannot read (a
    call through a pointer, an import, a tail call through a pointer at the entry depth: the integrator's reading of
    rs9's other point) leaves its caller's depth not known.
  * callee_pop_balanced follows a switch's dispatch `jmp dword ptr [R*4 + T]` where its guard dominates it: `cmp R,
    K` whose flags reach a `ja` falling through towards the dispatch, R unchanged between (_jt_keeps: only mov,
    movzx, movsx, lea, push, pop, fld, fild, fst, fstp and nop that write no part of R pass), or the two-level form's
    byte table (`movzx R2, byte ptr [R + B]`); T and B read from sections not written (read_only), every entry in the
    function's own code (at or above its entry, below T) in a read-only executable section (in_code), each walked; a
    function whose walk followed a table pops its own rets' `ret N` (OFFSETMATCH_NO_TABLES=1: no table followed).

Unit rs11 (2027-01-01, after the audit aud17b: the integrator's rulings; relocsafe.py "The audit aud17b's holes"):
  * listing_bytes_why checks the listing with R7's tail (r7_tail: `add esp, 4; ret` read past the end), so a fall
    past the listing's end is well formed only onto a trap or R7's bytes (A).
  * TJ only through an absolute `[X]` in the image (_tail_pointer; C); ebp's depth forgotten after a direct call whose
    callee's frame walk does not show ebp preserved (_callee_keeps_ebp; D).
  * Past a call through a pointer a depth is an interval (the callee pops no more than its caller pushed:
    _opaque_depths, _at_entry; E, OM_ESP_BOUND, OFFSETMATCH_NO_ESP_BOUND=1: None, as before).
  * A trap ends its path (OM_TRAP_END, decisions 160 and 175; OFFSETMATCH_NO_TRAP_END=1: decision 173's trap), and a
    call cycle's pops are proved by induction (OM_CYCLE_INDUCTION; OFFSETMATCH_NO_CYCLE_INDUCTION=1: a call back into
    the walk a path not followed): callee_pop_balanced's docstring (since unit rs13, a component at a time).
  * seh_store refuses a load of the TIB's own address too (relocsafe.TIB_NOSELF); a table's bytes only where
    relocsafe.table_ok says (not the import table, written by the loader: _table_ok); in_code and read_only give an
    image with no section list no range.

Unit rs13 (2027-01-01, after the audit aud18b: the integrator's rulings; relocsafe.py "The audit aud18b's holes"):
  * callee_pop_balanced's call cycles by induction a whole strongly connected component of the call graph at once
    (_cpb_callees: each function's direct callees on its walk's paths, a walk that rests on no other answer; Tarjan's
    algorithm; _cpb_component): one hypothesis per member, every member walked under the hypotheses, the answers kept
    only where every member's walk gives its own, else every member none; no answer and no opaque mark is recorded
    before the component's, so none depends on which function is asked first. Before, a member's answer could rest on
    a hypothesis whose owner's walk never checked it (AUD18B_om_cycle_unconfirmed), and a walk in progress left an
    opaque mark a caller took for code not read (AUD18B_om_cycle_opaque).
  * TJ reads a tail jump through a pointer `jmp dword ptr [X]` as a tail call only where read_only(image, X, X + 4)
    holds (.rdata, the import table there): a writable static may hold a copy of the return address
    (AUD18B_om_tail_global_ret_slot); before, any X in the image's sections (_tail_pointer).
Unit rs15 (2027-01-01, after the audit aud20b: the integrator's rulings; relocsafe.py "Unit rs15"):
  * One table: callee_pop_balanced's walk reads every instruction's row of tools/relocsafe.py's instruction table
    (table_insn: relocsafe.decode(), each operand read and written, whole or part, by the SDM, the implicit ones, the
    flags, the x87 and xmm state), and refuses one with none (OFFSETMATCH_NO_TABLE_ROWS=1: walked past, as before);
    its esp and ebp steps (_esp_step) take the parts of esp and ebp an instruction writes from its row too, with
    capstone's register writes (which agree on every form tried; a write either names counts); _ra_step reads what an instruction reads and writes from that row, not from capstone's access marks, which miss
    cmpxchg's, cmpxchg8b's, the rotates', setcc's and the SSE stores' writes (W), and a copy of a register's part is no
    copy of the whole (P).
  * One placing: every memory access is placed by relocsafe.place() (_ra_base gives it the walk's depths as offsets):
    a segment override es:, ds:, ss: or cs: flat, gs: refused (E); a string instruction's access through its own
    register, a repeated one by ecx's constant where the walk knows it (_COUNT), else from its start up, DF clear
    where no std or popfd of the function may set it (S).
  * F: the status flags are followed as a register is ("flags" in _ra_step's registers; RELOCSAFE_NO_RA_FLAGS=1: not;
    unit rs16, FA: AF on its own, "af").
  * K: across a direct callee ebx, esi, edi and ebp keep their values only where the callee's frame walk shows them
    preserved (relocsafe's finfo); a call through a pointer and an import by the convention
    (OFFSETMATCH_NO_CALLEE_KEPT=1: every callee by the convention, as before).
  * T: the addresses each walk reaches (_OM_REACHED), for relocsafe's finfo: its fallback to this walk settles only a
    node this walk never reaches (past a table's guard) or an exit where relocsafe's walk lost esp.
  * Reentrance: K asks relocsafe's finfo, whose fallbacks ask this walk again; a function asked from inside its own
    component's walk (_CPB_ACTIVE) gets no answer (None), Tarjan skips such a member, and K asks only a callee already
    answered (_CPB_CACHE); before, a nested walk answered a component's members alone and overwrote the component's
    answers (RS15_om_reentry).
Unit rs16 (2027-01-02, after the audit aud21b: the integrator's rulings; relocsafe.py "Unit rs16"), by construction:
  * I: relocsafe's Acc normalises `[reg*1 + d]` (an index of scale 1, no base) to a base, so place() puts it at that
    register's offset, not among frame objects (RELOCSAFE_NO_INDEX_BASE=1: as before).
  * PM: pop m32's address through esp is the row's (sp+4: from esp after the increment, the SDM), so `pop dword ptr
    [esp]` stores at the entry esp's slot here and in R6 (RELOCSAFE_NO_POP_SP_AFTER=1: as before).
  * FA: AF has its own mark ("af" in _ra_step's registers, relocsafe's RA_AF), which an instruction leaving AF
    undefined (test, and, or, xor, the shifts) does not clear; lahf and pushfd read it (RELOCSAFE_NO_RA_AF=1: not).
  * XD: FDP and FSW are cells like the others for the mark (relocsafe._ra_x87_cells, the one rule of both walks): an
    x87 instruction whose memory operand's address or compare a value of the return address reaches makes its return
    not known (RELOCSAFE_NO_RA_FDP_FSW=1: as before).
  * AL: an access through esp at a LOST depth (an esp write _esp_step does not model, a join of more than DEPTHS
    depths, an aligned frame past a call through a pointer) is placed "any" (_ra_base's UNPLACED), not skipped, and a
    push there may write anywhere (not home, every pushed slot dropped); a copy of esp made there (`mov r32, esp`,
    `lea r32, [esp + k]`) is one of a depth not known (UNPLACED; before, no copy: a store through it not judged); a
    WAIT path and a depth not known (None, only with the bound switched off) are not judged, as before
    (OFFSETMATCH_NO_LOST_ANY=1: as before).
  * AD: `and esp, imm` no longer loses esp: each depth D becomes the interval (D, D + ~imm) tagged "and" (_aligned),
    which no assumption takes for the entry esp (_at_entry false: a ret there is lost, as before) and a call through a
    pointer makes LOST; an access through the aligned esp, or through a copy of it (`mov r32, esp`, `lea r32, [esp +
    k]`: the interval moved, _shift), is placed over the interval (_ra_base), so the CRT's _ftol2, whose stores sit
    below its aligned frame's top, keeps its pop (with AL alone it had none, and two counted functions through R6 with
    it). A push at an interval's depths, the bound's or AD's, drops every pushed slot it may overlap.
    R6's own depth walk refuses an interval (as it refused LOST). OFFSETMATCH_NO_ALIGNED=1: LOST, as before.
  * JT, DT: a switch's entries are table_guards' (the guard on every path into the dispatch, the entries under it, each
    in the function's own code), the one reading relocsafe's walks (jump_table, image_succ) and df_may_set follow too;
    callee_pop_balanced's walk no longer tracks the guard itself (RELOCSAFE_NO_GUARDED_TABLES=1: relocsafe's walks
    read a table's dwords within 64 KB of its dispatch, as before).
  * The gaps: seh_store and R6's esp operands (_esp_operand) read the instruction's row, not capstone's access marks
    (which give cmpxchg's store to fs:[0] as a read: RS16_om_seh_cmpxchg); with no row, any fs: operand refuses
    (OFFSETMATCH_NO_ACCESS_ROWS=1: as before).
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
# (unit rs8) find() counts a function only where its paired lines' bytes pair too (listing_bytes);
# OFFSETMATCH_NO_BYTES=1: off, as before (for comparisons)
BYTES_CHECKED = not os.environ.get("OFFSETMATCH_NO_BYTES")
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
        if not in_code(orig_img, addr, addr + sizes[addr]):
            continue  # (unit rs9: code from a read-only executable section only)
        copies = [a for a in mangled if ours_img.read(a, sizes[addr]) == want and in_code(ours_img, a, a + sizes[addr])]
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


IMAGE_SCN_MEM_EXECUTE, IMAGE_SCN_MEM_WRITE = 0x20000000, 0x80000000


def in_code(image, lo, hi):
    """(unit rs9, after the audit aud16b: decision 168's backing) Does [lo, hi) lie in one section of image that is
    executable (IMAGE_SCN_MEM_EXECUTE) and not writable (IMAGE_SCN_MEM_WRITE)? Every walk and decoder here and in
    tools/relocsafe.py reads an instruction only there (decode, decode_detail, bounded_extent, R7's bytes;
    relocsafe.decode, listing_why): neither image is marked NX_COMPAT, so under Windows' default DEP (OptIn) .data and
    .shr can run too, and code there could be written while it runs, which decision 168's assumption excludes but
    tools/progress.py's writable_code checks only for the sections marked executable; a write to a read-only section
    faults, which the Assumptions rule out. An image with no section list: no range (unit rs11, after the audit aud17b:
    before, any range, for the tests' stand-ins of code alone, which carry a section list now). Both images' code is
    their .text (read and execute): every direct transfer the walks follow lands there (the audit aud16b's sweep)."""
    secs = getattr(image, "sections", None)
    if secs is None:
        return False
    return any(s[1] <= lo and hi <= s[2] and s[3] & IMAGE_SCN_MEM_EXECUTE and not s[3] & IMAGE_SCN_MEM_WRITE
               for s in secs)


def decode(image, va):
    """The capstone instruction at va in image, or None: not decodable, or (unit rs9) not in a read-only executable
    section (in_code)."""
    import capstone
    md = getattr(decode, "md", None)
    if md is None:
        md = decode.md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    insn = next(md.disasm(image.read(va, 16), va), None)
    return insn if insn is not None and in_code(image, va, va + insn.size) else None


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
        key = (img, value)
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
        dec = lambda a: decode_detail(self.orig_img, a)  # (unit rs9: in_code's sections only)
        pc, far, jumps = va, va, []
        try:
            while pc - va <= 0x400:
                insn = dec(pc)
                # (unit rs8) by om_kind: a trap and every kind it refuses (xbegin, a system call, a far transfer) end
                # the extent with no answer, as int3, hlt, ud2, int, retf and iret did
                kind = om_kind(insn)[0] if insn is not None else None
                if kind in (None, "trap") or insn.mnemonic in ("in", "out"):
                    return None
                pc += insn.size
                if kind == "ret":
                    if pc > far:
                        break
                    continue
                if kind in ("jump", "jcc"):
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
    """decode with capstone's details; None as decode's (unit rs9: outside a read-only executable section too)."""
    import capstone
    md = getattr(decode_detail, "md", None)
    if md is None:
        md = decode_detail.md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        md.detail = True
    insn = next(md.disasm(image.read(va, 16), va), None)
    return insn if insn is not None and in_code(image, va, va + insn.size) else None


LEGACY_PREFIXES = frozenset((0xF0, 0xF2, 0xF3, 0x2E, 0x36, 0x3E, 0x26, 0x64, 0x65, 0x66, 0x67))
JUMP_NAMES = frozenset(("jmp", "jecxz", "jcxz") + tuple(
    "j" + c for c in "o no b ae e ne be a s ns p np l ge le g".split()))
TRANSFER_NAMES = JUMP_NAMES | {"call", "ret", "loop", "loope", "loopne"}
STRING_NAME = re.compile(r"(movs|stos|lods|cmps|scas|ins|outs)[bwd]?$")


def raw_prefixes(ins):
    """The legacy prefix bytes ins starts with, from its bytes (capstone's prefix list keeps one of each group and
    drops some: `f2 a5` lists none)."""
    out = []
    for b in ins.bytes:
        if b not in LEGACY_PREFIXES:
            break
        out.append(b)
    return out


def kind_why(ins):
    """(unit rs7, after unit fx11's finding in dfequiv: its kind_why) Why the kind of transfer capstone's name gives
    the instruction ins is not what its bytes encode, or None. callee_pop and Aligned (successors, is_branch, depths,
    R4's tails) read capstone's names: a jump is a name starting with j or loop, a ret the name `ret`, a call `call`.
    capstone reads some prefixes into the name (`f2 eb` is `bnd jmp`, `f2 74` `bnd je`, `3e eb` `notrack jmp`,
    `f3 c3` `repz ret`, `f2 e8` `bnd call`), which those took for no transfer and walked past; it names the 16-bit
    forms (0x66: EIP truncated to 16 bits, a call pushes 2 bytes, `66 c3` pops 2; 0x67: cx for a loop or jcxz) as the
    32-bit ones; and a far call or jump through memory (`ff /3`, `ff /5`) as `call` and `jmp`, `lcall`, `ljmp`,
    `retf` and `iretd` as none of them. Each is refused, by its bytes: a name of two words but a rep word on a string
    instruction or a lock; a name starting with j that is no jump; a far transfer; a transfer with 0x66 or 0x67."""
    w = ins.mnemonic.split()
    if len(w) == 2 and (w[0] == "lock" or w[0] in ("rep", "repe", "repz", "repne", "repnz") and STRING_NAME.match(w[1])):
        w = w[1:]
    if len(w) != 1:
        return f"`{ins.mnemonic} {ins.op_str}`: a prefix capstone reads into the name"
    m = w[0]
    pf = raw_prefixes(ins)
    op = ins.bytes[len(pf)] if len(pf) < len(ins.bytes) else None
    modrm = ins.bytes[len(pf) + 1] if len(pf) + 1 < len(ins.bytes) else None
    if m in ("lcall", "ljmp", "retf", "iret", "iretd", "iretw") or m.startswith(("retf", "iret")) \
            or op == 0xFF and modrm is not None and (modrm >> 3) & 7 in (3, 5):
        return f"`{ins.mnemonic} {ins.op_str}`: a far transfer"
    if m.startswith("j") and m not in JUMP_NAMES or m.startswith(("ret", "call", "loop")) and m not in TRANSFER_NAMES:
        return f"`{ins.mnemonic} {ins.op_str}`: a transfer of a name this file does not read"
    if (m in TRANSFER_NAMES or op == 0xFF and modrm is not None and (modrm >> 3) & 7 in (2, 4)) \
            and (0x66 in pf or 0x67 in pf):
        return f"`{ins.mnemonic} {ins.op_str}`: a 16-bit transfer ({'0x66' if 0x66 in pf else '0x67'})"
    return None


# (unit rs8, after the audit aud15a) capstone's groups of an instruction that may transfer control: any instruction in
# one of them that om_kind does not name is refused (xbegin's RTM, the traps and system calls, the far returns)
FLOW_GROUPS = frozenset(("jump", "call", "ret", "int", "iret", "branch_relative", "privilege", "rtm"))
OM_KINDS = ("fall", "call", "jump", "jcc", "ret", "trap")  # (om_kind's kinds; every walk here handles each)


def om_kind(ins):
    """(unit rs8, after the audit aud15a) (kind, None) of the capstone instruction ins for this file's walks
    (callee_pop, callee_pop_balanced, Aligned's successors, is_branch, depths and R4's tails), one of OM_KINDS, or
    (None, why) where no walk here models it: one dispatch over every kind capstone's names and groups give. `ret`
    (near, `ret N`), `call` (near, direct or through a pointer), `jmp` (jump), a conditional jump, loop, loope, loopne
    or jecxz (jcc), int3, ud2, ud0, ud1 (unit rs9) and hlt (trap: no successor, a fault the checks assume never
    happens), anything in none of capstone's transfer groups (fall: it goes on to the next instruction). Refused: what kind_why refuses (a far
    transfer, a prefix capstone reads into the name, a 16-bit one), and every other instruction of a transfer group:
    xbegin (RTM: a branch to its fallback when the transaction aborts; capstone groups it a relative jump), xabort and
    xend, int n, int1, into, sysenter, syscall (a system call need not return to the next instruction), sysexit, sysret,
    iretd, retf, and the privileged ones (a fault in user mode). Before, each walk read capstone's names by itself:
    xbegin and the system calls fell through (AUD15A's G_xbegin_pop: `xbegin L; ret 4; L: ret 8` read as a pop of 4)."""
    why = kind_why(ins)
    if why:
        return None, why
    m = ins.mnemonic.split()[-1] if ins.mnemonic.startswith("lock ") else ins.mnemonic
    if m == "ret":
        return "ret", None
    if m == "call":
        return "call", None
    if m == "jmp":
        return "jump", None
    if m in JUMP_NAMES or m in ("loop", "loope", "loopne"):
        return "jcc", None
    if m in ("int3", "ud2", "hlt", "ud0", "ud1"):
        return "trap", None  # ((unit rs9) ud0 and ud1 always raise #UD, as ud2: traps)
    groups = {ins.group_name(g) for g in ins.groups}
    if groups & FLOW_GROUPS or m.startswith(("xbegin", "xabort", "xend", "sys", "int", "iret", "retf")):
        return None, (f"`{ins.mnemonic} {ins.op_str}`: a transfer this file's walks do not model "
                      f"({', '.join(sorted(groups & FLOW_GROUPS)) or m})")
    return "fall", None


POP_CAP = 400  # (callee_pop's instructions; past it, no answer)


def callee_pop(image, target, cache={}):
    """Bytes the function at target pops from its caller's stack (`ret N`): every ret
    reachable through its direct branches (at most 400 instructions, a tail `jmp rel32`
    followed) has the same operand; None if there are none, they differ, or an indirect
    jump or a decoding failure is in the way, or (unit rs7) an instruction whose bytes are
    another transfer than capstone's name says (kind_why: `repz ret`, `bnd jmp`, `66 c3`).
    (Unit rs8, after the audit aud15a) By om_kind's dispatch: a trap (int3, ud2, hlt) and every kind om_kind refuses
    (xbegin, a system call, a far return) give None; and a walk the cap cuts short gives None (before, it answered from
    the paths it had walked: `je LONG; ret 4; LONG: 500 nops; ret 8` gave 4). Its rets are read as they are: esp at
    each is taken for its entry value, which callee_pop_balanced checks (tools/dfequiv.py's own walks check theirs)."""
    key = (image, target)
    if key in cache:
        return cache[key]
    rets, seen, work, bad = set(), set(), [target], False
    while work and not bad:
        va = work.pop()
        while va not in seen:
            if len(seen) >= POP_CAP:
                bad = True
                break
            seen.add(va)
            try:
                ins = decode_detail(image, va)
            except Exception:
                ins = None
            kind = om_kind(ins)[0] if ins is not None else None
            if kind is None or kind == "trap":
                bad = True
                break
            if kind == "ret":
                rets.add(ins.operands[0].imm if ins.operands else 0)
                break
            if kind in ("jump", "jcc"):
                if not ins.operands or ins.operands[0].type != OP_IMM:
                    bad = True
                    break
                work.append(ins.operands[0].imm)
                if kind == "jump":
                    break
            va += ins.size  # (fall, call: the next instruction)
    out = next(iter(rets)) if len(rets) == 1 and not bad and not work else None
    cache[key] = out
    return out


LOST = "lost"  # (unit rs9) callee_pop_balanced's depth where the walk lost esp in code it reads (no pop at a ret)
# (unit rs11; unit rs13) the depth past a call of a member of the walk's own component with no hypothesis yet (the
# component's first walk, and the shape walk's every call): the path goes on so the rets it reaches say their `ret N`
# (the hypotheses, _cpb_component); such a walk's answer is never taken
WAIT = "wait"
DEPTHS = 8  # (unit rs9) the most known depths a node's state holds before it is LOST (a loop that pushes)
# (unit rs16, after the audit aud21b's AL) AD: `and esp, imm` gives each depth D the interval (D, D + ~imm), tagged
# "and" (_aligned: no assumption takes it for the entry esp, _at_entry; a call through a pointer makes it LOST), so an
# access through an aligned frame's esp is placed where esp may be (_ra_base: the interval's offsets) and _ftol2's
# stores below its frame's top stay below the return address; ALIGN_CAP the widest such interval.
# OFFSETMATCH_NO_ALIGNED=1: LOST, as before, for comparisons
OM_ALIGNED = not os.environ.get("OFFSETMATCH_NO_ALIGNED")
ALIGN_CAP = 0x1000
OM_ESP_ASSUMED = bool(os.environ.get("OFFSETMATCH_ESP_ASSUMED"))  # (unit rs9) =1: any depth not known taken, as before
# (unit rs9) =1: a jump through a pointer (a tail call through one) loses esp as any unmodelled transfer does (no pop
# for its function or a direct caller); off: it is a call through a pointer and its ret, the assumption's case
OM_TAIL_LOST = bool(os.environ.get("OFFSETMATCH_TAIL_LOST"))
# (unit rs9; on by default since unit rs10, the maintainer's decision 173) a direct callee whose own walk meets a path
# it cannot follow (a switch table it does not follow, a decoding failure, a trap, its cap, a call into its own cycle)
# is code the check reads: it loses esp (LOST: no pop at a ret past it), the integrator's ruling in full.
# OFFSETMATCH_NO_CALLEE_LOST=1: off, as before (its callers' depth not known, None, the assumption's case; a ret at
# another depth or an esp write _esp_step does not model is LOST either way), for comparisons
OM_CALLEE_LOST = not os.environ.get("OFFSETMATCH_NO_CALLEE_LOST")
# (unit rs9) (image, target) of callees whose pop rests on code the check cannot read; (unit rs13) an answer's
# mark only, written with the answer (_cpb_answer), never for a walk in progress
_POP_OPAQUE = set()
OPAQUE = "opaque"  # (unit rs13) _cpb_walk's at_call: the callee's pop rests on code the check cannot read
# (unit rs11, rs10's point: the integrator's ruling) a trap (int3, ud2, ud0, ud1, hlt) ends its path, by the accepted
# decisions 160 (the game runs normally: no debug trap, so no debugger resumes it) and 175 (no exception handler
# outside the code read resumes the code read): the exception it raises goes to a handler outside the code read, and
# none comes back to it, so no ret of the function runs on that path; the pop is then the walk's own rets' `ret N`
# (callee_pop gives none past a trap). OFFSETMATCH_NO_TRAP_END=1: a trap is a path the walk cannot follow, as before
OM_TRAP_END = not os.environ.get("OFFSETMATCH_NO_TRAP_END")
# (unit rs11, rs10's point: the integrator's ruling; unit rs13, after the audit aud18b: a whole strongly connected
# component of the call graph at once, _cpb_component) a call cycle's pops by induction: each member of the component
# is taken to pop what its own rets say (the hypothesis), every member walked under the hypotheses, and the answers
# kept only where every member's walk gives its own hypothesis (else every member gives none).
# OFFSETMATCH_NO_CYCLE_INDUCTION=1: a call of a member of the caller's own component is a path the walk cannot
# follow, as before
OM_CYCLE_INDUCTION = not os.environ.get("OFFSETMATCH_NO_CYCLE_INDUCTION")
_POP_SHAPE = {}  # (unit rs13) (image, target) -> the direct callees its walk's paths reach (_cpb_callees)
INDUCTION_ROUNDS = 4  # (unit rs11; unit rs13) the most walks of a component under hypotheses (_cpb_component)
# (unit rs9, after the audit aud16a: the integrator's ruling) a store to fs:[0] makes callee_pop_balanced's walk lost
# (seh_store); OFFSETMATCH_NO_SEH_REFUSED=1: read past it, as before
OM_SEH_REFUSED = not os.environ.get("OFFSETMATCH_NO_SEH_REFUSED")
# (unit rs16, after the audit aud21b's note: rs15's structural rule) seh_store and R6 (slot_bijection) read the
# instruction's row of the one table (relocsafe.seh_store; _esp_operand); OFFSETMATCH_NO_ACCESS_ROWS=1: capstone's
# access marks, as before, for comparisons
OM_ACCESS_ROWS = not os.environ.get("OFFSETMATCH_NO_ACCESS_ROWS")


# (unit rs11, after the audit aud17b's E: the integrator's ruling, aud17b's option (b)) a callee through a pointer pops
# no more than its caller pushed: past it a depth is the interval (lo, hi) it may be in (from the depth at the call,
# D, down to 0: _opaque_depths), moved by the later steps, and a ret takes its `ret N` only where every path's depth is
# 0 or an interval holding 0. OFFSETMATCH_NO_ESP_BOUND=1: None, any later move absorbed, as before
OM_ESP_BOUND = not os.environ.get("OFFSETMATCH_NO_ESP_BOUND")


# (unit rs14, after the audit aud19b: the integrator's rulings A and B) the walk tracks the function's own return address
# as a value in its slot (_ra_step): a ret returns through it only where its slot holds it; a write of another value that
# may reach [entry esp, entry esp + 4) (placed by relocsafe.place(), unit rs15: through esp, ebp, or a 32-bit register
# holding a copy of esp by mov, xchg, lea, push esp and pop, add and sub of a constant; a string instruction's through
# its own register) makes the function's pop lost and its return not known (returns_home; LOST for a direct caller),
# as a call or jump through its value (`call dword ptr [esp]`, `mov eax, [esp]; call eax`) does; a read that only
# copies it (`push dword ptr [esp]`) is allowed. OFFSETMATCH_NO_RA_HOME=1: not tracked, as before, for comparisons
OM_RA_HOME = not os.environ.get("OFFSETMATCH_NO_RA_HOME")
_RA_WHY = {}  # (unit rs14) (image, target) -> why the last walk of it found its return not known (_ra_step), or None
# (unit rs15, after the audit aud20b's T) (image, target) -> the addresses its last walk reached (relocsafe's finfo: a node
# of its frame walk that this walk never reaches lies on no path a switch's guard lets through)
_OM_REACHED = {}
# (unit rs15) A walk that asks relocsafe's finfo about a callee (K below, rs11's D) may be asked again from inside:
# finfo's fallbacks call returns_home, so callee_pop_balanced runs inside one of its own walks. _CPB_ACTIVE holds the
# (image, member) pairs of the components _cpb_component is walking: such a question about one of them gets none (None,
# not recorded), a nested Tarjan takes one for a leaf with no answer (LOST for its callers, not recorded for it), and a
# component's member a nested question answered keeps that answer (_cpb_component walks the others under it). K asks
# finfo only about a callee already answered (_CPB_CACHE: outside the component, by Tarjan's order); of a member, or
# in a shape walk, it takes no register kept. Before (K asking of every callee), a nested walk answered a component's
# members alone and the outer one's answers were overwritten (RS15_om_reentry: F 4 with OFFSETMATCH_ESP_ASSUMED=1 where
# the component's induction gives none).
_CPB_ACTIVE = set()
_CPB_CACHE = {}
RA0 = (True, frozenset(), frozenset(), frozenset())  # (_ra_step's state at the entry: the slot holds it, nothing else)
_COUNT = "ecx:count"  # (unit rs15, S) _ra_step's copies' key for ecx's constant (`mov ecx, N`): a repeat prefix's count
# (unit rs15, after the audit aud20b's K: the integrator's ruling) across a direct callee the walk takes ebx, esi, edi and
# ebp for kept only where the callee's own frame walk shows them preserved (tools/relocsafe.py's finfo, as relocsafe's
# walk takes a callee's registers); a call through a pointer and an import keep the convention (the accepted
# assumption). OFFSETMATCH_NO_CALLEE_KEPT=1: every direct callee keeps them by the convention, as before, for comparisons
OM_CALLEE_KEPT = not os.environ.get("OFFSETMATCH_NO_CALLEE_KEPT")


def rs_read(image):
    """(unit rs15) The read tools/relocsafe.py's walks take for image: its own bound read, or the one a stand-in image
    (relocsafe._om_image's, over a test's read) was made over."""
    return getattr(image, "rs_read", None) or image.read


def table_insn(image, va):
    """(unit rs15, after the audit aud20b: the integrator's ruling, one table of instruction effects for both walks) The
    instruction at va as tools/relocsafe.py's table decodes it (relocsafe.decode(), by its row: each operand it reads and
    writes, whole or part, by the SDM, its implicit operands, its flags and x87 and xmm state, its flow; SSE code with its
    general registers and memory, frame_walk's view), or None where it is not decoded. An instruction with no row has the
    flow "unknown": callee_pop_balanced's walk refuses it (lost), as relocsafe's frame walk does."""
    import relocsafe
    ins = relocsafe.image_insn(rs_read(image), va)[0]
    return relocsafe._walk_insn(ins, rs_read(image)) if ins is not None else None


def _ra_base(d, bp, cps):
    """(unit rs15) _ra_step's base_of for relocsafe.place(): a register's offsets from the entry esp (the walk keeps
    depths below it, so an offset is minus a depth; an interval of depths (lo, hi) the offsets (-hi, -lo)), UNPLACED
    for a copy of esp at a depth not known, None for a register holding none. esp at the walk's depths d, ebp at bp."""
    import relocsafe

    def offs(ds):
        return frozenset((-e[1], -e[0]) if isinstance(e, tuple) else -e for e in ds)

    def base_of(r):
        if r == "esp":
            return offs(d) if not isinstance(d, str) and None not in d else relocsafe.UNPLACED
        if r == "ebp" and bp is not None:
            return frozenset((-bp,))
        if r in cps:
            c = cps[r]
            return relocsafe.UNPLACED if c is None else frozenset(((-c[1], -c[0]) if isinstance(c, tuple) else -c,))
        return None
    return base_of


def _ra_at(pl):
    """(unit rs15) The byte ranges [lo, hi) from the entry esp a placed access (relocsafe.place()'s "at") may touch."""
    return [((o[0] if isinstance(o, tuple) else o) + pl[2], (o[1] if isinstance(o, tuple) else o) + pl[3])
            for o in pl[1]]


def _ra_over(pl, at, size=4):
    """(unit rs14; unit rs15: from relocsafe.place()'s answer) May the placed access pl overlap [at, at + size) from
    the entry esp? "any" may; None and "objects" may not (a pointer, a frame object's element: the saved-slot
    exemption, the object model, which take such an access to reach frame objects only, not the return address)."""
    if pl is None or pl[0] == "objects":
        return False
    if pl[0] == "any":
        return True
    return any(lo < at + size and hi > at for lo, hi in _ra_at(pl))


def _ra_exact(pl):
    """(unit rs15) The one offset from the entry esp a placed access touches exactly 4 bytes at (one known place, not a
    rep's span), or None."""
    if pl is None or pl[0] != "at" or not pl[4] or len(pl[1]) != 1:
        return None
    o = next(iter(pl[1]))
    if isinstance(o, tuple):
        if o[0] != o[1]:
            return None
        o = o[0]
    return o + pl[2] if pl[3] - pl[2] == 4 else None


def _ra_step(ins, kind, d, bp, ra, d_after, image=None, ri=None, df_clear=None):
    """(unit rs14, after the audit aud19b: the integrator's rulings A and B; unit rs15, after the audit aud20b: the
    integrator's rulings, one table and one placing for both walks) (ra after ins, why its return is not known or
    None): ra = (home, regs, slots, copies): home, its slot holds the return address (at [entry esp, +4)); regs,
    {register, "flags" or "af": "ra" | "rad"} the 32-bit registers (and the status flags, taint cells since decision
    166: F; unit rs16, FA: CF, PF, ZF, SF and OF as "flags", AF on its own as "af")
    holding it or a value derived from it; slots, {depth: value} the pushed slots below the entry esp holding it ("ra",
    "rad") or a copy of esp (("sp", depth)); copies, {register: depth} the registers holding the entry esp less depth
    (`mov r32, esp`, `lea r32, [esp + k]`, `mov r32, ebp`, an add or sub of a constant, a pop of a pushed copy; a part
    of a register is no copy of the whole: P), and _COUNT, ecx's constant. d and d_after the depths before and after
    ins; ri its row (table_insn: what it reads and writes, whole or part, by the SDM; before, capstone's access marks,
    which miss cmpxchg's, cmpxchg8b's, the rotates', setcc's and the SSE stores' writes: W); df_clear() whether DF is
    clear in the walked code (relocsafe.df_may_set). Every memory access, a string instruction's through its own
    register (S) and one with a segment override (E) among them, is placed by relocsafe.place(), the one placing both
    walks read. A store over the slot of another value clears home, one of the value itself (`pop ecx; ...; push
    ecx`, `mov [esp], ecx`) sets it; esp above the slot (it is dead below esp, no red zone) clears it; a call or jump
    through the value (through a register, the flags or memory holding it), a store of it anywhere the walk does not
    follow, or a load of it into an x87 or xmm register is a return not known."""
    import relocsafe as rs
    home, regs, slots, cps = ra
    regs, slots, cps = dict(regs), dict(slots), dict(cps)
    if ri is None:
        ri = table_insn(image, ins.address) if image is not None else None
    if ri is None or ri.flow in ("unknown", "data"):
        return (home, frozenset(regs.items()), frozenset(slots.items()), frozenset(cps.items())), \
            f"`{ins.mnemonic} {ins.op_str}`: not on the instruction table"
    m, text = ri.mnemonic, ri.text or f"{ins.mnemonic} {ins.op_str}"
    why = None
    base_of = _ra_base(d, bp, cps)
    # ((unit rs16, after the audit aud21b's AL: the integrator's ruling) an access through esp at a LOST depth (past
    # `and esp, imm`, an esp write _esp_step does not model, a join of more than DEPTHS depths) is placed "any"
    # (_ra_base's UNPLACED), as relocsafe's frame walk places one where it lost esp: a LOST path may reach its ret again
    # (`mov esp, ebp` restores the depth), so `and esp, -16; mov [esp + k], v; mov esp, ebp; ret` is not taken home
    # unseen (AUD21B_om_aligned_store); before, not judged. Not judged, as before: a WAIT path (the component's walk
    # before a hypothesis, whose answer is never taken) and a depth not known (None: past a call through a pointer with
    # the bound off, OFFSETMATCH_NO_ESP_BOUND=1 or OFFSETMATCH_ESP_ASSUMED=1, the assumption's comparisons; never by
    # default). OFFSETMATCH_NO_LOST_ANY=1: LOST not judged either, as before, for comparisons)
    skip_esp = d is WAIT or not isinstance(d, str) and None in d if OM_LOST_ANY else isinstance(d, str) or None in d
    count = cps.get(_COUNT)

    def placed(acc):
        if skip_esp and "esp" in (acc.base, acc.index):
            return "skip"
        df = df_clear() if acc.kind == "str" and df_clear is not None else True
        return rs.place(acc, base_of, df, count)
    # what it reads of the return address ("ra", "rad"): a register's part (the table's), the flags, memory
    # (a call's or jump's: the registers its operand names; the table's row gives a call every register, its callee's
    # reads, which the call's own rule below takes, handed)
    transfer = ri.call or ri.flow in ("jmp", "jcc")
    fams_r = (rs.operand_regs(ri) if transfer else {f for f, _ in ri.pr}) - {"esp"}
    seen = {regs[f] for f in fams_r if f in regs and not rs.zero_idiom(ri, f)}
    if "flags" in ri.r and "flags" in regs and not transfer and rs.RA_FLAGS_ON:
        seen.add(regs["flags"])
    if "af" in regs and not transfer and rs.RA_AF_ON and rs._af_reads(ri):
        seen.add(regs["af"])  # ((unit rs16, FA) AF's own mark: lahf, pushfd)
    exact = None  # (the value a 4-byte read of one slot gives exactly: `mov r32, [esp]`, `push dword ptr [esp]`, pop)
    mem = [(acc, placed(acc)) for acc in ri.mem if acc.kind not in ("fresh", "callee")]
    for acc, pl in mem:
        if acc.write or pl == "skip":
            continue
        if home and _ra_over(pl, 0):
            seen.add("ra")
        for depth, val in slots.items():
            if isinstance(val, str) and _ra_over(pl, -depth):
                seen.add(val)
        at = _ra_exact(pl)
        if at is not None and acc.hi - acc.lo == 4:
            exact = ("ra" if home else None) if at == 0 else slots.get(-at) if at < 0 else None
    if (ri.flow in ("jmp", "jcc") or ri.call) and not ri.targets and seen:
        why = f"`{text}`: a transfer through its own return address"
    # stores
    wrote_back = False
    xo = ri.xops
    src = xo[1][1] if m == "mov" and len(xo) == 2 and xo[1][0] == "reg" and xo[1][1] in rs.GPRS else None
    sval = (regs.get(src) or (("sp", cps[src]) if src in cps and cps[src] is not None else None)) if src else None
    for acc, pl in mem:
        if not acc.write or pl == "skip":
            continue
        if pl is None or pl[0] == "objects":
            if seen:
                why = why or f"`{text}`: its return address stored where the walk does not follow it"
            continue
        at = _ra_exact(pl)
        over0 = _ra_over(pl, 0)
        if over0:
            home = bool(sval == "ra" and at == 0)
            wrote_back = home
        for depth in [dp for dp in slots if _ra_over(pl, -dp)]:
            del slots[depth]
        # (a copy of the return address or of esp stored exactly into one slot below the entry esp: followed there)
        if sval is not None and at is not None and at < 0:
            slots[-at] = sval
            continue
        if seen and not over0:
            why = why or f"`{text}`: its return address stored where the walk does not follow it"
    # a push's slot (pushfd's the flags'), a call's own return address
    if ri.mem and any(acc.kind == "fresh" for acc in ri.mem):
        if isinstance(d, frozenset) and all(isinstance(e, int) for e in d):
            val = None
            if m == "push" and xo:
                if xo[0][0] == "reg" and xo[0][1] in rs.GPRS:
                    f = xo[0][1]
                    e1 = next(iter(d)) if len(d) == 1 else None
                    val = regs.get(f) or (("sp", e1 if isinstance(e1, int) else None) if f == "esp" else
                                          ("sp", cps[f]) if f in cps else None)
                elif xo[0][0] == "mem" and seen:
                    val = exact or "rad"
                elif xo[0][0] == "reg" and seen:
                    val = "rad"  # (a part: `push ax` is no row, but a value from it is never the whole)
            elif m == "pushfd" and rs.RA_FLAGS_ON:
                val = regs.get("flags") or regs.get("af")  # (F: the flags' taint in its slot; unit rs16, FA: AF's)
            for e in d:
                if -8 < e < 0:  # (its 4 bytes [-e - 4, -e) over the slot's)
                    home = bool(val == "ra" and e == -4 and len(d) == 1 and not ri.call)
                slots.pop(e + 4, None)
                if val is not None and not ri.call:
                    slots[e + 4] = val
        elif not isinstance(d, str) and None not in d:
            # (an interval of depths: past a call through a pointer, the bound's; unit rs16, an aligned frame's, AD)
            if any((e[1] if isinstance(e, tuple) else e) > -8 and (e[0] if isinstance(e, tuple) else e) < 0 for e in d):
                home = False
            for k in [k for k in slots if any((e[0] if isinstance(e, tuple) else e) < k
                                              < (e[1] if isinstance(e, tuple) else e) + 8 for e in d)]:
                del slots[k]  # ((unit rs16) every slot its 4 bytes may overlap, at any depth of the interval)
        elif d is LOST and OM_LOST_ANY:
            home = False  # ((unit rs16, AL) at a LOST depth: anywhere, as an explicit access through esp is placed)
            slots.clear()
    wpw = {f for f, _ in ri.pw} - {"esp"}
    old_r, old_c = dict(ra[1]), dict(ra[3])
    if ri.call:
        # (a callee may return a value from what it is handed: a register it does not keep a value from the return
        # address where the caller hands it one; a copy of esp in it is gone; the slots it may write, its arguments',
        # keep a value from it; the flags too (it may keep them). K: a direct callee keeps ebx, esi, edi and ebp only
        # where its own walk shows them preserved (finfo); a call through a pointer or an import by the convention)
        handed = any(isinstance(v, str) for v in list(regs.values()) + list(slots.values()))
        kept = rs.CALLEE_SAVED
        # (only where a callee-saved register holds a value the walk follows: the callee's frame walk is asked then
        # alone, so a walk that follows none asks relocsafe nothing, as before)
        if ri.targets and OM_CALLEE_KEPT and image is not None and any(f in regs or f in cps for f in rs.CALLEE_SAVED):
            t = ri.targets[0]
            ti = rs.image_insn(rs_read(image), t)[0]
            if (image, t) not in _CPB_CACHE:
                kept = frozenset()  # (not answered yet, a member of the walk's own component: _CPB_ACTIVE above)
            elif not (ti is not None and ti.flow == "jmp" and rs.import_branch(rs_read(image), ti)):
                kept = rs.CALLEE_SAVED & rs.finfo(rs_read(image), t).preserved
        for f in [g for g in rs.GPRS if g != "esp" and g not in kept] + ["flags", _COUNT]:
            cps.pop(f, None)
            regs.pop(f, None)
            if handed and f != _COUNT:
                regs[f] = "rad"
        if "flags" in old_r:
            regs["flags"] = "rad"
        if handed and rs.RA_AF_ON:
            regs["af"] = "rad"  # ((unit rs16, FA) AF it may leave from what it is handed; else AF's mark as it was)
        slots = {k: ("rad" if isinstance(v, str) else v) for k, v in slots.items()}
    else:
        for f in wpw:
            regs.pop(f, None)
            cps.pop(f, None)
        if "ecx" in wpw:
            cps.pop(_COUNT, None)
        whole = lambda k: len(xo) > k and xo[k][0] == "reg" and xo[k][1] in rs.GPRS
        dst = xo[0][1] if whole(0) and xo[0][1] != "esp" else None  # (esp's own writes: _esp_step's)
        one = isinstance(d, frozenset) and len(d) == 1 and (isinstance(next(iter(d)), int)
                                                            or OM_ALIGNED and _aligned(next(iter(d))))
        # ((unit rs16, AD) a copy of esp at an aligned frame's one interval keeps the interval: _shift)
        if m == "mov" and dst is not None and whole(1):
            s_ = xo[1][1]
            if s_ == "esp" and (not isinstance(d, str) or d is LOST and OM_LOST_ANY):
                cps[dst] = next(iter(d)) if one else None  # ((unit rs16, AL) at a LOST depth: a depth not known)
            elif s_ == "ebp" and bp is not None:
                cps[dst] = bp
            elif s_ in old_c:
                cps[dst] = old_c[s_]
            elif s_ in old_r:
                regs[dst] = old_r[s_]
        elif m == "mov" and dst == "ecx" and len(xo) == 2 and xo[1][0] == "imm" and ins.operands:
            cps[_COUNT] = ins.operands[1].imm & 0xFFFFFFFF
        elif m == "xchg" and dst is not None and whole(1) and "esp" not in (dst, xo[1][1]):
            s_ = xo[1][1]
            for a, b in ((dst, s_), (s_, dst)):
                if b in old_r:
                    regs[a] = old_r[b]
                if b in old_c:
                    cps[a] = old_c[b]
        elif m == "lea" and dst is not None and xo[1][1][1] is None:
            b = xo[1][1][0]
            disp = ins.operands[1].mem.disp if len(ins.operands) == 2 else 0
            if b == "esp" and one or b == "ebp" and bp is not None or b in old_c:
                base = next(iter(d)) if b == "esp" else bp if b == "ebp" else old_c[b]
                cps[dst] = _shift(base, -disp)
            elif b == "esp" and (not isinstance(d, str) or d is LOST and OM_LOST_ANY):
                cps[dst] = None  # (a copy of esp at a depth not known: it may reach the slot; rs16, AL: LOST's too)
            elif b in old_r:
                regs[dst] = "rad"
        elif m in ("add", "sub") and dst is not None and dst in old_c and len(xo) == 2 and xo[1][0] == "imm":
            imm = ins.operands[1].imm
            cps[dst] = _shift(old_c[dst], -imm if m == "add" else imm)
        elif m == "pop" and dst is not None and isinstance(exact, tuple):
            cps[dst] = exact[1]
        elif exact in ("ra", "rad") and m in ("mov", "pop") and dst is not None and wpw == {dst}:
            regs[dst] = exact
        elif seen:
            for f in wpw:
                regs[f] = "rad"
        # (F) the flags: a value from the return address in those it writes; those it does not define keep theirs
        # (relocsafe's RELOCSAFE_NO_RA_FLAGS=1: not followed, in both walks)
        if "flags" in ri.w and rs.RA_FLAGS_ON:
            defines_all = ri.flm is not None and (ri.flm[1] & rs.FL_FIVE) == rs.FL_FIVE
            if defines_all:
                regs.pop("flags", None)
            if seen:
                regs["flags"] = "rad"
        # ((unit rs16, FA: the integrator's ruling, option (b)) AF on its own, relocsafe's RA_AF: an instruction leaving
        # it undefined (test, and, or, xor, the shifts) does not clear its mark; one defining it from no value does)
        af_w, af_def = rs._af_writes(ri) if rs.RA_AF_ON else (False, False)
        if af_def:
            regs.pop("af", None)
        if af_w and seen:
            regs["af"] = "rad"
    if seen and not ri.call and rs._ra_x87_cells(ri):  # ((unit rs16, XD) FDP and FSW among them: the one rule)
        why = why or f"`{text}`: its return address in an x87 or xmm register"
    # (esp above the slot, at a depth the walk knows: the slot is dead below it; an interval past a call through a
    # pointer is the bound's, which takes the depth a ret runs at for the entry one, as _at_entry does)
    if home and not wrote_back and not isinstance(d_after, str) and any(isinstance(e, int) and e < 0 for e in d_after):
        home = False
    if isinstance(d_after, frozenset) and None not in d_after:
        top = max(e[1] if isinstance(e, tuple) else e for e in d_after)
        slots = {k: v for k, v in slots.items() if k <= top}  # (below esp: dead)
    return (home, frozenset(regs.items()), frozenset(slots.items()), frozenset(cps.items())), why


def returns_home(image, target):
    """(unit rs14, after the audit aud19b: the integrator's ruling A) Does the function at target return through its
    own return address, as callee_pop_balanced's walk shows it: a pop, or no pop only for code not read (the opaque
    mark: a tail call through a pointer, the assumption's case), with no ret, transfer or store its return address's
    tracking (_ra_step) finds against it? relocsafe.ret_known asks it where relocsafe's own frame walk of the function
    fails. OFFSETMATCH_NO_RA_HOME=1: always."""
    if not OM_RA_HOME:
        return True
    pop = callee_pop_balanced(image, target)
    return (pop is not None or (image, target) in _POP_OPAQUE) and not _RA_WHY.get((image, target))


def _shift(c, k):
    """(unit rs16, AD) A copy's depth c (_ra_step's copies: an int, an aligned frame's interval, None not known) moved
    by k bytes."""
    if c is None:
        return None
    return (c[0] + k, c[1] + k) + c[2:] if isinstance(c, tuple) else c + k


def _ra_join(a, b):
    """(unit rs14) _ra_step's state on either path into a join: home where both are; a register or slot that holds the
    return address (or a value from it) on either side holds one ("rad" where the two differ); a register that holds a
    copy of esp on either side holds one, of the depth both give, else of a depth not known (None: may reach the slot)."""
    if a == b:
        return a
    def join(x, y, other):
        x, y = dict(x), dict(y)
        return frozenset((k, x[k] if x.get(k, other) == y.get(k, other) else other(x.get(k), y.get(k)))
                         for k in set(x) | set(y))
    def val(p, q):
        if isinstance(p, str) or isinstance(q, str):
            return "rad"
        return ("sp", None)
    return (a[0] and b[0], join(a[1], b[1], lambda p, q: "rad"), join(a[2], b[2], val),
            join(a[3], b[3], lambda p, q: None))


def _jt_keeps_init():
    """(unit rs14) _jt_keeps' register tables (_PARTS, _SEGS), made once."""
    if _PARTS is None:
        import capstone.x86 as x
        _jt_keeps(type("I", (), {"mnemonic": "", "operands": ()})(), x.X86_REG_EAX)


def _iv(lo, hi):
    """(unit rs11) One depth of callee_pop_balanced's sets: an int where lo == hi, else the interval (lo, hi)."""
    return lo if lo == hi else (lo, hi)


def _at_entry(e):
    """(unit rs11) May a path at depth e (an int, an interval (lo, hi), None past a call through a pointer with the
    bound off) be at the entry esp, by the own-return-address assumption inside the bound: 0, an interval holding 0, or
    None (OFFSETMATCH_NO_ESP_BOUND=1's depth not known)? (Unit rs16, AD) An aligned frame's interval (lo, hi, "and")
    never: no assumption places it (a ret there is lost, as at a LOST depth before)."""
    if isinstance(e, tuple):
        return len(e) == 2 and e[0] <= 0 <= e[1]
    return e is None or e == 0


def _aligned(e):
    """(unit rs16, AD) Is the depth e an aligned frame's interval (lo, hi, "and"), _esp_step's for `and esp, imm`?"""
    return isinstance(e, tuple) and len(e) == 3


def _opaque_depths(d):
    """(unit rs11, OM_ESP_BOUND) The depths after a call through a pointer (or a direct callee whose pop rests on code
    not read, _POP_OPAQUE), d those at the call: the callee pops its own stack arguments, at least none and no more than
    its caller pushed (a function, returning through its own return address: the assumption's case; unit rs14, after
    the audit aud19b's B: a call through the caller's own return address, `call dword ptr [esp]`, is no call of a
    function, which its code may pop past, and _ra_step refuses it), so a depth D gives (min(D, 0), D) and an interval
    (lo, hi) (min(lo, 0), hi); with the bound off (or OFFSETMATCH_ESP_ASSUMED=1), None, the depth not known, as before."""
    if isinstance(d, str):  # (LOST, WAIT)
        return d
    if any(map(_aligned, d)):
        return LOST  # ((unit rs16, AD) an aligned frame's depths past such a call: lost, as before AD)
    if not OM_ESP_BOUND or OM_ESP_ASSUMED or None in d:
        return frozenset((None,))
    return frozenset(_iv(min(e[0], 0), e[1]) if isinstance(e, tuple) else _iv(min(e, 0), e) for e in d)


def _depths(d, k):
    """(unit rs9) The depths d (callee_pop_balanced's: a frozenset of ints, None for one not known past a call through
    a pointer, or LOST; unit rs11: and intervals (lo, hi) past one, OM_ESP_BOUND) moved by k bytes."""
    return d if isinstance(d, str) else frozenset(None if e is None else (e[0] + k, e[1] + k) + e[2:]
                                                  if isinstance(e, tuple) else e + k for e in d)


def _depths_join(a, b):
    """(unit rs9) The depths on either path into a join: their union; LOST where either is LOST or past DEPTHS known
    ones (a loop that moves esp: lost in code the walk reads). With OFFSETMATCH_ESP_ASSUMED=1, as before: two paths of
    other depths give one not known (None), which a ret takes."""
    if a is LOST or b is LOST:
        return LOST
    if a is WAIT or b is WAIT:
        return WAIT
    u = a | b
    if OM_ESP_ASSUMED and len(u) > 1:
        return frozenset((None,))
    return LOST if sum(e is not None for e in u) > DEPTHS else u


def _esp_step(ins, d, bp, ri=None):
    """(unit rs8, callee_pop_balanced; unit rs9, after the audit aud16b's AUD16B_om_leave16 and AUD16B_om_sp16: from the
    bytes) (d, bp) after the instruction ins (om_kind's fall): d the depths below the entry esp the paths may have
    (callee_pop_balanced's: a frozenset of ints, None for one not known past a call through a pointer, or LOST; unit
    rs11: intervals past one, E), bp ebp's (ebp holds the entry esp less bp; None: not known; it outlives a call only
    where callee_pop_balanced's walk keeps it: a call through a pointer by the convention, a direct one where its
    callee's frame walk shows ebp preserved, D); "refuse" where it writes esp in a way not modelled, or
    loads esp from a value not known (wild). Which registers it writes, from capstone's access lists, by every part of
    esp and ebp (esp, sp, spl; ebp, bp, bpl: capstone names the part written, `sub sp, 4` writes sp, not esp), and its
    operand and address size from its raw prefix bytes (raw_prefixes: `66 c9` is leave with a 16-bit operand, ebp's
    low half popped, esp up by 2). Modelled, each with a 32-bit operand and address size and a write of esp whole:
    push and pop of 4 bytes, pushfd and popfd, `add` or `sub esp, imm`, `mov esp, ebp` (bp known), leave (bp known),
    `lea esp, [ebp +- k]` (bp known) and `lea esp, [esp +- k]`, `and esp, imm` (an aligned frame: esp LOST, ebp
    restores it); and of ebp, `mov ebp, esp` (one depth known), and any other write of ebp or a part of it, which makes
    bp not known. Refused: a write of sp or spl, any write of esp with 0x66 or 0x67 (a 16-bit push, pop, leave, add),
    pop esp, and every other instruction that writes esp (enter, pushad, popad, xchg, mov esp from another value).
    (Unit rs15, after the audit aud20b: the integrator's ruling, one table for both walks) ri, the instruction's row of
    the one table (table_insn): the parts of esp and ebp it writes are those of its row too (ri.pw, by the SDM), with
    capstone's register writes: a write either names counts, a part of esp written refuses; OFFSETMATCH_NO_TABLE_ROWS=1
    (ri None): capstone's alone, as before."""
    import capstone
    x = capstone.x86
    m, ops = ins.mnemonic, ins.operands
    wr = set(ins.regs_access()[1])
    sp_w = wr & {x.X86_REG_ESP, x.X86_REG_SP, x.X86_REG_SPL}
    bp_w = wr & {x.X86_REG_EBP, x.X86_REG_BP, x.X86_REG_BPL}
    t_sp = {p for f, p in ri.pw if f == "esp"} if ri is not None else set()
    t_bp = {p for f, p in ri.pw if f == "ebp"} if ri is not None else set()
    if t_sp and not sp_w:
        sp_w = {x.X86_REG_ESP} if len(t_sp) == 3 else {x.X86_REG_SP}  # ((unit rs15) the row's write of esp or a part)
    if t_bp and not bp_w:
        bp_w = {x.X86_REG_EBP}
    if not sp_w and not bp_w:
        return d, bp
    pf = raw_prefixes(ins)
    reg = lambda k: ops[k].reg if len(ops) > k and ops[k].type == OP_REG else None
    if not sp_w:
        if m == "mov" and len(ops) == 2 and reg(0) == x.X86_REG_EBP and reg(1) == x.X86_REG_ESP and not pf:
            one = isinstance(d, frozenset) and len(d) == 1 and isinstance(next(iter(d)), int)
            return d, (next(iter(d)) if one else None)
        return d, None  # (ebp, or a part of it, written otherwise: not known)
    if sp_w != {x.X86_REG_ESP} or t_sp and len(t_sp) != 3 or 0x66 in pf or 0x67 in pf:
        return "refuse"  # (a write of sp or spl, a 16-bit operand or address: not modelled)
    nbp = None if bp_w else bp
    if m in ("push", "pushfd") and (not ops or ops[0].size == 4):
        return _depths(d, 4), nbp
    if m in ("pop", "popfd") and (not ops or ops[0].size == 4):
        if reg(0) == x.X86_REG_ESP:
            return "refuse"
        return _depths(d, -4), nbp
    if bp_w and m != "leave":
        return "refuse"  # (esp and ebp both written otherwise: enter, popad)
    if m in ("add", "sub") and reg(0) == x.X86_REG_ESP and len(ops) == 2 and ops[1].type == OP_IMM:
        return _depths(d, ops[1].imm if m == "sub" else -ops[1].imm), bp
    if m == "mov" and len(ops) == 2 and reg(0) == x.X86_REG_ESP and reg(1) == x.X86_REG_EBP:
        return "refuse" if bp is None else (frozenset((bp,)), bp)  # (esp from a value not known: wild)
    if m == "leave" and not ops:
        return "refuse" if bp is None else (frozenset((bp - 4,)), None)
    if m == "lea" and reg(0) == x.X86_REG_ESP and len(ops) == 2 and ops[1].type == OP_MEM and not ops[1].mem.index \
            and ops[1].mem.segment == 0 and ops[1].mem.base in (x.X86_REG_EBP, x.X86_REG_ESP):
        if ops[1].mem.base == x.X86_REG_EBP:
            return "refuse" if bp is None else (frozenset((bp - ops[1].mem.disp,)), bp)
        return _depths(d, -ops[1].mem.disp), bp
    if m == "and" and reg(0) == x.X86_REG_ESP and len(ops) == 2 and ops[1].type == OP_IMM:
        if OM_ESP_ASSUMED:
            return frozenset((None,)), bp
        # ((unit rs16, AD) an aligned frame: esp & imm is esp less at most the bits ~imm keeps, so each depth D gives
        # the interval (D, D + low), "and"'s; past ALIGN_CAP, a bound interval's or a depth not known, LOST as before;
        # ebp restores it. OFFSETMATCH_NO_ALIGNED=1: LOST, as before)
        low = ~ops[1].imm & 0xffffffff
        if not OM_ALIGNED or not isinstance(d, frozenset) or low >= ALIGN_CAP or \
                not all(isinstance(e, int) or _aligned(e) for e in d):
            return LOST, bp
        return (d if not low else frozenset((e, e + low, "and") if isinstance(e, int) else (e[0], e[1] + low, "and")
                                            for e in d)), bp
    return "refuse"


def _callee_keeps_ebp(image, target):
    """(unit rs11, after the audit aud17b's D) Does the direct callee at target hold its entry ebp at every ret, by its
    own walk (tools/relocsafe.py's frame_walk: finfo's preserved, where its walk succeeded)? callee_pop_balanced keeps
    ebp's depth across the call only then. (Unit rs13, after the audit aud18b: preserved is empty where the walk
    failed, FrameInfo()'s, as frame_walk sets it only on the path that sets ok, so no test of ok is needed.)"""
    import relocsafe
    return "ebp" in relocsafe.finfo(image.read, target).preserved


def _tail_pointer(image, ins):
    """(unit rs11, after the audit aud17b's C; unit rs13, after the audit aud18b's hole 4) Is ins a jump through a
    pointer at an absolute address X (`jmp dword ptr [X]`: no base, no index, no prefix byte, a 4-byte operand) where
    [X, X + 4) lies in one section not written (read_only: .rdata and the import table there, .text), so that the
    pointer holds what the image (or, for the import table, the loader) put there, never a value the program stored, and
    so never the function's own return address? The one form TJ reads as a tail call through a pointer (the integrator's
    reading). `jmp dword ptr [esp]` and `jmp dword ptr [eax]` after `mov eax, esp` jump to the return address itself
    (AUD17B_om_tail_ret_slot), a register's value the walk does not follow; and a writable static may hold a copy of it
    (AUD18B_om_tail_global_ret_slot: `mov eax, [esp]; mov [X], eax; jmp dword ptr [X]`, X in .data, a ret that pops
    nothing): before, any X in the image's sections, an argument true of where the pointer lies, not of what it holds.
    The prefix test refuses a segment override (every one is a prefix byte: `gs:[X]` is not X, AUD18B_om_tail_fs's fs
    one seh_store refuses first), lock, and the 16-bit forms (kind_why refuses 0x66 and 0x67 first)."""
    op = ins.operands[0] if len(ins.operands) == 1 else None
    if op is None or op.type != OP_MEM or op.size != 4 or op.mem.base or op.mem.index or raw_prefixes(ins):
        return False
    x = op.mem.disp & 0xFFFFFFFF
    return read_only(image, x, x + 4)


def callee_pop_balanced(image, target, cache=_CPB_CACHE):
    """(unit rs8, after the audit aud15a: a callee that pushes its own return address again) callee_pop where no ret
    its walk reaches may run with esp other than its entry value, and no esp is loaded from a value not known, by a
    walk of esp's depths below it over the same paths (_esp_step), else None. callee_pop reads `ret N` alone: `push
    dword ptr [esp]; ret 4` returns to its caller (the copy of its return address) and pops nothing, read as 4; on the
    CPU a ret pops its return address from where esp is.
    (Unit rs9, after the audit aud16b: the integrator's ruling on the assumption's scope) A node's state is the set of
    depths the paths into it may have (a join their union), so a ret is checked against every path's: where one may be
    other than 0, no pop (AUD16B_pushed_ret_join: `test eax, eax; je L; push dword ptr [esp]; L: ret 4` pops 4 or
    nothing; before, a join of two depths gave one not known, which the ret took). A depth is not known (None) only
    past a call through a pointer (or an import), code the check cannot read: there a ret's `ret N` is taken under
    relocsafe.py's assumption for that case (a function returns through its own return address, esp at its entry
    value). Where the walk loses esp in code it reads, the depth is LOST and a ret gives no pop: a direct callee with
    no balanced pop (or a call into a cycle of calls), an aligned frame's `and esp` until ebp restores it, more than
    DEPTHS depths at a node (a loop that moves esp); a 16-bit or partial write of sp and every other write of esp
    _esp_step does not model refuse (AUD16B_om_leave16, AUD16B_om_sp16). OFFSETMATCH_ESP_ASSUMED=1: as before, any
    depth not known taken (for comparisons). Used by Aligned.depths (R6's frame bytes), which tools/progress.py counts;
    tools/dfequiv.py's own pop walks keep callee_pop's reading and their own checks.
    (Unit rs10, the maintainer's decision 173) A path the walk cannot follow (a switch it does not follow, a decoding
    failure, a trap, the cap, a call into its own cycle) is code the check reads: no pop, and LOST for a direct caller
    (OM_CALLEE_LOST; OFFSETMATCH_NO_CALLEE_LOST=1: the assumption's case, as before). A switch's dispatch `jmp dword ptr
    [R*4 + T]` is followed where its guard dominates it, as tools/dfequiv.py's jt_single proves a callee's: on every
    path into it R holds the values the guard lets through, from `cmp R, K` whose flags reach a `ja` that falls through
    towards it (R in 0..K unsigned), R unchanged between (only instructions that write no status flag and no part of R
    pass: _jt_keeps), or a byte of a table B read at such an index (`movzx R2, byte ptr [R + B]`, the two-level form);
    T's entries for those values, read from sections not written (read_only, as B's), each in the function's own code
    (at or above its entry, below T) in a read-only executable section (in_code), are every successor, each walked.
    The pop of a function whose walk followed a table is its own rets' `ret N` (callee_pop follows no table). Any
    other form refuses as before (OFFSETMATCH_NO_TABLES=1: no table followed).
    (Unit rs11, after the audit aud17b, the integrator's rulings) The scope notes above, as they stand now:
      * A depth past a call through a pointer (or a direct callee whose pop rests on code not read, _POP_OPAQUE) is an
        interval, not None (E, OM_ESP_BOUND): such a callee pops its own stack arguments, at least none and no more
        than its caller pushed (a function's pop, the assumption's case; unit rs14, B: a call through the caller's own
        return address, which may pop past it, is no call of a function and refused, _ra_step), so a depth D at the
        call gives (min(D, 0), D),
        and the function's own later moves shift it (_depths); a ret takes its `ret N` only where every path's
        interval holds the entry esp (_at_entry: the ruling's d + delta <= 0 <= delta), which is where the
        assumption's case (relocsafe.py's: a function returns through its own return address) now lives, and it
        covers the function's own moves after the call only so far as the bound allows (AUD17B_opaque_pushed_ret:
        `push 0; call [eax]; push dword ptr [esp]; ret 4`, no pop; MSVC's `push esi; call [p]; pop esi; ret N`, its
        pop). OFFSETMATCH_NO_ESP_BOUND=1: None, as before.
      * (Unit rs14, after the audit aud19b: the integrator's rulings A and B) esp at its entry value at a ret is not
        enough: the walk tracks the function's own return address in its slot (_ra_step, the state's fifth part,
        _ra_join at a join), and a ret where the slot may hold another value (a write over [entry esp, +4) through
        esp, ebp or a copy of esp of any value but the return address itself; esp above the slot at a known depth),
        a call or jump through its value, or a store of it the walk does not follow, is lost: no pop, LOST for a
        direct caller (returns_home, which relocsafe.ret_known asks where relocsafe's frame walk fails). Through an
        index or another register an access is taken to reach frame objects only, as relocsafe's saved-slot
        exemption takes it; past a LOST or WAIT depth esp-based accesses are not judged (a lost path has no pop; a
        WAIT one is walked again under its hypothesis). OFFSETMATCH_NO_RA_HOME=1: not tracked, as before.
      * A tail jump through a pointer is the assumption's case only through an absolute `[X]` (C, _tail_pointer); unit
        rs13, after the audit aud18b's hole 4: X in a section not written (read_only: .rdata, the import table
        there), as a writable static may hold a copy of the return address; any other (`jmp dword ptr [eax + 0x28]`,
        `[esp]`, `[X]` in .data) is a path not followed.
      * ebp's depth outlives a direct call only where the callee's frame walk shows ebp preserved (D,
        _callee_keeps_ebp).
      * A trap ends its path (OM_TRAP_END, decisions 160 and 175): no debug trap resumes the code, and no handler
        outside the code read does; the pop is then the walk's own rets' `ret N`.
      * A call cycle by induction, a whole strongly connected component of the call graph at a time (unit rs13, after
        the audit aud18b; OM_CYCLE_INDUCTION, _cpb_component). The graph's edges are each function's direct callees
        on its walk's paths (_cpb_callees: a walk that takes every call for a WAIT depth, so they rest on no other
        answer), Tarjan's algorithm gives the components, and each is computed after every component it calls. A
        component with a cycle (two members or more, or one that calls itself) is walked whole: first with every call
        of a member at a WAIT depth, so each member's rets say its `ret N` (its hypothesis; where a member's rets say
        none or two, every member gives none); then every member under the hypotheses (a call of a member pops its
        hypothesis, a call of any other function its answer), and the answers are kept only where every member's walk
        gives its own hypothesis (induction on the length of an execution: if every shorter execution of each member
        that returns pops its hypothesis, the walk shows this one does). Else the hypotheses are read again from the
        walks' rets; where they are those of the round before (a walk gives its rets' `ret N` or none, so this is the
        usual end) or INDUCTION_ROUNDS walks under hypotheses are spent, every member gives none (LOST for a caller,
        not the assumption's case). Nothing of a component is visible before its answers are (no answer, no opaque
        mark), so no answer depends on which function is asked first. A call a walk meets that its shape walk did not
        (a table followed under a guard a later join drops) is a path the walk cannot follow."""
    key = (image, target)
    if key in cache:
        return cache[key]
    if key in _CPB_ACTIVE:
        return None  # (unit rs15: asked from inside its own component's walk, _CPB_ACTIVE)
    # Tarjan's algorithm over the callees' graph (_cpb_callees), iteratively; a function answered before is a leaf
    index, low, stack, on = {target: 0}, {target: 0}, [target], {target}
    work = [(target, iter(sorted(_cpb_callees(image, target))))]
    while work:
        v, it = work[-1]
        for w in it:
            if (image, w) in cache or (image, w) in _CPB_ACTIVE:
                continue  # (answered, or a member of a component being walked: a leaf, _CPB_ACTIVE)
            if w not in index:
                index[w] = low[w] = len(index)
                stack.append(w)
                on.add(w)
                work.append((w, iter(sorted(_cpb_callees(image, w)))))
                break
            if w in on:
                low[v] = min(low[v], index[w])
        else:
            work.pop()
            if work:
                low[work[-1][0]] = min(low[work[-1][0]], low[v])
            if low[v] == index[v]:
                members = []
                while True:
                    w = stack.pop()
                    on.discard(w)
                    members.append(w)
                    if w == v:
                        break
                _cpb_component(image, sorted(members), cache)
    return cache[key]


def _cpb_callees(image, target):
    """(unit rs13) The direct callees on the paths of callee_pop_balanced's walk of the function at target, its edges in
    the call graph: a walk (_cpb_walk) that takes every call for a WAIT depth, so it rests on no other function's answer
    and the graph, and its components, are the same whichever function is asked first."""
    key = (image, target)
    if key not in _POP_SHAPE:
        _POP_SHAPE[key] = frozenset(_cpb_walk(image, target, lambda callee: WAIT)[3])
    return _POP_SHAPE[key]


def _cpb_answer(image, target, out, opaque, cache):
    """(unit rs13) Record callee_pop_balanced's answer for target: its pop or None, and the opaque mark (_POP_OPAQUE: no
    pop, resting on code not read) with it, never apart from it."""
    key = (image, target)
    cache[key] = out
    if out is None and opaque:
        _POP_OPAQUE.add(key)
    else:
        _POP_OPAQUE.discard(key)


def _cpb_component(image, members, cache):
    """(unit rs13, after the audit aud18b) The answers of callee_pop_balanced for members, one strongly connected
    component of the call graph (_cpb_callees' edges), every function it calls outside it answered (Tarjan's order): a
    member alone that does not call itself, its walk; with OFFSETMATCH_NO_CYCLE_INDUCTION=1, each member's walk with a
    call of a member a path it cannot follow; else by induction over the whole component, all members at once (the
    docstring's "A call cycle by induction"): the hypotheses from the rets of walks with a member's call at a WAIT depth,
    every member walked under them, all kept where every member's walk gives its own hypothesis, else (no hypothesis,
    none new, or the rounds spent) every member none. Nothing is recorded before the component's answers. (Unit rs14,
    after the audit aud19b's note, corrected: a walk's rets are those of the paths it reaches, and its depths change no
    edge, but they can change the order it visits nodes in, and so the paths: a switch's table is followed where its
    guard reaches the dispatch first, and a later join that drops the guard leaves the entries walked; so two rounds'
    rets may differ. Soundness does not rest on them: an answer is kept only where every member's walk under the
    hypotheses confirms its own, and every other end, a refuted round or the rounds spent, gives every member none;
    RS13_om_rounds_one_refuted pins one round's end.)"""
    members = [m for m in members if (image, m) not in cache]  # (answered inside a walk of the outer Tarjan's)
    if not members:
        return
    active = {(image, m) for m in members} - _CPB_ACTIVE
    _CPB_ACTIVE.update(active)
    try:
        _cpb_component_walks(image, members, cache)
    finally:
        _CPB_ACTIVE.difference_update(active)


def _cpb_component_walks(image, members, cache):
    """(unit rs15) _cpb_component's walks, with its members in _CPB_ACTIVE."""
    mset = frozenset(members)
    shape = {m: _cpb_callees(image, m) for m in members}

    def done(callee):  # (a function outside the component: its answer, recorded before this component's)
        ck = (image, callee)
        if ck not in cache:
            return LOST  # (unit rs15: a member of an outer component being walked, _CPB_ACTIVE)
        return cache[ck] if cache[ck] is not None else OPAQUE if ck in _POP_OPAQUE else LOST

    def walk(m, hyp):  # (hyp None: a member's call not followed; a dict: its hypothesis, WAIT where it has none)
        return _cpb_walk(image, m, lambda c: None if c not in shape[m] else done(c) if c not in mset else
                         None if hyp is None else hyp.get(c, WAIT))
    if len(members) == 1 and members[0] not in shape[members[0]] or not OM_CYCLE_INDUCTION:
        for m in members:
            out, opaque = walk(m, None)[:2]
            _cpb_answer(image, m, out, opaque, cache)
        return
    walks, hyp = {m: walk(m, {}) for m in members}, None  # (the first walks: every member's call at a WAIT depth)
    for _ in range(INDUCTION_ROUNDS):
        if any(len(walks[m][2]) != 1 for m in members):
            break  # (a member whose rets say no one `ret N`: no hypothesis)
        new = {m: next(iter(walks[m][2])) for m in members}
        if new == hyp:
            break  # (the same hypotheses again: refuted, no fixpoint)
        hyp = new
        walks = {m: walk(m, hyp) for m in members}
        if all(walks[m][0] is not None and walks[m][0] == hyp[m] for m in members):
            for m in members:  # (every member confirms its own: the induction's step)
                _cpb_answer(image, m, hyp[m], False, cache)
            return
    for m in members:  # (refuted, no hypothesis, or the rounds spent: every member none, and no opaque mark)
        _cpb_answer(image, m, None, False, cache)


def _cpb_walk(image, target, at_call):
    """(unit rs11; unit rs13) One walk of callee_pop_balanced over every path of the function at target, with at_call(c)
    giving a direct call of c: its pop (an int), OPAQUE (its pop rests on code not read), LOST, WAIT (a member of the
    walk's component with no hypothesis yet) or None (a path the walk cannot follow). (Its answer: a pop or None; opaque:
    the answer rests on code not read; the `ret N` of the rets it reached; the direct callees it called.) Every path is
    walked, past a lost one too, so the callees are all those its paths reach."""
    pop = callee_pop(image, target)
    lost = frozenset((None,)) if OM_ESP_ASSUMED else LOST
    # The walk runs on every path, where callee_pop gives no pop too, and sorts what it meets: a ret where esp may be
    # other than its entry value (lost: no pop for this function, LOST for a direct caller); a tail call through a
    # pointer (opaque: its pop rests on code not read, a direct caller's depth not known); a path it cannot follow (a
    # switch table, a decoding failure or a kind om_kind refuses, a trap, the cap; a call at_call does not follow), which
    # with OM_CALLEE_LOST (the default, decision 173) is lost and else, as before, opaque. Lost wins over opaque on any
    # path.
    lost_seen = opaque = unfollowed = False
    # (unit rs10, decision 173) A switch's dispatch is followed through its guard alone; without one (or with
    # OFFSETMATCH_NO_TABLES=1) it is a path the walk cannot follow. (Unit rs16, after the audit aud21b's JT and DT) Its
    # entries are table_guards', the one reading of a table relocsafe's walks and df_may_set follow too; before, this
    # walk tracked the compare and the guard in its own states (the same rule), now table_guards' walk alone: a state is
    # (d, bp, ra), a node's edges its successors.
    # (unit rs14, after the audit aud19b: the integrator's rulings A and B) ra, the state's third part, tracks the
    # function's own return address (_ra_step): a ret where its slot may hold another value, a transfer through it, or
    # a store of it the walk does not follow is lost (no pop; LOST for a direct caller: its return not known), as a
    # direct callee whose return is not known (at_call's LOST) is
    rets, tables, trapped, called = set(), False, False, set()
    state, work, steps = {target: (frozenset((0,)), None, RA0)}, [target], 0
    ra_why = None
    dfc = []

    def df_clear():  # ((unit rs15, S) DF clear in the walked code: relocsafe.df_may_set, once, where a string op asks)
        if not dfc:
            import relocsafe
            dfc.append(not relocsafe.df_may_set(target, lambda a: relocsafe.image_insn(rs_read(image), a)[0],
                                                relocsafe.image_succ(rs_read(image), target)))
        return dfc[0]
    while work:
        va = work.pop()
        steps += 1
        d, bp, ra = state[va]
        ins = decode_detail(image, va) if steps <= 4 * POP_CAP else None
        kind = om_kind(ins)[0] if ins is not None else None
        if kind == "trap" and OM_TRAP_END:
            trapped = True  # (unit rs11: the path ends, decisions 160 and 175; the pop is the rets' own)
            continue
        if kind is None or kind == "trap":
            unfollowed = True
            continue
        if OM_SEH_REFUSED and seh_store(ins, image):
            lost_seen = True  # (a store to fs:[0], unit rs11: or a load of the TIB's own address; refused)
        ri = table_insn(image, va) if OM_TABLE_ROWS else None
        if OM_TABLE_ROWS and (ri is None or ri.flow == "unknown"):
            # (unit rs15, after the audit aud20b: the integrator's ruling) an instruction with no row of the one table
            # (tools/relocsafe.py's TABLE_ROWS) refuses in both walks: its effects are not known, a path the walk
            # cannot follow (decision 173: LOST for a caller; with OFFSETMATCH_NO_CALLEE_LOST=1 opaque, as a decoding
            # failure is), and its return not known (returns_home)
            ra_why = ra_why or f"{va:#x}: `{ins.mnemonic} {ins.op_str}`: not on the instruction table"
            unfollowed = True
            continue
        fall = va + ins.size
        if kind == "ret":
            if d is not WAIT and (d is LOST or not all(map(_at_entry, d))):
                lost_seen = True  # (unit rs11: past a call of a member with no hypothesis yet, WAIT, not checked)
            if OM_RA_HOME and not ra[0]:
                lost_seen = True  # (unit rs14, A: its slot may hold another value; so past WAIT too)
                ra_why = ra_why or f"{va:#x}: a ret where its return address's slot may hold another value"
            rets.add(ins.operands[0].imm if ins.operands else 0)
            continue
        d0 = d
        if kind in ("jump", "jcc"):
            if not ins.operands or ins.operands[0].type != OP_IMM:
                # ((unit rs16, JT) the one reading of a table, table_guards, as relocsafe's walks follow it)
                ts = table_targets(image, target, va) if OM_TABLES and kind == "jump" else None
                if ts is not None:
                    tables = True  # (a switch's dispatch under its guard: every entry walked, at this node's depth)
                    edges = list(ts)
                # A jump through a pointer at an absolute address of a section not written (an import thunk's `jmp
                # dword ptr [X]`; not a switch table's `jmp dword ptr [r*4 + T]`, nor a jump through a register or
                # through a register's pointer) at the entry depth: a tail call through a pointer, the code it runs not
                # read (unit rs11, after the audit aud17b's C: a base register's pointer may be the function's own
                # return address, `jmp dword ptr [esp]` or a copy of esp's, a ret that pops nothing: TAIL_LOST's path;
                # unit rs13, after the audit aud18b's hole 4: so may a writable static, _tail_pointer)
                elif kind == "jump" and not OM_TAIL_LOST and _tail_pointer(image, ins) and isinstance(d, frozenset) \
                        and all(map(_at_entry, d)):
                    opaque = True
                    continue
                else:
                    unfollowed = True
                    continue
            elif kind == "jump":
                edges = [ins.operands[0].imm]
            else:
                edges = [ins.operands[0].imm, fall]
        elif kind == "call":
            edges = [fall]
            if ins.operands and ins.operands[0].type == OP_IMM:  # (direct: its code read)
                callee = ins.operands[0].imm
                # (unit rs11, after the audit aud17b's D) ebp's depth outlives a direct call only where the callee's
                # own walk shows ebp preserved at every ret (_callee_keeps_ebp): its code may write ebp (`sub ebp, 4;
                # ret`: AUD17B_om_bp_callee), which this walk does not follow; a call through a pointer keeps it by
                # the standard convention (ebp callee-saved), as frame_walk takes it
                if bp is not None and not _callee_keeps_ebp(image, callee):
                    bp = None
                called.add(callee)
                inner = at_call(callee)
                if inner is WAIT:  # (unit rs11: a member with no hypothesis yet; its rets' `ret N` are the walk's)
                    d = d if d is LOST else WAIT
                elif inner is OPAQUE:  # (past code not read: the assumption's case)
                    d = _opaque_depths(d)
                elif inner is LOST:
                    d = lost
                elif inner is None:  # (a path the walk cannot follow)
                    unfollowed = True
                    continue
                else:
                    d = _depths(d, -inner)
            else:  # (through a pointer: not known, the assumption's case, inside the bound: unit rs11, E)
                d = _opaque_depths(d)
        else:
            st = _esp_step(ins, d, bp, ri)
            if st == "refuse":
                lost_seen = True  # (an esp write _esp_step does not model: a 16-bit or partial one, any other)
                st = (LOST, None)  # (unit rs13: the walk goes on, so every callee on its paths is met)
            d, bp = st
            edges = [fall]
        if OM_RA_HOME:
            ra, why = _ra_step(ins, kind, d0, state[va][1], ra, d, image, ri, df_clear)
            if why:
                lost_seen = True
                ra_why = ra_why or f"{va:#x}: {why}"
        for t in edges:
            new = (d, bp, ra)
            if t not in state:
                state[t] = new
                work.append(t)
            elif state[t] != new:
                old = state[t]
                j = (_depths_join(old[0], d), old[1] if old[1] == bp else None, _ra_join(old[2], ra))
                if j != old:
                    state[t] = j
                    work.append(t)
    if OM_RA_HOME:
        _RA_WHY[(image, target)] = ra_why
    _OM_REACHED[(image, target)] = frozenset(state)
    if lost_seen or unfollowed and OM_CALLEE_LOST:
        return None, False, frozenset(rets), frozenset(called)
    if opaque or unfollowed:
        return None, True, frozenset(rets), frozenset(called)
    if tables or trapped:
        # (unit rs10) callee_pop follows no table (unit rs11: and answers none past a trap): the pop is the walk's
        # own, every ret it reached the same `ret N`
        return (next(iter(rets)) if len(rets) == 1 else None), False, frozenset(rets), frozenset(called)
    return pop, False, frozenset(rets), frozenset(called)


# (unit rs15, after the audit aud20b: the integrator's ruling) callee_pop_balanced's walk reads every instruction's row of
# tools/relocsafe.py's table (table_insn) and refuses one with none; OFFSETMATCH_NO_TABLE_ROWS=1: one with no row is
# walked past by capstone's view, as before (the return address's tracking, _ra_step, reads the rows either way, and
# takes one with none for a return not known), for comparisons
OM_TABLE_ROWS = not os.environ.get("OFFSETMATCH_NO_TABLE_ROWS")
# (unit rs16, after the audit aud21b's AL) _ra_step places an access through esp at a LOST depth, a push's too, as
# "any". With LOST alone (no AD) it cost two counted functions, GUI_GetLegoCount 0x45e680 and NuRndrSphereMtx
# 0x5436f0, whose R6 needs the pop of the CRT's _ftol2 (0x5b4d0c: `push ebp; mov ebp, esp; sub esp, 0x20; and esp,
# -16`, its stores through esp below its aligned frame's top, `leave; ret`); AD places those below the return
# address, and AL costs none. OFFSETMATCH_NO_LOST_ANY=1: not judged, as before, for comparisons
OM_LOST_ANY = not os.environ.get("OFFSETMATCH_NO_LOST_ANY")
# (unit rs10, decision 173) callee_pop_balanced follows a switch's dispatch through its guard; OFFSETMATCH_NO_TABLES=1:
# not (a path it cannot follow, as before), for comparisons
OM_TABLES = not os.environ.get("OFFSETMATCH_NO_TABLES")
JT_CAP = 4096  # (unit rs10) the most values a guard may let through (`cmp R, K` with K < JT_CAP), as jump_table's cap
_GPR32 = None


def _gpr32():
    """(unit rs10) capstone's ids of the 32-bit general registers but esp."""
    global _GPR32
    if _GPR32 is None:
        import capstone.x86 as x
        _GPR32 = frozenset((x.X86_REG_EAX, x.X86_REG_ECX, x.X86_REG_EDX, x.X86_REG_EBX, x.X86_REG_EBP, x.X86_REG_ESI,
                            x.X86_REG_EDI))
    return _GPR32


_PARTS = None
_SEGS = frozenset()  # (unit rs10) capstone's ids of the segment registers (set with _PARTS)
# (unit rs10) the instructions a guard's facts pass (_jt_keeps): none writes a status flag (SDM: MOV, MOVZX, MOVSX, LEA,
# PUSH, POP, FLD, FILD, FST, FSTP, NOP affect no flag in EFLAGS), and each writes no general register but its register
# destination and esp (push, pop)
_JT_KEEP = frozenset(("mov", "movzx", "movsx", "lea", "push", "pop", "fld", "fild", "fst", "fstp", "nop"))


def _jt_keeps(ins, reg):
    """(unit rs10) Does ins keep both of a guard's facts on the 32-bit register reg (callee_pop_balanced's cmp and
    guard): is it one of _JT_KEEP, with no prefix capstone reads into its name, whose destination, where it is a
    register, is no part of reg (eax: eax, ax, al, ah) and no segment register (a dispatch reads its table through
    ds)? So it writes no status flag and leaves reg and the segments as they were. Every
    other instruction ends them (MSVC schedules loads, pushes and pops between a switch's `cmp` and `ja` and its
    dispatch: 0x5514d0's `cmp ecx, 3; mov eax, [esp + 4]; push esi; mov esi, [esp + 0x10]; ja; push ebx; push edi;
    jmp`, 0x5473e0's `cmp ebp, 6; mov esi, [ecx + 4]; movzx esi, word ptr [esi + edi*2]; pop ebx; ja; jmp`)."""
    global _PARTS, _SEGS
    if _PARTS is None:
        import capstone.x86 as x
        _SEGS = frozenset((x.X86_REG_CS, x.X86_REG_DS, x.X86_REG_ES, x.X86_REG_FS, x.X86_REG_GS, x.X86_REG_SS))
        _PARTS = {x.X86_REG_EAX: (x.X86_REG_AX, x.X86_REG_AL, x.X86_REG_AH),
                  x.X86_REG_ECX: (x.X86_REG_CX, x.X86_REG_CL, x.X86_REG_CH),
                  x.X86_REG_EDX: (x.X86_REG_DX, x.X86_REG_DL, x.X86_REG_DH),
                  x.X86_REG_EBX: (x.X86_REG_BX, x.X86_REG_BL, x.X86_REG_BH),
                  x.X86_REG_ESI: (x.X86_REG_SI, x.X86_REG_SIL), x.X86_REG_EDI: (x.X86_REG_DI, x.X86_REG_DIL),
                  x.X86_REG_EBP: (x.X86_REG_BP, x.X86_REG_BPL)}
    if ins.mnemonic not in _JT_KEEP:
        return False
    ops = ins.operands
    if ins.mnemonic in ("push", "fld", "fild", "fst", "fstp", "nop"):
        return True
    return not (ops and ops[0].type == OP_REG and (ops[0].reg == reg or ops[0].reg in _PARTS.get(reg, ())
                                                   or ops[0].reg in _SEGS))


def read_only(image, lo, hi):
    """(unit rs10) Does [lo, hi) lie in one section of image that is not writable (IMAGE_SCN_MEM_WRITE), so that what
    the program reads there is what the image holds (decision 168's backing, as in_code's)? An image with no section
    list: no range, as in_code (unit rs11)."""
    secs = getattr(image, "sections", None)
    if secs is None:
        return False
    return any(s[1] <= lo and hi <= s[2] and not s[3] & IMAGE_SCN_MEM_WRITE for s in secs)


def _table_ok(image, lo, hi):
    """(unit rs11, after the audit aud17b) May [lo, hi) of image be read as a table's bytes (relocsafe.table_ok): in a
    section not written (read_only), and not in the import address table, in .rdata but written by the loader?"""
    import relocsafe
    return relocsafe.table_ok(image.read, lo, hi)


def _jt_cmp(ins):
    """(unit rs10) (R, K, address) where ins is `cmp R, K`: R a 32-bit general register but esp, K an immediate, no
    prefix byte; else None. (The 4-byte size check repeats raw_prefixes, as aud17b noted: a 16-bit cmp carries 0x66, a
    prefix byte; kept for the reader.) Its flags reach the instructions after it while each keeps them (_jt_keeps), up
    to a `ja` (callee_pop_balanced's cmp)."""
    ops = ins.operands
    if ins.mnemonic != "cmp" or len(ops) != 2 or ops[0].type != OP_REG or ops[1].type != OP_IMM or raw_prefixes(ins) \
            or ops[0].reg not in _gpr32() or ops[0].size != 4:
        return None
    return ops[0].reg, ops[1].imm & 0xFFFFFFFF, ins.address


def _jt_guard(ins, cmp):
    """(unit rs10) The guard ins gives its fall-through, or None: ins is `ja` (near, no prefix byte) whose flags on
    every path are those of `cmp R, K` with R unchanged since (cmp: its node's), so where it falls through R is at most
    K unsigned: (R, the values 0..K, ins's address); K + 1 at most JT_CAP."""
    if cmp is None or ins.mnemonic != "ja" or raw_prefixes(ins) or cmp[1] + 1 > JT_CAP:
        return None
    return cmp[0], frozenset(range(cmp[1] + 1)), ins.address


def _jt_byte_index(image, ins, guard):
    """(unit rs10) The guard after ins where ins is `movzx R2, byte ptr [R + B]` (R2 a 32-bit general register but esp,
    no prefix byte, no segment: the segment check repeats raw_prefixes, as aud17b noted; [R + B] as base or as index
    with scale 1) and guard is (R, values, ja) at its node: R2 then holds a byte of B at an index in values, (R2, those
    bytes' values, ja), B's bytes read from a section not written (read_only; unit rs11: and not the import table,
    _table_ok); else None (a byte table the program may rewrite, or any other instruction: the guard ends)."""
    if guard is None or ins.mnemonic != "movzx" or raw_prefixes(ins) or len(ins.operands) != 2:
        return None
    r, vals, ja = guard
    dst, src = ins.operands
    if dst.type != OP_REG or dst.reg not in _gpr32() or dst.size != 4 or src.type != OP_MEM or src.size != 1:
        return None
    m = src.mem
    if m.segment or not (m.base == r and not m.index or not m.base and m.index == r and m.scale == 1):
        return None
    b = m.disp & 0xFFFFFFFF
    lo, hi = b + min(vals), b + max(vals) + 1
    if not _table_ok(image, lo, hi):
        return None
    raw = image.read(lo, hi - lo)
    if len(raw) != hi - lo:
        return None
    return dst.reg, frozenset(raw[v - min(vals)] for v in vals), ja


def _jt_targets(image, target, ins, guard):
    """(unit rs10, decision 173) The entries of the switch's dispatch ins of the function at target, under the guard at
    its node, or None: ins is `jmp dword ptr [R*4 + T]` (no base, no prefix byte; the segment check repeats raw_
    prefixes, a segment override being a prefix byte, as aud17b noted), guard is (R, values, ja) (the `cmp R, K; ja`
    before it, or its byte table's `movzx`, on every path into it: callee_pop_balanced's join), so every run reaching it
    reads T[v] for a v in values; each T[v] is read from a section not written (read_only; unit rs11: _table_ok, not the
    import table either), and each entry lies in the function's own code, at or above its entry and below T (MSVC places
    a function's tables after its code), in a read-only executable section (in_code). The sorted entries; anything else
    None."""
    if guard is None or raw_prefixes(ins) or len(ins.operands) != 1:
        return None
    op = ins.operands[0]
    if op.type != OP_MEM or op.size != 4 or op.mem.segment or op.mem.base or op.mem.scale != 4 \
            or op.mem.index != guard[0]:
        return None
    t, out = op.mem.disp & 0xFFFFFFFF, set()
    for v in guard[1]:
        at = t + 4 * v
        if not _table_ok(image, at, at + 4):
            return None
        raw = image.read(at, 4)
        if len(raw) != 4:
            return None
        e = struct.unpack("<I", raw)[0]
        if not (target <= e < t and in_code(image, e, e + 1)):
            return None
        out.add(e)
    return sorted(out)


TG_CAP = 200000  # (unit rs16) table_guards' visits (each node's state changes at most four times); past it, none known
_TG_CACHE = {}


def table_guards(image, target):
    """(unit rs16, after the audit aud21b's JT and DT: the integrator's ruling) {dispatch: its entries, or None} for
    each switch dispatch the code from target reaches: the one reading of a table every walk follows
    (callee_pop_balanced's, and through relocsafe.jump_table relocsafe's frame walk and every image walk, image_succ,
    and relocsafe.df_may_set over those successors), so no case a guard lets through is followed by one walk and missed
    by another. A forward walk from target over each instruction's successors (a fall, a jump's target, both ways of a
    jcc, a call's return; a ret, a trap, a transfer through a pointer, an undecoded instruction or one om_kind refuses
    ends a path; a dispatch's the entries found), tracking at each node the compare whose flags reach it and the guard
    on every path into it (_jt_cmp, _jt_keeps, _jt_guard, _jt_byte_index: rs10's; a join keeps either only where both
    paths have the same one, so the guard dominates the dispatch). A dispatch's entries: those its guard lets through
    (_jt_targets: each read from a section not written and not the import table, rs11's table_ok; each in the function's
    own code, at or above target and below the table, in a read-only executable section), else None (no guard on every
    path into it, or one such read refused: not known, a path no walk follows). Past TG_CAP visits: every dispatch None.
    Before, relocsafe's jump_table read dwords while each was within 64 KB of the dispatch, so a case farther away was
    no path of the frame walk (AUD21B_rs_table_far_case) nor of df_may_set's (AUD21B_om_df_far_case), which
    offsetmatch's walk followed by its guard; a walk of callee_pop_balanced's own tracked the guard along its own paths
    (the same rule)."""
    key = (image, target)
    if key in _TG_CACHE:
        return _TG_CACHE[key]
    state, work, out, steps = {target: (None, None)}, [target], {}, 0
    while work:
        steps += 1
        if steps > TG_CAP:
            out = _NoTables()
            break
        va = work.pop()
        cmp, guard = state[va]
        ins = decode_detail(image, va)
        kind = om_kind(ins)[0] if ins is not None else None
        if kind in (None, "trap", "ret"):
            continue
        fall = va + ins.size
        imm = bool(ins.operands) and ins.operands[0].type == OP_IMM
        if kind in ("jump", "jcc") and not imm:
            ts = _jt_targets(image, target, ins, guard) if kind == "jump" else None
            out[va] = ts
            edges = [(t, None, None) for t in ts or ()]
        elif kind == "jump":
            edges = [(ins.operands[0].imm, None, None)]
        elif kind == "jcc":
            edges = [(ins.operands[0].imm, None, None), (fall, None, _jt_guard(ins, cmp))]
        elif kind == "call":
            edges = [(fall, None, None)]
        else:
            edges = [(fall, _jt_cmp(ins) or (cmp if cmp is not None and _jt_keeps(ins, cmp[0]) else None),
                      _jt_byte_index(image, ins, guard) or (guard if guard is not None and _jt_keeps(ins, guard[0])
                                                            else None))]
        for t, c, g in edges:
            if t not in state:
                state[t] = (c, g)
                work.append(t)
            elif state[t] != (c, g):
                old = state[t]
                j = (old[0] if old[0] == c else None, old[1] if old[1] == g else None)
                if j != old:
                    state[t] = j
                    work.append(t)
    _TG_CACHE[key] = out
    return out


class _NoTables(dict):
    """(unit rs16) table_guards' answer past its cap: no dispatch's entries known."""
    def get(self, k, default=None):
        return None


def table_targets(image, target, va):
    """(unit rs16) The entries of the dispatch at va in the function at target, under its guard (table_guards), or
    None (not known)."""
    return table_guards(image, target).get(va)


def seh_store(ins, image=None):
    """(unit rs9, after the audit aud16a's G_de_seh_pop: the integrator's ruling) Does ins (capstone, with detail)
    store to fs:[0] (any fs: write whose bytes may cover it: one through a register too), registering an SEH handler
    a fault runs, which may resume the function at code no walk follows? relocsafe.seh_store's rule. (Unit rs16, after
    the audit aud21b's note: rs15's structural rule) Read from the instruction's row of the one table (table_insn: its
    accesses, each read and written as the SDM says, at its place) where it has one, by relocsafe.seh_store itself;
    with none (no row, or none read: image None), any fs: memory operand refuses, whatever capstone's access marks say
    (errs strict). Before, capstone's access marks (which give cmpxchg's and the SSE stores' writes as reads: W)."""
    import capstone.x86 as x
    import relocsafe
    ri = table_insn(image, ins.address) if image is not None else None
    if ri is not None and ri.flow != "unknown" and OM_ACCESS_ROWS:
        return relocsafe.seh_store(ri)
    if OM_ACCESS_ROWS:
        return any(op.type == OP_MEM and op.mem.segment == x.X86_REG_FS for op in ins.operands)
    from relocsafe import TIB_NOSELF
    # (unit rs11, after the audit aud17b) or a load of a value that may be the TIB's own linear address (fs:[0x18],
    # any field relocsafe.TIB_NOSELF does not list, one through a register), a store through which may reach fs:[0]
    return any(op.type == OP_MEM and op.mem.segment == x.X86_REG_FS and (op.access & 3)
               and (op.mem.base or op.mem.index or (-4 < op.mem.disp < 4 if op.access & 2 else  # (CS_AC_WRITE)
                                                    not (op.mem.disp in TIB_NOSELF and op.size <= 4)))
               for op in ins.operands)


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
        # (unit rs7) and no instruction a transfer of another kind than capstone's name, which successors, is_branch
        # and depths read (kind_why); (unit rs8) every instruction of a kind om_kind gives, which they take from it
        self.ok = all(i is not None for i in self.insns) and None not in self.table and all(
            self.insns[k].address + self.insns[k].size == self.addrs[k + 1] for k in range(len(self.addrs) - 1)) \
            and all(om_kind(i)[0] for i in self.insns)
        self.kinds = [om_kind(i)[0] if i is not None else None for i in self.insns]

    def successors(self, i):
        """Indices control can pass to after instruction i, or None when unknown (an indirect
        jump with no table, a jump out of the function). (Unit rs8) By om_kind: a ret or a trap none."""
        ins = self.insns[i]
        m, ops = ins.mnemonic, ins.operands
        kind = self.kinds[i]
        if kind in ("ret", "trap"):
            return []
        if kind not in ("fall", "call", "jump", "jcc"):
            return None
        nxt = [] if kind == "jump" else [i + 1]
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
        return self.kinds[i] in ("jump", "jcc")  # (unit rs8: om_kind's; before, a name starting with j or loop)

    def depths(self):
        """([bytes pushed below the entry esp before each instruction], None), or (None, why).
        Followed along the direct branches from the entry (an entry is None where nothing
        reaches it, or after a call whose callee's `ret N` can't be found); two paths to an
        instruction must agree. (Unit rs9) Each other instruction's step by _esp_step, from its bytes (ebp not followed:
        `mov esp, ebp` and leave refuse, as `and esp` does): before, by capstone's names, a write of sp (`sub sp, 4`:
        capstone names sp written, not esp) was no change."""
        n = len(self.insns)
        at = {0: 0}
        work = [0]
        while work:
            i = work.pop()
            depth = at[i]
            ins = self.insns[i]
            m, ops = ins.mnemonic, ins.operands
            if self.kinds[i] == "call":
                # (unit rs8) its callee's pop where every ret of the callee runs at its entry esp (callee_pop_balanced)
                pop = callee_pop_balanced(self.image, ops[0].imm) if ops and ops[0].type == OP_IMM else None
                depth = None if depth is None or pop is None else depth - pop
            elif self.kinds[i] in ("ret", "trap", "jump", "jcc"):
                pass
            else:
                st = _esp_step(ins, frozenset((depth,)), None,
                               table_insn(self.image, ins.address) if OM_TABLE_ROWS and self.image is not None else None)
                if st == "refuse" or st[0] is LOST or len(st[0]) != 1 or isinstance(next(iter(st[0])), tuple):
                    return None, f"{ins.address:#x}: {m} changes esp"
                depth = next(iter(st[0]))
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
                if X.is_branch(j) or X.kinds[j] == "trap":
                    return None
                out.append(j)
                if X.kinds[j] == "ret":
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


def _esp_operand(X, i):
    """(unit rs16, after the audit aud21b's note on R6: rs15's structural rule) (offset, size, kind) of the one
    explicit memory operand through esp of X's instruction i, by its row of the one table (table_insn): its offset from
    esp before the instruction (the displacement; pop m32's from esp after the increment, the row's sp+4), its size
    (the row's: fnsave's 108 bytes), its kind by the row's access code (r, w; rw and k, a read-modify-write or a
    conditional write, rw; lea's address alone, lea: 4 bytes), or None (no row, no such operand or more than one, or
    one with an index). Before, capstone's access marks (which give x87 stores as reads: R6 patched fst's kin by name,
    and cmpxchg's, the rotates' and the SSE stores' writes as reads) and its operand size."""
    ri = table_insn(X.image, X.addrs[i])
    if ri is None or ri.flow in ("unknown", "data"):
        return None
    ms = [code for kind, what, code in ri.xops if kind == "mem" and what and what[0] == "esp"]
    if len(ms) != 1 or any(kind == "mem" and what and what[1] for kind, what, _ in ri.xops):
        return None
    code = ms[0]
    if code == "a":
        ins = X.insns[i]
        disp = next((op.mem.disp for op in ins.operands if op.type == OP_MEM), None)
        return None if disp is None or ins.mnemonic != "lea" else (disp, 4, "lea")
    kind = {"r": "r", "w": "w", "rw": "rw", "k": "rw"}.get(code)
    accs = [a for a in ri.mem if a.base == "esp" and a.index is None and a.kind not in ("fresh", "callee", "str")
            and a.write == (kind == "w")]
    if kind is None or not accs:
        return None
    return accs[0].lo, accs[0].hi - accs[0].lo, kind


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
        if OM_ACCESS_ROWS:
            # ((unit rs16) the one table's row: each operand's access by the SDM, its bytes at their place)
            po, pr = _esp_operand(O, i), _esp_operand(R, i)
            if po is None or pr is None or po[1:] != pr[1:]:
                say(f"{O.addrs[i]:#x}: unusual esp operand")
                return None
            (ao, size, kind), ar = po, pr[0]
            ao, ar = ao - do[i], ar - dr[i]
        else:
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
            access = mo[0].access & 3
            if O.insns[i].mnemonic.startswith(("fst", "fist", "fnst", "fbstp", "fnsave", "fsave")):
                access = 2  # capstone reports x87 stores as reads
            kind = "lea" if lea else {1: "r", 2: "w", 3: "rw"}[access]
        if any(-1 < b < 4 for x in (ao, ar) for b in range(x, x + size)):
            say(f"{O.addrs[i]:#x}: access reaches the return address ({ao:+d} / {ar:+d})")
            return None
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
    if ours_img.read(r_next, 2) != b"\x59\xc3" or orig_img.read(o_next, 4) != b"\x83\xc4\x04\xc3" \
            or not in_code(ours_img, r_next, r_next + 2) or not in_code(orig_img, o_next, o_next + 4):
        return None
    end = o_next + 4
    if sizes.get(fo) is not None and fo + sizes[fo] != end:
        if orig_img.read(end, 1) not in (b"\xcc", b"\x90"):
            return None
    return f"{o_next:#x}: R7: add esp, 4; ret against our pop ecx; ret (ecx and flags dead at ret)"


def r7_tail(why):
    """(unit rs11, after the audit aud17b's A) The original's two lines R7 reads past its listing (reccmp cuts the
    original at our length, so the listing ends at the call), [(address, text)], from check()'s explanations why: R7's
    `add esp, 4; ret` at the address its explanation names; none where R7 explained nothing. listing_bytes takes them
    for lines of the original's listing, so its shape check (relocsafe.listing_why) reads a listing that ends at the
    ret R7 checked, not one that falls past its end."""
    for x in why or ():
        if ": R7: " in x:
            a = int(x.split(":")[0], 16)
            return [(a, "add esp, 4"), (a + 3, "ret")]
    return []


def listing_bytes_why(orig_lines, recomp_lines, codes, by_index, orig_img, ours_img, orig_tail=()):
    """(unit rs8, after unit rs7's open point 5: the family of the audit aud13b's F6 and unit rs6's exact byte check)
    Why the two listings reccmp compared ([(address or None, text)] each, its diff's opcodes codes) are not the same
    code byte for byte where their lines pair, or None. check() reads the bytes of the lines whose texts differ only
    (the report's diff), and aligned_rules compares texts: capstone's text hides some prefixes (`f3 31 c0` and `3e 31
    c0` print as `xor eax, eax`), so a pair of lines of equal text was never byte-checked, on either route. The lines
    pair as the route paired them: by_index (aligned_rules: line i with line i), else the diff's equal lines and the
    lines of each replaced block of one length (check()'s pairing; R7's two lines its own bytes check). A pair of equal
    text must be the same instruction up to relocations, by relocsafe.same_bytes's rule (the same length and the same
    bytes outside the displacement and immediate fields, which hold what reccmp names; a placeholder `<OFFSETn>` one
    place on both sides, unit rs7's rule); a pair whose texts differ (which check()'s fields, R4-R6 or
    tools/relocsafe.py judge) must have the same legacy prefix bytes, in order. Measured on 104 functions: all pass the
    strict rule on every pair. (Unit rs9) same_bytes first checks each whole listing's shape (relocsafe.listing_why: no
    branch into an instruction or a table, no code over a table, no fall into one; code in a read-only executable
    section only). (Unit rs11, after the audit aud17b's A) orig_tail: the original's lines past its listing that R7
    read (r7_tail), which the shape check takes for lines of the original's listing (a fall past a listing's end is
    well formed only onto a trap: relocsafe.fall_to)."""
    import relocsafe
    if by_index:
        if len(orig_lines) != len(recomp_lines):
            return "the listings have other lengths"
        prs = list(zip(orig_lines, recomp_lines))
    else:
        prs = []
        for code, i1, i2, j1, j2 in codes:
            if code == "equal" or code == "replace" and i2 - i1 == j2 - j1:
                prs += list(zip(orig_lines[i1:i2], recomp_lines[j1:j2]))
    same = [(o, r) for o, r in prs if o[1] == r[1]]
    sect = [(lambda a, img=img: (img.section(a) or (None,))[0]) for img in (orig_img, ours_img)]
    why = relocsafe.same_bytes([o for o, _ in same], [r for _, r in same], orig_img.read, ours_img.read, *sect,
                               listing=(list(orig_lines) + list(orig_tail), recomp_lines))
    if why:
        return why
    for (oa, ot), (ra, rt) in prs:
        if ot == rt or oa is None or ra is None:
            continue
        a, b = decode_detail(orig_img, oa), decode_detail(ours_img, ra)
        if a is None or b is None or a.address != oa or b.address != ra:
            return f"orig {oa:#x} or ours {ra:#x}: not decodable"
        if raw_prefixes(a) != raw_prefixes(b):
            return f"orig {oa:#x} `{ot}` ({bytes(a.bytes).hex()}) and ours {ra:#x} `{rt}` ({bytes(b.bytes).hex()}): " \
                   f"other prefixes"
    return None


def listing_bytes(entry, orig_img, ours_img, by_index, orig_tail=()):
    """listing_bytes_why for a report entry, on reccmp's own listings (the report's diff has only the lines near a
    difference); orig_tail: the original's lines past its listing that a rule read (r7_tail)."""
    import relocsafe
    res = reccmp_compare().compare_address(int(entry["address"], 16))
    if res is None or res.rdiff is None:
        return "reccmp gives no listing to compare"
    return listing_bytes_why(relocsafe.lines_of(res.rdiff.orig_inst), relocsafe.lines_of(res.rdiff.recomp_inst, True),
                             res.rdiff.codes, by_index, orig_img, ours_img, orig_tail)


def find(report):
    """Orig addresses (as in the report, "0x...") of functions identical apart from
    addresses reccmp can't name, with the explanation of each difference. Also written to
    build/offset_identical.json. (Unit rs8) Each only where its lines' bytes pair too (listing_bytes)."""
    entries = json.load(open(report))["data"]
    candidates = [e for e in entries if not e.get("stub") and e.get("matching", 0) < 1.0
                  and not e.get("effective") and e.get("diff")]
    gvars = variables()
    ext = extents(gvars)
    orig_img, ours_img = Image(ORIG), Image(RECOMP)
    import relocsafe
    relocsafe.attach_functions(reccmp_compare(), orig_img, ours_img)  # (unit rs12: relocsafe.fip_why's callee places)
    folded = folded_functions(orig_img, ours_img)
    callees = FoldedCallees(orig_img, ours_img, gvars, ext, folded, entries)
    found = {}
    callees.stats.clear()
    refused_bytes = 0
    for e in candidates:
        defer = []
        why = check(e, orig_img, ours_img, gvars, ext, folded, callees, defer)
        by_index = False
        if why and defer:
            # Differences the other rules explained, plus jumps and esp slots for R4-R6.
            known = {int(x.split(":")[0], 16) for x in why if not x.endswith(": deferred")}
            rest = aligned_rules(e, orig_img, ours_img, known=known)
            why = [x for x in why if not x.endswith(": deferred")] + rest if rest else None
            by_index = True
        elif not why and aligned_prefilter(e):
            why = aligned_rules(e, orig_img, ours_img)
            by_index = True
        if why and BYTES_CHECKED:
            if listing_bytes(e, orig_img, ours_img, by_index, r7_tail(why)):
                refused_bytes += 1
                why = None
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
    STATS["bytes refused"] = refused_bytes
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
