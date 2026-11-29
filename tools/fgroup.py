#!/usr/bin/env python3
"""Compare how the original and our build group each float sum (x87 code), per function.

  tools/fgroup.py 0x5aae60 [0x4a3ca0 ...] [--all] [--fresh] [--cache DIR] [--min-ops 2]

MSVC 7.1 picks a float sum's grouping itself (docs/matching.md, Floating point), so the source's
brackets don't say which terms were joined first. This reads it from the code: runs
`reccmp --verbose ADDR` (cached in build/scratch/fg/ADDR.txt; --fresh reruns it after a rebuild),
takes the original's instructions (lines without `+`) and ours (lines without `-`), simulates
the x87 stack on each side, and builds an expression tree per `fstp`/`fst` store (and per
`fcom*` compare): `fld` pushes a leaf, `fmul`/`fadd`/`fsub`/`fdiv` (memory, st(N), `p` and `r`
forms) join nodes, `fld st(N)` copies whatever that slot held, a reload of a stack spill
resolves to the stored tree. Trees are normalised (`+` and `*` children sorted), the two sides'
sums paired by their set of leaf operands, and each pair reported SAME or DIFFERENT with both
groupings in infix (the older operand first, so `(a + b) + c` means a and b were joined first).

Only sums with at least --min-ops add/sub nodes are listed; SAME ones only with --all. The
source line is the last `(file.cpp:N)` reccmp printed before the store, so it can be one
statement early. Limits: operands are compared as text, so sums whose memory operands differ
between the sides (another register or stack slot) come out `unpaired`; a store or compare whose
tree reads an opaque value (a call's result, an `fxch` past the stack bottom, an x87 op not
handled here) is `unparsed` and skipped; reccmp's diff leaves out the unchanged code before the first and after the last difference, so a
sum there is absent from the output (it is identical in both builds) and one cut by that edge is
`unparsed`; control flow is only followed straight through (`jcc`
keeps the stack, `jmp`/`ret` clear it)."""
import argparse
import collections
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LINE = re.compile(r"^(?:0x[0-9a-f]+| *) : ([+-]?)(.*?)(?:\s+\((\S+?:\d+)\))?\s*$")
ARITH = re.compile(r"^f(i?)(add|sub|subr|mul|div|divr)(p?)$")
UNARY = {"fchs": "neg", "fabs": "abs", "fsqrt": "sqrt", "fsin": "sin", "fcos": "cos", "frndint": "rnd"}
CONSTS = {"fld1": "1.0", "fldz": "0.0", "fldpi": "pi", "fldl2e": "l2e", "fldln2": "ln2"}
IGNORED = {"fnstsw", "fstsw", "fnstcw", "fldcw", "fwait", "wait", "fnclex", "fninit", "ffree"}
OPS = {"add": "+", "sub": "-", "mul": "*", "div": "/"}


class Unparsed(Exception):
    pass


# A tree is a leaf (str) or (op, left, right) / (op, child). Leaves starting with "?" are opaque.
def render(t, top=True):
    if isinstance(t, str):
        return t
    if len(t) == 2:
        return f"{t[0]}({render(t[1])})"
    s = f"{render(t[1], False)} {t[0]} {render(t[2], False)}"
    return s if top else f"({s})"


def canon(t):
    if isinstance(t, str):
        return t
    kids = [canon(c) for c in t[1:]]
    if t[0] in "+*":
        kids.sort()
    return "(" + t[0] + " " + " ".join(kids) + ")"


def leaves(t):
    if isinstance(t, str):
        return [t]
    return [x for c in t[1:] for x in leaves(c)]


def count_ops(t, ops="+-"):
    if isinstance(t, str):
        return 0
    return (t[0] in ops) + sum(count_ops(c, ops) for c in t[1:])


def mem(op):
    """Normalised memory operand text, or None for a register operand."""
    if "[" not in op:
        return None
    s = re.sub(r"\s+", "", re.sub(r"\b(?:[dqt]?word|byte) ptr\s*", "", op).replace(" (DATA)", ""))
    m = re.fullmatch(r"\[([a-z]{3})\+([a-z]{3})(.*)\]", s)  # [ebx+ecx] == [ecx+ebx]
    return "[%s+%s%s]" % (*sorted(m.groups()[:2]), m.group(3)) if m else s


def operands(text):
    parts = text.split(None, 1)
    return parts[0], [o.strip() for o in parts[1].split(",")] if len(parts) > 1 else []


