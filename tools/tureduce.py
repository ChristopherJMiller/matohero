"""Reduce a translation unit to what scoring one function needs.

MSVC's code generation for the other functions dominates the compile time of a big file
(2 s for levelmgr.cpp, 0.25 s for a 300-line file), and a permute search compiles the file once
per variant. reduce_tu() keeps the target function and everything that isn't a function body
(types, globals, macros, includes, static data) and strips the bodies of the other non-static,
non-inline functions at file scope:

  * C files, and free functions in C++ files: the body becomes `;` (a prototype);
  * out-of-class member definitions (`Cls::f`, constructors; a declaration of them outside the
    class is ill-formed): the body becomes `{ __asm { } }` (a function with inline
    asm is never inlined: a plain `{ }` was inlined into the target and its loop vanished;
    C4716, "must return a value", is an error by default and is disabled by a pragma at the
    top; a constructor's initialiser list stays);
  * kept whole: functions before the target that it (transitively, by name) calls; `static`, `inline`, `__inline`, `__forceinline` and template functions (MSVC
    needs their bodies to inline them, and static functions' calling conventions depend on
    their call sites), everything in a class/struct/union body, and the target.

The scan is textual (comments, strings, character literals and preprocessor lines are skipped
when counting braces); a file it misreads fails to compile or scores differently, which the
caller's baseline check (the unmodified target must score the same in both) turns into a
fallback to the full file.
"""
import re

PRAGMA = "#pragma warning(disable: 4716)\n"
KEEP = re.compile(r"\b(static|inline|__inline|__forceinline|template)\b")
TYPE_HEAD = re.compile(r"\b(class|struct|union|enum)\b")


def _strip_comments(s):
    s = re.sub(r"/\*.*?\*/", " ", s, flags=re.S)
    return re.sub(r"//[^\n]*", " ", s)


def _skip_braces(text, i):
    """i is just after a `{`: the index just after its matching `}`."""
    n, depth = len(text), 1
    while i < n:
        c = text[i]
        if c == "/" and text.startswith("//", i):
            i = text.find("\n", i)
            i = n if i < 0 else i
        elif c == "/" and text.startswith("/*", i):
            i = text.find("*/", i + 2)
            i = n if i < 0 else i + 2
        elif c == '"' or c == "'":
            q = c
            i += 1
            while i < n and text[i] != q:
                i += 2 if text[i] == "\\" else 1
            i += 1
        elif c == "#" and _line_start(text, i):
            i = _end_of_directive(text, i)
        else:
            if c == "{":
                depth += 1
            elif c == "}":
                depth -= 1
                if depth == 0:
                    return i + 1
            i += 1
    return n


def _line_start(text, i):
    j = i - 1
    while j >= 0 and text[j] in " \t":
        j -= 1
    return j < 0 or text[j] == "\n"


def _end_of_directive(text, i):
    """Index of the newline that ends the preprocessor line starting at i (continuations
    and comments spanning lines included)."""
    n = len(text)
    while i < n:
        c = text[i]
        if c == "\\" and i + 1 < n and text[i + 1] in "\r\n":
            i += 2 if text[i + 1] == "\n" or text.startswith("\r\n", i + 1) is False else 3
            continue
        if c == "/" and text.startswith("/*", i):
            j = text.find("*/", i + 2)
            i = n if j < 0 else j + 2
            continue
        if c == "\n":
            return i
        i += 1
    return n


def reduce_tu(text, b0, b1, is_c=False):
    """(new text, new b0, new b1) for the target body text[b0:b1]; the body's own text is
    unchanged, so a variant is `new[:b0] + cand + new[b1:]`."""
    return _reduce(text, b0, b1, is_c)[0]


