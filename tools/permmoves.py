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


SCALAR_CAST = re.compile(r"\(\s*(?:(?:const|unsigned|signed|struct)\s+)*(?:" + "|".join(sorted(SCALARS)) + r")\s*\**\s*\)")
INDIRECT_CALL = re.compile(r"[)\]]\s*\(|\b\w+\s*<[\w\s,*:]*>\s*\(|\b(?:new|delete)\b")
# ++ / -- or an assignment operator: the text changes something
ASSIGN_OP = re.compile(r"(?<![=!<>])(?:<<|>>|[-+*/%&|^])?=(?!=)")
INCDEC = re.compile(r"\+\+|--")
NOT_MEMBER = r"(?<![\w.])(?<!->)"  # a name that is not a member (after . or ->)


def has_side_effect(mtext):
    """`++`, `--` or an assignment operator anywhere in the masked text."""
    return bool(ASSIGN_OP.search(mtext) or INCDEC.search(mtext))


def has_unsafe_call(s):
    """A call that may have side effects (anything but a cast or a known pure function).
    Calls through a pointer or table, template calls, new and delete count too."""
    for m in CALL.finditer(s):
        if m.group(1) in PURE_CALLS or m.group(1) in KEYWORDS or m.group(1) in SCALARS:
            continue
        return True
    if INDIRECT_CALL.search(SCALAR_CAST.sub(" ", s)):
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


PRODUCT = re.compile(rf"(?<![\w.>\]])({TERM}) \* ({TERM})(?![\w(.\[]|->|\s*(?:\+\+|--))")
NUMBER = re.compile(r"\d+(?:\.\d+)?f?")
COMPARE = re.compile(rf"(?<![\w.>\]])({TERM}) (<=|>=|==|!=|<|>) ({TERM})(?![\w(.\[]|->)")
FLIP = {"<": ">", ">": "<", "<=": ">=", ">=": "<=", "==": "==", "!=": "!="}


def flip_products(body, is_c=True, signature=""):
    """`a * b` -> `b * a`. In C++ both operands must be literals or declared scalar names (an
    overloaded operator* such as VuMtx * VuVec is not commutative)."""
    m = mask(body)
    out = []
    scalars = _scalar_names(body) | _scalar_names(signature)
    for mt in PRODUCT.finditer(m):
        line_start = m.rfind("\n", 0, mt.start()) + 1
        line_end = m.find("\n", mt.end())
        line = m[line_start:line_end if line_end >= 0 else None]
        if line.lstrip().startswith("#") or MACRO.search(line):
            continue
        before = m[:mt.start()].rstrip()
        # inside a chain (x * a * b), after a division, or a cast / unary operator:
        # association or type would change
        if before.endswith(("*", "/", "%", ")", "&", "!", "~", "++", "--")) or re.search(r"\bsizeof$", before):
            continue
        a, b = mt.group(1), mt.group(2)
        if not is_c and not all(NUMBER.fullmatch(x) or x in scalars for x in (a, b)):
            continue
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
    if re.fullmatch(r"!\s*(?:\w+|->|\.|\[\w*\])+", mc):
        return c[1:].strip()
    if re.fullmatch(r"(?:\w+|->|\.|\[\w*\])+", mc):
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


def _decl_types(text):
    """name -> declared type text ('unsigned int', 'struct S *') from declarations and parameters
    in text; a name declared twice with different types maps to None."""
    types = {}
    for mt in re.finditer(r"\b([A-Za-z_]\w*(?: [A-Za-z_]\w*)*)( \**)(\w+)\s*(?=[,;=)\[])", mask(text)):
        words = mt.group(1).split()
        if words[0] in KEYWORDS - {"struct", "union", "enum", "static", "register", "class"}:
            continue
        ty = " ".join(words) + mt.group(2).rstrip()
        name = mt.group(3)
        types[name] = ty if types.get(name, ty) == ty else None
    return types


def _scalar_type(ty):
    """The declared type is a scalar, or a pointer."""
    if not ty:
        return False
    if ty.endswith("*"):
        return True
    return all(w in SCALARS or w in ("const", "unsigned", "signed") for w in ty.split())


def _literal_kind(e):
    """'int' / 'float' for a plain numeric literal, else None."""
    if re.fullmatch(r"-?\d+", e):
        return "int"
    if re.fullmatch(r"-?\d+\.\d*f|-?\d+f", e):
        return "float"
    return None


def _same_form(ea, eb, types):
    """Both arms are literals of one kind or names of one declared scalar type (so the
    conditional's common type is the arms' own type)."""
    ka, kb = _literal_kind(ea), _literal_kind(eb)
    if ka or kb:
        return ka is not None and ka == kb
    if not (re.fullmatch(r"[A-Za-z_]\w*", ea) and re.fullmatch(r"[A-Za-z_]\w*", eb)):
        return False
    ta, tb = types.get(ea), types.get(eb)
    return bool(ta) and ta == tb and _scalar_type(ta)


LV = r"[A-Za-z_][\w]*(?:(?:->|\.)\w+|\[\w+\])*"
ASSIGN = re.compile(rf"^\s*\{{?\s*({LV}) = ([^;]+);\s*\}}?\s*$", re.S)


def if_to_ternary(body, signature=""):
    m = mask(body)
    out = []
    types = _decl_types(body + "\n" + signature)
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
        mcond = mask(cond)
        if has_unsafe_call(mcond) or has_side_effect(mcond):
            continue
        if top_level(mcond, mcond, ",") or top_level(mcond, mcond, "?"):
            cond = f"({cond})"
        if top_level(mask(ea), mask(ea), ",") or top_level(mask(eb), mask(eb), ","):
            continue
        if not _same_form(ea, eb, types):
            continue  # the conditional converts both arms to a common type; two stores do not
        if "?" in mask(ea):
            ea = f"({ea})"
        stmt = f"{ta.group(1)} = {cond} ? {ea} : {eb};"
        out.append(body[:start] + stmt + body[s2[1]:])
    return out


