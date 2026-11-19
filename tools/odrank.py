#!/usr/bin/env python3
"""The stack-slot order MSVC 7.1 gives local variables in unoptimised (/Od) code, by name.

Under /Od each local gets its own slot, in the order of the compiler's symbol table: a hash
table of 16 buckets, walked bucket by bucket, the names in a bucket latest-declared first.
So which bucket a name falls in is fixed, and declaration order only matters between names
that share one. Matching a /Od function's locals means choosing names (and, within a
bucket, declaration order) that give the order its slots show (docs/matching.md).

  tools/odrank.py i active record which axisIndex   the names' order, lowest slot first
  tools/odrank.py --fit 0x575de0                    renames that put a function's locals in
                                                    the original's slots (after a build)
  tools/odrank.py --fit 0x575de0 --apply            also write them into the source
  tools/odrank.py --fit 0x575de0 --vocab stick,data candidate names to try first
  tools/odrank.py --fit ... --vocab best=bestIndex+bestMode   ... for one local only
  tools/odrank.py --fit ... --order a,b,c             the original's order given (top of frame first)

--fit reads our locals' slots from the object's CodeView records, pairs them with the
original's through reccmp's diff, and searches candidate names (each local's own name
first, then common synonyms and abbreviations) for buckets that don't decrease along the
original's slot order, renaming as few locals as it can; --apply also reorders the
leading declarations so names sharing a bucket come out right. Names chosen this way may
read oddly; the source says so in a comment (see pcapi.cpp).
"""
import argparse
import collections
import json
import re
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build  # noqa: E402

BASE = 1000  # the value each test local is set to is BASE + its index


def ranks(names, ext="cpp"):
    """{name: slot offset below ebp} for one function declaring all the names as ints."""
    with tempfile.TemporaryDirectory(dir=build.ROOT / "build") as tmp:
        tmp = Path(tmp)
        decl = "".join(f"    int {n};\n" for n in names)
        use = "".join(f"    {n} = {BASE + i};\n" for i, n in enumerate(names))
        src = tmp / f"odrank.{ext}"
        src.write_text(f"int odrank(void) {{\n{decl}{use}    return {' + '.join(names)};\n}}\n")
        obj = tmp / "odrank.obj"
        res = subprocess.run([str(build.MSVC), "cl", *build.COMMON_FLAGS, "/Od", "/GF",
                              f"/Fo{build.winpath(obj)}", build.winpath(src)],
                             cwd=tmp, capture_output=True, text=True)
        if not obj.exists():
            sys.exit(res.stdout)
        data = obj.read_bytes()
    slot = {}
    # mov dword ptr [ebp - disp8], imm32 / [ebp - disp32], imm32
    for m in re.finditer(rb"\xc7\x45(.)(....)", data, re.S):
        v = int.from_bytes(m[2], "little") - BASE
        if 0 <= v < len(names):
            slot[names[v]] = 256 - m[1][0]
    for m in re.finditer(rb"\xc7\x85(....)(....)", data, re.S):
        v = int.from_bytes(m[2], "little") - BASE
        if 0 <= v < len(names):
            slot[names[v]] = -int.from_bytes(m[1], "little", signed=True)
    return slot


def buckets(names, ext="cpp"):
    """{name: bucket position} from two compiles, declaring the names forward and reversed:
    names whose order flips share a bucket. Positions are comparable within one call."""
    fwd, rev = ranks(names, ext), ranks(list(reversed(names)), ext)
    if set(fwd) != set(names) or set(rev) != set(names):
        sys.exit("couldn't place: " + " ".join(n for n in names if n not in fwd or n not in rev))
    order = sorted(fwd, key=fwd.get)
    out, b = {order[0]: 0}, 0
    for prev, n in zip(order, order[1:]):
        if rev[n] > rev[prev]:  # kept its order: a later bucket
            b += 1
        out[n] = b
    return out


