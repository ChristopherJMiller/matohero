#!/usr/bin/env python3
"""Checks for tools/difftest.py (run with a Python that has unicorn, as difftest.py, in the dev shell).

  tools/difftest_test.py                 the x87 precision check, a few exact functions (same) and the
                                         harness-artifact cases t02 fixed (each on the original's
                                         function where the equivalence workers met it)
  tools/difftest_test.py --only NAME     one check (precision, exact, raw_cdecl, narrow, image_ptr,
                                         dead_pointee, pure_leaf, thin, reliance, icf)
  tools/difftest_test.py --mutation 20   mutation test: flip one executed instruction of ours in
                                         memory (a jcc condition, add<->sub, a constant +1) in 20
                                         exact functions and count how many difftest calls DIFFERS
                         [--part i/k]    (every k-th candidate from the i-th: k runs in parallel)
"""
import argparse
import json
import random
import re
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import difftest as D  # noqa: E402


def opts(**kw):
    o = argparse.Namespace(ours=str(D.ROOT / "build" / "Bionicle.exe"), map=None, steps=100000, pages=300,
                           exec_mode=False, pc="single,extended", n=60, seed=1, fill="mixed")
    for k, v in kw.items():
        setattr(o, k, v)
    return o


def test_precision():
    out = dict(ln.split(": ") for ln in D.selfcheck())
    assert out["1/3 as double single"] == "0x1.5555560000000p-2", out
    assert out["1/3 as double double"] == "0x1.5555555555555p-2", out
    assert out["(1+2^-60)-1 double"] == "0x0.0p+0", out
    assert out["(1+2^-60)-1 extended"] == "0x1.0000000000000p-60", out


def test_exact(t):
    for a in (0x401000, 0x4014a0, 0x5160f0, 0x54baf0):
        line, _ = t.test(a)
        assert "DIFFERS" not in line, line
        print(line)


def run(t, addr, **kw):
    """t.test(addr) under temporary options (pc single, all diffs by default)."""
    saved = dict(vars(t.opts))
    kw.setdefault("pc", "single")
    kw.setdefault("all_diffs", True)
    for k, v in kw.items():
        setattr(t.opts, k, v)
    try:
        line, st = t.test(addr)
    finally:
        vars(t.opts).clear()
        vars(t.opts).update(saved)
    print("  " + line[:300])
    return line, st


def test_raw_cdecl(t):
    """1 and 7: a raw indirect call whose cdecl cleanup MSVC scheduled after a load (NuAnimBuffEvaluate_3,
    0x5534aa `call ecx; mov eax, [esp+0x2c]; add esp, 0x18`) or merged into a later call's (xAnimGroup's
    charbaseStringAlloc through [0x608054] at 0x4c747d and 0x4c757f) is caller-cleaned: the stub pops
    nothing and esp stays right on both sides (before: the stub popped the pushes, and esp ended skewed;
    xAnimEntry read its own unset stack)."""
    so = t.so
    for site, want in ((0x5534aa, 0), (0x4c747d, 0), (0x4c757f, 0)):
        ci = D.insns(t.w.orig, site, 16)[0]
        assert ci.mnemonic == "call", ci
        got = so.raw_pops(ci, D.ENTRY_ESP - 0x100)
        assert got == want, (hex(site), got)
    for a in (0x553070, 0x4c7410, 0x4c5ac0):
        for ex in (False, True):
            line, _ = run(t, a, n=150, exec_mode=ex)
            assert "DIFFERS" not in line and "reads unset stack" not in line, line


def test_narrow(t):
    """2: a char argument is compared in its own width: NuStrChr's c, pushed by NuFParGetWord
    (0x56a687-0x56a68b) from a slot whose low byte alone it wrote (xAnimGroup with --exec)."""
    r = t.w.f_o2r[0x5688d0]
    sig = t.w.sigs[r]
    assert len(sig) > 10 and sig[10] == [0, 1], sig
    line, _ = run(t, 0x4c7410, n=300, exec_mode=True)
    assert "DIFFERS" not in line, line


