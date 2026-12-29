#!/usr/bin/env python3
"""Text counts for the 64-bit audit (docs/64bit.md): what tools/syntax64.py's compiler pass can't
see. Reads src/ (and port/, sdk/ where said); writes nothing unless --out (or --update, the baseline).

  tools/scan64.py [--list KIND] [--out FILE]
  tools/scan64.py --check | --update [--force]     the raw-offset and 4-byte-size ratchet (docs/64bit.md 5)

Kinds (each a regex over the source text, comments included unless said; see KINDS below):
  asm          __asm blocks and statements, by file, and which are the VuVec magnitude sequence;
               asm-port: those outside cl-only branches (#ifndef __clang__, #ifdef __clang__'s #else,
               #if defined(_MSC_VER) && !defined(__clang__)), which the clang builds compile
  rawoff       field accesses by raw offset: ((char *)p)[0x..], *(T *)((char *)p + 0x..), the same with an
               index term (*(T *)((char *)p + i * 20 + 0x3ac0), (char *)p + 0x113c + t * 4), a char pointer
               variable plus a constant read as another type (*(int *)(fe + 8), cp[0x24]), the macros
               whose body is one of these forms (PL_I(0x..)-style, object-like or with more parameters:
               rawoff-macro) and their uses, and p[0x76c / 4] (rawoff-index); p may be a member chain on a
               call's result (TI(Id)->DamageFnDataParent, TERRCHAR(this).Body); rawoff-port: the rawoff
               lines outside cl-only branches (as asm-port), which the clang builds compile
  rawaddr      field addresses by raw offset, not dereferenced on the line: (T *)((char *)p + 0x..),
               (T *)((char *)p + i * 0xc0) and (T *)(cp + 0x..) for a char pointer cp (a TargetInfo, a
               terrain character's position ...), and back from p ((char *)p - 0x10); rawaddr-port as rawoff-port
  rawview      structs whose first member is a pad (char pad_00[0x1444];, char pad[0x54]; past an access
               specifier or a preprocessor line): a view of another type placing its fields at raw offsets;
               rawview-port as rawoff-port
  checks       layout checks (typedef char x[... ? 1 : -1], OFFCHK, GS_OFFSET, ... and static_assert)
  long         `long` (not `long long`, not `double`) in declarations, headers and sources apart
  new          operator new/delete declared with `unsigned int` sizes
  unions       unions with both a pointer member and a 32-bit integer member (VARIPTR and kin)
  fnptr_int    function pointers stored in or cast to `int`/`unsigned int`
  stride4      buffer carves of N * 4 bytes (intaddr += n * 4): pointer arrays among them
  mask32       `& 0xfffffff0`-style masks, which clear a 64-bit address's upper half
  memfn        pointer-to-member copies and casts (MEMFN, `int MoveFn[4]`, (void *&) tricks)
  size32       sizes written for 4-byte pointers: the size of an allocation, a clear, a copy, a pool's element or a
               file read (SIZE_ARGS), a buffer carve or stride (intaddr += 0x1400, intaddr + j * 0x80, ptr->s8 +=
               0x10) or a size variable, written as a literal of 4 or more (a cl struct size), a count times one
               (n * 0x34, n * 4, n << 2) or sizeof(int)/sizeof(unsigned int)/sizeof(long), and a VARIPTR's 4-byte
               pointer stepped by a count (ptr->u32 += n: n 4-byte slots); size32-port: those
               outside cl-only branches and not in SIZE32_ALLOW, the lines checked right on both sizes (records
               without pointers, bytes, file data), each with its reason (size32-allowed lists them)
--list KIND prints every match (file:line: text) of one kind. The raw-offset and size32 patterns have selftests:
tools/scan64_test.py.

The ratchet (as tools/syntax64.py's): --check compares the raw-offset kinds the port builds compile and size32-port
(RATCHET: rawoff-port, rawaddr-port, rawoff-macro-port, rawoff-macro-use-port, rawview-port, size32-port) with the
baseline recorded in tools/scan64-baseline.tsv, one row per kind and file, and fails (exit 1) if any kind's total
went up, naming the files that rose. --update records the current counts there, if no total went up (--force
records a rise that was decided). It reads only the source: no build, no dev shell.
"""
import argparse
import collections
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "src"
BASELINE = ROOT / "tools" / "scan64-baseline.tsv"
# The kinds the ratchet holds: the raw offsets and the sizes written for 4-byte pointers the port builds compile
# (outside cl-only branches).
RATCHET = ("rawoff-port", "rawaddr-port", "rawoff-macro-port", "rawoff-macro-use-port", "rawview-port", "size32-port")

ASM = re.compile(r"\b_{1,2}asm\b")
MAGNITUDE = re.compile(r"mulps\s+xmm0\s*,\s*xmm0")
# A base expression: an identifier chain (p, p->q.r), with subscripts (p[i], a->b[2].c; s64l).
# Or a call's result with a member chain after it (a macro's TI(Id)->DamageFnDataParent; s64o, s64n's TARGET_GONE).
BASE = (r"(?:[A-Za-z_]\w*\s*\([^()]*\)(?:\s*(?:->|\.)\s*\w+|\[[^\[\]]*\])+"
        r"|[A-Za-z_][\w>.\-]*(?:\[[^\[\]]*\][\w>.\-]*)*)")
RAW_INLINE = re.compile(
    r"\(\s*\(\s*(?:unsigned\s+|const\s+)?char\s*\*\s*\)\s*" + BASE + r"\s*\)\s*\[\s*0x[0-9a-fA-F]+"
    r"|\*\s*\(\s*[\w ]+\*+\s*\)\s*\(\s*\(\s*(?:unsigned\s+|const\s+)?char\s*\*\s*\)\s*" + BASE + r"\s*\+\s*(?:0x)?[0-9a-fA-F]+\s*\)"
    r"|\(\s*\(\s*(?:unsigned\s+)?(?:int|float|short)\s*\*\s*\)\s*(?:this|[A-Za-z_][\w>.\-]*(?:\[[^\[\]]*\][\w>.\-]*)*)\s*\)\s*\[\s*(?:0x)?[0-9a-fA-F]+\s*\]")