def codeview_locals(obj, func):
    """{name: ebp offset} of the locals of procedure `func` in a /Z7 object (C13 records)."""
    data = obj.read_bytes()
    nsec, optsz = struct.unpack_from("<H", data, 2)[0], struct.unpack_from("<H", data, 16)[0]
    off, out = 20 + optsz, {}
    for _ in range(nsec):
        name = data[off:off + 8].rstrip(b"\0")
        size, ptr = struct.unpack_from("<II", data, off + 16)
        off += 40
        if name != b".debug$S":
            continue
        sec, p = data[ptr:ptr + size], 4
        while p + 8 <= len(sec):
            kind, ln = struct.unpack_from("<II", sec, p)
            body, p = sec[p + 8:p + 8 + ln], p + 8 + ((ln + 3) & ~3)
            if kind != 0xF1:  # DEBUG_S_SYMBOLS
                continue
            q, depth, inside = 0, 0, False
            while q + 4 <= len(body):
                rl, k = struct.unpack_from("<HH", body, q)
                rec = body[q + 4:q + 2 + rl]
                q += rl + 2
                if k in (0x1110, 0x110F):  # S_GPROC32, S_LPROC32
                    pname = rec[35:].split(b"\0")[0].decode("latin-1")
                    inside, depth = pname == func, 1
                elif k == 0x1103 and inside:  # S_BLOCK32
                    depth += 1
                elif k == 0x0006 and inside:  # S_END
                    depth -= 1
                    inside = depth > 0
                elif k == 0x110B and inside:  # S_BPREL32
                    o = struct.unpack_from("<i", rec, 0)[0]
                    n = rec[8:].split(b"\0")[0].decode("latin-1")
                    if o < 0:
                        out[n] = o
    return out


def slot_map(addr):
    """{our ebp offset: the original's} from reccmp's diff of the function."""
    res = subprocess.run([str(build.ROOT / "tools" / "reccmp"), "reccmp", "--target", "BIONICLE",
                          "--verbose", addr], capture_output=True, text=True)
    votes, minus, plus = collections.Counter(), [], []

    def flush():
        for a, b in zip(minus, plus):
            for x, y in zip(re.findall(r"\[ebp - (0x[0-9a-f]+|\d+)\]", a),
                            re.findall(r"\[ebp - (0x[0-9a-f]+|\d+)\]", b)):
                votes[(-int(y, 0), -int(x, 0))] += 1
        minus.clear()
        plus.clear()
    for line in res.stdout.splitlines():
        if "\x1b[31m-" in line:
            minus.append(line)
        elif "\x1b[32m+" in line:
            plus.append(line)
        else:
            flush()
    flush()
    best = {}
    for (ours, orig), n in votes.most_common():
        best.setdefault(ours, orig)
    return best


def variants(name):
    """Candidate names for a local, its own first."""
    cands = [name]
    low = name[0].lower() + name[1:]
    cap = name[0].upper() + name[1:]
    cands += [name[:3], name[:2], name[:1], name[:4], name + "s", name + "2", name + "1",
              name + "Index", name + "Value", name + "Ptr", "cur" + cap, "my" + cap, "n" + cap,
              "the" + cap, low + "Id", low + "Num"]
    generic = ["i", "j", "k", "n", "c", "x", "y", "z", "idx", "cnt", "len", "p", "q", "r", "s",
               "t", "v", "w", "val", "value", "data", "tmp", "temp", "res", "ret", "result",
               "count", "num", "index", "item", "entry", "rec", "record", "type", "kind",
               "mode", "flag", "flags", "ok", "found", "pos", "off", "base", "ptr", "buf",
               "str", "name", "id", "key", "code", "a", "b", "d", "e", "f", "g", "h", "l", "m",
               "o", "u"]
    return list(dict.fromkeys(c for c in cands + generic if re.fullmatch(r"[A-Za-z_]\w*", c)))


