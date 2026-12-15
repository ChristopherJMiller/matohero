#!/usr/bin/env python3
"""Pair the switch jump tables of the original and of our build and compare their partitions.

  tools/switchscan.py [--all] [--func 0xADDR]      (run inside `nix develop`)

Finds every `jmp dword ptr [reg*4 + TABLE]` in orig/Bionicle.exe and build/Bionicle.exe, reads the
bound check (`cmp reg, N; ja DEFAULT`), the index bias (`add reg, -K`, `sub`, `lea`, `dec`) and, for
MSVC's two-level form (`mov cl, [reg + BYTETAB]; jmp [ecx*4 + TABLE]`), the byte table. Each
switch becomes a partition of its case values: the set that goes to the default, and the groups
that share one target. Switches are assigned to functions through build/report.json (orig address
-> recomp address; a site belongs to the function with the greatest start below it), paired inside
a function by case range, and the partitions compared over the union of both ranges (values
outside a range go to the default). A value in the default on one side and in an arm on the other,
or two values sharing an arm on one side and split on the other, is printed as a lead.

Options: --orig/--ours/--report paths, --func 0xADDR (one original function), --all (also list
unpaired switches).

Test case: NuSoundPlayStereoV. The original's table at 0x57339c sends entries 0 and 1 to the loop
tail (0x573361), which is also its `ja` default; before commit 13c3c68a ours sent NULL and END to
`goto done`. Build the old source (git checkout 13c3c68a~1 -- src/nu2api/nusound3/pc/nusound.cpp;
tools/build.py; cp build/Bionicle.exe pre.exe; restore, rebuild) and
`tools/switchscan.py --ours pre.exe` prints, for 0x573250 NuSoundPlayStereoV:
    case 0: default in orig, an arm in ours
    case 1: default in orig, an arm in ours
and nothing for it on the current build.

Limits: a switch that MSVC compiled as an if-chain or a binary search has no table and is not
seen; a guard that is not `cmp reg-or-[ebp/esp slot], imm; ja` (a float compare, a bound held
in a register) is skipped as `noguard`; the bias is followed through `mov` to and from an /Od slot; an original function missing from the report shares the previous function's sites
(MenuApplyVideoMode 0x525f70 shows one: the switch at 0x5260c2 is in the unreported function at 0x526090); targets are compared by identity, not by content, so
two arms one build merged and the other kept as equal copies (an ICF-like fold, a 2-byte `xor reg,reg`
prefix of a shared tail: RadarManager::AddBlip) show as a lead; the CRT's memcpy tables and a float
helper's table (0x4f6f23, 0x5c227d) have no integer guard and are skipped. Every lead is read against
the code before it counts."""
import argparse
import json
import struct
import sys
from bisect import bisect_right
from collections import defaultdict
from pathlib import Path

import capstone
import pefile
from capstone.x86 import X86_OP_IMM, X86_OP_MEM, X86_OP_REG

ROOT = Path(__file__).resolve().parent.parent


class Image:
    def __init__(self, path):
        self.pe = pefile.PE(str(path), fast_load=True)
        self.base = self.pe.OPTIONAL_HEADER.ImageBase
        self.img = self.pe.get_memory_mapped_image()
        self.text = None
        for s in self.pe.sections:
            if s.Characteristics & 0x20000000:
                lo = self.base + s.VirtualAddress
                hi = lo + max(s.Misc_VirtualSize, s.SizeOfRawData)
                self.text = (lo, hi) if self.text is None else (min(self.text[0], lo), max(self.text[1], hi))
        self.md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        self.md.detail = True

    def u32(self, va):
        o = va - self.base
        return struct.unpack_from("<I", self.img, o)[0]

    def u8(self, va):
        return self.img[va - self.base]

    def in_text(self, va):
        return self.text[0] <= va < self.text[1]

    def find_sites(self):
        """VAs of `jmp [reg*4 + abs]` (ff 24 xx imm32, xx = scale 4 sib)."""
        lo = self.text[0] - self.base
        hi = self.text[1] - self.base
        out = []
        img = self.img
        i = img.find(b"\xff\x24", lo, hi)
        while i != -1:
            sib = img[i + 2]
            if (sib >> 6) == 2 and (sib & 7) == 5 and ((sib >> 3) & 7) != 4:
                t = struct.unpack_from("<I", img, i + 3)[0]
                if self.base <= t < self.base + len(img) and self.in_text(self.u32(t)):
                    out.append((self.base + i, (sib >> 3) & 7, t))
            i = img.find(b"\xff\x24", i + 1, hi)
        return out

    def window(self, site, floor=0):
        """Instructions ending exactly at `site`: of all clean decodes (starts 8..90 bytes back) that
        contain a `cmp reg, imm; ...; ja`, the one whose last 5 instructions most decodes agree on, longest of those
        (a start inside an instruction decodes to garbage that rarely resyncs the same way)."""
        votes = defaultdict(list)
        for back in range(1, 90):
            st = site - back
            if st < floor:
                break
            insns = []
            ok = False
            for ins in self.md.disasm(bytes(self.img[st - self.base:site - self.base + 8]), st):
                if ins.address == site:
                    ok = True
                    break
                if ins.address > site:
                    break
                insns.append(ins)
            if not ok:
                continue
            for k in range(len(insns) - 1, 0, -1):
                if insns[k].mnemonic == "ja" and any(is_cmp(i) for i in insns[:k]):
                    votes[tuple(i.address for i in insns[-5:])].append(insns)
                    break
        if not votes:
            return None
        key = max(votes, key=lambda k: len(votes[k]))
        return max(votes[key], key=len)


