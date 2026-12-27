#include "effectsmgr.h"
#include "frontend.h"
#include "main.h"

#include "gamesys.h"
#include "lev.h"
#include "charsys/charbase.h"
#include "target.h"
#include "soundmgr.h"
#include "gameai.h"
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
/* The port's level-change lines (docs/linux.md 1.24). Not even included by cl: the include alone changed cl's
 * registers in a function of frontend.cpp. */
#ifdef __clang__
#include "../../port/diag/bh_levlog.h"
#endif

/* game/frontend.cpp (PS2: Bionicle.ps2/frontend.cpp), part 1: PC 0x42f8d0 on. The front
 * end's rooms: the map room, the boss room, the unlock room's button walls, the shop. */

extern "C" void NuGScnRndr3(NUGSCN *scn);
extern "C" void NuGScnUpdate(NUGSCN *scn, float dt);
struct AIMESSAGESYS_s;
extern "C" AIMESSAGE *SetAIMessage(AIMESSAGESYS_s *sys, char *name, float val, AIMESSAGE *message);
extern "C" float GetAIMessage(AIMESSAGESYS_s *sys, char *name, AIMESSAGE *message);
extern "C" void NuRndrClear(int flags, unsigned int colour, float depth);
int SafeCharBaseCloseCharDef(CHARDEF *CharDef);
int charbaseSetAnim(CHARINST *i, int state, int flags);
int charbaseInitCharDef(CHARDEF *cd, VARIPTR *ptr, VARIPTR end, char *prefix);
int charbaseUpdateInst(CHARINST *i, float time_inc);
int charbaseRenderInst(CHARINST *i, NUMTX *altmtx, NUMTX *mtx_array, unsigned short *layer_mask, int simple_eval);

typedef char SizeCheck_MapRoom[BH_LAYOUT32(sizeof(MapRoomStuff) == 0x16d0) ? 1 : -1];
typedef char SizeCheck_BossRoom[BH_LAYOUT32(sizeof(BossRoomStuff) == 0x8c0) ? 1 : -1];
typedef char SizeCheck_ButtonWall[BH_LAYOUT32(sizeof(ButtonWall) == 0x360) ? 1 : -1];
typedef char SizeCheck_UnlockRoom[BH_LAYOUT32(sizeof(UnlockRoomStuff) == 0xa50) ? 1 : -1];
typedef char SizeCheck_Shop[BH_LAYOUT32(sizeof(CShopRoom) == 0x3c0) ? 1 : -1];

/* Placeholder globals of other game files. */
extern char *DAT_006509e8;
extern LevelManager *DAT_006517c0;
extern int *DAT_0064dc44;
extern VARIPTR *DAT_0064ecd0;
extern FPSPlayer *DAT_00652cbc;
extern float FRAMETIME;
extern char *DAT_0064dc80;
extern int DAT_00648c64;
extern volatile int DAT_0064dc4c;
extern int DAT_0064dc50;
extern int DAT_0064dc54;
extern int DAT_0064dc58;
extern NAMEID CDiffCreNameList[];
extern void Func_49fa80(VARIPTR *Buffer, VARIPTR End, char *File);
extern void *Func_49f790(int Size, int Align);
extern int Func_49f8d0(char *File, NUFPCOMJMP *Table);
extern NAMEID ColourList[];
/* The front end (PS2: TheFrontEnd; the placeholder is typed int *). */
/* The game's AI system's message system (PS2: TheGameAI->MessageSys). */
#define AIMESSAGES (((GameAI *)DAT_0064dc80)->aimessagesys)
#define TheFrontEnd ((FrontEnd *)DAT_0064dc44)
/* The beach cutscene the cheat menu forces (PS2: FORCEBEACHCUT). */
// GLOBAL: BIONICLE 0x6006a8
int FORCEBEACHCUT = -1;
extern GUIMaker *theGuiMaker;
extern CreatureData CData;
extern float CALCPOW_0_1f;
extern float CALCPOW_0_2f;
extern NAMEID BossCDataNameList[37];
extern float DAT_00605970;
/* A debug switch of the front end's: draw the scenes' bounds once (PS2: DrawSceneBounds?). */
extern int DAT_0064dc40;
extern TargetManager *TheTargetManager;
extern CHARACTERATTRIB DAT_0063a7c0[13];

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

/* The shop cameras alive (CShopRoom::CamerasCreated counts the shop's own). */
// GLOBAL: BIONICLE 0x64dc74
static int ShopCamCount;

// GLOBAL: BIONICLE 0x64dc78
TOACFG *CShopRoom::Toa;

