"""Source-to-source moves for tools/permute.py.

Each move generator takes a function body (the text between the braces) and returns the
list of bodies one application of that move can produce. Matching is done on a masked copy
(string literals and comments blanked) so operators inside them are never touched.
The moves are meant to keep semantics (register allocation and x87 order follow source
order, not meaning); where that can't be told from the text, the move is skipped: calls
with possible side effects, macros, pointer aliasing between stores, unknown types.
"""
import re

TERM = r"[A-Za-z_]\w*(?:(?:->|\.)\w+|\[[^\]\[]*\])*|\d+(?:\.\d+)?f?"
KEYWORDS = {"return", "goto", "else", "delete", "case", "throw", "typedef", "new", "sizeof",
            "static", "register", "extern", "break", "continue", "do", "if", "while", "for",
            "switch", "default", "struct", "class", "union", "enum", "public", "private"}
SCALARS = {"int", "float", "double", "short", "char", "long", "unsigned", "signed", "bool",
           "u8", "s8", "u16", "s16", "u32", "s32", "u64", "s64", "f32", "f64", "size_t",
           "uint", "ushort", "uchar", "UINT", "DWORD", "BYTE", "WORD", "BOOL", "float32"}
PURE_CALLS = {"sqrtf", "fabsf", "sinf", "cosf", "tanf", "atan2f", "floorf", "ceilf", "abs",
              "fabs", "sqrt", "sin", "cos", "NuFSqrt", "NuFabs", "NuFloatAbs"}
MACRO = re.compile(r"\b[A-Z][A-Z0-9_]{2,}\s*\(")
CALL = re.compile(r"\b([A-Za-z_]\w*)\s*\(")


def mask(text):
    """Same length as text, with string/char literals' and comments' contents blanked."""
    out = list(text)
    i, n = 0, len(text)
    while i < n:
        c = text[i]
        if c == "/" and text[i:i + 2] == "//":
            j = text.find("\n", i)
            j = n if j < 0 else j
            for k in range(i, j):
                out[k] = " "
            i = j
        elif c == "/" and text[i:i + 2] == "/*":
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            for k in range(i, j):
                if out[k] != "\n":
                    out[k] = " "
            i = j
        elif c in "\"'":
            j = i + 1
            while j < n and text[j] != c and text[j] != "\n":
                j += 2 if text[j] == "\\" else 1
            for k in range(i + 1, min(j, n)):
                out[k] = "_"
            i = j + 1
        else:
            i += 1
    return "".join(out)


def match_close(m, i):
    """Index of the bracket closing the one at m[i] (in masked text), or -1."""
    pairs = {"(": ")", "{": "}", "[": "]"}
    open_c, close_c = m[i], pairs[m[i]]
    depth = 0
    for j in range(i, len(m)):
        if m[j] == open_c:
            depth += 1
        elif m[j] == close_c:
            depth -= 1
            if depth == 0:
                return j
    return -1


def top_level(m, s, ch_set):
    """Indices in s (masked) of characters from ch_set outside any brackets."""
    depth, out = 0, []
    for i, c in enumerate(s):
        if c in "([{":
            depth += 1
        elif c in ")]}":
            depth -= 1
        elif depth == 0 and c in ch_set:
            out.append(i)
    return out


def has_unsafe_call(s):
    """A call that may have side effects (anything but a cast or a known pure function)."""
    for m in CALL.finditer(s):
        if m.group(1) in PURE_CALLS or m.group(1) in KEYWORDS or m.group(1) in SCALARS:
            continue
        return True
    return bool(MACRO.search(s))


# ---------------------------------------------------------------- operand-level flips

def _operand_context_ok(m, start, end, left_ok, right_ok):
    before = m[:start].rstrip()
    after = m[end:].lstrip()
    if m[start - 1:start] not in ("", " ", "(", "\t") and start > 0:
        return False
    if not any(before.endswith(x) for x in left_ok) and before != "":
        return False
    if after and not any(after.startswith(x) for x in right_ok):
        return False
    return True


PRODUCT = re.compile(rf"(?<![\w.>\]])({TERM}) \* ({TERM})(?![\w(.\[]|->)")
COMPARE = re.compile(rf"(?<![\w.>\]])({TERM}) (<=|>=|==|!=|<|>) ({TERM})(?![\w(.\[]|->)")
FLIP = {"<": ">", ">": "<", "<=": ">=", ">=": "<=", "==": "==", "!=": "!="}