def is_cmp(i):
    return (i.mnemonic == "cmp" and len(i.operands) == 2 and i.operands[1].type == X86_OP_IMM
            and i.operands[0].type in (X86_OP_REG, X86_OP_MEM))


def loc_of(ins, op):
    """a location key: ('r', family) or ('m', base, disp) for an [ebp/esp+disp] slot."""
    if op.type == X86_OP_REG:
        return ("r", reg_family(ins.reg_name(op.reg)))
    if op.type == X86_OP_MEM and op.mem.index == 0 and op.mem.base:
        return ("m", ins.reg_name(op.mem.base), op.mem.disp)
    return None




def reg_family(name):
    n = name.lower()
    for fam in ("ax", "bx", "cx", "dx", "si", "di", "bp"):
        if n in ("e" + fam, fam) or (len(fam) == 2 and fam[1] == "x" and n in (fam[0] + "l", fam[0] + "h")):
            return fam
    return n


def analyse(im, site, idxreg, tab, floor=0):
    """-> dict(site, lo, hi, default, targets{value: target}) or (None, reason)."""
    w = im.window(site, floor)
    if w is None:
        return None, "noguard"
    k = len(w) - 1
    while k > 0 and w[k].mnemonic != "ja":
        k -= 1
    ja = w[k]
    c = k - 1
    while c >= 0 and not is_cmp(w[c]):
        c -= 1
    if c < 0:
        return None, "noguard"
    cmp = w[c]
    ops = cmp.operands
    n = ops[1].imm & 0xFFFFFFFF
    if n > 4096:
        return None, "noguard"
    loc = loc_of(cmp, ops[0])
    if loc is None:
        return None, "noguard"
    default = ja.operands[0].imm
    # bias: walk back from the cmp over the writes to the compared location (a register or an
    # /Od stack slot: `mov [slot], reg` and `mov reg, [slot]` move the thread between the two)
    bias = 0
    for ins in reversed(w[:c]):
        o = ins.operands
        if len(o) < 1:
            continue
        d = loc_of(ins, o[0])
        m = ins.mnemonic
        if d is None or d != loc:
            continue
        if m == "mov" and len(o) == 2:
            src = loc_of(ins, o[1])
            if src is None:
                break
            loc = src
        elif m in ("add", "sub") and len(o) == 2 and o[1].type == X86_OP_IMM:
            v = o[1].imm
            if v >= 0x80000000:
                v -= 1 << 32
            bias += v if m == "sub" else -v
        elif m == "dec":
            bias += 1
        elif m == "inc":
            bias -= 1
        elif m == "lea" and o[1].type == X86_OP_MEM and o[1].mem.index == 0 and o[1].mem.base:
            bias += -o[1].mem.disp
            loc = ("r", reg_family(ins.reg_name(o[1].mem.base)))
        else:
            break
    # two-level: a byte-table load between the ja and the jmp
    bytetab = None
    for ins in w[k + 1:]:
        if ins.mnemonic in ("mov", "movzx") and len(ins.operands) == 2:
            o = ins.operands
            if o[1].type == X86_OP_MEM and o[1].size == 1 and o[1].mem.disp and o[1].mem.index == 0 and o[1].mem.base:
                bytetab = o[1].mem.disp & 0xFFFFFFFF
    targets = {}
    if bytetab is not None:
        idx = [im.u8(bytetab + i) for i in range(n + 1)]
        m = max(idx) + 1
        ent = [im.u32(tab + 4 * i) for i in range(m)]
        for i in range(n + 1):
            targets[i + bias] = ent[idx[i]]
    else:
        for i in range(n + 1):
            targets[i + bias] = im.u32(tab + 4 * i)
    return dict(site=site, lo=bias, hi=bias + n, default=default, targets=targets, tab=tab, two=bytetab is not None), None


def partition(sw, lo, hi):
    """canonical partition of lo..hi: (frozenset default values, frozenset of groups)."""
    dflt = set()
    groups = defaultdict(set)
    for v in range(lo, hi + 1):
        t = sw["targets"].get(v)
        if t is None or t == sw["default"]:
            dflt.add(v)
        else:
            groups[t].add(v)
    return frozenset(dflt), frozenset(frozenset(g) for g in groups.values())


