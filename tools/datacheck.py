#!/usr/bin/env python3
"""Compare the initial data of our globals with the original exe's.

Until M4 our code ran inside the original exe (tools/hook.py), reading the original's globals,
so the initial values of ours were never used. This tool pairs each of our globals with its
original address and compares the bytes our exe starts with against the original's.

  tools/datacheck.py [--out build/datacheck.txt] [--json build/datacheck.json]
                     [--trace run/game/bhhook-trace.txt] [--report build/report.json]
  tools/datacheck.py --emit NAME[,NAME...]      a C initialiser from the original's bytes

after tools/build.py (and a reccmp --json run, for which functions are exact). ~40 s.

Pairs, from two sources:
  * reccmp's variable matching (`// GLOBAL:` markers, the PDB, tools/reccmp_fixes.py), plus its
    matched vtables (`// VTABLE:`), strings and wide strings;
  * code-derived pairs: for every function reccmp pairs, both bodies are disassembled and
    aligned (by index when the mnemonic sequences agree, else difflib's equal blocks), and each
    absolute address operand pairs an original address with ours (equal values on both sides
    are constants, not addresses, and are skipped). Ours falls inside one of our symbols at
    offset k, which votes for that symbol starting at (original address - k). An unannotated
    symbol of ours (a static, a vtable, a string literal, a float constant) whose votes agree
    (80% or more) is paired with that address; a string or float constant only from exact
    functions (elsewhere aligned operands can be different constants of code that differs).
    A marked global is checked against the votes of exact functions only: where they settle
    on another address it is listed and compared at that address. reccmp compares names, so
    an exact function can still pair two different globals of one name: the file statics of
    creature_rahkshi.cpp and creature_lerahk.cpp (Timer, BossWave, ...), and superscale, are
    swapped that way (2026-12-23).
An unannotated global no paired function references stays unpaired.

Each pair is compared over our type's size (our PDB, reccmp's type parser), field by field for a
typed global, as 4-byte words and bytes for an untyped one. A field matches when its bytes are
equal, except that a pointer (by type, or two differing words that are both addresses in their
images) must point at corresponding things: reccmp's match (a function, a global, a string),
the same offset inside a paired symbol, a function pair taken from aligned calls, the same code
(a vtable slot whose original function has no marker, or ours folded by /OPT:ICF under another
name: equal instructions, address operands corresponding in turn, two levels deep), a one-`jmp`
thunk on either side standing for its target, a CRT function (_purecall) with equal
instructions, or two C strings with the same text. Classes:
  same          every field matches (with "same, bss" when the values are all zero but one side
                is initialised data and the other .bss: harmless)
  missing-init  the original has nonzero bytes, ours are all zero (a missing initialiser, or a
                stub defined without one)
  extra-init    ours has nonzero bytes, the original's are all zero
  differs       some fields differ: each is listed with both values
  error         the read failed
and, orthogonal to the class, flags:
  const         the sections differ in writability: the original's .rdata and ours .data/.bss
                (harmless unless our code writes it, which the original's could not), or ours
                .rdata where the original is writable (a write would fault)
  overlap       our size runs past the next known original item (its type is too big there)
  tail          the original has nonzero bytes after our size, before the next known original
                item: our table is shorter than the original's, or an unannotated global
                follows (count of bytes given)
  pairing       compared at the address exact code gives, not the marker's
Items in the CRT's data are counted apart.

The original's dynamic initialisers (.CRT$XCU, run by the CRT before WinMain) are listed against
ours, paired by the functions they call and the data they use.

Coverage is over the original's game ranges of .rdata and initialised .data (the IAT, the
CRT's data, the CRT initialiser tables, EH tables and import descriptors left out, as
tools/progress.py leaves out the CRT's code): bytes inside a compared item / all bytes, and
the same for nonzero bytes, then the largest nonzero runs no item covers, and the original
addresses that paired functions read but no item covers.

Start-up: our call graph (direct calls and jumps), walked depth first in call order from our
static initialisers (in .CRT$XCU order) and then WinMain, gives an approximate order in which
code first runs (static: every branch taken, no indirect calls). Items not "same" (or
tail-flagged) are listed first in the order the walk first references them, with the point it
reaches MaxNameIdList marked (the first standalone boot's crash, 2026-12-23: GameSystem's
constructor, a static initialiser, walked the empty GenFlagLists).
With --trace (tools/hook.py --trace's counts), a function called at least once marks the items
it references as touched in a smoke run.

--emit prints, for paired globals, a C initialiser from the original's bytes over our type's
fields (brace elision: one line per array element): strings as literals, pointers to paired
functions and globals by name, floats as the shortest literal that reads back to the same bits,
the rest as numbers; a pointer it cannot name is left as a comment and 0, to be done by hand.

Pure helpers are tested by tools/datacheck_test.py.
"""
import argparse
import bisect
import collections
import difflib
import json
import logging
import os
import re
import struct
import sys
from pathlib import Path

import softgpu  # noqa: E402  software rendering only, for every program this tool starts
softgpu.apply()

ROOT = Path(__file__).resolve().parent.parent

# The original's game data (docs/binary-notes.md): .rdata after the IAT and the debug directory,
# up to the C++ library's first item (std::logic_error's vtable, 0x5f12b8; the CRT's data, the
# load config, EH tables (.xdata$x) and import descriptors follow); .data after the CRT
# initialiser tables (.CRT$X*, 0x5f9000-0x5f90d0) up to __security_cookie, the CRT's first
# initialised global (0x639088). Above the initialised part of .data both start zeroed.
ORIG_RDATA_GAME = (0x5C72E0, 0x5F12B8)
ORIG_DATA_GAME = (0x5F90D0, 0x639088)
ORIG_CRT_CODE = 0x5B4A34   # the MSVC CRT's code in the original (tools/progress.py's LIBRARY_START)
START_FUNCTION = "WinMain"
CRASH_FUNCTION = "MaxNameIdList"
HEX = re.compile(r"0x[0-9a-f]+")
MIN_VOTE_SHARE = 0.8


# ----------------------------------------------------------------------------------- pure helpers

