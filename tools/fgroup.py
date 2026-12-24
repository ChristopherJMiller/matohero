#!/usr/bin/env python3
"""Compare how the original and our build group each float sum (x87 code), per function.

  tools/fgroup.py 0x5aae60 [0x4a3ca0 ...] [--all] [--fresh] [--cache DIR] [--min-ops 2]
  tools/fgroup.py --batch ADDRS.txt [--detail OUT.txt] [--fresh]     one summary line per function
  tools/fgroup.py ... --products                                     judge float products, not sums
  tools/fgroup.py ... --rounding                                     also judge where each side rounds (below)
  tools/fgroup.py --selftest                                         (tools/fgroup_test.py)

MSVC 7.1 picks a float sum's grouping itself (docs/matching.md, Floating point), so the source's
brackets don't say which terms were joined first. This reads it from the code. One reccmp load
(its Python API, run in a job slot) gives, for every address asked, both builds' whole instruction
streams and their alignment; they are cached in build/scratch/fg/ADDR.json (reloaded when older
than build/Bionicle.exe, or with --fresh). Each side's x87 stack is simulated over the whole
function and an expression tree is built per `fstp`/`fst` store (and per `fcom*` compare): `fld` pushes a leaf,
`fmul`/`fadd`/`fsub`/`fdiv` (memory, st(N), `p` and `r` forms) join nodes, `fld st(N)` copies
whatever that slot held, a reload of a stored value resolves to the stored tree, the first x87
use after a call is the call's result (`Name()#k`). Trees are normalised (`+` and `*` children
sorted) and printed in infix, the older operand first, so `(a + b) + c` means a and b were
joined first.

Every sum with at least --min-ops add/sub nodes gets a verdict, by the first rule that applies:

  unchanged   every instruction that feeds it lies in a stretch reccmp aligned as equal, and the
              same instructions feed our sum: SAME by construction.
  operands    each leaf has a name that does not depend on the frame or on register choice (below),
              and a sum on the other side has the same names: SAME or DIFFERENT by the two trees
              over those names. Printed `text` when the operand text agrees too (what the old tool
              paired) and `mapped` when it does not (what it left unpaired).
  text only   failing that, the old rule alone: the same operand text on both sides, a stack
              operand being the same frame slot (the same offset from the return address, or from
              the aligned esp).
  UNKNOWN     neither: printed as `unpaired`, with the leaf or the reason that stopped it, and what
              the old tool's shape rule (stack operands relative to the sum's lowest one) would say
              of it. That is a hint, not a verdict: the rule pairs any two sums with one stack
              operand each, and misreads scalars laid out in another order.

Operand names. Each side's integer code is evaluated symbolically, forward, taking the first
iteration of a loop and merging at forward joins: a register holds `entry register`, `constant`,
`argument`, `value stored at address`, `result of the k-th call to F`, or a sum of those. So
`[ebx+4]` after `lea ebx, [esi+0x20]` is the operand `[esi+0x24]`, `[edx+ecx]` after
`sub edx, ecx` is the operand `[edx]` of before, and `[eax+4]` under two different eax is two
operands. esp is followed through pushes, pops, `sub/add esp` and
callee-popped arguments (the callee's `ret N`, read from the binary; a call whose callee is
unknown is solved from the jumps and returns around it), so a stack operand is a frame slot.

Operand correspondence. A local's slot depends on the frame, so the original's slots are mapped
to ours, from evidence that is not the sums:
  call      the k-th call to the same function (or `rep movs/stos`) whose other arguments agree:
            the address of a local pushed, or in ecx, on both sides is the same local;
  store     the one slot on each side that receives the same named value (`mov [slot], reg`, or an
            x87 store of the same tree);
  aligned   a non-x87 instruction pair that reccmp's diff aligned as equal and that addresses a
            slot at the same place, unless its other operands are known to differ;
  replaced  the same for a pair in a replaced block whose lines differ only in registers and stack
            offsets, and only when the two slots are equally far from a slot already mapped (such
            lines are paired by their shape, which alone would also pair a reordered copy).
Arguments (above the return address) are the same on both sides. A slot between two mapped slots
that are equally far apart on both sides maps by its offset. One above a mapped slot without that
maps by its offset only within 0x40 bytes of it (`offset` in the output: it assumes the same
object). Evidence that conflicts within a rule maps nothing; a lower rule never overrides a higher
one. A leaf whose slot is not mapped, or whose pointer the code does not determine (a
flag-dependent value, a join of other values than on the other side), makes the sum UNKNOWN.
Leaves are never renamed to make two trees equal.

--products. The same pairing rules, applied to products. MSVC 7.1 flattens an unparenthesised chain of
`*` and `/` and refolds it in x87 rank order (computed value first, then memory operands by rank), so
`prev * a * b * c` may be multiplied as ((prev * c) * b) * a; a parenthesised subexpression, `(prev * a)
* b` or `a * (b * c)`, is a unit and keeps its grouping (docs/matching.md, Round 33). The trees already
carry the grouping; `*` children are sorted (a commuted pair is the same) but not regrouped. Every
maximal tree of `*` and `/` nodes (joined to each other, not through a sum) with at least two of them (three or more factors) is judged on its own,
inside whatever sum, store or call argument it feeds. A factor that is itself a sum is part of the tree, so
a regrouped sum inside a product shows as DIFFERENT too (run without --products to see it as a sum).
Unpaired products (UNKNOWN) are printed as for sums. Default output is unchanged without the flag.

Output per address: `ADDR: N sums paired, S SAME, D DIFFERENT, a+b unpaired, x+y unparsed`
(paired = judged by any rule, unpaired = UNKNOWN, original + ours), a breakdown by rule (`weak` =
how many of the verdicts rest on `text only` or on an `offset` mapping), then the
DIFFERENT sums with both groupings (and the instruction address of the original's store), the
SAME ones with --all, and the unpaired ones. The source line is the last `(file.cpp:N)` reccmp
printed before the store, so it can be one statement early.

--rounding. The game's x87 runs at single precision on the main thread (D3D sets it), but a thread that
did not create the device (the loader, the sound workers) keeps Windows' 53-bit default, so there a value
kept on the x87 stack and the same value stored to a float slot and reloaded are not the same number. With
the flag, a value stored by `fst`/`fstp` to a dword or qword stack slot and reloaded (`fld`, or a memory
operand of `fadd`/`fmul`/..., or a copy through an integer register) gets a rounding node `round32(x)` or
`round64(x)` at the reload; a value stored by `fist`/`fistp` and read back by `fild` gets `roundint(x)`. A
leaf (a float loaded from memory, a constant `fld1`/`fld dword [pool]`) is exact and is never wrapped; a
value kept on the stack (`fst` then use of the stack copy, `fld st(n)`) is not rounded. The grouping rules
above judge the tree with the nodes taken out, so verdicts are the ones without the flag. Then every pair
judged SAME (except `unchanged`, whose feeding instructions are the same on both sides) is compared with the
nodes in, the operands named as for the pairing (a root's own rounding is the final store's, the same on both
sides, and is ignored; a compare's operands are not roots). A pair that differs is reported as
`ROUNDING-DIFFERENT`, with both trees, and the rounding nodes found on one side only with the address of the
store and of the reload; the headline gains `, N ROUNDING-DIFFERENT`. Works with --products and --min-ops.
Only pairs that get a verdict are compared, so a sum of one add needs --min-ops 1. Default output is
unchanged without the flag. What it cannot see: a value stored to a member, a global or a pointer target and
read back (only stack slots read back as their tree), a float passed to or returned by a call (the call's result
is a fresh leaf), a spill that the other side keeps in a different place from the one the operands name, an
fist/fild pair joined across branches (fist values are tracked on the straight line only), and a store that
is a whole different shape (a pair that is DIFFERENT is not looked at).

Limits:
  - the x87 stack is followed straight through (`jcc` keeps it, `jmp`/`ret` clear it);
  - only a stack slot's stored sum is carried into its reload (a slot stored on two paths keeps the
    sum only if both stored the same one). A sum stored to a member or a global and read back is a
    plain operand, so a sum the old tool counted through such a reload can now be below --min-ops;
  - a store or compare that needs a value this does not model is `unparsed` and skipped;
  - a sum that reloads a DIFFERENT sum is DIFFERENT too: fix the earliest first;
  - objects' sizes are not known (the PDB's locals are not read), hence the offset rules, and a
    local whose address went to a call is taken as changed for 0x40 bytes, or up to the next
    local whose address was taken;
  - names take a loop's first iteration; operands that differ only later are not told apart;
  - an operand's name is where it is read from, not when: a member read before a store to it on one
    side and after it on the other is the same operand here;
  - a compare with its two sides exchanged (`a cmp b` against `b cmp a`) is DIFFERENT, though no
    sum is regrouped (tools/nanarm.py judges compares: where NaN goes at the branch that follows);
  - sums with the same operands are paired in order (first the pair whose stores reccmp aligned),
    so a function with an extra copy of a sum can pair the wrong two."""
import argparse
import collections
import difflib
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

import softgpu  # noqa: E402  software rendering only, for every program this tool starts
softgpu.apply()

ROOT = Path(__file__).resolve().parent.parent
sys.setrecursionlimit(20000)
ARITH = re.compile(r"^f(i?)(add|sub|subr|mul|div|divr)(p?)$")
UNARY = {"fchs": "neg", "fabs": "abs", "fsqrt": "sqrt", "fsin": "sin", "fcos": "cos", "frndint": "rnd",
         "f2xm1": "2xm1"}
BINPOP = {"fpatan": "atan2", "fyl2x": "yl2x"}                    # st1 = f(st1, st0), pop
BINKEEP = {"fprem": "rem", "fprem1": "rem1", "fscale": "scale"}  # st0 = f(st0, st1)
CONSTS = {"fld1": "1.0", "fldz": "0.0", "fldpi": "pi", "fldl2e": "l2e", "fldln2": "ln2", "fldlg2": "lg2",
          "fldl2t": "l2t"}
IGNORED = {"fnstsw", "fstsw", "fnstcw", "fstcw", "fldcw", "fwait", "wait", "fnclex", "fninit", "ffree", "fnop"}
OPS = {"add": "+", "sub": "-", "mul": "*", "div": "/"}
REGS = ("eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi")
SUBREG = {"ax": "eax", "al": "eax", "ah": "eax", "cx": "ecx", "cl": "ecx", "ch": "ecx", "dx": "edx", "dl": "edx",
          "dh": "edx", "bx": "ebx", "bl": "ebx", "bh": "ebx", "si": "esi", "di": "edi", "bp": "ebp", "sp": "esp"}
