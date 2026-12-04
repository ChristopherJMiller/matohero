#!/usr/bin/env python3
"""dfequiv: REPORT-ONLY prototype proving that a non-exact function computes the same thing
as the original when the only differences are instruction scheduling, register renaming and
stack-slot renaming. It changes nothing that counts (tools/offsetmatch.py and
tools/progress.py are untouched and do not import this); a reviewer audits it first.

  tools/dfequiv.py 0xADDR [0xADDR ...]     one verdict per original address (PROVEN / UNPROVEN: why)
  tools/dfequiv.py --scan [--list TSV]     every function of the audit list (addr column of TSV,
                                           default: the 2026-11-30 audit's reorder_only.tsv)
  tools/dfequiv.py --exact N               the first N functions the report scores 100%
                                           (positive control: each must be PROVEN)
  options: -v (print the bijections of every proven function), --why (print the unproven reason
  with its block and addresses)

Honesty over coverage: any construct not modelled (an instruction, a jump table, a segment
override, a stack realignment, a tail jump, ...) makes the answer UNPROVEN, never PROVEN.

What is proved (a simulation proof over the control-flow graph)
------------------------------------------------------------------
Both functions are decoded linearly (capstone, as offsetmatch does) and cut into basic blocks.
The CFG must have the same shape: the same number of blocks, block i of the original paired
with block i of ours, the same terminator kind and the same successor block indices (a
conditional's taken/fall-through are not exchanged). Every block must be reachable.

Each block is executed symbolically on both sides from the same entry symbols. Values are
hash-consed expression nodes (one shared table, so structural equality is id equality):
  * integer add/sub/neg/lea/shl-by-constant/imul-by-constant are kept in a linear normal form
    (sum of coefficient*term + constant, mod 2^32), which is exact for wrapping arithmetic; and/or/xor/mul
    sort their operands (commutative); nothing else is re-associated.
  * x87: a stack of expressions; fadd/fmul sort their operands (exact in IEEE); fsub, fdiv,
    their reversed forms, fchs, fabs, fcom*, fnstsw are plain nodes. NO float re-association.
    A float load/store carries its width, a store rounds through an `fst` node.
  * flags: the last flag-setting operation (cmp/test/alu) is a node; a conditional branch is
    (condition, flag node). cmp a,b + jl and cmp b,a + jg are the same branch.
  * memory: loads are `ld(width, address, version)`, where the version is the set of earlier
    stores in the block that MAY alias the address (back to the last call or rep-string
    instruction, a barrier that aliases everything), or the block-entry memory. Stores, calls
    and rep-strings are the block's EFFECTS. Two effects keep their relative order when they
    may conflict (store/store aliasing, or either is a call/rep); effects that provably do not
    alias (same base with disjoint offsets, or a local stack cell against a non-address-taken
    pointer, or two absolute addresses with disjoint ranges) may be exchanged. Effects are
    compared in a canonical topological order of that dependence graph, so a store/call order
    difference that is not provably independent is UNPROVEN.
  * calls: effect with target, the seven registers and the x87 stack (masked by what the callee
    observes, see the audit fixes), and the callee's `ret N` (offsetmatch.callee_pop)
    for the stack adjustment; eax/ecx/edx afterwards are fresh values; ebx/esi/edi/ebp survive.
    Arguments are stores (push) and so effects too.
Register renaming: at every block entry both sides start from the same symbols; at a block exit
every register LIVE into a successor (liveness on the original, capstone's regs_access) must
hold, on our side, a value equal to the original's. The first predecessor processed fixes a
bijection (orig reg -> our reg) for that successor, later predecessors must satisfy it. Our
registers that the original does not carry get a unique junk symbol, so if our code reads one the
proof fails. At `ret`: eax, edx, ebx, esi, edi, ebp (identity), the x87 stack and the stack
depth must agree. Slot renaming: stack cells ([esp+n] below the entry esp, incl. pushed
arguments) are renamed by one function-wide offset bijection, LEARNED from the first mismatching
cell pair and then checked as a whole (injective, same set of cells, no partially overlapping
cells, no indexed or address-taken frame accesses when the map is not the identity; incoming
arguments and the return address cell never move). Globals: a differing address-like constant
pair is accepted when offsetmatch.FoldedCallees.field_ok accepts it (the same annotated-global
offset equality the counting proofs use); a direct call target pair when same_target/equal.

Proof discipline and assumptions (read these when auditing)
-------------------------------------------------------------
  * Two passes: the first learns the slot map (sigma) and the constant pairs (gamma) from the first
    mismatching pair of leaves; the second re-runs the entire proof with both frozen, so a pair learned
    late must also hold for everything compared earlier (a mutation test found that hole).
  * Flags are carried across a block boundary only when the successor reads them before writing
    them (liveness); the two exits' flag nodes must then be equal. Branch conditions are compared as
    (cc, flag node), allowing the operand swap of a cmp.
  * Calls read ecx/edx/eax only as far as BOTH callees read them (liveness at the callee's entry on its
    own decoded code, a call inside it reading all three unless its own callee is known); an indirect
    call is assumed to read ecx only (assumption: no __fastcall edx through a pointer). A callee whose `ret N`
    can't be found is assumed cdecl (0); the check at `ret` (esp equals the entry esp on both sides) catches a
    wrong guess.
  * Incoming-argument cells ([esp+4..] at entry) are not touched by calls and need no ordering against
    them, PROVIDED no pointer into the frame reaches them (no lea of the frame at an offset >= 0, no
    esp/ebp-frame tricks); this assumes the caller never leaks the address of its outgoing arguments.
    Locals (negative offsets) are not aliased by pointers unless a lea of the frame exists anywhere in either
    function. Stack cells in a 64-byte window above esp at any call (the callee's argument area) never move.
  * Float constants loaded from .rdata (fld/fadd/... mem) compare by VALUE (immutable pool). Integer
    constants/addresses: offsetmatch's FoldedCallees.field_ok (same offset from the same annotated global,
    R2/R3 tables), but stricter: an anchor at a negative or past-the-end offset (the tagged cases of
    `offsetmatch.py --explain`) is refused (a mutation test showed such an anchor accepting a shifted
    address). Added rules NOT in offsetmatch, reported in the summary: S = two string literals in
    .rdata with equal text (counted as "string literals by content"); function pointers in .text
    equal when same_target/equal accept them.
  * An effect is a store, a call (with its register arguments as a separate `callargs` effect), a tail
    jump, or a rep string instruction. Effects stay in order when they may conflict; a block's effect multiset
    and its dependence order must agree after the learned renaming.

Audit fixes (2026-11-30, mutation tests in --selftest): the x87 stack at a call is part of the
compared call arguments (the CRT's __ftol2/_CIsqrt/... take st0); every call pushes a phantom
return value so an unpopped one (`call f` against `call f ; fstp st(0)`) is a visible difference;
the untouched-entry strip of the x87 stack accounts for net pops (`fstp st(1)` was proven equal
to `fstp st(0)`); the registers compared at a call are those the ORIGINAL's callee may read (our
callee's code is not consulted, so a wrong callee of ours cannot hide a wrong argument); a
callee's liveness is retried on its bounded reachable code when Ghidra's extent cuts a branch;
inc/dec keep CF in the flags liveness; `push esp` is an escape. Register arguments: MSVC gives
internal-linkage functions custom conventions (NuGCutCamsSysFixPtrs takes ecx, edx, edi, ebx; a
mutant moving the ebx argument into edx stayed proven), so a call compares all of ecx, edx, eax,
ebx, esi, edi, ebp, masked by the registers the original's callee may OBSERVE: a single-sided
symbolic run of the callee (observable_inputs) in which a value reaching a store, a call, a
branch, a rep string or eax/edx/x87 at ret is observed, with frame cells tracked along the CFG so
a prologue `push ebx` restored by `pop ebx` is not an observation but `push ebx` into a callee's
argument area is. Assumptions kept: callee-saved registers survive a call (no clobbering custom
convention), a call through a pointer reads ecx at most (no __fastcall pointers; the source's
only __fastcall uses are casts on direct calls).

Known gaps (UNPROVEN, not wrong): SSE; jump tables; fs: segment (SEH); stack realignment
(`and esp`); a different block layout or a branch sense inversion; dead-code or extra stores;
registers differing only in dead values at a call (ecx/edx/eax are all compared at calls);
imported (indirect) calls with a `ret N` the tool can't see leave the stack depth wrong, which the
check at `ret` catches. See the soundness notes in the hand-back report.
"""

import argparse
import bisect
import collections
import csv
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import offsetmatch as om  # noqa: E402

DESCRIBE_DEPTH = 3
ESCAPE_ARGS = [False]  # set per proof: a pointer may reach the incoming-argument cells
M = 0xFFFFFFFF
AUDIT = Path("/tmp/claude-1000/-home-chris-Games-BiHeroes/0195b2e3-44fe-469b-9bab-7c5f97f28eb2/"
             "scratchpad/audit3/reorder_only.tsv")


class Unproven(Exception):
    pass


# ---------------------------------------------------------------- expression table
NODES = {}
INFO = []
COMM = {"and", "or", "xor", "mul", "add", "fadd", "fmul", "mullo", "mulhi"}
FL_COMM = {"add", "and", "or", "xor", "test", "imul", "adc"}


def mk(op, params=(), kids=()):
    if op in COMM and len(kids) == 2 and kids[0] > kids[1]:
        kids = (kids[1], kids[0])
    if op == "fl" and params[0] in FL_COMM and len(kids) == 2 and kids[0] > kids[1]:
        kids = (kids[1], kids[0])
    key = (op, params, tuple(kids))
    i = NODES.get(key)
    if i is None:
        i = NODES[key] = len(INFO)
        INFO.append(key)
    return i


def const(n):
    return mk("c", (n & M,))


def is_const(e):
    return INFO[e][0] == "c"


def cval(e):
    return INFO[e][1][0]


ESP0 = mk("esp0")


def lin(terms, c):
    terms = {k: v & M for k, v in terms.items() if v & M}
    c &= M
    if not terms:
        return const(c)
    if c == 0 and len(terms) == 1:
        (k, v), = terms.items()
        if v == 1:
            return k
    ks = sorted(terms)
    return mk("lin", (c, tuple(terms[k] for k in ks)), tuple(ks))


def decomp(e):
    op, params, kids = INFO[e]
    if op == "c":
        return {}, params[0]
    if op == "lin":
        return dict(zip(kids, params[1])), params[0]
    return {e: 1}, 0


def add(a, b, sign=1):
    ta, ca = decomp(a)
    tb, cb = decomp(b)
    t = dict(ta)
    for k, v in tb.items():
        t[k] = (t.get(k, 0) + sign * v) & M
    return lin(t, ca + sign * cb)


def scale(a, k):
    t, c = decomp(a)
    return lin({x: v * k for x, v in t.items()}, c * k)


def bitop(op, a, b):
    if is_const(a) and is_const(b):
        x, y = cval(a), cval(b)
        return const({"and": x & y, "or": x | y, "xor": x ^ y}[op])
    if op == "xor" and a == b:
        return const(0)
    if op in ("and", "or") and a == b:
        return a
    for x, y in ((a, b), (b, a)):
        if is_const(y):
            if op == "and" and cval(y) == M:
                return x
            if op == "and" and cval(y) == 0:
                return y
            if op in ("or", "xor") and cval(y) == 0:
                return x
    return mk(op, (4,), (a, b))


def sx(v, bits):
    v &= (1 << bits) - 1
    return v - (1 << bits) if v >> (bits - 1) else v


# ---------------------------------------------------------------- registers
R32 = ["eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi"]
SUB = {}
for _i, _n in enumerate(R32):
    SUB[_n] = (_n, 4, 0)
    SUB[_n[1:]] = (_n, 2, 0)
for _n in "abcd":
    SUB[_n + "l"] = ("e" + _n + "x", 1, 0)
    SUB[_n + "h"] = ("e" + _n + "x", 1, 8)
CC_ALIAS = {"z": "e", "nz": "ne", "nge": "l", "ng": "le", "nl": "ge", "nle": "g", "c": "b", "nc": "ae",
            "nae": "b", "nb": "ae", "na": "be", "nbe": "a", "pe": "p", "po": "np"}
