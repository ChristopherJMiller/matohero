#!/usr/bin/env python3
"""Where does NaN go? Compare every x87 compare-and-branch between the original and our build.

  tools/nanarm.py 0x53b090 [0x473230 ...] [--all] [--fresh] [--cache DIR]
  tools/nanarm.py --batch ADDRS.txt [--ranked OUT.txt] [--detail OUT.txt] [--fresh]
  tools/nanarm.py --selftest                                         (tools/nanarm_test.py)

`if (a <= b)` and `if (!(a > b))` agree for ordered values and disagree for NaN, and so do
`if (a < b) X else Y` and `if (!(a >= b)) X else Y`. The compiled branch shows which was written:
an x87 compare leaves one of four outcomes in the status word, LT (st0 < operand, C0), EQ (C3),
GT (none) or UN (unordered: C0 = C2 = C3 = 1), and the test and jump that follow split the four
into "jump" and "fall through". Which ordered outcomes are on UN's side of that split does not
depend on the block layout (inverting the jump and exchanging the arms keeps it), so it can be
compared between the two builds whatever their layout. This tool does that.

It runs on tools/fgroup.py: one reccmp load for all addresses (the same cache, build/scratch/fg/),
fgroup's x87 stack simulation for each compare's two operand trees, and its operand names and
frame-slot mapping to pair the original's compares with ours (fgroup.judge with keep = compares).

The consumer of a compare is found by following the status from the compare on, straight down
(an unconditional `jmp` is followed):
  1. in the FPU status word until `fnstsw ax` (other x87 and integer work in between is passed
     over; another compare, a call, a return or a conditional jump first: not found; `fnstsw` to
     memory: stored);
  2. in ah, each outcome's value being known (LT 0x01, EQ 0x40, GT 0x00, UN 0x45), through
     `test ah, K`, `and ah, K`, `cmp ah, K`, `xor ah, K`, `sahf` (and `test ax/eax, K00`), which
     give each outcome's ZF, PF, CF, SF; instructions that touch neither eax nor the flags are
     passed over, a `mov eax` after the test too (ah is dead then, the flags hold the result);
  3. at the conditional jump, whose condition is evaluated for each outcome: the jump set.
  `fcomi`-family compares start at 3 with ZF, PF, CF as the CPU sets them.
A mask outside C0|C2|C3 (0x45), a `cmp ah` without a mask before it, a jump on a flag the test
does not define: not found. `setcc`/`cmovcc`/`sbb`/`adc` on the flags: reported as `setcc`, not
judged. Any other read of eax while it holds the status (`mov ecx, eax`, `test cl, ah`): `stored`.
After the jump both successors are followed until the flags and ah are dead: a second
conditional jump on the same flags, or a second test of ah: reported as `twice`, not judged.
A conditional jump on other flags before the status is tested (MSVC hoists `fnstsw ax` above an
integer test's `je`, or tests ah before a later `fnstsw`) is followed both ways: one way consumes
the status: that consumer; both do: `twice`, with each way's consumer kept: when both sides are
`twice` with the same partitions (as a multiset; the ways are not paired) the pair is SAME, else
DIFFERENT. `test cl, ah` with cl known (a `mov cl, K` or `xor` before it in the straight-line code,
or the fall-through of `cmp ecx, K; jne`, no jump target or call in between) is `test ah, K`.

The partition is written as the ordered outcomes on UN's side, a subset of {LT, EQ, GT}, in
terms of `a cmp b` with a = st0 and b = the operand (`fcompp`, `fcomp st(1)`: b = st(1); `ftst`:
b = 0.0). The other ordered outcomes are the relation NaN fails:

  form                      jump on        UN's side   NaN fails      inverse jump
  test ah, 0x41; jne        LT EQ UN       LT EQ       a > b          je   (jump on GT)
  test ah, 5;    jp         EQ GT UN       EQ GT       a < b          jnp  (jump on LT)
  test ah, 1;    jne        LT UN          LT          a >= b         je   (jump on EQ GT)
  test ah, 0x41; jp         GT UN          GT          a <= b         jnp  (jump on LT EQ)
  test ah, 0x44; jp         LT GT UN       LT GT       a == b         jnp  (jump on EQ)
  test ah, 0x40; jne        EQ UN          EQ          a < b or a > b je   (jump on LT GT)
  and ah, 0x41; cmp ah, 1; je   LT         EQ GT       a < b          jne
  sahf; ja  (jump on GT)    GT             LT EQ       a > b          jbe  (jump on LT EQ UN)
  sahf; jae (jump on EQ GT) EQ GT          LT          a >= b         jb   (jump on LT UN)
  sahf; jp  (jump on UN)    UN             none        (unordered test)
So `test ah, 5; jp` and `test ah, 1; jne` test the same ordered relation, a < b, and send NaN to
opposite arms.

Reversed operands. fgroup's tree of a compare is (cmp, st0, operand). The pair's two trees are
compared operand by operand with the names that paired them (frame slots mapped, then text): equal
in place = the same order; equal crosswise = reversed, and then our LT and GT are exchanged before
the two partitions are compared (our `b cmp a` jumping on GT is their `a cmp b` jumping on LT).
Neither: UNKNOWN (the operands' order is not determined).

Arms. A compare whose partition is the same on both sides is also checked at its arms: the first
ARMWALK instructions at the original's jump target and at its fall-through, as a bag (an unconditional
jmp followed, registers and memory operands blanked), against ours's at the same arm: its jump target
when its jump is the original's (jp against jp), its fall-through when it is the mirrored jump (jp
against jnp: the arms must have been exchanged). When that pairing differs in at least ARMMIN/10 of
the instructions and the crossed one ARMGAP times less, the pair is DIFFERENT (arms): the same NaN
arm, but the code the arm runs is the other one (ClosestPointsLineLine's `jnp` returning 1 where the
original's `jp` returns 1). Short arms (a store a jump skips) differ by too little to be told from
a different slot, and are not reported: read those by hand.

Verdict per paired compare:
  SAME       the same ordered outcomes on UN's side.
  DIFFERENT  not the same. `arms`: see above. `NaN only`: the ordered outcomes are split the same way on both sides,
             so only NaN changes arm: a `<` against a `!(>=)`. `test differs`: the ordered split
             differs too (`<` against `<=`, or two compares of the same operands paired wrongly).
  UNKNOWN    unpaired, a consumer not found, or not judged (`twice`, `setcc`, `stored`).
  SAME?, DIFFERENT?   a weak pair, kept apart from the counts above: two compares fgroup left
             unpaired whose operands read the same once registers, stack offsets and call numbers
             are blanked, paired where reccmp's diff aligned the two instructions (`weak:
             aligned`, either operand order) and otherwise in order (`weak: in order`). Check
             them by hand.
Compares fgroup's x87 model lost (`unparsed`: a stack carried over a join, a min/max select) are paired
too when reccmp's diff aligned the two and both read alike (`weak: unparsed, aligned`); the operands'
order comes from the x87 instructions before them (equal but for `fxch`: an odd difference reverses
a compare of two stack registers; for a compare against memory it must not differ), else UNKNOWN
(order). Their operands are not known: the trees printed are placeholders.
Several compares of the same operands are paired in order by fgroup; here, within such a group,
compares are first paired with one that has the same partition, the rest in order (`re-paired`).
An unpaired compare whose operands are those of compares on the other side with the same
partition is listed as `copy` (an unrolled or duplicated test), not counted in any verdict.
The operands' order comes from fgroup's names where it has them for both sides (also for
`unchanged` pairs: the same text with two pointers in each other's register is a reversed
compare), else from the text; a DIFFERENT that rests on the text while the names differ says so.

Output per address: `ADDR NAME: N compares paired, S SAME, D DIFFERENT (n NaN only), weak s SAME?
d DIFFERENT?, U UNKNOWN (a+b unpaired, c copies, j not judged), x+y unparsed` (paired counts the
weak pairs too; unparsed = compares fgroup's x87 model lost, original + ours), then the DIFFERENT
ones with both partitions (ours in the original's operand order), both addresses and our source
line, the UNKNOWN ones, and with --all the SAME ones. --batch prints one such line per function,
then the totals and the functions with DIFFERENT or DIFFERENT? compares, most `NaN only` first
(--ranked writes that list, with the details, to a file).

Limits:
  - fgroup's: a compare in a stretch it cannot model is `unparsed`: seen only when reccmp's diff
    aligned it with an unparsed one of ours; names take a loop's first iteration; operands are named
    by where they are read, not when;
  - the arm check is a bag of 10 instructions with memory blanked: it sees a swapped block of code,
    not a swapped value (`k = i; if (a < b) k = j` against the same with the two slots exchanged), and
    our function is cut at its first int3 after a ret, so a helper that follows it is not read;
  - only a compare paired by its operands is judged: `a - b` against 0 on one side and `a` against
    `b` on the other is unpaired, and so is a compare one side folded away or tests through integer
    code (a float's bits compared as an int);
  - the pairing within a group of compares with the same operands is by partition, not by place,
    so two tests of the same operands exchanged between two places are not seen;
  - the status is followed along one path; a consumer behind a conditional jump is not looked for;
  - `fcom` against `fucom` (a signalling difference only) is not reported;
  - which arm NaN takes is compared, not what the arms do: an arm that differs is reccmp's matter."""
