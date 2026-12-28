#!/usr/bin/env python3
"""Text counts for the 64-bit audit (docs/64bit.md): what tools/syntax64.py's compiler pass can't
see. Reads src/ (and port/, sdk/ where said); writes nothing unless --out (or --update, the baseline).

  tools/scan64.py [--list KIND] [--out FILE]
  tools/scan64.py --check | --update [--force]     the raw-offset ratchet (docs/64bit.md 5)

Kinds (each a regex over the source text, comments included unless said; see KINDS below):
  asm          __asm blocks and statements, by file, and which are the VuVec magnitude sequence;
               asm-port: those outside cl-only branches (#ifndef __clang__, #ifdef __clang__'s #else,
               #if defined(_MSC_VER) && !defined(__clang__)), which the clang builds compile
  rawoff       field accesses by raw offset: ((char *)p)[0x..], *(T *)((char *)p + 0x..), the same with an
               index term (*(T *)((char *)p + i * 20 + 0x3ac0), (char *)p + 0x113c + t * 4), a char pointer
               variable plus a constant read as another type (*(int *)(fe + 8), cp[0x24]), the macros
               whose body is one of these forms (PL_I(0x..)-style, object-like or with more parameters:
               rawoff-macro) and their uses, and p[0x76c / 4] (rawoff-index); rawoff-port: the rawoff
               lines outside cl-only branches (as asm-port), which the clang builds compile
  rawaddr      field addresses by raw offset, not dereferenced on the line: (T *)((char *)p + 0x..),
               (T *)((char *)p + i * 0xc0) and (T *)(cp + 0x..) for a char pointer cp (a TargetInfo, a
               terrain character's position ...); rawaddr-port as rawoff-port
  rawview      structs whose first member is a pad (char pad_00[0x1444];): a view of another type placing its
               fields at raw offsets; rawview-port as rawoff-port
  checks       layout checks (typedef char x[... ? 1 : -1], OFFCHK, GS_OFFSET, ... and static_assert)
  long         `long` (not `long long`, not `double`) in declarations, headers and sources apart
  new          operator new/delete declared with `unsigned int` sizes
  unions       unions with both a pointer member and a 32-bit integer member (VARIPTR and kin)
  fnptr_int    function pointers stored in or cast to `int`/`unsigned int`
  stride4      buffer carves of N * 4 bytes (intaddr += n * 4): pointer arrays among them
  mask32       `& 0xfffffff0`-style masks, which clear a 64-bit address's upper half
  memfn        pointer-to-member copies and casts (MEMFN, `int MoveFn[4]`, (void *&) tricks)
--list KIND prints every match (file:line: text) of one kind. The raw-offset patterns have selftests:
tools/scan64_test.py.

The ratchet (as tools/syntax64.py's): --check compares the raw-offset kinds the port builds compile (RATCHET:
rawoff-port, rawaddr-port, rawoff-macro-port, rawoff-macro-use-port, rawview-port) with the baseline recorded in
tools/scan64-baseline.tsv, one row per kind and file, and fails (exit 1) if any kind's total went up, naming the
files that rose. --update records the current counts there, if no total went up (--force records a rise that was
decided). It reads only the source: no build, no dev shell.
"""
import argparse
import collections
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "src"
BASELINE = ROOT / "tools" / "scan64-baseline.tsv"
# The kinds the ratchet holds: the raw offsets the port builds compile (outside cl-only branches).
RATCHET = ("rawoff-port", "rawaddr-port", "rawoff-macro-port", "rawoff-macro-use-port", "rawview-port")