CC_SWAP = {"e": "e", "ne": "ne", "l": "g", "g": "l", "le": "ge", "ge": "le", "b": "a", "a": "b",
           "be": "ae", "ae": "be"}


def cc_of(mnemonic, prefix):
    c = mnemonic[len(prefix):]
    return CC_ALIAS.get(c, c)


# ---------------------------------------------------------------- decoding and CFG
def our_sizes():
    addrs = set()
    for line in open(om.MAP, encoding="latin-1"):
        m = re.match(r"\s+0001:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8}) f", line)
        if m:
            addrs.add(int(m.group(2), 16))
    return sorted(addrs)


INDIRECT_INPUTS = ("ecx",)  # assumption: an indirect call is a thiscall/cdecl/stdcall (no fastcall edx)
# Registers a callee may take arguments in. MSVC gives internal-linkage functions custom
# conventions with arguments in ANY register (NuGCutCamsSysFixPtrs takes ecx, edx, edi, ebx), so
# the callee-saved ones are compared at calls too, masked by what the callee observes.
ARG_REGS = ("ecx", "edx", "eax", "ebx", "esi", "edi", "ebp")
SIZE_OF = {}  # id(image) -> function(va) -> size
_INPUTS = {}
_ARGBYTES = {}


def call_inputs(image, target, depth=0):
    """Registers among eax/ecx/edx the function at target may read before writing them (its
    liveness at entry, on its own decoded CFG). Anything unknown: all three."""
    key = (id(image), target)
    if key in _INPUTS:
        return _INPUTS[key]
    allr = ARG_REGS
    _INPUTS[key] = allr  # recursion guard
    size = SIZE_OF.get(id(image), lambda va: None)(target) or 0x400  # no function there: its reachable code
    if depth > 6:
        return allr
    out = allr
    for bound in sorted({size, 0x400}):  # Ghidra's extent can end before a branch target: retry bounded
        try:
            f = Func(image, target, bound, "callee")
            obs, _ARGBYTES[key] = observable_inputs(f, depth)
            out = tuple(r for r in allr if r in obs)
            break
        except Unproven:
            continue
    _INPUTS[key] = out
    return out


def call_argbytes(image, target):
    """Bytes of stack arguments the callee reads directly ([esp+4..] at its entry), or None when
    unknown (undecodable, a frame address reaching its arguments, a tail jump)."""
    call_inputs(image, target)
    return _ARGBYTES.get((id(image), target))


def observable_inputs(f, depth):
    """Entry registers (ARG_REGS) whose value the function may observe, by one symbolic run of
    each block from fresh entry symbols and a dependence fixpoint over the CFG: a register is
    observed when its entry value reaches a store's value or address, a call's target or an
    argument its callee observes, a rep string, a branch condition, or eax/edx at ret. Values
    saved in frame cells are tracked per cell along the CFG, so a prologue `push ebx`
    restored by `pop ebx` is not an observation of ebx, while `push ebx` as an argument is (its
    cell lies in the callee's argument area: its `ret N`, the stack bytes it reads itself, the
    `add esp, N` after the call, or 64 bytes). With a frame address escaping, cells from the lowest address-taken offset up are
    reachable by pointers and count, except the prologue's own pushes. Unmodelled: Unproven."""
    import types
    X = f.cs.x86
    depths = f.depths()
    if any(d is None for d in depths):
        raise Unproven("callee: unknown stack depth")
    saved = ESCAPE_ARGS[0]
    ESCAPE_ARGS[0] = f.escape_args
    try:
        runs = []  # (every call inside asks call_inputs/call_argbytes for its own callee)
        for b, blk in enumerate(f.blocks):
            regs = {r: mk("in", (b, r)) for r in R32 if r != "esp"}
            regs["esp"] = lin({ESP0: 1}, -depths[blk[0]])
            runs.append(Exec(f, "c", b, {"regs": regs, "flags": mk("flin", (b,))}, types.SimpleNamespace(escape=f.escape)).run())
    finally:
        ESCAPE_ARGS[0] = saved
    windows = []
    for idx, ins in enumerate(f.insns):
        if ins.mnemonic == "call":
            t = f.target(ins)
            n = (om.callee_pop(f.image, t) if t is not None else None) or 0  # stdcall: exact
            if n <= 0:
                # cdecl or indirect: the callee's direct reads and the `add esp, N` cleanup are
                # lower bounds (an indexed or pointer read of the arguments is not in them), so
                # they may only widen the 64-byte fallback. Second audit: an indirect call got an
                # EMPTY window here, so `push ebx ; call [eax+8]` never observed ebx.
                n = (call_argbytes(f.image, t) if t is not None else None) or 0
                nxt = f.insns[idx + 1] if idx + 1 < len(f.insns) else None
                if nxt is not None and nxt.mnemonic == "add" and nxt.operands[0].type == X.X86_OP_REG \
                        and nxt.operands[0].reg == X.X86_REG_ESP and nxt.operands[1].type == X.X86_OP_IMM:
                    n = max(n, nxt.operands[1].imm)
                n = max(64, n)
            lo = -depths[idx]
            windows.append((lo, lo + n))
    argbytes = None
    if not f.escape_args and "tail" not in f.kind:
        argbytes = max([sx(decomp(a)[1], 32) + w - 4 for res in runs for a, w in res.frame
                        if set(decomp(a)[0]) == {ESP0} and sx(decomp(a)[1], 32) >= 4] + [0])
    prologue = set()  # cells of the leading pushes of block 0
    for idx in f.blocks[0]:
        ins = f.insns[idx]
        m = ins.mnemonic
        if m == "call" or m.startswith("j") or any(o.type == X.X86_OP_MEM for o in ins.operands[:1]) and m != "push":
            break
        if m == "push" and ins.operands[0].type == X.X86_OP_REG:
            prologue.add(-(depths[idx] + 4))
        elif m == "push":
            break
    taken = set()
    for res in runs:
        taken |= res.taken
    reach = min(taken) if (f.escape and taken) else None

    def frame_cell(a):
        t, c = decomp(a)
        return sx(c, 32) if set(t) == {ESP0} else None

    def observable_cell(c, w):
        if any(lo < c + w and c < hi for lo, hi in windows):
            return True
        if f.escape:
            return (reach is None or c + w > reach) and c not in prologue
        return False

    def roots(e, out, seen):
        if e in seen:
            return
        seen.add(e)
        op, params, kids = INFO[e]
        if op == "in":
            out.add(("reg", params[0], params[1]))
            return
        if op == "flin":
            out.add(("fl", params[0]))
            return
        if op == "fin":
            out.add(("x87", params[0]))
            return
        if op in ("ld", "fld", "fild"):
            c = frame_cell(kids[0])
            vop, _, vkids = INFO[kids[1]]
            killed = vop == "ver" and any(INFO[v][0] == "st" and INFO[v][2][0] == kids[0] and INFO[v][1][0] == params[0]
                                          for v in vkids[1:])  # a store to the very cell earlier in the block
            if c is not None and not killed:
                out.add(("mem", c, params[0]))
        for k in kids:
            roots(k, out, seen)

    def rts(*es):
        out, seen = set(), set()
        for e in es:
            roots(e, out, seen)
        return out
    nb = len(f.blocks)
    exit_regs, exit_flags, exit_x87, obs, fstores = [], [], [], [], []
    for b, res in enumerate(runs):
        exit_regs.append({r: rts(v) for r, v in res.regs.items() if r != "esp"})
        exit_flags.append(rts(res.flags) if res.flags is not None else set())
        exit_x87.append(rts(*res.fnorm[1]))
        o, fs = set(), {}
        for eff in res.effects:
            op, params, kids = INFO[eff]
            if op == "st":
                o |= rts(kids[0])
                c = frame_cell(kids[0])
                if c is not None and not observable_cell(c, params[0]):
                    fs[(c, params[0])] = rts(kids[1])  # the block's last store to the cell wins
                else:
                    o |= rts(kids[1])
            elif op == "callargs":
                inp = res.callinfo.get(eff, ARG_REGS)
                o |= rts(*[k for k, r in zip(kids, ARG_REGS) if r in inp], *kids[len(ARG_REGS):])
            else:
                o |= rts(eff)
        if f.kind[b] == "jcc":
            o |= rts(res.flags) if res.flags is not None else set()
        if f.kind[b] == "ret":
            o |= rts(res.regs["eax"], res.regs["edx"], *res.fnorm[1])
        obs.append(o)
        fstores.append(fs)
    D = [{r: set() for r in R32 if r != "esp"} for _ in range(nb)]
    for r in ARG_REGS:
        D[0][r] = {r}
    FD = [set() for _ in range(nb)]
    XD = [set() for _ in range(nb)]
    ME = [{} for _ in range(nb)]  # block entry: frame cell (offset, width) -> entry registers it may hold
    O = set()

    def resolve(rs, b):
        out = set()
        for x in rs:
            if x[0] == "reg":
                out |= D[x[1]][x[2]]
            elif x[0] == "fl":
                out |= FD[x[1]]
            elif x[0] == "x87":
                out |= XD[x[1]]
            else:
                _, c, w = x
                for (sc, sw), deps in ME[b].items():
                    if sc < c + w and c < sc + sw:
                        out |= deps
        return out
    changed = True
    while changed:
        changed = False
        for b in range(nb):
            new = O | resolve(obs[b], b)
            if new != O:
                O = new
                changed = True
            mem_out = dict(ME[b])
            for cell, rs in fstores[b].items():
                mem_out[cell] = resolve(rs, b)
            for s in f.succ[b]:
                for r, rs in exit_regs[b].items():
                    new = D[s][r] | resolve(rs, b)
                    if new != D[s][r]:
                        D[s][r] = new
                        changed = True
                for cell, deps in mem_out.items():
                    new = ME[s].get(cell, set()) | deps
                    if new != ME[s].get(cell, set()):
                        ME[s][cell] = new
                        changed = True
                new = FD[s] | resolve(exit_flags[b], b)
                if new != FD[s]:
                    FD[s] = new
                    changed = True
                new = XD[s] | resolve(exit_x87[b], b)
                if new != XD[s]:
                    XD[s] = new
                    changed = True
    return O, argbytes


