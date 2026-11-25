#include "download.h"
#include "gamesys.h"

#include <stddef.h>
extern "C" {
#include "numtx.h"
bgprocinfo_s *bgPostRequest(void (*dofn)(), void (*ackfn)(), void *data, int datasize);
void bgProcAbortAll(void);
}
extern "C" {
#include "edtools/edui.h"
}
#include "frontend.h"

/* game/download.cpp part 1 (PS2: Bionicle.ps2/download.cpp, PC 0x423b20-0x42bab0): the
 * download manager and its background loader. */

extern char *DAT_0064e1f8;
extern int DAT_0064e474;
extern int DAT_0064e4a8;
extern int *DAT_0064dc44;

/* Layout checks against the PC's code. */
#define OFFCHK(name, off, expr) extern char name[((int)(expr) == (off)) ? 1 : -1]
OFFCHK(chk_spine, 0x3070, (int)offsetof(DownloadManager, Spine));
OFFCHK(chk_face, 0x3bd0, (int)offsetof(DownloadManager, Face));
OFFCHK(chk_weapon, 0x3e20, (int)offsetof(DownloadManager, Weapon));
OFFCHK(chk_char, 0x3fd0, (int)offsetof(DownloadManager, Character));
OFFCHK(chk_bgproc, 0x40c0, (int)offsetof(DownloadManager, BGProc));
OFFCHK(chk_bginfo, 0x40e0, (int)offsetof(DownloadManager, BGInfo));
OFFCHK(chk_console, 0x40f0, (int)offsetof(DownloadManager, ConsoleId));
OFFCHK(chk_idle, 0x3040 + 0x10, (int)offsetof(DownloadManager, Toy) + (int)offsetof(ToyResidentManager, IdleTimer) );
OFFCHK(chk_toy_rtl, 0x24a0 + 0x10, (int)offsetof(DownloadManager, Toy) + (int)offsetof(ToyResidentManager, RtlLights));
OFFCHK(chk_toy_anim, 0x3058 + 0x10, (int)offsetof(DownloadManager, Toy) + (int)offsetof(ToyResidentManager, Anim_State));
OFFCHK(chk_spine_all, 0xb50 + 0x3070, (int)offsetof(DownloadManager, Spine) + (int)offsetof(SpineResidentManager, AllLoaded));
OFFCHK(chk_face_laser, 0x240 + 0x3bd0, (int)offsetof(DownloadManager, Face) + (int)offsetof(FaceResidentManager, LaserRange));
OFFCHK(chk_weap_anim, 0x188 + 0x3e20, (int)offsetof(DownloadManager, Weapon) + (int)offsetof(WeaponResidentManager, AnimState));
OFFCHK(chk_char_ui, 0xec + 0x3fd0, (int)offsetof(DownloadManager, Character) + (int)offsetof(CharacterResidentManager, UpdateMenu));

// GLOBAL: BIONICLE 0x64ce84
DownloadManager *TheDownloadManager;

// GLOBAL: BIONICLE 0x64cec8
int BGRequestsPending;

// GLOBAL: BIONICLE 0x64cecc
int BGRequestsPosted;

// FUNCTION: BIONICLE 0x425260
void ToyResidentManager::ResetIdleTimer() {
    IdleTimer = 30.0f;
}

