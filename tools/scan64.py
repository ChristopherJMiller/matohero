#!/usr/bin/env python3
"""Text counts for the 64-bit audit (docs/64bit.md): what tools/syntax64.py's compiler pass can't
see. Reads src/ (and port/, sdk/ where said); writes nothing unless --out.

  tools/scan64.py [--list KIND] [--out FILE]

Kinds (each a regex over the source text, comments included unless said; see KINDS below):
  asm          __asm blocks and statements, by file, and which are the VuVec magnitude sequence;
               asm-port: those outside cl-only branches (#ifndef __clang__, #ifdef __clang__'s #else,
               #if defined(_MSC_VER) && !defined(__clang__)), which the clang builds compile
  rawoff       field accesses by raw offset: ((char *)p)[0x..], *(T *)((char *)p + 0x..), the
               PL_I(0x..)-style macros and their uses, and p[0x76c / 4] (rawoff-index); rawoff-port:
               the rawoff lines outside cl-only branches (as asm-port), which the clang builds compile
  rawaddr      field addresses by raw offset, not dereferenced on the line: (T *)((char *)p + 0x..)
               (a TargetInfo, a terrain character's position ...); rawaddr-port as rawoff-port
  checks       layout checks (typedef char x[... ? 1 : -1], OFFCHK, GS_OFFSET, ... and static_assert)
  long         `long` (not `long long`, not `double`) in declarations, headers and sources apart
  new          operator new/delete declared with `unsigned int` sizes
  unions       unions with both a pointer member and a 32-bit integer member (VARIPTR and kin)
  fnptr_int    function pointers stored in or cast to `int`/`unsigned int`
  stride4      buffer carves of N * 4 bytes (intaddr += n * 4): pointer arrays among them
  mask32       `& 0xfffffff0`-style masks, which clear a 64-bit address's upper half
  memfn        pointer-to-member copies and casts (MEMFN, `int MoveFn[4]`, (void *&) tricks)
--list KIND prints every match (file:line: text) of one kind.
"""
import argparse
import collections
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "src"

ASM = re.compile(r"\b_{1,2}asm\b")
MAGNITUDE = re.compile(r"mulps\s+xmm0\s*,\s*xmm0")
RAW_INLINE = re.compile(
    r"\(\s*\(\s*(?:unsigned\s+|const\s+)?char\s*\*\s*\)\s*[A-Za-z_][\w>.\-]*\s*\)\s*\[\s*0x[0-9a-fA-F]+"
    r"|\*\s*\(\s*[\w ]+\*+\s*\)\s*\(\s*\(\s*(?:unsigned\s+|const\s+)?char\s*\*\s*\)\s*[A-Za-z_][\w>.\-]*\s*\+\s*(?:0x)?[0-9a-fA-F]+\s*\)"
    r"|\(\s*\(\s*(?:unsigned\s+)?(?:int|float|short)\s*\*\s*\)\s*(?:this|[A-Za-z_][\w>.\-]*)\s*\)\s*\[\s*(?:0x)?[0-9a-fA-F]+\s*\]")
# ((int *)p)[0x76c / 4]: a byte offset as an index into an int or pointer array.
# (T *)((char *)p + 0x..) not preceded by a dereference: the address of a field by raw offset.
RAW_ADDR = re.compile(r"(?<![*\w)\]])\s*\(\s*(?:struct\s+)?\w+\s*\*+\s*\)\s*\(\s*\(\s*(?:unsigned\s+|const\s+)?char\s*\*\s*\)"
                      r"\s*\(?\s*[A-Za-z_][\w>.\-]*\s*\)?\s*\+\s*0x[0-9a-fA-F]+")
RAW_INDEX = re.compile(r"\[\s*0x[0-9a-fA-F]+\s*/\s*(?:4|sizeof\s*\(\s*\w+\s*\))\s*\]")
RAW_MACRO_DEF = re.compile(r"#\s*define\s+(\w+)\s*\(\s*\w+\s*\)\s*\(?\s*\*\s*\(\s*[\w ]+\*\s*\)\s*\(\s*\(\s*(?:unsigned\s+)?char\s*\*\s*\)")
CHECK = re.compile(r"typedef\s+(?:unsigned\s+|signed\s+)?char\s+\w+\s*\[[^\]]*\?\s*1\s*:\s*-1"
                   r"|^\s*[A-Z][A-Z0-9_]*(?:OFF|CHK|CHECK|SIZE|ASSERT)[A-Z0-9_]*\s*\(\s*\w+\s*,"
                   r"|\bstatic_assert\s*\(|_Static_assert\s*\(")