def align_instructions(orig, ours):
    """[(i, j)] index pairs of instructions aligned between two disassemblies. Each list holds
    (mnemonic, [address operands]). Equal mnemonic sequences align by index; otherwise only
    difflib's equal blocks do."""
    mo = [x[0] for x in orig]
    mr = [x[0] for x in ours]
    if mo[:len(mr)] == mr:
        # Equal, or the original read past its end (its size is only a bound: up to the next
        # known entity, padding included).
        return list(zip(range(len(mr)), range(len(mr))))
    out = []
    sm = difflib.SequenceMatcher(None, mo, mr, autojunk=False)
    for a, b, n in sm.get_matching_blocks():
        out.extend((a + k, b + k) for k in range(n))
    return out


def vote_bases(pairs, container):
    """pairs: iterable of (orig address, our address) taken from aligned operands.
    container(our address) -> (our symbol start, offset) or None.
    Returns {our symbol start: Counter(original start implied)}."""
    votes = collections.defaultdict(collections.Counter)
    for o, r in pairs:
        c = container(r)
        if c is None:
            continue
        start, k = c
        votes[start][o - k] += 1
    return votes


def decide(counter, min_share=MIN_VOTE_SHARE):
    """The original start a symbol's votes settle on, or None when they disagree."""
    if not counter:
        return None
    base, n = counter.most_common(1)[0]
    if n / sum(counter.values()) >= min_share:
        return base
    return None


def classify(orig_bytes, our_bytes, mismatches, orig_init, our_init):
    """Class of one compared item: its bytes on both sides, the list of fields that differ,
    and whether each side's bytes are initialised data (False: .bss)."""
    if not mismatches:
        if orig_init != our_init and not any(orig_bytes) and not any(our_bytes):
            return "same, bss"
        return "same"
    if any(orig_bytes) and not any(our_bytes):
        return "missing-init"
    if any(our_bytes) and not any(orig_bytes):
        return "extra-init"
    return "differs"


def interval_union(intervals):
    """Merge [(start, end)] into sorted disjoint intervals."""
    out = []
    for s, e in sorted(intervals):
        if out and s <= out[-1][1]:
            out[-1][1] = max(out[-1][1], e)
        else:
            out.append([s, e])
    return [tuple(x) for x in out]


def covered_bytes(ranges, covered):
    """Bytes of ranges [(start, end)] inside the merged covered intervals."""
    covered = interval_union(covered)
    total = 0
    for s, e in ranges:
        for cs, ce in covered:
            lo, hi = max(s, cs), min(e, ce)
            if lo < hi:
                total += hi - lo
    return total


def uncovered_runs(nonzero, covered, gap=16):
    """The parts of the nonzero runs outside the covered intervals, joined when fewer than
    gap bytes apart."""
    covered = interval_union(covered)
    out = []
    starts = [c[0] for c in covered]
    for s, e in nonzero:
        pos = s
        k = max(bisect.bisect_right(starts, s) - 1, 0)
        while pos < e:
            while k < len(covered) and covered[k][1] <= pos:
                k += 1
            if k < len(covered) and covered[k][0] <= pos:
                pos = covered[k][1]
                continue
            nxt = covered[k][0] if k < len(covered) else e
            hi = min(e, nxt)
            if out and pos - out[-1][1] < gap:
                out[-1] = (out[-1][0], hi)
            else:
                out.append((pos, hi))
            pos = hi
    return out


def printable_cstring(data):
    """The text of a NUL-terminated string at the start of data, or None if it is not one
    (no NUL, empty, or holding control bytes other than tab/newline/CR)."""
    end = data.find(b"\0")
    if end <= 0:
        return None
    s = data[:end]
    if any(b < 0x20 and b not in (9, 10, 13) for b in s):
        return None
    return s


# ----------------------------------------------------------------------------------- the images

class Img:
    """Sections of one PE image (reccmp's PEImage), with reads that zero-fill .bss."""

    def __init__(self, image):
        self.image = image
        self.sections = []
        for s in image.sections:
            v = s.virtual_range
            self.sections.append((s.name, v.start, v.stop, v.start + len(s.physical_range)))
        self.lo = min(s[1] for s in self.sections)
        self.hi = max(s[2] for s in self.sections)

    def section(self, addr):
        for name, start, stop, _ in self.sections:
            if start <= addr < stop:
                return name
        return None

    def initialised(self, addr):
        for _, start, stop, pend in self.sections:
            if start <= addr < stop:
                return addr < pend
        return False

    def is_addr(self, value):
        return self.lo <= value < self.hi and self.section(value) in (".text", ".rdata", ".data")

    def read(self, addr, size):
        try:
            return self.image.read(addr, size)
        except Exception:  # pylint: disable=broad-except
            return None

    def cstring(self, addr, limit=512):
        for _, start, stop, pend in self.sections:
            if start <= addr < pend:
                return printable_cstring(self.image.read(addr, min(limit, pend - addr)))
        return None


# ----------------------------------------------------------------------------------- reccmp

def load_compare():
    os.environ["WINEPREFIX"] = str(ROOT / "toolchain" / "wineprefix")
    os.environ.setdefault("WINEDEBUG", "-all")
    os.chdir(ROOT)
    sys.path.insert(0, str(ROOT / "tools"))
    import reccmp_fixes
    reccmp_fixes.install()
    from reccmp.compare import Compare
    from reccmp.project.detect import argparse_parse_project_target
    logging.disable(logging.CRITICAL)
    target = argparse_parse_project_target(argparse.Namespace(target="BIONICLE", paths_target=None))
    return Compare.from_target(target)


