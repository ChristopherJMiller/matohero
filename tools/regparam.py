#!/usr/bin/env python3
"""Register parameters of a function, the original's against ours.

  tools/regparam.py 0xADDR [0xADDR ...] [--no-compile]
  tools/regparam.py --scan [--min 0] [--max 99.999] [--top N]
  tools/regparam.py --selftest

MSVC 7.1 gives a `static` function whose address isn't taken a calling convention of its own:
some parameters arrive in registers (eax, ecx, edx, and the callee-saved ebx, esi, edi; never
ebp, which this tool therefore ignores), the rest on the stack. Which parameter gets which register follows the callee's own
register allocation (docs/matching.md, "Register parameters of a static function"), and the
callers' code follows the callee. This tool reads the convention from the machine code:

  * A register is a parameter when the function reads it before writing it on some path (its
    live-in set), from a forward "defined on every path" analysis over the function's control
    flow graph, jump tables included. `xor r, r` and `sub r, r` are writes. A call writes eax,
    ecx and edx, and reads the callee's own live-in registers (a forwarder such as
    `mov edx, esi; call f` then inherits f's register parameters); C runtime callees are not
    looked into.
  * A `push R` of an undefined callee-saved register is a save when the function also pops R,
    and a use (R is a parameter pushed as an argument) when it never does: a register parameter
    that arrives in a callee-saved register is never saved by the callee. `push ecx` as the
    first instruction with no `pop ecx` is either a 4-byte frame or a use; the callers decide
    (one of them must write ecx after its previous call), and without callers it is shown as
    `ecx?`.

For one address it prints the original's and our register parameters, each call site's setup
(the last write to each parameter register before the call, and the stack bytes popped after
it), and our parameter names from an /FAs compile of the source file (`; _node1$ = ebx`).
Our listing is the ground truth for our side; the original's names are for the reader to work
out from its callers' setup lines.

--scan lists every function of build/report.json whose register parameters differ between the
original and our build, ranked by the bytes at stake: the unmatched bytes of the callee plus
those of its callers. Run it after tools/build.py and a reccmp --json run.

Limits: a parameter the callee never reads (only passes on in the same register to a callee
this analysis can't see into, such as an indirect call) is missed; a function reached only
through a table has no call sites to settle `ecx?`. C++ members show `ecx` on both sides
(thiscall), which is not a difference."""
import argparse
import bisect
import csv
import json
import re
import subprocess
import sys
from pathlib import Path

import capstone
from capstone import x86_const as X

ROOT = Path(__file__).resolve().parent.parent
LIBRARY_START = 0x5B4A34
REGS = ("eax", "ecx", "edx", "ebx", "esi", "edi")     # ebp is never a register parameter
CALLEE_SAVED = ("ebx", "esi", "edi", "ebp")
SCRATCH = ("eax", "ecx", "edx")
FULL = {}
for _full, _subs in (("eax", "eax ax al ah"), ("ecx", "ecx cx cl ch"), ("edx", "edx dx dl dh"),
                     ("ebx", "ebx bx bl bh"), ("esi", "esi si"), ("edi", "edi di")):
    for _s in _subs.split():
        FULL[_s] = _full


class Image:
    """A PE image, or raw code at a base address (the selftest)."""

    def __init__(self, path=None, raw=None, base=0x400000):
        if raw is not None:
            self.base, self.img = base, bytes(raw)
            self.text = (base, base + len(raw))
        else:
            import pefile
            pe = pefile.PE(str(path), fast_load=True)
            self.base = pe.OPTIONAL_HEADER.ImageBase
            self.img = pe.get_memory_mapped_image()
            sec = next(s for s in pe.sections if s.Name.rstrip(b"\0") == b".text")
            self.text = (self.base + sec.VirtualAddress, self.base + sec.VirtualAddress + sec.Misc_VirtualSize)
        self.md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        self.md.detail = True
        self.starts = []       # sorted known function starts
        self.memo = {}
        self.opaque = lambda addr: False   # callees not looked into (the C runtime)

    def set_starts(self, starts):
        self.starts = sorted(set(starts))
        self.memo = {}

    def next_start(self, addr):
        i = bisect.bisect_right(self.starts, addr)
        return self.starts[i] if i < len(self.starts) else self.text[1]

    def containing(self, addr):
        i = bisect.bisect_right(self.starts, addr) - 1
        return self.starts[i] if i >= 0 else None

    def decode(self, addr):
        off = addr - self.base
        return next(self.md.disasm(self.img[off:off + 16], addr, 1), None)

    def dword(self, addr):
        off = addr - self.base
        return int.from_bytes(self.img[off:off + 4], "little")

    def call_sites(self):
        """{target: [call instruction addresses]} from a raw scan of .text for `call rel32` whose
        target is a known function start."""
        if hasattr(self, "_sites"):
            return self._sites
        known = set(self.starts)
        out = {}
        lo, hi = self.text[0] - self.base, self.text[1] - self.base
        img = self.img
        i = img.find(b"\xe8", lo, hi)
        while i != -1 and i + 5 <= hi:
            t = (self.base + i + 5 + int.from_bytes(img[i + 1:i + 5], "little", signed=True)) & 0xFFFFFFFF
            if t in known:
                out.setdefault(t, []).append(self.base + i)
            i = img.find(b"\xe8", i + 1, hi)
        self._sites = out
        return out


