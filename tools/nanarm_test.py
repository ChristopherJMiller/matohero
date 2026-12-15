#!/usr/bin/env python3
"""Selftests for tools/nanarm.py: synthetic instruction streams, and one real function.

  tools/nanarm_test.py        (or tools/nanarm.py --selftest)

No build and no reccmp load is needed. The jump sets expected of each form are written out by
hand from the condition bits (LT: C0; EQ: C3; GT: none; UN: C0, C2 and C3; `sahf` puts C0 in CF,
C2 in PF, C3 in ZF). tools/nanarm_cases/NuRndrSetSpecularLight.{before,after}.json are the
function's two streams as fgroup caches them, built before and after commit 46669a8f, which
fixed its three NaN arms.
"""
import json
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import fgroup  # noqa: E402
import nanarm  # noqa: E402

CASES = Path(__file__).resolve().parent / "nanarm_cases"
A, B = "dword ptr [esi + 0x10]", "dword ptr [esi + 0x14]"
TAIL = "mov eax, 1; ret; xor eax, eax; ret"


def stream(text, base):
    out = []
    for n, ln in enumerate(x.strip() for x in text.replace(";", "\n").splitlines() if x.strip()):
        out.append((base + 4 * n, ln, "t.cpp:%d" % (n + 1)))
    return out


def use(text):
    """The consumer of the first compare of a stream."""
    side = fgroup.Side("o", stream(text, 0x401000), None, fgroup.Names())
    i = next(n for n, (mn, _) in enumerate(side.parsed) if nanarm.COMPARE.match(mn))
    return nanarm.consumer(side, i)


def jumps(form):
    u = use(f"fld {A}; fcomp {B}; fnstsw ax; {form} 0x8; {TAIL}")
    assert u["kind"] == "branch", (form, u)
    return " ".join(o for o in nanarm.OUT if o in u["jump"])


def run(orig, ours):
    return nanarm.check(orig=stream(orig, 0x401000), ours=stream(ours, 0x501000))


def verdicts(res):
    return [(it.verdict, it.kind) for it in res["items"]]


def cmpjmp(load, form, tail=TAIL):
    return f"{load}; fnstsw ax; {form} 0x8; {tail}"


FORMS = [  # form, jump on, the inverse jump, its jump set, the ordered outcomes on UN's side
    ("test ah, 0x41; jne", "LT EQ UN", "je", "GT", "LT EQ"),
    ("test ah, 5; jp", "EQ GT UN", "jnp", "LT", "EQ GT"),
    ("test ah, 1; jne", "LT UN", "je", "EQ GT", "LT"),
    ("test ah, 0x41; jp", "GT UN", "jnp", "LT EQ", "GT"),
    ("test ah, 0x44; jp", "LT GT UN", "jnp", "EQ", "LT GT"),
    ("test ah, 0x40; jne", "EQ UN", "je", "LT GT", "EQ"),
    ("and ah, 0x41; cmp ah, 1; je", "LT", "jne", "EQ GT UN", "EQ GT"),
    ("and ah, 0x45; cmp ah, 0x40; je", "EQ", "jne", "LT GT UN", "LT GT"),
    ("test ax, 0x4100; jne", "LT EQ UN", "je", "GT", "LT EQ"),
    ("sahf; ja", "GT", "jbe", "LT EQ UN", "LT EQ"),
    ("sahf; jae", "EQ GT", "jb", "LT UN", "LT"),
    ("sahf; je", "EQ UN", "jne", "LT GT", "EQ"),
    ("sahf; jp", "UN", "jnp", "LT EQ GT", ""),
]


def t_forms():
    """every status-word test with its jump and the inverse jump: the jump sets, and one partition for both"""
    for form, on, inv, inv_on, un in FORMS:
        assert jumps(form) == on, (form, jumps(form))
        other = form.rsplit(" ", 1)[0] + " " + inv
        assert jumps(other) == inv_on, (other, jumps(other))
        for f, s in ((form, on), (other, inv_on)):
            got = nanarm.un_side(frozenset(s.split()))
            assert got == frozenset(un.split()), (f, got)