import argparse
import collections
import difflib
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import fgroup  # noqa: E402
from fgroup import ROOT, canon, imm, render, signed, textkey  # noqa: E402

ORD = ("LT", "EQ", "GT")
OUT = ORD + ("UN",)
AH = {"LT": 0x01, "EQ": 0x40, "GT": 0x00, "UN": 0x45}  # C0 = 0x01, C2 = 0x04, C3 = 0x40
CBITS = 0x45
COMPARE = re.compile(r"^f(u?comi?p{0,2}|icomp?|tst|xam)$")
# cc -> (base condition, negated)
CC = {}
for _base, _yes, _no in (("e", "e z", "ne nz"), ("b", "b c nae", "ae nb nc"), ("be", "be na", "a nbe"),
                         ("p", "p pe", "np po"), ("s", "s", "ns"), ("l", "l nge", "ge nl"),
                         ("le", "le ng", "g nle"), ("o", "o", "no")):
    for _c in _yes.split():
        CC[_c] = (_base, False)
    for _c in _no.split():
        CC[_c] = (_base, True)
FLAGUSE = re.compile(r"^(set[a-z]+|cmov[a-z]+|sbb|adc|rcl|rcr|lahf|pushfd?)$")
NOFLAGS = re.compile(r"^(mov|movzx|movsx|lea|push|pop|xchg|not|nop|cdq|cwde|cbw|bswap|leave|set[a-z]+|cmov[a-z]+|"
                     r"(rep )?(movs|stos|lods)[bwd])$")
PUREWRITE = re.compile(r"^(mov|movzx|movsx|lea|pop|set[a-z]+)$")
EAXPART = ("eax", "ax", "ah")
EAXREAD = re.compile(r"\b(eax|ax|ah)\b")
REL = {frozenset(): "nothing (an unordered test)", frozenset(["LT"]): "a < b", frozenset(["LT", "EQ"]): "a <= b",
       frozenset(["GT"]): "a > b", frozenset(["EQ", "GT"]): "a >= b", frozenset(["EQ"]): "a == b",
       frozenset(["LT", "GT"]): "a < b or a > b", frozenset(ORD): "every ordered test"}


class Unknown(Exception):
    pass


def cond(cc, f):
    """Condition cc on flags f (a dict of Z, C, P, S, O: bool, or None when not determined)."""
    if cc not in CC:
        raise Unknown("j" + cc)
    base, neg = CC[cc]

    def g(k):
        if f[k] is None:
            raise Unknown("flag %sF is not determined" % k)
        return f[k]
    v = {"e": lambda: g("Z"), "b": lambda: g("C"), "be": lambda: g("C") | g("Z"), "p": lambda: g("P"),
         "s": lambda: g("S"), "l": lambda: g("S") != g("O"), "le": lambda: g("Z") | (g("S") != g("O")),
         "o": lambda: g("O")}[base]()
    return bool(v) != neg


def parity(v):
    return bin(v & 0xFF).count("1") % 2 == 0


