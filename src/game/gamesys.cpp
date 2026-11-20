#include "gamesys.h"

#include "gui/guimaker/guimaker.h"

extern "C" {
#include "folded.h"
#include "numem.h"
#include "nufile.h"
#include "nurndr.h"
#include "nutex.h"
#include "nuportal.h"
#include "nustring.h"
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
void Func_46da50(char *name, int arg);

/* game/gamesys.cpp (PS2: Bionicle.ps2/gamesys.cpp): the game's top-level object, one per
 * run. Part 1: 0x44b3a0-0x44be00 (up to InterpretPad). */

/* The nameid tables SetGenFlag and MaxGenFlag walk (game/support.cpp's ConvertNameToId). */
struct NAMEID;
struct NAMEIDLIST {
    NAMEID *list;
    int unknown;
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
void RemoveDependanciesThings(int DepType, int Id);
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
extern LEVELSAVAIL *DAT_0064e0f0;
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
extern Unk6529e8 *DAT_006529e8;
extern char *DAT_006509e8;
extern float FRAMETIME;
void Func_46da50(char *name, int arg);

extern int DAT_0064e074;
extern VARIPTR *DAT_0064ecd0;
extern int DAT_0064e27c[4];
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
                if (DAT_0064e0f0->Field0b50[slot] == 0) {
                    // STRING: BIONICLE 0x5caa98
                    Func_46da50("FrontEnd_Hub", 2);
                } else {
                    // STRING: BIONICLE 0x5cb134
                    Func_46da50("PirakaBeach", 2);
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
    TheProfile.Func_49c6b0();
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
        if (DAT_006517c0->Field21d8 != 0.0f || DAT_006517c0->Field21f8 != 0 || DAT_0064dd28 != 0.0f) {
            return 0;
        }
    }
    if (DAT_006529e8 != NULL && DAT_006529e8->Field740 > 0) {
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
        sprintf(files[i], "unlock\\imgs\\mask_%i.pnt", DAT_0064e27c[i] + 1);
        Table[i] = files[i];
    }
    // STRING: BIONICLE 0x5cd260
    sprintf(files[4], "unlock\\imgs\\char_%i.pnt", DAT_0064e0f0->Field0768[DAT_0064e274] + 1);
    Table[4] = files[4];
    CannisterChar = DAT_0064e0f0->Field06a0[DAT_0064e274];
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
    DAT_0064dd48 = Pntr->intaddr;
    Pntr->intaddr = ReserveMemSize + DAT_0064dd48;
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
    DumpLoadingScreen(End, LevelsAvailable->Field0a88[LevelsAvailable->Field00c], 8, LoadingScreenTexId, LoadingScreenMtl, (int *)&LoadingScreenBufferStart, &LoadingScreenBufferEnd);
    DAT_006518d8 = 0x66;
    DumpLoadingScreen(End, LevelsAvailable->Field0a88[LevelsAvailable->Field00c], 4, LoadingMasksTexId, LoadingMasksMtl, (int *)&LoadingMasksStart, &LoadingMasksEnd);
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
