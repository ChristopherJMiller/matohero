#!/usr/bin/env python3
"""An x86_64 syntax-only pass over the Linux build's sources, with pointer-width warnings
(docs/64bit.md). Nothing is built or linked; the source and the CMake build are not changed.

  tools/syntax64.py [--out DIR] [-j N] [--variant lp64|win32fixed] [--deps DIR]
                    [--compdb compile_commands.json]
  tools/syntax64.py --check | --update [--force]     the ratchet (docs/64bit.md 5)

Run it in the dev shell (it takes the compilers and the header paths from i686-linux-gnu-clang and
i686-linux-gnu-clang++, nix/linux32.nix). Each of the Linux build's compile commands (cmake/linux.cmake,
read from a CMake configure of the i686 build into a temporary directory, or from --compdb) is run
twice with -fsyntax-only and the warnings below:

- as it is (i686, the baseline);
- for x86_64-unknown-linux-gnu: clang itself instead of the i686 wrapper, the x86_64 glibc and libstdc++
  headers the wrapper already uses (they are bi-arch; nothing new in the store), -march=x86-64 for
  -march=pentium4 (an i686-only CPU), everything else the same: port/include, bh-linux.h, the
  game's flags.

A diagnostic counts as x86_64's when the baseline has none of the same kind on the same line, so the
counts are what pointer width (and LP64's 64-bit `long`) adds, not the source's existing warnings.

--variant win32fixed puts a copy of port/include/windows.h ahead of port/include in which the Win32
types that are `long` (DWORD, LONG, HRESULT, ...) are `int`-based, as a 64-bit port would make them
fixed-size (docs/linux.md 6): what is left is the source's own `long`s and the pointers.

--deps DIR: port/deps/build.sh's prefix (default build/deps, if there), so the 17 port files that
include SDL3, FFmpeg, DXVK or vkd3d headers compile; without it they are listed as not checked.

The ratchet: --check compares the lp64 count in code (diagnostics, and the lines they are on; not
the layout-check lines) with the baseline recorded in tools/syntax64-baseline.tsv, one row per file,
and fails (exit 1) if either total went up, naming the files that rose. --update records the current
counts there, if neither total went up (--force records a rise that was decided). Both need every
translation unit checked (--deps); the baseline names the clang it was taken with, and another
clang's counts can differ.

Writes, under --out (default build/scratch/audit64/syntax64-<variant>):
  summary.txt     counts by kind, by subsystem, and kind x top directory
  diags.tsv       every unique x86_64-only diagnostic: severity, kind, context (code, or a layout-check
                  line), pattern (what the line does, PATTERNS), place, file, line, column, text
  raw-x86_64.txt, raw-i686.txt   clang's output per translation unit
"""
import argparse
import collections
import concurrent.futures
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BASELINE = ROOT / "tools" / "syntax64-baseline.tsv"

WARNINGS = [
    "-Wpointer-to-int-cast", "-Wvoid-pointer-to-int-cast", "-Wpointer-to-enum-cast",
    "-Wvoid-pointer-to-enum-cast", "-Wint-to-pointer-cast", "-Wint-to-void-pointer-cast",
    "-Wshorten-64-to-32", "-Wformat", "-Wint-conversion", "-Wincompatible-pointer-types",
    "-Wno-error=int-conversion", "-Wno-error=incompatible-pointer-types",
    "-ferror-limit=0", "-fno-caret-diagnostics", "-fno-color-diagnostics",
    "-fdiagnostics-show-option", "-fno-diagnostics-show-note-include-stack",
]
# The baseline's wrapper flags that are i686-only (the 32-bit stubs header, the link).
I686_ONLY = ("i686-linux-glibc-stubs",)

DIAG = re.compile(r"^(?P<file>[^:\s][^:]*):(?P<line>\d+):(?P<col>\d+): "
                  r"(?P<sev>warning|error|fatal error): (?P<msg>.*?)(?: \[(?P<flags>[^\]]+)\])?$")


def wrapper(name):
    """clang's path and the -isystem directories of a dev-shell wrapper (nix/linux32.nix)."""
    path = shutil.which(name)
    if not path:
        sys.exit(f"tools/syntax64.py: {name} is not on PATH (run in the dev shell)")
    words = shlex.split(Path(path).read_text().replace("\\\n", " "))
    exe = words[words.index("exec") + 1]
    isystem = [words[i + 1] for i, w in enumerate(words) if w == "-isystem"]
    return path, exe, isystem