class Checker:
    def __init__(self, compare):
        from reccmp.compare.db import ImageId
        from reccmp.types import EntityType
        self.ImageId = ImageId
        self.ET = EntityType
        self.compare = compare
        self.db = compare._db  # pylint: disable=protected-access
        self.types = compare.types
        self.orig = Img(compare.orig_bin)
        self.ours = Img(compare.recomp_bin)
        # Our symbols with a size, for "which symbol holds this address".
        syms = {}
        for e in self.db.all(ImageId.RECOMP):
            size = e.get("recomp_size") or 0
            if size <= 0 or e.entity_type == EntityType.LABEL:
                continue
            syms[e.recomp_addr] = e
        self.our_starts = sorted(syms)
        self.our_syms = syms
        self.derived = {}         # our start -> original start (code-derived)
        self.derived_votes = {}   # our start -> Counter
        self.marker_conflicts = []
        self.overrides = {}       # our start -> original start, where decisive code disagrees with the marker
        self.func_pairs = {}      # our function -> original function (from aligned calls)
        self.orig_refs = collections.Counter()   # original data addresses matched code reads
        self.our_refs = collections.defaultdict(set)  # our symbol start -> our functions referencing it
        self.calls = {}           # our function start -> [callee starts, in order]
        self.func_names = {}

    # -- lookup
    def container(self, r):
        i = bisect.bisect_right(self.our_starts, r) - 1
        if i < 0:
            return None
        start = self.our_starts[i]
        e = self.our_syms[start]
        if r - start < (e.get("recomp_size") or 0):
            return start, r - start
        return None

    def orig_of(self, our_start):
        if our_start in self.overrides:
            return self.overrides[our_start]
        e = self.our_syms.get(our_start)
        if e is not None and e.orig_addr is not None:
            return e.orig_addr
        return self.derived.get(our_start)

    # -- code-derived pairs
    def disasm(self, img, addr, size):
        from capstone import Cs, CS_ARCH_X86, CS_MODE_32
        code = img.read(addr, size)
        if code is None:
            return []
        md = getattr(self, "_md", None) or Cs(CS_ARCH_X86, CS_MODE_32)
        self._md = md
        out = []
        for a, n, mnem, ops in md.disasm_lite(code, addr):
            vals = [int(h, 16) for h in HEX.findall(ops)]
            out.append((mnem, vals, a))
        return out

    def derive(self, scores=None):
        """scores: {original function address: reccmp's similarity} (build/report.json). A
        constant (string, float) is paired only from exact functions: elsewhere aligned operands
        may be different constants of code that differs."""
        ET = self.ET
        pairs = []          # (original, ours) operand pairs from any aligned function
        exact_pairs = []    # from exact functions only
        funcs = [f for f in self.db.get_functions() if f.get("type") == ET.FUNCTION]
        for f in funcs:
            exact = scores is None or scores.get(f.orig_addr, 0.0) >= 1.0
            rsize = f.get("recomp_size") or 0
            if rsize <= 0:
                continue
            osize = min(f.get("orig_max_size") or rsize, rsize * 2 + 64)
            o = self.disasm(self.orig, f.orig_addr, osize)
            r = self.disasm(self.ours, f.recomp_addr, rsize)
            for i, j in align_instructions(o, r):
                (mo, vo, _), (mr, vr, _) = o[i], r[j]
                if len(vo) != len(vr):
                    continue
                for a, b in zip(vo, vr):
                    # An equal value on both sides is a constant (a flag, a size), not an address.
                    if a == b or not (self.orig.is_addr(a) and self.ours.is_addr(b)):
                        continue
                    so, sr = self.orig.section(a), self.ours.section(b)
                    if sr == ".text" or so == ".text":
                        if so == sr == ".text" and mo in ("call", "jmp", "push", "mov"):
                            if b != f.recomp_addr and not (f.recomp_addr <= b < f.recomp_addr + rsize):
                                self.func_pairs.setdefault(b, a)
                        continue
                    c = self.container(b)
                    if exact:
                        exact_pairs.append((a, b))
                    if c is None or self.our_syms[c[0]].entity_type not in (ET.STRING, ET.WIDECHAR, ET.FLOAT):
                        pairs.append((a, b))
                    self.orig_refs[a] += 1
        votes = vote_bases(pairs + exact_pairs, self.container)
        exact_votes = vote_bases(exact_pairs, self.container)
        for start, counter in votes.items():
            e = self.our_syms[start]
            if e.orig_addr is not None:
                # A marked global: only exact functions count. reccmp compares names, so an
                # exact function can still pair two different globals of the same name
                # (file statics of two files); everywhere else alignment can pair unrelated
                # operands of code that differs.
                ex = exact_votes.get(start)
                if ex and ex.get(e.orig_addr, 0) / sum(ex.values()) < MIN_VOTE_SHARE:
                    self.marker_conflicts.append((e, ex))
                    base = decide(ex)
                    # Decisive (80% of exact references agreeing): the bytes our code
                    # reads are the counterpart of what the original's code reads there.
                    if base is not None:
                        self.overrides[start] = base
                continue
            base = decide(counter)
            if base is not None:
                self.derived[start] = base
                self.derived_votes[start] = counter

    # -- our call graph and data references
    def our_graph(self):
        ET = self.ET
        func_starts = []
        for start in self.our_starts:
            e = self.our_syms[start]
            if e.entity_type == ET.FUNCTION and self.ours.section(start) == ".text":
                func_starts.append(start)
                self.func_names[start] = e.name
        fs = set(func_starts)
        for start in func_starts:
            e = self.our_syms[start]
            calls = []
            for mnem, vals, _ in self.disasm(self.ours, start, e.get("recomp_size")):
                for v in vals:
                    if mnem in ("call", "jmp") and v in fs and v != start:
                        calls.append(v)
                    elif self.ours.section(v) in (".data", ".rdata"):
                        c = self.container(v)
                        if c:
                            self.our_refs[c[0]].add(start)
            self.calls[start] = calls

    def init_table(self, img):
        """The dynamic initialisers the CRT's _initterm runs before WinMain, in order. The linker
        puts .CRT$XCA (one zero word) first in .data, then .CRT$XCAA (the CRT's own) and .CRT$XCU
        (the compiler's `$E` initialisers, in link order), ended by .CRT$XCZ's zero: so the words
        after .data's first, up to the next zero. True of both exes (docs/binary-notes.md)."""
        start = next(s for name, s, _, _ in img.sections if name == ".data")
        words = struct.unpack("<128I", img.read(start, 512))
        out = []
        for w in words[1:]:
            if w == 0:
                break
            out.append(w)
        return out

    def describe_code(self, img, img_id, addr, limit=0x400):
        """(calls, data) one function's code references up to its first ret: the names of
        the functions it calls and the data addresses it uses."""
        calls, data = [], []
        for mnem, vals, _ in self.disasm(img, addr, limit):
            for v in vals:
                if mnem in ("call", "jmp") and img.section(v) == ".text":
                    calls.append(v)
                elif img.section(v) in (".data", ".rdata") and v != addr:
                    data.append(v)
            if mnem.startswith("ret") or mnem == "jmp" or mnem == "int3":
                break
        return calls, data

    def name_at(self, img_id, addr):
        e = self.db.get(img_id, addr)
        if e is not None and e.name:
            return e.name
        e = self.db.get(img_id, addr, exact=False)
        if e is not None and e.name and addr - e.addr(img_id) < (e.any_size(img_id) or 0):
            return f"{e.name}+0x{addr - e.addr(img_id):x}"
        return f"0x{addr:x}"

    def startup_order(self):
        """Depth-first preorder in call order from the static initialisers (in .CRT$XCU order)
        and then WinMain, over everything they reach. Returns ({function: index}, [the call
        chain to the crash function when the walk first reached it])."""
        names = {n: a for a, n in self.func_names.items()}
        roots = [r for r in self.init_table(self.ours) if r in self.calls] + [names.get(START_FUNCTION)]
        stop = names.get(CRASH_FUNCTION)
        order = {}
        found = []
        for root in roots:
            if root in order:
                continue
            order[root] = len(order)
            stack = [(root, iter(self.calls.get(root, [])))]
            chain = [root]
            if root == stop:
                found = list(chain)
            while stack:
                _, it = stack[-1]
                nxt = next(it, None)
                if nxt is None:
                    stack.pop()
                    chain.pop()
                    continue
                if nxt in order:
                    continue
                order[nxt] = len(order)
                chain.append(nxt)
                if nxt == stop and not found:
                    found = list(chain)
                stack.append((nxt, iter(self.calls.get(nxt, []))))
        return order, found

    def initialisers(self):
        """Both exes' .CRT$XCU lists described and paired: [(orig entry or None, our entry or
        None)], each entry (address, call names, data names)."""
        RI, OI = self.ImageId.RECOMP, self.ImageId.ORIG
        ours = []
        for a in self.init_table(self.ours):
            calls, data = self.describe_code(self.ours, RI, a)
            # what the original calls it: our callees' and data's original addresses
            ocalls = set()
            for c in calls:
                e = self.db.get(RI, c)
                if e is not None and e.orig_addr is not None:
                    ocalls.add(e.orig_addr)
            odata = set()
            for d in data:
                cc = self.container(d)
                if cc and self.orig_of(cc[0]) is not None:
                    odata.add(self.orig_of(cc[0]) + cc[1])
            ours.append((a, calls, data, ocalls, odata))
        out = []
        used = set()
        for a in self.init_table(self.orig):
            calls, data = self.describe_code(self.orig, OI, a)
            best, score = None, 0
            for k, (_, _, _, ocalls, odata) in enumerate(ours):
                if k in used:
                    continue
                sc = len(ocalls & set(calls)) + len(odata & set(data))
                if sc > score:
                    best, score = k, sc
            orig_entry = (a, [self.name_at(OI, c) for c in calls], [self.name_at(OI, d) for d in data])
            if best is not None:
                used.add(best)
                b = ours[best]
                out.append((orig_entry, (b[0], [self.name_at(RI, c) for c in b[1]], [self.name_at(RI, d) for d in b[2]])))
            else:
                out.append((orig_entry, None))
        for k, b in enumerate(ours):
            if k not in used:
                out.append((None, (b[0], [self.name_at(RI, c) for c in b[1]], [self.name_at(RI, d) for d in b[2]])))
        return out

    # -- pointer correspondence
    def fn_text(self, img, addr, limit=0x600):
        """[(mnemonic, operand text, [hex values])] of one function up to its first ret or
        int3 (a function's end before alignment padding)."""
        from capstone import Cs, CS_ARCH_X86, CS_MODE_32
        code = img.read(addr, limit)
        if code is None:
            for _, st, _, pend in img.sections:
                if st <= addr < pend:
                    code = img.read(addr, pend - addr)
        if code is None:
            return None
        md = getattr(self, "_md", None) or Cs(CS_ARCH_X86, CS_MODE_32)
        self._md = md
        out = []
        for a, n, mnem, ops in md.disasm_lite(code, addr):
            out.append((mnem, ops, [int(h, 16) for h in HEX.findall(ops)]))
            if mnem.startswith("ret") or mnem == "int3":
                return out
        return None

    def same_code(self, o, r, depth=2):
        """Both pointers are function entries whose code is the same: equal instructions, with
        address operands that correspond (jumps inside the function at equal offsets, other
        addresses by ptr_equiv without this check). Settles a vtable slot whose original
        function carries no marker, or ours folded by /OPT:ICF into a same-code function of
        another name."""
        cache = self.__dict__.setdefault("_code_cache", {})
        if (o, r, depth) in cache:
            return cache[(o, r, depth)]
        cache[(o, r, depth)] = False
        io, ir = self.fn_text(self.orig, o), self.fn_text(self.ours, r)
        ok = io is not None and ir is not None and len(io) == len(ir)
        if ok:
            for (mo, so, vo), (mr, sr, vr) in zip(io, ir):
                if mo != mr or HEX.sub("#", so) != HEX.sub("#", sr) or len(vo) != len(vr):
                    ok = False
                    break
                for a, b in zip(vo, vr):
                    if a == b and not self.orig.is_addr(a):
                        continue
                    if a - o == b - r and a - o < 0x600:
                        continue
                    if not (self.orig.is_addr(a) and self.ours.is_addr(b) and self.ptr_equiv(a, b, code=depth - 1)):
                        ok = False
                        break
                if not ok:
                    break
        cache[(o, r, depth)] = ok
        return ok

    def thunk_target(self, img, a):
        """The target of a function that is one direct `jmp`, or None."""
        code = img.read(a, 5)
        if code is not None and code[0] == 0xE9:
            t = a + 5 + int.from_bytes(code[1:5], "little", signed=True)
            if img.section(t) == ".text" and t != a:
                return t
        return None

    def same_text(self, o, r):
        io, ir = self.fn_text(self.orig, o), self.fn_text(self.ours, r)
        return (io is not None and ir is not None and len(io) == len(ir) and
                all(a[0] == b[0] and HEX.sub("#", a[1]) == HEX.sub("#", b[1]) for a, b in zip(io, ir)))

    def ptr_equiv(self, o, r, code=True):
        """Why the original's pointer o and our pointer r point at the same thing, or None."""
        if o == r == 0:
            return "null"
        if o == 0 or r == 0:
            return None
        if self.db.is_match(o, r):
            return "match"
        c = self.container(r)
        if c is not None:
            start, k = c
            base = self.orig_of(start)
            if base is not None and o == base + k:
                return "match"
        oe = self.db.get(self.ImageId.ORIG, o)
        if oe is not None and oe.recomp_addr == r:
            return "match"
        if self.func_pairs.get(r) == o:
            return "call"
        if self.orig.section(o) == ".text" and self.ours.section(r) == ".text":
            # A `jmp` thunk on either side (the original's linker left some: CursorTool's
            # BeginLevel slot is `jmp Thing::BeginLevel`) stands for its target.
            for img, a in ((self.orig, o), (self.ours, r)):
                t = self.thunk_target(img, a)
                if t is not None and (self.ptr_equiv(t, r, code) if img is self.orig else self.ptr_equiv(o, t, code)):
                    return "thunk"
            if code and self.same_code(o, r, depth=int(code) if code is not True else 2):
                return "same code"
            # The CRT's functions (_purecall): equal instructions, the CRT's own addresses not
            # checked (its data and helpers are not paired).
            if o >= ORIG_CRT_CODE and self.same_text(o, r):
                return "same code (CRT)"
            return None
        so, sr = self.orig.cstring(o), self.ours.cstring(r)
        if so is not None and so == sr:
            return "string"
        return None

    def describe(self, img_id, img, addr):
        from reccmp.compare.variables import pointer_display
        if addr == 0:
            return "0"
        if not img.is_addr(addr):
            return f"0x{addr:x}"
        text = pointer_display(self.db, self.types, img_id, addr)
        if text.startswith("Unknown pointer") or "(OFFSET)" in text:
            s = img.cstring(addr)
            if s is not None:
                return f"0x{addr:x} -> \"{s[:40].decode('latin1')}\""
        return f"0x{addr:x} {text}"

    # -- comparing one item
    def fields(self, item):
        """[(offset, size, name, pointer?, fmt)] for an item, typed when the PDB allows."""
        type_key = item.get("data_type")
        size = item["size"]
        if type_key is not None and item.get("typed", True):
            try:
                from reccmp.cvdump.cvinfo import CvdumpTypeKey
                tk = CvdumpTypeKey(type_key)
                t = self.types.get(tk)
                if t.size and self.types.get_format_string(tk):
                    item["size"] = t.size
                    return [(sc.offset, sc.size, sc.name or "", sc.is_pointer, sc.format_char)
                            for sc in self.types.get_scalars_gapless(tk)], None
            except Exception as ex:  # pylint: disable=broad-except
                return self.raw_fields(size), f"type: {type(ex).__name__}"
        return self.raw_fields(size), None

    @staticmethod
    def raw_fields(size):
        out = []
        off = 0
        while off < size:
            if off % 4 == 0 and off + 4 <= size:
                out.append((off, 4, "", None, "<I"))
                off += 4
            else:
                out.append((off, 1, "", None, "<B"))
                off += 1
        return out

    def compare_item(self, item):
        o, r = item["orig"], item["ours"]
        flds, err = self.fields(item)
        size = item["size"]
        ob = self.orig.read(o, size)
        rb = self.ours.read(r, size)
        if ob is None or rb is None:
            item["class"] = "error"
            item["error"] = "read failed (outside a section)"
            return item
        mismatches = []
        notes = collections.Counter()
        for off, n, name, ptr, fmt in flds:
            a, b = ob[off:off + n], rb[off:off + n]
            if n == 4:
                va, vb = struct.unpack("<I", a)[0], struct.unpack("<I", b)[0]
                # A typed pointer must point at corresponding things (equal bytes are a
                # coincidence of layout); any other word whose two differing values are both
                # addresses in their images is tried as a pointer too.
                if ptr and a == b and not self.orig.is_addr(va):
                    continue   # equal small values in a pointer field (a handle, a flag)
                if ptr or (a != b and self.orig.is_addr(va) and self.ours.is_addr(vb)):
                    why = self.ptr_equiv(va, vb)
                    if why is not None:
                        notes[why] += 1
                        continue
                    mismatches.append((off, name, self.describe(self.ImageId.ORIG, self.orig, va),
                                       self.describe(self.ImageId.RECOMP, self.ours, vb)))
                    continue
            if a == b:
                continue
            mismatches.append((off, name, self.value(fmt, a), self.value(fmt, b)))
        item["class"] = classify(ob, rb, mismatches, self.orig.initialised(o), self.ours.initialised(r))
        item["mismatches"] = mismatches
        item["notes"] = dict(notes)
        if err:
            item["type_error"] = err
        item["orig_nonzero"] = sum(1 for x in ob if x)
        return item

    @staticmethod
    def value(fmt, raw):
        try:
            if fmt and struct.calcsize("<" + fmt.lstrip("<")) == len(raw):
                v = struct.unpack("<" + fmt.lstrip("<"), raw)[0]
                if isinstance(v, float):
                    return repr(v)
                if isinstance(v, int) and len(raw) >= 2:
                    return f"{v} (0x{int.from_bytes(raw, 'little'):x})"
                return repr(v)
        except struct.error:
            pass
        return raw.hex()


