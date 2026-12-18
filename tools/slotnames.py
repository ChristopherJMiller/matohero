#!/usr/bin/env python3
"""Name the frame slots that tools/slots.py prints, to see which local the original numbers differently.

  tools/slotnames.py 0xADDR [PROCNAME]     from the repo root, after tools/build.py and a reccmp --json run

Compiles the function's source file with /FA (a listing, under build/slotnames/), reads our locals'
frame offsets from it (`_dist$ = -32` is slot S32 of tools/slots.py), and prints our slot table with the
names beside the original's, pairing the original's slots with ours by reference profile. A name in the
"orig is" column that differs from the "ours" column on the same row is a local the original numbers
elsewhere. MSVC 7.1 numbers slots from the lowest address up by size class, then by reference count
descending, counted after CSE but before tail merging (N source copies of a merged tail count N times;
`inc [mem]` and `x += ..` count 2), so a local that sits lower in the original has more references in the
original's source than in ours, or its neighbours fewer (docs/matching.md, round 72). PROCNAME picks the
listing's PROC when the bare function name is ambiguous (an overload)."""
import os, re, subprocess, sys
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent
os.chdir(ROOT)
sys.path.insert(0, str(ROOT / "tools"))
import build  # noqa: E402

def listing(src):
    out = ROOT / "build/slotnames"; out.mkdir(parents=True, exist_ok=True)
    asm = out / (src.stem + ".asm")
    lib, flags, includes, path = build.source_flags(src)
    cmd = [str(build.MSVC), "cl", *flags, *includes, "/FA", f"/Fa{build.winpath(asm)}",
           f"/Fo{build.winpath(out / (src.stem + '.obj'))}", path]
    res = subprocess.run(cmd, cwd=build.SRC / lib, capture_output=True, text=True)
    if not asm.exists(): sys.exit(res.stdout)
    return asm.read_text(errors="replace")

def main():
    addr = sys.argv[1].lower()
    hit = subprocess.run(["grep", "-rn", "-i", "-A3", f"FUNCTION: BIONICLE {addr}$", "src"], capture_output=True, text=True).stdout.splitlines()
    if not hit: sys.exit("no FUNCTION marker for " + addr)
    src = ROOT / hit[0].split(":")[0]
    decl = next((l.split("-", 2)[2] for l in hit[1:] if "(" in l and "//" not in l.split("-", 2)[2][:4]), "")
    m = re.search(r"([\w~]+)\s*\(", decl)
    bare = sys.argv[2] if len(sys.argv) > 2 else (m.group(1) if m else "")
    if bare == "GAMEACT": bare = "Action_" + re.search(r"\((\w+)\)", decl).group(1)
    cls = re.search(r"(\w+)::[\w~]+\s*\(", decl)
    names, buf, found = {}, [], []
    for line in listing(src).splitlines():
        mm = re.match(r"^(\S+) = (-?\d+)\s*; size", line)
        if mm: buf.append((int(mm.group(2)), re.sub(r"^_(?!_)|(?<=.)\$.*", "", mm.group(1)))); continue
        mm = re.match(r"^(\S+)\s+PROC", line)
        if mm:
            p = mm.group(1)
            if bare and (p == bare or re.search(r"(^[_?@]|\b)" + re.escape(bare) + r"(@|$)", p)) and (not cls or len(sys.argv) > 2 or cls.group(1) in p):
                found.append((p, buf))
            buf = []
    if not found: sys.exit(f"no PROC matching {bare!r} in the listing of {src}")
    if len(found) > 1: print("several PROCs match, using the first:", " ".join(p for p, _ in found))
    for off, n in found[0][1]:
        if off < 0: names.setdefault(-off, []).append(n)
    out = subprocess.run([sys.executable, "tools/slots.py", addr], capture_output=True, text=True).stdout
    tabs, cur = {}, None
    for line in out.splitlines():
        if line.startswith("== "): cur = line.split()[1]; tabs[cur] = []
        mm = re.match(r"\s+S(\d+)\s+n=(\d+)\s+first=(\d+)\s+last=(\d+)\s+sz=(\d+)\s+(\S+)", line)
        if mm and cur: tabs[cur].append((int(mm.group(1)), int(mm.group(2)), mm.group(6), int(mm.group(5))))
        elif cur is None or "stack depth" in line: print(line)
    ours, orig = tabs.get("ours", []), tabs.get("orig", [])
    # slots.py numbers slots from the entry esp; the listing's offsets can sit a few bytes off that (a frame
    # that is realigned or opened by a push): take the shift under which most of our slots carry a name
    shift = max((0, 4, -4, 8, -8), key=lambda d: sum(1 for s, _, _, _ in ours if s - d in names))
    if shift:
        names = {k + shift: v for k, v in names.items()}
        print(f"(listing offsets shifted by {shift} to line up with slots.py's numbering)")
    def nm(s):
        # a local wider than 4 bytes: name the slots inside it too
        for base in sorted(names):
            if base == s: return "/".join(names[base])
        lower = [b for b in names if b > s]
        return ("(in " + "/".join(names[min(lower)]) + ")") if lower else "(temp)"
    # pair the original's slots with ours by profile: exact kinds first, then same count
    free = {s: (n, k) for s, n, k, _ in ours}
    guess = {}
    for key in (lambda n, k: (n, k), lambda n, k: n):
        for s, n, k, _ in orig:
            if s in guess: continue
            c = [t for t, (n2, k2) in free.items() if key(n, k) == key(n2, k2)]
            if c:
                t = s if s in c else c[0] if len(c) == 1 else None
                if t is not None: guess[s] = t; del free[t]
    print(f"{src.relative_to(ROOT)}  {found[0][0]}")
    print(f"  {'slot':5} {'orig n':>6} {'orig refs':22} {'orig is':24} | {'ours n':>6} {'our refs':22} ours")
    od, ud = {s: (n, k) for s, n, k, _ in orig}, {s: (n, k) for s, n, k, _ in ours}
    for s in sorted(set(od) | set(ud), reverse=True):
        on, ok = od.get(s, ("", "")); un, uk = ud.get(s, ("", ""))
        g = guess.get(s)
        gi = "" if s not in od else "?" if g is None else nm(g) + ("" if g == s else f"  <- our S{g}")
        print(f"  S{s:<4} {on:>6} {ok[:22]:22} {gi[:24]:24} | {un:>6} {uk[:22]:22} {nm(s) if s in ud else ''}")
    unused = [f"{'/'.join(v)}(S{k})" for k, v in sorted(names.items(), reverse=True) if k not in ud]
    if unused: print("  listed but not referenced through esp in ours:", " ".join(unused))

if __name__ == "__main__":
    main()
