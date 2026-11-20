#include "frontend.h"

#include "gamesys.h"
#include "lev.h"
#include "charsys/charbase.h"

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
extern Unk64ce84 *DAT_0064ce84;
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
/* DownloadManager::ToyRes (0x10) and its idle timer. */
struct ToyResidentManager {
    void ResetIdleTimer();
};
#define DOWNLOAD_TOYRES ((ToyResidentManager *)((char *)DAT_0064ce84 + 0x10))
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
        if (DAT_0064ce84->BGLoading() == 0) {
            DAT_0064ce84->BGPostRequest(1, 9, RequestLoadCutscene, 0);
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
                DAT_0064ce84->BGPostRequest(1, &Info);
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
            DOWNLOAD_TOYRES->ResetIdleTimer();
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
    ToaWeapon = charbaseAllocInstByCharDef((*(CHARINST **)((char *)DAT_0064ce84 + 0x3e30 + PendingSelection[2] * 0x2c))->cd);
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