def logic_flags(v):
    return dict(Z=(v & 0xFF) == 0, P=parity(v), C=False, S=bool(v & 0x80), O=False)


def sub_flags(a, k):
    r = (a - k) & 0xFF
    return dict(Z=r == 0, P=parity(r), C=a < k, S=bool(r & 0x80), O=bool((a ^ k) & (a ^ r) & 0x80))


def writes_flags(mn):
    return not (NOFLAGS.match(mn) or (mn.startswith("f") and "comi" not in mn) or mn.startswith("j"))


def writes_eax(mn, ops):
    if mn in ("call", "cbw", "popad", "cpuid", "rdtsc") or re.match(r"^(rep[a-z]* )?(lods|scas)", mn):
        return True
    if mn in ("mul", "imul", "div", "idiv") and len(ops) == 1:
        return True
    if mn == "xchg" and any(o in EAXPART for o in ops):
        return True
    return bool(ops) and ops[0] in EAXPART and mn not in fgroup.NOWRITE


def reads_eax(mn, ops):
    if not ops or mn.startswith("f"):
        return False
    if mn in ("xor", "sub") and len(ops) == 2 and ops[0] == ops[1]:
        return False
    rest = ops[1:] if PUREWRITE.match(mn) and "[" not in ops[0] else ops
    return any(EAXREAD.search(o) for o in rest)


def ah_test(mn, ops):
    """(mnemonic, mask on ah) when the instruction tests or masks the status word in eax, else None."""
    if mn == "sahf":
        return mn, None
    if mn in ("test", "and", "cmp", "xor", "or") and len(ops) == 2 and ops[0] in EAXPART:
        k = imm(ops[1])
        if k is None:
            return None
        if ops[0] != "ah":  # `test ax, 0x4100`
            if mn != "test" or k & ~(CBITS << 8) & 0xFFFFFFFF:
                return mn, -1
            k >>= 8
        return mn, k & 0xFF
    return None


REG8 = {"al": ("eax", "ax"), "cl": ("ecx", "cx"), "dl": ("edx", "dx"), "bl": ("ebx", "bx")}
REG8ALL = {"al": "eax", "ah": "eax", "cl": "ecx", "ch": "ecx", "dl": "edx", "dh": "edx", "bl": "ebx", "bh": "ebx"}


def known_byte(side, j, reg, limit=80):
    """The value of the byte register `reg` (al, cl, dl, bl) at instruction j, when a straight look back
    along the code before it finds it: a `mov reg, K` (or the 32-bit register), a `xor r, r`, or the
    fall-through of a `jne` that follows `cmp r, K` (the register is K there). Not found (None) at a
    jump target, a call, or any other write of the register."""
    full, word = REG8[reg]
    names = {reg, full, word, reg[0] + "h"}
    P = side.parsed
    for k in range(j - 1, max(-1, j - limit), -1):
        if k + 1 in side.direct:
            return None
        mn, ops = P[k]
        if mn is None or mn in ("call", "ret", "retn", "jmp"):
            return None
        if mn in ("jne", "jnz") and k > 0 and P[k - 1][0] == "cmp" and P[k - 1][1][0] in (full, reg) \
                and imm(P[k - 1][1][1]) is not None and k not in side.direct:
            return imm(P[k - 1][1][1]) & 0xFF
        if mn in ("cmp", "test") or mn.startswith("j"):
            continue
        if mn == "mov" and ops[0] in (reg, full) and imm(ops[1]) is not None:
            return imm(ops[1]) & 0xFF
        if mn in ("xor", "sub") and len(ops) == 2 and ops[0] == ops[1] and ops[0] in (reg, full):
            return 0
        if (ops and ops[0] in names) or (mn == "xchg" and any(o in names for o in ops)):
            return None
        if (mn == "cdq" and full == "edx") or (mn in ("mul", "imul", "div", "idiv") and len(ops) == 1 and full in ("eax", "edx")) \
                or (mn.startswith(("rep", "lods", "scas")) and full in ("eax", "ecx")):
            return None
    return None


def addr_of(side, j):
    a = side.ins[j][0]
    return "line %d" % j if a is None else "%#x" % a


def consumer(side, i):
    """What consumes the status of the compare at instruction i of side: a dict with kind = 'branch'
    (jump: the outcomes that take the jump, at: the jump's index, form: the instructions), 'twice',
    'setcc', 'stored' or 'none', and why."""
    fl = None
    if "comi" in side.parsed[i][0]:
        fl = {o: dict(Z=o in ("EQ", "UN"), P=o == "UN", C=o in ("LT", "UN"), S=False, O=False) for o in OUT}
    return follow(side, i + 1, None, False, fl, [], 0)


