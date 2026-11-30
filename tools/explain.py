#!/usr/bin/env python3
"""One-page "what differs" summary of a function, our build against the original, for a hand-pass brief.

  tools/explain.py 0xADDR [0xADDR ...] [--fresh] [--long] [--no-log]

Run after tools/build.py and a reccmp --json run (the address maps and scores come from
build/report.json). Gathers what the separate tools report, so a worker starts from the right lead:

  1. name, source file:line, our size and the original's Ghidra extent, reccmp score. When ours is
     shorter than the original, reccmp reads the original only over our length, so a trailing
     ours-only `pop`/`ret` in the diff is an artifact of the extent, not a difference (flagged).
  2. frame: orig vs ours size and saved registers (tools/frames.py); when they differ, the stack-slot
     rows whose profile differs (tools/slots.py).
  3. residue class, from the instruction multiset left after normalising registers, stack slots,
     immediates and jump targets (the 2026-11-29 audit's classifier): reg-only / slot-only /
     reorder (the same instructions in another order) / reorder + <=4 instructions / genuinely
     different / size mismatch; with the orig-only and ours-only instruction shapes.
  4. the first divergence: the first differing instruction block, with the source line ours maps
     to (reccmp's `(file.cpp:N)` mark nearest before it, so it can be a statement early) and context.
  5. detector signals (tools/opdiff.py kinds, tools/pushdiff.py, frame) with the usual source pattern.
  6. float sums (tools/fgroup.py): counts and the DIFFERENT sums.
  7. lines of docs/log.md that mention the function (earlier passes), trimmed.

`reccmp --verbose ADDR` (about 5 s) is cached in build/scratch/explain/ADDR.txt and shared with
fgroup; --fresh reruns it (after a rebuild; the script warns when the cache or build/report.json is
older than build/Bionicle.exe). --long prints more of each section. Limits: reccmp's diff leaves out
unchanged stretches between hunks, so multisets and the first divergence cover the diff hunks only;
the slot table follows slots.py's straight-line stack model."""
import argparse
import bisect
import collections
import json
import re
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import capstone  # noqa: E402,F401  (frames needs it)
import fgroup  # noqa: E402
import frames  # noqa: E402
import opdiff  # noqa: E402
import pushdiff  # noqa: E402

CACHE = ROOT / "build" / "scratch" / "explain"

# Usual source pattern behind each detector kind (tools/opdiff.py docstring), one line each.
PATTERNS = {
    "idiv": "a `/` or `%` done by magic-number multiply on one side (`x - x / 6 * 6` for the remainder), or the reverse",
    "imul-magic": "the original's magic-number divide (`mov eax, 0x2aaaaaab; imul`), ours a real div or the reverse",
    "rep stos": "a memset/array clear written as a loop or stores on the other side",
    "rep movs": "a struct copy written field by field on the other side (or the reverse)",
    "setcc": "a boolean computed into a register (`(a | b | (c != 0)) == 0`, `x = a < b`) where the other side branches",
    "fchs": "a negation the other side folds (`a - b` vs `-b + a`), or a `-x` hoisted once",
    "fabs": "`fabsf` vs the bit-mask fabs (`*(int *)&r = *(int *)&f & 0x7fffffff`)",
    "cdq": "signed divide by a power of two vs an unsigned one or a shift",
    "sar": "signed divide/shift vs unsigned",
    "movsx": "a signed vs an unsigned char/short (field or local type)",
    "movzx": "a signed vs an unsigned char/short (field or local type)",
    "ftol": "`(int)f` through `_ftol2` vs `fistp` (a cast the other side avoids)",
    "fistp": "`(int)f` through `_ftol2` vs `fistp` (a cast the other side avoids)",
    "sbb/neg": "a branch-free select (`x ? a : b` with constants) vs a branch",
    "args": "a call's constant arguments differ (pushdiff): often a logic bug or a wrong constant",
    "permuted": "a call's constant arguments in another order (pushdiff)",
}

REG = r"\b(e?[abcd]x|e?[sd]i|e?[sb]p|[abcd][lh]|st\(\d\)|xmm\d|mm\d)\b"
ANSI = re.compile(r"\x1b\[[0-9;]*m")
LINE = re.compile(r"^(0x[0-9a-f]+| {2,}) : ([+-]?)(.*)$")
SRC = re.compile(r"\t\((\S+?:\d+)\)\s*$")