class Info:
    def __init__(self):
        self.live_in = set()
        self.maybe = set()         # `ecx?`: a first-instruction push with no pop
        self.ret_pop = 0
        self.saves = []
        self.insns = 0


def _regs(ins):
    """(read, written) full registers of an instruction, with the idioms that only write."""
    try:
        r, w = ins.regs_access()
    except capstone.CsError:
        return set(), set()
    rd = {FULL[ins.reg_name(x)] for x in r if ins.reg_name(x) in FULL}
    wr = {FULL[ins.reg_name(x)] for x in w if ins.reg_name(x) in FULL}
    ops = ins.operands
    if ins.mnemonic in ("xor", "sub", "sbb") and len(ops) == 2 and ops[0].type == X.X86_OP_REG \
            and ops[1].type == X.X86_OP_REG and ops[0].reg == ops[1].reg:
        rd.discard(FULL.get(ins.reg_name(ops[0].reg)))
    return rd, wr


def analyze(image, start, _stack=()):
    """Info for the function at start (memoised)."""
    if start in image.memo:
        return image.memo[start]
    info = Info()
    if start in _stack or not (image.text[0] <= start < image.text[1]) or image.opaque(start):
        return info
    end = image.next_start(start)
    # Control flow graph.
    nodes, work = {}, [start]
    pops = set()
    while work:
        a = work.pop()
        if a in nodes or not (start <= a < end):
            continue
        ins = image.decode(a)
        if ins is None:
            nodes[a] = (None, [], None)
            continue
        succ, call = [], None
        m, ops = ins.mnemonic, ins.operands
        nxt = a + ins.size
        if m in ("ret", "retn", "retf", "int3"):
            if m.startswith("ret") and ops:
                info.ret_pop = ops[0].imm
        elif m == "jmp":
            if ops[0].type == X.X86_OP_IMM:
                t = ops[0].imm
                if start <= t < end:
                    succ.append(t)
                else:
                    call = t            # a tail call
            elif ops[0].type == X.X86_OP_MEM and ops[0].mem.index and ops[0].mem.scale == 4:
                tbl = ops[0].mem.disp & 0xFFFFFFFF
                for k in range(1024):
                    if not (image.text[0] <= tbl + 4 * k < image.text[1] - 4):
                        break
                    t = image.dword(tbl + 4 * k)
                    if not (start <= t < end):
                        break
                    succ.append(t)
        elif m.startswith("j") or m.startswith("loop"):
            succ.append(nxt)
            if ops and ops[0].type == X.X86_OP_IMM:
                t = ops[0].imm
                if start <= t < end:
                    succ.append(t)
        else:
            if m == "call" and ops[0].type == X.X86_OP_IMM:
                call = ops[0].imm
            if m == "pop" and ops[0].type == X.X86_OP_REG:
                pops.add(FULL.get(ins.reg_name(ops[0].reg)))
            if m == "leave":
                pops.add("ebp")
            succ.append(nxt)
        nodes[a] = (ins, succ, call)
        work.extend(succ)
    info.insns = len(nodes)
    # Per-instruction reads and writes.
    eff = {}
    for a, (ins, succ, call) in nodes.items():
        if ins is None:
            eff[a] = (set(), set(), None)
            continue
        rd, wr = _regs(ins)
        push = None
        m = ins.mnemonic
        ops2 = ins.operands
        # Alignment padding (`lea ebx,[ebx]`, `mov edi,edi`) neither reads nor writes: counting it
        # as a read made callee-saved registers look like parameters.
        if (m == "lea" and len(ops2) == 2 and ops2[1].type == X.X86_OP_MEM
                and ops2[1].mem.index == 0 and ops2[1].mem.disp == 0
                and ops2[1].mem.base == ops2[0].reg) or (
                m == "mov" and len(ops2) == 2 and ops2[0].type == X.X86_OP_REG
                and ops2[1].type == X.X86_OP_REG and ops2[0].reg == ops2[1].reg):
            rd, wr = set(), set()
        if m == "push" and ins.operands[0].type == X.X86_OP_REG:
            push = FULL.get(ins.reg_name(ins.operands[0].reg))
            rd.discard(push)
        if m in ("call", "jmp") and call is not None:
            sub = analyze(image, call, _stack + (start,))
            rd |= sub.live_in
            if m == "call":
                wr |= set(SCRATCH)
        elif m == "call":
            wr |= set(SCRATCH)
        eff[a] = (rd, wr, push)
    # Registers defined on every path to each instruction (intersection at joins).
    ALL = frozenset(REGS)
    defined = {a: ALL for a in nodes}
    defined[start] = frozenset()
    work = [start]
    while work:
        a = work.pop()
        out = defined[a] | eff[a][1]
        for s in nodes[a][1]:
            if s in nodes:
                new = defined[s] & out
                if new != defined[s] or s not in eff:
                    defined[s] = new
                    work.append(s)
    reached = set()
    work = [start]
    while work:
        a = work.pop()
        if a in reached or a not in nodes:
            continue
        reached.add(a)
        work.extend(nodes[a][1])
    for a in sorted(reached):
        rd, wr, push = eff[a]
        info.live_in |= rd - defined[a]
        if push and push not in defined[a]:
            if push in CALLEE_SAVED:
                if push in pops:
                    info.saves.append(push)
                else:
                    info.live_in.add(push)
            elif push == "ecx" and a == start and "ecx" not in pops:
                info.maybe.add("ecx")
            elif not (push == "ecx" and a == start):
                info.live_in.add(push)
    info.live_in.discard(None)
    info.maybe -= info.live_in
    image.memo[start] = info
    return info