def follow(side, j, ah, exact, fl, form, depth):
    """consumer()'s walk from instruction j. ah: each outcome's value of ah once `fnstsw ax` ran;
    exact: ah holds only C0, C2, C3 (the other status bits were masked off); fl: each outcome's flags
    once ah was tested."""
    P = side.parsed
    form = list(form)

    def out(kind, why, **kw):
        return dict(kind=kind, why=why, form="; ".join(form), **kw)
    steps = 0
    while True:
        steps += 1
        if steps > 200 or j >= side.n or P[j][0] is None:
            return out("none", "no consumer before the end of the code")
        mn, ops = P[j]
        text = side.ins[j][1]
        o0 = ops[0] if ops else ""
        if mn == "jmp":
            if side.target.get(j) is None:
                return out("none", "`%s` at %s before a branch" % (text, addr_of(side, j)))
            j = side.target[j]
            continue
        if mn in ("call", "ret", "retn"):
            return out("none", "`%s` at %s before a branch" % (text.split(" (")[0], addr_of(side, j)))
        if ah is None and fl is None:  # the status is still in the FPU
            if mn in ("fnstsw", "fstsw"):
                if o0 != "ax":
                    return out("stored", "`%s` at %s" % (text, addr_of(side, j)))
                ah = dict(AH)
                form.append(text)
            elif COMPARE.match(mn):
                return out("none", "another compare at %s before the status is read" % addr_of(side, j))
            elif mn.startswith("j"):
                return other_jump(side, j, ah, exact, fl, form, depth)
            j += 1
            continue
        if mn.startswith("j"):
            if fl is None:
                return other_jump(side, j, ah, exact, fl, form, depth)
            try:
                jump = frozenset(o for o in OUT if cond(mn[1:], fl[o]))
            except Unknown as ex:
                return out("none", "`%s` at %s: %s" % (mn, addr_of(side, j), ex))
            form.append(mn)
            again = reread(side, j, ah is not None)
            return out("twice" if again else "branch", again or "", jump=jump, at=j)
        if FLAGUSE.match(mn) and fl is not None:
            form.append(text)
            return out("setcc", "`%s` at %s" % (text, addr_of(side, j)))
        t = ah_test(mn, ops) if ah is not None else None
        if ah is not None and t is None and mn == "test" and len(ops) == 2 and "ah" in ops:
            other = ops[1] if ops[0] == "ah" else ops[0]  # `test cl, ah` with cl known: `test ah, K`
            k8 = known_byte(side, j, other) if other in REG8 else None
            if k8 is not None:
                t = ("test", k8)
        if t:
            op, k = t
            form.append(text)
            if op == "sahf":
                fl = {o: dict(Z=bool(v & 0x40), P=bool(v & 4), C=bool(v & 1), S=bool(v & 0x80) if exact else None,
                              O=None) for o, v in ah.items()}
            elif k < 0 or (op in ("test", "and") and k & ~CBITS and not exact) or (op in ("cmp", "xor", "or") and not exact):
                return out("none", "`%s` at %s reads status bits other than C0, C2, C3" % (text, addr_of(side, j)))
            elif op in ("test", "and"):
                fl = {o: logic_flags(v & k) for o, v in ah.items()}
                if op == "and":
                    ah, exact = {o: v & k for o, v in ah.items()}, True
            elif op == "cmp":
                fl = {o: sub_flags(v, k) for o, v in ah.items()}
            else:
                ah = {o: (v ^ k if op == "xor" else v | k) for o, v in ah.items()}
                fl = {o: logic_flags(v) for o, v in ah.items()}
            j += 1
            continue
        if ah is not None and reads_eax(mn, ops):
            return out("stored", "`%s` at %s reads the status word" % (text, addr_of(side, j)))
        if writes_flags(mn):
            fl = None
        if writes_eax(mn, ops) or (mn in ("fnstsw", "fstsw") and o0 == "ax"):
            ah = None
        if ah is None and fl is None:
            return out("none", "`%s` at %s overwrites the status before a branch" % (text, addr_of(side, j)))
        j += 1


def other_jump(side, j, ah, exact, fl, form, depth):
    """A conditional jump on flags that are not this compare's (integer code set them, or an earlier
    test of ah) while the status is still unread or untested: both ways are followed. One consumer:
    that one. Two: twice."""
    where = "`%s` at %s, not on this compare's flags, before a branch" % (side.parsed[j][0], addr_of(side, j))
    t = side.target.get(j)
    if depth >= 3 or t is None:
        return dict(kind="none", why=where, form="; ".join(form))
    ways = [follow(side, k, ah, exact, fl, form, depth + 1) for k in (j + 1, t)]
    live = [w for w in ways if w["kind"] != "none"]
    if len(live) == 1:
        return live[0]
    if not live:
        return dict(kind="none", why=where + "; then " + ways[0]["why"], form="; ".join(form))
    w = dict(live[0])
    w["kind"], w["why"] = "twice", "consumed on both ways of the %s" % where.split(",")[0]
    got = [x for v in live for x in (v["ways"] if v["kind"] == "twice" and "ways" in v else [v])]
    if all(x["kind"] == "branch" for x in got):
        w["ways"] = got  # each way's consumer, for a pair that has the same ones on both sides
    return w


def reread(side, at, ah_live):
    """Why the status consumed by the jump at index `at` is consumed again on one of its two
    successors (a second jump on the same flags, a second test of ah), or ''."""
    P = side.parsed
    for start in (at + 1, side.target.get(at)):
        j, flags, ah, steps = start, True, ah_live, 0
        while j is not None and j < side.n and steps < 40 and (flags or ah):
            steps += 1
            mn, ops = P[j]
            if mn is None or mn in ("call", "ret", "retn"):
                break
            if mn == "jmp":
                j = side.target.get(j)
                continue
            if flags and (mn.startswith("j") or FLAGUSE.match(mn)):
                return "the flags are read again by `%s` at %s" % (mn, addr_of(side, j))
            if ah and ah_test(mn, ops):
                return "the status in ah is tested again at %s" % addr_of(side, j)
            if writes_flags(mn):
                flags = False
            if writes_eax(mn, ops) or (mn in ("fnstsw", "fstsw") and ops and ops[0] == "ax"):
                ah = False
            j += 1
    return ""


def un_side(jump):
    """The ordered outcomes on UN's side of the split."""
    un = "UN" in jump
    return frozenset(o for o in ORD if (o in jump) == un)


def ord_split_key(jump):
    return sorted(sorted(x) for x in ord_split(jump))


def ord_split(jump):
    a = frozenset(o for o in ORD if o in jump)
    return frozenset((a, frozenset(ORD) - a))


SWAP = {"LT": "GT", "GT": "LT", "EQ": "EQ", "UN": "UN"}


def swapped(jump):
    return frozenset(SWAP[o] for o in jump)


def fmt(s):
    return "{" + ",".join(o for o in OUT if o in s) + "}"


def describe(jump):
    s = un_side(jump)
    return "jump on %s: NaN with %s, fails %s" % (fmt(jump), fmt(s) if s else "none", REL[frozenset(ORD) - s])


def leafkey(r):
    """The key that names r's leaves across the sides: fgroup's mapped names when it found them."""
    if r.names:
        return lambda x: r.names[id(x)]
    return textkey


def order(a, b):
    """(0 when the pair's operands are in the same order, 1 when reversed, None when neither shows;
    the evidence: 'names', 'text' or 'print')."""
    tiers = [("text", textkey, textkey), ("print", str, str)]
    if a.names and b.names:
        tiers.insert(0, ("names", leafkey(a), leafkey(b)))
    for how, ka, kb in tiers:
        for f in (canon, lambda t, k: tuple(signed(t, k))):
            a1, a2, b1, b2 = f(a.tree[1], ka), f(a.tree[2], ka), f(b.tree[1], kb), f(b.tree[2], kb)
            if a1 == b1 and a2 == b2:
                return 0, how
            if a1 == b2 and a2 == b1:
                return 1, how
    return None, ""