TERNARY = re.compile(rf"^(\s*)({LV}) = (.+);$")


def ternary_to_if(body, signature=""):
    out = []
    types = _decl_types(body + "\n" + signature)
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
        if has_side_effect(cm) or top_level(rhs_m, rhs_m, ",") or has_side_effect(mask(a)) or has_side_effect(mask(b)):
            continue
        if (has_unsafe_call(cm) or has_side_effect(cm)) and not re.fullmatch(r"[A-Za-z_]\w*", mt.group(2)):
            continue
        if not _same_form(a, b, types):
            continue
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
    return re.search(rf"{NOT_MEMBER}{re.escape(name)}\b", text) is not None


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
            # the assignment moves past the whole run: no later declaration may have an
            # initialiser (it could read the name, or share a side effect with this one)
            if any(dd["init"] is not None for dd in ds[i + 1:j] if dd):
                continue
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
            # a use of the name between the block top and here is of an outer variable
            if top < i and not any(uses(d["name"], mask(l)) for l in lines[top:i]):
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


def _accesses(root, text):
    """How text uses root, one entry per use: the first member after it ('x' for root->x or
    root.x), '[' for root[...], or '' for a bare use (a copy, a call argument, *root)."""
    out = []
    for m in re.finditer(rf"{NOT_MEMBER}{re.escape(root)}\b(\s*(?:\.|->)\s*(\w+)|\s*\[)?", text):
        out.append("" if m.group(1) is None else (m.group(2) or "["))
    return out


def _last_member(lv):
    m = re.search(r"(?:\.|->)(\w+)(?:\[\w+\])*$", lv)
    return m.group(1) if m else None


def _store_conflicts(lv, other):
    """True when a store to lv may change what the statement other reads or writes.
    A member of a local (dptr.u8) may share storage with any other member (a union), so any use
    of the same local conflicts; through a pointer (p->a.x), a use of p conflicts unless it goes to
    another first member; and a store through memory may alias the same member read through
    another pointer (p->x against q->x)."""
    root = _root(lv)
    rest = lv[len(root):]
    acc = _accesses(root, other)
    if acc:
        if not rest or rest.startswith(".") or rest.startswith("["):
            return True
        first = _accesses(root, lv)[0]
        if any(x in ("", "[", first) for x in acc):
            return True
    if "->" in lv or "[" in lv:
        last = _last_member(lv)
        if last and re.search(rf"(?:\.|->)\s*{re.escape(last)}\b", other):
            return True
    return False


def _prev_line_ok(ml, i):
    """The nearest non-blank line above line i ends a statement or opens/closes a block (or is
    a case label): line i is not the body of a brace-less if/else/for/while above it."""
    k = i - 1
    while k >= 0 and not ml[k].strip():
        k -= 1
    if k < 0:
        return True
    t = ml[k].rstrip()
    return t[-1] in ";{}" or re.match(r"\s*(?:case\b.*|default\s*):$", t) is not None


STRUCT_OK = re.compile(r"\bstruct\b")


def _locals_of(body, signature):
    """Names declared in the body or the signature, and the names whose address is taken."""
    mb = mask(body)
    names = set(_decl_types(body + "\n" + signature))
    addr = set(re.findall(r"(?<!&)&\s*([A-Za-z_]\w*)", mb))
    return names, addr


def _mem_accesses(text, locs, addr):
    """(root, first) for each way the masked text reads memory that a store through a pointer
    could change: root->first, root[...] ('['), *anything or an unparsed -> ('?'), and a bare
    name that is not a plain local ('?'). Plain locals (address not taken) are not memory."""
    out = []
    arrows = 0
    for mt in re.finditer(rf"{NOT_MEMBER}(\w+)\s*->\s*(\w+)", text):
        out.append((mt.group(1), mt.group(2)))
    arrows = len(re.findall(r"->", text))
    if arrows > len(out):
        out.append(("?", None))
    for mt in re.finditer(rf"{NOT_MEMBER}([A-Za-z_]\w*)\s*\[", text):
        out.append((mt.group(1), "["))
    if re.search(r"(?:^|[=(,+\-*/%<>&|!?:^~\[)])\s*\*", text):
        out.append(("?", None))
    for mt in re.finditer(rf"{NOT_MEMBER}([A-Za-z_]\w*)\b(?!\s*(?:->|\[|\())", text):
        n = mt.group(1)
        if n in KEYWORDS or n in SCALARS or n in ("this", "NULL"):
            continue
        if n not in locs or n in addr:
            out.append(("?", None))
    return out


def _stmt_memory(st, line, locs, addr):
    """(write, reads): write is (root, first) when the statement stores through memory or to a
    name that is not a plain local, else None; reads lists what the right-hand side (and any
    index in the left-hand side) reads."""
    lv = st["lv"]
    root = _root(lv)
    write = None
    if "->" in lv or "[" in lv:
        first = re.match(rf"\w+\s*(?:->|\.)\s*(\w+)", lv)
        write = (root, first.group(1) if first and "->" in lv.split(".")[0] else ("[" if "[" in lv else None))
        if "->" not in lv.split("[")[0]:
            write = (root, "[")
    elif root not in locs or root in addr:
        write = (root, None)
    reads = _mem_accesses(mask(line.split("=", 1)[1]) if "=" in line else "", locs, addr)
    for ix in re.findall(r"\[([^\]]*)\]", lv):
        reads += _mem_accesses(ix, locs, addr)
    return write, reads