def norm_reg(s):
    return re.sub(REG, "R", s)


def norm_slot(s):
    return re.sub(r"\[(esp|ebp)\s*[+-]\s*0x[0-9a-f]+\]", r"[\1+N]", re.sub(r"\[(esp|ebp)\]", r"[\1+N]", s))


def norm_imm(s):
    return re.sub(r"\b0x[0-9a-f]+\b", "IMM", s)


def norm_jmp(s):
    return re.sub(r"^(j\w+|call|loop\w*)\s+-?0x[0-9a-f]+", r"\1 T", s)


def full_norm(s):
    return norm_imm(norm_slot(norm_reg(norm_jmp(s))))


def bare(text):
    return SRC.sub("", text).strip()


# ---------------------------------------------------------------- data sources

class Ctx:
    def __init__(self):
        t = time.time()
        self.report = {e["address"]: e for e in json.load(open(ROOT / "build" / "report.json"))["data"]}
        self.sizes = {}
        import csv
        for r in csv.DictReader(open(ROOT / "ghidra" / "export" / "functions.csv")):
            self.sizes[int(r["address"], 16)] = int(r["size"])
        self.orig = frames.Exe(ROOT / "orig" / "Bionicle.exe")
        self.ours = frames.Exe(ROOT / "build" / "Bionicle.exe")
        self.map = None
        self.src = None
        ident_path = ROOT / "build" / "offset_identical.json"
        ident = json.load(open(ident_path)) if ident_path.exists() else []
        self.ident = {int(a, 16) if isinstance(a, str) else a for a in ident}
        self.log = None
        self.exe_time = (ROOT / "build" / "Bionicle.exe").stat().st_mtime
        self.load_time = time.time() - t

    def map_addrs(self):
        if self.map is None:
            addrs = set()
            for line in open(ROOT / "build" / "Bionicle.map", encoding="latin-1"):
                m = re.match(r"\s+0001:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8}) f", line)
                if m:
                    addrs.add(int(m.group(2), 16))
            self.map = sorted(addrs)
        return self.map

    def our_size(self, ra):
        """Our function's length: the gap to the next map symbol, minus trailing int3/nop padding."""
        addrs = self.map_addrs()
        i = bisect.bisect_right(addrs, ra)
        if i >= len(addrs):
            return None
        off = ra - self.ours.base
        code = bytes(self.ours.img[off:addrs[i] - self.ours.base])
        return len(code.rstrip(b"\xcc\x90"))

    def source_loc(self, addr):
        if self.src is None:
            self.src = {}
            for f in sorted((ROOT / "src").rglob("*")):
                if f.suffix in (".c", ".cpp"):
                    text = f.read_text(errors="replace")
                    if "FUNCTION" not in text:
                        continue
                    for n, ln in enumerate(text.splitlines(), 1):
                        m = re.search(r"//\s*FUNCTION:\s*BIONICLE\s+0x([0-9a-f]+)", ln)
                        if m:
                            self.src[int(m.group(1), 16)] = f"{f.relative_to(ROOT)}:{n}"
        return self.src.get(addr, "?")


def verbose(addr, fresh):
    f = CACHE / f"{addr}.txt"
    if fresh or not f.exists():
        out = subprocess.run([str(ROOT / "tools" / "reccmp"), "reccmp", "--target", "BIONICLE", "--no-color", "--verbose", addr],
                             capture_output=True, text=True, cwd=ROOT).stdout
        CACHE.mkdir(parents=True, exist_ok=True)
        f.write_text(ANSI.sub("", out))
    return f.read_text(), f


def parse(text):
    """Verbose text -> blocks: ("both", [(addr, insn, src)]) or ("diff", [orig lines], [ours lines]),
    and the score from the closing line (or None)."""
    blocks = []
    cur = None
    for ln in text.splitlines():
        m = LINE.match(ln)
        if not m or not m.group(3).strip():
            continue
        addr, sign, insn = m.groups()
        sm = SRC.search(insn)
        item = (addr.strip(), bare(insn), sm.group(1) if sm else None)
        if sign:
            if cur is None or cur[0] != "diff":
                cur = ("diff", [], [])
                blocks.append(cur)
            (cur[1] if sign == "-" else cur[2]).append(item)
        else:
            if cur is None or cur[0] != "both":
                cur = ("both", [])
                blocks.append(cur)
            cur[1].append(item)
    sc = re.search(r"only ([0-9.]+)% similar", text)
    return blocks, float(sc.group(1)) / 100 if sc else None