ASM = re.compile(r"\b_{1,2}asm\b")
MAGNITUDE = re.compile(r"mulps\s+xmm0\s*,\s*xmm0")
# A base expression: an identifier chain (p, p->q.r), with subscripts (p[i], a->b[2].c; s64l).
RAW_INLINE = re.compile(
    r"\(\s*\(\s*(?:unsigned\s+|const\s+)?char\s*\*\s*\)\s*[A-Za-z_][\w>.\-]*(?:\[[^\[\]]*\][\w>.\-]*)*\s*\)\s*\[\s*0x[0-9a-fA-F]+"
    r"|\*\s*\(\s*[\w ]+\*+\s*\)\s*\(\s*\(\s*(?:unsigned\s+|const\s+)?char\s*\*\s*\)\s*[A-Za-z_][\w>.\-]*(?:\[[^\[\]]*\][\w>.\-]*)*\s*\+\s*(?:0x)?[0-9a-fA-F]+\s*\)"
    r"|\(\s*\(\s*(?:unsigned\s+)?(?:int|float|short)\s*\*\s*\)\s*(?:this|[A-Za-z_][\w>.\-]*(?:\[[^\[\]]*\][\w>.\-]*)*)\s*\)\s*\[\s*(?:0x)?[0-9a-fA-F]+\s*\]")
# ((int *)p)[0x76c / 4]: a byte offset as an index into an int or pointer array.
# (T *)((char *)p + 0x..) not preceded by a dereference: the address of a field by raw offset.
RAW_ADDR = re.compile(r"(?<![*\w)\]])\s*\(\s*(?:struct\s+)?\w+\s*\*+\s*\)\s*\(\s*\(\s*(?:unsigned\s+|const\s+)?char\s*\*\s*\)"
                      r"\s*\(?\s*[A-Za-z_][\w>.\-]*(?:\[[^\[\]]*\][\w>.\-]*)*\s*\)?\s*\+\s*0x[0-9a-fA-F]+")
# (char *)p + i * 20 + 0x3ac0, (char *)p + 0x113c + t * 4, (char *)p + i * 0xc0: an index term (a literal
# stride) with or without a constant; dereferenced (*(T *)(...) or *(...)) it is a rawoff, else a rawaddr.
CHAR_BASE = (r"\(\s*(?:unsigned\s+|const\s+|signed\s+)?char\s*\*\s*\)\s*"
             r"(?:[A-Za-z_][\w>.\-]*(?:\[[^\[\]]*\][\w>.\-]*)*|\(\s*[A-Za-z_][\w>.\-]*(?:\[[^\[\]]*\][\w>.\-]*)*\s*\))")
IDX_TERM = r"(?:[A-Za-z_][\w>.\-]*(?:\[[^\[\]]*\][\w>.\-]*)*|\([^()]*\))\s*\*\s*(?:0x[0-9a-fA-F]+|\d+)\b"
HEX_C = r"0x[0-9a-fA-F]+\b"
RAW_INDEXED = re.compile(CHAR_BASE + r"\s*\+\s*(?:" + IDX_TERM + r"(?:\s*\+\s*" + HEX_C + r")?|" + HEX_C + r"\s*\+\s*"
                         + IDX_TERM + r")")
DEREF_BEFORE = re.compile(r"\*\s*\(\s*(?:\(\s*(?:struct\s+)?[\w ]+\*+\s*\)\s*\(\s*)?$|\*\s*\(\s*(?:struct\s+)?[\w ]+\*+\s*\)\s*\(\s*$")
# A char pointer variable (declared `char *v` in the file, or a macro that is a char pointer cast) plus a constant,
# read as another type or indexed by a hex constant: *(int *)(fe + 8), *(VuVec *)(cp + 0x6d0), cp[0x24]; the address
# (VuVec *)(cp + 0x710) is a rawaddr. Reads as char (*(char *)(flags + 0x1e)) are a string's or an array's.
CHAR_VAR_DECL = re.compile(r"\b(?:unsigned\s+|const\s+|signed\s+)?char\s*\*\s*([A-Za-z_]\w*)\s*(?=[;=,)])"
                           r"|#\s*define\s+([A-Za-z_]\w*)\s+\(\s*\(\s*(?:unsigned\s+|const\s+)?char\s*\*\s*\)")
