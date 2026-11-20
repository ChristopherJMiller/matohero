#include "gamesys.h"
#include "gui/guimaker/guimaker.h"
#include "soundmgr.h"
#include "lev.h"

/* game/player.cpp (PS2: Bionicle.ps2/player.cpp): the player, FPSPlayer. PC 0x48e950-0x499150. */

extern CHARACTERATTRIB DAT_0063a7c0[6];
extern GUIMaker *theGuiMaker;
extern SoundManager *theSoundManager;
extern FPSPlayer *DAT_00652cbc;
extern int *DAT_0064dc44;
extern int DAT_0064e498;
extern int DAT_0064e1dc;
extern int DAT_0064e4cc;
extern int DAT_0064e510;
extern LevelManager *DAT_006517c0;
extern char *DAT_006509e8;
struct CreatureManager;
extern CreatureManager *theCreatureManager;
extern Profile TheProfile;

/* GetGoldPrice's price and its step (initialised statics). */
// GLOBAL: BIONICLE 0x6059a4
static float GoldPrice = 650.0f;
// GLOBAL: BIONICLE 0x6059a8
static float GoldPriceStep = 25.0f;

/* Game (0x64e0d8) fields: 0x64e1dc, 0x64e4cc and 0x64e510 stay placeholders (a field of a global
 * object doesn't match the original's bare address). */
/* The front end's fields (frontend.h names few of them). */
#define FE_I(off) (*(int *)((char *)DAT_0064dc44 + (off)))

// FUNCTION: BIONICLE 0x48eac0
CHARACTERATTRIB *FPSPlayer::GetCharacterFromSlot(int Slot) {
    int Indx;

    if (Slot == -1) {
        Slot = CurrentCharacterSlot;
    }
    Indx = CharacterSlots[Slot];
    if (Indx == 13) {
        return 0;
    }
    return &DAT_0063a7c0[Indx];
}

// FUNCTION: BIONICLE 0x48eaf0
int FPSPlayer::GetCharacterIndxFromSlot(int Slot) {
    if (Slot == -1) {
        Slot = CurrentCharacterSlot;
    }
    return CharacterSlots[Slot];
}

// FUNCTION: BIONICLE 0x48eb10
int FPSPlayer::HasCharacter(int Slot) {
    int i;

    for (i = 0; i < 7; i++) {
        if (TheMasks[i].character == Slot) {
            return 1;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x48eb40
int FPSPlayer::IsHUDRequired() {
    if (theCutSceneManager != 0 && ((theCutSceneManager->Field0ac != 0 && *(int *)(*(int *)((char *)theCutSceneManager->Field0ac + 0x58) + 0x10) != 0) || theCutSceneManager->Field0a0 != 0 || theCutSceneManager->Field0a4 != 0)) {
        return 0;
    }
    if (DAT_00652cbc != 0 && DAT_00652cbc->HudOffTimer > 0.0f) {
        return 0;
    }
    if (DAT_0064e1dc > 0) {
        return 0;
    }
    if (DAT_0064e498 != 0) {
        return 0;
    }
    if (theSoundManager != 0 && *(int *)((char *)theSoundManager + 0x1cc) > 0) {
        return 0;
    }
    if (DAT_0064dc44 != 0) {
        if (FE_I(0x1a04) != 0) {
            return 0;
        }
        if (FE_I(0x1aa4) != 0) {
            return 0;
        }
        if (FE_I(0x2684) != 0) {
            return 0;
        }
        if ((((char *)DAT_0064dc44)[0x3a8] & 1) != 0) {
            return 0;
        }
        if (FE_I(0x2dc4) != 0) {
            return 0;
        }
        if (FE_I(0x2df8) != 0) {
            return 0;
        }
        if (FE_I(0x2e2c) != 0) {
            return 0;
        }
    }
    if (DAT_0064e4cc != 0) {
        return 0;
    }
    return DAT_0064e510 == 0;
}

// FUNCTION: BIONICLE 0x48eef0
void FPSPlayer::ActivateLetterbox(bool bActivate) {
    if (theGuiMaker != 0 && GuiLetterbox != 0) {
        GuiLetterbox->Activate(bActivate);
    }
}

// FUNCTION: BIONICLE 0x48ff20
void FPSPlayer::ForceLookAtTarget(int TargetId) {
    ForcedTargetId = TargetId;
}

// FUNCTION: BIONICLE 0x490670
weapattrib_s *FPSPlayer::GetCurrentWeaponAttrib() {
    GenWeapon *w = Weapon[CurrentCharacterSlot];

    if (w != 0) {
        return *(weapattrib_s **)((char *)w + 0x610);
    }
    return 0;
}

// FUNCTION: BIONICLE 0x48f0b0
float FPSPlayer::GetGoldPrice() {
    PUZZLE *Puzz;
    PUZZLESEGMENT *Seg;
    int Count;
    int Index;

    if (DAT_006517c0 != 0) {
        GoldPrice = 0.0f;
        Puzz = DAT_006517c0->FindNextGoldConstraction();
        if (Puzz != 0) {
            Seg = Puzz->PuzzleSegment;
            Count = Puzz->Progress - 1;
            if (Count > 0) {
                do {
                    Count--;
                    Seg = Seg->Next;
                } while (Count != 0);
            }
            Index = Puzz->NumRepeats;
            if (Index < Seg->GoldAmountsStored) {
                GoldPrice = (float)Seg->GoldAmountRequired[Index];
            }
        }
        if (GoldPrice == 0.0f) {
            if (DAT_006509e8 != 0) {
                GoldPrice = (float)*(short *)(DAT_006509e8 + 0x194);
            } else {
                GoldPrice = 650.0f;
            }
        }
        GoldPriceStep = GoldPrice * (1.0f / 26.0f);
    }
    return TheProfile.CreatureDiffLev * GoldPriceStep + GoldPrice;
}

// FUNCTION: BIONICLE 0x48f2a0
void FPSPlayer::ZamorWindowActivate() {
    if (IsHUDRequired() && DAT_0064e4cc == 0 && ZamorWindow != 0) {
        if (theCutSceneManager != 0 && theCutSceneManager->Func_405800() != 0) {
            return;
        }
        if (*(int *)((char *)theCreatureManager + 0x2398) == 0) {
            ZamorWindow->Activate(1);
        }
    }
}
