#!/usr/bin/env python3
"""Branch-target scan: aligned jumps whose targets rejoin the code at different places.

  tools/branchscan.py [--func 0xADDR] [--min N] [--ours EXE --report JSON] [--all]   (inside `nix develop`)

For every uncounted function (type 1 in build/report.json, address not in build/scratch/counted.txt or,
or matching 1.0: the exact CRT library bodies are not counted but are skipped too) it disassembles the original (orig/Bionicle.exe, by name) and ours
at the report's recomp address, normalises every instruction (registers, displacements, large constants and
jump/call targets masked) and aligns the two streams with difflib, the way reccmp does. Then:

  paired   an aligned jcc/jmp pair whose targets are not the same place. A target pair is the same place
           when it is the aligned instruction, or when the code from both targets holds the same
           bag of instructions for the next 10 (memory operands masked; following unconditional jmps, to a ret): a pure block move is not a lead.
  unpaired a jump present on one side only (the other build falls through or has no test) that skips aligned
           stores or calls: the other build runs them on that path. Not counted when the other build has some jump
           over the same stretch that lands on the same place (the branch under another mnemonic).

Each lead has a score: 4 per store or call and 1 per other instruction in the code the two builds disagree
on (paired: the instructions at the first mismatching steps of the two target walks; unpaired: the aligned
instructions the lone jump skips). Output is sorted by score; --min hides leads under N (default 4); --ctx N prints the code after each
jump and at its target on both sides.

Test (the two round-23 cases, source of d3d170ed~1 for src/gameapi/gamelib/edptl.c):
    git checkout d3d170ed~1 -- src/gameapi/gamelib/edptl.c; tools/build.py; cp build/Bionicle.exe pre.exe
    tools/reccmp reccmp --target BIONICLE --silent --json pre.json; git checkout HEAD -- src/...; tools/build.py
    tools/branchscan.py --ours pre.exe --report pre.json --func 0x511240    (cbPtlSelGSort: unpaired je at
    0x5112a4 skipping the gensort/genptr stores) and --func 0x519660 (cbPtlGSortMenu: paired je, the original
    lands on the eduiMenuAttach call, ours on the epilogue). Neither is printed for the current build.
    Both print a paired je (cbPtlSelGSort's is paired with ours' je to a different place).
First run (round 24, 632 uncounted functions, 936 leads at --min 1): one more real case, cbPtlColMenu 0x512390
(the original's null test skipped eduiMenuAttach, ours attached through a null menu). The rest read as benign:
a redundant re-test the original's jump threading skips, an epilogue shared or duplicated, a register or scheduling
difference inside the bag, a hoisted push/mov. Rank by score and function match; read the 4-5 top paired jcc of
each function at 90% and above with --ctx 6.

Second run (round 25, leads at score 6 and up in 126 functions below 90%): two real cases. In both, the original's
target jumps over a whole block that ours runs on that path:
  - DebFree 0x4e9ca1: a zero count skips a search loop and its stores.
  - SoundQueue::FillBuffer 0x573946: a full read skips the `if (hr >= 0) state = 0` re-test. Both target bags held
    the same test, so the lead looked like a shared tail.
Patterns read as benign:
  - the same test with inverted polarity and the arms swapped;
  - loop rotation, or a retry jump placed out of line and jumping back to the head;
  - a helper inlined on one side and called on the other (scores of 180-430);
  - a dead store the original overwrites;
  - `setge; test; je` against `cmp; jl`;
  - an immediate 0 against a register holding 0;
  - two locals trading stack slots after a different push count;
  - register against reload;
  - a re-test kept by one side and threaded past by the other;
  - a shared tail against a duplicated arm with a selected push;
  - a tail that does nothing, reached by one side only;
  - jump-table arms paired with the wrong arms;
  - two independent conditions computed in the other order.
Rerun the scan after each fix: addresses shift.

Limits: paired unconditional jmps are not compared (a block move crosses them); only aligned (equal-text) jumps pair, so a jcc whose condition differs (je vs jne, a swapped
compare) sits in a replace block and is seen only if it skips stores as an unpaired jump; the 10-instruction
walk calls two targets the same when they agree that far and differ later; a backward jump (loop) is only
checked paired; jump-table switches are not read (see switchscan.py); function extent is the span to the next
reported function's start, cut at the first int3, so an unreported function after a reported one is included;
an exact-text alignment can pair unrelated jumps in a long function with a poor alignment (the paired
leads of a low-scoring function are noisier than those of a 95%+ one); every lead is read against the code."""
import argparse
from collections import Counter
import difflib
import json
import re
import sys
from bisect import bisect_right
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from switchscan import Image  # noqa: E402

from capstone.x86 import X86_OP_IMM, X86_OP_MEM  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
REG = re.compile(r"\b(e?[abcd]x|e?[sd]i|e?[sb]p|[abcd][lh]|xmm\d|st\(\d\)|st)\b")
HEX = re.compile(r"0x[0-9a-f]+")
STORE_NOT = {"cmp", "test", "push", "fcom", "fcomp", "ucomiss", "comiss", "lea", "jmp", "call"}
MAXN = 6000
WALK = 10