# ((int *)p)[0x76c / 4]: a byte offset as an index into an int or pointer array.
# (T *)((char *)p + 0x..) not preceded by a dereference: the address of a field by raw offset.
RAW_ADDR = re.compile(r"(?<![*\w)\]])\s*\(\s*(?:struct\s+)?\w+\s*\*+\s*\)\s*\(\s*\(\s*(?:unsigned\s+|const\s+)?char\s*\*\s*\)"
                      r"\s*\(?\s*" + BASE + r"\s*\)?\s*\+\s*0x[0-9a-fA-F]+")
# (char *)p + i * 20 + 0x3ac0, (char *)p + 0x113c + t * 4, (char *)p + i * 0xc0: an index term (a literal
# stride) with or without a constant; dereferenced (*(T *)(...) or *(...)) it is a rawoff, else a rawaddr.
CHAR_BASE = (r"\(\s*(?:unsigned\s+|const\s+|signed\s+)?char\s*\*\s*\)\s*"
             r"(?:" + BASE + r"|\(\s*[A-Za-z_][\w>.\-]*(?:\[[^\[\]]*\][\w>.\-]*)*\s*\))")
IDX_TERM = r"(?:[A-Za-z_][\w>.\-]*(?:\[[^\[\]]*\][\w>.\-]*)*|\([^()]*\))\s*\*\s*(?:0x[0-9a-fA-F]+|\d+)\b"
HEX_C = r"0x[0-9a-fA-F]+\b"
RAW_INDEXED = re.compile(CHAR_BASE + r"\s*\+\s*(?:" + IDX_TERM + r"(?:\s*\+\s*" + HEX_C + r")?|" + HEX_C + r"\s*\+\s*"
                         + IDX_TERM + r")")
DEREF_BEFORE = re.compile(r"\*\s*\(\s*(?:\(\s*(?:struct\s+)?[\w ]+\*+\s*\)\s*\(\s*)?$|\*\s*\(\s*(?:struct\s+)?[\w ]+\*+\s*\)\s*\(\s*$")
# A char pointer variable (declared `char *v` in the file, or a macro that is a char pointer cast) plus a constant,
# read as another type or indexed by a hex constant: *(int *)(fe + 8), *(VuVec *)(cp + 0x6d0), cp[0x24]; the address
# (VuVec *)(cp + 0x710) is a rawaddr. Reads as char (*(char *)(flags + 0x1e)) are a string's or an array's.
CHAR_VAR_DECL = re.compile(r"\b(?:unsigned\s+|const\s+|signed\s+)?char\s*\*\s*([A-Za-z_]\w*)\s*(?=[;=,)])"
                           r"|#\s*define\s+([A-Za-z_]\w*)\s+\(\s*\(\s*(?:unsigned\s+|const\s+)?char\s*\*\s*\)")
VAR_CAST = re.compile(r"\(\s*(?:struct\s+)?((?:unsigned\s+|signed\s+|const\s+)?\w+)\s*(\*+)\s*\)\s*\(\s*([A-Za-z_]\w*)\s*\+\s*"
                      r"([^;()]*)\)")
# a constant term of the sum (+ 8, + 0x6d4), not a multiplier (CurveSize * 2 is a stride the data gives)
CONST_TERM = re.compile(r"(?:^|\+)\s*(?:0x[0-9a-fA-F]+|\d+)\s*(?=\+|$)")
VAR_INDEX = re.compile(r"(?<![\w>.])([A-Za-z_]\w*)\s*\[\s*0x[0-9a-fA-F]+\s*\]")
# (char *)p + 0x890 on its own (compared, passed): an address by raw offset
CHAR_PLUS = re.compile(CHAR_BASE + r"\s*\+\s*0x[0-9a-fA-F]+\b")
# (char *)p - 0x10, (T *)((char *)p - 4) + i: an address by a raw offset back from p (a derived object from its
# base's address, an array before the member that holds it; s64o, WeaponManager.cpp's Lego objects)
CHAR_MINUS = re.compile(CHAR_BASE + r"\s*-\s*(?:0x[0-9a-fA-F]+|\d+)\b(?!\s*[*/])")
# an int * placeholder (extern int *DAT_0064dc44) indexed by a constant: DAT_0064dc44[2] is a field of the object
INT_PLACEHOLDER = re.compile(r"\bextern\s+int\s*\*\s*(DAT_\w+)\s*;")
CHAR_TYPES = {"char", "unsigned char", "signed char", "const char"}
# a struct's first member a pad: struct PLAYERVIEW { char pad_0000[0x1444]; int State1444; ... }
VIEW_PAD = re.compile(r"^\s*(?:unsigned\s+)?char\s+(?:pad|unknown)\w*\s*\[\s*(?:0x[0-9a-fA-F]+|\d+)\s*\]\s*;")
# what may stand between the struct's open and its first member: an access specifier, a preprocessor line (a pad
# with an #if per pointer size), as support.cpp's stand-in GUIWindow has (`class GUIWindow { public: char
# pad[0x54];`: s64o, s64n's construction prompt)
VIEW_SKIP = re.compile(r"^\s*(?:(?:public|private|protected)\s*:\s*|#.*)$")
STRUCT_OPEN = re.compile(r"\b(?:struct|class|union)\b[^;()]*\{\s*$")
RAW_INDEX = re.compile(r"\[\s*0x[0-9a-fA-F]+\s*/\s*(?:4|sizeof\s*\(\s*\w+\s*\))\s*\]")
RAW_MACRO_DEF = re.compile(r"#\s*define\s+(\w+)\s*\(\s*\w+\s*\)\s*\(?\s*\*\s*\(\s*[\w ]+\*\s*\)\s*\(\s*\(\s*(?:unsigned\s+)?char\s*\*\s*\)")
# Any macro, object-like or with parameters, whose body is a raw form (RAW_INLINE, RAW_ADDR, RAW_INDEXED).
MACRO_DEF = re.compile(r"#\s*define\s+(\w+)(\([^)]*\))?\s+(.*)$")
CHECK = re.compile(r"typedef\s+(?:unsigned\s+|signed\s+)?char\s+\w+\s*\[[^\]]*\?\s*1\s*:\s*-1"
                   r"|^\s*[A-Z][A-Z0-9_]*(?:OFF|CHK|CHECK|SIZE|ASSERT)[A-Z0-9_]*\s*\(\s*\w+\s*,"
                   r"|\bstatic_assert\s*\(|_Static_assert\s*\(")