def t_inverted_layout():
    """a jump and its inverse with the arms exchanged are SAME; `test ah, 5; jp` against `test ah, 1; jne` is DIFFERENT, NaN only"""
    ld = f"fld {A}; fcomp {B}"
    r = run(cmpjmp(ld, "test ah, 5; jp"), cmpjmp(ld, "test ah, 5; jnp", "xor eax, eax; ret; mov eax, 1; ret"))
    assert verdicts(r) == [("SAME", "")], verdicts(r)
    r = run(cmpjmp(ld, "test ah, 5; jp"), cmpjmp(ld, "test ah, 1; jne"))
    assert verdicts(r) == [("DIFFERENT", "nan")], verdicts(r)
    r = run(cmpjmp(ld, "test ah, 0x41; jne"), cmpjmp(ld, "test ah, 0x41; jnp"))  # a <= b against !(a > b)
    assert verdicts(r) == [("DIFFERENT", "nan")], verdicts(r)
    r = run(cmpjmp(ld, "test ah, 0x41; jne"), cmpjmp(ld, "test ah, 5; jnp"))  # a <= b against a < b
    assert verdicts(r) == [("DIFFERENT", "test")], verdicts(r)
    r = run(cmpjmp(ld, "test ah, 0x41; jne"), cmpjmp(ld, "sahf; jbe"))
    assert verdicts(r) == [("SAME", "")], verdicts(r)
    r = run(cmpjmp(ld, "test ah, 0x41; jne"), cmpjmp(ld, "and ah, 0x41; cmp ah, 1; je"))
    assert verdicts(r) == [("DIFFERENT", "test")], verdicts(r)


def t_reversed_operands():
    """`b cmp a` on our side: LT and GT are exchanged before the partitions are compared (fcomp mem, fcompp, fcomp st(1))"""
    orig = cmpjmp(f"fld {A}; fcomp {B}", "test ah, 5; jp")  # NaN fails A < B
    for load, rev in ((f"fld {B}; fcomp {A}", 1), (f"fld {A}; fld {B}; fcompp", 1), (f"fld {B}; fld {A}; fcompp", 0),
                      (f"fld {A}; fld {B}; fcomp st(1); fstp st(0)", 1), (f"fld {B}; fld {A}; fcomp st(1); fstp st(0)", 0),
                      (f"fld {A}; fld {B}; fucompp", 1)):
        same = "test ah, 0x41; jne" if rev else "test ah, 5; jp"   # reversed: NaN fails B > A
        diff = "test ah, 0x41; jnp" if rev else "test ah, 1; jne"  # reversed: NaN fails B <= A
        r = run(orig, cmpjmp(load, same))
        assert verdicts(r) == [("SAME", "")] and r["items"][0].rev == rev, (load, verdicts(r), r["items"][0].rev)
        r = run(orig, cmpjmp(load, diff))
        assert verdicts(r) == [("DIFFERENT", "nan")], (load, verdicts(r))
        r = run(orig, cmpjmp(load, "test ah, 5; jp" if rev else "test ah, 0x41; jne"))  # the unreversed form, reversed
        assert verdicts(r)[0][0] == "DIFFERENT", (load, verdicts(r))


def t_registers_exchanged():
    """the same text with the two pointers in each other's register is a reversed compare (MeshGeom::GetMinMax)"""
    def f(p, q, form):
        return (f"mov ecx, dword ptr [esp + {p}]; mov edx, dword ptr [esp + {q}]; sub edx, ecx; fld dword ptr [edx + ecx]; "
                f"fcomp dword ptr [ecx]; fnstsw ax; {form} 0x8; {TAIL}")
    r = run(f(4, 8, "test ah, 0x41; jne"), f(8, 4, "test ah, 5; jp"))
    assert verdicts(r) == [("SAME", "")] and r["items"][0].rev == 1, verdicts(r)
    r = run(f(4, 8, "test ah, 0x41; jne"), f(8, 4, "test ah, 0x41; jne"))
    assert verdicts(r) == [("DIFFERENT", "test")], verdicts(r)


def t_far_consumer():
    """the status read several instructions after the compare, past x87 and integer work, and a mov eax after the test"""
    far = (f"fld {A}; fcomp {B}; fld {A}; fmul {B}; mov ecx, dword ptr [esi + 4]; add ecx, 4; fnstsw ax; "
           "fstp dword ptr [esi + 0x20]; mov dword ptr [esi + 8], ecx; test ah, 1; mov eax, 0x3f800000; jne 0x8; " + TAIL)
    u = use(far)
    assert u["kind"] == "branch" and u["jump"] == {"LT", "UN"}, u
    near = cmpjmp(f"fld {A}; fcomp {B}", "test ah, 1; jne")
    assert verdicts(run(near, far)) == [("SAME", "")]
    assert verdicts(run(cmpjmp(f"fld {A}; fcomp {B}", "test ah, 5; jp"), far)) == [("DIFFERENT", "nan")]


