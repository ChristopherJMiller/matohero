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
extern NUFPCOMJMP cfgtab_CharAttrib[59];
extern NAMEID ToyAnimNames[];
extern NAMEID CharNames[];
extern VARIPTR *ParseBufferPtr;
extern TOYATTRIB DAT_0063a2f8[2];
extern CHARACTERATTRIB DAT_0063a7c0[13];

/* The toy attributes the character definition being read goes to. */
// GLOBAL: BIONICLE 0x63a7ac
TOYATTRIB *CurrentToyAttrib;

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
        w = CurrentChar->NewWeaponAttrib;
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

    CurrentWeaponIndx = NuFParGetInt(fp);
    numCut = NuFParGetInt(fp);
    CurrentChar->NewWeaponAttrib[CurrentWeaponIndx].NumCutscenes = numCut;
    if (numCut != 0) {
        CurrentChar->NewWeaponAttrib[CurrentWeaponIndx].CharacterName = (void *)((ParseBufferPtr->intaddr + 0xf) & ~(bh_uintptr_t)0xf);
        ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 0xf) & ~(bh_uintptr_t)0xf;
        ParseBufferPtr->intaddr += numCut * (int)sizeof(char *);
        CurrentChar->NewWeaponAttrib[CurrentWeaponIndx].SceneName = (void *)((ParseBufferPtr->intaddr + 0xf) & ~(bh_uintptr_t)0xf);
        ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 0xf) & ~(bh_uintptr_t)0xf;
        ParseBufferPtr->intaddr += numCut * (int)sizeof(char *);
        CurrentChar->NewWeaponAttrib[CurrentWeaponIndx].CutsceneName = (void *)((ParseBufferPtr->intaddr + 0xf) & ~(bh_uintptr_t)0xf);
        ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 0xf) & ~(bh_uintptr_t)0xf;
        ParseBufferPtr->intaddr += numCut * (int)sizeof(char *);
        CurrentChar->NewWeaponAttrib[CurrentWeaponIndx].CutRefName = (void *)((ParseBufferPtr->intaddr + 0xf) & ~(bh_uintptr_t)0xf);
        ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 0xf) & ~(bh_uintptr_t)0xf;
        ParseBufferPtr->intaddr += numCut * (int)sizeof(char *);
        memset(CurrentChar->NewWeaponAttrib[CurrentWeaponIndx].CharacterName, 0, numCut * (int)sizeof(char *));
        memset(CurrentChar->NewWeaponAttrib[CurrentWeaponIndx].SceneName, 0, numCut * (int)sizeof(char *));
        memset(CurrentChar->NewWeaponAttrib[CurrentWeaponIndx].CutsceneName, 0, numCut * (int)sizeof(char *));
        memset(CurrentChar->NewWeaponAttrib[CurrentWeaponIndx].CutRefName, 0, numCut * (int)sizeof(char *));
    }
    CurrentCutsceneIndx = 0;
}

// FUNCTION: BIONICLE 0x403a50
void fnCharAttribEnd(NUFPAR *fp) {
    if (CurrentChar != NULL) {
        CurrentChar = NULL;
    }
}

// FUNCTION: BIONICLE 0x403a70
void fnCharAttribRadiusXZ(NUFPAR *fp) {
    float val;

    if (CurrentChar != NULL) {
        val = 0.0f;
        NuFParGetWord(fp);
        if (*fp->wbuff != '\0') {
            val = NuAToF(fp->wbuff);
        }
        CurrentChar->RadiusXZ = val;
    }
}

// FUNCTION: BIONICLE 0x403ad0
void fnCharAttribStandHeight(NUFPAR *fp) {
    float val;

    if (CurrentChar != NULL) {
        val = 0.0f;
        NuFParGetWord(fp);
        if (*fp->wbuff != '\0') {
            val = NuAToF(fp->wbuff);
        }
        CurrentChar->StandHeight = val;
    }
}

// FUNCTION: BIONICLE 0x403b30
void fnCharAttribCrouchHeight(NUFPAR *fp) {
    float val;

    if (CurrentChar != NULL) {
        val = 0.0f;
        NuFParGetWord(fp);
        if (*fp->wbuff != '\0') {
            val = NuAToF(fp->wbuff);
        }
        CurrentChar->CrouchHeight = val;
    }
}

// FUNCTION: BIONICLE 0x403b90
void fnCharAttribWalkSpeed(NUFPAR *fp) {
    float val;

    if (CurrentChar != NULL) {
        val = 0.0f;
        NuFParGetWord(fp);
        if (*fp->wbuff != '\0') {
            val = NuAToF(fp->wbuff);
        }
        CurrentChar->WalkSpeed = val;
    }
}

// FUNCTION: BIONICLE 0x403bf0
void fnCharAttribSideStepSpeed(NUFPAR *fp) {
    float val;

    if (CurrentChar != NULL) {
        val = 0.0f;
        NuFParGetWord(fp);
        if (*fp->wbuff != '\0') {
            val = NuAToF(fp->wbuff);
        }
        CurrentChar->SideStepSpeed = val;
    }
}