// FUNCTION: BIONICLE 0x4274e0
int DownloadManager::BGLoading() {
    if (BGLoadTimer == 0 && BGProc == NULL && BGInfo.BGAction == 0) {
        return 0;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x427510
void DownloadManager::BGPostRequest(int Priority, DOWNLOADINFO *Info) {
    if (BGDoImmediately != 0) {
        Info->Func(Info);
    } else if (Priority > BGReq_Priority) {
        BGReq_Priority = Priority;
        BGReq = *Info;
    }
    BGRequestsPending++;
    BGRequestsPosted++;
}

// FUNCTION: BIONICLE 0x429690
void DownloadManager::BGPostRequest(int Priority, int Type, int ParamA, int ParamB) {
    DOWNLOADINFO DownloadInfo;

    DownloadInfo.Func = BGPostRequestCallback;
    DownloadInfo.BGAction = Type;
    DownloadInfo.BGParamA = ParamA;
    DownloadInfo.BGParamB = ParamB;
    BGPostRequest(Priority, &DownloadInfo);
}

// FUNCTION: BIONICLE 0x4296d0
DownloadManager::~DownloadManager() {
    if (TheDownloadManager == this) {
        TheDownloadManager = NULL;
    }
}

// FUNCTION: BIONICLE 0x4276c0
void DownloadManager::BGPostRequestCallback(DOWNLOADINFO *Info) {
    switch (Info->BGAction) {
    case 1:
        TheDownloadManager->Face.BgProc(Info);
        return;
    case 2:
        TheDownloadManager->Spine.BgProc(Info);
        return;
    case 3:
        TheDownloadManager->Toy.BgProc(Info);
        return;
    case 4:
        TheDownloadManager->Weapon.BgProc(Info);
        return;
    case 5:
        TheDownloadManager->Character.BgProcStandard(Info);
        return;
    case 6:
        TheDownloadManager->Character.BgProcPermanent(Info);
        return;
    case 9:
        ((PlayGRoomStuff *)((char *)DAT_0064dc44 + 0x2e4c))->BgLoadCutScene(Info);
        return;
    case 7:
        TheDownloadManager->Toy.BgLoadIdle(Info);
        break;
    }
}

// FUNCTION: BIONICLE 0x4275f0
void DownloadManager::BeginLevel(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End) {
    Toy.EnterLevel();
}

// FUNCTION: BIONICLE 0x427600
void DownloadManager::ExitLevel(leveldata_s *Lev, int Completed) {
    Character.BossMaskCharDef = NULL;
    BGProc = NULL;
    BGInfo.BGAction = 0;
    BGReq_Priority = -1;
    if (Toy.PirakaBufferStage != 0) {
        BGReq_Priority = -1;
    }
    bgProcAbortAll();
}

// FUNCTION: BIONICLE 0x427640
void DownloadManager::Render(int Param) {
    if (Character.DisplayMenu != NULL) {
        eduiMenuRender(Character.DisplayMenu);
    }
}

// FUNCTION: BIONICLE 0x427580
void DownloadManager::BGActionRequest() {
    int Priority;

    Priority = BGReq_Priority;
    BGReq_Priority = -1;
    if (Priority >= 0 && BGLoadTimer == 0 && BGProc == NULL && BGInfo.BGAction == 0) {
        BGInfo = BGReq;
        BGLoadTimer = 2;
    }
}

// FUNCTION: BIONICLE 0x427660
void DownloadManager::BGDo(bgprocinfo_s *Info) {
    DOWNLOADINFO *Req = (DOWNLOADINFO *)((char *)Info + 0x10);
    void (*Func)(DOWNLOADINFO *) = Req->Func;

    BGRequestsPending--;
    if (Func != NULL) {
        Func(Req);
    }
    TheDownloadManager->BGProc = NULL;
    TheDownloadManager->BGInfo.BGAction = 0;
}

// FUNCTION: BIONICLE 0x427790
void DownloadManager::BGAck(bgprocinfo_s *Info) {
    BGRequestsPending--;
    TheDownloadManager->BGProc = NULL;
    TheDownloadManager->BGInfo.BGAction = 0;
    TheDownloadManager->BGReq_Priority = -1;
}

// FUNCTION: BIONICLE 0x42b970
void DownloadManager::Reset() {
    BGReq_Priority = -1;
}

// FUNCTION: BIONICLE 0x42b2a0
void DownloadManager::LoadLevelData(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End) {
    BGDoImmediately = 1;
    if (DAT_0064e1f8[0x29] == 0) {
        // STRING: BIONICLE 0x5c998c
        Game.MemWatchStart("Weapon");
        Game.MemWatchStop();
        // STRING: BIONICLE 0x5c9984
        Game.MemWatchStart("Face");
        Face.LaserRange = 10.0f;
        Game.MemWatchStop();
        // STRING: BIONICLE 0x5c9980
        Game.MemWatchStart("Toy");
        ToyResidentManager *t = &Toy;
        NuMtxCopy((NUMTX *)&t->HeadPositionMtx[0], &numtx_identity);
        NuMtxCopy((NUMTX *)&t->WeaponPositionMtx[0], &numtx_identity);
        t->ResetToy();
        Game.MemWatchStop();
        // STRING: BIONICLE 0x5c9974
        Game.MemWatchStart("Character");
        Character.LoadLevelData(Lev, Pntr, End);
        Game.MemWatchStop();
    }
    BGDoImmediately = 0;
}

// FUNCTION: BIONICLE 0x42b380
void DownloadManager::ProcessEvenWhenPaused(gamepad_s *GamePad, NUPAD **Pad) {
    if (DAT_0064e1f8[0x29] == 0) {
        Weapon.ProcessEvenWhenPaused();
        Face.ProcessEvenWhenPaused();
        Spine.ProcessEvenWhenPaused();
        if (DAT_0064e474 != 0 && Toy.ConsoleId == -1) {
            Toy.ConsoleId = -1;
        }
        Character.ProcessEvenWhenPaused(Pad);
    }
    BGActionRequest();
    BGLoadTimer--;
    if (BGLoadTimer <= 0) {
        BGLoadTimer = 0;
    }
    if (DAT_0064e1f8[0xa5] == 0 && BGProc == NULL && BGLoadTimer == 0 && BGInfo.BGAction != 0) {
        if (DAT_0064e4a8 == 0) {
            BGProc = bgPostRequest((void (*)())BGDo, (void (*)())BGAck, &BGInfo, 0x10);
        } else {
            bgProcAbortAll();
        }
    }
}

// FUNCTION: BIONICLE 0x42b7b0
void DownloadManager::Initialise(int SoftReset, VARIPTR *Buffer, VARIPTR *BufferEnd) {
    if (SoftReset == 0) {
        BGDoImmediately = 1;
        Game.MemWatchStart("Toy");
        Toy.InitialiseOnce(Buffer, *BufferEnd, this);
        Game.MemWatchStop();
        Game.MemWatchStart("Weapon");
        Weapon.InitialiseOnce(Buffer, *BufferEnd, this);
        Game.MemWatchStop();
        Game.MemWatchStart("Face");
        FaceResidentManager *f = &Face;
        (f->Parent = this, f)->LoadAll(Buffer, *BufferEnd);
        f->AllLoaded = 1;
        Game.MemWatchStop();
        // STRING: BIONICLE 0x5c9a20
        Game.MemWatchStart("Spine");
        Spine.LoadAll(Buffer, *BufferEnd, this);
        Game.MemWatchStop();
        Game.MemWatchStart("Character");
        Character.InitialiseOnce(Buffer, *BufferEnd, this);
        Game.MemWatchStop();
        BGDoImmediately = 0;
    }
    BGReq_Priority = -1;
}

// FUNCTION: BIONICLE 0x42b8d0
DownloadManager::DownloadManager(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    Toy.ConsoleId = -1;
    Toy.CurrentSelectedAnimState = -1;
    Toy.CurrentSelectedAnimBody = -1;
    Face.ConsoleId = -1;
    Weapon.ConsoleId = -1;
    Character.ConsoleId = -1;
    Character.UpdateMenu = 1;
    Type = TT_DOWNLOADMANAGER;
    TheDownloadManager = this;
    ConsoleId = -1;
    Initialise(0, Buffer, BufferEnd);
}
