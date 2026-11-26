#include "gamesys.h"
#include "support.h"
#include "charsys/charbase.h"
#include "lev.h"
#include <string.h>

extern "C" {
#include "nufpar.h"
#include "nustring.h"
}

/* game/charattrib.cpp (PS2: Bionicle.ps2/charattrib.cpp, PC 0x4038b0-0x405380): the callbacks
 * of the character attribute files (CHARACTER, TOYBODYCHAR, Begin, RadiusXZ, ...). */

extern NUFPCOMJMP cfgtab_CharInclude[10];
extern NAMEID ToyAnimNames[];
extern NAMEID CharNames[];
extern VARIPTR *ParseBufferPtr;
extern TOYATTRIB DAT_0063a2f8[2];
extern CHARACTERATTRIB DAT_0063a7c0[6];

/* The toy attributes the character definition being read goes to. */
// GLOBAL: BIONICLE 0x63a7ac
static TOYATTRIB *CurrentToyAttrib;

/* The character attributes being filled by the file, and the weapon the cutscenes go to. */
// GLOBAL: BIONICLE 0x63a7b8
static CHARACTERATTRIB *CurrentChar;
// GLOBAL: BIONICLE 0x63a2f0
static int CurrentWeaponIndx;
// GLOBAL: BIONICLE 0x63a7b4
static int CurrentCutsceneIndx;
/* How many CHAR_PIRAKA_EARTH entries were read (volatile: the original counts through load, inc, store). */
// GLOBAL: BIONICLE 0x63a7a8
volatile int NumPirakaEarth;

