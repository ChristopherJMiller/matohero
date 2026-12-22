#!/usr/bin/env python3
"""Checks for tools/difftest.py (run with build/scratch/equiv-venv/bin/python3 in the dev shell).

  tools/difftest_test.py                 the x87 precision check and a few exact functions (same)
  tools/difftest_test.py --mutation 20   mutation test: flip one executed instruction of ours in
                                         memory (a jcc condition, add<->sub, a constant +1) in 20
                                         exact functions and count how many difftest calls DIFFERS
                         [--part i/k]    (every k-th candidate from the i-th: k runs in parallel)
"""
import argparse
import json
import random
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
        hit = "DIFFERS" in line
        hits += hit
        lines.append(f"{'DETECTED' if hit else 'missed  '} {a:#x} {w.names_o.get(a)} at {site[0]:#x}: {site[2]}"
                     + ("" if hit else f"  ({line.split(': ', 1)[1][:120]})"))
        print(lines[-1], flush=True)
    print(f"mutation detection: {hits}/{done}")
    return hits, done


def main():
    ap = argparse.ArgumentParser()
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
    test_exact(t)
    print("ok")


if __name__ == "__main__":
    main()