def stn(op):
    m = re.fullmatch(r"st\((\d)\)|st", op)
    return None if not m else int(m.group(1) or 0)


def simulate(lines):
    """lines: [(text, srcline)]. Returns (records, unparsed_count); record = (kind, target, tree, src)."""
    st, spill, recs, bad, depth = [], {}, [], 0, 0

    def slot(m):
        """A [esp+X] operand keyed by its frame address (X plus what has been pushed since entry)."""
        r = re.fullmatch(r"\[esp\+(0x[0-9a-f]+|\d+)\]", m)
        return "[F+%#x]" % (int(r.group(1), 0) + depth) if r else m

    def get(i):
        if i >= len(st):
            raise Unparsed
        return st[-1 - i]

    def pop():
        if not st:
            raise Unparsed
        return st.pop()

    def value(op):
        m = mem(op)
        if m is None:
            return get(stn(op))
        return spill.get(slot(m), m)

    def record(kind, target, tree, src):
        if "?" in "".join(leaves(tree)):
            nonlocal bad
            bad += 1
        else:
            recs.append((kind, target, tree, src))

    src = None
    for text, s in lines:
        src = s or src
        mn, ops = operands(text)
        try:
            if mn == "push":
                depth += 4
            elif mn == "pop":
                depth -= 4
            elif mn in ("sub", "add") and ops and ops[0] == "esp":
                depth += int(ops[1], 0) * (1 if mn == "sub" else -1)
            elif not mn.startswith("f") and ops and mem(ops[0]):
                spill.pop(slot(mem(ops[0])), None)  # a non-x87 write to a spill slot
            if mn in ("jmp", "ret", "retn"):
                st.clear()
            elif mn == "call":
                st.clear()
            elif mn == "fld" and stn(ops[0]) is not None:
                st.append(get(stn(ops[0])))
            elif mn == "fld":
                st.append(value(ops[0]))
            elif mn in CONSTS:
                st.append(CONSTS[mn])
            elif mn == "fild":
                st.append("int" + mem(ops[0]))
            elif mn == "fxch":
                n = stn(ops[0]) if ops else 1
                get(n), get(0)
                st[-1], st[-1 - n] = st[-1 - n], st[-1]
            elif mn in ("fst", "fstp"):
                t = get(0)
                m = mem(ops[0])
                if m is None:
                    st[-1 - stn(ops[0])] = t
                else:
                    if not isinstance(t, str):
                        record("store", m, t, src)
                    spill[slot(m)] = t
                if mn == "fstp":
                    pop()
            elif re.fullmatch(r"f(u?com|icom)(p{0,2})", mn):
                a = get(0)
                b = value(ops[0]) if ops else get(1)
                for _ in range(len(mn) - len(mn.rstrip("p"))):
                    pop()
                if mn.startswith("fi"):
                    b = "int" + str(b)
                record("cmp", "cmp", ("cmp", a, b), src)
            elif mn in UNARY:
                st[-1] = (UNARY[mn], get(0))
            elif ARITH.match(mn):
                _, base, p = ARITH.match(mn).groups()
                rev = base in ("subr", "divr")
                base = base[:3] if rev else base
                if len(ops) == 2:
                    di, other = stn(ops[0]), ops[1]
                elif ops and p and mem(ops[0]) is None:
                    di, other = stn(ops[0]), "st"
                elif ops:
                    di, other = 0, ops[0]
                else:
                    di, other = 1, "st"
                d = get(di)
                s_ = value(other)
                if mn.startswith("fi"):
                    s_ = "int" + str(s_)
                node = (OPS[base], s_, d) if rev else (OPS[base], d, s_)
                st[-1 - di] = node
                if p:
                    pop()
            elif mn in IGNORED:
                pass
            elif mn.startswith("f"):
                raise Unparsed
        except (Unparsed, IndexError, TypeError):
            st.clear()
            bad += 1
    return recs, bad


def parse_report(text):
    orig, ours = [], []
    for ln in text.splitlines():
        m = LINE.match(ln)
        if not m or not re.match(r"^(?:0x[0-9a-f]+| *) : ", ln):
            continue
        sign, insn, src = m.groups()
        if not insn:
            continue
        if sign != "+":
            orig.append((insn, src))
        if sign != "-":
            ours.append((insn, src))
    return orig, ours