def test_image_ptr(t):
    """3: a pointer from random input (an unaligned read of random bytes) inside both images, each side
    reading its own image's bytes: PCRndrDrawItemSkin's item->0x20 at its first call, d3dSetStreamSource
    (seed 421, random fill): layout-dependent, not DIFFERS."""
    line, st = run(t, 0x558f50, n=1, seed=421, fill="random")
    assert "DIFFERS" not in line and st["layout"] == 1, line
    # the survey's other memory-unsafe-on-random-input runs, each layout-dependent: a copy of random
    # bytes past fullcodename's 0x100-byte static buffer; eduicbProcessTextPick pasting a random-filled
    # clipboard with no NUL; NuFileExtRemove (run for real under xAnimEntry) writing its NUL into its
    # own saved esi on our stack (the original's saved edi, already 0)
    for a, seed, fill, ex in ((0x562ef0, 1, "random", False), (0x4fb510, 274, "random", True),
                              (0x4c5ac0, 208, "random", True)):
        line, st = run(t, a, n=1, seed=seed, fill=fill, exec_mode=ex)
        assert "DIFFERS" not in line and st["layout"] == 1, line


def test_dead_pointee(t):
    """4: HingeJoint::AddConstraints hands Joint::PlaneSpace (0x5add3c) a local whose +8 the original
    never stores (W2.z): plain, a softer 'pointee differs'. The probe (what --exec does for a stubbed
    callee) runs the original's PlaneSpace for real on that run and finds it writes those bytes before
    it reads them: nothing else differs. Under --exec itself PlaneSpace, a counted callee, now runs for
    real (the old depth counter kept returned callees' entries and stubbed it): same."""
    line, _ = run(t, 0x5ada00, n=200, seed=1)
    assert "pointee differs" in line and "DIFFERS" not in line, line
    w, so, sr = t.w, t.so, t.sr
    r = w.f_o2r[0x5ada00]
    fsig = D.fsig_of(w, r)
    fill = D.Fill(152, "biased")
    ro = so.run(0x5ada00, fill, D.CW["single"], fsig)
    rr = sr.run(r, fill, D.CW["single"], fsig)
    d = D.compare(w, ro, rr)
    assert d and "the local its argument 1 points at differs at +0x8" in d, d
    d2, live = t.pointee_live(0x5ada00, fill, D.CW["single"], fsig, ro, rr, d, list(D.BLOB_AT))
    assert d2 is None and not live, (d2, live)
    print("  probe: PlaneSpace writes +0x8 before it reads it; the run agrees on the rest")
    line, st = run(t, 0x5ada00, n=200, seed=1, exec_mode=True)
    assert "DIFFERS" not in line and "pointee differs" not in line, line


def test_pure_leaf(t):
    """5: BinkRoundSize (0x55ca50) is a pure leaf; ours calls it after malloc and memset
    (BinkTexturesCreateTiled 0x55cdda/0x55cdf7): compared as a multiset, same. malloc is not pure."""
    assert t.w.pure(0x55ca50)
    assert not t.w.pure(next(a for a, n in t.w.names_o.items() if n == "malloc" and a in t.w.f_o2r))
    line, _ = run(t, 0x55cd90, n=300)
    assert "DIFFERS" not in line, line


def test_thin(t):
    """6: UpdatePartEmits: 'same over 500' rests on a few compared runs: the line says so."""
    line, _ = run(t, 0x500aa0, n=150)
    assert ", thin" in line and " compared" in line.split("(")[0], line


def test_reliance(t):
    """a01's case: ClosestPointsLineLine keeps the destination pointer in ecx across its Clamp01 calls
    (ours 0x5a43c2, 0x5a4443 in the original's numbering), the original in esi. The stub clobbers ecx as
    a hooked callee may: the line names the register and the call as ours-only reliance, not a generic
    DIFFERS. With --exec, Clamp01 (exact) runs for real and leaves ecx alone: same."""
    line, st = run(t, 0x5a4140, n=150)
    assert "relies on caller-saved reg across call (ours only: ecx after" in line and "Clamp01" in line, line
    assert ": DIFFERS" not in line and "otherwise DIFFERS" not in line, line
    # the differing runs agree when the stubs leave ecx/edx as they found them (rerun): counted there
    assert st["reliance_runs"] > 0, st["reliance_runs"]
    line, _ = run(t, 0x5a4140, n=150, exec_mode=True)
    assert "relies on" not in line and "DIFFERS" not in line, line
    # `push ecx` that only makes room for a float argument, the fstp scheduled three instructions later
    # (TerrainCharacter::Move, orig 0x4abdc0-0x4abdcb), is not a read of ecx
    ins = list(D.cs().disasm(t.w.orig.raw(0x4abdc0, 0x12), 0x4abdc0))
    assert ins[0].mnemonic == "push" and t.so.push_slot(ins[1:9]), [i.mnemonic for i in ins]
    print("  push-slot idiom recognised at orig 0x4abdc0; rerun with registers kept: "
          f"{st['reliance_runs']} runs agree")