BLANK = [(re.compile(r"\[esp[+-]0x[0-9a-f]+\]|\[esp\]"), "[S]"), (re.compile(r"\b(e[abcd]x|e[sd]i|ebp)\b"), "R"),
         (re.compile(r"\(\)#\d+"), "()")]


def blank(rec):
    """The compare's two operands as text with stack slots, registers and call numbers blanked."""
    out = []
    for t in rec.tree[1:]:
        s = canon(t)
        for rx, to in BLANK:
            s = rx.sub(to, s)
        out.append(s)
    return tuple(out)


ARMWALK = 10
ARMMIN = 3   # the arms as paired differ in at least ARMMIN/10 of the instructions compared,
ARMGAP = 3   # and the crossed pairing differs ARMGAP times less
ARMNORM = [(re.compile(r"\[[^\]]*\]"), "[M]"), (re.compile(r"\b(e?[abcd]x|e?[sd]i|e?[sb]p|[abcd][lh])\b"), "R"),
           (re.compile(r"\bst\(\d\)"), "st"), (re.compile(r"\b0x[0-9a-f]{3,}\b"), "D"), (re.compile(r" \(\)#\d+"), "")]


def arm_bag(side, k):
    """The first ARMWALK instructions from index k as a bag of normalised texts (an unconditional jmp
    followed, registers, memory operands and large numbers blanked, jump targets dropped), the way
    branchscan compares the code a jump lands on; stops at a ret."""
    out, seen = collections.Counter(), set()
    n = 0
    while k is not None and 0 <= k < side.n and n < ARMWALK and k not in seen:
        seen.add(k)
        mn, ops = side.parsed[k]
        if mn is None:
            break
        if mn == "jmp" and k in side.target:
            k = side.target[k]
            continue
        text = side.ins[k][1].split(" \t")[0]
        if mn.startswith("j"):
            text = mn
        else:
            for rx, to in ARMNORM:
                text = rx.sub(to, text)
        if mn != "nop":
            out[text] += 1
            n += 1
        if mn in ("ret", "retn"):
            break
        k += 1
    return out


def arm_dist(a, b):
    return sum(((a - b) + (b - a)).values())


def arms(so, ua, sn, ub, mirror):
    """None when the arms of a jump pair correspond, else a description. The code at the original's jump
    target is compared with ours's at the same arm (the target when the jumps agree, the fall-through
    when ours is the mirrored jump: jp against jnp) and the fall-throughs likewise; reported when that
    pairing differs a lot (ARMMIN) and the crossed one is much nearer (ARMGAP): short arms (a store skipped by a
    jump, one slot against another) differ by a few instructions in a pairing that is right."""
    oT, uT = so.target.get(ua["at"]), sn.target.get(ub["at"])
    if oT is None or uT is None:
        return None
    oF, uF = ua["at"] + 1, ub["at"] + 1
    bo = (arm_bag(so, oT), arm_bag(so, oF))
    bu = (arm_bag(sn, uT), arm_bag(sn, uF))
    if mirror:
        bu = bu[::-1]
    size = sum(sum(x.values()) for x in bo + bu) or 1
    want = (arm_dist(bo[0], bu[0]) + arm_dist(bo[1], bu[1]))
    cross = (arm_dist(bo[0], bu[1]) + arm_dist(bo[1], bu[0]))
    if want * 10 < size * ARMMIN or cross * ARMGAP > want:
        return None
    ours_t = uF if mirror else uT
    return ("the original's jump at %s goes to %s; ours's %sjump at %s goes to %s for that arm; the arms are crossed "
            "(%d instructions differ crossed, %d as paired)" % (addr_of(so, ua["at"]), addr_of(so, oT), "mirrored " if mirror else "",
                                                       addr_of(sn, ub["at"]), addr_of(sn, ours_t), cross, want))


def cut_extent(lines):
    """Our function's lines up to the first int3 padding after a ret or jmp: reccmp's window runs on into
    what follows (an out-of-line helper placed after it). Returns the number of lines kept."""
    after = False
    for k, ln in enumerate(lines):
        text = ln[1].split(" \t")[0].strip()
        if text in ("int3", "0xcc"):
            if after:
                return k
        elif text.startswith(("ret", "jmp")):
            after = True
    return len(lines)


def stub(side, i):
    """A record for a compare fgroup could not model: its operands are unknown."""
    src = side.ins[i][2] if side.ins[i][2] else None
    rec = fgroup.Rec("cmp", None, ("cmp", fgroup.Leaf("?"), fgroup.Leaf("?")), src, i, frozenset(), side.ins[i][0])
    rec.note = "unparsed"
    return rec


XBLANK = [(re.compile(r"\[[^\]]*\]"), "[M]"), (re.compile(r"\b(e[abcd]x|e[sd]i|ebp|esp)\b"), "R"), (re.compile(r" \(\)#\d+"), "")]


def xwindow(side, i, n=8):
    """The x87 instructions just before index i (blanked), within the straight-line run, and how many of
    them were `fxch`."""
    out, k = [], i - 1
    while k >= 0 and len(out) < n and (k + 1) not in side.direct:
        mn, _ = side.parsed[k]
        if mn is None or mn in ("call", "ret", "retn") or mn.startswith("j"):
            break
        if mn.startswith("f") and mn not in ("fnstsw", "fstsw") and not COMPARE.match(mn):
            t = side.ins[k][1].split(" \t")[0]
            for rx, to in XBLANK:
                t = rx.sub(to, t)
            out.append(t)
        k -= 1
    out.reverse()
    return [t for t in out if not t.startswith("fxch")], sum(1 for t in out if t.startswith("fxch"))


