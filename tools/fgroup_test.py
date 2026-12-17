#!/usr/bin/env python3
"""Selftests for tools/fgroup.py: synthetic instruction streams through fgroup.judge().

  tools/fgroup_test.py        (or tools/fgroup.py --selftest)

No build and no reccmp load is needed. Each case gives the original's and our instructions as
reccmp prints them and states the verdict and the rule that must give it. The GenSplineAlreadyClosed
streams are the ones in build/scratch/fgroup-cases/GenSplineAlreadyClosed.md, inside the function's
real prologue and calls.
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import fgroup  # noqa: E402


def stream(text, base):
    out = []
    for n, ln in enumerate(x.strip() for x in text.replace(";", "\n").splitlines() if x.strip()):
        out.append((base + 4 * n, ln, "t.cpp:%d" % (n + 1)))
    return out


def run(orig, ours, min_ops=2):
    return fgroup.judge(stream(orig, 0x401000), stream(ours, 0x501000), min_ops=min_ops)


def verdicts(r):
    return [("SAME" if p[2] else "DIFFERENT", p.how) for p in r["pairs"]]


# ---- GenSplineAlreadyClosed: A at frame +0x20, B at +0x10 after `sub esp, FRAME; push x3`
def genspline(frame, first, rest, tail, lo=0):
    """first: the difference loaded before `add esp, 0x28` (offsets as after it); rest: the two loaded
    after; tail: the squares and sums; lo: how much higher above esp the two locals sit."""
    def diff(off):
        return "fld dword ptr [esp + %#x]; fsub dword ptr [esp + %#x]" % (off + lo, off + lo + 0x10)
    early = "fld dword ptr [esp + %#x]; fsub dword ptr [esp + %#x]" % (first + lo + 0x28, first + lo + 0x38)
    return f"""
        push ebp; mov ebp, esp; and esp, 0xfffffff0; sub esp, {frame:#x}
        push ebx; mov ebx, dword ptr [ebp + 0xc]; push esi; mov esi, dword ptr [ebp + 8]; push edi
        mov ecx, dword ptr [esi + 8]; mov edx, dword ptr [esi + 4]
        lea eax, [esp + {0x20 + lo:#x}]; push eax; push 0; push ebx; push ecx; push edx
        call GenSplineGetPoint (FUNCTION)
        mov ecx, dword ptr [esi + 8]; mov edx, dword ptr [esi + 4]
        lea eax, [esp + {0x24 + lo:#x}]; push eax; dec edi; push edi; push ebx; push ecx; push edx
        call GenSplineGetPoint (FUNCTION)
        {early}; add esp, 0x28; {diff(rest[0])}; {diff(rest[1])}
        {tail}
        fcomp dword ptr [ClosedPointMaxDistSqr (DATA)]
        fstp st(0); fnstsw ax; fstp st(0); test ah, 0x41; fstp st(0)
        pop edi; pop esi; pop ebx; mov esp, ebp; pop ebp; ret
    """


X, Y, Z = 0x10, 0x14, 0x18
T_ORIG = "fld st(0); fmul st(1); fld st(3); fmul st(4); faddp st(1); fld st(2); fmul st(3); faddp st(1)"
T_BEFORE = "fld st(0); fmul st(1); fld st(2); fmul st(3); faddp st(1); fld st(3); fmul st(4); faddp st(1)"
T_SWAP = "fld st(1); fmul st(2); fld st(3); fmul st(4); faddp st(1); fld st(1); fmul st(2); faddp st(1)"
GS_ORIG = genspline(0x24, X, (Y, Z), T_ORIG)        # (z*z + x*x) + y*y


def t_genspline_before():
    """ours before the sweep, same frame: (z*z + y*y) + x*x"""
    r = run(GS_ORIG, genspline(0x24, X, (Y, Z), T_BEFORE))
    assert verdicts(r) == [("DIFFERENT", "text (offset)")], verdicts(r)


def t_genspline_sweep_fix():
    """the sweep's wrong fix, loads z, y, x: (y*y + z*z) + x*x. Its raw esp offsets differ from the
    original's (the first load is before `add esp`), which left the old tool without a pair."""
    r = run(GS_ORIG, genspline(0x24, Z, (Y, X), T_SWAP))
    assert verdicts(r) == [("DIFFERENT", "text (offset)")], verdicts(r)
    assert not r["unpaired_orig"] and not r["unpaired_ours"]


def t_genspline_kept_fix():
    """the kept fix, loads x, z, y: (z*z + x*x) + y*y"""
    r = run(GS_ORIG, genspline(0x24, X, (Z, Y), T_SWAP))
    assert verdicts(r) == [("SAME", "text (offset)")], verdicts(r)


def t_genspline_moved_frame():
    """all three again with our frame 0x20 larger and the locals 0x10 or 0x18 lower in it: the `lea`
    arguments of the two GenSplineGetPoint calls map A and B, and the verdicts stay."""
    for lo in (0x10, 8):
        r = run(GS_ORIG, genspline(0x44, X, (Z, Y), T_SWAP, lo))
        assert verdicts(r) == [("SAME", "mapped (offset)")], verdicts(r)
        r = run(GS_ORIG, genspline(0x44, Z, (Y, X), T_SWAP, lo))
        assert verdicts(r) == [("DIFFERENT", "mapped (offset)")], verdicts(r)
        r = run(GS_ORIG, genspline(0x44, X, (Y, Z), T_BEFORE, lo))
        assert verdicts(r) == [("DIFFERENT", "mapped (offset)")], verdicts(r)


# ---- small cases
def locals3(frame, a, b, c, body):
    """three scalar locals stored from the arguments (the evidence that maps them), then body"""
    return f"""
        sub esp, {frame:#x}
        mov eax, dword ptr [esp + {frame + 4:#x}]; mov dword ptr [esp + {a:#x}], eax
        mov ecx, dword ptr [esp + {frame + 8:#x}]; mov dword ptr [esp + {b:#x}], ecx
        mov edx, dword ptr [esp + {frame + 0xc:#x}]; mov dword ptr [esp + {c:#x}], edx
        {body}
        add esp, {frame:#x}; ret
    """


def sum3(p, q, r_, dst="dword ptr [esi + 0x10]"):
    return f"fld dword ptr [esp + {p:#x}]; fadd dword ptr [esp + {q:#x}]; fadd dword ptr [esp + {r_:#x}]; fstp {dst}"


def t_frame_only():
    """the same sum over locals that sit elsewhere in our frame: SAME through the mapping"""
    r = run(locals3(0x10, 0, 4, 8, sum3(0, 4, 8)), locals3(0x20, 0x14, 0x10, 0x8, sum3(0x14, 0x10, 0x8)))
    assert verdicts(r) == [("SAME", "mapped")], verdicts(r)


def t_frame_and_regroup():
    """the same locals elsewhere, but ours joins b and c first: DIFFERENT through the mapping. A free
    renaming of the leaves would call these two the same."""
    r = run(locals3(0x10, 0, 4, 8, sum3(0, 4, 8)), locals3(0x20, 0x14, 0x10, 0x8, sum3(0x10, 0x8, 0x14)))
    assert verdicts(r) == [("DIFFERENT", "mapped")], verdicts(r)


def t_operand_swap():
    """a + b computed as b + a, then + c: SAME"""
    r = run(locals3(0x10, 0, 4, 8, sum3(0, 4, 8)), locals3(0x10, 0, 4, 8, sum3(4, 0, 8)))
    assert verdicts(r) == [("SAME", "text")], verdicts(r)


def t_regroup():
    """(a + b) + c against (b + c) + a: DIFFERENT"""
    r = run(locals3(0x10, 0, 4, 8, sum3(0, 4, 8)), locals3(0x10, 0, 4, 8, sum3(4, 8, 0)))
    assert verdicts(r) == [("DIFFERENT", "text")], verdicts(r)


def t_unchanged_stretch():
    """a sum in a stretch both builds share, next to an unrelated difference: SAME, counted"""
    a = locals3(0x10, 0, 4, 8, sum3(0, 4, 8) + "; mov dword ptr [esi + 0x20], 1")
    b = locals3(0x10, 0, 4, 8, sum3(0, 4, 8) + "; mov dword ptr [esi + 0x24], 2")
    r = run(a, b)
    assert verdicts(r) == [("SAME", "unchanged")], verdicts(r)
    assert "unchanged 1;" in fgroup.breakdown(r)
    assert "1 sums paired, 1 SAME, 0 DIFFERENT, 0+0 unpaired" in fgroup.headline("0x0", r)


def t_unknown_slots():
    """the same shape over stack slots that nothing ties together: UNKNOWN, never SAME"""
    a = "sub esp, 0x10; " + sum3(0, 4, 8) + "; add esp, 0x10; ret"
    b = "sub esp, 0x20; " + sum3(0x14, 0x10, 0x8) + "; add esp, 0x20; ret"
    r = run(a, b)
    assert not r["pairs"] and len(r["unpaired_orig"]) == 1 and len(r["unpaired_ours"]) == 1, verdicts(r)
    assert "by shape alone" not in r["unpaired_orig"][0].why  # offsets 0,4,8 against 0xc,8,0
    assert "0+0 SAME" not in fgroup.report("0x0", r) and "UNKNOWN" in fgroup.report("0x0", r)


def t_unknown_pointer():
    """operands through a pointer that a flag picks: the code does not name them, so UNKNOWN"""
    def f(reg):
        return f"""
            mov eax, dword ptr [ecx + 8]; cmp eax, 1; sbb {reg}, {reg}; and {reg}, eax
            fld dword ptr [{reg}]; fadd dword ptr [{reg} + 4]; fadd dword ptr [{reg} + 8]; fstp dword ptr [ecx + 0x10]
            ret
        """
    r = run(f("edx"), f("esi"))
    assert not r["pairs"] and len(r["unpaired_orig"]) == 1, verdicts(r)
    assert "does not determine operand" in r["unpaired_orig"][0].why


def t_register_choice():
    """the same member through another register is the same operand; another member is not"""
    def f(reg, off, order):
        ld = ["fld dword ptr [%s%s]" % (reg, " + %d" % o if o else "") for o in order]
        return f"""
            mov {reg}, dword ptr [ecx + {off:#x}]
            {ld[0]}; {ld[1].replace('fld', 'fadd')}; {ld[2].replace('fld', 'fadd')}; fstp dword ptr [ecx + 0x10]
            ret
        """
    r = run(f("eax", 8, (0, 4, 8)), f("edx", 8, (4, 0, 8)))
    assert verdicts(r) == [("SAME", "mapped")], verdicts(r)
    r = run(f("eax", 8, (0, 4, 8)), f("edx", 8, (4, 8, 0)))
    assert verdicts(r) == [("DIFFERENT", "mapped")], verdicts(r)
    r = run(f("eax", 8, (0, 4, 8)), f("edx", 0xc, (0, 4, 8)))
    assert not r["pairs"], verdicts(r)


def t_sign_is_not_paired():
    """a + b + c never pairs with a - b + c"""
    a = locals3(0x10, 0, 4, 8, sum3(0, 4, 8))
    b = locals3(0x10, 0, 4, 8, sum3(0, 4, 8).replace("fadd dword ptr [esp + 0x4]", "fsub dword ptr [esp + 0x4]"))
    r = run(a, b)
    assert not r["pairs"] and len(r["unpaired_orig"]) == 1, verdicts(r)


def t_reload_of_stored_sum():
    """a sum spilled to a temporary and reloaded is judged as the whole tree on both sides"""
    def f(tmp, first):
        return locals3(0x20, 0, 4, 8, f"""
            fld dword ptr [esp + {first[0]:#x}]; fadd dword ptr [esp + {first[1]:#x}]; fstp dword ptr [esp + {tmp:#x}]
            fld dword ptr [esp + {tmp:#x}]; fadd dword ptr [esp + {first[2]:#x}]; fstp dword ptr [esi + 0x10]""")
    r = run(f(0x10, (0, 4, 8)), f(0x18, (4, 0, 8)))
    assert verdicts(r) == [("SAME", "text")], verdicts(r)
    r = run(f(0x10, (0, 4, 8)), f(0x18, (4, 8, 0)))
    assert verdicts(r) == [("DIFFERENT", "text")], verdicts(r)


# ---- products (--products): FPSPlayer::ProcessMove's AngMomY chain, 0x4957e4-0x495806
def runp(orig, ours):
    return fgroup.judge(stream(orig, 0x401000), stream(ours, 0x501000), products=True)


def chain(*ops, store="dword ptr [esp]"):
    return "fld %s; %s; fstp %s" % (ops[0], "; ".join("fmul " + o for o in ops[1:]), store)


PM = ["dword ptr [0x6059d8]", "dword ptr [esi + 0x1e7c]", "dword ptr [esp + 0x1c]", "dword ptr [ebx]", "dword ptr [esi + 0x1230]"]
PM_BEFORE = [PM[0], PM[2], PM[4], PM[3], PM[1]]   # ((prev * Main) * Scale) * Turn: the regrouped chain


def t_product_before_fix():
    """the AngMomY chain as it compiled before the parentheses: the same factors, regrouped"""
    r = runp(chain(*PM), chain(*PM_BEFORE))
    assert [(v, h) for v, h in verdicts(r)] == [("DIFFERENT", "text")], verdicts(r)


def t_product_after_fix():
    """the chain with the parentheses written out: the original's grouping"""
    r = runp(chain(*PM), chain(*PM))
    assert verdicts(r) == [("SAME", "unchanged")] or verdicts(r) == [("SAME", "text")], verdicts(r)


def t_product_commuted_pair():
    """swapping the two factors of one product is not a regrouping"""
    a = ["dword ptr [esp + 4]", "dword ptr [esp + 8]", "dword ptr [esp + 0xc]"]
    r = runp(chain(*a), chain(a[1], a[0], a[2]))
    assert [v for v, _ in verdicts(r)] == ["SAME"], verdicts(r)


def t_product_two_factors_not_judged():
    """a product of two factors is not a chain: nothing to judge"""
    r = runp(chain("dword ptr [esp + 4]", "dword ptr [esp + 8]"), chain("dword ptr [esp + 8]", "dword ptr [esp + 4]"))
    assert r["pairs"] == [], verdicts(r)


def t_product_not_judged_as_sum():
    """without products=True a product chain is not looked at"""
    a = ["dword ptr [esp + 4]", "dword ptr [esp + 8]", "dword ptr [esp + 0xc]"]
    r = run(chain(*a), chain(a[2], a[1], a[0]))
    assert r["pairs"] == [], verdicts(r)


def t_product_in_sum():
    """a product chain inside a sum is judged on its own (one verdict for the chain, none for the sum)"""
    a = ["dword ptr [esp + 4]", "dword ptr [esp + 8]", "dword ptr [esp + 0xc]"]
    d = "dword ptr [esp + 0x10]"
    o = "fld %s; fmul %s; fmul %s; fadd %s; fstp dword ptr [esp]" % (a[0], a[1], a[2], d)
    n = "fld %s; fmul %s; fmul %s; fadd %s; fstp dword ptr [esp]" % (a[2], a[1], a[0], d)
    r = runp(o, n)
    assert verdicts(r)[0][0] == "DIFFERENT" and len(r["pairs"]) == 1, verdicts(r)


def t_product_in_int_cast():
    """(int)(f * a * b): the product feeds an ftol call, not a store; it is judged only with products=True"""
    a = ["dword ptr [esp + 4]", "dword ptr [esp + 8]", "dword ptr [esp + 0xc]"]
    o = "fld %s; fmul %s; fmul %s; call __ftol2 (FUNCTION)" % tuple(a)
    n = "fld %s; fmul %s; fmul %s; call __ftol2 (FUNCTION)" % (a[2], a[1], a[0])
    assert [v for v, _ in verdicts(runp(o, n))] == ["DIFFERENT"], verdicts(runp(o, n))
    assert run(o, n)["pairs"] == [] and runp(o, o.replace("[esp + 4]", "[esp + 4]"))["pairs"][0][2]


def t_product_through_jump():
    """--products: a value on the x87 stack survives a forward `jmp` to code reached only by that jump (the
    original's `fstp st(0)` / `jmp` joins); the chain after the jump is judged, not left unparsed"""
    a = ["dword ptr [esp + 4]", "dword ptr [esp + 8]", "dword ptr [esp + 0xc]"]
    o = "fld %s; fmul %s; jmp 0x4; nop; fmul %s; fstp dword ptr [esp]" % tuple(a)
    same = "fld %s; fmul %s; nop; nop; fmul %s; fstp dword ptr [esp]" % tuple(a)
    regrouped = "fld %s; fmul %s; nop; nop; fmul %s; fstp dword ptr [esp]" % (a[2], a[1], a[0])
    assert [v for v, _ in verdicts(runp(o, same))] == ["SAME"], verdicts(runp(o, same))
    assert [v for v, _ in verdicts(runp(o, regrouped))] == ["DIFFERENT"], verdicts(runp(o, regrouped))
    assert run(o, same)["pairs"] == []


# ---- rounding (--rounding): a float store and its reload is a rounding point; the stack keeps 53 bits
def runr(orig, ours, **kw):
    return fgroup.judge(stream(orig, 0x401000), stream(ours, 0x501000), rounding=True, **kw)


# ConvexMesh::SupportPoint: three sums, then the translation row added to each
SP_X = "fld dword ptr [esi]; fmul dword ptr [esp + 0x10]; fld dword ptr [esi + 4]; fmul dword ptr [esp + 0x14]; faddp st(1); " \
       "fld dword ptr [esi + 8]; fmul dword ptr [esp + 0x18]; faddp st(1)"


def t_rounding_stored_sum_then_translation():
    """the original rounds the sum to float before adding the translation, the old form adds on the stack"""
    orig = SP_X + "; fstp dword ptr [esp + 0x30]; fld dword ptr [esp + 0x30]; fadd dword ptr [esi + 0x20]; fstp dword ptr [edi]"
    ours = SP_X + "; fadd dword ptr [esi + 0x20]; fstp dword ptr [edi]"
    r = runr(orig, ours)
    assert verdicts(r) == [("SAME", "text")], verdicts(r)
    assert len(r["rounding"]) == 1, r["rounding"]
    p, lo, ln = r["rounding"][0]
    assert [x[0] for x in lo] == ["round32"] and ln == [], (lo, ln)
    assert lo[0][1] == 0x401000 + 4 * 8 and lo[0][2] == 0x401000 + 4 * 9, lo
    rep = fgroup.report("0x401000", r)
    assert "ROUNDING-DIFFERENT" in rep and "orig only: round32" in rep and "1 ROUNDING-DIFFERENT" in rep, rep


def t_rounding_same_points_agree():
    """both sides store and reload at different slots and addresses: the same rounding point"""
    orig = SP_X + "; fstp dword ptr [esp + 0x30]; fld dword ptr [esp + 0x30]; fadd dword ptr [esi + 0x20]; fstp dword ptr [edi]"
    ours = SP_X + "; fstp dword ptr [esp + 0x48]; nop; fld dword ptr [esp + 0x48]; fadd dword ptr [esi + 0x20]; fstp dword ptr [edi]"
    r = runr(orig, ours)
    assert r["rounding"] == [] and all(v == ("SAME", "text") for v in verdicts(r)), (verdicts(r), r["rounding"])


def t_rounding_double_slot_differs_from_float_slot():
    """a qword temporary rounds to double, a dword one to float"""
    orig = SP_X + "; fstp dword ptr [esp + 0x30]; fld dword ptr [esp + 0x30]; fadd dword ptr [esi + 0x20]; fstp dword ptr [edi]"
    ours = SP_X + "; fstp qword ptr [esp + 0x30]; fld qword ptr [esp + 0x30]; fadd dword ptr [esi + 0x20]; fstp dword ptr [edi]"
    r = runr(orig, ours)
    assert len(r["rounding"]) == 1, r["rounding"]
    p, lo, ln = r["rounding"][0]
    assert [x[0] for x in lo] == ["round32"] and [x[0] for x in ln] == ["round64"], (lo, ln)


def t_rounding_final_store_is_not_a_point():
    """a sum stored and reloaded only to be stored again: the final store rounds on both sides"""
    orig = SP_X + "; fstp dword ptr [esp + 0x30]; fld dword ptr [esp + 0x30]; fstp dword ptr [edi]"
    ours = SP_X + "; fstp dword ptr [edi]"
    r = runr(orig, ours)
    assert r["rounding"] == [], r["rounding"]


def t_rounding_constant_and_load_are_exact():
    """a float constant, or a float loaded from memory and spilled, is exact: no rounding node"""
    orig = ("fld1; fstp dword ptr [esp + 0x30]; fld dword ptr [esi]; fadd dword ptr [esi + 4]; fadd dword ptr [esp + 0x30]; "
            "fstp dword ptr [edi]")
    ours = "fld1; fld dword ptr [esi]; fadd dword ptr [esi + 4]; faddp st(1); fstp dword ptr [edi]"
    ours = "fld dword ptr [esi]; fadd dword ptr [esi + 4]; fadd dword ptr [0x600000]; fstp dword ptr [edi]"
    orig = ("fld dword ptr [esi]; fstp dword ptr [esp + 0x30]; fld dword ptr [esi + 4]; fadd dword ptr [esp + 0x30]; "
            "fadd dword ptr [0x600000]; fstp dword ptr [edi]")
    assert runr(orig, ours)["rounding"] == []


def t_rounding_stack_value_is_not_rounded():
    """fst (not fstp) leaves the value on the stack; using the stack copy is not a rounding point"""
    orig = SP_X + "; fst dword ptr [esp + 0x30]; fadd dword ptr [esi + 0x20]; fstp dword ptr [edi]"
    ours = SP_X + "; fadd dword ptr [esi + 0x20]; fstp dword ptr [edi]"
    assert runr(orig, ours)["rounding"] == []


def t_rounding_fist_fild():
    """a value rounded to an integer by fistp and read back by fild is a rounding point"""
    orig = ("fld dword ptr [esi]; fadd dword ptr [esi + 4]; fistp dword ptr [esp + 0x30]; fild dword ptr [esp + 0x30]; "
            "fadd dword ptr [esi + 8]; fadd dword ptr [esi + 12]; fstp dword ptr [edi]")
    r = runr(orig, orig, min_ops=1)
    assert r["rounding"] == [] and [v for v, _ in verdicts(r)] == ["SAME"], (verdicts(r), r["rounding"])
    side = fgroup.judge(stream(orig, 0x401000), stream(orig, 0x501000), rounding=True, min_ops=1)["sides"][0]
    node = fgroup.rtree(side.recs[0].tree)
    assert [n[0] for n in fgroup.rnodes(node)] == ["roundint"] and fgroup.rnodes(node)[0].rl == 0x401000 + 4 * 3, node
    # the same function with the fild reading a slot that no fist wrote: no rounding point
    plain = orig.replace("fistp dword ptr [esp + 0x30]", "fstp st(0)")
    side = fgroup.judge(stream(plain, 0x401000), stream(plain, 0x501000), rounding=True, min_ops=1)["sides"][0]
    assert fgroup.rnodes(fgroup.rtree(side.recs[0].tree)) == []


def t_rounding_off_changes_nothing():
    """without the flag no node appears and no key is added"""
    orig = SP_X + "; fstp dword ptr [esp + 0x30]; fld dword ptr [esp + 0x30]; fadd dword ptr [esi + 0x20]; fstp dword ptr [edi]"
    ours = SP_X + "; fadd dword ptr [esi + 0x20]; fstp dword ptr [edi]"
    r = run(orig, ours)
    assert "rounding" not in r and verdicts(r) == [("SAME", "text")]
    assert "ROUNDING" not in fgroup.report("0x401000", r, True)


def t_rounding_with_products():
    """--products and --rounding together: a stored and reloaded partial product is a point"""
    orig = ("fld dword ptr [esi]; fmul dword ptr [esi + 4]; fstp dword ptr [esp + 0x30]; fld dword ptr [esp + 0x30]; "
            "fmul dword ptr [esi + 8]; fmul dword ptr [esi + 12]; fstp dword ptr [edi]")
    ours = ("fld dword ptr [esi]; fmul dword ptr [esi + 4]; fmul dword ptr [esi + 8]; fmul dword ptr [esi + 12]; "
            "fstp dword ptr [edi]")
    r = runr(orig, ours, products=True)
    assert len(r["rounding"]) == 1, (verdicts(r), r["rounding"])
    r = runr(ours, ours, products=True)
    assert r["rounding"] == []


def t_report_format():
    """the lines tools/permbatch.py and tools/explain.py read"""
    import re
    r = run(locals3(0x10, 0, 4, 8, sum3(0, 4, 8)), locals3(0x10, 0, 4, 8, sum3(4, 8, 0)))
    rep = fgroup.report("0x401000", r, True).splitlines()
    assert re.search(r"(\d+) sums paired, \d+ SAME, \d+ DIFFERENT, (\d+)\+\d+ unpaired", rep[0]), rep[0]
    i = next(n for n, ln in enumerate(rep) if re.match(r"^  (SAME|DIFFERENT) ", ln))
    assert rep[i + 1].startswith("    orig: ") and rep[i + 2].startswith("    ours: "), rep
    for ro, rn, ok, _ in r["pairs"]:
        assert ro[1] and ro[3] and fgroup.render(ro[2]) and ok is False


def main():
    tests = [(n, f) for n, f in sorted(globals().items()) if n.startswith("t_") and callable(f)]
    bad = 0
    for n, f in tests:
        try:
            f()
            print("ok  ", n[2:], "-", " ".join(f.__doc__.split()))
        except AssertionError as ex:
            bad += 1
            print("FAIL", n[2:], "-", ex)
    print(f"{len(tests) - bad}/{len(tests)} passed")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
