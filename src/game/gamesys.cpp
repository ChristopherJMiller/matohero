#include "gamesys.h"

#include "gui/guimaker/guimaker.h"
#include "main.h"
#include "soundmgr.h"
#include "frontend.h"
#include "support.h"
#include "pickup.h"
#include "WeaponManager.h"

extern "C" {
#include "folded.h"
#include "numem.h"
#include "nufile.h"
#include "nurndr.h"
#include "nutex.h"
#include "nuportal.h"
#include "nustring.h"
#include "nurand.h"
#include "numtx.h"
#include "edtools/edui.h"
#include "gamelib/audio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void NuRndrRect2di(int x, int y, int w, int h, NUCOLOUR32 col, NUMTL *mtl);
void PcShutdown(void);
__declspec(dllimport) void __stdcall Sleep(bh_ulong32_t ms);
extern int saveload_autosave;
}
extern "C" void edmainClose(void);
void cbEdLevelDestroyOnSelect(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons);
void ChangeLevel(char *name, int arg);

/* game/gamesys.cpp (PS2: Bionicle.ps2/gamesys.cpp): the game's top-level object, one per
 * run. Part 1: 0x44b3a0-0x44be00 (up to InterpretPad). */

/* The nameid tables SetGenFlag and MaxGenFlag walk (game/support.cpp's ConvertNameToId). */
struct NAMEID;
struct NAMEIDLIST {
    NAMEID *list;
    char *Name;
};
extern NAMEIDLIST GenFlagLists[];
int MaxNameIdList(NAMEID *list);
int ConvertNameToId(NAMEID *list, char *name);

/* One row of the parameter table GetParamInfo walks (name, pointer to the value). */
struct PARAMENTRY {
    char *name;
    float *ptr;
};
extern PARAMENTRY GameParamTable[];

/* things.cpp */
void LoadLevelDataThings(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End);
void EnterLevelThings(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End);
void ExitLevelThings(leveldata_s *Lev, int Completed);
void ResetGameThings();
int RemoveDependanciesThings(int DepType, bh_intptr_t Id);
void RenderThings(pipwindow_s *PipWindow);
void RenderThingsPostFx(pipwindow_s *PipWindow);
void PostRenderThings(pipwindow_s *PipWindow);
void DisplayThings();
void EffectsThings();

/* Placeholder globals of other game files. */
extern int *DAT_0064dc44;
extern float DAT_0064dd28;
extern int DAT_0064e068;
extern float DAT_0064e028;
extern float DAT_0064dfd0;
extern GUIWindow *DAT_0064e06c;
extern GUIWindow *DAT_0064e070;
extern int DAT_0060107c;
/* support.cpp's (0, 0, 0, 1), an aligned data struct there. */
struct VuVecData;
extern VuVecData v000;
extern LevelManager *DAT_006517c0;
extern char *DAT_006509e8;
extern float FRAMETIME;
void ChangeLevel(char *name, int arg);

// GLOBAL: BIONICLE 0x64e074
static int DAT_0064e074;
extern VARIPTR *DAT_0064ecd0;
extern bh_intptr_t DAT_0064dd48;
extern volatile int DAT_006518d8;
leveldata_s *AssesAllAvailableLevels(VARIPTR *Pntr, VARIPTR End);
int FindLevelSlotByName(char *name);
void AddOnceOnlyThings(VARIPTR *Pntr, VARIPTR *End);
void AddLevelOnlyThings(VARIPTR *Pntr, VARIPTR *End);
void RemoveTemporaryThings();

/* The game's random numbers: a 16-bit linear congruential generator. */
// GLOBAL: BIONICLE 0x601054
static int qrand_seed = 0x3039;

// FUNCTION: BIONICLE 0x44b3a0
int qrand() {
    qrand_seed = (qrand_seed * 0x24cd + 1) & 0xffff;
    return qrand_seed;
}

// FUNCTION: BIONICLE 0x44b3c0
void GameSystem::OkToCheckHardware() {
    if (HardwareCheckState == 0) {
        HardwareCheckState = 1;
    }
}

// FUNCTION: BIONICLE 0x44b3e0
int GameSystem::HardwareCheckCompleted() {
    return HardwareCheckState == 7;
}