CHECK_MACRO_DEF = re.compile(r"#\s*define\s+[A-Z][A-Z0-9_]*(?:OFF|CHK|CHECK|SIZE|ASSERT)")
LONG = re.compile(r"\blong\b(?!\s+long)(?!\s+double)")
LONG_SKIP = re.compile(r"\blong\s+long\b|\blong\s+double\b")
NEW = re.compile(r"operator\s+(?:new|delete)(?:\[\])?\s*\(\s*(?:unsigned\s+int|unsigned)\b")
FNPTR_INT = re.compile(r"\(\s*(?:unsigned\s+)?int\s*\)\s*&?\s*\w*(?:CB|Callback|Fn|Func|Handler|_fn)\w*\b")
# A buffer carved for an array with a 4-byte element (pointer arrays among them) and 32-bit masks:
# `& 0xfffffff0` zero-extends, so it clears a 64-bit address's upper half even once intaddr is wide.
STRIDE4 = re.compile(r"intaddr\s*\+=\s*[^;]*\*\s*4\s*;|\.\s*intaddr\s*\+\s*[^;]*\*\s*4\s*;")
MASK32 = re.compile(r"&\s*0x(?:[fF]{7}[08cC]|[fF]{6}[cCeE]0|[fF]{6}80)\b")
MEMFN = re.compile(r"MEMFN|\(void\s*\*\s*&\)|\bint\s+\w*Fn\w*\s*\[\s*4\s*\]|::\*")


def sources(exts=(".c", ".cpp", ".h", ".hpp", ".inl")):
    for p in sorted(SRC.rglob("*")):
        if p.suffix.lower() in exts and p.is_file():
            yield p


def strip_comments(text):
    """Comments blanked (newlines kept), strings kept: line numbers stay right."""
    def blank(m):
        return re.sub(r"[^\n]", " ", m.group(0))
    return re.sub(r"/\*.*?\*/|//[^\n]*", blank, text, flags=re.S)


def lines(path, code_only=True):
    text = path.read_text(errors="replace")
    if code_only:
        text = strip_comments(text)
    return text.splitlines()


def rel(p):
    return p.relative_to(ROOT).as_posix()


CLANG_IF = re.compile(r"#\s*(?:ifdef\s+__clang__\b|if\s+defined\s*\(?\s*__clang__\s*\)?\s*$)")
CLANG_IFN = re.compile(r"#\s*(?:ifndef\s+__clang__\b|if\s+!\s*defined\s*\(?\s*__clang__\s*\)?\s*$)")
CL_ONLY_IF = re.compile(r"#\s*if\s+defined\s*\(?\s*_MSC_VER\s*\)?\s*&&\s*!\s*defined\s*\(?\s*__clang__\s*\)?\s*$")


def cl_only_lines(ls):
    """For each line, whether only cl compiles it: inside #ifndef __clang__ (or the like), or the #else of
    #ifdef __clang__. Other conditions count as compiled by both."""
    stack = []  # per open #if: [cl-only now, cl-only after #else]
    out = []
    for t in ls:
        s = t.strip()
        if s.startswith("#"):
            if CLANG_IF.match(s):
                stack.append([False, True])
            elif CLANG_IFN.match(s) or CL_ONLY_IF.match(s):
                stack.append([True, False])
            elif re.match(r"#\s*if", s):
                stack.append([False, False])
            elif re.match(r"#\s*elif", s) and stack:
                stack[-1] = [False, False]
            elif re.match(r"#\s*else", s) and stack:
                stack[-1] = [stack[-1][1], stack[-1][1]]
            elif re.match(r"#\s*endif", s) and stack:
                stack.pop()
        out.append(any(f[0] for f in stack))
    return out