def _same_struct_root(wa, ra, wb, rb, types):
    """Both statements touch memory only through one pointer to a struct, and the members one
    writes are not touched by the other."""
    entries = [e for e in ([wa] if wa else []) + ra + ([wb] if wb else []) + rb]
    roots = {r for r, _ in entries}
    if len(roots) != 1 or any(f in (None, "[") for _, f in entries):
        return False
    root = roots.pop()
    if root != "this" and not (types.get(root) and STRUCT_OK.search(types[root]) and types[root].endswith("*")):
        return False
    fa = {f for _, f in ([wa] if wa else []) + ra}
    fb = {f for _, f in ([wb] if wb else []) + rb}
    if wa and wa[1] in fb or wb and wb[1] in fa:
        return False
    return True


def _independent(a, b, line_a, line_b, locs=None, addr=None, types=None):
    la, lb = a["lv"], b["lv"]
    if la == lb or la.startswith(lb) or lb.startswith(la):
        return False
    ma, mb = mask(line_a), mask(line_b)
    # ++ / -- / assignment inside a right-hand side: an extra store (or a changed index)
    if has_side_effect(mask(a["rhs"])) or has_side_effect(mask(b["rhs"])):
        return False
    if uses(la, mb) or uses(lb, ma):
        return False
    if locs is not None:
        wa, ra = _stmt_memory(a, line_a, locs, addr)
        wb, rb = _stmt_memory(b, line_b, locs, addr)
        # a store through memory (or to a name that may be a global/member) never moves
        # across another memory access, except through one struct pointer to different members
        both_bare = bool(wa and wb and wa[1] is None and wb[1] is None)
        if (wa and (rb or (wb and not both_bare))) or (wb and (ra or (wa and not both_bare))):
            if not _same_struct_root(wa, ra, wb, rb, types):
                return False
    # a store must not touch anything the other statement reads or writes (unions, pointers)
    if _store_conflicts(la, mb) or _store_conflicts(lb, ma):
        return False
    if has_unsafe_call(mask(a["rhs"])) or has_unsafe_call(mask(b["rhs"])):
        return False
    # stores through different pointers or indices may alias
    for lv in (la, lb):
        if "[" in lv and not re.search(r"\[\d+\]", lv):
            return False
    if ("->" in la or "[" in la or "." in la) and ("->" in lb or "[" in lb or "." in lb):
        mla = re.sub(r"\[\w+\]$", "", la).split(">")[-1].split(".")[-1]
        mlb = re.sub(r"\[\w+\]$", "", lb).split(">")[-1].split(".")[-1]
        if mla == mlb and _root(la) != _root(lb):
            return False
    return True


def swap_statements(body, signature=""):
    lines, ds = _decls(body)
    ml = mask(body).split("\n")
    locs, addr = _locals_of(body, signature)
    types = _decl_types(body + "\n" + signature)
    out = []
    for i in range(len(lines) - 1):
        if indent_of(lines[i]) != indent_of(lines[i + 1]):
            continue
        da, db = ds[i], ds[i + 1]
        ok = False
        if da and db and "static" not in lines[i] + lines[i + 1] and da["name"] != db["name"]:
            ia, ib = da["init"] or "", db["init"] or ""
            ok = (not uses(da["name"], ib) and not uses(db["name"], ia)
                  and not has_unsafe_call(mask(ia)) and not has_unsafe_call(mask(ib))
                  and not has_side_effect(mask(ia)) and not has_side_effect(mask(ib)))
        elif not da and not db:
            a, b = _stmt(lines[i], ml[i]), _stmt(lines[i + 1], ml[i + 1])
            ok = bool(a and b and _prev_line_ok(ml, i)
                      and _independent(a, b, lines[i], lines[i + 1], locs, addr, types))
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
        # only the first two terms: (a + b) + c == (b + a) + c exactly; any other exchange
        # changes the association, and float rounding with it
        t = list(terms)
        t[0], t[1] = t[1], t[0]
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
        if not _stmt_prev_ok(m, start):
            continue  # the `if` is the body of a brace-less if/else/loop above it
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
        if not _stmt_prev_ok(m, sum(len(x) + 1 for x in lines[:i])):
            continue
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


# ---------------------------------------------------------------- shared helpers (moves below)

LOOP_OR_LABEL = re.compile(r"\b(?:for|while|do|goto)\b|^\s*(?:case\b|default\s*:|\w+\s*:(?!:))")
BARE = re.compile(r"(?:[A-Za-z_]\w*\s+)*[A-Za-z_]\w*")
READ_EXPR = re.compile(r"[A-Za-z_]\w*(?:(?:->|\.)\w+|\[\w+\])+")
# types a cached local may have without a narrowing conversion against the field read
CACHE_TYPES = {"int", "float", "double", "unsigned", "signed", "long", "u32", "s32", "f32", "f64",
               "uint", "UINT", "DWORD", "size_t", "float32", "u64", "s64"}


def stores_memory(mtext, locals_=None):
    """True when the masked text may store to anything but a bare local name (a member,
    an element, a dereference, ++/-- on one of those). With locals_ (the declared names), a
    bare name that is not declared there is a store too (a global or member may alias)."""
    for mt in ASSIGN_OP.finditer(mtext):
        lhs = re.split(r"[;{}(,]", mtext[:mt.start()])[-1].strip()
        if not BARE.fullmatch(lhs) or (locals_ is not None and lhs not in locals_):
            return True
    for mt in INCDEC.finditer(mtext):
        pre = mtext[:mt.start()].rstrip()
        post = mtext[mt.end():].lstrip()
        if pre and (pre[-1].isalnum() or pre[-1] in "_)]"):  # postfix: the operand is before
            mp = re.search(r"([A-Za-z_]\w*)$", pre)
            if not mp:
                return True  # (*q)++, a[i]++
            before = pre[:mp.start()].rstrip()
            name = mp.group(1)
        else:  # prefix: the operand follows
            mp = re.match(r"([A-Za-z_]\w*)(?!\s*(?:\.|->|\[|\())", post)
            if not mp:
                return True  # ++*p, ++(*q), ++p->x
            before, name = "", mp.group(1)
        if before.endswith(("*", ".", ">")) or (locals_ is not None and name not in locals_):
            return True
    return False