// FUNCTION: BIONICLE 0x44b3f0
int GameSystem::BlockingTrcMenu(int MemCardAsWell) {
    if (BlockXButtonTillReleased != 0) {
        return 1;
    }
    if (MemCardAsWell != 0 && TheProfile.BlockingMenuInProgress() != 0) {
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x44b420
void GameSystem::Initialise(VARIPTR *Pntr, VARIPTR End) {
    NUFILE fh;

    TheProfile.InitialiseOnce(Pntr, End);
    GameDebug.Initialise(Pntr, End);
    RecIndx = 0;
    RecActive = 0;
    if (RecMode != 0) {
        PadRecBufferSize = 0x54600;
        PadRecBuffer = (char *)Pntr->voidptr;
        Pntr->intaddr += 0x54600;
        if (RecMode == 2) {
            // STRING: BIONICLE 0x5cc8bc
            fh = NuFileOpen("Test.Rec", NUFILE_READ);
            if (fh != 0) {
                NuFileRead(fh, PadRecBuffer, PadRecBufferSize);
                NuFileClose(fh);
            } else {
                RecMode = 0;
            }
        }
    } else {
        PadRecBuffer = NULL;
        PadRecBufferSize = 0;
    }
}

// FUNCTION: BIONICLE 0x44b4e0
int GameSystem::MaxGenFlag() {
    int max;
    int n;
    NAMEIDLIST *l;

    max = 0;
    for (l = GenFlagLists; l->list != (NAMEID *)-1; l++) {
        n = MaxNameIdList(l->list);
        if (n > max) {
            max = n;
        }
    }
    return max;
}

// FUNCTION: BIONICLE 0x44b520
int GameSystem::SetGenFlag(char *Name, int Val) {
    int id;
    NAMEIDLIST *l;

    for (l = GenFlagLists; l->list != (NAMEID *)-1; l++) {
        id = ConvertNameToId(l->list, Name);
        if (id != -1) {
            GenFlags[id] = (char)Val;
            return 1;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x44b580
void GameSystem::ExitGame(int reason) {
    if (NOSOUND == 0) {
        SoundKillAll();
        NuEmptyFolded();
    }
    edmainClose();
    NuEmptyFolded();
    PcShutdown();
    exit(reason);
}

// FUNCTION: BIONICLE 0x44b5b0
void GameSystem::ReadyToPlay() {
    SoftReset = 1;
    QuitFlag3c8 = 0;
    DemoPan = GenFlags[0x2c] != 0 ? 2 : 0;
}

// FUNCTION: BIONICLE 0x44b5e0
void GameSystem::GameQuitted() {
    Quitting = 1;
    QuittingVal = 0.0f;
}

// FUNCTION: BIONICLE 0x44b600
void GameSystem::SetScreenOffsets(int Now) {
    NeedToSetScreenOffsets = Now == 0;
}

/* The quit fade: when it passes 1 the game goes back to the hub (or restarts the level
 * after a load). The speed and hold time are data (0x60105c, 0x601060). */
// GLOBAL: BIONICLE 0x60105c
float QuitFadeSpeed = 3.0f;

// GLOBAL: BIONICLE 0x601060
float QuitHoldTime = 0.1f;

// FUNCTION: BIONICLE 0x44b620
void GameSystem::ProcessQuitting() {
    int was;

    if (Quitting != 0) {
        QuittingVal = FRAMETIME * QuitFadeSpeed + QuittingVal;
        if (QuittingVal > 1.0f) {
            QuittingVal = 1.0f;
            Quitting = 0;
            saveload_autosave = -1;
            if (DAT_0064dc44 != NULL && DAT_0064dc44[2] != 0) {
                QuitBlackHoldTimer = QuitHoldTime;
                QuitFlag3c4 = 0;
                Game.FrontEndEnterLocation = 0;
                was = ReturnToNewGameMainMenu;
                ReturnToNewGameMainMenu = 0;
                SoftReset = 1;
                DemoPan = 0;
                QuitFlag3c8 = (was != 0) + 1;
            } else {
                QuitFlag3c4 = 1;
                QuitBlackHoldTimer = 0.5f;
                if (Game.LevelsAvailable->BonusStage[Game.LastLevelPlayed] == 0) {
                    // STRING: BIONICLE 0x5caa98
                    ChangeLevel("FrontEnd_Hub", 2);
                } else {
                    // STRING: BIONICLE 0x5cb134
                    ChangeLevel("PirakaBeach", 2);
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x44b710
void GameSystem::LoadFailed() {
    QuitFlag3c8 = 2;
    SoftReset = 1;
    DemoPan = 0;
}

/* Copies a string to base + off (no terminator). Name unknown. */
// FUNCTION: BIONICLE 0x44b730
__inline void CopyStringAt(char *base, char *src, int off) {
    char *d;

    d = base + off;
    while (*src != 0) {
        *d++ = *src++;
    }
}

// FUNCTION: BIONICLE 0x44b750
void GameSystem::Render(pipwindow_s *PipWindow) {
    if (*(int *)((char *)PipWindow + 0x14) != 0) {
        GameDebug.Draw();
    }
    if (GameDebug.DisableRenderThings == 0) {
        RenderThings(PipWindow);
    }
    if (*(int *)((char *)PipWindow + 0x14) != 0) {
        /* An empty function folded into 0x5292e0 (see src/stubs/0x5292e0.cpp). */
        ((GUIMaker *)&TheProfile)->DataSetLoaded(Game.Field3c0);
    }
}

// FUNCTION: BIONICLE 0x44b7a0
void GameSystem::RenderPostFx(pipwindow_s *PipWindow) {
    if (GameDebug.DisableRenderThings == 0) {
        RenderThingsPostFx(PipWindow);
    }
}

// FUNCTION: BIONICLE 0x44b7c0
void GameSystem::PostRender(pipwindow_s *PipWindow) {
    if (GameDebug.DisableRenderThings == 0) {
        NuRndrShadowDirCol((NUVEC *)&v000, 0, 0.0f, 0.0f);
        PostRenderThings(PipWindow);
        if (DAT_006517c0 != 0) {
            DAT_006517c0->SetDefaultComplexShadows();
        }
    }
}

// FUNCTION: BIONICLE 0x44b800
void GameSystem::LoadLoadingScreen(char **FileName, NUMTL **p_Mtl, int *TexIds, int NumFiles, bh_intptr_t a5, VARIPTR *Pntr, int Size, void *a8, void *a9, void *a10) {
    NUMTL *Mtl;
    char tempFileName[150];
    char storeFileName[150];
    int i;
    char *ext;
    char *found;
    bh_uintptr_t addr;

    if (Game.GenFlags[0xa4] != 0) {
        return;
    }
    for (i = 0; i < NumFiles; i++) {
        if (p_Mtl[i] != NULL) {
            return;
        }
    }
    if (LoadingScreenBufferStart.voidptr == NULL) {
        addr = Pntr->intaddr;
        LoadingScreenBufferEnd.intaddr = addr;
        addr = (addr - Size - 1) & 0xfffffff0;
        LoadingScreenBufferStart.intaddr = addr;
        Pntr->intaddr = addr;
        LoadingScreenBufferPntr.intaddr = LoadingScreenBufferStart.intaddr;
    }
    for (i = 0; i < NumFiles; i++) {
        tempFileName[0] = 0;
        storeFileName[0] = 0;
        NuStrCpy(tempFileName, FileName[i]);
        theGuiMaker->LocaliseFileName(tempFileName, "#LAN");
        // STRING: BIONICLE 0x5cc8f4
        found = NuStrIStr(tempFileName, "Loading_");
        if (found == NULL) {
            // STRING: BIONICLE 0x5cc8e8
            found = NuStrIStr(tempFileName, "status_back");
        }
        if (found != NULL) {
            NuStrCpy(storeFileName, tempFileName);
            ext = strstr(tempFileName, ".pnt");
            if (ext != NULL) {
                if (TheProfile.GetPrefWideScreen() != 0) {
                    // STRING: BIONICLE 0x5cc8d0
                    NuStrCpy(ext, "_pc_wide.pnt");
                } else {
                    // STRING: BIONICLE 0x5cc8c8
                    NuStrCpy(ext, "_pc.pnt");
                }
            }
        }
        TexIds[i] = NuTexRead(tempFileName, &LoadingScreenBufferPntr, LoadingScreenBufferEnd);
        if (TexIds[i] == 0) {
            TexIds[i] = NuTexRead(storeFileName, &LoadingScreenBufferPntr, LoadingScreenBufferEnd);
        }
        if (TexIds[i] != 0) {
            Mtl = NuMtlCreate(1);
            *(unsigned int *)((char *)Mtl + 0x40) = (*(unsigned int *)((char *)Mtl + 0x40) & 0x801eeff1) | 0x12e001;
            Mtl->tid = (short)TexIds[i];
            NuMtlUpdate(Mtl);
            p_Mtl[i] = Mtl;
        } else {
            p_Mtl[i] = NULL;
        }
    }
}

// FUNCTION: BIONICLE 0x44ba10
void GameSystem::DumpLoadingScreen(VARIPTR *End, int ResetEnd, int numScreens, int *TexIds, NUMTL **p_Mtl, int *Slot, VARIPTR *SavedEnd) {
    int i;

    if (Game.GenFlags[0xa4] == 0) {
        for (i = 0; i < numScreens; i++) {
            if (TexIds[i] != 0) {
                NuTexDestroy(TexIds[i]);
            }
            TexIds[i] = 0;
            if (p_Mtl[i] != NULL) {
                NuMtlDestroy(p_Mtl[i]);
            }
            p_Mtl[i] = NULL;
        }
        *Slot = 0;
        if (ResetEnd != 0 && SavedEnd->voidptr != NULL) {
            *End = *SavedEnd;
            SavedEnd->voidptr = NULL;
        }
    }
}

// FUNCTION: BIONICLE 0x44baa0
void GameSystem::LevelPreLoad(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End) {
    LoadLevelDataThings(Lev, Pntr, End);
}

// FUNCTION: BIONICLE 0x44bac0
void GameSystem::BeginLevel(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End) {
    AttractTimer = 0.0f;
    AttractFadeOut = 0.0f;
    NoMemCardCheckRequired = 0;
    WasFromNewGameMainMenu = 0;
    ReturnToNewGameMainMenu = 0;
    HoldBlackAfterBlockingTimer = 0.0f;
    if (DAT_0064e06c == NULL) {
        // STRING: BIONICLE 0x5cc91c
        DAT_0064e06c = theGuiMaker->FindWindow("LevelIntroName", 1);
    }
    if (DAT_0064e070 == NULL) {
        // STRING: BIONICLE 0x5cc908
        DAT_0064e070 = theGuiMaker->FindWindow("LevelIntroName_real", 1);
    }
    DAT_0064dd28 = 0.0f;
    DAT_0064e068 = 0;
    DAT_0064e028 = 0.2f;
    DAT_0064dfd0 = 1.0f;
    if (QuitFlag3c4 != 0) {
        Quitting = 0;
        QuittingVal = 0.0f;
        QuitBlackHoldTimer = 0.0f;
        QuitFlag3c4 = 0;
        QuitFlag3c8 = 1;
        SoftReset = 1;
        DemoPan = 0;
    }
    GenFlags[0x4b] = 0;
    TheProfile.BeginLevel();
    GameDebug.BeginLevel(Lev, Pntr, End);
    EnterLevelThings(Lev, Pntr, End);
    RecActive = 1;
}

// FUNCTION: BIONICLE 0x44bbd0
void GameSystem::Display() {
    if (Game.DisplayFPS != 0) {
        ((void (*)(int))NuEmptyFolded)(0);
        ((void (*)(int, int))NuEmptyFolded)(0x20, 0x28);
        ((void (*)(unsigned int))NuEmptyFolded)(0x80808080);
        NuRndrRect2di(0x348, 0x90, 2000, DAT_0060107c << 4, 0x202020, numtl_defaultmtl2d);
    }
    DisplayThings();
}

// FUNCTION: BIONICLE 0x44bc30
void GameSystem::Effects() {
    if (NoEffects == 0) {
        EffectsThings();
    }
}

// FUNCTION: BIONICLE 0x44bc40
void GameSystem::Pause(int pause) {
    PausePending = pause;
}

// FUNCTION: BIONICLE 0x44bc50
int GameSystem::Paused() {
    return IsPaused;
}

// FUNCTION: BIONICLE 0x44bc60
int GameSystem::CanPause() {
    if (DAT_006517c0 != NULL) {
        if (DAT_006517c0->MagnetFadeVal != 0.0f || DAT_006517c0->WaitIntroCutscene != 0) {
            return 0;
        }
        if (DAT_0064dd28 != 0.0f) {
            return 0;
        }
    }
    if (ThePickupManager != NULL && ThePickupManager->PickupBossMask > 0) {
        return 0;
    }
    if (DisabledPause != 0) {
        return 0;
    }
    return TheProfile.BlockingMenuInProgress() == 0;
}

// FUNCTION: BIONICLE 0x44bcd0
void GameSystem::UpdatePauseFlagAtEndOfFrame() {
    IsPaused = PausePending;
}

// FUNCTION: BIONICLE 0x44bce0
void GameSystem::ExitLevel(leveldata_s *Lev, int Completed) {
    RecActive = 0;
    Game.IgnoreDiffRemap = 0;
    ExitLevelThings(Lev, Completed);
}

// FUNCTION: BIONICLE 0x44bd10
void GameSystem::ResetGame() {
    ResetGameThings();
}

// FUNCTION: BIONICLE 0x44bd20
void GameSystem::RemoveDependancies(int DepType, bh_intptr_t Id) {
    RemoveDependanciesThings(DepType, Id);
}

// FUNCTION: BIONICLE 0x44bd40
void GameSystem::SetupRoomVisList(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    int i;
    int j;

    if (*(int *)(DAT_006509e8 + 0xc) != 0) {
        NumPortalRooms = NuPortalNumRooms(*(NUGSCN **)(DAT_006509e8 + 0xc));
        for (j = 0; j < 1; j++) {
            PortalRoomList[j] = Buffer->s8;
            Buffer->s8 = Buffer->s8 + NumPortalRooms;
            for (i = 0; i < NumPortalRooms; i++) {
                PortalRoomList[j][i] = 0;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x44bdb0
void GameSystem::GetParamInfo(int id, char **name, float **ptr) {
    int i;
    PARAMENTRY *p;

    i = 0;
    *name = NULL;
    *ptr = NULL;
    for (p = GameParamTable; p->name != NULL; p++, i++) {
        if (i == id) {
            *name = p->name;
            *ptr = p->ptr;
            return;
        }
    }
}

/* The old paddata, for the pressed-this-frame bits. */
// GLOBAL: BIONICLE 0x64eca8
static unsigned int OldAnaloguePadData;

/* Adds the left stick's pushes (past +-64) to the d-pad bits of the pad's data. */
// FUNCTION: BIONICLE 0x44c9e0
void GameSystem::AddAnalogueStickToDpad(NUPAD *Pad, unsigned int *paddata, unsigned int *paddata_db) {
    if (Pad == NULL) {
        return;
    }
    if (paddata == NULL) {
        return;
    }
    if (paddata_db == NULL) {
        return;
    }
    *paddata = Pad->paddata;
    *paddata = Pad->paddata_db;
    if ((float)(Pad->l_alg_x - 0x80) < -64.0f) {
        *paddata |= 0x8000;
    } else if ((float)(Pad->l_alg_x - 0x80) > 64.0f) {
        *paddata |= 0x2000;
    }
    if ((float)(Pad->l_alg_y - 0x80) < -64.0f) {
        *paddata |= 0x1000;
    } else if ((float)(Pad->l_alg_y - 0x80) > 64.0f) {
        *paddata |= 0x4000;
    }
    *paddata_db = (*paddata ^ OldAnaloguePadData) & *paddata;
    OldAnaloguePadData = *paddata;
}

// FUNCTION: BIONICLE 0x44cab0
MEMWATCH *GameSystem::NextFreeMemWatch(char *Name) {
    int Length;
    int MemSize;
    MEMWATCH *Temp;

    Length = NuStrLen(Name);
    if (Length > 0x18) {
        Name += Length - 0x18;
        Length = 0x18;
    }
    MemSize = Length + 0x21;
    Temp = (MEMWATCH *)((DAT_0064ecd0->intaddr + 3) & 0xfffffffc);
    DAT_0064ecd0->intaddr = (DAT_0064ecd0->intaddr + 3) & 0xfffffffc;
    DAT_0064ecd0->intaddr += MemSize;
    if (Temp == NULL) {
        return NULL;
    }
    memset(Temp, 0, MemSize);
    Temp->Permanant = MemWatchMemPermanent;
    Temp->Name = (char *)(Temp + 1);
    NuStrCpy(Temp->Name, Name);
    return Temp;
}

// FUNCTION: BIONICLE 0x44cb30
void GameSystem::MemWatchResetToPermMem() {
    MEMWATCH *TempMemWatch;

    TempMemWatch = MemoryWatchFirst;
    if (TempMemWatch != NULL && TempMemWatch->Permanant == 0) {
        MemoryWatchFirst = NULL;
        return;
    }
    if (TempMemWatch->Next != NULL) {
        do {
            if (TempMemWatch->Next->Permanant == 0) {
                TempMemWatch->Next = NULL;
                MemoryWatchCurrent = TempMemWatch;
                return;
            }
            TempMemWatch = TempMemWatch->Next;
        } while (TempMemWatch->Next != NULL);
    }
}

// FUNCTION: BIONICLE 0x44cb80
void GameSystem::MemWatchStart(char *Name) {
    DAT_0064e074 = DAT_0064e074 + 1;
    if (MemoryWatchCurrent == NULL) {
        MemoryWatchCurrent = NextFreeMemWatch(Name);
        MemoryWatchFirst = MemoryWatchCurrent;
    } else if (MemoryWatchCurrent->MemUsed == -1) {
        MemoryWatchCurrent->Child = NextFreeMemWatch(Name);
        MemoryWatchCurrent->Child->Parent = MemoryWatchCurrent;
        MemoryWatchCurrent = MemoryWatchCurrent->Child;
    } else {
        MemoryWatchCurrent->Next = NextFreeMemWatch(Name);
        MemoryWatchCurrent->Next->Parent = MemoryWatchCurrent->Parent;
        MemoryWatchCurrent = MemoryWatchCurrent->Next;
    }
    MemoryWatchCurrent->Start = DAT_0064ecd0->intaddr;
    MemoryWatchCurrent->MemUsed = -1;
}

// FUNCTION: BIONICLE 0x44cc40
void GameSystem::MemWatchStop() {
    DAT_0064e074 = DAT_0064e074 - 1;
    if (MemoryWatchCurrent != NULL) {
        do {
            if (MemoryWatchCurrent->MemUsed == -1) {
                break;
            }
            MemoryWatchCurrent = MemoryWatchCurrent->Parent;
        } while (MemoryWatchCurrent != NULL);
    }
    MemoryWatchCurrent->Stop = DAT_0064ecd0->intaddr;
    MemoryWatchCurrent->MemUsed = (int)(MemoryWatchCurrent->Stop - MemoryWatchCurrent->Start);
}

/* Types of the debug menus' data (placeholders: only the members the menus touch). */
struct TINTSCREEN {
    char *Name;
    unsigned int Col;
    int Mode;
    float Burnout;
};
#define TINTS ((TINTSCREEN *)(DAT_006509e8 + 0x7c4))

struct CHARWALLCFG {
    char pad_000[0x554];
    int ViewType;
    float HeightOffset;
    float CamDist;
};
#define CHARWALL ((CHARWALLCFG *)*(char **)((char *)DAT_0064dc44 + 0x1e08))

struct WEAPNAMEINFO {
    short NameOffset;
    char pad_002[0x42];
    int Base;
};


struct CUTSCENEDATA {
    char pad_000[8];
    float Duration;
};

struct CUTSCENE {
    char pad_000[8];
    char Name[0x50];
    CUTSCENEDATA *Data;
    char pad_05c[0x90 - 0x5c];
    float Time;
    char pad_094[0x9c - 0x94];
    int Cinematic;
};

struct CUTSCENENODE {
    CUTSCENENODE *Next;
};

struct CUTSCENELIST {
    char pad_000[0x18];
    CUTSCENENODE *First;
};


extern "C" float instNuGCutSceneTotalTime(struct instNUGCUTSCENE_s *icutscene);
int ChangeLevel(int NextSlot, int FEndStart);

extern CHARACTERATTRIB DAT_0063a7c0[13];
extern NAMEID ColourList[];
extern int DAT_0065250c;
extern bh_uintptr_t DAT_0064eccc;
extern int DAT_0064ecc4;
extern bh_intptr_t DAT_0064ecc0;

// GLOBAL: BIONICLE 0x64de68
static NUHSPECIAL checkpoints[30];
// GLOBAL: BIONICLE 0x64e0d0
static int checkpoint_count;
// GLOBAL: BIONICLE 0x64e0d4
static weapattrib_s *CurrWeapAttrib;
// GLOBAL: BIONICLE 0x64dd34
static MEMWATCH *CurrMemWatch;
// STRING: BIONICLE 0x5cc86c
// GLOBAL: BIONICLE 0x6010bc
char *BigBlankName = "                                ";
/* The debug menus' state: the menu each Create function keeps (KillMenu clears its slot when
 * the menu is destroyed), the active menu and its stack of parents. */
// GLOBAL: BIONICLE 0x64e078
static EDUIMENU *ResetMenu;
// GLOBAL: BIONICLE 0x64e07c
static EDUIMENU *ChangeCamInterestMenu;
// GLOBAL: BIONICLE 0x64e080
static EDUIMENU *GameFlagsMenu;
// GLOBAL: BIONICLE 0x64e084
static EDUIMENU *GameChangesMenu;
// GLOBAL: BIONICLE 0x64e088
static EDUIMENU *SelectLevelMenu;
// GLOBAL: BIONICLE 0x64e08c
static EDUIMENU *SelectLevelSetMenu;
// GLOBAL: BIONICLE 0x64e090
static EDUIMENU *WeatherMenu;
// GLOBAL: BIONICLE 0x64e094
static EDUIMENU *WaterEdMenu;
// GLOBAL: BIONICLE 0x64e098
static EDUIMENU *VideoPostMenu;
// GLOBAL: BIONICLE 0x64e09c
static EDUIMENU *BurnoutMenu;
// GLOBAL: BIONICLE 0x64e0a0
static EDUIMENU *TintMenu;
// GLOBAL: BIONICLE 0x64e0a4
static EDUIMENU *TintSelMenu;
// GLOBAL: BIONICLE 0x64e0a8
static EDUIMENU *FogEdMenu;
// GLOBAL: BIONICLE 0x64e0ac
static EDUIMENU *CheckpointMenu;
// GLOBAL: BIONICLE 0x64e0b0
static EDUIMENU *WhichToaMenu;
// GLOBAL: BIONICLE 0x64e0b8
static EDUIMENU *ActiveMenu;
// GLOBAL: BIONICLE 0x64e0bc
static EDUIMENU *ParentMenu[4];
// GLOBAL: BIONICLE 0x64e0cc
float DrawTargMin;
// GLOBAL: BIONICLE 0x6010b0
float DrawTargMax = 25.0f;
// GLOBAL: BIONICLE 0x6010b4
float RadarScale = 1.0f;

/* Makes a menu the active one (the previous one becomes the first parent). */
static __inline void SetMenu(EDUIMENU *menu) {
    ParentMenu[3] = ParentMenu[2];
    ParentMenu[2] = ParentMenu[1];
    ParentMenu[1] = ParentMenu[0];
    ParentMenu[0] = ActiveMenu;
    ActiveMenu = menu;
}

/* Destroys a menu, forgetting it in the Create functions' slots. */
// FUNCTION: BIONICLE 0x44cca0
static void KillMenu(EDUIMENU *menu) {
    if (menu != NULL) {
        if (menu == ResetMenu) {
            ResetMenu = NULL;
        }
        if (menu == ChangeCamInterestMenu) {
            ChangeCamInterestMenu = NULL;
        }
        if (menu == GameFlagsMenu) {
            GameFlagsMenu = NULL;
        }
        if (menu == GameChangesMenu) {
            GameChangesMenu = NULL;
        }
        if (menu == SelectLevelMenu) {
            SelectLevelMenu = NULL;
        }
        if (menu == SelectLevelSetMenu) {
            SelectLevelSetMenu = NULL;
        }
        if (menu == WeatherMenu) {
            WeatherMenu = NULL;
        }
        if (menu == VideoPostMenu) {
            VideoPostMenu = NULL;
        }
        if (menu == WaterEdMenu) {
            WaterEdMenu = NULL;
        }
        if (menu == TintMenu) {
            TintMenu = NULL;
        }
        if (menu == TintSelMenu) {
            TintSelMenu = NULL;
        }
        if (menu == FogEdMenu) {
            FogEdMenu = NULL;
        }
        if (menu == BurnoutMenu) {
            BurnoutMenu = NULL;
        }
        if (menu == CheckpointMenu) {
            CheckpointMenu = NULL;
        }
        if (menu == WhichToaMenu) {
            WhichToaMenu = NULL;
        }
        eduiMenuDestroy(menu);
    }
}

// FUNCTION: BIONICLE 0x44cd90
void KillAllMenus() {
    EDUIMENU *menu;

    while (ActiveMenu != NULL) {
        KillMenu(ActiveMenu);
        menu = ParentMenu[0];
        ParentMenu[0] = ParentMenu[1];
        ParentMenu[1] = ParentMenu[2];
        ParentMenu[2] = ParentMenu[3];
        ParentMenu[3] = NULL;
        ActiveMenu = menu;
    }
}

/* The menus' OnCancel: destroys the active menu and goes back to its parent. (The PS2 has
 * cbEdMenuCancel and cbEdMenuDestroy; the linker folded them.) */
// FUNCTION: BIONICLE 0x44cdf0
void cbEdMenuDestroy(EDUIMENU *menu, EDUIMENU *parent) {
    EDUIMENU *next;

    KillMenu(ActiveMenu);
    next = ParentMenu[0];
    ParentMenu[0] = ParentMenu[1];
    ParentMenu[1] = ParentMenu[2];
    ParentMenu[2] = ParentMenu[3];
    ParentMenu[3] = NULL;
    ActiveMenu = next;
}

extern NUFNT *DAT_006524ec;
extern EDUIATTR DAT_006052ec;

extern FPSPlayer *DAT_00652cbc;

// FUNCTION: BIONICLE 0x44ce40
static void cbEdBuildInfoToggle(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.BuildInfo = item->highlight;
}

// FUNCTION: BIONICLE 0x44ce60
static void cbEdHaloScaleOverrideToggle(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.OverrideHaloScale = !Game.OverrideHaloScale;
}

// FUNCTION: BIONICLE 0x44ce80
static void cbEdSetHaloScaleX(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.OverrideHaloScaleX = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x44ce90
static void cbEdSetHaloScaleY(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.OverrideHaloScaleY = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x44cea0
static void cbEdTargetScaleOverrideToggle(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.OverrideTargetScale = !Game.OverrideTargetScale;
}

// FUNCTION: BIONICLE 0x44cec0
static void cbEdSetTargetScaleX(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.OverrideTargetScaleX = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x44ced0
static void cbEdSetTargetScaleY(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.OverrideTargetScaleY = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x44cee0
static void cbEdSetTargetScaleZ(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.OverrideTargetScaleZ = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x44cef0
static void cbEdCollDrawToggle(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.CollDrawOn = item->highlight;
    if (Game.CollDrawOn) {
        GameDebug.DrawEnabled = 1;
    }
}

// FUNCTION: BIONICLE 0x44cf10
static void cbEdCollDraw2dToggle(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.CollDrawOn2d = item->highlight;
    if (Game.CollDrawOn2d) {
        GameDebug.DrawEnabled = 1;
    }
}

// FUNCTION: BIONICLE 0x44cf30
static void cbEdBurnoutToggle(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.BurnoutEnabled ^= 1;
}

// FUNCTION: BIONICLE 0x44cf40
static void cbEdDisplayFPS(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.DisplayFPS ^= 1;
}

// FUNCTION: BIONICLE 0x44cf50
static void cbEdClimbWallMode(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_00652cbc->ClimbWallMode ^= 1;
}

// FUNCTION: BIONICLE 0x44cf70
static void cbEdDebugFace(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.DebugFaceLoading ^= 1;
}

// FUNCTION: BIONICLE 0x44cf80
static void cbEdDebugWeapon(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.DebugWeaponLoading ^= 1;
}

// FUNCTION: BIONICLE 0x44cf90
static void cbEdDebugCharacter(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.DebugCharacterLoading ^= 1;
}

// FUNCTION: BIONICLE 0x44cfa0
static void cbEdInstantWeaponSwitch(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.InstantWeaponSwitch ^= 1;
}

// FUNCTION: BIONICLE 0x44cfb0
static void cbEdViewShootableCollision(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.ViewTargetCollision ^= 1;
}

// FUNCTION: BIONICLE 0x44cfc0
static void cbEdRenderTerrain(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.RenderTerrain ^= 1;
}

// FUNCTION: BIONICLE 0x44cfd0
static void cbEdWeaponOff(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.WeaponOff[item->uval] ^= 1;
}

/* Toggles a general flag (the item's uval is its index). */
// FUNCTION: BIONICLE 0x44cfe0
static void cbEdGenFlag(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.GenFlags[item->uval] ^= 1;
}

// FUNCTION: BIONICLE 0x44d000
static void cbEdDrawTargMin(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DrawTargMin = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x44d010
static void cbEdDrawTargMax(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DrawTargMax = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x44d020
static void cbEdRadarScale(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    RadarScale = ((EDUIITEM_SLIDER *)item)->actval;
}

/* Opens the menu of one group of general flags (the item's uval is its NAMEIDLIST). */
// FUNCTION: BIONICLE 0x44d030
static void CreateGenFlagMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    NAMEIDLIST *group;
    NAMEID *flag;
    EDUIMENU *sub;

    group = (NAMEIDLIST *)item->uval;
    flag = group->list;
    // STRING: (the group's name)
    sub = eduiMenuCreate(menu->x + 10, 30, 200, 320, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, (char *)group->Name);
    edui_last_item->text_alignment = 2;
    if (sub != NULL) {
        while (flag->Name != NULL) {
            eduiMenuAddItem(sub, eduiItemToggleCreate(flag->Id, &DAT_006052ec, Game.GenFlags[flag->Id], flag->Id + 100, cbEdGenFlag, flag->Name));
            edui_last_item->highlight = Game.GenFlags[flag->Id];
            flag++;
        }
    }
    eduiMenuAttach(menu, sub);
}

// FUNCTION: BIONICLE 0x44d0f0
static void EdGameFlagsCreate() {
    NAMEIDLIST *group;

    if (GameFlagsMenu == NULL) {
        // STRING: BIONICLE 0x5cca3c
        GameFlagsMenu = eduiMenuCreate(70, 70, 250, 300, DAT_006524ec, cbEdMenuDestroy, "Game Flags");
        if (GameFlagsMenu != NULL) {
            for (group = GenFlagLists; group->Name != 0; group++) {
                eduiMenuAddItem(GameFlagsMenu, eduiItemSelCreate((bh_uintptr_t)group, &DAT_006052ec, 0, 1, CreateGenFlagMenu, (char *)group->Name));
            }
            // STRING: BIONICLE 0x5cca30
            eduiMenuAddItem(GameFlagsMenu, eduiItemToggleCreate(1, &DAT_006052ec, 0, 1, cbEdBuildInfoToggle, "Build Info"));
            // STRING: BIONICLE 0x5cca18
            eduiMenuAddItem(GameFlagsMenu, eduiItemToggleCreate(1, &DAT_006052ec, Game.InstantWeaponSwitch, 0x19, cbEdInstantWeaponSwitch, "Instant Weapon Switch"));
            edui_last_item->highlight = Game.InstantWeaponSwitch;
            // STRING: BIONICLE 0x5cca00
            eduiMenuAddItem(GameFlagsMenu, eduiItemToggleCreate(1, &DAT_006052ec, Game.ViewTargetCollision, 0x1b, cbEdViewShootableCollision, "ViewTargetCollision On"));
            edui_last_item->highlight = Game.ViewTargetCollision;
            // STRING: BIONICLE 0x5cc9f0
            eduiMenuAddItem(GameFlagsMenu, eduiItemToggleCreate(1, &DAT_006052ec, Game.RenderTerrain, 0x1c, cbEdRenderTerrain, "Render Terrain"));
            edui_last_item->highlight = Game.RenderTerrain;
            // STRING: BIONICLE 0x5cc9e4
            eduiMenuAddItem(GameFlagsMenu, eduiItemToggleCreate(0, &DAT_006052ec, Game.WeaponOff[0], 0x1f, cbEdWeaponOff, "Weapon0 Off"));
            edui_last_item->highlight = Game.WeaponOff[0];
            // STRING: BIONICLE 0x5cc9d8
            eduiMenuAddItem(GameFlagsMenu, eduiItemToggleCreate(1, &DAT_006052ec, Game.WeaponOff[1], 0x20, cbEdWeaponOff, "Weapon1 Off"));
            edui_last_item->highlight = Game.WeaponOff[1];
            // STRING: BIONICLE 0x5cc9cc
            eduiMenuAddItem(GameFlagsMenu, eduiItemToggleCreate(1, &DAT_006052ec, Game.CollDrawOn, 1, cbEdCollDrawToggle, "CollDraw"));
            edui_last_item->highlight = Game.CollDrawOn;
            // STRING: BIONICLE 0x5cc9c0
            eduiMenuAddItem(GameFlagsMenu, eduiItemToggleCreate(1, &DAT_006052ec, Game.CollDrawOn2d, 1, cbEdCollDraw2dToggle, "CollDraw2d"));
            edui_last_item->highlight = Game.CollDrawOn2d;
            // STRING: BIONICLE 0x5cc9b4
            eduiMenuAddItem(GameFlagsMenu, eduiItemToggleCreate(1, &DAT_006052ec, Game.DisplayFPS, 0x14, cbEdDisplayFPS, "Display FPS"));
            edui_last_item->highlight = Game.DisplayFPS;
            // STRING: BIONICLE 0x5cc9a8
            eduiMenuAddItem(GameFlagsMenu, eduiItemToggleCreate(1, &DAT_006052ec, Game.DebugFaceLoading, 0x16, cbEdDebugFace, "Debug Face"));
            edui_last_item->highlight = Game.DebugFaceLoading;
            // STRING: BIONICLE 0x5cc998
            eduiMenuAddItem(GameFlagsMenu, eduiItemToggleCreate(1, &DAT_006052ec, Game.DebugWeaponLoading, 0x17, cbEdDebugWeapon, "Debug Weapon"));
            edui_last_item->highlight = Game.DebugWeaponLoading;
            // STRING: BIONICLE 0x5cc988
            eduiMenuAddItem(GameFlagsMenu, eduiItemToggleCreate(1, &DAT_006052ec, Game.DebugCharacterLoading, 0x18, cbEdDebugCharacter, "Debug Character"));
            edui_last_item->highlight = Game.DebugCharacterLoading;
            eduiMenuAddItem(GameFlagsMenu, eduiItemToggleCreate(1, &DAT_006052ec, Game.DebugToyLoading, 0x19, cbEdDebugFace, "Debug Face"));
            edui_last_item->highlight = Game.DebugToyLoading;
            // STRING: BIONICLE 0x5cc978
            eduiMenuAddItem(GameFlagsMenu, eduiItemSliderCreateInt(1, &DAT_006052ec, 0, cbEdDrawTargMin, 0, 150, (int)DrawTargMin, "Draw Target Min"));
            // STRING: BIONICLE 0x5cc968
            eduiMenuAddItem(GameFlagsMenu, eduiItemSliderCreateInt(1, &DAT_006052ec, 0, cbEdDrawTargMax, 0, 150, (int)DrawTargMax, "Draw Target Max"));
            // STRING: BIONICLE 0x5cc95c
            eduiMenuAddItem(GameFlagsMenu, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdRadarScale, 0.1f, 3.0f, RadarScale, "RadarScale"));
            if (DrawTargMin > DrawTargMax) {
                DrawTargMin = DrawTargMax;
            }
            if (DAT_00652cbc != NULL) {
                // STRING: BIONICLE 0x5cc94c
                eduiMenuAddItem(GameFlagsMenu, eduiItemToggleCreate(1, &DAT_006052ec, DAT_00652cbc->ClimbWallMode, 0x14, cbEdClimbWallMode, "Climb Wall Mode"));
                edui_last_item->highlight = DAT_00652cbc->ClimbWallMode;
            }
        }
    }
}

/* The debug menus: the level lists. */
// GLOBAL: BIONICLE 0x64e058
int CloseAllMenus;
// GLOBAL: BIONICLE 0x64dd2c
static int LevelSetFrom;
// GLOBAL: BIONICLE 0x64dd30
static int LevelSetTo;

// FUNCTION: BIONICLE 0x44d620
static void LevelSelected(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    CloseAllMenus = 1;
    ChangeLevel((int)item->uval, 0);
}

/* The menu of the levels from LevelSetFrom up to LevelSetTo. */
// FUNCTION: BIONICLE 0x44d640
static void EdSelectLevelCreate() {
    int i;
    EDUIITEM *it;

    if (SelectLevelMenu == NULL) {
        // STRING: BIONICLE 0x5cca48
        SelectLevelMenu = eduiMenuCreate(70, 70, 180, 250, DAT_006524ec, cbEdMenuDestroy, "Select Level");
        edui_last_item->text_alignment = 2;
        if (SelectLevelMenu != NULL) {
            for (i = LevelSetFrom; i < LevelSetTo; i++) {
                it = eduiMenuAddItem(SelectLevelMenu, eduiItemSelCreate(i, &DAT_006052ec, Game.LevelsAvailable->CurrentLevelSlot == i, 1, LevelSelected, Game.LevelsAvailable->LevelName[i]));
                if (it != NULL && it->highlight) {
                    SelectLevelMenu->curr = it;
                }
            }
        }
    }
    SetMenu(SelectLevelMenu);
}

/* The levels of one set (the item's uval is the set). */
// FUNCTION: BIONICLE 0x44d730
static void LevelSetSelected(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    LevelSetFrom = Game.LevelsAvailable->LevelSet[item->uval].Indx;
    if (item->uval + 1 < 30 && Game.LevelsAvailable->LevelSet[item->uval + 1].Name != NULL) {
        LevelSetTo = Game.LevelsAvailable->LevelSet[item->uval + 1].Indx;
    } else {
        LevelSetTo = Game.LevelsAvailable->NumLevelsAvail;
    }
    EdSelectLevelCreate();
}

// FUNCTION: BIONICLE 0x44d790
static void cbEdGameChangeLevel(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    int Indx;
    int From;
    int To;
    int Highlight;
    EDUIITEM *Item;
    LEVELSET *Set;

    if (Game.LevelsAvailable != NULL) {
        theGuiMaker->CloseAllWindowsImmediately(NULL);
        if (Game.LevelsAvailable->LevelSet[0].Name == NULL) {
            LevelSetFrom = 0;
            LevelSetTo = Game.LevelsAvailable->NumLevelsAvail;
            EdSelectLevelCreate();
            return;
        }
        if (SelectLevelSetMenu == NULL) {
            // STRING: BIONICLE 0x5cca58
            SelectLevelSetMenu = eduiMenuCreate(70, 70, 180, 250, DAT_006524ec, cbEdMenuDestroy, "Select Level Set");
            edui_last_item->text_alignment = 2;
            if (SelectLevelSetMenu != NULL) {
                Set = Game.LevelsAvailable->LevelSet;
                for (Indx = 0; Set[Indx].Name != NULL; Indx++) {
                    From = Game.LevelsAvailable->LevelSet[Indx].Indx;
                    if (Indx + 1 < 30 && Game.LevelsAvailable->LevelSet[Indx + 1].Name != NULL) {
                        To = Game.LevelsAvailable->LevelSet[Indx + 1].Indx;
                    } else {
                        To = Game.LevelsAvailable->NumLevelsAvail;
                    }
                    if (Game.LevelsAvailable->CurrentLevelSlot >= From && Game.LevelsAvailable->CurrentLevelSlot < To) {
                        Highlight = 1;
                    } else {
                        Highlight = 0;
                    }
                    Item = eduiMenuAddItem(SelectLevelSetMenu, eduiItemSelCreate(Indx, &DAT_006052ec, Highlight, 1, LevelSetSelected, Set[Indx].Name));
                    if (Item != NULL && Highlight != 0) {
                        SelectLevelSetMenu->curr = Item;
                    }
                }
            }
        }
        SetMenu(SelectLevelSetMenu);
    }
}

// FUNCTION: BIONICLE 0x44d930
static void SliderLevelCompletion(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    TheProfile.SetLevelCompleted((int)item->uval, (int)((EDUIITEM_SLIDER *)item)->actval, 1);
}

/* The completion of each level of a set (the item's uval is the set). */
// FUNCTION: BIONICLE 0x44d950
static void LevelSetSelectedCompletion(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *SubMenu;
    int i;
    int CompId;
    int Count;
    int MaxA;
    int MaxB;
    LEVELSAVAIL *la;
    int *pMax;
    char Name[0x40];

    LevelSetFrom = Game.LevelsAvailable->LevelSet[item->uval].Indx;
    if (item->uval + 1 < 30 && Game.LevelsAvailable->LevelSet[item->uval + 1].Name != NULL) {
        LevelSetTo = Game.LevelsAvailable->LevelSet[item->uval + 1].Indx;
    } else {
        LevelSetTo = Game.LevelsAvailable->NumLevelsAvail;
    }
    // STRING: BIONICLE 0x5cca8c
    SubMenu = eduiMenuCreate(menu->x + 10, 30, 200, 320, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, "Rank Level Completion");
    edui_last_item->text_alignment = 2;
    Count = 0;
    if (SubMenu != NULL) {
        for (i = LevelSetFrom; i < LevelSetTo; i++) {
            CompId = Game.LevelsAvailable->CompletionId[i];
            if (CompId != 0) {
                // STRING: BIONICLE 0x5cca84
                sprintf(Name, "(%d) %s", CompId, Game.LevelsAvailable->LevelName[i]);
                eduiMenuAddItem(SubMenu, eduiItemSliderCreateInt(CompId, &DAT_006052ec, 0, SliderLevelCompletion, 0, 4, TheProfile.LevelsCompleted[CompId], Name));
                Count++;
            }
        }
        if (Count == 0) {
            // STRING: BIONICLE 0x5cca6c
            eduiMenuAddItem(SubMenu, eduiItemToggleCreate(0, &DAT_006052ec, 0, 0, NULL, "No completable levels"));
        }
    }
    eduiMenuAttach(menu, SubMenu);
}

// FUNCTION: BIONICLE 0x44dad0
static void LevelCompletionMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *sub;
    int i;
    int next;
    int sel;
    EDUIITEM *it;
    LEVELSET *Set;
    LEVELSET *base;
    int from;

    if (Game.LevelsAvailable != NULL) {
        // STRING: BIONICLE 0x5ccaa4
        sub = eduiMenuCreate(menu->x + 10, 30, 200, 320, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, "Level Completion");
        edui_last_item->text_alignment = 2;
        if (sub != NULL) {
            base = Game.LevelsAvailable->LevelSet;
            for (i = 0, Set = base; Set->Name != NULL; i++, Set = &base[i]) {
                from = Game.LevelsAvailable->LevelSet[i].Indx;
                if (i + 1 < 30 && Game.LevelsAvailable->LevelSet[i + 1].Name != NULL) {
                    next = Game.LevelsAvailable->LevelSet[i + 1].Indx;
                } else {
                    next = Game.LevelsAvailable->NumLevelsAvail;
                }
                sel = (Game.LevelsAvailable->CurrentLevelSlot >= from && Game.LevelsAvailable->CurrentLevelSlot < next) ? 1 : 0;
                it = eduiMenuAddItem(sub, eduiItemSelCreate(i, &DAT_006052ec, sel, 1, LevelSetSelectedCompletion, Set->Name));
                if (it != NULL && sel != 0) {
                    sub->curr = it;
                }
            }
            eduiMenuAttach(menu, sub);
        }
    }
}

// FUNCTION: BIONICLE 0x44dc00
static void cbEdOverrideDiffLevel(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.OverrideCreatureDifficulty = (int)((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x44dc20
static void ChangeDifficultyMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *sub;
    int saved;
    char buf[0x40];

    saved = Game.OverrideCreatureDifficulty;
    Game.OverrideCreatureDifficulty = 0;
    // STRING: BIONICLE 0x5ccacc
    sprintf(buf, "Effect next load (Real %d)", TheProfile.CreatureDiffLev);
    Game.OverrideCreatureDifficulty = saved;
    sub = eduiMenuCreate(menu->x + 10, 50, 256, 300, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, buf);
    if (sub != NULL) {
        // STRING: BIONICLE 0x5ccab8
        eduiMenuAddItem(sub, eduiItemSliderCreateInt(1, &DAT_006052ec, 0, cbEdOverrideDiffLevel, 0, 31, TheProfile.CreatureDiffLev, "Override Diff Level"));
        eduiMenuAttach(menu, sub);
    }
}

/* Toggles the state of every pickup with the item's unlock id (0 <-> 1; 2 stays). */
// FUNCTION: BIONICLE 0x44dce0
static void cbEdTogglePickupUnlock(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    LEGOSTATIC *p;

    ThePickupManager->GetNextUnlockPickup(1);
    p = ThePickupManager->GetNextUnlockPickup(0);
    while (p != NULL) {
        if (p->UnlockId == item->uval && p->BeenCollected != 2) {
            p->BeenCollected = (p->BeenCollected == 0);
        }
        p = ThePickupManager->GetNextUnlockPickup(0);
    }
}

// FUNCTION: BIONICLE 0x44dd30
static void PickupUnlocksMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    char buf[0x20];
    EDUIMENU *sub;
    LEGOSTATIC *p;
    int count;

    // STRING: BIONICLE 0x5ccb0c
    sprintf(buf, "UnlockId %d", Game.LevelsAvailable->UnlockBonusId[Game.LevelsAvailable->CurrentLevelSlot]);
    sub = eduiMenuCreate(menu->x + 10, 30, 200, 320, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, buf);
    edui_last_item->text_alignment = 2;
    if (sub != NULL) {
        count = 0;
        ThePickupManager->GetNextUnlockPickup(1);
        p = ThePickupManager->GetNextUnlockPickup(0);
        while (p != NULL) {
            // STRING: BIONICLE 0x5ccafc
            sprintf(buf, "%d) Unlock %d", count, p->UnlockId);
            eduiMenuAddItem(sub, eduiItemToggleCreate(p->UnlockId, &DAT_006052ec, p->BeenCollected != 0, p->UnlockId + 1, cbEdTogglePickupUnlock, buf));
            edui_last_item->highlight = (p->BeenCollected == 2);
            count++;
            p = ThePickupManager->GetNextUnlockPickup(0);
        }
        if (count == 0) {
            // STRING: BIONICLE 0x5ccae8
            eduiMenuAddItem(sub, eduiItemToggleCreate(0, &DAT_006052ec, 0, 0, NULL, "Just to stop crash."));
        }
        eduiMenuAttach(menu, sub);
    }
}

// FUNCTION: BIONICLE 0x44de90
static void UpgradePiraka(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    TheProfile.SetPirakaUnlocked((int)item->uval, TheProfile.GetPirakaUnlocked((int)item->uval) == 0);
    TheDownloadManager->Weapon.AllLoaded = 0;
}

// FUNCTION: BIONICLE 0x44ded0
static void UpgradeToaWeapon(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    int toa;
    weapattrib_s *weap;

    toa = (int)item->uval;
    weap = (weapattrib_s *)&DAT_0063a7c0[toa];
    TheProfile.ToaWeaponLevel[toa] = (char)(int)(((EDUIITEM_SLIDER *)item)->actval * 5.0f);
    TheDownloadManager->Weapon.AllLoaded = 0;
    if (DAT_00652cbc != NULL && weap != NULL) {
        DAT_00652cbc->Weapon[item->uval]->Reset();
        DAT_00652cbc->Weapon[item->uval]->InitWeapon((weapattrib_s *)((char *)weap + TheProfile.GetToaWeaponLevel((int)item->uval) * 0x130 + 0x2b0));
    }
}

// FUNCTION: BIONICLE 0x44df60
static void cbEdSetToaAbility(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    TheProfile.ToaAbilityLevel[item->uval] = (char)(int)(((EDUIITEM_SLIDER *)item)->actval * 10.0f);
}

// FUNCTION: BIONICLE 0x44df80
static void CharacterWeaponUpgradesMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *sub;
    int i;
    char buf[0x20];

    // STRING: BIONICLE 0x5ccb2c
    sub = eduiMenuCreate(menu->x + 10, 30, 200, 320, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, "Character Weapon Upgrades");
    edui_last_item->text_alignment = 2;
    if (sub != NULL) {
        for (i = 0; i < 6; i++) {
            // STRING: BIONICLE 0x5ccb1c
            sprintf(buf, "Toa %s {%dk}", ConvertIdToName(ColourList, i), TheDownloadManager->Weapon.PermWeap[i].MaxMemUsed / 1024);
            eduiMenuAddItem(sub, eduiItemSliderCreateInt(i, &DAT_006052ec, 0, UpgradeToaWeapon, 0, 2, TheProfile.GetToaWeaponLevel(i), buf));
        }
        for (i = 0; i < 7; i++) {
            sprintf(buf, "%s", ConvertIdToName(ColourList, i + 8));
            eduiMenuAddItem(sub, eduiItemToggleCreate(i, &DAT_006052ec, TheProfile.GetPirakaUnlocked(i), i + 0x43, UpgradePiraka, buf));
        }
    }
    eduiMenuAttach(menu, sub);
}

// FUNCTION: BIONICLE 0x44e0e0
static void CharacterAbilityUpgradesMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *sub;
    int i;
    char buf[0x20];

    // STRING: BIONICLE 0x5ccb50
    sub = eduiMenuCreate(menu->x + 10, 30, 200, 320, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, "Character Ability Upgrades");
    edui_last_item->text_alignment = 2;
    if (sub != NULL) {
        for (i = 0; i < 6; i++) {
            // STRING: BIONICLE 0x5ccb48
            sprintf(buf, "Toa %s", ConvertIdToName(ColourList, i));
            eduiMenuAddItem(sub, eduiItemSliderCreateInt(i, &DAT_006052ec, 0, cbEdSetToaAbility, 0, 1, TheProfile.GetToaAbilityLevel(i), buf));
        }
    }
    eduiMenuAttach(menu, sub);
}

// FUNCTION: BIONICLE 0x44e1b0
static void PirakaUnlockToggle(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    TheProfile.SetPirakaUnlocked((int)item->uval, TheProfile.GetPirakaUnlocked((int)item->uval) == 0);
    if (DAT_00652cbc != NULL) {
        if ((item->uval == 6 && TheProfile.GetPirakaUnlocked(6) != 0) || item->uval == Game.LevelsAvailable->LevelType[Game.LevelsAvailable->CurrentLevelSlot] - 3) {
            DAT_00652cbc->PickupMask(6, 0);
        }
    }
}

// FUNCTION: BIONICLE 0x44e220
static void PirakaUnlockMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *sub;
    int i;
    char buf[0x20];

    // STRING: BIONICLE 0x5ccb74
    sub = eduiMenuCreate(menu->x + 10, 30, 250, 320, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, "Piraka Unlock Menu");
    edui_last_item->text_alignment = 2;
    if (sub != NULL) {
        for (i = 0; i < 7; i++) {
            // STRING: BIONICLE 0x5ccb6c
            sprintf(buf, "%s (%d)", ConvertIdToName(ColourList, i + 8), TheDownloadManager->Toy.PirakaMemUsed[i + 8]);
            eduiMenuAddItem(sub, eduiItemToggleCreate(i, &DAT_006052ec, TheProfile.GetPirakaUnlocked(i), i + 1, PirakaUnlockToggle, buf));
        }
    }
    eduiMenuAttach(menu, sub);
}

// FUNCTION: BIONICLE 0x44e310
static void LoadGame(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    CloseAllMenus = 1;
    TheProfile.PleaseLoadGame = 1;
    TheProfile.SaveLoadInProgress = 1;
}

// FUNCTION: BIONICLE 0x44e330
static void SaveGame(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    CloseAllMenus = 1;
    TheProfile.PleaseSaveGame = 1;
    TheProfile.SaveLoadInProgress = 1;
}

// FUNCTION: BIONICLE 0x44e350
static void NewGame(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (Game.WasFromNewGameMainMenu == 0) {
        CloseAllMenus = 1;
        TheProfile.PleaseNewGame = 1;
        TheProfile.SaveLoadInProgress = 1;
    }
}

// FUNCTION: BIONICLE 0x44e370
static void ProfileMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *sub;

    // STRING: BIONICLE 0x5ccbc8
    sub = eduiMenuCreate(menu->x + 10, 30, 256, 320, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, "Profile");
    edui_last_item->text_alignment = 2;
    if (sub != NULL) {
        eduiMenuAddItem(sub, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, LoadGame, "Load"));
        eduiMenuAddItem(sub, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, SaveGame, "Save"));
        eduiMenuAddItem(sub, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, NewGame, "New"));
        eduiMenuAddItem(sub, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, LevelCompletionMenu, "Level Completion"));
        // STRING: BIONICLE 0x5ccbac
        eduiMenuAddItem(sub, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, PickupUnlocksMenu, "Pickup Unlocks"));
        // STRING: BIONICLE 0x5ccb98
        eduiMenuAddItem(sub, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, ChangeDifficultyMenu, "ChangeDifficulty"));
        eduiMenuAddItem(sub, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, CharacterAbilityUpgradesMenu, "Character Ability Upgrades"));
        eduiMenuAddItem(sub, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, CharacterWeaponUpgradesMenu, "Character Weapon Upgrades"));
        // STRING: BIONICLE 0x5ccb88
        eduiMenuAddItem(sub, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, PirakaUnlockMenu, "Piraka Unlocks"));
    }
    eduiMenuAttach(menu, sub);
}

// FUNCTION: BIONICLE 0x44e500
static void SetCharWallType(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    CHARWALL->ViewType = (int)((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x44e520
static void SetCharWallHeightOffset(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    CHARWALL->HeightOffset = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x44e540
static void SetCharWallCamDist(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    CHARWALL->CamDist = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x44e560
static void CharWallConfigMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *sub;

    // STRING: BIONICLE 0x5ccbf8
    sub = eduiMenuCreate(menu->x + 10, 30, 256, 320, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, "Char Wall Config");
    edui_last_item->text_alignment = 2;
    if (sub != NULL) {
        // STRING: BIONICLE 0x5ccbec
        eduiMenuAddItem(sub, eduiItemSliderCreateInt(1, &DAT_006052ec, 0, SetCharWallType, 0, 20, CHARWALL->ViewType, "View Type"));
        // STRING: BIONICLE 0x5ccbdc
        eduiMenuAddItem(sub, eduiItemSliderCreate(1, &DAT_006052ec, 0, SetCharWallHeightOffset, -20.0f, 40.0f, CHARWALL->HeightOffset, "HeightOffset"));
        // STRING: BIONICLE 0x5ccbd0
        eduiMenuAddItem(sub, eduiItemSliderCreate(1, &DAT_006052ec, 0, SetCharWallCamDist, 0.0f, 40.0f, CHARWALL->CamDist, "Cam Dist"));
    }
    eduiMenuAttach(menu, sub);
}

// FUNCTION: BIONICLE 0x44e660
static void cbEdResetLevel(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.SoftReset = 1;
    DAT_0065250c = 50;
    CloseAllMenus = 1;
}

// FUNCTION: BIONICLE 0x44e680
static void cbEdResetToSelectedCheckpoint(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    __declspec(align(16)) NUMTX mtx;

    if (item != NULL) {
        NuMtxCopy(&mtx, NuSpecialGetMtx(&checkpoints[item->uval]));
        if (DAT_00652cbc != NULL) {
            DAT_00652cbc->ResetToMtx(&mtx);
        }
    }
    CloseAllMenus = 1;
}

// FUNCTION: BIONICLE 0x44e6d0
static void cbEdResetCheckpoint(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (item != NULL) {
        DAT_00652cbc->ResetToCheckpoint((int)item->uval, 0);
    }
    CloseAllMenus = 1;
}

// FUNCTION: BIONICLE 0x44e700
static void CreateCheckpointMenu() {
    int i = 0;
    int j;
    int n;

    if (CheckpointMenu == NULL) {
        checkpoint_count = 0;
        memset(checkpoints, 0, sizeof(checkpoints));
        // STRING: BIONICLE 0x5ccc14
        CheckpointMenu = eduiMenuCreate(256, 70, 180, 250, DAT_006524ec, cbEdMenuDestroy, "Reset to checkpoint");
        if (CheckpointMenu != NULL) {
            // STRING: BIONICLE 0x5cc3cc
            checkpoint_count = NuSpecialFindMulti(*(NUGSCN **)(DAT_006509e8 + 0xc), checkpoints, "start", 30, 0);
            for (; i < checkpoint_count; i++) {
                eduiMenuAddItem(CheckpointMenu, eduiItemSelCreate(i, &DAT_006052ec, 0, 0, cbEdResetToSelectedCheckpoint, NuSpecialGetName(&checkpoints[i])));
            }
            j = checkpoint_count;
            // STRING: BIONICLE 0x5ccc0c
            checkpoint_count += NuSpecialFindMulti(*(NUGSCN **)(DAT_006509e8 + 0xc), &checkpoints[j], "section", 30 - j, 0);
            for (; j < checkpoint_count; j++) {
                eduiMenuAddItem(CheckpointMenu, eduiItemSelCreate(i, &DAT_006052ec, 0, 0, cbEdResetToSelectedCheckpoint, NuSpecialGetName(&checkpoints[j])));
                i++;
            }
            if (DAT_006517c0 != NULL) {
                n = *(int *)((char *)DAT_006517c0 + 0xaa4);
                for (j = 0; j < n; j++) {
                    eduiMenuAddItem(CheckpointMenu, eduiItemSelCreate(j, &DAT_006052ec, 0, 0, cbEdResetCheckpoint, *(char **)(*(char **)(*(char **)((char *)DAT_006517c0 + 0xaa8) + j * 0x50 + 0x40) + 0x28)));
                    n = *(int *)((char *)DAT_006517c0 + 0xaa4);
                }
            }
        }
    }
    SetMenu(CheckpointMenu);
}

// FUNCTION: BIONICLE 0x44e8f0
static void CreateResetMenu() {
    if (ResetMenu == NULL) {
        // STRING: BIONICLE 0x5ccc3c
        ResetMenu = eduiMenuCreate(256, 70, 180, 250, DAT_006524ec, cbEdMenuDestroy, "Reset");
        if (ResetMenu != NULL) {
            eduiMenuAddItem(ResetMenu, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, cbEdResetLevel, "Level"));
            // STRING: BIONICLE 0x5ccc28
            eduiMenuAddItem(ResetMenu, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, (eduicb *)CreateCheckpointMenu, "to checkpoint..."));
        }
    }
}

/* The water overrides (PS2: the Water menu); 0 is "unset" until the menu is first built. */
// GLOBAL: BIONICLE 0x6010b8
static int WaterEdFirst = 1;
#define WaterSetOverrides ((void (*)(float, float, float, float))NuEmptyFolded)

// FUNCTION: BIONICLE 0x44e990
static void cbEdWaterSpeed(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.water_speed = ((EDUIITEM_SLIDER *)item)->actval;
    if (WaterEdFirst == 0) {
        WaterSetOverrides(Game.water_speed, 4294967296.0f, 4294967296.0f, 4294967296.0f);
    }
}

// FUNCTION: BIONICLE 0x44e9d0
static void cbEdWaterMovement(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.water_movement = ((EDUIITEM_SLIDER *)item)->actval;
    if (WaterEdFirst == 0) {
        WaterSetOverrides(4294967296.0f, 4294967296.0f, 4294967296.0f, Game.water_movement);
    }
}

// FUNCTION: BIONICLE 0x44ea10
static void cbEdWaterRefraction(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.water_refraction = ((EDUIITEM_SLIDER *)item)->actval;
    if (WaterEdFirst == 0) {
        WaterSetOverrides(4294967296.0f, Game.water_refraction, 4294967296.0f, 4294967296.0f);
    }
}

// FUNCTION: BIONICLE 0x44ea50
static void cbEdWaterSpecular(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.water_specular = ((EDUIITEM_SLIDER *)item)->actval;
    if (WaterEdFirst == 0) {
        WaterSetOverrides(4294967296.0f, 4294967296.0f, Game.water_specular, 4294967296.0f);
    }
}

// FUNCTION: BIONICLE 0x44ea90
static void CreateWaterEdMenu() {
    if (WaterEdMenu == NULL) {
        // STRING: BIONICLE 0x5ccc84
        WaterEdMenu = eduiMenuCreate(256, 10, 250, 400, DAT_006524ec, cbEdMenuDestroy, "Water Overrides");
        if (WaterEdMenu != NULL) {
            // STRING: BIONICLE 0x5ccc78
            eduiMenuAddItem(WaterEdMenu, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdWaterSpeed, 0.0f, 10.0f, Game.water_speed, "Water Speed"));
            // STRING: BIONICLE 0x5ccc68
            eduiMenuAddItem(WaterEdMenu, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdWaterMovement, 0.0f, 10.0f, Game.water_movement, "Water Movement"));
            // STRING: BIONICLE 0x5ccc54
            eduiMenuAddItem(WaterEdMenu, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdWaterRefraction, 0.0f, 100.0f, Game.water_refraction, "Water Refraction"));
            // STRING: BIONICLE 0x5ccc44
            eduiMenuAddItem(WaterEdMenu, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdWaterSpecular, 0.0f, 10.0f, Game.water_specular, "Water Specular"));
        }
        WaterEdFirst = 0;
    }
}

// FUNCTION: BIONICLE 0x44ebc0
static void cbEdFogAlpha(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    char buf[0x40];
    unsigned int hi;

    Game.Fog = ((EDUIITEM_SLIDER *)item)->actval;
    Game.FogColour = ((int)(Game.Fog * 128.0f) << 24) | (Game.FogColour & 0xffffff);
    hi = Game.FogColour >> 16;
    // STRING: BIONICLE 0x5ccc94
    sprintf(buf, "Fog - %d,%d,%d,%d", Game.FogColour & 0xff, (Game.FogColour >> 8) & 0xff, hi & 0xff, (hi >> 8) & 0xff);
    NuStrCpy(FogEdMenu->title, buf);
}

// FUNCTION: BIONICLE 0x44ec50
static void cbEdFogColour(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    char buf[0x40];
    EDUIITEM_COLOURPICK *cp;
    unsigned int c;

    cp = (EDUIITEM_COLOURPICK *)item;
    Game.FogColour = (((((int)(cp->b * 128.0f) & 0xff) | ((int)(Game.Fog * 128.0f) << 8)) << 8 | ((int)(cp->g * 128.0f) & 0xff)) << 8) | ((int)(cp->r * 128.0f) & 0xff);
    c = Game.FogColour >> 16;
    sprintf(buf, "Fog - %d,%d,%d,%d", Game.FogColour & 0xff, (Game.FogColour >> 8) & 0xff, c & 0xff, (c >> 8) & 0xff);
    NuStrCpy(FogEdMenu->title, buf);
}

// FUNCTION: BIONICLE 0x44ed20
static void cbEdFogColourMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *sub;
    EDUIITEM *colour;

    // STRING: BIONICLE 0x5cccb4
    sub = eduiMenuCreate(menu->x + 10, 30, 200, 320, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, "Select colour");
    edui_last_item->text_alignment = 2;
    if (sub != NULL) {
        // STRING: BIONICLE 0x5ccca8
        colour = eduiItemColourPickCreate(0, &DAT_006052ec, cbEdFogColour, "Fog Colour");
        eduiItemColourPickSetRGB(colour, (float)((int)Game.FogColour & 0xff), (float)(((int)Game.FogColour >> 8) & 0xff), (float)(((int)Game.FogColour >> 16) & 0xff));
        eduiMenuAddItem(sub, colour);
        eduiMenuAttach(menu, sub);
    }
}

// FUNCTION: BIONICLE 0x44ede0
static void cbEdFogNear(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.FogNearest = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x44edf0
static void cbEdFogFar(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.FogFarthest = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x44ee00
static void CreateFogEdMenu() {
    char buf[0x40];

    if (FogEdMenu == NULL) {
        // STRING: BIONICLE 0x5ccce4
        FogEdMenu = eduiMenuCreate(10, 10, 250, 200, DAT_006524ec, cbEdMenuDestroy, "Fog");
        if (FogEdMenu != NULL) {
            // STRING: BIONICLE 0x5cccd8
            eduiMenuAddItem(FogEdMenu, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdFogAlpha, 0.0f, 2.0f, Game.Fog, "Fog Alpha"));
            eduiMenuAddItem(FogEdMenu, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, cbEdFogColourMenu, "Fog Colour"));
            // STRING: BIONICLE 0x5ccccc
            eduiMenuAddItem(FogEdMenu, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdFogNear, 0.0f, 1000.0f, Game.FogNearest, "Fog Near"));
            // STRING: BIONICLE 0x5cccc4
            eduiMenuAddItem(FogEdMenu, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdFogFar, 0.1f, 1000.0f, Game.FogFarthest, "Fog Far"));
            sprintf(buf, "Fog - %d,%d,%d,%d", Game.FogColour & 0xff, (Game.FogColour >> 8) & 0xff, (unsigned short)(Game.FogColour >> 16) & 0xff, Game.FogColour >> 24);
            NuStrCpy(FogEdMenu->title, buf);
        }
    }
    SetMenu(FogEdMenu);
}

// FUNCTION: BIONICLE 0x44efb0
static void cbEdBurnoutThreshold(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.BurnoutThreshold = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x44efc0
static void cbEdBurnoutIntensity(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.BurnoutIntensity = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x44efd0
static void CreateBurnoutMenu() {
    if (BurnoutMenu == NULL) {
        // STRING: BIONICLE 0x5ccd20
        BurnoutMenu = eduiMenuCreate(10, 10, 250, 320, DAT_006524ec, cbEdMenuDestroy, "Burnout effect");
        edui_last_item->text_alignment = 2;
        if (BurnoutMenu != NULL) {
            // STRING: BIONICLE 0x5ccd10
            eduiMenuAddItem(BurnoutMenu, eduiItemToggleCreate(0, &DAT_006052ec, Game.BurnoutEnabled, 11, cbEdBurnoutToggle, "Burnout On/Off"));
            edui_last_item->highlight = Game.BurnoutEnabled;
            // STRING: BIONICLE 0x5cccfc
            eduiMenuAddItem(BurnoutMenu, eduiItemSliderCreate(0, &DAT_006052ec, 1, cbEdBurnoutThreshold, 0.0f, 2.0f, Game.BurnoutThreshold, "Burnout threshold"));
            // STRING: BIONICLE 0x5ccce8
            eduiMenuAddItem(BurnoutMenu, eduiItemSliderCreate(0, &DAT_006052ec, 1, cbEdBurnoutIntensity, 0.0f, 1.0f, Game.BurnoutIntensity, "Burnout intensity"));
        }
    }
    SetMenu(BurnoutMenu);
}

// FUNCTION: BIONICLE 0x44f110
static void cbEdTintCol(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIITEM_COLOURPICK *cp;
    int i;
    unsigned int col;
    char buf[0x40];

    cp = (EDUIITEM_COLOURPICK *)item;
    i = (int)item->uval;
    TINTS[i].Col = (((unsigned char)(int)(cp->b * 128.0f) << 8 | (unsigned char)(int)(cp->g * 128.0f)) << 8 | ((int)(cp->r * 128.0f) & 0xff)) | (TINTS[i].Col & 0xff000000);
    col = TINTS[i].Col;
    // STRING: BIONICLE 0x5ccd30
    sprintf(buf, "Tint - %d,%d,%d,%d", col & 0xff, (col >> 8) & 0xff, (col >> 16) & 0xff, col >> 24);
    if (TintMenu != NULL) {
        NuStrCpy(TintMenu->title, buf);
    }
}

// FUNCTION: BIONICLE 0x44f1f0
static void cbEdSetForceDayNight(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.ForceDayNight = (int)((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x44f210
static void cbEdSetSortAlpha(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    *(float *)((char *)DAT_006517c0 + 0x320 + item->uval * 4) = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x44f230
static void cbEdTintStrength(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    TINTS[item->uval].Col = ((int)((EDUIITEM_SLIDER *)item)->actval << 24) | (TINTS[item->uval].Col & 0xffffff);
}

// FUNCTION: BIONICLE 0x44f270
static void cbEdTintBurnout(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    TINTS[item->uval].Burnout = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x44f290
static void cbEdTintMode(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    TINTS[item->mxgroup].Mode = (int)(item->uval + 1);
}

// FUNCTION: BIONICLE 0x44f2b0
static void cbEdTintModeMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *sub;
    int tint;

    tint = (int)item->uval;
    // STRING: BIONICLE 0x5ccd60
    sub = eduiMenuCreate(menu->x + 10, 30, 200, 320, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, "Select blendmode");
    edui_last_item->text_alignment = 2;
    if (sub != NULL) {
        eduiMenuAddItem(sub, eduiItemToggleCreate(0, &DAT_006052ec, TINTS[tint].Mode == 1, (int)(item->uval + 1), cbEdTintMode, "MOD"));
        eduiMenuAddItem(sub, eduiItemToggleCreate(1, &DAT_006052ec, TINTS[tint].Mode == 2, (int)(item->uval + 1), cbEdTintMode, "ADD"));
        eduiMenuAddItem(sub, eduiItemToggleCreate(2, &DAT_006052ec, TINTS[tint].Mode == 3, (int)(item->uval + 1), cbEdTintMode, "SUB"));
        eduiMenuAddItem(sub, eduiItemToggleCreate(3, &DAT_006052ec, TINTS[tint].Mode == 4, (int)(item->uval + 1), cbEdTintMode, "LIGHTEN"));
        eduiMenuAddItem(sub, eduiItemToggleCreate(4, &DAT_006052ec, TINTS[tint].Mode == 5, (int)(item->uval + 1), cbEdTintMode, "DARKEN"));
        eduiMenuAttach(menu, sub);
    }
}

// FUNCTION: BIONICLE 0x44f430
static void cbEdTintColourMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *sub;
    EDUIITEM *colour;
    int tint;
    int col;

    tint = item->mxgroup;
    sub = eduiMenuCreate(menu->x + 10, 30, 200, 320, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, "Select colour");
    edui_last_item->text_alignment = 2;
    if (sub != NULL) {
        // STRING: BIONICLE 0x5ccd74
        colour = eduiItemColourPickCreate(tint, &DAT_006052ec, cbEdTintCol, "TintColour");
        col = TINTS[tint].Col;
        eduiItemColourPickSetRGB(colour, (float)(col & 0xff), (float)((col >> 8) & 0xff), (float)((col >> 16) & 0xff));
        eduiMenuAddItem(sub, colour);
        eduiMenuAttach(menu, sub);
    }
}

// FUNCTION: BIONICLE 0x44f510
static void CreateTintMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    int tint;
    unsigned int col;
    char buf[0x40];

    if (TintMenu == NULL) {
        tint = item->mxgroup;
        // STRING: BIONICLE 0x5ccd8c
        TintMenu = eduiMenuCreate(10, 10, 250, 200, DAT_006524ec, cbEdMenuDestroy, "Screen Tint");
        edui_last_item->text_alignment = 2;
        if (TintMenu != NULL) {
            // STRING: BIONICLE 0x5ccd80
            eduiMenuAddItem(TintMenu, eduiItemSelCreate(1, &DAT_006052ec, 0, tint, cbEdTintColourMenu, "Tint Colour"));
        }
        col = TINTS[tint].Col;
        sprintf(buf, "Tint - %d,%d,%d,%d", col & 0xff, (col >> 8) & 0xff, (col >> 16) & 0xff, col >> 24);
        if (TintMenu != NULL) {
            NuStrCpy(TintMenu->title, buf);
        }
    }
    SetMenu(TintMenu);
}

// FUNCTION: BIONICLE 0x44f640
static void CreateTintSelMenu() {
    int i;
    char buf[0x20];

    if (TintSelMenu == NULL) {
        // STRING: BIONICLE 0x5ccde8
        TintSelMenu = eduiMenuCreate(10, 10, 250, 200, DAT_006524ec, cbEdMenuDestroy, "Screen Tints");
        edui_last_item->text_alignment = 2;
        if (TintSelMenu != NULL) {
            for (i = 0; i < 15; i++) {
                if (TINTS[i].Name != NULL) {
                    // STRING: BIONICLE 0x5ccdd8
                    sprintf(buf, "Blend mode: %s", TINTS[i].Name);
                } else {
                    // STRING: BIONICLE 0x5ccdc8
                    sprintf(buf, "Blend mode: %i", i);
                }
                eduiMenuAddItem(TintSelMenu, eduiItemSelCreate(i, &DAT_006052ec, 0, 0, cbEdTintModeMenu, buf));
                // STRING: BIONICLE 0x5ccdb8
                eduiMenuAddItem(TintSelMenu, eduiItemSliderCreate(i, &DAT_006052ec, 0, cbEdTintStrength, 0.0f, 255.0f, (float)(TINTS[i].Col >> 24), "Tint strength"));
                // STRING: BIONICLE 0x5ccdb0
                eduiItemSliderSetFmt(edui_last_item, "(%.01f)");
                eduiItemSliderSetGranularity(edui_last_item, 1.0f);
                // STRING: BIONICLE 0x5ccda0
                eduiMenuAddItem(TintSelMenu, eduiItemSliderCreate(i, &DAT_006052ec, 0, cbEdTintBurnout, 0.0f, 1.0f, TINTS[i].Burnout, "Burnout Level"));
                eduiItemSliderSetFmt(edui_last_item, "(%.01f)");
                eduiItemSliderSetGranularity(edui_last_item, 1.0f);
                eduiMenuAddItem(TintSelMenu, eduiItemSelCreate(1, &DAT_006052ec, 0, i, CreateTintMenu, "Colour"));
            }
        }
    }
    SetMenu(TintSelMenu);
}

// FUNCTION: BIONICLE 0x44f840
static void CreateVideoPostMenu() {
    if (VideoPostMenu == NULL) {
        // STRING: BIONICLE 0x5cce54
        VideoPostMenu = eduiMenuCreate(10, 10, 250, 300, DAT_006524ec, cbEdMenuDestroy, "Video Post FX");
        if (VideoPostMenu != NULL) {
            // STRING: BIONICLE 0x5cce44
            eduiMenuAddItem(VideoPostMenu, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, (eduicb *)CreateBurnoutMenu, "Burnout Effect"));
            // STRING: BIONICLE 0x5cce30
            eduiMenuAddItem(VideoPostMenu, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, (eduicb *)CreateTintSelMenu, "Edit Tint Screens"));
            eduiMenuAddItem(VideoPostMenu, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, (eduicb *)CreateFogEdMenu, "Fog"));
            if (DAT_006517c0 != NULL) {
                // STRING: BIONICLE 0x5cce18
                eduiMenuAddItem(VideoPostMenu, eduiItemSliderCreate(4, &DAT_006052ec, 1, cbEdSetForceDayNight, -1.0f, 8.0f, -1.0f, "Force Day/NightState"));
                // STRING: BIONICLE 0x5cce10
                eduiMenuAddItem(VideoPostMenu, eduiItemSliderCreate(5, &DAT_006052ec, 1, cbEdSetSortAlpha, 0.05f, 0.95f, *(float *)((char *)DAT_006517c0 + 0x334), "Alpha5"));
                // STRING: BIONICLE 0x5cce08
                eduiMenuAddItem(VideoPostMenu, eduiItemSliderCreate(6, &DAT_006052ec, 1, cbEdSetSortAlpha, 0.05f, 0.95f, *(float *)((char *)DAT_006517c0 + 0x338), "Alpha6"));
                // STRING: BIONICLE 0x5cce00
                eduiMenuAddItem(VideoPostMenu, eduiItemSliderCreate(7, &DAT_006052ec, 1, cbEdSetSortAlpha, 0.05f, 0.95f, *(float *)((char *)DAT_006517c0 + 0x33c), "Alpha7"));
                // STRING: BIONICLE 0x5ccdf8
                eduiMenuAddItem(VideoPostMenu, eduiItemSliderCreate(8, &DAT_006052ec, 1, cbEdSetSortAlpha, 0.05f, 0.95f, *(float *)((char *)DAT_006517c0 + 0x340), "Alpha8"));
            }
        }
    }
}

/* The memory use of one watched area (the item's uval). */
// FUNCTION: BIONICLE 0x44fa40
static void cbEdMemWatch2(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    char buf[0x20];
    EDUIMENU *sub;

    CurrMemWatch = (MEMWATCH *)item->uval;
    if (CurrMemWatch != NULL) {
        // STRING: BIONICLE 0x5cce9c
        sprintf(buf, "Mem for %s", CurrMemWatch->Name);
        sub = eduiMenuCreate(menu->x + 30, menu->y + 30, 250, 250, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, buf);
        if (sub != NULL) {
            // STRING: BIONICLE 0x5cce8c
            sprintf(buf, "Used %1.1fk", (double)((float)CurrMemWatch->MemUsed * 0.0009765625f));
            eduiMenuAddItem(sub, eduiItemSelCreate(0, &DAT_006052ec, 0, 0, NULL, buf))->text_alignment = 0;
            // STRING: BIONICLE 0x5cce7c
            sprintf(buf, "Used %d bytes", CurrMemWatch->MemUsed);
            eduiMenuAddItem(sub, eduiItemSelCreate(0, &DAT_006052ec, 0, 0, NULL, buf))->text_alignment = 0;
            // STRING: BIONICLE 0x5cce70
            sprintf(buf, "Start 0X%X", (unsigned int)CurrMemWatch->Start);
            eduiMenuAddItem(sub, eduiItemSelCreate(0, &DAT_006052ec, 0, 0, NULL, buf))->text_alignment = 0;
            // STRING: BIONICLE 0x5cce64
            sprintf(buf, "Stop 0X%X", (unsigned int)CurrMemWatch->Stop);
            eduiMenuAddItem(sub, eduiItemSelCreate(0, &DAT_006052ec, 0, 0, NULL, buf))->text_alignment = 0;
        }
        eduiMenuAttach(menu, sub);
    }
}

/* The memory watch tree (the item's uval is the first area of a level of the tree). */
// FUNCTION: BIONICLE 0x44fbc0
static void cbEdMemWatch(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    char line[0x80];
    char buf[0x7c];
    MEMWATCH *top;
    MEMWATCH *p;
    EDUIMENU *sub;
    float total;
    float cur;
    float freeMem;
    int used;
    bh_intptr_t prev;
    int d;

    top = (MEMWATCH *)item->uval;
    total = (float)DAT_0064eccc;
    used = 0;
    cur = (float)DAT_0064ecd0->intaddr;
    freeMem = total - cur;
    for (p = top; p != NULL; p = p->Next) {
        used += p->MemUsed;
    }
    if (top->Parent != NULL) {
        // STRING: BIONICLE 0x5ccf5c
        sprintf(line, "%s Size %1.2fM Unnac %1.1fM", top->Parent->Name, (double)((float)used * 9.5367431640625e-07f), (double)((float)(top->Parent->MemUsed - used) * 9.5367431640625e-07f));
    } else {
        // STRING: BIONICLE 0x5ccf34
        sprintf(line, "Size %1.2fM Free %1.2fM Unnac %1.1fM", (double)((float)DAT_0064ecc4 * 9.5367431640625e-07f), (double)(freeMem * 9.5367431640625e-07f), (double)((float)(int)(((DAT_0064ecd0->intaddr - DAT_0064eccc) - used) + DAT_0064ecc4) * 9.5367431640625e-07f));
    }
    if (DAT_0064e074 > 0) {
        // STRING: BIONICLE 0x5ccf1c
        NuStrCat(line, "*** Missing END! ***");
    }
    sub = eduiMenuCreate(menu->x + 30, menu->y + 30, 500, 250, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, line);
    if (sub != NULL) {
        prev = DAT_0064ecc0;
        if (top->Parent != NULL) {
            prev = top->Parent->Start;
        }
        p = top;
        do {
            d = (int)(p->Start - prev);
            if (p->Permanant != 0) {
                // STRING: BIONICLE 0x5ccf18
                sprintf(line, "+");
            } else {
                // STRING: BIONICLE 0x5ccf14
                sprintf(line, "-");
            }
            if (d < 0x41) {
                // STRING: BIONICLE 0x5ccef4
                sprintf(buf, "%s %s [%1.1fk]    Unac{%1.1fk}", line, p->Name, (double)((float)p->MemUsed * 0.0009765625f), (double)((float)d * 0.0009765625f));
            } else {
                // STRING: BIONICLE 0x5ccee4
                sprintf(buf, "%s %s [%1.1fk]", line, p->Name, (double)((float)p->MemUsed * 0.0009765625f));
            }
            if (p->Child != NULL) {
                // STRING: BIONICLE 0x5cced8
                sprintf(line, "(more) %s", buf);
                eduiMenuAddItem(sub, eduiItemSelCreate((bh_uintptr_t)p->Child, &DAT_006052ec, 0, 0, cbEdMemWatch, line))->text_alignment = 0;
            } else {
                eduiMenuAddItem(sub, eduiItemSelCreate((bh_uintptr_t)p, &DAT_006052ec, 0, 0, cbEdMemWatch2, buf))->text_alignment = 0;
            }
            prev = p->Stop;
            p = p->Next;
        } while (p != NULL);
        if (top->Parent != NULL) {
            // STRING: BIONICLE 0x5ccec8
            sprintf(line, "Unac{%1.1fk}", (double)((float)(unsigned int)(top->Parent->Stop - prev) * 0.0009765625f));
        } else {
            // STRING: BIONICLE 0x5ccea8
            sprintf(line, "Free [%1.1fk]    Unac{%1.1fk}", (double)(freeMem * 0.0009765625f), (double)((float)(unsigned int)(DAT_0064ecd0->intaddr - prev) * 0.0009765625f));
        }
        eduiMenuAddItem(sub, eduiItemSelCreate(0, &DAT_006052ec, 0, 0, cbEdMemWatch2, line))->text_alignment = 0;
    }
    eduiMenuAttach(menu, sub);
}

/* Callbacks that open a menu. */
// FUNCTION: BIONICLE 0x44ff20
static void cbEdGameFlags() {
    EdGameFlagsCreate();
    SetMenu(GameFlagsMenu);
}

// FUNCTION: BIONICLE 0x44ff60
static void cbEdResetMenu() {
    CreateResetMenu();
    SetMenu(ResetMenu);
}

// FUNCTION: BIONICLE 0x44ffa0
static void cbEdVideoPostMenu() {
    CreateVideoPostMenu();
    SetMenu(VideoPostMenu);
}

// FUNCTION: BIONICLE 0x44ffe0
static void cbEdWaterEdMenu() {
    CreateWaterEdMenu();
    SetMenu(WaterEdMenu);
}

// GLOBAL: BIONICLE 0x60598c
float DAT_0060598c = 1.5f;

// FUNCTION: BIONICLE 0x450020
static void cbEdSetInvulnTime(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0060598c = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x450030
static void cbEdSetGoldRegenSpeed(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.GoldRegenSpeed = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x450040
static void cbEdSetRespawnPickupTime(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.PickupRespawnTime = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x450050
static void cbEdSetShootablePickupTime(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    Game.ShootableRespawnTime = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x450060
static void cbEdControlMethod(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *sub;

    // STRING: BIONICLE 0x5cd03c
    sub = eduiMenuCreate(menu->x + 30, menu->y + 30, 240, 320, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, "Control");
    if (sub != NULL) {
        // STRING: BIONICLE 0x5cd028
        eduiMenuAddItem(sub, eduiItemToggleCreate(1, &DAT_006052ec, Game.OverrideHaloScale, 1, cbEdHaloScaleOverrideToggle, "Override HaloScale"));
        // STRING: BIONICLE 0x5cd01c
        eduiMenuAddItem(sub, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdSetHaloScaleX, 0.0f, 10.0f, Game.OverrideHaloScaleX, "HaloScale X"));
        // STRING: BIONICLE 0x5cd010
        eduiMenuAddItem(sub, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdSetHaloScaleY, 0.0f, 10.0f, Game.OverrideHaloScaleY, "HaloScale Y"));
        // STRING: BIONICLE 0x5ccffc
        eduiMenuAddItem(sub, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdSetInvulnTime, 0.0f, 10.0f, DAT_0060598c, "Player invuln time"));
        if (Game.GenFlags[0x7f] != 0) {
            // STRING: BIONICLE 0x5ccfe8
            eduiMenuAddItem(sub, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdSetGoldRegenSpeed, 0.0f, 30.0f, Game.GoldRegenSpeed, "Gold Regen Speed"));
            // STRING: BIONICLE 0x5ccfd4
            eduiMenuAddItem(sub, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdSetRespawnPickupTime, 0.0f, 30.0f, Game.PickupRespawnTime, "RespawnPickupTime"));
            // STRING: BIONICLE 0x5ccfc0
            eduiMenuAddItem(sub, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdSetShootablePickupTime, 0.0f, 30.0f, Game.ShootableRespawnTime, "ShootablePickupTime"));
        }
        // STRING: BIONICLE 0x5ccfa8
        eduiMenuAddItem(sub, eduiItemToggleCreate(1, &DAT_006052ec, Game.OverrideTargetScale, 1, cbEdTargetScaleOverrideToggle, "Override TargetScale"));
        // STRING: BIONICLE 0x5ccf98
        eduiMenuAddItem(sub, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdSetTargetScaleX, -20.0f, 40.0f, Game.OverrideTargetScaleX, "TargetScale X"));
        // STRING: BIONICLE 0x5ccf88
        eduiMenuAddItem(sub, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdSetTargetScaleY, -20.0f, 40.0f, Game.OverrideTargetScaleY, "TargetScale Y"));
        // STRING: BIONICLE 0x5ccf78
        eduiMenuAddItem(sub, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdSetTargetScaleZ, -20.0f, 40.0f, Game.OverrideTargetScaleZ, "TargetScale Z"));
    }
    eduiMenuAttach(menu, sub);
}