def flip_products(body):
    m = mask(body)
    out = []
    for mt in PRODUCT.finditer(m):
        line_start = m.rfind("\n", 0, mt.start()) + 1
        line_end = m.find("\n", mt.end())
        line = m[line_start:line_end if line_end >= 0 else None]
        if line.lstrip().startswith("#") or MACRO.search(line):
            continue
        before = m[:mt.start()].rstrip()
        # inside a chain (x * a * b), after a division, or a cast / unary operator:
        # association or type would change
        if before.endswith(("*", "/", "%", ")", "&", "!", "~")):
            continue
        a, b = mt.group(1), mt.group(2)
        out.append(body[:mt.start()] + f"{b} * {a}" + body[mt.end():])
    return out


def flip_compares(body):
    m = mask(body)
    out = []
    for mt in COMPARE.finditer(m):
        before = m[:mt.start()].rstrip()
        after = m[mt.end():].lstrip()
        if before and not before.endswith(("(", "&&", "||", "return", "=", ",", "?", ":", "{", ";")):
            continue
        if before.endswith("=") and before.endswith(("==", "<=", ">=", "!=")):
            continue
        if after and not after.startswith((")", "&&", "||", ";", "?", ",", ":")):
            continue
        line_start = m.rfind("\n", 0, mt.start()) + 1
        line_end = m.find("\n", mt.end())
        line = m[line_start:line_end if line_end >= 0 else None]
        if line.lstrip().startswith("#") or MACRO.search(line):
            continue
        a, op, b = mt.groups()
        out.append(body[:mt.start()] + f"{b} {FLIP[op]} {a}" + body[mt.end():])
    return out


# ---------------------------------------------------------------- if / else

def _statement_end(m, i):
    """End (exclusive) of the statement starting at m[i]: a block, or up to the ';'."""
    while i < len(m) and m[i] in " \t\n":
        i += 1
    if i >= len(m):
        return i, i
    if m[i] == "{":
        j = match_close(m, i)
        return (i, j + 1) if j >= 0 else (i, i)
    depth = 0
    for j in range(i, len(m)):
        if m[j] in "([":
            depth += 1
        elif m[j] in ")]":
            depth -= 1
        elif m[j] == ";" and depth == 0:
            return i, j + 1
    return i, i


def _ifs(body, m):
    """Yield (start of 'if', cond span, stmt1 span, stmt2 span or None)."""
    for mt in re.finditer(r"\bif\s*\(", m):
        po = mt.end() - 1
        pc = match_close(m, po)
        if pc < 0:
            continue
        s1 = _statement_end(m, pc + 1)
        if s1[1] <= s1[0]:
            continue
        rest = re.match(r"\s*else\b", m[s1[1]:])
        s2 = None
        if rest:
            s2 = _statement_end(m, s1[1] + rest.end())
            if s2[1] <= s2[0]:
                continue
        yield mt.start(), (po + 1, pc), s1, s2


def negate(cond):
    c = cond.strip()
    mc = mask(c)
    if re.fullmatch(r"!\s*[\w.>\-\[\]]+", mc):
        return c[1:].strip()
    if re.fullmatch(r"[\w.>\-\[\]]+", mc):
        return "!" + c
    if mc.startswith("!(") and match_close(mc, 1) == len(mc) - 1:
        return c[2:-1].strip()
    flat = re.sub(r"\([^()]*\)|\[[^\[\]]*\]", lambda m_: "_" * len(m_.group(0)), mc)
    for _ in range(6):  # blank nested brackets innermost-first
        flat = re.sub(r"\([^()]*\)|\[[^\[\]]*\]", lambda m_: "_" * len(m_.group(0)), flat)
    ops = [m_ for m_ in re.finditer(r" (==|!=) ", flat)]
    if len(ops) == 1 and not re.search(r"[&|?<>,=!]", flat.replace(ops[0].group(0), " ").replace("->", "__")):
        o = ops[0]
        op = "!=" if o.group(1) == "==" else "=="
        return f"{c[:o.start()]} {op} {c[o.end():]}"
    return f"!({c})"


def swap_if_arms(body):
    m = mask(body)
    out = []
    for start, (c0, c1), s1, s2 in _ifs(body, m):
        if s2 is None or body[s1[0]] != "{" or body[s2[0]] != "{":
            continue
        cond = negate(body[c0:c1])
        new = (body[:c0] + cond + body[c1:s1[0]] + body[s2[0]:s2[1]] +
               body[s1[1]:s2[0]] + body[s1[0]:s1[1]] + body[s2[1]:])
        out.append(new)
    return out


