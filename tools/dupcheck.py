#!/usr/bin/env python3
"""Find annotation collisions in src/: one address or one global annotated twice.

  tools/dupcheck.py                check the working tree; exits 1 on errors
  tools/dupcheck.py --base main    only problems that main doesn't have too
  tools/dupcheck.py --rev REF      check a commit instead of the working tree

reccmp keeps the first annotation of an address (in path order) and drops the rest with
only a log line, so after a merge a leftover stub can hide a decompiled function from the
comparison. Errors:
  * an address annotated more than once (FOLDED markers excepted), e.g. a STUB left for a
    function someone else decompiled, or two workers stubbing the same callee;
  * a non-static GLOBAL name at two addresses: C merges same-name uninitialized globals
    silently;
  * an annotation reccmp's parser rejects (an alert), e.g. a STRING marker whose next line
    has no string literal: reccmp drops it, and with it the function it sits in;
  * a STRING marker whose literal isn't the text at its address in the original exe, e.g.
    a marker that went to the first of two literals on its line.
  * a `volatile` in src/ outside comments that is not a global declaration listed in
    tools/volatile-allow.txt (no volatile locals, members or casts: they are stand-ins that
    reproduce the original's code without proof; see volatile_problems);
  * a FUNCTION or STUB marker whose signature is wrapped onto more lines, or that isn't
    directly above the function (e.g. above a struct the stub declares first): reccmp reads
    only the next line and drops the function without an alert.
Warnings: a non-static function name at two addresses (C++ overloads may share one); a
GLOBAL whose name tools/hook.py reads differently from reccmp (hook.global_name), since
the hook DLL binds globals by that name.
Same-name definitions without annotations fail the link instead (tools/build.py).
"""
import argparse
import collections
import re
import subprocess
import sys
from pathlib import Path, PurePosixPath

from reccmp.dir import is_file_c_like
from reccmp.parser import DecompParser

sys.path.insert(0, str(Path(__file__).resolve().parent))
import hook  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
TARGET = "BIONICLE"

Annotation = collections.namedtuple("Annotation", "kind offset name file line folded static symbol wide")


def tree_files(root=ROOT):
    """(path relative to root, text) of every C-like file under src/, in reccmp's order."""
    paths = [p for p in (root / "src").rglob("*") if p.is_file() and is_file_c_like(p)]
    for p in sorted(paths, key=lambda p: str(p).lower()):
        yield p.relative_to(root).as_posix(), p.read_text(errors="replace")


def rev_files(rev, root=ROOT):
    """Like tree_files, for a commit."""
    names = subprocess.run(["git", "ls-tree", "-r", "--name-only", rev, "--", "src"], cwd=root,
                           capture_output=True, text=True, check=True).stdout.split("\n")
    names = sorted((n for n in names if n and is_file_c_like(Path(n))), key=str.lower)
    if not names:
        return
    batch = subprocess.run(["git", "cat-file", "--batch"], cwd=root, check=True, capture_output=True,
                           input="".join(f"{rev}:{n}\n" for n in names).encode()).stdout
    pos = 0
    for n in names:
        header_end = batch.index(b"\n", pos)
        size = int(batch[pos:header_end].split()[2])
        start = header_end + 1
        yield n, batch[start:start + size].decode(errors="replace")
        pos = start + size + 1


def annotations(files, alerts=None):
    """The annotations reccmp reads; its parser's alerts go to alerts (a list) if given."""
    out = []
    parser = DecompParser()
    for rel, text in files:
        parser.reset_and_set_filename(PurePosixPath(rel))
        parser.read(text)
        lines = text.splitlines()
        if alerts is not None:
            for a in parser.alerts:
                code = lines[a.line_number - 1].strip() if 0 < a.line_number <= len(lines) else ""
                alerts.append((rel, a.line_number, a.code.name, code))
            alerts.extend(wrapped_signatures(rel, lines))
        for s in parser.iter_symbols(TARGET):
            # line_number is the definition's line.
            code = lines[s.line_number - 1] if 0 < s.line_number <= len(lines) else ""
            # Functions without a name in the marker are named by their whole first line.
            # One defined through a signature macro (`ACT(SetState) {`) is named by the
            # macro and its argument.
            m = re.search(r"([\w:~]+)\s*\(\s*(\w*)", re.sub(r"__declspec\s*\([^)]*\)", "", s.name))
            name = m.group(1) if m and s.type.name in ("FUNCTION", "STUB") else s.name
            if m and name == m.group(1) and name.isupper() and m.group(2):
                name = f"{name}({m.group(2)})"
            symbol = hook.global_name(code) if s.type.name == "GLOBAL" else None
            out.append(Annotation(s.type.name, s.offset, name, rel, s.line_number,
                                  getattr(s, "is_folded", False), bool(re.search(r"\bstatic\b", code)), symbol,
                                  getattr(s, "is_widechar", False)))
    return out