// FUNCTION: BIONICLE 0x403c50
void fnCharAttribTurnSpeed(NUFPAR *fp) {
    float val;

    if (CurrentChar != NULL) {
        val = 0.0f;
        NuFParGetWord(fp);
        if (*fp->wbuff != '\0') {
            val = NuAToF(fp->wbuff);
        }
        CurrentChar->TurnSpeed = val;
    }
}

// FUNCTION: BIONICLE 0x403cb0
void fnCharAttribGlideSpeed(NUFPAR *fp) {
    float val;

    if (CurrentChar != NULL) {
        val = 0.0f;
        NuFParGetWord(fp);
        if (*fp->wbuff != '\0') {
            val = NuAToF(fp->wbuff);
        }
        CurrentChar->GlideSpeed = val;
    }
}

// FUNCTION: BIONICLE 0x403d10
void fnCharAttribGlideYSpeed(NUFPAR *fp) {
    float val;

    if (CurrentChar != NULL) {
        val = 0.0f;
        NuFParGetWord(fp);
        if (*fp->wbuff != '\0') {
            val = NuAToF(fp->wbuff);
        }
        CurrentChar->GlideYSpeed = val;
    }
}

// FUNCTION: BIONICLE 0x403d70
void fnCharAttribJumpYSpeed(NUFPAR *fp) {
    float val;

    if (CurrentChar != NULL) {
        val = 0.0f;
        NuFParGetWord(fp);
        if (*fp->wbuff != '\0') {
            val = NuAToF(fp->wbuff);
        }
        CurrentChar->JumpYSpeed = val;
    }
}

// FUNCTION: BIONICLE 0x403dd0
void fnCharAttribSineMoveMagX(NUFPAR *fp) {
    float val;

    if (CurrentChar != NULL) {
        val = 0.0f;
        NuFParGetWord(fp);
        if (*fp->wbuff != '\0') {
            val = NuAToF(fp->wbuff);
        }
        CurrentChar->SineMoveMagX = val;
    }
}

// FUNCTION: BIONICLE 0x403e30
void fnCharAttribSineMoveMagY(NUFPAR *fp) {
    float val;

    if (CurrentChar != NULL) {
        val = 0.0f;
        NuFParGetWord(fp);
        if (*fp->wbuff != '\0') {
            val = NuAToF(fp->wbuff);
        }
        CurrentChar->SineMoveMagY = val;
    }
}

// FUNCTION: BIONICLE 0x403e90
void fnCharAttribSineMovePeriodX(NUFPAR *fp) {
    float val;

    if (CurrentChar != NULL) {
        val = 0.0f;
        NuFParGetWord(fp);
        if (*fp->wbuff != '\0') {
            val = NuAToF(fp->wbuff);
        }
        CurrentChar->SineMovePeriodX = val;
    }
}

// FUNCTION: BIONICLE 0x403ef0
void fnCharAttribSineMovePeriodY(NUFPAR *fp) {
    float val;

    if (CurrentChar != NULL) {
        val = 0.0f;
        NuFParGetWord(fp);
        if (*fp->wbuff != '\0') {
            val = NuAToF(fp->wbuff);
        }
        CurrentChar->SineMovePeriodY = val;
    }
}

// FUNCTION: BIONICLE 0x403fc0
void fnCharAttribFOV(NUFPAR *fp) {
    float val;

    if (CurrentChar != NULL) {
        val = 0.0f;
        NuFParGetWord(fp);
        if (*fp->wbuff != '\0') {
            val = NuAToF(fp->wbuff);
        }
        CurrentChar->FOV = val * 0.017453292f;
    }
}

/* The line of the file the TOYBODYCHAR/FACECHAR/... block began on. */
// GLOBAL: BIONICLE 0x63a7b0
static int CurrentBlockLine;

// FUNCTION: BIONICLE 0x404080
void fnCharAttribToyBodyBegin(NUFPAR *fp) {
    CurrentToyAttrib = &DAT_0063a2f8[0];
    CurrentBlockLine = fp->line_num;
    NuFParPushCom(fp, cfgtab_CharInclude);
}

