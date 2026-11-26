extern "C" {
#include "nuvec.h"
#include "nuspline.h"
#include "nugscn.h"
}
#include "help.h"
#include "gamesys.h"
#include "lev.h"
#include "support.h"
#include "player.h"
#include "target.h"
#include "levelmgr.h"
#include "cutscn.h"
#include "download.h"
#include "profile.h"
#include "frontend.h"
#include "gui/guimaker/guimaker.h"

/* game/help.cpp (PC 0x464c60-0x467180; PS2: Bionicle.ps2/help.cpp). */

extern "C" int sprintf(char *buffer, const char *format, ...);
void NuEmptyFolded();

extern char *DAT_006509e8; /* the level's data (leveldata_s) */
#define LEV ((leveldata_s *)DAT_006509e8)
extern GUIMaker *theGuiMaker;
extern NAMEID ColourList[18];
extern FPSPlayer *DAT_00652cbc;
extern TargetManager *TheTargetManager;
extern CutSceneManager *theCutSceneManager;
extern DownloadManager *TheDownloadManager;
extern LevelManager *DAT_006517c0;
extern Profile TheProfile;
extern int *DAT_0064dc44;
extern char *DAT_0064dc80;
#define TheFrontEnd ((FrontEnd *)DAT_0064dc44)
#define AISYS (*(void **)(DAT_0064dc80 + 0x1564))
extern "C" void *CheckAIMessage(void *sys, char *name, void *message);

// GLOBAL: BIONICLE 0x6509b8
Help *TheHelp;

// GLOBAL: BIONICLE 0x603ec0
static NAMEID HelpTypeList[4] = {{1, "Shoot"}, {2, "Target"}, {3, "Sniper"}, {-1, 0}};

// GLOBAL: BIONICLE 0x6509c0
static int CurrentHintTargetId;

// GLOBAL: BIONICLE 0x6509c4
static float NullCurTargTimer;

// GLOBAL: BIONICLE 0x6509cc
static int switchAbility;

// GLOBAL: BIONICLE 0x6509d0
static int DRAWHINTAREAS;

// GLOBAL: BIONICLE 0x603ee0
static float DefGuurahkTime = 2.0f;

// GLOBAL: BIONICLE 0x603ee4
static float DefGuurahk2Time = 2.0f;

// GLOBAL: BIONICLE 0x603ee8
static float ChangeToaTime = 2.0f;

// GLOBAL: BIONICLE 0x603eec
static float ConstractBrownTime1 = 1.0f;

// GLOBAL: BIONICLE 0x603ef0
static float ConstractBrownTime2 = 1.0f;

// GLOBAL: BIONICLE 0x603ef4
static float AbilityBrownTime1 = 1.0f;

// GLOBAL: BIONICLE 0x603ef8
static float AbilityBrownTime2 = 1.0f;

// GLOBAL: BIONICLE 0x603efc
static float ConstractGreenTime1 = 1.0f;

// GLOBAL: BIONICLE 0x603f00
static float ConstractGreenTime2 = 1.0f;

// GLOBAL: BIONICLE 0x603f04
static float ConstractWhiteTime1 = 1.0f;

// GLOBAL: BIONICLE 0x603f08
static float ConstractWhiteTime2 = 1.0f;

// GLOBAL: BIONICLE 0x603f0c
static float ConstractRedTime1 = 1.0f;

// GLOBAL: BIONICLE 0x603f10
static float ConstractRedTime2 = 1.0f;

// GLOBAL: BIONICLE 0x603f14
static float ConstractBlueTime1 = 1.0f;

// GLOBAL: BIONICLE 0x603f18
static float ConstractBlueTime2 = 1.0f;

// GLOBAL: BIONICLE 0x603f1c
static float AbilityBlueTime1 = 0.3f;

// GLOBAL: BIONICLE 0x603f20
static float AbilityBlueTime2 = 1.0f;

// GLOBAL: BIONICLE 0x603f24
static float ConstractGoldTime = 1.0f;

// GLOBAL: BIONICLE 0x603f28
static float ConstractPirakaTime1 = 1.0f;

// GLOBAL: BIONICLE 0x603f2c
static float ConstractPirakaTime2 = 1.0f;

// GLOBAL: BIONICLE 0x603f30
static float ConstractVezonTime1 = 1.0f;

// GLOBAL: BIONICLE 0x603f34
static float ConstractVezonTime2 = 1.0f;

// GLOBAL: BIONICLE 0x603f38
static float AbilityRedTime1 = 1.0f;

// GLOBAL: BIONICLE 0x603f3c
static float AbilityRedTime2 = 1.0f;

// GLOBAL: BIONICLE 0x603f40
static float AbilityGreenTime1 = 1.0f;

// GLOBAL: BIONICLE 0x603f44
static float AbilityGreenTime2 = 1.0f;

// GLOBAL: BIONICLE 0x603f48
static float AbilityWhiteTime1 = 1.0f;

// GLOBAL: BIONICLE 0x603f4c
static float AbilityWhiteTime2 = 1.0f;

// GLOBAL: BIONICLE 0x603f50
static float ConstractBlackTime1 = 1.0f;

// GLOBAL: BIONICLE 0x603f54
static float ConstractBlackTime2 = 1.0f;

// GLOBAL: BIONICLE 0x603f58
static float AbilityBlackTime1 = 1.0f;

// GLOBAL: BIONICLE 0x603f5c
static float AbilityBlackTime2 = 1.0f;

// GLOBAL: BIONICLE 0x603f60
static float ShopTime1 = 1.0f;

// GLOBAL: BIONICLE 0x603f64
static float ShopTime2 = 1.0f;

// GLOBAL: BIONICLE 0x603f68
static float CritterTime1 = 2.0f;

// GLOBAL: BIONICLE 0x603f6c
static float HeroRemindTime = 20.0f;

// GLOBAL: BIONICLE 0x603f70
static float ShopRemindTime = 25.0f;

// GLOBAL: BIONICLE 0x603f74
static float NullCurTargTime = 0.7f;

// GLOBAL: BIONICLE 0x650930
static float AbilityRedTimer1;

// GLOBAL: BIONICLE 0x650934
static float ConstractGreenTimer2;

// GLOBAL: BIONICLE 0x650938
static float AbilityBlueTimer1;

// GLOBAL: BIONICLE 0x65093c
static float AbilityGreenTimer1;

// GLOBAL: BIONICLE 0x650940
static float ConstractWhiteTimer1;

// GLOBAL: BIONICLE 0x650944
static float AbilityBlueTimer2;

// GLOBAL: BIONICLE 0x650948
static float ConstractRedTimer1;

// GLOBAL: BIONICLE 0x65094c
static float AbilityBlackTimer2;

// GLOBAL: BIONICLE 0x650950
static float ConstractPirakaTimer1;

// GLOBAL: BIONICLE 0x650954
static float ConstractBlackTimer2;

// GLOBAL: BIONICLE 0x650958
static float ConstractBlackTimer1;

// GLOBAL: BIONICLE 0x65095c
static float AbilityWhiteTimer1;

// GLOBAL: BIONICLE 0x650960
static float ShopTimer1;

// GLOBAL: BIONICLE 0x650964
static float ConstractPirakaTimer2;

// GLOBAL: BIONICLE 0x650968
static float AbilityBrownTimer1;

// GLOBAL: BIONICLE 0x65096c
static float HeroRemindTimer;

// GLOBAL: BIONICLE 0x650970
static float AbilityBrownTimer2;

// GLOBAL: BIONICLE 0x650974
static float ConstractVezonTimer2;

// GLOBAL: BIONICLE 0x650978
static float ConstractWhiteTimer2;

// GLOBAL: BIONICLE 0x65097c
static float ConstractGoldTimer;

// GLOBAL: BIONICLE 0x650980
static float ConstractBlueTimer1;