class Func:
    """One function of one exe: instructions, basic blocks, liveness."""

    def __init__(self, image, start, size, label):
        import capstone
        self.cs = capstone
        self.image, self.start, self.label = image, start, label
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        md.detail = True
        # Reachable code only (Ghidra's extent can end early or include jump-table data).
        lo, hi = start, start + size
        got_ = {}
        todo = [start]
        while todo:
            pc = todo.pop()
            while lo <= pc < hi and pc not in got_:
                try:
                    data = image.read(pc, 16)
                except Exception:
                    break
                ins = next(md.disasm(data, pc), None)
                if ins is None or ins.bytes[0] == 0xcc:
                    raise Unproven(f"{label}: undecodable byte at {pc:#x}")
                got_[pc] = ins
                m = ins.mnemonic
                if ins.opcode[0] == 0xFF and (ins.modrm >> 3) & 7 in (3, 5) or ins.opcode[0] in (0x9A, 0xEA):
                    # capstone names a far call/jump (FF /3, FF /5: m16:32) plain `call`/`jmp`;
                    # the second audit's /n mutants of `call [mem]` (FF /2 -> /3) stayed PROVEN
                    raise Unproven(f"{label}: far call/jump at {pc:#x}")
                nxt = pc + ins.size
                if m == "ret":
                    break
                if m == "jmp" or m.startswith("j") or m.startswith("loop"):
                    ops = ins.operands
                    if ops and ops[0].type == capstone.x86.X86_OP_IMM:
                        todo.append(ops[0].imm)
                    if m == "jmp":
                        break
                pc = nxt
        self.insns = [got_[a] for a in sorted(got_)]
        if not self.insns:
            # a call target outside its extent (a mutated rel32 in the second audit's fuzzing)
            # crashed build_blocks with an IndexError instead of giving UNPROVEN
            raise Unproven(f"{label}: no code at {start:#x}")
        pc = (self.insns[-1].address + self.insns[-1].size - start) if self.insns else 0
        self.end = start + pc
        self.index = {i.address: k for k, i in enumerate(self.insns)}
        self.build_blocks()
        self.escape, self.escape_args = self.find_escape()

    def target(self, ins):
        ops = ins.operands
        if ops and ops[0].type == self.cs.x86.X86_OP_IMM:
            return ops[0].imm
        return None

    def build_blocks(self):
        n = len(self.insns)
        leaders = {0}
        for k in range(1, n):
            if self.insns[k - 1].address + self.insns[k - 1].size != self.insns[k].address:
                leaders.add(k)
                if self.insns[k - 1].mnemonic not in ("ret", "jmp"):
                    raise Unproven(f"{self.label}: code runs off the reachable region at "
                                   f"{self.insns[k - 1].address:#x}")
        for k, ins in enumerate(self.insns):
            m = ins.mnemonic
            if m == "ret" or m.startswith("j") or m in ("loop", "loope", "loopne"):
                if k + 1 < n:
                    leaders.add(k + 1)
                if m != "ret":
                    t = self.target(ins)
                    if t is None:
                        raise Unproven(f"{self.label}: indirect jump at {ins.address:#x} (jump table)")
                    if t not in self.index:
                        if m != "jmp":
                            raise Unproven(f"{self.label}: conditional jump out of the function at {ins.address:#x}")
                        continue
                    leaders.add(self.index[t])
        starts = sorted(leaders)
        self.blocks = []
        self.block_of = {}
        for bi, s in enumerate(starts):
            e = starts[bi + 1] if bi + 1 < len(starts) else n
            self.blocks.append(list(range(s, e)))
            self.block_of[s] = bi
        self.succ, self.kind, self.cond = [], [], []
        for bi, blk in enumerate(self.blocks):
            last = self.insns[blk[-1]]
            m = last.mnemonic
            nxt = bi + 1 if bi + 1 < len(self.blocks) else None
            if m == "ret":
                self.kind.append("ret")
                self.succ.append([])
            elif m == "jmp" and self.target(last) not in self.index:
                self.kind.append("tail")
                self.succ.append([])
            elif m == "jmp":
                self.kind.append("jmp")
                self.succ.append([self.block_of[self.index[self.target(last)]]])
            elif m.startswith("j") or m.startswith("loop"):
                if m.startswith("loop") or m in ("jecxz", "jcxz"):
                    raise Unproven(f"{self.label}: {m} not modelled")
                if nxt is None:
                    raise Unproven(f"{self.label}: conditional jump falls off the end")
                self.kind.append("jcc")
                self.succ.append([self.block_of[self.index[self.target(last)]], nxt])
                self.cond.append(cc_of(m, "j"))
            else:
                if nxt is None:
                    raise Unproven(f"{self.label}: falls off the end")
                self.kind.append("fall")
                self.succ.append([nxt])
        # reverse post-order from block 0
        seen, order = set(), []

        def dfs(b):
            seen.add(b)
            for s in self.succ[b]:
                if s not in seen:
                    dfs(s)
            order.append(b)
        sys.setrecursionlimit(10000)
        dfs(0)
        self.rpo = order[::-1]
        if len(seen) != len(self.blocks):
            raise Unproven(f"{self.label}: {len(self.blocks) - len(seen)} unreachable block(s)")
        self.preds = collections.defaultdict(list)
        for b, ss in enumerate(self.succ):
            for s in ss:
                self.preds[s].append(b)

    def find_escape(self):
        """(any, args): `any` is True when a frame address may be stored or computed (so a
        pointer can reach the stack cells): lea of an esp/ebp-based address, esp read as a
        register, or an ebp frame. `args` is True when such a pointer may reach the INCOMING
        argument cells: an lea whose offset from the entry esp is >= 4, an unknown esp depth,
        esp read as a register, or an ebp frame."""
        cs = self.cs
        esp, ebp = cs.x86.X86_REG_ESP, cs.x86.X86_REG_EBP
        depth = self.depths()
        anyesc = argesc = False
        for k, ins in enumerate(self.insns):
            m = ins.mnemonic
            if m == "lea":
                mem = ins.operands[1].mem
                if mem.base in (esp, ebp) and ins.operands[0].reg != esp:
                    anyesc = True
                    if mem.base == ebp or mem.index or depth[k] is None or mem.disp - depth[k] >= 0:
                        argesc = True
                continue
            if m == "push" and ins.operands[0].type == cs.x86.X86_OP_REG and ins.operands[0].reg == esp:
                anyesc = argesc = True  # the frame address escapes as a value
            if m in ("push", "pop", "ret", "call"):
                continue
            if m in ("add", "sub") and ins.operands[0].type == cs.x86.X86_OP_REG and ins.operands[0].reg == esp \
                    and ins.operands[1].type == cs.x86.X86_OP_IMM:
                continue
            for op in ins.operands:
                if op.type == cs.x86.X86_OP_REG and op.reg == esp:
                    anyesc = argesc = True
        return anyesc, argesc

    def depths(self):
        """Bytes pushed below the entry esp before each instruction (None when unknown)."""
        cs = self.cs
        esp = cs.x86.X86_REG_ESP
        at = {0: 0}
        out = [None] * len(self.insns)
        work = [0]
        # linear walk per block, blocks in discovery order
        blocks_at = {self.blocks[b][0]: b for b in range(len(self.blocks))}
        bwork = [(0, 0)]
        seen = {}
        while bwork:
            b, d = bwork.pop()
            if b in seen:
                continue
            seen[b] = d
            for idx in self.blocks[b]:
                ins = self.insns[idx]
                out[idx] = d
                m = ins.mnemonic
                if d is None:
                    continue
                if m == "push":
                    d += 4
                elif m == "pop":
                    d -= 4
                elif m in ("sub", "add") and ins.operands[0].type == cs.x86.X86_OP_REG and \
                        ins.operands[0].reg == esp and ins.operands[1].type == cs.x86.X86_OP_IMM:
                    d += ins.operands[1].imm * (1 if m == "sub" else -1)
                elif m == "call":
                    t = self.target(ins)
                    pop = om.callee_pop(self.image, t) if t is not None else 0
                    d = d - (pop or 0)
            for t in self.succ[b]:
                bwork.append((t, d))
        return out

    def reg32(self, reg):
        name = self.insns[0].reg_name(reg) if self.insns else None
        return SUB.get(name, (None,))[0]

    def liveness(self):
        """live_in[block] (set of 32-bit register names, esp excluded), computed on this side."""
        use, kill = [], []
        for bi, blk in enumerate(self.blocks):
            u, k = set(), set()
            for idx in blk:
                ins = self.insns[idx]
                m = ins.mnemonic
                reads, writes = ins.regs_access()
                rd = {self.reg32_name(r) for r in reads}
                wr = {self.reg32_name(r) for r in writes}
                full = set()
                for r in writes:
                    nm = ins.reg_name(r)
                    if nm in SUB and SUB[nm][1] == 4:
                        full.add(SUB[nm][0])
                # capstone's aggregate misses some reads (`test [mem], reg`): add the operands'
                for op in ins.operands:
                    if op.type == self.cs.x86.X86_OP_REG:
                        nm = ins.reg_name(op.reg)
                        if (op.access & 1 or op.access == 0) and nm in SUB:  # (test/cmp report access 0)
                            rd.add(SUB[nm][0])
                    elif op.type == self.cs.x86.X86_OP_MEM:
                        for r in (op.mem.base, op.mem.index):
                            if r:
                                rd.add(self.reg32_name(r))
                if m in ("xor", "sub", "sbb") and len(ins.operands) == 2 and ins.operands[0].type == 1 \
                        and ins.operands[1].type == 1 and ins.operands[0].reg == ins.operands[1].reg:
                    rd = set()
                    wr = full = {self.reg32_name(ins.operands[0].reg)}
                if m == "call":
                    ins_set = call_inputs(self.image, self.target(ins)) if self.target(ins) is not None \
                        else INDIRECT_INPUTS
                    rd |= set(ins_set)
                    wr |= {"eax", "ecx", "edx"}
                    full = {"eax", "ecx", "edx"}
                if m == "ret" or (self.kind[bi] == "tail" and idx == blk[-1]):
                    rd |= {"eax", "ecx", "edx", "ebx", "esi", "edi", "ebp"} if m != "ret" \
                        else {"eax", "edx", "ebx", "esi", "edi", "ebp"}
                rd.discard(None)
                wr.discard(None)
                u |= {r for r in rd if r not in k}
                partial = wr - full
                u |= {r for r in partial if r not in k}
                k |= full
            use.append(u - {"esp"})
            kill.append(k - {"esp"})
        live_in = [set() for _ in self.blocks]
        changed = True
        while changed:
            changed = False
            for b in reversed(range(len(self.blocks))):
                out = set()
                for s in self.succ[b]:
                    out |= live_in[s]
                new = use[b] | (out - kill[b])
                if new != live_in[b]:
                    live_in[b] = new
                    changed = True
        return live_in

    def flags_live_in(self):
        """Blocks whose entry flags may be read before any instruction overwrites them."""
        use, kill = [], []
        for blk in self.blocks:
            u = k = kcf = False  # kcf: only inc/dec wrote the flags so far (CF survives them)
            for idx in blk:
                ins = self.insns[idx]
                m = ins.mnemonic
                reads, writes = ins.regs_access()
                rn = {ins.reg_name(r) for r in reads}
                wn = {ins.reg_name(r) for r in writes}
                if m.startswith("rep"):
                    rn.discard("eflags")
                if "eflags" in rn and not k:
                    prefix = next((p for p in ("set", "cmov", "j") if m.startswith(p)), None)
                    reads_cf = prefix is None or cc_of(m, prefix) in ("b", "ae", "a", "be")
                    if not kcf or reads_cf:
                        u = True
                if m in ("inc", "dec"):
                    kcf = True
                elif "eflags" in wn or m == "call":
                    k = True
            use.append(u)
            kill.append(k)
        live = [False] * len(self.blocks)
        changed = True
        while changed:
            changed = False
            for b in reversed(range(len(self.blocks))):
                new = use[b] or (not kill[b] and any(live[t] for t in self.succ[b]))
                if new != live[b]:
                    live[b] = new
                    changed = True
        return live

    def reg32_name(self, reg):
        nm = self.insns[0].reg_name(reg)
        e = SUB.get(nm)
        return e[0] if e else None


# ---------------------------------------------------------------- symbolic execution
class Unsupported(Unproven):
    pass


class Result:
    pass