def assigns_to(mtext, names):
    for n in names:
        if re.search(rf"{NOT_MEMBER}{re.escape(n)}\s*(?:<<|>>|[-+*/%&|^])?=(?!=)|"
                     rf"(?:\+\+|--)\s*{re.escape(n)}\b|{NOT_MEMBER}{re.escape(n)}\s*(?:\+\+|--)|"
                     rf"&\s*{re.escape(n)}\b", mtext):
            return True
    return False


def _region_end(lines, i):
    """Index (exclusive) where the block holding line i ends: the first non-blank line
    indented less, or a case label."""
    ind = indent_of(lines[i])
    j = i + 1
    while j < len(lines):
        if lines[j].strip() and (indent_of(lines[j]) < ind or re.match(r"\s*(?:case\b|default\s*:)", lines[j])):
            break
        j += 1
    return j


def _idents(expr):
    return {x for x in re.findall(r"(?<![\w.>])[A-Za-z_]\w*", mask(expr))} - KEYWORDS - SCALARS


def _cache_type_ok(d):
    if "static" in d["text"] or d["arr"]:
        return False
    if d["stars"].strip():
        return True
    return all(w in CACHE_TYPES or w == "const" for w in d["type"].split())


def _is_atomic(e):
    em = mask(e.strip())
    return re.fullmatch(TERM, em) is not None or (em.startswith("(") and match_close(em, 0) == len(em) - 1)


# ---------------------------------------------------------------- cached read <-> re-read

def cache_reads(body, signature=""):
    """`T v = p->a->b;` (or `v = p->a;`) then later reads of the same `p->a->b` in the same
    straight-line run use `v` instead (all of them, or one). Nothing between may store to
    memory, call, assign v or a name in the expression, or loop/jump back."""
    lines, ds = _decls(body)
    ml = mask(body).split("\n")
    names_declared = {d["name"]: d for d in ds if d}
    locs = set(_decl_types(body + "\n" + signature))
    out = []
    for i, line in enumerate(lines):
        d = ds[i]
        if d:
            v, init, d_ = d["name"], d["init"], d
        else:
            mt = re.match(r"^\s+([A-Za-z_]\w*) = ([^;=]+);\s*$", ml[i])
            if not mt or mt.group(1) not in names_declared:
                continue
            v, init, d_ = mt.group(1), line[mt.start(2):mt.end(2)], names_declared[mt.group(1)]
        if init is None or not READ_EXPR.fullmatch(init.strip()) or not _cache_type_ok(d_):
            continue
        expr = init.strip()
        names = _idents(expr) | {v}
        pat = re.compile(rf"(?<![\w.>&]){re.escape(expr)}(?![\w])")
        end = _region_end(lines, i)
        occ = []  # (line index, start, end) in the masked line
        for k in range(i + 1, end):
            m = ml[k]
            if LOOP_OR_LABEL.search(m) or has_unsafe_call(m) or assigns_to(m, names):
                break
            for mt in pat.finditer(m):
                nxt = re.sub(r"^[\s)]+", "", m[mt.end():])  # past closing parentheses
                pre = re.sub(r"[\s(]+$", "", m[:mt.start()])  # past opening parentheses
                if re.match(r"(?:<<|>>|[-+*/%&|^])?=(?!=)|\+\+|--", nxt) or pre.endswith(("++", "--", "sizeof", "&")):
                    continue
                occ.append((k, mt.start(), mt.end()))
            if stores_memory(m, locs):
                break
        if not occ:
            continue

        def apply(sel):
            nl = list(lines)
            for k in sorted({o[0] for o in sel}):
                row = sorted([o for o in sel if o[0] == k], key=lambda o: -o[1])
                t = nl[k]
                for _, a, b in row:
                    t = t[:a] + v + t[b:]
                nl[k] = t
            return "\n".join(nl)
        out.append(apply(occ))
        if len(occ) > 1:
            out += [apply([o]) for o in occ]
    return out


def inline_locals(body, signature=""):
    """The reverse: `T v = <read>;` used later in the same straight-line run -> the read
    itself in place of v (the declaration dropped when all uses are replaced)."""
    lines, ds = _decls(body)
    ml = mask(body).split("\n")
    mbody = "\n".join(ml)
    locs = set(_decl_types(body + "\n" + signature))
    out = []
    for i, d in enumerate(ds):
        if not d or d["init"] is None or not _cache_type_ok(d) or not _is_atomic(d["init"]):
            continue
        v, expr = d["name"], d["init"].strip()
        if sum(1 for dd in ds if dd and dd["name"] == v) != 1 or assigns_to("\n".join(x for k, x in enumerate(ml) if k != i), {v}):
            continue
        if has_unsafe_call(mask(expr)) or has_side_effect(mask(expr)):
            continue
        names = _idents(expr)
        end = _region_end(lines, i)
        uses_at = [k for k in range(len(lines)) if k != i and uses(v, ml[k])]
        if not uses_at or min(uses_at) < i or max(uses_at) >= end:
            continue
        ok = True
        for k in range(i + 1, max(uses_at) + 1):
            m = ml[k]
            if LOOP_OR_LABEL.search(m) or has_unsafe_call(m) or assigns_to(m, names) or (stores_memory(m, locs) and k != max(uses_at)):
                ok = False
                break
        if not ok or stores_memory(ml[max(uses_at)]) and False:
            continue
        use = re.compile(rf"(?<![\w.>]){re.escape(v)}\b")
        rep = expr if re.fullmatch(TERM, mask(expr)) else f"({expr})"

        def sub(k, only=None):
            m = ml[k]
            t = lines[k]
            spans = [mt.span() for mt in use.finditer(m)]
            if only is not None:
                spans = [spans[only]]
            for a, b in reversed(spans):
                t = t[:a] + rep + t[b:]
            return t
        nl = list(lines)
        for k in uses_at:
            nl[k] = sub(k)
        del nl[i]
        out.append("\n".join(nl))
        spans_all = [(k, n) for k in uses_at for n in range(len(use.findall(ml[k])))]
        if len(spans_all) > 1:
            for k, n in spans_all:
                nl = list(lines)
                nl[k] = sub(k, n)
                out.append("\n".join(nl))
    return out