# ----------------------------------------------------------------------------------- the run

def in_crt(chk, a):
    """An original address in the CRT's (or the C++ library's) part of .rdata or initialised
    .data, outside the game ranges."""
    sec = chk.orig.section(a)
    if sec == ".rdata":
        return not ORIG_RDATA_GAME[0] <= a < ORIG_RDATA_GAME[1]
    if sec == ".data" and chk.orig.initialised(a):
        return not ORIG_DATA_GAME[0] <= a < ORIG_DATA_GAME[1]
    return False


def section_flags(chk, item):
    so, sr = chk.orig.section(item["orig"]), chk.ours.section(item["ours"])
    if so == ".rdata" and sr == ".data":
        return f"const (original .rdata, ours .data{'' if chk.ours.initialised(item['ours']) else '/.bss'})"
    if sr == ".rdata" and so == ".data":
        return "const (ours .rdata, original writable .data)"
    return None


def build_items(chk):
    ET = chk.ET
    items = []
    seen = set()
    for m in chk.compare.get_variables():
        it = {"name": m.name, "orig": m.orig_addr, "ours": m.recomp_addr,
              "size": m.any_size(), "data_type": m.get("data_type"), "source": "marker"}
        if m.recomp_addr in chk.overrides:
            it["orig"] = chk.overrides[m.recomp_addr]
            it["source"] = f"marker 0x{m.orig_addr:x} overridden by code"
            it.setdefault("flags", []).append(f"pairing (marker says 0x{m.orig_addr:x}, code 0x{it['orig']:x})")
        items.append(it)
        seen.add(m.recomp_addr)
    for m in chk.db.get_matches_by_type(ET.VTABLE):
        items.append({"name": m.name, "orig": m.orig_addr, "ours": m.recomp_addr,
                      "size": m.get("recomp_size") or 0, "data_type": None, "source": "vtable"})
        seen.add(m.recomp_addr)
    for start, base in sorted(chk.derived.items()):
        if start in seen:
            continue
        e = chk.our_syms[start]
        kind = e.entity_type.name.lower() if e.entity_type is not None else "data"
        items.append({"name": e.name or e.get("symbol") or f"0x{start:x}", "orig": base, "ours": start,
                      "size": e.get("recomp_size") or 0, "data_type": e.get("data_type"),
                      "source": f"code ({kind}, {sum(chk.derived_votes[start].values())} refs)"})
    # Matched strings and floats: reccmp pairs them by content; compare for completeness.
    for t in (ET.STRING, ET.WIDECHAR, ET.FLOAT):
        for m in chk.db.get_matches_by_type(t):
            if m.recomp_addr in seen:
                continue
            items.append({"name": m.name, "orig": m.orig_addr, "ours": m.recomp_addr,
                          "size": m.get("recomp_size") or m.get("orig_size") or 0, "data_type": None,
                          "source": t.name.lower(), "typed": False})
            seen.add(m.recomp_addr)
    return [x for x in items if x["size"] > 0]