def t_ftst():
    """ftst is a compare against 0.0"""
    def f(form, tail=TAIL):
        return f"fld {A}; ftst; fnstsw ax; fstp st(0); {form} 0x8; {tail}"
    swap = "xor eax, eax; ret; mov eax, 1; ret"
    assert verdicts(run(f("test ah, 1; jne"), f("test ah, 1; je", swap))) == [("SAME", "")]
    assert verdicts(run(f("test ah, 1; jne"), f("test ah, 5; jp"))) == [("DIFFERENT", "nan")]
    assert verdicts(run(f("sahf; jb"), f("test ah, 1; jne"))) == [("SAME", "")]


def t_fcomi():
    """fcomi sets the flags itself"""
    def f(mn, form, tail=TAIL):
        return f"fld {B}; fld {A}; {mn} st, st(1); fstp st(0); {form} 0x8; {tail}"
    u = use(f("fcomi", "jbe"))
    assert u["kind"] == "branch" and u["jump"] == {"LT", "EQ", "UN"}, u
    assert verdicts(run(f("fcomi", "jbe"), f("fucomi", "ja", "xor eax, eax; ret; mov eax, 1; ret"))) == [("SAME", "")]
    assert verdicts(run(f("fcomi", "jbe"), f("fucomi", "jae"))) == [("DIFFERENT", "test")]
    assert verdicts(run(cmpjmp(f"fld {A}; fcomp {B}", "test ah, 5; jp"), f("fcomi", "jb"))) == [("DIFFERENT", "nan")]


def t_not_judged():
    """twice, setcc, stored and not found are reported, not judged"""
    ld = f"fld {A}; fcomp {B}; "
    cases = [
        ("twice", ld + "fnstsw ax; sahf; ja 0x10; jb 0x8; " + TAIL),
        ("twice", ld + "fnstsw ax; test ah, 1; jne 0x10; test ah, 0x40; jne 0x8; " + TAIL),
        ("twice", ld + "fnstsw ax; test ah, 1; jne 0x8; mov ecx, 1; ret; test ah, 0x40; jne 0x4; ret; ret"),
        ("setcc", ld + "fnstsw ax; test ah, 0x41; sete al; ret"),
        ("setcc", ld + "fnstsw ax; test ah, 1; sbb ecx, ecx; ret"),
        ("stored", ld + "fnstsw word ptr [esp + 4]; ret"),
        ("stored", ld + "fnstsw ax; mov ecx, eax; ret"),
        ("stored", ld + "fnstsw ax; test cl, ah; jp 0x4; ret; ret"),
        ("none", ld + "call Foo (FUNCTION); ret"),
        ("none", ld + f"fld {A}; fcomp {B}; fnstsw ax; test ah, 1; jne 0x4; ret; ret"),
        ("none", ld + "fnstsw ax; xor eax, eax; test eax, eax; jne 0x4; ret; ret"),
        ("none", ld + "fnstsw ax; test ah, 0x47; jne 0x4; ret; ret"),
        ("none", ld + "fnstsw ax; cmp ah, 1; je 0x4; ret; ret"),
        ("none", ld + "fnstsw ax; sahf; jl 0x4; ret; ret"),
    ]
    for kind, text in cases:
        u = use(text)
        assert u["kind"] == kind, (kind, text, u)
    good = cmpjmp(f"fld {A}; fcomp {B}", "test ah, 1; jne")
    r = run(good, cases[0][1])
    assert verdicts(r) == [("UNKNOWN", "twice")], verdicts(r)
    r = run(cases[3][1], good)
    assert verdicts(r) == [("UNKNOWN", "setcc")], verdicts(r)


def t_other_jump():
    """a jump on integer flags between the compare and its test is passed: one way consumes the status, or both (twice)"""
    one = (f"fld {A}; fcomp {B}; test ecx, ecx; fnstsw ax; je 0x10; test ah, 1; jne 0x8; " + TAIL)
    u = use(one)
    assert u["kind"] == "branch" and u["jump"] == {"LT", "UN"}, u
    both = (f"fld {A}; fcomp {B}; test ecx, ecx; fnstsw ax; je 0x10; test ah, 1; jne 0x8; mov eax, 1; ret; "
            "test ah, 0x41; jne 0x4; ret; ret")
    assert use(both)["kind"] == "twice", use(both)
    hoisted = (f"fld {A}; fcomp {B}; test ecx, ecx; je 0x14; fnstsw ax; test ah, 5; jp 0x8; " + TAIL)
    u = use(hoisted)
    assert u["kind"] == "branch" and u["jump"] == {"EQ", "GT", "UN"}, u