VAR_CAST = re.compile(r"\(\s*(?:struct\s+)?((?:unsigned\s+|signed\s+|const\s+)?\w+)\s*(\*+)\s*\)\s*\(\s*([A-Za-z_]\w*)\s*\+\s*"
                      r"([^;()]*)\)")
# a constant term of the sum (+ 8, + 0x6d4), not a multiplier (CurveSize * 2 is a stride the data gives)
CONST_TERM = re.compile(r"(?:^|\+)\s*(?:0x[0-9a-fA-F]+|\d+)\s*(?=\+|$)")
VAR_INDEX = re.compile(r"(?<![\w>.])([A-Za-z_]\w*)\s*\[\s*0x[0-9a-fA-F]+\s*\]")
# (char *)p + 0x890 on its own (compared, passed): an address by raw offset
CHAR_PLUS = re.compile(CHAR_BASE + r"\s*\+\s*0x[0-9a-fA-F]+\b")
# an int * placeholder (extern int *DAT_0064dc44) indexed by a constant: DAT_0064dc44[2] is a field of the object
INT_PLACEHOLDER = re.compile(r"\bextern\s+int\s*\*\s*(DAT_\w+)\s*;")
CHAR_TYPES = {"char", "unsigned char", "signed char", "const char"}
# a struct's first member a pad: struct PLAYERVIEW { char pad_0000[0x1444]; int State1444; ... }
VIEW_PAD = re.compile(r"^\s*(?:unsigned\s+)?char\s+(?:pad|unknown)_0+\s*\[\s*(?:0x[0-9a-fA-F]+|\d+)\s*\]\s*;")
STRUCT_OPEN = re.compile(r"\b(?:struct|class|union)\b[^;()]*\{\s*$")
RAW_INDEX = re.compile(r"\[\s*0x[0-9a-fA-F]+\s*/\s*(?:4|sizeof\s*\(\s*\w+\s*\))\s*\]")
RAW_MACRO_DEF = re.compile(r"#\s*define\s+(\w+)\s*\(\s*\w+\s*\)\s*\(?\s*\*\s*\(\s*[\w ]+\*\s*\)\s*\(\s*\(\s*(?:unsigned\s+)?char\s*\*\s*\)")
# Any macro, object-like or with parameters, whose body is a raw form (RAW_INLINE, RAW_ADDR, RAW_INDEXED).
MACRO_DEF = re.compile(r"#\s*define\s+(\w+)(\([^)]*\))?\s+(.*)$")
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


def char_vars(ls):
    """The names a file declares as char pointers (locals, parameters, globals, char pointer cast macros), and as
    int * placeholders (extern int *DAT_...), the latter as "int:NAME"."""
    names = set()
    for t in ls:
        for m in CHAR_VAR_DECL.finditer(t):
            names.add(m.group(1) or m.group(2))
        for m in INT_PLACEHOLDER.finditer(t):
            names.add("int:" + m.group(1))
    return names


def _var_casts(t, char_names):
    """VAR_CAST matches on a char pointer variable whose sum has a constant term."""
    for m in VAR_CAST.finditer(t):
        if m.group(3) in char_names and CONST_TERM.search(m.group(4).strip()):
            yield m


def raw_kind(t, char_names=frozenset()):
    """One line's raw-offset form: "rawoff" (dereferenced), "rawaddr" (an address), "rawoff-index" (a byte offset
    as an int index) or None. Macro definitions are the caller's (raw_macro)."""
    if RAW_INLINE.search(t):
        return "rawoff"
    for m in list(RAW_INDEXED.finditer(t)) + list(CHAR_PLUS.finditer(t)):
        if DEREF_BEFORE.search(t[:m.start()]):
            return "rawoff"
    for m in _var_casts(t, char_names):
        if not (m.group(2) == "*" and m.group(1) in CHAR_TYPES) and re.search(r"\*\s*$", t[:m.start()]):
            return "rawoff"
    for m in VAR_INDEX.finditer(t):
        before = t[:m.start()].rstrip()
        if m.group(1) in char_names and not re.search(r"\w$", before):  # not a declaration (char name[0x40])
            return "rawoff"
    for m in re.finditer(r"\b(DAT_\w+)\s*\[\s*(?:0x[0-9a-fA-F]+|\d+)\s*\]", t):
        if "int:" + m.group(1) in char_names and not re.search(r"\w$", t[:m.start()].rstrip()):
            return "rawoff"
    if (RAW_ADDR.search(t) or RAW_INDEXED.search(t) or CHAR_PLUS.search(t)) and not CHECK.search(t):
        return "rawaddr"
    for m in _var_casts(t, char_names):
        if m.group(1) not in CHAR_TYPES and not CHECK.search(t):
            return "rawaddr"
    if RAW_INDEX.search(t):
        return "rawoff-index"
    return None