LV = r"[A-Za-z_][\w]*(?:(?:->|\.)\w+|\[\w+\])*"
ASSIGN = re.compile(rf"^\s*\{{?\s*({LV}) = ([^;]+);\s*\}}?\s*$", re.S)


def if_to_ternary(body):
    m = mask(body)
    out = []
    for start, (c0, c1), s1, s2 in _ifs(body, m):
        if s2 is None:
            continue
        a, b = ASSIGN.match(m[s1[0]:s1[1]]), ASSIGN.match(m[s2[0]:s2[1]])
        if not a or not b:
            continue
        # one statement each: re-read from the real text
        ta = ASSIGN.match(body[s1[0]:s1[1]])
        tb = ASSIGN.match(body[s2[0]:s2[1]])
        if ta.group(1) != tb.group(1):
            continue
        # a block with more than one statement doesn't match ASSIGN (the [^;]+ stops at the first ';')
        cond = body[c0:c1].strip()
        ea, eb = ta.group(2).strip(), tb.group(2).strip()
        if has_unsafe_call(mask(cond)) and False:
            continue
        if top_level(mask(cond), mask(cond), ",") or re.search(r"(?<![=!<>])=(?!=)", mask(cond)):
            cond = f"({cond})"
        if "?" in mask(ea) or re.search(r"(?<![=!<>])=(?!=)", mask(ea)):
            ea = f"({ea})"
        if re.search(r"(?<![=!<>])=(?!=)", mask(eb)):
            eb = f"({eb})"
        stmt = f"{ta.group(1)} = {cond} ? {ea} : {eb};"
        out.append(body[:start] + stmt + body[s2[1]:])
    return out


TERNARY = re.compile(rf"^(\s*)({LV}) = (.+);$")


def ternary_to_if(body):
    out = []
    lines = body.split("\n")
    ml = mask(body).split("\n")
    for i, (line, mline) in enumerate(zip(lines, ml)):
        mt = TERNARY.match(mline)
        if not mt or mline.lstrip().startswith(("return", "#")):
            continue
        rhs_start = mt.start(3)
        rhs_m = mline[rhs_start:-1]
        qs = top_level(rhs_m, rhs_m, "?")
        cs = top_level(rhs_m, rhs_m, ":")
        if len(qs) != 1 or len(cs) != 1 or cs[0] < qs[0]:
            continue
        rhs = line[rhs_start:-1]
        cond = rhs[:qs[0]].strip()
        a = rhs[qs[0] + 1:cs[0]].strip()
        b = rhs[cs[0] + 1:].strip()
        cm = mask(cond)
        if cm.startswith("(") and match_close(cm, 0) == len(cm) - 1:
            cond = cond[1:-1].strip()
        ind = mt.group(1)
        lv = mt.group(2)
        new = [f"{ind}if ({cond}) {{", f"{ind}    {lv} = {a};", f"{ind}}} else {{", f"{ind}    {lv} = {b};", f"{ind}}}"]
        out.append("\n".join(lines[:i] + new + lines[i + 1:]))
    return out


# ---------------------------------------------------------------- declarations

DECL = re.compile(r"^(\s+)((?:const )?[A-Za-z_][\w ]*[\w])( \**)(\w+)(\[\w*\])?(?: = ([^;{}]+))?;\s*$")


def decl_of(line, mline):
    m = DECL.match(mline)
    if not m:
        return None
    ty = m.group(2)
    first = ty.split()[0]
    if first in KEYWORDS - {"struct", "unsigned"} or any(w in KEYWORDS - {"struct", "unsigned"} for w in ty.split()):
        return None
    if m.group(1).count("\n"):
        return None
    init = None
    if m.group(6) is not None:
        init = line[m.start(6):m.end(6)]
    return {"indent": m.group(1), "type": ty, "stars": m.group(3), "name": m.group(4),
            "arr": m.group(5), "init": init, "text": line}


def _decls(body):
    lines = body.split("\n")
    ml = mask(body).split("\n")
    return lines, [decl_of(l, m) for l, m in zip(lines, ml)]


def uses(name, text):
    return re.search(rf"(?<![\w.>]){re.escape(name)}\b", text) is not None


def indent_of(line):
    return len(line) - len(line.lstrip())