NOWRITE = {"cmp", "test", "push", "call", "jmp", "nop", "bt", "ret", "retn"}
OVERWRITE = {"movzx", "movsx", "bsf", "bsr"}  # the destination's old value plays no part
FLAGDEP = re.compile(r"^(sbb|adc|set[a-z]+|cmov[a-z]+|rcl|rcr|lahf)$")
STRING = re.compile(r"^(?:(repn?[ez]?) )?(movs|stos|cmps|scas|lods)([bwd])$")
NEAR = 0x40  # the reach of an offset from a mapped slot, and of a call into a local


class Unparsed(Exception):
    pass


class Leaf(str):
    """A tree leaf. Its text is the operand as printed; name is its value (see Names); fa is the
    frame slot (root, offset) when the operand is a stack slot; at is the instruction that read it."""
    __slots__ = ("name", "fa", "at")

    def __new__(cls, text, name=None, fa=None, at=None):
        s = str.__new__(cls, text)
        s.name, s.fa, s.at = name, fa, at
        return s


class Rec(tuple):
    """(kind, target, tree, source line), plus idx (the store or compare instruction), addr (its
    address), ins (every instruction that fed the tree) and why (what left it UNKNOWN)."""
    def __new__(cls, kind, target, tree, src, idx=None, ins=frozenset(), addr=None):
        r = tuple.__new__(cls, (kind, target, tree, src))
        r.idx, r.ins, r.addr, r.why, r.names = idx, ins, addr, "", {}
        return r

    tree = property(lambda r: r[2])


class Pair(tuple):
    """(orig record, our record, same, orig index), plus how: the rule that judged it."""
    def __new__(cls, a, b, same, how):
        p = tuple.__new__(cls, (a, b, same, a.idx))
        p.how = how
        return p


class RNode(tuple):
    """--rounding: a rounding point in a tree, ("round32", x) / ("round64", x) for a value stored to a
    float / double slot and reloaded, ("roundint", x) for one stored by fist and reloaded by fild
    (leaf: the fild's own leaf, which is what the grouping tree keeps). st, rl: the addresses of the
    store and of the reload. Equal when kind and child are: the addresses are for the report."""
    def __new__(cls, kind, child, st=None, rl=None, leaf=None):
        r = tuple.__new__(cls, (kind, child))
        r.st, r.rl, r.leaf = st, rl, leaf
        return r


ORIG = {}  # id(stripped tree) -> (stripped tree, the tree with its rounding nodes), for --rounding


def strip(t):
    """t without its rounding nodes (the grouping tree every rule judges); the tree with them stays
    reachable through ORIG. Trees without a rounding node come back as they are."""
    if isinstance(t, str):
        return t
    if isinstance(t, RNode):
        out = t.leaf if t[0] == "roundint" else strip(t[1])
        # a copy: the same subtree may be used raw elsewhere, where it has no rounding node above it
        out = Leaf(out, out.name, out.fa, out.at) if isinstance(out, Leaf) else \
            out if id(out) in ORIG else tuple(out)
    else:
        kids = [strip(c) for c in t[1:]]
        if all(a is b for a, b in zip(kids, t[1:])):
            return t
        out = (t[0],) + tuple(kids)
    ORIG[id(out)] = (out, t)
    return out


def rtree(t):
    return ORIG[id(t)][1] if id(t) in ORIG else t


def rnodes(t):
    if isinstance(t, str):
        return []
    return ([t] if isinstance(t, RNode) else []) + [x for c in t[1:] for x in rnodes(c)]


# A tree is a leaf (str) or (op, left, right) / (op, child).
def render(t, top=True):
    if isinstance(t, str):
        return str(t)
    if len(t) == 2:
        return f"{t[0]}({render(t[1])})"
    s = f"{render(t[1], False)} {t[0]} {render(t[2], False)}"
    return s if top else f"({s})"


def canon(t, key=str):
    if isinstance(t, str):
        return key(t)
    kids = [canon(c, key) for c in t[1:]]
    if t[0] in "+*":
        kids.sort()
    return "(" + t[0] + " " + " ".join(kids) + ")"


def leaves(t):
    if isinstance(t, str):
        return [t]
    return [x for c in t[1:] for x in leaves(c)]


def signed(t, key=str, neg=False):
    """The tree's leaves as sorted (key, sign): the sign flips under `neg` and on the right of a `-`.
    Regrouping a sum keeps every term's sign, so this tells `a + b` and `a - b` apart when sums are
    paired, without looking at the grouping."""
    if isinstance(t, str):
        return [(key(t), neg)]
    if len(t) == 2:
        return signed(t[1], key, neg != (t[0] == "neg"))
    return sorted(signed(t[1], key, neg) + signed(t[2], key, neg != (t[0] == "-")))


def count_ops(t, ops="+-"):
    if isinstance(t, str):
        return 0
    return (t[0] in ops) + sum(count_ops(c, ops) for c in t[1:])


def mem(op):
    """Normalised memory operand text, or None for a register operand."""
    if "[" not in op:
        return None
    s = re.sub(r"\s+", "", re.sub(r"\b(?:[dqt]?word|byte) ptr\s*", "", op).replace(" (DATA)", ""))
    m = re.fullmatch(r"\[(e[a-z]{2})\+(e[a-z]{2})((?![a-z_]).*)\]", s)  # [ebx+ecx] == [ecx+ebx]
    return "[%s+%s%s]" % (*sorted(m.groups()[:2]), m.group(3)) if m else s


def split_ins(text):
    """(mnemonic, [operands]); a rep prefix stays with the mnemonic."""
    parts = text.split(None, 1)
    mn, rest = parts[0], parts[1] if len(parts) > 1 else ""
    if mn in ("rep", "repe", "repne", "repz", "repnz", "lock") and rest:
        p = rest.split(None, 1)
        mn, rest = (mn + " " + p[0] if mn != "lock" else p[0]), p[1] if len(p) > 1 else ""
    if not rest:
        return mn, []
    if mn in ("call", "push") or mn.startswith("j"):
        return mn, [rest.strip()]
    ops, depth, cur, quote = [], 0, "", False
    for ch in rest:
        if ch == '"':
            quote = not quote
        elif not quote and ch in "[(":
            depth += 1
        elif not quote and ch in "])":
            depth -= 1
        if ch == "," and depth == 0 and not quote:
            ops.append(cur.strip())
            cur = ""
        else:
            cur += ch
    ops.append(cur.strip())
    return mn, ops


def stn(op):
    m = re.fullmatch(r"st\((\d)\)|st", op)
    return None if not m else int(m.group(1) or 0)


MEMRE = re.compile(r"^(?:([a-z]+) ptr )?(?:([a-z]s):)?\[(.*)\]$")
TERM = re.compile(r"(eax|ecx|edx|ebx|esp|ebp|esi|edi)(?:\*(\d))?(?: ([+-]) |$)")
_mem_memo = {}


def parse_mem(op):
    """(size, segment, base, index, scale, displacement, symbol) of a memory operand, or None."""
    if op in _mem_memo:
        return _mem_memo[op]
    m = MEMRE.match(op)
    out = None
    if m:
        size, seg, rest = m.groups()
        base = index = sym = None
        scale, disp, sign = 1, 0, "+"
        while rest:
            t = TERM.match(rest)
            if not t:
                break
            reg, sc, sign = t.group(1), t.group(2), t.group(3) or "+"
            if (sc and int(sc) != 1) or base is not None:
                if index is not None:
                    sym = (sym or "") + "?" + reg
                else:
                    index, scale = reg, int(sc or 1)
            else:
                base = reg
            rest = rest[t.end():]
        if rest:
            if re.fullmatch(r"0x[0-9a-f]+|\d+", rest):
                disp = int(rest, 0) * (-1 if sign == "-" else 1)
            else:
                sym = (sym or "") + ("-" if sign == "-" else "") + rest
        out = (size, seg, base, index, scale, disp, sym)
    _mem_memo[op] = out
    return out


def imm(op):
    try:
        return int(op, 0)
    except ValueError:
        return None