def scan():
    hits = collections.defaultdict(list)  # kind -> [(file, line, text)]
    raw_macros = {}
    for p in sources():
        ls = lines(p)
        cl_only = cl_only_lines(ls)
        in_union = 0
        union_buf = []
        for i, t in enumerate(ls, 1):
            if ASM.search(t):
                hits["asm"].append((rel(p), i, t.strip()))
                if not cl_only[i - 1]:
                    hits["asm-port"].append((rel(p), i, t.strip()))
            m = RAW_MACRO_DEF.search(t)
            if m:
                raw_macros[m.group(1)] = (rel(p), i)
                hits["rawoff-macro"].append((rel(p), i, t.strip()))
            elif RAW_INLINE.search(t) and not t.lstrip().startswith("#"):
                hits["rawoff"].append((rel(p), i, t.strip()))
                if not cl_only[i - 1]:
                    hits["rawoff-port"].append((rel(p), i, t.strip()))
            elif RAW_ADDR.search(t) and not CHECK.search(t):
                hits["rawaddr"].append((rel(p), i, t.strip()))
                if not cl_only[i - 1]:
                    hits["rawaddr-port"].append((rel(p), i, t.strip()))
            elif RAW_INDEX.search(t):
                hits["rawoff-index"].append((rel(p), i, t.strip()))
            if CHECK.search(t) and not CHECK_MACRO_DEF.search(t):
                hits["checks"].append((rel(p), i, t.strip()))
            if LONG.search(LONG_SKIP.sub("", t)) and not t.lstrip().startswith("#"):
                kind = "long-h" if p.suffix.lower() in (".h", ".hpp", ".inl") else "long-c"
                hits[kind].append((rel(p), i, t.strip()))
            if NEW.search(t):
                hits["new"].append((rel(p), i, t.strip()))
            if FNPTR_INT.search(t):
                hits["fnptr_int"].append((rel(p), i, t.strip()))
            if STRIDE4.search(t):
                hits["stride4"].append((rel(p), i, t.strip()))
            if MASK32.search(t):
                hits["mask32"].append((rel(p), i, t.strip()))
            if MEMFN.search(t):
                hits["memfn"].append((rel(p), i, t.strip()))
            # unions: collect members until the closing brace at the same depth
            if re.search(r"\bunion\b[^;()]*\{", t) and not in_union:
                in_union, union_buf, start = 1, [], i
                continue
            if in_union:
                in_union += t.count("{") - t.count("}")
                union_buf.append(t)
                if in_union <= 0:
                    body = "\n".join(union_buf)
                    has_ptr = re.search(r"\w\s*\*+\s*\w+\s*(?:\[[^\]]*\])?\s*;", body)
                    has_int = re.search(r"\b(?:unsigned\s+int|int|u32|s32|unsigned)\s+\w+\s*;", body)
                    if has_ptr and has_int:
                        name = re.search(r"\}\s*(\w+)?", union_buf[-1])
                        hits["unions"].append((rel(p), start, f"union ... }} {name.group(1) if name and name.group(1) else ''}".strip()))
                    in_union = 0
    # Uses of the raw-offset macros.
    if raw_macros:
        use = re.compile(r"\b(" + "|".join(map(re.escape, raw_macros)) + r")\s*\(")
        for p in sources():
            for i, t in enumerate(lines(p), 1):
                if use.search(t) and not RAW_MACRO_DEF.search(t):
                    hits["rawoff-macro-use"].append((rel(p), i, t.strip()))
    return hits


def files(rows):
    return collections.Counter(f for f, _, _ in rows)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--list", help="print every match of this kind")
    ap.add_argument("--out", type=Path, help="write the summary here too")
    args = ap.parse_args()
    hits = scan()
    if args.list:
        for f, i, t in hits.get(args.list, []):
            print(f"{f}:{i}: {t[:160]}")
        return
    out = []
    asm_files = files(hits["asm"])
    mag = set()
    for f in asm_files:
        if MAGNITUDE.search((ROOT / f).read_text(errors="replace")):
            mag.add(f)
    port_files = files(hits["asm-port"])
    out.append(f"asm: {len(hits['asm'])} lines naming __asm in {len(asm_files)} files; "
               f"{len(mag)} of them hold the VuVec magnitude sequence (mulps xmm0, xmm0); "
               f"{len(hits['asm-port'])} lines in {len(port_files)} files outside cl-only branches (asm-port)")
    for f, n in asm_files.most_common():
        port = f", {port_files[f]} outside cl-only branches" if port_files[f] else ""
        out.append(f"    {n:4d}  {f}{'  (magnitude)' if f in mag else ''}{port}")
    for k, title in [("rawoff", "raw-offset accesses written inline"),
                     ("rawoff-port", "of them outside cl-only branches"),
                     ("rawaddr", "field addresses by raw offset, not dereferenced"),
                     ("rawaddr-port", "of them outside cl-only branches"),
                     ("rawoff-index", "byte offsets used as array indexes ([0x.. / 4])"),
                     ("rawoff-macro", "raw-offset macros defined"),
                     ("rawoff-macro-use", "lines using a raw-offset macro"),
                     ("checks", "layout-check lines"),
                     ("long-h", "lines with `long` in headers"),
                     ("long-c", "lines with `long` in .c/.cpp"),
                     ("new", "operator new/delete with an unsigned int size"),
                     ("unions", "unions of a pointer and a 32-bit int"),
                     ("fnptr_int", "function pointers cast to int (heuristic)"),
                     ("stride4", "buffer carves of N * 4 bytes (pointer arrays among them)"),
                     ("mask32", "32-bit address masks (& 0xfffffff0)"),
                     ("memfn", "pointer-to-member tricks")]:
        rows = hits[k]
        fc = files(rows)
        out.append(f"{k}: {len(rows)} {title} in {len(fc)} files")
        for f, n in fc.most_common(12):
            out.append(f"    {n:4d}  {f}")
        if len(fc) > 12:
            out.append(f"    ... {len(fc) - 12} more files")
    text = "\n".join(out) + "\n"
    if args.out:
        args.out.parent.mkdir(parents=True, exist_ok=True)
        args.out.write_text(text)
    sys.stdout.write(text)


if __name__ == "__main__":
    main()