/* The weapon config menu: picks a weapon by name and edits the current attributes. */
// FUNCTION: BIONICLE 0x4502c0
static void cbEdWeaponSelect(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIITEM *it;
    weapattrib_s *wa;
    unsigned int t;

    wa = CurrWeapAttrib;
    t = (unsigned int)item->uval;
    wa->BulletType = t;
    wa->BulletTypeName = WeaponManager::BulletDefs[t].Name;
    for (it = menu->top; it != NULL; it = it->succ) {
        it->highlight = 0;
    }
    item->highlight = 1;
    NuStrCpy(menu->title, wa->BulletTypeName);
    NuStrCpy(menu->parent->top->txt, CurrWeapAttrib->BulletTypeName);
}

// FUNCTION: BIONICLE 0x450330
static void cbEdWeaponList(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *sub;
    EDUIITEM *it;
    int i;
    int same;

    sub = eduiMenuCreate(menu->x + 30, menu->y + 30, 240, 240, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, BigBlankName);
    NuStrCpy(sub->title, CurrWeapAttrib->BulletTypeName);
    for (i = 0; i < WeaponManager::NumBulletTypes; i++) {
        same = NuStrICmp(WeaponManager::BulletDefs[i].Name, CurrWeapAttrib->BulletTypeName) == 0;
        it = eduiMenuAddItem(sub, eduiItemSelCreate(i, &DAT_006052ec, same, 0, cbEdWeaponSelect, WeaponManager::BulletDefs[i].Name));
        if (same) {
            sub->curr = it;
        }
    }
    eduiMenuAttach(menu, sub);
}