// GLOBAL: BIONICLE 0x650984
static float ShopRemindTimer;

// GLOBAL: BIONICLE 0x650988
static float ChangeToaTimer;

// GLOBAL: BIONICLE 0x65098c
static float AbilityRedTimer2;

// GLOBAL: BIONICLE 0x650990
static float AbilityBlackTimer1;

// GLOBAL: BIONICLE 0x650994
static float CritterTimer1;

// GLOBAL: BIONICLE 0x650998
static float ConstractRedTimer2;

// GLOBAL: BIONICLE 0x65099c
static float ConstractBrownTimer1;

// GLOBAL: BIONICLE 0x6509a0
static float AbilityWhiteTimer2;

// GLOBAL: BIONICLE 0x6509a4
static float AbilityGreenTimer2;

// GLOBAL: BIONICLE 0x6509a8
static float ConstractBrownTimer2;

// GLOBAL: BIONICLE 0x6509ac
static float ConstractVezonTimer1;

// GLOBAL: BIONICLE 0x6509b0
static float ConstractGreenTimer1;

// GLOBAL: BIONICLE 0x6509b4
static float ConstractBlueTimer2;

// FUNCTION: BIONICLE 0x464c60
void Help::Initialise(int SoftReset, VARIPTR *Buffer, VARIPTR *BufferEnd) {
    int i;

    i = 0;
    if (SoftReset == 0) {
        NUGSPLINE *Splines[16];

        ((void (*)(NUGSCN *))NuEmptyFolded)(LEV->Scene);
        // STRING: BIONICLE 0x5d26a0
        NumHintAreas = (short)NuSplineFindAllSub(LEV->Scene, "hint", Splines, 16);
        BossIntroMsg = NULL;
        PickedMask = -1;
        LostMask = 0;
        for (i = 0; i < NumHintAreas; i++) {
            Hints[i].Bounds = GenerateBioSpline(Splines[i], 0, 0, 0, 0.0f, Buffer, BufferEnd);
            if (Hints[i].Bounds != NULL) {
                Hints[i].Type = ConvertNameToId(HelpTypeList, Hints[i].Bounds->Name + 4);
            } else {
                Hints[i].Type = 0;
            }
        }
    }
    CurrentHelpAreaId = -1;
    NextCheckHelpAreaId = 0;
    CurrentHelpArea = NULL;
    IdealToa = -1;
    ConstractPromptLocationActive = 0;
    for (i = 0; i < 6; i++) {
        GenPromptLocationActive[i] = 0;
    }
    SuggestedToa = -1;
    SuggestedConstractToa = 4;
    // STRING: BIONICLE 0x5d268c
    Prompt_GenHint1 = theGuiMaker->FindWindow("Tooltip_GenHint1", 1);
    // STRING: BIONICLE 0x5d2680
    Prompt_SuggestedToa = theGuiMaker->FindWindow("Tooltip_TOA", 1);
    // STRING: BIONICLE 0x5d2670
    Prompt_Fire = theGuiMaker->FindWindow("Tooltip_FIRE", 1);
    // STRING: BIONICLE 0x5d2658
    Prompt_AbilityZoom = theGuiMaker->FindWindow("Tooltip_ABILITY_ZOOM", 1);
    // STRING: BIONICLE 0x5d263c
    Prompt_ConstractToa_Upgrade = theGuiMaker->FindWindow("Tooltip_CONSTRACT_UPGRADE", 1);
    // STRING: BIONICLE 0x5d2624
    Prompt_ConstractToa = theGuiMaker->FindWindow("Tooltip_ConstractToa", 1);
    // STRING: BIONICLE 0x5d0f0c
    Prompt_ConstractAbility = theGuiMaker->FindWindow("Tooltip_const", 1);
    // STRING: BIONICLE 0x5d2610
    Prompt_ConstractChange = theGuiMaker->FindWindow("Tooltip_changetoa", 1);
    Prompt_ChangeToa = theGuiMaker->FindWindow("Tooltip_changetoa", 1);
    Prompt_Ability = theGuiMaker->FindWindow("Tooltip_const", 1);
    for (i = 0; i < 6; i++) {
        char Name[64];
        char *ColourName;

        ColourName = ConvertIdToName(ColourList, i);
        Prompt_GenAbility[i] = theGuiMaker->FindWindow("Tooltip_const", 1);
        // STRING: BIONICLE 0x5d2600
        sprintf(Name, "Tooltip_%sToa", ColourName);
        Prompt_GenToa[i] = theGuiMaker->FindWindow(Name, 1);
        Prompt_GenChange[i] = theGuiMaker->FindWindow("Tooltip_changetoa", 1);
    }
    // STRING: BIONICLE 0x5d25f0
    Prompt_GoldAbility = theGuiMaker->FindWindow("Tooltip_Gold", 1);
    Prompt_GoldAbilityChange = NULL;
}

// FUNCTION: BIONICLE 0x464f40
Help::~Help() {
    if (TheHelp == this) {
        TheHelp = NULL;
    }
}

// FUNCTION: BIONICLE 0x464f60
void Help::Reset() {
    Initialise(1, NULL, NULL);
    BossIntroMsg = NULL;
}