def fit(addr, vocab, apply, wanted=None):
    report = json.load(open(build.ROOT / "build" / "report.json"))["data"]
    entry = next((e for e in report if e["address"] == addr), None)
    if entry is None:
        sys.exit(f"{addr} isn't in build/report.json")
    func = entry["name"]
    src = next((p for p in (build.ROOT / "src").rglob("*.c*")
                if f"// FUNCTION: BIONICLE {addr}\n" in p.read_text(errors="replace")), None)
    if src is None:
        sys.exit(f"no source for {addr}")
    obj = build.ROOT / "build" / "obj" / src.relative_to(build.ROOT / "src").with_suffix(".obj")
    ours = codeview_locals(obj, func)
    if not ours:
        sys.exit(f"no locals for {func} in {obj}")
    if wanted:
        # The original's order given outright (top of the frame first), for when diff
        # pairing can't tell: arrays, or slots with the same value in many cases.
        missing = [n for n in wanted if n not in ours] + [n for n in ours if n not in wanted and n != "this"]
        if missing:
            sys.exit("--order and the function's locals differ: " + " ".join(missing))
        want = {n: -4 * (k + 1) for k, n in enumerate(wanted)}
        if "this" in ours:
            want["this"] = ours["this"]
    else:
        mapping = slot_map(addr)
        want = {n: mapping.get(o, o) for n, o in ours.items()}
    order = sorted(want, key=lambda n: -want[n])  # [ebp-4] first
    print("ours:     ", " ".join(f"{n}@{-o:#x}" for n, o in sorted(ours.items(), key=lambda kv: -kv[1])))
    print("original: ", " ".join(f"{n}@{-want[n]:#x}" for n in order))
    # `this` always gets the last slot, after every named local, so it takes no part in the
    # ranking (and C++ won't take it as a test name).
    order = [n for n in order if n != "this"]
    shared = [v for v in vocab if "=" not in v and v not in ours]
    own = collections.defaultdict(list)
    for v in vocab:
        if "=" in v:
            var, names = v.split("=", 1)
            own[var] += [x for x in names.split("+") if x]
    cands = {n: [n] + own[n] + shared + variants(n)[1:] for n in order}
    allnames = list(dict.fromkeys(c for n in order for c in cands[n]))
    bucket = buckets(allnames, "c" if src.suffix == ".c" else "cpp")
    # Dynamic programming over the slot order: for each bucket, the cheapest chain whose
    # last name is in it; cost (renames, candidate positions).
    prev = {-1: ((0, 0), [])}
    for n in order:
        cur = {}
        for j, c in enumerate(cands[n]):
            if c not in bucket or (c != n and c in ours):
                continue
            opts = [(cost, chain) for b, (cost, chain) in prev.items() if b <= bucket[c] and c not in chain]
            if not opts:
                continue
            cost, chain = min(opts, key=lambda o: o[0])
            new = ((cost[0] + (c != n), cost[1] + j), chain + [c])
            if bucket[c] not in cur or new[0] < cur[bucket[c]][0]:
                cur[bucket[c]] = new
        prev = cur
    best = min(prev.values(), key=lambda o: o[0]) if prev else None
    if best is None:
        sys.exit("no chain of candidates ranks in that order; add names with --vocab")
    renames = {o: n for o, n in zip(order, best[1]) if o != n}
    print("renames:  ", ", ".join(f"{o} -> {n}" for o, n in renames.items()) or "none needed")
    print("declare:  ", " ".join(reversed(best[1])), "(names sharing a bucket need this order)")
    if apply:
        text = src.read_text()
        i = text.index(f"// FUNCTION: BIONICLE {addr}\n")
        j = text.index("{", i)
        k = text.index("\n}\n", j)
        body = text[j:k]
        tmp = {o: f"__odrank_{x}__" for x, o in enumerate(renames)}
        for o, t in tmp.items():
            body = re.sub(r"(?<![.>\w])%s\b" % re.escape(o), t, body)
        for o, t in tmp.items():
            body = body.replace(t, renames[o])
        # The leading declarations, one per line, in reverse of the wanted slot order.
        lines = body.split("\n")
        decl_re = re.compile(r"^    [A-Za-z_][\w\s\*]*?\b(\w+)(\[\w+\])*;$")
        k0 = 1
        while k0 < len(lines) and decl_re.match(lines[k0]):
            k0 += 1
        decls = lines[1:k0]
        pos = {n: x for x, n in enumerate(best[1])}
        decls.sort(key=lambda l: -pos.get(decl_re.match(l)[1], -1))
        body = "\n".join(lines[:1] + decls + lines[k0:])
        src.write_text(text[:j] + body + text[k:])
        print(f"wrote {src.relative_to(build.ROOT)}")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("names", nargs="*")
    ap.add_argument("--c", action="store_true", help="compile as C")
    ap.add_argument("--fit", metavar="ADDR")
    ap.add_argument("--apply", action="store_true")
    ap.add_argument("--vocab", default="", help="comma-separated extra candidate names")
    ap.add_argument("--order", default="", help="--fit: the original's slot order, top of the frame "
                    "first (comma-separated local names), instead of pairing diff lines")
    args = ap.parse_args()
    if args.fit:
        fit(args.fit, [v for v in args.vocab.split(",") if v], args.apply,
            [n for n in args.order.split(",") if n])
        return
    names = list(dict.fromkeys(args.names))
    slot = ranks(names, "c" if args.c else "cpp")
    missing = [n for n in names if n not in slot]
    print(" < ".join(f"{n} ({slot[n]:#x})" for n in sorted(slot, key=slot.get)))
    if missing:
        print("not found:", " ".join(missing))


if __name__ == "__main__":
    main()