class Exec:
    """Executes one block of one side from entry symbols."""

    def __init__(self, func, side, bi, entry, ctx):
        self.f, self.side, self.B, self.ctx = func, side, bi, ctx
        self.regs = dict(entry["regs"])
        self.flags = entry["flags"]
        self.stack = []  # x87, bottom first
        self.base = 0
        self.fsw = None
        self.effects = []  # effect node ids in program order
        self.barrier = mk("ver0", (bi,))
        self.since = []  # aliasing store ids since the barrier (checked per load)
        self.stores = []  # (id, addr, w) after the barrier
        self.allstores = []  # (id, addr, w) since the block start
        self.ncall = 0
        self.frame = []  # (offset, width) of every frame access
        self.callinfo = {}  # callargs effect -> registers its callee reads
        self.callesp = []  # esp offset (from the entry esp) at each call
        self.cs = func.cs

    # --- register access
    def rd_reg(self, name):
        full, w, sh = SUB[name]
        v = self.regs[full]
        if w == 4:
            return v
        op, params, kids = INFO[v]
        if w == 2:
            if op == "m16":
                return kids[1]
            return mk("lo16", (), (v,))
        if sh == 0:
            if op == "m8l":
                return kids[1]
            return mk("lo8", (), (v,))
        if op == "m8h":
            return kids[1]
        if op == "m16":
            return mk("hi8w", (), (kids[1],))
        return mk("hi8", (), (v,))

    def wr_reg(self, name, val):
        full, w, sh = SUB[name]
        if w == 4:
            self.regs[full] = val
        elif w == 2:
            self.regs[full] = mk("m16", (), (self.regs[full], val))
        elif sh == 0:
            self.regs[full] = mk("m8l", (), (self.regs[full], val))
        else:
            self.regs[full] = mk("m8h", (), (self.regs[full], val))

    # --- memory
    def addr(self, op):
        mem = op.mem
        if mem.segment:
            raise Unsupported(f"segment override at an operand")
        a = const(mem.disp)
        if mem.base:
            a = add(a, self.regs[self.f.reg32_name(mem.base)])
        if mem.index:
            a = add(a, scale(self.regs[self.f.reg32_name(mem.index)], mem.scale))
        return a

    def alias(self, a1, w1, a2, w2):
        return may_alias(a1, w1, a2, w2, self.ctx.escape)

    def note_frame(self, a, w):
        t, c = decomp(a)
        if ESP0 in t:
            self.frame.append((a, w))
            if set(t) == {ESP0}:
                # a cell below the stack pointer is not this function's to keep (an exception
                # frame or APC may overwrite it): the second audit's `add esp, 8` -> `add esp,
                # 0xc` / `or esp, 8` in the ebp-framed PCSetQualityLevel left [ebp-4] below esp
                # and stayed PROVEN
                te, ce = decomp(self.regs["esp"])
                if set(te) != {ESP0} or sx(c, 32) < sx(ce, 32):
                    raise Unsupported("frame access below esp, or esp unknown")

    def version(self, a, w):
        if arg_cell(a):
            parts = [mk("ver0", (self.B,))]
            src = self.allstores
        else:
            parts = [self.barrier]
            src = self.stores
        for sid, sa, sw in src:
            if self.alias(a, w, sa, sw):
                parts.append(sid)
        if len(parts) > 1:
            return mk("ver", (), tuple(parts[:1]) + tuple(sorted(parts[1:])))
        # No aliasing store: the barrier, or for an incoming-argument cell (no callee can reach
        # it) the block-entry memory. Returning the barrier there made an argument read after a
        # call differ from the same read before it (2026-12-03: ShaderGenWriteHeader).
        return parts[0]

    def load(self, a, w, kind="ld"):
        if kind == "fld" and is_const(a):
            sec = self.f.image.section(cval(a))
            if sec is not None and sec[0] == ".rdata":
                # an immutable constant-pool float: its value, not its address
                return mk("fconstmem", (w, bytes(self.f.image.read(cval(a), w))))
        self.note_frame(a, w)
        return mk(kind, (w,), (a, self.version(a, w)))

    def store(self, a, w, v):
        self.note_frame(a, w)
        sid = mk("st", (w,), (a, v))
        self.effects.append(sid)
        self.stores.append((sid, a, w))
        self.allstores.append((sid, a, w))

    def barrier_effect(self, node):
        self.effects.append(node)
        self.barrier = node
        self.stores = []

    # --- operands
    def rd(self, op, w=None):
        t = op.type
        if t == self.cs.x86.X86_OP_REG:
            return self.rd_reg(self.f.insns[0].reg_name(op.reg))
        if t == self.cs.x86.X86_OP_IMM:
            width = w or op.size
            return const(op.imm & (M if width == 4 else (1 << (8 * width)) - 1))
        if t == self.cs.x86.X86_OP_MEM:
            return self.load(self.addr(op), op.size)
        raise Unsupported("operand type")

    def wr(self, op, val):
        if op.type == self.cs.x86.X86_OP_REG:
            self.wr_reg(self.f.insns[0].reg_name(op.reg), val)
        elif op.type == self.cs.x86.X86_OP_MEM:
            self.store(self.addr(op), op.size, val)
        else:
            raise Unsupported("write to non-lvalue")

    # --- x87
    def need(self, n):
        while len(self.stack) <= n:
            self.stack.insert(0, mk("fin", (self.B, self.base)))
            self.base += 1

    def st(self, i):
        self.need(i)
        return self.stack[-1 - i]

    def set_st(self, i, v):
        self.need(i)
        self.stack[-1 - i] = v

    def fpush(self, v):
        self.stack.append(v)
        if len(self.stack) - self.base > 8 + self.ncall:  # every call pushes a phantom `cf`
            raise Unsupported("x87 stack overflow")

    def fpop(self):
        self.need(0)
        return self.stack.pop()

    def fnorm(self):
        """(net pushes, values top-first) with the untouched entry values stripped from the
        bottom: the value at exit depth i sits at entry depth i - net, so it is untouched only
        when it is fin(i - net) (an audit found `fstp st(1)` proven equal to `fstp st(0)` when
        the strip compared against fin(i))."""
        top = self.stack[::-1]
        net = len(self.stack) - self.base
        while top and len(top) - 1 - net >= 0 and top[-1] == mk("fin", (self.B, len(top) - 1 - net)):
            top.pop()
        return (net, tuple(top))

    # --- the block
    def run(self):
        blk = self.f.blocks[self.B]
        for idx in blk:
            ins = self.f.insns[idx]
            self.step(ins)
        if self.f.kind[self.B] == "tail":
            t = self.f.target(self.f.insns[blk[-1]])
            inp = call_inputs(self.f.image, t)
            args = mk("callargs", (self.ncall,), tuple(snap(self.regs[r]) for r in ARG_REGS) + (self.x87args(),))
            self.effects.append(args)
            self.callinfo[args] = inp
            node = mk("tail", (), (mk("callt", (t,)),))
            self.barrier_effect(node)
        res = Result()
        res.regs, res.flags, res.effects = self.regs, self.flags, self.effects
        res.fnorm = self.fnorm()
        res.frame = self.frame
        res.callinfo = self.callinfo
        res.callesp = self.callesp
        res.taken = taken_offsets(list(self.effects) + [v for r, v in self.regs.items() if r != "esp"])
        return res

    def esp_add(self, n):
        self.regs["esp"] = add(self.regs["esp"], const(n))

    def setflags(self, name, w, kids):
        self.flags = mk("fl", (name, w), tuple(kids))

    def step(self, ins):
        m = ins.mnemonic
        ops = ins.operands
        cs = self.cs
        X = cs.x86
        h = getattr(self, "i_" + m.replace(" ", "_"), None)
        if h is not None:
            h(ins, ops)
            return
        if m.startswith("set"):
            cc = cc_of(m, "set")
            self.wr(ops[0], mk("setcc", (cc,), (self.need_flags(),)))
            return
        if m.startswith("j"):
            return  # terminator, handled by the prover
        if m in ("nop", "int3", "ret"):
            return
        if m.startswith("f"):
            return self.x87(ins, ops)
        raise Unsupported(f"instruction {ins.mnemonic} {ins.op_str} at {ins.address:#x}")

    def need_flags(self):
        if self.flags is None:
            raise Unsupported("flags used with no definition in the block")
        return self.flags

    # --- integer instructions
    def i_mov(self, ins, ops):
        self.wr(ops[0], self.rd(ops[1], ops[0].size))

    def i_movzx(self, ins, ops):
        v = self.rd(ops[1])
        w = ops[1].size
        self.wr(ops[0], zext(v, w))

    def i_movsx(self, ins, ops):
        v = self.rd(ops[1])
        w = ops[1].size
        if is_const(v):
            self.wr(ops[0], const(sx(cval(v), 8 * w)))
        else:
            self.wr(ops[0], mk("sx", (w,), (v,)))

    def i_lea(self, ins, ops):
        self.wr(ops[0], self.addr(ops[1]))

    def i_push(self, ins, ops):
        v = self.rd(ops[0], 4)
        self.esp_add(-4)
        self.store(self.regs["esp"], 4, v)

    def i_pop(self, ins, ops):
        v = self.load(self.regs["esp"], 4)
        self.esp_add(4)
        self.wr(ops[0], v)

    def alu(self, name, ins, ops):
        w = ops[0].size
        a, b = self.rd(ops[0]), self.rd(ops[1], w)
        if name in ("adc", "sbb"):
            f = self.need_flags()
            r = mk(name, (w,), (a, b, f))
            fl = mk("fl", (name, w), (a, b, f))
        else:
            if w == 4 and name == "add":
                r = add(a, b)
            elif w == 4 and name == "sub":
                r = add(a, b, -1)
            elif w == 4 and name in ("and", "or", "xor"):
                r = bitop(name, a, b)
            else:
                r = mk(name, (w,), (a, b))
                if a == b and name in ("xor", "sub"):
                    r = const(0)
                full = (1 << (8 * w)) - 1
                for x, y in ((a, b), (b, a)):
                    if is_const(y) and name == "or" and cval(y) == full:
                        r = y
                    elif is_const(y) and name == "and" and cval(y) == 0:
                        r = y
                    elif is_const(y) and name in ("or", "xor") and cval(y) == 0:
                        r = x
            fl = mk("fl", (name, w), (a, b))
        self.flags = fl
        self.wr(ops[0], r)

    def i_add(self, ins, ops):
        self.alu("add", ins, ops)

    def i_sub(self, ins, ops):
        if ops[0].type == 1 and ops[0].reg == self.cs.x86.X86_REG_ESP and ops[1].type == 2:
            self.esp_add(-ops[1].imm)
            return
        self.alu("sub", ins, ops)

    def i_and(self, ins, ops):
        if ops[0].type == 1 and ops[0].reg == self.cs.x86.X86_REG_ESP:
            raise Unsupported("stack realignment (and esp)")
        self.alu("and", ins, ops)

    def i_or(self, ins, ops):
        self.alu("or", ins, ops)

    def i_xor(self, ins, ops):
        self.alu("xor", ins, ops)

    def i_adc(self, ins, ops):
        self.alu("adc", ins, ops)

    def i_sbb(self, ins, ops):
        self.alu("sbb", ins, ops)

    def i_cmp(self, ins, ops):
        w = ops[0].size
        self.flags = mk("fl", ("cmp", w), (self.rd(ops[0]), self.rd(ops[1], w)))

    def i_test(self, ins, ops):
        w = ops[0].size
        self.flags = mk("fl", ("test", w), (self.rd(ops[0]), self.rd(ops[1], w)))

    def incdec(self, ins, ops, d):
        w = ops[0].size
        a = self.rd(ops[0])
        old = self.flags if self.flags is not None else mk("flin", (self.B,))
        r = add(a, const(d)) if w == 4 else mk("add", (w,), (a, const(d & ((1 << 8 * w) - 1))))
        self.flags = mk("fl", ("inc" if d > 0 else "dec", w), (a, old))
        self.wr(ops[0], r)

    def i_inc(self, ins, ops):
        self.incdec(ins, ops, 1)

    def i_dec(self, ins, ops):
        self.incdec(ins, ops, -1)

    def i_neg(self, ins, ops):
        w = ops[0].size
        a = self.rd(ops[0])
        self.flags = mk("fl", ("neg", w), (a,))
        self.wr(ops[0], scale(a, -1) if w == 4 else mk("neg", (w,), (a,)))

    def i_not(self, ins, ops):
        w = ops[0].size
        a = self.rd(ops[0])
        self.wr(ops[0], add(scale(a, -1), const(-1)) if w == 4 else mk("not", (w,), (a,)))

    def shift(self, name, ins, ops):
        w = ops[0].size
        a = self.rd(ops[0])
        n = self.rd(ops[1], 1) if len(ops) > 1 else const(1)
        self.flags = mk("fl", (name, w), (a, n))
        if name == "shl" and w == 4 and is_const(n):
            r = scale(a, 1 << (cval(n) & 31))
        else:
            r = mk(name, (w,), (a, n))
        self.wr(ops[0], r)

    def i_shl(self, ins, ops):
        self.shift("shl", ins, ops)

    def i_sal(self, ins, ops):
        self.shift("shl", ins, ops)

    def i_shr(self, ins, ops):
        self.shift("shr", ins, ops)

    def i_sar(self, ins, ops):
        self.shift("sar", ins, ops)

    def i_imul(self, ins, ops):
        if len(ops) == 1:
            if ops[0].size != 4:
                raise Unsupported("imul r/m8,16")
            a, b = self.regs["eax"], self.rd(ops[0])
            self.regs["eax"] = mk("mullo", (1,), tuple(sorted((a, b))))
            self.regs["edx"] = mk("mulhi", (1,), tuple(sorted((a, b))))
            self.flags = mk("fl", ("imul1", 4), (a, b))
            return
        if ops[0].size != 4:
            raise Unsupported("imul 16-bit")
        if len(ops) == 2:
            a, b = self.rd(ops[0]), self.rd(ops[1])
        else:
            a, b = self.rd(ops[1]), self.rd(ops[2], 4)
        r = scale(a, cval(b)) if is_const(b) else scale(b, cval(a)) if is_const(a) else mk("mul", (4,), (a, b))
        self.flags = mk("fl", ("imul", 4), (a, b))
        self.wr(ops[0], r)

    def i_mul(self, ins, ops):
        if ops[0].size != 4:
            raise Unsupported("mul r/m8,16")
        a, b = self.regs["eax"], self.rd(ops[0])
        self.regs["eax"] = mk("mullo", (0,), tuple(sorted((a, b))))
        self.regs["edx"] = mk("mulhi", (0,), tuple(sorted((a, b))))
        self.flags = mk("fl", ("mul1", 4), (a, b))

    def divide(self, kind, ops):
        if ops[0].size != 4:
            raise Unsupported("div r/m8,16")
        d = self.rd(ops[0])
        hi, lo = self.regs["edx"], self.regs["eax"]
        self.regs["eax"] = mk("divq", (kind,), (hi, lo, d))
        self.regs["edx"] = mk("divr", (kind,), (hi, lo, d))
        self.flags = None

    def i_idiv(self, ins, ops):
        self.divide("s", ops)

    def i_div(self, ins, ops):
        self.divide("u", ops)

    def i_cdq(self, ins, ops):
        self.regs["edx"] = mk("cdq", (), (self.regs["eax"],))

    def i_xchg(self, ins, ops):
        a, b = self.rd(ops[0]), self.rd(ops[1])
        self.wr(ops[0], b)
        self.wr(ops[1], a)

    def i_call(self, ins, ops):
        op = ops[0]
        if op.type == self.cs.x86.X86_OP_IMM:
            tgt = mk("callt", (op.imm,))
            pop = om.callee_pop(self.f.image, op.imm)
            if pop is None:
                pop = 0  # unknown (no ret found, indirect jump): assume cdecl; the check at `ret` catches a wrong guess
        else:
            tgt = self.rd(op, 4)
            pop = 0
        inp = call_inputs(self.f.image, op.imm) if op.type == self.cs.x86.X86_OP_IMM else INDIRECT_INPUTS
        # the x87 stack is an argument too (the CRT's _ftol/_CIsqrt/... read st0): an audit
        # mutant changed `fmul st(1)` before __ftol2 and stayed proven without it
        args = mk("callargs", (self.ncall,), tuple(snap(self.regs[r]) for r in ARG_REGS) + (self.x87args(),))
        self.effects.append(args)
        self.callinfo[args] = inp
        self.callesp.append((self.regs["esp"], op.imm if op.type == self.cs.x86.X86_OP_IMM else None))
        node = mk("call", (self.ncall,), (tgt,))
        self.ncall += 1
        self.barrier_effect(node)
        for r in ("eax", "ecx", "edx"):
            self.regs[r] = mk("cr", (self.B, r), (node,))
        self.flags = None
        self.esp_add(pop)
        # The callee may leave a float in st0: push it eagerly (a phantom when it returns none,
        # symmetric on both sides). Materialising it lazily let `call f ; fstp st(0)` prove equal
        # to `call f` alone (an x87 stack leak; audit mutant on SpecialObj::GetTransform).
        self.fpush(mk("cf", (self.B,), (node,)))

    def x87args(self):
        net, top = self.fnorm()
        return mk("x87", (net,), top)

    def rep(self, ins, ops, kind):
        r = self.regs
        node = mk("rep", (self.ncall, kind), (r["esi"], r["edi"], r["ecx"], snap(r["eax"]) if kind.startswith("stos") else mk("undef")))
        self.ncall += 1
        self.barrier_effect(node)
        r["esi"] = mk("repesi", (kind,), (node,))
        r["edi"] = mk("repedi", (kind,), (node,))
        r["ecx"] = const(0)

    def i_rep_movsd(self, ins, ops):
        self.rep(ins, ops, "movsd")

    def i_rep_movsb(self, ins, ops):
        self.rep(ins, ops, "movsb")

    def i_rep_stosd(self, ins, ops):
        self.rep(ins, ops, "stosd")

    def i_rep_stosb(self, ins, ops):
        self.rep(ins, ops, "stosb")

    def i_movsd(self, ins, ops):
        raise Unsupported("movsd without rep")

    # --- x87
    FOPS = {"fadd": "fadd", "fmul": "fmul", "fsub": "fsub", "fsubr": "fsubr", "fdiv": "fdiv", "fdivr": "fdivr"}

    def fcombine(self, name, d, s):
        if name == "fadd":
            return mk("fadd", (), (d, s))
        if name == "fmul":
            return mk("fmul", (), (d, s))
        if name == "fsub":
            return mk("fsub", (), (d, s))
        if name == "fsubr":
            return mk("fsub", (), (s, d))
        if name == "fdiv":
            return mk("fdiv", (), (d, s))
        if name == "fdivr":
            return mk("fdiv", (), (s, d))

    def x87(self, ins, ops):
        m = ins.mnemonic
        X = self.cs.x86
        sti = lambda o: int(self.f.insns[0].reg_name(o.reg)[3])
        isreg = lambda o: o.type == X.X86_OP_REG
        ismem = lambda o: o.type == X.X86_OP_MEM
        if m == "fld":
            if ismem(ops[0]):
                if ops[0].size not in (4, 8):
                    raise Unsupported("fld m80")
                self.fpush(self.load(self.addr(ops[0]), ops[0].size, "fld"))
            else:
                self.fpush(self.st(sti(ops[0])))
        elif m == "fild":
            self.fpush(self.load(self.addr(ops[0]), ops[0].size, "fild"))
        elif m == "fld1":
            self.fpush(mk("fconst", ("1",)))
        elif m == "fldz":
            self.fpush(mk("fconst", ("0",)))
        elif m in ("fst", "fstp"):
            v = self.st(0)
            if ismem(ops[0]):
                if ops[0].size not in (4, 8):
                    raise Unsupported("fst m80")
                self.store(self.addr(ops[0]), ops[0].size, mk("fst", (ops[0].size,), (v,)))
            else:
                self.set_st(sti(ops[0]), v)
            if m == "fstp":
                self.fpop()
        elif m in ("fist", "fistp"):
            v = self.st(0)
            self.store(self.addr(ops[0]), ops[0].size, mk("fist", (ops[0].size,), (v,)))
            if m == "fistp":
                self.fpop()
        elif m == "fxch":
            i = sti(ops[-1]) if ops else 1
            a, b = self.st(0), self.st(i)
            self.set_st(0, b)
            self.set_st(i, a)
        elif m == "fchs":
            self.set_st(0, mk("fchs", (), (self.st(0),)))
        elif m == "fabs":
            self.set_st(0, mk("fabs", (), (self.st(0),)))
        elif m == "fsqrt":
            self.set_st(0, mk("fsqrt", (), (self.st(0),)))
        elif re.fullmatch(r"f(add|mul|sub|subr|div|divr)p?", m):
            pop = m.endswith("p")
            name = m[:-1] if pop else m
            if ismem(ops[0]):
                if ops[0].size not in (4, 8):
                    raise Unsupported("fadd m16/32int")
                s = self.load(self.addr(ops[0]), ops[0].size, "fld")
                self.set_st(0, self.fcombine(name, self.st(0), s))
            elif len(ops) == 2:
                d, s = sti(ops[0]), sti(ops[1])
                self.set_st(d, self.fcombine(name, self.st(d), self.st(s)))
                if pop:
                    self.fpop()
            else:
                i = sti(ops[0])
                if pop:
                    self.set_st(i, self.fcombine(name, self.st(i), self.st(0)))
                    self.fpop()
                else:
                    self.set_st(0, self.fcombine(name, self.st(0), self.st(i)))
        elif re.fullmatch(r"fi(add|mul|sub|subr|div|divr)", m) and ismem(ops[0]):
            s_ = self.load(self.addr(ops[0]), ops[0].size, "fild")
            self.set_st(0, self.fcombine("f" + m[2:], self.st(0), s_))
        elif re.fullmatch(r"fu?com(p|pp)?", m):
            kind = "fucom" if m.startswith("fu") else "fcom"
            a = self.st(0)
            if m.endswith("pp"):
                b = self.st(1)
            elif ops and ismem(ops[0]):
                b = self.load(self.addr(ops[0]), ops[0].size, "fld")
            elif ops:
                b = self.st(sti(ops[0]))
            else:
                b = self.st(1)
            self.fsw = mk("fsw", (), (mk("fcmp", (kind,), (a, b)),))
            if m.endswith("pp"):
                self.fpop()
                self.fpop()
            elif m.endswith("p"):
                self.fpop()
        elif m in ("fnstsw", "fstsw"):
            if self.fsw is None:
                raise Unsupported("fnstsw without a compare in the block")
            self.wr_reg("ax", self.fsw)
        elif m == "fninit" or m.startswith(("fldcw", "fnstcw", "fstcw")):
            raise Unsupported(m)
        else:
            raise Unsupported(f"x87 {m}")