CHECK_MACRO_DEF = re.compile(r"#\s*define\s+[A-Z][A-Z0-9_]*(?:OFF|CHK|CHECK|SIZE|ASSERT)")
LONG = re.compile(r"\blong\b(?!\s+long)(?!\s+double)")
LONG_SKIP = re.compile(r"\blong\s+long\b|\blong\s+double\b")
NEW = re.compile(r"operator\s+(?:new|delete)(?:\[\])?\s*\(\s*(?:unsigned\s+int|unsigned)\b")
FNPTR_INT = re.compile(r"\(\s*(?:unsigned\s+)?int\s*\)\s*&?\s*\w*(?:CB|Callback|Fn|Func|Handler|_fn)\w*\b")
# A buffer carved for an array with a 4-byte element (pointer arrays among them) and 32-bit masks:
# `& 0xfffffff0` zero-extends, so it clears a 64-bit address's upper half even once intaddr is wide.
STRIDE4 = re.compile(r"intaddr\s*\+=\s*[^;]*\*\s*4\s*;|\.\s*intaddr\s*\+\s*[^;]*\*\s*4\s*;")
MASK32 = re.compile(r"&\s*0x(?:[fF]{7}[08cC]|[fF]{6}[cCeE]0|[fF]{6}80)\b")
MEMFN = re.compile(r"MEMFN|\(void\s*\*\s*&\)|\bint\s+\w*Fn\w*\s*\[\s*4\s*\]|::\*")