def site_setup(image, site, regs):
    """For a call at `site`: {reg: text of the last instruction writing it before the call, or
    None}, whether each scratch register was written after the previous call, and the stack
    bytes popped right after the call. Linear decode from the containing function's start."""
    f = image.containing(site)
    last, since_call = {}, set()
    a = f
    ok = False
    while a is not None and a < site:
        ins = image.decode(a)
        if ins is None:
            break
        if ins.mnemonic == "call":
            since_call = set()
            for r in SCRATCH:
                last.pop(r, None)
        else:
            _, wr = _regs(ins)
            for r in wr:
                last[r] = f"{ins.mnemonic} {ins.op_str}"
                since_call.add(r)
        a += ins.size
        ok = a == site
    if not ok:
        return None
    pop = 0
    nxt = image.decode(site + 5)
    if nxt is not None and nxt.mnemonic == "add" and nxt.op_str.startswith("esp,"):
        pop = nxt.operands[1].imm
    return {r: last.get(r) for r in regs}, since_call, pop


def resolve(image, addr):
    """(registers, callers' sites) with `ecx?` settled by the callers."""
    info = analyze(image, addr)
    regs = set(info.live_in)
    sites = image.call_sites().get(addr, [])
    unsure = set()
    for r in info.maybe:
        votes = []
        for s in sites[:8]:
            su = site_setup(image, s, [r])
            if su is not None:
                votes.append(r in su[1])
        if votes and any(votes):
            regs.add(r)
        elif not votes:
            unsure.add(r)
    return regs, unsure, sites


def fmt(regs, unsure=()):
    out = [r for r in REGS if r in regs] + [r + "?" for r in REGS if r in unsure]
    return " ".join(out) or "none"


# --- the project's data ------------------------------------------------------------------