def taken_offsets(roots):
    """Offsets c of every frame address `esp0 + c` that is used as a VALUE (stored, passed,
    kept in a register) or as the base of an indexed access: address-taken stack objects."""
    out, seen = set(), set()

    def go(e, is_addr):
        if (e, is_addr) in seen:
            return
        seen.add((e, is_addr))
        op, params, kids = INFO[e]
        if op == "lin" and ESP0 in kids and (not is_addr or len(kids) > 1):
            out.add(sx(params[0], 32))
        if op == "esp0" and not is_addr:
            out.add(0)
        for i, k in enumerate(kids):
            go(k, i == 0 and op in ("ld", "fld", "fild", "st") and op != "lin")
    for r in roots:
        go(r, False)
    return out


def snap(v):
    """A register read by a call/tail jump: an undefined value (never written since the entry
    of the function: `dead`) cannot be an argument of a correct program, so both sides' junk
    compare equal."""
    return mk("undef") if INFO[v][0] == "dead" else v


def zext(v, w):
    if is_const(v):
        return const(cval(v) & ((1 << 8 * w) - 1))
    op, params, kids = INFO[v]
    if w == 1 and op == "lo8":
        return bitop("and", kids[0], const(0xFF))
    if w == 2 and op == "lo16":
        return bitop("and", kids[0], const(0xFFFF))
    return mk("zx", (w,), (v,))


def arg_cell(a, escape=None):
    """An incoming-argument cell ([esp+4..] at entry) of a function whose frame addresses never
    escape: nothing but this function's own code can reach it, not even a callee. (Assumption:
    the caller did not leak the address of its outgoing arguments; documented in the report.)"""
    if ESCAPE_ARGS[0]:
        return False
    t, c = decomp(a)
    return set(t) == {ESP0} and 4 <= sx(c, 32) < 0x10000


def may_alias(a1, w1, a2, w2, escape):
    t1, c1 = decomp(a1)
    t2, c2 = decomp(a2)
    if t1 == t2:
        d = sx(c2 - c1, 32)
        return -w2 < d < w1
    f1, f2 = ESP0 in t1, ESP0 in t2
    if f1 != f2:
        if escape:
            return True
        t, c = (t1, c1) if f1 else (t2, c2)
        if set(t) == {ESP0} and sx(c, 32) < 0:
            return False  # a plain local cell cannot be reached by a pointer from elsewhere
        return True
    return True