# Sizes written for 4-byte pointers (s64m, docs/64bit.md 5 step 11): the size of an allocation, a clear, a copy, a
# pool's element or a file read, a buffer carve (intaddr +=) or a size variable, written as a literal (a cl struct
# size: 0x1d4, 400), a count times a literal (n * 0x34, n * 52, n * 4, n << 2) or sizeof(int) and kin. Right only
# for records and arrays without pointers: a Creature pool of 0xf40-byte elements overlapped on x86_64 (step 10).
# The function -> the indexes of its size arguments:
SIZE_ARGS = {
    "NuMemAlloc": (0,), "NuMemAllocAt": (0,), "NuMemAllocFn": (0,), "malloc": (0,), "calloc": (0, 1), "realloc": (1,),
    "MemAlloc": (0,), "MemAllocClear": (0,), "MemAllocCall": (0,), "PoolAlloc": (0,), "Alloc": (0,), "AllocLarge": (0,),
    "AISysBufferAlloc": (2,), "AIScriptAlloc": (2,), "AIScriptAllocInl": (2,), "NuGScnBufferAllocAligned": (0,),
    "NuHeapAllocAligned": (1,), "NuHeapAllocAlignedNamed": (1,), "NuScratchAlloc32": (0,), "NuScratchAlloc64": (0,),
    "VirtualStackAllocator": (0,),
    "memset": (2,), "memcpy": (2,), "memmove": (2,), "NuMemMove": (2,), "NuMemSet128": (2,),
    "NuMemBlkSize": (0,), "NuMemBlkCreateEx": (0,), "NuLstCreate": (1,),
    "NuFileRead": (2,), "NuMemFileRead": (2,), "fread": (1, 2),
    "readcfgAlloc": (0,), "Func_49f790": (0,),
}
SIZE_CALL = re.compile(r"\b(" + "|".join(SIZE_ARGS) + r")\s*\(")
SIZE_INT = re.compile(r"\bsizeof\s*\(\s*(?:(?:unsigned|signed)\s+)?(?:int|long|unsigned|u32|s32|DWORD)\s*\)")
SIZE_OF = re.compile(r"\bsizeof\s*(?:\((?:[^()]|\([^()]*\))*\)|[A-Za-z_][\w>.\-]*(?:\[[^\[\]]*\])*)")
NUM = r"(?:0x[0-9a-fA-F]+|\d+)[uUlL]*"
SIZE_MUL = re.compile(r"(?<![\w.])(" + NUM + r")\s*\*(?!\s*\()|\*\s*\(?\s*(" + NUM + r")(?![\w.])|<<\s*(\d+)\b")
SIZE_LONE = re.compile(r"\(?\s*(" + NUM + r")\s*\)?")
# A carve or a stride on a buffer's address: intaddr += 0x1400, intaddr + n * 0x80, intaddr = (...) + 0x58 (not the
# alignment's (intaddr + 15) & ~15), the same on a VARIPTR's byte pointer (ptr->s8 += 0x10); a size variable =
# n * 0x48 (charvfx.cpp's datasize)
SIZE_CARVE = re.compile(r"(?:\bintaddr|(?:->|\.)\s*[su]8)\s*(\+=|\+|=(?!=))\s*")
SIZE_VAR = re.compile(r"\b\w*(?:size|Size|SIZE|bytes|Bytes)\w*\s*[+]?=\s*([^;=][^;]*);")
# A VARIPTR's 4-byte pointer stepped by a count (ptr->u32 += n): n * 4 bytes whatever the count is of, as a carve of
# n 4-byte slots (s64r, step 17: IndexLights stepped past its cells' list pointers so, and the lists lay over them on
# x86_64). A lone ++ steps over the one int read or written there: not counted.
WORD_STEP = re.compile(r"(?:->|\.)\s*[suf]32\s*(?:\+=|-=)")
# The lines checked right on both sizes (records and arrays without pointers, byte budgets, strings): (file, a
# regex the line's text matches, why). They are listed (size32-allowed) but not counted.
SIZE32_ALLOW = [
    # game/
    ("src/game/GuiGame.cpp", r"memset\(ControlTaken, 0, 23\)", "char ControlTaken[23]"),
    ("src/game/creature.cpp", r"NuMemMove\(dirs, RTLD->dirs, 0x24\)", "NUVEC dirs[3] (floats)"),
    ("src/game/creature.cpp", r"memcpy\(CharInst, &RenderMtx, 0x40\)", "CHARINST's first member, a NUMTX (floats)"),
    ("src/game/creaturedata.cpp", r"ParseBufferPtr->intaddr \+= 4;", "the attack's float list"),
    ("src/game/creaturemgr.cpp", r"Mem->intaddr \+= NumSounds \* 4;", "short Sounds[] (4 bytes reserved a sound)"),
    ("src/game/credits.cpp", r"MAX_CREDITS \* 4;", "int m_CreditStyle[]"),
    ("src/game/cutscn.h", r"memset\(mc(?:Message|UniqueName), 0, 16\)", "char [16]"),
    ("src/game/debug.cpp", r"DebDrawData|\+ 4;$", "DebDrawData's 4 bytes (char)"),
    ("src/game/editor.cpp", r"MemAllocClear\(\(idx \+ 1\) \* 32, 16\)", "the pool's 32-byte size classes (of sizeof sizes)"),
    ("src/game/editor.cpp", r"\(char \*\)EdMem->MemAllocClear\(32, 16\)", "a 32-byte name (char)"),
    ("src/game/frontend.cpp", r"Height \* Width \* 4;", "32-bit pixels"),
    ("src/game/frontend.cpp", r"Func_49f790\(0xc60, 16\)", "six TOACFGs of 33 TOAUPGRADEINFOs (ints and a float)"),
    ("src/game/gamesys.cpp", r"0x54600", "the pad recording's bytes (PadRecBufferSize)"),
    ("src/game/levelmgr.cpp", r"TempBuffer\.intaddr \+= 2000;", "short RoomList[i] (2000 bytes)"),
    ("src/game/levelmgr.cpp", r"& ~15\) \+ 0x80;|NumAbilityHelpPoints\[i\] \* 16;", "VuVec AbilityHelpPoints[] (floats)"),
    ("src/game/levelmgr.cpp", r"memset\(&TheProfile\.ToolTips\[2\], 0, 8\)", "two of int ToolTips[53]"),
    ("src/game/main.cpp", r"NuMemAllocFn\(0x400000,", "a byte budget (docs/64bit.md 3.5's budgets), not a record"),
    ("src/game/pickup.cpp", r"& ~0x3f\) \+ 0x40;", "the halo's VuMtx (floats)"),
    ("src/game/profile.cpp", r"memset\(&DAT_006517c0->CollCannisters, 0, 8\)", "CollCannisters, CollBonCannisters (ints)"),
    ("src/game/profile.cpp", r"memset\(SavedPuzzle\[i\], 0, 12\)", "char SavedPuzzle[2][12]"),
    ("src/game/support.cpp", r"NuMemMove\(Point, .*, 16\)", "a VuVec (floats)"),
    ("src/game/support.cpp", r"MemSize = ", "a spline's points and segment data (floats, bytes); its header is "
     "BIOSPLINE_HEAD/COLLSPLINE_HEAD, sizeof where pointers are 8 bytes"),
    # gameapi/
    ("src/gameapi/DynoSDK/Engine/Island.cpp", r"NuScratchAlloc64\(0x3200\)", "VuMtx scratch (floats)"),
    ("src/gameapi/charsys/charptl.cpp", r"datasize = n \* 8;", "CHARPTLHNDL (8 bytes, no pointers)"),
    ("src/gameapi/charsys/charsfx.cpp", r"datasize = n << 4;", "CHARSFXHNDL (0x10 bytes, no pointers)"),
    ("src/gameapi/charsys/charvfx.cpp", r"datasize = n \* 0x48;", "CHARVFXHNDL (0x48 bytes: a NUMTX and ints)"),
    ("src/gameapi/edlevel/edlevel.cpp", r"0x10000", "the editor's file buffer (bytes)"),
    ("src/gameapi/edlevel/edlevel.cpp", r"ptr->s8 \+= 0x10;", "a file block's header (file data, ints)"),
    ("src/gameapi/edlevel/edregistary.cpp", r"Mtx\.m\[3\]\[0\].*0x10\)", "a matrix row (floats)"),
    ("src/gameapi/edlevel/edspline.cpp", r"ptr->s8 \+= (?:numPnts \* )?0x10;", "file data: a block's header and the "
     "file's point records (no pointers)"),
    ("src/gameapi/edtools/edfile.c", r"edfile_buffer, (?:0, )?4096\)", "char edfile_buffer[4096]"),
    ("src/gameapi/effects/objects/edpart.c", r"memset\(empty, 0, 16\)", "char empty[16]"),
    ("src/gameapi/effects/objects/part.c", r"NuMemMove\(part, &m, 0x30\)", "PART's first member, a NUMTX: three rows "
     "(floats)"),
    ("src/gameapi/gamelib/audio.c", r"ptr->intaddr \+= 0x200;", "short g_soundMap[256]"),
    ("src/gameapi/gamelib/audio.c", r"NuMemMove\(SfxBits, GlobalSfxBits, 0x80\)", "unsigned short SfxBits[64]"),
    ("src/gameapi/gamelib/debris.c", r"maxdebkeys \* 8;", "particlecollisiondata {int, unsigned int}"),
    ("src/gameapi/gamelib/edgra.c", r"EDGRA_MAX_INDIVIDUAL_CLUMPS \* sizeof\(int\);", "int IndGrassClumpsUsed[]"),
    ("src/gameapi/gamelib/edgra.c", r"0x40080|0xc000", "the matrix and vector stacks (floats)"),
    ("src/gameapi/gui/gamemenu/nuconfig.c", r"NuMemMove\(PcInputMap, PcInputDefaults, 0x180\)",
     "int PcInputMap[6][24]: four devices' rows"),
    ("src/gameapi/gui/guimaker/GuiMaker.cpp", r"ptr\.intaddr \+ 0x400;", "slack bytes after a pak"),
    ("src/gameapi/vfx/vfx_sys.c", r"buff->intaddr \+= 0x2800;", "notfound_buffer (char)"),
    # nu2api/
    ("src/nu2api/gamelib/gcutscn.c", r"buffer_size \+ 0x400;", "slack bytes after a stream buffer"),
    ("src/nu2api/gamelib/pc/saveload.c", r"fread\(&code, 4, 1, fp\)", "an int of the file"),
    ("src/nu2api/nu3d/nuanim.c", r"data\.constant, &fc\[i\], 4\)", "a float"),
    ("src/nu2api/nu3d/nudlist.c", r"^nbytes = ", "bit masks (bytes)"),
    ("src/nu2api/nu3d/nudlist.c", r"^buff->intaddr \+= 0x40;$|memset\(global_dlist_manager\.(?:material_used|"
     r"mtl_buffers_used), 0, 0x40\)", "unsigned char flags[0x40]"),
    ("src/nu2api/nu3d/nuqfnt.c", r"size = \(int\)t \+ 4 \+ 4 \*", "file data: the font block's offset and count"),
    ("src/nu2api/nu3d/nutimebar.c", r"maxslots \* sizeof\(unsigned int\)", "the time bars' unsigned int and int arrays"),
    ("src/nu2api/nu3d/pc/nudlist_pc.c", r"^buff->intaddr \+= 4;$", "the skin header's int"),
    ("src/nu2api/nu3d/pc/nulight.c", r"NuScratchAlloc32\(0x[c8]0\)", "NUVEC4 pnts (floats)"),
    ("src/nu2api/nu3d/pc/nurndr.c", r"int size = 0x204 \+ nweights \* 4;", "DEFORMERWEIGHTSARRAY (ints and floats)"),
    ("src/nu2api/nu3d/pc/nurndr.c", r"nurndr_vtxcount \* 36\)", "vertices (floats)"),
    ("src/nu2api/nu3d/pc/nurndritem.cpp", r"memset\(data, 0, 6000 \* 4\)", "vertex buffer bytes"),
    ("src/nu2api/nu3d/pc/nurndrstencil.cpp", r"size = nverts \* 16;", "vertices (floats)"),
    ("src/nu2api/nu3d/pc/nushadermanager.cpp", r"sem->unknown_04 \* 16\)", "float4 shader constants"),
    ("src/nu2api/nucore/nufile.c", r"NuFileRead\(fh, (?:&data|prehdr), [48]\)", "file data (an int, the header)"),
    ("src/nu2api/nucore/nufile.c", r"^hdr\.s32 \+= 2;$", "file data: the dat header's version and file count (ints)"),
    ("src/nu2api/nucore/nufpar.c", r"memset\(fpars\[n\]\.fbuff, 0, 0x1000\)", "char fbuff[0x1000]"),
    ("src/nu2api/nucore/numem.c", r"->mark, blk_(?:hdr|end), 12\)", "char mark[12]"),
    ("src/nu2api/nucore/numem.c", r"memset\(dest, value, count \* 16\)", "NuMemSet128's 16-byte units"),
    ("src/nu2api/nucore/nuptrblock.c", r"start\.intaddr = buff\.intaddr \+ 4;", "file data: the block's count (int)"),
    ("src/nu2api/nuwin32/d3dCalls.cpp", r"memcpy\(&v, pc_quality_after .*, 4\)", "a float"),
    ("src/nu2api/nuwin32/pcapi.cpp", r"fread\(&[lg], 4, 1, s\)", "an int of the file"),
    ("src/nu2api/nuwin32/pcapi.cpp", r"(?:\(void \*\)name|\.name, 0), 127\)", "char name[128]"),
    ("src/nu2api/nuwin32/pcapi.cpp", r"memset\(config, 0, 128\)", "PC_INPUT_CONFIG's char name[128]"),
    ("src/nu2api/nuwin32/pcapi.cpp", r"memset\(mouse\.buttons(?:_old)?, 0, 8\)", "unsigned char buttons[8]"),
    ("src/nu2api/nuwin32/pcapi.cpp", r"bindings, 0x80\)", "PC_INPUT_BINDING bindings[32] (4 bytes, no pointers)"),
    ("src/nu2api/nuwin32/pcapi.cpp", r"ptr\.intaddr \+= 16;", "a PC_QWORD (four u32)"),
    ("src/nu2api/nuwin32/pcapi.cpp", r"0x4000000", "the 64 MB heap (a byte budget, docs/64bit.md 3.5)"),
    # src/plugin/
    ("src/plugin/manifest.c", r"\(int \*\)calloc\(.*sizeof\(int\)\)", "int arrays"),
]