def configure(tmp, deps):
    """The i686 Linux build's compile commands, from a configure only (no libraries needed)."""
    libs = ["BH_SDL3_LIB", "BH_DXVK_D3D9_LIB", "BH_VKD3D_SHADER_LIB", "BH_avformat_LIB",
            "BH_avcodec_LIB", "BH_avutil_LIB"]
    cmd = ["cmake", "-S", str(ROOT), "-B", str(tmp), "-G", "Ninja",
           "--toolchain", str(ROOT / "cmake" / "clang-linux-i686.cmake")] + [f"-D{v}=/dev/null" for v in libs]
    if deps:
        cmd += [f"-DBH_{n.upper()}_PREFIX={deps.resolve() / n}" for n in ("sdl3", "dxvk", "ffmpeg", "vkd3d")]
    subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL)
    return json.loads((tmp / "compile_commands.json").read_text())


def win32fixed(out):
    """port/include/windows.h with its `long` types made `int` (a 64-bit port's fixed sizes)."""
    text = (ROOT / "port" / "include" / "windows.h").read_text()
    text = re.sub(r"^typedef char bh_windows_h_ilp32\[.*$", "/* ILP32 check left out */", text, flags=re.M)
    # Not LONG_PTR, ULONG_PTR, DWORD_PTR: `long` is pointer-sized on LP64, as they should be.
    text = re.sub(r"^(typedef\s+(?:unsigned\s+)?)long(\s+(?!\w*_PTR;)\w+;)", r"\1int\2", text, flags=re.M)
    d = out / "win32fixed"
    d.mkdir(parents=True, exist_ok=True)
    (d / "windows.h").write_text(text)
    return d


def rewrite(args, target, tools, pools_h, overlay):
    """One compile command as a syntax-only run for target ('i686' or 'x86_64')."""
    _, cc_exe, cc_inc = tools[args[0].endswith("++")]
    if target == "i686":
        out = [args[0]]
    else:
        out = [cc_exe, "--target=x86_64-unknown-linux-gnu", "-nostdlibinc", "-Qunused-arguments"]
        for d in cc_inc:
            if not any(s in d for s in I686_ONLY):
                out += ["-isystem", d]
    rest = iter(args[1:])
    for a in rest:
        if a in ("-o", "-MF", "-MT", "-MQ"):
            next(rest, None)  # and its operand
            continue
        if a in ("-c", "-MD", "-MMD"):
            continue
        if a.endswith("/gen/pools.h"):
            a = str(pools_h)
        if target == "x86_64" and a == "-march=pentium4":
            a = "-march=x86-64"
        if overlay and a == "-I" + str(ROOT / "port" / "include"):
            out.append("-I" + str(overlay))
        out.append(a)
    return out + ["-fsyntax-only"] + WARNINGS