def lost_order(so, i, sn, j):
    """(0 or 1: the operands' order of the unparsed compares at so[i], sn[j], None and why when it does
    not show). The compares must read alike; the x87 instructions before them must too but for `fxch`es:
    an odd number of extra `fxch` reverses a compare of two stack registers."""
    ta, tb = (x.ins[k][1].split(" \t")[0] for x, k in ((so, i), (sn, j)))
    ta, tb = (re.sub(r"\bst\(\d\)", "st", t) for t in (ta, tb))
    for rx, to in XBLANK:
        ta, tb = rx.sub(to, ta), rx.sub(to, tb)
    if ta != tb:
        return None, "the compares read differently (%s against %s)" % (ta, tb)
    (wa, fa), (wb, fb) = xwindow(so, i), xwindow(sn, j)
    if wa != wb:
        return None, "the x87 instructions before the compares differ"
    if (fa - fb) % 2 == 0:
        return 0, ""
    return (1, "") if "[" not in ta else (None, "an fxch before a compare against memory differs")


class Item:
    """One line of the result: verdict, kind ('nan', 'test', 'copy', 'unpaired', 'order', or a consumer
    kind), the two records and their consumers (None for a missing side), how they were paired."""
    def __init__(self, verdict, kind, a, b, ua, ub, how="", rev=None, note=""):
        self.verdict, self.kind, self.a, self.b, self.ua, self.ub = verdict, kind, a, b, ua, ub
        self.how, self.rev, self.note = how, rev, note


def cut_stream(s):
    """The stream dict with our side cut at the first int3 after a ret (cut_extent); the diff's opcodes,
    the pops and the other keys follow."""
    n = cut_extent(s["ours"])
    if n == len(s["ours"]):
        return s
    codes = []
    for tag, i1, i2, j1, j2 in s["codes"]:
        if j1 >= n:
            continue
        if j2 > n:
            if tag == "equal":
                i2 -= j2 - n
            j2 = n
        codes.append([tag, i1, i2, j1, j2])
    return dict(s, ours=s["ours"][:n], codes=codes, pops_n={k: v for k, v in s["pops_n"].items() if int(k) < n})