def _num(s):
    return int(s.rstrip("uUlL"), 0)


def _args(t, j):
    """The arguments of the call whose '(' ends at t[j - 1]: [text], split at its top-level commas."""
    depth, cur, out = 1, "", []
    for c in t[j:]:
        if c in "([":
            depth += 1
        elif c in ")]":
            depth -= 1
            if not depth:
                break
        if depth == 1 and c == ",":
            out.append(cur)
            cur = ""
        else:
            cur += c
    out.append(cur)
    return out


def _term(t, j):
    """The term of a sum that starts at t[j]: up to a top-level +, -, ;, comma or closing bracket; and the rest."""
    depth = 0
    for k in range(j, len(t)):
        c = t[k]
        if c in "([":
            depth += 1
        elif c in ")]":
            if not depth:
                return t[j:k], t[k:]
            depth -= 1
        elif not depth and c in "+-;,?:":
            return t[j:k], t[k:]
    return t[j:], ""


def _terms(e):
    """The top-level terms of a sum."""
    out, depth, cur = [], 0, ""
    for c in e:
        if c in "([":
            depth += 1
        elif c in ")]":
            depth -= 1
        if not depth and c in "+-":
            out.append(cur)
            cur = ""
        else:
            cur += c
    return out + [cur]


def carve_terms(t):
    """The sizes added to a buffer's address on a line: the term after intaddr += or intaddr + (not an alignment's
    (intaddr + 15) & ~15), and the last term of intaddr = ... + TERM."""
    for m in SIZE_CARVE.finditer(t):
        if m.group(1) == "=":
            rhs = t[m.end():].split(";")[0]
            terms = _terms(rhs)
            if len(terms) > 1 and "intaddr" not in terms[-1]:
                yield terms[-1]
            continue
        term, rest = _term(t, m.end())
        if not re.match(r"\s*\)\s*&", rest):
            yield term


def size_form(a):
    """How a size expression is written for 4-byte layouts, or None: "sizeof-int" (sizeof(int) and kin), "x-lit" (a
    count times a literal of 4 or more, n << 2 or more) or "lit" (a literal of 4 or more alone). A count times
    sizeof(T) for another T, and literals added or subtracted, are not."""
    a = a.strip()
    if SIZE_INT.search(a):
        return "sizeof-int"
    b = SIZE_OF.sub("S", a)
    for m in SIZE_MUL.finditer(b):
        if m.group(3) is not None:
            if int(m.group(3)) >= 2:
                return "x-lit"
            continue
        if "S" in re.findall(r"\b\w+\b", b) or (m.group(1) and b[:m.start()].rstrip().endswith("/")):
            continue  # n * 4 * sizeof(T): the count's factor; (n + 7) / 8 * 2
        if _num(m.group(1) or m.group(2)) >= 4:
            return "x-lit"
    m = SIZE_LONE.fullmatch(b)
    if m and _num(m.group(1)) >= 4:
        return "lit"
    return None