def load_project():
    orig = Image(ROOT / "orig" / "Bionicle.exe")
    ours = Image(ROOT / "build" / "Bionicle.exe")
    entries = json.load(open(ROOT / "build" / "report.json"))["data"]
    sizes = {}
    funcs = ROOT / "ghidra" / "export" / "functions.csv"
    if funcs.exists():
        sizes = {int(r["address"], 16): int(r["size"]) for r in csv.DictReader(open(funcs))}
    orig.set_starts(list(sizes) + [int(e["address"], 16) for e in entries])
    orig.opaque = lambda addr: addr >= LIBRARY_START
    starts = [int(e["recomp"], 16) for e in entries if e.get("recomp")]
    lib = {int(e["recomp"], 16) for e in entries if e.get("recomp") and int(e["address"], 16) >= LIBRARY_START}
    mp = ROOT / "build" / "Bionicle.map"
    if mp.exists():
        for line in open(mp, errors="replace"):
            m = re.match(r"^\s*0001:[0-9a-f]{8}\s+\S+\s+([0-9a-f]{8})\s+f\s+(?:i\s+)?(\S+)", line)
            if m:
                starts.append(int(m.group(1), 16))
                if ":" in m.group(2):          # LIBCMT:crt0.obj and the like
                    lib.add(int(m.group(1), 16))
    ours.set_starts(starts)
    ours.opaque = lambda addr: addr in lib
    return orig, ours, entries, sizes


def source_of(addr):
    """(path, line) of the `// FUNCTION: BIONICLE 0xADDR` marker."""
    pat = re.compile(rb"//\s*FUNCTION:\s*BIONICLE\s+0x0*%x\s*$" % addr, re.I | re.M)
    for p in sorted((ROOT / "src").rglob("*")):
        if p.suffix.lower() in (".c", ".cpp", ".h") and not any(x.startswith(".") for x in p.relative_to(ROOT).parts):
            data = p.read_bytes()
            m = pat.search(data)
            if m:
                return p, data.count(b"\n", 0, m.start()) + 1
    return None, None


def listing(src):
    """/FAs listing text of a source file compiled with its project's flags."""
    sys.path.insert(0, str(ROOT / "tools"))
    import build
    out = ROOT / "build" / "scratch" / "regparam"
    out.mkdir(parents=True, exist_ok=True)
    asm = out / (src.stem + ".asm")
    asm.unlink(missing_ok=True)
    res = build.compile_many([src], out, extra_flags=["/FAs", f"/Fa{build.winpath(out)}\\"])
    if not asm.exists():
        sys.stderr.write(res[-2000:] + "\n")
        return None
    return asm.read_text(errors="replace").replace("\r", "")


def listing_params(text, line):
    """From a listing: (PROC name, [(param, reg)], [(param, stack offset)]) of the function
    whose first source line is `line`..`line`+4 (the marker sits above the signature)."""
    for m in re.finditer(r"^(\S+)\s+PROC NEAR[^\n]*\n((?:; \S+\$ = \w+\n)*)", text, re.M):
        first = re.compile(r"^; (\d+)\s+:", re.M).search(text, m.end())
        if not first or not (line < int(first.group(1)) <= line + 4):
            continue
        regs = re.findall(r"^; _?(\S+?)\$ = (\w+)$", m.group(2), re.M)
        seg = text.rfind("_TEXT\tSEGMENT", 0, m.start())
        stack = [(n, int(o)) for n, o in re.findall(r"^_?(\S+?)\$ = (\d+)\s", text[seg:m.start()], re.M) if int(o) >= 4]
        return m.group(1), regs, stack
    return None


