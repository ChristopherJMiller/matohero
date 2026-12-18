#!/usr/bin/env python3
"""Measure the reference counts MSVC sorts our frame slots by, with a probe local.

  tools/slotprobe.py 0xADDR [MAXK] [PROCNAME]     from the repo root (needs only the source; no build)

MSVC 7.1 numbers frame slots from the lowest address up by reference count descending (docs/matching.md,
"Stack slots"), but the count it uses is taken before tail merging and is not the number of references in
the final code that tools/slots.py prints. This tool measures it: it compiles copies of the function's
source file (a temporary sibling file, removed afterwards; listings under build/slotnames/) with an extra
address-taken local at the top of the function that has 2, 3, ... MAXK references (default 16), and
reports, for each of our locals, the probe size at which the probe first sorts below it: that is the
local's count (the probe's last reference is the earliest, so it wins ties). A local that shares a slot
with a heavier one moves with it and reads as that count; locals in a parameter's home slot (positive
offsets) and other size classes are not measured. The probe adds calls at the top of the function, so
check the "order without probe" line against the order the probe runs show: if they differ, the probe
disturbed the allocation and the counts are not to be trusted. Diagnostic only: it changes no file."""
import os, re, subprocess, sys
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent
os.chdir(ROOT)
sys.path.insert(0, str(ROOT / "tools"))
import build  # noqa: E402

def compile_listing(src, text):
    out = ROOT / "build/slotnames"; out.mkdir(parents=True, exist_ok=True)
    tmp = src.with_name("zz_slotprobe_" + src.name)
    asm = out / (tmp.stem + ".asm")
    try:
        tmp.write_text(text)
        lib, flags, includes, path = build.source_flags(tmp)
        asm.unlink(missing_ok=True)
        res = subprocess.run([str(build.MSVC), "cl", *flags, *includes, "/FA", f"/Fa{build.winpath(asm)}",
                              f"/Fo{build.winpath(out / (tmp.stem + '.obj'))}", path], cwd=build.SRC / lib, capture_output=True, text=True)
    finally:
        tmp.unlink(missing_ok=True)
    if not asm.exists(): sys.exit(res.stdout[-2000:])
    return asm.read_text(errors="replace")

def offsets(asm, want):
    buf = []
    for line in asm.splitlines():
        m = re.match(r"^(\S+) = (-?\d+)\s*; size = (\d+)", line)
        if m: buf.append((int(m.group(2)), re.sub(r"^_(?!_)|(?<=.)\$.*", "", m.group(1)), int(m.group(3)))); continue
        m = re.match(r"^(\S+)\s+PROC", line)
        if m:
            if want(m.group(1)): return m.group(1), buf
            buf = []
    return None, []

def main():
    addr = sys.argv[1].lower()
    args = sys.argv[2:]
    maxk = int(args.pop(0)) if args and args[0].isdigit() else 16
    hit = subprocess.run(["grep", "-rn", "-i", f"FUNCTION: BIONICLE {addr}$", "src"], capture_output=True, text=True).stdout.splitlines()
    if not hit: sys.exit("no FUNCTION marker for " + addr)
    src = ROOT / hit[0].split(":")[0]; line = int(hit[0].split(":")[1])
    text = src.read_text(errors="surrogateescape")
    lines = text.split("\n")
    decl = next(l for l in lines[line:line + 4] if "(" in l and not l.lstrip().startswith("//"))
    m = re.search(r"([\w~]+)\s*\(", decl); bare = m.group(1)
    if bare == "GAMEACT": bare = "Action_" + re.search(r"\((\w+)\)", decl).group(1)
    if args: bare = args[0]
    cls = re.search(r"(\w+)::[\w~]+\s*\(", decl)
    want = lambda p: (p == bare or re.search(r"(^[_?@]|\b)" + re.escape(bare) + r"(@|$)", p)) and (not cls or bool(args) or cls.group(1) in p)
    # the function's opening brace: the first line at or after the declaration that ends with "{"
    pos = sum(len(l) + 1 for l in lines[:line])
    brace = text.index("{\n", pos) + 1
    pre = "extern void zz_probe_use(int *); extern void zz_probe_h(int);\n"
    cpp = src.suffix.lower() == ".cpp"
    decl_at = text.rfind("\n", 0, text.rfind("// FUNCTION", 0, pos + 1)) + 1
    def variant(k):
        probe = "\n    int zz_p; int zz_d = (zz_probe_use(&zz_p), " + "".join("zz_probe_h(zz_p), " for _ in range(k - 1)) + "0);"
        if cpp: pre2 = 'extern "C" { ' + pre.strip() + " }\n"
        else: pre2 = pre
        return text[:decl_at] + pre2 + text[decl_at:brace] + probe + text[brace:]
    name, base = offsets(compile_listing(src, text), want)
    if not name: sys.exit(f"no PROC matching {bare!r}")
    order = lambda offs: " ".join(n for o, n, s in sorted(offs) if o < 0 and s == 4 and not n.startswith("zz_") and not n.startswith("tv") and not n.startswith("$T"))
    print(f"{src.relative_to(ROOT)}  {name}")
    print("order without probe (lowest address first):", order(base))
    count, seen_orders = {}, set()
    for k in range(2, maxk + 1):
        _, offs = offsets(compile_listing(src, variant(k)), want)
        p = next((o for o, n, s in offs if n == "zz_p"), None)
        if p is None or p >= 0: print(f"  probe of {k}: not in the frame"); continue
        seen_orders.add(order(offs))
        for o, n, s in offs:
            if o < 0 and s == 4 and not n.startswith("zz_") and o > p and n not in count: count[n] = k
        if all(n in count for o, n, s in offs if o < 0 and s == 4 and not n.startswith("zz_")): break
    if seen_orders - {order(base)}:
        print("the probe changed the order in some runs (counts unreliable):")
        for o in seen_orders - {order(base)}: print("   ", o)
    _, offs = offsets(compile_listing(src, text), want)
    for o, n, s in sorted(base):
        if o < 0: print(f"  {o:5d} size {s:<4} {n:24} " + (f"count {count[n]}" if n in count else (f"count > {maxk}" if s == 4 else "")))
        elif n in count or o >= 8 and any(o == o2 and n != n2 for o2, n2, _ in base): print(f"  {o:5d} size {s:<4} {n:24} (parameter area)")

if __name__ == "__main__":
    main()