# ---------------------------------------------------------------- continue <-> nesting

def _loops(m):
    """(for/while keyword start, body open brace, body close brace) of braced for/while loops
    (a `do { } while (c);` tail is skipped)."""
    for mt in re.finditer(r"\b(?:for|while)\s*\(", m):
        po = mt.end() - 1
        pc = match_close(m, po)
        if pc < 0:
            continue
        rest = m[pc + 1:].lstrip()
        if not rest.startswith("{"):
            continue
        bo = pc + 1 + (len(m[pc + 1:]) - len(rest))
        bc = match_close(m, bo)
        if bc < 0:
            continue
        yield mt.start(), po, pc, bo, bc


def _depth_between(m, a, b):
    d = 0
    for c in m[a:b]:
        d += (c == "{") - (c == "}")
    return d


def _has_decl(lines, ml):
    return any(decl_of(l, x) for l, x in zip(lines, ml))


def continue_nesting(body):
    """At a loop body's end `if (c) { A }` <-> `if (!c) { continue; } A`."""
    m = mask(body)
    out = []
    for kw, po, pc, bo, bc in _loops(m):
        # forward
        for start, (c0, c1), s1, s2 in _ifs(body, m):
            if s2 is not None or body[s1[0]] != "{" or not (bo < start and s1[1] <= bc):
                continue
            if m[s1[1]:bc].strip() or _depth_between(m, bo + 1, start) != 0 or not _stmt_prev_ok(m, start):
                continue
            ls = body.rfind("\n", 0, start) + 1
            if body[ls:start].strip():
                continue
            ind = len(body[ls:start])
            inner = body[s1[0] + 1:s1[1] - 1].strip("\n").rstrip()
            ilines = inner.split("\n")
            if not inner.strip() or any(l.strip() and indent_of(l) < ind + 4 for l in ilines):
                continue
            if _has_decl(ilines, mask(inner).split("\n")):
                continue
            ded = "\n".join(l[4:] if l.strip() else l for l in ilines)
            pad = " " * ind
            cond = negate(body[c0:c1])
            out.append(body[:start] + f"if ({cond}) {{\n{pad}    continue;\n{pad}}}\n" + ded + "\n" + body[s1[1]:].lstrip(" ").lstrip("\n") if False else
                       body[:start] + f"if ({cond}) {{\n{pad}    continue;\n{pad}}}\n{ded}" + body[s1[1]:])
        # backward: `if (c) continue;` at the body's top level, the rest of the body nested
        lines = body[bo + 1:bc].split("\n")
        base = body.count("\n", 0, bo + 1)
        ml = m[bo + 1:bc].split("\n")
        for i, line in enumerate(lines):
            if not _stmt_prev_ok(m, bo + 1 + sum(len(x) + 1 for x in lines[:i])):
                continue
            mt = re.match(r"^(\s+)if \((.*)\) (?:\{\s*continue;\s*\}|continue;)\s*$", line)
            if mt:
                rest = lines[i + 1:]
                skip = i + 1
            else:
                mt = re.match(r"^(\s+)if \((.*)\) \{\s*$", line)
                if not mt or i + 2 >= len(lines) or lines[i + 1].strip() != "continue;" or lines[i + 2].strip() != "}":
                    continue
                rest = lines[i + 3:]
                skip = i + 3
            ind = len(mt.group(1))
            if _depth_between(m, bo + 1, bo + 1 + sum(len(x) + 1 for x in lines[:i])) != 0:
                continue
            tail = rest[:-1] if rest and not rest[-1].strip() else rest  # last line is the one before the '}'
            while tail and not tail[-1].strip():
                tail.pop()
            if not tail or any(l.strip() and indent_of(l) != ind and indent_of(l) < ind for l in tail):
                continue
            if _has_decl(tail, mask("\n".join(tail)).split("\n")) or any(re.match(r"^\s*(?:case\b|default\b)", l) for l in tail):
                continue
            cond = negate(mt.group(2))
            new = lines[:i] + [f"{mt.group(1)}if ({cond}) {{"] + [("    " + l) if l.strip() else l for l in tail] + [f"{mt.group(1)}}}"]
            new += rest[len(tail):]
            out.append(body[:bo + 1] + "\n".join(new) + body[bc:])
    return out


def _simple_value(e):
    em = mask(e.strip())
    return bool(em) and not has_unsafe_call(em) and "=" not in em.replace("==", "")