def size32(t):
    """A line's size written for 4-byte layouts: "CALL:FORM" (the size argument of SIZE_ARGS's CALL), "carve:FORM",
    "var:FORM" (size_form's FORMs), "carve:word" (a VARIPTR's 4-byte pointer stepped by a count: WORD_STEP) or
    None."""
    for m in SIZE_CALL.finditer(t):
        if re.search(r"(?:\b(?:void|int|NUMEMBLK|NULSTHDR|size_t)\s*\*?\s*|::|\bdefine\s+)$", t[:m.start()]):
            continue  # a declaration
        args = _args(t, m.end())
        for i in SIZE_ARGS[m.group(1)]:
            if i < len(args):
                f = size_form(args[i])
                if f:
                    return f"{m.group(1)}:{f}"
    for term in carve_terms(t):
        f = size_form(term)
        if f:
            return f"carve:{f}"
    if WORD_STEP.search(t):
        return "carve:word"
    m = SIZE_VAR.search(t)
    if m and not re.search(r"\b(?:sizeof|offsetof)\b", t[:m.start()]):
        f = size_form(m.group(1))
        if f == "x-lit" or f == "sizeof-int":
            return f"var:{f}"
    return None


def size32_allowed(f, t, allow=None):
    """The reason SIZE32_ALLOW (or allow) gives for this line of file f, or None."""
    for af, rx, why in SIZE32_ALLOW if allow is None else allow:
        if af == f and re.search(rx, t):
            return why
    return None


def sources(exts=(".c", ".cpp", ".h", ".hpp", ".inl")):
    for p in sorted(SRC.rglob("*")):
        if p.suffix.lower() in exts and p.is_file():
            yield p


def strip_comments(text):
    """Comments blanked (newlines kept), strings kept: line numbers stay right."""
    def blank(m):
        return re.sub(r"[^\n]", " ", m.group(0))
    return re.sub(r"/\*.*?\*/|//[^\n]*", blank, text, flags=re.S)


def lines(path, code_only=True):
    text = path.read_text(errors="replace")
    if code_only:
        text = strip_comments(text)
    return text.splitlines()


def rel(p):
    return p.relative_to(ROOT).as_posix()


CLANG_IF = re.compile(r"#\s*(?:ifdef\s+__clang__\b|if\s+defined\s*\(?\s*__clang__\s*\)?\s*$)")
CLANG_IFN = re.compile(r"#\s*(?:ifndef\s+__clang__\b|if\s+!\s*defined\s*\(?\s*__clang__\s*\)?\s*$)")
CL_ONLY_IF = re.compile(r"#\s*if\s+defined\s*\(?\s*_MSC_VER\s*\)?\s*&&\s*!\s*defined\s*\(?\s*__clang__\s*\)?\s*$")


def cl_only_lines(ls):
    """For each line, whether only cl compiles it: inside #ifndef __clang__ (or the like), or the #else of
    #ifdef __clang__. Other conditions count as compiled by both."""
    stack = []  # per open #if: [cl-only now, cl-only after #else]
    out = []
    for t in ls:
        s = t.strip()
        if s.startswith("#"):
            if CLANG_IF.match(s):
                stack.append([False, True])
            elif CLANG_IFN.match(s) or CL_ONLY_IF.match(s):
                stack.append([True, False])
            elif re.match(r"#\s*if", s):
                stack.append([False, False])
            elif re.match(r"#\s*elif", s) and stack:
                stack[-1] = [False, False]
            elif re.match(r"#\s*else", s) and stack:
                stack[-1] = [stack[-1][1], stack[-1][1]]
            elif re.match(r"#\s*endif", s) and stack:
                stack.pop()
        out.append(any(f[0] for f in stack))
    return out


def char_vars(ls):
    """The names a file declares as char pointers (locals, parameters, globals, char pointer cast macros), and as
    int * placeholders (extern int *DAT_...), the latter as "int:NAME"."""
    names = set()
    for t in ls:
        for m in CHAR_VAR_DECL.finditer(t):
            names.add(m.group(1) or m.group(2))
        for m in INT_PLACEHOLDER.finditer(t):
            names.add("int:" + m.group(1))
    return names


def _var_casts(t, char_names):
    """VAR_CAST matches on a char pointer variable whose sum has a constant term."""
    for m in VAR_CAST.finditer(t):
        if m.group(3) in char_names and CONST_TERM.search(m.group(4).strip()):
            yield m


def raw_kind(t, char_names=frozenset()):
    """One line's raw-offset form: "rawoff" (dereferenced), "rawaddr" (an address), "rawoff-index" (a byte offset
    as an int index) or None. Macro definitions are the caller's (raw_macro)."""
    if RAW_INLINE.search(t):
        return "rawoff"
    for m in list(RAW_INDEXED.finditer(t)) + list(CHAR_PLUS.finditer(t)) + list(CHAR_MINUS.finditer(t)):
        if DEREF_BEFORE.search(t[:m.start()]):
            return "rawoff"
    for m in _var_casts(t, char_names):
        if not (m.group(2) == "*" and m.group(1) in CHAR_TYPES) and re.search(r"\*\s*$", t[:m.start()]):
            return "rawoff"
    for m in VAR_INDEX.finditer(t):
        before = t[:m.start()].rstrip()
        if m.group(1) in char_names and not re.search(r"\w$", before):  # not a declaration (char name[0x40])
            return "rawoff"
    for m in re.finditer(r"\b(DAT_\w+)\s*\[\s*(?:0x[0-9a-fA-F]+|\d+)\s*\]", t):
        if "int:" + m.group(1) in char_names and not re.search(r"\w$", t[:m.start()].rstrip()):
            return "rawoff"
    if (RAW_ADDR.search(t) or RAW_INDEXED.search(t) or CHAR_PLUS.search(t) or CHAR_MINUS.search(t)) and not CHECK.search(t):
        return "rawaddr"
    for m in _var_casts(t, char_names):
        if m.group(1) not in CHAR_TYPES and not CHECK.search(t):
            return "rawaddr"
    if RAW_INDEX.search(t):
        return "rawoff-index"
    return None