/* How far apart the shop's three shelves are, for the camera's target. */
// GLOBAL: BIONICLE 0x600870
static float SHOPROWSPACING = 1.5f;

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

    Slot->BufferPntr.intaddr = (Slot->BufferStart.intaddr + 63) & ~(bh_uintptr_t)0x3f;
    // STRING: BIONICLE 0x5ca930
    sprintf(Path, "%s\\MapRoom.gsc", ((leveldata_s *)DAT_006509e8)->Path);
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
    if (Parent->MainHub != 0 && Game.LevelTime < 1.0f && AboutToPlayACutScene != 0 && DAT_006517c0 != NULL) {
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

// FUNCTION: BIONICLE 0x42fb40
void MapRoomStuff::BGLoadCallback(DOWNLOADINFO *Info) {
    MapRoomStuff *Map;

    Map = &TheFrontEnd->MapRoom;
    Map->LoadTempStuff(Map->Parent->MemSlots);
    Map->GotTempStuff = 1;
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
            NuSpecialFind(((leveldata_s *)DAT_006509e8)->Scene, &NewDoors[i][j], Name, 0);
            if (NuSpecialExistsFn(&NewDoors[i][j]) != 0) {
                NuSpecialSetVisibility(&NewDoors[i][j], 0);
                BaseDoorDrawMtx[i][j] = *(VuMtx *)NuSpecialGetDrawMtx(&NewDoors[i][j]);
            }
            // STRING: BIONICLE 0x5ca9c8
            sprintf(Name, "%s_portal_%d", Game.LevelsAvailable->LevelSet[i + 2].Name, j + 1);
            NuSpecialFind(((leveldata_s *)DAT_006509e8)->Scene, &LevelVortex[i][j], Name, 0);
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
        GenSplineFind(((leveldata_s *)DAT_006509e8)->Scene, "MapCutTriggerZone", &Spline);
        ZoneCutTriggerSpline = GenerateBioSpline(&Spline, 0, 1, 0, 2.5f, Buffer, BufferEnd);
        for (i = 0; i < 8; i++) {
            // STRING: BIONICLE 0x5ca9a4
            sprintf(Name, "AmpCutTrigger%s", Game.LevelsAvailable->LevelSet[i + 2].Name);
            GenSplineFind(((leveldata_s *)DAT_006509e8)->Scene, Name, &Spline);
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
        GenSplineFind(((leveldata_s *)DAT_006509e8)->Scene, "NoZone", &Spline);
        NoZoneSelectSpline = GenerateBioSpline(&Spline, 0, 1, 0, 2.5f, Buffer, BufferEnd);
        // STRING: BIONICLE 0x5ca96c
        GenSplineFind(((leveldata_s *)DAT_006509e8)->Scene, "TriggerBigBad", &Spline);
        BigBadTrigger = GenerateBioSpline(&Spline, 0, 1, 0, 2.5f, Buffer, BufferEnd);
        for (i = 0; i < 8; i++) {
            // STRING: BIONICLE 0x5ca964
            sprintf(Name, "%sEnter", Game.LevelsAvailable->LevelSet[i + 2].Name);
            GenSplineFind(((leveldata_s *)DAT_006509e8)->Scene, Name, &Spline);
            ZoneSelectSpline[i] = GenerateBioSpline(&Spline, 0, 1, 0, 2.5f, Buffer, BufferEnd);
            for (j = 0; j < 4; j++) {
                // STRING: BIONICLE 0x5ca958
                sprintf(Name, "%s%dEnter", Game.LevelsAvailable->LevelSet[i + 2].Name, j + 1);
                GenSplineFind(((leveldata_s *)DAT_006509e8)->Scene, Name, &Spline);
                LevelSelectSpline[i][j] = GenerateBioSpline(&Spline, 0, 1, 0, 2.5f, Buffer, BufferEnd);
                LevelSelectPuzzles[i][j] = DAT_006517c0->FindPuzzleByAccessId(Game.LevelsAvailable->LevelSet[i + 2].Indx + j);
            }
        }
        // STRING: BIONICLE 0x5ca948
        GenSplineFind(((leveldata_s *)DAT_006509e8)->Scene, "ZoneWindowOn", &Spline);
        ZoneWindowOn = GenerateBioSpline(&Spline, 0, 1, 0, 0.2f, Buffer, BufferEnd);
        for (i = 0; i < 6; i++) {
            // STRING: BIONICLE 0x5ca940
            sprintf(Name, "Zone%i", i + 1);
            GenSplineFind(((leveldata_s *)DAT_006509e8)->Scene, Name, &Spline);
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

#define LEVINDX(z) (Game.LevelsAvailable->LevelSet[(z) + 2].Indx)
#define COMPID(i) (Game.LevelsAvailable->CompletionId[i])
#define CUTINPROGRESS() CinematicInProgress(theCutSceneManager)

/* The map room's per-frame work: which zone and level the player stands in (their splines),
 * the unlock cutscenes, the vortex jump to a level, the info windows, and the doors' and
 * vortexes' draw matrices. */
// FUNCTION: BIONICLE 0x4305f0
void MapRoomStuff::Process(gamepad_s *GamePad) {
    int Facing;
    int Cut;
    int j;
    int i;
    int k;
    int Id;
    int Unlocked;
    int Flag;
    int IsFacingZoneMid;
    PUZZLE *Puzzle;
    GUIWindow *Win;
    VuMtx Cur;
    VuMtx Draw;
    float Dot;

    Facing = 0;
    if (Active == 0) {
        return;
    }
    if (GotTempStuff == 0 && TheDownloadManager->BGLoading() == 0) {
        DOWNLOADINFO Info;

        Info.BGAction = 8;
        Info.BGParamA = 0;
        Info.BGParamB = 0;
        Info.Func = BGLoadCallback;
        TheDownloadManager->BGPostRequest(1, &Info);
    }
    if (DAT_0064dc40 != 0 && DonorScene != NULL && (DAT_0064dc40 & 1) != 0) {
        ((void (*)(NUGSCN *))NuEmptyFolded)(DonorScene);
    }
    Cut = 0;
    MapRoomInfoOn = 0;
    if (LevelSelected == 0) {
        for (i = 0; i < 8; i++) {
            if (InsideSpline(ZoneSelectSpline[i], &DAT_00652cbc->GetPos()) != 0) {
                ChosenZone = i;
                break;
            }
        }
        if (ChosenZone != -1 && InsideSpline(NoZoneSelectSpline, &DAT_00652cbc->GetPos()) != 0) {
            ChosenZone = -1;
        }
        ChosenLevelIndx = -1;
        if (CUTINPROGRESS()) {
            DAT_0064dc4c++;
        } else {
            if (ZoneCutTriggerSpline != NULL && InsideSpline(ZoneCutTriggerSpline, &DAT_00652cbc->GetPos()) != 0) {
                for (i = 0; i < 8; i++) {
                    if (TheProfile.PlayedZoneUnlockCutscene[i] == 0 && TheProfile.GetLevelUnlocked(COMPID(LEVINDX(i))) != 0) {
                        TheProfile.PlayedZoneUnlockCutscene[i] = 1;
                        theCutSceneManager->Play((CUTSCENE *)ZoneUnlockCuts[i], 0, 1, 0, 0, 0, "Hub_head_key_unlock", -1, 0, 0);
                        break;
                    }
                }
            }
        }
        Cut = CUTINPROGRESS();
        for (i = 0; i < 8; i++) {
            if (LevelCutTriggerSpline[i] != NULL && InsideSpline(LevelCutTriggerSpline[i], &DAT_00652cbc->GetPos()) != 0) {
                ChosenZone = i;
                if (Cut == 0) {
                    for (j = 0; j < 4; j++) {
                        if (LevelUnlockCuts[i][j] != NULL && TheProfile.PlayedLevelUnlockCutscene[i][j] == 0 && TheProfile.GetLevelUnlocked(COMPID(LEVINDX(i)) + j) != 0) {
                            TheProfile.PlayedLevelUnlockCutscene[i][j] = 1;
                            theCutSceneManager->Play((CUTSCENE *)LevelUnlockCuts[i][j], 0, 1, 0, 0, 0, "Hub_head_key_unlock", -1, 0, 0);
                            Cut = 1;
                            break;
                        }
                    }
                }
            }
            for (j = 0; j < 4; j++) {
                if (InsideSpline(LevelSelectSpline[i][j], &DAT_00652cbc->GetPos()) != 0) {
                    VuVec Dir;

                    Id = LEVINDX(i) + j;
                    ChosenLevelIndx = Id;
                    ChosenZone = i;
                    Id = COMPID(Id);
                    Unlocked = TheProfile.GetLevelUnlocked(Id);
                    if ((Unlocked != 0 && LevelSelectPuzzles[i][j] == 0) || TheProfile.LevelsCompleted[Id] != 0 ||
                        (LevelSelectPuzzles[i][j] != NULL && TheProfile.GetLevelUnlocked(Id) != 0 && DAT_006517c0->IsPuzzleCompleted(LevelSelectPuzzles[i][j]) != 0)) {
                        if (NewDoors == NULL || NuSpecialExistsFn(&NewDoors[ChosenZone][j]) == 0) {
                            Facing = -1;
                        } else {
                            NuVecSub((NUVEC *)&Dir, NuSpecialGetPos(&NewDoors[ChosenZone][j]), (NUVEC *)&DAT_00652cbc->GetPos());
                            Dir.y = 0.0f;
                            NuVecNorm((NUVEC *)&Dir, (NUVEC *)&Dir);
                            Dir.w = 1.0f;
                            if (0.85f < Dir.x * DAT_00652cbc->TerrMtx().m[2][0] + (Dir.y * DAT_00652cbc->TerrMtx().m[2][1] + Dir.z * DAT_00652cbc->TerrMtx().m[2][2])) {
                                Facing = 1;
                            }
                        }
                        DAT_00652cbc->BlockFireTimer = DAT_00605970;
#if BH_LEVLOG
                        if (GamePad->MenuActivate && Facing == 0) {
                            bh_levlog("portal shot ignored: in level slot %d %s's select spline, not facing its door (%.2f, needs above 0.85)%s",
                                      ChosenLevelIndx, bh_levlog_name(ChosenLevelIndx),
                                      Dir.x * DAT_00652cbc->TerrMtx().m[2][0] + (Dir.y * DAT_00652cbc->TerrMtx().m[2][1] + Dir.z * DAT_00652cbc->TerrMtx().m[2][2]),
                                      NewLevelSelectWindowB != NULL && NewLevelSelectWindowB->active ? ", the shoot icon still on screen" : "");
                        }
#endif
                        if (GamePad->MenuActivate && Facing != 0) {
                            if (NewDoors == NULL || NuSpecialExistsFn(&NewDoors[ChosenZone][j]) == 0 || DAT_00652cbc->CurrentCharacterSlot >= 6) {
#if BH_LEVLOG
                                bh_levlog("level slot %d %s selected without a vortex jump (%s): the Fadeout_Vortex window, then ChangeLevel",
                                          ChosenLevelIndx, bh_levlog_name(ChosenLevelIndx), Facing < 0 ? "no door" : "a Piraka (CurrentCharacterSlot 6 or more)");
#endif
                                // STRING: BIONICLE 0x5caaa8
                                Win = theGuiMaker->FindWindow("Fadeout_Vortex", 1);
                                vortexChosen = ChosenLevelIndx;
                                if (Win != NULL) {
                                    if (!Win->active) {
                                        theGuiMaker->ActivateWindow("Fadeout_Vortex", 1);
                                    }
                                } else {
                                    TheFrontEnd->ChangingLevel = 1;
                                    if (vortexChosen > -1) {
                                        ChangeLevel(vortexChosen, 0);
                                    } else {
                                        ChangeLevel("FrontEnd_Hub", 2);
                                    }
                                }
                            } else {
                                vortexChosen = ChosenLevelIndx;
                                VuVec Target;

                                NUVEC *tp = NuSpecialGetPos(&NewDoors[ChosenZone][j]);
                                Target.z = tp->z;
                                Target.y = tp->y;
                                Target.x = tp->x;
                                Target.w = 0.0f;
                                DAT_00652cbc->VortexJump(&Target);
                            }
                        }
                    }
#if BH_LEVLOG
                    else if (GamePad->MenuActivate) {
                        bh_levlog("portal shot ignored: in level slot %d %s's select spline, the level not open (locked, or its puzzle not done)",
                                  ChosenLevelIndx, bh_levlog_name(ChosenLevelIndx));
                    }
#endif
                    break;
                }
            }
        }
#if BH_LEVLOG
        /* the caption and the shoot icon outlast the spline and the facing for a moment (the icon's window: Timeout 0.4) */
        if (GamePad->MenuActivate && ChosenLevelIndx == -1 &&
            ((NewLevelSelectWindowA != NULL && NewLevelSelectWindowA->active) || (NewLevelSelectWindowB != NULL && NewLevelSelectWindowB->active))) {
            bh_levlog("portal shot ignored: in no level's select spline, the level's caption (NewLevelInfo %d) or shoot icon (NewLevelPressX %d) still on screen",
                      NewLevelSelectWindowA != NULL ? (int)NewLevelSelectWindowA->active : 0, NewLevelSelectWindowB != NULL ? (int)NewLevelSelectWindowB->active : 0);
        }
#endif
    }
    if (ChosenZone != -1 && (ChosenZone < 6 || ChosenLevelIndx != -1) && TitleWindow != NULL && TitleWindow->active) {
        TitleWindow->Activate(0);
    }
    if (TitleWindow == NULL || !TitleWindow->active) {
        if (ChosenZone == -1 || ChosenLevelIndx != -1 || ChosenZone >= 6) {
            if (NewZoneSelectWindow->active) {
                NewZoneSelectWindow->Activate(0);
                if (ZoneInfoWindow->active) {
                    ZoneInfoWindow->Activate(0);
                }
            }
        } else if (TheProfile.GetLevelUnlocked(COMPID(LEVINDX(ChosenZone))) == 0 && !NewLevelSelectWindowC->active) {
            NewLevelSelectWindowC->Activate(1);
        }
        if (LevelInfoWindowSpec != NULL && LevelInfoWindowBonus != NULL && LevelInfoWindow != NULL) {
            i = ChosenLevelIndx;
            if (Game.LevelsAvailable->BonusStage[i] != 0) {
                LevelInfoWindowBonus->Activate(!NewZoneSelectWindow->active && i != -1 && TheProfile.LevelsCompleted[COMPID(i)] != 0 ? 1 : 0);
            } else {
                Id = COMPID(i);
                if (Id > 0 && Id <= 0x18 && Id % 4 == 0) {
                    LevelInfoWindowSpec->Activate(!NewZoneSelectWindow->active && i != -1 && TheProfile.LevelsCompleted[Id] != 0 ? 1 : 0);
                } else if (Game.LevelsAvailable->LevelSetSlot[i] == 8) {
                    LevelInfoWindowSpec->Activate(!NewZoneSelectWindow->active && i != -1 && TheProfile.LevelsCompleted[Id] != 0 ? 1 : 0);
                } else {
                    LevelInfoWindow->Activate(!NewZoneSelectWindow->active && i != -1 && TheProfile.LevelsCompleted[Id] != 0 ? 1 : 0);
                }
            }
        }
        if (ChosenLevelIndx == -1) {
            if (LevelInfoWindowSpec != NULL && LevelInfoWindowSpec->active) {
                LevelInfoWindowSpec->Activate(0);
            }
        }
        if (ChosenLevelIndx == -1) {
            if (LevelInfoWindowBonus != NULL && LevelInfoWindowBonus->active && LevelInfoWindowBonus->age > 0.15f) {
                LevelInfoWindowBonus->Activate(0);
            }
        }
        if (ChosenLevelIndx == -1) {
            if (NewLevelSelectWindowA->active) {
                NewLevelSelectWindowA->Activate(0);
            }
        } else {
            if (!NewLevelSelectWindowA->active && !NewZoneSelectWindow->active) {
                NewLevelSelectWindowA->Activate(1);
            }
            if (LevelSelected == 0) {
                Id = COMPID(ChosenLevelIndx);
                if (TheProfile.GetLevelUnlocked(Id) != 0) {
                    i = ChosenLevelIndx;
                    j = LEVINDX(ChosenZone);
                    k = i - j;
                    if ((TheProfile.GetLevelUnlocked(Id) != 0 || TheProfile.LevelsCompleted[Id] != 0 ||
                         LevelSelectPuzzles[ChosenZone][k] == NULL || DAT_006517c0->IsPuzzleCompleted(LevelSelectPuzzles[ChosenZone][k]) != 0) &&
                        !NewLevelSelectWindowB->active && Facing != 0) {
                        NewLevelSelectWindowB->Activate(1);
                    }
                } else if (!NewLevelSelectWindowC->active) {
                    NewLevelSelectWindowC->Activate(1);
                }
            }
        }
        IsFacingZoneMid = 0;
        if (ZoneWindowOn != NULL) {
            BIOSPLINE **zd = &ZoneDirections[ChosenZone];
            if (ChosenZone > -1 && ChosenZone < 6 && InsideSpline(ZoneWindowOn, &DAT_00652cbc->GetPos()) != 0 && *zd != NULL &&
                DAT_00652cbc->GetPos().y > -12.0f) {
                VuVec ZoneDir;
                VuVec Dir;

                ZoneDir = *(*zd)->Points;
                Dir = ZoneDir - DAT_00652cbc->GetPos();
                NuVecNorm((NUVEC *)&Dir, (NUVEC *)&Dir);
                Dir.w = 1.0f;
                Dot = (DAT_00652cbc->TerrMtx().m[2][0] * Dir.x + DAT_00652cbc->TerrMtx().m[2][2] * Dir.z) + DAT_00652cbc->TerrMtx().m[2][1] * Dir.y;
                if (Dot > 0.65f) {
                    IsFacingZoneMid = 1;
                }
                if (!NewZoneSelectWindow->active && !NewLevelSelectWindowA->active && !NewLevelSelectWindowB->active) {
                    NewZoneSelectWindow->Activate(1);
                }
                if (IsFacingZoneMid != 0 && Cut == 0 && ZoneInfoWindow != NULL && !NewLevelSelectWindowA->active && !NewLevelSelectWindowB->active &&
                    !NewLevelSelectWindowC->active) {
                    ZoneInfoWindow->Activate(1);
                } else if (ZoneInfoWindow != NULL) {
                    ZoneInfoWindow->Activate(0);
                }
            } else {
                if (ZoneInfoWindow != NULL && ZoneInfoWindow->active) {
                    ZoneInfoWindow->Activate(0);
                }
                if (NewZoneSelectWindow != NULL) {
                    if (NewZoneSelectWindow->active) {
                        NewZoneSelectWindow->Activate(0);
                    }
                }
            }
        }
    }
    if ((ZoneInfoWindow != NULL && ZoneInfoWindow->active) || (LevelInfoWindowSpec != NULL && LevelInfoWindowSpec->active) ||
        (LevelInfoWindowBonus != NULL && LevelInfoWindowBonus->active) || (LevelInfoWindow != NULL && LevelInfoWindow->active)) {
        MapRoomInfoOn = 1;
    }
    if (LevelSelected != 0) {
        TheFrontEnd->ChangingLevel = 1;
        if (ChosenLevelIndx > -1) {
            ChangeLevel(ChosenLevelIndx, 0);
        } else {
            ChangeLevel(vortexChosen, 0);
        }
    }
    for (i = 0; i < 8; i++) {
        for (j = 0; j < 4; j++) {
            if (NuSpecialExistsFn(&LevelVortex[i][j]) != 0) {
                Unlocked = TheProfile.GetLevelUnlocked(COMPID(LEVINDX(i)) + j);
                NuSpecialSetVisibility(&LevelVortex[i][j], Unlocked != 0);
                Id = COMPID(LEVINDX(i)) + j;
                if (TheProfile.LevelsCompleted[Id] != 0) {
                    NuSpecialSetDrawMtx(&LevelVortex[i][j], NuSpecialGetMtx(&LevelVortex[i][j]));
                } else {
                    if (TheProfile.GetLevelUnlocked(Id) == 0) {
                        NuSpecialSetDrawMtx(&LevelVortex[i][j], (NUMTX *)&BaseVortexDrawMtx[i][j]);
                    }
                }
            }
            if (NuSpecialExistsFn(&NewDoors[i][j]) != 0) {
                Id = COMPID(LEVINDX(i));
                if (TheProfile.LevelsCompleted[j + Id] != 0) {
                    NuSpecialSetDrawMtx(&NewDoors[i][j], NuSpecialGetMtx(&NewDoors[i][j]));
                } else if (TheProfile.GetLevelUnlocked(Id + j) == 0) {
                    NuSpecialSetDrawMtx(&NewDoors[i][j], (NUMTX *)&BaseDoorDrawMtx[i][j]);
                } else if (DAT_0064dc58 != 0 || (LevelSelectPuzzles[i][j] != NULL && DAT_006517c0->IsPuzzleCompleted(LevelSelectPuzzles[i][j]) != 0)) {
                    VuMtx *cm = (VuMtx *)NuSpecialGetMtx(&NewDoors[i][j]);
                    VuMtx *dm = (VuMtx *)NuSpecialGetDrawMtx(&NewDoors[i][j]);
                    Cur = *cm;
                    Draw = *dm;
                    NewSeekHalfLife((VuVec *)&Draw.m[0][0], (VuVec *)&Cur.m[0][0], CALCPOW_0_2f);
                    NewSeekHalfLife((VuVec *)&Draw.m[1][0], (VuVec *)&Cur.m[1][0], CALCPOW_0_2f);
                    NewSeekHalfLife((VuVec *)&Draw.m[2][0], (VuVec *)&Cur.m[2][0], CALCPOW_0_2f);
                    TidyMtx(&Draw);
                    NuSpecialSetDrawMtx(&NewDoors[i][j], (NUMTX *)&Draw);
                }
            }
        }
    }
    if (DAT_0064dc54 != 0) {
        for (i = 0; i < 8; i++) {
            for (j = 0; j < 4; j++) {
                if (NuSpecialExistsFn(&LevelVortex[i][j]) != 0) {
                    NuSpecialSetVisibility(&LevelVortex[i][j], 0);
                }
            }
        }
    }
    if (DAT_0064dc50 != 0) {
        for (i = 0; i < 8; i++) {
            for (j = 0; j < 4; j++) {
                if (NuSpecialExistsFn(&LevelVortex[i][j]) != 0) {
                    NuSpecialSetVisibility(&LevelVortex[i][j], 1);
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
            rtlApplySetScale(DAT_006517c0->rtl, &RtlLights, (NUVEC *)&CreatMtx.m[3][0], NULL, -1, 1.0f);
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

    Slot->BufferPntr.intaddr = (Slot->BufferPntr.intaddr + 63) & ~(bh_uintptr_t)0x3f;
    // STRING: BIONICLE 0x5cab70
    sprintf(Path, "%s\\viewAI.gsc", ((leveldata_s *)DAT_006509e8)->Path);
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
        int j;

        for (j = 0; j < CutScenes[0]->cutscene->locators->nlocators; j++) {
            if (j < 12 || j < 24) {
                RotCanLoc[j] = CutScenes[0]->cutscene->locators->locators + j;
            }
        }
    }
    if (CutScenes[1] != NULL) {
        int j;

        for (j = 0; j < 3; j++) {
            SelLoc[j] = &CutScenes[1]->cutscene->locators->locators[j];
        }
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
        CData = Game.CreatureColourRemaps[BaseType * 6 + i];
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
        Game.In3DMenu = 2;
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
                    /* The original stores Field14b4 before State1444, reloading the player pointer for
                     * each store (0x432352-0x432364). */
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

    Slot->BufferPntr.intaddr = (Slot->BufferPntr.intaddr + 63) & ~(bh_uintptr_t)0x3f;
    // STRING: BIONICLE 0x5cab94
    sprintf(Name, "%s\\%s.gsc", ((leveldata_s *)DAT_006509e8)->Path, FileName);
    DonorScene = NuGScnRead(&Slot->BufferPntr, Slot->BufferEnd, Name);
    memset(Button, 0, Width * Height * sizeof(NUHSPECIAL));
    for (j = 0, Count = 0; j < Height; j++) {
        for (i = 0; i < Width; i++, Count++) {
            ButtonScale[Count] = 1.0f;
        }
    }
    if (DonorScene != NULL) {
        Count = 0;
        for (j = 0; j < Height; j++) {
            for (i = 0; i < Width; i++, Count++) {
                sprintf(Name, "%s%d", Base, Count);
                NuSpecialFind(DonorScene, &Button[Count], Name, 0);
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
    CurrentScreenStart.intaddr = (Slot->BufferPntr.intaddr + 15) & ~(bh_uintptr_t)0xf;
    Slot->BufferPntr = Slot->BufferEnd;
    CurrentScreenEnd = Slot->BufferEnd;
    CurrentScreenPntr = CurrentScreenStart;
    LoadingStage = 0;
    BaseLoaded = 1;
}

static __inline void CloseInfoWindows(ButtonWall *Wall) {
    if (Wall->SubInfoWindow != NULL && Wall->SubInfoWindow->active) {
        Wall->SubInfoWindow->ActivateWithoutAnim(0);
    }
    if (Wall->MainInfoWindow != NULL && Wall->MainInfoWindow->active) {
        Wall->MainInfoWindow->ActivateWithoutAnim(0);
    }
}

// FUNCTION: BIONICLE 0x432c00
int UnlockRoomStuff::Exit() {
    Active = 0;
    CloseInfoWindows(&MaskWall);
    CloseInfoWindows(&CharWall);
    CloseInfoWindows(&AchievementsWall);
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
        if ((Zone->Exit != NULL && Zone->Inside != 0 && InsideSpline(Zone->Exit, FPSPLAYER_TERRPOS(DAT_00652cbc)) == 0) || InsideSpline(Zone->Enter, FPSPLAYER_TERRPOS(DAT_00652cbc)) != 0) {
            int In;

            if (Zone->Inside == 0 && Zone->OnEnter != NULL) {
                In = Zone->OnEnter();
                if (In != 0) {
                    In = 1;
                }
            } else {
                In = 1;
            }
            Zone->Inside = In;
            if (In != 0) {
                InsideZone = 1;
            }
        } else {
            Zone->Inside = Zone->Inside != 0 && Zone->OnExit != NULL && Zone->OnExit() == 0;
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
        Zone->Inside = Zone->Inside != 0 && Zone->OnExit != NULL && Zone->OnExit() == 0;
    }
}

// FUNCTION: BIONICLE 0x432e00
void FrontEnd::InitZones(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    SPLINEHOLDER Spline;
    FrontEndZoneSpline *Zone;

    NumZones = 0;
    for (Zone = FrontEndSplines; Zone->SplineEnterName != NULL; Zone++) {
        Zone->Inside = 0;
        Zone->Enter = NULL;
        Zone->Exit = NULL;
        GenSplineFind(((leveldata_s *)DAT_006509e8)->Scene, Zone->SplineEnterName, &Spline);
        Zone->Enter = GenerateBioSpline(&Spline, 0, 1, 0, 1.0f, Buffer, BufferEnd);
        GenSplineFind(((leveldata_s *)DAT_006509e8)->Scene, Zone->SplineExitName, &Spline);
        Zone->Exit = GenerateBioSpline(&Spline, 0, 1, 0, 1.0f, Buffer, BufferEnd);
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
        if (TheProfile.LevelsCompleted[(i + 1) * 4] != 0 || Game.GenFlags[0x93] != 0) {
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
        if (TheProfile.GetLocked(1, 0, i) == 0 || Game.GenFlags[0x93] != 0) {
            // STRING: BIONICLE 0x5cac14
            sprintf(Name, "VisorakOn%i", i + 1);
            SetAIMessage(AIMESSAGES, Name, 1.0f, m_AITurnOnMsg[1][i]);
        }
    }
    for (i = 0; i < 6; i++) {
        if (TheProfile.GetLocked(1, 1, i) == 0 || Game.GenFlags[0x93] != 0) {
            // STRING: BIONICLE 0x5cac08
            sprintf(Name, "BohrokOn%i", i + 1);
            SetAIMessage(AIMESSAGES, Name, 1.0f, m_AITurnOnMsg[3][i]);
        }
    }
    for (i = 0; i < 6; i++) {
        if (TheProfile.GetLocked(1, 2, i) == 0 || Game.GenFlags[0x93] != 0) {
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

// FUNCTION: BIONICLE 0x4334c0
int CShopRoom::GetHintTextCost() {
    float mult;

    if (curRow > 1) {
        return 0;
    }
    mult = 1.0f;
    if (TheProfile.GoodieLocks[1][0] != 0) {
        mult = 0.5f;
    }
    if (curRow == 0) {
        if ((Confirm->active && Confirm->animdir < 0.0f) || (UpgradeConfirm->active && UpgradeConfirm->animdir < 0.0f)) {
            return ConfirmPrice;
        }
        if (TheProfile.GoodieLocks[0][PendingSelection[0]] != 0) {
            if (!((Confirm->active && Confirm->animdir < 0.0f) || (UpgradeConfirm->active && UpgradeConfirm->animdir < 0.0f))) {
                goto zero;
            }
        }
        ConfirmPrice = (int)((float)BoxText[PendingSelection[0]].Lego * mult);
        return ConfirmPrice;
    }
    if (curRow == 1) {
        if ((Confirm->active && Confirm->animdir < 0.0f) || (UpgradeConfirm->active && UpgradeConfirm->animdir < 0.0f)) {
            return ConfirmPrice;
        }
        if (TheProfile.GoodieLocks[1][PendingSelection[1]] == 0) {
            ConfirmPrice = (int)((float)CheatText[PendingSelection[1]].Lego * mult);
            return ConfirmPrice;
        }
    }
zero:
    return 0;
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
int FindCutLocator(char *Name, instNUGCUTSCENE *icut) {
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
        Price = GetAttribPrice(UpgradeAttrib);
        break;
    }
    if (Half != 0) {
        Price = (int)((float)Price * 0.5f);
    }
    bool ok = TheProfile.TotalLegoCollected - TheProfile.TotalLegoSpent >= Price;
    return ok;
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
int CShopRoom::UpdateShopContext() {
    if (ShopHelp->animdir >= 0.0f) {
        if ((DebtUpgrade != NULL && DebtUpgrade->active) || (BHintWindow != NULL && BHintWindow->active) || (Unlocked != NULL && Unlocked->active)) {
            HintStateContext = 10;
        } else if (ConfirmValue != 0) {
            HintStateContext = 9;
        } else {
            HintStateContext = ShopState;
        }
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
void CShopRoom::ProcessShelfMove(gamepad_s *GamePad) {
    instNUGCUTSCENE *Cut;
    int Cur;
    int Target;
    int Count;
    float Diff;
    float AbsDiff;
    int Row;

    if (TopShelfCut->is_playing || MidShelfCut->is_playing || BotShelfCut->is_playing) {
        // STRING: BIONICLE 0x5cac78
        PlaySfx("Shop_Conv", (NUVEC *)&TheFrontEnd->ForceCameraMtx.m[3][0]);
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
                if (NuSpecialFind(((leveldata_s *)DAT_006509e8)->Scene, &Special, Obj->Name, 0) != 0) {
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
    Game.LevelWon = 1;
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
                DAT_00652cbc->Weapon[toa]->InitWeapon(CHARATTRIB_WEAPON_AT(ChAttrib, newLevel));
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
        SetAIMessage(AIMESSAGES, "BuyMe", 2.0f, NULL);
        return;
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

/* The background load of a beach cutscene: the three Piraka it needs (their AI messages say which). */
// FUNCTION: BIONICLE 0x434b00
void PlayGRoomStuff::BgLoadCutScene(DOWNLOADINFO *Info) {
    int Id;
    char Name[64];
    int PirA;
    int PirB;
    int PirC;
    CutSceneInfo *Csi;
    char *File;

    Id = (int)Info->BGParamA;
    if (Id != 0) {
        File = ConvertIdToName(PirCutList, Id);
        TheFrontEnd->MemSlots[0].BufferPntr = TheFrontEnd->MemSlots[0].BufferStart;
        PircsInfo.OverrideBuff = &TheFrontEnd->MemSlots[0].BufferPntr;
        PircsInfo.OverrideBuffEnd = TheFrontEnd->MemSlots[0].BufferEnd;
        PircsInfo.file = File;
        PircsInfo.rate = 30.0f;
        PirCutInfo.cutSceneInfo.head = NULL;
        PirCutInfo.cutSceneInfo.tail = NULL;
        PirCutInfo.cutSceneInfo.m_count = 0;
        Csi = &PircsInfo;
        Csi->next = NULL;
        Csi->prev = PirCutInfo.cutSceneInfo.tail;
        if (PirCutInfo.cutSceneInfo.tail != NULL) {
            PirCutInfo.cutSceneInfo.tail->next = Csi;
        }
        PirCutInfo.cutSceneInfo.tail = Csi;
        if (PirCutInfo.cutSceneInfo.head == NULL) {
            PirCutInfo.cutSceneInfo.head = Csi;
        }
        PirCutInfo.cutSceneInfo.m_count++;
        // STRING: BIONICLE 0x5cad10
        sprintf(Name, "Thok_lod");
        DAT_00648c64 = 1;
        // STRING: BIONICLE 0x5cad00
        PirA = (int)GetAIMessage(AIMESSAGES, "PirakaNeededA", NULL);
        // STRING: BIONICLE 0x5cacf0
        PirB = (int)GetAIMessage(AIMESSAGES, "PirakaNeededB", NULL);
        // STRING: BIONICLE 0x5cace0
        PirC = (int)GetAIMessage(AIMESSAGES, "PirakaNeededC", NULL);
        PircsInfo.search[0] = ConvertIdToName(PirCreList, 1);
        PircsInfo.replace[0] = ConvertIdToName(PirAIList, PirA);
        PircsInfo.search[1] = ConvertIdToName(PirCreList, 2);
        PircsInfo.replace[1] = ConvertIdToName(PirAIList, PirB);
        PircsInfo.search[2] = ConvertIdToName(PirCreList, 3);
        PircsInfo.replace[2] = ConvertIdToName(PirAIList, PirC);
        PircsInfo.lastminutefixup = 0;
        PircsInfo.Loaded = 0;
        theCutSceneManager->LoadCutScenes(&PirCutInfo, 0, NULL);
        theCutSceneManager->CheckProxies();
        instPirCs = PircsInfo.GetLevelCutSceneInst((MemoryBuffer &)PirCutInfo.Mem);
        DAT_00648c64 = 0;
    }
    CutSceneLoadingId = Id;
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

/* The field of view of the rooms' pip cameras. */
// GLOBAL: BIONICLE 0x6006d4
static float PIPCAMFOV = 0.5f;

// FUNCTION: BIONICLE 0x435650
void ButtonWall::Init(char *MainWindowName, char *SubWindowName, int _Width, int _Height, int _Indx, float _CamDist, NUHSPECIAL *_CentreObj, CONTEXTMOVEDATA *ContextArea, int BackupAngY, VARIPTR *Buffer, VARIPTR *BufferEnd) {
    int i;
    int j;
    int k;
    NUCAMERA *NuCam;

    Width = _Width;
    Height = _Height;
    Indx = _Indx;
    CamDist = _CamDist;
    // STRING: BIONICLE 0x5cad24
    NuStrCpy(SubInfoText[0], "Line 1");
    // STRING: BIONICLE 0x5cad1c
    NuStrCpy(SubInfoText[1], "Line 2");
    CurrentScreenMtl = NULL;
    MainInfoWindow = theGuiMaker->FindWindow(MainWindowName, 1);
    SubInfoWindow = theGuiMaker->FindWindow(SubWindowName, 1);
    ButtonScale = (float *)((Buffer->intaddr + 3) & ~(bh_uintptr_t)3);
    Buffer->intaddr = (Buffer->intaddr + 3) & ~(bh_uintptr_t)3;
    Buffer->intaddr += Height * Width * 4;
    Button = (NUHSPECIAL *)((Buffer->intaddr + 3) & ~(bh_uintptr_t)3);
    Buffer->intaddr = (Buffer->intaddr + 3) & ~(bh_uintptr_t)3;
    Buffer->intaddr += Height * Width * (int)sizeof(NUHSPECIAL);
    for (j = 0, k = 0; j < Height; j++) {
        for (i = 0; i < Width; i++, k++) {
            ButtonScale[k] = 1.0f;
        }
    }
    memset(Button, 0, Height * Width * (int)sizeof(NUHSPECIAL));
    if (NuSpecialExistsFn(_CentreObj) != 0) {
        Centre = *(VuMtx *)NuSpecialGetMtx(_CentreObj);
        if (ContextArea != NULL && CTX(ContextArea)->InterestSpline != NULL && CTX(ContextArea)->InterestSpline->NumPoints >= _Indx) {
            *(VuVec *)&((TARGETHOLDER *)CTX(ContextArea)->TargetHolder)[_Indx].Mtx0.m[3][0] = *(VuVec *)&Centre.m[3][0];
            CTX(ContextArea)->InterestSpline->Points[_Indx] = *(VuVec *)&Centre.m[3][0];
        }
    } else {
        if (ContextArea != NULL && CTX(ContextArea)->InterestSpline != NULL && CTX(ContextArea)->InterestSpline->NumPoints >= _Indx) {
            NuMtxSetRotationY((NUMTX *)&Centre, BackupAngY);
            *(VuVec *)&Centre.m[3][0] = CTX(ContextArea)->InterestSpline->Points[_Indx];
            Centre.m[3][3] = 1.0f;
        } else {
            Centre.m[0][0] = ((float *)&numtx_identity)[0];
            Centre.m[0][1] = ((float *)&numtx_identity)[1];
            Centre.m[0][2] = ((float *)&numtx_identity)[2];
            Centre.m[0][3] = ((float *)&numtx_identity)[3];
            Centre.m[1][0] = ((float *)&numtx_identity)[4];
            Centre.m[1][1] = ((float *)&numtx_identity)[5];
            Centre.m[1][2] = ((float *)&numtx_identity)[6];
            Centre.m[1][3] = ((float *)&numtx_identity)[7];
            Centre.m[2][0] = ((float *)&numtx_identity)[8];
            Centre.m[2][1] = ((float *)&numtx_identity)[9];
            Centre.m[2][2] = ((float *)&numtx_identity)[10];
            Centre.m[2][3] = ((float *)&numtx_identity)[11];
            Centre.m[3][0] = ((float *)&numtx_identity)[12];
            Centre.m[3][1] = ((float *)&numtx_identity)[13];
            Centre.m[3][2] = ((float *)&numtx_identity)[14];
            Centre.m[3][3] = ((float *)&numtx_identity)[15];
        }
    }
    InitTargetHolder();
    NuCam = NuCameraCreate();
    if (NuCam != NULL) {
        NuCam->scale.x = 1.0f;
        NuCam->aspect = 0.75f;
        NuCam->farclip = 3000.0f;
        NuCam->nearclip = 0.3f;
        NuCam->fov = PIPCAMFOV;
    }
    ViewPort.centre_x = 0.5f;
    ViewPort.centre_y = 0.5f;
    ViewPort.x = 5.0f;
    ViewPort.y = 2.0f;
    ViewPort.width = 170.0f;
    ViewPort.height = 58.0f;
    ViewPort.zmin = 8388607.0f;
    ViewPort.zmax = 0.0f;
    ViewPort.clipmin_x = 0.01f;
    ViewPort.clipmin_y = 0.01f;
    ViewPort.clipmax_x = 0.99f;
    ViewPort.clipmax_y = 0.99f;
    Cam = new (1) BaseCamera(NuCam, &ViewPort);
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
    Game.IgnoreDiffRemap = 1;
    if (Room->ContextArea != NULL) {
        Room->ContextArea->DisableTargets = 0;
    }
    DAT_00652cbc->ProhibitFire = 1;
    return 1;
}

// FUNCTION: BIONICLE 0x4353a0
static int BohrokOnExit() {
    TheFrontEnd->CreatureRoom[0].Active = 0;
    Game.IgnoreDiffRemap = 0;
    DAT_00652cbc->ProhibitFire = 0;
    return 1;
}

// FUNCTION: BIONICLE 0x4353d0
static int VisorakOnEnter() {
    CreatureRoomStuff *Room;

    Room = &TheFrontEnd->CreatureRoom[1];
    Room->Active = 1;
    Game.IgnoreDiffRemap = 1;
    if (Room->ContextArea != NULL) {
        Room->ContextArea->DisableTargets = 0;
    }
    DAT_00652cbc->ProhibitFire = 1;
    return 1;
}

// FUNCTION: BIONICLE 0x435410
static int VisorakOnExit() {
    TheFrontEnd->CreatureRoom[1].Active = 0;
    Game.IgnoreDiffRemap = 0;
    DAT_00652cbc->ProhibitFire = 0;
    return 1;
}

// FUNCTION: BIONICLE 0x435440
static int VahkiOnEnter() {
    CreatureRoomStuff *Room;

    Room = &TheFrontEnd->CreatureRoom[2];
    Room->Active = 1;
    Game.IgnoreDiffRemap = 1;
    if (Room->ContextArea != NULL) {
        Room->ContextArea->DisableTargets = 0;
    }
    DAT_00652cbc->ProhibitFire = 1;
    return 1;
}

// FUNCTION: BIONICLE 0x435480
static int VahkiOnExit() {
    TheFrontEnd->CreatureRoom[2].Active = 0;
    Game.IgnoreDiffRemap = 0;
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
            Game.In3DMenu = 2;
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
                if (DAT_00652cbc->InsideContext == 2 &&
                    (GamePad->MenuCancel || (ContextArea->ForcedInterestPoint == 0 && GamePad->MenuActivate))) {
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
#ifdef __clang__
    /* The fire target and its creature by member in the port builds; cl reads them at its offsets (the
     * TargetInfo's Creature bit and DamageFnDataParent, the creature's Set, position and RadiusOffset.y). */
    Creature *Creat;
    int i;
    TargetInfo *Target;
#else
    char *Creat;
    int i;
    char *Target;
#endif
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
        ((void (*)(NUGSCN *))NuEmptyFolded)(((leveldata_s *)DAT_006509e8)->Scene);
        ((void (*)(void *))NuEmptyFolded)(TheEffectsManager->GeneralScene);
        DAT_0064dc40 = 0;
    }
    if (DAT_00652cbc != NULL && DAT_00652cbc->InFrontEnd == 0) {
        DAT_00652cbc->InFrontEnd = 1;
    }
    for (i = 0;; i++) {
        if (i >= 4) {
            if (TheFrontEnd->RoomDescWin != NULL && TheFrontEnd->RoomDescWin->active) {
                TheFrontEnd->RoomDescWin->Activate(0);
            }
            break;
        }
        if (InsideSpline(BonusAreaLock[i], FPSPLAYER_TERRPOS(DAT_00652cbc)) != 0) {
            if (i == 0) {
                if (!TheFrontEnd->UnlockedTrophy) {
                    sprintf(TheFrontEnd->RoomDescStr, "UNLOCKROOM_DESC");
                    if (TheFrontEnd->RoomDescWin != NULL && !TheFrontEnd->RoomDescWin->active) {
                        TheFrontEnd->RoomDescWin->Activate(1);
                    }
                    if (LockedWindow != NULL && !LockedWindow->active) {
                        LockedWindow->Activate(1);
                    }
                    break;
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
                    break;
                }
            } else if ((i == 2 || i == 3) && !TheFrontEnd->UnlockedCreature) {
                sprintf(TheFrontEnd->RoomDescStr, " ");
                if (TheFrontEnd->RoomDescWin != NULL && !TheFrontEnd->RoomDescWin->active) {
                    TheFrontEnd->RoomDescWin->Activate(1);
                }
                if (LockedWindow != NULL && !LockedWindow->active) {
                    LockedWindow->Activate(1);
                }
                break;
            }
        }
    }
    if (InsideSpline(ChangeArea, FPSPLAYER_TERRPOS(DAT_00652cbc)) != 0) {
        DAT_00652cbc->BlockFireTimer = DAT_00605970;
        if (MainHub != 0) {
            MapRoom.ChosenLevelIndx = FindLevelByName("PirakaBeach");
        } else {
            MapRoom.ChosenLevelIndx = FindLevelByName("FrontEnd_Hub");
        }
        if (MapRoom.NewLevelSelectWindowA != NULL && !MapRoom.NewLevelSelectWindowA->active) {
            MapRoom.NewLevelSelectWindowA->Activate(1);
        }
        if (GamePad->MenuActivate) {
            MapRoom.LevelSelected = 1;
        }
        if (MapRoom.LevelSelected != 0) {
            TheFrontEnd->ChangingLevel = 1;
            ChangeLevel(MapRoom.ChosenLevelIndx, 3);
        } else if (MapRoom.NewLevelSelectWindowB != NULL && !MapRoom.NewLevelSelectWindowB->active) {
            MapRoom.NewLevelSelectWindowB->Activate(1);
        }
    } else if (MapRoom.Active == 0 && MapRoom.NewLevelSelectWindowA != NULL && MapRoom.NewLevelSelectWindowA->active) {
        MapRoom.NewLevelSelectWindowA->Activate(0);
    }
#ifdef __clang__
    Target = (TargetInfo *)DAT_00652cbc->FireTargetId;
    if (Target != NULL) {
        if (Target->Creature) {
            Creat = (Creature *)Target->DamageFnDataParent;
            SelCreatSet = Creat->Set;
#else
    Target = (char *)DAT_00652cbc->FireTargetId;
    if (Target != NULL) {
        if ((Target[0x24] & 8) != 0) {
            Creat = *(char **)(Target + 0x40);
            SelCreatSet = *(int *)(Creat + 0x430);
#endif
            // The original keeps the window in ebx across Func_405800 (0x43978d-0x4397b2), so it is read once.
            GUIWindow *win = CreatNameWin;
            if (win != NULL) {
                if (!win->active && !TheFrontEnd->ShopRoom.bActive && theCutSceneManager != NULL && theCutSceneManager->Func_405800() == 0) {
                    win->Activate(1);
                }
#ifdef __clang__
                Loc.y = CREATURE_TERRPOS(Creat)->y + Creat->TerrRadiusOffsetY;
                Loc.x = CREATURE_TERRPOS(Creat)->x;
                Loc.z = CREATURE_TERRPOS(Creat)->z;
                Loc.w = CREATURE_TERRPOS(Creat)->w;
#else
                Loc.y = *(float *)(Creat + 0x6d4) + *(float *)(Creat + 0x734);
                Loc.x = *(float *)(Creat + 0x6d0);
                Loc.z = *(float *)(Creat + 0x6d8);
                Loc.w = *(float *)(Creat + 0x6dc);
#endif
                TheTargetManager->GenerateTargetScreenCoordsFromLoc(&Loc, &DAT_00652cbc->UseCamMtx, &X, &Y);
                CreatNameWin->SetCurrentPos(X, Y);
            }
        }
    } else {
        SelCreatSet = -1;
        if (CreatNameWin != NULL && CreatNameWin->active) {
            CreatNameWin->Activate(0);
        }
    }
    if (CreatNameWin != NULL && CreatNameWin->active && theCutSceneManager != NULL) {
        if (CinematicInProgress(theCutSceneManager)) {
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
    Slot->BufferStart.intaddr = (Buffer->intaddr + 15) & ~(bh_uintptr_t)0xf;
    Buffer->intaddr = Size + ((Buffer->intaddr + 15) & ~(bh_uintptr_t)0xf);
    Slot->BufferEnd.intaddr = (Buffer->intaddr + 15) & ~(bh_uintptr_t)0xf;
    Slot->BufferPntr = Slot->BufferStart;
}

// FUNCTION: BIONICLE 0x432f50
void FrontEnd::InitSlots(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    MemSlots = (FENDMEMSLOT *)((Buffer->intaddr + 15) & ~(bh_uintptr_t)0xf);
    Buffer->intaddr = ((Buffer->intaddr + 15) & ~(bh_uintptr_t)0xf) + 0x3c;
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
        Game.In3DMenu = 2;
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
int LastCursorX;

// GLOBAL: BIONICLE 0x64d43c
int LastCursorY;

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
    float OffZ;
    float OffY;
    float fX;
    int i;
    int Locked;
    int k;

    if (Active == 0) {
        if (LoadingStage != 0) {
            return;
        }
        switch (Indx) {
        case 2:
            DumpCurrentModel();
            break;
        case 1:
            DumpCurrentScreen();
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
    if (0 == LoadingStage) {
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
                RequestBgLoadFile = TheFrontEnd->UnlockableCharData[CursorY * Width + CursorX].ImagePath;
            }
            if (TheDownloadManager->BGLoading() == 0 && BgReqMade == 0 && BgLoadFile != RequestBgLoadFile && RemoveStuff() != 0) {
                BgReqMade = 1;
                Info.Func = BGLoadModelCallback;
                Info.BGAction = 8;
                Info.BGParamA = 0;
                Info.BGParamB = 0;
                TheDownloadManager->BGPostRequest(1, &Info);
            }
        }
    }
    if (DAT_0064dc40 != 0 && DonorScene != NULL) {
        ((void (*)(NUGSCN *))NuEmptyFolded)(DonorScene);
        ((void (*)(NUGSCN *))NuEmptyFolded)(DonorScene);
    }
    if (DAT_006517c0 != NULL) {
        rtlApplySetScale(DAT_006517c0->rtl, &RtlLights, (NUVEC *)&Centre.m[3][0], NULL, -1, 1.0f);
    }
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
            if (GameDebug.Enabled != 0 && GamePad->MenuCheat) {
                TheProfile.SetLocked(Indx - 1, CursorY, CursorX, !TheProfile.GetLocked(Indx - 1, CursorY, CursorX));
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
    int j;
    j = 0;
    k = 0;
    if (j < Height) {
        do {
            i = 0;
            while (i < Width) {
                NewSeekHalfLife(&ButtonScale[k], 1.0f, CALCPOW_0_1f);
                i++;
                k++;
            }
            j++;
        } while (j < Height);
    }
    OffX = 0.0f;
    OffY = 0.0f;
    OffZ = 0.0f;
    if (Current != 0) {
        if (Indx == 3) {
            OffY = 0.75f;
            OffX = 0.0f;
        } else if (Indx == 1) {
            OffY = 0.35f;
            OffX = 0.5f;
        } else if (Indx == 2) {
            OffY = 0.8f;
            OffX = 0.0f;
        }
        if (MenuDepth >= 1) {
            ButtonScale[CursorY * Width + CursorX] = WALLSELECTEDSCALE;
            TheFrontEnd->ForceCamera = 1;
            NuMtxCopy((NUMTX *)&TheFrontEnd->ForceCameraMtx, (NUMTX *)&Centre);
            TheFrontEnd->ForceCameraMtx.m[3][0] += OffX;
            TheFrontEnd->ForceCameraMtx.m[3][1] += OffY;
            TheFrontEnd->ForceCameraMtx.m[3][2] += OffZ;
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
    if (Current != 0 && MenuDepth == 1 && SubInfoWindow != NULL && !SubInfoWindow->active) {
        SubInfoWindow->Activate(1);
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
            NuStrCpy(SubInfoText[0], TheFrontEnd->UnlockableAchieveData[Width * CursorY + CursorX].Name);
        } else {
            // STRING: BIONICLE 0x5cad50
            NuStrCpy(SubInfoText[0], "LOCKED");
        }
        // STRING: BIONICLE 0x5cad40
        sprintf(SubInfoText[1], "Acievement %d", CursorY * Width + 1 + CursorX);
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
            for (i = 0; i < 50; i++) {
                if (!(Width * CursorY + CursorX == Game.LevelsAvailable->UnlockBonusId[i] ||
                      Width * CursorY + CursorX == Game.LevelsAvailable->UnlockCharId[i])) {
                    continue;
                }
                j = i;
                break;
            }
            if (Indx == 2 && j > -1) {
                NuStrCpy(SubInfoText[1], Game.LevelsAvailable->LevelName[j]);
            } else {
                NuStrCpy(SubInfoText[1], " ");
            }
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
    int i;
    int j;
    int k;

    NuMtxCopy((NUMTX *)&Mtx, &numtx_identity);
    if (DAT_006517c0 != NULL) {
        DAT_006517c0->SetLights(&RtlLights.cols[0], &RtlLights.dirs[0], &RtlLights.cols[1], &RtlLights.dirs[1], &RtlLights.cols[2], &RtlLights.dirs[2], (NUVEC *)&RtlLights.amb, &RtlLights.specular_dir, RtlLights.specular_intensity);
    }
    for (j = 0, k = 0; j < Height; j++) {
        for (i = 0; i < Width; i++, k++) {
            if (NuSpecialExistsFn(&Button[k]) != 0) {
                Mtx = *(VuMtx *)NuSpecialGetDrawMtx(&Button[k]);
                *(VuVec *)&Mtx.m[0][0] *= ButtonScale[k];
                *(VuVec *)&Mtx.m[1][0] *= ButtonScale[k];
                *(VuVec *)&Mtx.m[2][0] *= ButtonScale[k];
                Mtx.m[0][3] = 0.0f;
                Mtx.m[1][3] = 0.0f;
                Mtx.m[2][3] = 0.0f;
                if (Indx == 3) {
                    NuSpecialDrawAt(&LockedButton[TheProfile.AchievmentsUnlocked[j * 7 + i]], (NUMTX *)&Mtx);
                } else if (TheProfile.GetLocked(Indx - 1, j, i) != 0) {
                    NuSpecialDrawAt(&LockedButton[0], (NUMTX *)&Mtx);
                } else {
                    NuSpecialDrawAt(&Button[k], (NUMTX *)&Mtx);
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x436f60
void FrontEnd::ExitLevel(leveldata_s *Lev, int Completed) {
    ShopRoom.ExitLevel();
}

/* A vector scaled by a float, the scalar first (the player's code at 0x444d60 calls it). */
// FUNCTION: BIONICLE 0x439a10
VuVec operator*(float s, VuVec &v) {
    return v * s;
}

// FUNCTION: BIONICLE 0x4374b0
void FrontEnd::ProcessEvenWhenPaused(gamepad_s *GamePad, NUPAD **Pad) {
    int i;

    SetSfxBit_On(TheDownloadManager->Toy.JumpSfxId[2]);
    SetSfxBit_On(MapRoom.PortalOpenSfx);
    SetSfxBit_On(ShopRoom.CompleteSFX);
    SetSfxBit_On(ShopRoom.UpgradeSFX);
    SetSfxBit_On(ShopRoom.NonBuySFX);
    SetSfxBit_On(ShopRoom.BuyCheatSFX);
    SetSfxBit_On(ShopRoom.BuyHintSFX);
    SetSfxBit_On(ShopRoom.ConveyorSFX);
    if (theSoundManager != NULL) {
        if (Game.QuitFlag3c8 != 0 || Game.DemoPan != 0) {
            theSoundManager->SetMusicOverride(TitleMusic);
        } else if (MapRoom.Active != 0 && MapRoom.ChosenZone >= 0 && MapRoom.ChosenZone < 6) {
            theSoundManager->SetMusicOverride(ZoneMusic[MapRoom.ChosenZone]);
        } else {
            theSoundManager->SetMusicOverride(-1);
        }
        if (MapRoom.Active == 0 && MapRoom.GotTempStuff != 0) {
            NuGScnRemoveEmpty(&MapRoom.DonorScene);
            MapRoom.GotTempStuff = 0;
        }
        if (MainHub != 0) {
            BossRoom.Cleanup();
            UnlockRoom.Cleanup();
            for (i = 0; i < 3; i++) {
                if (CreatureRoom[i].Active == 0 && CreatureRoom[i].LoadingStage == 0) {
                    CreatureRoom[i].RemoveStuff();
                }
            }
        }
    }
}

/* A PS2 method of the game system that returns 0 on the PC, folded into NuZeroFolded. */
#define GameFoldedZero() (((int(__fastcall *)(GameSystem *))NuZeroFolded)(&Game))

// FUNCTION: BIONICLE 0x438930
void FrontEnd::Render(int Flags) {
    if (Flags & 0x80) {
        if (UnlockRoom.Active != 0 && UnlockRoom.MenuIndx == 2 && TheProfile.BlockingMenuInProgress() == 0 && Game.Field3c0 == 0 && GameFoldedZero() == 0) {
            UnlockRoom.CharWall.RenderPipWindow();
        }
        ShopRoom.RenderPipWindow();
    } else {
        MapRoom.Render();
        if (MainHub != 0) {
            BossRoom.Render();
            if (UnlockRoom.BaseLoaded != 0) {
                UnlockRoom.MaskWall.Render();
                UnlockRoom.CharWall.Render();
                UnlockRoom.AchievementsWall.Render();
            }
            ShopRoom.Render();
        }
    }
}

// FUNCTION: BIONICLE 0x433e60
void CShopRoom::Render() {
    NUANIMTIME atime;
    int n;
    int Row;
    NUHSPECIAL *Sold;
    NUHSPECIAL *RowIcon;
    NUHSPECIAL *Masks;
    int *LocId;
    int Count;
    instNUGCUTSCENE *Cut;
    NUHSPECIAL *Mask;
    NUHSPECIAL *Draw;
    NUGCUTLOCATOR *Loc;

    Row = 0;
    Sold = NULL;
    int Sel;
    int selection;
    VuMtx Mtx;
    do {
        switch (Row) {
        default:
            return;
        case 1:
            Masks = NULL;
            RowIcon = &CheatIcon;
            Cut = MidShelfCut;
            selection = CurSelection[1];
            Count = NumItems[1];
            LocId = &MidLoc[0];
            break;
        case 2:
            RowIcon = NULL;
            Masks = &MaskIcon[0];
            Cut = BotShelfCut;
            selection = CurSelection[2];
            Count = NumItems[2];
            LocId = &BotLoc[0];
            break;
        case 0:
            RowIcon = &HintIcon;
            Cut = TopShelfCut;
            Masks = NULL;
            selection = CurSelection[0];
            Count = NumItems[0];
            LocId = &TopLoc[0];
            break;
        }
        n = Cut->cutscene->locators->nlocators;
        Sel = selection - 3;
        if (n > 0) {
            do {
                if (0 > Sel) {
                    Sel += Count;
                }
                if (Sel >= Count) {
                    Sel = Sel - Count;
                }
                Loc = &Cut->cutscene->locators->locators[*LocId];
                if (NULL != Loc && Loc->anim != NULL) {
                    if (Row < 2 && TheProfile.GoodieLocks[Row][Sel] == 0) {
                        Sold = &SoldIcon;
                    }
                    NuAnimData2CalcTime(Loc->anim, Cut->cframe, &atime);
                    NuGCutLocatorCalcMtx(Loc, Cut->cframe, (NUMTX *)&Mtx, &atime);
                    Mtx.m[3][1] += 0.9f;
                    NuMtxPreRotateY((NUMTX *)&Mtx, 0x8110);
                    if (NULL != Masks) {
                        Mask = &Masks[Sel];
                        if (NuSpecialExistsFn(Mask) != 0) {
                            NuSpecialDrawAt(Mask, (NUMTX *)&Mtx);
                        }
                    } else {
                        if (NuSpecialExistsFn(RowIcon) != 0) {
                            NuSpecialDrawAt(RowIcon, (NUMTX *)&Mtx);
                        }
                    }
                    if (Sold != NULL) {
                        Mtx.m[3][2] += 0.25f;
                        NuSpecialDrawAt(Sold, (NUMTX *)&Mtx);
                        Sold = NULL;
                    }
                }
                LocId++;
                Sel++;
                n--;
            } while (n != 0);
        }
        Row++;
    } while (Row < 3);
}

/* The VuMtx product at 0x42f750 (the PS2's inline multiply; the original's linker folded this
 * file's copy into the one in effectsmgr's range, so the calls resolve there): a in ecx, b in
 * eax and the destination on the stack, which the compiler only does for a static with an
 * in-file caller. */
// FUNCTION: BIONICLE 0x42f750
static void EffectsMtxMul(VuMtx *out, VuMtx *A, VuMtx *B) {
    VuMtx R;
    R.m[0][3] = 0.0f;
    R.m[1][3] = 0.0f;
    {float x = A->m[0][0] * B->m[0][0]; float y = A->m[0][2] * B->m[2][0]; R.m[0][0] = (x + y) + B->m[1][0] * A->m[0][1];}
    {float x = A->m[0][2] * B->m[2][1]; float y = B->m[1][1] * A->m[0][1]; float z = B->m[0][1] * A->m[0][0]; R.m[0][1] = x + y + z;}
    {float x = B->m[2][2] * A->m[0][2]; float y = B->m[1][2] * A->m[0][1]; float z = A->m[0][0] * B->m[0][2]; R.m[0][2] = x + y + z;}
    {float x = A->m[1][2] * B->m[2][0]; float y = A->m[1][0] * B->m[0][0]; float z = A->m[1][1] * B->m[1][0]; R.m[1][0] = x + y + z;}
    {float x = A->m[1][2] * B->m[2][1]; float y = A->m[1][1] * B->m[1][1]; float z = A->m[1][0] * B->m[0][1]; R.m[1][1] = x + y + z;}
    {float x = A->m[1][1] * B->m[1][2]; float y = A->m[1][0] * B->m[0][2]; float z = A->m[1][2] * B->m[2][2]; R.m[1][2] = x + y + z;}
    {float x = A->m[2][2] * B->m[2][0]; float y = A->m[2][0] * B->m[0][0]; R.m[2][0] = (x + y) + B->m[1][0] * A->m[2][1];}
    {float x = A->m[2][2] * B->m[2][1]; float y = A->m[2][0] * B->m[0][1]; float z = B->m[1][1] * A->m[2][1]; R.m[2][1] = x + y + z;}
    {float x = B->m[1][2] * A->m[2][1]; float y = A->m[2][0] * B->m[0][2]; R.m[2][2] = (x + y) + A->m[2][2] * B->m[2][2];}
    {float x = A->m[3][1] * B->m[1][0]; float y = A->m[3][2] * B->m[2][0]; float z = A->m[3][0] * B->m[0][0]; R.m[3][0] = x + y + z + B->m[3][0];}
    {float x = A->m[3][1] * B->m[1][1]; float y = A->m[3][0] * B->m[0][1]; float z = A->m[3][2] * B->m[2][1]; R.m[3][1] = x + y + z + B->m[3][1];}
    {float x = A->m[3][0] * B->m[0][2]; float y = B->m[2][2] * A->m[3][2]; float z = B->m[1][2] * A->m[3][1]; R.m[3][2] = x + y + z + B->m[3][2];}
    R.m[2][3] = 0.0f;
    R.m[3][3] = 1.0f;
    NuMtxCopy((NUMTX *)out, (NUMTX *)&R);
}

extern float ShopToaHeightPad;

// FUNCTION: BIONICLE 0x4382f0
void CShopRoom::RenderPipWindow() {
    VuMtx Mtx;
    VuMtx HeadMtx;
    VuMtx WeaponMtx;
    int Toa;
    CHARINST *Head;
    CHARINST *Weapon;
    CHARINST *Body;
    float Drop;

    if (!UpgradeWindow->active || UpgradeWindow->animdir != 0.0f) {
        return;
    }
    if (theGuiMaker->FindWindow("PauseMenuFrontEnd", 1) != NULL && theGuiMaker->FindWindow("PauseMenuFrontEnd", 1)->active) {
        return;
    }
    if (TheProfile.BlockingMenuInProgress() != 0 || Game.Field3c0 != 0 || GameFoldedZero() != 0) {
        return;
    }
    NuRndrClear(0x200, 0, 1.0f);
    Body = ToaBody;
    Toa = PendingSelection[2];
    Head = TheDownloadManager->Face.CharInst[Toa];
    Drop = Body->terr_sy * Body->terr_r + ShopToaHeightPad;
    Weapon = ToaWeapon;
    NuMtxCopy((NUMTX *)&Mtx, &numtx_identity);
    Mtx.m[3][1] -= Drop;
    NuSpecialForceMtl(TheDownloadManager->Toy.BodyMtl[Toa]);
    charbaseRenderInst(Body, (NUMTX *)&Mtx, NULL, NULL, 0);
    NuSpecialForceMtl(NULL);
    if (PendingSelection[2] == 2 || PendingSelection[2] == 4 || (PendingSelection[2] == 0 && TheProfile.GetToaWeaponLevel(PendingSelection[2]) == 1) || (PendingSelection[2] == 0 && TheProfile.GetToaWeaponLevel(0) == 0) || (PendingSelection[2] == 1 && TheProfile.GetToaWeaponLevel(1) == 0) || (PendingSelection[2] == 5 && TheProfile.GetToaWeaponLevel(5) == 2)) {
        Body->layer_on_mask = 3;
    } else {
        Body->layer_on_mask = 1;
    }
    if (Head != NULL) {
        EffectsMtxMul(&HeadMtx, &TheDownloadManager->Toy.HeadPositionMtx[0], &Mtx);
        charbaseRenderInst(Head, (NUMTX *)&HeadMtx, NULL, NULL, 0);
    }
    if (Weapon != NULL) {
        EffectsMtxMul(&WeaponMtx, &TheDownloadManager->Toy.WeaponPositionMtx[0], &Mtx);
        charbaseRenderInst(Weapon, (NUMTX *)&WeaponMtx, NULL, NULL, 0);
    }
}

static __forceinline void ShopMtxCopyInl(NUMTX *dst, NUMTX *src) {
    dst->_00 = src->_00;
    dst->_01 = src->_01;
    dst->_02 = src->_02;
    dst->_03 = src->_03;
    dst->_10 = src->_10;
    dst->_11 = src->_11;
    dst->_12 = src->_12;
    dst->_13 = src->_13;
    dst->_20 = src->_20;
    dst->_21 = src->_21;
    dst->_22 = src->_22;
    dst->_23 = src->_23;
    dst->_30 = src->_30;
    dst->_31 = src->_31;
    dst->_32 = src->_32;
    dst->_33 = src->_33;
}

// FUNCTION: BIONICLE 0x4375f0
void CShopRoom::Initialise(int SoftReset, FrontEnd *_Parent) {
    char locname[256];
    NUCAMERA *NuCam;
    int *LocPtr;
    int i;
    VuVec temp0;

    if (SoftReset == 0) {
        Parent = _Parent;
        ContextArea = DAT_006517c0->FindContextMovementByName("ShopRoom");
        // STRING: BIONICLE 0x5cb0cc
        TopShelfCut = theCutSceneManager->FindCutSceneInst("topShelf");
        // STRING: BIONICLE 0x5cb0c0
        MidShelfCut = theCutSceneManager->FindCutSceneInst("middleShelf");
        // STRING: BIONICLE 0x5cb0b4
        BotShelfCut = theCutSceneManager->FindCutSceneInst("bottomShelf");
        int *fx = FixItVal;
        fx[0] = 0;
        fx[1] = 0;
        fx[2] = 0;
        NonBuySFX = GetSfxId("PB_negative");
        BuyCheatSFX = GetSfxId("Shop_Buy_Cheat");
        // STRING: BIONICLE 0x5cb094
        BuyHintSFX = GetSfxId("Shop_Buy_Hint");
        ConveyorSFX = GetSfxId("Shop_Conv");
        UpgradeSFX = GetSfxId("Shop_Upgrade_Toa");
        CompleteSFX = GetSfxId("medal");
        if (TopShelfCut != NULL) {
            TopShelfCut->rate = TopShelfCut->rate * 1.5f;
            i = 0;
            if (TopShelfCut->cutscene->locators->nlocators > 0) {
                LocPtr = &TopLoc[0];
                do {
                    // STRING: BIONICLE 0x5cb084
                    sprintf(locname, "puzzleTrigger%d", i + 1);
                    *LocPtr = FindCutLocator(locname, TopShelfCut);
                    LocPtr++;
                    i++;
                } while (i < TopShelfCut->cutscene->locators->nlocators);
            }
        }
        if (MidShelfCut != NULL) {
            MidShelfCut->rate = MidShelfCut->rate * 1.5f;
            i = 0;
            if (MidShelfCut->cutscene->locators->nlocators > 0) {
                LocPtr = &MidLoc[0];
                do {
                    sprintf(locname, "puzzleTrigger%d", i + 11);
                    *LocPtr = FindCutLocator(locname, MidShelfCut);
                    LocPtr++;
                    i++;
                } while (i < MidShelfCut->cutscene->locators->nlocators);
            }
        }
        if (BotShelfCut != NULL) {
            BotShelfCut->rate = BotShelfCut->rate * 1.5f;
            i = 0;
            if (BotShelfCut->cutscene->locators->nlocators > 0) {
                LocPtr = &BotLoc[0];
                do {
                    sprintf(locname, "puzzleTrigger%d", i + 21);
                    *LocPtr = FindCutLocator(locname, BotShelfCut);
                    LocPtr++;
                    i++;
                } while (i < BotShelfCut->cutscene->locators->nlocators);
            }
        }
        // STRING: BIONICLE 0x5cb078
        HintWindow = theGuiMaker->FindWindow("HintSelect", 1);
        // STRING: BIONICLE 0x5cb06c
        BHintWindow = theGuiMaker->FindWindow("BoughtHints", 1);
        // STRING: BIONICLE 0x5cb05c
        UpgradeWindow = theGuiMaker->FindWindow("UpgradeDuncan", 1);
        // STRING: BIONICLE 0x5cb050
        Confirm = theGuiMaker->FindWindow("ConfirmBuy", 1);
        // STRING: BIONICLE 0x5cb044
        Debt = theGuiMaker->FindWindow("RedZamor", 1);
        // STRING: BIONICLE 0x5cb034
        Tint = theGuiMaker->FindWindow("ShopFadeWindow", 1);
        // STRING: BIONICLE 0x5cb028
        ShelfName = theGuiMaker->FindWindow("ShelfName", 1);
        // STRING: BIONICLE 0x5cb014
        LegoCount = theGuiMaker->FindWindow("frontendzamor_bar", 1);
        // STRING: BIONICLE 0x5cb004
        EnterShop = theGuiMaker->FindWindow("ShopRoomTitle", 1);
        // STRING: BIONICLE 0x5caff8
        ShopHelp = theGuiMaker->FindWindow("ShopHelp", 1);
        // STRING: BIONICLE 0x5cafe0
        UpgradeConfirmHealth = theGuiMaker->FindWindow("ConfirmHealthUpgrade", 1);
        // STRING: BIONICLE 0x5cafc8
        UpgradeConfirmAbility = theGuiMaker->FindWindow("ConfirmAbilityUpgrade", 1);
        // STRING: BIONICLE 0x5cafb0
        UpgradeConfirmWeapon = theGuiMaker->FindWindow("ConfirmWeaponUpgrade", 1);
        // STRING: BIONICLE 0x5caf9c
        UpgradeConfirm = theGuiMaker->FindWindow("ConfirmBuyUpgrade", 1);
        // STRING: BIONICLE 0x5caf8c
        Unlocked = theGuiMaker->FindWindow("ShopUnlockBonus", 1);
        HintWindow->Activate(0);
        BHintWindow->Activate(0);
        UpgradeWindow->Activate(0);
        InitTargetHolder();
        ShopMtxCopyInl((NUMTX *)&Centre, &numtx_identity);
        Centre.m[3][0] = 0.3f;
        Centre.m[3][1] = 13.6f;
        Centre.m[3][2] = -39.4f;
        Centre.m[3][3] = 1.0f;
        ShopMtxCopyInl((NUMTX *)&ShopMtx, &numtx_identity);
        NuMtxPreRotateY((NUMTX *)&ShopMtx, 0x8110);
        float *sp = ShopMtx.m[3];
        sp[0] = 1.0f;
        sp[1] = 13.0f;
        sp[2] = -24.0f;
        sp[3] = 1.0f;
        CurSelection[2] = 3;
        PendingSelection[2] = 3;
        CurSelection[0] = 0;
        PendingSelection[0] = 0;
        CurSelection[1] = 0;
        PendingSelection[1] = 0;
        // STRING: BIONICLE 0x5caf80
        NuSpecialFind(((leveldata_s *)DAT_006509e8)->Scene, &HintIcon, "notepad1", 0);
        // STRING: BIONICLE 0x5caf74
        NuSpecialFind(((leveldata_s *)DAT_006509e8)->Scene, &CheatIcon, "spinner1", 0);
        // STRING: BIONICLE 0x5caf68
        NuSpecialFind(((leveldata_s *)DAT_006509e8)->Scene, &SoldIcon, "question1", 0);
        // STRING: BIONICLE 0x5caf60
        NuSpecialFind(((leveldata_s *)DAT_006509e8)->Scene, &ClipFrame, "FRAME", 0);
        // STRING: BIONICLE 0x5caf58
        NuSpecialFind(((leveldata_s *)DAT_006509e8)->Scene, &MaskIcon[0], "redmask", 0);
        // STRING: BIONICLE 0x5caf4c
        NuSpecialFind(((leveldata_s *)DAT_006509e8)->Scene, &MaskIcon[1], "bluemask", 0);
        // STRING: BIONICLE 0x5caf40
        NuSpecialFind(((leveldata_s *)DAT_006509e8)->Scene, &MaskIcon[2], "greenmask", 0);
        // STRING: BIONICLE 0x5caf34
        NuSpecialFind(((leveldata_s *)DAT_006509e8)->Scene, &MaskIcon[3], "whitemask", 0);
        // STRING: BIONICLE 0x5caf28
        NuSpecialFind(((leveldata_s *)DAT_006509e8)->Scene, &MaskIcon[4], "brownmask", 0);
        // STRING: BIONICLE 0x5caf1c
        NuSpecialFind(((leveldata_s *)DAT_006509e8)->Scene, &MaskIcon[5], "blackmask", 0);
        NuCam = NuCameraCreate();
        if (NuCam != NULL) {
            CamerasCreated++;
            ShopCamCount++;
            NuCam->scale.x = 1.0f;
            NuCam->aspect = 0.75f;
            NuCam->farclip = 3000.0f;
            NuCam->nearclip = 0.3f;
            NuCam->fov = PIPCAMFOV;
        }
        ViewPort.zmax = 0.0f;
        ViewPort.centre_x = 0.5f;
        ViewPort.centre_y = 0.5f;
        ViewPort.x = 5.0f;
        ViewPort.y = 2.0f;
        ViewPort.width = 170.0f;
        ViewPort.height = 58.0f;
        ViewPort.zmin = 8388607.0f;
        ViewPort.clipmin_x = 0.01f;
        ViewPort.clipmin_y = 0.01f;
        ViewPort.clipmax_x = 0.99f;
        ViewPort.clipmax_y = 0.99f;
        Cam = new (1) BaseCamera(NuCam, &ViewPort);
    }
    bUnlockChecked = 0;
    TheFrontEnd->UnlockedCreature = TheProfile.SavedPuzzle[0][1];
    TheFrontEnd->UnlockedPiraka = TheProfile.SavedPuzzle[0][2];
    TheFrontEnd->UnlockedTrophy = TheProfile.SavedPuzzle[0][0];
}

// FUNCTION: BIONICLE 0x438520
void CShopRoom::ProcessUpgrades(gamepad_s *GamePad) {
    int Old;
    char Attrib;
    int Tries;
    int Dir;

    if (!bActive) {
        return;
    }
    if (ConfirmValue == 2) {
        Buy(true);
        Tint->Activate(0);
        return;
    }
    if (!UpgradeWindow->active) {
        UpgradeWindow->Activate(1);
    }
    if (GamePad->MenuCancel) {
        ChangeState(4);
        UpgradeWindow->Activate(0);
        if (ToaWeapon != NULL) {
            charbaseFreeInst(ToaWeapon);
            ToaWeapon = NULL;
        }
        return;
    }
    if (GamePad->MenuActivate) {
        Attrib = UpgradeAttrib;
        if (GetToaLevel(Attrib) >= 10) {
            return;
        }
        if (Attrib < 0) {
            return;
        }
        if (Attrib >= 3) {
            return;
        }
        ConfirmValue = 1;
        return;
    }
    Old = UpgradeAttrib;
    Tries = 0;
    Dir = 0;
    if (GamePad->MenuDown) {
        Attrib = UpgradeAttrib;
        if (Attrib < 2) {
            if (Attrib != -1) {
                UpgradeAttrib = Attrib + 1;
            }
            goto DownDir;
        } else if (Attrib == -1) {
        DownDir:
            Dir = 1;
        }
        while ((GetToaLevel(UpgradeAttrib) == 10 || UpgradeAttrib == -1) && Tries < 6) {
            UpgradeAttrib += Dir;
            Tries++;
            if (UpgradeAttrib > 2) {
                Dir = 0;
                Tries = 6;
            }
        }
    }
    if (GamePad->MenuUp) {
        Attrib = UpgradeAttrib;
        Tries = 0;
        if (Attrib > 0) {
            UpgradeAttrib = Attrib - 1;
            goto UpDir;
        } else if (Attrib == -1) {
        UpDir:
            Dir = -1;
        }
        while ((GetToaLevel(UpgradeAttrib) == 10 || UpgradeAttrib == -1) && Tries < 6) {
            Tries++;
            UpgradeAttrib += Dir;
            if (UpgradeAttrib < 0) {
                Dir = 1;
                Tries = 6;
            }
        }
    }
    if (Tries > 5) {
        UpgradeAttrib = Old;
    } else if (Dir != 0) {
        PlaySfx("SFX_MENUMOVE", NULL);
    }
    if (GamePad->MenuRightNoDB) {
        TurnStage = 2;
    } else {
        TurnStage = GamePad->MenuLeftNoDB ? -2 : 0;
    }
}

// FUNCTION: BIONICLE 0x4389e0
void CShopRoom::Process(gamepad_s *GamePad) {
    int confirmVal;
    int i;
    float d;
    VuVec *Min;
    VuVec *Max;

    if (FixTimer != 0.0f && ProcessTimer(FixTimer) != 0) {
        CTX(ContextArea)->ForcedExit = 0;
        CTX(ContextArea)->Active = 0;
        FixTimer = 0.0f;
    }
    if (!bActive) {
        if (ToaBody != NULL) {
            charbaseFreeInst(ToaBody);
        }
        ToaBody = NULL;
        if (ToaWeapon != NULL) {
            charbaseFreeInst(ToaWeapon);
        }
        ToaWeapon = NULL;
        return;
    }
    TheDownloadManager->Toy.ResetIdleTimer();
    DAT_00652cbc->BlockFireTimer = DAT_00605970;
    if (ShopState != 6 && ShopState != 1) {
        ProcessShelfMove(GamePad);
        LegoCount->Activate(1);
        DAT_00652cbc->InhibitCharacterChange = 2;
        Game.In3DMenu = 2;
        if (!ShopHelp->active) {
            ShopHelp->Activate(1);
            HintStateContext = 0xff;
        }
        NuMtxCopy((NUMTX *)&TargetH.Mtx0, (NUMTX *)&Centre);
        TargetH.Mtx0.m[3][1] -= (float)(curRow - 1) * SHOPROWSPACING;
        Min = &TargetH.Min;
        Max = &TargetH.Max;
        Min->x = TargetH.Mtx0.m[3][0] - v111.x;
        Min->y = TargetH.Mtx0.m[3][1] - v111.y;
        Min->z = TargetH.Mtx0.m[3][2] - v111.z;
        Max->x = v111.x + TargetH.Mtx0.m[3][0];
        Max->y = v111.y + TargetH.Mtx0.m[3][1];
        Max->z = v111.z + TargetH.Mtx0.m[3][2];
        TheTargetManager->RegisterTarget((TargetInfo *)&TargetH);
        DAT_00652cbc->ForceLookAtTarget((bh_intptr_t)&TargetH);
    }
    confirmVal = ConfirmValue;
    if (confirmVal != 0) {
        if (!CanBuy()) {
            bit3 = 0;
            ConfirmValue = 0;
            Confirm->Activate(0);
            Tint->Activate(0);
            if (Debt != NULL) {
                Debt->Activate(1);
            }
            UpgradeConfirm->Activate(0);
            SetAIMessage(AIMESSAGES, "BuyMe", 2.0f, NULL);
            PlaySfx("PB_negative", NULL);
            return;
        }
        if (ShopState == 7 || Confirm->active) {
            if (!UpgradeConfirm->active && ShopState == 7) {
                bit3 = 1;
                UpgradeConfirm->Activate(1);
            }
        } else {
            bit3 = 1;
            Confirm->Activate(1);
        }
        if (GamePad->MenuDown || GamePad->MenuUp) {
            PlaySfx("SFX_MENUMOVE", NULL);
        }
        if (confirmVal == 1) {
            if (Tint == NULL) {
                return;
            }
            Tint->Activate(1);
            return;
        }
        if (confirmVal == 2) {
            if (ShopHelp->active) {
                ShopHelp->Activate(0);
            }
        } else if (confirmVal == 3) {
            PlaySfx("SFX_MENUSELECT", NULL);
            ConfirmValue = 0;
            if (ShopHelp->active) {
                ShopHelp->Activate(0);
            }
            Tint->Activate(0);
            return;
        }
    } else {
        if (Confirm->active || UpgradeConfirm->active) {
            Confirm->Activate(0);
            UpgradeConfirm->Activate(0);
        }
        bit3 = 0;
    }
    if ((BHintWindow != NULL && BHintWindow->active) || (Unlocked != NULL && Unlocked->active)) {
        if (!GamePad->MenuActivate && !GamePad->MenuCancel) {
            return;
        }
        if (ShopHelp->active) {
            ShopHelp->Activate(0);
        }
        if (BHintWindow != NULL) {
            BHintWindow->Activate(0);
        }
        if (Debt != NULL) {
            Debt->Activate(0);
        }
        if (DebtUpgrade != NULL) {
            DebtUpgrade->Activate(0);
        }
        if (Tint != NULL) {
            Tint->Activate(0);
        }
        if (Unlocked == NULL) {
            return;
        }
        if (!Unlocked->active) {
            return;
        }
        Unlocked->Activate(0);
        return;
    }
    if (NumUnlocks >= 0) {
        NumUnlocks--;
        if (NumUnlocks < 0) {
            return;
        }
        Unlocked->Activate(1);
        return;
    }
    TheDownloadManager->Toy.ResetIdleTimer();
    switch ((unsigned char)ShopState) {
    case 7:
        ProcessUpgrades(GamePad);
        break;
    case 6:
        DAT_00652cbc->BlockFireTimer = DAT_00605970;
        NuMtxCopy((NUMTX *)&TargetH.Mtx0, (NUMTX *)&Centre);
        CTX(ContextArea)->Active = 0;
        {
            VuVec *g = (VuVec *)FPSPLAYER_TERRMTX(DAT_00652cbc)->m[2];
            d = Centre.m[3][2] * g->z + Centre.m[3][1] * g->y + g->x * Centre.m[3][0];
        }
        CTX(ContextArea)->Backoff = 1;
        if (!(d > 20.0f && d < 40.0f)) {
            if (!EnterShop->active) {
                return;
            }
            EnterShop->Activate(0);
            return;
        }
        SetAIMessage(AIMESSAGES, "CurShelf", -1.0f, NULL);
        CTX(ContextArea)->Backoff = 0;
        if (!EnterShop->active) {
            EnterShop->Activate(1);
        }
        if (!GamePad->MenuActivate) {
            return;
        }
        PlaySfx("SFX_MENUSELECT", NULL);
        FixTimer = 0.0f;
        Game.DisabledPause = 1;
        Game.In3DMenu = 2;
        theGuiMaker->stop_sfx = 0;
        if (EnterShop->active) {
            EnterShop->Activate(0);
        }
        if (ShopHelp != NULL) {
            ShopHelp->Activate(1);
        }
        ChangeState(4);
        CTX(ContextArea)->Active = 1;
        curRow = 1;
        SetAIMessage(AIMESSAGES, "CurShelf", 2.0f, NULL);
        ShelfName->Activate(1);
        CheckForUnlock(0);
        TheFrontEnd->ForceCamera = 1;
        NuMtxCopy((NUMTX *)&TheFrontEnd->ForceCameraMtx, (NUMTX *)&ShopMtx);
        ToaBody = charbaseAllocInstByCharDef(TheDownloadManager->Toy.BodyCharInst[0]->cd);
        if (ToaBody == NULL) {
            return;
        }
        ToaBody->disable_shadow = 1;
        ToaBody->rootfn = NULL;
        ToaBody->rootdata = NULL;
        ToaBody->poi_channel_data = ToaBody->rootdata;
        return;
    case 4:
        if (!HintWindow->active) {
            HintWindow->Activate(1);
        }
        if (!ShelfName->active) {
            ShelfName->Activate(1);
        }
        if (confirmVal == 2) {
            Buy(true);
            Tint->Activate(1);
            BHintWindow->Activate(1);
            if (curRow == 1) {
                PlaySfx("Shop_Buy_Cheat", NULL);
                TheProfile.GoodieLocks[1][PendingSelection[1]] = 1;
                TheProfile.UpdateBionicleUnlocksAchievments();
            } else {
                PlaySfx("Shop_Buy_Hint", NULL);
                TheProfile.GoodieLocks[0][PendingSelection[0]] = 1;
            }
        }
        if (GamePad->MenuCancel) {
            ChangeState(1);
        }
        if (GamePad->MenuActivate && LegoCount->animdir == 0.0f) {
            if (ShopHelp->active) {
                ShopHelp->Activate(0);
            }
            HintWindow->Activate(0);
            if (curRow == 2) {
                while (PendingSelection[curRow] < 0) {
                    PendingSelection[curRow] += NumItems[curRow];
                }
                UpgradeAttrib = 0;
                UpgradeAttrib = FindActiveUpgrade();
                ShelfName->Activate(0);
                InitUpgradeWindow();
                ChangeState(7);
                break;
            }
            if (Tint != NULL) {
                Tint->Activate(1);
            }
            if (TheProfile.GoodieLocks[curRow][PendingSelection[curRow]] != 0) {
                BHintWindow->Activate(1);
            } else {
                ConfirmValue = 1;
            }
        }
        if (GamePad->MenuRight) {
            if (abs(PendingSelection[curRow] - CurSelection[curRow]) < 5) {
                PlaySfx("SFX_MENUMOVE", NULL);
                FixItVal[curRow] = 1;
                PendingSelection[curRow]++;
                if (PendingSelection[curRow] > NumItems[curRow] - 1) {
                    PendingSelection[curRow] = 0;
                }
                UserDir[curRow] = 1;
            }
        } else if (GamePad->MenuLeft && abs(PendingSelection[curRow] - CurSelection[curRow]) < 5) {
            PlaySfx("SFX_MENUMOVE", NULL);
            FixItVal[curRow] = 0;
            PendingSelection[curRow]--;
            if (PendingSelection[curRow] < 0) {
                PendingSelection[curRow] = NumItems[curRow] - 1;
            }
            UserDir[curRow] = -1;
        }
        if (GamePad->MenuUp) {
            if (curRow > 0) {
                curRow--;
                PlaySfx("SFX_MENUMOVE", NULL);
            }
            SetAIMessage(AIMESSAGES, "CurShelf", (float)curRow + 1.0f, NULL);
        } else if (GamePad->MenuDown) {
            if (curRow < 2) {
                curRow++;
                PlaySfx("SFX_MENUMOVE", NULL);
            }
            SetAIMessage(AIMESSAGES, "CurShelf", (float)curRow + 1.0f, NULL);
        }
        break;
    case 1:
        // STRING: BIONICLE 0x5cb124
        SetAIMessage(AIMESSAGES, "CurShelf", -1.0f, NULL);
        LegoCount->Activate(0);
        theGuiMaker->stop_sfx = 1;
        ShelfName->Activate(0);
        HintWindow->Activate(0);
        BHintWindow->Activate(0);
        UpgradeWindow->Activate(0);
        Debt->ActivateWithoutAnim(0);
        Tint->Activate(0);
        if (ShopHelp != NULL) {
            ShopHelp->Activate(0);
        }
        TheFrontEnd->ForceCamera = 0;
        Game.DisabledPause = 0;
        FixTimer = 5.0f;
        CTX(ContextArea)->ForcedExit = 1;
        CTX(ContextArea)->Backoff = 1;
        DAT_00652cbc->ForcedVelocityScale = 0.0f;
        DAT_00652cbc->InsideContext = 1;
        ChangeState(0);
        bActive = 0;
        break;
    }
    if (FixTimer != 0.0f && ShopState != 0 && ShopState != 1) {
        FixTimer = 0.0f;
    }
    if (confirmVal == 2) {
        bAutosave = 1;
        GamePad->MenuActivate = 0;
        ShopHelp->Activate(0);
        GamePad->MenuCancel = 0;
        ConfirmValue = 0;
        Confirm->Activate(0);
    }
}

// FUNCTION: BIONICLE 0x438900
void FrontEnd::Reset() {
    Initialise(1, NULL, NULL);
    ExitAllZones();
    MapRoom.AboutToPlayACutScene = 0;
    InitAI();
}

// FUNCTION: BIONICLE 0x4326b0
__inline ButtonWall::~ButtonWall() {
    if (Cam != NULL) {
        delete Cam;
    }
}

// FUNCTION: BIONICLE 0x432ed0
UnlockRoomStuff::~UnlockRoomStuff() {
}

// FUNCTION: BIONICLE 0x4338e0
__inline CShopRoom::~CShopRoom() {
    if (CamerasCreated != 0) {
        if (Cam != NULL) {
            delete Cam;
        }
        CamerasCreated--;
        ShopCamCount--;
    }
}

__inline CShopRoom::CShopRoom() {
    ShopCamCount = 0;
    CamerasCreated = 0;
}

// FUNCTION: BIONICLE 0x439910
FrontEnd::FrontEnd(leveldata_s *LevData, int Param, VARIPTR *Buffer, VARIPTR *BufferEnd) {
    Type = TT_FRONTEND;
    DAT_0064dc44 = (int *)this;
    if (NuStrICmp("FrontEnd_Hub", LevData->Name) == 0) {
        MainHub = 1;
    }
    if (Param == 0) {
        Param = 30;
    }
    CamDist = -(float)Param;
    CamRotate = 0x8000;
    Initialise(0, Buffer, BufferEnd);
}

// SYNTHETIC: BIONICLE 0x4388f0
// FrontEnd::`scalar deleting destructor'

// FUNCTION: BIONICLE 0x4371f0
FrontEnd::~FrontEnd() {
    MapRoomStuff *Map;
    BossRoomStuff *Boss;
    UnlockRoomStuff *Unlock;
    ButtonWall *Wall;
    int i;

    ExitAllZones();
    Map = &MapRoom;
    Map->Exit();
    NuGScnRemoveEmpty(&Map->DonorScene);
    Map->GotTempStuff = 0;
    if (MainHub != 0) {
        Boss = &BossRoom;
        Boss->Exit();
        Unlock = &UnlockRoom;
        Unlock->Exit();
        ShopRoom.Exit();
        CreatureRoom[0].Active = 0;
        DAT_00652cbc->ProhibitFire = 0;
        CreatureRoom[1].Active = 0;
        DAT_00652cbc->ProhibitFire = 0;
        CreatureRoom[2].Active = 0;
        Game.IgnoreDiffRemap = 0;
        DAT_00652cbc->ProhibitFire = 0;
        if (Boss->CharInst != NULL) {
            charbaseFreeInst(Boss->CharInst);
            Boss->CharInst = NULL;
        }
        if (Boss->CurrentCData == NULL || Boss->CurrentCData->CharDef == NULL || SafeCharBaseCloseCharDef(Boss->CurrentCData->CharDef) == 0) {
            Boss->CurrentCData = NULL;
        }
        if (Boss->CutScenes[0] != NULL) {
            instNuGCutSceneDestroy(Boss->CutScenes[0]);
        }
        if (Boss->CutScenes[1] != NULL) {
            instNuGCutSceneDestroy(Boss->CutScenes[1]);
        }
        Boss->CutScenes[1] = NULL;
        Boss->CutScenes[0] = NULL;
        NuGScnRemoveEmpty(&Boss->DonorScene);
        Boss->FirstLoad = 1;
        Wall = &Unlock->CharWall;
        switch (Wall->Indx) {
        case 1:
            if (Wall->CurrentScreenTexId != 0) {
                NuTexDestroy(Wall->CurrentScreenTexId);
            }
            Wall->CurrentScreenTexId = 0;
            if (Wall->CurrentScreenMtl != NULL) {
                NuMtlDestroy(Wall->CurrentScreenMtl);
            }
            Wall->CurrentScreenMtl = NULL;
            break;
        case 2:
            Wall->DumpCurrentModel();
            break;
        }
        Wall->BgLoadFile = NULL;
        NuGScnRemoveEmpty(&Wall->DonorScene);
        Wall->RequestBgLoadFile = NULL;
        Wall->BgReqMade = 0;
        Wall = &Unlock->MaskWall;
        switch (Wall->Indx) {
        case 1:
            Wall->DumpCurrentScreen();
            break;
        case 2:
            Wall->DumpCurrentModel();
            break;
        }
        Wall->BgLoadFile = NULL;
        NuGScnRemoveEmpty(&Wall->DonorScene);
        Wall->RequestBgLoadFile = NULL;
        Wall->BgReqMade = 0;
        Wall = &Unlock->AchievementsWall;
        switch (Wall->Indx) {
        case 1:
            Wall->DumpCurrentScreen();
            break;
        case 2:
            Wall->DumpCurrentModel();
            break;
        }
        Wall->BgLoadFile = NULL;
        NuGScnRemoveEmpty(&Wall->DonorScene);
        Wall->RequestBgLoadFile = NULL;
        Wall->BgReqMade = 0;
        Unlock->BaseLoaded = 0;
        for (i = 0; i < 3; i++) {
            CreatureRoom[i].RemoveStuff();
        }
    }
    if (DAT_0064dc44 == (int *)this) {
        DAT_0064dc44 = NULL;
    }
}

/* The button walls' linked-up camera (PS2: statics of ButtonWall::ProcessLinkUpWindow). */
// GLOBAL: BIONICLE 0x6006d0
static float LinkUpCamZ = -3.5f;

// GLOBAL: BIONICLE 0x6006e0
static float LinkUpCamDistScale = 600.0f;

// GLOBAL: BIONICLE 0x6006e4
static char *CharWallAnimsA[5] = {
    // STRING: BIONICLE 0x5ca2d4
    "CharWall",
    "Idle",
    // STRING: BIONICLE 0x5c7ac8
    "Walk",
    // STRING: BIONICLE 0x5ca2d0
    "Run",
    NULL,
};

// GLOBAL: BIONICLE 0x6006f8
static char *CharWallAnimsB[5] = {
    "CharWall",
    "Walk",
    "Run",
    "Idle",
    NULL,
};

// GLOBAL: BIONICLE 0x60070c
static float CharWallWalkSpeedA = 2.0f;

// GLOBAL: BIONICLE 0x600710
static float CharWallWalkSpeedB = 3.0f;

// GLOBAL: BIONICLE 0x600714
static float CharWallWalkSpeedC = 9.0f;

// GLOBAL: BIONICLE 0x600718
static float CharWallTurnTime = 6.0f;

// GLOBAL: BIONICLE 0x60071c
static unsigned short CharWallTurnAngsA[4] = {0x1000, 0xf000, 0x1000, 0xf000};

// GLOBAL: BIONICLE 0x600724
static unsigned short CharWallTurnAngsB[4] = {0x1000, 0x4800, 0xb800, 0xf000};

// GLOBAL: BIONICLE 0x60072c
static unsigned short CharWallTurnAngsC[4] = {0x1000, 0x5800, 0x9800, 0xf000};

// GLOBAL: BIONICLE 0x64dc68
static short CharWallTiltX;

// GLOBAL: BIONICLE 0x64dc6c
static short CharWallTiltZ;

// GLOBAL: BIONICLE 0x64dc70
static short CharWallAngY;

// FUNCTION: BIONICLE 0x4365c0
void ButtonWall::ProcessLinkUpWindow(float X, float Y, float Width, float Height) {
    VuMtx Mtx;
    PIPWINDOWREQ PipReq;
    float CharHeight;
    float ScaleVal;
    float HeightVal;
    char **AnimList;
    float WalkSpeed;
    float CharWidth;
    int AnimVal;

    if (CharInst == NULL || CurrentCData == NULL) {
        return;
    }
    WalkSpeed = 0.0f;
    AnimList = CharWallAnimsA;
    CharHeight = CharInst->terr_sy * CharInst->terr_r + CurrentCData->CharWallHeightOffset;
    CharWidth = CharInst->terr_r / Width;
    HeightVal = CharHeight / Height;
    ScaleVal = CharWidth;
    if (CharWidth < HeightVal) {
        ScaleVal = HeightVal;
    }
    LinkUpCamZ = -(CurrentCData->CharWallCamDist != 0.0f ? CurrentCData->CharWallCamDist : LinkUpCamDistScale * ScaleVal);
    PipReq.UniqueId = (bh_intptr_t)this;
    PipReq.OwnerId = (bh_intptr_t)this;
    PipReq.Cam = Cam;
    PipReq.Flags = 0x82;
    PipReq.SpecificThing = TheFrontEnd;
    PipReq.Cam->NuVp.x = X;
    PipReq.Cam->NuVp.y = Y;
    PipReq.Cam->NuVp.width = Width;
    PipReq.Cam->NuVp.height = Height;
    ThePicInPic.RequestPipWindow(&PipReq);
    NuMtxCopy((NUMTX *)&Mtx, &numtx_identity);
    switch (CurrentCData->CharWallViewType) {
    case 1:
        TurnAngY += (short)(int)(FRAMETIME * 8192.0f);
        NuMtxRotateY((NUMTX *)&Mtx, TurnAngY);
        break;
    case 2:
        AnimList = CharWallAnimsB;
        NuMtxRotateY((NUMTX *)&Mtx, 0x1000);
        NuMtxPreRotateX((NUMTX *)&Mtx, 0x400);
        WalkSpeed = CharWallWalkSpeedB;
        break;
    case 3:
        TurnAngY += (short)(int)(FRAMETIME * 8192.0f);
        NuMtxRotateY((NUMTX *)&Mtx, TurnAngY);
        NuMtxPreRotateX((NUMTX *)&Mtx, CharWallTiltX);
        NuMtxPreRotateZ((NUMTX *)&Mtx, CharWallTiltZ);
        WalkSpeed = CharWallWalkSpeedB;
        break;
    case 4:
        AnimList = CharWallAnimsB;
        NuMtxRotateY((NUMTX *)&Mtx, CharWallAngY);
        NuMtxPreRotateX((NUMTX *)&Mtx, CharWallTiltX);
        NuMtxPreRotateZ((NUMTX *)&Mtx, CharWallTiltZ);
        WalkSpeed = CharWallWalkSpeedB;
        break;
    case 5:
        NewSeekHalfLife(&TurnAngY, CharWallTurnAngsA[TurnStage], CALCPOW_0_2f);
        AnimList = CharWallAnimsB;
        NuMtxRotateY((NUMTX *)&Mtx, TurnAngY);
        NuMtxPreRotateX((NUMTX *)&Mtx, 0x400);
        WalkSpeed = CharWallWalkSpeedB;
        if (ProcessTimer(TurnTimer) != 0) {
            TurnTimer = CharWallTurnTime;
            TurnStage = (TurnStage + 1) & 3;
        }
        break;
    case 6:
        NewSeekHalfLife(&TurnAngY, CharWallTurnAngsB[TurnStage], CALCPOW_0_2f);
        AnimList = CharWallAnimsB;
        NuMtxRotateY((NUMTX *)&Mtx, TurnAngY);
        NuMtxPreRotateX((NUMTX *)&Mtx, 0x400);
        WalkSpeed = CharWallWalkSpeedB;
        if (ProcessTimer(TurnTimer) != 0) {
            TurnTimer = CharWallTurnTime;
            TurnStage = (TurnStage + 1) & 3;
        }
        break;
    case 7:
        NewSeekHalfLife(&TurnAngY, CharWallTurnAngsA[TurnStage], CALCPOW_0_2f);
        AnimList = CharWallAnimsB;
        NuMtxRotateY((NUMTX *)&Mtx, TurnAngY);
        NuMtxPreRotateX((NUMTX *)&Mtx, 0x400);
        WalkSpeed = CharWallWalkSpeedC;
        if (ProcessTimer(TurnTimer) != 0) {
            TurnTimer = CharWallTurnTime;
            TurnStage = (TurnStage + 1) & 3;
        }
        break;
    case 8:
        NewSeekHalfLife(&TurnAngY, CharWallTurnAngsC[TurnStage], CALCPOW_0_2f);
        AnimList = CharWallAnimsB;
        NuMtxRotateY((NUMTX *)&Mtx, TurnAngY);
        NuMtxPreRotateX((NUMTX *)&Mtx, 0x400);
        WalkSpeed = CharWallWalkSpeedA;
        if (ProcessTimer(TurnTimer) != 0) {
            TurnTimer = CharWallTurnTime;
            TurnStage = (TurnStage + 1) & 3;
        }
        break;
    case 9:
        NewSeekHalfLife(&TurnAngY, CharWallTurnAngsA[TurnStage], CALCPOW_0_2f);
        AnimList = CharWallAnimsB;
        NuMtxRotateY((NUMTX *)&Mtx, TurnAngY);
        NuMtxPreRotateX((NUMTX *)&Mtx, 0x400);
        WalkSpeed = CharWallWalkSpeedA;
        if (ProcessTimer(TurnTimer) != 0) {
            TurnTimer = CharWallTurnTime;
            TurnStage = (TurnStage + 1) & 3;
        }
        break;
    }
    {
        VuVec *d = (VuVec *)&Mtx.m[3];
        VuVec *s = (VuVec *)&Mtx.m[2];
        float zz = LinkUpCamZ;
        d->x = s->x * zz;
        d->y = s->y * zz;
        d->z = s->z * zz;
    }
    *(VuMtx *)Cam->NuCam = Mtx;
    Cam->NuCam->fov = PIPCAMFOV;
    AnimVal = -1;
    while (*AnimList != NULL && AnimVal == -1) {
        AnimVal = charbaseFindAnimStateByDef(CharInst->cd, *AnimList);
        AnimList++;
    }
    if (AnimVal != -1) {
        charbaseSetAnim(CharInst, AnimVal, 0);
    }
    NuMtxCopy((NUMTX *)&Mtx, &numtx_identity);
    Mtx.m[3][1] -= CharHeight;
    *(VuMtx *)CharInst = Mtx;
    NuVecAddScale(&CharInst->lastpos, (NUVEC *)&Mtx.m[3], (NUVEC *)&Mtx.m[2], FRAMETIME * -WalkSpeed);
    charbaseUpdateInst(CharInst, FRAMETIME);
}

/* How far the shop's toa stands from the pip camera. */
// GLOBAL: BIONICLE 0x60084c
static float SHOPTOADIST = -7.0f;

// GLOBAL: BIONICLE 0x600850
float ShopToaHeightPad = 0.1f;

/* The toa's idles in the upgrade window, by CurAnim, first match wins. */
// GLOBAL: BIONICLE 0x600854
static char *ShopToaAnims[7] = {
    // STRING: BIONICLE 0x5ca250
    "shop_idle",
    // STRING: BIONICLE 0x5ca240
    "shop_hero_mode",
    // STRING: BIONICLE 0x5ca230
    "idle_handgun",
    // STRING: BIONICLE 0x5ca220
    "idle_shotgun",
    // STRING: BIONICLE 0x5ca20c
    "idle_shotgun_green",
    // STRING: BIONICLE 0x5ca1f8
    "idle_shotgun_red",
    NULL,
};

// FUNCTION: BIONICLE 0x438040
void CShopRoom::ProcessLinkUpWindow(float X, float Y, float Width, float Height) {
    VuMtx Mtx;
    PIPWINDOWREQ PipReq;
    float CharHeight;
    char **AnimList;
    CHARINST *CharInst;
    float WalkSpeed;
    int AnimVal;

    if (UpgradeWindow->animdir != -1.0f && UpgradeWindow->animdir != 1.0f) {
        WalkSpeed = 0.0f;
        toadist = SHOPTOADIST;
        CharHeight = ToaBody->terr_sy * ToaBody->terr_r + ShopToaHeightPad;
        CharInst = ToaBody;
        PipReq.UniqueId = (bh_intptr_t)this;
        PipReq.OwnerId = (bh_intptr_t)this;
        PipReq.Cam = Cam;
        PipReq.Flags = 0x82;
        PipReq.SpecificThing = TheFrontEnd;
        PipReq.Cam->NuVp.x = X;
        PipReq.Cam->NuVp.y = Y;
        AnimList = ShopToaAnims;
        PipReq.Cam->NuVp.width = Width;
        PipReq.Cam->NuVp.height = Height;
        PipReq.Cam->NuCam->scale.x = 1.75f;
        ThePicInPic.RequestPipWindow(&PipReq);
        NuMtxCopy((NUMTX *)&Mtx, &numtx_identity);
        if (ToaUpgradeRotate == 0) {
            TurnAngY += (short)(int)((float)TurnStage * FRAMETIME * 8192.0f);
            NuMtxRotateY((NUMTX *)&Mtx, TurnAngY);
            AnimList = &ShopToaAnims[CurAnim];
            if (ToaBody->cur_state.cycle_time > 0.99f) {
                CurAnim = 0;
            }
        }
        if (ToaWeapon != NULL) {
            // STRING: BIONICLE 0x5c8584
            AnimVal = charbaseFindAnimStateByDef(ToaWeapon->cd, "idle_constract");
            if (AnimVal != -1) {
                charbaseSetAnim(ToaWeapon, AnimVal, 1);
            } else {
                AnimVal = charbaseFindAnimStateByDef(ToaWeapon->cd, "idle");
                charbaseSetAnim(ToaWeapon, AnimVal, 0);
            }
        }
        Mtx.m[3][1] = 0.1f;
        float td = toadist;
        Mtx.m[3][0] = Mtx.m[2][0] * td;
        Mtx.m[3][2] = Mtx.m[2][2] * td;
        *(VuMtx *)Cam->NuCam = Mtx;
        Cam->NuCam->fov = 0.75f;
        AnimVal = -1;
        while (*AnimList != NULL && AnimVal == -1) {
            AnimVal = charbaseFindAnimStateByDef(CharInst->cd, *AnimList);
            AnimList++;
        }
        if (AnimVal != -1) {
            charbaseSetAnim(CharInst, AnimVal, 0);
        }
        NuMtxCopy((NUMTX *)&Mtx, &numtx_identity);
        Mtx.m[3][1] -= CharHeight;
        NuVecAddScale(&CharInst->lastpos, (NUVEC *)&Mtx.m[3], (NUVEC *)&Mtx.m[2], FRAMETIME * WalkSpeed);
        charbaseUpdateInst(CharInst, FRAMETIME);
    } else {
        CurAnim = 0;
    }
}