def raw_macro(t, char_names=frozenset()):
    """The name of the macro a #define line defines, when its body is a raw form (else None)."""
    m = RAW_MACRO_DEF.search(t)
    if m:
        return m.group(1)
    m = MACRO_DEF.search(t)
    if m and raw_kind(m.group(3), char_names) in ("rawoff", "rawaddr"):
        return m.group(1)
    if m and m.group(2):
        # the offset a parameter: MTL_INT(mtl, off) (*(unsigned int *)((char *)(mtl) + (off)))
        for prm in re.findall(r"\w+", m.group(2)):
            if re.search(CHAR_BASE + r"\s*\+\s*\(?\s*" + re.escape(prm) + r"\b(?!\s*\)?\s*(?:->|\.))", m.group(3)):
                return m.group(1)
    return None


def scan():
    hits = collections.defaultdict(list)  # kind -> [(file, line, text)]
    raw_macros = {}  # name -> (file, line, object-like, cl-only)
    for p in sources():
        ls = lines(p)
        cl_only = cl_only_lines(ls)
        names = char_vars(ls)
        in_union = 0
        union_buf = []
        prev_code = ""
        for i, t in enumerate(ls, 1):
            if VIEW_PAD.match(t) and STRUCT_OPEN.search(prev_code):
                hits["rawview"].append((rel(p), i, t.strip()))
                if not cl_only[i - 1]:
                    hits["rawview-port"].append((rel(p), i, t.strip()))
            if t.strip():
                prev_code = t
            if ASM.search(t):
                hits["asm"].append((rel(p), i, t.strip()))
                if not cl_only[i - 1]:
                    hits["asm-port"].append((rel(p), i, t.strip()))
            name = raw_macro(t, names) if t.lstrip().startswith("#") else None
            if name:
                obj = MACRO_DEF.search(t) is not None and MACRO_DEF.search(t).group(2) is None
                prev = raw_macros.get(name)
                raw_macros[name] = (rel(p), i, obj, cl_only[i - 1] and (prev is None or prev[3]))
                hits["rawoff-macro"].append((rel(p), i, t.strip()))
                if not cl_only[i - 1]:
                    hits["rawoff-macro-port"].append((rel(p), i, t.strip()))
            elif not t.lstrip().startswith("#"):
                kind = raw_kind(t, names)
                if kind in ("rawoff", "rawaddr"):
                    hits[kind].append((rel(p), i, t.strip()))
                    if not cl_only[i - 1]:
                        hits[kind + "-port"].append((rel(p), i, t.strip()))
                elif kind:
                    hits[kind].append((rel(p), i, t.strip()))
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
    # Uses of the raw-offset macros (an object-like one by its name alone); -port: of a macro some definition of
    # which the clang builds compile, on a line they compile.
    if raw_macros:
        fn = [n for n, v in raw_macros.items() if not v[2]]
        obj = [n for n, v in raw_macros.items() if v[2]]
        alts = []
        if fn:
            alts.append(r"\b(?:" + "|".join(map(re.escape, fn)) + r")\s*\(")
        if obj:
            alts.append(r"\b(?:" + "|".join(map(re.escape, obj)) + r")\b")
        use = re.compile("|".join(alts))
        for p in sources():
            ls = lines(p)
            cl_only = cl_only_lines(ls)
            for i, t in enumerate(ls, 1):
                m = use.search(t)
                if m and not re.match(r"\s*#\s*(?:define|undef)\b", t):
                    hits["rawoff-macro-use"].append((rel(p), i, t.strip()))
                    names_used = re.findall(r"\w+", m.group(0))
                    if not cl_only[i - 1] and any(not raw_macros[n][3] for n in names_used if n in raw_macros):
                        hits["rawoff-macro-use-port"].append((rel(p), i, t.strip()))
    return hits