def as_entry(blocks):
    """The report.json diff shape, for opdiff/pushdiff."""
    def txt(i):
        return i[1] + (f"\t({i[2]})" if i[2] else "")
    parts = []
    for b in blocks:
        if b[0] == "both":
            parts.append({"both": [[i[0], txt(i), ""] for i in b[1]]})
        else:
            parts.append({"orig": [[i[0], txt(i)] for i in b[1]], "recomp": [[i[0], txt(i)] for i in b[2]]})
    return {"diff": [["@@", parts]]}


def residue(blocks):
    """The audit's classifier: counts of reg/slot/jmp/imm-only pairs, reordered lines, genuine ones."""
    pr = ps = pj = pi = 0
    ou, ru = [], []
    n_o = n_r = 0
    for b in blocks:
        if b[0] == "both":
            n_o += len(b[1])
            n_r += len(b[1])
            continue
        o = [i[1] for i in b[1]]
        r = [i[1] for i in b[2]]
        n_o += len(o)
        n_r += len(r)
        k = min(len(o), len(r))
        for a, c in zip(o[:k], r[:k]):
            if a == c:
                continue
            if norm_reg(a) == norm_reg(c):
                pr += 1
            elif norm_slot(norm_reg(a)) == norm_slot(norm_reg(c)):
                ps += 1
            elif norm_jmp(a) == norm_jmp(c):
                pj += 1
            elif norm_imm(a) == norm_imm(c):
                pi += 1
            else:
                ou.append(a)
                ru.append(c)
        ou += o[k:]
        ru += r[k:]
    mo = collections.Counter(full_norm(x) for x in ou)
    mr = collections.Counter(full_norm(x) for x in ru)
    eo, er = mo - mr, mr - mo
    genuine = sum(eo.values()) + sum(er.values())
    reorder = len(ou) + len(ru) - genuine
    if genuine == 0 and reorder == 0:
        if ps == pj == pi == 0:
            cls = "reg-only"
        elif pr == pj == pi == 0:
            cls = "slot-only"
        elif pi == 0:
            cls = "reg+slot+jmp only"
        else:
            cls = "imm/address only"
    elif genuine == 0:
        cls = "pure reorder (+reg/slot)"
    elif genuine <= 4:
        cls = "reorder + <=4 instructions" if reorder else "<=4 instructions, no reorder"
    elif abs(n_o - n_r) > 0.15 * max(n_o, n_r, 1):
        cls = "size mismatch"
    else:
        cls = "genuinely different"
    return dict(cls=cls, reg=pr, slot=ps, jmp=pj, imm=pi, reorder=reorder, genuine=genuine, eo=eo, er=er)


# ---------------------------------------------------------------- sections

def fmt_counter(c, n):
    items = c.most_common(n)
    s = ", ".join(f"{v}x {k}" if v > 1 else k for k, v in items)
    if len(c) > n:
        s += f", ... (+{len(c) - n} shapes)"
    return s or "(none)"


def slot_rows(addr):
    out = subprocess.run([sys.executable, str(ROOT / "tools" / "slots.py"), "0x%x" % addr], capture_output=True,
                         text=True, cwd=ROOT, timeout=120).stdout
    tabs, cur = {}, None
    for ln in out.splitlines():
        if ln.startswith("== "):
            cur = ln.split()[1]
            tabs[cur] = {}
        elif cur and ln.strip().startswith("S"):
            m = re.match(r"\s*(S\d+)\s+n=(\d+)\s+first=\d+\s+last=\d+\s+sz=(\d+)\s+(\w*)", ln)
            if m:
                tabs[cur][m.group(1)] = f"n={m.group(2)} sz={m.group(3)} {m.group(4)}"
    return tabs