def run(cmd, cwd):
    p = subprocess.run(cmd, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    return p.returncode, p.stdout


def place(path):
    """Subsystem: src/<top>, with the second level; port/<x>; system headers."""
    try:
        rel = Path(path).resolve().relative_to(ROOT)
    except ValueError:
        return "system", "system"
    parts = rel.parts
    if parts[0] == "src" and len(parts) > 2:
        sub = "/".join(parts[:3]) if len(parts) > 3 else "/".join(parts[:2])
        return "src/" + parts[1], sub
    if parts[0] == "port" and len(parts) > 2:
        return "port", "/".join(parts[:2])
    return parts[0], "/".join(parts[:2])


def kind(sev, msg, flags, file):
    """A diagnostic's kind: its warning flag (shorten-64-to-32 with its types), or a name for the errors."""
    if flags:
        f = [x for x in flags.split(",") if x.startswith("-W") and x != "-Werror"]
        if f:
            k = f[0][2:]
            if k == "shorten-64-to-32":
                m = re.search(r"'([^']+)'(?: \(aka '([^']+)'\))? to '([^']+)'(?: \(aka '([^']+)'\))?", msg)
                if m:
                    k += f" ({m.group(2) or m.group(1)} -> {m.group(4) or m.group(3)})"
            return k
    if "bh_windows_h_ilp32" in msg:
        return "error: ILP32 check (port/include/windows.h)"
    if msg.startswith('"bh-linux.h'):
        return "error: i686-only #error (bh-linux.h)"
    if "negative size" in msg or "array size is negative" in msg:
        return "error: layout check fails"
    if "operator new" in msg or "operator delete" in msg:
        return "error: operator new/delete with an unsigned int size"
    if re.search(r"REG_E[A-Z]{2}", msg):
        return "error: i386 register names (ucontext)"
    if "cast from pointer to smaller type" in msg:
        return "error: pointer to smaller int cast"
    return f"{sev}: " + re.sub(r"'[^']*'", "'_'", msg)[:70]


# A line that checks a layout: `typedef char chk[...]`, the OFFCHK/GS_OFFSET/... macros, offsetof.
CHECK_LINE = re.compile(r"typedef\s+(?:unsigned\s+|signed\s+)?char\s+\w+\s*\[|^\s*[A-Z][A-Z0-9_]*(?:OFF|CHK|CHECK|SIZE|ASSERT)"
                        r"[A-Z0-9_]*\s*\(|static_assert|\*\)\s*0\)\s*->|offsetof\s*\(")
_lines = {}

# What a diagnostic in code is about, by its line's text (a heuristic, first match wins).
PATTERNS = [
    ("allocator: VARIPTR.intaddr", re.compile(r"intaddr")),
    ("fix-up of a stored offset", re.compile(r"FIXUP|RELOC|[Ff]ix[Uu]p|address_offset|\bbase\b|\bBase\b|\boffs?\b|Offset")),
    ("member offset by subtraction", re.compile(r"\(\s*(?:unsigned\s+)?int\s*\)\s*&\s*\w+\s*(?:\.|->)[^-]*-\s*\(\s*(?:unsigned\s+)?int\s*\)")),
    ("editor menu item value (eduiItem*Create)", re.compile(r"eduiItem\w*Create")),
    ("raw-offset access (PL_I(0x..), ((char *)p)[0x..])", re.compile(r"\b[A-Z][A-Z0-9]*_[A-Z0-9]{1,3}\s*\(\s*0x|\)\s*\[\s*0x[0-9a-f]+\s*\]|\+\s*0x[0-9a-f]+\s*\)")),
    ("pointer kept in an int (item/param/handle/user data)", re.compile(r"uval|ival|[Pp]aram|handle|Handle|user|\bdata\b|\bid\b|Id\b|ID\b|\barg")),
    ("D3D/Win32 handle or call", re.compile(r"\bd3d|D3D|HWND|HANDLE|LPARAM|WPARAM|Dev->|IDirect")),
    ("alignment arithmetic", re.compile(r"&\s*~|\+\s*(?:0x)?(?:3|7|15|0xf|0x1f|31)\s*\)\s*&")),
]


def pattern(text):
    for name, rx in PATTERNS:
        if rx.search(text):
            return name
    return "other"


def source_line(path, line):
    if path not in _lines:
        try:
            _lines[path] = Path(path).read_text(errors="replace").splitlines()
        except OSError:
            _lines[path] = []
    text = _lines[path]
    return text[line - 1] if 0 < line <= len(text) else ""


def parse(text):
    """Diagnostics from one TU's output: (file, line, col, sev, msg, flags)."""
    for line in text.splitlines():
        m = DIAG.match(line)
        if m and m["sev"] != "note":
            yield m["file"], int(m["line"]), int(m["col"]), m["sev"], m["msg"], m["flags"] or ""


def clang_version(exe):
    m = re.search(r"clang version (\S+)", subprocess.run([exe, "--version"], capture_output=True, text=True).stdout)
    return m.group(1) if m else "?"


def read_baseline():
    """{file: (diagnostics, lines)} and the clang version from tools/syntax64-baseline.tsv."""
    counts, version = {}, None
    for line in BASELINE.read_text().splitlines():
        if line.startswith("# clang "):
            version = line.split()[2]
        elif line and not line.startswith("#"):
            f, d, n = line.split("\t")
            counts[f] = (int(d), int(n))
    return counts, version


def ratchet(update, force, counts, version, unchecked):
    """--check and --update: the counts in code by file against the baseline's. Returns the exit status."""
    if unchecked:
        print(f"tools/syntax64.py: {len(unchecked)} translation units not checked (no --deps, or a missing "
              "header): the count can't be compared")
        return 1
    if not BASELINE.exists() and not update:
        print(f"tools/syntax64.py: no baseline ({BASELINE.relative_to(ROOT)}): --update records one")
        return 1
    base, base_version = read_baseline() if BASELINE.exists() else ({}, None)
    zero = (0, 0)
    now = [sum(c[i] for c in counts.values()) for i in (0, 1)]
    was = [sum(c[i] for c in base.values()) for i in (0, 1)]
    print(f"tools/syntax64.py: {now[0]} diagnostics on {now[1]} lines in code; the baseline "
          f"{was[0]} on {was[1]} ({BASELINE.relative_to(ROOT)}, clang {base_version})")
    if base_version and base_version != version:
        print(f"  note: this is clang {version}")
    for f in sorted(set(counts) | set(base)) if base else []:
        n, b = counts.get(f, zero), base.get(f, zero)
        if n[0] > b[0] or n[1] > b[1]:
            print(f"  up: {f}: {b[0]} -> {n[0]} diagnostics, {b[1]} -> {n[1]} lines")
    up = bool(base) and (now[0] > was[0] or now[1] > was[1])
    if not update:
        if up:
            print("FAIL: the count went up (tools/syntax64.py --update --force records a decided rise)")
            return 1
        print("OK" + (": lower, tools/syntax64.py --update records it" if now != was else ""))
        return 0
    if up and not force:
        print("not recorded: the count went up (--force records it)")
        return 1
    head = ["# tools/syntax64.py --check's baseline (docs/64bit.md 5): x86_64-only diagnostics in code, lp64,",
            "# by file (layout-check lines left out). Written by tools/syntax64.py --update.",
            f"# clang {version}", "# file\tdiagnostics\tlines"]
    BASELINE.write_text("\n".join(head + [f"{f}\t{d}\t{n}" for f, (d, n) in sorted(counts.items())]) + "\n")
    print(f"recorded in {BASELINE.relative_to(ROOT)}")
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--out", type=Path)
    ap.add_argument("-j", type=int, default=4)
    ap.add_argument("--variant", choices=["lp64", "win32fixed"], default="lp64")
    ap.add_argument("--compdb", type=Path, help="an i686 Linux build's compile_commands.json (else configure one)")
    ap.add_argument("--deps", type=Path, help="port/deps/build.sh's prefix (default build/deps), for the port "
                    "files that include SDL3, FFmpeg, DXVK or vkd3d headers; without it they are not checked")
    ap.add_argument("--check", action="store_true", help="fail if the count in code is above the baseline's")
    ap.add_argument("--update", action="store_true", help="record the count in code as the baseline")
    ap.add_argument("--force", action="store_true", help="--update: record it even if it went up")
    args = ap.parse_args()
    if (args.check or args.update) and args.variant != "lp64":
        ap.error("--check and --update count the lp64 variant")
    if args.deps is None and (ROOT / "build" / "deps").is_dir():
        args.deps = ROOT / "build" / "deps"
    out = (args.out or ROOT / "build" / "scratch" / "audit64" / f"syntax64-{args.variant}").resolve()
    out.mkdir(parents=True, exist_ok=True)

    if args.compdb:
        db = json.loads(args.compdb.read_text())
    else:
        with tempfile.TemporaryDirectory(prefix="syntax64-") as tmp:
            db = configure(Path(tmp), args.deps)
    db = [e for e in db if e["file"].endswith((".c", ".cpp", ".cc"))]
    tools = {False: wrapper("i686-linux-gnu-clang"), True: wrapper("i686-linux-gnu-clang++")}
    pools_h = out / "gen" / "pools.h"
    subprocess.run([sys.executable, str(ROOT / "tools" / "pools.py"), "--header", str(pools_h)],
                   check=True, stdout=subprocess.DEVNULL)
    overlay = win32fixed(out) if args.variant == "win32fixed" else None

    results = {}
    with concurrent.futures.ThreadPoolExecutor(args.j) as pool:
        futs = {}
        for e in db:
            a = shlex.split(e["command"]) if "command" in e else e["arguments"]
            for target in ("i686", "x86_64"):
                cmd = rewrite(a, target, tools, pools_h, overlay)
                cwd = e["directory"] if os.path.isdir(e["directory"]) else ROOT
                futs[pool.submit(run, cmd, cwd)] = (e["file"], target)
        for f in concurrent.futures.as_completed(futs):
            results[futs[f]] = f.result()

    files = sorted({e["file"] for e in db})
    for target in ("i686", "x86_64"):
        with open(out / f"raw-{target}.txt", "w") as fh:
            for src in files:
                rc, text = results[(src, target)]
                fh.write(f"=== {src} (rc {rc})\n{text}")
    # A TU the baseline can't compile (a missing third-party header) is not checked.
    unchecked = [src for src in files if "fatal error:" in results[(src, "i686")][1]]
    base = set()
    for src in files:
        for d in parse(results[(src, "i686")][1]):
            base.add((os.path.realpath(d[0]), d[1], kind(d[3], d[4], d[5], d[0]).split(" (")[0]))

    uniq = {}
    occur = collections.Counter()
    failed_tus = 0
    for src in files:
        if src in unchecked:
            continue
        rc, text = results[(src, "x86_64")]
        failed_tus += rc != 0
        for file, line, col, sev, msg, flags in parse(text):
            rp = os.path.realpath(file)
            k = kind(sev, msg, flags, file)
            if (rp, line, k.split(" (")[0]) in base:
                continue
            key = (rp, line, col, k, msg)
            occur[key] += 1
            uniq[key] = sev
    # Lines that are layout checks: by their text, or because a check on them fails.
    check_lines = {(rp, line) for (rp, line, _, k, _) in uniq if k == "error: layout check fails"}

    by_kind = collections.Counter()
    by_kind_code = collections.Counter()
    by_top = collections.Counter()
    by_sub = collections.Counter()
    by_top_code = collections.Counter()
    by_sub_code = collections.Counter()
    cross = collections.Counter()
    by_pat = collections.Counter()
    by_file = collections.defaultdict(lambda: [0, set()])  # in code: diagnostics, lines
    tops = set()
    rows = []
    for (rp, line, col, k, msg), sev in sorted(uniq.items()):
        top, sub = place(rp)
        ctx = "check" if (rp, line) in check_lines or CHECK_LINE.search(source_line(rp, line)) else "code"
        tops.add(top)
        by_kind[k] += 1
        by_top[top] += 1
        by_sub[sub] += 1
        if ctx == "code":
            by_kind_code[k] += 1
            by_top_code[top] += 1
            by_sub_code[sub] += 1
            cross[(k, top)] += 1
        rel = os.path.relpath(rp, ROOT) if rp.startswith(str(ROOT)) else rp
        pat = pattern(source_line(rp, line)) if ctx == "code" else ""
        if ctx == "code":
            by_pat[pat] += 1
            by_file[rel][0] += 1
            by_file[rel][1].add(line)
        rows.append("\t".join([sev, k, ctx, pat, sub, rel, str(line), str(col), msg]))
    (out / "diags.tsv").write_text("severity\tkind\tcontext\tpattern\tplace\tfile\tline\tcol\tmessage\n"
                                   + "\n".join(rows) + "\n")

    tops = sorted(tops)
    ncode = sum(by_kind_code.values())
    s = [f"tools/syntax64.py --variant {args.variant}: {len(files)} translation units, {len(unchecked)} not checked "
         f"(the baseline lacks a header), {failed_tus} of the rest with an error on x86_64",
         f"unique x86_64-only diagnostics: {len(uniq)} ({sum(occur.values())} counting each TU that includes "
         f"a header); {ncode} in code, {len(uniq) - ncode} on layout-check lines",
         "", "by kind (total, in code):"]
    s += [f"  {n:6d} {by_kind_code[k]:6d}  {k}" for k, n in by_kind.most_common()]
    s += ["", "in code, by what the line does (heuristic, tools/syntax64.py PATTERNS):"]
    s += [f"  {n:6d}  {k}" for k, n in by_pat.most_common()]
    s += ["", "by top directory (total, in code):"] + [f"  {n:6d} {by_top_code[k]:6d}  {k}" for k, n in by_top.most_common()]
    s += ["", "by subsystem (total, in code):"] + [f"  {n:6d} {by_sub_code[k]:6d}  {k}" for k, n in by_sub.most_common()]
    s += ["", "kind x top directory, in code:", "  " + "\t".join(["kind"] + tops)]
    for k, _ in by_kind_code.most_common():
        s.append("  " + "\t".join([k] + [str(cross[(k, t)]) for t in tops]))
    s += ["", "not checked:"] + [f"  {os.path.relpath(u, ROOT)}" for u in unchecked]
    (out / "summary.txt").write_text("\n".join(s) + "\n")
    print(out / "summary.txt")
    if args.check or args.update:
        counts = {f: (d, len(n)) for f, (d, n) in by_file.items()}
        sys.exit(ratchet(args.update, args.force, counts, clang_version(tools[False][1]), unchecked))


if __name__ == "__main__":
    main()