def check(s=None, orig=None, ours=None):
    """The result for a stream dict as fgroup.load gives it (or for two instruction lists, as the
    selftests give them): dict(items, name, unparsed=(orig, ours), total=(orig, ours))."""
    keep = lambda r: r[0] == "cmp"  # noqa: E731
    if s is not None:
        s = cut_stream(s)
    else:
        ours = ours[:cut_extent(ours)]
    r = fgroup.judge_stream(s, keep=keep) if s is not None else fgroup.judge(orig, ours, keep=keep)
    so, sn = r["sides"]
    memo = {}
    mp = r["mapping"]
    for p in r["pairs"]:  # fgroup names the leaves only of what it pairs by name: name the others too
        for rec, d in ((p[0], 0), (p[1], 1)):
            if not rec.names:
                names = {id(x): mp.name(x.name, d) if d == 0 else x.name for x in fgroup.leaves(rec.tree)}
                if None not in names.values():
                    rec.names = {k: repr(v) for k, v in names.items()}

    def use(side, rec):
        k = (side.tag, rec.idx)
        if k not in memo:
            memo[k] = consumer(side, rec.idx)
        return memo[k]

    def verdict(a, b, rev=None):
        ua, ub = use(so, a), use(sn, b)
        for u, who in ((ua, "the original's"), (ub, "our")):
            if u["kind"] != "branch" and not (u["kind"] == "twice" and "ways" in u):
                return "UNKNOWN", u["kind"], None, "%s compare: %s" % (who, u["why"])
        if ua["kind"] != ub["kind"]:
            u, who = (ua, "the original's") if ua["kind"] == "twice" else (ub, "our")
            return "UNKNOWN", "twice", None, "%s compare: %s; the other side's is not" % (who, u["why"])
        note = ""
        if rev is None:
            rev, how = order(a, b)
            if rev is None:
                return "UNKNOWN", "order", None, "the operands pair but their order is not determined"
            if how != "names" and a.names and b.names:
                note = "the operands' order is taken from the text: their names differ between the sides"
        if ua["kind"] == "twice":  # a hoisted test: the same consumers on both sides, whichever way each takes
            wa = sorted(sorted(un_side(w["jump"])) for w in ua["ways"])
            wb = sorted(sorted(un_side(swapped(w["jump"]) if rev else w["jump"])) for w in ub["ways"])
            if wa == wb:
                return "SAME", "", rev, note + ("; " if note else "") + "consumed on both ways of an integer test, the same partitions on both sides"
            sa = sorted(sorted(ord_split_key(w["jump"])) for w in ua["ways"])
            sb = sorted(sorted(ord_split_key(swapped(w["jump"]) if rev else w["jump"])) for w in ub["ways"])
            return "DIFFERENT", "nan" if sa == sb else "test", rev, note + " (one of two consumers; the ways are not paired)"
        jb = swapped(ub["jump"]) if rev else ub["jump"]
        if un_side(ua["jump"]) == un_side(jb):
            why = arms(so, ua, sn, ub, ("UN" in ua["jump"]) != ("UN" in jb))
            if why:
                return "DIFFERENT", "arms", rev, why
            return "SAME", "", rev, ""
        return "DIFFERENT", "nan" if ord_split(ua["jump"]) == ord_split(jb) else "test", rev, note

    def sig(rec):
        return tuple(signed(rec.tree, leafkey(rec)))

    pairs = [[p[0], p[1], p.how] for p in r["pairs"]]
    groups = collections.defaultdict(list)
    for n, (a, b, how) in enumerate(pairs):
        if how != "unchanged":
            groups[sig(a), sig(b)].append(n)
    for g in groups.values():  # compares of the same operands: by partition first, the rest in order
        bad = [n for n in g if verdict(pairs[n][0], pairs[n][1])[0] != "SAME"]
        if len(bad) < 2:
            continue
        free, wait = [pairs[n][1] for n in bad], []
        for n in bad:
            hit = next((b for b in free if verdict(pairs[n][0], b)[0] == "SAME"), None)
            if hit is None:
                wait.append(n)
            else:
                del free[next(k for k, b in enumerate(free) if b is hit)]  # records compare by value
                if hit is not pairs[n][1]:
                    pairs[n][1], pairs[n][2] = hit, pairs[n][2] + ", re-paired"
        for n in wait:
            b = free.pop(0)
            if b is not pairs[n][1]:
                pairs[n][1], pairs[n][2] = b, pairs[n][2] + ", re-paired"
    items = []
    for a, b, how in pairs:
        v, kind, rev, note = verdict(a, b)
        items.append(Item(v, kind, a, b, use(so, a), use(sn, b), how, rev, note))
    # an unpaired compare against the other side's compares of the same operands
    bysig = (collections.defaultdict(list), collections.defaultdict(list))
    for a, b, _ in pairs:
        if a.names and b.names:
            bysig[0][sig(a)].append(a)
            bysig[1][sig(b)].append(b)
    left = ([], [])
    for d, lst in ((0, r["unpaired_orig"]), (1, r["unpaired_ours"])):
        for rec in lst:
            side = (so, sn)[d]
            u = use(side, rec)
            others = bysig[1 - d].get(sig(rec), []) if rec.names else []
            kind, note = "unpaired", rec.why.replace(" sum ", " compare ")
            if others and u["kind"] == "branch":
                vs = [verdict(rec, o)[0] if d == 0 else verdict(o, rec)[0] for o in others]
                if "SAME" in vs:
                    kind = "copy"
                    note = "the operands and partition of the other side's compare at %s" % (
                        addr_of((sn, so)[d], others[vs.index("SAME")].idx))
                else:
                    note = "the other side has %d compare(s) of these operands, paired already, none with this partition" % len(others)
            rec.note = note
            if kind == "copy":
                items.append(Item("UNKNOWN", kind, rec if d == 0 else None, rec if d else None,
                                  u if d == 0 else None, u if d else None, note=note))
            else:
                left[d].append(rec)
    # weak pairs among what is left: the same operands once registers and stack offsets are blanked
    eq, al = r["align"]
    weak, gone = [], set()
    byidx = {b.idx: b for b in left[1]}
    for a in left[0]:  # first the compares reccmp's diff aligned
        b = byidx.get(eq.get(a.idx, al.get(a.idx)))
        if b is not None and id(b) not in gone:
            rev = 0 if blank(a) == blank(b) else 1 if blank(a) == blank(b)[::-1] else None
            if rev is not None:
                weak.append((a, b, rev, "weak: aligned"))
                gone.update((id(a), id(b)))
    la, lb = ([x for x in left[d] if id(x) not in gone] for d in (0, 1))
    for tag, i1, i2, j1, _ in difflib.SequenceMatcher(None, [blank(x) for x in la], [blank(x) for x in lb],
                                                      autojunk=False).get_opcodes():
        if tag == "equal":  # then in order
            for k in range(i2 - i1):
                weak.append((la[i1 + k], lb[j1 + k], 0, "weak: in order"))
                gone.update((id(la[i1 + k]), id(lb[j1 + k])))
    for a, b, rev, how in weak:
        v, kind, rev, note = verdict(a, b, rev)
        items.append(Item(v + "?" if v != "UNKNOWN" else v, kind, a, b, use(so, a), use(sn, b), how, rev, note))
    for d in (0, 1):
        for rec in left[d]:
            if id(rec) not in gone:
                u = use((so, sn)[d], rec)
                items.append(Item("UNKNOWN", "unpaired", rec if d == 0 else None, rec if d else None,
                                  u if d == 0 else None, u if d else None, note=rec.note))
    # compares fgroup's x87 model lost (a stack carried over a join: a min/max select, `fld st(0); fcomp`):
    # the original's and ours that reccmp's diff aligned, both unparsed, paired as weak pairs, the operands'
    # order from the x87 instructions before them
    lost = [[i for i, (mn, _) in enumerate(side.parsed) if mn and COMPARE.match(mn) and i not in {x.idx for x in side.recs if x[0] == "cmp"}]
            for side in (so, sn)]
    inv = {}
    for i in lost[0]:
        j = eq.get(i, al.get(i))
        if j in lost[1] and j not in inv:
            inv[j] = i
            a, b = stub(so, i), stub(sn, j)
            rev, why = lost_order(so, i, sn, j)
            v, kind, rev, note = verdict(a, b, rev) if rev is not None else ("UNKNOWN", "order", None, why)
            if rev is not None and not note:
                note = "operands not modelled: the order is read from the x87 instructions before the compare"
            items.append(Item(v + "?" if v != "UNKNOWN" else v, kind, a, b, use(so, a), use(sn, b), "weak: unparsed, aligned", rev, note))
    nlost = (len(lost[0]) - len(inv), len(lost[1]) - len(inv))
    seen = [sum(1 for mn, _ in side.parsed if mn and COMPARE.match(mn)) for side in (so, sn)]
    return dict(items=items, name=r.get("name", ""), unparsed=nlost, total=tuple(seen),
                sides=(so, sn))


def tally(res):
    c = collections.Counter()
    for it in res["items"]:
        c[it.verdict] += 1
        c[it.verdict, it.kind] += 1
    return c


def headline(a, res):
    c = tally(res)
    paired = sum(1 for it in res["items"] if it.a is not None and it.b is not None)
    uo = sum(1 for it in res["items"] if it.kind == "unpaired" and it.b is None)
    un = sum(1 for it in res["items"] if it.kind == "unpaired" and it.a is None)
    unk = c["UNKNOWN"] - c["UNKNOWN", "copy"]
    return (f"{a}: {paired} compares paired, {c['SAME']} SAME, {c['DIFFERENT']} DIFFERENT ({c['DIFFERENT', 'nan']} NaN only), "
            f"weak {c['SAME?']} SAME? {c['DIFFERENT?']} DIFFERENT?, "
            f"{unk} UNKNOWN ({uo}+{un} unpaired, {c['UNKNOWN', 'copy']} copies, {unk - uo - un} not judged), "
            f"{res['unparsed'][0]}+{res['unparsed'][1]} unparsed")


def side_line(tag, side, rec, u, rev=0):
    out = f"    {tag} {addr_of(side, rec.idx)} `{side.ins[rec.idx][1].strip()}`"
    if u["form"]:
        out += f"; {u['form']}"
    if "at" in u:
        out += f" at {addr_of(side, u['at'])}"
    if "jump" in u:
        out += " -> " + describe(swapped(u["jump"]) if rev else u["jump"])
        if rev:
            out += f" (operands reversed: as coded, jump on {fmt(u['jump'])})"
    return out