def early_return_value(body, signature=""):
    """Non-void functions: `if (c) { A } return X;` <-> `if (!c) { return X; } A return X;`
    with X a plain value (no calls or assignments)."""
    if _is_void(signature):
        return []
    out = []
    m = mask(body)
    lines = body.split("\n")
    # forward: the tail is `if (c) { A }` + `return X;`
    for start, (c0, c1), s1, s2 in _ifs(body, m):
        if s2 is not None or body[s1[0]] != "{" or not _stmt_prev_ok(m, start):
            continue
        mt = re.fullmatch(r"\s*return\s+([^;]+);\s*", m[s1[1]:])
        if not mt or not _simple_value(body[s1[1] + mt.start(1):s1[1] + mt.end(1)]):
            continue
        ls = body.rfind("\n", 0, start) + 1
        if len(body[ls:start]) != 4 or body[ls:start].strip():
            continue
        inner = body[s1[0] + 1:s1[1] - 1].strip("\n").rstrip()
        ilines = inner.split("\n")
        if not inner.strip() or any(l.strip() and indent_of(l) < 8 for l in ilines):
            continue
        if _has_decl(ilines, mask(inner).split("\n")) or re.search(r"\breturn\b", mask(inner)):
            continue
        x = body[s1[1] + mt.start(1):s1[1] + mt.end(1)].strip()
        ded = "\n".join(l[4:] if l.strip() else l for l in ilines)
        cond = negate(body[c0:c1])
        out.append(body[:start] + f"if ({cond}) {{\n        return {x};\n    }}\n{ded}\n    return {x};\n")
    # backward: `if (c) return X;` at the top level, the rest ends with the same `return X;`
    ml = m.split("\n")
    for i, line in enumerate(lines):
        if not _stmt_prev_ok(m, sum(len(x) + 1 for x in lines[:i])):
            continue
        mt = re.match(r"^    if \((.*)\) (?:\{\s*return ([^;]+);\s*\}|return ([^;]+);)\s*$", line)
        if mt:
            x = (mt.group(2) or mt.group(3)).strip()
            rest, skip = lines[i + 1:], i + 1
        else:
            mt = re.match(r"^    if \((.*)\) \{\s*$", line)
            if not mt or i + 2 >= len(lines) or lines[i + 2] != "    }":
                continue
            r = re.fullmatch(r"\s+return ([^;]+);", lines[i + 1])
            if not r:
                continue
            x, rest = r.group(1).strip(), lines[i + 3:]
        if not _simple_value(x):
            continue
        rest = list(rest)
        while rest and not rest[-1].strip():
            rest.pop()
        if len(rest) < 2 or rest[-1] != f"    return {x};" or any(l.strip() and not l.startswith("    ") for l in rest):
            continue
        core = rest[:-1]
        if any(re.match(r"^    (case|default|\w+:)\b", l) for l in core) or _has_decl(core, mask("\n".join(core)).split("\n")):
            continue
        # only when the tail is the whole remainder
        cond = negate(mt.group(1))
        new = lines[:i] + [f"    if ({cond}) {{"] + [("    " + l) if l.strip() else l for l in core] + ["    }", f"    return {x};"]
        out.append("\n".join(new) + "\n")
    return out


# ---------------------------------------------------------------- loop forms

def _stmt_prev_ok(m, start):
    prev = m[:start].rstrip()
    return prev == "" or prev[-1] in ";{}"


def for_while(body):
    """`for (init; c; step) { B }` <-> `init; while (c) { B step; }` (no `continue` in B)."""
    m = mask(body)
    out = []
    # for -> while
    for mt in re.finditer(r"\bfor\s*\(", m):
        po = mt.end() - 1
        pc = match_close(m, po)
        if pc < 0 or not m[pc + 1:].lstrip().startswith("{") or not _stmt_prev_ok(m, mt.start()):
            continue
        bo = pc + 1 + (len(m[pc + 1:]) - len(m[pc + 1:].lstrip()))
        bc = match_close(m, bo)
        if bc < 0 or re.search(r"\bcontinue\b", m[bo:bc]):
            continue
        parts = m[po + 1:pc].split(";")
        if len(parts) != 3 or any(x in m[po + 1:pc] for x in ("(", "{")) and top_level(m[po + 1:pc], m[po + 1:pc], ";") != [m[po + 1:pc].find(";"), m[po + 1:pc].rfind(";")]:
            continue
        a = len(parts[0]) + po + 1
        b = a + 1 + len(parts[1])
        init, cond, step = body[po + 1:a].strip(), body[a + 1:b].strip(), body[b + 1:pc].strip()
        if not cond or decl_of("    " + init + ";", "    " + mask(init) + ";") or re.match(r"(?:const\s+)?(?:unsigned\s+)?\w+\s+\**\w+\s*=", mask(init)):
            continue
        ls = body.rfind("\n", 0, mt.start()) + 1
        if body[ls:mt.start()].strip():
            continue
        pad = body[ls:mt.start()]
        inner = body[bo + 1:bc].rstrip()
        new = (f"{init};\n{pad}" if init else "") + f"while ({cond}) {{" + inner + (f"\n{pad}    {step};" if step else "") + f"\n{pad}}}"
        out.append(body[:mt.start()] + new + body[bc + 1:])
    # while -> for: `x = e;` directly before, `x++;`-like last statement
    for kw, po, pc, bo, bc in _loops(m):
        if m[kw:kw + 5] != "while" or re.search(r"\bcontinue\b", m[bo:bc]):
            continue
        ls = body.rfind("\n", 0, kw) + 1
        if body[ls:kw].strip() or ls == 0:
            continue
        pls = body.rfind("\n", 0, ls - 1) + 1
        prev = body[pls:ls - 1]
        pm = re.fullmatch(rf"\s*({LV}) = [^;]+;\s*", mask(prev))
        if not pm or indent_of(prev) != indent_of(body[ls:kw] + "x"):
            continue
        lv = pm.group(1)
        inner = body[bo + 1:bc].rstrip()
        last = inner.rsplit("\n", 1)
        if len(last) != 2:
            continue
        sm = re.fullmatch(rf"\s*(?:{re.escape(lv)}\s*(?:\+\+|--|[-+*]=\s*[^;]+)|(?:\+\+|--){re.escape(lv)}|{re.escape(lv)} = {re.escape(lv)} [-+*] [^;]+);", mask(last[1]))
        if not sm:
            continue
        step = last[1].strip().rstrip(";")
        cond = body[po + 1:pc].strip()
        pad = body[ls:kw]
        new = f"{pad}for ({prev.strip().rstrip(';')}; {cond}; {step}) {{{last[0]}\n{pad}}}"
        out.append(body[:pls] + new + body[bc + 1:])
    return out