def test_icf(t):
    """8: a group of original functions our link folded into one address is one callee; two original
    functions with the same instructions and absolute operands (what /OPT:ICF folds) are the same callee,
    two with different code are not."""
    w = t.w
    saved = dict(w.fold)
    try:
        a, b = 0x4e35d0, 0x4e36c0
        assert not D.same_callee(w, a, b)
        w.fold.update({a: a, b: a})
        assert w.canon(b) == a and D.eqv(a, ("img", 0x10, b))
    finally:
        w.fold.clear()
        w.fold.update(saved)
    print(f"  {w.n_folded} original functions folded onto another's key in this build")
    # i01's ICF groups (the hook DLL's /OPT:ICF link): each group's original address against every
    # one of our functions the group folds, found by name in this (/OPT:NOICF) build; overloaded
    # names are skipped (a name alone does not say which overload)
    groups = D.MAIN / "build" / "scratch" / "equiv" / "icf" / "exe.groups.json"
    if not groups.exists():
        print("  (no ICF groups file)")
        return
    nr = w.names_r
    byname = {}
    for a_, n_ in nr.items():
        if a_ in w.entries_r:
            byname.setdefault(re.sub(r"\(\d+\)$", "", n_).split("(")[0], []).append(a_)
    ok = refused = 0
    for g in json.loads(groups.read_text())["groups"]:
        if len(g["origs"]) != 1:
            continue
        o = g["origs"][0]
        for m in g["members"]:
            raw = m["name"]
            base = ("::".join(reversed([x for x in raw[1:].split("@@")[0].split("@") if x]))
                    if raw.startswith("?") else raw.lstrip("_").split("@")[0])
            rs = byname.get(base, [])
            if any(re.search(r"\((?!\d+\)$)", nr[r_]) for r_ in rs):
                continue  # overloaded
            for r_ in rs:
                if D.same_callee(w, t.so.callee_key(o)[0], t.sr.callee_key(r_)[0]):
                    ok += 1
                else:
                    refused += 1
                    print(f"  refused: orig {o:#x} {w.names_o.get(o)}, ours {r_:#x} {nr[r_]}")
    assert refused == 0 and ok > 500, (ok, refused)
    rx, ry = byname["VuMtxRotateX"][0], byname["VuMtxRotateY"][0]
    for o, r_, want in ((0x414140, byname["NuMtxCopy"][0], True), (0x4e35d0, rx, True), (0x4e36c0, ry, True),
                        (0x4e35d0, ry, False)):
        assert D.same_callee(w, t.so.callee_key(o)[0], t.sr.callee_key(r_)[0]) == want, (hex(o), hex(r_))
    print(f"  ICF groups (i01): {ok} original/our-copy pairs accepted as one callee, {refused} refused; the "
          f"original's folded 0x414140 = our static NuMtxCopy copies, 0x4e35d0/0x4e36c0 = vfx_sys.c's "
          f"VuMtxRotateX/Y, RotateX != RotateY")