# ---------------------------------------------------------------- the prover
class Prover:
    def __init__(self, orig, ours, callees, fo, fr):
        self.o, self.s = orig, ours
        self.callees = callees
        self.fo, self.fr = fo, fr
        self.sigma = {}  # our frame offset -> orig frame offset
        self.gamma = {}  # our address-like constant -> orig one
        self.memo = {}
        self.escape = orig.escape or ours.escape
        ESCAPE_ARGS[0] = orig.escape_args or ours.escape_args
        self.note = []
        self.strings = 0
        self.frozen = False

    # --- renaming of our expressions into the original's names
    def ren(self, e):
        r = self.memo.get(e)
        if r is not None:
            return r
        op, params, kids = INFO[e]
        if op == "c":
            r = const(self.gamma.get(params[0], params[0]))
        elif op == "callt":
            r = mk("callt", (self.gamma.get(params[0], params[0]),))
        elif op == "lin":
            nk = [self.ren(k) for k in kids]
            c = params[0]
            c = self.sigma.get(c, c) if ESP0 in kids else self.gamma.get(c, c)
            t = {}
            for k, co in zip(nk, params[1]):
                tt, cc = decomp(k)
                for x, y in tt.items():
                    t[x] = (t.get(x, 0) + y * co) & M
                c += cc * co
            r = lin(t, c)
        elif kids:
            r = rebuild(op, params, tuple(self.ren(k) for k in kids))
        else:
            r = e
        self.memo[e] = r
        return r

    def diff(self, a, b):
        """First differing leaf pair of two expression ids, or None when equal."""
        if a == b:
            return None
        oa, pa, ka = INFO[a]
        ob, pb, kb = INFO[b]
        if oa != ob:
            return ("x", a, b)
        if oa == "c":
            return ("const", pa[0], pb[0], False)
        if oa == "callt":
            return ("callt", pa[0], pb[0])
        if oa == "lin":
            if ka == kb:
                return ("const", pa[0], pb[0], ESP0 in ka) if pa[1] == pb[1] else ("x", a, b)
        if len(ka) != len(kb) or pa != pb:
            return ("x", a, b)
        orders = [(ka, kb)]
        if (oa in COMM or (oa == "fl" and pa[0] in FL_COMM)) and len(ka) == 2:
            orders.append((ka, (kb[1], kb[0])))
        first = None
        for xs, ys in orders:
            for x, y in zip(xs, ys):
                d = self.diff(x, y)
                if d is not None:
                    if d[0] != "x":
                        return d
                    first = first or d
                    break
        return first or ("x", a, b)

    def learn(self, d):
        if self.frozen:
            return False
        kind = d[0]
        if kind == "const":
            _, vo, vr, frame = d
            if frame:
                if sx(vo, 32) >= 0 or sx(vr, 32) >= 0:
                    return False  # incoming arguments and the return address never move
                if vr in self.sigma or vo in self.sigma.values():
                    return False
                self.sigma[vr] = vo
                self.memo.clear()
                return True
            so, sr = self.o.image.section(vo), self.s.image.section(vr)
            if so is None or sr is None:
                return False
            if so[0] == ".text" and sr[0] == ".text":
                # a function pointer: a matched pair of functions, or functions with the same code
                if not (self.callees.same_target(vo, vr) or self.callees.equal(vo, vr)):
                    return False
                if vr in self.gamma or vo in self.gamma.values():
                    return False
                self.gamma[vr] = vo
                self.memo.clear()
                return True
            if vr in self.gamma or vo in self.gamma.values():
                return False
            why = self.callees.field_ok(vo, vr, self.fo, self.fr)
            if why is not None and why.endswith("]"):
                why = None  # stricter than offsetmatch: no negative / past-the-end anchors (tagged for review there)
            if why is None and not self.same_string(vo, vr):
                return False
            self.gamma[vr] = vo
            self.memo.clear()
            return True
        if kind == "callt":
            _, vo, vr = d
            if vr in self.gamma or vo in self.gamma.values():
                return False
            if self.callees.same_target(vo, vr) or self.callees.equal(vo, vr):
                self.gamma[vr] = vo
                self.memo.clear()
                return True
        return False

    def same_string(self, vo, vr):
        """Rule S (not in offsetmatch): both addresses in .rdata, holding the same non-empty
        NUL-terminated string of printable bytes (a string literal; pointer identity of two
        literals is never relied on by this code base's matched functions). Counted and reported."""
        try:
            if self.o.image.section(vo)[0] != ".rdata" or self.s.image.section(vr)[0] != ".rdata":
                return False
            a = bytes(self.o.image.read(vo, min(4096, self.o.image.section(vo)[2] - vo)))
            b = bytes(self.s.image.read(vr, min(4096, self.s.image.section(vr)[2] - vr)))
        except Exception:
            return False
        ea, eb = a.find(b"\0"), b.find(b"\0")
        if ea < 1 or ea != eb or a[:ea] != b[:eb]:
            return False
        if not all(32 <= c < 127 or c in (9, 10, 13) for c in a[:ea]):
            return False
        self.strings += 1
        return True

    def unify(self, eo, es):
        for _ in range(400):
            r = self.ren(es)
            d = self.diff(eo, r)
            if d is None:
                return True
            if not self.learn(d):
                return False
        return False

    def same(self, eo, es):
        return self.ren(es) == eo

    # --- effects
    def canon(self, effs):
        """Canonical topological order of an effect list (node ids), by dependence."""
        n = len(effs)
        deps = [[] for _ in range(n)]
        for j in range(n):
            for i in range(j):
                if conflict(effs[i], effs[j], self.escape):
                    deps[j].append(i)
        done, order = set(), []
        while len(order) < n:
            ready = [j for j in range(n) if j not in done and all(i in done for i in deps[j])]
            j = min(ready, key=lambda k: effs[k])
            done.add(j)
            order.append(effs[j])
        return order

    def mask_calls(self, effs, mine, ref):
        """callargs effects keep only the registers the ORIGINAL's callee may read (its liveness
        over-approximates the true read-set). Our callee's read-set is not consulted: it is only
        as right as our callee is, and an audit mutant that stubbed our callee to `ret` and changed
        the caller's ecx stayed proven under the former intersection rule. The x87 stack kid is
        always kept."""
        out = []
        for x in effs:
            if INFO[x][0] == "callargs" and x in mine:
                n = INFO[x][1][0]
                keep = set(mine[x])
                for y, inp in ref.items():
                    if INFO[y][1][0] == n:
                        keep = set(inp)
                kids = INFO[x][2]
                x = mk("callargs", (n,), tuple(k if r in keep else mk("undef") for k, r in zip(kids, ARG_REGS)) + kids[len(ARG_REGS):])
            out.append(x)
        return out

    def cmp_effects(self, eo, es, info_o=None, info_s=None):
        if info_o is not None:
            eo = self.mask_calls(eo, info_o, info_o)
            es = self.mask_calls(es, info_s, info_o)
        for _ in range(400):
            if len(eo) != len(es):
                raise Unproven(f"effect count {len(eo)} against {len(es)}")
            co = self.canon(eo)
            cs = self.canon([self.ren(x) for x in es])
            if co == cs:
                return
            um_o = list((collections.Counter(co) - collections.Counter(cs)).elements())
            um_s = list((collections.Counter(cs) - collections.Counter(co)).elements())
            learned = False
            for strict in (True, False):
                for x in um_o:
                    for y in um_s:
                        if INFO[x][0] != INFO[y][0]:
                            continue
                        if strict and INFO[x][0] == "st" and (INFO[x][1] != INFO[y][1]
                                                              or self.ren(INFO[y][2][1]) != INFO[x][2][1]):
                            continue  # first pair stores of the same value (a cell move)
                        d = self.diff(x, y)
                        if d is not None and d[0] != "x" and self.learn(d):
                            learned = True
                            break
                    if learned:
                        break
                if learned:
                    break
            if not um_o and not um_s:
                raise Unproven("the same effects in an order that matters (conflicting stores/calls exchanged)")
            if not learned:
                raise Unproven(f"effect differs: {describe(um_o[0])}  /  {describe(um_s[0])}")
        raise Unproven("effect comparison did not converge")

    # --- one block pair
    def prove(self):
        """Learn the slot and constant maps in a first pass, then re-run the whole proof with
        the maps frozen: a pair learned late must also hold for everything compared earlier."""
        self.frozen = False
        self.learned_log = 0
        self.run()
        self.frozen = True
        snap_maps = (dict(self.sigma), dict(self.gamma))
        self.memo.clear()
        self.run()
        if (self.sigma, self.gamma) != snap_maps:
            raise Unproven("internal: maps changed in the verification pass")

    def run(self):
        o, s = self.o, self.s
        if len(o.blocks) != len(s.blocks):
            raise Unproven(f"{len(o.blocks)} blocks against {len(s.blocks)}")
        for b in range(len(o.blocks)):
            if o.kind[b] != s.kind[b] or o.succ[b] != s.succ[b]:
                raise Unproven(f"block {b}: control-flow shape differs "
                               f"({o.kind[b]}{o.succ[b]} / {s.kind[b]}{s.succ[b]})")
        live = o.liveness()
        self.live = live
        self.flags_live = [a or b for a, b in zip(o.flags_live_in(), s.flags_live_in())]
        entry = {}  # block -> dict(o=entry, s=entry, phi=map)
        regs0 = {r: mk("in", (0, r)) for r in R32 if r != "esp"}
        self.phi = {}
        self.entry_esp = {0: (const(0), const(0))}
        e_o = {"regs": dict(regs0, esp=ESP0), "flags": mk("flin", (0,))}
        e_s = {"regs": dict(regs0, esp=ESP0), "flags": mk("flin", (0,))}
        self.entries = {0: (e_o, e_s)}
        self.phi[0] = {r: r for r in R32 if r != "esp"}
        self.frame_o, self.frame_s = [], []
        self.taken_o, self.taken_s = set(), set()
        self.callesp_o, self.callesp_s = [], []
        self.stats = collections.Counter()
        for b in o.rpo:
            if b not in self.entries:
                raise Unproven(f"block {b}: no processed predecessor")
            try:
                self.block(b)
            except Unproven as e:
                raise Unproven(f"block {b} ({o.insns[o.blocks[b][0]].address:#x}/"
                               f"{s.insns[s.blocks[b][0]].address:#x}): {e}")
        self.check_frame()

    def block(self, b):
        o, s = self.o, self.s
        e_o, e_s = self.entries[b]
        ro = Exec(o, "o", b, e_o, self).run()
        rs = Exec(s, "s", b, e_s, self).run()
        self.frame_o += ro.frame
        self.frame_s += rs.frame
        self.callesp_o += ro.callesp
        self.callesp_s += rs.callesp
        self.taken_o |= ro.taken
        self.taken_s |= rs.taken
        self.stats["effects"] += len(ro.effects)
        self.stats["insns"] += len(o.blocks[b])
        self.cmp_effects(ro.effects, rs.effects, ro.callinfo, rs.callinfo)
        kind = o.kind[b]
        if kind == "jcc":
            self.branch(b, ro, rs)
        if kind in ("ret", "tail"):
            self.ret(b, ro, rs, kind)
            return
        for t in o.succ[b]:
            self.exit_to(b, t, ro, rs)

    def branch(self, b, ro, rs):
        co, cs_ = self.o.cond[self.cond_index(self.o, b)], self.s.cond[self.cond_index(self.s, b)]
        fo, fs = ro.flags, rs.flags
        if fo is None or fs is None:
            raise Unproven("branch on undefined flags")
        pairs = [(cs_, fs)]
        op, params, kids = INFO[fs]
        if op == "fl" and params[0] == "cmp" and cs_ in CC_SWAP:
            pairs.append((CC_SWAP[cs_], mk("fl", params, (kids[1], kids[0]))))
        for c, f in pairs:
            if c == co and self.unify(fo, f):
                return
        raise Unproven(f"branch condition j{co} on {describe(fo)} against j{cs_} on {describe(fs)}")

    def cond_index(self, f, b):
        return sum(1 for x in range(b) if f.kind[x] == "jcc")

    def ret(self, b, ro, rs, kind="ret"):
        for r in ("eax", "edx", "ebx", "esi", "edi", "ebp") if kind == "ret" else ("ebx", "esi", "edi", "ebp"):
            if not self.unify(ro.regs[r], rs.regs[r]):
                raise Unproven(f"register {r} at ret: {describe(ro.regs[r])}  /  {describe(rs.regs[r])}")
        no, ns = ro.fnorm, rs.fnorm
        if no[0] != ns[0] or len(no[1]) != len(ns[1]) or not all(self.unify(x, y) for x, y in zip(no[1], ns[1])):
            raise Unproven(f"x87 stack at ret: {[describe(x) for x in no[1]]} / {[describe(x) for x in ns[1]]}")
        last = lambda f: f.insns[f.blocks[b][-1]]
        pop_o = last(self.o).operands[0].imm if kind == "ret" and last(self.o).operands else 0
        pop_s = last(self.s).operands[0].imm if kind == "ret" and last(self.s).operands else 0
        if pop_o != pop_s:
            raise Unproven("ret N differs")
        for side, res in (("orig", ro), ("ours", rs)):
            if res.regs["esp"] != ESP0:
                raise Unproven(f"{side}: esp at ret is {describe(res.regs['esp'])}, not the entry esp "
                               f"(a callee's `ret N` unknown or an unbalanced push)")

    def exit_to(self, b, t, ro, rs):
        live = self.live[t]
        phi = self.phi.get(t)
        fresh = phi is None
        if fresh:
            phi, used = {}, set()
        for r in sorted(live):
            eo = ro.regs[r]
            if not fresh:
                if not self.unify(eo, rs.regs[phi[r]]):
                    raise Unproven(f"block {b} -> {t}: {r} (mapped to {phi[r]}) is {describe(eo)} in the original "
                                   f"but {describe(rs.regs[phi[r]])} in ours")
                continue
            order = [r] + [x for x in R32 if x not in (r, "esp")]
            pick = None
            for c in order:
                if c not in used and self.same(eo, rs.regs[c]):
                    pick = c
                    break
            if pick is None:
                for c in order:
                    if c not in used and self.unify(eo, rs.regs[c]):
                        pick = c
                        break
            if pick is None:
                raise Unproven(f"block {b} -> {t}: no register of ours holds the original's {r} = {describe(eo)}")
            phi[r] = pick
            used.add(pick)
        if self.flags_live[t]:
            if ro.flags is None or rs.flags is None or not self.unify(ro.flags, rs.flags):
                raise Unproven(f"block {b} -> {t}: the flags read in block {t} differ at the exit of block {b}")
        # the x87 stack and esp
        no, ns = ro.fnorm, rs.fnorm
        if no[0] != ns[0] or len(no[1]) != len(ns[1]) or not all(self.unify(x, y) for x, y in zip(no[1], ns[1])):
            raise Unproven(f"block {b} -> {t}: x87 stack {[describe(x) for x in no[1]]} / {[describe(x) for x in ns[1]]}")
        esp = (ro.regs["esp"], rs.regs["esp"])
        if t in self.entries:
            eo_, es_ = self.entries[t]
            if eo_["regs"]["esp"] != esp[0] or es_["regs"]["esp"] != esp[1]:
                raise Unproven(f"block {b} -> {t}: stack depth differs between paths")
            return
        self.phi[t] = phi
        inv = {v: k for k, v in phi.items()}
        eo = {"regs": {}, "flags": mk("flin", (t,))}
        es = {"regs": {}, "flags": mk("flin", (t,))}
        for r in R32:
            if r == "esp":
                eo["regs"][r], es["regs"][r] = esp
                continue
            if r in phi:
                eo["regs"][r] = mk("in", (t, r))
            else:
                eo["regs"][r] = mk("dead", (t, r, "o"))
            es["regs"][r] = mk("in", (t, inv[r])) if r in inv else mk("dead", (t, r, "s"))
        # an x87 value in the entry stack is a symbol of the block, not carried as an expression
        # (x87 entry symbols fin(t, k) are shared by both sides; their exit values were proven equal)
        self.entries[t] = (eo, es)

    def check_frame(self):
        """The learned slot map must be one bijection of the stack cells in use."""
        def cells(accs, rename):
            out = {}
            for a, w in accs:
                t, c = decomp(rename(a))
                if set(t) != {ESP0}:
                    out.setdefault(("indexed", sx(c, 32)), set()).add(w)
                    continue
                out.setdefault(sx(c, 32), set()).add(w)
            return out
        if not self.sigma:
            return  # identity: the effects and loads compared equal at the same offsets
        if self.escape:
            # A frame address escapes (lea/push of esp, esp in a register, an ebp frame): a callee
            # or a stored pointer may reach any cell, including ones this function never touches
            # itself, so the cell set below is not the object extent and the map can't be checked.
            # Second audit: `lea eax,[esp+0x4c]` changed to +0x48 in NuGScnShadowReceivers (the
            # pointer handed to the initialising callee, with the consumer's lea unchanged) stayed
            # PROVEN under the former neighbour rule: the only trace of the object was the lea'd
            # value, and two address-taken offsets collapsed onto one after the map.
            raise Unproven("stack cells renamed while a frame address escapes")
        co = cells(self.frame_o, lambda a: a)
        cs_ = cells(self.frame_s, self.ren)
        if any(isinstance(k, tuple) for k in list(co) + list(cs_)) and self.sigma:
            raise Unproven("indexed frame access with moved stack cells")
        if set(co) != set(cs_) or any(co[k] != cs_[k] for k in co):
            only = sorted((set(co) ^ set(cs_)), key=str)[:4]
            raise Unproven(f"stack cells differ after the learned map (cells {only})")
        # each side: cells are equal or disjoint (no partial overlap), and our map is injective
        for name, cells_ in (("original", co), ("ours", cs_)):
            keys = sorted(k for k in cells_ if not isinstance(k, tuple))
            for i, k in enumerate(keys):
                if len(cells_[k]) != 1:
                    raise Unproven(f"{name}: stack cell {k:+#x} accessed with several widths")
                if i and keys[i - 1] + next(iter(cells_[keys[i - 1]])) > k:
                    raise Unproven(f"{name}: stack cells {keys[i - 1]:+#x} and {k:+#x} overlap")
        # a callee reads its stack arguments by position: cells at or above esp at a call (a
        # 64-byte window, the argument area) must not be renamed
        def windows(vals, image):
            out = []
            for v, tgt in vals:
                t, c = decomp(v)
                if set(t) == {ESP0}:
                    # the callee's known argument size may widen the 64-byte window, never shrink it
                    n = 64 if tgt is None else max(64, om.callee_pop(image, tgt) or 0, call_argbytes(image, tgt) or 0)
                    out.append((sx(c, 32), n))
            return out
        wo, ws = windows(self.callesp_o, self.o.image), windows(self.callesp_s, self.s.image)
        for s_off, o_off in self.sigma.items():
            so = sx(s_off, 32)
            oo = sx(o_off, 32)
            if so != oo and (any(e <= so < e + n for e, n in ws) or any(e <= oo < e + n for e, n in wo)):
                raise Unproven(f"a renamed stack cell ({so:+#x} -> {oo:+#x}) lies in a call's argument area")
        offs_s = {sx(decomp(a)[1], 32) for a, w in self.frame_s if set(decomp(a)[0]) == {ESP0}}
        mapped = {sx(decomp(self.ren(lin({ESP0: 1}, c)))[1], 32) for c in offs_s}
        if len(mapped) != len(offs_s):
            raise Unproven("the learned slot map is not injective on our cells")
        # gamma and sigma must stay injective as learned (checked on insertion)


