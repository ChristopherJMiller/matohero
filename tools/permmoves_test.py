#!/usr/bin/env python3
"""Tests for tools/permmoves.py's statement-swap safety (run: tools/permmoves_test.py)."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import permmoves  # noqa: E402


def swaps(body):
    return permmoves.swap_statements(body)


def pair(a, b):
    """True when swap_statements will swap the two adjacent statements a and b."""
    return bool(swaps(f"\n    {a}\n    {b}\n"))


CASES = [
    # ReadSplineSet (db8a4a38): a union pointer's advance moved above stores through it
    ("dptr.f32[0] = ptr.f32[0];", "dptr.u8 += size;", False),
    ("ptr.u8 += 12;", "dptr.f32[1] = ptr.f32[1];", False),
    ("dptr.f32[0] = ptr.f32[0];", "dptr.f32[2] = ptr.f32[2];", False),  # conservative
    # a pointer advanced against a use of it
    ("p = p + 4;", "x = p->a;", False),
    ("x = p->a;", "p->a = 1;", False),
    ("p->pos.x = 1.0f;", "y = p->pos.y;", False),
    # a store through memory against the same member read through another pointer
    ("p->x = 1.0f;", "y = q->x;", False),
    ("v[2] = 1;", "y = v[1];", False),
    # independent
    ("a = 1;", "b = 2;", True),
    # same root, different first members: swapped only when the root is known to be a struct
    # pointer (see SIG_CASES); a store through memory against a read through another pointer
    # may alias (union, &p->x), so it is refused
    ("p->a = 1;", "p->b = 2;", False),
    ("p->a = x;", "y = q->b;", False),
]

# (a, b, signature, want): swap_statements with a signature that declares the names
SIG_CASES = [
    ("p->a = 1;", "p->b = 2;", "void f(struct S *p)", True),
    ("p->a = 1;", "p->a = 2;", "void f(struct S *p)", False),
    ("p->a = x;", "y = p->b;", "void f(struct S *p, int x, int y)", True),
    ("p->a = x;", "y = p->a;", "void f(struct S *p, int x, int y)", False),
    ("p->a = 1;", "p->b = 2;", "void f(S *p)", False),  # type unknown: could be a union
    ("a = x;", "b = y;", "void f(int x, int y, int a, int b)", True),
]


def gens(is_c=True, sig=""):
    return dict(permmoves.generators(is_c, sig))


def B(*lines):
    return "\n" + "\n".join(("    " + l) if l else l for l in lines) + "\n"


def produced(move, lines, is_c=True, sig=""):
    g = gens(is_c, sig)
    fn = g.get(move) or getattr(permmoves, move, None)
    if fn is None:  # switched off in generators()
        return []
    return fn(B(*lines))


def make_move_cases():
    """(name, check) pairs; check() returns an error string or None."""
    cases = []

    def unsafe(name, move, before, after, is_c=True, sig="", direct=None):
        def chk():
            if direct:
                out = direct(B(*before))
            else:
                out = produced(move, before, is_c, sig)
            return f"produced the unsafe variant {after!r}" if B(*after) in out else None
        cases.append((name, chk))

    def lacks(name, move, before, text, is_c=True, sig="", direct=None):
        def chk():
            out = direct(B(*before)) if direct else produced(move, before, is_c, sig)
            hit = [v for v in out if text in v]
            return f"produced a variant containing {text!r}" if hit else None
        cases.append((name, chk))

    def fires(name, move, before, text, is_c=True, sig=""):
        def chk():
            out = produced(move, before, is_c, sig)
            return None if any(text in v for v in out) else f"no variant contains {text!r} (got {len(out)})"
        cases.append((name, chk))

    sw = "swap-statements"
    # A1
    unsafe("A1 *p++ pair", sw, ["a = *p++;", "b = *p++;"], ["b = *p++;", "a = *p++;"])
    unsafe("A1 i++ then read", sw, ["a = i++;", "b = i;"], ["b = i;", "a = i++;"])
    unsafe("A1 chain assign then read", sw, ["a = b = 0;", "c = b;"], ["c = b;", "a = b = 0;"])
    unsafe("A1 decl path *p++", sw, ["float a = *p++;", "float b = *p++;"], ["float b = *p++;", "float a = *p++;"])
    # A2
    unsafe("A2 union ptr store then read", sw, ["p->u8 = q;", "x = p->f32;"], ["x = p->f32;", "p->u8 = q;"])
    unsafe("A2 union ptr two stores", sw, ["p->i = 1;", "p->f = 2.0f;"], ["p->f = 2.0f;", "p->i = 1;"])
    # A3
    unsafe("A3 &obj->pos alias", sw, ["old = obj->pos;", "pos->x = 0.0f;"], ["pos->x = 0.0f;", "old = obj->pos;"])
    unsafe("A3 *p vs q->x", sw, ["x = *p;", "q->x = 1.0f;"], ["q->x = 1.0f;", "x = *p;"])
    unsafe("A3 v[2] vs *p", sw, ["v[2] = 1;", "y = *p;"], ["y = *p;", "v[2] = 1;"])
    unsafe("A3 a[1] vs b[1]", sw, ["a[1] = 1;", "y = b[1];"], ["y = b[1];", "a[1] = 1;"])
    # A4
    unsafe("A4 member store vs this->", sw, ["m_count = 0;", "n = this->m_count;"], ["n = this->m_count;", "m_count = 0;"], False)
    unsafe("A4 member store vs other->", sw, ["m_count = 0;", "n = other->m_count;"], ["n = other->m_count;", "m_count = 0;"], False)
    unsafe("A4 cache-read past struct copy", "cache_reads", ["float a = p->x;", "v = w;", "b = p->x;"],
           ["float a = p->x;", "v = w;", "b = a;"], direct=permmoves.cache_reads)
    unsafe("A4 inline-local past struct copy", "inline_locals", ["float a = p->x;", "v = w;", "b = a;"],
           ["v = w;", "b = p->x;"], direct=permmoves.inline_locals)
    # A5
    unsafe("A5 cache-read past (*q)++", "cache_reads", ["int n = p->count;", "(*q)++;", "x = p->count;"],
           ["int n = p->count;", "(*q)++;", "x = n;"], direct=permmoves.cache_reads)
    unsafe("A5 cache-read past (p->count)++", "cache_reads", ["int n = p->count;", "(p->count)++;", "x = p->count;"],
           ["int n = p->count;", "(n)++;", "x = n;"], direct=permmoves.cache_reads)
    unsafe("A5 inline-local past (*q)++", "inline_locals", ["int n = p->count;", "(*q)++;", "x = n;"],
           ["(*q)++;", "x = p->count;"], direct=permmoves.inline_locals)
    # A6: the moves are switched off; the unsafe examples must not be produced by generators()
    unsafe("A6 int local for float field", "cache-read", ["int n = p->time;", "x = p->time * 0.5f;"],
           ["int n = p->time;", "x = n * 0.5f;"])
    unsafe("A6 unsigned local for signed field", "cache-read", ["unsigned n = p->count;", "if (p->count < 0) {", "    x = 1;", "}"],
           ["unsigned n = p->count;", "if (n < 0) {", "    x = 1;", "}"])
    unsafe("A6 float local inlined into int", "inline-local", ["int v = f;", "x = v * 2.0f;"], ["x = f * 2.0f;"])
    unsafe("A6 float local inlined as integer literal", "inline-local", ["float two = 2;", "x = n / two;"], ["x = n / 2;"])
    unsafe("A6 float local inlined as double literal", "inline-local", ["float k = 0.1;", "x = y * k;"], ["x = y * 0.1;"])
    unsafe("A6 unsigned inlined as signed", "inline-local", ["unsigned u = i;", "if (u < 5) {", "    x = 1;", "}"],
           ["if (i < 5) {", "    x = 1;", "}"])

    def off(name, move):
        cases.append((name, lambda: None if move not in gens() and move not in gens(False) else f"{move} is still enabled"))
    off("A6 cache-read switched off", "cache-read")
    off("A6 inline-local switched off", "inline-local")
    off("A9 bracket-sum switched off", "bracket-sum")
    # A7
    unsafe("A7 inline a[i++] past read of i", "inline_locals", ["int v = a[i++];", "y = i;", "x = v;"],
           ["y = i;", "x = a[i++];"], direct=permmoves.inline_locals)
    unsafe("A7 inline a[i++] twice", "inline_locals", ["int v = a[i++];", "x = v + v;"],
           ["x = a[i++] + a[i++];"], direct=permmoves.inline_locals)
    # A8
    unsafe("A8 split decl reads uninitialised", "split-decl", ["int a = x;", "int b = a + 1;", "foo(b);"],
           ["int a;", "int b = a + 1;", "a = x;", "foo(b);"])
    unsafe("A8 split decl *p++ pair", "split-decl", ["int a = *p++;", "int b = *p++;", "foo(a, b);"],
           ["int a;", "int b = *p++;", "a = *p++;", "foo(a, b);"])
    unsafe("A8 split decl Pop() pair", "split-decl", ["int a = Pop();", "int b = Pop();", "foo(a, b);"],
           ["int a;", "int b = Pop();", "a = Pop();", "foo(a, b);"])
    # A9
    unsafe("A9 reorder k=1", "reorder-sum", ["r = a + b * c + d;"], ["r = a + d + b * c;"])
    unsafe("A9 bracket", "bracket-sum", ["r = a + b * c + d;"], ["r = a + (b * c + d);"])
    unsafe("A9 un-bracket", "bracket-sum", ["s = a * b + (c + d);"], ["s = a * b + c + d;"])
    unsafe("A9 int+float bracket", "bracket-sum", ["q = i + j + f;"], ["q = i + (j + f);"])
    # A10
    unsafe("A10 b++", "flip-product", ["x = a * b++;"], ["x = b * a++;"])
    unsafe("A10 ++a", "flip-product", ["x = ++a * b;"], ["x = ++b * a;"])
    unsafe("A10 --a", "flip-product", ["x = --a * b;"], ["x = --b * a;"])
    unsafe("A10 VuMtx * VuVec", "flip-product", ["r = m * v;"], ["r = v * m;"], False)
    # B1
    unsafe("B1 chained assign ternary", "ternary-to-if", ["x = y = c ? a : b;"],
           ["if (y = c) {", "    x = a;", "} else {", "    x = b;", "}"])
    unsafe("B1 comma after ternary", "ternary-to-if", ["x = c ? a : b, z = 1;"],
           ["if (c) {", "    x = a;", "} else {", "    x = b, z = 1;", "}"])
    # B2
    lacks("B2 ternary condition", "if-to-ternary", ["if (a ? b : c) { x = 1; } else { x = 2; }"], "x = a ? b : c ? 1 : 2;")
    lacks("B2 comma arm parenthesised", "if-to-ternary", ["if (c) x = a, y = b; else x = d;"], "(a, y = b)")
    # B3
    lacks("B3 if to ternary mixed arm types", "if-to-ternary", ["if (c) { fx = s; } else { fx = u; }"], "fx = c ? s : u;",
          sig="void f(float fx, int s, unsigned u, int c)")
    lacks("B3 ternary to if (types)", "ternary-to-if", ["fx = c ? s : u;"], "fx = s;",
          sig="void f(float fx, int s, unsigned u, int c)")
    lacks("B3 int and float arms", "if-to-ternary", ["if (c) { fx = 1; } else { fx = 2.0f; }"], "? 1 : 2.0f")
    # B4
    unsafe("B4 chain split under brace-less if", "chain-assign", ["if (c)", "    a = b = 0;", "foo();"],
           ["if (c)", "    b = 0;", "    a = b;", "foo();"])
    unsafe("B4 chain join under brace-less if", "chain-assign", ["if (c)", "    a = e;", "    b = a;"],
           ["if (c)", "    b = a = e;"])
    # B5
    cases.append(("B5 conditional break is not a terminator", lambda: None if not produced(
        "switch-order", ["switch (x) {", "case 1:", "    foo();", "    if (y)", "        break;", "case 2:",
                         "    bar();", "    break;", "case 3:", "    baz();", "    break;", "}"])
        else "produced a reordering of a fallthrough case"))
    # B6
    lacks("B6 continue nesting under brace-less if", "continue-nesting",
          ["for (i = 0; i < n; i++) {", "    if (a)", "        if (c) {", "            foo();", "        }", "}"], "continue")
    lacks("B6 early return after else", "early-return", ["if (a)", "    foo();", "else", "if (c) {", "    bar();", "}"], "return", sig="void f()")
    # B7
    lacks("B7 unspaced compare", "swap-if-arms", ["if (a>b) {", "    x = 1;", "} else {", "    y = 2;", "}"], "!a>b")
    lacks("B7 unspaced subtract", "swap-if-arms", ["if (a-b) {", "    x = 1;", "} else {", "    y = 2;", "}"], "!a-b")
    lacks("B7 negated unspaced subtract", "swap-if-arms", ["if (!a-b) {", "    x = 1;", "} else {", "    y = 2;", "}"], "if (a-b)")
    # B8
    lacks("B8 &( ) and sizeof( )", "cache_reads", ["int *v = p->a;", "q = &(p->a);", "n = sizeof(p->a);"], "&(v)", direct=permmoves.cache_reads)
    lacks("B8 sizeof( )", "cache_reads", ["int *v = p->a;", "q = &(p->a);", "n = sizeof(p->a);"], "sizeof(v)", direct=permmoves.cache_reads)
    # B9
    lacks("B9 sizeof a * b", "flip-product", ["x = sizeof a * b;"], "sizeof b * a")
    # C
    unsafe("C fn pointer call vs global", sw, ["a = (*fn)(x);", "b = gCount;"], ["b = gCount;", "a = (*fn)(x);"])
    unsafe("C cache-read past (*fn)(p)", "cache_reads", ["int n = p->count;", "(*fn)(p);", "x = p->count;"],
           ["int n = p->count;", "(*fn)(p);", "x = n;"], direct=permmoves.cache_reads)
    lacks("C if-to-ternary call condition", "if-to-ternary", ["if (Next(&p)) { p->x = 1; } else { p->x = 2; }"], "?")
    lacks("C if-to-ternary ++ condition", "if-to-ternary", ["if (i++) { a[i] = 1; } else { a[i] = 2; }"], "?")
    unsafe("C chain join non-bare lvalue with call", "chain-assign", ["b = Next(&p);", "p->x = b;"], ["p->x = b = Next(&p);"])
    unsafe("C chain split lvalue uses assigned name", "chain-assign", ["p->x = p = q;"], ["p = q;", "p->x = p;"])
    unsafe("C move-decl above use of outer name (C++)", "move-decl", ["y = x;", "int x;", "x = 2;"], ["int x;", "y = x;", "x = 2;"], False)
    unsafe("C move-decl above use of outer name (C)", "move-decl", ["int y = x;", "int x;"], ["int x;", "int y = x;"])
    unsafe("C unspaced > hides a name", sw, ["a = x>y;", "y = 2;"], ["y = 2;", "a = x>y;"])

    def calls():
        for t in ("a = (*fn)(x);", "a = tbl[i](x);", "a = Max<float>(x, y);", "p = new Foo;", "delete p;"):
            if not permmoves.has_unsafe_call(permmoves.mask(t)):
                return f"has_unsafe_call missed {t!r}"
        for t in ("a = (float)(x + y);", "a = sqrtf(x);", "a = x > (y);"):
            if permmoves.has_unsafe_call(permmoves.mask(t)):
                return f"has_unsafe_call refused the safe {t!r}"
        return None
    cases.append(("C calls the scanner must see", calls))

    # positives: the move still fires on a plainly safe input
    fires("pos swap two local scalars", sw, ["int a;", "int b;", "a = x;", "b = y;"], "b = y;\n    a = x;",
          sig="void f(int x, int y)")
    fires("pos flip-product in C", "flip-product", ["x = a * b;"], "x = b * a;")
    fires("pos flip-product in C++ scalars", "flip-product", ["x = a * b;"], "x = b * a;", False, "void f(float a, float b, float x)")
    fires("pos flip-product literal in C++", "flip-product", ["x = 2 * b;"], "x = b * 2;", False, "void f(float b, float x)")
    fires("pos flip-compare", "flip-compare", ["if (a < b) {", "    x = 1;", "}"], "b > a")
    fires("pos swap-if-arms", "swap-if-arms", ["if (c) {", "    x = 1;", "} else {", "    y = 2;", "}"], "if (!c)")
    fires("pos if-to-ternary", "if-to-ternary", ["if (c) { x = 1; } else { x = 2; }"], "x = c ? 1 : 2;")
    fires("pos if-to-ternary same-typed names", "if-to-ternary", ["if (c) { x = s; } else { x = t; }"], "x = c ? s : t;",
          sig="void f(int x, int s, int t, int c)")
    fires("pos ternary-to-if", "ternary-to-if", ["x = c ? 1 : 2;"], "if (c) {")
    fires("pos split-decl C++", "split-decl", ["int a = x;", "foo(a);"], "int a;", False)
    fires("pos split-decl C", "split-decl", ["int a = x;", "int b;", "foo(a);"], "a = x;")
    fires("pos join-decl", "join-decl", ["int a;", "a = x;"], "int a = x;")
    fires("pos move-decl", "move-decl", ["y = 1;", "int a;", "a = 2;"], "int a;\n    y = 1;")
    fires("pos compound-assign", "compound-assign", ["x += y;"], "x = x + y;", True, "void f(float x, float y)")
    fires("pos reorder-sum first two terms", "reorder-sum", ["r = a + b * c + d;"], "r = b * c + a + d;")
    fires("pos early-return", "early-return", ["foo();", "if (c) {", "    bar();", "}"], "if (!c)", True, "void f()")
    fires("pos early-return-value", "early-return-value", ["if (c) {", "    bar();", "}", "return 1;"], "if (!c)", True, "int f()")
    fires("pos continue-nesting", "continue-nesting",
          ["for (i = 0; i < n; i++) {", "    foo();", "    if (c) {", "        bar();", "    }", "}"], "continue;")
    fires("pos for-while", "for-while", ["for (i = 0; i < n; i++) {", "    foo(i);", "}"], "while (i < n) {")
    fires("pos while-do", "while-do", ["while (i < n) {", "    foo(i);", "}"], "do {")
    fires("pos chain-assign split", "chain-assign", ["a = b = 0;"], "b = 0;\n    a = b;")
    fires("pos chain-assign join", "chain-assign", ["b = 0;", "a = b;"], "a = b = 0;")
    fires("pos switch-order", "switch-order",
          ["switch (x) {", "case 1:", "    foo();", "    break;", "case 2:", "    bar();", "    break;", "}"], "case 2:\n        bar();")
    return cases


def run_sig_cases():
    bad = 0
    for a, b, sig, want in SIG_CASES:
        try:
            got = bool(permmoves.swap_statements(f"\n    {a}\n    {b}\n", sig))
        except TypeError:
            got = None
        if got != want:
            bad += 1
            print(f"FAIL: {a!r} / {b!r} with {sig!r}: swapped={got}, want {want}")
    return bad, len(SIG_CASES)


def test_negate_is_linear():
    """negate's operand pattern once nested \\w+ in a repeat: a long name before an operator took
    exponential time (the batch hung on WeaponManager::ProcessBullets)."""
    import time
    t = time.time()
    permmoves.negate("abcdefghijklmnopqrstuvwxyzabcdefghijkl->m_count[i] && b")
    permmoves.negate("!abcdefghijklmnopqrstuvwxyzabcdefghijklmnop.x + 1")
    return time.time() - t < 1.0


def main():
    bad = 0
    nb, ns = run_sig_cases()
    bad += nb
    total = ns
    for name, chk in make_move_cases():
        total += 1
        try:
            err = chk()
        except Exception as e:  # a crash is a failure
            err = f"raised {type(e).__name__}: {e}"
        if err:
            bad += 1
            print(f"FAIL: {name}: {err}")
    for a, b, want in CASES:
        got = pair(a, b)
        if got != want:
            bad += 1
            print(f"FAIL: {a!r} / {b!r}: swapped={got}, want {want}")
    total += len(CASES)
    total += 1
    if not test_negate_is_linear():
        bad += 1
        print("FAIL: negate took over a second on a long name (regex backtracking)")
    print(f"{total - bad}/{total} passed")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