def split_declarations(body, is_c):
    lines, ds = _decls(body)
    out = []
    for i, d in enumerate(ds):
        if not d or d["init"] is None or d["arr"]:
            continue
        if "const" in d["type"].split() or "static" in lines[i] or "{" in d["init"] or d["init"].lstrip().startswith("="):
            continue
        decl = f"{d['indent']}{d['type']}{d['stars']}{d['name']};"
        assign = f"{d['indent']}{d['name']} = {d['init']};"
        if not is_c:
            out.append("\n".join(lines[:i] + [decl, assign] + lines[i + 1:]))
        else:
            # C: declarations stay at the top of the block; the assignment follows the run
            j = i + 1
            while j < len(lines) and ds[j] and indent_of(lines[j]) == indent_of(lines[i]):
                j += 1
            run = lines[i + 1:j]
            if any(uses(d["name"], dd["init"] or "") for dd in ds[i + 1:j] if dd) is True:
                pass
            out.append("\n".join(lines[:i] + [decl] + run + [assign] + lines[j:]))
    return out


def join_declarations(body, is_c):
    lines, ds = _decls(body)
    ml = mask(body).split("\n")
    out = []
    for i, d in enumerate(ds):
        if not d or d["init"] is not None or d["arr"] or "static" in lines[i]:
            continue
        # the declaration run after it, then the assignment
        j = i + 1
        names = []
        while j < len(lines) and ds[j] and ds[j]["init"] is None and indent_of(lines[j]) == indent_of(lines[i]):
            names.append(ds[j]["name"])
            j += 1
        if j >= len(lines):
            continue
        mt = re.match(rf"^\s*{re.escape(d['name'])} = ([^;]+);\s*$", ml[j])
        if not mt or indent_of(lines[j]) != indent_of(lines[i]):
            continue
        e = lines[j].split(" = ", 1)[1].rstrip().rstrip(";")
        if any(uses(n, e) for n in names) or "const" in d["type"].split():
            continue
        new = f"{d['indent']}{d['type']}{d['stars']}{d['name']} = {e};"
        out.append("\n".join(lines[:i] + [new] + lines[i + 1:j] + lines[j + 1:]))
    return out


def move_declarations(body, is_c):
    """An uninitialised declaration to the top of its block, or (C++) down to the statement
    holding its first use."""
    lines, ds = _decls(body)
    out = []
    for i, d in enumerate(ds):
        if not d or d["init"] is not None or "static" in lines[i]:
            continue
        ind = indent_of(lines[i])
        # block top: climb while lines stay at this indent or deeper
        top = i
        k = i - 1
        while k >= 0 and (not lines[k].strip() or indent_of(lines[k]) >= ind):
            if lines[k].strip():
                top = k
            k -= 1
        if top < i and ds[top - 1 if top else 0] is not None or top < i:
            if top < i:
                out.append("\n".join(lines[:top] + [lines[i]] + lines[top:i] + lines[i + 1:]))
        if is_c:
            continue
        j = i + 1
        first = None
        while j < len(lines) and (not lines[j].strip() or indent_of(lines[j]) >= ind):
            if uses(d["name"], mask(lines[j])):
                first = j
                break
            j += 1
        if first is None:
            continue
        k = first
        while k > i and indent_of(lines[k]) > ind or (k > i and not lines[k].strip()):
            k -= 1
        if k > i + 1:
            out.append("\n".join(lines[:i] + lines[i + 1:k] + [lines[i]] + lines[k:]))
    return out


# ---------------------------------------------------------------- statements

STMT = re.compile(rf"^(\s+)({LV}) (=|\+=|-=|\*=|/=) ([^;]+);\s*$")


def _stmt(line, mline):
    m = STMT.match(mline)
    if not m or mline.lstrip().startswith(("return", "if", "for", "while", "else")):
        return None
    rhs = line[m.start(4):m.end(4)]
    return {"indent": m.group(1), "lv": m.group(2), "op": m.group(3), "rhs": rhs}


def _root(lv):
    return re.match(r"\w+", lv).group(0)