def while_do(body):
    """`while (c) { B }` <-> `if (c) { do { B } while (c); }`."""
    m = mask(body)
    out = []
    for kw, po, pc, bo, bc in _loops(m):
        if m[kw:kw + 5] != "while":
            continue
        if not _stmt_prev_ok(m, kw):
            continue
        ls = body.rfind("\n", 0, kw) + 1
        if body[ls:kw].strip():
            continue
        pad = body[ls:kw]
        cond = body[po + 1:pc].strip()
        inner = body[bo + 1:bc].strip("\n").rstrip()
        ind = "\n".join(("    " + l) if l.strip() else l for l in inner.split("\n"))
        out.append(body[:kw] + f"if ({cond}) {{\n{pad}    do {{\n{ind}\n{pad}    }} while ({cond});\n{pad}}}" + body[bc + 1:])
    for start, (c0, c1), s1, s2 in _ifs(body, m):
        if s2 is not None or body[s1[0]] != "{":
            continue
        inner = m[s1[0] + 1:s1[1] - 1]
        mt = re.fullmatch(r"\s*do\s*\{", inner[:len(inner) - len(inner.lstrip()) + 0] + inner.lstrip()[:inner.lstrip().find("{") + 1]) if inner.strip().startswith("do") else None
        if not mt:
            continue
        do_at = s1[0] + 1 + len(inner) - len(inner.lstrip())
        bo = body.find("{", do_at)
        bc = match_close(m, bo)
        tail = re.fullmatch(r"\s*while\s*\((.*)\)\s*;\s*", m[bc + 1:s1[1] - 1], re.S)
        if bc < 0 or not tail or body[bc + 1:s1[1] - 1].strip() != f"while ({body[c0:c1].strip()});":
            continue
        ls = body.rfind("\n", 0, start) + 1
        pad = body[ls:start]
        if body[ls:start].strip():
            continue
        blines = body[bo + 1:bc].strip("\n").rstrip().split("\n")
        if any(l.strip() and indent_of(l) < len(pad) + 8 for l in blines):
            continue
        ded = "\n".join(l[4:] if l.strip() else l for l in blines)
        out.append(body[:start] + f"while ({body[c0:c1].strip()}) {{\n{ded}\n{pad}}}" + body[s1[1]:])
    return out


# ---------------------------------------------------------------- chained assignment

def chain_assign(body, signature=""):
    """`a = b = e;` <-> `b = e; a = b;` (b a bare name, a any plain lvalue)."""
    lines, ds = _decls(body)
    ml = mask(body).split("\n")
    out = []
    for i, line in enumerate(lines):
        if ds[i]:
            continue
        mt = re.fullmatch(rf"(\s+)({LV}) = ([A-Za-z_]\w*) = ([^;]+);\s*", ml[i])
        if mt and not mt.group(2).startswith(("return", "else")) and mt.group(2) != mt.group(3) \
                and _prev_line_ok(ml, i) and not uses(mt.group(3), mt.group(2)):
            e = line[mt.start(4):mt.end(4)].strip()
            if not top_level(mask(e), mask(e), ",") and not (
                    not re.fullmatch(r"[A-Za-z_]\w*", mt.group(2)) and (has_unsafe_call(mask(e)) or has_side_effect(mask(e)))):
                ind = mt.group(1)
                out.append("\n".join(lines[:i] + [f"{ind}{mt.group(3)} = {e};", f"{ind}{mt.group(2)} = {mt.group(3)};"] + lines[i + 1:]))
        if i + 1 < len(lines) and not ds[i + 1]:
            a = re.fullmatch(r"(\s+)([A-Za-z_]\w*) = ([^;]+);\s*", ml[i])
            b = re.fullmatch(rf"(\s+)({LV}) = ([A-Za-z_]\w*);\s*", ml[i + 1])
            if a and b and a.group(1) == b.group(1) and a.group(2) == b.group(3) and a.group(2) != b.group(2) \
                    and a.group(2) not in ("return", "else") and not top_level(ml[i][a.start(3):a.end(3)], ml[i][a.start(3):a.end(3)], ",") \
                    and not uses(a.group(2), b.group(2)) and _prev_line_ok(ml, i) \
                    and not (not re.fullmatch(r"[A-Za-z_]\w*", b.group(2)) and (
                        has_unsafe_call(ml[i][a.start(3):a.end(3)]) or has_side_effect(ml[i][a.start(3):a.end(3)]))):
                e = lines[i][a.start(3):a.end(3)].strip()
                out.append("\n".join(lines[:i] + [f"{a.group(1)}{b.group(2)} = {a.group(2)} = {e};"] + lines[i + 2:]))
    return out


# ---------------------------------------------------------------- switch case order

def _case_segments(body, m, sw_open):
    """Split a switch block into segments (labels + statements), as (start, end) offsets at
    line starts, or None when the layout isn't the simple one."""
    close = match_close(m, sw_open)
    if close < 0:
        return None
    inner_start = body.find("\n", sw_open) + 1
    cl = body.rfind("\n", 0, close) + 1
    if body[cl:close].strip() or cl < inner_start:
        return None
    starts, depth = [], 0
    pos = inner_start
    for line_end in [i for i, c in enumerate(m[inner_start:cl], inner_start) if c == "\n"] + [cl - 1]:
        seg_line = m[pos:line_end + 1]
        if depth == 0 and re.match(r"\s*(?:case\b[^:]*:|default\s*:)", seg_line):
            if not starts or not _only_labels(m[starts[-1]:pos]):
                starts.append(pos)
        depth += _depth_between(m, pos, line_end + 1)
        pos = line_end + 1
    if not starts or m[inner_start:starts[0]].strip():
        return None
    return [(a, b) for a, b in zip(starts, starts[1:] + [cl])], inner_start, cl