def t_same_operands_repaired():
    """two tests of the same operands laid out in the other order pair by partition, not by place"""
    def two(f1, f2, reg="esi"):  # through another register on our side: paired by name, in order
        a, b = f"dword ptr [{reg} + 0x10]", f"dword ptr [{reg} + 0x14]"
        return (f"mov ecx, esi; fld {a}; fcomp {b}; fnstsw ax; {f1} 0x4; nop; fld {a}; fcomp {b}; fnstsw ax; {f2} 0x4; nop; ret")
    r = run(two("test ah, 5; jp", "test ah, 0x41; jne"), two("test ah, 0x41; je", "test ah, 5; jnp", "ecx"))
    assert verdicts(r) == [("SAME", ""), ("SAME", "")], verdicts(r)
    assert all("re-paired" in it.how for it in r["items"]), [it.how for it in r["items"]]
    r = run(two("test ah, 5; jp", "test ah, 0x41; jne"), two("test ah, 0x41; je", "test ah, 1; jne", "ecx"))
    assert sorted(verdicts(r)) == [("DIFFERENT", "nan"), ("SAME", "")], verdicts(r)
    assert len({id(it.b) for it in r["items"]}) == 2  # each of ours once (records compare equal by value)


def t_unpaired_and_weak():
    """a compare of other operands is UNKNOWN; one that differs only in a register is a weak pair (SAME?/DIFFERENT?)"""
    r = run(cmpjmp(f"fld {A}; fcomp {B}", "test ah, 5; jp"), cmpjmp(f"fld {A}; fcomp dword ptr [Limit (DATA)]", "test ah, 5; jp"))
    assert verdicts(r) == [("UNKNOWN", "unpaired")] * 2, verdicts(r)

    def f(reg, form):
        return f"mov {reg}, dword ptr [esi + 4]; and {reg}, edi; fld dword ptr [{reg} + 8]; fcomp {B}; fnstsw ax; {form} 0x8; {TAIL}"
    r = run(f("ecx", "test ah, 5; jp"), f("edx", "test ah, 5; jp"))
    assert verdicts(r)[0][0] in ("SAME", "SAME?"), verdicts(r)
    r = run(f("ecx", "test ah, 5; jp") + "; fld dword ptr [eax]; fcomp dword ptr [ebx + 4]; fnstsw ax; test ah, 1; jne 0x4; ret; ret",
            f("ecx", "test ah, 5; jp") + "; fld dword ptr [edx]; fcomp dword ptr [ecx + 4]; fnstsw ax; test ah, 5; jp 0x4; ret; ret")
    assert ("DIFFERENT?", "nan") in verdicts(r) or ("DIFFERENT", "nan") in verdicts(r), verdicts(r)


def t_arms():
    """a mirrored or same jump whose arms are not the original's is DIFFERENT (arms); the swapped layout of the same arms is SAME"""
    ld = f"fld {A}; fcomp {B}"
    orig = cmpjmp(ld, "test ah, 0x41; jp")
    swap = "xor eax, eax; ret; mov eax, 1; ret"
    assert verdicts(run(orig, cmpjmp(ld, "test ah, 0x41; jnp", swap))) == [("SAME", "")]   # mirrored, arms swapped
    assert verdicts(run(orig, cmpjmp(ld, "test ah, 0x41; jp"))) == [("SAME", "")]          # the same
    r = run(orig, cmpjmp(ld, "test ah, 0x41; jnp"))  # mirrored, the arms in place: ours returns the other value
    assert verdicts(r) == [("DIFFERENT", "arms")] and "crossed" in r["items"][0].note, (verdicts(r), r["items"][0].note)
    assert verdicts(run(orig, cmpjmp(ld, "test ah, 0x41; jp", swap))) == [("DIFFERENT", "arms")]  # the same jump, arms swapped
    # a mirrored form of another register and compare kind: sahf; ja against sahf; jbe
    assert verdicts(run(cmpjmp(ld, "sahf; ja"), cmpjmp(ld, "sahf; jbe", swap))) == [("SAME", "")]
    assert verdicts(run(cmpjmp(ld, "sahf; ja"), cmpjmp(ld, "sahf; jbe"))) == [("DIFFERENT", "arms")]
    # arms that differ in both pairings do not tell which is wrong: not reported
    other = "mov eax, 5; add eax, 2; ret; mov ecx, 7; ret"
    assert verdicts(run(orig, cmpjmp(ld, "test ah, 0x41; jnp", other))) == [("SAME", "")]