def orig_extents(chk, items):
    """Next known original item after each item: reccmp's original entities and our pairs."""
    starts = set(i["orig"] for i in items)
    for e in chk.db.all(chk.ImageId.ORIG):
        if e.entity_type not in (chk.ET.LABEL,) and e.orig_addr is not None:
            starts.add(e.orig_addr)
    starts = sorted(starts)
    for it in items:
        k = bisect.bisect_right(starts, it["orig"])
        nxt = starts[k] if k < len(starts) else None
        sec_end = None
        for name, s, e, p in chk.orig.sections:
            if s <= it["orig"] < e:
                sec_end = e
        nxt = min(x for x in (nxt, sec_end) if x is not None)
        it["orig_next"] = nxt
        end = it["orig"] + it["size"]
        if it["source"] in ("string", "widechar", "float"):
            continue
        if end > nxt:
            it.setdefault("flags", []).append(f"overlap (runs {end - nxt} bytes past the next original item at 0x{nxt:x})")
        elif end < nxt and chk.orig.initialised(end):
            tail = chk.orig.read(end, min(nxt - end, 0x10000)) or b""
            nz = sum(1 for x in tail if x)
            if nz:
                it.setdefault("flags", []).append(f"tail ({nz} nonzero original bytes in the {nxt - end} after ours, up to 0x{nxt:x})")
                it["tail_nonzero"] = nz