class Ins:
    __slots__ = ("addr", "text", "norm", "wnorm", "mn", "target", "store", "call", "jump", "ret")


def decode(im, start, end):
    """linear decode start..end, cut at the first int3; -> (insns, addr -> index)"""
    out = []
    code = bytes(im.img[start - im.base:end - im.base])
    for i in im.md.disasm(code, start):
        if i.mnemonic == "int3":
            break
        x = Ins()
        x.addr, x.mn = i.address, i.mnemonic
        x.jump = i.mnemonic.startswith("j")
        x.call = i.mnemonic == "call"
        x.ret = i.mnemonic.startswith("ret")
        x.target = None
        ops = i.operands
        if (x.jump or x.call) and ops and ops[0].type == X86_OP_IMM:
            x.target = ops[0].imm
        x.store = bool(ops) and ops[0].type == X86_OP_MEM and i.mnemonic not in STORE_NOT
        if i.mnemonic.startswith(("stos", "movs", "rep")):
            x.store = True
        s = i.op_str
        if x.target is not None:
            s = "T"
        else:
            s = HEX.sub(lambda m: "D" if int(m.group(), 16) >= 0x100 else m.group(), s)
            s = REG.sub("R", s)
        x.text = f"{i.address:x}: {i.mnemonic} {i.op_str}"
        x.norm = i.mnemonic + " " + s
        x.wnorm = i.mnemonic + " " + re.sub(r"\[[^\]]*\]", "[M]", s) if x.target is None else x.norm
        out.append(x)
    return out, {x.addr: k for k, x in enumerate(out)}


def weight(ins):
    return 4 if (ins.store or ins.call) else 1


def walk(code, k):
    """normalised instruction texts from index k: follows unconditional jmps, stops at ret or WALK"""
    out = []
    seen = set()
    while k is not None and 0 <= k < len(code) and len(out) < WALK and k not in seen:
        seen.add(k)
        x = code[k]
        if x.mn == "jmp" and x.target is not None:
            k = IDX_OF[id(code)].get(x.target)
            continue
        out.append((k, x.wnorm))
        if x.ret:
            break
        k += 1
    return out


IDX_OF = {}


def same_place(co, io, cu, iu, ot, ut):
    """True if the first WALK instructions from the two targets are the same bag of instructions (memory
    operands masked, so scheduling and stack layout do not matter); else (False, differing orig, differing ours)"""
    a, b = walk(co, ot), walk(cu, ut)
    n = min(len(a), len(b), WALK)
    if len(a) < WALK and len(b) < WALK and len(a) != len(b):
        n = max(len(a), len(b))
    a, b = a[:n], b[:n]
    ca, cb = Counter(t for _, t in a), Counter(t for _, t in b)
    if ca == cb:
        return True, None, None
    da, db = ca - cb, cb - ca
    return False, [(k, t) for k, t in a if da[t] > 0], [(k, t) for k, t in b if db[t] > 0]


def anchors(n, m):
    """for each index of a stream of length n: nearest aligned index >= k (None past the last)"""
    nxt = [None] * n
    last = None
    for k in range(n - 1, -1, -1):
        if k in m:
            last = k
        nxt[k] = last
    return nxt


def relocated(src2dst, i, ot, snext, dcode, diidx, dnext, dalign_back):
    """True if the other build has a jump between the image of the aligned code before src[i] and the image
    of the aligned code at/after src[ot] that lands on that same image: the same branch, written with
    another mnemonic or on an unaligned line."""
    pre = i
    while pre >= 0 and pre not in src2dst:
        pre -= 1
    tgt = snext[ot]
    if pre < 0 or tgt is None:
        return False
    lo, hi = src2dst[pre], src2dst[tgt]
    for d in range(lo + 1, hi):
        y = dcode[d]
        if y.jump and y.target in diidx and (dnext[diidx[y.target]] == hi or abs(diidx[y.target] - hi) <= 4):
            return True
    return False