def conflict(a, b, escape):
    """True when effects a (earlier) and b may not be exchanged."""
    oa, pa, ka = INFO[a]
    ob, pb, kb = INFO[b]
    if oa != "st" or ob != "st":
        for x, y in ((a, b), (b, a)):
            if INFO[x][0] == "st" and arg_cell(INFO[x][2][0], escape):
                return False
        return True
    return may_alias(ka[0], pa[0], kb[0], pb[0], escape)


def rebuild(op, params, kids):
    """Re-create a node after its children were renamed (re-sorts commutative operands)."""
    if op == "ver":
        kids = (kids[0],) + tuple(sorted(kids[1:]))
    return mk(op, params, kids)


def describe(e, depth=0):
    op, params, kids = INFO[e]
    if op == "c":
        return f"{params[0]:#x}"
    if op == "in":
        return f"{params[1]}@b{params[0]}"
    if op == "esp0":
        return "esp0"
    if op == "lin":
        parts = []
        for k, c in zip(kids, params[1]):
            parts.append((f"{sx(c, 32)}*" if c != 1 else "") + describe(k, depth + 1))
        if params[0]:
            parts.append(f"{sx(params[0], 32):+#x}")
        return "(" + " + ".join(parts) + ")"
    if depth > DESCRIBE_DEPTH:
        return op + "(..)"
    inner = ",".join([str(x) for x in params] + [describe(k, depth + 1) for k in kids])
    return f"{op}({inner})"


# ---------------------------------------------------------------- driver
class Patched:
    """Our image with some bytes overwritten (for --selftest's mutations)."""

    def __init__(self, base, patch):
        self.base, self.patch = base, patch
        self.sections = base.sections

    def read(self, va, n):
        data = bytearray(self.base.read(va, n))
        for a, b in self.patch.items():
            if va <= a < va + n:
                data[a - va] = b
        return bytes(data)

    def section(self, va):
        return self.base.section(va)

    def in_rdata(self, va):
        return self.base.in_rdata(va)


class Ctx:
    def __init__(self):
        self.report = {e["address"]: e for e in json.load(open(ROOT / "build" / "report.json"))["data"]}
        entries = list(self.report.values())
        self.orig_img, self.ours_img = om.Image(om.ORIG), om.Image(om.RECOMP)
        gvars = om.variables()
        ext = om.extents(gvars)
        folded = om.folded_functions(self.orig_img, self.ours_img)
        self.callees = om.FoldedCallees(self.orig_img, self.ours_img, gvars, ext, folded, entries)
        self.sizes = {int(r["address"], 16): int(r["size"]) for r in csv.DictReader(open(om.FUNCS))}
        self.map = our_sizes()
        SIZE_OF[id(self.orig_img)] = lambda va: self.sizes.get(va)
        SIZE_OF[id(self.ours_img)] = self.our_size

    def our_size(self, ra):
        i = bisect.bisect_right(self.map, ra)
        if i >= len(self.map):
            return None
        data = self.ours_img.read(ra, self.map[i] - ra)
        return len(data.rstrip(b"\xcc\x90"))


def check(ctx, addr, verbose=False, patch=None):
    """(True, summary) when proven, (False, reason) otherwise."""
    e = ctx.report.get(f"{addr:#x}")
    if e is None or not e.get("recomp") or e.get("stub"):
        return False, "not in the report (no matched function of ours)"
    ra = int(e["recomp"], 16)
    size, osz = ctx.our_size(ra), ctx.sizes.get(addr)
    if not size or not osz:
        return False, "no size for one side"
    try:
        o = Func(ctx.orig_img, addr, max(osz, size) + 0x20, "orig")
        img = ctx.ours_img
        if patch:
            img = Patched(ctx.ours_img, patch)
            SIZE_OF[id(img)] = ctx.our_size
            _INPUTS.clear()
            _ARGBYTES.clear()
        s = Func(img, ra, size, "ours")
        p = Prover(o, s, ctx.callees, addr, ra)
        p.prove()
    except Unproven as ex:
        return False, str(ex)
    except RecursionError:
        return False, "recursion limit"
    except Exception as ex:  # an unmodelled operand (a segment register, ...) must not end a scan
        return False, f"internal error, {type(ex).__name__}: {ex}"
    regmaps = collections.Counter()
    for t, phi in p.phi.items():
        for r in p.live[t]:
            if phi.get(r) != r:
                regmaps[f"{r}->{phi[r]}"] += 1
    info = (f"{len(o.blocks)} blocks, {p.stats['insns']} insns, {p.stats['effects']} effects; "
            f"stack cells moved {len([1 for a, b in p.sigma.items() if a != b])}, "
            f"constants paired {len(p.gamma)} ({p.strings} string literals by content), register renames {dict(regmaps) or 'none'}")
    if verbose:
        info += "\n    slot map (ours->orig): " + ", ".join(f"{sx(a, 32):+#x}->{sx(b, 32):+#x}" for a, b in sorted(p.sigma.items()))
        info += "\n    per-block register map (orig->ours, live regs): " + "; ".join(
            f"b{t}: " + ",".join(f"{r}->{p.phi[t][r]}" for r in sorted(p.live[t]) if p.phi[t][r] != r)
            for t in sorted(p.phi) if any(p.phi[t].get(r) != r for r in p.live[t]))
    return True, info


def rw(f, ins):
    """(register reads, register writes, memory read?, memory write?, x87?) of one instruction,
    over-approximated (32-bit parents plus eflags)."""
    cs = f.cs
    reads, writes = ins.regs_access()
    rd = {ins.reg_name(r) for r in reads}
    wr = {ins.reg_name(r) for r in writes}
    rd = {SUB[n][0] if n in SUB else n for n in rd}
    wr = {SUB[n][0] if n in SUB else n for n in wr}
    mem_r = mem_w = False
    mems = []
    m = ins.mnemonic
    read_only = m in ("cmp", "test", "push", "imul", "mul", "div", "idiv", "call", "jmp", "movzx", "movsx", "bt") \
        or (m.startswith("f") and not m.startswith(("fst", "fist", "fnst", "fbstp")))
    for k, op in enumerate(ins.operands):
        if op.type == cs.x86.X86_OP_REG:
            n = ins.reg_name(op.reg)
            if n in SUB and (op.access & 1 or op.access == 0):
                rd.add(SUB[n][0])
        elif op.type == cs.x86.X86_OP_MEM:
            for r in (op.mem.base, op.mem.index):
                if r:
                    rd.add(ins.reg_name(r))
            if m != "lea":
                mem_r = True
                mems.append((op.mem.base, op.mem.index, op.mem.scale, op.mem.disp, op.size))
                if k == 0 and not read_only:
                    mem_w = True
    if ins.mnemonic in ("push", "call"):
        mem_w = True
    if ins.mnemonic in ("pop", "ret"):
        mem_r = True
    if ins.mnemonic.startswith("rep") or ins.mnemonic in ("movsd", "stosd", "movsb", "stosb"):
        mem_r = mem_w = True
    return rd, wr, mem_r, mem_w, ins.mnemonic.startswith("f"), mems


