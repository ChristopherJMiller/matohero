#include "frontend.h"

#include "gamesys.h"
#include "lev.h"
#include "charsys/charbase.h"
#include "target.h"
#include "soundmgr.h"

extern "C" {
#include "folded.h"
#include "nutex.h"
#include "nufile.h"
#include "nustring.h"
#include "nuvec.h"
#include "numtl.h"
#include "numtx.h"
#include "gamelib/audio.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
}

/* game/frontend.cpp (PS2: Bionicle.ps2/frontend.cpp), part 1: PC 0x42f8d0 on. The front
 * end's rooms: the map room, the boss room, the unlock room's button walls, the shop. */

extern "C" void NuGScnRndr3(NUGSCN *scn);
extern "C" void NuGScnUpdate(NUGSCN *scn, float dt);
struct AIMESSAGESYS_s;
extern "C" AIMESSAGE *SetAIMessage(AIMESSAGESYS_s *sys, char *name, float val, AIMESSAGE *message);
extern "C" void NuRndrClear(int flags, unsigned int colour, float depth);
int SafeCharBaseCloseCharDef(CHARDEF *CharDef);
int charbaseSetAnim(CHARINST *i, int state, int flags);
int charbaseInitCharDef(CHARDEF *cd, VARIPTR *ptr, VARIPTR end, char *prefix);
int charbaseUpdateInst(CHARINST *i, float time_inc);
int charbaseRenderInst(CHARINST *i, NUMTX *altmtx, NUMTX *mtx_array, unsigned short *layer_mask, int simple_eval);

typedef char SizeCheck_MapRoom[sizeof(MapRoomStuff) == 0x16d0 ? 1 : -1];
typedef char SizeCheck_BossRoom[sizeof(BossRoomStuff) == 0x8c0 ? 1 : -1];
typedef char SizeCheck_ButtonWall[sizeof(ButtonWall) == 0x360 ? 1 : -1];
typedef char SizeCheck_UnlockRoom[sizeof(UnlockRoomStuff) == 0xa50 ? 1 : -1];
typedef char SizeCheck_Shop[sizeof(CShopRoom) == 0x3c0 ? 1 : -1];

/* Placeholder globals of other game files. */
extern char *DAT_006509e8;
extern LevelManager *DAT_006517c0;
extern int *DAT_0064dc44;
extern float DAT_0064ebb4;
extern FPSPlayer *DAT_00652cbc;
extern float FRAMETIME;
extern int DAT_0064e484;
extern char *DAT_0064dc80;
extern NAMEID CDiffCreNameList[];
extern int DAT_0064ebc0;
extern void Func_49fa80(VARIPTR *Buffer, VARIPTR End, char *File);
extern void *Func_49f790(int Size, int Align);
extern void Func_49f8d0(char *File, NUFPCOMJMP *Table);
extern NAMEID ColourList[];
extern char *DAT_0064e1f8;
extern creaturedata_s *DAT_0064ead0[18];
/* The front end (PS2: TheFrontEnd; the placeholder is typed int *). */
/* The game's AI system's message system (PS2: TheGameAI->MessageSys). */
#define AIMESSAGES (*(AIMESSAGESYS_s **)(DAT_0064dc80 + 0x1564))
#define TheFrontEnd ((FrontEnd *)DAT_0064dc44)
/* The beach cutscene the cheat menu forces (PS2: FORCEBEACHCUT). */
// GLOBAL: BIONICLE 0x6006a8
int FORCEBEACHCUT = -1;
extern GUIMaker *theGuiMaker;
extern CreatureData CData;
extern int DAT_0064ebc8;
extern int DAT_0064cdd0;
extern float CALCPOW_0_1f;
extern NAMEID BossCDataNameList[13];
extern float DAT_00605970;
/* A debug switch of the front end's: draw the scenes' bounds once (PS2: DrawSceneBounds?). */
extern int DAT_0064dc40;
extern char *DAT_0064d410;
extern TargetManager *TheTargetManager;
extern CHARACTERATTRIB DAT_0063a7c0[6];

/* The PS2 calls it with three arguments (the declared fourth is unused). */
typedef void NUMTLCREATEVARIANTS3(NUMTL *forced, unsigned int *shaders, int n);

/* The front end's view of levelmgr.h's CONTEXTMOVEDATA (not merged yet): its first 0x58 bytes. */
struct CONTEXTVIEW {
    char *Name;
    BIOSPLINE *Bounds;
    BIOSPLINE *FrontSpline;
    BIOSPLINE *BackSpline;
    BIOSPLINE *PointSpline;
    BIOSPLINE *InterestSpline;
    BIOSPLINE *CentreSpline;
    BIOSPLINE *TargetSpline;
    void *EdgeSpline;
    void *SetMessage;
    void *WaitStartMessage;
    void *WaitEndMessage;
    int NumTargets;
    void *TargetHolder;
    void *TargetShootable;
    int ForcedInterestPoint;
    int ForcedExit;
    int Backoff;
    int Active;
    int InitialActive;
    int Type;
    int DisableTargets;
};
#define CTX(c) ((CONTEXTVIEW *)(c))
#define CONTEXT_DISABLETARGETS(c) (CTX(c)->DisableTargets)
/* LevelManager::CurrentContextMoveArea (levelmgr.h). */
#define LEVELMANAGER_CURRENTCONTEXT(lm) (*(void **)((char *)(lm) + 0x934))
/* FPSPlayer fields gamesys.h doesn't name. */
struct PLAYERVIEW {
    char pad_0000[0x1444];
    int State1444;
    char pad_1448[0x14b4 - 0x1448];
    int Field14b4;
};
#define PLAYER ((PLAYERVIEW *)DAT_00652cbc)
#define DrawDebugSphere3 ((void (*)(VuVec *, float, int, int, int, float))NuEmptyFolded)

/* The front end's data, in the PC's order (names are the PS2's; the PC keeps the zero
 * statics in bss). */

// GLOBAL: BIONICLE 0x600508
NAMEID BossHeadList[7] = {
    // STRING: BIONICLE 0x5ca74c
    {0, "boss_head_volcano"},
    // STRING: BIONICLE 0x5ca73c
    {1, "boss_head_water"},
    // STRING: BIONICLE 0x5ca724
    {2, "boss_head_stronghold"},
    // STRING: BIONICLE 0x5ca710
    {3, "boss_head_mountain"},
    // STRING: BIONICLE 0x5ca6fc
    {4, "boss_head_jungle"},
    // STRING: BIONICLE 0x5ca6e8
    {5, "boss_head_desert"},
    {-1, NULL},
};

// GLOBAL: BIONICLE 0x600540
NAMEID ZamorSphereList[7] = {
    // STRING: BIONICLE 0x5ca6d4
    {0, "zamorsphere_volcano"},
    // STRING: BIONICLE 0x5ca6c0
    {1, "zamorsphere_water"},
    // STRING: BIONICLE 0x5ca6a8
    {2, "zamorsphere_stronghold"},
    // STRING: BIONICLE 0x5ca690
    {3, "zamorsphere_mountain"},
    // STRING: BIONICLE 0x5ca67c
    {4, "zamorsphere_jungle"},
    // STRING: BIONICLE 0x5ca668
    {5, "zamorsphere_desert"},
    {-1, NULL},
};

/* Stops the map room drawing its doors. */
// GLOBAL: BIONICLE 0x64dc48
static int STOPDOORDRAW;

/* Every boss unlocked (a debug switch). */
// GLOBAL: BIONICLE 0x64dc5c
static int HACKBOSSUNLOCKED;

/* The boss models' scales in the boss room, by boss. */
// GLOBAL: BIONICLE 0x6004b0
static float BossScales[12] = {1.6f, 1.6f, 1.6f, 1.6f, 1.6f, 1.6f, 1.0f, 1.15f, 0.9f, 1.15f, 1.35f, 1.0f};

/* How long the boss room's animations play before switching. */
// GLOBAL: BIONICLE 0x6006ac
static float BOSS_ANIM_SWITCH_TIME = 3.0f;

// GLOBAL: BIONICLE 0x6006b0
static char *BossAnimListA[6] = {
    // STRING: BIONICLE 0x5c8460
    "Idle",
    // STRING: BIONICLE 0x5ca304
    "Tub_Lift_Up",
    // STRING: BIONICLE 0x5ca2f8
    "Tub_Idle",
    // STRING: BIONICLE 0x5ca2ec
    "Tub_Down",
    // STRING: BIONICLE 0x5ca2e0
    "Tub_Move",
    NULL,
};

/* Why the last button wall screen failed to load (PS2: BGFILEERROR). */
// GLOBAL: BIONICLE 0x6006dc
static int BGFILEERROR = -1;

// GLOBAL: BIONICLE 0x64d840
HintBox CShopRoom::BoxText[64];

// GLOBAL: BIONICLE 0x64d440
HintBox CShopRoom::CheatText[64];

// GLOBAL: BIONICLE 0x64dc78
TOACFG *CShopRoom::Toa;

// GLOBAL: BIONICLE 0x600874
int CShopRoom::NumItems[3] = {0, 0, 6};

/* The PC allocates the shop's tables here (curToa: the toa shop.cfg is reading). */
// GLOBAL: BIONICLE 0x64dc7c
TOACFG *CShopRoom::curToa;


/* The unlock room's button walls' camera distances and starting angles (PS2:
 * ACHIEVEMENTSCAMDIST, MASKCAMDIST, CHARCAMDIST; ACHIEVEMENTSBACKUPANGY, MASKBACKUPANGY,
 * CHARACTERBACKUPANGY). */
// GLOBAL: BIONICLE 0x600310
static float ACHIEVEMENTSCAMDIST = -13.5f;

// GLOBAL: BIONICLE 0x600314
static float MASKCAMDIST = -22.0f;

// GLOBAL: BIONICLE 0x600318
static float CHARCAMDIST = -18.0f;

// GLOBAL: BIONICLE 0x64dc60
static int ACHIEVEMENTSBACKUPANGY;

// GLOBAL: BIONICLE 0x64dc64
static int MASKBACKUPANGY;

// GLOBAL: BIONICLE 0x6006c8
static int CHARACTERBACKUPANGY = 0x4000;

/* The front end's objects the zones and rooms look up in the hub scene. */
// GLOBAL: BIONICLE 0x6004e0
NAMEID FrontEndObjList[5] = {
    // STRING: BIONICLE 0x5ca78c
    {0, "Button"},
    // STRING: BIONICLE 0x5ca780
    {1, "AiCenter"},
    // STRING: BIONICLE 0x5ca774
    {2, "MasksCenter"},
    // STRING: BIONICLE 0x5ca760
    {3, "AchievementCentre"},
    {-1, NULL},
};

/* The door material the map room draws every door with: -1 each door's own, -2 none. */
// GLOBAL: BIONICLE 0x600578
static int FORCEDOORMTL = -1;

/* How far the doors are pushed towards the player. */
// GLOBAL: BIONICLE 0x60057c
static float TESTDOORSCALE = 0.05f;

// GLOBAL: BIONICLE 0x600588
NAMEID PirCutList[12] = {
    // STRING: BIONICLE 0x5ca638
    {1, "Levels\\PirakaBeach\\cutscenes\\SeeSawPiraka.cu2"},
    // STRING: BIONICLE 0x5ca604
    {2, "Levels\\PirakaBeach\\cutscenes\\SunLoungerPiraka.cu2"},
    // STRING: BIONICLE 0x5ca5d4
    {3, "Levels\\PirakaBeach\\cutscenes\\BroncoPiraka.cu2"},
    // STRING: BIONICLE 0x5ca5a8
    {4, "Levels\\PirakaBeach\\cutscenes\\PirakaMix.cu2"},
    // STRING: BIONICLE 0x5ca578
    {5, "Levels\\PirakaBeach\\cutscenes\\PirakaDance.cu2"},
    // STRING: BIONICLE 0x5ca550
    {6, "Levels\\PirakaBeach\\cutscenes\\Diving.cu2"},
    // STRING: BIONICLE 0x5ca528
    {7, "Levels\\PirakaBeach\\cutscenes\\VipBar.cu2"},
    // STRING: BIONICLE 0x5ca4f8
    {8, "Levels\\PirakaBeach\\cutscenes\\PedaloPiraka.cu2"},
    // STRING: BIONICLE 0x5ca4cc
    {9, "Levels\\PirakaBeach\\cutscenes\\WindSurfer.cu2"},
    // STRING: BIONICLE 0x5ca49c
    {10, "Levels\\PirakaBeach\\cutscenes\\ShootingPiraka.cu2"},
    // STRING: BIONICLE 0x5ca46c
    {11, "Levels\\PirakaBeach\\cutscenes\\FitnessPiraka.cu2"},
    // STRING: BIONICLE 0x5ca438
    {12, "Levels\\PirakaBeach\\cutscenes\\SandCastlesPiraka.cu2"},
};

// GLOBAL: BIONICLE 0x6005e8
NAMEID PirSfxList[12] = {
    // STRING: BIONICLE 0x5ca42c
    {1, "PB_SeeSaw"},
    // STRING: BIONICLE 0x5ca41c
    {2, "PB_SunLounger"},
    // STRING: BIONICLE 0x5ca410
    {3, "PB_Bronco"},
    // STRING: BIONICLE 0x5ca400
    {4, "PB_Piraka_Mix"},
    // STRING: BIONICLE 0x5ca3f0
    {5, "PB_Piraka_Dance"},
    // STRING: BIONICLE 0x5ca3e0
    {6, "PB_DivingBoard"},
    // STRING: BIONICLE 0x5ca3d4
    {7, "PB_VIP_Bar"},
    // STRING: BIONICLE 0x5ca3c8
    {8, "PB_Pedalo"},
    // STRING: BIONICLE 0x5ca3b8
    {9, "PB_WindSurfer"},
    // STRING: BIONICLE 0x5ca3a4
    {10, "PB_ShootingGallery"},
    // STRING: BIONICLE 0x5ca398
    {11, "PB_Fitness"},
    // STRING: BIONICLE 0x5ca388
    {12, "PB_SandCastle"},
};

// GLOBAL: BIONICLE 0x600648
NAMEID PirCreList[6] = {
    // STRING: BIONICLE 0x5ca380
    {1, "Piraka1"},
    // STRING: BIONICLE 0x5ca378
    {2, "Piraka2"},
    // STRING: BIONICLE 0x5ca370
    {3, "Piraka3"},
    // STRING: BIONICLE 0x5ca368
    {4, "Piraka4"},
    // STRING: BIONICLE 0x5ca360
    {5, "Piraka5"},
    // STRING: BIONICLE 0x5ca358
    {6, "Piraka6"},
};

// GLOBAL: BIONICLE 0x600678
NAMEID PirAIList[6] = {
    // STRING: BIONICLE 0x5ca34c
    {1, "AIPiraka1"},
    // STRING: BIONICLE 0x5ca340
    {2, "AIPiraka2"},
    // STRING: BIONICLE 0x5ca334
    {3, "AIPiraka3"},
    // STRING: BIONICLE 0x5ca328
    {4, "AIPiraka4"},
    // STRING: BIONICLE 0x5ca31c
    {5, "AIPiraka5"},
    // STRING: BIONICLE 0x5ca310
    {6, "AIPiraka6"},
};