def mutate_sites(img, r, size, seen):
    """(address, new bytes, description) candidates among ours' executed instructions."""
    out = []
    for a0, sz in sorted(seen):
        for i in D.cs().disasm(img.raw(a0, sz), a0):
            b = bytes(i.bytes)
            if 0x70 <= b[0] <= 0x7F:
                out.append((i.address, bytes([b[0] ^ 1]) + b[1:], f"{i.mnemonic} -> inverted"))
            elif b[0] == 0x0F and len(b) > 1 and 0x80 <= b[1] <= 0x8F:
                out.append((i.address, b[:1] + bytes([b[1] ^ 1]) + b[2:], f"{i.mnemonic} -> inverted"))
            elif b[0] in (0x83, 0x81) and len(b) > 1 and (b[1] >> 3) & 7 in (0, 5) and i.mnemonic in ("add", "sub") \
                    and "esp" not in i.op_str:
                m = b[1] ^ (5 << 3)
                out.append((i.address, b[:1] + bytes([m]) + b[2:], f"{i.mnemonic} {i.op_str} -> add/sub"))
            elif b[0] == 0x83 and len(b) > 2 and (b[1] >> 3) & 7 == 7 and (b[1] >> 6) == 3:
                out.append((i.address, b[:-1] + bytes([(b[-1] + 1) & 0xFF]), f"cmp {i.op_str} -> imm+1"))
            elif 0xB8 <= b[0] <= 0xBF and len(b) == 5:
                v = struct.unpack("<I", b[1:])[0]
                out.append((i.address, b[:1] + struct.pack("<I", (v + 1) & 0xFFFFFFFF),
                            f"mov {i.op_str} -> imm+1"))
    return out


def mutation(t, count, n, part=(0, 1)):
    w = t.w
    rep = json.loads((D.ROOT / "build" / "report.json").read_text())["data"]
    cands = [int(e["address"], 16) for e in rep if e.get("matching") == 1.0 and e.get("type") == 1
             and not e.get("library") and int(e["address"], 16) in w.f_o2r]
    random.Random(11).shuffle(cands)
    cands = cands[part[0]::part[1]]  # --part i/k: every k-th candidate, for parallel runs
    done, hits, lines = 0, 0, []
    for a in cands:
        if done >= count:
            break
        r = w.f_o2r[a]
        base, st = t.test(a)
        if ": same" not in base or not st.get("edges"):
            continue
        # ours' executed blocks over a short baseline
        t.sr.keep_seen, t.sr.seen = True, set()
        fsig = D.fsig_of(w, r)
        for i in range(20):
            f = D.Fill(1000 + i, "biased" if i % 2 else "random")
            t.sr.run(r, f, D.CW["single"], fsig)
        seen = t.sr.seen
        t.sr.keep_seen = False
        sites = mutate_sites(w.ours, r, w.size_r.get(r), seen)
        if not sites:
            continue
        site = sites[random.Random(a).randrange(len(sites))]
        good = t.sr
        t.sr = D.Side(w, "ours", t.opts)
        t.sr.uc.mem_write(site[0], site[1])
        old_n = t.opts.n
        t.opts.n = n
        try:
            line, _ = t.test(a)
        finally:
            t.opts.n = old_n
            t.sr = good
        done += 1
        # DIFFERS, or the softer classes (a local handed by pointer differs; a stub-clobbered register read)
        soft = "DIFFERS" not in line and ("pointee differs" in line or "relies on caller-saved" in line)
        hit = "DIFFERS" in line or soft
        hits += hit
        lines.append(f"{'DETECTED' if hit else 'missed  '}{' (soft)' if soft else ''} {a:#x} {w.names_o.get(a)} at "
                     f"{site[0]:#x}: {site[2]}" + ("" if hit and not soft else f"  ({line.split(': ', 1)[1][:120]})"))
        print(lines[-1], flush=True)
    print(f"mutation detection: {hits}/{done}")
    return hits, done


CHECKS = ("exact", "raw_cdecl", "narrow", "image_ptr", "dead_pointee", "pure_leaf", "thin", "reliance", "icf")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--only")
    ap.add_argument("--mutation", type=int)
    ap.add_argument("-n", type=int, default=200)
    ap.add_argument("--part", default="0/1", help="i/k: this run takes every k-th candidate from the i-th")
    a = ap.parse_args()
    test_precision()
    print("precision check: ok")
    t = D.Tester(opts(n=40 if a.mutation else 60))
    if a.mutation:
        mutation(t, a.mutation, a.n, tuple(int(x) for x in a.part.split("/")))
        return
    for name in CHECKS:
        if a.only and a.only != name:
            continue
        print(f"{name}:")
        globals()["test_" + name](t)
    print("ok")


if __name__ == "__main__":
    main()