// FUNCTION: BIONICLE 0x450400
static void cbEdSetWeaponHeat(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    CurrWeapAttrib->NewHeat[0] = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x450420
static void cbEdSetWeaponCool(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    CurrWeapAttrib->Cool = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x450440
static void cbEdSetWeaponDelay(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    CurrWeapAttrib->NewFireDelay[0] = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x450460
static void cbEdSetWeaponSpread(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    CurrWeapAttrib->Spread = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x450480
static void cbEdSetWeaponMagnify(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    CurrWeapAttrib->Magnify = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x4504a0
static void cbEdSetWeaponShots(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    CurrWeapAttrib->ShotsPerRound = (int)((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x4504c0
static void cbEdWeaponConfig(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    CHARACTERATTRIB *def;
    EDUIMENU *sub;
    EDUIITEM *it;

    if (DAT_00652cbc != NULL) {
        def = DAT_00652cbc->GetCharacterFromSlot(DAT_00652cbc->CurrentCharacterSlot);
        if (def != NULL) {
            CurrWeapAttrib = (weapattrib_s *)((char *)def + TheProfile.GetToaWeaponLevel(DAT_00652cbc->CurrentCharacterSlot) * 0x130 + 0x2b0);
            if (CurrWeapAttrib != NULL) {
                if (CurrWeapAttrib->CharDef != NULL) {
                    sub = eduiMenuCreate(menu->x + 30, menu->y + 30, 240, 320, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, (char *)(((WEAPNAMEINFO *)CurrWeapAttrib->CharDef)->NameOffset + ((WEAPNAMEINFO *)CurrWeapAttrib->CharDef)->Base));
                } else {
                    sub = eduiMenuCreate(menu->x + 30, menu->y + 30, 240, 320, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, def->Name);
                }
                if (sub != NULL) {
                    it = eduiMenuAddItem(sub, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, cbEdWeaponList, BigBlankName));
                    if (it != NULL) {
                        NuStrCpy(it->txt, CurrWeapAttrib->BulletTypeName);
                    }
                    // STRING: BIONICLE 0x5cd074
                    eduiMenuAddItem(sub, eduiItemSliderCreate(1, &DAT_006052ec, 1, cbEdSetWeaponHeat, 0.0f, 1.0f, CurrWeapAttrib->NewHeat[0], "Heat"));
                    // STRING: BIONICLE 0x5cd06c
                    eduiMenuAddItem(sub, eduiItemSliderCreate(1, &DAT_006052ec, 1, cbEdSetWeaponCool, 0.0f, 20.0f, CurrWeapAttrib->Cool, "Cool"));
                    // STRING: BIONICLE 0x5cd064
                    eduiMenuAddItem(sub, eduiItemSliderCreate(1, &DAT_006052ec, 1, cbEdSetWeaponDelay, 0.0f, 5.0f, CurrWeapAttrib->NewFireDelay[0], "Delay"));
                    // STRING: BIONICLE 0x5cd05c
                    eduiMenuAddItem(sub, eduiItemSliderCreate(1, &DAT_006052ec, 1, cbEdSetWeaponSpread, 0.0f, 0.5f, CurrWeapAttrib->Spread, "Spread"));
                    // STRING: BIONICLE 0x5cd054
                    eduiMenuAddItem(sub, eduiItemSliderCreate(1, &DAT_006052ec, 1, cbEdSetWeaponMagnify, 0.0f, 20.0f, CurrWeapAttrib->Magnify, "Magnify"));
                    // STRING: BIONICLE 0x5cd044
                    eduiMenuAddItem(sub, eduiItemSliderCreateInt(1, &DAT_006052ec, 1, cbEdSetWeaponShots, 0, 10, CurrWeapAttrib->ShotsPerRound, "Shots Per Round"));
                }
                eduiMenuAttach(menu, sub);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x450710
static void cbEdCutscenePlay(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    CUTSCENE *cs;

    if (theCutSceneManager != NULL) {
        cs = theCutSceneManager->Find((unsigned int)item->uval);
        theCutSceneManager->Play(cs, 0, 1, 0, 1, 0, 0, -1, 0, 0);
        CloseAllMenus = 1;
    } else {
        // STRING: BIONICLE 0x5cd07c
        eduiCreateMessageMenu(menu, "CutSceneManager Not Active", 1);
    }
}

// FUNCTION: BIONICLE 0x450770
static void cbEdCutsceneTime(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    CUTSCENE *cs;

    if (theCutSceneManager != NULL) {
        cs = theCutSceneManager->Find((unsigned int)item->uval);
        if (cs != NULL) {
            cs->Time = cs->Data->Duration * ((EDUIITEM_SLIDER *)item)->val;
        }
    }
}

// FUNCTION: BIONICLE 0x4507a0
static void cbEdCutscenePick(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    CUTSCENE *cs;
    EDUIMENU *sub;

    if (theCutSceneManager != NULL) {
        cs = theCutSceneManager->Find((unsigned int)item->uval);
        if (cs != NULL) {
            sub = eduiMenuCreate(menu->x + 30, menu->y + 30, 240, 320, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, cs->Name);
            if (sub != NULL) {
                if (cs->Cinematic != 0) {
                    // STRING: BIONICLE 0x5cd0cc
                    eduiMenuAddItem(sub, eduiItemSelCreate(item->uval, &DAT_006052ec, 0, 0, cbEdCutscenePlay, "Play"));
                } else {
                    theCutSceneManager->Play(cs, 0, 1, 0, 1, 0, 0, -1, 0, 0);
                    // STRING: BIONICLE 0x5cd0bc
                    eduiMenuAddItem(sub, eduiItemSliderCreate(item->uval, &DAT_006052ec, 0, cbEdCutsceneTime, 0.0f, instNuGCutSceneTotalTime((struct instNUGCUTSCENE_s *)cs), 0.0f, "Time Slider (s)"));
                }
                eduiMenuAttach(menu, sub);
            } else {
                // STRING: BIONICLE 0x5cd098
                eduiCreateMessageMenu(menu, "Cannot create cutscene play menu", 1);
            }
        }
    } else {
        eduiCreateMessageMenu(menu, "CutSceneManager Not Active", 1);
    }
}

/* Renders the debug menu. */
// (the EDREG's Render, below)

// FUNCTION: BIONICLE 0x4508d0
static void EdGameChangesRender() {
    if (ActiveMenu != NULL) {
        eduiMenuRender(ActiveMenu);
    }
}



extern "C" int DAT_006c95d8;
extern "C" int DAT_006c957c;
extern int gui_input_blocked_65251c;
extern GUIWindow *DAT_0064e050;
extern "C" void PcInput_SetKeyboardUiOverride(int value);
extern "C" void DebrisSetSeed(unsigned int seed);
extern "C" void DebFreeAllCreatedEffects(void);
extern "C" void DebFreeAllChunksInstantly(void);
void ResetThings();
extern "C" {
struct MENU;
MENU *NewMenu(int menucode, int y, int level);
int MenuInMemoryCard(void);
}

// FUNCTION: BIONICLE 0x4508f0
void GameSystem::MonitorHardwareTRC(NUPAD *JPad) {
    TheProfile.ProcessHardware(JPad);
    switch (HardwareCheckState) {
    case 1:
        HardwareCheckState = 2;
        break;
    case 2:
        BlockXButtonTillReleased = 0;
        HardwareCheckState = 3;
        break;
    case 3:
        HardwareCheckState = 4;
        break;
    case 4:
        if (StringsLoaded != 0) {
            TheProfile.OkToCheckHardware = 1;
            HardwareCheckState = 5;
        }
        break;
    case 5:
        if (TheProfile.HardwareCheckCompleted() != 0) {
            HardwareCheckState = 6;
        }
        break;
    case 6:
        HardwareCheckState = 7;
        break;
    }
    if (HardwareCheckState >= 3) {
        if ((DAT_006517c0 == NULL || DAT_006517c0->LevelComplete(NULL, 0, 1) == 0) && (DAT_00652cbc == NULL || *(float *)((char *)DAT_00652cbc + 0x12f8) == 0.0f) && (CanPause() == 0 || InOptionsMenu == 0) && BlockXButtonTillReleased == 0) {
            TheProfile.BlockingMenuInProgress();
        }
        BlockXButtonTillReleased = 0;
    }
    if (HardwareCheckState == 7) {
        if (((CanPause() != 0 && InOptionsMenu != 0) || BlockXButtonTillReleased != 0 || TheProfile.BlockingMenuInProgress() != 0) && DAT_006c95d8 != 0 && DAT_006c957c != 0 && MenuInMemoryCard() == 0) {
            NewMenu(0x3f3, 0, -1);
        }
    }
}

// FUNCTION: BIONICLE 0x450a80
void GameSystem::Process() {
    PcInput_SetKeyboardUiOverride((Field3c0 != 0 || (DAT_0064dc44 != NULL && (((char *)DAT_0064dc44)[0x3a8] & 8) != 0)) ? 1 : 0);
    if (Game.GenFlags[0xa8] != 0 && Game.LevelTime > 2.0f && DAT_0064dc44 == NULL) {
        Game.GenFlags[0x4b] = 1;
    }
    IsOnStatusScreen = 0;
    if (gui_input_blocked_65251c == 0 && Game.Field3c0 == 0) {
        LevelTime = FRAMETIME + LevelTime;
    }
    GlobalTime = FRAMETIME + GlobalTime;
    if (LevelTime > 1.0f && Game.QuitLevelTimer == 0 && LevelTime < 1.5f) {
        Game.FrontEndEnterLocation = 0;
    }
    if (QuitLevelTimer != 0) {
        NuEmptyFolded();
        QuitLevelTimer--;
        if (QuitLevelTimer == 0) {
            QuitLevelNow = 1;
        }
    }
    if (CameraShake > 0.0f) {
        CameraShake = CameraShake - 0.05f;
    }
    if (CameraShake < 0.001f) {
        CameraShake = 0;
    }
    if (Game.GenFlags[0x2c] != 0 && Game.Field3d8 != 0) {
        if (ProcessTimer(Game.Field3d4) != 0) {
            Game.ExitGame(0);
        }
        if (DAT_0064e050 == NULL) {
            theGuiMaker->CloseAllWindowsImmediately(NULL);
            // STRING: BIONICLE 0x5cd0d8
            DAT_0064e050 = theGuiMaker->FindWindow("Demo_Screen", 1);
        }
        if ((*(unsigned char *)((char *)DAT_0064e050 + 0x58) & 1) == 0) {
            DAT_0064e050->Activate(1);
        }
    }
}

/* The windows Reset looks up (PS2: OptionsWindowMain...; the last three are the PC's). */
// GLOBAL: BIONICLE 0x64e02c
static GUIWindow *OptionsWindowMain;
// GLOBAL: BIONICLE 0x64e030
static GUIWindow *OptionsWindowScreenAdjust;
// GLOBAL: BIONICLE 0x64e034
static GUIWindow *InfoScreenWindow;
// GLOBAL: BIONICLE 0x64e038
static GUIWindow *DemoPanScreenWindow;
// GLOBAL: BIONICLE 0x64e03c
static GUIWindow *DemoPanScreenWindow2;
// GLOBAL: BIONICLE 0x64e040
static GUIWindow *DemoPanScreenWindow3;
// GLOBAL: BIONICLE 0x64e044
static GUIWindow *DemoPanScreenWindow4;
// GLOBAL: BIONICLE 0x64e048
static GUIWindow *PCOptionsWindow;
// GLOBAL: BIONICLE 0x64e04c
static GUIWindow *ControlConfigWindow;
// GLOBAL: BIONICLE 0x601058
static int qseed = 1;
// GLOBAL: BIONICLE 0x64e060
static int ValidFirst;

// FUNCTION: BIONICLE 0x450c30
void GameSystem::Reset() {
    IgnoreDiffRemap = 0;
    PadAnalogueIgnoreState[0] = 1;
    PadAnalogueIgnoreState[1] = 1;
    LastAnaloguePadStoreVals[0][0] = 0;
    LastAnaloguePadStoreVals[0][1] = 0;
    LastAnaloguePadStoreVals[1][0] = 0;
    LastAnaloguePadStoreVals[1][1] = 0;
    srand(0);
    qrand_seed = 0x3039;
    NuRandSeed(0);
    DebrisSetSeed(0);
    NuRandSetSeed(NULL, 0);
    ValidFirst = 0;
    qseed = 0;
    IntoLevelTime = 0.0f;
    LevelTime = 0;
    CameraShake = 0;
    RecIndx = 0;
    RecActive = 1;
    GameDebug.Reset();
    if (OptionsWindowMain == NULL) {
        // STRING: BIONICLE 0x5cd150
        OptionsWindowMain = theGuiMaker->FindWindow("OptionsMenu", 1);
    }
    if (OptionsWindowScreenAdjust == NULL) {
        // STRING: BIONICLE 0x5cd140
        OptionsWindowScreenAdjust = theGuiMaker->FindWindow("AdjustScreen", 1);
    }
    SpinnerAngle = 0;
    if (GenFlags[0x4d] != 0) {
        QuitFlag3c8 = 0;
    }
    if (GenFlags[0x2c] != 0) {
        DemoPan = 1;
        if (DemoPanScreenWindow != NULL) {
            DemoPan = 2;
            DemoPanScreenWindow = NULL;
            return;
        }
        theGuiMaker->CloseAllWindowsImmediately(NULL);
        // STRING: BIONICLE 0x5cd134
        InfoScreenWindow = theGuiMaker->FindWindow("Guur_vezok", 1);
        // STRING: BIONICLE 0x5cd124
        DemoPanScreenWindow = theGuiMaker->FindWindow("DemoMainMenu", 1);
        if (DemoPanScreenWindow != NULL) {
            DemoPanScreenWindow->Activate(1);
        } else {
            DemoPan = 2;
        }
    } else if (QuitFlag3c8 != 0) {
        DemoPan = 1;
        // STRING: BIONICLE 0x5cae50
        DemoPanScreenWindow = theGuiMaker->FindWindow("MainMenu", 1);
        // STRING: BIONICLE 0x5cd118
        DemoPanScreenWindow2 = theGuiMaker->FindWindow("MainMenu2", 1);
        // STRING: BIONICLE 0x5cd108
        DemoPanScreenWindow3 = theGuiMaker->FindWindow("MainMenuExtras", 1);
        DemoPanScreenWindow4 = theGuiMaker->FindWindow("OptionsMenu", 1);
        // STRING: BIONICLE 0x5cd0fc
        PCOptionsWindow = theGuiMaker->FindWindow("PCOptions", 1);
        // STRING: BIONICLE 0x5cd0ec
        ControlConfigWindow = theGuiMaker->FindWindow("ControlConfig", 1);
        if (QuitFlag3c8 == 2 && DemoPanScreenWindow2 != NULL) {
            DemoPanScreenWindow2->Activate(1);
        } else if (QuitFlag3c8 != 0 && DemoPanScreenWindow != NULL) {
            // STRING: BIONICLE 0x5cd0e4
            if (theGuiMaker->FindWindow("LegalPC", 1) != NULL) {
                theGuiMaker->FindWindow("LegalPC", 1)->ActivateWithoutAnim(0);
            }
            DemoPanScreenWindow->Activate(1);
        } else {
            DemoPan = 2;
        }
    }
    ResetThings();
    GenFlags[0x4c] = 0;
    LastLevelCompleted = 0;
    LastLevelPlayed = 0;
    ForcePlayerOpponent = 0;
    DebFreeAllCreatedEffects();
    DebFreeAllChunksInstantly();
}

// FUNCTION: BIONICLE 0x451b40
void GameSystem::LoadLoadingScreen1(char *FileName, bh_intptr_t a5, VARIPTR *Pntr, int Size) {
    char *Table[1];

    Table[0] = FileName;
    LoadLoadingScreen(Table, LoadingScreenMtl, LoadingScreenTexId, 1, a5, Pntr, Size, &LoadingScreenBufferStart, &LoadingScreenBufferEnd, &LoadingMasksPntr);
}

// FUNCTION: BIONICLE 0x451b90
void GameSystem::LoadLoadingMasks(bh_intptr_t a5, VARIPTR *Pntr, int Size) {
    char *Table[6];
    char files[6][64];
    int i;
    int CannisterChar;

    for (i = 0; i < 4; i++) {
        // STRING: BIONICLE 0x5cd278
        sprintf(files[i], "unlock\\imgs\\mask_%i.pnt", Game.LevelMaskIds[i] + 1);
        Table[i] = files[i];
    }
    // STRING: BIONICLE 0x5cd260
    sprintf(files[4], "unlock\\imgs\\char_%i.pnt", Game.LevelsAvailable->UnlockBonusId[Game.LastLevelPlayed] + 1);
    Table[4] = files[4];
    CannisterChar = Game.LevelsAvailable->UnlockCharId[Game.LastLevelPlayed];
    if (CannisterChar != -1) {
        sprintf(files[5], "unlock\\imgs\\char_%i.pnt", CannisterChar + 1);
        Table[5] = files[5];
    } else {
        // STRING: BIONICLE 0x5cad2c
        sprintf(files[5], " ");
        Table[5] = files[5];
    }
    LoadLoadingScreen(Table, LoadingMasksMtl, LoadingMasksTexId, 6, a5, Pntr, Size, &LoadingMasksStart, &LoadingMasksEnd, &LoadingMasksPntr);
}

// FUNCTION: BIONICLE 0x451cc0
void GameSystem::RemoveTempOnly() {
    MemWatchResetToPermMem();
    RemoveTemporaryThings();
    if (theGuiMaker != NULL) {
        theGuiMaker->UnloadDataSet(1);
    }
    NumPortalRooms = 0;
    PortalRoomList[0] = NULL;
}

// FUNCTION: BIONICLE 0x451cf0
void GameSystem::AddOnceOnly(VARIPTR *Pntr, VARIPTR *End) {
    // STRING: BIONICLE 0x5cd2a0
    Game.MemWatchStart("Evreser");
    bh_intptr_t start = Pntr->intaddr;
    Pntr->intaddr = ReserveMemSize + start;
    DAT_0064dd48 = start;
    Game.MemWatchStop();
    // STRING: BIONICLE 0x5cd290
    Game.MemWatchStart("Asses Levels");
    LevelsAvailable = (LEVELSAVAIL *)AssesAllAvailableLevels(Pntr, *End);
    Game.MemWatchStop();
    LevelSlotToLoad = FindLevelSlotByName(LevelName);
    AddOnceOnlyThings(Pntr, End);
    MemWatchMemPermanent = 0;
}

// FUNCTION: BIONICLE 0x451d80
void GameSystem::AddLevelOnly(VARIPTR *Pntr, VARIPTR *End) {
    IntoLevelTime = 0.0f;
    if (DAT_006518d8 == 0) {
        DAT_006518d8 = 2;
    }
    while (DAT_006518d8 < 5 || ScriptPrint != 0) {
        Sleep(10);
    }
    DAT_006518d8 = 0x65;
    DumpLoadingScreen(End, LevelsAvailable->AllMem[LevelsAvailable->CurrentLevelSlot], 8, LoadingScreenTexId, LoadingScreenMtl, (int *)&LoadingScreenBufferStart, &LoadingScreenBufferEnd);
    DAT_006518d8 = 0x66;
    DumpLoadingScreen(End, LevelsAvailable->AllMem[LevelsAvailable->CurrentLevelSlot], 4, LoadingMasksTexId, LoadingMasksMtl, (int *)&LoadingMasksStart, &LoadingMasksEnd);
    DAT_006518d8 = 0x67;
    // STRING: BIONICLE 0x5cd2a8
    Game.MemWatchStart("RoomVisList");
    SetupRoomVisList(Pntr, End);
    Game.MemWatchStop();
    DAT_006518d8 = 0x68;
    AddLevelOnlyThings(Pntr, End);
    DAT_006518d8 = 0x69;
    DumpLoadingScreen(End, 1, 8, LoadingScreenTexId, LoadingScreenMtl, (int *)&LoadingScreenBufferStart, &LoadingScreenBufferEnd);
    DAT_006518d8 = 0x6a;
    DumpLoadingScreen(End, 1, 6, LoadingMasksTexId, LoadingMasksMtl, (int *)&LoadingMasksStart, &LoadingMasksEnd);
    DAT_006518d8 = 0x6b;
}

// FUNCTION: BIONICLE 0x451ef0
void fnGetParamInfo(int id, char **name, float **ptr) {
    Game.GetParamInfo(id, name, ptr);
}

// FUNCTION: BIONICLE 0x451f10
int fnGetNumParams() {
    int n;
    PARAMENTRY *p;

    n = 0;
    for (p = GameParamTable; p->name != NULL; p++) {
        n++;
    }
    return n;
}

/* The cutscenes the level's script defines (the cinematic ones). */
// FUNCTION: BIONICLE 0x451f30
static void cbEdCutsceneCinematic(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *sub;
    CUTSCENENODE *node;
    CUTSCENE *cs;
    CUTSCENELIST *list;

    if (theCutSceneManager != NULL) {
        // STRING: BIONICLE 0x5cd2b4
        sub = eduiMenuCreate(menu->x + 30, menu->y + 10, 240, 320, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, "Cinematic Cutscenes");
        if (sub != NULL) {
            list = *(CUTSCENELIST **)(DAT_006509e8 + 0xc78);
            if (list != NULL && list->First != NULL) {
                for (node = list->First; node != NULL; node = node->Next) {
                    cs = theCutSceneManager->Find((unsigned int)node);
                    if (cs != NULL && cs->Cinematic != 0) {
                        eduiMenuAddItem(sub, eduiItemSelCreate((bh_uintptr_t)node, &DAT_006052ec, 0, 0, cbEdCutscenePick, cs->Name));
                    }
                }
            } else {
                eduiMenuAddItem(sub, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, cbEdCutscenePick, "None"));
            }
        }
        eduiMenuAttach(menu, sub);
    }
}

/* ... and the incidental ones. */
// FUNCTION: BIONICLE 0x452020
static void cbEdCutsceneIncidental(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *sub;
    CUTSCENENODE *node;
    CUTSCENE *cs;
    CUTSCENELIST *list;
    int none;

    none = 1;
    if (theCutSceneManager != NULL) {
        // STRING: BIONICLE 0x5cd2c8
        sub = eduiMenuCreate(menu->x + 30, menu->y + 10, 240, 320, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, "Incidental Cutscenes");
        if (sub != NULL) {
            list = *(CUTSCENELIST **)(DAT_006509e8 + 0xc78);
            if (list != NULL) {
                for (node = list->First; node != NULL; node = node->Next) {
                    cs = theCutSceneManager->Find((unsigned int)node);
                    if (cs != NULL && cs->Cinematic == 0) {
                        eduiMenuAddItem(sub, eduiItemSelCreate((bh_uintptr_t)node, &DAT_006052ec, 0, 0, cbEdCutscenePick, cs->Name));
                        none = 0;
                    }
                }
            }
        }
        if (none != 0) {
            eduiMenuAddItem(sub, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, cbEdCutscenePick, "None"));
        }
        eduiMenuAttach(menu, sub);
    }
}

// FUNCTION: BIONICLE 0x452110
static void cbEdCutscenePickType(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *sub;

    if (theCutSceneManager != NULL) {
        // STRING: BIONICLE 0x5cd2f8
        sub = eduiMenuCreate(menu->x + 30, menu->y + 10, 240, 320, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, "Cutscene type");
        if (sub != NULL) {
            // STRING: BIONICLE 0x5cd2ec
            eduiMenuAddItem(sub, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, cbEdCutsceneCinematic, "Cinematic"));
            // STRING: BIONICLE 0x5cd2e0
            eduiMenuAddItem(sub, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, cbEdCutsceneIncidental, "Incidental"));
        }
        eduiMenuAttach(menu, sub);
    }
}

// FUNCTION: BIONICLE 0x4521b0
static void EdGameChangesCreate() {
    if (GameChangesMenu == NULL) {
        // STRING: BIONICLE 0x5cc85c
        GameChangesMenu = eduiMenuCreate(70, 70, 180, 320, DAT_006524ec, cbEdMenuDestroy, "Game Changes");
        if (GameChangesMenu != NULL) {
            if (GameDebug.Enabled != 0) {
                eduiMenuAddItem(GameChangesMenu, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, (eduicb *)cbEdResetMenu, "Reset"));
                // STRING: BIONICLE 0x5cd354
                eduiMenuAddItem(GameChangesMenu, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, cbEdGameChangeLevel, "Change Level"));
                eduiMenuAddItem(GameChangesMenu, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, (eduicb *)cbEdGameFlags, "Game Flags"));
                eduiMenuAddItem(GameChangesMenu, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, ProfileMenu, "Profile"));
                if (DAT_0064dc44 != NULL && CHARWALL != NULL) {
                    eduiMenuAddItem(GameChangesMenu, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, CharWallConfigMenu, "Char Wall Config"));
                }
                // STRING: BIONICLE 0x5cd348
                eduiMenuAddItem(GameChangesMenu, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, (eduicb *)cbEdVideoPostMenu, "Video Post"));
                // STRING: BIONICLE 0x5cd338
                eduiMenuAddItem(GameChangesMenu, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, (eduicb *)cbEdWaterEdMenu, "Water Override"));
                if (Game.MemoryWatchFirst != NULL) {
                    // STRING: BIONICLE 0x5cd32c
                    eduiMenuAddItem(GameChangesMenu, eduiItemSelCreate((bh_uintptr_t)Game.MemoryWatchFirst, &DAT_006052ec, 0, 0, cbEdMemWatch, "Mem Watch"));
                }
                eduiMenuAddItem(GameChangesMenu, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, cbEdControlMethod, "Control"));
                // STRING: BIONICLE 0x5cd31c
                eduiMenuAddItem(GameChangesMenu, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, cbEdWeaponConfig, "Weapon Config"));
                // STRING: BIONICLE 0x5cd308
                eduiMenuAddItem(GameChangesMenu, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, cbEdCutscenePickType, "Cutscene Preview"));
            } else {
                eduiMenuAddItem(GameChangesMenu, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, (eduicb *)cbEdResetMenu, "Reset"));
                eduiMenuAddItem(GameChangesMenu, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, cbEdGameChangeLevel, "Change Level"));
                eduiMenuAddItem(GameChangesMenu, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, cbEdMemWatch, "Mem Watch"));
            }
        }
    }
}