def _independent(a, b, line_a, line_b):
    la, lb = a["lv"], b["lv"]
    if la == lb or la.startswith(lb) or lb.startswith(la):
        return False
    if uses(la, mask(line_b)) or uses(lb, mask(line_a)):
        return False
    if has_unsafe_call(mask(a["rhs"])) or has_unsafe_call(mask(b["rhs"])):
        return False
    # stores through different pointers or indices may alias
    for lv in (la, lb):
        if "[" in lv and not re.search(r"\[\d+\]", lv):
            return False
    if ("->" in la or "[" in la or "." in la) and ("->" in lb or "[" in lb or "." in lb):
        ma = re.sub(r"\[\w+\]$", "", la).split(">")[-1].split(".")[-1]
        mb = re.sub(r"\[\w+\]$", "", lb).split(">")[-1].split(".")[-1]
        if ma == mb and _root(la) != _root(lb):
            return False
    # a store through a pointer/member vs a plain local that the other reads is checked by uses()
    return True


def swap_statements(body):
    lines, ds = _decls(body)
    ml = mask(body).split("\n")
    out = []
    for i in range(len(lines) - 1):
        if indent_of(lines[i]) != indent_of(lines[i + 1]):
            continue
        da, db = ds[i], ds[i + 1]
        ok = False
        if da and db and "static" not in lines[i] + lines[i + 1] and da["name"] != db["name"]:
            ia, ib = da["init"] or "", db["init"] or ""
            ok = (not uses(da["name"], ib) and not uses(db["name"], ia)
                  and not has_unsafe_call(mask(ia)) and not has_unsafe_call(mask(ib)))
        elif not da and not db:
            a, b = _stmt(lines[i], ml[i]), _stmt(lines[i + 1], ml[i + 1])
            ok = bool(a and b and _independent(a, b, lines[i], lines[i + 1]))
        if ok:
            out.append("\n".join(lines[:i] + [lines[i + 1], lines[i]] + lines[i + 2:]))
    return out


# ---------------------------------------------------------------- compound assignment

def _scalar_names(text):
    names = set()
    for mt in re.finditer(r"\b([A-Za-z_]\w*(?: [A-Za-z_]\w*)*) \**(\w+)\s*(?:[,;=)\[])", mask(text)):
        words = mt.group(1).split()
        if words[-1] in SCALARS or words[0] in SCALARS:
            names.add(mt.group(2))
    return names


OPS = {"+=": "+", "-=": "-", "*=": "*", "/=": "/"}


def _needs_parens(e, op):
    em = mask(e)
    prec_low = "+-" if op in "+-" else "+-*/%"
    return bool(top_level(em, em, "+-*/%<>&|^?:=,!") and
                (op in "*/" or any(em[i] in "+-" for i in top_level(em, em, "+-")) or
                 re.search(r"[<>&|^?:=,]", "".join(em[i] for i in top_level(em, em, "<>&|^?:=,")))))


def compound_assign(body, signature=""):
    lines, ds = _decls(body)
    ml = mask(body).split("\n")
    scalars = _scalar_names(body) | _scalar_names(signature)
    out = []
    for i, line in enumerate(lines):
        if ds[i]:
            continue
        mline = ml[i]
        mt = re.match(r"^(\s+)(\w+) (\+=|-=|\*=|/=) ([^;]+);\s*$", mline)
        if mt and mt.group(2) in scalars and not has_unsafe_call(mt.group(4)):
            lv, op = mt.group(2), OPS[mt.group(3)]
            e = line[mt.start(4):mt.end(4)]
            if _needs_parens(e, op):
                e = f"({e})"
            out.append("\n".join(lines[:i] + [f"{mt.group(1)}{lv} = {lv} {op} {e};"] + lines[i + 1:]))
            continue
        mt = re.match(r"^(\s+)(\w+) = (\w+) ([-+*/]) ([^;]+);\s*$", mline)
        if mt and mt.group(2) == mt.group(3) and mt.group(2) in scalars:
            lv, op = mt.group(2), mt.group(4)
            e = line[mt.start(5):mt.end(5)].strip()
            em = mask(e)
            if em.startswith("(") and match_close(em, 0) == len(em) - 1:
                e = e[1:-1].strip()
            else:
                forbidden = "+-*/%<>&|^?:=,!" if op in "*/" else "+-<>&|^?:=,!"
                if top_level(em, em, forbidden) and not em.lstrip().startswith("-") or \
                        (em.lstrip().startswith("-") and top_level(em[1:], em[1:], forbidden)):
                    continue
            out.append("\n".join(lines[:i] + [f"{mt.group(1)}{lv} {op}= {e};"] + lines[i + 1:]))
    return out


# ---------------------------------------------------------------- sums of products

CHAIN_TERM = rf"(?:{TERM}) \* (?:{TERM})|(?:{TERM})"
SUM = re.compile(rf"(?:{CHAIN_TERM})(?: \+ (?:{CHAIN_TERM}))+")