// FUNCTION: BIONICLE 0x42f8d0
void MapRoomStuff::LoadTempStuff(FENDMEMSLOT *Slot) {
    char Path[128];
    char Name[16];
    NUHSPECIAL Special;
    unsigned int Shaders[2];
    int i;
    int j;

    Slot->BufferPntr.intaddr = (Slot->BufferStart.intaddr + 63) & 0xffffffc0;
    // STRING: BIONICLE 0x5ca930
    sprintf(Path, "%s\\MapRoom.gsc", *(char **)(DAT_006509e8 + 4));
    DonorScene = NuGScnRead(&Slot->BufferPntr, Slot->BufferEnd, Path);
    for (i = 0; i < 32; i++) {
        (&DoorMtl[0][0])[i] = NULL;
    }
    if (DonorScene != NULL) {
        for (i = 0; i < 8; i++) {
            for (j = 0; j < 4; j++) {
                sprintf(Name, "%s%d", Game.LevelsAvailable->LevelSet[i + 2].Name, j + 1);
                NuSpecialFind(DonorScene, &Special, Name, 0);
                if (NuSpecialExistsFn(&Special) != 0) {
                    DoorMtl[i][j] = NuSpecialGetMtl(&Special, 0);
                    Shaders[0] = 0x1800901;
                    Shaders[1] = 0x1800f01;
                    ((NUMTLCREATEVARIANTS3 *)NuMtlCreateVariants)(DoorMtl[i][j], Shaders, 2);
                }
            }
        }
        if (DonorScene != NULL) {
            for (i = 0; i < 6; i++) {
                NuSpecialFind(DonorScene, &VortexMasks[i + 2][0], BossHeadList[i].Name, 0);
            }
            for (i = 0; i < 6; i++) {
                NuSpecialFind(DonorScene, &VortexMasks[i + 2][1], ZamorSphereList[i].Name, 0);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x42fb70
int MapRoomStuff::Enter() {
    VuMtx TestDrawMtx;
    int i;
    int j;

    Active = 1;
    DAT_006517c0->WaitIntroCutscene = 0;
    if (ContextArea != NULL) {
        CONTEXT_DISABLETARGETS(ContextArea) = 0;
    }
    ChosenZone = -1;
    ChosenLevelIndx = -1;
    vortexChosen = -1;
    LevelSelected = 0;
    GotTempStuff = 0;
    TitleWindow->Activate(1);
    AboutToPlayACutScene = 0;
    for (i = 0; i < 6; i++) {
        if (TheProfile.PlayedZoneUnlockCutscene[i] == 0 && TheProfile.GetLevelUnlocked(Game.LevelsAvailable->CompletionId[Game.LevelsAvailable->LevelSet[i + 2].Indx]) != 0) {
            AboutToPlayACutScene = 1;
            break;
        }
    }
    if (Parent->MainHub != 0 && DAT_0064ebb4 < 1.0f && AboutToPlayACutScene != 0 && DAT_006517c0 != NULL) {
        DAT_006517c0->WaitIntroCutscene = 1;
    }
    for (i = 0; i < 8; i++) {
        if (ZoneUnlockCuts[i] != NULL) {
            if (TheProfile.PlayedZoneUnlockCutscene[i] != 0) {
                theCutSceneManager->Play((CUTSCENE *)ZoneUnlockCuts[i], 0, 1, 0, 0, 1, 0, -1, 0, 0);
            } else {
                instNuGCutSceneReset(ZoneUnlockCuts[i]);
            }
        }
    }
    for (i = 0; i < 8; i++) {
        for (j = 0; j < 4; j++) {
            if (LevelUnlockCuts[i][j] != NULL) {
                if (((char *)TheProfile.PlayedLevelUnlockCutscene)[i * 4 + j] != 0) {
                    theCutSceneManager->Play((CUTSCENE *)LevelUnlockCuts[i][j], 0, 1, 0, 0, 1, 0, -1, 0, 0);
                } else {
                    instNuGCutSceneReset(LevelUnlockCuts[i][j]);
                }
            }
            if (NuSpecialExistsFn(&LevelVortex[i][j]) != 0) {
                TestDrawMtx = *(VuMtx *)NuSpecialGetDrawMtx(&LevelVortex[i][j]);
                BaseVortexDrawMtx[i][j] = TestDrawMtx;
            }
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x42fd70
int MapRoomStuff::Exit() {
    Active = 0;
    if (LevelSelectMenu != NULL) {
        LevelSelectMenu->Activate(0);
    }
    if (NewLevelSelectWindowA != NULL) {
        NewLevelSelectWindowA->Activate(0);
    }
    if (NewLevelSelectWindowB != NULL) {
        NewLevelSelectWindowB->Activate(0);
    }
    if (NewLevelSelectWindowC != NULL) {
        NewLevelSelectWindowC->Activate(0);
    }
    if (NewZoneSelectWindow != NULL) {
        NewZoneSelectWindow->Activate(0);
    }
    if (ZoneInfoWindow != NULL) {
        ZoneInfoWindow->Activate(0);
    }
    if (TitleWindow != NULL) {
        TitleWindow->Activate(0);
    }
    if (LevelInfoWindow != NULL) {
        LevelInfoWindow->Activate(0);
    }
    if (LevelInfoWindowSpec != NULL) {
        LevelInfoWindowSpec->Activate(0);
    }
    if (LevelInfoWindowBonus != NULL) {
        LevelInfoWindowBonus->Activate(0);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x42fe10
void MapRoomStuff::Initialise(int SoftReset, FrontEnd *_Parent, VARIPTR *Buffer, VARIPTR *BufferEnd) {
    SPLINEHOLDER Spline;
    char Name[32];
    int i;
    int j;

    // STRING: BIONICLE 0x5caa88
    ContextArea = DAT_006517c0->FindContextMovementByName("MapRoom");
    Parent = _Parent;
    // STRING: BIONICLE 0x5caa7c
    LevelSelectMenu = theGuiMaker->FindWindow("MainLvlSel", 1);
    // STRING: BIONICLE 0x5caa6c
    NewLevelSelectWindowA = theGuiMaker->FindWindow("NewLevelInfo", 1);
    // STRING: BIONICLE 0x5caa5c
    NewLevelSelectWindowB = theGuiMaker->FindWindow("NewLevelPressX", 1);
    // STRING: BIONICLE 0x5caa4c
    NewLevelSelectWindowC = theGuiMaker->FindWindow("NewLevelLocked", 1);
    // STRING: BIONICLE 0x5caa40
    NewZoneSelectWindow = theGuiMaker->FindWindow("NewZoneInfo", 1);
    // STRING: BIONICLE 0x5caa34
    LevelInfoWindow = theGuiMaker->FindWindow("LevelInfo", 1);
    // STRING: BIONICLE 0x5caa28
    ZoneInfoWindow = theGuiMaker->FindWindow("ZoneInfo", 1);
    // STRING: BIONICLE 0x5caa14
    LevelInfoWindowSpec = theGuiMaker->FindWindow("LevelInfoSpecial", 1);
    // STRING: BIONICLE 0x5caa04
    LevelInfoWindowBonus = theGuiMaker->FindWindow("LevelInfoBonus", 1);
    // STRING: BIONICLE 0x5ca9f4
    TitleWindow = theGuiMaker->FindWindow("MapRoomTitle", 1);
    // STRING: BIONICLE 0x5ca9e0
    PortalOpenSfx = GetSfxId("Portal_playblast");
    for (i = 0; i < 8; i++) {
        for (j = 0; j < 4; j++) {
            // STRING: BIONICLE 0x5ca9d8
            sprintf(Name, "z%s%d", Game.LevelsAvailable->LevelSet[i + 2].Name, j + 1);
            NuSpecialFind(*(NUGSCN **)(DAT_006509e8 + 0xc), &NewDoors[i][j], Name, 0);
            if (NuSpecialExistsFn(&NewDoors[i][j]) != 0) {
                NuSpecialSetVisibility(&NewDoors[i][j], 0);
                BaseDoorDrawMtx[i][j] = *(VuMtx *)NuSpecialGetDrawMtx(&NewDoors[i][j]);
            }
            // STRING: BIONICLE 0x5ca9c8
            sprintf(Name, "%s_portal_%d", Game.LevelsAvailable->LevelSet[i + 2].Name, j + 1);
            NuSpecialFind(*(NUGSCN **)(DAT_006509e8 + 0xc), &LevelVortex[i][j], Name, 0);
        }
    }
    if (SoftReset == 0) {
        if (((FrontEnd *)DAT_0064dc44)->MainHub != 0) {
            if (DAT_006517c0 != NULL) {
                DAT_006517c0->WaitIntroCutscene = 1;
            }
            AboutToPlayACutScene = 1;
        }
        // STRING: BIONICLE 0x5ca9b4
        GenSplineFind(*(NUGSCN **)(DAT_006509e8 + 0xc), "MapCutTriggerZone", &Spline);
        ZoneCutTriggerSpline = GenerateBioSpline(&Spline, 0, 1, 0, 2.5f, Buffer, BufferEnd);
        for (i = 0; i < 8; i++) {
            // STRING: BIONICLE 0x5ca9a4
            sprintf(Name, "AmpCutTrigger%s", Game.LevelsAvailable->LevelSet[i + 2].Name);
            GenSplineFind(*(NUGSCN **)(DAT_006509e8 + 0xc), Name, &Spline);
            LevelCutTriggerSpline[i] = GenerateBioSpline(&Spline, 0, 1, 0, 2.5f, Buffer, BufferEnd);
        }
        for (i = 0; i < 8; i++) {
            // STRING: BIONICLE 0x5ca994
            sprintf(Name, "%sZone_Entrance", Game.LevelsAvailable->LevelSet[i + 2].Name);
            ZoneUnlockCuts[i] = theCutSceneManager->FindCutSceneInst(Name);
            for (j = 0; j < 4; j++) {
                // STRING: BIONICLE 0x5ca984
                sprintf(Name, "%s%d_Entrance", Game.LevelsAvailable->LevelSet[i + 2].Name, j + 1);
                LevelUnlockCuts[i][j] = theCutSceneManager->FindCutSceneInst(Name);
            }
        }
        // STRING: BIONICLE 0x5ca97c
        GenSplineFind(*(NUGSCN **)(DAT_006509e8 + 0xc), "NoZone", &Spline);
        NoZoneSelectSpline = GenerateBioSpline(&Spline, 0, 1, 0, 2.5f, Buffer, BufferEnd);
        // STRING: BIONICLE 0x5ca96c
        GenSplineFind(*(NUGSCN **)(DAT_006509e8 + 0xc), "TriggerBigBad", &Spline);
        BigBadTrigger = GenerateBioSpline(&Spline, 0, 1, 0, 2.5f, Buffer, BufferEnd);
        for (i = 0; i < 8; i++) {
            // STRING: BIONICLE 0x5ca964
            sprintf(Name, "%sEnter", Game.LevelsAvailable->LevelSet[i + 2].Name);
            GenSplineFind(*(NUGSCN **)(DAT_006509e8 + 0xc), Name, &Spline);
            ZoneSelectSpline[i] = GenerateBioSpline(&Spline, 0, 1, 0, 2.5f, Buffer, BufferEnd);
            for (j = 0; j < 4; j++) {
                // STRING: BIONICLE 0x5ca958
                sprintf(Name, "%s%dEnter", Game.LevelsAvailable->LevelSet[i + 2].Name, j + 1);
                GenSplineFind(*(NUGSCN **)(DAT_006509e8 + 0xc), Name, &Spline);
                LevelSelectSpline[i][j] = GenerateBioSpline(&Spline, 0, 1, 0, 2.5f, Buffer, BufferEnd);
                LevelSelectPuzzles[i][j] = DAT_006517c0->FindPuzzleByAccessId(Game.LevelsAvailable->LevelSet[i + 2].Indx + j);
            }
        }
        // STRING: BIONICLE 0x5ca948
        GenSplineFind(*(NUGSCN **)(DAT_006509e8 + 0xc), "ZoneWindowOn", &Spline);
        ZoneWindowOn = GenerateBioSpline(&Spline, 0, 1, 0, 0.2f, Buffer, BufferEnd);
        for (i = 0; i < 6; i++) {
            // STRING: BIONICLE 0x5ca940
            sprintf(Name, "Zone%i", i + 1);
            GenSplineFind(*(NUGSCN **)(DAT_006509e8 + 0xc), Name, &Spline);
            ZoneDirections[i] = GenerateBioSpline(&Spline, 1, 0, 1, 2.5f, Buffer, BufferEnd);
        }
    }
    for (i = 0; i < 8; i++) {
        if (ZoneUnlockCuts[i] != NULL) {
            if (TheProfile.PlayedZoneUnlockCutscene[i] != 0) {
                theCutSceneManager->Play((CUTSCENE *)ZoneUnlockCuts[i], 0, 1, 0, 0, 1, 0, -1, 0, 0);
            } else {
                instNuGCutSceneReset(ZoneUnlockCuts[i]);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x430470
void MapRoomStuff::Render() {
    VuMtx TempMtx;
    VuMtx BaseMtx;
    VuVec Rel;
    int i;
    int j;

    if (Active != 0 && GotTempStuff != 0 && STOPDOORDRAW == 0) {
        for (i = 0; i < 8; i++) {
            for (j = 0; j < 4; j++) {
                if (NuSpecialExistsFn(&NewDoors[i][j]) != 0) {
                    if (FORCEDOORMTL == -1) {
                        NuSpecialForceMtl(DoorMtl[i][j]);
                    } else if (FORCEDOORMTL == -2) {
                        NuSpecialForceMtl(NULL);
                    } else {
                        NuSpecialForceMtl(DoorMtl[i][FORCEDOORMTL]);
                    }
                    TempMtx = *(VuMtx *)NuSpecialGetDrawMtx(&NewDoors[i][j]);
                    BaseMtx = *(VuMtx *)NuSpecialGetMtx(&NewDoors[i][j]);
                    Rel.x = DAT_00652cbc->UseCamMtx.m[3][0] - BaseMtx.m[3][0];
                    Rel.y = DAT_00652cbc->UseCamMtx.m[3][1] - BaseMtx.m[3][1];
                    Rel.z = DAT_00652cbc->UseCamMtx.m[3][2] - BaseMtx.m[3][2];
                    NuVecNorm((NUVEC *)&Rel, (NUVEC *)&Rel);
                    Rel.w = 1.0f;
                    VuVecAddScale((VuVec *)TempMtx.m[3], (VuVec *)BaseMtx.m[3], &Rel, TESTDOORSCALE);
                    TidyMtx(&TempMtx);
                    NuSpecialDrawAt(&NewDoors[i][j], (NUMTX *)&TempMtx);
                    NuSpecialForceMtl(NULL);
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x431430
int PlayGRoomStuff::RequestLoadCutScene(int Id) {
    if (NuFileExists(ConvertIdToName(PirCutList, Id)) != 0) {
        RequestLoadCutscene = Id;
        JustPlayed = -1;
        return 0;
    }
    RequestLoadCutscene = -1;
    return 1;
}

// FUNCTION: BIONICLE 0x4314a0
int PlayGRoomStuff::Process() {
    if (FORCEBEACHCUT != -1) {
        RequestLoadCutscene = FORCEBEACHCUT;
        FORCEBEACHCUT = -1;
    }
    if (TheFrontEnd->OnBeach != 0) {
        // STRING: BIONICLE 0x5caad0
        int SfxId = GetSfxId("PB_negative");
        SetSoundBitsBySingleId(SfxId, SetSfxBit_On);
    }
    if (RequestLoadCutscene != -1 && CutSceneLoadingId == -1) {
        if (TheDownloadManager->BGLoading() == 0) {
            TheDownloadManager->BGPostRequest(1, 9, RequestLoadCutscene, 0);
        }
    }
    if (CutSceneLoadingId == RequestLoadCutscene) {
        RequestLoadCutscene = -1;
    }
    if (CutSceneLoadingId != -1 && TheFrontEnd->PlayGround.instPirCs == NULL) {
        RequestLoadCutscene = -1;
        CutSceneLoadingId = -1;
    }
    if (CutSceneLoadingId != -1 && TheFrontEnd->PlayGround.instPirCs != NULL && CutSceneTriggered == 0) {
        CutSceneTriggered = 1;
        theCutSceneManager->Play((CUTSCENE *)instPirCs, 0, 1, 0, 1, 0, PirSfxList[CutSceneLoadingId - 1].Name, -1, 0, 0);
    }
    if (TheFrontEnd->PlayGround.instPirCs != NULL) {
        if (instNuGCutSceneTimeLeft(TheFrontEnd->PlayGround.instPirCs) <= 0.0f) {
            instNuGCutSceneDestroy(TheFrontEnd->PlayGround.instPirCs);
            TheFrontEnd->PlayGround.instPirCs = NULL;
            TheFrontEnd->PlayGround.JustPlayed = CutSceneLoadingId;
            TheFrontEnd->PlayGround.CutSceneLoadingId = -1;
            CutSceneTriggered = 0;
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x431600
int BossRoomStuff::GetBossUnlocked(int Indx) {
    int Group;

    Group = (Indx + 18) / 6;
    if (HACKBOSSUNLOCKED == 0) {
        if (TheProfile.GetLocked(1, Group, Indx + (3 - Group) * 6) != 0) {
            return 0;
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x431650
int BossRoomStuff::ProcessCharInst() {
    int Indx;

    if (CharInst != NULL) {
        switch (State) {
        case 3:
            Indx = 1;
            break;
        case 4:
            Indx = 3;
            break;
        case 5:
            Indx = 2;
            break;
        default:
            Indx = 0;
            break;
        }
        AnimVal = charbaseFindAnimStateByDef(CharInst->cd, BossAnimListA[Indx]);
        if (AnimVal < 0) {
            // STRING: BIONICLE 0x5c859c
            AnimVal = charbaseFindAnimStateByDef(CharInst->cd, "idle");
        }
        AnimTimer = BOSS_ANIM_SWITCH_TIME;
        CharInst->mtx = *(NUMTX *)&CreatMtx;
        if (DAT_006517c0 != NULL) {
            rtlApplySetScale(*(void **)((char *)DAT_006517c0 + 8), &RtlLights, (NUVEC *)&CreatMtx.m[3][0], NULL, -1, 1.0f);
        }
        charbaseSetAnim(CharInst, AnimVal, 0);
        charbaseUpdateInst(CharInst, FRAMETIME);
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x431750
int BossRoomStuff::RenderCharInst() {
    int Group;

    Group = (SelIndx + 18) / 6;
    if (HACKBOSSUNLOCKED != 0 || TheProfile.GetLocked(1, Group, SelIndx + (3 - Group) * 6) == 0) {
        if (CharInst != NULL) {
            if (DAT_006517c0 != NULL) {
                DAT_006517c0->SetLights(&RtlLights.cols[0], &RtlLights.dirs[0], &RtlLights.cols[1], &RtlLights.dirs[1], &RtlLights.cols[2], &RtlLights.dirs[2], (NUVEC *)&RtlLights.amb, &RtlLights.specular_dir, RtlLights.specular_intensity);
            }
            CharInst->mtx = *(NUMTX *)&CreatMtx;
            NuMtxPreScaleUVU0(&CharInst->mtx, BossScales[SelIndx]);
            if (State == 5 || State == 3 || State == 4) {
                charbaseRenderInst(CharInst, NULL, NULL, NULL, 0);
            }
            return 1;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x431860
void BossRoomStuff::SetCharInst() {
    if (RequestCData != NULL && RequestCData->CharDef != NULL) {
        CharInst = charbaseAllocInstByCharDef(RequestCData->CharDef);
        if (CharInst != NULL) {
            CharInst->disable_shadow = 1;
            CharInst->rootfn = NULL;
            CharInst->rootdata = NULL;
            CharInst->poi_channel_data = CharInst->rootdata;
        }
    }
}

// FUNCTION: BIONICLE 0x4318d0
int BossRoomStuff::Exit() {
    Active = 0;
    if (BossDescWin != NULL && BossDescWin->active) {
        BossDescWin->ActivateWithoutAnim(0);
    }
    if (BossInfoWin != NULL && BossInfoWin->active) {
        BossInfoWin->ActivateWithoutAnim(0);
    }
    if (BossHelp[0] != NULL && BossHelp[0]->active) {
        BossHelp[0]->ActivateWithoutAnim(0);
    }
    if (BossHelp[1] != NULL && BossHelp[1]->active) {
        BossHelp[1]->ActivateWithoutAnim(0);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x431940
void BossRoomStuff::Initialise(int SoftReset, FrontEnd *_Parent) {
    // STRING: BIONICLE 0x5ca2a0
    ContextArea = DAT_006517c0->FindContextMovementByName("BossRoom");
    Parent = _Parent;
    State = 0;
    if (SoftReset == 0) {
        DonorScene = NULL;
        FirstLoad = 1;
        // STRING: BIONICLE 0x5cab30
        BossDescWin = theGuiMaker->FindWindow("BossDesc", 1);
        // STRING: BIONICLE 0x5cab24
        BossInfoWin = theGuiMaker->FindWindow("BossInfo", 1);
        // STRING: BIONICLE 0x5cab18
        BossHelp[0] = theGuiMaker->FindWindow("BossHelp1", 1);
        // STRING: BIONICLE 0x5cab0c
        BossHelp[1] = theGuiMaker->FindWindow("BossHelp2", 1);
    }
    // STRING: BIONICLE 0x5cab00
    SfxId[0] = GetSfxId("constr_loop");
    // STRING: BIONICLE 0x5caaec
    SfxId[1] = GetSfxId("constr_destr_end");
    // STRING: BIONICLE 0x5caadc
    SfxId[2] = GetSfxId("wpn_sniper_on");
}

// FUNCTION: BIONICLE 0x431a20
void BossRoomStuff::SwitchBoss(int dir) {
    if (CharInst != NULL) {
        if (dir == 1) {
            if (State == 0) {
                State = 1;
                SelIndx++;
                if (SelIndx >= 12) {
                    SelIndx = 0;
                }
                theCutSceneManager->Play((CUTSCENE *)CutScenes[0], 0, 1, 0, 1, 0, 0, -1, 0, 0);
            }
        } else if (dir == -1) {
            if (State == 0) {
                State = 2;
                SelIndx--;
                if (SelIndx < 0) {
                    SelIndx = 11;
                }
                theCutSceneManager->Play((CUTSCENE *)CutScenes[0], 0, 0, 1, 1, 0, 0, -1, 0, 0);
            }
        } else if (dir == 2) {
            if (State == 0) {
                State = 3;
                PlaySfxByIdAndSetPitch(SfxId[1], NULL, 0.5f);
                PlaySfxByIdAndSetPitch(SfxId[2], NULL, 0.5f);
                BossActive = 1;
                charbaseSetAnim(CharInst, 0, 7);
                CharInst->cur_state.cycle_time = 1.0f;
                if (GetBossUnlocked(SelIndx) != 0) {
                    BossDescWin->Activate(1);
                }
                AnimVal = -1;
                theCutSceneManager->Play((CUTSCENE *)CutScenes[1], 0, 1, 1, 1, 0, 0, -1, 0, 0);
            }
        } else if (dir == 3) {
            if (State == 5) {
                PlaySfxByIdAndSetPitch(SfxId[1], NULL, 0.5f);
                PlaySfxByIdAndSetPitch(SfxId[2], NULL, 0.5f);
                State = 4;
                BossDescWin->Activate(0);
                theCutSceneManager->Play((CUTSCENE *)CutScenes[1], 0, 0, 1, 1, 0, 0, -1, 0, 0);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x431bf0
void BossRoomStuff::Render() {
    int i;

    if (FirstLoad != 0) {
        return;
    }
    if (CutScenes[1] != NULL && CutScenes[1]->gscene != NULL) {
        NuGScnRndr3(CutScenes[1]->gscene);
    }
    if (CutScenes[1] != NULL) {
        for (i = 0; i < 12; i++) {
            NuSpecialDrawAt(&CanSp, (NUMTX *)&CanMtx[i]);
            NuSpecialDrawAt(&LidSp, (NUMTX *)&LidMtx[i]);
        }
    }
    RenderCharInst();
}

// FUNCTION: BIONICLE 0x431c70
int BossRoomStuff::RemoveStuff() {
    if (CharInst != NULL) {
        charbaseFreeInst(CharInst);
        CharInst = NULL;
    }
    if (CurrentCData != NULL && CurrentCData->CharDef != NULL) {
        if (SafeCharBaseCloseCharDef(CurrentCData->CharDef) != 0) {
            return 0;
        }
    }
    CurrentCData = NULL;
    return 1;
}

// FUNCTION: BIONICLE 0x431cd0
void BossRoomStuff::LoadTempStuff(FENDMEMSLOT *Slot) {
    char Path[128];
    int i;

    Slot->BufferPntr.intaddr = (Slot->BufferPntr.intaddr + 63) & 0xffffffc0;
    // STRING: BIONICLE 0x5cab70
    sprintf(Path, "%s\\viewAI.gsc", *(char **)(DAT_006509e8 + 4));
    DonorScene = NuGScnRead(&Slot->BufferPntr, Slot->BufferEnd, Path);
    // STRING: BIONICLE 0x5cab68
    NuSpecialFind(DonorScene, &CanSp, "Can0", 0);
    // STRING: BIONICLE 0x5cab5c
    NuSpecialFind(DonorScene, &LidSp, "RisingCan0", 0);
    // STRING: BIONICLE 0x5cab4c
    CutScenes[0] = theCutSceneManager->FindCutSceneInst("ViewAIRotate");
    NuGCutSceneFixUp(CutScenes[0]->cutscene, DonorScene, NULL, 0);
    CutScenes[0] = instNuGCutSceneCreate(CutScenes[0]->cutscene, DonorScene, NULL, NULL, &Slot->BufferPntr, 0);
    // STRING: BIONICLE 0x5cab3c
    CutScenes[1] = theCutSceneManager->FindCutSceneInst("ViewAISelect");
    NuGCutSceneFixUp(CutScenes[1]->cutscene, DonorScene, NULL, 0);
    CutScenes[1] = instNuGCutSceneCreate(CutScenes[1]->cutscene, DonorScene, NULL, NULL, &Slot->BufferPntr, 0);
    CutScenes[1]->rate = 30.0f;
    CutScenes[0]->rate = 30.0f;
    if (CutScenes[0] != NULL) {
        for (i = 0; i < CutScenes[0]->cutscene->locators->nlocators; i++) {
            if (i < 12 || i < 24) {
                RotCanLoc[i] = CutScenes[0]->cutscene->locators->locators + i;
            }
        }
    }
    if (CutScenes[1] != NULL) {
        SelLoc[0] = CutScenes[1]->cutscene->locators->locators;
        SelLoc[1] = &CutScenes[1]->cutscene->locators->locators[1];
        SelLoc[2] = &CutScenes[1]->cutscene->locators->locators[2];
    }
}

// FUNCTION: BIONICLE 0x431ee0
void BossRoomStuff::UpdateLoc() {
    NUANIMTIME atime;
    instNUGCUTSCENE *icut;
    int i;

    if (CutScenes[1] != NULL && CutScenes[0] != NULL) {
        if (State == 3 && CutScenes[1]->is_finished) {
            State = 5;
            PlaySfxById(SfxId[1], NULL);
        }
        if (State == 4 && !CutScenes[1]->is_playing) {
            State = 0;
            BossActive = 0;
            PlaySfxById(SfxId[1], NULL);
        }
        if (State == 1 || State == 2) {
            if (CutScenes[0]->is_finished || !CutScenes[0]->is_playing) {
                State = 0;
                instNuGCutSceneReset(CutScenes[0]);
            }
        }
        if (State == 3 || State == 4 || State == 5) {
            icut = CutScenes[1];
        } else {
            icut = CutScenes[0];
        }
        if (icut != NULL) {
            if (State != 3 && State != 4 && State != 5) {
                for (i = 0; i < 12; i++) {
                    NuAnimData2CalcTime(RotCanLoc[i]->anim, icut->cframe, &atime);
                    NuGCutLocatorCalcMtx(RotCanLoc[i], icut->cframe, (NUMTX *)&CanMtx[i], &atime);
                    NuAnimData2CalcTime(RotLidLoc[i]->anim, icut->cframe, &atime);
                    NuGCutLocatorCalcMtx(RotLidLoc[i], icut->cframe, (NUMTX *)&LidMtx[i], &atime);
                }
                return;
            }
            NuAnimData2CalcTime(SelLoc[0]->anim, icut->cframe, &atime);
            NuGCutLocatorCalcMtx(SelLoc[0], icut->cframe, (NUMTX *)&CanMtx[0], &atime);
            NuAnimData2CalcTime(SelLoc[1]->anim, icut->cframe, &atime);
            NuGCutLocatorCalcMtx(SelLoc[1], icut->cframe, (NUMTX *)&LidMtx[0], &atime);
            NuAnimData2CalcTime(SelLoc[2]->anim, icut->cframe, &atime);
            NuGCutLocatorCalcMtx(SelLoc[2], icut->cframe, (NUMTX *)&CreatMtx, &atime);
        }
    }
}

// FUNCTION: BIONICLE 0x432110
void CreatureRoomStuff::BGLoad(DOWNLOADINFO *Info) {
    creaturedata_s *CData;
    int i;

    LoadingStage = 100;
    Parent->MemSlots->BufferPntr = Parent->MemSlots->BufferStart;
    for (i = 0; i < 6; i++) {
        CData = DAT_0064ead0[BaseType * 6 + i];
        if (CData != NULL && CData->CharDef != NULL && CData->CharDef->refcnt == 0) {
            charbaseInitCharDef(CData->CharDef, &Parent->MemSlots->BufferPntr, Parent->MemSlots->BufferEnd, NULL);
            CurrentCData[i] = CData;
        }
    }
    AllLoaded = 1;
    LoadingStage = 0;
}

// FUNCTION: BIONICLE 0x4321a0
void CreatureRoomStuff::BGLoadCallback(DOWNLOADINFO *Info) {
    TheFrontEnd->CreatureRoom[Info->BGParamA].BGLoad(Info);
}

// FUNCTION: BIONICLE 0x4321c0
int CreatureRoomStuff::RemoveStuff() {
    int Ret;
    int i;

    Ret = 1;
    AllLoaded = 0;
    for (i = 0; i < 6; i++) {
        if (CurrentCData[i] != NULL && CurrentCData[i]->CharDef != NULL) {
            if (SafeCharBaseCloseCharDef(CurrentCData[i]->CharDef) != 0) {
                Ret = 0;
            } else {
                CurrentCData[i] = NULL;
            }
        } else {
            CurrentCData[i] = NULL;
        }
    }
    return Ret;
}

// FUNCTION: BIONICLE 0x432210
void CreatureRoomStuff::Process(gamepad_s *GamePad) {
    DOWNLOADINFO Info;

    if (Active != 0) {
        DAT_0064e484 = 2;
        if (Active != 0) {
            if (LoadingStage == 0 && AllLoaded == 0 && RemoveStuff() != 0) {
                Info.BGAction = 8;
                Info.BGParamA = BaseType;
                Info.BGParamB = 0;
                Info.Func = BGLoadCallback;
                TheDownloadManager->BGPostRequest(1, &Info);
            }
            if (Active != 0) {
                if (ContextArea == NULL) {
                    return;
                }
                if (CTX(ContextArea)->InterestSpline != NULL) {
                    DrawDebugSphere3(CTX(ContextArea)->InterestSpline->Points, 1.0f, 0xff00ff, 0, 2, 2500.0f);
                }
            }
        }
    }
    if (ContextArea != NULL) {
        if (CTX(ContextArea)->InterestSpline == NULL || LEVELMANAGER_CURRENTCONTEXT(DAT_006517c0) != ContextArea) {
            CTX(ContextArea)->ForcedExit = 0;
            CTX(ContextArea)->ForcedInterestPoint = -1;
        } else {
            (&TheDownloadManager->Toy)->ResetIdleTimer();
            if (CTX(ContextArea)->ForcedInterestPoint == -1) {
                CTX(ContextArea)->ForcedInterestPoint = 0;
            }
            if (GamePad->MenuLeft) {
                CTX(ContextArea)->ForcedInterestPoint--;
            }
            if (GamePad->MenuRight) {
                CTX(ContextArea)->ForcedInterestPoint++;
            }
            if (CTX(ContextArea)->ForcedInterestPoint >= CTX(ContextArea)->InterestSpline->NumPoints) {
                CTX(ContextArea)->ForcedInterestPoint = 0;
            }
            if (CTX(ContextArea)->ForcedInterestPoint < 0) {
                CTX(ContextArea)->ForcedInterestPoint = CTX(ContextArea)->InterestSpline->NumPoints - 1;
            }
            if (PLAYER->State1444 == 2) {
                if (GamePad->MenuCancel || (CTX(ContextArea)->ForcedInterestPoint == 1 && GamePad->MenuActivate)) {
                    CTX(ContextArea)->ForcedExit = 1;
                    PLAYER->Field14b4 = 0;
                    PLAYER->State1444 = 1;
                    return;
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x432450
void ButtonWall::LoadCurrentScreen(VARIPTR *Start, VARIPTR *End) {
    if (CurrentScreenMtl == NULL) {
        BgLoadFile = TheFrontEnd->UnlockableMaskData[Width * CursorY + CursorX].ImagePath;
        BGFILEERROR = 0;
        CurrentScreenTexId = NuTexRead(BgLoadFile, Start, *End);
        if (CurrentScreenTexId != 0) {
            CurrentScreenMtl = NuMtlCreate(1);
            if (CurrentScreenMtl != NULL) {
                CurrentScreenMtl->attrib.alpha = 1;
                CurrentScreenMtl->attrib.atst = 1;
                CurrentScreenMtl->attrib.zmode = 3;
                CurrentScreenMtl->attrib.aref = 0;
                CurrentScreenMtl->attrib.cull = 2;
                CurrentScreenMtl->attrib.lighting = 2;
                CurrentScreenMtl->tid = (short)CurrentScreenTexId;
                NuMtlUpdate(CurrentScreenMtl);
                return;
            }
            BGFILEERROR = 2;
            return;
        }
        BGFILEERROR = 3;
        CurrentScreenMtl = NULL;
    }
}

// FUNCTION: BIONICLE 0x432590
void ButtonWall::SetCharInst() {
    if (RequestCData != NULL && RequestCData->CharDef != NULL) {
        CharInst = charbaseAllocInstByCharDef(RequestCData->CharDef);
        if (CharInst != NULL) {
            CharInst->disable_shadow = 1;
            CharInst->rootfn = NULL;
            CharInst->rootdata = NULL;
            CharInst->poi_channel_data = CharInst->rootdata;
        }
    }
}

// FUNCTION: BIONICLE 0x432600
void ButtonWall::DumpCurrentScreen() {
    if (CurrentScreenTexId != 0) {
        NuTexDestroy(CurrentScreenTexId);
    }
    CurrentScreenTexId = 0;
    if (CurrentScreenMtl != NULL) {
        NuMtlDestroy(CurrentScreenMtl);
    }
    CurrentScreenMtl = NULL;
}

// FUNCTION: BIONICLE 0x432640
int ButtonWall::DumpCurrentModel() {
    if (CharInst != NULL) {
        charbaseFreeInst(CharInst);
        CharInst = NULL;
    }
    TurnAngY = 0;
    TurnStage = 0;
    TurnTimer = 0.0f;
    if (CurrentCData != NULL && CurrentCData->CharDef != NULL) {
        if (SafeCharBaseCloseCharDef(CurrentCData->CharDef) != 0) {
            return 0;
        }
    }
    CurrentCData = NULL;
    return 1;
}

// FUNCTION: BIONICLE 0x4326d0
void ButtonWall::Load(FENDMEMSLOT *Slot, char *Base, char *FileName) {
    char Name[128];
    int Count;
    int i;
    int j;

    Slot->BufferPntr.intaddr = (Slot->BufferPntr.intaddr + 63) & 0xffffffc0;
    // STRING: BIONICLE 0x5cab94
    sprintf(Name, "%s\\%s.gsc", *(char **)(DAT_006509e8 + 4), FileName);
    DonorScene = NuGScnRead(&Slot->BufferPntr, Slot->BufferEnd, Name);
    memset(Button, 0, Width * Height * sizeof(NUHSPECIAL));
    Count = 0;
    for (j = 0; j < Height; j++) {
        for (i = 0; i < Width; i++) {
            ButtonScale[Count] = 1.0f;
            Count++;
        }
    }
    if (DonorScene != NULL) {
        Count = 0;
        for (j = 0; j < Height; j++) {
            for (i = 0; i < Width; i++) {
                sprintf(Name, "%s%d", Base, Count);
                NuSpecialFind(DonorScene, &Button[Count], Name, 0);
                Count++;
            }
        }
        // STRING: BIONICLE 0x5cab88
        sprintf(Name, "%sLocked", Base);
        NuSpecialFind(DonorScene, &LockedButton[0], Name, 0);
        // STRING: BIONICLE 0x5ca034
        NuSpecialFind(DonorScene, &LockedButton[1], "ACHLEVEL_1", 0);
        // STRING: BIONICLE 0x5ca040
        NuSpecialFind(DonorScene, &LockedButton[2], "ACHLEVEL_2", 0);
        // STRING: BIONICLE 0x5ca04c
        NuSpecialFind(DonorScene, &LockedButton[3], "ACHLEVEL_3", 0);
        // STRING: BIONICLE 0x5ca058
        NuSpecialFind(DonorScene, &LockedButton[4], "ACHLEVEL_4", 0);
    }
}

// FUNCTION: BIONICLE 0x4328f0
void ButtonWall::RenderPipWindow() {
    NuRndrClear(0x200, 0, 1.0f);
    if (CharInst != NULL) {
        charbaseRenderInst(CharInst, NULL, NULL, NULL, 0);
    }
}

// FUNCTION: BIONICLE 0x432930
char *UnlockRoomStuff::GetCurrentSubInfo(int Line) {
    switch (MenuIndx) {
    case 1:
        return MaskWall.SubInfoText[Line];
    case 2:
        return CharWall.SubInfoText[Line];
    case 3:
        return AchievementsWall.SubInfoText[Line];
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x432970
char *UnlockRoomStuff::GetCurrentSubStr(int entry) {
    switch (entry) {
    case 0:
        return TheFrontEnd->UnlockableCharData[CharWall.Width * CharWall.CursorY + CharWall.CursorX].Name;
    case 1:
        return TheFrontEnd->UnlockableCharData[CharWall.Width * CharWall.CursorY + CharWall.CursorX].DescString;
    case 2:
        return TheFrontEnd->UnlockableCharData[CharWall.Width * CharWall.CursorY + CharWall.CursorX].StatsString;
    case 3:
        return TheFrontEnd->UnlockableCharData[CharWall.Width * CharWall.CursorY + CharWall.CursorX].ImagePath;
    case 5:
        return TheFrontEnd->UnlockableCharData[CharWall.Width * CharWall.CursorY + CharWall.CursorX].ImagePath;
    case 6:
        return TheFrontEnd->UnlockableMaskData[MaskWall.Width * MaskWall.CursorY + MaskWall.CursorX].Name;
    case 7:
        return TheFrontEnd->UnlockableMaskData[MaskWall.Width * MaskWall.CursorY + MaskWall.CursorX].DescString;
    case 8:
        return TheFrontEnd->UnlockableAchieveData[AchievementsWall.Width * AchievementsWall.CursorY + AchievementsWall.CursorX].Name;
    case 9:
        return TheFrontEnd->UnlockableAchieveData[AchievementsWall.Width * AchievementsWall.CursorY + AchievementsWall.CursorX].DescString;
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x432b20
int UnlockRoomStuff::GetCurrentInt(int id, int offset) {
    if (id != 5) {
        return 0;
    }
    return TheFrontEnd->UnlockableCharData[CharWall.Width * CharWall.CursorY + CharWall.CursorX].Ability[offset];
}

// FUNCTION: BIONICLE 0x432b60
NUMTL *UnlockRoomStuff::GetCurrentSubImg() {
    return MaskWall.CurrentScreenMtl;
}

// FUNCTION: BIONICLE 0x432b70
void UnlockRoomStuff::LoadTempStuff(FENDMEMSLOT *Slot) {
    LoadingStage = 100;
    Slot->BufferPntr = Slot->BufferStart;
    CharWall.Load(Slot,
        // STRING: BIONICLE 0x5cabd4
        "Ai0",
        // STRING: BIONICLE 0x5cabd8
        "UnlockAi");
    MaskWall.Load(Slot,
        // STRING: BIONICLE 0x5cabc0
        "Mask",
        // STRING: BIONICLE 0x5cabc8
        "UnlockMask");
    AchievementsWall.Load(Slot,
        // STRING: BIONICLE 0x5caba0
        "Achievement",
        // STRING: BIONICLE 0x5cabac
        "UnlockAchivement");
    CurrentScreenStart.intaddr = (Slot->BufferPntr.intaddr + 15) & 0xfffffff0;
    Slot->BufferPntr = Slot->BufferEnd;
    CurrentScreenEnd = Slot->BufferEnd;
    CurrentScreenPntr = CurrentScreenStart;
    LoadingStage = 0;
    BaseLoaded = 1;
}

static __inline void DeactivateIfActive(GUIWindow *Win) {
    if (Win != NULL && Win->active) {
        Win->ActivateWithoutAnim(0);
    }
}

// FUNCTION: BIONICLE 0x432c00
int UnlockRoomStuff::Exit() {
    Active = 0;
    DeactivateIfActive(MaskWall.SubInfoWindow);
    DeactivateIfActive(MaskWall.MainInfoWindow);
    DeactivateIfActive(CharWall.SubInfoWindow);
    DeactivateIfActive(CharWall.MainInfoWindow);
    DeactivateIfActive(AchievementsWall.SubInfoWindow);
    DeactivateIfActive(AchievementsWall.MainInfoWindow);
    MenuDepth = 0;
    return 1;
}

// FUNCTION: BIONICLE 0x432cb0
void FrontEnd::ProcessZones() {
    FrontEndZoneSpline *Zone;
    int i;

    InsideZone = 0;
    if (IgnoreZonesCounter != 0) {
        IgnoreZonesCounter--;
        return;
    }
    Zone = FrontEndSplines;
    for (i = 0; i < NumZones; i++, Zone++) {
        if ((Zone->Exit == NULL || Zone->Inside == 0 || InsideSpline(Zone->Exit, (VuVec *)((char *)DAT_00652cbc + 0x6e0)) != 0) && InsideSpline(Zone->Enter, (VuVec *)((char *)DAT_00652cbc + 0x6e0)) == 0) {
            if (Zone->Inside == 0 || Zone->OnExit == NULL || Zone->OnExit() != 0) {
                Zone->Inside = 0;
            } else {
                Zone->Inside = 1;
            }
        } else {
            if (Zone->Inside == 0 && Zone->OnEnter != NULL) {
                if (Zone->OnEnter() != 0) {
                    Zone->Inside = 1;
                } else {
                    Zone->Inside = 0;
                }
            } else {
                Zone->Inside = 1;
            }
            if (Zone->Inside != 0) {
                InsideZone = 1;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x432da0
void FrontEnd::ExitAllZones() {
    FrontEndZoneSpline *Zone;
    int i;

    InsideZone = 0;
    TheFrontEnd->ForceCamera = 0;
    Zone = FrontEndSplines;
    for (i = 0; i < NumZones; i++, Zone++) {
        if (Zone->Inside == 0 || Zone->OnExit == NULL || Zone->OnExit() != 0) {
            Zone->Inside = 0;
        } else {
            Zone->Inside = 1;
        }
    }
}

// FUNCTION: BIONICLE 0x432e00
void FrontEnd::InitZones(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    SPLINEHOLDER Spline;
    int i;

    NumZones = 0;
    for (i = 0; FrontEndSplines[i].SplineEnterName != NULL; i++) {
        FrontEndSplines[i].Inside = 0;
        FrontEndSplines[i].Enter = NULL;
        FrontEndSplines[i].Exit = NULL;
        GenSplineFind(*(NUGSCN **)(DAT_006509e8 + 0xc), FrontEndSplines[i].SplineEnterName, &Spline);
        FrontEndSplines[i].Enter = GenerateBioSpline(&Spline, 0, 1, 0, 1.0f, Buffer, BufferEnd);
        GenSplineFind(*(NUGSCN **)(DAT_006509e8 + 0xc), FrontEndSplines[i].SplineExitName, &Spline);
        FrontEndSplines[i].Exit = GenerateBioSpline(&Spline, 0, 1, 0, 1.0f, Buffer, BufferEnd);
        NumZones++;
    }
}

// FUNCTION: BIONICLE 0x4330f0
void FrontEnd::InitAI() {
    char Name[16];
    int NumPiraka;
    int i;

    NumPiraka = 0;
    for (i = 0; i < 6; i++) {
        if (TheProfile.LevelsCompleted[(i + 1) * 4] != 0 || DAT_0064e1f8[0x93] != 0) {
            NumPiraka++;
            switch (i) {
            case 0:
                // STRING: BIONICLE 0x5cac30
                sprintf(Name, "PirakaOn%i", 1);
                break;
            case 1:
                sprintf(Name, "PirakaOn%i", 2);
                break;
            case 2:
                sprintf(Name, "PirakaOn%i", 5);
                break;
            case 3:
                sprintf(Name, "PirakaOn%i", 4);
                break;
            case 4:
                sprintf(Name, "PirakaOn%i", 3);
                break;
            case 5:
                sprintf(Name, "PirakaOn%i", 6);
                break;
            }
            SetAIMessage(AIMESSAGES, Name, 1.0f, m_AITurnOnMsg[0][i]);
        }
    }
    // STRING: BIONICLE 0x5cac20
    sprintf(Name, "PirakaActive");
    SetAIMessage(AIMESSAGES, Name, (float)NumPiraka, NULL);
    for (i = 0; i < 6; i++) {
        if (TheProfile.GetLocked(1, 0, i) == 0 || DAT_0064e1f8[0x93] != 0) {
            // STRING: BIONICLE 0x5cac14
            sprintf(Name, "VisorakOn%i", i + 1);
            SetAIMessage(AIMESSAGES, Name, 1.0f, m_AITurnOnMsg[1][i]);
        }
    }
    for (i = 0; i < 6; i++) {
        if (TheProfile.GetLocked(1, 1, i) == 0 || DAT_0064e1f8[0x93] != 0) {
            // STRING: BIONICLE 0x5cac08
            sprintf(Name, "BohrokOn%i", i + 1);
            SetAIMessage(AIMESSAGES, Name, 1.0f, m_AITurnOnMsg[3][i]);
        }
    }
    for (i = 0; i < 6; i++) {
        if (TheProfile.GetLocked(1, 2, i) == 0 || DAT_0064e1f8[0x93] != 0) {
            // STRING: BIONICLE 0x5cabfc
            sprintf(Name, "VahkiOn%i", i + 1);
            SetAIMessage(AIMESSAGES, Name, 1.0f, m_AITurnOnMsg[2][i]);
        }
    }
}

// FUNCTION: BIONICLE 0x433360
int CShopRoom::GetAttribPrice(int attrib) {
    float Mult;
    int Level;

    Mult = 1.0f;
    if (TheProfile.GoodieLocks[1][0] != 0) {
        Mult = 0.5f;
    }
    switch (attrib) {
    case 0:
        Level = TheProfile.ToaStrengthLevel[PendingSelection[2]];
        if (Level < 10) {
            return (int)((float)(&Toa->Armour[0])[PendingSelection[2] * 0x21 + Level + 1].Price * Mult);
        }
        break;
    case 1:
        Level = TheProfile.ToaAbilityLevel[PendingSelection[2]];
        if (Level < 10) {
            return (int)((float)(&Toa->Ability[0])[PendingSelection[2] * 0x21 + Level + 1].Price * Mult);
        }
        break;
    case 2:
        Level = TheProfile.ToaWeaponLevel[PendingSelection[2]];
        if (Level < 10) {
            return (int)((float)(&Toa->Weapon[0])[PendingSelection[2] * 0x21 + Level + 1].Price * Mult);
        }
        break;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x433430
int CShopRoom::GetToaLevel(int attrib) {
    switch (attrib) {
    case 0:
        return TheProfile.ToaStrengthLevel[PendingSelection[2]];
    case 1:
        return TheProfile.ToaAbilityLevel[PendingSelection[2]];
    case 2:
        return TheProfile.ToaWeaponLevel[PendingSelection[2]];
    }
    return -1;
}

// FUNCTION: BIONICLE 0x433480
int CShopRoom::GetHintTextTitle() {
    if (curRow <= 1) {
        if (curRow == 0) {
            return BoxText[PendingSelection[0]].TitleId;
        }
        if (curRow == 1) {
            return CheatText[PendingSelection[1]].TitleId;
        }
    }
    return -1;
}

// FUNCTION: BIONICLE 0x433670
int CShopRoom::GetAttribName() {
    int Level;

    Level = TheProfile.ToaAbilityLevel[PendingSelection[2]];
    if (Level < 10) {
        return (&Toa->Ability[0])[PendingSelection[2] * 0x21 + Level + 1].stringID;
    }
    return (&Toa->Ability[0])[PendingSelection[2] * 0x21 + Level].stringID;
}

// FUNCTION: BIONICLE 0x4336b0
int CShopRoom::GetUnlockMessage() {
    if (NumUnlocks >= 0 && NumUnlocks <= 2) {
        return UnlockedID[NumUnlocks];
    }
    return -1;
}

// FUNCTION: BIONICLE 0x4336d0
int CShopRoom::GetWeaponName() {
    int Level;

    Level = TheProfile.ToaWeaponLevel[PendingSelection[2]];
    if (Level < 10) {
        return (&Toa->Weapon[0])[PendingSelection[2] * 0x21 + Level + 1].stringID;
    }
    return (&Toa->Weapon[0])[PendingSelection[2] * 0x21 + Level].stringID;
}

// FUNCTION: BIONICLE 0x433700
int CShopRoom::GetHintTextDesc() {
    if (curRow <= 1) {
        if (curRow == 0) {
            if (TheProfile.GoodieLocks[0][PendingSelection[0]] != 0) {
                return BoxText[PendingSelection[0]].DescId;
            }
        } else if (curRow == 1 && TheProfile.GoodieLocks[1][PendingSelection[0]] != 0) {
            return CheatText[PendingSelection[1]].DescId;
        }
    }
    return -1;
}

// FUNCTION: BIONICLE 0x433760
int CShopRoom::GetUpgradeAttrib() {
    return UpgradeAttrib;
}

// FUNCTION: BIONICLE 0x433770
int CShopRoom::GetCurSelectedToa() {
    return PendingSelection[2];
}

// FUNCTION: BIONICLE 0x433780
int CShopRoom::FindActiveUpgrade() {
    int Attrib;
    int i;
    int Level;

    Attrib = UpgradeAttrib;
    for (i = 0; i < 3; i++) {
        switch (Attrib) {
        case 0:
            Level = TheProfile.ToaStrengthLevel[PendingSelection[2]];
            break;
        case 1:
            Level = TheProfile.ToaAbilityLevel[PendingSelection[2]];
            break;
        case 2:
            Level = TheProfile.ToaWeaponLevel[PendingSelection[2]];
            break;
        default:
            return Attrib;
        }
        if (Level != 10) {
            return Attrib;
        }
        Attrib++;
        if (Attrib > 2) {
            Attrib = 0;
        }
    }
    return -1;
}

// FUNCTION: BIONICLE 0x4337e0
int CShopRoom::GetToaName() {
    // STRING: BIONICLE 0x5cac3c
    return NuStringTableGetIdByName("TOARED") + PendingSelection[2];
}

// FUNCTION: BIONICLE 0x433910
static int FindCutLocator(char *Name, instNUGCUTSCENE *icut) {
    int i;

    if (Name != NULL && icut != NULL) {
        for (i = 0; i < icut->cutscene->locators->nlocators; i++) {
            if (NuStrCmp(Name, icut->cutscene->locators->locator_types[i].name) == 0) {
                return i;
            }
        }
        return -1;
    }
    return -1;
}

// FUNCTION: BIONICLE 0x433970
bool CShopRoom::CanBuy() {
    int Price;
    char Half;

    Half = TheProfile.GoodieLocks[1][0];
    switch (curRow) {
    case 0:
        Price = BoxText[PendingSelection[0]].Lego;
        break;
    case 1:
        Price = CheatText[PendingSelection[1]].Lego;
        break;
    case 2:
        if (Half != 0) {
            Price = GetAttribPrice(UpgradeAttrib) << 1;
            break;
        }
        return TheProfile.TotalLegoCollected - TheProfile.TotalLegoSpent >= GetAttribPrice(UpgradeAttrib);
    }
    if (Half != 0) {
        Price = (int)((float)Price * 0.5f);
    }
    return TheProfile.TotalLegoCollected - TheProfile.TotalLegoSpent >= Price;
}

// FUNCTION: BIONICLE 0x433dc0
void CShopRoom::InitUpgradeWindow() {
    ToaWeapon = charbaseAllocInstByCharDef(TheDownloadManager->Weapon.PermWeap[PendingSelection[2]].CharInst->cd);
    if (ToaWeapon != NULL) {
        ToaBody->disable_shadow = 1;
        ToaBody->rootfn = NULL;
        ToaBody->rootdata = NULL;
        ToaBody->poi_channel_data = ToaBody->rootdata;
    }
}

// FUNCTION: BIONICLE 0x433e30
void CShopRoom::CleanUpgradeWindow() {
    if (ToaWeapon != NULL) {
        charbaseFreeInst(ToaWeapon);
        ToaWeapon = NULL;
    }
}

// FUNCTION: BIONICLE 0x4340d0
void CShopRoom::ChangeState(char state) {
    ShopState = state;
    if (bActive) {
        PlaySfx("SFX_MENUBACK", NULL);
    }
    if (ShopState != 6 && ShopState != 1 && ShopState != 0 && ShopHelp->active) {
        ShopHelp->Activate(0);
    }
}

// FUNCTION: BIONICLE 0x434130
unsigned char CShopRoom::UpdateShopContext() {
    if (ShopHelp->animdir >= 0.0f) {
        if ((DebtUpgrade != NULL && DebtUpgrade->active) || (BHintWindow != NULL && BHintWindow->active) || (Unlocked != NULL && Unlocked->active)) {
            HintStateContext = 10;
            return HintStateContext;
        }
        if (ConfirmValue != 0) {
            HintStateContext = 9;
            return HintStateContext;
        }
        HintStateContext = ShopState;
    }
    return HintStateContext;
}

// FUNCTION: BIONICLE 0x4341c0
int CShopRoom::IsShopComplete() {
    int i;

    for (i = 0; i < NumItems[1]; i++) {
        if (TheProfile.GoodieLocks[1][i] == 0) {
            return 0;
        }
    }
    for (i = 0; i < NumItems[2]; i++) {
        if (TheProfile.ToaAbilityLevel[i] < 10 || TheProfile.ToaWeaponLevel[i] < 10 || TheProfile.ToaStrengthLevel[i] < 10) {
            return 0;
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x434640
void CShopRoom::ReadShopCFG() {
    if (Toa == NULL) {
        Toa = (TOACFG *)Func_49f790(0xc60, 16);
    }
    // STRING: BIONICLE 0x5cacb0
    Func_49f8d0("levels\\hub\\frontend_hub\\shop.cfg", shop_cfg);
}

// FUNCTION: BIONICLE 0x434670
void CShopRoom::End(NUFPAR *fp) {
    NuFParPopCom(fp);
}

// FUNCTION: BIONICLE 0x434680
void CShopRoom::ShopEnd(NUFPAR *fp) {
    NuFParPopCom(fp);
    TheProfile.NumCheats = NumItems[1];
}

// FUNCTION: BIONICLE 0x4346a0
void CShopRoom::SetHint(NUFPAR *fp) {
    NuFParPushCom(fp, shop_hint);
    NuFParGetWord(fp);
    BoxText[NumItems[0]].TitleId = NuStringTableGetIdByName(fp->wbuff);
}

// FUNCTION: BIONICLE 0x4346e0
void CShopRoom::HEnd(NUFPAR *fp) {
    NumItems[0]++;
    NuFParPopCom(fp);
}

// FUNCTION: BIONICLE 0x4346f0
void CShopRoom::SetHPrice(NUFPAR *fp) {
    BoxText[NumItems[0]].Lego = NuFParGetInt(fp);
}

// FUNCTION: BIONICLE 0x434710
void CShopRoom::SetHDesc(NUFPAR *fp) {
    NuFParGetWord(fp);
    BoxText[NumItems[0]].DescId = NuStringTableGetIdByName(fp->wbuff);
}

// FUNCTION: BIONICLE 0x434740
void CShopRoom::SetCheat(NUFPAR *fp) {
    NuFParPushCom(fp, shop_cheat);
    NuFParGetWord(fp);
    CheatText[NumItems[1]].TitleId = NuStringTableGetIdByName(fp->wbuff);
    CheatText[NumItems[1]].DescId = -1;
}

// FUNCTION: BIONICLE 0x434790
void CShopRoom::SetCDesc(NUFPAR *fp) {
    NuFParGetWord(fp);
    CheatText[NumItems[1]].DescId = NuStringTableGetIdByName(fp->wbuff);
}

// FUNCTION: BIONICLE 0x4347c0
void CShopRoom::CEnd(NUFPAR *fp) {
    NumItems[1]++;
    NuFParPopCom(fp);
}

// FUNCTION: BIONICLE 0x4347d0
void CShopRoom::SetPiraka(NUFPAR *fp) {
    CheatText[NumItems[1]].piraka = 1;
    // STRING: BIONICLE 0x5cacd4
    CheatText[NumItems[1]].DescId = NuStringTableGetIdByName("PIRAKABEACH");
}

// FUNCTION: BIONICLE 0x434810
void CShopRoom::SetCPrice(NUFPAR *fp) {
    CheatText[NumItems[1]].Lego = NuFParGetInt(fp);
}

// FUNCTION: BIONICLE 0x434830
void CShopRoom::SetWeapon(NUFPAR *fp) {
    int Id;

    NuFParGetWord(fp);
    Id = ConvertNameToId(ColourList, fp->wbuff);
    if (Id <= 6 && Id >= 0) {
        curToa = &Toa[Id];
        NuFParPushCom(fp, shop_weapon);
    }
}

// FUNCTION: BIONICLE 0x434880
void CShopRoom::SetWLevel(NUFPAR *fp) {
    int Level;

    Level = NuFParGetInt(fp);
    if (Level <= 11 && Level >= 0) {
        NuFParGetWord(fp);
        curToa->Weapon[Level].stringID = NuStringTableGetIdByName(fp->wbuff);
        curToa->Weapon[Level].Price = NuFParGetInt(fp);
        if (Level > 0) {
            curToa->Weapon[Level].activate = curToa->Weapon[Level - 1].activate;
        }
        NuFParGetOptionalInt(fp, &curToa->Weapon[Level].activate);
    }
}

// FUNCTION: BIONICLE 0x434900
void CShopRoom::SetHealth(NUFPAR *fp) {
    NuFParPushCom(fp, shop_health);
}

// FUNCTION: BIONICLE 0x434920
void CShopRoom::SetHLevel(NUFPAR *fp) {
    int Level;

    Level = NuFParGetInt(fp);
    if (Level <= 11 && Level >= 0) {
        NuFParGetWord(fp);
        curToa->Armour[Level].stringID = NuStringTableGetIdByName(fp->wbuff);
        curToa->Armour[Level].Price = NuFParGetInt(fp);
        if (Level > 0) {
            curToa->Armour[Level].damage = curToa->Armour[Level - 1].damage;
        }
        NuFParGetOptionalFloat(fp, &curToa->Armour[Level].damage);
    }
}

// FUNCTION: BIONICLE 0x4349b0
void CShopRoom::SetAbility(NUFPAR *fp) {
    NuFParPushCom(fp, shop_ability);
}

// FUNCTION: BIONICLE 0x4349d0
void CShopRoom::SetALevel(NUFPAR *fp) {
    int Level;

    Level = NuFParGetInt(fp);
    if (Level <= 11 && Level >= 0) {
        NuFParGetWord(fp);
        curToa->Ability[Level].stringID = NuStringTableGetIdByName(fp->wbuff);
        curToa->Ability[Level].Price = NuFParGetInt(fp);
        if (Level > 0) {
            curToa->Ability[Level].activate = curToa->Ability[Level - 1].activate;
        }
        NuFParGetOptionalInt(fp, &curToa->Ability[Level].activate);
    }
}

/* shop.cfg's tables (PC 0x600880-0x600950). */
// GLOBAL: BIONICLE 0x600880
NUFPCOMJMP CShopRoom::shop_cfg[7] = {
    // STRING: BIONICLE 0x5ca1f0
    {"SHOPEND", ShopEnd},
    // STRING: BIONICLE 0x5ca1e8
    {"HINT", SetHint},
    // STRING: BIONICLE 0x5ca1e0
    {"CHEAT", SetCheat},
    // STRING: BIONICLE 0x5ca1d8
    {"WEAPON", SetWeapon},
    // STRING: BIONICLE 0x5c8e0c
    {"HEALTH", SetHealth},
    // STRING: BIONICLE 0x5ca1d0
    {"ABILITY", SetAbility},
    {NULL, NULL},
};

// GLOBAL: BIONICLE 0x6008b8
NUFPCOMJMP CShopRoom::shop_hint[4] = {
    // STRING: BIONICLE 0x5ca1c8
    {"Price", SetHPrice},
    // STRING: BIONICLE 0x5ca1c0
    {"Desc", SetHDesc},
    {"End", HEnd},
    {NULL, NULL},
};

// GLOBAL: BIONICLE 0x6008d8
NUFPCOMJMP CShopRoom::shop_cheat[6] = {
    {"Price", SetCPrice},
    // STRING: BIONICLE 0x5ca1b8
    {"Piraka", SetPiraka},
    // STRING: BIONICLE 0x5ca1b0
    {"DESC", SetCDesc},
    {"Action", (nufpcomfn *)NuEmptyFolded},
    {"End", CEnd},
    {NULL, NULL},
};

// GLOBAL: BIONICLE 0x600908
NUFPCOMJMP CShopRoom::shop_weapon[3] = {
    // STRING: BIONICLE 0x5ca1ac
    {"LVL", SetWLevel},
    {"End", End},
    {NULL, NULL},
};

// GLOBAL: BIONICLE 0x600920
NUFPCOMJMP CShopRoom::shop_health[3] = {
    {"LVL", SetHLevel},
    {"End", End},
    {NULL, NULL},
};

// GLOBAL: BIONICLE 0x600938
NUFPCOMJMP CShopRoom::shop_ability[3] = {
    {"LVL", SetALevel},
    {"End", End},
    {NULL, NULL},
};

// FUNCTION: BIONICLE 0x433a10
bool CShopRoom::CheckForUnlock(char frontendcheck) {
    int i;
    int j;

    if (bUnlockChecked) {
        return false;
    }
    NumUnlocks = -1;
    if (TheProfile.SavedPuzzle[0][0] == 0 || frontendcheck != 0) {
        for (i = 0; i < 48; i++) {
            if (TheProfile.LevelsCompleted[i] != 0) {
                if (frontendcheck == 0) {
                    Unlocked->Activate(1);
                    NumUnlocks++;
                    // STRING: BIONICLE 0x5cac68
                    UnlockedID[NumUnlocks] = NuStringTableGetIdByName("Unlock_trophy");
                    TheProfile.SavedPuzzle[0][0] = 1;
                }
                TheFrontEnd->UnlockedTrophy = 1;
                break;
            }
        }
    }
    if (TheProfile.SavedPuzzle[0][2] == 0) {
        for (i = 0; i < 7; i++) {
            if (TheProfile.GetPirakaUnlocked(i) != 0) {
                if (frontendcheck == 0) {
                    Unlocked->Activate(1);
                    NumUnlocks++;
                    // STRING: BIONICLE 0x5cac58
                    UnlockedID[NumUnlocks] = NuStringTableGetIdByName("Unlock_Beach");
                    TheProfile.SavedPuzzle[0][2] = 1;
                }
                TheFrontEnd->UnlockedPiraka = 1;
                break;
            }
        }
    }
    if (TheProfile.SavedPuzzle[0][1] == 0) {
        for (i = 0; i < 6; i++) {
            for (j = 0; j < 6; j++) {
                if (TheProfile.GetLocked(1, i, j) == 0) {
                    if (frontendcheck == 0) {
                        Unlocked->Activate(1);
                        NumUnlocks++;
                        // STRING: BIONICLE 0x5cac44
                        UnlockedID[NumUnlocks] = NuStringTableGetIdByName("Unlock_creatures");
                        TheProfile.SavedPuzzle[0][1] = 1;
                    }
                    TheFrontEnd->UnlockedCreature = 1;
                    goto done;
                }
            }
        }
    }
done:
    if (frontendcheck == 0) {
        bUnlockChecked = 1;
    }
    if (NumUnlocks >= 0) {
        Unlocked->Activate(1);
        return true;
    }
    return false;
}

// FUNCTION: BIONICLE 0x433bd0
void CShopRoom::ProcessShelfMove() {
    instNUGCUTSCENE *Cut;
    int Cur;
    int Target;
    int Count;
    float Diff;
    float AbsDiff;
    int Row;

    if (TopShelfCut->is_playing || MidShelfCut->is_playing || BotShelfCut->is_playing) {
        // STRING: BIONICLE 0x5cac78
        PlaySfx("Shop_Conv", (NUVEC *)((char *)TheFrontEnd + 0x3000));
    }
    for (Row = 0; Row < 3; Row++) {
        switch (Row) {
        case 0:
            Cut = TopShelfCut;
            Cur = CurSelection[0];
            Target = PendingSelection[0];
            Count = NumItems[0];
            break;
        case 1:
            Cut = MidShelfCut;
            Cur = CurSelection[1];
            Target = PendingSelection[1];
            Count = NumItems[1];
            break;
        case 2:
            Cut = BotShelfCut;
            Cur = CurSelection[2];
            Target = PendingSelection[2];
            Count = NumItems[2];
            break;
        default:
            return;
        }
        if (Cut->is_finished && Cut->rate > 0.0f) {
            instNuGCutSceneReset(Cut);
            CurSelection[Row]++;
            Cur = CurSelection[Row];
            if (Cur >= Count) {
                Cur = 0;
                CurSelection[Row] = 0;
            }
        }
        if (Target != Cur) {
            Diff = (float)(Target - Cur);
            AbsDiff = (float)fabs(Diff);
            if ((float)Count <= AbsDiff || (UserDir[curRow] != 0 && (float)UserDir[curRow] != Diff / AbsDiff)) {
                Diff = (float)UserDir[curRow];
            }
            if (Diff < 0.0f) {
                if (!Cut->is_playing) {
                    theCutSceneManager->Play((CUTSCENE *)Cut, 0, 0, 0, 1, 0, 0, -1, 0, 0);
                    CurSelection[Row]--;
                    if (CurSelection[Row] < 0) {
                        CurSelection[Row] = Count - 1;
                    }
                }
            } else if (Diff > 0.0f && !Cut->is_playing) {
                theCutSceneManager->Play((CUTSCENE *)Cut, 0, 1, 0, 1, 0, 0, -1, 0, 0);
                FixItVal[curRow] = 0;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x436e80
void UnlockRoomStuff::Initialise(int SoftReset, FrontEnd *_Parent, VARIPTR *Buffer, VARIPTR *BufferEnd) {
    if (SoftReset == 0) {
        // STRING: BIONICLE 0x5ca278
        ContextArea = DAT_006517c0->FindContextMovementByName("UnlockRoom");
        Parent = _Parent;
        MaskWall.Init(
            // STRING: BIONICLE 0x5cadd4
            "UnlockBonusMask",
            // STRING: BIONICLE 0x5cade4
            "UnlockedBonusMaskInfo", 10, 10, 1, MASKCAMDIST, &Parent->AllObj[2], ContextArea, MASKBACKUPANGY, Buffer, BufferEnd);
        CharWall.Init(
            // STRING: BIONICLE 0x5cadac
            "UnlockBonusChar",
            // STRING: BIONICLE 0x5cadbc
            "UnlockedBonusCharInfo", 6, 6, 2, CHARCAMDIST, &Parent->AllObj[1], ContextArea, CHARACTERBACKUPANGY, Buffer, BufferEnd);
        AchievementsWall.Init(
            // STRING: BIONICLE 0x5cad7c
            "UnlockbonusAchieve",
            // STRING: BIONICLE 0x5cad90
            "UnlockedBonusachieveInfo", 7, 7, 3, ACHIEVEMENTSCAMDIST, &Parent->AllObj[3], ContextArea, ACHIEVEMENTSBACKUPANGY, Buffer, BufferEnd);
    }
}

// FUNCTION: BIONICLE 0x438720
void FrontEnd::Initialise(int SoftReset, VARIPTR *Buffer, VARIPTR *BufferEnd) {
    NUHSPECIAL Special;
    char Name[32];
    NAMEID *Obj;
    int i;

    if (SoftReset == 0) {
        FlushedPending = 0;
        if (FrontEndObjList[0].Name != NULL) {
            Obj = FrontEndObjList;
            do {
                if (NuSpecialFind(*(NUGSCN **)(DAT_006509e8 + 0xc), &Special, Obj->Name, 0) != 0) {
                    AllObj[Obj->Id] = Special;
                }
                Obj++;
            } while (Obj->Name != NULL);
        }
        InitZones(Buffer, BufferEnd);
    }
    NewSessionStart = 0;
    IgnoreZonesCounter = 1;
    TheFrontEnd->ForceCamera = 0;
    OnBeach = 0;
    NightTime = 0.0f;
    DAT_0064ebc0 = 1;
    if (Buffer != NULL) {
        // STRING: BIONICLE 0x5cb110
        Func_49fa80(Buffer, *BufferEnd, "Unlock/Unlock.cfg");
    }
    MapRoom.Initialise(SoftReset, this, Buffer, BufferEnd);
    if (MainHub != 0) {
        BossRoom.Initialise(SoftReset, this);
        ShopRoom.Initialise(SoftReset, this);
        UnlockRoom.Initialise(SoftReset, this, Buffer, BufferEnd);
        for (i = 0; i < 3; i++) {
            CreatureRoom[i].BaseType = i;
            CreatureRoom[i].BaseName = ConvertIdToName(CDiffCreNameList, i);
            // STRING: BIONICLE 0x5cab80
            sprintf(Name, "%sRoom", CreatureRoom[i].BaseName);
            CreatureRoom[i].ContextArea = DAT_006517c0->FindContextMovementByName(Name);
            CreatureRoom[i].Parent = this;
        }
    }
    RoomDescStr[0] = 0;
    // STRING: BIONICLE 0x5cb104
    RoomDescWin = theGuiMaker->FindWindow("RoomDesc", 1);
    NavHelp[0] = 0;
    NavHelp[1] = 0;
    NavHelp[2] = 0;
    // STRING: BIONICLE 0x5cb0f4
    CreatNameWin = theGuiMaker->FindWindow("CreatureName", 1);
    SelCreatSet = -1;
}

// FUNCTION: BIONICLE 0x433800
void CShopRoom::InitTargetHolder() {
    VuVec *Min;
    VuVec *Max;

    TargetH.Radius = 1.0f;
    TargetH.RadiusSqr = 1.0f;
    TargetH.RadiusYScale = 1.0f;
    TargetH.NumSubTargets = 0;
    TargetH.DamageFn = NULL;
    TargetH.DamageFnDataParent = NULL;
    TargetH.MaxTargetRange = 160.0f;
    Min = &TargetH.Min;
    Max = &TargetH.Max;
    TargetH.pMin = Min;
    TargetH.pMax = Max;
    TargetH.Mtx = &TargetH.Mtx0;
    TargetH.Targetable = 1;
    TargetH.Pickup = 1;
    NuMtxCopy((NUMTX *)&TargetH.Mtx0, (NUMTX *)&Centre);
    Min->x = Centre.m[3][0] - v111.x;
    Min->y = Centre.m[3][1] - v111.y;
    Min->z = Centre.m[3][2] - v111.z;
    Max->x = v111.x + Centre.m[3][0];
    Max->y = v111.y + Centre.m[3][1];
    Max->z = v111.z + Centre.m[3][2];
}

// FUNCTION: BIONICLE 0x434220
void CShopRoom::UpgradeToa(int attrib) {
    int toa;
    int Shoplevel;
    int oldLevel;
    int newLevel;
    weapattrib_s *ChAttrib;

    toa = PendingSelection[2];
    switch (attrib) {
    case 0:
        oldLevel = (int)TheProfile.GetToaStrengthLevel(toa);
        Shoplevel = TheProfile.ToaStrengthLevel[toa];
        if (Shoplevel >= 10) {
            return;
        }
        TheProfile.ToaStrengthLevel[toa] = Shoplevel + 1;
        newLevel = (int)TheProfile.GetToaStrengthLevel(toa);
        CurAnim = newLevel != oldLevel;
        break;
    case 1:
        oldLevel = TheProfile.GetToaAbilityLevel(toa);
        Shoplevel = TheProfile.ToaAbilityLevel[toa];
        if (Shoplevel >= 10) {
            return;
        }
        TheProfile.ToaAbilityLevel[toa] = Shoplevel + 1;
        newLevel = TheProfile.GetToaAbilityLevel(toa);
        CurAnim = newLevel != oldLevel;
        break;
    case 2:
        oldLevel = TheProfile.GetToaWeaponLevel(toa);
        Shoplevel = TheProfile.ToaWeaponLevel[toa];
        if (Shoplevel >= 10) {
            return;
        }
        TheProfile.ToaWeaponLevel[toa] = Shoplevel + 1;
        newLevel = TheProfile.GetToaWeaponLevel(toa);
        if (oldLevel != newLevel) {
            CurAnim = 1;
            TheDownloadManager->Weapon.AllLoaded = 0;
            ChAttrib = (weapattrib_s *)&DAT_0063a7c0[toa];
            if (DAT_00652cbc != NULL && ChAttrib != NULL) {
                DAT_00652cbc->Weapon[toa]->Reset();
                DAT_00652cbc->Weapon[toa]->InitWeapon((weapattrib_s *)((char *)ChAttrib + newLevel * 0x130 + 0x2b0));
            }
        } else {
            CurAnim = 0;
        }
        break;
    }
    if (Shoplevel == 9) {
        UpgradeAttrib = FindActiveUpgrade();
        // STRING: BIONICLE 0x5caca8
        PlaySfx("medal", NULL);
        return;
    }
    // STRING: BIONICLE 0x5cac94
    PlaySfx("Shop_Upgrade_Toa", NULL);
}

// FUNCTION: BIONICLE 0x437e70
void CShopRoom::Buy(bool yesno) {
    float mult;

    if (!yesno) {
        Confirm->Activate(0);
        return;
    }
    mult = 1.0f;
    if (TheProfile.GoodieLocks[1][0] != 0) {
        mult = 0.5f;
    }
    if (curRow == 2) {
        TheProfile.TotalLegoSpent += GetAttribPrice(UpgradeAttrib);
        UpgradeToa(UpgradeAttrib);
        return;
    }
    if (curRow == 0) {
        if (TheProfile.GoodieLocks[curRow][PendingSelection[curRow]] == 0) {
            // STRING: BIONICLE 0x5cb0d8
            SetAIMessage(AIMESSAGES, "BuyMe", 1.0f, NULL);
            TheProfile.TotalLegoSpent += (int)((float)BoxText[PendingSelection[curRow]].Lego * mult);
            TheProfile.GoodieLocks[curRow][PendingSelection[curRow]] = 1;
            return;
        }
    } else {
        if (curRow != 1) {
            return;
        }
        if (TheProfile.GoodieLocks[curRow][PendingSelection[curRow]] == 0) {
            SetAIMessage(AIMESSAGES, "BuyMe", 1.0f, NULL);
            TheProfile.TotalLegoSpent += (int)((float)CheatText[PendingSelection[curRow]].Lego * mult);
            TheProfile.GoodieLocks[curRow][PendingSelection[curRow]] = 1;
            return;
        }
    }
    SetAIMessage(AIMESSAGES, "BuyMe", 2.0f, NULL);
}

// FUNCTION: BIONICLE 0x4354b0
void ButtonWall::LoadCurrentModel(VARIPTR *Start, VARIPTR *End) {
    char *prevLoadFile;

    prevLoadFile = BgLoadFile;
    BgLoadFile = TheFrontEnd->UnlockableCharData[Width * CursorY + CursorX].ImagePath;
    if (prevLoadFile != BgLoadFile) {
        RequestCData = CData.GetCData(BgLoadFile);
        if (RequestCData != NULL) {
            charbaseInitCharDef(RequestCData->CharDef, Start, *End, NULL);
            SetCharInst();
            CurrentCData = RequestCData;
        } else {
            CurrentCData = NULL;
        }
    }
}

// FUNCTION: BIONICLE 0x435610
int ButtonWall::RemoveStuff() {
    int Ret;

    Ret = 1;
    switch (Indx) {
    case 1:
        DumpCurrentScreen();
        break;
    case 2:
        Ret = DumpCurrentModel();
        break;
    }
    BgLoadFile = NULL;
    return Ret;
}

/* A button wall's cleanup (PS2: ButtonWall::Cleanup; inlined into UnlockRoomStuff::Cleanup). */
__forceinline int ButtonWall::Cleanup(int Force) {
    int result;

    result = 0;
    if (LoadingStage == 0) {
        switch (Indx) {
        case 1:
            DumpCurrentScreen();
            break;
        case 2:
            DumpCurrentModel();
            break;
        }
        BgLoadFile = NULL;
        NuGScnRemoveEmpty(&DonorScene);
        RequestBgLoadFile = NULL;
        BgReqMade = 0;
        result = 1;
    }
    return result;
}

// FUNCTION: BIONICLE 0x436b10
void UnlockRoomStuff::Cleanup() {
    if (Active == 0 && LoadingStage == 0) {
        if (CharWall.Cleanup(0) && MaskWall.Cleanup(0) && AchievementsWall.Cleanup(0)) {
            BaseLoaded = 0;
        }
    }
}

// FUNCTION: BIONICLE 0x431480
int PlayGRoomStuff::PirCutFinished(int id) {
    if (JustPlayed == id) {
        PirCutInfo.Release();
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x432390
void ButtonWall::InitTargetHolder() {
    VuVec *Min;
    VuVec *Max;

    TargetH.Radius = 1.0f;
    TargetH.RadiusSqr = 1.0f;
    TargetH.RadiusYScale = 1.0f;
    TargetH.NumSubTargets = 0;
    TargetH.DamageFn = NULL;
    TargetH.DamageFnDataParent = NULL;
    TargetH.MaxTargetRange = 160.0f;
    Min = &TargetH.Min;
    Max = &TargetH.Max;
    TargetH.pMin = Min;
    TargetH.pMax = Max;
    TargetH.Mtx = &TargetH.Mtx0;
    TargetH.Targetable = 1;
    TargetH.Pickup = 1;
    NuMtxCopy((NUMTX *)&TargetH.Mtx0, (NUMTX *)&Centre);
    Min->x = Centre.m[3][0] - v111.x;
    Min->y = Centre.m[3][1] - v111.y;
    Min->z = Centre.m[3][2] - v111.z;
    Max->x = v111.x + Centre.m[3][0];
    Max->y = v111.y + Centre.m[3][1];
    Max->z = v111.z + Centre.m[3][2];
}

// FUNCTION: BIONICLE 0x434d60
void BossRoomStuff::BGLoad(DOWNLOADINFO *Info) {
    LoadingStage = 100;
    if (FirstLoad != 0) {
        FirstLoad = 2;
        Parent->MemSlots->BufferPntr = Parent->MemSlots->BufferStart;
        LoadTempStuff(Parent->MemSlots);
        CharBuffPtr = Parent->MemSlots->BufferPntr;
        FirstLoad = 0;
        LoadingStage = 0;
        return;
    }
    Parent->MemSlots->BufferPntr = CharBuffPtr;
    charbaseInitCharDef(RequestCData->CharDef, &Parent->MemSlots->BufferPntr, Parent->MemSlots->BufferEnd, NULL);
    SetCharInst();
    CurrentCData = RequestCData;
    LoadingStage = 0;
}

// FUNCTION: BIONICLE 0x434e40
void BossRoomStuff::BGLoadCallback(DOWNLOADINFO *Info) {
    TheFrontEnd->BossRoom.BGLoad(Info);
}

// FUNCTION: BIONICLE 0x434e60
void BossRoomStuff::Cleanup() {
    if (Active == 0 && LoadingStage == 0) {
        RemoveStuff();
        if (CutScenes[0] != NULL) {
            instNuGCutSceneDestroy(CutScenes[0]);
        }
        if (CutScenes[1] != NULL) {
            instNuGCutSceneDestroy(CutScenes[1]);
        }
        CutScenes[1] = NULL;
        CutScenes[0] = NULL;
        NuGScnRemoveEmpty(&DonorScene);
        FirstLoad = 1;
    }
}

// FUNCTION: BIONICLE 0x435540
void ButtonWall::BGLoad(DOWNLOADINFO *Info) {
    LoadingStage = 100;
    TheFrontEnd->UnlockRoom.CurrentScreenPntr = TheFrontEnd->UnlockRoom.CurrentScreenStart;
    switch (Indx) {
    case 1:
        LoadCurrentScreen(&TheFrontEnd->UnlockRoom.CurrentScreenPntr, &TheFrontEnd->UnlockRoom.CurrentScreenEnd);
        break;
    case 2:
        LoadCurrentModel(&TheFrontEnd->UnlockRoom.CurrentScreenPntr, &TheFrontEnd->UnlockRoom.CurrentScreenEnd);
        break;
    }
    LoadingStage = 0;
}

// FUNCTION: BIONICLE 0x436af0
void UnlockRoomStuff::BGLoadCallback(DOWNLOADINFO *Info) {
    UnlockRoomStuff *Unlock;

    Unlock = &TheFrontEnd->UnlockRoom;
    Unlock->LoadTempStuff(Unlock->Parent->MemSlots);
}

// FUNCTION: BIONICLE 0x434460
int CShopRoom::Exit() {
    Game.DisabledPause = 0;
    theGuiMaker->stop_sfx = 1;
    bit3 = 0;
    TheFrontEnd->ForceCamera = 0;
    HintWindow->Activate(0);
    BHintWindow->Activate(0);
    UpgradeWindow->Activate(0);
    ShelfName->Activate(0);
    Confirm->Activate(0);
    LegoCount->Activate(0);
    if (DebtUpgrade != NULL) {
        DebtUpgrade->Activate(0);
    }
    if (EnterShop != NULL) {
        EnterShop->Activate(0);
    }
    Tint->Activate(0);
    if (Unlocked != NULL) {
        Unlocked->Activate(0);
    }
    LegoCount->Activate(0);
    if (UpgradeConfirm != NULL) {
        UpgradeConfirm->Activate(0);
    }
    if (ShopHelp != NULL) {
        ShopHelp->Activate(0);
    }
    CTX(ContextArea)->ForcedExit = 0;
    if (ToaWeapon != NULL) {
        charbaseFreeInst(ToaWeapon);
        ToaWeapon = NULL;
    }
    if (TheFrontEnd->RoomDescWin != NULL) {
        TheFrontEnd->RoomDescWin->Activate(0);
    }
    ChangeState(0);
    bActive = 0;
    if (bAutosave && Game.QuitFlag3c8 == 0) {
        bAutosave = 0;
        TheProfile.PleaseAutoSaveGame = 1;
        TheProfile.SaveLoadInProgress = 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4343d0
void CShopRoom::ExitLevel() {
    if (TheFrontEnd->MainHub != 0) {
        Game.DisabledPause = 0;
        memset(BoxText, 0, sizeof(BoxText));
        memset(CheatText, 0, sizeof(CheatText));
        NumItems[0] = 0;
        NumItems[1] = 0;
        ChangeState(0);
        bActive = 0;
        memset(Toa, 0, 6 * sizeof(TOACFG));
        Toa = NULL;
        curToa = NULL;
        if (ToaWeapon != NULL) {
            charbaseFreeInst(ToaWeapon);
            ToaWeapon = NULL;
        }
    }
}

/* The zone table's callbacks (PS2: static functions of frontend.cpp). */

// FUNCTION: BIONICLE 0x434a60
static int MapRoomOnExit() {
    return TheFrontEnd->MapRoom.Exit();
}

// FUNCTION: BIONICLE 0x434a80
static int MapRoomOnEnter() {
    return TheFrontEnd->MapRoom.Enter();
}

// FUNCTION: BIONICLE 0x434aa0
static int PlayGroundOnExit() {
    TheFrontEnd->OnBeach = 0;
    return 1;
}

// FUNCTION: BIONICLE 0x434ac0
static int PlayGroundOnEnter() {
    PlayGRoomStuff *Play;

    Play = &TheFrontEnd->PlayGround;
    Play->CutSceneLoadingId = -1;
    Play->RequestLoadCutscene = -1;
    Play->CutSceneTriggered = 0;
    TheFrontEnd->OnBeach = 1;
    DAT_00652cbc->ActivateHUD(1, 1);
    return 1;
}

// FUNCTION: BIONICLE 0x434ce0
static int BossRoomOnExit() {
    return TheFrontEnd->BossRoom.Exit();
}

// FUNCTION: BIONICLE 0x434d00
static int BossRoomOnEnter() {
    BossRoomStuff *Boss;

    Boss = &TheFrontEnd->BossRoom;
    Boss->Active = 1;
    Boss->State = 0;
    Boss->BossActive = 0;
    Boss->SelIndx = 0;
    if (Boss->ContextArea != NULL) {
        Boss->ContextArea->DisableTargets = 0;
    }
    TheFrontEnd->NavHelp[0] = 1;
    TheFrontEnd->NavHelp[1] = 1;
    TheFrontEnd->NavHelp[2] = 1;
    return 1;
}

// FUNCTION: BIONICLE 0x4345e0
static int ShopRoomOnEnter() {
    CShopRoom *Shop;

    Shop = &TheFrontEnd->ShopRoom;
    Shop->bActive = 1;
    Shop->ShopState = 6;
    TheDownloadManager->Face.LaserLookOff = 1;
    Shop->bAutosave = 0;
    TheProfile.LvlsCompSinceShop = 0;
    return 1;
}

// FUNCTION: BIONICLE 0x434630
static int ShopRoomOnExit() {
    return TheFrontEnd->ShopRoom.Exit();
}

// FUNCTION: BIONICLE 0x435360
static int BohrokOnEnter() {
    CreatureRoomStuff *Room;

    Room = &TheFrontEnd->CreatureRoom[0];
    Room->Active = 1;
    DAT_0064ebc8 = 1;
    if (Room->ContextArea != NULL) {
        Room->ContextArea->DisableTargets = 0;
    }
    DAT_00652cbc->ProhibitFire = 1;
    return 1;
}

// FUNCTION: BIONICLE 0x4353a0
static int BohrokOnExit() {
    TheFrontEnd->CreatureRoom[0].Active = 0;
    DAT_0064ebc8 = 0;
    DAT_00652cbc->ProhibitFire = 0;
    return 1;
}

// FUNCTION: BIONICLE 0x4353d0
static int VisorakOnEnter() {
    CreatureRoomStuff *Room;

    Room = &TheFrontEnd->CreatureRoom[1];
    Room->Active = 1;
    DAT_0064ebc8 = 1;
    if (Room->ContextArea != NULL) {
        Room->ContextArea->DisableTargets = 0;
    }
    DAT_00652cbc->ProhibitFire = 1;
    return 1;
}

// FUNCTION: BIONICLE 0x435410
static int VisorakOnExit() {
    TheFrontEnd->CreatureRoom[1].Active = 0;
    DAT_0064ebc8 = 0;
    DAT_00652cbc->ProhibitFire = 0;
    return 1;
}

// FUNCTION: BIONICLE 0x435440
static int VahkiOnEnter() {
    CreatureRoomStuff *Room;

    Room = &TheFrontEnd->CreatureRoom[2];
    Room->Active = 1;
    DAT_0064ebc8 = 1;
    if (Room->ContextArea != NULL) {
        Room->ContextArea->DisableTargets = 0;
    }
    DAT_00652cbc->ProhibitFire = 1;
    return 1;
}

// FUNCTION: BIONICLE 0x435480
static int VahkiOnExit() {
    TheFrontEnd->CreatureRoom[2].Active = 0;
    DAT_0064ebc8 = 0;
    DAT_00652cbc->ProhibitFire = 0;
    return 1;
}

// FUNCTION: BIONICLE 0x436a90
static int UnlockRoomOnExit() {
    return TheFrontEnd->UnlockRoom.Exit();
}

// FUNCTION: BIONICLE 0x436ab0
static int UnlockRoomOnEnter() {
    UnlockRoomStuff *Unlock;

    Unlock = &TheFrontEnd->UnlockRoom;
    Unlock->Active = 1;
    Unlock->ContextArea->DisableTargets = 0;
    Unlock->MenuIndx = 0;
    // STRING: BIONICLE 0x5cabe4
    sprintf(TheFrontEnd->RoomDescStr, "UNLOCKROOM_DESC");
    return 1;
}

/* The hub's zones: the splines that enter and leave each room, and what to do on each. */
// GLOBAL: BIONICLE 0x600738
FrontEndZoneSpline FrontEndSplines[9] = {
    // STRING: BIONICLE 0x5ca2c4
    {"BohrokRoom", NULL, NULL, NULL, BohrokOnEnter, BohrokOnExit, 0},
    // STRING: BIONICLE 0x5ca2b8
    {"VisorakRoom", NULL, NULL, NULL, VisorakOnEnter, VisorakOnExit, 0},
    // STRING: BIONICLE 0x5ca2ac
    {"VahkiRoom", NULL, NULL, NULL, VahkiOnEnter, VahkiOnExit, 0},
    {"BossRoom", NULL, NULL, NULL, BossRoomOnEnter, BossRoomOnExit, 0},
    // STRING: BIONICLE 0x5ca290
    {"MapRoomEnter",
     // STRING: BIONICLE 0x5ca284
     "MapRoomExit", NULL, NULL, MapRoomOnEnter, MapRoomOnExit, 0},
    {"UnlockRoom", NULL, NULL, NULL, UnlockRoomOnEnter, UnlockRoomOnExit, 0},
    // STRING: BIONICLE 0x5ca26c
    {"ShopRoom", NULL, NULL, NULL, ShopRoomOnEnter, ShopRoomOnExit, 0},
    // STRING: BIONICLE 0x5ca25c
    {"PlayGroundRoom", NULL, NULL, NULL, PlayGroundOnEnter, PlayGroundOnExit, 0},
};

// FUNCTION: BIONICLE 0x436c20
void UnlockRoomStuff::Process(gamepad_s *GamePad) {
    DOWNLOADINFO DownloadInfo;

    if (Active == 1 && BaseLoaded == 0 && LoadingStage == 0) {
        DownloadInfo.BGAction = 8;
        DownloadInfo.BGParamA = 0;
        DownloadInfo.BGParamB = 0;
        DownloadInfo.Func = BGLoadCallback;
        TheDownloadManager->BGPostRequest(1, &DownloadInfo);
    }
    if (Active != 0) {
        if (DAT_00652cbc->InsideContext == 2) {
            DAT_0064e484 = 2;
        }
        if (ContextArea == NULL || ContextArea->InterestSpline == NULL || DAT_006517c0->CurrentContextMoveArea != ContextArea) {
            Game.DisabledPause = 0;
            ContextArea->ForcedExit = 0;
            ContextArea->ForcedInterestPoint = -1;
        } else {
            (&TheDownloadManager->Toy)->ResetIdleTimer();
            if (MenuDepth <= 0) {
                Game.DisabledPause = 1;
                ContextArea->DisableTargets = 0;
                MenuDepth = 0;
                if (ContextArea->ForcedInterestPoint == -1) {
                    ContextArea->ForcedInterestPoint = 2;
                }
                if (GamePad->MenuLeft) {
                    ContextArea->ForcedInterestPoint--;
                }
                if (GamePad->MenuRight) {
                    ContextArea->ForcedInterestPoint++;
                }
                if (ContextArea->ForcedInterestPoint >= ContextArea->InterestSpline->NumPoints) {
                    ContextArea->ForcedInterestPoint = 0;
                }
                if (ContextArea->ForcedInterestPoint < 0) {
                    ContextArea->ForcedInterestPoint = ContextArea->InterestSpline->NumPoints - 1;
                }
                if (DAT_00652cbc->InsideContext == 2) {
                    if (GamePad->MenuCancel || (ContextArea->ForcedInterestPoint == 0 && GamePad->MenuActivate)) {
                        PlaySfx("SFX_MENUBACK", NULL);
                        ContextArea->ForcedExit = 1;
                        DAT_00652cbc->ForcedVelocityScale = 0.0f;
                        DAT_00652cbc->InsideContext = 1;
                        MenuDepth = -1;
                        MenuIndx = 0;
                    } else if (DAT_00652cbc->InsideContext == 2 && GamePad->MenuActivate) {
                        MenuDepth = 1;
                        PlaySfx("SFX_MENUSELECT", NULL);
                    }
                    GamePad->MenuActivate = 0;
                }
            }
            MenuIndx = ContextArea->ForcedInterestPoint;
        }
        TheFrontEnd->ForceCamera = 0;
        MaskWall.Process(1, MenuIndx == 1 && MenuDepth >= 1, GamePad, MenuDepth, ContextArea);
        CharWall.Process(1, MenuIndx == 2 && MenuDepth >= 1, GamePad, MenuDepth, ContextArea);
        AchievementsWall.Process(1, MenuIndx == 3 && MenuDepth >= 1, GamePad, MenuDepth, ContextArea);
        if (TheFrontEnd->ForceCamera != 0) {
            DrawDebugSphere3((VuVec *)&TheFrontEnd->ForceCameraMtx, 0.3f, 0xff00ff, 0, 2, 2500.0f);
        }
    }
}

// FUNCTION: BIONICLE 0x439510
void FrontEnd::Process(gamepad_s *GamePad, NUPAD **Pad) {
    int i;
    char *Target;
    char *Creat;
    float X;
    float Y;
    VuVec Loc;

    if (FlushedPending == 0) {
        TheProfile.FlushPending();
        TheProfile.UpdateBionicleUnlocksAchievments();
        FlushedPending = 1;
    }
    ProcessZones();
    MapRoom.Process(GamePad);
    if (MainHub != 0) {
        BossRoom.Process(GamePad);
        UnlockRoom.Process(GamePad);
        ShopRoom.Process(GamePad);
        for (i = 0; i < 3; i++) {
            CreatureRoom[i].Process(GamePad);
        }
    }
    if (DAT_0064dc40 != 0) {
        ((void (*)(NUGSCN *))NuEmptyFolded)(*(NUGSCN **)(DAT_006509e8 + 0xc));
        ((void (*)(void *))NuEmptyFolded)(*(void **)(DAT_0064d410 + 0x21c));
        DAT_0064dc40 = 0;
    }
    if (DAT_00652cbc != NULL && DAT_00652cbc->InFrontEnd == 0) {
        DAT_00652cbc->InFrontEnd = 1;
    }
    for (i = 0; i < 4; i++) {
        if (InsideSpline(BonusAreaLock[i], (VuVec *)((char *)DAT_00652cbc + 0x6e0)) != 0) {
            if (i == 0) {
                if (!TheFrontEnd->UnlockedTrophy) {
                    sprintf(TheFrontEnd->RoomDescStr, "UNLOCKROOM_DESC");
                    if (TheFrontEnd->RoomDescWin != NULL && !TheFrontEnd->RoomDescWin->active) {
                        TheFrontEnd->RoomDescWin->Activate(1);
                    }
                    if (LockedWindow != NULL && !LockedWindow->active) {
                        LockedWindow->Activate(1);
                    }
                    goto AfterDesc;
                }
            } else if (i == 1) {
                if (!TheFrontEnd->UnlockedPiraka) {
                    // STRING: BIONICLE 0x5cb140
                    sprintf(TheFrontEnd->RoomDescStr, "LEVEL_PIRAKABEACH");
                    if (TheFrontEnd->RoomDescWin != NULL && !TheFrontEnd->RoomDescWin->active) {
                        TheFrontEnd->RoomDescWin->Activate(1);
                    }
                    if (LockedWindow != NULL && !LockedWindow->active) {
                        LockedWindow->Activate(1);
                    }
                    goto AfterDesc;
                }
            } else if ((i == 2 || i == 3) && !TheFrontEnd->UnlockedCreature) {
                sprintf(TheFrontEnd->RoomDescStr, " ");
                if (TheFrontEnd->RoomDescWin != NULL && !TheFrontEnd->RoomDescWin->active) {
                    TheFrontEnd->RoomDescWin->Activate(1);
                }
                if (LockedWindow != NULL && !LockedWindow->active) {
                    LockedWindow->Activate(1);
                }
                goto AfterDesc;
            }
        }
    }
    if (TheFrontEnd->RoomDescWin != NULL && TheFrontEnd->RoomDescWin->active) {
        TheFrontEnd->RoomDescWin->Activate(0);
    }
AfterDesc:
    if (InsideSpline(ChangeArea, (VuVec *)((char *)DAT_00652cbc + 0x6e0)) != 0) {
        DAT_00652cbc->BlockFireTimer = DAT_00605970;
        if (MainHub != 0) {
            NumLevelToLoadFromLevelSet = FindLevelByName("PirakaBeach");
        } else {
            NumLevelToLoadFromLevelSet = FindLevelByName("FrontEnd_Hub");
        }
        if (MapRoom.LevelSelectMenu != NULL && !MapRoom.LevelSelectMenu->active) {
            MapRoom.LevelSelectMenu->Activate(1);
        }
        if (GamePad->MenuActivate) {
            ChangingLevel = 1;
        }
        if (ChangingLevel != 0) {
            TheFrontEnd->ChangingLevel = 1;
            ChangeLevel(NumLevelToLoadFromLevelSet, 3);
        } else if (MapRoom.TitleWindow != NULL && !MapRoom.TitleWindow->active) {
            MapRoom.TitleWindow->Activate(1);
        }
    } else if (UnlockRoom.Active == 0 && MapRoom.LevelSelectMenu != NULL && MapRoom.LevelSelectMenu->active) {
        MapRoom.LevelSelectMenu->Activate(0);
    }
    Target = (char *)DAT_00652cbc->FireTargetId;
    if (Target == NULL) {
        SelCreatSet = -1;
        if (CreatNameWin != NULL && CreatNameWin->active) {
            CreatNameWin->Activate(0);
        }
    } else if ((Target[0x24] & 8) != 0) {
        Creat = *(char **)(Target + 0x40);
        SelCreatSet = *(int *)(Creat + 0x430);
        if (CreatNameWin != NULL) {
            if (!CreatNameWin->active && !TheFrontEnd->ShopRoom.bActive && theCutSceneManager != NULL && theCutSceneManager->Func_405800() == 0) {
                CreatNameWin->Activate(1);
            }
            *(int *)&Loc.x = *(int *)(Creat + 0x6d0);
            Loc.y = *(float *)(Creat + 0x6d4) + *(float *)(Creat + 0x734);
            *(int *)&Loc.z = *(int *)(Creat + 0x6d8);
            *(int *)&Loc.w = *(int *)(Creat + 0x6dc);
            TheTargetManager->GenerateTargetScreenCoordsFromLoc(&Loc, &DAT_00652cbc->UseCamMtx, &X, &Y);
            CreatNameWin->SetCurrentPos(X, Y);
        }
    }
    if (CreatNameWin != NULL && CreatNameWin->active && theCutSceneManager != NULL) {
        if ((theCutSceneManager->Field0ac != NULL && theCutSceneManager->Field0ac->cutscene->cameras != NULL) || theCutSceneManager->Field0a0 != 0 || theCutSceneManager->Field0a4 != NULL) {
            CreatNameWin->Activate(0);
        }
    }
    if (MainHub == 0) {
        PlayGround.Process();
    }
}

/* The front end's memory slots' sizes in KB, by slot: the hub's, then the beach's. */
// GLOBAL: BIONICLE 0x600834
static float HubSlotSizesK[3] = {4800.0f, 1200.0f, 1200.0f};

// GLOBAL: BIONICLE 0x600840
static float BeachSlotSizesK[3] = {4000.0f, 1.0f, 1.0f};

__forceinline void FrontEnd::InitSlot(FENDMEMSLOT *Slot, float SizeK, VARIPTR *Buffer, VARIPTR *BufferEnd) {
    int Size;

    Size = (int)(SizeK * 1024.0f);
    Slot->CurrentOwner = SLOTOWNER_NULL;
    Slot->BufferStart.intaddr = (Buffer->intaddr + 15) & 0xfffffff0;
    Buffer->intaddr = Size + ((Buffer->intaddr + 15) & 0xfffffff0);
    Slot->BufferEnd.intaddr = (Buffer->intaddr + 15) & 0xfffffff0;
    Slot->BufferPntr = Slot->BufferStart;
}

// FUNCTION: BIONICLE 0x432f50
void FrontEnd::InitSlots(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    MemSlots = (FENDMEMSLOT *)((Buffer->intaddr + 15) & 0xfffffff0);
    Buffer->intaddr = ((Buffer->intaddr + 15) & 0xfffffff0) + 0x3c;
    NumMemSlots = 3;
    if (MainHub != 0) {
        InitSlot(&MemSlots[0], HubSlotSizesK[0], Buffer, BufferEnd);
        InitSlot(&MemSlots[1], HubSlotSizesK[1], Buffer, BufferEnd);
        InitSlot(&MemSlots[2], HubSlotSizesK[2], Buffer, BufferEnd);
    } else {
        InitSlot(&MemSlots[0], BeachSlotSizesK[0], Buffer, BufferEnd);
        InitSlot(&MemSlots[1], BeachSlotSizesK[1], Buffer, BufferEnd);
        InitSlot(&MemSlots[2], BeachSlotSizesK[2], Buffer, BufferEnd);
    }
}

// FUNCTION: BIONICLE 0x436f70
void FrontEnd::BeginLevel(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End) {
    SPLINEHOLDER Spline;

    // STRING: BIONICLE 0x5caebc
    Game.MemWatchStart("Frontend Slots");
    InitSlots(Pntr, End);
    Game.MemWatchStop();
    if (MainHub != 0) {
        // STRING: BIONICLE 0x5caeb0
        GenSplineFind(Lev->Scene, "BeachEnter", &Spline);
        ChangeArea = GenerateBioSpline(&Spline, 0, 1, 0, 10.0f, Pntr, End);
        // STRING: BIONICLE 0x5caea4
        GenSplineFind(Lev->Scene, "TROPHY_LOCK", &Spline);
        BonusAreaLock[0] = GenerateBioSpline(&Spline, 0, 1, 0, 10.0f, Pntr, End);
        // STRING: BIONICLE 0x5cae98
        GenSplineFind(Lev->Scene, "BEACH_LOCK", &Spline);
        BonusAreaLock[1] = GenerateBioSpline(&Spline, 0, 1, 0, 10.0f, Pntr, End);
        // STRING: BIONICLE 0x5cae88
        GenSplineFind(Lev->Scene, "CREATURE_LOCK", &Spline);
        BonusAreaLock[2] = GenerateBioSpline(&Spline, 0, 1, 0, 10.0f, Pntr, End);
        // STRING: BIONICLE 0x5cae78
        GenSplineFind(Lev->Scene, "CREATURE_LOCK2", &Spline);
        BonusAreaLock[3] = GenerateBioSpline(&Spline, 0, 1, 0, 10.0f, Pntr, End);
    } else {
        // STRING: BIONICLE 0x5cae64
        GenSplineFind(Lev->Scene, "FrontEnd_HubEnter", &Spline);
        ChangeArea = GenerateBioSpline(&Spline, 0, 1, 0, 10.0f, Pntr, End);
    }
    if (LockedWindow == NULL) {
        LockedWindow = theGuiMaker->FindWindow("NewLevelLocked", 1);
    }
    if (Game.GenFlags[0x2c] != 0) {
        // STRING: BIONICLE 0x5cae5c
        Game.LevelName = "Water1";
        Game.LevelSlotToLoad = FindLevelByName("Water1");
        theGuiMaker->ActivateWindow("MainMenu", 1);
    }
    // STRING: BIONICLE 0x5cae44
    ZoneMusic[0] = theSoundManager->FindStreamByName("Volcano_lo");
    // STRING: BIONICLE 0x5cae38
    ZoneMusic[1] = theSoundManager->FindStreamByName("Water1_lo");
    // STRING: BIONICLE 0x5cae28
    ZoneMusic[2] = theSoundManager->FindStreamByName("Stronghold_lo");
    // STRING: BIONICLE 0x5cae1c
    ZoneMusic[3] = theSoundManager->FindStreamByName("Mountain_lo");
    // STRING: BIONICLE 0x5cae10
    ZoneMusic[4] = theSoundManager->FindStreamByName("Jungle_lo");
    // STRING: BIONICLE 0x5cae04
    ZoneMusic[5] = theSoundManager->FindStreamByName("Desert_lo");
    // STRING: BIONICLE 0x5cadfc
    TitleMusic = theSoundManager->FindStreamByName("Titles");
}

/* The bosses' data names, by boss (PS2: BossNameList). */
// GLOBAL: BIONICLE 0x600448
static NAMEID BossNameList[13] = {
    // STRING: BIONICLE 0x5ca7d0
    {0, "1_Turahk"},
    // STRING: BIONICLE 0x5ca7c4
    {1, "2_Guurahk"},
    // STRING: BIONICLE 0x5ca7b8
    {2, "3_Lerahk"},
    // STRING: BIONICLE 0x5ca7ac
    {3, "5_Panrahk"},
    // STRING: BIONICLE 0x5ca7a0
    {4, "4_Kurahk"},
    // STRING: BIONICLE 0x5ca794
    {5, "6_Vorahk"},
    // STRING: BIONICLE 0x5ca834
    {6, "Brutaka"},
    // STRING: BIONICLE 0x5ca82c
    {7, "Nidhiki"},
    // STRING: BIONICLE 0x5ca824
    {8, "Sidorak"},
    // STRING: BIONICLE 0x5ca81c
    {9, "Axonn"},
    // STRING: BIONICLE 0x5ca814
    {10, "Krekka"},
    // STRING: BIONICLE 0x5ca80c
    {11, "Roodaka"},
    {-1, NULL},
};

// FUNCTION: BIONICLE 0x434ee0
void BossRoomStuff::Process(gamepad_s *GamePad) {
    DOWNLOADINFO Info;
    int i;

    if (Active != 0) {
        for (i = 0; i < 3; i++) {
            SetSoundBitsBySingleId(SfxId[i], SetSfxBit_On);
        }
        if (State == 2 || State == 1) {
            PlaySfxById(SfxId[0], NULL);
        }
        DAT_0064e484 = 2;
        if (FirstLoad == 0 && DonorScene != NULL) {
            NuGScnUpdate(DonorScene, FRAMETIME);
        }
        if (LoadingStage == 0) {
            if (SelIndx != -1) {
                RequestCData = CData.GetCData(ConvertIdToName(BossNameList, SelIndx));
            }
            if ((DonorScene == NULL || (RequestCData != NULL && RequestCData != CurrentCData)) && RemoveStuff() != 0) {
                Info.BGParamA = 0;
                Info.BGParamB = 0;
                Info.BGAction = 8;
                Info.Func = BGLoadCallback;
                TheDownloadManager->BGPostRequest(1, &Info);
            }
        }
    }
    if (ContextArea != NULL && ContextArea->InterestSpline != NULL) {
        DrawDebugSphere3(ContextArea->InterestSpline->Points, 1.0f, 0xff00ff, 0, 2, 2500.0f);
    }
    if (DAT_0064dc40 != 0 && DonorScene != NULL) {
        if ((DAT_0064dc40 & 2) != 0) {
            ((void (*)(NUGSCN *))NuEmptyFolded)(DonorScene);
        }
        if ((DAT_0064dc40 & 4) != 0) {
            ((void (*)(NUGSCN *))NuEmptyFolded)(DonorScene);
        }
    }
    if (ContextArea != NULL) {
        if (ContextArea->InterestSpline == NULL || DAT_006517c0->CurrentContextMoveArea != ContextArea) {
            ContextArea->ForcedExit = 0;
            ContextArea->ForcedInterestPoint = -1;
        } else {
            if (DAT_00652cbc->InsideContext == 2) {
                if (BossInfoWin != NULL && !BossInfoWin->active && ContextArea->ForcedExit == 0) {
                    BossInfoWin->Activate(1);
                }
                if (BossHelp[0] != NULL && !BossHelp[0]->active && ContextArea->ForcedExit == 0) {
                    BossHelp[0]->Activate(1);
                }
                if (BossHelp[1] != NULL && !BossHelp[1]->active && ContextArea->ForcedExit == 0) {
                    BossHelp[1]->Activate(1);
                }
                if (GamePad->MenuLeft && CharInst != NULL && State == 0) {
                    State = 2;
                    SelIndx--;
                    if (SelIndx < 0) {
                        SelIndx = 11;
                    }
                    theCutSceneManager->Play((CUTSCENE *)CutScenes[0], 0, 0, 1, 1, 0, 0, -1, 0, 0);
                }
                if (GamePad->MenuRight) {
                    SwitchBoss(1);
                }
                if (GamePad->MenuActivate) {
                    SwitchBoss(2);
                }
                if (GamePad->MenuCancel && CharInst != NULL && State == 5) {
                    PlaySfxByIdAndSetPitch(SfxId[1], NULL, 0.5f);
                    PlaySfxByIdAndSetPitch(SfxId[2], NULL, 0.5f);
                    State = 4;
                    BossDescWin->Activate(0);
                    theCutSceneManager->Play((CUTSCENE *)CutScenes[1], 0, 0, 1, 1, 0, 0, -1, 0, 0);
                }
            }
            (&TheDownloadManager->Toy)->ResetIdleTimer();
            if (ContextArea->ForcedInterestPoint == -1) {
                ContextArea->ForcedInterestPoint = 0;
            }
            if (ContextArea->ForcedInterestPoint >= ContextArea->InterestSpline->NumPoints) {
                ContextArea->ForcedInterestPoint = 0;
            }
            if (ContextArea->ForcedInterestPoint < 0) {
                ContextArea->ForcedInterestPoint = ContextArea->InterestSpline->NumPoints - 1;
            }
            if (BossActive == 0 && State != 1 && State != 2) {
                if (BossHelp[1] != NULL && !BossHelp[1]->active) {
                    BossHelp[1]->ActivateWithoutAnim(0);
                }
                TheFrontEnd->NavHelp[0] = 1;
                TheFrontEnd->NavHelp[1] = 1;
            } else {
                TheFrontEnd->NavHelp[0] = 0;
                TheFrontEnd->NavHelp[1] = 0;
                if (BossHelp[1] != NULL && BossHelp[1]->active) {
                    BossHelp[1]->ActivateWithoutAnim(0);
                }
            }
            if (BossActive == 0 && DAT_00652cbc->InsideContext == 2 && (GamePad->MenuCancel || (ContextArea->ForcedInterestPoint == 1 && GamePad->MenuActivate))) {
                ContextArea->ForcedExit = 1;
                DAT_00652cbc->ForcedVelocityScale = 0.0f;
                DAT_00652cbc->InsideContext = 1;
                if (BossInfoWin != NULL && BossInfoWin->active) {
                    BossInfoWin->Activate(0);
                }
                if (BossHelp[0] != NULL && BossHelp[0]->active) {
                    BossHelp[0]->Activate(0);
                }
                if (BossHelp[1] != NULL && BossHelp[1]->active) {
                    BossHelp[1]->Activate(0);
                }
            }
        }
        if (FirstLoad == 0) {
            ProcessCharInst();
            UpdateLoc();
        }
    }
}

/* The button walls' button spacing and the scale of the selected button. */
// GLOBAL: BIONICLE 0x6006cc
static float WALLBUTTONSPACING = 1.25f;

// GLOBAL: BIONICLE 0x6006d8
static float WALLSELECTEDSCALE = 1.5f;

/* The cursor the button walls had last frame. */
// GLOBAL: BIONICLE 0x64d438
static int LastCursorX;

// GLOBAL: BIONICLE 0x64d43c
static int LastCursorY;

// FUNCTION: BIONICLE 0x4355c0
void ButtonWall::BGLoadImageCallback(DOWNLOADINFO *Info) {
    TheFrontEnd->UnlockRoom.MaskWall.BGLoad(Info);
}

// FUNCTION: BIONICLE 0x4355e0
void ButtonWall::BGLoadModelCallback(DOWNLOADINFO *Info) {
    TheFrontEnd->UnlockRoom.CharWall.BgReqMade = 0;
    TheFrontEnd->UnlockRoom.CharWall.BGLoad(Info);
}

// FUNCTION: BIONICLE 0x435a40
void ButtonWall::Process(int Active, int Current, gamepad_s *GamePad, int &MenuDepth, CONTEXTMOVEDATA *ContextArea) {
    DOWNLOADINFO Info;
    LOCKITEM *Item;
    VuVec *Pos;
    char *Name;
    float OffX;
    float OffY;
    float Zero;
    float fX;
    int i;
    int j;
    int k;
    int Locked;

    if (Active == 0) {
        if (LoadingStage != 0) {
            return;
        }
        switch (Indx) {
        case 1:
            DumpCurrentScreen();
            break;
        case 2:
            DumpCurrentModel();
            break;
        }
        BgLoadFile = NULL;
        NuGScnRemoveEmpty(&DonorScene);
        RequestBgLoadFile = NULL;
        BgReqMade = 0;
        return;
    }
    if (Current != 0) {
        if (MenuDepth == 2) {
            TheFrontEnd->NavHelp[0] = 0;
            TheFrontEnd->NavHelp[1] = 0;
            TheFrontEnd->NavHelp[2] = 1;
        } else if (MenuDepth == 1) {
            TheFrontEnd->NavHelp[0] = 1;
            TheFrontEnd->NavHelp[1] = 1;
            TheFrontEnd->NavHelp[2] = 1;
        }
    }
    if (LoadingStage == 0) {
        if (Indx == 1) {
            if (Current != 0) {
                if (TheDownloadManager->BGLoading() == 0 && BgLoadFile != TheFrontEnd->UnlockableMaskData[Width * CursorY + CursorX].ImagePath && RemoveStuff() != 0) {
                    Info.Func = BGLoadImageCallback;
                    Info.BGParamB = 0;
                    Info.BGParamA = 0;
                    Info.BGAction = 8;
                    TheDownloadManager->BGPostRequest(1, &Info);
                }
            } else {
                RemoveStuff();
            }
        } else if (Indx == 2 && Current != 0) {
            if (TheProfile.GetLocked(1, CursorY, CursorX) == 0) {
                RequestBgLoadFile = TheFrontEnd->UnlockableCharData[Width * CursorY + CursorX].ImagePath;
            }
            if (TheDownloadManager->BGLoading() == 0 && BgReqMade == 0 && BgLoadFile != RequestBgLoadFile && RemoveStuff() != 0) {
                BgReqMade = 1;
                Info.Func = BGLoadModelCallback;
                Info.BGParamB = 0;
                Info.BGParamA = 0;
                Info.BGAction = 8;
                TheDownloadManager->BGPostRequest(1, &Info);
            }
        }
    }
    if (DAT_0064dc40 != 0 && DonorScene != NULL) {
        ((void (*)(NUGSCN *))NuEmptyFolded)(DonorScene);
        ((void (*)(NUGSCN *))NuEmptyFolded)(DonorScene);
    }
    if (DAT_006517c0 != NULL) {
        rtlApplySetScale(*(void **)((char *)DAT_006517c0 + 8), &RtlLights, (NUVEC *)&Centre.m[3][0], NULL, -1, 1.0f);
    }
    Zero = 0.0f;
    if (Current != 0) {
        if (MenuDepth == 1 && !MainInfoWindow->active && ContextArea->InterestSpline != NULL && DAT_006517c0->CurrentContextMoveArea == ContextArea) {
            if (GamePad->MenuLeft) {
                CursorX--;
                if (CursorX < 0) {
                    CursorX = Width - 1;
                }
            }
            if (GamePad->MenuRight) {
                CursorX++;
                if (CursorX >= Width) {
                    CursorX = 0;
                }
            }
            if (GamePad->MenuUp) {
                CursorY--;
                if (CursorY < 0) {
                    CursorY = Height - 1;
                }
            }
            if (GamePad->MenuDown) {
                CursorY++;
                if (CursorY >= Height) {
                    CursorY = 0;
                }
            }
            if (GamePad->MenuLeft || GamePad->MenuRight || GamePad->MenuDown || GamePad->MenuUp) {
                PlaySfx("SFX_MENUMOVE", NULL);
            }
            if (DAT_0064cdd0 != 0 && GamePad->MenuCheat) {
                Locked = TheProfile.GetLocked(Indx - 1, CursorY, CursorX);
                TheProfile.SetLocked(Indx - 1, CursorY, CursorX, Locked == 0);
            }
            if (MainInfoWindow != NULL && GamePad->MenuActivate && TheProfile.GetLocked(Indx - 1, CursorY, CursorX) == 0) {
                PlaySfx("SFX_MENUSELECT", NULL);
                MenuDepth++;
            }
            if (GamePad->MenuCancel && RemoveStuff() != 0) {
                PlaySfx("SFX_MENUBACK", NULL);
                MenuDepth--;
            }
        }
        Pos = (VuVec *)&TargetH.Mtx0.m[3][0];
        fX = ((float)CursorX - (float)(Width - 1) * 0.5f) * WALLBUTTONSPACING;
        VuVecAddScale(Pos, (VuVec *)&Centre.m[3][0], (VuVec *)&Centre.m[1][0], (float)(Height - 1) * WALLBUTTONSPACING * 0.5f - (float)CursorY * WALLBUTTONSPACING);
        VuVecScaleAccum(Pos, (VuVec *)&Centre.m[0][0], fX);
        DrawDebugSphere3((VuVec *)&TargetH.Mtx0, 0.6f, 0xff, 0, 2, 2500.0f);
        TargetH.Min.x = Pos->x - v111.x;
        TargetH.Min.y = Pos->y - v111.y;
        TargetH.Min.z = Pos->z - v111.z;
        TargetH.Max.x = v111.x + Pos->x;
        TargetH.Max.y = v111.y + Pos->y;
        TargetH.Max.z = v111.z + Pos->z;
        ContextArea->DisableTargets = 1;
        TheTargetManager->RegisterTarget((TargetInfo *)&TargetH);
    }
    k = 0;
    for (j = 0; j < Height; j++) {
        for (i = 0; i < Width; i++) {
            NewSeekHalfLife(&ButtonScale[k], 1.0f, CALCPOW_0_1f);
            k++;
        }
    }
    if (Current != 0) {
        switch (Indx) {
        case 3:
            OffX = 0.0f;
            OffY = 0.75f;
            break;
        case 1:
            OffX = 0.5f;
            OffY = 0.35f;
            break;
        case 2:
            OffX = 0.0f;
            OffY = 0.8f;
            break;
        default:
            OffX = Zero;
            OffY = 0.0f;
            break;
        }
        if (MenuDepth > 0) {
            ButtonScale[Width * CursorY + CursorX] = WALLSELECTEDSCALE;
            TheFrontEnd->ForceCamera = 1;
            NuMtxCopy((NUMTX *)&TheFrontEnd->ForceCameraMtx, (NUMTX *)&Centre);
            TheFrontEnd->ForceCameraMtx.m[3][0] += OffX;
            TheFrontEnd->ForceCameraMtx.m[3][1] += OffY;
            TheFrontEnd->ForceCameraMtx.m[3][2] = TheFrontEnd->ForceCameraMtx.m[3][2];
            VuVecScaleAccum((VuVec *)&TheFrontEnd->ForceCameraMtx.m[3][0], (VuVec *)&TheFrontEnd->ForceCameraMtx.m[2][0], CamDist);
        }
    }
    if (MenuDepth == 2 && MainInfoWindow != NULL && MainInfoWindow->active && GamePad->MenuCancel) {
        MenuDepth = 1;
        MainInfoWindow->Activate(0);
    }
    if (MainInfoWindow != NULL && !MainInfoWindow->active) {
        MainInfoWindow->Activate(Current != 0 && MenuDepth == 2);
    }
    if (Current != 0 && MenuDepth == 1) {
        if (SubInfoWindow != NULL && !SubInfoWindow->active) {
            SubInfoWindow->Activate(1);
        }
    } else if (MenuDepth != 1) {
        if (SubInfoWindow != NULL && SubInfoWindow->active) {
            if (Current != 0 && (Indx != 3 || MenuDepth == 0)) {
                SubInfoWindow->Activate(0);
            }
        }
    }
    if ((Current != 0 && LastCursorX != CursorX) || LastCursorY != CursorY) {
        if (SubInfoWindow != NULL) {
            SubInfoWindow->age = 0.0f;
        }
        if (MainInfoWindow != NULL) {
            MainInfoWindow->age = 0.0f;
        }
    }
    if (Indx == 3) {
        if (TheProfile.GetLocked(2, CursorY, CursorX) == 0) {
            Name = TheFrontEnd->UnlockableAchieveData[Width * CursorY + CursorX].Name;
        } else {
            // STRING: BIONICLE 0x5cad50
            Name = "LOCKED";
        }
        NuStrCpy(SubInfoText[0], Name);
        // STRING: BIONICLE 0x5cad40
        sprintf(SubInfoText[1], "Acievement %d", Width * CursorY + 1 + CursorX);
    } else {
        Item = TheProfile.GetLockItem(Indx - 1, CursorY, CursorX);
        if (Item != NULL) {
            if (Indx == 1) {
                if (Item->Locked != 0) {
                    // STRING: BIONICLE 0x5c9164
                    NuStrCpy(SubInfoText[0], "Locked");
                } else {
                    // STRING: BIONICLE 0x5cad30
                    sprintf(SubInfoText[0], "MASK_%i_NAME", Width * CursorY + CursorX);
                }
            } else if (Indx == 2 && (Name = ConvertIdToName(BossCDataNameList, Width * CursorY + CursorX)) != NULL) {
                NuStrCpy(SubInfoText[0], Name);
            } else if (Item->Locked != 0) {
                if (Item->NumRequirementsNeeded <= 1) {
                    NuStrCpy(SubInfoText[0], "Locked");
                } else {
                    sprintf(SubInfoText[0], "Locked");
                }
            }
            j = -1;
            k = Width * CursorY + CursorX;
            for (i = 0; i < 50; i++) {
                if (k == Game.LevelsAvailable->UnlockBonusId[i] || k == Game.LevelsAvailable->UnlockCharId[i]) {
                    j = i;
                    break;
                }
            }
            if (Indx == 2 && j > -1) {
                Name = Game.LevelsAvailable->LevelName[j];
            } else {
                Name = " ";
            }
            NuStrCpy(SubInfoText[1], Name);
        }
    }
    if (Current != 0) {
        LastCursorX = CursorX;
        LastCursorY = CursorY;
    }
}

// FUNCTION: BIONICLE 0x436390
void ButtonWall::Render() {
    VuMtx Mtx;
    NUMTX *DrawMtx;
    NUHSPECIAL *Special;
    int i;
    int j;
    int k;

    NuMtxCopy((NUMTX *)&Mtx, &numtx_identity);
    if (DAT_006517c0 != NULL) {
        DAT_006517c0->SetLights(&RtlLights.cols[0], &RtlLights.dirs[0], &RtlLights.cols[1], &RtlLights.dirs[1], &RtlLights.cols[2], &RtlLights.dirs[2], (NUVEC *)&RtlLights.amb, &RtlLights.specular_dir, RtlLights.specular_intensity);
    }
    k = 0;
    for (j = 0; j < Height; j++) {
        for (i = 0; i < Width; i++) {
            if (NuSpecialExistsFn(&Button[k]) != 0) {
                DrawMtx = NuSpecialGetDrawMtx(&Button[k]);
                Mtx = *(VuMtx *)DrawMtx;
                *(VuVec *)&Mtx.m[0][0] *= ButtonScale[k];
                *(VuVec *)&Mtx.m[1][0] *= ButtonScale[k];
                *(VuVec *)&Mtx.m[2][0] *= ButtonScale[k];
                Mtx.m[0][3] = 0.0f;
                Mtx.m[1][3] = 0.0f;
                Mtx.m[2][3] = 0.0f;
                if (Indx == 3) {
                    Special = &LockedButton[TheProfile.AchievmentsUnlocked[j * 7 + i]];
                } else if (TheProfile.GetLocked(Indx - 1, j, i) != 0) {
                    Special = &LockedButton[0];
                } else {
                    Special = &Button[k];
                }
                NuSpecialDrawAt(Special, (NUMTX *)&Mtx);
            }
            k++;
        }
    }
}

// FUNCTION: BIONICLE 0x436f60
void FrontEnd::ExitLevel(leveldata_s *Lev, int Completed) {
    ShopRoom.ExitLevel();
}