class Names:
    """Hash-consed value structures, shared by the two sides, so equal structures have equal ids.
    A value is (sym, off): sym is None (a constant) or the id of a structure, a tuple (tag, ...):
      ('in', reg)         a register at entry           ('arg', off)      an argument's value
      ('fp', side, root)  a stack frame of one side     ('g', text)       a global or symbol
      ('M', value)        what is stored at an address  ('add', ids)      a sum of syms
      ('ret', key, k, r)  register r after the k-th call to key
      ('phi', values, k)  a forward join                ('opq', ...)      not determined
      ('ft', side, i)     the bits of the float stored by instruction i
      anything else: the result of that operation on the values in it."""
    def __init__(self):
        self.ids, self.tab = {}, []

    def __call__(self, struct):
        i = self.ids.get(struct)
        if i is None:
            i = self.ids[struct] = len(self.tab)
            self.tab.append(struct)
        return i

    def tag(self, v):
        return None if v is None or v[0] is None else self.tab[v[0]][0]

    def vsum(self, a, b):
        if a[0] is None:
            return (b[0], a[1] + b[1])
        if b[0] is None:
            return (a[0], a[1] + b[1])
        ids = []
        for s in (a[0], b[0]):
            ids += self.tab[s][1] if self.tab[s][0] == "add" else (s,)
        for s in list(ids):  # x + (-x): `sub edx, edi` ... `[edx + edi]`
            t = self.tab[s]
            if t[0] == "neg" and s in ids and t[1][0] in ids:
                ids.remove(s)
                ids.remove(t[1][0])
        if len(ids) < 2:
            return (ids[0] if ids else None, a[1] + b[1])
        return (self(("add", tuple(sorted(ids)))), a[1] + b[1])

    def neg(self, v):
        """-v, as a value vsum can cancel against v."""
        if v[0] is None:
            return (None, -v[1])
        t = self.tab[v[0]]
        if t[0] == "neg":
            return (t[1][0], -v[1])
        if t[0] == "add":
            out = (None, -v[1])
            for x in t[1]:
                out = self.vsum(out, self.neg((x, 0)))
            return out
        return (self(("neg", (v[0], 0))), -v[1])

    @staticmethod
    def order(v):
        return (-1 if v[0] is None else v[0], v[1])

    def frame(self, v):
        """(root, off) when value v is the address of a frame slot."""
        return (self.tab[v[0]][2], v[1]) if self.tag(v) == "fp" else None

    @staticmethod
    def is_value(x):
        return (isinstance(x, tuple) and len(x) == 2 and isinstance(x[1], int) and not isinstance(x[1], bool)
                and (x[0] is None or (isinstance(x[0], int) and not isinstance(x[0], bool))))

    # Rewriting a value with fn(fp structure, offset) -> value or None applied to each frame address in
    # it. None when an address does not map or the value holds something undetermined. memo: id -> id.
    def walk_value(self, v, fn, memo):
        if v[0] is None:
            return v
        s = self.tab[v[0]]
        if s[0] == "fp":
            return fn(s, v[1])
        if s[0] == "add":
            fps = [x for x in s[1] if self.tab[x][0] == "fp"]
            if len(fps) > 1:
                return None
            if fps:  # a frame address plus an index: the constant part names the slot
                out = fn(self.tab[fps[0]], v[1])
                for x in s[1]:
                    if out is not None and x != fps[0]:
                        y = self.walk(x, fn, memo)
                        out = None if y is None else self.vsum(out, (y, 0))
                return out
        sid = self.walk(v[0], fn, memo)
        return None if sid is None else (sid, v[1])

    def walk(self, sid, fn, memo):
        if sid in memo:
            return memo[sid]
        s = self.tab[sid]
        if s[0] in ("opq", "fp", "ft"):  # undetermined, a frame base whose offset is lost, a float's bits
            out = None
        elif s[0] == "add":
            ids = [self.walk(x, fn, memo) for x in s[1]]
            out = None if None in ids else self(("add", tuple(sorted(ids))))
        else:
            new = [self.walk_any(e, fn, memo) for e in s[1:]]
            if None in new:
                out = None
            elif s[0] == "phi":  # its values are kept sorted
                out = self(("phi", tuple(sorted(new[0][0], key=self.order)), new[1][0]))
            else:
                out = self((s[0],) + tuple(e[0] for e in new))
        memo[sid] = out
        return out

    def walk_any(self, e, fn, memo):
        """An element of a structure, rewritten and boxed as (e,); None on failure."""
        if self.is_value(e):
            v = self.walk_value(e, fn, memo)
            return None if v is None else (v,)
        if isinstance(e, tuple):
            out = [self.walk_any(x, fn, memo) for x in e]
            return None if None in out else (tuple(x[0] for x in out),)
        return (e,)