// FUNCTION: BIONICLE 0x4040b0
void fnCharAttribToyBodyEnd(NUFPAR *fp) {
    NAMEID *NameId;
    int i;

    NuFParPopCom(fp);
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

// FUNCTION: BIONICLE 0x4041c0
void fnCharAttribPirakaBodyBegin(NUFPAR *fp) {
    CurrentToyAttrib = &DAT_0063a2f8[1];
    CurrentBlockLine = fp->line_num;
    NuFParPushCom(fp, cfgtab_CharInclude);
}

// FUNCTION: BIONICLE 0x4041f0
void fnCharAttribPirakaBodyEnd(NUFPAR *fp) {
    NAMEID *NameId;
    int i;

    NuFParPopCom(fp);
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

// FUNCTION: BIONICLE 0x403f80
void fnCharAttribHudBorderName(NUFPAR *fp) {
    if (CurrentChar != NULL) {
        NuFParGetWord(fp);
        CurrentChar->HudBorderName = readcfgStringAlloc(fp->wbuff);
    }
}

extern NAMEID FaceAnimNames[];

#define FACEATTRIB_OF(c) (&(c)->FaceAttrib)
#define SPINEATTRIB_OF(c) (&(c)->SpineAttrib)

// FUNCTION: BIONICLE 0x404300
void fnCharAttribFace(NUFPAR *fp) {
    NAMEID *NameId;
    int i;

    if (CurrentChar != NULL) {
        CurrentToyAttrib = (TOYATTRIB *)FACEATTRIB_OF(CurrentChar);
        NuFParGetWord(fp);
        NuFParSuspend(fp);
        ParseCharCFG(fp->wbuff, cfgtab_CharInclude);
        NuFParResume(fp);
        NameId = FaceAnimNames;
        CurrentToyAttrib = NULL;
        if (FACEATTRIB_OF(CurrentChar)->CharDef != NULL) {
            for (i = 0; i < 15; i++) {
                FACEATTRIB_OF(CurrentChar)->Anim[i] = -1;
            }
            while (NameId->Name != NULL) {
                if (NameId->Id >= 0) {
                    FACEATTRIB_OF(CurrentChar)->Anim[NameId->Id] = charbaseFindAnimStateByDef(FACEATTRIB_OF(CurrentChar)->CharDef, NameId->Name);
                }
                NameId++;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x404410
void fnCharAttribFaceBegin(NUFPAR *fp) {
    if (CurrentChar != NULL) {
        CurrentToyAttrib = (TOYATTRIB *)FACEATTRIB_OF(CurrentChar);
        CurrentBlockLine = fp->line_num;
        NuFParPushCom(fp, cfgtab_CharInclude);
    }
}

// FUNCTION: BIONICLE 0x404450
void fnCharAttribFaceEnd(NUFPAR *fp) {
    NAMEID *NameId;
    int i;

    NuFParPopCom(fp);
    CurrentToyAttrib = NULL;
    NameId = FaceAnimNames;
    if (FACEATTRIB_OF(CurrentChar)->CharDef != NULL) {
        for (i = 0; i < 15; i++) {
            FACEATTRIB_OF(CurrentChar)->Anim[i] = -1;
        }
        while (NameId->Name != NULL) {
            if (NameId->Id >= 0) {
                FACEATTRIB_OF(CurrentChar)->Anim[NameId->Id] = charbaseFindAnimStateByDef(FACEATTRIB_OF(CurrentChar)->CharDef, NameId->Name);
            }
            NameId++;
        }
    }
}

// FUNCTION: BIONICLE 0x404520
void fnCharAttribSpine(NUFPAR *fp) {
    if (CurrentChar != NULL) {
        CurrentToyAttrib = (TOYATTRIB *)SPINEATTRIB_OF(CurrentChar);
        NuFParGetWord(fp);
        NuFParSuspend(fp);
        ParseCharCFG(fp->wbuff, cfgtab_CharInclude);
        NuFParResume(fp);
        CurrentToyAttrib = NULL;
        if (SPINEATTRIB_OF(CurrentChar)->CharDef != NULL) {
            SPINEATTRIB_OF(CurrentChar)->DefaultAnim = charbaseFindAnimStateByDef(SPINEATTRIB_OF(CurrentChar)->CharDef, "Idle");
        }
    }
}

// FUNCTION: BIONICLE 0x4045a0
void fnCharAttribSpineBegin(NUFPAR *fp) {
    if (CurrentChar != NULL) {
        CurrentToyAttrib = (TOYATTRIB *)SPINEATTRIB_OF(CurrentChar);
        CurrentBlockLine = fp->line_num;
        NuFParPushCom(fp, cfgtab_CharInclude);
    }
}

// FUNCTION: BIONICLE 0x4045e0
void fnCharAttribSpineEnd(NUFPAR *fp) {
    NuFParPopCom(fp);
    CurrentToyAttrib = NULL;
    if (SPINEATTRIB_OF(CurrentChar)->CharDef != NULL) {
        SPINEATTRIB_OF(CurrentChar)->DefaultAnim = charbaseFindAnimStateByDef(SPINEATTRIB_OF(CurrentChar)->CharDef, "Idle");
    }
}

extern NAMEID ToyWeapAnimList[];

/* A float word of the current line (0 when there is none; PS2: fnGetFloat, inlined). */
inline float GetAttribFloat(NUFPAR *fp) {
    float val = 0.0f;

    NuFParGetWord(fp);
    if (*fp->wbuff != '\0') {
        val = NuAToF(fp->wbuff);
    }
    return val;
}

#define CHARWEAP(i) (CurrentChar->NewWeaponAttrib[i])

// FUNCTION: BIONICLE 0x404630
void fnCharAttribToyWeapon(NUFPAR *fp) {
    NAMEID *NameId;
    int i;

    if (CurrentChar != NULL) {
        CurrentToyAttrib = (TOYATTRIB *)&CHARWEAP(0);
        NuFParGetWord(fp);
        NuFParSuspend(fp);
        ParseCharCFG(fp->wbuff, cfgtab_CharInclude);
        NuFParResume(fp);
        CurrentToyAttrib = NULL;
        NameId = ToyWeapAnimList;
        if (CHARWEAP(0).CharDef != NULL) {
            for (i = 0; i < 8; i++) {
                CHARWEAP(0).Anim[i] = -1;
            }
            while (NameId->Name != NULL) {
                if (NameId->Id >= 0) {
                    CHARWEAP(0).Anim[NameId->Id] = charbaseFindAnimStateByDef(CHARWEAP(0).CharDef, NameId->Name);
                }
                NameId++;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x404710
void fnCharAttribToyWeaponNew(NUFPAR *fp) {
    NAMEID *NameId;
    int i;
    int CurrentWeaponIndx;

    if (CurrentChar != NULL) {
        CurrentWeaponIndx = NuFParGetInt(fp);
        CurrentToyAttrib = (TOYATTRIB *)&CHARWEAP(CurrentWeaponIndx);
        NuFParGetWord(fp);
        NuFParSuspend(fp);
        ParseCharCFG(fp->wbuff, cfgtab_CharInclude);
        NuFParResume(fp);
        CurrentToyAttrib = NULL;
        NameId = ToyWeapAnimList;
        if (CHARWEAP(CurrentWeaponIndx).CharDef != NULL) {
            for (i = 0; i < 8; i++) {
                CHARWEAP(CurrentWeaponIndx).Anim[i] = -1;
            }
            while (NameId->Name != NULL) {
                if (NameId->Id >= 0) {
                    CHARWEAP(CurrentWeaponIndx).Anim[NameId->Id] = charbaseFindAnimStateByDef(CHARWEAP(CurrentWeaponIndx).CharDef, NameId->Name);
                }
                NameId++;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x404810
void fnCharAttribToyWeaponNewBegin(NUFPAR *fp) {
    if (CurrentChar != NULL) {
        CurrentWeaponIndx = NuFParGetInt(fp);
        CurrentToyAttrib = (TOYATTRIB *)&CHARWEAP(CurrentWeaponIndx);
        CurrentBlockLine = fp->line_num;
        NuFParPushCom(fp, cfgtab_CharInclude);
    }
}

// FUNCTION: BIONICLE 0x4049c0
void fnCharAttribToyWeaponNewEnd(NUFPAR *fp) {
    NAMEID *NameId;
    int i;

    NuFParPopCom(fp);
    CurrentToyAttrib = NULL;
    NameId = ToyWeapAnimList;
    if (CHARWEAP(CurrentWeaponIndx).CharDef != NULL) {
        for (i = 0; i < 8; i++) {
            CHARWEAP(CurrentWeaponIndx).Anim[i] = -1;
        }
        while (NameId->Name != NULL) {
            if (NameId->Id >= 0) {
                CHARWEAP(CurrentWeaponIndx).Anim[NameId->Id] = charbaseFindAnimStateByDef(CHARWEAP(CurrentWeaponIndx).CharDef, NameId->Name);
            }
            NameId++;
        }
    }
}

// FUNCTION: BIONICLE 0x404aa0
void fnCharAttribWeaponShotsPerRound(NUFPAR *fp) {
    int CurrentWeaponIndx;

    if (CurrentChar != NULL) {
        CurrentWeaponIndx = NuFParGetInt(fp);
        CHARWEAP(CurrentWeaponIndx).ShotsPerRound = GetAttribInt(fp);
    }
}

// FUNCTION: BIONICLE 0x404ae0
void fnCharAttribWeaponRecoil(NUFPAR *fp) {
    int CurrentWeaponIndx;

    if (CurrentChar != NULL) {
        CurrentWeaponIndx = NuFParGetInt(fp);
        CHARWEAP(CurrentWeaponIndx).RecoilType = NuFParGetInt(fp);
        CHARWEAP(CurrentWeaponIndx).RecoilValue = NuFParGetFloat(fp);
        CHARWEAP(CurrentWeaponIndx).RecoilThresh = NuFParGetFloat(fp);
    }
}

// FUNCTION: BIONICLE 0x404b40
void fnCharAttribWeaponAimType(NUFPAR *fp) {
    int CurrentWeaponIndx;

    if (CurrentChar != NULL) {
        CurrentWeaponIndx = NuFParGetInt(fp);
        CHARWEAP(CurrentWeaponIndx).WeaponAimType = NuFParGetInt(fp);
    }
}

// FUNCTION: BIONICLE 0x404b80
void fnCharAttribWeaponMagnify(NUFPAR *fp) {
    int CurrentWeaponIndx;
    float val;

    if (CurrentChar != NULL) {
        CurrentWeaponIndx = NuFParGetInt(fp);
        val = 0.0f;
        NuFParGetWord(fp);
        if (*fp->wbuff != '\0') {
            val = NuAToF(fp->wbuff);
        }
        CHARWEAP(CurrentWeaponIndx).Magnify = val;
    }
}

// FUNCTION: BIONICLE 0x404be0
void fnCharAttribWeaponSpread(NUFPAR *fp) {
    int CurrentWeaponIndx;
    float val;

    if (CurrentChar != NULL) {
        CurrentWeaponIndx = NuFParGetInt(fp);
        val = 0.0f;
        NuFParGetWord(fp);
        if (*fp->wbuff != '\0') {
            val = NuAToF(fp->wbuff);
        }
        CHARWEAP(CurrentWeaponIndx).Spread = val;
    }
}

// FUNCTION: BIONICLE 0x404c40
void fnCharAttribWeaponHot(NUFPAR *fp) {
    int CurrentWeaponIndx;
    float val;

    if (CurrentChar != NULL) {
        CurrentWeaponIndx = NuFParGetInt(fp);
        val = 0.0f;
        NuFParGetWord(fp);
        if (*fp->wbuff != '\0') {
            val = NuAToF(fp->wbuff);
        }
        CHARWEAP(CurrentWeaponIndx).Hot = val;
    }
}

// FUNCTION: BIONICLE 0x404ca0
void fnCharAttribWeaponFireDelay(NUFPAR *fp) {
    int CurrentWeaponIndx;
    float vals[2];
    float ValB;

    if (CurrentChar != NULL) {
        CurrentWeaponIndx = NuFParGetInt(fp);
        vals[1] = 0.0f;
        NuFParGetWord(fp);
        if (*fp->wbuff != '\0') {
            vals[1] = NuAToF(fp->wbuff);
        }
        vals[0] = 0.0f;
        NuFParGetWord(fp);
        if (*fp->wbuff != '\0') {
            vals[0] = NuAToF(fp->wbuff);
        }
        ValB = vals[0];
        if (ValB == 0.0f) {
            ValB = vals[1];
        }
        CHARWEAP(CurrentWeaponIndx).NewFireDelay[1] = ValB;
        CHARWEAP(CurrentWeaponIndx).NewFireDelay[0] = vals[1];
    }
}

// FUNCTION: BIONICLE 0x404d60
void fnCharAttribWeaponHeat(NUFPAR *fp) {
    int CurrentWeaponIndx;
    float vals[2];
    float ValB;

    if (CurrentChar != NULL) {
        CurrentWeaponIndx = NuFParGetInt(fp);
        vals[1] = 0.0f;
        NuFParGetWord(fp);
        if (*fp->wbuff != '\0') {
            vals[1] = NuAToF(fp->wbuff);
        }
        vals[0] = 0.0f;
        NuFParGetWord(fp);
        if (*fp->wbuff != '\0') {
            vals[0] = NuAToF(fp->wbuff);
        }
        ValB = vals[0];
        if (ValB == 0.0f) {
            ValB = vals[1];
        }
        CHARWEAP(CurrentWeaponIndx).NewHeat[1] = ValB;
        CHARWEAP(CurrentWeaponIndx).NewHeat[0] = vals[1];
    }
}

// FUNCTION: BIONICLE 0x404e20
void fnCharAttribWeaponCool(NUFPAR *fp) {
    int CurrentWeaponIndx;
    float val;

    if (CurrentChar != NULL) {
        CurrentWeaponIndx = NuFParGetInt(fp);
        val = 0.0f;
        NuFParGetWord(fp);
        if (*fp->wbuff != '\0') {
            val = NuAToF(fp->wbuff);
        }
        CHARWEAP(CurrentWeaponIndx).Cool = val;
    }
}

// FUNCTION: BIONICLE 0x404e80
void fnCharAttribWeaponFireInitialDelay(NUFPAR *fp) {
    int CurrentWeaponIndx;
    float val;

    if (CurrentChar != NULL) {
        CurrentWeaponIndx = NuFParGetInt(fp);
        val = 0.0f;
        NuFParGetWord(fp);
        if (*fp->wbuff != '\0') {
            val = NuAToF(fp->wbuff);
        }
        CHARWEAP(CurrentWeaponIndx).FireInitialDelay = val;
    }
}

// FUNCTION: BIONICLE 0x404ee0
void fnCharAttribWeaponMuzzleAngDelta(NUFPAR *fp) {
    int CurrentWeaponIndx;
    float val;

    if (CurrentChar != NULL) {
        CurrentWeaponIndx = NuFParGetInt(fp);
        val = 0.0f;
        NuFParGetWord(fp);
        if (*fp->wbuff != '\0') {
            val = NuAToF(fp->wbuff);
        }
        CHARWEAP(CurrentWeaponIndx).MuzzleAngDelta = val;
    }
}

// FUNCTION: BIONICLE 0x404f40
void fnCharAttribWeaponMuzzleAngOffset(NUFPAR *fp) {
    int CurrentWeaponIndx;
    float val;

    if (CurrentChar != NULL) {
        CurrentWeaponIndx = NuFParGetInt(fp);
        val = 0.0f;
        NuFParGetWord(fp);
        if (*fp->wbuff != '\0') {
            val = NuAToF(fp->wbuff);
        }
        CHARWEAP(CurrentWeaponIndx).MuzzleAngOffset = val;
    }
}

// FUNCTION: BIONICLE 0x404fa0
void fnCharAttribWeaponMuzzleFade(NUFPAR *fp) {
    int CurrentWeaponIndx;
    float Val;

    if (CurrentChar != NULL) {
        CurrentWeaponIndx = NuFParGetInt(fp);
        Val = GetAttribFloat(fp);
        if (Val <= 0.0f) {
            Val = 0.001f;
        }
        CHARWEAP(CurrentWeaponIndx).MuzzleFadeScale = 1.0f / Val;
    }
}

// FUNCTION: BIONICLE 0x405020
void fnCharAttribWeaponMuzzleObj(NUFPAR *fp) {
    int CurrentWeaponIndx;
    int Indx;
    float val;

    if (CurrentChar != NULL) {
        CurrentWeaponIndx = NuFParGetInt(fp);
        Indx = CHARWEAP(CurrentWeaponIndx).NumMuzzleObj;
        if (Indx < 3) {
            NuFParGetWord(fp);
            CHARWEAP(CurrentWeaponIndx).MuzzleObjName[Indx] = readcfgStringAlloc(fp->wbuff);
            val = 0.0f;
            NuFParGetWord(fp);
            if (*fp->wbuff != '\0') {
                val = NuAToF(fp->wbuff);
            }
            CHARWEAP(CurrentWeaponIndx).MuzzleObjScale[Indx] = val;
            if (val == 0.0f) {
                CHARWEAP(CurrentWeaponIndx).MuzzleObjScale[Indx] = 1.0f;
            }
            CHARWEAP(CurrentWeaponIndx).NumMuzzleObj++;
        }
    }
}

// FUNCTION: BIONICLE 0x4050f0
void fnCharAttribWeaponMuzzleVFX(NUFPAR *fp) {
    int CurrentWeaponIndx;
    int Indx;

    if (CurrentChar != NULL) {
        CurrentWeaponIndx = NuFParGetInt(fp);
        Indx = CHARWEAP(CurrentWeaponIndx).NumMuzzleVfx;
        if (Indx < 3) {
            NuFParGetWord(fp);
            CHARWEAP(CurrentWeaponIndx).MuzzleVfxName[Indx] = readcfgStringAlloc(fp->wbuff);
            CHARWEAP(CurrentWeaponIndx).NumMuzzleVfx++;
        }
    }
}

// FUNCTION: BIONICLE 0x405160
void fnCharAttribWeaponMuzzlePTL(NUFPAR *fp) {
    int CurrentWeaponIndx;
    int Indx;

    if (CurrentChar != NULL) {
        CurrentWeaponIndx = NuFParGetInt(fp);
        Indx = CHARWEAP(CurrentWeaponIndx).NumMuzzlePtl;
        if (Indx < 3) {
            NuFParGetWord(fp);
            CHARWEAP(CurrentWeaponIndx).MuzzlePtlName[Indx] = readcfgStringAlloc(fp->wbuff);
            CHARWEAP(CurrentWeaponIndx).NumMuzzlePtl++;
        }
    }
}

// FUNCTION: BIONICLE 0x4051d0
void fnCharAttribWeaponMuzzleOffVFX(NUFPAR *fp) {
    int CurrentWeaponIndx;

    if (CurrentChar != NULL) {
        CurrentWeaponIndx = NuFParGetInt(fp);
        NuFParGetWord(fp);
        CHARWEAP(CurrentWeaponIndx).MuzzleOffVfxName = readcfgStringAlloc(fp->wbuff);
    }
}

// FUNCTION: BIONICLE 0x405220
void fnCharAttribBulletType(NUFPAR *fp) {
    int CurrentWeaponIndx;

    if (CurrentChar != NULL) {
        CurrentWeaponIndx = NuFParGetInt(fp);
        NuFParGetWord(fp);
        CHARWEAP(CurrentWeaponIndx).BulletTypeName = readcfgStringAlloc(fp->wbuff);
    }
}

// FUNCTION: BIONICLE 0x405270
void fnCharAttribDebouncedFire(NUFPAR *fp) {
    if (CurrentChar != NULL) {
        CHARWEAP(NuFParGetInt(fp)).DebouncedFire = 1;
    }
}

// FUNCTION: BIONICLE 0x4052a0
void fnCharAttribControlledDetonate(NUFPAR *fp) {
    if (CurrentChar != NULL) {
        CHARWEAP(NuFParGetInt(fp)).ControlledDetonate = 1;
    }
}

// FUNCTION: BIONICLE 0x4052d0
void fnCharAttribShoulderCamBase(NUFPAR *fp) {
    int CurrentWeaponIndx;

    if (CurrentChar != NULL) {
        CurrentWeaponIndx = NuFParGetInt(fp);
        CHARWEAP(CurrentWeaponIndx).ShoulderCamBase.x = NuFParGetFloat(fp);
        CHARWEAP(CurrentWeaponIndx).ShoulderCamBase.y = NuFParGetFloat(fp);
        CHARWEAP(CurrentWeaponIndx).ShoulderCamBase.z = NuFParGetFloat(fp);
        CHARWEAP(CurrentWeaponIndx).ShoulderCamBase.w = 1.0f;
    }
}

// FUNCTION: BIONICLE 0x405330
void fnCharAttribHeadExplosionPartName(NUFPAR *fp) {
    if (CurrentChar != NULL) {
        NuFParGetWord(fp);
        CurrentChar->HeadExplosionPartName = readcfgStringAlloc(fp->wbuff);
    }
}

// FUNCTION: BIONICLE 0x405370
void fnCharAttribHeadExplosionParticleName(NUFPAR *fp) {
    if (CurrentChar != NULL) {
        NuFParGetWord(fp);
        CurrentChar->HeadExplosionParticleName = readcfgStringAlloc(fp->wbuff);
    }
}

/* PS2: DefineCharacterAttribs, the CHARACTERATTRIB keyword of the main CFG table. */
// FUNCTION: BIONICLE 0x4053b0
void DefineCharacterAttribs(NUFPAR *Fp) {
    NuFParPushCom(Fp, cfgtab_CharAttrib);
}

// FUNCTION: BIONICLE 0x4038b0
void xChAttribEndCharacter(NUFPAR *fp, void *data) {
    NuFParPopCom(fp);
}

/* The "CHARACTERATTRIBEND" handler: the original's table points at CShopRoom::End (0x434670), the first copy of this
   tail-jump body. */
void fnCharAttribEndCharacter(NUFPAR *fp) {
    NuFParPopCom(fp);
}

/* The empty function folded into 0x5af030 (the HudReticle*, CUTSCENE keywords). */
void NuEmptyFolded();

/* The table the character files' include reader uses (INCLUDE, TOYBODYCHAREND, ... END). */
// GLOBAL: BIONICLE 0x5f9750
NUFPCOMJMP cfgtab_CharInclude[10] = {
    {"INCLUDE", (nufpcomfn *)readcfgIncludeCtx},
    // STRING: BIONICLE 0x5c7aa4
    {"TOYBODYCHAREND", fnCharAttribToyBodyEnd},
    // STRING: BIONICLE 0x5c7a90
    {"PIRAKABODYCHAREND", fnCharAttribPirakaBodyEnd},
    // STRING: BIONICLE 0x5c7a84
    {"FACECHAREND", fnCharAttribFaceEnd},
    // STRING: BIONICLE 0x5c7a70
    {"NEWTOYWEAPONCHAREND", fnCharAttribToyWeaponNewEnd},
    // STRING: BIONICLE 0x5c7a60
    {"SPINECHAREND", fnCharAttribSpineEnd},
    {"CHARACTER", fnCharAttribCharacter},
    {"ENDCHARACTER", (nufpcomfn *)xChAttribEndCharacter},
    {"END", (nufpcomfn *)xChAttribEndCharacter},
    {NULL, NULL},
};

/* The character attribute file's table (the character blocks' keywords). */
// GLOBAL: BIONICLE 0x5f9810
NUFPCOMJMP cfgtab_CharAttrib[59] = {
    // STRING: BIONICLE 0x5c7954
    {"TOYBODYCHAR", fnCharAttribToyBody},
    // STRING: BIONICLE 0x5c7940
    {"TOYBODYCHARBEGIN", fnCharAttribToyBodyBegin},
    // STRING: BIONICLE 0x5c7930
    {"PIRAKABODYCHAR", fnCharAttribPirakaBody},
    // STRING: BIONICLE 0x5c791c
    {"PIRAKABODYCHARBEGIN", fnCharAttribPirakaBodyBegin},
    // STRING: BIONICLE 0x5c790c
    {"PIRAKASPINECHAR", NULL},
    {"Begin", fnCharAttribBegin},
    // STRING: BIONICLE 0x5c78f8
    {"RadiusXZ", fnCharAttribRadiusXZ},
    // STRING: BIONICLE 0x5c78ec
    {"StandHeight", fnCharAttribStandHeight},
    // STRING: BIONICLE 0x5c78dc
    {"CrouchHeight", fnCharAttribCrouchHeight},
    // STRING: BIONICLE 0x5c78d0
    {"WalkSpeed", fnCharAttribWalkSpeed},
    // STRING: BIONICLE 0x5c78c0
    {"SideStepSpeed", fnCharAttribSideStepSpeed},
    // STRING: BIONICLE 0x5c78b4
    {"TurnSpeed", fnCharAttribTurnSpeed},
    // STRING: BIONICLE 0x5c78a8
    {"GlideSpeed", fnCharAttribGlideSpeed},
    // STRING: BIONICLE 0x5c789c
    {"GlideYSpeed", fnCharAttribGlideYSpeed},
    // STRING: BIONICLE 0x5c7890
    {"JumpYSpeed", fnCharAttribJumpYSpeed},
    // STRING: BIONICLE 0x5c7880
    {"SineMoveMagX", fnCharAttribSineMoveMagX},
    // STRING: BIONICLE 0x5c7870
    {"SineMoveMagY", fnCharAttribSineMoveMagY},
    // STRING: BIONICLE 0x5c7860
    {"SineMovePeriodX", fnCharAttribSineMovePeriodX},
    // STRING: BIONICLE 0x5c7850
    {"SineMovePeriodY", fnCharAttribSineMovePeriodY},
    // STRING: BIONICLE 0x5c7848
    {"HudType", fnCharAttribHudType},
    // STRING: BIONICLE 0x5c7838
    {"HudReticleName", (nufpcomfn *)NuEmptyFolded},
    // STRING: BIONICLE 0x5c7820
    {"HudReticleTargetedName", (nufpcomfn *)NuEmptyFolded},
    // STRING: BIONICLE 0x5c7810
    {"HudBorderName", fnCharAttribHudBorderName},
    // STRING: BIONICLE 0x5c780c
    {"FOV", fnCharAttribFOV},
    // STRING: BIONICLE 0x5c7800
    {"SPINECHAR", fnCharAttribSpine},
    // STRING: BIONICLE 0x5c77f0
    {"SPINECHARBEGIN", fnCharAttribSpineBegin},
    // STRING: BIONICLE 0x5c77e4
    {"FACECHAR", fnCharAttribFace},
    // STRING: BIONICLE 0x5c77d4
    {"FACECHARBEGIN", fnCharAttribFaceBegin},
    // STRING: BIONICLE 0x5c77c4
    {"TOYWEAPONCHAR", fnCharAttribToyWeapon},
    // STRING: BIONICLE 0x5c77b0
    {"NEWTOYWEAPONCHAR", fnCharAttribToyWeaponNew},
    // STRING: BIONICLE 0x5c7798
    {"NEWTOYWEAPONCHARBEGIN", fnCharAttribToyWeaponNewBegin},
    {"NUMCUTSCENES", fnCharAttribNumCutscenes},
    {"CUTSCENE", (nufpcomfn *)NuEmptyFolded},
    // STRING: BIONICLE 0x5c776c
    {"WeaponMagnify", fnCharAttribWeaponMagnify},
    // STRING: BIONICLE 0x5c775c
    {"WeaponSpread", fnCharAttribWeaponSpread},
    // STRING: BIONICLE 0x5c7750
    {"WeaponHot", fnCharAttribWeaponHot},
    // STRING: BIONICLE 0x5c773c
    {"WeaponShotsPerRound", fnCharAttribWeaponShotsPerRound},
    // STRING: BIONICLE 0x5c772c
    {"WeaponAimType", fnCharAttribWeaponAimType},
    // STRING: BIONICLE 0x5c771c
    {"WeaponAimRecoil", fnCharAttribWeaponRecoil},
    // STRING: BIONICLE 0x5c7710
    {"WeaponHeat", fnCharAttribWeaponHeat},
    // STRING: BIONICLE 0x5c7704
    {"WeaponCool", fnCharAttribWeaponCool},
    // STRING: BIONICLE 0x5c76f4
    {"WeaponFireDelay", fnCharAttribWeaponFireDelay},
    // STRING: BIONICLE 0x5c76dc
    {"WeaponFireInitialDelay", fnCharAttribWeaponFireInitialDelay},
    // STRING: BIONICLE 0x5c76cc
    {"WeaponMuzzle", fnCharAttribWeaponMuzzleObj},
    // STRING: BIONICLE 0x5c76b8
    {"WeaponMuzzleFade", fnCharAttribWeaponMuzzleFade},
    // STRING: BIONICLE 0x5c76a0
    {"WeaponMuzzleAngDelta", fnCharAttribWeaponMuzzleAngDelta},
    // STRING: BIONICLE 0x5c7688
    {"WeaponMuzzleAngOffset", fnCharAttribWeaponMuzzleAngOffset},
    // STRING: BIONICLE 0x5c7678
    {"WeaponMuzzleVFX", fnCharAttribWeaponMuzzleVFX},
    // STRING: BIONICLE 0x5c7668
    {"WeaponMuzzlePTL", fnCharAttribWeaponMuzzlePTL},
    // STRING: BIONICLE 0x5c7654
    {"WeaponMuzzleOffVFX", fnCharAttribWeaponMuzzleOffVFX},
    // STRING: BIONICLE 0x5c7648
    {"BulletType", fnCharAttribBulletType},
    // STRING: BIONICLE 0x5c7638
    {"DebouncedFire", fnCharAttribDebouncedFire},
    // STRING: BIONICLE 0x5c7624
    {"ControlledDetonate", fnCharAttribControlledDetonate},
    // STRING: BIONICLE 0x5c7614
    {"ShoulderCamBase", fnCharAttribShoulderCamBase},
    {"End", fnCharAttribEnd},
    // STRING: BIONICLE 0x5c75fc
    {"HEADEXPOSIONPART", fnCharAttribHeadExplosionPartName},
    // STRING: BIONICLE 0x5c75e4
    {"HEADEXPOSIONPARTICLE", fnCharAttribHeadExplosionParticleName},
    // STRING: BIONICLE 0x5c75d0
    {"CHARACTERATTRIBEND", fnCharAttribEndCharacter},
    {NULL, NULL},
};