def t_extent():
    """our side is cut at the first int3 after a ret: an out-of-line helper after it holds compares that are not ours"""
    ld = f"fld {A}; fcomp {B}"
    good = cmpjmp(ld, "test ah, 5; jp")
    helper = f"{good}; int3; int3; {ld}; fnstsw ax; test ah, 1; jne 0x8; {TAIL}"
    assert verdicts(run(good, helper)) == [("SAME", "")], verdicts(run(good, helper))
    nocut = f"{good}; nop; {ld}; fnstsw ax; test ah, 1; jne 0x8; {TAIL}"
    assert ("UNKNOWN", "unpaired") in verdicts(run(good, nocut))
    assert nanarm.cut_extent(stream(helper, 0x501000)) == len(stream(good, 0x501000))
    s = json.loads((CASES / "ClosestPointsLineLine.after.json").read_text())
    s["ours"] = s["ours"] + [["0x4ba064", "int3"], ["0x4ba065", "fld dword ptr [eax]"], ["0x4ba067", "fcomp dword ptr [ecx]"],
                             ["0x4ba069", "fnstsw ax"], ["0x4ba06b", "test ah, 1"], ["0x4ba06e", "jne 0x4"], ["0x4ba070", "ret"]]
    assert nanarm.tally(nanarm.check(s)) == nanarm.tally(nanarm.check(json.loads((CASES / "ClosestPointsLineLine.after.json").read_text())))


def t_closest_points():
    """ClosestPointsLineLine 0x5a4140: before commit 13e90e30 `fabs; fcomp eps; test ah, 0x41; jnp` returned 1 for a near-parallel pair (the original's jp returns 1 on greater or NaN): DIFFERENT (arms) at 0x5a43dd; after, none"""
    got = {}
    for state in ("before", "after"):
        res = nanarm.check(json.loads((CASES / f"ClosestPointsLineLine.{state}.json").read_text()))
        got[state] = [(res["sides"][0].ins[it.ua["at"]][0], it.verdict, it.kind) for it in res["items"] if it.verdict == "DIFFERENT"]
    assert got["before"] == [(0x5a43dd, "DIFFERENT", "arms")], got
    assert got["after"] == [], got


def t_known_byte():
    """`test cl, ah` with cl known (mov cl, 5; or the fall-through of `cmp ecx, 5; jne`) is `test ah, 5`; unknown it stays stored"""
    ld = f"fld {A}; fcomp {B}; fnstsw ax; test cl, ah; jp 0x8; {TAIL}"
    u = use("mov cl, 5; " + ld)
    assert u["kind"] == "branch" and u["jump"] == {"EQ", "GT", "UN"}, u
    u = use("mov ecx, 0x41; xor ecx, ecx; mov cl, 1; " + ld)  # cl = 1: ah & 1 is odd for LT and UN
    assert u["kind"] == "branch" and u["jump"] == {"GT", "EQ"}, u
    u = use("mov ecx, dword ptr [esi + 0x70]; cmp ecx, 5; jne 0x10; " + ld)
    assert u["kind"] == "branch" and u["jump"] == {"EQ", "GT", "UN"}, u
    assert use("mov ecx, dword ptr [esi + 0x70]; " + ld)["kind"] == "stored"                       # cl unknown
    assert use("mov cl, 5; call Foo (FUNCTION); " + ld)["kind"] == "stored"                          # a call clobbers cl
    assert use("mov cl, 5; nop; fld dword ptr [esi]; fcomp dword ptr [esi + 4]; fnstsw ax; test cl, ah; jp 0x8; ret; ret")["kind"] == "branch"
    jt = use("mov cl, 5; jne 0x4; mov ecx, dword ptr [esp + 4]; " + ld)  # a join: not known
    assert jt["kind"] == "stored", jt