// FUNCTION: BIONICLE 0x452420
static int EdGameChangesProc(float frametime, NUPAD *pad) {
    EdGameChangesCreate();
    if (ActiveMenu == NULL) {
        ActiveMenu = GameChangesMenu;
    }
    if (ActiveMenu != NULL) {
        eduiMenuProcess(ActiveMenu, frametime, pad);
    }
    if (CloseAllMenus != 0) {
        KillAllMenus();
        CloseAllMenus = 0;
        return 2;
    }
    return ActiveMenu == NULL;
}

/* The game's editor registration. */
// GLOBAL: BIONICLE 0x6010c0
EDREG EdGameChangesDesc = {NULL, NULL, "Game Changes", NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0x6e686367, EdGameChangesProc, EdGameChangesRender, 0};

/* The vtable (one entry: the destructor at 0x44b390). */
// GLOBAL: BIONICLE 0x5cc8b8
void *GameSystemVtbl[1] = {NULL};

/* The pad-recording buffer and generic flags the constructor points the object at. */
// GLOBAL: BIONICLE 0x64dd50
static char InitGenFlags_Buffer[200];

// FUNCTION: BIONICLE 0x452480
GameSystem::GameSystem() {
    int i;
    int j;

    vptr = GameSystemVtbl;
    HardwareCheckState = 0;
    BlockXButtonTillReleased = 0;
    GenFlagCount = MaxGenFlag() + 1;
    GenFlags = InitGenFlags_Buffer;
    memset(InitGenFlags_Buffer, 0, sizeof(InitGenFlags_Buffer));
    Game.GenFlags[0x10] = 0;
    PickupRespawnTime = 15.0f;
    ShootableRespawnTime = 15.0f;
    GoldRegenSpeed = 5.0f;
    ParticleThinning = 0;
    MemoryWatchCurrent = NULL;
    MemoryWatchFirst = NULL;
    MemWatchMemPermanent = 1;
    for (i = 0; i < 32; i++) {
        for (j = 0; j < 3; j++) {
            CreatureDiffLevels[i][j][0] = 0;
            CreatureDiffLevels[i][j][1] = 1;
        }
    }
    for (i = 0; i < 18; i++) {
        CreatureDiffRemaps[i] = 0;
    }
    NumShotsFired = 0;
    NumLegoFired = 0;
    BurnoutIntensity = 0;
    CameraShake = 0;
    IntoLevelTime = 0.0f;
    MouseLook = 0;
    DofEnabled = 0;
    InvertedLookup = 0;
    Field510 = 0;
    Field514 = 0;
    EssentialRandSeed = 13;
    FogNearest = 50.0f;
    FogFarthest = 500.0f;
    FogNearVariance = 30.0f;
    FogFarVariance = 400.0f;
    ShineLit = 1;
    BurnoutEnabled = 1;
    Fog = 1.0f;
    difficulty = 1;
}

