#include "gamesys.h"

#include "gui/guimaker/guimaker.h"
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
__declspec(dllimport) void __stdcall Sleep(unsigned long ms);
extern int saveload_autosave;
}
void Func_525d70();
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
int RemoveDependanciesThings(int DepType, int Id);
void RenderThings(pipwindow_s *PipWindow);
void RenderThingsPostFx(pipwindow_s *PipWindow);
void PostRenderThings(pipwindow_s *PipWindow);
void DisplayThings();
void EffectsThings();

/* Placeholder globals of other game files. */
extern char *DAT_0064e1f8;
extern int *DAT_0064dc44;
extern int DAT_0064ce34;
extern int DAT_0064e490;
extern int DAT_0064e1ac;
extern int DAT_0064e274;
extern float DAT_0064dd28;
extern int DAT_0064e068;
extern float DAT_0064e028;
extern float DAT_0064dfd0;
extern GUIWindow *DAT_0064e06c;
extern GUIWindow *DAT_0064e070;
extern int DAT_0064ebc8;
extern int DAT_0060107c;
/* support.cpp's (0, 0, 0, 1), an aligned data struct there. */
struct VuVecData;
extern VuVecData v000;
extern int DAT_0064e498;
extern LevelManager *DAT_006517c0;
extern char *DAT_006509e8;
extern float FRAMETIME;
void ChangeLevel(char *name, int arg);

