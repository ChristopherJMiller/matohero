#!/usr/bin/env python3
"""Selftests for tools/scan64.py's raw-offset patterns: lines through raw_kind(), raw_macro() and char_vars().

  tools/scan64_test.py

No build is needed. Each case is a line of the source as it was (or as it is), the char pointer names its file
declares, and the kind scan64 must give it: "rawoff" (a field read or written by raw offset), "rawaddr" (a field's
address by raw offset), "rawoff-index" (a byte offset as an int index) or None. The lines that scan64's first
patterns missed (docs/64bit.md 5, step 9b) come first. Then the ratchet (--check, --update, --force) on a baseline
in a temporary directory.
"""
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import scan64  # noqa: E402

FE = {"FE", "Creat", "Target", "CurSplineData", "c", "Cre", "cut", "int:DAT_0064dc44"}

KIND_CASES = [
    # an index term before or after the constant (lev.cpp's unlock tables, GuiGame.cpp's player floats)
    ("*(char **)((char *)DAT_0064dc44 + index * 20 + 0x3ac0) = UBString;", set(), "rawoff"),
    ("*((char *)DAT_0064dc44 + index * 20 + 0x302c + i) = NuFParGetInt(Fp);", set(), "rawoff"),
    ("if (*(float *)((char *)DAT_00652cbc + 0x113c + mask->Type * 4) == 0.0f) {", set(), "rawoff"),
    ("*(float *)((char *)DAT_006517c0 + 0x320 + item->uval * 4) = v;", set(), "rawoff"),
    ("row = (DYNROW *)((char *)ai_group + ai_formz * 0x34 + 0x54);", set(), "rawaddr"),
    ("RegisterTarget((TargetInfo *)((char *)Area->TargetHolder + i * 0xc0));", set(), "rawaddr"),
    # a subscripted base (s64l): the store that zeroed a character's animation entry on x86_64, and its kin
    ("*(float *)((char *)BodyCharInst[Body] + 0x58) = 0.0f;", set(), "rawoff"),
    ("if (*(int *)((char *)EdgeCollisionSpline[i] + 0x30) != 0) {", set(), "rawoff"),
    ("Count += *(int *)((char *)Spline[i].Data + 0x24);", set(), "rawoff"),
    ("DrawDebugLine(a, (VuVec *)((char *)LEV->TintSplines[i].OutSpline + 0x10), 0xff80);", set(), "rawaddr"),
    ("BodyCharInst[Body]->cur_state.cycle_time = 0.0f;", set(), None),
    # a char pointer variable plus a constant, read as another type (levelmgr.cpp's FE, frontend.cpp's Creat)
    ("if ((Game.FrontEndEnterLocation == 3 || *(int *)(FE + 8) == 0) && t < 1.5f) {", FE, "rawoff"),
    ("Loc.y = *(float *)(Creat + 0x6d4) + *(float *)(Creat + 0x734);", FE, "rawoff"),
    ("Creat = *(char **)(Target + 0x40);", FE, "rawoff"),
    ("hgobj = *(NUHGOBJ **)(*(char **)(c + 0x560) + 0x1c);", FE, "rawoff"),
    ("Pos = *(VuVec *)(*(char **)(CurSplineData + 0x20) + i * 0x40);", FE, "rawoff"),
    ("if ((Target[0x24] & 8) != 0) {", FE, "rawoff"),
    ("VuVecScaleAccum((VuVec *)(Cre + 0x710), &impulse, 1.0f);", FE, "rawaddr"),
    # an int * placeholder indexed: a field of the object (FrontEnd::MainHub)
    ("if (DAT_0064dc44 != NULL && DAT_0064dc44[2] != 0) {", FE, "rawoff"),
    # a char pointer cast plus a constant, read as a byte or compared
    ("if (*((unsigned char *)item->unknown_20->mtl + 0x9e) == 0xff) {", set(), "rawoff"),
    ("if ((char *)Aggressor != (char *)DAT_00652cbc + 0x890) {", set(), "rawaddr"),
    # the patterns scan64 had before
    ("VuMtx &TerrMtx() { return *(VuMtx *)((char *)this + 0x6b0); }", set(), "rawoff"),
    ("if (((char *)mtl)[0xfc] == -1) {", set(), "rawoff"),
    ("numSplines = ((int *)ptr->voidptr)[2];", set(), "rawoff"),
    ("deb = (uv1deb *)((char *)start + 0x20);", set(), "rawaddr"),
    ("t->DmaDebTypePointer = (void *)(bh_uintptr_t)w[0x2a8 / 4];", set(), "rawoff-index"),
    # not raw offsets: member access, a char array's element, a declaration, a stride the data gives, a string
    ("((FrontEnd *)DAT_0064dc44)->UnlockableAchieveData[index].DescString = UBString;", set(), None),
    ("if (*(char *)(Game.GenFlags + 0x1e) != 0 && GameDebug.DrawEnabled != 0) {", set(), None),
    ("    char Name[0x50];", {"Name"}, None),
    ("x = *(unsigned int *)(Keys + CurveSize * 2) & 0xff;", {"Keys"}, None),
    ("fogs = (FOGSET *)(file + RTL_FILE_FOGS3);", {"file"}, None),
    ("left[1] = 'F';", {"left"}, None),
    ("if (*(char *)(name + 4) == 0) {", {"name"}, None),
    ("if (FE->MainHub != 0 && DAT_0064dc44 == NULL) {", FE, None),
    ("typedef char chk[BH_LAYOUT32((int)&((FrontEnd *)0)->UnlockableCharData == 0x301c) ? 1 : -1];", set(), None),
]