def raw_macro(t, char_names=frozenset()):
    """The name of the macro a #define line defines, when its body is a raw form (else None)."""
    m = RAW_MACRO_DEF.search(t)
    if m:
        return m.group(1)
    m = MACRO_DEF.search(t)
    if m and raw_kind(m.group(3), char_names) in ("rawoff", "rawaddr"):
        return m.group(1)
    if m and m.group(2):
        # the offset a parameter: MTL_INT(mtl, off) (*(unsigned int *)((char *)(mtl) + (off)))
        for prm in re.findall(r"\w+", m.group(2)):
            if re.search(CHAR_BASE + r"\s*\+\s*\(?\s*" + re.escape(prm) + r"\b(?!\s*\)?\s*(?:->|\.))", m.group(3)):
                return m.group(1)
    return None


def views(ls):
    """The lines (1-based) of a struct's first member that is a pad (VIEW_PAD), past an access specifier or a
    preprocessor line after the struct's open (VIEW_SKIP)."""
    out, prev_code = set(), ""
    for i, t in enumerate(ls, 1):
        if VIEW_PAD.match(t) and STRUCT_OPEN.search(prev_code):
            out.add(i)
        if t.strip() and not (VIEW_SKIP.match(t) and STRUCT_OPEN.search(prev_code)):
            prev_code = t
    return out


def scan():
    hits = collections.defaultdict(list)  # kind -> [(file, line, text)]
    raw_macros = {}  # name -> (file, line, object-like, cl-only)
    for p in sources():
        ls = lines(p)
        cl_only = cl_only_lines(ls)
        names = char_vars(ls)
        in_union = 0
        union_buf = []
        view_at = views(ls)
        for i, t in enumerate(ls, 1):
            if i in view_at:
                hits["rawview"].append((rel(p), i, t.strip()))
                if not cl_only[i - 1]:
                    hits["rawview-port"].append((rel(p), i, t.strip()))
            if ASM.search(t):
                hits["asm"].append((rel(p), i, t.strip()))
                if not cl_only[i - 1]:
                    hits["asm-port"].append((rel(p), i, t.strip()))
            name = raw_macro(t, names) if t.lstrip().startswith("#") else None
            if name:
                obj = MACRO_DEF.search(t) is not None and MACRO_DEF.search(t).group(2) is None
                prev = raw_macros.get(name)
                raw_macros[name] = (rel(p), i, obj, cl_only[i - 1] and (prev is None or prev[3]))
                hits["rawoff-macro"].append((rel(p), i, t.strip()))
                if not cl_only[i - 1]:
                    hits["rawoff-macro-port"].append((rel(p), i, t.strip()))
            elif not t.lstrip().startswith("#"):
                kind = raw_kind(t, names)
                if kind in ("rawoff", "rawaddr"):
                    hits[kind].append((rel(p), i, t.strip()))
                    if not cl_only[i - 1]:
                        hits[kind + "-port"].append((rel(p), i, t.strip()))
                elif kind:
                    hits[kind].append((rel(p), i, t.strip()))
            if CHECK.search(t) and not CHECK_MACRO_DEF.search(t):
                hits["checks"].append((rel(p), i, t.strip()))
            if LONG.search(LONG_SKIP.sub("", t)) and not t.lstrip().startswith("#"):
                kind = "long-h" if p.suffix.lower() in (".h", ".hpp", ".inl") else "long-c"
                hits[kind].append((rel(p), i, t.strip()))
            if NEW.search(t):
                hits["new"].append((rel(p), i, t.strip()))
            if FNPTR_INT.search(t):
                hits["fnptr_int"].append((rel(p), i, t.strip()))
            if STRIDE4.search(t):
                hits["stride4"].append((rel(p), i, t.strip()))
            if MASK32.search(t):
                hits["mask32"].append((rel(p), i, t.strip()))
            if MEMFN.search(t):
                hits["memfn"].append((rel(p), i, t.strip()))
            form = size32(t)
            if form:
                hits["size32"].append((rel(p), i, t.strip()))
                why = size32_allowed(rel(p), t.strip())
                if why:
                    hits["size32-allowed"].append((rel(p), i, f"{t.strip()}  [{form}; allowed: {why}]"))
                elif not cl_only[i - 1]:
                    hits["size32-port"].append((rel(p), i, f"{t.strip()}  [{form}]"))
            # unions: collect members until the closing brace at the same depth
            if re.search(r"\bunion\b[^;()]*\{", t) and not in_union:
                in_union, union_buf, start = 1, [], i
                continue
            if in_union:
                in_union += t.count("{") - t.count("}")
                union_buf.append(t)
                if in_union <= 0:
                    body = "\n".join(union_buf)
                    has_ptr = re.search(r"\w\s*\*+\s*\w+\s*(?:\[[^\]]*\])?\s*;", body)
                    has_int = re.search(r"\b(?:unsigned\s+int|int|u32|s32|unsigned)\s+\w+\s*;", body)
                    if has_ptr and has_int:
                        name = re.search(r"\}\s*(\w+)?", union_buf[-1])
                        hits["unions"].append((rel(p), start, f"union ... }} {name.group(1) if name and name.group(1) else ''}".strip()))
                    in_union = 0
    # Uses of the raw-offset macros (an object-like one by its name alone); -port: of a macro some definition of
    # which the clang builds compile, on a line they compile.
    if raw_macros:
        fn = [n for n, v in raw_macros.items() if not v[2]]
        obj = [n for n, v in raw_macros.items() if v[2]]
        alts = []
        if fn:
            alts.append(r"\b(?:" + "|".join(map(re.escape, fn)) + r")\s*\(")
        if obj:
            alts.append(r"\b(?:" + "|".join(map(re.escape, obj)) + r")\b")
        use = re.compile("|".join(alts))
        for p in sources():
            ls = lines(p)
            cl_only = cl_only_lines(ls)
            for i, t in enumerate(ls, 1):
                m = use.search(t)
                if m and not re.match(r"\s*#\s*(?:define|undef)\b", t):
                    hits["rawoff-macro-use"].append((rel(p), i, t.strip()))
                    names_used = re.findall(r"\w+", m.group(0))
                    if not cl_only[i - 1] and any(not raw_macros[n][3] for n in names_used if n in raw_macros):
                        hits["rawoff-macro-use-port"].append((rel(p), i, t.strip()))
    return hits


