#include "lev.h"
#include "gamesys.h"
#include "cutscn.h"
#include <stdio.h>

extern "C" {
#include "nustring.h"
#include "nufpar.h"
#include "nufile.h"
}

/* game/readcfg.cpp (PC 0x49f760-0x49fab0): the CFG reader's data pool and helpers. */

extern VARIPTR *ParseBufferPtr;
extern VARIPTR ParseBufferEnd;

/* The pool the CFG data is built in, and how much of it is used. */
// GLOBAL: BIONICLE 0x654808
static char DataPool[0x1b800];

// GLOBAL: BIONICLE 0x670010
static int DataPoolUsed;

/* The pool position a level started at (-1: not marked yet). */
// GLOBAL: BIONICLE 0x605ba0
static int DataPoolMark = -1;

// FUNCTION: BIONICLE 0x49f760
int CurrentDataPoolUsed() {
    return DataPoolUsed;
}

// FUNCTION: BIONICLE 0x49f770
void DataPoolNewLevel() {
    if (DataPoolMark == -1) {
        DataPoolMark = DataPoolUsed;
    } else {
        DataPoolUsed = DataPoolMark;
    }
}

/* PS2: readcfgAlloc (the PC inlines it into readcfgStringAlloc). */
static __inline void *readcfgAlloc(int Size, int Align) {
    int align_off;

    align_off = (Align - (DataPoolUsed & (Align - 1))) & (Align - 1);
    if (DataPoolUsed + align_off + Size < 0x1b800) {
        DataPoolUsed += align_off + Size;
        return &DataPool[DataPoolUsed - Size];
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x49f790
void *Func_49f790(int Size, int Align) {
    return readcfgAlloc(Size, Align);
}

// FUNCTION: BIONICLE 0x49f7d0
char *readcfgStringAllocBuff(char *String, VARIPTR *Buff, VARIPTR End) {
    int Size;
    bh_uintptr_t NextIntAddr;
    char *rv;

    Size = NuStrLen(String) + 1;
    rv = Buff->s8;
    NextIntAddr = Buff->intaddr + Size;
    if (NextIntAddr < End.intaddr) {
        Buff->intaddr = NextIntAddr;
        NuStrCpy(rv, String);
        return rv;
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x49f810
char *readcfgStringAlloc(char *String) {
    char *rv;
    int size;

    size = NuStrLen(String) + 1;
    rv = (char *)readcfgAlloc(size, 1);
    if (rv != NULL) {
        NuStrCpy(rv, String);
    }
    return rv;
}

/* PS2: the main CFG table's keyword handlers, each only a call of the other file's function
 * (they compile to a bare jmp). */
// FUNCTION: BIONICLE 0x49f860
static void xLevel(NUFPAR *Fp) {
    DefineLevel(Fp);
}

// FUNCTION: BIONICLE 0x49f870
static void xWeaponStuff(NUFPAR *Fp) {
    DefineWeaponStuff(Fp);
}

// FUNCTION: BIONICLE 0x49f880
static void xReadUpgradeCFG(NUFPAR *Fp) {
    DefineUpgradeStuff(Fp);
}

// FUNCTION: BIONICLE 0x49f890
static void xLevelsAvail(NUFPAR *Fp) {
    DefineLevelsAvail(Fp);
}

// FUNCTION: BIONICLE 0x49f8a0
static void xGlobal(NUFPAR *Fp) {
    DefineGlobal(Fp);
}

// FUNCTION: BIONICLE 0x49f8b0
static void xUnlockBonusBegin(NUFPAR *Fp) {
    DefineUnlockBonus(Fp);
}

// FUNCTION: BIONICLE 0x49f8c0
static void xCharacterAttrib(NUFPAR *Fp) {
    DefineCharacterAttribs(Fp);
}

/* The keywords of the main CFG (PS2 cfgtab_main). */
// GLOBAL: BIONICLE 0x605ba8
static NUFPCOMJMP cfgtab_Include[11] = {
    {"INCLUDE", readcfgInclude},
    // STRING: BIONICLE 0x5d2af0
    {"LEVEL", xLevel},
    // STRING: BIONICLE 0x5d56bc
    {"LEVELSAVAIL", xLevelsAvail},
    // STRING: BIONICLE 0x5d56ac
    {"CHARACTERATTRIB", xCharacterAttrib},
    // STRING: BIONICLE 0x5d569c
    {"CUTSCENELIST", CutSceneManager::xfnCutsceneList},
    // STRING: BIONICLE 0x5d5694
    {"SHOPCFG", xReadUpgradeCFG},
    // STRING: BIONICLE 0x5d5688
    {"WEAPONSTUFF", xWeaponStuff},
    // STRING: BIONICLE 0x5d5680
    {"GLOBAL", xGlobal},
    {"CREATURE", CreatureData::xCreature},
    // STRING: BIONICLE 0x5d566c
    {"UNLOCKBONUSBEGIN", xUnlockBonusBegin},
    {0, 0},
};

/* PS2: ParseCFG(Name, Table). */
// FUNCTION: BIONICLE 0x49f8d0
int Func_49f8d0(char *File, NUFPCOMJMP *Table) {
    NUFPAR *Fp;

    Fp = NuFParCreate(File);
    if (Fp != NULL) {
        NuFParPushCom(Fp, Table);
        while (NuFParGetLine(Fp) != 0) {
            NuFParGetWord(Fp);
            NuFParInterpretWord(Fp);
        }
        NuFParDestroy(Fp);
        return 1;
    }
    return 0;
}

/* PS2: ParseCFG(Name, Table, Data), the same with a context pointer for the handlers. */
// FUNCTION: BIONICLE 0x49f930
int ParseCFGCtx(char *File, NUFPCOMJMPCTX *Table, void *Data) {
    NUFPAR *Fp;

    Fp = NuFParCreate(File);
    if (Fp != NULL) {
        NuFParPushCom(Fp, (NUFPCOMJMP *)Table);
        while (NuFParGetLine(Fp) != 0) {
            NuFParGetWord(Fp);
            NuFParInterpretWordCTX(Fp, Data);
        }
        NuFParDestroy(Fp);
        return 1;
    }
    return 0;
}

/* The condensed CFG ("<name>c"): loaded into the top of the buffer and parsed from memory. */
// GLOBAL: BIONICLE 0x670014
static int condensed;

// FUNCTION: BIONICLE 0x49f990
int Func_49f990(VARIPTR *Buffer, VARIPTR End, char *File) {
    char name[256];
    NUFILE fh;
    NUFPAR *Fp;
    bh_uintptr_t mem; /* an address */
    int size;

    sprintf(name, "%sc", File);
    mem = (End.intaddr - 0xaeff1) & ~(bh_uintptr_t)0xf;
    size = NuFileLoadBuffer(name, (void *)mem, 0xaf000);
    fh = NuMemFileOpen((void *)mem, size, (NUFILEMODE)0);
    Fp = NuFParOpen(fh);
    ParseBufferPtr = Buffer;
    ParseBufferEnd.intaddr = mem;
    condensed = 1;
    NuFParPushCom(Fp, cfgtab_Include);
    while (NuFParGetLine(Fp) != 0) {
        NuFParGetWord(Fp);
        NuFParInterpretWord(Fp);
    }
    condensed = 0;
    NuFParDestroy(Fp);
    NuFileClose(fh);
    return 1;
}

/* PS2: ReadCFG(Ptr, End, Name), reading a file that INCLUDEs the others. */
// FUNCTION: BIONICLE 0x49fa80
void Func_49fa80(VARIPTR *Buffer, VARIPTR End, char *File) {
    ParseBufferPtr = Buffer;
    ParseBufferEnd = End;
    Func_49f8d0(File, cfgtab_Include);
}

/* PS2: xInclude. */
// FUNCTION: BIONICLE 0x49fab0
void readcfgInclude(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    NuFParSuspend(Fp);
    Func_49f8d0(Fp->wbuff, Fp->comstack.jmp[Fp->compos]);
    NuFParResume(Fp);
}

/* PS2: xInclude(Fp, Data), the INCLUDE of the character files' table. */
// FUNCTION: BIONICLE 0x49faf0
void readcfgIncludeCtx(NUFPAR *Fp, void *Data) {
    NuFParGetWord(Fp);
    NuFParSuspend(Fp);
    ParseCFGCtx(Fp->wbuff, Fp->comstack.jmp_ctx[Fp->compos], Data);
    NuFParResume(Fp);
}