// FUNCTION: BIONICLE 0x467090
void Help::Render(int Flags) {
    int i;

    if (DRAWHINTAREAS) {
        for (i = 0; i < NumHintAreas; i++) {
            if (i == CurrentHelpAreaId) {
                DrawSpline(Hints[i].Bounds, 0.2f, 0xffff00, 0xffff, 1, 2, 2500.0f);
            } else {
                DrawSpline(Hints[i].Bounds, 0.2f, 0xffff00, 0xff00ff, 1, 2, 2500.0f);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x467110
Help::Help(void *LevData, int Param, VARIPTR *Buffer, VARIPTR *BufferEnd) {
    Type = TT_HELP;
    TheHelp = this;
    Initialise(0, Buffer, BufferEnd);
}

// FUNCTION: BIONICLE 0x466af0
void Help::Process(gamepad_s *GamePad, NUPAD **Pad) {
    float TargetX;
    float TargetY;
    int Colour;
    int UpgradeAbilityNeeded;
    int DoAbilityStuff;
    int GotToa;
    int GotAbilityLevel;
    int CouldChange;
    TargetInfo *Target;

    IdealToa = -1;
    SuggestedToa = -1;
    ProcessHints();
    if (theCutSceneManager != NULL && theCutSceneManager->CutCameraScene != NULL) {
        return;
    }
    IdealToa = -1;
    Target = (TargetInfo *)DAT_00652cbc->AbilityTargetId;
    Colour = 4;
    if (Target != NULL && Target->Constraction != NULL) {
        Colour = Target->Constraction->SegColour;
        SuggestedConstractToa = Target->Constraction->SegColour;
        UpgradeAbilityNeeded = Target->Constraction->SegColourUpgrade;
        IdealToa = Target->Constraction->SegColour;
    }
    if (Prompt_ConstractAbility != NULL && Prompt_ConstractToa_Upgrade != NULL && Prompt_ConstractToa != NULL && Prompt_ConstractChange != NULL) {
        DoAbilityStuff = 0;
        if (DAT_00652cbc->AbilityTargetInfo != NULL && DAT_00652cbc->AbilityTargetInfo->Constraction != NULL &&
            !DAT_00652cbc->AbilityTargetInfo->Constraction->HoldComplete &&
            DAT_00652cbc->AbilityTargetInfo->Constraction->Parent != NULL &&
            !DAT_00652cbc->AbilityTargetInfo->Constraction->Parent->Complete &&
            DAT_006517c0->PuzzleSegmentNeedsButton(DAT_00652cbc->AbilityTargetInfo->Constraction) != 0) {
            ConstractPromptLocation = *(VuVec *)&DAT_00652cbc->AbilityTargetInfo->Mtx->m[3][0];
            if (ConstractPromptLocation.x == 0.0f && ConstractPromptLocation.y == 0.0f && ConstractPromptLocation.z == 0.0f) {
                ConstractPromptLocationActive = 0;
                DoAbilityStuff = 0;
            } else {
                ConstractPromptLocationActive = 1;
                DoAbilityStuff = 1;
            }
            if (Colour < 7) {
                GotToa = DAT_00652cbc->CurrentCharacterSlot == Colour;
                if ((Colour == 4 && UpgradeAbilityNeeded == 0) || TheProfile.GetToaAbilityLevel(Colour) != 0) {
                    GotAbilityLevel = 1;
                } else {
                    GotAbilityLevel = 0;
                }
                if (DAT_00652cbc->CharacterDeathTime[Colour] == 0.0f && GotAbilityLevel != 0) {
                    CouldChange = 1;
                } else {
                    CouldChange = 0;
                }
            } else {
                if (Colour == 7) {
                    if (DAT_00652cbc->CanGoGold == 0 && DAT_00652cbc->GoldMode == 0) {
                        CouldChange = 0;
                        GotToa = DAT_00652cbc->GoldMode;
                    } else {
                        GotToa = DAT_00652cbc->GoldMode;
                        CouldChange = 1;
                    }
                } else {
                    if (Colour == 14 && TheDownloadManager->Toy.PirakaCharacterIndx != 12) {
                        CouldChange = 0;
                        GotToa = 0;
                        GotAbilityLevel = 1;
                        goto Prompts;
                    }
                    CouldChange = DAT_00652cbc->CharacterDeathTime[6] == 0.0f;
                    GotToa = DAT_00652cbc->CurrentCharacterSlot == 6;
                }
                GotAbilityLevel = 1;
            }
            if (GotToa != 0) {
                if (GotAbilityLevel != 0) {
                    if (CouldChange != 0) {
                        IdealToa = Colour;
                    }
                }
            }
            if (GotAbilityLevel == 0) {
                if (GamePad->SpecialAbility) {
                    ForceConstractionHint[Colour] = 1;
                }
            }
        }
    Prompts:
        if (ConstractPromptLocationActive != 0) {
            TheTargetManager->GenerateTargetScreenCoordsFromLoc(&ConstractPromptLocation, &DAT_00652cbc->UseCamMtx, &TargetX, &TargetY);
            Prompt_ConstractToa_Upgrade->SetCurrentPos(TargetX, TargetY);
            Prompt_ConstractAbility->SetCurrentPos(TargetX, TargetY);
            Prompt_ConstractToa->SetCurrentPos(TargetX, TargetY);
            Prompt_ConstractChange->SetCurrentPos(TargetX, TargetY);
            if (!Prompt_ConstractToa_Upgrade->active && !Prompt_ConstractAbility->active && !Prompt_ConstractToa->active && !Prompt_ConstractChange->active) {
                ConstractPromptLocationActive = 0;
            }
        }
        if (DoAbilityStuff != 0) {
            if (CouldChange == 0) {
                if (UpgradeAbilityNeeded == 0 && (GotAbilityLevel != 0 || switchAbility != 0)) {
                    AlternateFlashGuiWindows(Prompt_ConstractToa, NULL, ConstractAbilityToggle);
                } else {
                    AlternateFlashGuiWindows(Prompt_ConstractToa_Upgrade, NULL, ConstractAbilityToggle);
                }
            } else if (GotToa == 0) {
                if (UpgradeAbilityNeeded == 0 && (GotAbilityLevel != 0 || switchAbility != 0)) {
                    AlternateFlashGuiWindows(Prompt_ConstractToa, Prompt_ConstractChange, ConstractAbilityToggle);
                } else {
                    AlternateFlashGuiWindows(Prompt_ConstractToa_Upgrade, Prompt_ConstractChange, ConstractAbilityToggle);
                }
            } else {
                AlternateFlashGuiWindows(Prompt_ConstractAbility, NULL, ConstractAbilityToggle);
            }
        }
    }
    if (!(DAT_00652cbc->Flags2 & 0x8000000)) {
        GenAbility(DAT_00652cbc->WalkFireMode ? NULL : DAT_00652cbc->AbilityHelpPoints[0], 0, 1, 0);
        GenAbility(DAT_00652cbc->WalkWaterMode ? NULL : DAT_00652cbc->AbilityHelpPoints[1], 1, 1, 0);
        GenAbility(DAT_00652cbc->ClimbWallMode ? NULL : DAT_00652cbc->AbilityHelpPoints[5], 5, 1,
                   DAT_00652cbc->CurrentAbilityTrigger != NULL && ((ABILITYTRIGGER *)DAT_00652cbc->CurrentAbilityTrigger)->Type == 6);
        GenAbility(GetTargetPos(DAT_00652cbc->AbilityTargetId), 2,
                   DAT_00652cbc->AbilityTargetInfo != NULL && DAT_00652cbc->AbilityTargetInfo->AbilityJump, 1);
        if (DAT_00652cbc->ZoomState == 0) {
            GenAbility(GetTargetPos(DAT_00652cbc->SniperTargetId), 3, DAT_00652cbc->SniperTargetId, 1);
        }
    }
    if (IdealToa > 6) {
        IdealToa = 6;
    }
    if (IdealToa != -1 && DAT_00652cbc->CharacterDeathTime[IdealToa] != 0.0f) {
        IdealToa = -1;
    }
}
// FUNCTION: BIONICLE 0x464f80
void Help::ProcessHints() {
    int ShownHint;
    int HintActive;
    int State;
    int Shop;
    int Other;
    int Tip;
    PUZZLESEGMENT *Seg;

    if (BossIntroMsg == NULL) {
        // STRING: BIONICLE 0x5d2a18
        BossIntroMsg = (AIMESSAGE *)CheckAIMessage(AISYS, "BossIntroPlayed", NULL);
    }
    if (Prompt_GenHint1 == NULL) {
        return;
    }
    if (theCutSceneManager->CutCameraInUseCount != 0) {
        return;
    }
    if (DAT_00652cbc == NULL) {
        return;
    }
    if (theCutSceneManager->CutCameraScene != NULL) {
        return;
    }
    if (Game.GenFlags[0x54] == 0) {
        return;
    }
    HintActive = Prompt_GenHint1->active;
    if (HintActive && CurrentHintTargetId != -1 && CurrentHintTargetId != DAT_00652cbc->AbilityTargetId && ProcessTimer(NullCurTargTimer) != 0) {
        Prompt_GenHint1->Activate(0);
        HintActive = 0;
    }
    State = TheProfile.ToolTips[52];
    if (TheFrontEnd != NULL) {
        if (Prompt_GenHint1->active && (TheFrontEnd->MapRoom.MapRoomInfoOn != 0 || Game.Paused() != 0)) {
            Prompt_GenHint1->Activate(0);
        }
        if (TheProfile.ToolTips[52] == 0 && TheProfile.LvlsCompSinceShop >= 2 && TheFrontEnd->BossRoom.Active == 0 &&
            !TheFrontEnd->ShopRoom.bActive && TheFrontEnd->UnlockRoom.Active == 0 && TheFrontEnd->MapRoom.MapRoomInfoOn == 0 &&
            ProcessTimer(ShopRemindTimer) != 0) {
            TheProfile.ToolTips[52] = 1000;
        }
        Shop = TheProfile.ToolTips[51];
        State = TheProfile.ToolTips[52];
        if (HintActive == 0) {
            if (TheProfile.ToolTips[51] != 0) {
                if (TheProfile.LvlsCompSinceShop < 1 || TheFrontEnd == NULL || CShopRoom::IsShopComplete() != 0) {
                    Shop = 1000;
                } else {
                    if (Shop == 1000) {
                        ShopTimer1 = ShopTime1;
                    }
                    Shop = 999;
                    if (ProcessTimer(ShopTimer1) != 0) {
                        // STRING: BIONICLE 0x5d2a0c
                        CurrentHintText = "HINT_SHOP";
                        CurrentHintTargetId = -1;
                        Prompt_GenHint1->Activate(1);
                        Shop = 0;
                        HintActive = 1;
                        TheProfile.LvlsCompSinceShop = 2;
                        ShopRemindTimer = ShopRemindTime;
                        TheProfile.ToolTips[52] = 0;
                    }
                }
                TheProfile.ToolTips[51] = Shop;
                State = TheProfile.ToolTips[52];
                if (HintActive != 0 || Shop != 0) {
                    goto Level;
                }
            }
            State = TheProfile.ToolTips[52];
            if (TheProfile.ToolTips[52] != 0) {
                if (TheProfile.LvlsCompSinceShop <= 1) {
                    State = 1000;
                } else {
                    if (TheProfile.ToolTips[52] == 1000) {
                        ShopTimer1 = ShopTime1;
                    }
                    Other = ProcessTimer(ShopTimer1);
                    State = 999;
                    if (Other != 0) {
                        // STRING: BIONICLE 0x5d29f8
                        CurrentHintText = "HINT_SHOP_REMIND";
                        CurrentHintTargetId = -1;
                        Prompt_GenHint1->Activate(1);
                        HintActive = 1;
                        ShopRemindTimer = ShopRemindTime;
                        State = 0;
                    }
                }
            }
        }
    }
Level:
    TheProfile.ToolTips[52] = State;
    if (Game.LevelsAvailable->CompletionId[Game.LevelsAvailable->CurrentLevelSlot] == 0) {
        return;
    }
    if (theCutSceneManager != NULL && theCutSceneManager->CutCameraScene != NULL) {
        return;
    }
    if (HintActive == 0) {
        if (TheProfile.ToolTips[18] == 0 || 51.0f <= DAT_00652cbc->PlayerHealth) {
            if (TheProfile.ToolTips[19] == 0 || LostMask == 0) {
                if (TheProfile.ToolTips[6] != 0 && PickedMask != -1) {
                    if (TheProfile.ToolTips[6] == 1000) {
                        ChangeToaTimer = ChangeToaTime;
                    }
                    State = 999;
                    if (ProcessTimer(ChangeToaTimer) != 0) {
                        // STRING: BIONICLE 0x5d29c4
                        CurrentHintText = "HINT_CHANGETOA";
                        CurrentHintTargetId = -1;
                        Prompt_GenHint1->Activate(1);
                        HintActive = 1;
                        State = 0;
                    }
                    TheProfile.ToolTips[6] = State;
                    if (HintActive != 0) {
                        goto Hero;
                    }
                }
                if (TheProfile.ToolTips[4] == 0 || DAT_00652cbc->CurrentCharacterSlot != 3) {
                    goto Hero;
                }
                // STRING: BIONICLE 0x5d29b4
                CurrentHintText = "HINT_WHITEMASK";
                Prompt_GenHint1->Activate(1);
                CurrentHintTargetId = -1;
                TheProfile.ToolTips[4] = 0;
            } else {
                // STRING: BIONICLE 0x5d29d4
                CurrentHintText = "HINT_LOSTMASK";
                CurrentHintTargetId = -1;
                Prompt_GenHint1->Activate(1);
                TheProfile.ToolTips[19] = 0;
            }
        } else {
            // STRING: BIONICLE 0x5d29e4
            CurrentHintText = "HINT_LOWHEALTH";
            CurrentHintTargetId = -1;
            Prompt_GenHint1->Activate(1);
            TheProfile.ToolTips[18] = 0;
        }
        HintActive = 1;
    }
Hero:
    State = TheProfile.ToolTips[13];
    if (DAT_00652cbc->CanGoGold == 0) {
        if (HintActive != 0) {
            goto Clear;
        }
    } else {
        if (HintActive != 0) {
            goto Clear;
        }
        if (TheProfile.ToolTips[7] != 0 && ProcessTimer(HeroRemindTimer) != 0) {
            // STRING: BIONICLE 0x5d29a4
            CurrentHintText = "HINT_CANGOHERO";
            Prompt_GenHint1->Activate(1);
            CurrentHintTargetId = -1;
            HintActive = 1;
            HeroRemindTimer = HeroRemindTime;
            State = TheProfile.ToolTips[13];
            goto Clear;
        }
    }
    if (TheProfile.ToolTips[8] == 0 || DAT_00652cbc->GoldMode == 0) {
        ShownHint = 0;
        if (TheProfile.ToolTips[40] != 0 || ForceConstractionHint[2] != 0) {
            if (DAT_00652cbc->AbilityTargetId == 0 || (Seg = ((TargetInfo *)DAT_00652cbc->AbilityTargetId)->Constraction) == NULL || Seg->SegColour != 2) {
                Other = 1000;
            } else {
                Other = 999;
                if (ProcessTimer(ConstractGreenTimer1) != 0 || ForceConstractionHint[2] != 0) {
                    CurrentHintTargetId = DAT_00652cbc->AbilityTargetId;
                    NullCurTargTimer = NullCurTargTime;
                    // STRING: BIONICLE 0x5d297c
                    CurrentHintText = "HINT_GREENCONSTRACTIONA";
                    Prompt_GenHint1->Activate(1);
                    HintActive = 1;
                    Other = 0;
                }
            }
            State = TheProfile.ToolTips[13];
            TheProfile.ToolTips[40] = Other;
            if (HintActive != 0) {
                goto Clear;
            }
        }
        State = TheProfile.ToolTips[13];
        if (TheProfile.ToolTips[13] != 0) {
            if (DAT_00652cbc->AbilityTargetId == 0 || (Seg = ((TargetInfo *)DAT_00652cbc->AbilityTargetId)->Constraction) == NULL || Seg->SegColour != 7 || DAT_00652cbc->GoldMode != 0) {
                State = 1000;
            } else {
                if (TheProfile.ToolTips[13] == 1000) {
                    ConstractGoldTimer = ConstractGoldTime;
                }
                Other = ProcessTimer(ConstractGoldTimer);
                State = 999;
                if (Other != 0) {
                    CurrentHintTargetId = DAT_00652cbc->AbilityTargetId;
                    NullCurTargTimer = NullCurTargTime;
                    // STRING: BIONICLE 0x5d2964
                    CurrentHintText = "HINT_GOLDCONSTRACTION";
                    Prompt_GenHint1->Activate(1);
                    HintActive = 1;
                    State = 0;
                }
            }
        }
    } else {
        // STRING: BIONICLE 0x5d2994
        CurrentHintText = "HINT_GONEHERO";
        Prompt_GenHint1->Activate(1);
        CurrentHintTargetId = -1;
        TheProfile.ToolTips[8] = 0;
        HintActive = 1;
        State = TheProfile.ToolTips[13];
    }
Clear:
    TheProfile.ToolTips[13] = State;
    for (Tip = 0; Tip < 16; Tip++) {
        ForceConstractionHint[Tip] = 0;
    }
    State = TheProfile.ToolTips[50];
    if (HintActive == 0) {
        ShownHint = 0;
        if (TheProfile.ToolTips[26] != 0 || ForceConstractionHint[6] != 0) {
            if (DAT_00652cbc->AbilityTargetId == 0 || (Seg = ((TargetInfo *)DAT_00652cbc->AbilityTargetId)->Constraction) == NULL || Seg->SegColour != 6) {
                State = 1000;
            } else {
                State = 999;
                if (ProcessTimer(ConstractPirakaTimer1) != 0 || ForceConstractionHint[6] != 0) {
                    CurrentHintTargetId = DAT_00652cbc->AbilityTargetId;
                    NullCurTargTimer = NullCurTargTime;
                    // STRING: BIONICLE 0x5d2948
                    CurrentHintText = "HINT_PIRAKACONSTRACTIONA";
                    Prompt_GenHint1->Activate(1);
                    ShownHint = 1;
                    State = 0;
                }
            }
            TheProfile.ToolTips[26] = State;
            if (ShownHint != 0) {
                return;
            }
        }
        State = TheProfile.ToolTips[27];
        ShownHint = 0;
        if (TheProfile.ToolTips[27] != 0) {
            if (DAT_00652cbc->AbilityTargetId == 0 || (Seg = ((TargetInfo *)DAT_00652cbc->AbilityTargetId)->Constraction) == NULL || Seg->SegColour != 6 || TheProfile.GetToaAbilityLevel(6) == 0) {
                State = 1000;
            } else {
                if (State == 1000) {
                    ConstractPirakaTimer2 = ConstractPirakaTime2;
                }
                State = 999;
                if (ProcessTimer(ConstractPirakaTimer2) != 0) {
                    CurrentHintTargetId = DAT_00652cbc->AbilityTargetId;
                    NullCurTargTimer = NullCurTargTime;
                    // STRING: BIONICLE 0x5d292c
                    CurrentHintText = "HINT_PIRAKACONSTRACTIONB";
                    Prompt_GenHint1->Activate(1);
                    ShownHint = 1;
                    State = 0;
                }
            }
            TheProfile.ToolTips[27] = State;
            if (ShownHint != 0) {
                return;
            }
        }
        ShownHint = 0;
        if (TheProfile.ToolTips[28] != 0 || ForceConstractionHint[14] != 0) {
            if (DAT_00652cbc->AbilityTargetId == 0 || (Seg = ((TargetInfo *)DAT_00652cbc->AbilityTargetId)->Constraction) == NULL || Seg->SegColour != 14) {
                State = 1000;
            } else {
                State = 999;
                if (ProcessTimer(ConstractVezonTimer1) != 0 || ForceConstractionHint[14] != 0) {
                    CurrentHintTargetId = DAT_00652cbc->AbilityTargetId;
                    NullCurTargTimer = NullCurTargTime;
                    // STRING: BIONICLE 0x5d2914
                    CurrentHintText = "HINT_VEZONCONSTRACTIONA";
                    Prompt_GenHint1->Activate(1);
                    ShownHint = 1;
                    State = 0;
                }
            }
            TheProfile.ToolTips[28] = State;
            if (ShownHint != 0) {
                return;
            }
        }
        State = TheProfile.ToolTips[29];
        ShownHint = 0;
        if (TheProfile.ToolTips[29] != 0) {
            if (DAT_00652cbc->AbilityTargetId == 0 || (Seg = ((TargetInfo *)DAT_00652cbc->AbilityTargetId)->Constraction) == NULL || Seg->SegColour != 14 || TheProfile.GetToaAbilityLevel(14) == 0) {
                State = 1000;
            } else {
                if (State == 1000) {
                    ConstractVezonTimer2 = ConstractVezonTime2;
                }
                State = 999;
                if (ProcessTimer(ConstractVezonTimer2) != 0) {
                    CurrentHintTargetId = DAT_00652cbc->AbilityTargetId;
                    NullCurTargTimer = NullCurTargTime;
                    // STRING: BIONICLE 0x5d28fc
                    CurrentHintText = "HINT_VEZONCONSTRACTIONB";
                    Prompt_GenHint1->Activate(1);
                    ShownHint = 1;
                    State = 0;
                }
            }
            TheProfile.ToolTips[29] = State;
            if (ShownHint != 0) {
                return;
            }
        }
        ShownHint = 0;
        if (TheProfile.ToolTips[22] != 0 || ForceConstractionHint[4] != 0) {
            if (DAT_00652cbc->AbilityTargetId == 0 || (Seg = ((TargetInfo *)DAT_00652cbc->AbilityTargetId)->Constraction) == NULL || Seg->SegColour != 4 || DAT_00652cbc->HasCharacter(4) != 0) {
                State = 1000;
            } else {
                State = 999;
                if (ProcessTimer(ConstractBrownTimer1) != 0 || ForceConstractionHint[4] != 0) {
                    CurrentHintTargetId = DAT_00652cbc->AbilityTargetId;
                    NullCurTargTimer = NullCurTargTime;
                    // STRING: BIONICLE 0x5d28e4
                    CurrentHintText = "HINT_BROWNCONSTRACTIONA";
                    Prompt_GenHint1->Activate(1);
                    ShownHint = 1;
                }
            }
            TheProfile.ToolTips[22] = State;
            if (ShownHint != 0) {
                return;
            }
        }
        ShownHint = 0;
        if (TheProfile.ToolTips[23] != 0) {
            if (DAT_00652cbc->AbilityTargetId == 0 || (Seg = ((TargetInfo *)DAT_00652cbc->AbilityTargetId)->Constraction) == NULL || Seg->SegColour != 4) {
                State = 1000;
            } else {
                if (TheProfile.ToolTips[23] == 1000) {
                    ConstractBrownTimer2 = ConstractBrownTime2;
                }
                State = 999;
                if (ProcessTimer(ConstractBrownTimer2) != 0) {
                    CurrentHintTargetId = DAT_00652cbc->AbilityTargetId;
                    NullCurTargTimer = NullCurTargTime;
                    // STRING: BIONICLE 0x5d28cc
                    CurrentHintText = "HINT_BROWNCONSTRACTIONB";
                    Prompt_GenHint1->Activate(1);
                    ShownHint = 1;
                }
            }
            TheProfile.ToolTips[23] = State;
            if (ShownHint != 0) {
                return;
            }
        }
        State = TheProfile.ToolTips[24];
        ShownHint = 0;
        if (TheProfile.ToolTips[24] != 0) {
            if (DAT_00652cbc->HasCharacter(4) == 0 && DAT_00652cbc->AbilityTargetId != 0 && (Seg = ((TargetInfo *)DAT_00652cbc->AbilityTargetId)->Constraction) != NULL && Seg->SegColour == 4 && Seg->SegColourUpgrade) {
                if (State == 1000) {
                    AbilityBrownTimer1 = AbilityBrownTime1;
                }
                State = 999;
                if (ProcessTimer(AbilityBrownTimer1) != 0) {
                    CurrentHintTargetId = DAT_00652cbc->AbilityTargetId;
                    NullCurTargTimer = NullCurTargTime;
                    // STRING: BIONICLE 0x5d28b8
                    CurrentHintText = "HINT_BROWNABILITYA";
                    Prompt_GenHint1->Activate(1);
                    ShownHint = 1;
                    State = 0;
                }
            } else {
                State = 1000;
            }
            TheProfile.ToolTips[24] = State;
            if (ShownHint != 0) {
                return;
            }
        }
        State = TheProfile.ToolTips[25];
        ShownHint = 0;
        if (TheProfile.ToolTips[25] != 0) {
            if (DAT_00652cbc->HasCharacter(4) == 0 || !(DAT_00652cbc->AbilityTargetId != 0 && (Seg = ((TargetInfo *)DAT_00652cbc->AbilityTargetId)->Constraction) != NULL && Seg->SegColour == 4 && Seg->SegColourUpgrade) || TheProfile.GetToaAbilityLevel(4) == 0) {
                State = 1000;
            } else {
                if (State == 1000) {
                    AbilityBrownTimer2 = AbilityBrownTime2;
                }
                State = 999;
                if (ProcessTimer(AbilityBrownTimer2) != 0) {
                    CurrentHintTargetId = DAT_00652cbc->AbilityTargetId;
                    NullCurTargTimer = NullCurTargTime;
                    // STRING: BIONICLE 0x5d28a4
                    CurrentHintText = "HINT_BROWNABILITYB";
                    Prompt_GenHint1->Activate(1);
                    ShownHint = 1;
                    State = 0;
                }
            }
            TheProfile.ToolTips[25] = State;
            if (ShownHint != 0) {
                return;
            }
        }
        ShownHint = 0;
        if (TheProfile.ToolTips[32] != 0 || ForceConstractionHint[0] != 0) {
            if (DAT_00652cbc->AbilityTargetId == 0 || (Seg = ((TargetInfo *)DAT_00652cbc->AbilityTargetId)->Constraction) == NULL || Seg->SegColour != 0) {
                State = 1000;
            } else {
                State = 999;
                if (ProcessTimer(ConstractRedTimer1) != 0 || ForceConstractionHint[0] != 0) {
                    CurrentHintTargetId = DAT_00652cbc->AbilityTargetId;
                    NullCurTargTimer = NullCurTargTime;
                    // STRING: BIONICLE 0x5d288c
                    CurrentHintText = "HINT_REDCONSTRACTIONA";
                    Prompt_GenHint1->Activate(1);
                    ShownHint = 1;
                    State = 0;
                }
            }
            TheProfile.ToolTips[32] = State;
            if (ShownHint != 0) {
                return;
            }
        }
        State = TheProfile.ToolTips[33];
        ShownHint = 0;
        if (TheProfile.ToolTips[33] != 0) {
            if (DAT_00652cbc->AbilityTargetId == 0 || (Seg = ((TargetInfo *)DAT_00652cbc->AbilityTargetId)->Constraction) == NULL || Seg->SegColour != 0 || TheProfile.GetToaAbilityLevel(0) == 0) {
                State = 1000;
            } else {
                if (State == 1000) {
                    ConstractRedTimer2 = ConstractRedTime2;
                }
                State = 999;
                if (ProcessTimer(ConstractRedTimer2) != 0) {
                    CurrentHintTargetId = DAT_00652cbc->AbilityTargetId;
                    NullCurTargTimer = NullCurTargTime;
                    // STRING: BIONICLE 0x5d2874
                    CurrentHintText = "HINT_REDCONSTRACTIONB";
                    Prompt_GenHint1->Activate(1);
                    ShownHint = 1;
                    State = 0;
                }
            }
            TheProfile.ToolTips[33] = State;
            if (ShownHint != 0) {
                return;
            }
        }
        State = TheProfile.ToolTips[30];
        ShownHint = 0;
        if (TheProfile.ToolTips[30] != 0 && DAT_00652cbc->CurrentAbilityTrigger != NULL && ((ABILITYTRIGGER *)DAT_00652cbc->CurrentAbilityTrigger)->Type == 1 && DAT_00652cbc->HasCharacter(0) == 0) {
            if (State == 1000) {
                AbilityRedTimer1 = AbilityRedTime1;
            }
            if (ProcessTimer(AbilityRedTimer1) != 0) {
                // STRING: BIONICLE 0x5d2860
                CurrentHintText = "HINT_REDABILITYA";
                CurrentHintTargetId = -1;
                Prompt_GenHint1->Activate(1);
                return;
            }
        }
        State = TheProfile.ToolTips[31];
        ShownHint = 0;
        if (TheProfile.ToolTips[31] != 0) {
            if (DAT_00652cbc->CurrentAbilityTrigger == NULL || ((ABILITYTRIGGER *)DAT_00652cbc->CurrentAbilityTrigger)->Type != 1 || DAT_00652cbc->HasCharacter(0) != 0) {
                State = 1000;
            } else {
                if (State == 1000) {
                    AbilityRedTimer2 = AbilityRedTime2;
                }
                State = 999;
                if (ProcessTimer(AbilityRedTimer2) != 0) {
                    // STRING: BIONICLE 0x5d284c
                    CurrentHintText = "HINT_REDABILITYB";
                    CurrentHintTargetId = -1;
                    Prompt_GenHint1->Activate(1);
                    ShownHint = 1;
                }
            }
            TheProfile.ToolTips[31] = State;
            if (ShownHint != 0) {
                return;
            }
        }
        ShownHint = 0;
        if (TheProfile.ToolTips[36] != 0 || ForceConstractionHint[1] != 0) {
            if (DAT_00652cbc->AbilityTargetId == 0 || (Seg = ((TargetInfo *)DAT_00652cbc->AbilityTargetId)->Constraction) == NULL || Seg->SegColour != 1) {
                State = 1000;
            } else {
                State = 999;
                if (ProcessTimer(ConstractBlueTimer1) != 0 || ForceConstractionHint[1] != 0) {
                    CurrentHintTargetId = DAT_00652cbc->AbilityTargetId;
                    NullCurTargTimer = NullCurTargTime;
                    // STRING: BIONICLE 0x5d2834
                    CurrentHintText = "HINT_BLUECONSTRACTIONA";
                    Prompt_GenHint1->Activate(1);
                    ShownHint = 1;
                    State = 0;
                }
            }
            TheProfile.ToolTips[36] = State;
            if (ShownHint != 0) {
                return;
            }
        }
        State = TheProfile.ToolTips[37];
        ShownHint = 0;
        if (TheProfile.ToolTips[37] != 0) {
            if (DAT_00652cbc->AbilityTargetId == 0 || (Seg = ((TargetInfo *)DAT_00652cbc->AbilityTargetId)->Constraction) == NULL || Seg->SegColour != 1 || TheProfile.GetToaAbilityLevel(1) == 0) {
                State = 1000;
            } else {
                if (State == 1000) {
                    ConstractBlueTimer2 = ConstractBlueTime2;
                }
                State = 999;
                if (ProcessTimer(ConstractBlueTimer2) != 0) {
                    CurrentHintTargetId = DAT_00652cbc->AbilityTargetId;
                    NullCurTargTimer = NullCurTargTime;
                    // STRING: BIONICLE 0x5d281c
                    CurrentHintText = "HINT_BLUECONSTRACTIONB";
                    Prompt_GenHint1->Activate(1);
                    ShownHint = 1;
                    State = 0;
                }
            }
            TheProfile.ToolTips[37] = State;
            if (ShownHint != 0) {
                return;
            }
        }
        State = TheProfile.ToolTips[34];
        ShownHint = 0;
        if (TheProfile.ToolTips[34] != 0) {
            if ((*(unsigned char *)((char *)DAT_00652cbc + 0x690) & 8) != 0 || 0.5f <= DAT_00652cbc->EdgeHitTimer[2] || DAT_00652cbc->HasCharacter(1) != 0) {
                State = 1000;
            } else {
                if (State == 1000) {
                    AbilityBlueTimer1 = AbilityBlueTime1;
                }
                State = 999;
                if (ProcessTimer(AbilityBlueTimer1) != 0) {
                    // STRING: BIONICLE 0x5d2808
                    CurrentHintText = "HINT_BLUEABILITYA";
                    CurrentHintTargetId = -1;
                    Prompt_GenHint1->Activate(1);
                    ShownHint = 1;
                }
            }
            TheProfile.ToolTips[34] = State;
            if (ShownHint != 0) {
                return;
            }
        }
        State = TheProfile.ToolTips[35];
        ShownHint = 0;
        if (TheProfile.ToolTips[35] != 0) {
            if ((*(unsigned char *)((char *)DAT_00652cbc + 0x690) & 8) != 0 || 0.5f <= DAT_00652cbc->EdgeHitTimer[2] || DAT_00652cbc->HasCharacter(1) == 0) {
                State = 1000;
            } else {
                if (State == 1000) {
                    AbilityBlueTimer2 = AbilityBlueTime2;
                }
                State = 999;
                if (ProcessTimer(AbilityBlueTimer2) != 0) {
                    // STRING: BIONICLE 0x5d27f4
                    CurrentHintText = "HINT_BLUEABILITYB";
                    CurrentHintTargetId = -1;
                    Prompt_GenHint1->Activate(1);
                    ShownHint = 1;
                }
            }
            TheProfile.ToolTips[35] = State;
            if (ShownHint != 0) {
                return;
            }
        }
        ShownHint = 0;
        if (TheProfile.ToolTips[40] != 0 || ForceConstractionHint[2] != 0) {
            if (DAT_00652cbc->AbilityTargetId == 0 || (Seg = ((TargetInfo *)DAT_00652cbc->AbilityTargetId)->Constraction) == NULL || Seg->SegColour != 2) {
                State = 1000;
            } else {
                State = 999;
                if (ProcessTimer(ConstractGreenTimer1) != 0 || ForceConstractionHint[2] != 0) {
                    CurrentHintTargetId = DAT_00652cbc->AbilityTargetId;
                    NullCurTargTimer = NullCurTargTime;
                    CurrentHintText = "HINT_GREENCONSTRACTIONA";
                    Prompt_GenHint1->Activate(1);
                    ShownHint = 1;
                    State = 0;
                }
            }
            TheProfile.ToolTips[40] = State;
            if (ShownHint != 0) {
                return;
            }
        }
        State = TheProfile.ToolTips[41];
        ShownHint = 0;
        if (TheProfile.ToolTips[41] != 0) {
            if (DAT_00652cbc->AbilityTargetId == 0 || (Seg = ((TargetInfo *)DAT_00652cbc->AbilityTargetId)->Constraction) == NULL || Seg->SegColour != 2 || TheProfile.GetToaAbilityLevel(2) == 0) {
                State = 1000;
            } else {
                if (State == 1000) {
                    ConstractGreenTimer2 = ConstractGreenTime2;
                }
                State = 999;
                if (ProcessTimer(ConstractGreenTimer2) != 0) {
                    CurrentHintTargetId = DAT_00652cbc->AbilityTargetId;
                    NullCurTargTimer = NullCurTargTime;
                    // STRING: BIONICLE 0x5d27dc
                    CurrentHintText = "HINT_GREENCONSTRACTIONB";
                    Prompt_GenHint1->Activate(1);
                    ShownHint = 1;
                    State = 0;
                }
            }
            TheProfile.ToolTips[41] = State;
            if (ShownHint != 0) {
                return;
            }
        }
        State = TheProfile.ToolTips[38];
        ShownHint = 0;
        if (TheProfile.ToolTips[38] != 0) {
            if (DAT_00652cbc->AbilityTargetId == 0 || (((TargetInfo *)DAT_00652cbc->AbilityTargetId)->AbilityJump == 0) || DAT_00652cbc->HasCharacter(2) != 0) {
                State = 1000;
            } else {
                if (State == 1000) {
                    AbilityGreenTimer1 = AbilityGreenTime1;
                }
                State = 999;
                if (ProcessTimer(AbilityGreenTimer1) != 0) {
                    CurrentHintTargetId = DAT_00652cbc->AbilityTargetId;
                    NullCurTargTimer = NullCurTargTime;
                    // STRING: BIONICLE 0x5d27c8
                    CurrentHintText = "HINT_GREENABILITYA";
                    Prompt_GenHint1->Activate(1);
                    ShownHint = 1;
                }
            }
            TheProfile.ToolTips[38] = State;
            if (ShownHint != 0) {
                return;
            }
        }
        State = TheProfile.ToolTips[39];
        ShownHint = 0;
        if (TheProfile.ToolTips[39] != 0) {
            if (DAT_00652cbc->AbilityTargetId == 0 || (((TargetInfo *)DAT_00652cbc->AbilityTargetId)->AbilityJump == 0) || DAT_00652cbc->HasCharacter(2) == 0) {
                State = 1000;
            } else {
                if (State == 1000) {
                    AbilityGreenTimer2 = AbilityGreenTime2;
                }
                State = 999;
                if (ProcessTimer(AbilityGreenTimer2) != 0) {
                    CurrentHintTargetId = DAT_00652cbc->AbilityTargetId;
                    NullCurTargTimer = NullCurTargTime;
                    // STRING: BIONICLE 0x5d27b4
                    CurrentHintText = "HINT_GREENABILITYB";
                    Prompt_GenHint1->Activate(1);
                    ShownHint = 1;
                }
            }
            TheProfile.ToolTips[39] = State;
            if (ShownHint != 0) {
                return;
            }
        }
        ShownHint = 0;
        if (TheProfile.ToolTips[42] != 0 || ForceConstractionHint[3] != 0) {
            if (DAT_00652cbc->AbilityTargetId == 0 || (Seg = ((TargetInfo *)DAT_00652cbc->AbilityTargetId)->Constraction) == NULL || Seg->SegColour != 3) {
                State = 1000;
            } else {
                State = 999;
                if (ProcessTimer(ConstractWhiteTimer1) != 0 || ForceConstractionHint[3] != 0) {
                    CurrentHintTargetId = DAT_00652cbc->AbilityTargetId;
                    NullCurTargTimer = NullCurTargTime;
                    // STRING: BIONICLE 0x5d279c
                    CurrentHintText = "HINT_WHITECONSTRACTIONA";
                    Prompt_GenHint1->Activate(1);
                    ShownHint = 1;
                    State = 0;
                }
            }
            TheProfile.ToolTips[42] = State;
            if (ShownHint != 0) {
                return;
            }
        }
        State = TheProfile.ToolTips[43];
        ShownHint = 0;
        if (TheProfile.ToolTips[43] != 0) {
            if (DAT_00652cbc->AbilityTargetId == 0 || (Seg = ((TargetInfo *)DAT_00652cbc->AbilityTargetId)->Constraction) == NULL || Seg->SegColour != 3 || TheProfile.GetToaAbilityLevel(3) == 0) {
                State = 1000;
            } else {
                if (State == 1000) {
                    ConstractWhiteTimer2 = ConstractWhiteTime2;
                }
                State = 999;
                if (ProcessTimer(ConstractWhiteTimer2) != 0) {
                    CurrentHintTargetId = DAT_00652cbc->AbilityTargetId;
                    NullCurTargTimer = NullCurTargTime;
                    // STRING: BIONICLE 0x5d2784
                    CurrentHintText = "HINT_WHITECONSTRACTIONB";
                    Prompt_GenHint1->Activate(1);
                    ShownHint = 1;
                    State = 0;
                }
            }
            TheProfile.ToolTips[43] = State;
            if (ShownHint != 0) {
                return;
            }
        }
        State = TheProfile.ToolTips[44];
        ShownHint = 0;
        if (TheProfile.ToolTips[44] != 0) {
            if (DAT_00652cbc->SniperTargetId == 0 || DAT_00652cbc->HasCharacter(3) != 0) {
                State = 1000;
            } else {
                if (State == 1000) {
                    AbilityWhiteTimer1 = AbilityWhiteTime1;
                }
                State = 999;
                if (ProcessTimer(AbilityWhiteTimer1) != 0) {
                    // STRING: BIONICLE 0x5d2770
                    CurrentHintText = "HINT_WHITEABILITYA";
                    CurrentHintTargetId = -1;
                    Prompt_GenHint1->Activate(1);
                    ShownHint = 1;
                }
            }
            TheProfile.ToolTips[44] = State;
            if (ShownHint != 0) {
                return;
            }
        }
        State = TheProfile.ToolTips[45];
        ShownHint = 0;
        if (TheProfile.ToolTips[45] != 0) {
            if (DAT_00652cbc->SniperTargetId == 0 || DAT_00652cbc->HasCharacter(3) == 0) {
                State = 1000;
            } else {
                if (State == 1000) {
                    AbilityWhiteTimer2 = AbilityWhiteTime2;
                }
                State = 999;
                if (ProcessTimer(AbilityWhiteTimer2) != 0) {
                    // STRING: BIONICLE 0x5d275c
                    CurrentHintText = "HINT_WHITEABILITYB";
                    CurrentHintTargetId = -1;
                    Prompt_GenHint1->Activate(1);
                    ShownHint = 1;
                }
            }
            TheProfile.ToolTips[45] = State;
            if (ShownHint != 0) {
                return;
            }
        }
        ShownHint = 0;
        if (TheProfile.ToolTips[46] != 0 || ForceConstractionHint[5] != 0) {
            if (DAT_00652cbc->AbilityTargetId == 0 || (Seg = ((TargetInfo *)DAT_00652cbc->AbilityTargetId)->Constraction) == NULL || Seg->SegColour != 5) {
                State = 1000;
            } else {
                State = 999;
                if (ProcessTimer(ConstractBlackTimer1) != 0 || ForceConstractionHint[5] != 0) {
                    CurrentHintTargetId = DAT_00652cbc->AbilityTargetId;
                    NullCurTargTimer = NullCurTargTime;
                    // STRING: BIONICLE 0x5d2744
                    CurrentHintText = "HINT_BLACKCONSTRACTIONA";
                    Prompt_GenHint1->Activate(1);
                    ShownHint = 1;
                    State = 0;
                }
            }
            TheProfile.ToolTips[46] = State;
            if (ShownHint != 0) {
                return;
            }
        }
        State = TheProfile.ToolTips[47];
        ShownHint = 0;
        if (TheProfile.ToolTips[47] != 0) {
            if (DAT_00652cbc->AbilityTargetId == 0 || (Seg = ((TargetInfo *)DAT_00652cbc->AbilityTargetId)->Constraction) == NULL || Seg->SegColour != 5 || TheProfile.GetToaAbilityLevel(5) == 0) {
                State = 1000;
            } else {
                if (State == 1000) {
                    ConstractBlackTimer2 = ConstractBlackTime2;
                }
                State = 999;
                if (ProcessTimer(ConstractBlackTimer2) != 0) {
                    CurrentHintTargetId = DAT_00652cbc->AbilityTargetId;
                    NullCurTargTimer = NullCurTargTime;
                    // STRING: BIONICLE 0x5d272c
                    CurrentHintText = "HINT_BLACKCONSTRACTIONB";
                    Prompt_GenHint1->Activate(1);
                    ShownHint = 1;
                    State = 0;
                }
            }
            TheProfile.ToolTips[47] = State;
            if (ShownHint != 0) {
                return;
            }
        }
        State = TheProfile.ToolTips[48];
        ShownHint = 0;
        if (TheProfile.ToolTips[48] != 0) {
            if (DAT_00652cbc->CurrentAbilityTrigger == NULL || ((ABILITYTRIGGER *)DAT_00652cbc->CurrentAbilityTrigger)->Type != 6 || DAT_00652cbc->HasCharacter(5) != 0) {
                State = 1000;
            } else {
                if (State == 1000) {
                    AbilityBlackTimer1 = AbilityBlackTime1;
                }
                State = 999;
                if (ProcessTimer(AbilityBlackTimer1) != 0) {
                    // STRING: BIONICLE 0x5d2718
                    CurrentHintText = "HINT_BLACKABILITYA";
                    CurrentHintTargetId = -1;
                    Prompt_GenHint1->Activate(1);
                    ShownHint = 1;
                }
            }
            TheProfile.ToolTips[48] = State;
            if (ShownHint != 0) {
                return;
            }
        }
        State = TheProfile.ToolTips[49];
        ShownHint = 0;
        if (TheProfile.ToolTips[49] != 0) {
            if (DAT_00652cbc->CurrentAbilityTrigger == NULL || ((ABILITYTRIGGER *)DAT_00652cbc->CurrentAbilityTrigger)->Type != 6 || DAT_00652cbc->HasCharacter(5) == 0) {
                State = 1000;
            } else {
                if (State == 1000) {
                    AbilityBlackTimer2 = AbilityBlackTime2;
                }
                State = 999;
                if (ProcessTimer(AbilityBlackTimer2) != 0) {
                    // STRING: BIONICLE 0x5d2704
                    CurrentHintText = "HINT_BLACKABILITYB";
                    CurrentHintTargetId = -1;
                    Prompt_GenHint1->Activate(1);
                    ShownHint = 1;
                }
            }
            TheProfile.ToolTips[49] = State;
            if (ShownHint != 0) {
                return;
            }
        }
        State = TheProfile.ToolTips[50];
        if (TheProfile.ToolTips[50] != 0) {
            if (DAT_00652cbc->AbilityTargetId == 0 || !((TargetInfo *)DAT_00652cbc->AbilityTargetId)->Critter) {
                State = 1000;
            } else {
                if (TheProfile.ToolTips[50] == 1000) {
                    CritterTimer1 = CritterTime1;
                }
                Other = ProcessTimer(CritterTimer1);
                State = 999;
                if (Other != 0) {
                    CurrentHintTargetId = DAT_00652cbc->AbilityTargetId;
                    NullCurTargTimer = NullCurTargTime;
                    // STRING: BIONICLE 0x5d26f4
                    CurrentHintText = "HINT_CRITTER";
                    Prompt_GenHint1->Activate(1);
                    TheProfile.ToolTips[50] = 0;
                    return;
                }
            }
        }
    }
    TheProfile.ToolTips[50] = State;
}
// FUNCTION: BIONICLE 0x4668e0
void Help::GenAbility(VuVec *TargetPos, int Colour, int CorrectType, int InRange) {
    float TargetX;
    float TargetY;
    int DoAbilityStuff;

    DoAbilityStuff = 0;
    if (Prompt_GenAbility[Colour] != NULL && Prompt_GenToa[Colour] != NULL && Prompt_GenChange[Colour] != NULL) {
        if (CorrectType != 0 && TargetPos != NULL) {
            VuVec v;
            VuVec *dst = &GenPromptLocation[Colour];

            v.x = TargetPos->x;
            v.y = TargetPos->y;
            *(int *)&v.z = *(int *)&TargetPos->z;
            *(int *)&v.w = *(int *)&TargetPos->w;
            dst->x = v.x;
            dst->y = v.y;
            *(int *)&dst->z = *(int *)&v.z;
            *(int *)&dst->w = *(int *)&v.w;
            GenPromptLocationActive[Colour] = 1;
            IdealToa = Colour;
            DoAbilityStuff = 1;
        }
        if (GenPromptLocationActive[Colour] != 0) {
            TheTargetManager->GenerateTargetScreenCoordsFromLoc(&GenPromptLocation[Colour], &DAT_00652cbc->UseCamMtx, &TargetX, &TargetY);
            Prompt_GenAbility[Colour]->SetCurrentPos(TargetX, TargetY);
            Prompt_GenToa[Colour]->SetCurrentPos(TargetX, TargetY);
            Prompt_GenChange[Colour]->SetCurrentPos(TargetX, TargetY);
            if (!Prompt_GenAbility[Colour]->active && !Prompt_GenToa[Colour]->active && !Prompt_GenChange[Colour]->active) {
                GenPromptLocationActive[Colour] = 0;
            }
        }
        if (DoAbilityStuff != 0) {
            if (DAT_00652cbc->CharacterDeathTime[Colour] != 0.0f) {
                AlternateFlashGuiWindows(Prompt_GenToa[Colour], NULL, GenAbilityToggle[Colour]);
            } else if (DAT_00652cbc->CurrentCharacterSlot != Colour) {
                AlternateFlashGuiWindows(Prompt_GenToa[Colour], Prompt_GenChange[Colour], GenAbilityToggle[Colour]);
            } else if (InRange != 0) {
                AlternateFlashGuiWindows(Prompt_GenAbility[Colour], NULL, GenAbilityToggle[Colour]);
            } else {
                AlternateFlashGuiWindows(Prompt_GenToa[Colour], NULL, GenAbilityToggle[Colour]);
            }
        }
    }
}