def independent(f, a, b):
    ra, wa, mra, mwa, xa, ma = rw(f, a)
    rb, wb, mrb, mwb, xb, mb = rw(f, b)
    if xa and xb:
        return False
    if (wa & (rb | wb)) or (wb & ra):
        return False
    if (mwa and (mrb or mwb)) or (mwb and (mra or mwa)):
        # a write: independent only when every pair of operands is the same base+index with
        # disjoint displacements (and not a push/pop/string/call, whose address is implicit)
        if a.mnemonic in ("push", "pop", "call") or b.mnemonic in ("push", "pop", "call") or \
                a.mnemonic.startswith("rep") or b.mnemonic.startswith("rep") or not ma or not mb:
            return False
        for x in ma:
            for y in mb:
                if x[:3] != y[:3] or not (x[3] + x[4] <= y[3] or y[3] + y[4] <= x[3]):
                    return False
    return True


def selftest(ctx, count, per, seed):
    """Mutation tests on exact functions of our build: (1) swapping two adjacent instructions
    of a block (independent ones must stay PROVEN, dependent ones should become UNPROVEN);
    (2) flipping a condition, an immediate, a displacement or a register field (must be
    UNPROVEN)."""
    import random
    rng = random.Random(seed)
    base = []
    for k, e in ctx.report.items():
        if e.get("matching") == 1.0 and e.get("recomp") and not e.get("stub") and 60 <= ctx.sizes.get(int(k, 16), 0) <= 500:
            base.append(int(k, 16))
    rng.shuffle(base)
    stats = collections.Counter()
    odd = []
    done = 0
    for addr in base:
        if done >= count:
            break
        ok, _ = check(ctx, addr)
        if not ok:
            continue
        done += 1
        e = ctx.report[f"{addr:#x}"]
        ra = int(e["recomp"], 16)
        f = Func(ctx.ours_img, ra, ctx.our_size(ra), "ours")
        pairs = []
        for blk in f.blocks:
            for x, y in zip(blk, blk[1:]):
                a, b = f.insns[x], f.insns[y]
                if any(i.mnemonic in ("call", "ret", "nop") or i.mnemonic.startswith("j") for i in (a, b)):
                    continue
                pairs.append((a, b))
        rng.shuffle(pairs)
        for a, b in pairs[:per]:
            patch = {a.address + k: v for k, v in enumerate(bytes(b.bytes) + bytes(a.bytes))}
            ind = independent(f, a, b)
            ok2, why = check(ctx, addr, patch=patch)
            key = ("swap independent" if ind else "swap dependent", "PROVEN" if ok2 else "UNPROVEN")
            stats[key] += 1
            if (ind and not ok2) or (not ind and ok2):
                odd.append((key, addr, f"{a.mnemonic} {a.op_str} ; {b.mnemonic} {b.op_str}", why[:140]))
        muts = []
        for ins in f.insns:
            raw = bytes(ins.bytes)
            m = ins.mnemonic
            if m in ("ret", "nop") or ins.mnemonic == "call":
                continue
            if m.startswith("j") and m != "jmp":
                if raw[0] == 0x0f:
                    muts.append((ins, 1, raw[1] ^ 1, "flip condition"))
                else:
                    muts.append((ins, 0, raw[0] ^ 1, "flip condition"))
                continue
            if m == "jmp":
                continue
            if ins.disp_offset and ins.op_str.count("[") and ins.disp_size:
                muts.append((ins, ins.disp_offset, raw[ins.disp_offset] ^ 4, "change a displacement"))
            if ins.imm_offset and ins.imm_size:
                muts.append((ins, ins.imm_offset, raw[ins.imm_offset] ^ 4, "change an immediate"))
            if ins.modrm_offset and any(o.type == 1 for o in ins.operands) and not m.startswith("f"):
                muts.append((ins, ins.modrm_offset, raw[ins.modrm_offset] ^ 0x08, "change a register field"))
            # x87 (the audit's classes): st(i) of a register form, fsub<->fsubr / fdiv<->fdivr,
            # and a `call ; fstp st(0)` whose pop is removed (an x87 stack leak)
            if m.startswith("f") and ins.operands and all(o.type == 1 for o in ins.operands) and len(raw) == 2:
                muts.append((ins, 1, raw[1] ^ 1, "x87 st(i) changed"))
            if m in ("fsub", "fsubp", "fsubr", "fsubrp", "fdiv", "fdivp", "fdivr", "fdivrp"):
                muts.append((ins, 1, raw[1] ^ 0x08, "fsub/fdiv reversed"))
            k = f.index[ins.address]
            if m == "fstp" and ins.op_str == "st(0)" and k and f.insns[k - 1].mnemonic == "call":
                muts.append((ins, 0, 0x90, "x87 return not popped"))  # dd d8 -> nop + clc (both flag-only)
        rng.shuffle(muts)
        for ins, off, val, kind in muts[:per]:
            patch = {ins.address + off: val}
            if kind == "x87 return not popped":
                patch[ins.address + 1] = 0xF8  # clc: the flags are undefined after the call anyway
            ok2, why = check(ctx, addr, patch=patch)
            stats[(kind, "PROVEN" if ok2 else "UNPROVEN")] += 1
            if ok2:
                odd.append(((kind, "PROVEN"), addr, f"{ins.address:#x} {ins.mnemonic} {ins.op_str}", why[:100]))
        # our callee stubbed to `ret` with the caller's ecx changed before it: the verdict must
        # rest on the ORIGINAL callee's read-set (the audit found it leaning on ours)
        for blk in f.blocks:
            idx = list(blk)
            for k, i in enumerate(idx):
                ins = f.insns[i]
                if ins.mnemonic != "call" or bytes(ins.bytes)[0] != 0xE8 or om.callee_pop(ctx.ours_img, ins.operands[0].imm) != 0:
                    continue
                for j in reversed(idx[:k]):
                    w = f.insns[j]
                    raw = bytes(w.bytes)
                    if w.mnemonic == "mov" and raw[0] == 0x8B and len(raw) == 2 and w.operands[0].type == 1 and \
                            w.reg_name(w.operands[0].reg) == "ecx" and w.operands[1].type == 1:
                        src = w.reg_name(w.operands[1].reg)
                        alt = "esi" if src != "esi" else "edi"
                        patch = {w.address + 1: 0xC0 | (1 << 3) | R32.index(alt), ins.operands[0].imm: 0xC3}
                        ok2, why = check(ctx, addr, patch=patch)
                        orig_reads = call_inputs(ctx.orig_img, ctx.callees.orig_of.get(ins.operands[0].imm, 0))
                        kind = "stubbed callee, ecx changed" + ("" if "ecx" in orig_reads else " (orig ignores ecx)")
                        stats[(kind, "PROVEN" if ok2 else "UNPROVEN")] += 1
                        if ok2 and "ecx" in orig_reads:
                            odd.append(((kind, "PROVEN"), addr, f"{w.address:#x} mov ecx, {src} -> {alt}; callee {ins.operands[0].imm:#x} := ret", why[:100]))
                        break
                    if "ecx" in {w.reg_name(r) for r in w.regs_access()[1]} or w.mnemonic == "call":
                        break
    print(f"{done} exact functions mutated")
    for k in sorted(stats):
        print(f"  {k[0]:26s} {k[1]:9s} {stats[k]}")
    for o in odd:
        print("  CHECK", o)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("addrs", nargs="*")
    ap.add_argument("--scan", action="store_true")
    ap.add_argument("--list", default=str(AUDIT))
    ap.add_argument("--exact", type=int, default=0)
    ap.add_argument("-v", action="store_true")
    ap.add_argument("--selftest", type=int, default=0, help="mutation tests on N exact functions")
    ap.add_argument("--per", type=int, default=6)
    ap.add_argument("--seed", type=int, default=1)
    a = ap.parse_args()
    ctx = Ctx()
    if a.selftest:
        selftest(ctx, a.selftest, a.per, a.seed)
        return
    addrs = [int(x, 16) for x in a.addrs]
    if a.scan:
        addrs += [int(r["addr"], 16) for r in csv.DictReader(open(a.list), delimiter="\t")]
    if a.exact:
        addrs += [int(k, 16) for k, e in ctx.report.items()
                  if e.get("matching") == 1.0 and e.get("recomp") and not e.get("stub")
                  and 40 <= ctx.sizes.get(int(k, 16), 0) <= 600][:a.exact]
    proven = 0
    for ad in addrs:
        ok, why = check(ctx, ad, a.v)
        name = ctx.report.get(f"{ad:#x}", {}).get("name", "?")
        proven += ok
        print(f"{ad:#x} {name}: {'PROVEN' if ok else 'UNPROVEN'}: {why}")
    if len(addrs) > 1:
        print(f"{proven} of {len(addrs)} proven")


if __name__ == "__main__":
    main()


# ---------------------------------------------------------------- counting: same code
# A PROVEN function counts as an effective match (tools/progress.py) only when, beyond being
# equivalent, it is the same code in the sense the progress page uses ("register/ordering
# differences, or addresses reccmp can't name"). Both whole functions are decoded (the
# original over its Ghidra extent, ours over our symbol's extent; reccmp's diff reads the
# original only over our length, so it can hide the original's tail) and their instructions
# normalised: registers, immediates, displacements, x87 stack positions and branch/call targets
# named generically (the proof has already paired them). The two multisets must be equal except
# for register copies and x87 stack copies (`mov R, R`, `fxch`, `fld st(N)`, `fstp st(N)`).
# Different instruction forms (a load folded into `test mem, imm`, `inc mem`, `lea` for
# `mov+add`, `pop ecx` for `add esp, 4`) are equivalent but not the same code: they stay in the
# separate "equivalent" line. The 2026-12-03 second audit classified the 44 PROVEN functions the
# same way (37 same code, 7 instruction selection); this rule is one stricter (RowMoveWander).
SAME_CODE_EXTRA = re.compile(r"^(mov R, R|fxch( st\(N\))?|fld st\(N\)|fstp st\(N\))$")
_REGS = (r"\b(e?[abcd]x|[abcd][lh]|e?[sd]i|e?[sb]p|[sd]il|[sb]pl)\b")


def shape_norm(ins):
    m, ops = ins.mnemonic, ins.op_str
    if m == "call" or m.startswith("j") or m.startswith("loop"):
        return f"{m} T"
    ops = re.sub(r"st\(\d\)", "st(N)", ops)
    ops = re.sub(_REGS, "R", ops)
    ops = re.sub(r"-?\b(0x[0-9a-f]+|\d+)\b", "IMM", ops)
    return f"{m} {ops}".strip()


def same_code(ctx, addr):
    """True when addr's whole code differs from ours only in naming, order and copies."""
    e = ctx.report.get(f"{addr:#x}")
    if e is None or not e.get("recomp"):
        return False
    ra = int(e["recomp"], 16)
    osz, rsz = ctx.sizes.get(addr), ctx.our_size(ra)
    if not osz or not rsz:
        return False
    try:
        # The reachable code, as the proof decodes it (Ghidra's extent can stop short of a
        # shared epilogue).
        o = Func(ctx.orig_img, addr, max(osz, rsz) + 0x20, "orig")
        r = Func(ctx.ours_img, ra, rsz, "ours")
    except Exception:
        return False
    bo = collections.Counter(shape_norm(i) for i in o.insns)
    br = collections.Counter(shape_norm(i) for i in r.insns)
    extra = list(((bo - br) + (br - bo)).elements())
    return all(SAME_CODE_EXTRA.match(x) for x in extra)