def compare(a, b):
    lo = min(a["lo"], b["lo"])
    hi = max(a["hi"], b["hi"])
    if hi - lo > 10000:
        return ["range too wide"]
    da, ga = partition(a, lo, hi)
    db, gb = partition(b, lo, hi)
    if da == db and ga == gb:
        return []
    msgs = []
    for v in sorted(da - db):
        msgs.append(f"case {v}: default in orig, an arm in ours")
    for v in sorted(db - da):
        msgs.append(f"case {v}: an arm in orig, default in ours")
    ma = {v: g for g in ga for v in g}
    mb = {v: g for g in gb for v in g}
    for v in sorted(set(ma) & set(mb)):
        if ma[v] != mb[v]:
            msgs.append(f"case {v}: shares an arm with {sorted(ma[v] - {v})} in orig, with {sorted(mb[v] - {v})} in ours")
    return msgs[:12] + (["..."] if len(msgs) > 12 else [])


def switches(im, starts):
    """-> {function start: [switch,...]}, skipped list"""
    by = defaultdict(list)
    skipped = []
    for site, reg, tab in im.find_sites():
        i = bisect_right(starts, site) - 1
        sw, why = analyse(im, site, reg, tab, starts[i] if i >= 0 else 0)
        if sw is None:
            skipped.append((site, why))
            continue
        by[starts[i] if i >= 0 else 0].append(sw)
    return by, skipped


def pair(la, lb):
    """pair switch lists by case-range similarity, then order."""
    la, lb = sorted(la, key=lambda s: s["site"]), sorted(lb, key=lambda s: s["site"])
    used = set()
    out = []
    for a in la:
        best, bs = None, None
        for j, b in enumerate(lb):
            if j in used:
                continue
            s = (abs(a["lo"] - b["lo"]) + abs(a["hi"] - b["hi"]), abs(la.index(a) - j))
            if bs is None or s < bs:
                best, bs = j, s
        if best is not None and bs[0] <= 64:
            used.add(best)
            out.append((a, lb[best]))
        else:
            out.append((a, None))
    for j, b in enumerate(lb):
        if j not in used:
            out.append((None, b))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--orig", default=str(ROOT / "orig/Bionicle.exe"))
    ap.add_argument("--ours", default=str(ROOT / "build/Bionicle.exe"))
    ap.add_argument("--report", default=str(ROOT / "build/report.json"))
    ap.add_argument("--func", help="only this original function address")
    ap.add_argument("--all", action="store_true", help="also list unpaired and counted-function switches")
    a = ap.parse_args()
    rep = json.load(open(a.report))["data"]
    pairs = {}
    score = {}
    names = {}
    for e in rep:
        if e.get("stub") or not e.get("recomp"):
            continue
        pairs[int(e["address"], 16)] = int(e["recomp"], 16)
        score[int(e["address"], 16)] = e.get("matching", 0)
        names[int(e["address"], 16)] = e.get("name")
    O, U = Image(a.orig), Image(a.ours)
    ostarts = sorted(pairs)
    ustarts = sorted(pairs.values())
    so, sko = switches(O, ostarts)
    su, sku = switches(U, ustarts)
    inv = {v: k for k, v in pairs.items()}
    npair = 0
    nlead = 0
    nunp_o = nunp_u = 0
    funcs = sorted(set(so) | {inv[k] for k in su if k in inv})
    for f in funcs:
        if a.func and int(a.func, 16) != f:
            continue
        if f not in pairs:
            continue
        lo_, lu_ = so.get(f, []), su.get(pairs[f], [])
        for x, y in pair(lo_, lu_):
            if x is None or y is None:
                if x is None:
                    nunp_u += 1
                else:
                    nunp_o += 1
                if a.all:
                    s = x or y
                    print(f"{f:#x} {names[f]} ({score[f]*100:.1f}%): unpaired {'orig' if x else 'ours'} switch at {s['site']:#x} cases {s['lo']}..{s['hi']}")
                continue
            npair += 1
            msgs = compare(x, y)
            if msgs:
                nlead += 1
                print(f"{f:#x} {names[f]} ({score[f]*100:.1f}%): orig table {x['tab']:#x} (jmp {x['site']:#x}) cases {x['lo']}..{x['hi']}, ours jmp {y['site']:#x} cases {y['lo']}..{y['hi']}" + (" [counted: TOOL BUG?]" if score[f] >= 1.0 else ""))
                for m in msgs:
                    print("    " + m)
    print(f"switches: orig {sum(map(len, so.values()))} (+{len(sko)} skipped), ours {sum(map(len, su.values()))} (+{len(sku)} skipped); paired {npair}; unpaired orig {nunp_o} ours {nunp_u}; leads {nlead}", file=sys.stderr)


if __name__ == "__main__":
    main()