FUNCTION_MARKER = re.compile(r"\s*// (?:FUNCTION|STUB): BIONICLE 0x[0-9a-fA-F]+")


def wrapped_signatures(rel, lines):
    """FUNCTION/STUB markers whose signature continues past its first line: reccmp reads
    only that line, finds no match ("Failed to find a match") and leaves the function out
    of the report without an alert, and tools/hook.py then has no address for it."""
    out = []
    for i, line in enumerate(lines):
        if not FUNCTION_MARKER.match(line):
            continue
        j = i + 1
        while j < len(lines) and (not lines[j].strip() or lines[j].lstrip().startswith("//")):
            j += 1
        sig = lines[j] if j < len(lines) else ""
        if "(" not in sig:
            # e.g. a stub's marker above the struct its member function needs
            out.append((rel, j + 1, "MARKER_NOT_ON_FUNCTION", sig.strip()))
        elif sig.count("(") != sig.count(")"):
            out.append((rel, j + 1, "WRAPPED_SIGNATURE", sig.strip()))
    return out


ALLOW_FILE = ROOT / "tools" / "volatile-allow.txt"


def volatile_allowed(path=ALLOW_FILE):
    """The symbols tools/volatile-allow.txt lets be volatile (`name  reason` per line)."""
    names = set()
    for line in path.read_text().splitlines():
        line = line.strip()
        if line and not line.startswith("#"):
            names.add(line.split()[0])
    return names