/* The analogue sticks' dead zone and scale, the second stick's trigger scale and the
 * threshold a stick must pass to count as a menu press (placeholder names). */
// GLOBAL: BIONICLE 0x6010a4
static float AnalogueDeadZone = 42.0f;
// GLOBAL: BIONICLE 0x6010a8
static float TriggerScale = 1.3f;
// GLOBAL: BIONICLE 0x6010ac
static float MenuStickThreshold = 0.3f;

/* The previous frame's stick values (PS2: a static in InterpretPad). */
// GLOBAL: BIONICLE 0x64dd38
static float OldDPad[4];

extern NUPAD *jpad[2];
extern "C" int PcInput_KeyChanged(int scan_code);
extern "C" int PcInput_KeyDown(int scan_code);
extern "C" int PcInput_PortIsKeyboard(int pad);
extern "C" float PcInput_GetMouseDeltaX(void);
extern "C" float PcInput_GetMouseDeltaY(void);

#define CLAMP_STICK(Out)      \
    if (Out > 1.0f) {         \
        Out = 1.0f;           \
    } else if (Out < -1.0f) { \
        Out = -1.0f;          \
    }

#define NUPAD_STICK(Out, Stick)                                                 \
    if (Stick > AnalogueDeadZone) {                                             \
        Out = (Stick - AnalogueDeadZone) * 1.02f / (128.0f - AnalogueDeadZone); \
    } else if (Stick < -AnalogueDeadZone) {                                     \
        Out = (AnalogueDeadZone + Stick) * 1.02f / (128.0f - AnalogueDeadZone); \
    } else {                                                                    \
        Out = 0.0f;                                                             \
    }                                                                           \
    CLAMP_STICK(Out)