def t_twice_hoisted():
    """a compare read on both ways of an integer test: SAME when both sides have the same partitions, else DIFFERENT"""
    def two(f1, f2, pre="test ecx, ecx"):
        return f"fld {A}; fcomp {B}; {pre}; fnstsw ax; je 0x10; {f1} 0x4; ret; ret; {f2} 0x4; ret; ret"
    base = two("test ah, 5; jp", "test ah, 5; jp")
    u = use(base)
    assert u["kind"] == "twice" and len(u["ways"]) == 2, u
    assert verdicts(run(base, base)) == [("SAME", "")], verdicts(run(base, base))
    assert verdicts(run(base, two("test ah, 5; jnp", "test ah, 5; jp"))) == [("SAME", "")]       # jnp: the same partition
    assert verdicts(run(base, two("test ah, 5; jp", "test ah, 1; jne"))) == [("DIFFERENT", "nan")]  # one way's NaN arm
    assert verdicts(run(base, two("test ah, 5; jp", "test ah, 0x41; jne")))[0][0] == "DIFFERENT"
    assert verdicts(run(base, cmpjmp(f"fld {A}; fcomp {B}", "test ah, 5; jp"))) == [("UNKNOWN", "twice")]


def t_lost_compare():
    """a compare fgroup's x87 model lost (nothing loaded before it) is paired where reccmp aligned it, as a weak pair"""
    def f(form, load="fxch st(1)"):
        return f"{load}; fcomp dword ptr [esi + 4]; fnstsw ax; {form} 0x8; {TAIL}"
    r = run(f("test ah, 5; jp"), f("test ah, 5; jp"))
    assert verdicts(r) == [("SAME?", "")] and r["unparsed"] == (0, 0), (verdicts(r), r["unparsed"])
    r = run(f("test ah, 5; jp"), f("test ah, 1; jne"))
    assert verdicts(r) == [("DIFFERENT?", "nan")], verdicts(r)
    r = run(f("test ah, 5; jp", "fld st(0); fxch st(1)"), f("test ah, 5; jp", "fld st(0)"))   # an fxch fewer before a compare against memory
    assert verdicts(r) == [("UNKNOWN", "order")], verdicts(r)
    r = run(f("test ah, 5; jp", "fld st(1); fxch st(1)"), f("test ah, 5; jp", "fld dword ptr [esi]"))   # ours is modelled: no pair
    assert verdicts(r) == [("UNKNOWN", "unpaired")], verdicts(r)


def t_nurndr():
    """NuRndrSetSpecularLight 0x53b090: three DIFFERENT (NaN only) before commit 46669a8f, four SAME after"""
    exp = {"before": [("nurndr.c:1910", "DIFFERENT", "nan"), ("nurndr.c:1929", "SAME", ""),
                      ("nurndr.c:1936", "DIFFERENT", "nan"), ("nurndr.c:1947", "DIFFERENT", "nan")],
           "after": [("SAME", "")] * 4}
    for state in ("before", "after"):
        res = nanarm.check(json.loads((CASES / f"NuRndrSetSpecularLight.{state}.json").read_text()))
        items = sorted(res["items"], key=lambda it: it.a.idx)
        got = [(it.b[3], it.verdict, it.kind) if state == "before" else (it.verdict, it.kind) for it in items]
        assert got == exp[state], (state, got)
        if state == "before":
            un = [(nanarm.fmt(nanarm.un_side(it.ua["jump"])), nanarm.fmt(nanarm.un_side(it.ub["jump"]))) for it in items]
            assert un == [("{LT,EQ}", "{GT}"), ("{EQ,GT}", "{EQ,GT}"), ("{LT}", "{EQ,GT}"), ("{LT}", "{EQ,GT}")], un
            assert [it.a.addr for it in items] == [0x53b1c1, 0x53b267, 0x53b2ba, 0x53b35a]
            assert [res["sides"][0].ins[it.ua["at"]][0] for it in items] == [0x53b1d1, 0x53b272, 0x53b2d2, 0x53b36b]


def t_report_format():
    """the headline and the DIFFERENT block's lines"""
    ld = f"fld {A}; fcomp {B}"
    r = run(cmpjmp(ld, "test ah, 5; jp"), cmpjmp(ld, "test ah, 1; jne"))
    rep = nanarm.report("0x401000", r).splitlines()
    assert re.search(r"(\d+) compares paired, (\d+) SAME, (\d+) DIFFERENT \((\d+) NaN only\), weak \d+ SAME\? \d+ DIFFERENT\?, "
                     r"\d+ UNKNOWN \(\d+\+\d+ unpaired, \d+ copies, \d+ not judged\), \d+\+\d+ unparsed", rep[0]), rep[0]
    assert rep[1].startswith("  DIFFERENT NaN only (t.cpp:"), rep[1]
    assert rep[2].startswith("    orig 0x401004 `fcomp") and "NaN with {EQ,GT}, fails a < b" in rep[2], rep[2]
    assert rep[3].startswith("    ours 0x501004 `fcomp") and "NaN with {LT}, fails a >= b" in rep[3], rep[3]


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