def show(addr, orig, ours, entries, sizes, compile_listing=True):
    by_addr = {int(e["address"], 16): e for e in entries}
    e = by_addr.get(addr)
    if e is None or not e.get("recomp"):
        print(f"{addr:#x}: not in build/report.json (or not built)")
        return 2
    rec = int(e["recomp"], 16)
    oregs, ounsure, osites = resolve(orig, addr)
    rregs, runsure, rsites = resolve(ours, rec)
    print(f"{addr:#x} {e['name']}  {100 * e.get('matching', 0):.1f}%  (ours at {rec:#x})")
    print(f"  original: {fmt(oregs, ounsure)}" + (f"   ret {orig.memo[addr].ret_pop:#x}" if orig.memo[addr].ret_pop else ""))
    print(f"  ours:     {fmt(rregs, runsure)}" + (f"   ret {ours.memo[rec].ret_pop:#x}" if ours.memo[rec].ret_pop else ""))
    src, line = source_of(addr)
    if src is not None:
        print(f"  source:   {src.relative_to(ROOT)}:{line}")
        if compile_listing:
            text = listing(src)
            got = listing_params(text, line) if text else None
            if got:
                name, regs, stack = got
                print("  our /FAs: " + (" ".join(f"{n}={r}" for n, r in regs) or "no register parameters")
                      + ("   stack: " + " ".join(f"{n}@{o}" for n, o in sorted(set(stack), key=lambda x: x[1])) if stack else ""))
                lregs = {r for _, r in regs}
                if lregs != rregs | runsure and lregs != rregs:
                    print(f"  note: the listing ({fmt(lregs)}) and build/Bionicle.exe ({fmt(rregs, runsure)}) disagree: "
                          "rebuild, or the function has `this` in ecx / the analysis misread it")
            else:
                print("  our /FAs: function not found in the listing")
    for label, image, a, regs, sites in (("the original", orig, addr, oregs | ounsure, osites), ("our build", ours, rec, rregs | runsure, rsites)):
        names = {}
        if image is orig:
            names = {int(x["address"], 16): x["name"] for x in entries}
        else:
            names = {int(x["recomp"], 16): x["name"] for x in entries if x.get("recomp")}
        print(f"  callers in {label} ({len(sites)}):")
        for s in sites[:12]:
            f = image.containing(s)
            su = site_setup(image, s, [r for r in REGS if r in regs])
            where = f"{names.get(f, hex(f))}+{s - f:#x}"
            if su is None:
                print(f"    {s:#x} {where}: (could not decode up to the call)")
                continue
            setup, _, pop = su
            parts = [f"{r} <- {setup[r] or '(held from before)'}" for r in REGS if r in setup]
            print(f"    {s:#x} {where}: " + "; ".join(parts) + f"; stack {pop:#x}")
    differ = oregs != rregs
    print("  DIFFERENT" if differ else "  same register parameters")
    return 1 if differ else 0


def scan(orig, ours, entries, sizes, lo, hi, top):
    by_addr = {int(e["address"], 16): e for e in entries}

    def stake(a):
        e = by_addr.get(a)
        if e is None or e.get("stub"):
            return 0
        if e.get("effective"):
            return 0
        return int(round(sizes.get(a, 0) * (1 - e.get("matching", 0))))

    rows = []
    checked = 0
    for a, e in sorted(by_addr.items()):
        if a >= LIBRARY_START or not e.get("recomp") or e.get("stub"):
            continue
        pct = 100 * e.get("matching", 0)
        checked += 1
        oregs, ounsure, osites = resolve(orig, a)
        rregs, runsure, _ = resolve(ours, int(e["recomp"], 16))
        if oregs == rregs or (oregs | ounsure) == (rregs | runsure) or oregs | ounsure == rregs or oregs == rregs | runsure:
            continue
        callers = sorted({orig.containing(s) for s in osites} - {a, None})
        cstake = sum(stake(c) for c in callers)
        if not lo <= pct <= hi and cstake == 0:
            continue
        rows.append((stake(a) + cstake, a, pct, e["name"], fmt(oregs, ounsure), fmt(rregs, runsure), stake(a), cstake, len(callers)))
    rows.sort(reverse=True)
    for total, a, pct, name, o, r, own, cs, nc in rows[:top] if top else rows:
        print(f"{a:#x} {pct:5.1f}% {total:6d}B (own {own}, {nc} callers {cs})  orig [{o}]  ours [{r}]  {name}")
    print(f"{len(rows)} of {checked} functions differ in register parameters; "
          f"{sum(r[6] for r in rows)} unmatched bytes in them, {sum(r[0] for r in rows)} with their callers (callers shared by two rows count twice)")
    return rows


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("addrs", nargs="*")
    ap.add_argument("--scan", action="store_true")
    ap.add_argument("--min", type=float, default=0.0)
    ap.add_argument("--max", type=float, default=99.999)
    ap.add_argument("--top", type=int, default=0)
    ap.add_argument("--no-compile", action="store_true", help="skip the /FAs compile (no parameter names)")
    ap.add_argument("--selftest", action="store_true")
    args = ap.parse_args()
    if args.selftest:
        import regparam_test
        return regparam_test.main()
    orig, ours, entries, sizes = load_project()
    if args.scan:
        scan(orig, ours, entries, sizes, args.min, args.max, args.top)
        return 0
    if not args.addrs:
        ap.error("an address, --scan or --selftest")
    rc = 0
    for a in args.addrs:
        rc |= show(int(a, 16), orig, ours, entries, sizes, not args.no_compile)
    return rc


if __name__ == "__main__":
    sys.exit(main())