#define GAMEPAD_FLAGS (*(unsigned int *)((char *)GamePad + 0x3c))

// FUNCTION: BIONICLE 0x44be00
void GameSystem::InterpretPad(gamepad_s *GamePad, NUPAD **Pad, int *NumInputs) {
    float DPad[4];
    unsigned int Old;
    float Sens;
    NUFILE Handle;

    int Temp;
    if (GamePad == NULL) {
        return;
    }
    if (!(Pad[0] == NULL || DAT_0064dd28 != 0.0f || (DAT_0064dc44 != NULL && AttractFadeOut != 0.0f))) {
        DPad[0] = (float)Pad[0]->l_alg_x - 127.0f;
        DPad[1] = (float)Pad[0]->l_alg_y - 127.0f;
        DPad[2] = (float)Pad[0]->r_alg_x - 127.0f;
        DPad[3] = (float)Pad[0]->r_alg_y - 127.0f;
        NUPAD_STICK(DPad[0], DPad[0]);
        NUPAD_STICK(DPad[1], DPad[1]);
        NUPAD_STICK(DPad[2], DPad[2]);
        NUPAD_STICK(DPad[3], DPad[3]);
        CLAMP_STICK(DPad[0]);
        CLAMP_STICK(DPad[1]);
        CLAMP_STICK(DPad[2]);
        CLAMP_STICK(DPad[3]);
        GamePad->Move = -DPad[1];
        GamePad->Turn = DPad[0];
        GamePad->FreeLookX = DPad[2];
        GamePad->FreeLookY = -DPad[3];
        if (PcInput_KeyChanged(1) != 0) {
            Pad[0]->paddata_db |= 0x800;
        }
        if (PcInput_PortIsKeyboard(0) == 0 ||
            (DAT_0064dc44 != NULL && DAT_006517c0 != NULL && DAT_006517c0->CurrentContextMoveArea != NULL &&
             DAT_006517c0->CurrentContextMoveArea->Active != 0)) {
            GamePad->MouseX = 0.0f;
            GamePad->MouseY = 0.0f;
        } else {
            Sens = TheProfile.Preferences.Field20;
            GamePad->MouseX = -(PcInput_GetMouseDeltaX() * 0.007874016f);
            GamePad->MouseY = -(PcInput_GetMouseDeltaY() * 0.007874016f);
            GamePad->MouseX = (0.016666668f / FRAMETIME) * GamePad->MouseX * Sens;
            GamePad->MouseY = (0.016666668f / FRAMETIME) * GamePad->MouseY * Sens;
        }
        if (Game.Field3c0 != 0) {
            SuppressFireButton = 1;
        } else if ((Pad[0]->paddata & 0x40) == 0) {
            SuppressFireButton = 0;
        }
        GamePad->CrouchAim = 0;
        Temp = 0 == Game.In3DMenu && (Pad[0]->paddata_db & 0x10) != 0;
        GamePad->ChangeCharacter = Temp;
        GamePad->NextCharacter = Pad[0]->paddata_db >> 3;
        GamePad->PrevCharacter = Pad[0]->paddata_db >> 2;
        GamePad->FirePrimary = (Pad[0]->paddata & 0x40) != 0 && !SuppressFireButton;
        GamePad->ActivateGoldMode = Pad[0]->paddata_db >> 7;
        GamePad->SpecialAbility = Pad[0]->paddata >> 5;
        GamePad->SpecialAbilityDB = Pad[0]->paddata_db >> 5;
        GamePad->DebugRun = GameDebug.Enabled != 0 && (Pad[0]->paddata & 0x4000) != 0 && !(DAT_0064dc44 != NULL && (((char *)DAT_0064dc44)[0x3a8] & 1) != 0);
        GamePad->AlterZoom = 0;
        GamePad->MenuActivate = Pad[0]->paddata_db >> 6;
        GamePad->MenuCancel = Pad[0]->paddata_db >> 4;
        GamePad->MenuCheat = (Pad[0]->paddata_db & 0x80) != 0 && (Pad[0]->paddata & 0x20) != 0;
        Temp = (Pad[0]->paddata & 0x8000) != 0 || DPad[0] < 0.0f;
        GamePad->MenuLeftNoDB = Temp;
        Temp = (Pad[0]->paddata & 0x2000) != 0 || DPad[0] > 0.0f;
        GamePad->MenuRightNoDB = Temp;
        Temp = (Pad[0]->paddata_db & 0x1000) != 0 || (DPad[1] < -MenuStickThreshold && OldDPad[1] >= -MenuStickThreshold);
        GamePad->MenuUp = Temp;
        Temp = (Pad[0]->paddata_db & 0x4000) != 0 || (DPad[1] > MenuStickThreshold && OldDPad[1] <= MenuStickThreshold);
        GamePad->MenuDown = Temp;
        GamePad->MenuRight = (Pad[0]->paddata_db & 0x2000) != 0 || (DPad[0] > MenuStickThreshold && OldDPad[0] <= MenuStickThreshold) || (Pad[0]->paddata_db & 0x400) != 0;
        GamePad->MenuLeft = (Pad[0]->paddata_db & 0x8000) != 0 || (DPad[0] < -MenuStickThreshold && OldDPad[0] >= -MenuStickThreshold) || (Pad[0]->paddata_db & 0x200) != 0;
        GamePad->BringOnHud = Pad[0]->paddata_db >> 8;
        OldDPad[0] = DPad[0];
        OldDPad[1] = DPad[1];
        OldDPad[2] = DPad[2];
        OldDPad[3] = DPad[3];
        GAMEPAD_FLAGS |= (PcInput_KeyChanged(200) & 1) << 7;
        GAMEPAD_FLAGS |= (PcInput_KeyChanged(0xcd) & 1) << 8;
        GAMEPAD_FLAGS |= (PcInput_KeyChanged(0xd0) & 1) << 9;
        GAMEPAD_FLAGS |= (PcInput_KeyChanged(0xcb) & 1) << 10;
        GAMEPAD_FLAGS |= (PcInput_KeyChanged(0x9c) != 0 || PcInput_KeyChanged(0x1c) != 0) << 11;
        GAMEPAD_FLAGS |= (PcInput_KeyChanged(1) & 1) << 12;
        GAMEPAD_FLAGS |= (PcInput_KeyDown(0xcb) & 1) << 16;
        Temp = PcInput_KeyDown(0xcd);
        Old = GAMEPAD_FLAGS;
        GAMEPAD_FLAGS = Old | (Temp & 1) << 17;
        if ((Old & 0x1000) != 0) {
            GAMEPAD_FLAGS = Old | (Temp & 1) << 17;
        }
        if (GenFlags[0x79] == 0) {
            GamePad->Strafe = 0.0f;
            GamePad->StrafeLock = (Pad[0]->paddata & 3) != 0;
        } else {
            GamePad->Strafe = (float)(Pad[0]->r1_alg - Pad[0]->l1_alg) * TriggerScale * 0.003921569f;
            if (GamePad->Strafe > 1.0f) {
                GamePad->Strafe = 1.0f;
            } else if (GamePad->Strafe < -1.0f) {
                GamePad->Strafe = -1.0f;
            }
            GamePad->StrafeLock = 0;
        }
        GamePad->Strafe = 0.0f;
        if ((jpad[0]->paddata & 0x400) != 0 && (DAT_0064dc44 == NULL || DAT_006517c0 == NULL || NULL == DAT_006517c0->CurrentContextMoveArea || DAT_006517c0->CurrentContextMoveArea->Active == 0)) {
            GamePad->Strafe = 1.0f;
        }
        if ((jpad[0]->paddata & 0x200) != 0 && (DAT_0064dc44 == NULL || DAT_006517c0 == NULL || NULL == DAT_006517c0->CurrentContextMoveArea || DAT_006517c0->CurrentContextMoveArea->Active == 0)) {
            GamePad->Strafe = -1.0f;
        }
        GamePad->AnyButtonPressed = 0;
        if (Pad[0]->paddata != 0) {
            GamePad->AnyButtonPressed = 1;
        }
        if (DPad[0] != 0.0f) {
            GamePad->AnyButtonPressed = 1;
        }
        if (DPad[1] != 0.0f) {
            GamePad->AnyButtonPressed = 1;
        }
        if (DPad[2] != 0.0f) {
            GamePad->AnyButtonPressed = 1;
        }
        if (DPad[3] != 0.0f) {
            GamePad->AnyButtonPressed = 1;
        }
    } else {
        GamePad->AnyButtonPressed = 0;
        GamePad->Strafe = 0.0f;
        GamePad->CrouchAim = 0;
        GamePad->SpecialAbilityDB = 0;
        GamePad->BringOnHud = 0;
        GamePad->Turn = 0.0f;
        GamePad->Move = 0.0f;
        GamePad->FreeLookX = 0.0f;
        GamePad->FreeLookY = 0.0f;
        GamePad->ChangeCharacter = 0;
        GamePad->NextCharacter = 0;
        GamePad->PrevCharacter = 0;
        GamePad->FirePrimary = 0;
        GamePad->AlterZoom = 0;
        GamePad->DebugRun = 0;
        GamePad->MenuRight = 0;
        GamePad->MenuUp = 0;
        GamePad->MenuDown = 0;
        GamePad->MenuLeft = 0;
        GamePad->MenuActivate = 0;
        GamePad->MenuCancel = 0;
        GamePad->MenuCheat = 0;
        GamePad->SpecialAbility = 0;
        GamePad->MouseX = 0.0f;
        GamePad->MouseY = 0.0f;
        GamePad->StrafeLock = 0;
    }
    if (!(GamePad->Move == 0.0f && GamePad->Turn == 0.0f && GamePad->FreeLookX == 0.0f && GamePad->FreeLookY == 0.0f)) {
        GamePad->MoveOrFreeLook = 1;
    } else {
        GamePad->MoveOrFreeLook = 0;
    }
    GamePad->DebugFloat[0] = LevelTime;
    GamePad->DebugInt[0] = RecIndx;
    if (RecMode != 0 && RecActive != 0) {
        if (RecMode == 1) {
            if (RecIndx < 0x1518) {
                memcpy(PadRecBuffer + RecIndx * sizeof(gamepad_s), GamePad, sizeof(gamepad_s));
            }
            Temp = Pad[1]->paddata_db << 5;
            if (Temp != 0) {
                Handle = NuFileOpen("Test.Rec", NUFILE_WRITE);
                if (Handle != 0) {
                    NuFileWrite(Handle, PadRecBuffer, PadRecBufferSize);
                    NuFileClose(Handle);
                }
            }
        } else if (2 == RecMode && RecIndx < 0x1518) {
            memcpy(GamePad, PadRecBuffer + RecIndx * sizeof(gamepad_s), sizeof(gamepad_s));
        }
    }
    if (In3DMenu == 0) {
        return;
    }
    In3DMenu--;
    
}