/* PS2: the shared ParseCFG, here as the file's own copy. */
// FUNCTION: BIONICLE 0x404020
static int ParseCharCFG(char *File, NUFPCOMJMP *Table) {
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

// FUNCTION: BIONICLE 0x4038c0
void fnCharAttribCharacter(NUFPAR *Fp) {
    VARIPTR NoEnd;
    VARIPTR *Ptr;

    NuFParGetWord(Fp);
    NoEnd.intaddr = 0;
    Ptr = (VARIPTR *)NoEnd.intaddr;
    if (CurrentToyAttrib != NULL) {
        CurrentToyAttrib->CharDef = charbaseDefineCharacterByName(Fp, Fp->wbuff, Ptr, NoEnd);
    }
}

/* An integer word of the current line (0 when there is none). */
// FUNCTION: BIONICLE 0x403900
int GetAttribInt(NUFPAR *Fp) {
    float v = 0.0f;

    NuFParGetWord(Fp);
    if (*Fp->wbuff != '\0') {
        v = (float)NuAToI(Fp->wbuff);
    }
    return (int)v;
}

// FUNCTION: BIONICLE 0x403950
void fnCharAttribBegin(NUFPAR *Fp) {
    int Id;
    int i;
    WEAPATTRIB *w;

    NuFParGetWord(Fp);
    Id = ConvertNameToId(CharNames, Fp->wbuff);
    if (Id != -1) {
        CurrentChar = &DAT_0063a7c0[Id];
        CurrentChar->Type = Id;
        CurrentChar->Name = readcfgStringAlloc(Fp->wbuff);
        // STRING: BIONICLE 0x5c7970
        if (NuStrICmp(CurrentChar->Name, "CHAR_PIRAKA_EARTH") == 0) {
            NumPirakaEarth++;
        }
        CurrentChar->TurnSpeed = 1.0f;
        w = (WEAPATTRIB *)((char *)CurrentChar + 0x2b0);
        for (i = 3; i != 0; i--, w++) {
            w->ShotsPerRound = 1;
            w->Magnify = 1.0f;
            w->Spread = 0.0f;
            w->NewHeat[0] = 0.0f;
            w->NewHeat[1] = 0.0f;
            w->Hot = 1.0f;
            w->Cool = 0.0f;
            w->NewFireDelay[0] = 0.1f;
            w->NewFireDelay[1] = 0.1f;
            w->FireInitialDelay = 0.0f;
            w->MuzzleFadeScale = 10000.0f;
            w->MuzzleAngDelta = 0.0f;
            w->MuzzleAngOffset = 0.5f;
            w->WeaponAimType = -1;
            w->RecoilType = 0;
            w->RecoilValue = 2.0f;
            w->RecoilThresh = 1.0f;
        }
    } else {
        CurrentChar = NULL;
    }
}

// FUNCTION: BIONICLE 0x403f50
void fnCharAttribHudType(NUFPAR *Fp) {
    if (CurrentChar != NULL) {
        CurrentChar->HudType = GetAttribInt(Fp);
    }
}

// FUNCTION: BIONICLE 0x404120
void fnCharAttribToyBody(NUFPAR *fp) {
    NAMEID *NameId;
    int i;

    CurrentToyAttrib = &DAT_0063a2f8[0];
    NuFParGetWord(fp);
    NuFParSuspend(fp);
    ParseCharCFG(fp->wbuff, cfgtab_CharInclude);
    NuFParResume(fp);
    CurrentToyAttrib = NULL;
    NameId = ToyAnimNames;
    if (DAT_0063a2f8[0].CharDef != NULL) {
        for (i = 0; i < 149; i++) {
            DAT_0063a2f8[0].Anim[i] = -1;
        }
        while (NameId->Name != NULL) {
            if (NameId->Id >= 0) {
                DAT_0063a2f8[0].Anim[NameId->Id] = charbaseFindAnimStateByDef(DAT_0063a2f8[0].CharDef, NameId->Name);
            }
            NameId++;
        }
    }
}

// FUNCTION: BIONICLE 0x404260
void fnCharAttribPirakaBody(NUFPAR *fp) {
    NAMEID *NameId;
    int i;

    CurrentToyAttrib = &DAT_0063a2f8[1];
    NuFParGetWord(fp);
    NuFParSuspend(fp);
    ParseCharCFG(fp->wbuff, cfgtab_CharInclude);
    NuFParResume(fp);
    CurrentToyAttrib = NULL;
    NameId = ToyAnimNames;
    if (DAT_0063a2f8[1].CharDef != NULL) {
        for (i = 0; i < 149; i++) {
            DAT_0063a2f8[1].Anim[i] = -1;
        }
        while (NameId->Name != NULL) {
            if (NameId->Id >= 0) {
                DAT_0063a2f8[1].Anim[NameId->Id] = charbaseFindAnimStateByDef(DAT_0063a2f8[1].CharDef, NameId->Name);
            }
            NameId++;
        }
    }
}

// FUNCTION: BIONICLE 0x404860
void fnCharAttribNumCutscenes(NUFPAR *fp) {
    int numCut;
    WEAPATTRIB *weap;

    CurrentWeaponIndx = NuFParGetInt(fp);
    numCut = NuFParGetInt(fp);
    weap = (WEAPATTRIB *)((char *)CurrentChar + 0x2b0) + CurrentWeaponIndx;
    weap->NumCutscenes = numCut;
    if (numCut != 0) {
        weap->CharacterName = (void *)((ParseBufferPtr->intaddr + 0xf) & 0xfffffff0);
        ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 0xf) & 0xfffffff0;
        ParseBufferPtr->intaddr += numCut * 4;
        weap->SceneName = (void *)((ParseBufferPtr->intaddr + 0xf) & 0xfffffff0);
        ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 0xf) & 0xfffffff0;
        ParseBufferPtr->intaddr += numCut * 4;
        weap->CutsceneName = (void *)((ParseBufferPtr->intaddr + 0xf) & 0xfffffff0);
        ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 0xf) & 0xfffffff0;
        ParseBufferPtr->intaddr += numCut * 4;
        weap->CutRefName = (void *)((ParseBufferPtr->intaddr + 0xf) & 0xfffffff0);
        ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 0xf) & 0xfffffff0;
        ParseBufferPtr->intaddr += numCut * 4;
        memset(weap->CharacterName, 0, numCut * 4);
        memset(weap->SceneName, 0, numCut * 4);
        memset(weap->CutsceneName, 0, numCut * 4);
        memset(weap->CutRefName, 0, numCut * 4);
    }
    CurrentCutsceneIndx = 0;
}