extern int DAT_0064e074;
extern VARIPTR *DAT_0064ecd0;
extern int DAT_0064dd48;
extern int DAT_006518d8;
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
    Func_525d70();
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
    int slot;

    if (Quitting != 0) {
        QuittingVal = FRAMETIME * QuitFadeSpeed + QuittingVal;
        if (QuittingVal > 1.0f) {
            QuittingVal = 1.0f;
            Quitting = 0;
            saveload_autosave = -1;
            if (DAT_0064dc44 != NULL && DAT_0064dc44[2] != 0) {
                QuitBlackHoldTimer = QuitHoldTime;
                QuitFlag3c4 = 0;
                DAT_0064e1ac = 0;
                was = ReturnToNewGameMainMenu;
                ReturnToNewGameMainMenu = 0;
                SoftReset = 1;
                DemoPan = 0;
                QuitFlag3c8 = (was != 0) + 1;
            } else {
                QuitFlag3c4 = 1;
                QuitBlackHoldTimer = 0.5f;
                slot = DAT_0064e274;
                if (Game.LevelsAvailable->BonusStage[slot] == 0) {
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
void CopyStringAt(char *base, char *src, int off) {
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
    if (DAT_0064ce34 == 0) {
        RenderThings(PipWindow);
    }
    if (*(int *)((char *)PipWindow + 0x14) != 0) {
        /* An empty function folded into 0x5292e0 (see src/stubs/0x5292e0.cpp). */
        ((GUIMaker *)&TheProfile)->DataSetLoaded(DAT_0064e498);
    }
}

// FUNCTION: BIONICLE 0x44b7a0
void GameSystem::RenderPostFx(pipwindow_s *PipWindow) {
    if (DAT_0064ce34 == 0) {
        RenderThingsPostFx(PipWindow);
    }
}

// FUNCTION: BIONICLE 0x44b7c0
void GameSystem::PostRender(pipwindow_s *PipWindow) {
    if (DAT_0064ce34 == 0) {
        NuRndrShadowDirCol((NUVEC *)&v000, 0, 0.0f, 0.0f);
        PostRenderThings(PipWindow);
        if (DAT_006517c0 != 0) {
            DAT_006517c0->SetDefaultComplexShadows();
        }
    }
}

// FUNCTION: BIONICLE 0x44b800
void GameSystem::LoadLoadingScreen(char **FileName, NUMTL **p_Mtl, int *TexIds, int NumFiles, int a5, VARIPTR *Pntr, int Size, void *a8, void *a9, void *a10) {
    NUMTL *Mtl;
    char tempFileName[150];
    char storeFileName[150];
    int i;
    char *ext;
    char *found;
    unsigned int addr;

    if (DAT_0064e1f8[0xa4] != 0) {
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

    if (DAT_0064e1f8[0xa4] == 0) {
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
    if (DAT_0064e490 != 0) {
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
        if (DAT_006517c0->MagnetFadeVal != 0.0f || DAT_006517c0->WaitIntroCutscene != 0 || DAT_0064dd28 != 0.0f) {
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
    DAT_0064ebc8 = 0;
    ExitLevelThings(Lev, Completed);
}

// FUNCTION: BIONICLE 0x44bd10
void GameSystem::ResetGame() {
    ResetGameThings();
}

// FUNCTION: BIONICLE 0x44bd20
void GameSystem::RemoveDependancies(int DepType, int Id) {
    RemoveDependanciesThings(DepType, Id);
}

// FUNCTION: BIONICLE 0x44bd40
void GameSystem::SetupRoomVisList(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    int i;

    if (*(int *)(DAT_006509e8 + 0xc) != 0) {
        NumPortalRooms = NuPortalNumRooms(*(NUGSCN **)(DAT_006509e8 + 0xc));
        PortalRoomList = Buffer->s8;
        Buffer->s8 = Buffer->s8 + NumPortalRooms;
        for (i = 0; i < NumPortalRooms; i++) {
            PortalRoomList[i] = 0;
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
    while (MemoryWatchCurrent != NULL && MemoryWatchCurrent->MemUsed != -1) {
        MemoryWatchCurrent = MemoryWatchCurrent->Parent;
    }
    MemoryWatchCurrent->Stop = DAT_0064ecd0->intaddr;
    MemoryWatchCurrent->MemUsed = MemoryWatchCurrent->Stop - MemoryWatchCurrent->Start;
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

struct weapattrib_s {
    WEAPNAMEINFO *Info;
    char pad_004[0x20];
    char *Field24;
    int Field28;
    char pad_02c[0xf8 - 0x2c];
    int ShotsPerRound;
    float Magnify;
    float Spread;
    float Delay;
    char pad_108[0x114 - 0x108];
    float Heat;
    char pad_118[4];
    float Cool;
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

extern int DAT_0064e270;
extern CHARACTERATTRIB DAT_0063a7c0[6];
extern NAMEID ColourList[];
extern int DAT_0064e190;
extern int DAT_0065250c;
extern int DAT_0064e1b8;
extern float DAT_0064e4e8;
extern float DAT_0064e4f4;
extern float DAT_0064e4f8;
extern float DAT_0064e4fc;
extern float DAT_0064e500;
extern unsigned int DAT_0064e634;
extern float DAT_0064e638;
extern float DAT_0064e63c;
extern int DAT_0064e5f8;
extern float DAT_0064e538;
extern float DAT_0064e53c;
extern float DAT_0064e458;
extern float DAT_0064e45c;
extern float DAT_0064e460;
extern unsigned int DAT_0064eccc;
extern int DAT_0064ecc4;
extern int DAT_0064ecc0;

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

/* The debug flags are GameSystem fields (placeholders until the layout is known): the PS2
 * names are in the comments. */
extern int DAT_0064e660;   /* BuildInfo */
extern int DAT_0064e23c;   /* InstantWeaponSwitch */
extern int DAT_0064e240;   /* ViewTargetCollision */
extern int DAT_0064e244[2]; /* WeaponOff */
extern int DAT_0064e250;   /* RenderTerrain */
extern int DAT_0064e254;   /* OverrideHaloScale */
extern float DAT_0064e258; /* OverrideHaloScaleX */
extern float DAT_0064e25c; /* OverrideHaloScaleY */
extern int DAT_0064e260;   /* OverrideTargetScale */
extern float DAT_0064e264; /* OverrideTargetScaleX */
extern float DAT_0064e268; /* OverrideTargetScaleY */
extern float DAT_0064e26c; /* OverrideTargetScaleZ */
extern int DAT_0064e4c4;   /* CollDrawOn */
extern int DAT_0064e4c8;   /* CollDrawOn2d */
extern int DAT_0064cdd4;
extern int DAT_0064cdd0;
extern int DAT_0064e534;   /* BurnoutEnabled */
extern int DAT_0064e478;   /* DebugFaceLoading */
extern int DAT_0064e47c;   /* DebugWeaponLoading */
extern int DAT_0064e480;   /* DebugCharacterLoading */
extern int DAT_0064e474;   /* DebugToyLoading */
extern NUFNT *DAT_006524ec;
extern EDUIATTR DAT_006052ec;

extern FPSPlayer *DAT_00652cbc;

// FUNCTION: BIONICLE 0x44ce40
static void cbEdBuildInfoToggle(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e660 = item->highlight;
}

// FUNCTION: BIONICLE 0x44ce60
static void cbEdHaloScaleOverrideToggle(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e254 = !DAT_0064e254;
}

// FUNCTION: BIONICLE 0x44ce80
static void cbEdSetHaloScaleX(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e258 = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x44ce90
static void cbEdSetHaloScaleY(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e25c = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x44cea0
static void cbEdTargetScaleOverrideToggle(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e260 = !DAT_0064e260;
}

// FUNCTION: BIONICLE 0x44cec0
static void cbEdSetTargetScaleX(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e264 = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x44ced0
static void cbEdSetTargetScaleY(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e268 = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x44cee0
static void cbEdSetTargetScaleZ(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e26c = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x44cef0
static void cbEdCollDrawToggle(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e4c4 = item->highlight;
    if (DAT_0064e4c4) {
        DAT_0064cdd4 = 1;
    }
}

// FUNCTION: BIONICLE 0x44cf10
static void cbEdCollDraw2dToggle(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e4c8 = item->highlight;
    if (DAT_0064e4c8) {
        DAT_0064cdd4 = 1;
    }
}

// FUNCTION: BIONICLE 0x44cf30
static void cbEdBurnoutToggle(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e534 ^= 1;
}

// FUNCTION: BIONICLE 0x44cf40
static void cbEdDisplayFPS(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e490 ^= 1;
}

// FUNCTION: BIONICLE 0x44cf50
static void cbEdClimbWallMode(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_00652cbc->ClimbWallMode = ~DAT_00652cbc->ClimbWallMode;
}

// FUNCTION: BIONICLE 0x44cf70
static void cbEdDebugFace(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e478 ^= 1;
}

// FUNCTION: BIONICLE 0x44cf80
static void cbEdDebugWeapon(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e47c ^= 1;
}

// FUNCTION: BIONICLE 0x44cf90
static void cbEdDebugCharacter(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e480 ^= 1;
}

// FUNCTION: BIONICLE 0x44cfa0
static void cbEdInstantWeaponSwitch(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e23c ^= 1;
}

// FUNCTION: BIONICLE 0x44cfb0
static void cbEdViewShootableCollision(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e240 ^= 1;
}

// FUNCTION: BIONICLE 0x44cfc0
static void cbEdRenderTerrain(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e250 ^= 1;
}

// FUNCTION: BIONICLE 0x44cfd0
static void cbEdWeaponOff(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e244[item->uval] ^= 1;
}

/* Toggles a general flag (the item's uval is its index). */
// FUNCTION: BIONICLE 0x44cfe0
static void cbEdGenFlag(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e1f8[item->uval] ^= 1;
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
            eduiMenuAddItem(sub, eduiItemToggleCreate(flag->Id, &DAT_006052ec, DAT_0064e1f8[flag->Id], flag->Id + 100, cbEdGenFlag, flag->Name));
            edui_last_item->highlight = DAT_0064e1f8[flag->Id];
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
                eduiMenuAddItem(GameFlagsMenu, eduiItemSelCreate((unsigned int)group, &DAT_006052ec, 0, 1, CreateGenFlagMenu, (char *)group->Name));
            }
            // STRING: BIONICLE 0x5cca30
            eduiMenuAddItem(GameFlagsMenu, eduiItemToggleCreate(1, &DAT_006052ec, 0, 1, cbEdBuildInfoToggle, "Build Info"));
            // STRING: BIONICLE 0x5cca18
            eduiMenuAddItem(GameFlagsMenu, eduiItemToggleCreate(1, &DAT_006052ec, DAT_0064e23c, 0x19, cbEdInstantWeaponSwitch, "Instant Weapon Switch"));
            edui_last_item->highlight = DAT_0064e23c;
            // STRING: BIONICLE 0x5cca00
            eduiMenuAddItem(GameFlagsMenu, eduiItemToggleCreate(1, &DAT_006052ec, DAT_0064e240, 0x1b, cbEdViewShootableCollision, "ViewTargetCollision On"));
            edui_last_item->highlight = DAT_0064e240;
            // STRING: BIONICLE 0x5cc9f0
            eduiMenuAddItem(GameFlagsMenu, eduiItemToggleCreate(1, &DAT_006052ec, DAT_0064e250, 0x1c, cbEdRenderTerrain, "Render Terrain"));
            edui_last_item->highlight = DAT_0064e250;
            // STRING: BIONICLE 0x5cc9e4
            eduiMenuAddItem(GameFlagsMenu, eduiItemToggleCreate(0, &DAT_006052ec, DAT_0064e244[0], 0x1f, cbEdWeaponOff, "Weapon0 Off"));
            edui_last_item->highlight = DAT_0064e244[0];
            // STRING: BIONICLE 0x5cc9d8
            eduiMenuAddItem(GameFlagsMenu, eduiItemToggleCreate(1, &DAT_006052ec, DAT_0064e244[1], 0x20, cbEdWeaponOff, "Weapon1 Off"));
            edui_last_item->highlight = DAT_0064e244[1];
            // STRING: BIONICLE 0x5cc9cc
            eduiMenuAddItem(GameFlagsMenu, eduiItemToggleCreate(1, &DAT_006052ec, DAT_0064e4c4, 1, cbEdCollDrawToggle, "CollDraw"));
            edui_last_item->highlight = DAT_0064e4c4;
            // STRING: BIONICLE 0x5cc9c0
            eduiMenuAddItem(GameFlagsMenu, eduiItemToggleCreate(1, &DAT_006052ec, DAT_0064e4c8, 1, cbEdCollDraw2dToggle, "CollDraw2d"));
            edui_last_item->highlight = DAT_0064e4c8;
            // STRING: BIONICLE 0x5cc9b4
            eduiMenuAddItem(GameFlagsMenu, eduiItemToggleCreate(1, &DAT_006052ec, DAT_0064e490, 0x14, cbEdDisplayFPS, "Display FPS"));
            edui_last_item->highlight = DAT_0064e490;
            // STRING: BIONICLE 0x5cc9a8
            eduiMenuAddItem(GameFlagsMenu, eduiItemToggleCreate(1, &DAT_006052ec, DAT_0064e478, 0x16, cbEdDebugFace, "Debug Face"));
            edui_last_item->highlight = DAT_0064e478;
            // STRING: BIONICLE 0x5cc998
            eduiMenuAddItem(GameFlagsMenu, eduiItemToggleCreate(1, &DAT_006052ec, DAT_0064e47c, 0x17, cbEdDebugWeapon, "Debug Weapon"));
            edui_last_item->highlight = DAT_0064e47c;
            // STRING: BIONICLE 0x5cc988
            eduiMenuAddItem(GameFlagsMenu, eduiItemToggleCreate(1, &DAT_006052ec, DAT_0064e480, 0x18, cbEdDebugCharacter, "Debug Character"));
            edui_last_item->highlight = DAT_0064e480;
            eduiMenuAddItem(GameFlagsMenu, eduiItemToggleCreate(1, &DAT_006052ec, DAT_0064e474, 0x19, cbEdDebugFace, "Debug Face"));
            edui_last_item->highlight = DAT_0064e474;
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
static int CloseAllMenus;
// GLOBAL: BIONICLE 0x64dd2c
static int LevelSetFrom;
// GLOBAL: BIONICLE 0x64dd30
static int LevelSetTo;

// FUNCTION: BIONICLE 0x44d620
static void LevelSelected(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    CloseAllMenus = 1;
    ChangeLevel(item->uval, 0);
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
    int i;
    int next;
    int sel;
    EDUIITEM *it;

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
                for (i = 0; Game.LevelsAvailable->LevelSet[i].Name != NULL; i++) {
                    if (i + 1 < 30 && Game.LevelsAvailable->LevelSet[i + 1].Name != NULL) {
                        next = Game.LevelsAvailable->LevelSet[i + 1].Indx;
                    } else {
                        next = Game.LevelsAvailable->NumLevelsAvail;
                    }
                    sel = (Game.LevelsAvailable->CurrentLevelSlot >= Game.LevelsAvailable->LevelSet[i].Indx && Game.LevelsAvailable->CurrentLevelSlot < next) ? 1 : 0;
                    it = eduiMenuAddItem(SelectLevelSetMenu, eduiItemSelCreate(i, &DAT_006052ec, sel, 1, LevelSetSelected, Game.LevelsAvailable->LevelSet[i].Name));
                    if (it != NULL && sel != 0) {
                        SelectLevelSetMenu->curr = it;
                    }
                }
            }
        }
        SetMenu(SelectLevelSetMenu);
    }
}

// FUNCTION: BIONICLE 0x44d930
static void SliderLevelCompletion(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    TheProfile.SetLevelCompleted(item->uval, (int)((EDUIITEM_SLIDER *)item)->actval, 1);
}

/* The completion of each level of a set (the item's uval is the set). */
// FUNCTION: BIONICLE 0x44d950
static void LevelSetSelectedCompletion(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *sub;
    int i;
    int id;
    int count;
    char buf[0x18];

    LevelSetFrom = Game.LevelsAvailable->LevelSet[item->uval].Indx;
    if (item->uval + 1 < 30 && Game.LevelsAvailable->LevelSet[item->uval + 1].Name != NULL) {
        LevelSetTo = Game.LevelsAvailable->LevelSet[item->uval + 1].Indx;
    } else {
        LevelSetTo = Game.LevelsAvailable->NumLevelsAvail;
    }
    // STRING: BIONICLE 0x5cca8c
    sub = eduiMenuCreate(menu->x + 10, 30, 200, 320, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, "Rank Level Completion");
    edui_last_item->text_alignment = 2;
    count = 0;
    if (sub != NULL) {
        for (i = LevelSetFrom; i < LevelSetTo; i++) {
            id = Game.LevelsAvailable->CompletionId[i];
            if (id != 0) {
                // STRING: BIONICLE 0x5cca84
                sprintf(buf, "(%d) %s", id, Game.LevelsAvailable->LevelName[i]);
                eduiMenuAddItem(sub, eduiItemSliderCreateInt(id, &DAT_006052ec, 0, SliderLevelCompletion, 0, 4, TheProfile.LevelsCompleted[id], buf));
                count++;
            }
        }
        if (count == 0) {
            // STRING: BIONICLE 0x5cca6c
            eduiMenuAddItem(sub, eduiItemSelCreate(0, &DAT_006052ec, 0, 0, NULL, "No completable levels"));
        }
    }
    eduiMenuAttach(menu, sub);
}

// FUNCTION: BIONICLE 0x44dad0
static void LevelCompletionMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *sub;
    int i;
    int next;
    int sel;
    EDUIITEM *it;

    if (Game.LevelsAvailable != NULL) {
        // STRING: BIONICLE 0x5ccaa4
        sub = eduiMenuCreate(menu->x + 10, 30, 200, 320, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, "Level Completion");
        edui_last_item->text_alignment = 2;
        if (sub != NULL) {
            for (i = 0; Game.LevelsAvailable->LevelSet[i].Name != NULL; i++) {
                if (i + 1 < 30 && Game.LevelsAvailable->LevelSet[i + 1].Name != NULL) {
                    next = Game.LevelsAvailable->LevelSet[i + 1].Indx;
                } else {
                    next = Game.LevelsAvailable->NumLevelsAvail;
                }
                sel = (Game.LevelsAvailable->CurrentLevelSlot >= Game.LevelsAvailable->LevelSet[i].Indx && Game.LevelsAvailable->CurrentLevelSlot < next) ? 1 : 0;
                it = eduiMenuAddItem(sub, eduiItemSelCreate(i, &DAT_006052ec, sel, 1, LevelSetSelectedCompletion, Game.LevelsAvailable->LevelSet[i].Name));
                if (it != NULL && sel != 0) {
                    sub->curr = it;
                }
            }
        }
        eduiMenuAttach(menu, sub);
    }
}

// FUNCTION: BIONICLE 0x44dc00
static void cbEdOverrideDiffLevel(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e270 = (int)((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x44dc20
static void ChangeDifficultyMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *sub;
    int saved;
    char buf[0x40];

    saved = DAT_0064e270;
    DAT_0064e270 = 0;
    // STRING: BIONICLE 0x5ccacc
    sprintf(buf, "Effect next load (Real %d)", TheProfile.CreatureDiffLev);
    DAT_0064e270 = saved;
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
    TheProfile.SetPirakaUnlocked(item->uval, TheProfile.GetPirakaUnlocked(item->uval) == 0);
    TheDownloadManager->Weapon.AllLoaded = 0;
}

// FUNCTION: BIONICLE 0x44ded0
static void UpgradeToaWeapon(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    int toa;
    weapattrib_s *weap;

    toa = item->uval;
    weap = (weapattrib_s *)&DAT_0063a7c0[toa];
    TheProfile.ToaWeaponLevel[toa] = (char)(int)(((EDUIITEM_SLIDER *)item)->actval * 5.0f);
    TheDownloadManager->Weapon.AllLoaded = 0;
    if (DAT_00652cbc != NULL && weap != NULL) {
        DAT_00652cbc->Weapon[item->uval]->Reset();
        DAT_00652cbc->Weapon[item->uval]->InitWeapon((weapattrib_s *)((char *)weap + TheProfile.GetToaWeaponLevel(item->uval) * 0x130 + 0x2b0));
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
    TheProfile.SetPirakaUnlocked(item->uval, TheProfile.GetPirakaUnlocked(item->uval) == 0);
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
    char buf[0x1c];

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
    if (DAT_0064e1b8 == 0) {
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
    DAT_0064e190 = 1;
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
        DAT_00652cbc->ResetToCheckpoint(item->uval, 0);
    }
    CloseAllMenus = 1;
}

// FUNCTION: BIONICLE 0x44e700
static void CreateCheckpointMenu() {
    int i;
    int j;
    int n;

    if (CheckpointMenu == NULL) {
        memset(checkpoints, 0, sizeof(checkpoints));
        checkpoint_count = 0;
        // STRING: BIONICLE 0x5ccc14
        CheckpointMenu = eduiMenuCreate(256, 70, 180, 250, DAT_006524ec, cbEdMenuDestroy, "Reset to checkpoint");
        if (CheckpointMenu != NULL) {
            // STRING: BIONICLE 0x5cc3cc
            checkpoint_count = NuSpecialFindMulti(*(NUGSCN **)(DAT_006509e8 + 0xc), checkpoints, "start", 30, 0);
            for (i = 0; i < checkpoint_count; i++) {
                eduiMenuAddItem(CheckpointMenu, eduiItemSelCreate(i, &DAT_006052ec, 0, 0, cbEdResetToSelectedCheckpoint, NuSpecialGetName(&checkpoints[i])));
            }
            // STRING: BIONICLE 0x5ccc0c
            checkpoint_count += NuSpecialFindMulti(*(NUGSCN **)(DAT_006509e8 + 0xc), &checkpoints[checkpoint_count], "section", 30 - checkpoint_count, 0);
            for (; i < checkpoint_count; i++) {
                eduiMenuAddItem(CheckpointMenu, eduiItemSelCreate(i, &DAT_006052ec, 0, 0, cbEdResetToSelectedCheckpoint, NuSpecialGetName(&checkpoints[i])));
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
    DAT_0064e4f4 = ((EDUIITEM_SLIDER *)item)->actval;
    if (WaterEdFirst == 0) {
        WaterSetOverrides(DAT_0064e4f4, 4294967296.0f, 4294967296.0f, 4294967296.0f);
    }
}

// FUNCTION: BIONICLE 0x44e9d0
static void cbEdWaterMovement(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e4fc = ((EDUIITEM_SLIDER *)item)->actval;
    if (WaterEdFirst == 0) {
        WaterSetOverrides(4294967296.0f, 4294967296.0f, 4294967296.0f, DAT_0064e4fc);
    }
}

// FUNCTION: BIONICLE 0x44ea10
static void cbEdWaterRefraction(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e4f8 = ((EDUIITEM_SLIDER *)item)->actval;
    if (WaterEdFirst == 0) {
        WaterSetOverrides(4294967296.0f, DAT_0064e4f8, 4294967296.0f, 4294967296.0f);
    }
}

// FUNCTION: BIONICLE 0x44ea50
static void cbEdWaterSpecular(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e500 = ((EDUIITEM_SLIDER *)item)->actval;
    if (WaterEdFirst == 0) {
        WaterSetOverrides(4294967296.0f, 4294967296.0f, DAT_0064e500, 4294967296.0f);
    }
}

// FUNCTION: BIONICLE 0x44ea90
static void CreateWaterEdMenu() {
    if (WaterEdMenu == NULL) {
        // STRING: BIONICLE 0x5ccc84
        WaterEdMenu = eduiMenuCreate(256, 10, 250, 400, DAT_006524ec, cbEdMenuDestroy, "Water Overrides");
        if (WaterEdMenu != NULL) {
            // STRING: BIONICLE 0x5ccc78
            eduiMenuAddItem(WaterEdMenu, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdWaterSpeed, 0.0f, 10.0f, DAT_0064e4f4, "Water Speed"));
            // STRING: BIONICLE 0x5ccc68
            eduiMenuAddItem(WaterEdMenu, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdWaterMovement, 0.0f, 10.0f, DAT_0064e4fc, "Water Movement"));
            // STRING: BIONICLE 0x5ccc54
            eduiMenuAddItem(WaterEdMenu, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdWaterRefraction, 0.0f, 100.0f, DAT_0064e4f8, "Water Refraction"));
            // STRING: BIONICLE 0x5ccc44
            eduiMenuAddItem(WaterEdMenu, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdWaterSpecular, 0.0f, 10.0f, DAT_0064e500, "Water Specular"));
        }
        WaterEdFirst = 0;
    }
}

// FUNCTION: BIONICLE 0x44ebc0
static void cbEdFogAlpha(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    char buf[0x40];

    DAT_0064e4e8 = ((EDUIITEM_SLIDER *)item)->actval;
    DAT_0064e634 = ((int)(DAT_0064e4e8 * 128.0f) << 24) | (DAT_0064e634 & 0xffffff);
    // STRING: BIONICLE 0x5ccc94
    sprintf(buf, "Fog - %d,%d,%d,%d", DAT_0064e634 & 0xff, (DAT_0064e634 >> 8) & 0xff, (DAT_0064e634 >> 16) & 0xff, DAT_0064e634 >> 24);
    NuStrCpy(FogEdMenu->title, buf);
}

// FUNCTION: BIONICLE 0x44ec50
static void cbEdFogColour(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    char buf[0x40];
    EDUIITEM_COLOURPICK *cp;

    cp = (EDUIITEM_COLOURPICK *)item;
    DAT_0064e634 = (((((int)(cp->b * 128.0f) & 0xff) | ((int)(DAT_0064e4e8 * 128.0f) << 8)) << 8 | ((int)(cp->g * 128.0f) & 0xff)) << 8) | ((int)(cp->r * 128.0f) & 0xff);
    sprintf(buf, "Fog - %d,%d,%d,%d", DAT_0064e634 & 0xff, (DAT_0064e634 >> 8) & 0xff, (DAT_0064e634 >> 16) & 0xff, DAT_0064e634 >> 24);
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
        eduiItemColourPickSetRGB(colour, (float)(DAT_0064e634 & 0xff), (float)((DAT_0064e634 >> 8) & 0xff), (float)((DAT_0064e634 >> 16) & 0xff));
        eduiMenuAddItem(sub, colour);
        eduiMenuAttach(menu, sub);
    }
}

// FUNCTION: BIONICLE 0x44ede0
static void cbEdFogNear(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e638 = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x44edf0
static void cbEdFogFar(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e63c = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x44ee00
static void CreateFogEdMenu() {
    char buf[0x40];

    if (FogEdMenu == NULL) {
        // STRING: BIONICLE 0x5ccce4
        FogEdMenu = eduiMenuCreate(10, 10, 250, 200, DAT_006524ec, cbEdMenuDestroy, "Fog");
        if (FogEdMenu != NULL) {
            // STRING: BIONICLE 0x5cccd8
            eduiMenuAddItem(FogEdMenu, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdFogAlpha, 0.0f, 2.0f, DAT_0064e4e8, "Fog Alpha"));
            eduiMenuAddItem(FogEdMenu, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, cbEdFogColourMenu, "Fog Colour"));
            // STRING: BIONICLE 0x5ccccc
            eduiMenuAddItem(FogEdMenu, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdFogNear, 0.0f, 1000.0f, DAT_0064e638, "Fog Near"));
            // STRING: BIONICLE 0x5cccc4
            eduiMenuAddItem(FogEdMenu, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdFogFar, 0.1f, 1000.0f, DAT_0064e63c, "Fog Far"));
            sprintf(buf, "Fog - %d,%d,%d,%d", DAT_0064e634 & 0xff, (DAT_0064e634 >> 8) & 0xff, (DAT_0064e634 >> 16) & 0xff, DAT_0064e634 >> 24);
            NuStrCpy(FogEdMenu->title, buf);
        }
    }
    SetMenu(FogEdMenu);
}

// FUNCTION: BIONICLE 0x44efb0
static void cbEdBurnoutThreshold(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e538 = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x44efc0
static void cbEdBurnoutIntensity(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e53c = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x44efd0
static void CreateBurnoutMenu() {
    if (BurnoutMenu == NULL) {
        // STRING: BIONICLE 0x5ccd20
        BurnoutMenu = eduiMenuCreate(10, 10, 250, 320, DAT_006524ec, cbEdMenuDestroy, "Burnout effect");
        edui_last_item->text_alignment = 2;
        if (BurnoutMenu != NULL) {
            // STRING: BIONICLE 0x5ccd10
            eduiMenuAddItem(BurnoutMenu, eduiItemToggleCreate(0, &DAT_006052ec, DAT_0064e534, 11, cbEdBurnoutToggle, "Burnout On/Off"));
            edui_last_item->highlight = DAT_0064e534;
            // STRING: BIONICLE 0x5cccfc
            eduiMenuAddItem(BurnoutMenu, eduiItemSliderCreate(0, &DAT_006052ec, 1, cbEdBurnoutThreshold, 0.0f, 2.0f, DAT_0064e538, "Burnout threshold"));
            // STRING: BIONICLE 0x5ccce8
            eduiMenuAddItem(BurnoutMenu, eduiItemSliderCreate(0, &DAT_006052ec, 1, cbEdBurnoutIntensity, 0.0f, 1.0f, DAT_0064e53c, "Burnout intensity"));
        }
    }
    SetMenu(BurnoutMenu);
}

// FUNCTION: BIONICLE 0x44f110
static void cbEdTintCol(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIITEM_COLOURPICK *cp;
    TINTSCREEN *t;
    unsigned int col;
    char buf[0x40];

    cp = (EDUIITEM_COLOURPICK *)item;
    t = &TINTS[item->uval];
    t->Col = (((unsigned char)(int)(cp->b * 128.0f) << 8 | (unsigned char)(int)(cp->g * 128.0f)) << 8 | ((int)(cp->r * 128.0f) & 0xff)) | (t->Col & 0xff000000);
    col = TINTS[item->uval].Col;
    // STRING: BIONICLE 0x5ccd30
    sprintf(buf, "Tint - %d,%d,%d,%d", col & 0xff, (col >> 8) & 0xff, (col >> 16) & 0xff, col >> 24);
    if (TintMenu != NULL) {
        NuStrCpy(TintMenu->title, buf);
    }
}

// FUNCTION: BIONICLE 0x44f1f0
static void cbEdSetForceDayNight(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e5f8 = (int)((EDUIITEM_SLIDER *)item)->actval;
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
    TINTS[item->mxgroup].Mode = item->uval + 1;
}

// FUNCTION: BIONICLE 0x44f2b0
static void cbEdTintModeMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *sub;
    int tint;

    tint = item->uval;
    // STRING: BIONICLE 0x5ccd60
    sub = eduiMenuCreate(menu->x + 10, 30, 200, 320, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, "Select blendmode");
    edui_last_item->text_alignment = 2;
    if (sub != NULL) {
        eduiMenuAddItem(sub, eduiItemToggleCreate(0, &DAT_006052ec, TINTS[tint].Mode == 1, item->uval + 1, cbEdTintMode, "MOD"));
        eduiMenuAddItem(sub, eduiItemToggleCreate(1, &DAT_006052ec, TINTS[tint].Mode == 2, item->uval + 1, cbEdTintMode, "ADD"));
        eduiMenuAddItem(sub, eduiItemToggleCreate(2, &DAT_006052ec, TINTS[tint].Mode == 3, item->uval + 1, cbEdTintMode, "SUB"));
        eduiMenuAddItem(sub, eduiItemToggleCreate(3, &DAT_006052ec, TINTS[tint].Mode == 4, item->uval + 1, cbEdTintMode, "LIGHTEN"));
        eduiMenuAddItem(sub, eduiItemToggleCreate(4, &DAT_006052ec, TINTS[tint].Mode == 5, item->uval + 1, cbEdTintMode, "DARKEN"));
        eduiMenuAttach(menu, sub);
    }
}

// FUNCTION: BIONICLE 0x44f430
static void cbEdTintColourMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *sub;
    EDUIITEM *colour;
    int tint;

    tint = item->mxgroup;
    sub = eduiMenuCreate(menu->x + 10, 30, 200, 320, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, "Select colour");
    edui_last_item->text_alignment = 2;
    if (sub != NULL) {
        // STRING: BIONICLE 0x5ccd74
        colour = eduiItemColourPickCreate(tint, &DAT_006052ec, cbEdTintCol, "TintColour");
        eduiItemColourPickSetRGB(colour, (float)(TINTS[tint].Col & 0xff), (float)((TINTS[tint].Col >> 8) & 0xff), (float)((TINTS[tint].Col >> 16) & 0xff));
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
    int arg;
    char *fmt;
    char buf[0x20];

    if (TintSelMenu == NULL) {
        // STRING: BIONICLE 0x5ccde8
        TintSelMenu = eduiMenuCreate(10, 10, 250, 200, DAT_006524ec, cbEdMenuDestroy, "Screen Tints");
        edui_last_item->text_alignment = 2;
        if (TintSelMenu != NULL) {
            for (i = 0; i < 15; i++) {
                arg = (int)TINTS[i].Name;
                if (arg == 0) {
                    // STRING: BIONICLE 0x5ccdc8
                    fmt = "Blend mode: %i";
                    arg = i;
                } else {
                    // STRING: BIONICLE 0x5ccdd8
                    fmt = "Blend mode: %s";
                }
                sprintf(buf, fmt, arg);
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
            sprintf(buf, "Start 0X%X", CurrMemWatch->Start);
            eduiMenuAddItem(sub, eduiItemSelCreate(0, &DAT_006052ec, 0, 0, NULL, buf))->text_alignment = 0;
            // STRING: BIONICLE 0x5cce64
            sprintf(buf, "Stop 0X%X", CurrMemWatch->Stop);
            eduiMenuAddItem(sub, eduiItemSelCreate(0, &DAT_006052ec, 0, 0, NULL, buf))->text_alignment = 0;
        }
        eduiMenuAttach(menu, sub);
    }
}

/* The memory watch tree (the item's uval is the first area of a level of the tree). */
// FUNCTION: BIONICLE 0x44fbc0
static void cbEdMemWatch(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    char line[0x80];
    char buf[0x84];
    MEMWATCH *top;
    MEMWATCH *p;
    EDUIMENU *sub;
    float total;
    float cur;
    float freeMem;
    int used;
    int prev;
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
        sprintf(line, "Size %1.2fM Free %1.2fM Unnac %1.1fM", (double)((float)DAT_0064ecc4 * 9.5367431640625e-07f), (double)(freeMem * 9.5367431640625e-07f), (double)((float)(((DAT_0064ecd0->intaddr - DAT_0064eccc) - used) + DAT_0064ecc4) * 9.5367431640625e-07f));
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
            d = p->Start - prev;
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
                eduiMenuAddItem(sub, eduiItemSelCreate((unsigned int)p->Child, &DAT_006052ec, 0, 0, cbEdMemWatch, line))->text_alignment = 0;
            } else {
                eduiMenuAddItem(sub, eduiItemSelCreate((unsigned int)p, &DAT_006052ec, 0, 0, cbEdMemWatch2, buf))->text_alignment = 0;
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
    DAT_0064e458 = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x450040
static void cbEdSetRespawnPickupTime(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e45c = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x450050
static void cbEdSetShootablePickupTime(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    DAT_0064e460 = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x450060
static void cbEdControlMethod(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *sub;

    // STRING: BIONICLE 0x5cd03c
    sub = eduiMenuCreate(menu->x + 30, menu->y + 30, 240, 320, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, "Control");
    if (sub != NULL) {
        // STRING: BIONICLE 0x5cd028
        eduiMenuAddItem(sub, eduiItemToggleCreate(1, &DAT_006052ec, DAT_0064e254, 1, cbEdHaloScaleOverrideToggle, "Override HaloScale"));
        // STRING: BIONICLE 0x5cd01c
        eduiMenuAddItem(sub, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdSetHaloScaleX, 0.0f, 10.0f, DAT_0064e258, "HaloScale X"));
        // STRING: BIONICLE 0x5cd010
        eduiMenuAddItem(sub, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdSetHaloScaleY, 0.0f, 10.0f, DAT_0064e25c, "HaloScale Y"));
        // STRING: BIONICLE 0x5ccffc
        eduiMenuAddItem(sub, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdSetInvulnTime, 0.0f, 10.0f, DAT_0060598c, "Player invuln time"));
        if (DAT_0064e1f8[0x7f] != 0) {
            // STRING: BIONICLE 0x5ccfe8
            eduiMenuAddItem(sub, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdSetGoldRegenSpeed, 0.0f, 30.0f, DAT_0064e458, "Gold Regen Speed"));
            // STRING: BIONICLE 0x5ccfd4
            eduiMenuAddItem(sub, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdSetRespawnPickupTime, 0.0f, 30.0f, DAT_0064e45c, "RespawnPickupTime"));
            // STRING: BIONICLE 0x5ccfc0
            eduiMenuAddItem(sub, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdSetShootablePickupTime, 0.0f, 30.0f, DAT_0064e460, "ShootablePickupTime"));
        }
        // STRING: BIONICLE 0x5ccfa8
        eduiMenuAddItem(sub, eduiItemToggleCreate(1, &DAT_006052ec, DAT_0064e260, 1, cbEdTargetScaleOverrideToggle, "Override TargetScale"));
        // STRING: BIONICLE 0x5ccf98
        eduiMenuAddItem(sub, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdSetTargetScaleX, -20.0f, 40.0f, DAT_0064e264, "TargetScale X"));
        // STRING: BIONICLE 0x5ccf88
        eduiMenuAddItem(sub, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdSetTargetScaleY, -20.0f, 40.0f, DAT_0064e268, "TargetScale Y"));
        // STRING: BIONICLE 0x5ccf78
        eduiMenuAddItem(sub, eduiItemSliderCreate(1, &DAT_006052ec, 0, cbEdSetTargetScaleZ, -20.0f, 40.0f, DAT_0064e26c, "TargetScale Z"));
    }
    eduiMenuAttach(menu, sub);
}

/* The weapon config menu: picks a weapon by name and edits the current attributes. */
// FUNCTION: BIONICLE 0x4502c0
static void cbEdWeaponSelect(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIITEM *it;

    CurrWeapAttrib->Field28 = item->uval;
    CurrWeapAttrib->Field24 = WeaponManager::BulletDefs[item->uval].Name;
    for (it = menu->top; it != NULL; it = it->succ) {
        it->highlight = 0;
    }
    item->highlight = 1;
    NuStrCpy(menu->title, CurrWeapAttrib->Field24);
    NuStrCpy(menu->parent->top->txt, CurrWeapAttrib->Field24);
}

// FUNCTION: BIONICLE 0x450330
static void cbEdWeaponList(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *sub;
    EDUIITEM *it;
    int i;
    int same;

    sub = eduiMenuCreate(menu->x + 30, menu->y + 30, 240, 240, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, BigBlankName);
    NuStrCpy(sub->title, CurrWeapAttrib->Field24);
    for (i = 0; i < WeaponManager::NumBulletTypes; i++) {
        same = NuStrICmp(WeaponManager::BulletDefs[i].Name, CurrWeapAttrib->Field24) == 0;
        it = eduiMenuAddItem(sub, eduiItemSelCreate(i, &DAT_006052ec, same, 0, cbEdWeaponSelect, WeaponManager::BulletDefs[i].Name));
        if (it != NULL && same) {
            sub->curr = it;
        }
    }
    eduiMenuAttach(menu, sub);
}

// FUNCTION: BIONICLE 0x450400
static void cbEdSetWeaponHeat(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    CurrWeapAttrib->Heat = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x450420
static void cbEdSetWeaponCool(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    CurrWeapAttrib->Cool = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x450440
static void cbEdSetWeaponDelay(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    CurrWeapAttrib->Delay = ((EDUIITEM_SLIDER *)item)->actval;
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
                if (CurrWeapAttrib->Info != NULL) {
                    sub = eduiMenuCreate(menu->x + 30, menu->y + 30, 240, 320, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, (char *)(CurrWeapAttrib->Info->NameOffset + CurrWeapAttrib->Info->Base));
                } else {
                    sub = eduiMenuCreate(menu->x + 30, menu->y + 30, 240, 320, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, def->Name);
                }
                if (sub != NULL) {
                    it = eduiMenuAddItem(sub, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, cbEdWeaponList, BigBlankName));
                    if (it != NULL) {
                        NuStrCpy(it->txt, CurrWeapAttrib->Field24);
                    }
                    // STRING: BIONICLE 0x5cd074
                    eduiMenuAddItem(sub, eduiItemSliderCreate(1, &DAT_006052ec, 1, cbEdSetWeaponHeat, 0.0f, 1.0f, CurrWeapAttrib->Heat, "Heat"));
                    // STRING: BIONICLE 0x5cd06c
                    eduiMenuAddItem(sub, eduiItemSliderCreate(1, &DAT_006052ec, 1, cbEdSetWeaponCool, 0.0f, 20.0f, CurrWeapAttrib->Cool, "Cool"));
                    // STRING: BIONICLE 0x5cd064
                    eduiMenuAddItem(sub, eduiItemSliderCreate(1, &DAT_006052ec, 1, cbEdSetWeaponDelay, 0.0f, 5.0f, CurrWeapAttrib->Delay, "Delay"));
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
        cs = theCutSceneManager->Find(item->uval);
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
        cs = theCutSceneManager->Find(item->uval);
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
        cs = theCutSceneManager->Find(item->uval);
        if (cs != NULL) {
            sub = eduiMenuCreate(menu->x + 30, menu->y + 30, 240, 320, DAT_006524ec, (eduimcb *)cbEdLevelDestroyOnSelect, cs->Name);
            if (sub != NULL) {
                if (cs->Cinematic != 0) {
                    // STRING: BIONICLE 0x5cd0cc
                    eduiMenuAddItem(sub, eduiItemSelCreate(item->uval, &DAT_006052ec, 0, 0, cbEdCutscenePlay, "Play"));
                    eduiMenuAttach(menu, sub);
                    return;
                }
                theCutSceneManager->Play(cs, 0, 1, 0, 1, 0, 0, -1, 0, 0);
                // STRING: BIONICLE 0x5cd0bc
                eduiMenuAddItem(sub, eduiItemSliderCreate(item->uval, &DAT_006052ec, 0, cbEdCutsceneTime, 0.0f, instNuGCutSceneTotalTime((struct instNUGCUTSCENE_s *)cs), 0.0f, "Time Slider (s)"));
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


/* Raw fields of the GameSystem (not laid out in gamesys.h yet): int and float at a byte offset. */
#define GF(off) (*(int *)((char *)this + (off)))
#define GFF(off) (*(float *)((char *)this + (off)))

extern int DAT_006c95d8;
extern int DAT_006c957c;
extern int gui_input_blocked_65251c;
extern int DAT_0064e4a4;
extern float DAT_0064ebb4;
extern float DAT_0064e4ac;
extern char DAT_0064e4b0;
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
        if (GF(0x5b4) != 0) {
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
        if ((DAT_006517c0 == NULL || DAT_006517c0->LevelComplete(NULL, 0, 1) == 0) && (DAT_00652cbc == NULL || *(float *)((char *)DAT_00652cbc + 0x12f8) == 0.0f) && (CanPause() == 0 || GF(0xc8) == 0) && BlockXButtonTillReleased == 0) {
            TheProfile.BlockingMenuInProgress();
        }
        BlockXButtonTillReleased = 0;
    }
    if (HardwareCheckState == 7) {
        if (((CanPause() != 0 && GF(0xc8) != 0) || BlockXButtonTillReleased != 0 || TheProfile.BlockingMenuInProgress() != 0) && DAT_006c95d8 != 0 && DAT_006c957c != 0 && MenuInMemoryCard() == 0) {
            NewMenu(0x3f3, 0, -1);
        }
    }
}

// FUNCTION: BIONICLE 0x450a80
void GameSystem::Process() {
    PcInput_SetKeyboardUiOverride((GF(0x3c0) != 0 || (DAT_0064dc44 != NULL && (((char *)DAT_0064dc44)[0x3a8] & 8) != 0)) ? 1 : 0);
    if (DAT_0064e1f8[0xa8] != 0 && DAT_0064ebb4 > 2.0f && DAT_0064dc44 == NULL) {
        DAT_0064e1f8[0x4b] = 1;
    }
    IsOnStatusScreen = 0;
    if (gui_input_blocked_65251c == 0 && DAT_0064e498 == 0) {
        GFF(0xadc) = FRAMETIME + GFF(0xadc);
    }
    GFF(0xae0) = FRAMETIME + GFF(0xae0);
    if (GFF(0xadc) > 1.0f && DAT_0064e4a4 == 0 && GFF(0xadc) < 1.5f) {
        DAT_0064e1ac = 0;
    }
    if (GF(0x3cc) != 0) {
        NuEmptyFolded();
        GF(0x3cc)--;
        if (GF(0x3cc) == 0) {
            GF(0x3d0) = 1;
        }
    }
    if (GFF(0x524) > 0.0f) {
        GFF(0x524) = GFF(0x524) - 0.05f;
    }
    if (GFF(0x524) < 0.001f) {
        GF(0x524) = 0;
    }
    if (DAT_0064e1f8[0x2c] != 0 && DAT_0064e4b0 != 0) {
        if (ProcessTimer(DAT_0064e4ac) != 0) {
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
static int qseed;
// GLOBAL: BIONICLE 0x64e060
static int ValidFirst;

// FUNCTION: BIONICLE 0x450c30
void GameSystem::Reset() {
    GF(0xaf0) = 0;
    GF(0x5e8) = 1;
    GF(0x5ec) = 1;
    GF(0x5d8) = 0;
    GF(0x5dc) = 0;
    GF(0x5e0) = 0;
    GF(0x5e4) = 0;
    srand(0);
    qrand_seed = 0x3039;
    NuRandSeed(0);
    DebrisSetSeed(0);
    NuRandSetSeed(NULL, 0);
    ValidFirst = 0;
    qseed = 0;
    TintStrength0 = 0;
    GF(0xadc) = 0;
    GF(0x524) = 0;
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
    GF(0xcc) = 0;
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
    GF(0x1a0) = 0;
    GF(0x19c) = 0;
    GF(0x5b0) = 0;
    DebFreeAllCreatedEffects();
    DebFreeAllChunksInstantly();
}

// FUNCTION: BIONICLE 0x451b40
void GameSystem::LoadLoadingScreen1(char *FileName, int a5, VARIPTR *Pntr, int Size) {
    LoadLoadingScreen(&FileName, LoadingScreenMtl, LoadingScreenTexId, 1, a5, Pntr, Size, &LoadingScreenBufferStart, &LoadingScreenBufferEnd, &LoadingMasksPntr);
}

// FUNCTION: BIONICLE 0x451b90
void GameSystem::LoadLoadingMasks(int a5, VARIPTR *Pntr, int Size) {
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
    sprintf(files[4], "unlock\\imgs\\char_%i.pnt", Game.LevelsAvailable->UnlockBonusId[DAT_0064e274] + 1);
    Table[4] = files[4];
    CannisterChar = Game.LevelsAvailable->UnlockCharId[DAT_0064e274];
    if (CannisterChar == -1) {
        // STRING: BIONICLE 0x5cad2c
        sprintf(files[5], " ");
    } else {
        sprintf(files[5], "unlock\\imgs\\char_%i.pnt", CannisterChar + 1);
    }
    Table[5] = files[5];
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
    PortalRoomList = NULL;
}

// FUNCTION: BIONICLE 0x451cf0
void GameSystem::AddOnceOnly(VARIPTR *Pntr, VARIPTR *End) {
    // STRING: BIONICLE 0x5cd2a0
    Game.MemWatchStart("Evreser");
    int start = Pntr->intaddr;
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
    TintStrength0 = 0;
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
                        eduiMenuAddItem(sub, eduiItemSelCreate((unsigned int)node, &DAT_006052ec, 0, 0, cbEdCutscenePick, cs->Name));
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
                        eduiMenuAddItem(sub, eduiItemSelCreate((unsigned int)node, &DAT_006052ec, 0, 0, cbEdCutscenePick, cs->Name));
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
            eduiMenuAddItem(GameChangesMenu, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, (eduicb *)cbEdResetMenu, "Reset"));
            if (DAT_0064cdd0 != 0) {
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
                    eduiMenuAddItem(GameChangesMenu, eduiItemSelCreate((unsigned int)Game.MemoryWatchFirst, &DAT_006052ec, 0, 0, cbEdMemWatch, "Mem Watch"));
                }
                eduiMenuAddItem(GameChangesMenu, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, cbEdControlMethod, "Control"));
                // STRING: BIONICLE 0x5cd31c
                eduiMenuAddItem(GameChangesMenu, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, cbEdWeaponConfig, "Weapon Config"));
                // STRING: BIONICLE 0x5cd308
                eduiMenuAddItem(GameChangesMenu, eduiItemSelCreate(1, &DAT_006052ec, 0, 0, cbEdCutscenePickType, "Cutscene Preview"));
            } else {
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
struct edreg_s;
typedef struct edreg_s EDREG;
struct edreg_s {
    EDREG *succ;
    EDREG *prev;
    char *name;
    void (*Init)(void);
    void (*Close)(void);
    void (*Enter)(void);
    void (*Leave)(void);
    void (*Apply)(void);
    void (*Write)(void);
    void (*Read)(void);
    int ckid;
    int (*Proc)(float frametime, NUPAD *ctlpad);
    void (*Render)(void);
    int disabled;
};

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
    *(short *)((char *)this + 0x124) = MaxGenFlag() + 1;
    GenFlags = InitGenFlags_Buffer;
    memset(InitGenFlags_Buffer, 0, sizeof(InitGenFlags_Buffer));
    DAT_0064e1f8[0x10] = 0;
    GFF(0x384) = 15.0f;
    GFF(0x388) = 15.0f;
    GFF(0x380) = 5.0f;
    GF(0x42c) = 0;
    MemoryWatchCurrent = NULL;
    MemoryWatchFirst = NULL;
    MemWatchMemPermanent = 1;
    for (i = 0; i < 32; i++) {
        for (j = 0; j < 3; j++) {
            ((int *)((char *)this + 0x6b0))[(i * 3 + j) * 2] = 0;
            ((int *)((char *)this + 0x6b0))[(i * 3 + j) * 2 + 1] = 1;
        }
    }
    for (i = 0; i < 18; i++) {
        GF(0x9b0 + i * 4) = 0;
    }
    GF(0x378) = 0;
    GF(0x37c) = 0;
    GF(0x464) = 0;
    GF(0x524) = 0;
    GF(0x528) = 0;
    GF(0x46c) = 0;
    GF(0x4fc) = 0;
    GF(0x50c) = 0;
    GF(0x510) = 0;
    GF(0x514) = 0;
    GF(0x394) = 13;
    GFF(0x560) = 50.0f;
    GFF(0x564) = 500.0f;
    GFF(0x568) = 30.0f;
    GFF(0x56c) = 400.0f;
    GF(0x40c) = 1;
    GF(0x45c) = 1;
    GFF(0x410) = 1.0f;
    GF(0xaec) = 1;
}