def files(rows):
    return collections.Counter(f for f, _, _ in rows)


def ratchet_counts(hits):
    """{(kind, file): lines} for the ratchet's kinds."""
    return {(k, f): n for k in RATCHET for f, n in files(hits.get(k, [])).items()}


def read_baseline(path=BASELINE):
    """{(kind, file): lines} from the baseline file."""
    counts = {}
    for line in path.read_text().splitlines():
        if line and not line.startswith("#"):
            k, f, n = line.split("\t")
            counts[(k, f)] = int(n)
    return counts


def ratchet(update, force, counts, path=BASELINE, out=print):
    """--check and --update: the counts by kind and file against the baseline's. Returns the exit status."""
    name = path.relative_to(ROOT) if path.is_relative_to(ROOT) else path
    if not path.exists() and not update:
        out(f"tools/scan64.py: no baseline ({name}): --update records one")
        return 1
    base = read_baseline(path) if path.exists() else {}
    up = []
    parts = []
    for k in RATCHET:
        now = sum(n for (kk, _), n in counts.items() if kk == k)
        was = sum(n for (kk, _), n in base.items() if kk == k)
        parts.append(f"{k} {now}" + (f" (was {was})" if now != was else ""))
        if base and now > was:
            up.append(k)
    out(f"tools/scan64.py: {', '.join(parts)} lines; the baseline {name}")
    for k, f in sorted(set(counts) | set(base)) if base else []:
        n, b = counts.get((k, f), 0), base.get((k, f), 0)
        if n > b:
            out(f"  up: {k}: {f}: {b} -> {n}")
    if not update:
        if up:
            out(f"FAIL: {', '.join(up)} went up (tools/scan64.py --update --force records a decided rise)")
            return 1
        out("OK" + (": lower, tools/scan64.py --update records it" if counts != base else ""))
        return 0
    if up and not force:
        out("not recorded: the count went up (--force records it)")
        return 1
    head = ["# tools/scan64.py --check's baseline (docs/64bit.md 5): the raw-offset lines and the sizes written for",
            "# 4-byte pointers (size32-port) the port builds compile, by kind and file. Written by tools/scan64.py",
            "# --update.", "# kind\tfile\tlines"]
    path.write_text("\n".join(head + [f"{k}\t{f}\t{n}" for (k, f), n in
                                      sorted(counts.items(), key=lambda kv: (RATCHET.index(kv[0][0]), kv[0][1]))]) + "\n")
    out(f"recorded in {name}")
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--list", help="print every match of this kind")
    ap.add_argument("--out", type=Path, help="write the summary here too")
    ap.add_argument("--check", action="store_true", help="fail if a ratchet kind's count is above the baseline's")
    ap.add_argument("--update", action="store_true", help="record the ratchet kinds' counts as the baseline")
    ap.add_argument("--force", action="store_true", help="--update: record them even if a count went up")
    args = ap.parse_args()
    if args.force and not args.update:
        ap.error("--force goes with --update")
    hits = scan()
    if args.check or args.update:
        return ratchet(args.update, args.force, ratchet_counts(hits))
    if args.list:
        for f, i, t in hits.get(args.list, []):
            print(f"{f}:{i}: {t[:160]}")
        return
    out = []
    asm_files = files(hits["asm"])
    mag = set()
    for f in asm_files:
        if MAGNITUDE.search((ROOT / f).read_text(errors="replace")):
            mag.add(f)
    port_files = files(hits["asm-port"])
    out.append(f"asm: {len(hits['asm'])} lines naming __asm in {len(asm_files)} files; "
               f"{len(mag)} of them hold the VuVec magnitude sequence (mulps xmm0, xmm0); "
               f"{len(hits['asm-port'])} lines in {len(port_files)} files outside cl-only branches (asm-port)")
    for f, n in asm_files.most_common():
        port = f", {port_files[f]} outside cl-only branches" if port_files[f] else ""
        out.append(f"    {n:4d}  {f}{'  (magnitude)' if f in mag else ''}{port}")
    for k, title in [("rawoff", "raw-offset accesses written inline"),
                     ("rawoff-port", "of them outside cl-only branches"),
                     ("rawaddr", "field addresses by raw offset, not dereferenced"),
                     ("rawaddr-port", "of them outside cl-only branches"),
                     ("rawoff-index", "byte offsets used as array indexes ([0x.. / 4])"),
                     ("rawoff-macro", "raw-offset macros defined"),
                     ("rawoff-macro-port", "of them outside cl-only branches"),
                     ("rawoff-macro-use", "lines using a raw-offset macro"),
                     ("rawoff-macro-use-port", "of them using one the clang builds define, outside cl-only branches"),
                     ("rawview", "structs that begin with a pad (views of another type)"),
                     ("rawview-port", "of them outside cl-only branches"),
                     ("checks", "layout-check lines"),
                     ("long-h", "lines with `long` in headers"),
                     ("long-c", "lines with `long` in .c/.cpp"),
                     ("new", "operator new/delete with an unsigned int size"),
                     ("unions", "unions of a pointer and a 32-bit int"),
                     ("fnptr_int", "function pointers cast to int (heuristic)"),
                     ("stride4", "buffer carves of N * 4 bytes (pointer arrays among them)"),
                     ("mask32", "32-bit address masks (& 0xfffffff0)"),
                     ("memfn", "pointer-to-member tricks"),
                     ("size32", "sizes written as literals or sizeof(int) (allocations, clears, copies, carves)"),
                     ("size32-allowed", "of them checked right on both sizes (SIZE32_ALLOW)"),
                     ("size32-port", "of them the clang builds compile, not allowed (the ratchet's)")]:
        rows = hits[k]
        fc = files(rows)
        out.append(f"{k}: {len(rows)} {title} in {len(fc)} files")
        for f, n in fc.most_common(12):
            out.append(f"    {n:4d}  {f}")
        if len(fc) > 12:
            out.append(f"    ... {len(fc) - 12} more files")
    text = "\n".join(out) + "\n"
    if args.out:
        args.out.parent.mkdir(parents=True, exist_ok=True)
        args.out.write_text(text)
    sys.stdout.write(text)


if __name__ == "__main__":
    sys.exit(main())