/* Process's statics (names are placeholders). */
// GLOBAL: BIONICLE 0x601064
static int LevelAutoReloadTime = 100;
// GLOBAL: BIONICLE 0x601068
static int AttractWaitTime = 30;
// GLOBAL: BIONICLE 0x60104c
static float InfoScreenTime = 5.0f;
// GLOBAL: BIONICLE 0x601070
static float DAT_00601070 = 2.0f;
// GLOBAL: BIONICLE 0x601074
static float DAT_00601074 = 1.0f;
// GLOBAL: BIONICLE 0x601078
static float QuitBlackHoldTime = 0.75f;
// GLOBAL: BIONICLE 0x605274
static int MaxLevelSize = 0x4100000;
// GLOBAL: BIONICLE 0x64e054
static float InfoScreenTimer;
// GLOBAL: BIONICLE 0x64e064
static int NumSoakLevels;
// GLOBAL: BIONICLE 0x64ecac
static int ProcessFrames;
// GLOBAL: BIONICLE 0x64ecb0
static int SoakTimer;

extern float StartTextFade;
extern float DAT_0060106c;
extern bh_intptr_t DAT_00648c40;
extern NAMEID LevelStatusList[10];
extern CutSceneManager *theCutSceneManager;
extern "C" int VFX_UsingEditor(void);
extern "C" int sprintf(char *buffer, const char *format, ...);
void PlayAttract(VARIPTR *BuffStart, VARIPTR *BuffEnd);
void PlayTrailer(VARIPTR *BuffStart, VARIPTR *BuffEnd);

#define WINDOW_ACTIVE(w) ((*(unsigned char *)((char *)(w) + 0x58) & 1) != 0)
#define CUTSCENE_BUSY() CinematicInProgress(theCutSceneManager)

// FUNCTION: BIONICLE 0x450ec0
void GameSystem::Process(gamepad_s *GamePad, NUPAD **Pad, int Val) {
    int OkToProgress;
    int _Paused;
    int BufferLimit;
    int NewInOptionsMenu;
    int NextNotOk;
    int NextLevelSlot;
    int LastSlot;
    int Count;
    int MaxA;
    int MaxB;
    LEVELSAVAIL *la;
    int *pMax;
    NUFILE FileHandle;
    char String[256];
    char SubString[32];
    int MaxMem[3];
    int NumMasks;
    int NumDistinctMasks;
    int MasksFound[100];
    int i;
    int j;
    int Slot;
    char Chr;

    NewInOptionsMenu = (OptionsWindowMain == NULL || !WINDOW_ACTIVE(OptionsWindowMain)) && (OptionsWindowScreenAdjust == NULL || !WINDOW_ACTIVE(OptionsWindowScreenAdjust)) ? 0 : 1;
    if (NewInOptionsMenu != *(int *)&SpinnerAngle) {
        *(int *)&SpinnerAngle = NewInOptionsMenu;
        if (NewInOptionsMenu != 0) {
            TheProfile.NewBackupPreferences[0] = TheProfile.Preferences;
        }
    }
    if (TheProfile.BlockingMenuInProgress() == 0) {
        ProcessTimer(HoldBlackAfterBlockingTimer);
    }
    if (NeedToSetScreenOffsets != 0 && DemoPan == 0 && TheProfile.BlockingMenuInProgress() == 0 && HoldBlackAfterBlockingTimer == 0.0f) {
        NeedToSetScreenOffsets = 0;
    }
    if (DAT_0064dc44 != NULL && TheProfile.BlockingMenuInProgress() == 0 && Game.ReturnToNewGameMainMenu != 0) {
        Quitting = 1;
        QuittingVal = 1.0f;
    }
    ProcessQuitting();
    if (DAT_0064dc44 != NULL) {
        if (Game.WasFromNewGameMainMenu != 0 && TheProfile.BlockingMenuInProgress() == 0 && TheProfile.SaveLoadInProgress == 0) {
            // STRING: BIONICLE 0x5cd250
            theGuiMaker->ActivateWindow("IconHelpText", 1);
        }
    }
    if (DAT_0064dc44 == NULL || (DemoPan == 0 && TheProfile.BlockingMenuInProgress() == 0)) {
        Game.WasFromNewGameMainMenu = 0;
    }
    if (Field3c0 != 0 || LevelTime > 0.5f) {
        InOptionsMenu = 1;
    }
    IntoLevelTime = 0.0f;
    if (LevelsAvailable != NULL && GenFlags[0x4d] != 0) {
        LastSlot = Game.LevelsAvailable->NumLevelsAvail - 1;
        NextLevelSlot = Game.LevelsAvailable->CurrentLevelSlot + 1;
        NextNotOk = 1;
        do {
            if (NextLevelSlot > LastSlot) {
                NextLevelSlot = 0;
            }
            if (NextLevelSlot >= 0) {
                NextNotOk = LevelsAvailable->Status[NextLevelSlot] == 0;
            }
            if (NextNotOk) {
                NextLevelSlot++;
            }
        } while (NextNotOk);
        if (CUTSCENE_BUSY()) {
            SoakTimer = 0;
        }
        if (Game.LevelSlotToLoad != NextLevelSlot && SoakTimer++ > LevelAutoReloadTime) {
            // STRING: BIONICLE 0x5cd240
            FileHandle = NuFileOpen("SoakLog_PC.txt", NUFILE_WRITE);
            BufferLimit = MaxLevelSize;
            if (FileHandle != 0) {
                // STRING: BIONICLE 0x5cd228
                NuFileWriteStringV(FileHandle, "NumLevels SoFar %d\r\n", NumSoakLevels);
                // STRING: BIONICLE 0x5cd208
                NuFileWriteStringV(FileHandle, "Max level size allowed= %1.2f\r\n", (double)((float)BufferLimit * 9.5367431640625e-07f));
                if (LevelsAvailable != NULL) {
                    for (i = 0; i < LevelsAvailable->NumLevelsAvail; i++) {
                        memset(String, ' ', sizeof(String));
                        if (i == Game.LevelsAvailable->CurrentLevelSlot) {
                            // STRING: BIONICLE 0x5cd200
                            sprintf(SubString, "%d>>", i);
                        } else {
                            // STRING: BIONICLE 0x5cd1fc
                            sprintf(SubString, "%d)", i);
                        }
                        CopyStringAt(String, SubString, 0);
                        sprintf(SubString, "%s", LevelsAvailable->LevelName[i]);
                        CopyStringAt(String, SubString, 5);
                        sprintf(SubString, "%s", ConvertIdToName(LevelStatusList, LevelsAvailable->Status[i]));
                        CopyStringAt(String, SubString, 0x19);
                        la = LevelsAvailable;
                        if (la->Status[i] != 0) {
                            // STRING: BIONICLE 0x5cd1f0
                            sprintf(SubString, "Mem -- %d", la->BufferSizeUsed[i]);
                            CopyStringAt(String, SubString, 0x28);
                            // STRING: BIONICLE 0x5cd1e4
                            sprintf(SubString, "(%1.2fM)", (double)((float)LevelsAvailable->BufferSizeUsed[i] * 9.5367431640625e-07f));
                            CopyStringAt(String, SubString, 0x3c);
                        }
                        for (j = 0; j < 4; j++) {
                            if (LevelsAvailable->GoldCanisterMask[i][j] != -1) {
                                // STRING: BIONICLE 0x5cd1dc
                                sprintf(SubString, "[%d]", LevelsAvailable->GoldCanisterMask[i][j]);
                                CopyStringAt(String, SubString, 0x49 + j * 5);
                            }
                        }
                        for (j = 0; j < 4; j++) {
                            if (LevelsAvailable->OriginalGoldCanisterMask[i][j] != -1) {
                                if (LevelsAvailable->OriginalGoldCanisterMask[i][j] != LevelsAvailable->GoldCanisterMask[i][j]) {
                                    // STRING: BIONICLE 0x5cd1d4
                                    sprintf(SubString, "-{%d}-", LevelsAvailable->OriginalGoldCanisterMask[i][j]);
                                } else {
                                    // STRING: BIONICLE 0x5cd1cc
                                    sprintf(SubString, " [%d] ", LevelsAvailable->OriginalGoldCanisterMask[i][j]);
                                }
                                CopyStringAt(String, SubString, 0x64 + 6 * j);
                            }
                        }
                        if (BufferLimit != 0 && LevelsAvailable->BufferSizeUsed[i] >= BufferLimit) {
                            // STRING: BIONICLE 0x5cd1b8
                            sprintf(SubString, "TOO BIG BY %1.1fK", (double)((float)(LevelsAvailable->BufferSizeUsed[i] - BufferLimit) * 0.0009765625f));
                            if (SubString[0] != 0) {
                                Slot = 0;
                                Chr = SubString[0];
                                do {
                                    String[0x82 + Slot] = Chr;
                                    Chr = SubString[Slot + 1];
                                    Slot++;
                                } while (Chr != 0);
                            }
                        }
                        String[0xa0] = 0;
                        NuFileWriteString(FileHandle, String);
                        NuFileWriteString(FileHandle, "\r\n");
                    }
                }
                MaxA = TheDownloadManager->Character.PermCre[0][0].MaxMemUsed;
                MaxB = TheDownloadManager->Character.PermCre[0][1].MaxMemUsed;
                MaxMem[0] = MaxA;
                if (MaxA <= MaxB) {
                    MaxMem[0] = MaxB;
                }
                MaxB = TheDownloadManager->Character.PermCre[1][1].MaxMemUsed;
                MaxA = TheDownloadManager->Character.PermCre[1][0].MaxMemUsed;
                MaxMem[1] = MaxB;
                if (MaxA > MaxB) {
                    MaxMem[1] = MaxA;
                }
                MaxB = TheDownloadManager->Character.PermCre[2][1].MaxMemUsed;
                MaxA = TheDownloadManager->Character.PermCre[2][0].MaxMemUsed;
                pMax = &MaxMem[2];
                *pMax = MaxA;
                if (MaxA <= MaxB) {
                    *pMax = MaxB;
                }
                // STRING: BIONICLE 0x5cd198
                NuFileWriteStringV(FileHandle, "Permcre slots (%d) (%d) (%d)\r\n", MaxMem[0], MaxMem[1], MaxMem[2]);
                NumMasks = 0;
                NumDistinctMasks = 0;
                memset(MasksFound, 0, sizeof(MasksFound));
                for (i = 0; i < LevelsAvailable->NumLevelsAvail; i++) {
                    for (j = 0; j < 4; j++) {
                        if (LevelsAvailable->GoldCanisterMask[i][j] >= 0 && LevelsAvailable->GoldCanisterMask[i][j] < 100) {
                            MasksFound[LevelsAvailable->GoldCanisterMask[i][j]]++;
                        }
                    }
                }
                for (i = 0; i < 100; i++) {
                    Count = MasksFound[i];
                    if (1 != Count) {
                        // STRING: BIONICLE 0x5cd17c
                        NuFileWriteStringV(FileHandle, "Mask %d found %d times\r\n", i, Count);
                    }
                    NumMasks += Count;
                    if (Count != 0) {
                        NumDistinctMasks++;
                    }
                }
                // STRING: BIONICLE 0x5cd15c
                NuFileWriteStringV(FileHandle, "Found %d Masks (%d distinct)\r\n", NumMasks, NumDistinctMasks);
                NuFileClose(FileHandle);
            }
            NumSoakLevels++;
            SoakTimer = 0;
            TheProfile.SetLevelCompleted(LevelsAvailable->CompletionId[LevelsAvailable->CurrentLevelSlot], 1, 0);
            ChangeLevel(NextLevelSlot, 0);
        }
    }
    ProcessFrames++;
    if (DAT_0064dc44 != NULL && AttractFadeOut != 0.0f) {
        AttractFadeOut -= FRAMETIME + FRAMETIME;
        if (AttractFadeOut <= 0.0f) {
            QuitBlackHoldTimer = QuitBlackHoldTime;
            AttractFadeOut = 0.0f;
            AttractTimer = 0.0f;
            ((FrontEnd *)DAT_0064dc44)->MemSlots->CurrentOwner = SLOTOWNER_FMV;
            if (Field5d0 != 0) {
                PlayAttract(&((FrontEnd *)DAT_0064dc44)->MemSlots->BufferStart, &((FrontEnd *)DAT_0064dc44)->MemSlots->BufferEnd);
            } else {
                PlayTrailer(&((FrontEnd *)DAT_0064dc44)->MemSlots->BufferStart, &((FrontEnd *)DAT_0064dc44)->MemSlots->BufferEnd);
            }
            ((FrontEnd *)DAT_0064dc44)->MemSlots->CurrentOwner = SLOTOWNER_NULL;
            if (theSoundManager != NULL) {
                theSoundManager->ResetLevelMusic();
            }
        }
    }
    if (Game.Field5d4 != 0 && TheProfile.SaveLoadInProgress == 0) {
        Game.Field5d4 = 0;
        ((void (*)(int, int))NuEmptyFolded)(0, 0);
    }
    if (1 == DemoPan && GenFlags[0x2c] == 0) {
        if ((*(unsigned int *)((char *)GamePad + 0x3c) & 0x2000000) != 0 || TheProfile.BlockingMenuInProgress() != 0) {
            AttractTimer = 0.0f;
        }
        if (DemoPanScreenWindow4 != NULL && WINDOW_ACTIVE(DemoPanScreenWindow4)) {
            AttractTimer = 0.0f;
        }
        if (PCOptionsWindow != NULL && WINDOW_ACTIVE(PCOptionsWindow)) {
            AttractTimer = 0.0f;
        }
        if (ControlConfigWindow != NULL && WINDOW_ACTIVE(ControlConfigWindow)) {
            AttractTimer = 0.0f;
        }
        if (GenFlags[0x2d] != 0) {
            AttractTimer = FRAMETIME + AttractTimer;
        }
        if ((float)AttractWaitTime < AttractTimer && AttractFadeOut == 0.0f) {
            Field5d0 = 1;
            AttractFadeOut = 2.0f;
        }
    } else {
        AttractTimer = 0.0f;
    }
    if (DemoPan == 2) {
        if (DemoPanScreenWindow == NULL || (!WINDOW_ACTIVE(DemoPanScreenWindow) && (DemoPanScreenWindow2 == NULL || !WINDOW_ACTIVE(DemoPanScreenWindow2)))) {
            if (InfoScreenWindow != NULL) {
                InfoScreenWindow->Activate(1);
                DemoPan = 3;
                Game.PausePending = 1;
                InfoScreenTimer = InfoScreenTime;
            } else {
                DemoPan = 0;
            }
        }
    } else if (DemoPan == 3 && (ProcessTimer(InfoScreenTimer) != 0 || (*(unsigned int *)((char *)GamePad + 0x3c) & 0x1000) != 0)) {
        if (Game.GenFlags[0x2c] != 0) {
            InfoScreenWindow->Activate(0);
            InfoScreenWindow = NULL;
            Game.PausePending = 0;
        } else {
            if (InfoScreenWindow != NULL && WINDOW_ACTIVE(InfoScreenWindow)) {
                goto NoDemoPanChange;
            }
        }
        DemoPan = 0;
    }
NoDemoPanChange:
    OkToProgress = GameDebug.Process(Val, Pad[0], Pad[1]);
    OkToProgress |= Game.DemoPan;
    Field3c0 = ((BlockXButtonTillReleased == 0 && TheProfile.BlockingMenuInProgress() == 0 && OkToProgress == 0 && IsPaused == 0) || VFX_UsingEditor() != 0) ? 0 : 1;
    if (IsPaused != 0 || TheProfile.BlockingMenuInProgress() != 0) {
        DAT_0064dfd0 = DAT_0064dfd0 - DAT_00601070 * FRAMETIME;
        if (DAT_0064dfd0 < 0.0f) {
            DAT_0064dfd0 = 0.0f;
        }
    }
    if (DAT_0064e028 != 0.0f && (DAT_0064e068 != 0 || CUTSCENE_BUSY())) {
        DAT_0064e028 = 0.0f;
    }
    if (DAT_0064dc44 == NULL && DAT_00648c40 == 0 && DAT_0064e068 == 0) {
        if (DAT_0064e028 != 0.0f && ProcessTimer(DAT_0064e028) != 0) {
            DAT_0064dd28 = DAT_0060106c;
            DAT_0064e068 = 1;
            if (DAT_0064e06c != NULL) {
                DAT_0064e06c->Activate(1);
            }
        }
    }
    if (DAT_0064e068 != 0 && DAT_006517c0 != NULL) {
        DAT_006517c0->WaitIntroCutscene = 0;
    }
    if (DAT_0064e06c != NULL && WINDOW_ACTIVE(DAT_0064e06c)) {
        DAT_0064dd28 = DAT_0060106c;
    }
    if (DAT_0064dd28 != 0.0f && ProcessTimer(DAT_0064dd28) != 0) {
        DAT_0064dd28 = 0.0f;
    }
    StartTextFade = StartTextFade - FRAMETIME * DAT_00601074;
    if (StartTextFade < 0.0f) {
        StartTextFade = 1.0f;
    }
    ProcessThings(GamePad, Pad, OkToProgress);
    if (RecActive != 0 && Game.Field3c0 == 0) {
        RecIndx++;
    }
    ThePicInPic.Process();
    if (theCutSceneManager != NULL && theCutSceneManager->Field0a4 != NULL) {
        InOptionsMenu = 0;
    }
    if (!(DAT_0064dc44 == NULL || (DemoPan == 0 && TheProfile.BlockingMenuInProgress() == 0))) {
        return;
    }
    Game.WasFromNewGameMainMenu = 0;
    
}

#if BH_REPLAY
/* The replay harness (port/replay/state.cpp, docs/replay.md): qrand's state, for its state line and its seed. */
extern "C" int *bh_replay_qrand_seed(void) {
    return &qrand_seed;
}
#endif