def scan(co, io, cu, iu):
    IDX_OF[id(co)], IDX_OF[id(cu)] = io, iu
    sm = difflib.SequenceMatcher(None, [x.norm for x in co], [x.norm for x in cu], autojunk=False)
    o2u, u2o = {}, {}
    for blk in sm.get_matching_blocks():
        for d in range(blk.size):
            o2u[blk.a + d] = blk.b + d
            u2o[blk.b + d] = blk.a + d
    no, nu = anchors(len(co), o2u), anchors(len(cu), u2o)
    leads = []
    for i, x in enumerate(co):
        if not x.jump or x.target is None or x.target not in io:
            continue
        ot = io[x.target]
        j = o2u.get(i)
        if j is not None:
            y = cu[j]
            if x.mn == "jmp":
                continue  # equal-text jmps pair by position only: crossed pairs of moved blocks are noise
            if y.target is None or y.target not in iu:
                continue
            ut = iu[y.target]
            if o2u.get(ot) == ut:
                continue
            ok, a, b = same_place(co, io, cu, iu, ot, ut)
            if ok:
                continue
            sc = sum(weight(co[k]) for k, _ in a) + sum(weight(cu[k]) for k, _ in b)
            leads.append((sc, "paired", co[i].addr, y.addr, x.mn, (i, ot, j, ut),
                          f"orig -> {x.target:#x} [{'; '.join(t for _, t in a)}]  ours -> {y.target:#x} [{'; '.join(t for _, t in b)}]"))
        elif ot > i:
            if relocated(o2u, i, ot, no, cu, iu, nu, None):
                continue
            sk = [k for k in range(i + 1, ot) if k in o2u]
            sc = sum(weight(co[k]) for k in sk)
            if sc:
                leads.append((sc, "orig-only", x.addr, None, x.mn, (i, ot, None, None),
                              f"jumps to {x.target:#x} over {len(sk)} aligned insns, {sum(1 for k in sk if co[k].store or co[k].call)} store/call"))
    for j, y in enumerate(cu):
        if not y.jump or y.target is None or y.target not in iu or j in u2o:
            continue
        ut = iu[y.target]
        if ut > j:
            if relocated(u2o, j, ut, nu, co, io, no, None):
                continue
            sk = [k for k in range(j + 1, ut) if k in u2o]
            sc = sum(weight(cu[k]) for k in sk)
            if sc:
                leads.append((sc, "ours-only", None, y.addr, y.mn, (None, None, j, ut),
                              f"jumps to {y.target:#x} over {len(sk)} aligned insns, {sum(1 for k in sk if cu[k].store or cu[k].call)} store/call"))
    return leads


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--orig", default=str(ROOT / "orig/Bionicle.exe"))
    ap.add_argument("--ours", default=str(ROOT / "build/Bionicle.exe"))
    ap.add_argument("--report", default=str(ROOT / "build/report.json"))
    ap.add_argument("--counted", default="/home/dev/Repos/matohero/build/scratch/counted.txt",
                    help="counted list (first word = address); 'none' = skip functions with matching 1.0")
    ap.add_argument("--func", help="only this original address")
    ap.add_argument("--min", type=int, default=4)
    ap.add_argument("--ctx", type=int, default=0, help="print N instructions after each jump and its target")
    ap.add_argument("--all", action="store_true", help="include counted functions")
    a = ap.parse_args()
    rep = [e for e in json.load(open(a.report))["data"] if e.get("type") == 1 and e.get("recomp") and not e.get("stub")]
    counted = set()
    if a.counted != "none" and Path(a.counted).exists():
        counted = {int(l.split()[0], 16) for l in open(a.counted) if l.strip()}
    ent = sorted((int(e["address"], 16), int(e["recomp"], 16), e) for e in rep)
    ostarts = [o for o, _, _ in ent]
    ustarts = sorted(u for _, u, _ in ent)
    O, U = Image(a.orig), Image(a.ours)
    nf = nl = 0
    for n, (o, u, e) in enumerate(ent):
        if a.func and int(a.func, 16) != o:
            continue
        if not a.all and not a.func and (o in counted or e["matching"] >= 1.0):
            continue
        oe = ostarts[n + 1] if n + 1 < len(ostarts) else o + 0x4000
        ue = ustarts[bisect_right(ustarts, u)] if bisect_right(ustarts, u) < len(ustarts) else u + 0x4000
        co, io = decode(O, o, min(oe, o + 0x10000))
        cu, iu = decode(U, u, min(ue, u + 0x10000))
        if not co or not cu or len(co) > MAXN or len(cu) > MAXN:
            continue
        nf += 1
        leads = [l for l in scan(co, io, cu, iu) if l[0] >= a.min]
        if not leads:
            continue
        nl += len(leads)
        for sc, kind, oa, ua, mn, ix, txt in sorted(leads, key=lambda l: -l[0]):
            print(f"{sc:4d} {o:#x} {e['name']} ({e['matching']*100:.1f}%) {kind} {mn} orig {oa and hex(oa)} ours {ua and hex(ua)}: {txt}")
            if a.ctx:
                for tag, code, k, t in (("orig", co, ix[0], ix[1]), ("ours", cu, ix[2], ix[3])):
                    if k is None:
                        continue
                    print(f"      {tag} {code[k].text}   | fall-through:")
                    for q in code[k + 1:k + 1 + a.ctx]:
                        print(f"          {q.text}")
                    print(f"        target:")
                    for q in code[t:t + a.ctx + 2]:
                        print(f"          {q.text}")
    print(f"functions scanned {nf}, leads {nl}", file=sys.stderr)


if __name__ == "__main__":
    main()