def load_trace(path):
    called = set()
    if not path or not Path(path).exists():
        return None
    for line in open(path):
        p = line.split()
        if len(p) >= 2 and p[0].isdigit():
            if int(p[0]) > 0:
                called.add(int(p[1], 16))
    return called


def fmt_item(it):
    s = f"0x{it['orig']:x} {it['name'][:70]} (ours 0x{it['ours']:x}, {it['size']} bytes, {it['source']})"
    extra = list(it.get("flags", []))
    if it.get("type_error"):
        extra.append(it["type_error"])
    if it.get("startup") is not None:
        extra.append(f"start-up #{it['startup']}")
    if it.get("touched"):
        extra.append("called in smoke")
    if extra:
        s += "  [" + "; ".join(extra) + "]"
    return s


def write_report(chk, all_items, path, order, path_funcs, called, coverage, uncovered, inits, runs):
    items = [i for i in all_items if not i.get("crt")]
    crt = [i for i in all_items if i.get("crt")]
    classes = collections.Counter(i["class"] for i in items)
    flags = collections.Counter(f.split(" ")[0] for i in items for f in i.get("flags", []))
    src = collections.Counter(i["source"].split(" ")[0] for i in items)
    L = []
    L.append("tools/datacheck.py: our globals' initial data against the original's")
    L.append(f"items compared: {len(items)} ({', '.join(f'{k} {v}' for k, v in sorted(src.items()))}), "
             f"plus {len(crt)} in the CRT's data (listed last)")
    L.append("classes: " + ", ".join(f"{k} {classes[k]}" for k in ("same", "same, bss", "missing-init", "extra-init", "differs", "error")))
    L.append("flags: " + ", ".join(f"{k} {v}" for k, v in sorted(flags.items())))
    L.append("")
    L.append("Coverage of the original's game data (bytes inside a compared item):")
    for name, (tot, cov, nz, nzcov) in coverage.items():
        L.append(f"  {name}: {cov}/{tot} bytes ({100 * cov / max(tot, 1):.1f}%), nonzero {nzcov}/{nz} ({100 * nzcov / max(nz, 1):.1f}%)")
    L.append("")
    bad = [i for i in items if i["class"] not in ("same", "same, bss")]
    stop = order.get(path_funcs[-1]) if path_funcs else None
    L.append(f"Start-up: {' -> '.join(chk.func_names.get(f, hex(f)) for f in path_funcs) or '(no path found)'}")
    L.append(f"  the walk (static initialisers, then WinMain; depth first in call order) visits {stop} functions "
             f"before {CRASH_FUNCTION} and {len(order)} in all. Items not \"same\" (or tail-flagged) they "
             f"reference, in first-reference order (#n: the walk's index; the line ==== marks {CRASH_FUNCTION}):")
    pre = [i for i in items if i.get("startup") is not None and (i in bad or i.get("tail_nonzero"))]
    marked = False
    for it in sorted(pre, key=lambda i: i["startup"]):
        if stop is not None and not marked and it["startup"] > stop:
            L.append(f"  ==== {CRASH_FUNCTION} (#{stop})")
            marked = True
        L.append(f"  {it['class']:12} {fmt_item(it)}  first by {it.get('startup_by', '?')}")
        for off, name, a, b in it.get("mismatches", [])[:6]:
            L.append(f"      +0x{off:x} {name}: original {a} | ours {b}")
        if len(it.get("mismatches", [])) > 6:
            L.append(f"      ... {len(it['mismatches']) - 6} more fields differ")
    L.append("")
    n_missing = sum(1 for o, r in inits if r is None)
    n_extra = sum(1 for o, r in inits if o is None)
    L.append(f"== dynamic initialisers (.CRT$XCU, run before WinMain): original {sum(1 for o, _ in inits if o)}, "
             f"ours {sum(1 for _, r in inits if r)}; {n_missing} original ones with no counterpart, {n_extra} of ours with none")
    def init_text(e):
        return f"0x{e[0]:x} calls {', '.join(e[1][:4]) or '-'}; data {', '.join(e[2][:4]) or '-'}"
    for o, r in inits:
        L.append(f"  original {init_text(o) if o else '(none)'}")
        L.append(f"      ours {init_text(r) if r else '(none)'}")
    L.append("")
    for cls in ("missing-init", "extra-init", "differs", "error"):
        group = [i for i in items if i["class"] == cls]
        L.append(f"== {cls}: {len(group)}")
        for it in sorted(group, key=lambda i: i["orig"]):
            L.append("  " + fmt_item(it))
            if it.get("error"):
                L.append(f"      {it['error']}")
            mm = it.get("mismatches", [])
            for off, name, a, b in mm[:12]:
                L.append(f"      +0x{off:x} {name}: original {a} | ours {b}")
            if len(mm) > 12:
                L.append(f"      ... {len(mm) - 12} more fields differ")
        L.append("")
    for flag in ("const", "overlap", "tail"):
        group = [i for i in items if any(f.startswith(flag) for f in i.get("flags", []))]
        L.append(f"== flag {flag}: {len(group)}")
        for it in sorted(group, key=lambda i: i["orig"]):
            L.append(f"  {it['class']:12} " + fmt_item(it))
        L.append("")
    L.append(f"== markers whose code references disagree: {len(chk.marker_conflicts)}")
    for e, counter in chk.marker_conflicts:
        top = ", ".join(f"0x{b:x}x{n}" for b, n in counter.most_common(4))
        L.append(f"  0x{e.orig_addr:x} {e.name} (ours 0x{e.recomp_addr:x}): references imply {top}")
    L.append("")
    L.append(f"== largest runs of nonzero original game data no compared item covers (of {len(runs)} runs, "
             f"{sum(e - s for s, e in runs)} bytes): run, size, the known item before it")
    for s0, e0 in sorted(runs, key=lambda x: x[0] - x[1])[:120]:
        L.append(f"  0x{s0:x}-0x{e0:x} {e0 - s0:6} bytes  after {chk.name_at(chk.ImageId.ORIG, s0 - 1)}")
    L.append("")
    L.append(f"== original data read by matched functions that no compared item covers: {len(uncovered)} addresses")
    for a, n in uncovered[:400]:
        L.append(f"  0x{a:x} {chk.orig.section(a)} read {n}x")
    if len(uncovered) > 400:
        L.append(f"  ... {len(uncovered) - 400} more")
    L.append("")
    crtc = collections.Counter(i["class"] for i in crt)
    L.append(f"== CRT and C++ library items (outside the game ranges): {len(crt)}: " +
             ", ".join(f"{k} {v}" for k, v in sorted(crtc.items())))
    for it in sorted(crt, key=lambda i: i["orig"]):
        if it["class"] not in ("same", "same, bss"):
            L.append(f"  {it['class']:12} " + fmt_item(it))
            for off, name, a, b in it.get("mismatches", [])[:4]:
                L.append(f"      +0x{off:x} {name}: original {a} | ours {b}")
    L.append("")
    same = [i for i in items if i["class"] in ("same", "same, bss")]
    L.append(f"== same: {len(same)} (pointer fields settled by: " +
             ", ".join(f"{k} {v}" for k, v in sorted(collections.Counter(
                 k for i in same for k, n in i.get("notes", {}).items() for _ in range(n)).items())) + ")")
    for it in sorted(same, key=lambda i: i["orig"]):
        if it["source"] in ("string", "widechar", "float"):
            continue
        L.append(f"  {it['class']:9} " + fmt_item(it))
    Path(path).parent.mkdir(parents=True, exist_ok=True)
    Path(path).write_text("\n".join(L) + "\n")
    return classes