def relocal(t):
    """Rename a sum's unresolved [esp+X] leaves relative to the lowest one ([L+0], [L+4]...): the two
    builds lay a struct's fields on the stack at different offsets, the fields keep their spacing."""
    offs = [int(m.group(1), 0) for x in leaves(t) for m in [re.fullmatch(r"\[esp\+(0x[0-9a-f]+)\]", x)] if m]
    if not offs:
        return t
    low = min(offs)

    def go(n):
        if isinstance(n, str):
            m = re.fullmatch(r"\[esp\+(0x[0-9a-f]+)\]", n)
            return "[L+%d]" % (int(m.group(1), 0) - low) if m else n
        return (n[0],) + tuple(go(c) for c in n[1:])
    return go(t)


def pair_sums(a, b, min_ops):
    """Pair two record lists by leaf multiset. Returns (pairs, unpaired_a, unpaired_b); a pair is
    (rec_a, rec_b, same, index_of_rec_a)."""
    def keyed(recs):
        d = collections.defaultdict(list)
        recs = [r[:2] + (relocal(r[2]),) + r[3:] for r in recs]
        for i, r in enumerate(recs):
            if count_ops(r[2]) >= min_ops:
                d[tuple(sorted(leaves(r[2])))].append((i, r))
        return d
    ka, kb = keyed(a), keyed(b)
    pairs, ua, ub = [], [], []
    for k in ka:
        for (i, ra), (_, rb) in zip(ka[k], kb.get(k, [])):
            pairs.append((ra, rb, canon(ra[2]) == canon(rb[2]), i))
        ua += [r for _, r in ka[k][len(kb.get(k, [])):]]
    for k in kb:
        ub += [r for _, r in kb[k][len(ka.get(k, [])):]]
    pairs.sort(key=lambda p: p[3])
    return pairs, ua, ub


def report_for(addr, cache, fresh):
    f = cache / f"{addr}.txt"
    if fresh or not f.exists():
        out = subprocess.run([str(ROOT / "tools" / "reccmp"), "reccmp", "--target", "BIONICLE", "--verbose", addr],
                             capture_output=True, text=True, cwd=ROOT).stdout
        cache.mkdir(parents=True, exist_ok=True)
        f.write_text(re.sub(r"\x1b\[[0-9;]*m", "", out))
    return f.read_text()


def analyze(addr, cache, fresh=False, min_ops=2):
    """Returns dict(pairs, unpaired_orig, unpaired_ours, bad_orig, bad_ours)."""
    orig, ours = parse_report(report_for(addr, cache, fresh))
    ro, bo = simulate(orig)
    rn, bn = simulate(ours)
    pairs, ua, ub = pair_sums(ro, rn, min_ops)
    return dict(pairs=pairs, unpaired_orig=ua, unpaired_ours=ub, bad_orig=bo, bad_ours=bn)


def main():
    ap = argparse.ArgumentParser(description="Compare float-sum grouping between the original and our build.")
    ap.add_argument("addrs", nargs="+")
    ap.add_argument("--all", action="store_true", help="list SAME sums too")
    ap.add_argument("--fresh", action="store_true", help="rerun reccmp instead of using the cache")
    ap.add_argument("--cache", default=str(ROOT / "build" / "scratch" / "fg"))
    ap.add_argument("--min-ops", type=int, default=2, help="least add/sub nodes for a sum to count")
    args = ap.parse_args()
    for a in args.addrs:
        a = "0x%x" % int(a, 16)
        r = analyze(a, Path(args.cache), args.fresh, args.min_ops)
        same = sum(p[2] for p in r["pairs"])
        print(f"{a}: {len(r['pairs'])} sums paired, {same} SAME, {len(r['pairs']) - same} DIFFERENT, "
              f"{len(r['unpaired_orig'])}+{len(r['unpaired_ours'])} unpaired, "
              f"{r['bad_orig']}+{r['bad_ours']} unparsed")
        for ro, rn, ok, _ in r["pairs"]:
            if ok and not args.all:
                continue
            print(f"  {'SAME' if ok else 'DIFFERENT'} {ro[1]} ({ro[3] or '?'}; ours {rn[3] or '?'})")
            print(f"    orig: {render(ro[2])}")
            if not ok:
                print(f"    ours: {render(rn[2])}")
        for side, lst in (("orig", r["unpaired_orig"]), ("ours", r["unpaired_ours"])):
            for rec in lst:
                print(f"  unpaired {side} {rec[1]} ({rec[3] or '?'}): {render(rec[2])}")


if __name__ == "__main__":
    sys.exit(main())