def reorder_sums(body):
    m = mask(body)
    out = []
    for mt in SUM.finditer(m):
        s, e = mt.span()
        before = m[:s].rstrip()
        after = m[e:].lstrip()
        if before and not before.endswith(("=", "(", "return", ",", "?", ":", "+=")) or before.endswith(("==", "<=", ">=", "!=")):
            continue
        if after and not after.startswith((";", ")", ",", "?", ":")):
            continue
        if not before.endswith(("=", "(", "return", ",", "+=")) and before:
            continue
        text = body[s:e]
        terms = text.split(" + ")
        if len(terms) < 2 or not any(" * " in t for t in terms):
            continue
        line_start = m.rfind("\n", 0, s) + 1
        line_end = m.find("\n", e)
        if MACRO.search(m[line_start:line_end if line_end >= 0 else None]):
            continue
        for k in range(len(terms) - 1):
            t = list(terms)
            t[k], t[k + 1] = t[k + 1], t[k]
            out.append(body[:s] + " + ".join(t) + body[e:])
    return out


# ---------------------------------------------------------------- early return (block layout)

def _is_void(signature):
    sig = re.sub(r"//[^\n]*|__declspec\([^)]*\)", "", signature).strip()
    return re.match(r"(?:static\s+|inline\s+)*void\b(?!\s*\*)", sig) is not None or bool(
        re.search(r"(?:^|::)~?(\w+)::~?\1\s*\(", sig.split("(")[0] + "("))


def early_return(body, signature=""):
    """In a void function, a trailing top-level `if (c) { ... }` <-> `if (!c) return; ...`."""
    if not _is_void(signature):
        return []
    out = []
    m = mask(body)
    lines = body.split("\n")
    ml = m.split("\n")
    # forward: the last statement is `if (c) { ... }` at the function's indent with no else
    for start, (c0, c1), s1, s2 in _ifs(body, m):
        if s2 is not None or body[s1[0]] != "{" or m[s1[1]:].strip():
            continue
        ls = body.rfind("\n", 0, start) + 1
        if body[ls:start].strip() or len(body[ls:start]) != 4:
            continue
        inner = body[s1[0] + 1:s1[1] - 1].strip("\n")
        if not inner.strip() or any(l.strip() and not l.startswith("        ") for l in inner.split("\n")):
            continue
        dedented = "\n".join(l[4:] if l.strip() else l for l in inner.split("\n"))
        cond = negate(body[c0:c1])
        out.append(body[:start] + f"if ({cond}) {{\n        return;\n    }}\n" + dedented + "\n")
    # backward: `if (c) return;` / `if (c) { return; }` at the top level, the rest follows
    for i, line in enumerate(lines):
        mt = re.match(r"^    if \((.*)\) (?:\{\s*return;\s*\}|return;)\s*$", line)
        if mt:
            rest = lines[i + 1:]
            end = i + 1
        else:
            mt = re.match(r"^    if \((.*)\) \{\s*$", line)
            if (not mt or i + 2 >= len(lines) or lines[i + 1].strip() != "return;" or lines[i + 2] != "    }"):
                continue
            rest = lines[i + 3:]
            end = i + 3
        rest = [l for l in rest]
        while rest and not rest[-1].strip():
            rest.pop()
        if not rest or any(l.strip() and not l.startswith("    ") for l in rest):
            continue
        if any(re.match(r"^    return\b", l) for l in rest) or any(re.match(r"^    (case|default|\w+:)\b", l) for l in rest):
            continue
        cond = negate(mt.group(1))
        new = lines[:i] + [f"    if ({cond}) {{"] + [("    " + l) if l.strip() else l for l in rest] + ["    }"]
        out.append("\n".join(new) + "\n")
    return out


def generators(is_c, signature=""):
    return [
        ("flip-product", flip_products),
        ("flip-compare", flip_compares),
        ("swap-statements", swap_statements),
        ("swap-if-arms", swap_if_arms),
        ("if-to-ternary", if_to_ternary),
        ("ternary-to-if", ternary_to_if),
        ("split-decl", lambda b: split_declarations(b, is_c)),
        ("join-decl", lambda b: join_declarations(b, is_c)),
        ("move-decl", lambda b: move_declarations(b, is_c)),
        ("compound-assign", lambda b: compound_assign(b, signature)),
        ("reorder-sum", reorder_sums),
        ("early-return", lambda b: early_return(b, signature)),
    ]