def c_string(raw):
    """A C string literal for bytes (no NUL): printable ASCII as is, the rest as octal escapes
    (octal, unlike \\x, cannot swallow a following hex digit)."""
    out = []
    for b in raw:
        c = chr(b)
        if c in "\\\"":
            out.append("\\" + c)
        elif c == "\n":
            out.append("\\n")
        elif c == "\r":
            out.append("\\r")
        elif c == "\t":
            out.append("\\t")
        elif 0x20 <= b < 0x7f:
            out.append(c)
        else:
            out.append("\\%03o" % b)
    return '"' + "".join(out) + '"'


def c_float(raw):
    """The shortest decimal literal that reads back as these 4 bytes."""
    v = struct.unpack("<f", raw)[0]
    if v != v or v in (float("inf"), float("-inf")):
        return f"/* 0x{int.from_bytes(raw, 'little'):08x} */ 0"
    for digits in range(1, 18):
        text = f"{v:.{digits}g}"
        if struct.pack("<f", float(text)) == raw:
            break
    if "e" not in text and "." not in text:
        text += ".0"
    return text + "f"


def emit(chk, item):
    """C initialiser text for one paired item from the original's bytes, with our PDB type's
    fields: strings as literals, pointers to paired symbols by name, the rest as numbers."""
    flds, _ = chk.fields(item)
    size = item["size"]
    ob = chk.orig.read(item["orig"], size)
    vals = []
    chars = all(n == 1 for _, n, _, _, _ in flds) and len(flds) > 1
    if chars:
        body = ob.rstrip(b"\0")
        return c_string(body) + (f"  /* {size} bytes */" if len(body) < size else "")
    for off, n, name, ptr, fmt in flds:
        if name == "(padding)":
            continue
        raw = ob[off:off + n]
        v = int.from_bytes(raw, "little")
        if n == 4 and (ptr or (v and chk.orig.is_addr(v) and ptr is None)):
            if v == 0:
                text = "0"
            else:
                text = None
                e = chk.db.get(chk.ImageId.ORIG, v)
                if e is not None and e.recomp_addr is not None and e.name and e.entity_type not in (chk.ET.STRING,):
                    text = e.name if e.entity_type == chk.ET.FUNCTION else f"&{e.name}"
                if text is None:
                    for start, base in chk.derived.items():
                        if base == v:
                            text = f"&{chk.our_syms[start].name}"
                            break
                if text is None and chk.orig.section(v) != ".text":
                    first = chk.orig.read(v, 1)
                    sv = chk.orig.cstring(v)
                    if sv is not None:
                        text = c_string(sv)
                    elif first == b"\0" and chk.orig.section(v) == ".rdata":
                        text = '""'
                if text is None:
                    text = f"/* original 0x{v:x}: {chk.name_at(chk.ImageId.ORIG, v)} */ 0"
        elif fmt and fmt.lstrip("<") == "f" and n == 4:
            text = c_float(raw)
        elif fmt and fmt.lstrip("<") == "d" and n == 8:
            text = repr(struct.unpack("<d", raw)[0])
        else:
            sv = int.from_bytes(raw, "little", signed=True)
            text = str(sv) if -4096 < sv < 65536 else f"0x{v:x}"
        vals.append((name, text))
    # one line per top-level array element ([i]...) or per field
    lines, cur, key = [], [], None
    for name, text in vals:
        k = name.split("]")[0] + "]" if name.startswith("[") else name
        if k != key and cur:
            lines.append(cur)
            cur = []
        key = k
        cur.append(text)
    if cur:
        lines.append(cur)
    if len(lines) == 1 and len(lines[0]) == 1:
        return lines[0][0]
    return "{\n" + "".join("    {" + ", ".join(l) + "},\n" if len(l) > 1 else "    " + l[0] + ",\n" for l in lines) + "}"


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--out", default="build/datacheck.txt")
    ap.add_argument("--json", default="build/datacheck.json")
    ap.add_argument("--trace", default=None, help="hook trace counts (tools/hook.py --trace)")
    ap.add_argument("--report", default="build/report.json", help="reccmp's JSON report (which functions are exact)")
    ap.add_argument("--emit", default=None, metavar="NAMES",
                    help="comma-separated names or original addresses: print a C initialiser for each "
                         "from the original's bytes (our PDB type's fields) instead of the report")
    args = ap.parse_args()
    out = Path(args.out).resolve()
    jout = Path(args.json).resolve()
    trace = Path(args.trace).resolve() if args.trace else None

    scores = None
    if Path(args.report).exists():
        scores = {int(e["address"], 16): e.get("matching", 0.0) for e in json.load(open(args.report))["data"]}
    chk = Checker(load_compare())
    chk.derive(scores)
    chk.our_graph()
    items = build_items(chk)
    if args.emit:
        for want in args.emit.split(","):
            want = want.strip()
            hit = [i for i in items if i["name"] == want or (want.startswith("0x") and i["orig"] == int(want, 16))]
            for it in hit:
                print(f"// {it['name']}: original 0x{it['orig']:x}, ours 0x{it['ours']:x}, {it['size']} bytes")
                print(emit(chk, it))
            if not hit:
                print(f"// {want}: no paired item")
        return
    for it in items:
        chk.compare_item(it)
        f = section_flags(chk, it)
        if f:
            it.setdefault("flags", []).append(f)
    orig_extents(chk, items)
    for it in items:
        it["crt"] = in_crt(chk, it["orig"])

    # start-up order and smoke-run touch
    order, path_funcs = chk.startup_order()
    called = load_trace(trace)
    orig_of_func = {}
    for f in chk.db.get_functions():
        orig_of_func[f.recomp_addr] = f.orig_addr
    for it in items:
        refs = chk.our_refs.get(it["ours"], set())
        pre = [(order[f], f) for f in refs if f in order]
        if pre:
            idx, f = min(pre)
            it["startup"] = idx
            it["startup_by"] = chk.func_names.get(f, hex(f))
        if called is not None:
            it["touched"] = any(orig_of_func.get(f) in called for f in refs)

    # coverage
    covered = [(i["orig"], i["orig"] + i["size"]) for i in items]
    coverage = {}
    runs_all = []
    for name, (s, e) in (("original .rdata (game)", ORIG_RDATA_GAME), ("original .data, initialised (game)", ORIG_DATA_GAME)):
        data = chk.orig.read(s, e - s)
        nzr = []
        run = None
        for k, b in enumerate(data):
            if b and run is None:
                run = k
            elif not b and run is not None:
                nzr.append((s + run, s + k))
                run = None
        if run is not None:
            nzr.append((s + run, e))
        tot = e - s
        runs_all.extend(uncovered_runs(nzr, covered))
        cov = covered_bytes([(s, e)], covered)
        nz = sum(b - a for a, b in nzr)
        nzcov = covered_bytes(nzr, covered)
        coverage[name] = (tot, cov, nz, nzcov)
    merged = interval_union(covered)
    starts = [a for a, _ in merged]

    def is_covered(a):
        k = bisect.bisect_right(starts, a) - 1
        return k >= 0 and a < merged[k][1]
    uncovered = sorted(((a, n) for a, n in chk.orig_refs.items() if not is_covered(a)), key=lambda x: x[0])

    inits = chk.initialisers()
    classes = write_report(chk, items, out, order, path_funcs, called, coverage, uncovered, inits, runs_all)
    js = []
    for it in items:
        j = {k: v for k, v in it.items() if k not in ("data_type", "typed")}
        j["orig"] = f"0x{it['orig']:x}"
        j["ours"] = f"0x{it['ours']:x}"
        js.append(j)
    jout.parent.mkdir(parents=True, exist_ok=True)
    jout.write_text(json.dumps({"coverage": coverage, "startup_path": [chk.func_names.get(f) for f in path_funcs],
                                "items": js}, indent=1))
    print(f"{len(items)} items: " + ", ".join(f"{k} {v}" for k, v in sorted(classes.items())) + f"; report {out}")
    for name, (tot, cov, nz, nzcov) in coverage.items():
        print(f"  {name}: {100 * cov / max(tot, 1):.1f}% of bytes, {100 * nzcov / max(nz, 1):.1f}% of nonzero bytes covered")


if __name__ == "__main__":
    main()