MACRO_CASES = [
    # object-like and two-parameter macros (missed before), and the one-parameter form scan64 had
    ("#define CHARWALL ((CHARWALLCFG *)*(char **)((char *)DAT_0064dc44 + 0x1e08))", "CHARWALL"),
    ("#define LEVELCOMPLETEMSG (*(AIMESSAGE **)((char *)DAT_006517c0 + 0x8e0))", "LEVELCOMPLETEMSG"),
    ("#define MTL_INT(mtl, off) (*(unsigned int *)((char *)(mtl) + (off)))", "MTL_INT"),
    ("#define GAMEPAD_FLAGS (*(unsigned int *)((char *)GamePad + 0x3c))", "GAMEPAD_FLAGS"),
    ("#define CHARATTRIB_WEAPON_AT(c, l) ((weapattrib_s *)((char *)(c) + (l) * 0x130 + 0x2b0))", "CHARATTRIB_WEAPON_AT"),
    ("#define MTL_I(off) (*(unsigned int *)((char *)mtl + (off)))", "MTL_I"),
    ("#define TheFrontEnd ((FrontEnd *)DAT_0064dc44)", None),
    ("#define CHARWALL (((FrontEnd *)DAT_0064dc44)->UnlockRoom.CharWall.CurrentCData)", None),
    ("#define ANI3_PTR(hdr, f, type) ((type)((hdr)->f != 0 ? (char *)(hdr) + (hdr)->f : (char *)0))", None),
]

VIEW_CASES = [
    # a view of FPSPlayer at a raw offset (frontend.cpp's PLAYERVIEW before typed3), and not one: a pad after a field
    (["struct PLAYERVIEW {", "    char pad_0000[0x1444];", "    int State1444;", "};"], 1),
    (["struct X {", "    int a;", "    char pad_004[4];", "};"], 0),
]

DECL_CASES = [
    (["    char *FE;", "void f(char *Target, int n);", "#define CreditsData ((char *)DAT_00648c40)",
      "extern int *DAT_0064dc44;", "    char Name[0x40];", "    char *list[4];"],
     {"FE", "Target", "CreditsData", "int:DAT_0064dc44"}),
]


A, B = "src/a.cpp", "src/b.cpp"
BASE = {("rawoff-port", A): 3, ("rawoff-port", B): 1, ("rawview-port", A): 2}
# (counts now, update, force): the exit status and whether the baseline is rewritten
RATCHET_CASES = [
    (BASE, False, False, 0, False),                                          # the same
    ({("rawoff-port", A): 3, ("rawview-port", A): 2}, False, False, 0, False),  # lower
    ({**BASE, ("rawoff-port", A): 2, ("rawoff-port", B): 2}, False, False, 0, False),  # a file up, the kind not
    ({**BASE, ("rawview-port", B): 1}, False, False, 1, False),              # a kind up
    ({**BASE, ("rawaddr-port", B): 1}, False, False, 1, False),              # a kind the baseline lacks, up
    ({("rawoff-port", A): 1}, True, False, 0, True),                         # --update records a fall
    ({**BASE, ("rawview-port", B): 1}, True, False, 1, False),               # ... not a rise
    ({**BASE, ("rawview-port", B): 1}, True, True, 0, True),                 # --force records it
]


def ratchet_cases():
    fails = 0
    with tempfile.TemporaryDirectory() as d:
        path = Path(d) / "scan64-baseline.tsv"
        for i, (now, update, force, want, written) in enumerate(RATCHET_CASES):
            scan64.ratchet(True, True, BASE, path, out=lambda _: None)
            before = path.read_text()
            got = scan64.ratchet(update, force, now, path, out=lambda _: None)
            wrote = path.read_text() != before
            if (got, wrote) != (want, written) or (wrote and scan64.read_baseline(path) != now):
                fails += 1
                print(f"FAIL ratchet case {i}: exit {got}, rewritten {wrote}; want {want}, {written}")
        path.unlink()
        if scan64.ratchet(False, False, BASE, path, out=lambda _: None) != 1:
            fails += 1
            print("FAIL ratchet: --check without a baseline passed")
    return len(RATCHET_CASES) + 1, fails


def main():
    n, fails = ratchet_cases()
    for line, names, want in KIND_CASES:
        n += 1
        got = scan64.raw_kind(line, names)
        if got != want:
            fails += 1
            print(f"FAIL raw_kind: {line!r}: {got!r}, want {want!r}")
    for line, want in MACRO_CASES:
        n += 1
        got = scan64.raw_macro(line)
        if got != want:
            fails += 1
            print(f"FAIL raw_macro: {line!r}: {got!r}, want {want!r}")
    for ls, want in DECL_CASES:
        n += 1
        got = scan64.char_vars(ls)
        if got != want:
            fails += 1
            print(f"FAIL char_vars: {sorted(got)}, want {sorted(want)}")
    for ls, want in VIEW_CASES:
        n += 1
        got = sum(1 for prev, t in zip([""] + ls, ls) if scan64.VIEW_PAD.match(t) and scan64.STRUCT_OPEN.search(prev))
        if got != want:
            fails += 1
            print(f"FAIL view: {ls[:2]}: {got}, want {want}")
    print(f"{n - fails} of {n} cases pass")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