def _only_labels(text):
    t = re.sub(r"(?:case\b[^:\n]*:|default\s*:)", "", text)
    return not t.strip()


def _terminated(seg):
    """The segment's last top-level statement leaves the switch or the function."""
    t = seg.rstrip()
    mt = re.search(r"(?:^|[;{}:\n])\s*(break|continue|return\b[^;]*|goto\s+\w+)\s*;$", t)
    if not mt or _depth_between(t, 0, mt.start(1)) != 0:
        return False
    # the terminator must start a statement, not be the body of a brace-less `if (y)` above it
    before = t[:mt.start(1)].rstrip()
    return before == "" or before[-1] in ";{}:"


def switch_order(body):
    """Swap two adjacent case blocks that end in break/return (the one before them also
    ending so, or first), or reverse the whole run."""
    m = mask(body)
    out = []
    for mt in re.finditer(r"\bswitch\s*\(", m):
        pc = match_close(m, mt.end() - 1)
        if pc < 0 or not m[pc + 1:].lstrip().startswith("{"):
            continue
        so = pc + 1 + (len(m[pc + 1:]) - len(m[pc + 1:].lstrip()))
        r = _case_segments(body, m, so)
        if not r:
            continue
        segs, i0, cl = r
        texts = [body[a:b] for a, b in segs]
        mtexts = [m[a:b] for a, b in segs]
        if any(not t.endswith("\n") for t in texts) or any(_has_decl(t.split("\n"), mt_.split("\n")) for t, mt_ in zip(texts, mtexts)):
            continue
        term = [_terminated(x) for x in mtexts]
        head = body[:i0]
        tail = body[cl:]

        def build(order):
            return head + "".join(texts[k] for k in order) + tail
        n = len(segs)
        for k in range(n - 1):
            if term[k] and term[k + 1] and (k == 0 or term[k - 1]):
                order = list(range(n))
                order[k], order[k + 1] = order[k + 1], order[k]
                out.append(build(order))
        # reversed run: everything before the last unterminated segment (or all terminated)
        last = n if all(term) else n - 1
        if last >= 2 and all(term[:last]) and (last == n or not term[-1]):
            order = list(range(last))[::-1] + list(range(last, n))
            out.append(build(order))
    return out


# ---------------------------------------------------------------- bracketing of a + chain

def bracket_sums(body):
    """`a + b + c` -> `a + (b + c)` / `a + (b + c) + d` (a run of two or more terms bracketed,
    not the leading run, which is what the parse does anyway), and back."""
    m = mask(body)
    out = []
    for mt in SUM.finditer(m):
        s, e = mt.span()
        before = m[:s].rstrip()
        after = m[e:].lstrip()
        if before and not before.endswith(("=", "(", "return", ",", "+=", "?", ":")) or before.endswith(("==", "<=", ">=", "!=")):
            continue
        if after and not after.startswith((";", ")", ",", "?", ":")):
            continue
        text = body[s:e]
        terms = text.split(" + ")
        n = len(terms)
        if n < 3:
            continue
        for i in range(1, n - 1):
            for j in range(i + 2, n + 1):
                t = terms[:i] + ["(" + " + ".join(terms[i:j]) + ")"] + terms[j:]
                out.append(body[:s] + " + ".join(t) + body[e:])
    # un-bracket: `x + (a + b ...)` where the group is a bare sum
    for mt in re.finditer(rf"\+ \(((?:{CHAIN_TERM})(?: \+ (?:{CHAIN_TERM}))+)\)", m):
        after = m[mt.end():].lstrip()
        if after and not after.startswith((";", ")", ",", "+", "?", ":")):
            continue
        if after.startswith("+") and not after.startswith("+ "):
            continue
        out.append(body[:mt.start()] + "+ " + body[mt.start(1):mt.end(1)] + body[mt.end():])
    return out


def generators(is_c, signature=""):
    return [
        ("flip-product", lambda b: flip_products(b, is_c, signature)),
        ("flip-compare", flip_compares),
        ("swap-statements", lambda b: swap_statements(b, signature)),
        ("swap-if-arms", swap_if_arms),
        ("if-to-ternary", lambda b: if_to_ternary(b, signature)),
        ("ternary-to-if", lambda b: ternary_to_if(b, signature)),
        ("split-decl", lambda b: split_declarations(b, is_c)),
        ("join-decl", lambda b: join_declarations(b, is_c)),
        ("move-decl", lambda b: move_declarations(b, is_c)),
        ("compound-assign", lambda b: compound_assign(b, signature)),
        ("reorder-sum", reorder_sums),
        ("early-return", lambda b: early_return(b, signature)),
        # OFF (audit A6): the local's type may differ from the expression's (int local for a
        # float field, unsigned for signed, a literal's type); the text cannot tell.
        # ("cache-read", cache_reads),
        # ("inline-local", inline_locals),
        ("continue-nesting", continue_nesting),
        ("early-return-value", lambda b: early_return_value(b, signature)),
        ("for-while", for_while),
        ("while-do", while_do),
        ("chain-assign", lambda b: chain_assign(b, signature)),
        ("switch-order", switch_order),
        # OFF (audit A9): every re-bracketing changes float association, and the operand types
        # are not in the text; no case is exact by construction.
        # ("bracket-sum", bracket_sums),
    ]