def log_lines(ctx, name, addr, limit):
    if ctx.log is None:
        ctx.log = (ROOT / "docs" / "log.md").read_text(errors="replace").splitlines()
    short = name.split("::")[-1]
    pats = [re.compile(r"(?<![\w])" + re.escape(addr) + r"(?![\w])", re.I),
            re.compile(r"(?<![\w])" + re.escape(name) + r"(?![\w])")]
    if len(short) >= 6:
        pats.append(re.compile(r"(?<![\w])" + re.escape(short) + r"(?![\w])"))
    hits = []
    for n, ln in enumerate(ctx.log, 1):
        for p in pats:
            m = p.search(ln)
            if m:
                a = max(0, m.start() - 90)
                b = min(len(ln), m.end() + 190)
                hits.append(f"  log.md:{n}: " + ("..." if a else "") + ln[a:b].strip() + ("..." if b < len(ln) else ""))
                break
    return hits[:limit], len(hits)


def explain(ctx, addr_s, fresh, long):
    addr = int(addr_s, 16)
    key = "0x%x" % addr
    e = ctx.report.get(key)
    if e is None or not e.get("recomp"):
        print(f"{key}: not in build/report.json (or no recompiled counterpart)\n")
        return
    ra = int(e["recomp"], 16)
    name = e["name"]
    score = e.get("matching", 0)
    if score >= 1.0:
        print(f"== {name}  {key} (ours {ra:#x})  100.00%\n   exact: no differing instructions\n")
        return
    t0 = time.time()
    text, cfile = verbose(key, fresh)
    t_reccmp = time.time() - t0
    blocks, vscore = parse(text)
    osz = ctx.sizes.get(addr)
    rsz = ctx.our_size(ra)
    entry = as_entry(blocks)

    L = 40 if long else 10
    # 1 header
    print(f"== {name}  {key} (ours {ra:#x})  {100 * score:.2f}%" + (" [stub]" if e.get("stub") else "")
          + (" [effective match]" if e.get("effective") else "") + (" [offset-identical]" if addr in ctx.ident else ""))
    print(f"   source {ctx.source_loc(addr)}   size ours {rsz} B, orig (Ghidra extent) {osz if osz is not None else "n/a (not in functions.csv)"} B"
          + (f" ({rsz - osz:+d})" if rsz is not None and osz is not None else ""))
    stale = [w for w, t in (("build/report.json", (ROOT / "build" / "report.json").stat().st_mtime),
                            ("cached reccmp output", cfile.stat().st_mtime)) if t < ctx.exe_time - 1]
    if stale:
        print(f"   WARNING: {' and '.join(stale)} older than build/Bionicle.exe: rerun reccmp --json / use --fresh")
    if vscore is not None and abs(vscore - score) > 0.0005:
        print(f"   WARNING: verbose score {100 * vscore:.2f}% differs from report.json's {100 * score:.2f}% (stale report?)")
    if score >= 1.0 or not any(b[0] == "diff" for b in blocks):
        print("   exact: no differing instructions\n")
        return
    last = blocks[-1]
    tail_artifact = False
    if rsz is not None and osz is not None and rsz < osz:
        tail_artifact = (last[0] == "diff" and not last[1] and bool(last[2]) and last[2][-1][1].startswith("ret")
                         and all(re.match(r"(pop|ret|add esp|mov esp|leave)", i[1]) for i in last[2]))
        print(f"   OURS SHORTER than the original by {osz - rsz} B: reccmp reads the original only over our length"
              + ("; the trailing ours-only epilogue (pop/ret) is that artifact (known): left out below" if tail_artifact
                 else "; a diff at the very end may be that artifact"))
        if tail_artifact:
            blocks = blocks[:-1]
            entry = as_entry(blocks)
            if not any(b[0] == "diff" for b in blocks):
                print("   nothing else differs: only the extent artifact (the score is not a real difference)\n")
                return
    elif rsz is not None and osz is not None and rsz > osz:
        print(f"   ours longer by {rsz - osz} B")

    # 2 frame
    fo, ao, po = ctx.orig.frame(addr)
    fr, ar, pr = ctx.ours.frame(ra)
    same = (fo == fr or fo + 4 * po == fr + 4 * pr) and ao == ar
    fl = f"   frame: orig {fo:#x}{' aligned' if ao else ''} +{po} saved regs, ours {fr:#x}{' aligned' if ar else ''} +{pr} saved regs"
    if same:
        print(fl + " (same)")
    else:
        print(fl + f"  DIFFERS by {(fr + 4 * pr) - (fo + 4 * po):+#x}" + (" (aligned on one side only)" if ao != ar else ""))
        try:
            tabs = slot_rows(addr)
            o, r = tabs.get("orig", {}), tabs.get("ours", {})
            po_c = collections.Counter(o.values())
            pr_c = collections.Counter(r.values())
            eo_, er_ = po_c - pr_c, pr_c - po_c
            if not eo_ and not er_:
                print(f"   slots: the same {len(o)} slot profiles in both, only numbered/ordered differently "
                      "(a slot-numbering difference: tools/slots.py -v, docs/matching.md)")
            else:
                print(f"   slots: {len(o)} orig / {len(r)} ours; profiles (refs, size, w/r/a order) only on one side:")
                inv_o = {}
                inv_r = {}
                for s_, v in o.items():
                    inv_o.setdefault(v, []).append(s_)
                for s_, v in r.items():
                    inv_r.setdefault(v, []).append(s_)
                rows = [("orig", v, c, inv_o[v][:c]) for v, c in eo_.items()] + [("ours", v, c, inv_r[v][:c]) for v, c in er_.items()]
                for side, v, c, ss in rows[:L + 4]:
                    print(f"     {side}-only {v:24s} x{c} ({' '.join(ss)})")
                if len(rows) > L + 4:
                    print(f"     ... {len(rows) - L - 4} more")
        except Exception as ex:  # noqa: BLE001
            print(f"   (slots.py failed: {ex})")

    # 3 residue
    rs = residue(blocks)
    nd = sum(1 for b in blocks if b[0] == "diff")
    print(f"   residue: {rs['cls']}  [{nd} diff blocks; paired reg {rs['reg']}, slot {rs['slot']}, jmp {rs['jmp']}, imm {rs['imm']}; "
          f"reordered lines {rs['reorder']}; unmatched instructions {rs['genuine']}]")
    if rs["genuine"]:
        print(f"     orig-only: {fmt_counter(rs['eo'], 6 if long else 4)}")
        print(f"     ours-only: {fmt_counter(rs['er'], 6 if long else 4)}")

    # 4 first divergence
    def trivial(b):  # only jump/call target offsets differ (a consequence of size changes)
        return b[0] == "diff" and len(b[1]) == len(b[2]) and all(norm_jmp(x[1]) == norm_jmp(y[1]) for x, y in zip(b[1], b[2]))
    diffs = [i for i, b in enumerate(blocks) if b[0] == "diff"]
    bi = next((i for i in diffs if not trivial(blocks[i])), diffs[0])
    prior = [i for b in blocks[:bi] if b[0] == "both" for i in b[1] if i[2]]
    b = blocks[bi]
    ctxb = blocks[bi - 1][1][-(5 if long else 3):] if bi > 0 else []
    after = blocks[bi + 1][1][:(4 if long else 2)] if bi + 1 < len(blocks) and blocks[bi + 1][0] == "both" else []
    srcl = next((i[2] for i in b[2] + b[1] if i[2]), None) or (prior[-1][2] if prior else None)
    skipped = len([i for i in diffs if i < bi])
    print(f"   first divergence{f' (skipping {skipped} jump-offset-only block(s))' if skipped else ''} "
          f"(ours maps to {srcl or '?'}; the nearest `(file:N)` mark at or before it):")
    for i in ctxb:
        print(f"       {i[0]:>9s}  {i[1]}" + (f"   ({i[2]})" if i[2] else ""))
    cap = 12 if long else 6
    for sign, items in (("-", b[1]), ("+", b[2])):
        for i in items[:cap]:
            print(f"     {sign} {i[0]:>9s}  {i[1]}" + (f"   ({i[2]})" if i[2] else ""))
        if len(items) > cap:
            print(f"     {sign} ... {len(items) - cap} more")
    for i in after:
        print(f"       {i[0]:>9s}  {i[1]}" + (f"   ({i[2]})" if i[2] else ""))
    if nd > 1:
        marks = []
        for blk in blocks[bi + 1:]:
            if blk[0] == "diff" and not trivial(blk):
                marks.append(blk[1][0][0] if blk[1] else "(ours-only)")
        print(f"   other non-trivial diff blocks at orig {' '.join(marks[:8])}" + (f" ... ({len(marks)} more)" if len(marks) > 8 else ""))

    # 5 signals
    sig = []
    so, sr = opdiff.sequences(entry["diff"])
    co, cr = opdiff.count(so), opdiff.count(sr)
    for k in sorted(set(co) | set(cr)):
        if co[k] != cr[k]:
            sig.append((f"op:{k} (orig {co[k]}, ours {cr[k]})", PATTERNS.get(k, "")))
    try:
        if pushdiff.permuted_arguments(entry):
            sig.append(("permuted", PATTERNS["permuted"]))
        po_, pr_ = pushdiff.sequences(entry["diff"])
        calls_o, calls_r = pushdiff.calls(po_), pushdiff.calls(pr_)
        for callee in set(calls_o) & set(calls_r):
            sg = lambda lst: collections.Counter(
                tuple(pushdiff.kind(p) for p in a if pushdiff.kind(p)[0] in ("imm", "str")) for a in lst)
            if len(calls_o[callee]) == len(calls_r[callee]) and sg(calls_o[callee]) != sg(calls_r[callee]):
                sig.append((f"args ({callee})", PATTERNS["args"]))
                break
    except Exception:  # noqa: BLE001
        pass
    if rs["genuine"]:
        wide = lambda c: collections.Counter(re.sub(r"\b(byte|word|dword|qword) ptr", "SZ ptr", k) for k in c.elements())
        if wide(rs["eo"]) == wide(rs["er"]) and rs["eo"] != rs["er"]:
            sig.append(("operand width", "the same instructions with another access width (`dword ptr` vs `byte ptr`): "
                        "a field/local declared as another type, or a flag test through a wider/narrower mask"))
    if not same:
        sig.append((f"frame{(fr + 4 * pr) - (fo + 4 * po):+#x}", "a missing/extra temporary or local (multiple of 16: a VuVec/VuMtx temp); see frames.py"))
    if sig:
        print("   signals:")
        for s, p in sig:
            print(f"     {s}" + (f": {p}" if p else ""))
    else:
        print("   signals: none (likely register / slot-tie / scheduling residue)")

    # 6 float sums
    try:
        r = fgroup.analyze(key, CACHE, False)
        n = len(r["pairs"])
        if n or r["unpaired_orig"] or r["unpaired_ours"]:
            same_n = sum(p[2] for p in r["pairs"])
            print(f"   float sums: {n} paired, {same_n} SAME, {n - same_n} DIFFERENT, "
                  f"{len(r['unpaired_orig'])}+{len(r['unpaired_ours'])} unpaired, {r['bad_orig']}+{r['bad_ours']} unparsed")
            shown = 0
            for ro, rn, ok, _ in r["pairs"]:
                if ok:
                    continue
                if shown >= L:
                    print("     ... more (tools/fgroup.py)")
                    break
                shown += 1
                print(f"     DIFFERENT {ro[1]} ({ro[3] or '?'}): orig {fgroup.render(ro[2])}  |  ours {fgroup.render(rn[2])}")
    except Exception as ex:  # noqa: BLE001
        print(f"   float sums: fgroup failed ({ex})")

    # 7 log
    if "--no-log" not in sys.argv:
        hits, total = log_lines(ctx, name, key, 8 if long else 4)
        if hits:
            print(f"   docs/log.md ({total} line{'s' if total != 1 else ''} mention it):")
            print("\n".join(hits))
        else:
            print("   docs/log.md: no earlier pass mentions it")
    print(f"   (reccmp {t_reccmp:.1f}s)\n")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("addrs", nargs="+")
    ap.add_argument("--fresh", action="store_true", help="rerun reccmp --verbose instead of using the cache")
    ap.add_argument("--long", action="store_true", help="print more of each section")
    ap.add_argument("--no-log", action="store_true", help="skip the docs/log.md lines")
    args = ap.parse_args()
    ctx = Ctx()
    for a in args.addrs:
        try:
            explain(ctx, a, args.fresh, args.long)
        except Exception as ex:  # noqa: BLE001
            print(f"{a}: failed: {type(ex).__name__}: {ex}\n")


if __name__ == "__main__":
    main()