def trees(rec):
    return f"a = {render(rec.tree[1])}; b = {render(rec.tree[2])}"


def item_lines(res, it):
    so, sn = res["sides"]
    src = (it.b[3] if it.b is not None else None) or (it.a[3] if it.a is not None else None) or "?"
    label = {"nan": "NaN only", "test": "test differs", "arms": "arms", "": ""}.get(it.kind, it.kind)
    head = f"  {it.verdict}{' ' + label if label else ''} ({src})"
    if it.how:
        head += f" [{it.how}]"
    out = [head]
    if it.a is not None:
        out.append(side_line("orig", so, it.a, it.ua))
    if it.b is not None:
        out.append(side_line("ours", sn, it.b, it.ub, it.rev or 0))
    if it.a is not None:
        out.append("      " + trees(it.a))
    if it.b is not None and (it.a is None or it.rev or render(it.a.tree) != render(it.b.tree)):
        out.append("      ours: " + trees(it.b))
    if it.note:
        out.append("      " + it.note)
    return out


def report(a, res, show_all=False, only=None):
    out = [headline(f"{a} {res['name']}".strip(), res)]
    for it in sorted(res["items"], key=lambda it: (it.a.idx if it.a is not None else 1 << 30, it.b.idx if it.b is not None else 0)):
        if only and it.verdict not in only:
            continue
        if it.verdict in ("SAME", "SAME?") and not show_all:
            continue
        if it.kind == "copy" and not show_all:
            continue
        out += item_lines(res, it)
    return "\n".join(out)


def main():
    ap = argparse.ArgumentParser(description="Compare where NaN goes at each x87 compare-and-branch.")
    ap.add_argument("addrs", nargs="*")
    ap.add_argument("--all", action="store_true", help="list SAME compares and copies too")
    ap.add_argument("--fresh", action="store_true", help="reload from reccmp instead of using the cache")
    ap.add_argument("--cache", default=str(ROOT / "build" / "scratch" / "fg"))
    ap.add_argument("--batch", help="file of addresses (the first word of each line): one summary line each")
    ap.add_argument("--ranked", help="with --batch: write the ranked list of functions with DIFFERENT compares here")
    ap.add_argument("--detail", help="with --batch: write every function's full report to this file")
    ap.add_argument("--selftest", action="store_true", help="run tools/nanarm_test.py")
    args = ap.parse_args()
    if args.selftest:
        import nanarm_test
        return nanarm_test.main()
    label = {}
    if args.batch:
        for ln in Path(args.batch).read_text().splitlines():
            if ln.split():
                label["0x%x" % int(ln.split()[0], 16)] = " ".join(ln.split()[1:])
    addrs = ["0x%x" % int(a, 16) for a in args.addrs] + list(label)
    if not addrs:
        ap.error("no address")
    streams = fgroup.load(addrs, args.cache, args.fresh)
    detail = open(args.detail, "w") if args.detail else None
    done, total, forms = [], collections.Counter(), collections.Counter()
    for a in addrs:
        s = streams[a]
        if s is None:
            print(f"{a}: no comparison (not a matched function)")
            continue
        try:
            res = check(s)
        except Exception as ex:  # noqa: BLE001
            if a not in label:
                raise
            print(f"{a} {label[a] or s['name']} | failed ({type(ex).__name__}: {ex})")
            total["failed"] += 1
            continue
        if a in label:
            res["name"] = label[a] or res["name"]
            print(headline(f"{a} {res['name']}", res).replace(": ", " | ", 1))
            done.append((a, res))
            total.update(tally(res))
            total["functions"] += 1
            total["unparsed"] += sum(res["unparsed"])
            total["seen"] += res["total"][0]
            if detail:
                detail.write(report(a, res, args.all) + "\n")
        else:
            print(report(a, res, args.all))
    if args.batch:
        rank = sorted(((tally(res), a, res) for a, res in done if tally(res)["DIFFERENT"] + tally(res)["DIFFERENT?"]),
                      key=lambda x: (-x[0]["DIFFERENT", "nan"], -x[0]["DIFFERENT"], -x[0]["DIFFERENT?"], int(x[1], 16)))
        nd = sum(1 for x in rank if x[0]["DIFFERENT"])
        judged = total["SAME"] + total["DIFFERENT"]
        unk = total["UNKNOWN"] - total["UNKNOWN", "copy"]
        lines = [f"# {total['functions']} functions, {total['seen']} compares in the original; {judged} judged: "
                 f"{total['SAME']} SAME, {total['DIFFERENT']} DIFFERENT ({total['DIFFERENT', 'nan']} NaN only, "
                 f"{total['DIFFERENT', 'test']} test differs, {total['DIFFERENT', 'arms']} arms) in {nd} functions; weak pairs {total['SAME?']} SAME? "
                 f"{total['DIFFERENT?']} DIFFERENT? (in {len(rank) - nd} more functions); {unk} UNKNOWN "
                 f"({total['UNKNOWN', 'unpaired']} unpaired on either side, {total['UNKNOWN', 'twice']} twice, "
                 f"{total['UNKNOWN', 'setcc']} setcc, {total['UNKNOWN', 'stored']} stored, "
                 f"{total['UNKNOWN', 'none']} consumer not found, {total['UNKNOWN', 'order']} order); "
                 f"{total['UNKNOWN', 'copy']} copies; {total['unparsed']} unparsed on either side",
                 "# rank  NaN-only  test-differs  weak-DIFFERENT?  address  name"]
        for n, (c, a, res) in enumerate(rank, 1):
            lines.append(f"{n:4d}  {c['DIFFERENT', 'nan']:3d}  {c['DIFFERENT', 'test']:3d}  {c['DIFFERENT?']:3d}  {a}  {res['name']}")
        print("\n".join(lines))
        if args.ranked:
            with open(args.ranked, "w") as f:
                f.write("\n".join(lines) + "\n\n")
                for _, a, res in rank:
                    f.write(report(a, res, only=("DIFFERENT", "DIFFERENT?")) + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