def files(rows):
    return collections.Counter(f for f, _, _ in rows)


def ratchet_counts(hits):
    """{(kind, file): lines} for the ratchet's kinds."""
    return {(k, f): n for k in RATCHET for f, n in files(hits.get(k, [])).items()}


def read_baseline(path=BASELINE):
    """{(kind, file): lines} from the baseline file."""
    counts = {}
    for line in path.read_text().splitlines():
        if line and not line.startswith("#"):
            k, f, n = line.split("\t")
            counts[(k, f)] = int(n)
    return counts


def ratchet(update, force, counts, path=BASELINE, out=print):
    """--check and --update: the counts by kind and file against the baseline's. Returns the exit status."""
    name = path.relative_to(ROOT) if path.is_relative_to(ROOT) else path
    if not path.exists() and not update:
        out(f"tools/scan64.py: no baseline ({name}): --update records one")
        return 1
    base = read_baseline(path) if path.exists() else {}
    up = []
    parts = []
    for k in RATCHET:
        now = sum(n for (kk, _), n in counts.items() if kk == k)
        was = sum(n for (kk, _), n in base.items() if kk == k)
        parts.append(f"{k} {now}" + (f" (was {was})" if now != was else ""))
        if base and now > was:
            up.append(k)
    out(f"tools/scan64.py: {', '.join(parts)} lines; the baseline {name}")
    for k, f in sorted(set(counts) | set(base)) if base else []:
        n, b = counts.get((k, f), 0), base.get((k, f), 0)
        if n > b:
            out(f"  up: {k}: {f}: {b} -> {n}")
    if not update:
        if up:
            out(f"FAIL: {', '.join(up)} went up (tools/scan64.py --update --force records a decided rise)")
            return 1
        out("OK" + (": lower, tools/scan64.py --update records it" if counts != base else ""))
        return 0
    if up and not force:
        out("not recorded: the count went up (--force records it)")
        return 1
    head = ["# tools/scan64.py --check's baseline (docs/64bit.md 5): the raw-offset lines the port builds compile,",
            "# by kind and file. Written by tools/scan64.py --update.", "# kind\tfile\tlines"]
    path.write_text("\n".join(head + [f"{k}\t{f}\t{n}" for (k, f), n in
                                      sorted(counts.items(), key=lambda kv: (RATCHET.index(kv[0][0]), kv[0][1]))]) + "\n")
    out(f"recorded in {name}")
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--list", help="print every match of this kind")
    ap.add_argument("--out", type=Path, help="write the summary here too")
    ap.add_argument("--check", action="store_true", help="fail if a raw-offset kind's count is above the baseline's")
    ap.add_argument("--update", action="store_true", help="record the raw-offset counts as the baseline")
    ap.add_argument("--force", action="store_true", help="--update: record them even if a count went up")
    args = ap.parse_args()
    if args.force and not args.update:
        ap.error("--force goes with --update")
    hits = scan()
    if args.check or args.update:
        return ratchet(args.update, args.force, ratchet_counts(hits))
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
                     ("rawoff-macro-port", "of them outside cl-only branches"),
                     ("rawoff-macro-use", "lines using a raw-offset macro"),
                     ("rawoff-macro-use-port", "of them using one the clang builds define, outside cl-only branches"),
                     ("rawview", "structs that begin with a pad (views of another type)"),
                     ("rawview-port", "of them outside cl-only branches"),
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
    sys.exit(main())