class Side:
    """One build's instructions, evaluated. ins: [(address, text, source line)]; pops: {index of a
    call: bytes its callee pops}, None for "every call is cdecl" (the selftests)."""
    def __init__(self, tag, ins, pops, names, ftol=False, rnd=False):
        self.tag, self.N, self.ftol, self.rnd = tag, names, ftol, rnd  # ftol: also record what an ftol call converts (--products)
        self.ins = list(ins)
        self.fist = {}
        self.pops = None if pops is None else {int(k): v for k, v in pops.items()}
        self.parse()
        self.prepass()
        self.run()

    def parse(self):
        self.n = len(self.ins)
        self.parsed = []
        for a, t, _ in self.ins:
            if a is None or t.startswith(("start + ", "Jump table", "Data table")) or re.fullmatch(r"0x[0-9a-f]+", t):
                self.parsed.append((None, []))
            else:
                self.parsed.append(split_ins(t))
        self.find_targets()

    def reach_end(self):
        """The index after the last instruction reachable from the entry, with the tables that follow it."""
        seen, todo = set(), [0]
        while todo:
            i = todo.pop()
            if i in seen or i >= self.n or self.parsed[i][0] is None:
                continue
            seen.add(i)
            mn, ops = self.parsed[i]
            if mn in ("ret", "retn"):
                continue
            if mn.startswith("j"):
                if i in self.target:
                    todo.append(self.target[i])
                elif mn == "jmp" and ops and ("[" in ops[0] or ops[0] in REGS):
                    if not self.table:
                        return self.n  # a switch whose table was not found: keep everything
                    todo += list(self.table)
                if mn == "jmp":
                    continue
            todo.append(i + 1)
        end = max(seen, default=-1) + 1
        while end < self.n and self.parsed[end][0] is None:
            end += 1
        return end

    def popped(self, i):
        return 0 if self.pops is None else self.pops.get(i)

    # ---- control flow
    def find_targets(self):
        addr2idx = {a: i for i, (a, _, _) in enumerate(self.ins) if a is not None and self.parsed[i][0]}
        start = self.ins[0][0] if self.ins else None
        self.target, self.table = {}, set()
        for i, (mn, ops) in enumerate(self.parsed):
            a, t, _ = self.ins[i]
            if mn is None:
                m = re.fullmatch(r"start \+ 0x([0-9a-f]+)", t)
                if m and start is not None and start + int(m.group(1), 16) in addr2idx:
                    self.table.add(addr2idx[start + int(m.group(1), 16)])
                continue
            if mn.startswith("j") and ops:
                d = imm(ops[0])
                if d is None or a is None:
                    continue
                nxt = self.ins[i + 1][0] if i + 1 < self.n and self.parsed[i + 1][0] else None
                cands = [nxt + d] if nxt is not None else [a + 2 + d, a + 5 + d, a + 6 + d]
                hit = [addr2idx[c] for c in cands if c in addr2idx]
                if hit:
                    self.target[i] = hit[0]
        self.direct = set(self.target.values())

    def prepass(self):
        """self.esp[i]: esp before instruction i as (root, off). Root 'F0' is esp at entry (the return
        address); another root is a frame whose distance to F0 is not known: after `and esp`, an
        alloca, or a call whose callee is unknown and that no jump or return ties back."""
        par = {}

        def find(b):
            d = 0
            while b in par:
                b, x = par[b]
                d += x
            return b, d

        def union(x, y):  # x and y are the same esp
            (bx, dx), (by, dy) = find(x[0]), find(y[0])
            if bx == by:
                return
            if bx == "F0" or (by != "F0" and bx < by):
                bx, dx, by, dy, x, y = by, dy, bx, dx, y, x
            par[bx] = (by, dy + y[1] - dx - x[1])  # bx + dx + x.off == by + dy + y.off

        count = [0]

        def new(kind):
            count[0] += 1
            return ("%s%05d" % (kind, count[0]), 0)

        cur, ebp, live, pend = ("F0", 0), None, True, collections.defaultdict(list)
        esp0 = []
        for i, (mn, ops) in enumerate(self.parsed):
            preds = pend.pop(i, [])
            if live:
                preds.insert(0, (cur, ebp))
            if preds:
                cur, ebp = preds[0]
                for p in preds[1:]:
                    union(cur, p[0])
                    ebp = ebp or p[1]
            elif i in self.direct or i in self.table:
                cur = new("L")
            live = True
            esp0.append(cur)
            if mn is None:
                continue
            o0 = ops[0] if ops else ""
            if mn in ("push", "pushfd"):
                cur = (cur[0], cur[1] - 4)
            elif mn in ("pop", "popfd"):
                cur = (cur[0], cur[1] + 4)
                if o0 == "ebp":
                    ebp = None
            elif mn in ("sub", "add") and o0 == "esp":
                k = imm(ops[1])
                cur = new("V") if k is None else (cur[0], cur[1] + (k if mn == "add" else -k))
            elif mn == "and" and o0 == "esp":
                cur = new("A")
            elif mn == "mov" and o0 == "ebp" and ops[1] == "esp":
                ebp = cur
            elif mn == "mov" and o0 == "esp":
                cur = ebp if ops[1] == "ebp" and ebp else new("V")
            elif mn == "leave":
                cur = (ebp[0], ebp[1] + 4) if ebp else new("V")
                ebp = None
            elif mn == "lea" and o0 == "esp":
                m = parse_mem(ops[1])
                if m and m[2] == "ebp" and not m[3] and not m[6] and ebp:
                    cur = (ebp[0], ebp[1] + m[5])
                elif m and m[2] == "esp" and not m[3] and not m[6]:
                    cur = (cur[0], cur[1] + m[5])
                else:
                    cur = new("V")
            elif mn == "call":
                p = self.popped(i)
                if re.search(r"chkstk|alloca_probe|_prolog|_epilog", o0):
                    cur, ebp = new("V"), None
                elif p is None:
                    cur = new("U")
                else:
                    cur = (cur[0], cur[1] + p)
            elif mn in ("ret", "retn"):
                union(cur, ("F0", 0))
                live = False
            elif mn.startswith("j"):
                t = self.target.get(i)
                if t is None:
                    if mn == "jmp" and ("[" in o0 or o0 in REGS):  # a switch: its cases start from here
                        for c in self.table:
                            if c > i:
                                pend[c].append((cur, ebp))
                            else:
                                union(cur, esp0[c])
                    elif mn == "jmp" and imm(o0) is None:
                        union(cur, ("F0", 0))  # a tail call
                elif t > i:
                    pend[t].append((cur, ebp))
                else:
                    union(cur, esp0[t])
                if mn == "jmp":
                    live = False
        roots = {}
        self.esp = []
        for b, off in esp0:
            r, d = find(b)
            if r != "F0" and r not in roots:  # named by kind and order of appearance
                roots[r] = "%s%d" % (r[0], sum(1 for x in roots.values() if x[0] == r[0]) + 1)
            self.esp.append((roots.get(r, r), off + d))

    # ---- values
    def espval(self, i):
        return (self.N(("fp", self.tag, self.esp[i][0])), self.esp[i][1])

    def opq(self, i, what):
        return (self.N(("opq", self.tag, i, what)), 0)

    def regval(self, r, i):
        return self.espval(i) if r == "esp" else self.reg[r]

    def addr(self, m, i):
        size, seg, base, index, scale, disp, sym = m
        N = self.N
        v = (None, disp)
        if sym:
            v = N.vsum(v, (N(("g", sym)), 0))
        if seg and seg != "es":
            v = N.vsum(v, (N(("g", seg + ":")), 0))
        if base:
            v = N.vsum(v, self.regval(base, i))
        if index:
            iv = self.regval(index, i)
            v = N.vsum(v, iv if scale == 1 else (N(("mul", iv, scale)), 0))
        return v

    @staticmethod
    def is_arg(fa):
        return fa is not None and fa[0] == "F0" and fa[1] >= 0

    def stored(self, a, size=None):
        """The value at address a: an argument by its position, anything else by its address."""
        fa = self.N.frame(a)
        if self.is_arg(fa) and size in (None, "dword"):
            return (self.N(("arg", fa[1])), 0)
        return (self.N(("M", a) if size in (None, "dword") else ("M", a, size)), 0)

    def val(self, op, i):
        """The value of a source operand."""
        if op in REGS:
            return self.regval(op, i)
        if op in SUBREG:
            return (self.N(("part", op, self.reg[SUBREG[op]])), 0)
        m = parse_mem(op)
        if m:
            a = self.addr(m, i)
            if m[0] in (None, "dword") and a in self.slot:
                return self.slot[a]
            if m[0] == "dword" and a in self.spill:  # the dword of a stored float: that store's value
                v = (self.N(("ft", self.tag, max(self.spill[a][1]))), 0)
                self.ftree[v] = self.spill[a]
                return v
            return self.stored(a, m[0])
        k = imm(op)
        return (None, k) if k is not None else (self.N(("g", op)), 0)

    def setreg(self, r, v, i):
        p = SUBREG.get(r, r)
        if p not in REGS or p == "esp":
            return
        self.reg[p] = v if p == r else (self.N(("set", r, self.reg[p], v)), 0)
        self.regdef[p] = i

    def forget(self, a, size=4):
        """size bytes were written at address a: what was tracked there is gone."""
        self.spill.pop(a, None)
        self.slot.pop(a, None)
        self.fist.pop(a, None)
        fa = self.N.frame(a)
        if fa is None or size == 4:
            return
        for d in (self.spill, self.slot):
            for k in [k for k in d if (f := self.N.frame(k)) and f[0] == fa[0] and fa[1] <= f[1] < fa[1] + size]:
                del d[k]

    def expose(self, v):
        """The address v of a local went to a call, which may have written the object there: the
        integer values tracked in it are dropped (x87 stores are kept, as a reload of a temporary must
        resolve). Its extent is not known: NEAR bytes, or up to the next local whose address was taken."""
        fa = self.N.frame(v)
        if fa is None or self.is_arg(fa):
            return
        top = min([o for r, o in self.taken if r == fa[0] and o > fa[1]] + [fa[1] + NEAR])
        for k in [k for k in self.slot if (f := self.N.frame(k)) and f[0] == fa[0] and fa[1] <= f[1] < top]:
            del self.slot[k]

    # ---- joins
    def join(self, i):
        preds = self.pend.pop(i, [])
        stacks = self.pendst.pop(i, [])
        if self.ftol and (not self.live or not self.st) and stacks and stacks[0] and all(len(x) == len(stacks[0]) for x in stacks):
            # code reached only by jumps that agree on the x87 stack's depth: an entry the paths agree on is
            # kept, one they do not is a value the code does not name (a leaf no other leaf pairs with)
            self.st[:] = [stacks[0][k] if all(canon(x[k][0]) == canon(stacks[0][k][0]) for x in stacks) else
                          (Leaf("<join %d>" % k, (self.N(("xphi", self.tag, i, k)), 0), None, i), frozenset([i]))
                          for k in range(len(stacks[0]))]
        if self.live:
            preds.append((self.reg, self.slot, self.spill))
        self.live = True
        if not preds:
            return  # reached only by a backward jump: the state before it stands in (a first iteration)
        if len(preds) == 1:
            self.reg, self.slot, self.spill = preds[0]
            return
        N, made = self.N, {}

        def phi(vals):
            vt = tuple(sorted(set(vals), key=N.order))
            if len(vt) == 1:
                return vt[0]
            if vt not in made:
                made[vt] = (N(("phi", vt, self.nphi[vt])), 0)
            return made[vt]
        reg = {r: phi([p[0][r] for p in preds]) for r in preds[0][0]}
        slot = {k: phi([p[1][k] for p in preds]) for k in preds[0][1] if all(k in p[1] for p in preds)}
        for vt in made:
            self.nphi[vt] += 1
        first = preds[0][2]  # a stored tree survives a join only if every path stored the same one
        spill = {k: v for k, v in first.items() if all(k in p[2] and (p[2][k] is v or p[2][k][1] == v[1]) for p in preds)}
        self.reg, self.slot, self.spill = reg, slot, spill

    # ---- the x87 stack: entries are (tree, the instructions behind it)
    def get(self, k):
        st = self.st
        if k >= len(st):
            if not self.fret or k != len(st):
                raise Unparsed
            text, name, at = self.fret  # the value a call left in st0
            st.insert(0, (Leaf(text, name, None, at), frozenset([at])))
            self.fret = None
        return st[-1 - k]

    def pop(self):
        self.get(0)
        return self.st.pop()

    def fvalue(self, op, i):
        """The tree an x87 source operand reads."""
        if "[" not in op:
            t, s = self.get(stn(op))
            return t, s | {i}
        a = self.addr(parse_mem(op), i)
        if a in self.spill:
            t, s = self.spill[a]
            if isinstance(t, RNode) and t[0] != "roundint":  # --rounding: this is where the value is rounded
                t = RNode(t[0], t[1], t.st, self.ins[i][0])
            return t, s | {i}
        fa = self.N.frame(a)
        if fa and a in self.slot and self.N.tag(self.slot[a]) in ("M", "arg"):
            return Leaf(mem(op), self.slot[a], fa, i), frozenset([i])  # a float copied as a dword: named by its source
        return Leaf(mem(op), self.stored(a), fa, i), frozenset([i])

    def rounded(self, t, size, i):
        """--rounding: t as it is in memory after an x87 store of that size: float, double or (tbyte, which
        keeps all 64 bits) as it is. A leaf is already a float or a double read from memory."""
        kind = {"dword": "round32", "qword": "round64", None: "round32"}.get(size)
        if kind is None or isinstance(t, str):
            return t
        if isinstance(t, RNode) and (t[0] == "round32" or t[0] == kind):  # already rounded that coarsely
            return t
        return RNode(kind, t, self.ins[i][0])

    def record(self, kind, target, tree, src, i, ins):
        if "?" in "".join(leaves(tree)):
            self.bad += 1
        else:
            self.recs.append(Rec(kind, target, strip(tree) if self.rnd else tree, src, i, ins | {i}, self.ins[i][0]))

    def x87(self, i, mn, ops, src):
        st, N = self.st, self.N
        if self.ftol and mn.startswith("j"):  # --products: a forward jump hands its stack to the target (see join)
            t = self.target.get(i)
            if t is not None and t > i:
                self.pendst[t].append(list(st))
        if mn in ("jmp", "ret", "retn"):
            if mn != "jmp" and st and not isinstance(st[-1][0], str):
                # A float return value is left in st0: judge it like a store, or a sum in a `return`
                # (DynoTri::SqrDistance's, round 53) is never seen.
                t, s = st[-1]
                self.record("store", "return", t, src, i, s)
            st.clear()
            self.fret = None
        elif mn == "call":
            if "ftol" not in ops[0]:
                st.clear()
            elif st:
                if self.ftol and not isinstance(st[-1][0], str):  # (int)(expr): the conversion reads the tree
                    self.record("store", "(int)", st[-1][0], src, i, st[-1][1])
                st.pop()  # the helper takes st0 and leaves the rest
        elif mn == "fld" and stn(ops[0]) is not None:
            t, s = self.get(stn(ops[0]))
            st.append((t, s | {i}))
        elif mn == "fld":
            st.append(self.fvalue(ops[0], i))
        elif mn in CONSTS:
            st.append((Leaf(CONSTS[mn], (N(("k", CONSTS[mn])), 0), None, i), frozenset([i])))
        elif mn == "fild":
            a = self.addr(parse_mem(ops[0]), i)
            leaf = Leaf("int" + mem(ops[0]), (N(("int", self.stored(a))), 0), None, i)
            if self.rnd and a in self.fist:  # rounded to an integer by the fist, read back here
                leaf = RNode("roundint", self.fist[a][0], self.fist[a][1], self.ins[i][0], leaf)
            st.append((leaf, frozenset([i])))
        elif mn == "fxch":
            n = stn(ops[0]) if ops else 1
            (ta, sa), (tb, sb) = self.get(n), self.get(0)
            st[-1], st[-1 - n] = (ta, sa | {i}), (tb, sb | {i})
        elif mn in ("fst", "fstp"):
            t, s = self.get(0)
            if "[" not in ops[0]:
                st[-1 - stn(ops[0])] = (t, s | {i})
            else:
                a = self.addr(parse_mem(ops[0]), i)
                if not isinstance(t, str):
                    self.record("store", mem(ops[0]), t, src, i, s)
                self.forget(a)
                fa = N.frame(a)
                if fa:  # only a stack slot reads back as the tree: a member or a global is a new operand
                    self.spill[a] = (self.rounded(t, parse_mem(ops[0])[0], i) if self.rnd else t, s | {i})
                if fa and not self.is_arg(fa):
                    self.fstores.append((fa, strip(t) if self.rnd else t))
            if mn == "fstp":
                self.pop()
        elif mn in ("fist", "fistp"):
            t, _ = self.get(0)
            a = self.addr(parse_mem(ops[0]), i)
            self.forget(a)
            if self.rnd and not isinstance(t, str):
                self.fist[a] = (t, self.ins[i][0])
            if mn == "fistp":
                self.pop()
        elif mn == "ftst":  # st0 against zero (tools/nanarm.py reads the branch that follows)
            a, sa = self.get(0)
            self.record("cmp", "cmp", ("cmp", a, Leaf("0.0", (N(("k", "0.0")), 0), None, i)), src, i, sa)
        elif re.fullmatch(r"f(u?comi?|icom)(p{0,2})", mn):
            a, sa = self.get(0)
            b, sb = self.fvalue(ops[-1], i) if ops else self.get(1)  # `fcomi st, st(1)`: the last operand
            for _ in range(len(mn) - len(mn.rstrip("p"))):
                self.pop()
            if mn.startswith("fi"):
                b = ("int", b)
            self.record("cmp", "cmp", ("cmp", a, b), src, i, sa | sb)
        elif mn in UNARY:
            t, s = self.get(0)
            st[-1] = ((UNARY[mn], t), s | {i})
        elif mn in BINPOP:
            (t0, s0), (t1, s1) = self.get(0), self.get(1)
            st.pop()
            st[-1] = ((BINPOP[mn], t1, t0), s0 | s1 | {i})
        elif mn in BINKEEP:
            (t0, s0), (t1, s1) = self.get(0), self.get(1)
            st[-1] = ((BINKEEP[mn], t0, t1), s0 | s1 | {i})
        elif ARITH.match(mn):
            _, base, p = ARITH.match(mn).groups()
            rev = base in ("subr", "divr")
            base = base[:3] if rev else base
            if len(ops) == 2:
                di, other = stn(ops[0]), ops[1]
            elif ops and p and "[" not in ops[0]:
                di, other = stn(ops[0]), "st"
            elif ops:
                di, other = 0, ops[0]
            else:
                di, other = 1, "st"
            d, sd = self.get(di)
            s_, ss = self.fvalue(other, i)
            if mn.startswith("fi"):
                s_ = ("int", s_)
            st[-1 - di] = ((OPS[base], s_, d) if rev else (OPS[base], d, s_), sd | ss | {i})
            if p:
                self.pop()
        elif mn in IGNORED:
            if mn in ("fnstcw", "fstcw") and ops:
                self.forget(self.addr(parse_mem(ops[0]), i))
        elif mn.startswith("f"):
            raise Unparsed

    # ---- integer code
    def call(self, i, ops):
        N, o0 = self.N, ops[0]
        if "[" in o0 or o0 in REGS:
            key = o0 if "(IMPORT)" in o0 else ("ind", self.val(o0, i))
            text = "call" + (mem(o0) or "[" + o0 + "]")
        else:
            key = o0
            text = re.sub(r"\s*\((?:FUNCTION|IMPORT|LABEL|DATA)\)$", "", o0)
            text = re.sub(r"\(.*\)$", "", text) or text
        k = self.ncall[key]
        self.ncall[key] += 1
        root, off = self.esp[i]
        fpid = N(("fp", self.tag, root))
        p = self.popped(i)
        args = []
        for j in range(p // 4 if p else 12):  # callee-popped: all of them; else what was pushed since the last call
            a = (fpid, off + 4 * j)
            if a in self.slot and (p or self.slotgen.get(a, -1) > self.lastcall):
                args.append(self.slot[a])
            elif p:
                args.append(None)
            else:
                break
        ecx = self.reg["ecx"] if self.regdef["ecx"] > max(self.lastpush, self.lastcall) else None  # set last: `this`
        self.calls.append(dict(i=i, key=key, k=k, args=args, ecx=ecx))
        for v in args + [ecx]:
            if v is not None:
                self.expose(v)
        if "ftol" not in o0:
            self.fret = ("%s()#%d" % (text, k + 1), (N(("fret", key, k)), 0), i)
        for r in ("eax", "ecx", "edx"):
            self.setreg(r, (N(("ret", key, k, r)), 0), i)
        if re.search(r"_prolog|_epilog", o0):
            self.setreg("ebp", self.opq(i, "ebp"), i)
        self.lastcall = i

    def string_op(self, i, mn):
        N = self.N
        rep, op, w = STRING.match(mn).groups()
        width = {"b": 1, "w": 2, "d": 4}[w]
        esi, edi, ecx, eax = (self.reg[r] for r in ("esi", "edi", "ecx", "eax"))
        writes = op in ("movs", "stos")
        if rep:
            self.calls.append(dict(i=i, key=mn, k=self.ncall[mn], ecx=None,
                                   args=[edi, esi if op != "stos" else eax, ecx]))
            self.ncall[mn] += 1
            if writes:
                self.forget(edi, ecx[1] * width if ecx[0] is None and 0 < ecx[1] < 0x1000 else 0x1000)
            if op in ("movs", "cmps", "lods"):
                self.setreg("esi", (N(("str", mn, "esi", esi, ecx)), 0), i)
            if op != "lods":
                self.setreg("edi", (N(("str", mn, "edi", edi, ecx)), 0), i)
            self.setreg("ecx", (None, 0) if rep == "rep" else self.opq(i, "ecx"), i)
            return
        if writes:
            self.forget(edi)
            if width == 4 and N.frame(edi):
                if op == "movs" and esi in self.spill:
                    self.spill[edi] = self.spill[esi]
                else:
                    self.slot[edi] = self.slot.get(esi, self.stored(esi)) if op == "movs" else eax
                    self.slotgen[edi] = i
        if op in ("movs", "cmps", "lods"):
            self.setreg("esi", (esi[0], esi[1] + width), i)
        if op != "lods":
            self.setreg("edi", (edi[0], edi[1] + width), i)

    def integer(self, i, mn, ops):
        N = self.N
        o0 = ops[0] if ops else ""
        o1 = ops[1] if len(ops) > 1 else ""
        if not mn.startswith(("f", "j")) and mn not in ("call", "ret", "retn"):
            for op in ops:  # for Mapping: what this instruction's operands are, before it runs
                if op in REGS:
                    self.vals[i, op] = self.regval(op, i)
                elif parse_mem(op):
                    self.addrs[i, op] = self.addr(parse_mem(op), i)
        if mn == "call":
            return self.call(i, ops)
        if STRING.match(mn) and (not ops or "xmm" not in o0):
            return self.string_op(i, mn)
        if mn == "cdq":
            return self.setreg("edx", (N(("cdq", self.reg["eax"])), 0), i)
        if mn == "push":
            a = (N(("fp", self.tag, self.esp[i][0])), self.esp[i][1] - 4)
            self.forget(a)
            if "[" not in o0 or (parse_mem(o0) or ("",))[0] in (None, "dword"):
                self.slot[a] = self.val(o0, i)
                self.slotgen[a] = i
            self.lastpush = i
            return None
        if mn == "pop":
            a = self.espval(i)
            return self.setreg(o0, self.slot.get(a, self.stored(a)), i)
        if mn in ("fnstsw", "fstsw") and o0 == "ax":
            return self.setreg("eax", self.opq(i, "sw"), i)
        if not ops or mn.startswith(("j", "f")) or mn in ("ret", "retn", "nop", "leave"):
            return None
        if mn in ("mul", "imul", "div", "idiv") and len(ops) == 1:
            v = (self.reg["eax"], self.reg["edx"], self.val(o0, i))
            self.setreg("eax", (N((mn + ".a",) + v), 0), i)
            return self.setreg("edx", (N((mn + ".d",) + v), 0), i)
        m0 = parse_mem(o0)
        if m0:  # a memory destination
            if mn in NOWRITE:
                return None
            a = self.addr(m0, i)
            self.forget(a, {"qword": 8, "xmmword": 16}.get(m0[0], 4))
            if mn == "mov" and m0[0] == "dword" and N.frame(a) and "[" not in o1:
                v = self.val(o1, i)
                self.slot[a] = v
                self.slotgen[a] = i
                if v in self.ftree:  # a float temporary copied as a dword keeps its tree
                    self.spill[a] = self.ftree[v]
                    if not self.is_arg(N.frame(a)):
                        self.fstores.append((N.frame(a), strip(self.ftree[v][0]) if self.rnd else self.ftree[v][0]))
                elif not self.is_arg(N.frame(a)):
                    self.istores.append((N.frame(a), v))
            return None
        if SUBREG.get(o0, o0) not in REGS or o0 == "esp" or mn in NOWRITE:
            return None
        if mn == "mov":
            self.setreg(o0, self.val(o1, i), i)
        elif mn == "lea":
            v = self.addr(parse_mem(o1), i)
            if N.frame(v):
                self.taken.add(N.frame(v))
            self.setreg(o0, v, i)
        elif mn in ("xor", "sub") and o0 == o1 and o0 in REGS:
            self.setreg(o0, (None, 0), i)
        elif o0 in REGS and (mn, imm(o1)) in (("or", 0xFFFFFFFF), ("or", -1), ("and", 0)):
            self.setreg(o0, (None, -1 if mn == "or" else 0), i)
        elif o0 in REGS and self.reg[o0] in self.ftree and (mn, imm(o1)) in (("and", 0x7FFFFFFF), ("xor", 0x80000000)):
            tree, ins = self.ftree[self.reg[o0]]  # fabs, or a negation, done on the float's bits
            v = (N(("ft", self.tag, i)), 0)
            self.ftree[v] = (("abs" if mn == "and" else "neg", tree), set(ins) | {i})
            self.setreg(o0, v, i)
        elif mn in ("add", "sub") and o0 in REGS:
            a, b = self.reg[o0], self.val(o1, i)
            if b[0] is None:
                self.setreg(o0, (a[0], a[1] + (b[1] if mn == "add" else -b[1])), i)
            else:
                self.setreg(o0, N.vsum(a, b if mn == "add" else N.neg(b)), i)
        elif mn in ("inc", "dec") and o0 in REGS:
            self.setreg(o0, (self.reg[o0][0], self.reg[o0][1] + (1 if mn == "inc" else -1)), i)
        elif mn == "xchg" and o0 in REGS and o1 in REGS:
            a, b = self.regval(o0, i), self.regval(o1, i)
            self.setreg(o0, b, i)
            self.setreg(o1, a, i)
        elif FLAGDEP.match(mn):
            self.setreg(o0, self.opq(i, o0), i)
        else:
            srcs = tuple(self.val(o, i) for o in ops[1:])
            old = () if mn in OVERWRITE or len(ops) == 3 else (self.reg[SUBREG.get(o0, o0)],)
            self.setreg(o0, (N((mn,) + old + srcs), 0), i)
        return None

    def run(self):
        N = self.N
        self.reg = {r: (N(("in", r)), 0) for r in REGS if r != "esp"}
        self.regdef = {r: -1 for r in REGS}
        self.slot, self.slotgen, self.spill, self.ftree = {}, {}, {}, {}
        self.fist = {}
        self.taken, self.calls, self.istores, self.fstores = set(), [], [], []
        self.addrs, self.vals = {}, {}
        self.ncall, self.nphi = collections.Counter(), collections.Counter()
        self.lastcall = self.lastpush = -1
        self.pend, self.live = collections.defaultdict(list), True
        self.pendst = collections.defaultdict(list)
        self.st, self.fret, self.recs, self.bad = [], None, [], 0
        src = None
        for i, (mn, ops) in enumerate(self.parsed):
            self.join(i)
            if mn is None:
                continue
            src = self.ins[i][2] or src
            try:
                self.x87(i, mn, ops, src)
            except (Unparsed, IndexError, TypeError, AttributeError):
                self.st.clear()
                self.bad += 1
            self.integer(i, mn, ops)
            if mn.startswith("j"):
                t = self.target.get(i)
                if t is not None and t > i:
                    self.pend[t].append((dict(self.reg), dict(self.slot), dict(self.spill)))
                elif t is None and mn == "jmp" and ops and ("[" in ops[0] or ops[0] in REGS):
                    for c in self.table:
                        if c > i:
                            self.pend[c].append((dict(self.reg), dict(self.slot), dict(self.spill)))
                if mn == "jmp":
                    self.live = False
            elif mn in ("ret", "retn"):
                self.live = False


# ---------------------------------------------------------------- the two sides together
def mask(text):
    """An instruction with its registers and stack offsets blanked: what a replaced line may differ in."""
    t = re.sub(r"\b(e[abcd]x|e[sd]i|ebp)\b", "R", text)
    t = re.sub(r"\[esp( [+-] (?:0x[0-9a-f]+|\d+))?\]", "[S]", t)
    return re.sub(r"^(j[a-z]+) -?(0x)?[0-9a-f]+$", r"\1 T", t)


def align(codes, so, sn):
    """({orig index: our index} for lines aligned as equal, the same for the lines of a replaced block
    that agree once masked)."""
    eq, rep = {}, {}
    for tag, i1, i2, j1, j2 in codes:
        if tag == "equal":
            for k in range(i2 - i1):
                eq[i1 + k] = j1 + k
        elif tag == "replace":
            a = [mask(so.ins[i][1]) for i in range(i1, i2)]
            b = [mask(sn.ins[j][1]) for j in range(j1, j2)]
            for t, x1, x2, y1, _ in difflib.SequenceMatcher(None, a, b, autojunk=False).get_opcodes():
                if t == "equal":
                    for k in range(x2 - x1):
                        rep[i1 + x1 + k] = j1 + y1 + k
    return eq, rep


class Mapping:
    """The original's frame slots mapped to ours and back, from the evidence the docstring lists."""
    def __init__(self, so, sn, eq, rep):
        self.N = so.N
        self.fwd, self.back, self.how = {}, {}, {}
        self.blocked = (set(), set())
        self.free_memo, self.memo, self.weak = {}, ({}, {}), set()
        for tier, cands in (("call", self.from_calls(so, sn, eq)), ("store", self.from_stores(so, sn)),
                            ("aligned", self.from_aligned(so, sn, eq)), ("replaced", self.from_aligned(so, sn, rep))):
            cands = {(a, b) for a, b in cands if not Side.is_arg(a) and not Side.is_arg(b)
                     and a not in self.blocked[0] and b not in self.blocked[1]
                     and self.fwd.get(a, b) == b and self.back.get(b, a) == a}
            if tier == "replaced":  # the weakest evidence: only where it agrees with a mapped neighbour
                cands = {(a, b) for a, b in cands if self.beside(a, b)}
            fo, bo = collections.defaultdict(set), collections.defaultdict(set)
            for a, b in cands:
                fo[a].add(b)
                bo[b].add(a)
            for a, b in sorted(cands):
                if len(fo[a]) > 1 or len(bo[b]) > 1:
                    self.blocked[0].add(a)
                    self.blocked[1].add(b)
                elif a not in self.fwd:
                    self.fwd[a], self.back[b], self.how[a] = b, a, tier

    def beside(self, a, b):
        """True when slot a of the original is as far from its nearest mapped neighbour (below or above,
        or the return address) as b is from that neighbour's slot on our side."""
        same = [o for r, o in self.fwd if r == a[0]]
        near = [(o, self.fwd[a[0], o]) for o in (max((o for o in same if o < a[1]), default=None),
                                                  min((o for o in same if o > a[1]), default=None)) if o is not None]
        if a[0] == "F0" and not any(o > a[1] for o in same):
            near.append((0, ("F0", 0)))
        return any(q[0] == b[0] and q[1] - b[1] == o - a[1] for o, q in near)

    def free(self, v):
        """True when value v involves no frame and nothing undetermined: comparable across the sides."""
        return v[0] is None or self.N.walk(v[0], lambda s, off: None, self.free_memo) is not None

    def from_calls(self, so, sn, eq):
        N, out = self.N, []
        byn = {(c["key"], c["k"]): c for c in sn.calls}
        ati = {c["i"]: c for c in sn.calls}
        for co in so.calls:
            key = co["key"]
            cn = byn.get((key, co["k"])) if so.ncall[key] == sn.ncall[key] else ati.get(eq.get(co["i"]))
            if cn is None or cn["key"] != key:
                continue
            ev, bad = [], False
            vals = list(zip(co["args"], cn["args"]))
            if co["ecx"] is not None and cn["ecx"] is not None:
                vals.append((co["ecx"], cn["ecx"]))
            for vo, vn in vals:
                if vo is None or vn is None:
                    continue
                fo, fn = N.frame(vo), N.frame(vn)
                if fo and fn:
                    ev.append((fo, fn))
                elif fo or fn or (self.free(vo) and self.free(vn) and vo != vn):
                    bad = True
            if not bad:
                out += ev
        return out

    def from_stores(self, so, sn):
        def named(side):
            d = collections.defaultdict(set)
            for fa, v in side.istores:
                if v[0] is not None and self.free(v):
                    d["v", v].add(fa)
            for fa, t in side.fstores:
                if isinstance(t, str) and self.N.tag(t.name) == "k":
                    continue
                if all(self.free(x.name) for x in leaves(t)):
                    d[("v", t.name) if isinstance(t, str) else ("t", canon(t, lambda x: repr(x.name)))].add(fa)
            return d
        do, dn = named(so), named(sn)
        return [(min(do[k]), min(dn[k])) for k in do if k in dn and len(do[k]) == 1 and len(dn[k]) == 1]

    def from_aligned(self, so, sn, pairs):
        N, out = self.N, []
        for i, j in pairs.items():
            (mo, oo), (mn_, on) = so.parsed[i], sn.parsed[j]
            if mo is None or mo != mn_ or len(oo) != len(on) or mo.startswith(("f", "j")) or mo in ("call", "ret"):
                continue
            ev, bad = [], False
            for k, (a, b) in enumerate(zip(oo, on)):
                if (i, a) in so.addrs and (j, b) in sn.addrs:
                    fo, fn = N.frame(so.addrs[i, a]), N.frame(sn.addrs[j, b])
                    if fo and fn:
                        ev.append((fo, fn))
                    elif fo or fn:
                        bad = True
                elif a in REGS and b in REGS and (k > 0 or mo in NOWRITE):
                    vo, vn = so.vals[i, a], sn.vals[j, b]
                    if self.free(vo) and self.free(vn) and vo != vn:
                        bad = True
            if not bad:
                out += ev
        return out

    def slot(self, fa, d=0):
        """Frame slot fa of the original (d=1: of ours) on the other side, or None."""
        if Side.is_arg(fa):
            return fa
        fwd, back = (self.fwd, self.back) if d == 0 else (self.back, self.fwd)
        if fa in fwd:
            return fwd[fa]
        if fa in self.blocked[d]:
            return None
        same = [o for r, o in fwd if r == fa[0]]
        lo = max((o for o in same if o < fa[1]), default=None)
        hi = min((o for o in same if o > fa[1]), default=None)
        if lo is None or any(r == fa[0] and lo < o and (hi is None or o < hi) for r, o in self.blocked[d]):
            return None
        plo = fwd[fa[0], lo]
        out = (plo[0], plo[1] + fa[1] - lo)
        if hi is None and fa[0] == "F0":
            hi, phi = 0, ("F0", 0)  # the return address
        else:
            phi = fwd.get((fa[0], hi))
        between = [o for r, o in list(back) + list(self.blocked[1 - d]) if r == out[0] and o > plo[1]]
        if hi is not None and phi[0] == plo[0] and phi[1] - plo[1] == hi - lo and not any(o < phi[1] for o in between):
            return out  # between two mapped slots as far apart on both sides
        if fa[1] - lo >= NEAR or any(o <= out[1] for o in between):
            return None
        self.weak.add((d, fa))
        return out

    def name(self, v, d=0):
        """Value v of the original (d=1: of ours) in the other side's terms; None if not determined."""
        N, other = self.N, "no"[d]

        def fn(s, off):
            fa = self.slot((s[2], off), d)
            return None if fa is None else (N(("fp", other, fa[0])), fa[1])
        return None if v is None else N.walk_value(v, fn, self.memo[d])


def textkey(x):
    """The text rule's key for a leaf: the operand as printed, a stack operand as its frame slot. (The
    old tool shifted stack operands to the sum's lowest one, so that a moved struct still paired; that
    also paired three scalars laid out in another order, and any two sums with one stack operand.)"""
    return "[%s%+#x]" % x.fa if getattr(x, "fa", None) else str(x)


def product_chains(r):
    """The maximal trees of `*` and `/` nodes with at least two such nodes inside record r, as records
    of their own (.whole is true for the record's whole tree). A factor that is not a product is
    searched too, for chains inside it."""
    out = []

    def nodes(t):  # `*` and `/` nodes joined to t's root by `*` and `/` nodes alone
        if isinstance(t, str) or t[0] not in "*/":
            return 0
        return 1 + sum(nodes(k) for k in t[1:])

    def factors(t):  # the operands of a tree of * and / nodes: whatever is not one
        if not isinstance(t, str) and t[0] in "*/":
            return [f for k in t[1:] for f in factors(k)]
        return [t]

    def walk(t):
        if isinstance(t, str):
            return
        if nodes(t) >= 2:
            c = Rec(r[0], r[1], t, r[3], r.idx, r.ins, r.addr)
            c.whole = t is r.tree
            out.append(c)
            for f in factors(t):
                walk(f)
            return
        for k in t[1:]:
            walk(k)
    walk(r.tree)
    return out


def judge(orig, ours, codes=None, pops_o=None, pops_n=None, min_ops=2, keep=None, products=False, rounding=False):
    """orig, ours: [(address, text, source line)]; codes: difflib opcodes between the two texts
    (computed when None). Returns the result dict that analyze() documents. keep: which records to
    pair, in place of the --min-ops rule (tools/nanarm.py pairs the compares, whatever their size)."""
    keep = keep or (lambda r: count_ops(r.tree) >= min_ops)
    N = Names()
    so, sn = Side("o", orig, pops_o, N, products, rounding), Side("n", ours, pops_n, N, products, rounding)
    if codes is None:
        codes = difflib.SequenceMatcher(None, [x[1] for x in orig], [x[1] for x in ours], autojunk=False).get_opcodes()
    eq, rep = align(codes, so, sn)
    mp = Mapping(so, sn, eq, rep)
    if products:
        ro = [c for r in so.recs for c in product_chains(r)]
        rn = [c for r in sn.recs for c in product_chains(r)]
    else:
        ro = [r for r in so.recs if keep(r)]
        rn = [r for r in sn.recs if keep(r)]
    pairs, used = [], set()

    def take(a, b, same, how):
        used.update((id(a), id(b)))
        if b[3] and a[3] != b[3]:  # the original has no line numbers of its own: a paired sum takes ours
            a2 = Rec(a[0], a[1], a[2], b[3], a.idx, a.ins, a.addr)
            a2.why, a2.names = a.why, a.names
            a2.whole = getattr(a, "whole", True)
            a = a2
        pairs.append(Pair(a, b, same, how))

    byidx = {r.idx: r for r in rn if getattr(r, "whole", True)}
    for a in ro:  # unchanged: the same instructions, aligned as equal, feed both
        b = byidx.get(eq.get(a.idx)) if getattr(a, "whole", True) else None
        if b is not None and all(i in eq for i in a.ins) and {eq[i] for i in a.ins} == set(b.ins) \
                and canon(a.tree) == canon(b.tree):
            take(a, b, True, "unchanged")

    def namekey(r, d):
        names = {}
        for x in leaves(r.tree):
            nm = mp.name(x.name, d)
            if nm is None:
                r.why = "the code does not determine operand %s on the other side" % x
                return None
            names[id(x)] = repr(nm if d == 0 else x.name)
        r.names = names
        return tuple(signed(r.tree, lambda x: names[id(x)])), canon(r.tree, lambda x: names[id(x)])

    def textk(r, d):
        return tuple(signed(r.tree, textkey)), canon(r.tree, textkey)

    def how_named(a, b):
        weak = any((0, x.fa) in mp.weak for x in leaves(a.tree) if x.fa) or \
            any((1, x.fa) in mp.weak for x in leaves(b.tree) if x.fa)
        return ("text" if textk(a, 0)[0] == textk(b, 1)[0] else "mapped") + (" (offset)" if weak else "")

    for keyfn, how in ((namekey, how_named), (textk, lambda a, b: "text only")):
        ko, kn = collections.defaultdict(list), collections.defaultdict(list)
        for recs, d, out in ((ro, 0, ko), (rn, 1, kn)):
            for r in recs:
                k = None if id(r) in used else keyfn(r, d)
                if k is not None:
                    out[k[0]].append((r, k[1]))
        for k, la in ko.items():
            lb, rest = kn.get(k, []), []
            for a, ca in la:  # first the pair whose stores reccmp aligned, then in order
                j = eq.get(a.idx, rep.get(a.idx))
                hit = next((x for x in lb if x[0].idx == j), None)
                if hit:
                    del lb[next(n for n, x in enumerate(lb) if x is hit)]  # not remove(): equal records compare equal
                    take(a, hit[0], ca == hit[1], how(a, hit[0]))
                else:
                    rest.append((a, ca))
            for (a, ca), (b, cb) in zip(rest, lb):
                take(a, b, ca == cb, how(a, b))
    pairs.sort(key=lambda p: p[3])
    ua = [r for r in ro if id(r) not in used]
    ub = [r for r in rn if id(r) not in used]
    for r in ua + ub:
        r.why = r.why or "no sum on the other side has these operands"

    def shape(r):  # the old tool's key: stack operands relative to the sum's lowest
        low = min((x.fa[1] for x in leaves(r.tree) if x.fa), default=0)
        key = lambda x: "[L%+#x]" % (x.fa[1] - low) if x.fa else str(x)  # noqa: E731
        return tuple(signed(r.tree, key)), canon(r.tree, key)

    left = collections.defaultdict(list)
    for b in ub:
        left[shape(b)[0]].append(b)
    for a in ua:  # a hint, not a verdict: it would also pair any two sums with one stack operand each
        k, ca = shape(a)
        if left[k]:
            b = left[k].pop(0)
            a.why += "; by shape alone (stack operands relative to the sum's lowest) it is %s ours at %s" % (
                "the SAME as" if ca == shape(b)[1] else "DIFFERENT from", "line %d" % b.idx if b.addr is None else "%#x" % b.addr)
    res = dict(pairs=pairs, unpaired_orig=ua, unpaired_ours=ub, bad_orig=so.bad, bad_ours=sn.bad,
               total=(len(ro), len(rn)), sides=(so, sn), mapping=mp, align=(eq, rep))
    if rounding:
        res["rounding"] = rounding_diffs(pairs, mp)
    return res


def rounding_diffs(pairs, mp):
    """--rounding: for each pair whose grouping is SAME, compare the trees with their rounding nodes
    (a root's own rounding is the store's, the same on both sides). Returns [(pair, [orig-only nodes],
    [our-only nodes])], each node as (kind, store address, reload address, text of the value)."""
    def key(d, named):
        def k(x):
            if not named:
                return textkey(x)
            nm = mp.name(x.name, d)
            return "?" + textkey(x) if nm is None else repr(nm if d == 0 else x.name)
        return k

    def root(t):
        while isinstance(t, RNode) and t[0] != "roundint":
            t = t[1]
        return t

    out = []
    for p in pairs:
        a, b, same, _ = p
        if not same or p.how == "unchanged":  # unchanged: the same instructions feed both, rounding included
            continue
        named = not p.how.startswith("text only")
        ka, kb = key(0, named), key(1, named)
        ta, tb = root(rtree(a.tree)), root(rtree(b.tree))
        if canon(ta, ka) == canon(tb, kb):
            continue
        na = [(canon(n, ka), n) for n in rnodes(ta)]
        nb = [(canon(n, kb), n) for n in rnodes(tb)]
        ca, cb = collections.Counter(c for c, _ in na), collections.Counter(c for c, _ in nb)
        lo, ln = [], []
        for lst, ns, other in ((lo, na, cb), (ln, nb, ca)):
            left = collections.Counter(other)
            for c, n in ns:
                if left[c] > 0:
                    left[c] -= 1
                else:
                    lst.append((n[0], n.st, n.rl, render(n[1])))
        out.append((p, lo, ln))
    return out


# ---------------------------------------------------------------- loading through reccmp
def dump(cache, addrs):
    """Runs in a job slot with the Wine prefix set: one reccmp load, then per address both sides'
    instructions, the diff's opcodes, and what each call's callee pops (its `ret N`)."""
    import struct
    sys.argv = ["reccmp-reccmp", "--target", "BIONICLE"]
    from capstone import CS_ARCH_X86, CS_MODE_32, Cs
    from reccmp.compare import Compare
    sys.path.insert(0, str(ROOT / "tools"))
    import reccmp_fixes
    reccmp_fixes.install()
    from reccmp.tools import asmcmp
    from reccmp.types import ImageId
    compare = Compare.from_target(asmcmp.argparse_parse_project_target(asmcmp.parse_args()))
    md = Cs(CS_ARCH_X86, CS_MODE_32)
    memo = {}

    def ret_pops(image, img, start):
        """The N of the first `ret N` of the function at start (through a leading jmp thunk)."""
        if (img, start) in memo:
            return memo[img, start]
        out, tgt = None, start
        for _ in range(4):
            ent = compare._db.get(img, tgt)  # noqa: SLF001
            size = (ent.size(img) if ent is not None else None) or 0x2000
            code = b""
            for n in (size, 0x400, 0x40):
                try:
                    code = image.read(tgt, n)
                    break
                except Exception:  # noqa: BLE001
                    pass
            nxt = None
            for k, (_a, _sz, mn, op) in enumerate(md.disasm_lite(code, tgt)):
                if mn == "ret":
                    out = int(op, 0) if op else 0
                    break
                if k == 0 and mn == "jmp" and re.fullmatch(r"0x[0-9a-f]+", op):
                    nxt = int(op, 16)
                    break
            if nxt is None:
                break
            tgt = nxt
        memo[img, start] = out
        return out

    def pops(image, img, lines, byname):
        out = {}
        for i, (a, text) in enumerate(lines):
            if not text.startswith("call ") or not a:
                continue
            name, n = text.split(" \t")[0][5:], None
            m = re.search(r"@(\d+) \(IMPORT\)", name)
            try:
                b = image.read(int(a, 16), 6)
            except Exception:  # noqa: BLE001
                b = b""
            if b[:1] == b"\xe8":
                n = ret_pops(image, img, (int(a, 16) + 5 + struct.unpack("<i", b[1:5])[0]) & 0xFFFFFFFF)
            elif m:
                n = int(m.group(1))
            if n is None and img == ImageId.RECOMP:
                n = byname.get(name)  # an unresolved external: as the original's callee of that name
            if n is not None:
                out[i] = n
                if img == ImageId.ORIG and "[" not in name and name not in REGS:
                    byname[name] = n
        return out

    def whole(addr):
        """The diff with the original read to its real end. reccmp reads as many bytes of the original
        as our function has (it knows no size for the original), which cuts a longer original short and
        runs a shorter one into what follows it. This reads up to the next known entity, keeps what is
        reachable from the entry, and diffs as reccmp does. None when that is not possible."""
        fc, match = compare.function_comparator, compare._db.get_one_match(addr)  # noqa: SLF001
        rsize = match.size(ImageId.RECOMP) if match is not None else None
        if not rsize or match.size(ImageId.ORIG) is not None or match.get("skip", False):
            return None
        n = min(match.max_size(ImageId.ORIG) or rsize, rsize * 4 + 0x1000)
        oc = fc.orig_sanitize.parse_asm(compare.orig_bin.read(match.orig_addr, n), match.orig_addr)
        side = Side.__new__(Side)
        side.ins = [(x, t, None) for x, t in oc]
        side.parse()
        oc = oc[:side.reach_end()]
        rc = fc.recomp_sanitize.parse_asm(compare.recomp_bin.read(match.recomp_addr, rsize), match.recomp_addr)
        points = fc._compute_split_points(oc, rc, fc._collect_line_annotations(rc))  # noqa: SLF001
        return fc._compare_function_assembly(oc, rc, points).diff  # noqa: SLF001

    byname = {}
    for a in addrs:
        m = compare.compare_address(int(a, 16))
        f = Path(cache) / f"{a}.json"
        if m is None or m.rdiff is None:
            f.write_text(json.dumps(None))
            continue
        try:
            d = whole(int(a, 16)) or m.rdiff
        except Exception as ex:  # noqa: BLE001
            sys.stderr.write(f"fgroup: {a}: reading the whole original failed ({type(ex).__name__}: {ex}); "
                             "using reccmp's own diff\n")
            d = m.rdiff
        po = pops(compare.orig_bin, ImageId.ORIG, d.orig_inst, byname)
        pn = pops(compare.recomp_bin, ImageId.RECOMP, d.recomp_inst, byname)
        f.write_text(json.dumps(dict(name=m.name, orig=d.orig_inst, ours=d.recomp_inst,
                                     codes=[list(c) for c in d.codes], pops_o=po, pops_n=pn)))


def load(addrs, cache, fresh=False):
    """{addr: stream dict or None}; one reccmp run for the addresses not cached, or cached before the
    last build (all of them if fresh)."""
    cache = Path(cache)
    exe = ROOT / "build" / "Bionicle.exe"
    built = exe.stat().st_mtime if exe.exists() else 0

    def stale(a):
        f = cache / f"{a}.json"
        return not f.exists() or f.stat().st_mtime < built
    need = [a for a in addrs if fresh or stale(a)]
    if need:
        cache.mkdir(parents=True, exist_ok=True)
        if not (ROOT / "reccmp-build.yml").exists() or not (ROOT / "reccmp-user.yml").exists():
            subprocess.run([str(ROOT / "tools" / "reccmp"), "reccmp", "--help"], capture_output=True, cwd=ROOT)
        py = sys.executable
        try:
            import reccmp  # noqa: F401
        except ImportError:
            exe = shutil.which("reccmp-reccmp")
            py = open(exe).readline()[2:].strip() if exe else py
        env = dict(os.environ, WINEPREFIX=str(ROOT / "toolchain" / "wineprefix"),
                   WINEDEBUG=os.environ.get("WINEDEBUG", "-all"))
        lst = cache / "_addrs.txt"
        lst.write_text("\n".join(need))
        r = subprocess.run([str(ROOT / "tools" / "jobslot"), py, str(Path(__file__).resolve()), "--dump", str(cache),
                            str(lst)], capture_output=True, text=True, cwd=ROOT, env=env)
        if r.returncode:
            sys.stderr.write(r.stderr[-3000:])
            raise SystemExit("fgroup: the reccmp load failed")
        sys.stderr.write("".join(ln + "\n" for ln in r.stderr.splitlines() if ln.startswith("fgroup:")))
    return {a: json.loads((cache / f"{a}.json").read_text()) if (cache / f"{a}.json").exists() else None
            for a in addrs}


SRC = re.compile(r"\s*\t\((\S+?:\d+)(?:, pinned)?\)\s*$")


def judge_stream(s, min_ops=2, keep=None, products=False, rounding=False):
    orig = [(int(a, 16) if a else None, t, None) for a, t in s["orig"]]
    ours = []
    for a, t in s["ours"]:
        m = SRC.search(t)
        ours.append((int(a, 16) if a else None, SRC.sub("", t), m.group(1) if m else None))
    codes = [tuple(c) for c in s["codes"]]
    for tag, i1, i2, j1, _ in codes:  # the original has no line numbers: an aligned line takes ours
        if tag == "equal":
            for k in range(i2 - i1):
                orig[i1 + k] = orig[i1 + k][:2] + (ours[j1 + k][2],)
    r = judge(orig, ours, codes, s["pops_o"], s["pops_n"], min_ops, keep, products, rounding)
    r["name"] = s["name"]
    return r


def analyze(addr, cache, fresh=False, min_ops=2):
    """dict(pairs, unpaired_orig, unpaired_ours, bad_orig, bad_ours, total, name). A pair is (orig
    record, our record, same, index) with .how; a record is (kind, target, tree, source line) with
    .idx, .addr, .ins and .why. pairs holds every judged sum, unpaired_* the UNKNOWN ones."""
    s = load([addr], cache, fresh)[addr]
    if s is None:
        return dict(pairs=[], unpaired_orig=[], unpaired_ours=[], bad_orig=0, bad_ours=0, total=(0, 0), name="")
    return judge_stream(s, min_ops)


def counts(r):
    c = collections.Counter()
    for p in r["pairs"]:
        c[p.how.split(" (")[0], bool(p[2])] += 1
    return c


def headline(a, r):
    same = sum(p[2] for p in r["pairs"])
    return (f"{a}: {len(r['pairs'])} sums paired, {same} SAME, {len(r['pairs']) - same} DIFFERENT, "
            f"{len(r['unpaired_orig'])}+{len(r['unpaired_ours'])} unpaired, {r['bad_orig']}+{r['bad_ours']} unparsed"
            + (f", {len(r['rounding'])} ROUNDING-DIFFERENT" if "rounding" in r else ""))


def breakdown(r):
    c = counts(r)
    weak = sum(p.how == "text only" or p.how.endswith("(offset)") for p in r["pairs"])
    return (f"unchanged {c['unchanged', True]}; by text {c['text', True] + c['text only', True]} SAME "
            f"{c['text', False] + c['text only', False]} DIFFERENT; mapped {c['mapped', True]} SAME "
            f"{c['mapped', False]} DIFFERENT; UNKNOWN {len(r['unpaired_orig'])}+{len(r['unpaired_ours'])}; "
            f"weak {weak}")


def report(a, r, show_all=False):
    out = [headline(a, r), "  " + breakdown(r)]
    for p in r["pairs"]:
        ro, rn, ok, _ = p
        if ok and not show_all:
            continue
        out.append(f"  {'SAME' if ok else 'DIFFERENT'} {ro[1]} ({ro[3] or '?'}; ours {rn[3] or '?'}) [{p.how}"
                   f"{'' if ro.addr is None else ', %#x' % ro.addr}]")
        out.append(f"    orig: {render(ro[2])}")
        if not ok or p.how.startswith("mapped"):
            out.append(f"    ours: {render(rn[2])}")
        if p.how.startswith("mapped"):
            theirs = {rn.names[id(x)]: x for x in leaves(rn[2])}
            m = sorted({f"{x} = {theirs[ro.names[id(x)]]}" for x in leaves(ro[2]) if str(theirs[ro.names[id(x)]]) != x})
            out.append(f"    operands, orig = ours: {'; '.join(m)}")
    for p, lo, ln in r.get("rounding", ()):
        ro, rn = p[0], p[1]
        out.append(f"  ROUNDING-DIFFERENT {ro[1]} ({ro[3] or '?'}; ours {rn[3] or '?'}) [{p.how}"
                   f"{'' if ro.addr is None else ', %#x' % ro.addr}]: same grouping, other rounding points")
        out.append(f"    orig: {render(rtree(ro[2]))}")
        out.append(f"    ours: {render(rtree(rn[2]))}")
        fmt = lambda x: "%s of %s (stored %s, reloaded %s)" % (x[0], x[3], "?" if x[1] is None else "%#x" % x[1],  # noqa: E731
                                                              "?" if x[2] is None else "%#x" % x[2])
        for tag, lst in (("orig only", lo), ("ours only", ln)):
            for x in lst:
                out.append(f"    {tag}: {fmt(x)}")
    for side, lst in (("orig", r["unpaired_orig"]), ("ours", r["unpaired_ours"])):
        for rec in lst:
            out.append(f"  unpaired {side} {rec[1]} ({rec[3] or '?'}): {render(rec[2])}")
            out.append(f"    UNKNOWN: {rec.why}{'' if rec.addr is None else ' [%#x]' % rec.addr}")
    return "\n".join(out)


def main():
    if len(sys.argv) > 1 and sys.argv[1] == "--dump":
        return dump(sys.argv[2], Path(sys.argv[3]).read_text().split())
    ap = argparse.ArgumentParser(description="Compare float-sum grouping between the original and our build.")
    ap.add_argument("addrs", nargs="*")
    ap.add_argument("--all", action="store_true", help="list SAME sums too")
    ap.add_argument("--fresh", action="store_true", help="reload from reccmp instead of using the cache")
    ap.add_argument("--cache", default=str(ROOT / "build" / "scratch" / "fg"))
    ap.add_argument("--min-ops", type=int, default=2, help="least add/sub nodes for a sum to count")
    ap.add_argument("--products", action="store_true", help="judge float products (chains of * and /) instead of sums")
    ap.add_argument("--rounding", action="store_true", help="also report same-grouping sums whose rounding points (a float store and its reload) differ")
    ap.add_argument("--batch", help="file of addresses (the first word of each line): one summary line each")
    ap.add_argument("--detail", help="with --batch: write every function's full report to this file")
    ap.add_argument("--selftest", action="store_true", help="run tools/fgroup_test.py")
    args = ap.parse_args()
    if args.selftest:
        import fgroup_test
        return fgroup_test.main()
    noun = (lambda t: t.replace(" sums paired", " products paired", 1)) if args.products else (lambda t: t)
    label = {}
    if args.batch:
        for ln in Path(args.batch).read_text().splitlines():
            if ln.split():
                label["0x%x" % int(ln.split()[0], 16)] = " ".join(ln.split()[1:])
    addrs = ["0x%x" % int(a, 16) for a in args.addrs] + list(label)
    if not addrs:
        ap.error("no address")
    streams = load(addrs, args.cache, args.fresh)
    detail = open(args.detail, "w") if args.detail else None
    for a in addrs:
        s = streams[a]
        if s is None:
            print(f"{a}: no comparison (not a matched function)")
            continue
        try:
            r = judge_stream(s, args.min_ops, products=args.products, rounding=args.rounding)
        except Exception as ex:  # noqa: BLE001
            if a not in label:
                raise
            print(f"{a} {label[a] or s['name']} | {a}: failed ({type(ex).__name__}: {ex})")
            continue
        if a in label:
            print(f"{a} {label[a] or s['name']} | {noun(headline(a, r))} | {breakdown(r)}")
            if detail:
                detail.write(f"## {label[a] or s['name']}\n{report(a, r, args.all)}\n")
        else:
            print(noun(report(a, r, args.all)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