def strip_comments(text):
    """text with comments and the insides of string and char literals blanked, newlines kept."""
    def blank(m):
        t = m.group(0)
        if t[0] in "\"'":
            return t[0] + re.sub(r"[^\n]", " ", t[1:-1]) + t[-1]
        return re.sub(r"[^\n]", " ", t)
    return re.sub(r'/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'', blank, text, flags=re.S)


def volatile_problems(files, allowed):
    """[(severity, key, message, [])] for each line of files [(rel, text)] with a `volatile`
    that isn't the declaration of an allowed global, or the cast that assigns an allowed
    pointer to a volatile pointee."""
    out = []
    for rel, text in files:
        if "volatile" not in text:
            continue
        for n, line in enumerate(strip_comments(text).splitlines(), 1):
            if not re.search(r"\bvolatile\b", line):
                continue
            ok = any(re.search(rf"\bvolatile\b[^;=(){{}}]*\b{re.escape(name)}\b\s*(?:[;=\[]|$)", line)
                     or re.search(rf"\b{re.escape(name)}\s*=\s*\(\s*volatile\b", line)
                     for name in allowed)
            if not ok:
                code = text.splitlines()[n - 1].strip()
                out.append(("error", ("volatile", rel, code),
                            f"{rel}:{n}: volatile outside tools/volatile-allow.txt: {code}", []))
    return out


def original_image():
    """The original exe (tools/offsetmatch.py's reader), or None when it isn't there."""
    try:
        import offsetmatch
        return offsetmatch.Image(offsetmatch.ORIG)
    except Exception:
        return None


def describe(group):
    kinds = collections.Counter(a.kind for a in group)
    if kinds["STUB"] and len(kinds) > 1:
        return "stub left for a function decompiled elsewhere"
    if kinds["STUB"] > 1:
        return "stubbed twice"
    if kinds["FUNCTION"] > 1:
        return "decompiled twice"
    if kinds["GLOBAL"] > 1:
        return "global defined twice"
    return "annotated twice"


def problems(annots, alerts=()):
    """[(severity, key, message, annotations)]. key ignores line numbers, so problems can
    be compared between two versions of the tree."""
    out = []
    for rel, line, code, text in alerts:
        out.append(("error", ("alert", rel, code, text),
                    f"{rel}:{line}: reccmp's parser rejects this ({code}): {text}", []))
    by_offset = collections.defaultdict(list)
    for a in annots:
        by_offset[a.offset].append(a)
    for offset, group in sorted(by_offset.items()):
        # reccmp's rule (DecompCodebase.prune_reused_addrs): the first annotation of an
        # address stays, later ones go unless they're FOLDED functions or vtables.
        if len(group) > 1 and any(not a.folded for a in group[1:]):
            out.append(("error", ("offset", offset, frozenset((a.kind, a.name, a.file) for a in group)),
                        f"{offset:#x} {describe(group)}", group))
    by_name = collections.defaultdict(list)
    for a in annots:
        if a.kind in ("GLOBAL", "FUNCTION", "STUB") and not a.folded and not a.static:
            by_name[(a.kind == "GLOBAL", a.name)].append(a)
    for (is_global, name), group in sorted(by_name.items()):
        if len({a.offset for a in group}) > 1:
            key = ("name", name, frozenset((a.kind, a.offset, a.file) for a in group))
            if is_global:
                out.append(("error", key, f"global {name} annotated at {len(group)} addresses", group))
            else:
                out.append(("warning", key, f"function name {name} at {len(group)} addresses", group))
    orig = original_image()
    for a in annots:
        if a.kind == "STRING" and orig is not None:
            # reccmp's parser has already decoded the literal's escapes (ast.literal_eval).
            if a.wide:
                want = a.name.encode("utf-16-le") + b"\0\0"
            else:
                want = a.name.encode("latin-1", errors="replace") + b"\0"
            if orig.read(a.offset, len(want)) != want:
                raw = orig.read(a.offset, 96)
                found = (raw.decode("utf-16-le", errors="replace").split("\0")[0] if a.wide
                         else raw.split(b"\0")[0].decode("latin-1"))
                out.append(("error", ("string", a.offset, a.name, a.file),
                            f"STRING {a.offset:#x} is {found!r} in the exe, not {a.name!r}", [a]))
    for a in annots:
        if a.kind == "GLOBAL" and a.symbol != a.name:
            out.append(("warning", ("symbol", a.offset, a.name, a.symbol, a.file),
                        f"global {a.name}: tools/hook.py reads its name as {a.symbol}", [a]))
    return out


def report(found, out=sys.stdout):
    for severity, _, message, group in found:
        print(f"{severity}: {message}", file=out)
        for a in group:
            print(f"    {a.kind:8} {a.offset:#x} {a.file}:{a.line} {a.name}", file=out)
        stubs = [a.file for a in group if a.kind == "STUB" and a.file.startswith("src/stubs/")]
        if severity == "error" and stubs and len(stubs) < len(group):
            print(f"    (git rm {' '.join(stubs)})", file=out)


def selftest():
    allowed = {"bg_active", "DAT_006518d8"}
    good = ["// volatile in a comment", "/* volatile\n int x; */", 'char *s = "volatile";',
            "volatile int DAT_006518d8;", "extern volatile int DAT_006518d8;",
            "static volatile BGPROCINFO *bg_active;", "bg_active = (volatile BGPROCINFO *)Next(l);",
            "for (bg_active = (volatile BGPROCINFO *)Next(l); bg_active != NULL;"]
    bad = ["    volatile int Done;", "x = *(volatile int *)&g;", "volatile int other;",
           "volatile int y = bg_active->n;", "int a = (volatile int)DAT_006518d8;",
           "void f(volatile int DAT_006518d8, int b) {", "volatile float *z = &DAT_006518d8;"]
    fails = [t for t in good if volatile_problems([("t.c", t)], allowed)]
    fails += [t for t in bad if not volatile_problems([("t.c", t)], allowed)]
    for t in fails:
        print(f"selftest: wrong verdict for {t!r}")
    print("selftest:", "FAILED" if fails else "ok")
    return 1 if fails else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--base", help="ignore problems this commit has too")
    ap.add_argument("--selftest", action="store_true", help="test the volatile check and exit")
    ap.add_argument("--rev", help="check this commit instead of the working tree")
    args = ap.parse_args()
    if args.selftest:
        return selftest()

    alerts = []
    files = list(rev_files(args.rev) if args.rev else tree_files())
    allowed = volatile_allowed()
    found = problems(annotations(files, alerts), alerts) + volatile_problems(files, allowed)
    if args.base:
        base_alerts = []
        base_files = list(rev_files(args.base))
        old = {key for _, key, _, _ in problems(annotations(base_files, base_alerts), base_alerts)
               + volatile_problems(base_files, allowed)}
        found = [p for p in found if p[1] not in old]
    report(found)
    errors = sum(1 for p in found if p[0] == "error")
    if found:
        print(f"{errors} errors, {len(found) - errors} warnings")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