def _reduce(text, b0, b1, is_c):
    n = len(text)
    pieces = []  # str (kept as is) or a function record [start, brace, end, head, always_keep, target]
    i = 0
    start = 0  # start of the current statement/head, in text
    while i < n:
        c = text[i]
        if c == "/" and text.startswith("//", i):
            j = text.find("\n", i)
            i = n if j < 0 else j
        elif c == "/" and text.startswith("/*", i):
            j = text.find("*/", i + 2)
            i = n if j < 0 else j + 2
        elif c == '"' or c == "'":
            q = c
            i += 1
            while i < n and text[i] != q:
                i += 2 if text[i] == "\\" else 1
            i += 1
        elif c == "#" and _line_start(text, i):
            i = _end_of_directive(text, i)
            pieces.append(text[start:i])  # directives (and the comments before them) pass through
            start = i
        elif c == ";" or c == "}":  # `}` here closes an extern "C" / namespace block
            i += 1
            pieces.append(text[start:i])
            start = i
        elif c == "{":
            head_code = _strip_comments(text[start:i]).strip()
            if re.search(r'extern\s*"[^"]*"\s*$', head_code) or re.search(r"\bnamespace\b[^=(]*$", head_code):
                i += 1
                pieces.append(text[start:i])
                start = i
                continue
            plain = re.sub(r"operator\s*[^\s(\w]+", "operator", head_code)
            is_func = bool(re.search(r"(\)|\bconst|\bthrow\s*\([^)]*\))\s*$", plain)) and "=" not in plain.split("(")[0]
            if not is_func:
                # struct/class/enum body, an aggregate initialiser...: kept whole
                i = _skip_braces(text, i + 1)
                continue
            end = _skip_braces(text, i + 1)
            # a head with no return type (`GAMEACT(Name) {`) is a macro that may expand to anything,
            # a static function among it: kept
            macro = re.fullmatch(r"\w+\s*\(.*", head_code, re.S) is not None
            pieces.append([start, i, end, head_code, bool(KEEP.search(head_code)) or macro, i + 1 == b0])
            i = end
            start = i
        else:
            i += 1
    pieces.append(text[start:])
    funcs = [p for p in pieces if isinstance(p, list)]
    tpos = [k for k, p in enumerate(funcs) if p[5]]
    if not tpos:
        raise ValueError("target function not found at file scope")
    t = tpos[0]

    def name_of(head):
        m = re.search(r"(~?\w+)\s*\($", head.split("(")[0] + "(")
        return m.group(1).lstrip("~") if m else None

    # Functions before the target that it calls (transitively, by name) keep their bodies:
    # MSVC derives a callee's register usage from its body when it has compiled it earlier in
    # the file, and the caller's allocation follows. Stubs after the target can't matter.
    ident = re.compile(r"[A-Za-z_]\w*")
    needed = set(ident.findall(text[b0:b1]))
    kept = {t}
    changed = True
    while changed:
        changed = False
        for k, fn in enumerate(funcs[:t]):
            if k in kept or name_of(fn[3]) not in needed:
                continue
            kept.add(k)
            needed.update(ident.findall(text[fn[1]:fn[2]]))
            changed = True
    out = [] if is_c else [PRAGMA]  # stubbed members return nothing: C4716 is an error by default
    outlen = sum(len(x) for x in out)
    nb0 = nb1 = None
    stripped = 0
    for p in pieces:
        if isinstance(p, str):
            out.append(p)
            outlen += len(p)
            continue
        start, brace, end, head_code, always, target = p
        k = funcs.index(p)
        if target:
            out.append(text[start:brace + 1])
            outlen += brace + 1 - start
            nb0 = outlen
            out.append(text[brace + 1:end - 1])
            outlen += end - 1 - brace - 1
            nb1 = outlen
            out.append("}")
            outlen += 1
            continue
        if always or k in kept:
            piece = text[start:end]
        else:
            stripped += 1
            member = (not is_c) and "::" in head_code.split("(")[0]
            piece = text[start:brace] + "{ __asm { nop } }" if member else text[start:brace].rstrip() + ";"
        out.append(piece)
        outlen += len(piece)
    return ("".join(out), nb0, nb1), stripped


def reduce_stats(text, b0, b1, is_c=False):
    (new, nb0, nb1), stripped = _reduce(text, b0, b1, is_c)
    return new, nb0, nb1, stripped


def header_end(text):
    """Where the file's header prefix ends: just after the last `#include` line (or the `}` of
    an `extern "C" { ... }` block holding includes) that is outside every other brace and `#if`,
    before the first other definition. That prefix is the same text in every variant, so it can
    be precompiled. 0 when there is none."""
    n, i, depth, ifs, end = len(text), 0, 0, 0, 0
    c_block = None  # [start depth, has include] of an open extern "C" {
    start = 0
    while i < n:
        c = text[i]
        if text.startswith("//", i):
            j = text.find("\n", i)
            i = n if j < 0 else j
        elif text.startswith("/*", i):
            j = text.find("*/", i + 2)
            i = n if j < 0 else j + 2
        elif c == '"' or c == "'":
            q = c
            i += 1
            while i < n and text[i] != q:
                i += 2 if text[i] == "\\" else 1
            i += 1
        elif c == "#" and _line_start(text, i):
            j = _end_of_directive(text, i)
            m = re.match(r"#\s*(\w+)", text[i:j])
            word = m.group(1) if m else ""
            if word in ("if", "ifdef", "ifndef"):
                ifs += 1
            elif word == "endif":
                ifs -= 1
            elif word == "include" and ifs == 0:
                if depth == 0:
                    end = j
                elif c_block:
                    c_block[1] = True
            i = j
            start = j
        elif c == ";":
            i += 1
            start = i
        elif c == "{":
            head = _strip_comments(text[start:i]).strip()
            if depth == 0 and ifs == 0 and re.search(r'extern\s*"[^"]*"\s*$', head):
                c_block = [0, False]
                depth = 1
                i += 1
            else:
                if depth == 0:
                    break  # the first definition
                depth += 1
                i += 1
        elif c == "}":
            depth -= 1
            i += 1
            if depth == 0 and c_block and ifs == 0:
                if c_block[1]:
                    end = i
                c_block = None
            start = i
        else:
            i += 1
    return end


HDRSTOP = "\n#pragma hdrstop\n"


def with_pch_split(text, b0, b1):
    """(text with `#pragma hdrstop` after the header prefix, new b0, new b1, prefix text
    including the pragma), or None when the file has no leading includes."""
    e = header_end(text)
    if not e:
        return None
    new = text[:e] + HDRSTOP + text[e:]
    d = len(HDRSTOP)
    return new, b0 + d, b1 + d, text[:e] + HDRSTOP
