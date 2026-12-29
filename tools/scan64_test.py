#!/usr/bin/env python3
"""Selftests for tools/scan64.py's raw-offset and size32 patterns: lines through raw_kind(), raw_macro(), char_vars()
and size32().

  tools/scan64_test.py

No build is needed. Each case is a line of the source as it was (or as it is), the char pointer names its file
declares, and the kind scan64 must give it: "rawoff" (a field read or written by raw offset), "rawaddr" (a field's
address by raw offset), "rawoff-index" (a byte offset as an int index) or None. The lines that scan64's first
patterns missed (docs/64bit.md 5, step 9b) come first. size32's cases (step 11) are lines and the form size32() must
give them (None: not a size written for 4-byte layouts); then each SIZE32_ALLOW entry must still match a size32 line
of its file (an entry whose line was fixed or moved away is stale). Then the ratchet (--check, --update, --force) on
a baseline in a temporary directory.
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
    # a base that is a call's result with a member chain (s64o): a macro's TI(Id)->DamageFnDataParent, creature.cpp's
    # TERRCHAR(this).Body (the rigid mass's velocity read through the body's 0x10 on x86_64), and the member forms
    ("TERRCHAR(this).InputVelocity = *(VuVec *)(*(char **)((char *)TERRCHAR(this).Body + 0x10) + 0x20);", set(), "rawoff"),
    ("if ((*(unsigned int *)((char *)TI(Id)->DamageFnDataParent + 0xf20) & 0x4000) == 0) {", set(), "rawoff"),
    ("p = (VuVec *)((char *)CREATURE(c)->Body + 0x20);", set(), "rawaddr"),
    ("TERRCHAR(this).InputVelocity = TERRCHAR(this).Body->MyRigidMass->LinearVelocity;", set(), None),
    ("x = (char *)GetName(i) + 4;", set(), None),
    # an address back from a pointer (s64o): WeaponManager.cpp's Lego objects (wrong on x86_64), creature.cpp's
    # player from its Creature base; and not one: a pointer difference
    ("Bullet->Obj = (NUHSPECIAL *)((char *)TheEffectsManager - 4) + (LegoIndx + Bullet->Def->Lego * 6);", set(), "rawaddr"),
    ("FPSPlayer *player = (FPSPlayer *)((char *)Opponent - 0x10);", set(), "rawaddr"),
    ("if (*(int *)((char *)p - 8) == 0) {", set(), "rawoff"),
    ("n = (char *)end - (char *)start;", set(), None),
]

MACRO_CASES = [
    # object-like and two-parameter macros (missed before), and the one-parameter form scan64 had
    ("#define CHARWALL ((CHARWALLCFG *)*(char **)((char *)DAT_0064dc44 + 0x1e08))", "CHARWALL"),
    ("#define LEVELCOMPLETEMSG (*(AIMESSAGE **)((char *)DAT_006517c0 + 0x8e0))", "LEVELCOMPLETEMSG"),
    ("#define MTL_INT(mtl, off) (*(unsigned int *)((char *)(mtl) + (off)))", "MTL_INT"),
    ("#define GAMEPAD_FLAGS (*(unsigned int *)((char *)GamePad + 0x3c))", "GAMEPAD_FLAGS"),
    ("#define CHARATTRIB_WEAPON_AT(c, l) ((weapattrib_s *)((char *)(c) + (l) * 0x130 + 0x2b0))", "CHARATTRIB_WEAPON_AT"),
    ("#define MTL_I(off) (*(unsigned int *)((char *)mtl + (off)))", "MTL_I"),
    ("#define TARGET_GONE(Id) (Id != 0 && TI(Id)->Creature && TI(Id)->DamageFnDataParent != 0 && (*(unsigned int *)((char *)"
     "TI(Id)->DamageFnDataParent + 0xf20) & 0x4000) == 0)", "TARGET_GONE"),
    ("#define TheFrontEnd ((FrontEnd *)DAT_0064dc44)", None),
    ("#define CHARWALL (((FrontEnd *)DAT_0064dc44)->UnlockRoom.CharWall.CurrentCData)", None),
    ("#define ANI3_PTR(hdr, f, type) ((type)((hdr)->f != 0 ? (char *)(hdr) + (hdr)->f : (char *)0))", None),
]

VIEW_CASES = [
    # a view of FPSPlayer at a raw offset (frontend.cpp's PLAYERVIEW before typed3), and not one: a pad after a field
    (["struct PLAYERVIEW {", "    char pad_0000[0x1444];", "    int State1444;", "};"], 1),
    (["struct X {", "    int a;", "    char pad_004[4];", "};"], 0),
    # a stand-in class past an access specifier (support.cpp's GUIWindow, s64n), and with a pad per pointer size
    (["class GUIWindow {", "public:", "    char pad[0x54];", "    unsigned short active : 1;", "};"], 1),
    (["class GUIWindow {", "public:", "#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ != 4", "    char pad[0x98];",
      "#else", "    char pad[0x54];", "#endif", "    unsigned short active : 1;", "};"], 1),
    (["class Y {", "public:", "    int n;", "    char padding[8];", "};"], 0),
]

DECL_CASES = [
    (["    char *FE;", "void f(char *Target, int n);", "#define CreditsData ((char *)DAT_00648c40)",
      "extern int *DAT_0064dc44;", "    char Name[0x40];", "    char *list[4];"],
     {"FE", "Target", "CreditsData", "int:DAT_0064dc44"}),
]


# size32 (s64m): the line and the form size32() gives it. The sizes s64l and s64m found wrong on x86_64 come first.
SIZE_CASES = [
    ("size = NuMemBlkSize(0xf40, 0x30, 0xf);", "NuMemBlkSize:lit"),
    ("CreatureList::memblk = NuMemBlkCreateEx(0xf40, 0x30, 0xf, Buffer->voidptr);", "NuMemBlkCreateEx:lit"),
    ("tbset->txt = NuMemAllocAt(maxslots * sizeof(unsigned int), 206);", "NuMemAllocAt:sizeof-int"),
    ("buff->intaddr = ((buff->intaddr + 3) & ~3) + maxslots * sizeof(unsigned int);", "carve:sizeof-int"),
    ("memset(AIMagnetCreature, 0, 16);", "memset:lit"),
    ("ParseBufferPtr->intaddr += 0x1400;", "carve:lit"),
    ("Buffer->intaddr = ((Buffer->intaddr + 15) & ~(bh_uintptr_t)0xf) + 0x3c;", "carve:lit"),
    ("mtlbuff.intaddr = dlm->mtlbuff.intaddr + buffidx * 0x80;", "carve:x-lit"),
    ("if (used[j] && item == (NUDISPLAYLISTITEM *)(dlm->mtlbuff.intaddr + j * 0x80)) {", "carve:x-lit"),
    ("buff->intaddr = buff->intaddr + 0x20;", "carve:lit"),
    ("NuMemMove(&g_revertSoundInfo[n], &g_soundInfo[n], 0x40);", "NuMemMove:lit"),
    ("CharModuleVfx.datasize = n * 0x48;", "var:x-lit"),
    ("CharModuleC.datasize = n << 4;", "var:x-lit"),
    ("ptr->s8 += numPnts * 0x10;", "carve:x-lit"),
    ("Mem->intaddr += NumSounds * 4;", "carve:x-lit"),
    ("p = (T **)NuMemAlloc(n << 2);", "NuMemAlloc:x-lit"),
    ("fread(&code, 4, 1, fp);", "fread:lit"),
    # a VARIPTR's 4-byte pointer stepped by a count (s64r): the light index's cells' pointers, n * 4 bytes
    ("ptr->u32 += index->cnt_x * index->cnt_z;", "carve:word"),
    ("hdr.s32 += 2;", "carve:word"),
    ("buff->f32 -= n;", "carve:word"),
    # the CFG pool's allocator (s64o): a preload folder's two pointers as 8 bytes
    ("curDir = (preLoadCSDir *)Func_49f790(8, 16);", "Func_49f790:lit"),
    # sizes by sizeof(T), alignments, small literals, other arguments, declarations: not
    ("size = NuMemBlkSize(sizeof(Creature), 0x30, 0xf);", None),
    ("ParseBufferPtr->intaddr += 0x100 * sizeof(preLoadCSInfo);", None),
    ("Pntr->intaddr += MAX_CREDITS * (int)sizeof(NUWCHAR *);", None),
    ("NuMemMove(rtl_undo + rtl_undo_ix * 128, curr_set->rtls, sizeof(RTL) * 128);", None),
    ("memset(dlist, 0, sizeof(NUDISPLAYLIST) * 4);", None),
    ("buff->intaddr = (buff->intaddr + 15) & ~15;", None),
    ("p = (int *)((buff->intaddr + 3) & ~3);", None),
    ("TempBuffer.intaddr += NumObj * 2;", None),
    ("nbytes = (ds->nclip_objects + 7) / 8 * 2;", None),
    ("SaveSlotBackup = NuMemAllocAt(size + 4, 0x13a);", None),
    ("copystr = AIScriptAlloc(buff, endbuff, size + 1);", None),
    ("logtable = (float *)NuMemAllocAt(9000 * sizeof(float), 868);", None),
    ("memset(x, 0, 2);", None),
    ("void *NuMemAllocFn(int size, char *file, int line);", None),
    ("changegenratemenu = eduiMenuCreate(70, 70, 250, 250, ed_fnt, cb, \"Particles per Second\");", None),
    ("start.intaddr = buff.intaddr;", None),
    ("curDir = (preLoadCSDir *)Func_49f790(sizeof(preLoadCSDir), 16);", None),
    ("ptr->u8 += index->cnt_z * index->cnt_x * sizeof(*index->buckets);", None),
    ("buff.u32++;", None),
    ("npointers = *buff.s32++;", None),
    ("*buff.u32++ = giftag[0].u32[0];", None),
]
# size32_allowed: an entry's file and regex (the reasons are the caller's)
ALLOW = [("src/a.c", r"memset\(name, 0, 16\)", "char name[16]")]
ALLOW_CASES = [("src/a.c", "memset(name, 0, 16);", "char name[16]"), ("src/b.c", "memset(name, 0, 16);", None),
               ("src/a.c", "memset(ptrs, 0, 16);", None)]


def size_cases():
    n, fails = 0, 0
    for line, want in SIZE_CASES:
        n += 1
        got = scan64.size32(line)
        if got != want:
            fails += 1
            print(f"FAIL size32: {line!r}: {got!r}, want {want!r}")
    for f, line, want in ALLOW_CASES:
        n += 1
        got = scan64.size32_allowed(f, line, ALLOW)
        if got != want:
            fails += 1
            print(f"FAIL size32_allowed: {f}: {line!r}: {got!r}, want {want!r}")
    # every entry of the tree's allow list still matches a size32 line of its file
    for f, rx, why in scan64.SIZE32_ALLOW:
        n += 1
        path = scan64.ROOT / f
        ls = scan64.lines(path) if path.exists() else []
        if not any(scan64.size32(t) and scan64.size32_allowed(f, t.strip(), [(f, rx, why)]) for t in ls):
            fails += 1
            print(f"FAIL SIZE32_ALLOW: {f}: {rx!r} matches no size32 line (stale: remove it)")
    return n, fails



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
    n2, fails2 = size_cases()
    n, fails = n + n2, fails + fails2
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
        got = len(scan64.views(ls))
        if got != want:
            fails += 1
            print(f"FAIL view: {ls[:2]}: {got}, want {want}")
    print(f"{n - fails} of {n} cases pass")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
