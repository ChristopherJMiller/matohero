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
#include "charsys/charbase.h"
#include "WeaponManager.h"
#include "lev.h"
#include "cutscn.h"

/* game/download.cpp part 1 (PS2: Bionicle.ps2/download.cpp, PC 0x423b20-0x42bab0): the
 * download manager and its background loader. */

extern char *DAT_0064e1f8;
extern int DAT_0064e474;
extern int DAT_0064e4a8;
extern int *DAT_0064dc44;
extern FPSPlayer *DAT_00652cbc;
extern float FRAMETIME;
extern CHARACTERATTRIB DAT_0063a7c0[7];
extern "C" int sprintf(char *buffer, const char *format, ...);
extern "C" {
void VFX_RequestCutscenes(int vfx_id, char force_reload);
char *VFX_GetCutsceneNamesForVFX(int vfx_id);
char VFX_CutsceneLoaded(char *name, NUGCUTSCENE *cut);
char VFX_CutsceneUnloaded(char *name, NUGCUTSCENE *cut);
int VFX_GetByName(char *vfx_name);
int GetSfxId(char *name);
}
struct VuVecData;
extern VuVecData v00m1;
extern TOYATTRIB DAT_0063a2f8[2];
extern int DAT_0064e230;
extern int DAT_0064e234;
extern int DAT_0064e47c;
extern int DAT_0064e478;
extern WeaponManager *TheWeaponManager;
extern char *DAT_006509e8;
extern unsigned int DAT_0064eccc;
extern VARIPTR *DAT_0064ecd0;
extern int DAT_0064ebb0;
extern char *DAT_0064eb30[16];
extern creaturedata_s *DAT_0064eb70[16];
extern creaturedata_s *DAT_0064ea88[18];
extern int DAT_0064e208[3];
extern int DAT_0064e214[7];
extern int DAT_0064ebc8;
extern int DAT_005fa70c;
extern int DifficultyLevel[32][3][2];
extern CreatureData CData;
int LoadWeaponCutscenes(VARIPTR *Buffer, VARIPTR End);
void LoadBulletCutscenes(BULLETDEF *Bullet, int Slot, VARIPTR *Buffer, VARIPTR *End);
void LoadBulletNameCutscenes(char *Name, int Mode, int Slot, VARIPTR *Buffer, VARIPTR *End);
extern char *DAT_0064d410;
#define TheFrontEnd ((FrontEnd *)DAT_0064dc44)
#define CURLEV ((leveldata_s *)DAT_006509e8)
/* creaturedata_s members lev.h keeps in its padding. */
#define CD_LOADTYPE(c) (*(int *)((char *)(c) + 0x568))
#define CD_MEMSTART(c) (*(int *)((char *)(c) + 0x780))
#define CD_MEMEND(c) (*(int *)((char *)(c) + 0x784))
#define CD_ISBOSSMASK(c) (*(int *)((char *)(c) + 0x2ac))
/* The name of a chardef (its text is the PC's own buffer). */
#define CHARDEF_NAME(cd) ((char *)(cd)->text_base + (cd)->name)
/* Every material of a loaded body is drawn late and opaque-sorted. */
#define FIX_BODY_MATERIALS(cd) \
    { \
        NUHGOBJ *obj_ = (cd)->obj; \
        int m_ = 0; \
        while (m_ < obj_->nummtl) { \
            NUMTL *mtl_ = obj_->mtls[m_]; \
            mtl_->sort_pri = 0xd2; \
            mtl_->attrib.alpha = 1; \
            m_++; \
        } \
    }
extern "C" {
#include "nuvec.h"
}
int SafeCharBaseCloseCharDef(CHARDEF *CharDef);
int charbaseInitCharDef(CHARDEF *cd, VARIPTR *ptr, VARIPTR end, char *prefix);
int charbaseSetAnim(CHARINST *i, int state, int flags);
void TidyMtx(VuMtx *Mtx);

/* A weapon's attributes (PS2: weapattrib_s, 0x130; same offsets on the PC). */
struct weapattrib_s {
    /* 0x000 */ CHARDEF *CharDef;
    /* 0x004 */ int Anim[8];
    /* 0x024 */ char *BulletTypeName;
    /* 0x028 */ int BulletType;
    char pad_02c[0x130 - 0x2c];
};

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

// FUNCTION: BIONICLE 0x4243b0
int WeaponResidentManager::GetCurrentSlot() {
    if (DAT_00652cbc == NULL) {
        return 0;
    }
    return DAT_00652cbc->CurrentCharacterSlot;
}

static __forceinline int GetCurrentSlotInline() {
    if (DAT_00652cbc == NULL) {
        return 0;
    }
    return DAT_00652cbc->CurrentCharacterSlot;
}

// FUNCTION: BIONICLE 0x4243d0
int WeaponResidentManager::ProcessCharInst() {
    CHARINST *ci = PermWeap[GetCurrentSlotInline()].CharInst;


    if (ci != NULL) {
        ci->mtx = *(NUMTX *)&DrawMtx;
        return charbaseUpdateInst(ci, FRAMETIME);
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4244f0
void WeaponResidentManager::BeginFire(int WeapId) {
    if (WeapId >= 0 && WeapId < 7) {
        if (PermWeap[WeapId].CharInst != NULL) {
            *(int *)((char *)PermWeap[WeapId].CharInst + 0x44) = -1;
        }
        AnimState[WeapId] = 2;
    }
}

// FUNCTION: BIONICLE 0x424de0
int ToyResidentManager::GetCurrentBody() {
    if (DAT_00652cbc != NULL && DAT_00652cbc->CurrentCharacterSlot >= 6) {
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4251d0
void ToyResidentManager::FixupVFX() {
    // STRING: BIONICLE 0x5c9828
    HandVFX[0] = VFX_GetByName("red_confx");
    // STRING: BIONICLE 0x5c981c
    HandVFX[1] = VFX_GetByName("blue_confx");
    // STRING: BIONICLE 0x5c9810
    HandVFX[2] = VFX_GetByName("green_confx");
    // STRING: BIONICLE 0x5c9804
    HandVFX[3] = VFX_GetByName("white_confx");
    // STRING: BIONICLE 0x5c97f8
    HandVFX[4] = VFX_GetByName("brown_confx");
    // STRING: BIONICLE 0x5c97ec
    HandVFX[5] = VFX_GetByName("black_confx");
    HandVFX[6] = VFX_GetByName("black_confx");
    CurrentHandVFX = -1;
}

// FUNCTION: BIONICLE 0x4252e0
int ZonePirakaType(int Type) {
    switch (Type) {
    default:
        return 6;
    case 3:
        return 6;
    case 4:
        return 7;
    case 5:
        return 11;
    case 6:
        return 10;
    case 7:
        return 8;
    case 8:
        return 9;
    case 9:
        return 12;
    }
}

// FUNCTION: BIONICLE 0x425340
int ZonePiraka(int LevSlot) {
    int Type;

    if (LevSlot == -1) {
        LevSlot = Game.LevelsAvailable->CurrentLevelSlot;
    }
    Type = Game.LevelsAvailable->LevelType[LevSlot];
    if (Type >= 3 && Type <= 8) {
        if (TheProfile.GetPirakaUnlocked(6) != 0) {
            return 12;
        }
        return ZonePirakaType(Type);
    }
    return -1;
}

// FUNCTION: BIONICLE 0x4245a0
void FaceResidentManager::SetCharInst(int Slot) {
    FACEATTRIB *Attrib = RequestAttrib[Slot];

    if (Attrib != NULL) {
        CharInst[Slot] = charbaseAllocInstByCharDef(Attrib->CharDef);
        if (CharInst[Slot] != NULL) {
            CharInst[Slot]->rootfn = NULL;
            CharInst[Slot]->rootdata = TheDownloadManager;
            CharInst[Slot]->poi_channel_data = TheDownloadManager;
        }
    }
    CurrentAttrib[Slot] = Attrib;
}

/* The character attributes (PS2: CharacterAttrib[]): the PC's CHARACTERATTRIB keeps them raw. */
#define CHARATTR_FACE(Char) ((FACEATTRIB *)((char *)(Char) + 0x260))
#define CHARATTR_SPINE(Char) ((SPINEATTRIB *)((char *)(Char) + 0x2a0))
#define CHARATTR_WEAPON(Char, Level) ((WEAPATTRIB *)((char *)(Char) + 0x2b0 + (Level) * 0x130))

// FUNCTION: BIONICLE 0x424180
void ClearVFXCutscene(int vfx_id, int colourSlot) {
    char *Name;
    CutSceneInfo *csi;

    Name = VFX_GetCutsceneNamesForVFX(vfx_id);
    while (Name != NULL) {
        csi = theCutSceneManager->FindPlayerCutScene(Name, colourSlot);
        if (csi != NULL) {
            VFX_CutsceneUnloaded(Name, csi->gcutscene);
            theCutSceneManager->RemoveWeaponCSI(csi);
            csi = theCutSceneManager->FindNonPlayerCutScene(Name, colourSlot);
            if (csi != NULL) {
                VFX_CutsceneLoaded(Name, csi->gcutscene);
            }
        }
        Name = VFX_GetCutsceneNamesForVFX(vfx_id);
    }
}

// FUNCTION: BIONICLE 0x423e80
void WeaponResidentManager::SetCharInst(int Slot) {
    PERMWEAP *Perm = &PermWeap[Slot];
    WEAPATTRIB *Attrib = Perm->RequestAttrib;

    if (Attrib != NULL) {
        Perm->CharInst = charbaseAllocInstByCharDef(Attrib->CharDef);
        if (Perm->CharInst != NULL) {
            GenWeapon::FixUpAnims(Perm->CharInst->cd);
            Perm->CharInst->rootfn = NULL;
            Perm->CharInst->rootdata = (void *)(Slot * 2);
            Perm->CharInst->poi_channel_data = Perm->CharInst->rootdata;
        }
        Perm->CurrentAttrib = Attrib;
    }
}

// FUNCTION: BIONICLE 0x424200
int WeaponResidentManager::UnloadSlot6() {
    BULLETDEF *Bullet;

    if (PermWeap[6].CurrentAttrib != NULL) {
        Bullet = TheWeaponManager->GetBulletDef(PermWeap[6].CurrentAttrib->BulletType);
        if (Bullet != NULL) {
            if (Bullet->BeamVfx >= 0) {
                ClearVFXCutscene(Bullet->BeamVfx, 6);
            }
            if (Bullet->MuzzleVfx >= 0) {
                ClearVFXCutscene(Bullet->MuzzleVfx, 6);
            }
            if (Bullet->DetonateVfx >= 0) {
                ClearVFXCutscene(Bullet->DetonateVfx, 6);
            }
            if (Bullet->PlasmaVfx >= 0) {
                ClearVFXCutscene(Bullet->PlasmaVfx, 6);
            }
        }
    }
    if (PermWeap[6].CharInst != NULL) {
        charbaseFreeInst(PermWeap[6].CharInst);
        PermWeap[6].CharInst = NULL;
    }
    if (PermWeap[6].CurrentAttrib != NULL && SafeCharBaseCloseCharDef(PermWeap[6].CurrentAttrib->CharDef) == 0) {
        PermWeap[6].CurrentAttrib = NULL;
    }
    if (PermWeap[6].CurrentAttrib == NULL && PermWeap[6].CharInst == NULL) {
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4242d0
int WeaponResidentManager::Unload(int Slot) {
    PERMWEAP *Perm;
    BULLETDEF *Bullet;

    if (Slot < 0 || Slot > 6) {
        return 0;
    }
    Perm = &PermWeap[Slot];
    if (Perm->CurrentAttrib != NULL) {
        Bullet = TheWeaponManager->GetBulletDef(Perm->CurrentAttrib->BulletType);
        if (Bullet != NULL) {
            if (Bullet->BeamVfx >= 0) {
                ClearVFXCutscene(Bullet->BeamVfx, Slot);
            }
            if (Bullet->MuzzleVfx >= 0) {
                ClearVFXCutscene(Bullet->MuzzleVfx, Slot);
            }
            if (Bullet->DetonateVfx >= 0) {
                ClearVFXCutscene(Bullet->DetonateVfx, Slot);
            }
            if (Bullet->PlasmaVfx >= 0) {
                ClearVFXCutscene(Bullet->PlasmaVfx, Slot);
            }
        }
    }
    if (Perm->CharInst != NULL) {
        charbaseFreeInst(Perm->CharInst);
        Perm->CharInst = NULL;
    }
    if (Perm->CurrentAttrib != NULL && SafeCharBaseCloseCharDef(Perm->CurrentAttrib->CharDef) == 0) {
        Perm->CurrentAttrib = NULL;
    }
    if (Perm->CurrentAttrib == NULL && Perm->CharInst == NULL) {
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x424540
int FaceResidentManager::Unload() {
    if (CharInst[6] != NULL) {
        charbaseFreeInst(CharInst[6]);
        CharInst[6] = NULL;
    }
    if (CurrentAttrib[6] != NULL) {
        if (SafeCharBaseCloseCharDef(CurrentAttrib[6]->CharDef) == 0) {
            CurrentAttrib[6] = NULL;
        }
    }
    if (CurrentAttrib[6] == NULL && CharInst[6] == NULL) {
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4249d0
int SpineResidentManager::Unload() {
    if (CharInst != NULL) {
        charbaseFreeInst(CharInst);
        CharInst = NULL;
    }
    if (CurrentAttrib != NULL) {
        if (SafeCharBaseCloseCharDef(CurrentAttrib->CharDef) == 0) {
            CurrentAttrib = NULL;
        }
    }
    if (CurrentAttrib == NULL && CharInst == NULL) {
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x424a20
int SpineResidentManager::ProcessCharInst() {
    if (CharInst != NULL) {
        CharInst->mtx = Parent->Toy.BodyCharInst[1]->mtx;
        charbaseUpdateInst(CharInst, FRAMETIME);
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x429df0
void WeaponResidentManager::ProcessEvenWhenPaused() {
    int i;
    int Level;
    DOWNLOADINFO Info;
    CHARACTERATTRIB *Char;
    WEAPATTRIB *Attrib;

    if (AllLoaded == 0) {
        AllLoaded = 1;
        for (i = 0; i < 7; i++) {
            Char = &DAT_0063a7c0[i];
            Level = TheProfile.GetToaWeaponLevel(i);
            if (Char != NULL && PermWeap[i].Blocked == 0) {
                Attrib = CHARATTR_WEAPON(Char, Level);
                PermWeap[i].RequestAttrib = Attrib;
                if (Attrib != NULL && Attrib != PermWeap[i].CurrentAttrib && Attrib->CharDef != NULL) {
                    AllLoaded = 0;
                    if (PermWeap[i].CharInst != NULL) {
                        charbaseFreeInst(PermWeap[i].CharInst);
                        PermWeap[i].CharInst = NULL;
                    }
                    if (PermWeap[i].CurrentAttrib != NULL) {
                        if (SafeCharBaseCloseCharDef(PermWeap[i].CurrentAttrib->CharDef) != 0) {
                            PermWeap[i].Blocked = 2;
                            continue;
                        }
                        Unload(i);
                        PermWeap[i].CurrentAttrib = NULL;
                    }
                    TheDownloadManager->BGPostRequest(1, 4, Level, i);
                }
            }
        }
    }
    if (Parent->Toy.PirakaBufferStage == 1) {
        PermWeap[6].RequestAttrib = CHARATTR_WEAPON(&DAT_0063a7c0[Parent->Toy.RequestPirakaCharacterIndx], 0);
        Info.Func = DownloadManager::BGPostRequestCallback;
        Info.BGAction = 4;
        Info.BGParamA = 0;
        Info.BGParamB = Parent->Toy.RequestPirakaCharacterIndx;
        TheDownloadManager->BGPostRequest(1, &Info);
    }
    if (DAT_0064e47c != 0 && ConsoleId == -1) {
        ConsoleId = -1;
    }
}

// FUNCTION: BIONICLE 0x42a160
void FaceResidentManager::ProcessEvenWhenPaused() {
    DOWNLOADINFO Info;

    if (Parent->Toy.PirakaBufferStage == 3) {
        RequestAttrib[6] = CHARATTR_FACE(&DAT_0063a7c0[Parent->Toy.RequestPirakaCharacterIndx]);
        Info.Func = DownloadManager::BGPostRequestCallback;
        Info.BGAction = 1;
        Info.BGParamA = 0;
        Info.BGParamB = 0;
        TheDownloadManager->BGPostRequest(1, &Info);
    }
    if (DAT_0064e478 != 0 && ConsoleId == -1) {
        ConsoleId = -1;
    }
}

// FUNCTION: BIONICLE 0x42a430
void SpineResidentManager::ProcessEvenWhenPaused() {
    DOWNLOADINFO Info;

    if (Parent->Toy.PirakaBufferStage == 2) {
        RequestAttrib = CHARATTR_SPINE(&DAT_0063a7c0[Parent->Toy.RequestPirakaCharacterIndx]);
        Info.Func = DownloadManager::BGPostRequestCallback;
        Info.BGAction = 2;
        Info.BGParamA = 0;
        Info.BGParamB = 0;
        TheDownloadManager->BGPostRequest(1, &Info);
    }
}

// FUNCTION: BIONICLE 0x42b590
void SpineResidentManager::LoadAll(VARIPTR *Buffer, VARIPTR End, DownloadManager *_Parent) {
    CHARACTERATTRIB *Char;
    SPINEATTRIB *Attrib;

    Parent = _Parent;
    if (Parent->Toy.RequestPirakaCharacterIndx != 13) {
        Char = &DAT_0063a7c0[Parent->Toy.RequestPirakaCharacterIndx];
        if (Char != NULL) {
            Attrib = CHARATTR_SPINE(Char);
            RequestAttrib = Attrib;
            if (Attrib != NULL && Attrib != CurrentAttrib && Attrib->CharDef != NULL) {
                TheDownloadManager->BGPostRequest(1, 2, Parent->Toy.RequestPirakaCharacterIndx, 0);
            }
        }
    }
    AllLoaded = 1;
}

// FUNCTION: BIONICLE 0x423ca0
void CharacterResidentManager::InitialiseOnce(VARIPTR *Buffer, VARIPTR End, DownloadManager *_Parent) {
    int i;
    int j;

    Parent = _Parent;
    // STRING: BIONICLE 0x5c97d8
    Game.MemWatchStart("Perm Creatures");
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 2; j++) {
            PermCre[i][j].BufferStart.intaddr = (Buffer->intaddr + 15) & ~15;
            Buffer->intaddr = (Buffer->intaddr + 15) & ~15;
            Buffer->intaddr += DAT_0064e208[i];
            PermCre[i][j].BufferEnd.intaddr = Buffer->intaddr;
            PermCre[i][j].BufferPntr = PermCre[i][j].BufferStart;
            PermCre[i][j].CData = NULL;
            PermCre[i][j].NewCData = NULL;
            PermCre[i][j].MemUsed = 0;
            PermCre[i][j].MaxMemUsed = 0;
        }
    }
    Game.MemWatchStop();
    for (i = 0; i < DAT_0064ebb0; i++) {
        DAT_0064eb70[i] = CData.GetCData(DAT_0064eb30[i]);
        if (DAT_0064eb70[i] != NULL) {
            Game.MemWatchStart(DAT_0064eb30[i]);
            DAT_0064eb70[i]->DiffRemapIndxA = -2;
            charbaseInitCharDef(DAT_0064eb70[i]->CharDef, Buffer, End, NULL);
            CData.FixUpCreatureData(DAT_0064eb70[i]);
            Game.MemWatchStop();
        }
    }
}

// FUNCTION: BIONICLE 0x423dc0
void CharacterResidentManager::BgProcStandard(DOWNLOADINFO *Info) {
    creaturedata_s *c = (creaturedata_s *)Info->BGParamA;

    CD_MEMSTART(c) = BufferPntr.intaddr;
    charbaseInitCharDef(c->CharDef, &BufferPntr, BufferEnd, NULL);
    CD_MEMEND(c) = BufferPntr.intaddr;
    CData.FixUpCreatureData(c);
    CD_LOADTYPE(c) = 2;
}

// FUNCTION: BIONICLE 0x423e10
void CharacterResidentManager::BgProcPermanent(DOWNLOADINFO *Info) {
    PERMCRE *p = (PERMCRE *)Info->BGParamA;
    int Used;

    p->Blocked = 1;
    p->BufferPntr = p->BufferStart;
    charbaseInitCharDef(p->NewCData->CharDef, &p->BufferPntr, p->BufferEnd, NULL);
    Used = p->BufferPntr.intaddr - p->BufferStart.intaddr;
    p->CData = p->NewCData;
    p->MemUsed = Used;
    if (Used > p->MaxMemUsed) {
        p->MaxMemUsed = Used;
    }
    CData.FixUpCreatureData(p->NewCData);
    CD_LOADTYPE(p->CData) = 3;
    p->Blocked = 0;
}

// FUNCTION: BIONICLE 0x429950
void CharacterResidentManager::LoadLevelData(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End) {
    int NumNow;
    int i;
    creaturedata_s *c;

    UpdateMenu = 1;
    CurrentArea = -1;
    RequestArea = -1;
    BufferStart.intaddr = (Pntr->intaddr + 15) & ~15;
    Pntr->intaddr = (Pntr->intaddr + 15) & ~15;
    Pntr->intaddr += *(int *)((char *)Lev + 0x14c);
    BufferEnd.intaddr = (Pntr->intaddr + 15) & ~15;
    BufferPntr = BufferStart;
    UpdatePermCreatures();
    BossMaskCharDef = NULL;
    NumNow = CURLEV->CharAreaStart[1];
    for (i = 0; i < NumNow; i++) {
        c = CURLEV->LevelChars[i];
        Game.MemWatchStart(CHARDEF_NAME(c->CharDef));
        CD_MEMSTART(c) = DAT_0064ecd0->intaddr;
        if (c->DiffRemapIndxA == -1) {
            charbaseInitCharDef(c->CharDef, DAT_0064ecd0, *(VARIPTR *)&DAT_0064eccc, NULL);
            if (BossMaskCharDef == NULL && CD_ISBOSSMASK(c) != 0) {
                BossMaskCharDef = c->CharDef;
            }
        }
        CD_MEMEND(c) = DAT_0064ecd0->intaddr;
        CD_LOADTYPE(c) = 3;
        Game.MemWatchStop();
    }
    for (i = NumNow; i < CURLEV->NumLevelChars; i++) {
        CD_LOADTYPE(CURLEV->LevelChars[i]) = 0;
    }
}

// FUNCTION: BIONICLE 0x4296f0
void CharacterResidentManager::UpdatePermCreatures() {
    creaturedata_s *NewCData[2];
    int AlreadyGot[2];
    int StoreRemap;
    int i;
    int j;
    int k;
    DOWNLOADINFO Info;

    StoreRemap = CURLEV->CanIgnoreCreatureRemaps;
    CURLEV->CanIgnoreCreatureRemaps = 0;
    DAT_0064ebc8 = 0;
    for (i = 0; i < 3; i++) {
        NewCData[0] = DAT_0064ea88[DifficultyLevel[TheProfile.CreatureDiffLev][i][0] + i * 6];
        AlreadyGot[0] = 0;
        NewCData[1] = DAT_0064ea88[DifficultyLevel[TheProfile.CreatureDiffLev][i][1] + i * 6];
        AlreadyGot[1] = 0;
        for (j = 0; j < 2; j++) {
            PermCre[i][j].NewCData = NULL;
        }
        for (k = 0; k < 2; k++) {
            if (NewCData[k] == PermCre[i][0].CData) {
                PermCre[i][0].NewCData = NewCData[k];
                AlreadyGot[k] = 1;
            }
            if (NewCData[k] == PermCre[i][1].CData) {
                PermCre[i][1].NewCData = NewCData[k];
                AlreadyGot[k] = 1;
            }
        }
        for (k = 0; k < 2; k++) {
            if (AlreadyGot[k] == 0) {
                for (j = 0; j < 2; j++) {
                    if (PermCre[i][j].NewCData == NULL) {
                        PermCre[i][j].NewCData = NewCData[k];
                        break;
                    }
                }
            }
        }
    }
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 2; j++) {
            if (PermCre[i][j].CData != NULL && PermCre[i][j].CData != PermCre[i][j].NewCData) {
                if (SafeCharBaseCloseCharDef(PermCre[i][j].CData->CharDef) == 0) {
                    PermCre[i][j].CData = NULL;
                }
            }
        }
    }
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 2; j++) {
            if (PermCre[i][j].NewCData != NULL && PermCre[i][j].CData == NULL && PermCre[i][j].NewCData != NULL) {
                Info.Func = DownloadManager::BGPostRequestCallback;
                Info.BGAction = 6;
                Info.BGParamA = (int)&PermCre[i][j];
                Info.BGParamB = 0;
                Parent->BGPostRequest(2, &Info);
            }
        }
    }
    CURLEV->CanIgnoreCreatureRemaps = StoreRemap;
}

// FUNCTION: BIONICLE 0x42b470
void WeaponResidentManager::InitialiseOnce(VARIPTR *Buffer, VARIPTR End, DownloadManager *_Parent) {
    int i;
    char Name[32];
    PERMWEAP *p;

    Parent = _Parent;
    for (i = 0; i < 7; i++) {
        p = &PermWeap[i];
        if (DAT_0064e214[i] == 0) {
            p->BufferStart.intaddr = 0;
        } else {
            // STRING: BIONICLE 0x5c99b4
            sprintf(Name, "Perm Buff %d", i);
            Game.MemWatchStart(Name);
            p->BufferStart.intaddr = (Buffer->intaddr + 15) & ~15;
            Buffer->intaddr = (Buffer->intaddr + 15) & ~15;
            Buffer->intaddr += DAT_0064e214[i];
            Game.MemWatchStop();
        }
        p->BufferEnd.intaddr = Buffer->intaddr;
        p->BufferPntr = p->BufferStart;
        p->CharInst = NULL;
        p->RequestAttrib = NULL;
        p->CurrentAttrib = NULL;
        p->MemUsed = 0;
        p->MaxMemUsed = 0;
    }
    // STRING: BIONICLE 0x5c99a0
    Game.MemWatchStart("Weapon cut stuff");
    LoadWeaponCutscenes(Buffer, End);
    Game.MemWatchStop();
    Game.MemWatchStart("Load All");
    LoadAll();
    Game.MemWatchStop();
    AllLoaded = 1;
}

// FUNCTION: BIONICLE 0x429d10
void WeaponResidentManager::LoadAll() {
    int i;
    int Level;
    CHARACTERATTRIB *Char;
    WEAPATTRIB *Attrib;
    DOWNLOADINFO Info;

    for (i = 0; i < 7; i++) {
        Char = &DAT_0063a7c0[i];
        if (Char != NULL) {
            Level = TheProfile.GetToaWeaponLevel(i);
            Attrib = CHARATTR_WEAPON(Char, Level);
            PermWeap[i].RequestAttrib = Attrib;
            if (Attrib != NULL && Attrib != PermWeap[i].CurrentAttrib && Attrib->CharDef != NULL) {
                Info.Func = DownloadManager::BGPostRequestCallback;
                Info.BGAction = 4;
                Info.BGParamA = TheProfile.GetToaWeaponLevel(i);
                Info.BGParamB = i;
                TheDownloadManager->BGPostRequest(4, &Info);
            }
        }
    }
    Level = Parent->Toy.RequestPirakaCharacterIndx;
    if (Level != 13) {
        Char = &DAT_0063a7c0[Level];
        if (Char != NULL) {
            Attrib = CHARATTR_WEAPON(Char, 0);
            PermWeap[6].RequestAttrib = Attrib;
            if (Attrib != NULL && Attrib != PermWeap[6].CurrentAttrib && Attrib->CharDef != NULL) {
                TheDownloadManager->BGPostRequest(4, 4, 0, Parent->Toy.RequestPirakaCharacterIndx);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x42a010
void FaceResidentManager::LoadAll(VARIPTR *Buffer, VARIPTR End) {
    int i;
    CHARACTERATTRIB *Char;
    FACEATTRIB *Attrib;
    DOWNLOADINFO Info;

    for (i = 0; i < 7; i++) {
        Char = &DAT_0063a7c0[i];
        if (Char != NULL) {
            Attrib = CHARATTR_FACE(Char);
            RequestAttrib[i] = Attrib;
            if (Attrib != NULL && Attrib != CurrentAttrib[i] && Attrib->CharDef != NULL) {
                Game.MemWatchStart(CHARDEF_NAME(Attrib->CharDef));
                charbaseInitCharDef(Attrib->CharDef, Buffer, End, NULL);
                Game.MemWatchStop();
                FIX_BODY_MATERIALS(RequestAttrib[i]->CharDef);
                SetCharInst(i);
            }
        }
    }
    i = Parent->Toy.RequestPirakaCharacterIndx;
    if (i != 13) {
        Char = &DAT_0063a7c0[i];
        if (Char != NULL) {
            Attrib = CHARATTR_FACE(Char);
            RequestAttrib[6] = Attrib;
            if (Attrib != NULL && Attrib != CurrentAttrib[6] && Attrib->CharDef != NULL) {
                Info.Func = DownloadManager::BGPostRequestCallback;
                Info.BGAction = 1;
                Info.BGParamA = 0;
                Info.BGParamB = 0;
                TheDownloadManager->BGPostRequest(1, &Info);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x424610
void FaceResidentManager::BgProc(DOWNLOADINFO *Info) {
    if (RequestAttrib[6] != NULL && RequestAttrib[6]->CharDef != NULL) {
        charbaseInitCharDef(RequestAttrib[6]->CharDef, &Parent->Toy.PirakaBufferPntr, Parent->Toy.PirakaBufferEnd, NULL);
        FIX_BODY_MATERIALS(RequestAttrib[6]->CharDef);
        SetCharInst(6);
    }
    CurrentAttrib[6] = RequestAttrib[6];
    Parent->Toy.PirakaBufferStage = 4;
    AllLoaded = 1;
}

// FUNCTION: BIONICLE 0x424a60
void SpineResidentManager::BgProc(DOWNLOADINFO *Info) {
    SPINEATTRIB *Attrib;

    if (RequestAttrib != NULL && RequestAttrib->CharDef != NULL) {
        charbaseInitCharDef(RequestAttrib->CharDef, &Parent->Toy.PirakaBufferPntr, Parent->Toy.PirakaBufferEnd, NULL);
        FIX_BODY_MATERIALS(RequestAttrib->CharDef);
        Attrib = RequestAttrib;
        if (Attrib != NULL) {
            CharInst = charbaseAllocInstByCharDef(Attrib->CharDef);
            if (CharInst != NULL) {
                CharInst->rootfn = NULL;
                CharInst->rootdata = TheDownloadManager;
                CharInst->poi_channel_data = TheDownloadManager;
            }
            CurrentAttrib = Attrib;
        }
    }
    CurrentAttrib = RequestAttrib;
    Parent->Toy.PirakaBufferStage = 3;
    AllLoaded = 1;
}

void ToyRootFn(NUMTX *m, void *rootdata, NUVEC *t1, NUVEC *t2, NUVEC *loc_off, float blend);

// FUNCTION: BIONICLE 0x424e00
int ToyResidentManager::SetBodyAnim(int Anim, int Flags) {
    int Body;
    TOYATTRIB *Attrib;

    if (DAT_00652cbc == NULL || DAT_00652cbc->CurrentCharacterSlot < 6) {
        Body = 0;
    } else {
        Body = 1;
    }
    Attrib = BodyCurrentAttrib[Body];
    if (Attrib != NULL && BodyCharInst[Body] != NULL && Attrib->Anim[Anim] != -1) {
        charbaseSetAnim(BodyCharInst[Body], Attrib->Anim[Anim], Flags);
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x425270
void ToyResidentManager::ResetToy() {
    int Body;
    TOYATTRIB *Attrib;

    if (DAT_00652cbc == NULL || DAT_00652cbc->CurrentCharacterSlot < 6) {
        Body = 0;
    } else {
        Body = 1;
    }
    IdleTimer = 30.0f;
    Attrib = BodyCurrentAttrib[Body];
    if (Attrib != NULL && BodyCharInst[Body] != NULL && Attrib->Anim[0] != -1) {
        charbaseSetAnim(BodyCharInst[Body], Attrib->Anim[0], 7);
        *(float *)((char *)BodyCharInst[Body] + 0x58) = 0.0f;
    }
}

// FUNCTION: BIONICLE 0x425390
void ToyResidentManager::EnterLevel() {
    WeaponAimScale = 0.0f;
    WeaponAimDirLoc = *(VuVec *)&v00m1;
    RecoilScale = 0.0f;
    FixupVFX();
    // STRING: BIONICLE 0x5c9848
    JumpSfxId[0] = GetSfxId("Jump");
    // STRING: BIONICLE 0x5c9840
    JumpSfxId[1] = GetSfxId("Land");
    // STRING: BIONICLE 0x5c9834
    JumpSfxId[2] = GetSfxId("vortex_suck");
}

// FUNCTION: BIONICLE 0x4258e0
void ToyResidentManager::BgProc(DOWNLOADINFO *Info) {
    PirakaBufferPntr = PirakaBufferStart;
    PirakaLoadBlocked = 1;
    LoadFixPirakaMaterialScene(&PirakaBufferPntr, PirakaBufferEnd);
    Parent->Weapon.AllLoaded = 0;
    PirakaBufferStage = 1;
    PirakaLoadBlocked = 0;
}

// FUNCTION: BIONICLE 0x424d70
void ToyResidentManager::BgLoadIdle(DOWNLOADINFO *Info) {
    int Anim = Info->BGParamA;
    int Body = Info->BGParamB;

    CurrentSelectedAnimState = -10;
    CurrentSelectedAnimBody = -10;
    charbaseUnloadAnimations(BodyCharInst[Body]->cd);
    IdleBufferPntr = IdleBufferStart;
    charbaseLoadAnimationStateId(BodyCharInst[Body]->cd, Anim, &IdleBufferPntr, IdleBufferEnd);
    CurrentSelectedAnimBody = Body;
    CurrentSelectedAnimState = Anim;
    IdleLoadTimer = 2.0f;
}

// FUNCTION: BIONICLE 0x42a9a0
void ToyResidentManager::InitialiseOnce(VARIPTR *Buffer, VARIPTR End, DownloadManager *_Parent) {
    int i;
    TOYATTRIB *Attrib;

    Parent = _Parent;
    // STRING: BIONICLE 0x5c9910
    Game.MemWatchStart(" Piraka Buffer");
    if (DAT_0064e234 == 0 || DAT_0064e1f8[0x51] != 0) {
        PirakaBufferStart.intaddr = 0;
        PirakaBufferEnd.intaddr = 0;
    } else {
        PirakaBufferStart.intaddr = (Buffer->intaddr + 15) & ~15;
        Buffer->intaddr = (Buffer->intaddr + 15) & ~15;
        Buffer->intaddr += DAT_0064e234;
        PirakaBufferEnd.intaddr = (Buffer->intaddr + 15) & ~15;
    }
    Game.MemWatchStop();
    if (DAT_0064e230 != 0) {
        IdleBufferStart.intaddr = (Buffer->intaddr + 15) & ~15;
        Buffer->intaddr = (Buffer->intaddr + 15) & ~15;
        Buffer->intaddr += DAT_0064e230;
        IdleBufferEnd.intaddr = (Buffer->intaddr + 15) & ~15;
        IdleBufferPntr = IdleBufferStart;
    }
    PirakaBufferPntr = PirakaBufferStart;
    IdleLoadTimer = 0.0f;
    PirakaLoadBlocked = 0;
    for (i = 0; i < 13; i++) {
        BodyMtl[i] = numtl_defaultmtl3d;
    }
    GoldMtl[0] = numtl_defaultmtl3d;
    GoldMtl[1] = numtl_defaultmtl3d;
    // STRING: BIONICLE 0x5c9908
    Game.MemWatchStart("Toa Mtl");
    LoadFixToaMaterialScene(Buffer, End);
    Game.MemWatchStop();
    // STRING: BIONICLE 0x5c98f8
    Game.MemWatchStart("Piraka Gold Mtl");
    LoadFixPirakaGoldMaterialScene(Buffer, End);
    Game.MemWatchStop();
    PirakaCharacterIndx = 13;
    RequestPirakaCharacterIndx = 13;
    OfflineRequestPirakaCharacterIndx = 13;
    for (i = 0; i < 2; i++) {
        Attrib = &DAT_0063a2f8[i];
        BodyRequestAttrib[i] = Attrib;
        if (Attrib != NULL && Attrib != BodyCurrentAttrib[i] && Attrib->CharDef != NULL) {
            Game.MemWatchStart(CHARDEF_NAME(Attrib->CharDef));
            charbaseInitCharDef(BodyRequestAttrib[i]->CharDef, Buffer, End, NULL);
            Game.MemWatchStop();
            Attrib = BodyRequestAttrib[i];
            if (Attrib != NULL) {
                BodyCharInst[i] = charbaseAllocInstByCharDef(Attrib->CharDef);
                if (BodyCharInst[i] != NULL) {
                    BodyCharInst[i]->rootfn = ToyRootFn;
                    BodyCharInst[i]->rootdata = this;
                    BodyCharInst[i]->poi_channel_data = BodyCharInst[i]->rootdata;
                }
                BodyCurrentAttrib[i] = Attrib;
            }
        }
    }
    InitWeaponJoints();
    AllLoaded = 1;
    IdleTimer = 30.0f;
    Parent->Face.LaserLookOff = 0;
    Parent->Toy.WeaponAimOff = 0;
    JumpSfxId[0] = GetSfxId("Jump");
    JumpSfxId[1] = GetSfxId("Land");
    PirakaIdleTimer = 0.0f;
    JumpSfxId[2] = GetSfxId("vortex_suck");
}

// FUNCTION: BIONICLE 0x4277d0
void ToyRootFn(NUMTX *m, void *rootdata, NUVEC *t1, NUVEC *t2, NUVEC *loc_off, float blend) {
    if (rootdata != NULL) {
        ((ToyResidentManager *)rootdata)->RootMotion(m, t1, t2, loc_off, blend);
    }
}

// FUNCTION: BIONICLE 0x425920
void ToyResidentManager::RootMotion(NUMTX *m, NUVEC *t1, NUVEC *t2, NUVEC *loc_off, float blend) {
    NUVEC a;
    NUVEC b;
    int Body;
    CHARINST *ci;
    CHARANIMSTATE *cur;
    CHARANIMSTATE *next;

    if (DAT_00652cbc == NULL || DAT_00652cbc->CurrentCharacterSlot < 6) {
        Body = 0;
    } else {
        Body = 1;
    }
    ci = BodyCharInst[Body];
    cur = &ci->cur_state;
    next = &ci->next_state;
    if (cur->state == -1 || (*(unsigned char *)((char *)cur->entry + 0x90) & 0x80) == 0) {
        a = nuvec_zero;
        RootAnimTime[0] = 3.4028235e+38f;
    } else {
        if (cur->time < RootAnimTime[0] || RootAnimState[0] != cur->state) {
            RootOldPos[0].x = t1->x;
            RootOldPos[0].y = t1->y;
            RootOldPos[0].w = 1.0f;
            RootOldPos[0].z = t1->z;
            RootAnimState[0] = BodyCharInst[Body]->cur_state.state;
        }
        a.y = 0.0f;
        a.x = t1->x - RootOldPos[0].x;
        a.z = t1->z - RootOldPos[0].z;
        RootOldPos[0].y = t1->y;
        RootOldPos[0].x = t1->x;
        RootOldPos[0].w = 1.0f;
        RootOldPos[0].z = t1->z;
        RootAnimTime[0] = BodyCharInst[Body]->cur_state.time;
    }
    ci = BodyCharInst[Body];
    next = &ci->next_state;
    if (next->state == -1 || (*(signed char *)((char *)next->entry + 0x90)) >= 0) {
        b = nuvec_zero;
        RootAnimTime[1] = 3.4028235e+38f;
    } else {
        if (next->time < RootAnimTime[1] || RootAnimState[1] != next->state) {
            RootOldPos[1].x = t2->x;
            RootOldPos[1].y = t2->y;
            RootOldPos[1].w = 1.0f;
            RootOldPos[1].z = t2->z;
            RootAnimState[1] = BodyCharInst[Body]->next_state.state;
        }
        b.y = 0.0f;
        b.x = t2->x - RootOldPos[1].x;
        b.z = t2->z - RootOldPos[1].z;
        RootOldPos[1].y = t2->y;
        RootOldPos[1].x = t2->x;
        RootOldPos[1].w = 1.0f;
        RootOldPos[1].z = t2->z;
        RootAnimTime[1] = BodyCharInst[Body]->next_state.time;
    }
    ((float *)m)[14] = 0.0f;
    ((float *)m)[12] = 0.0f;
    NuVecMtxRotate(&a, &a, &BodyCharInst[Body]->mtx);
    a.y = 0.0f;
    NuVecMtxRotate(&b, &b, &BodyCharInst[Body]->mtx);
    b.y = 0.0f;
    NuVecLerp((NUVEC *)&RootMove, &b, &a, blend);
}

// FUNCTION: BIONICLE 0x426e10
void ToyResidentManager::toyMoveJumpIdle() {
    TheDownloadManager->Toy.SetBodyAnim(0x6c, 0);
}

// FUNCTION: BIONICLE 0x426ff0
void ToyResidentManager::toyMoveDead() {
    TheDownloadManager->Toy.SetBodyAnim(0x76, 0);
}

// FUNCTION: BIONICLE 0x427010
void ToyResidentManager::toyMoveDizzy() {
    TheDownloadManager->Toy.SetBodyAnim(0x77, 0);
}

// FUNCTION: BIONICLE 0x427030
void ToyResidentManager::toyMoveDizzyTo() {
    int Body;

    TheDownloadManager->Toy.SetBodyAnim(0x78, 0);
    if (DAT_00652cbc == NULL || DAT_00652cbc->CurrentCharacterSlot < 6) {
        Body = 0;
    } else {
        Body = 1;
    }
    if (BodyCharInst[Body]->cur_state.cycle_time == 1.0f) {
        Anim_State = 0x1c;
    }
}

// FUNCTION: BIONICLE 0x426d30
void ToyResidentManager::toyMoveHit() {
    switch (Anim_State) {
    case 8:
        SetBodyAnim(0x58, 0);
        return;
    case 9:
        SetBodyAnim(0x5a, 0);
        return;
    case 10:
        SetBodyAnim(0x5c, 0);
        return;
    case 11:
        SetBodyAnim(0x5e, 0);
        break;
    case 12:
        SetBodyAnim(0x60, 0);
        return;
    }
}

// FUNCTION: BIONICLE 0x42b6a0
void ToyResidentManager::ProcessCharAnim(gamepad_s *GamePad) {
    switch (Anim_State) {
    case 0:
        toyMoveIdle();
        return;
    case 1:
    case 2:
    case 4:
    case 5:
    case 6:
    case 7:
    case 0x11:
    case 0x12:
    case 0x13:
    case 0x14:
        toyMoveRun();
        return;
    case 8:
    case 9:
    case 10:
    case 11:
    case 12:
        toyMoveHit();
        return;
    case 13:
    case 14:
    case 15:
    case 16:
        toyMoveRecoil();
        return;
    case 0x15:
        toyMoveLand();
        return;
    case 0x16:
        toyMoveJump();
        return;
    case 0x17:
        toyMoveJumpIdle();
        return;
    case 0x18:
        toyMoveJumpIdleToLand();
        return;
    case 0x19:
        toyMoveJumpToJumpIdle();
        return;
    case 0x1a:
        toyMoveVortexJump();
        return;
    case 0x1b:
        toyMoveDead();
        return;
    case 0x1c:
        toyMoveDizzy();
        return;
    case 0x1d:
        toyMoveDizzyTo();
        return;
    case 0x1e:
        toyMoveDizzyFrom();
        break;
    case 0x21:
    case 0x22:
    case 0x23:
    case 0x24:
    case 0x25:
    case 0x26:
    case 0x27:
        toyMoveConstract();
        return;
    case 0x28:
        toyMoveHero();
        return;
    }
}

// FUNCTION: BIONICLE 0x423ef0
void WeaponResidentManager::BgProc(DOWNLOADINFO *Info) {
    int Slot;
    PERMWEAP *Perm;
    CHARACTERATTRIB *Char;
    WEAPATTRIB *Attrib;
    BULLETDEF *Bullet;

    Slot = Info->BGParamB;
    if (Slot > 6) {
        Slot = 6;
    }
    Perm = &PermWeap[Slot];
    Char = &DAT_0063a7c0[Info->BGParamB];
    Perm->Blocked = 100;
    Attrib = CHARATTR_WEAPON(Char, Info->BGParamA);
    if (Char != NULL && Attrib->CharDef != NULL) {
        Perm->Blocked = 10000;
        if (Perm->BufferStart.intaddr == 0) {
            Perm->BufferPntr.intaddr = Parent->Toy.PirakaBufferPntr.intaddr;
        } else {
            Perm->BufferPntr = Perm->BufferStart;
        }
        charbaseInitCharDef(Attrib->CharDef, &Perm->BufferPntr, Perm->BufferEnd,
                            TheProfile.Preferences.Field18 == 0 ? NULL : (char *)"hr_");
        FIX_BODY_MATERIALS(Attrib->CharDef);
        Attrib = CHARATTR_WEAPON(Char, Info->BGParamA);
        if (Attrib->BulletType != 0 && TheWeaponManager != NULL && DAT_0064d410 == NULL) {
            LoadBulletCutscenes(TheWeaponManager->GetBulletDef(Attrib->BulletType), Slot, &Perm->BufferPntr, &Perm->BufferEnd);
        } else if (Attrib->BulletTypeName != NULL && DAT_0064d410 == NULL) {
            LoadBulletNameCutscenes(Attrib->BulletTypeName, 2, Slot, &Perm->BufferPntr, &Perm->BufferEnd);
        } else {
            theCutSceneManager->LoadingGlobal(&Perm->BufferPntr, &Perm->BufferEnd, Slot);
            Bullet = TheWeaponManager->GetBulletDef(Attrib->BulletType);
            if (Bullet != NULL) {
                if (Bullet->BeamVfx >= 0) {
                    VFX_RequestCutscenes(Bullet->BeamVfx, 1);
                }
                if (Bullet->MuzzleVfx >= 0) {
                    VFX_RequestCutscenes(Bullet->MuzzleVfx, 1);
                }
                if (Bullet->DetonateVfx >= 0) {
                    VFX_RequestCutscenes(Bullet->DetonateVfx, 1);
                }
                if (Bullet->PlasmaVfx >= 0) {
                    VFX_RequestCutscenes(Bullet->PlasmaVfx, 1);
                }
            }
            theCutSceneManager->LoadingGlobal(NULL, NULL, -1);
        }
        SetCharInst(Slot);
        if (Perm->BufferStart.intaddr == 0) {
            Parent->Toy.PirakaBufferPntr = Perm->BufferPntr;
        } else {
            Perm->MemUsed = Perm->BufferPntr.intaddr - Perm->BufferStart.intaddr;
        }
        if (Perm->MemUsed > Perm->MaxMemUsed) {
            Perm->MaxMemUsed = Perm->MemUsed;
        }
    }
    if (TheFrontEnd != NULL && TheFrontEnd->ShopRoom.bActive != 0 && TheFrontEnd->ShopRoom.ShopState == 7) {
        TheFrontEnd->ShopRoom.CleanUpgradeWindow();
        TheFrontEnd->ShopRoom.InitUpgradeWindow();
    }
    Perm->Blocked = 0;
    if (Slot == 6) {
        Parent->Toy.PirakaBufferStage = 2;
    }
}

// FUNCTION: BIONICLE 0x429af0
void CharacterResidentManager::ProcessEvenWhenPaused(NUPAD **Pad) {
    int i;
    int Blocked;
    int Start;
    int End;
    creaturedata_s **p;
    creaturedata_s *c;
    DOWNLOADINFO Info;

    if (DAT_005fa70c != -1) {
        RequestArea = DAT_005fa70c;
    }
    if (CurrentArea == RequestArea && AllDone != 0) {
        ProcessDebugStuff(Pad);
        return;
    }
    if (CurrentArea != RequestArea && CurrentArea != -1 && TheDownloadManager->BGLoadTimer == 0
        && TheDownloadManager->BGProc == NULL && TheDownloadManager->BGInfo.BGAction == 0) {
        UpdateMenu = 1;
        Blocked = 0;
        for (i = 0; i < CData.m_NumCData; i++) {
            c = CData.m_CData[i];
            if (CD_LOADTYPE(c) == 2) {
                if (SafeCharBaseCloseCharDef(c->CharDef) == 0) {
                    CD_LOADTYPE(CData.m_CData[i]) = 0;
                } else {
                    Blocked = 1;
                }
            } else if (CD_LOADTYPE(c) == 1) {
                CD_LOADTYPE(c) = 0;
            }
        }
        if (Blocked == 0) {
            BufferPntr = BufferStart;
            CurrentArea = -1;
        }
    }
    if (CurrentArea == -1 && RequestArea != -1) {
        Start = CURLEV->CharAreaStart[RequestArea];
        End = CURLEV->CharAreaStart[RequestArea + 1];
        p = &CURLEV->LevelChars[Start];
        for (; Start < End; Start++) {
            c = *p;
            if (c != NULL && c->CharDef != NULL && CD_LOADTYPE(c) == 0) {
                CD_LOADTYPE(c) = 1;
            }
            p++;
        }
        AllDone = 0;
        CurrentArea = RequestArea;
    }
    if (TheDownloadManager->BGLoadTimer == 0 && TheDownloadManager->BGProc == NULL
        && TheDownloadManager->BGInfo.BGAction == 0 && AllDone == 0) {
        AllDone = 1;
        for (i = 0; i < CData.m_NumCData; i++) {
            if (CD_LOADTYPE(CData.m_CData[i]) == 1) {
                Info.Func = DownloadManager::BGPostRequestCallback;
                Info.BGAction = 5;
                Info.BGParamA = (int)CData.m_CData[i];
                Info.BGParamB = 0;
                TheDownloadManager->BGPostRequest(0, &Info);
                AllDone = 0;
                break;
            }
        }
    }
    ProcessDebugStuff(Pad);
}

// FUNCTION: BIONICLE 0x426e30
void ToyResidentManager::toyMoveJumpToJumpIdle() {
    int Body;

    TheDownloadManager->Toy.SetBodyAnim(0x6b, 0);
    if (DAT_00652cbc == NULL || DAT_00652cbc->CurrentCharacterSlot < 6) {
        Body = 0;
    } else {
        Body = 1;
    }
    if (BodyCharInst[Body]->cur_state.cycle_time >= 1.0f) {
        Anim_State = 0x17;
    }
}

// FUNCTION: BIONICLE 0x426ef0
void ToyResidentManager::toyMoveLand() {
    int Body;

    TheDownloadManager->Toy.SetBodyAnim(0x6e, 0);
    if (DAT_00652cbc == NULL || DAT_00652cbc->CurrentCharacterSlot < 6) {
        Body = 0;
    } else {
        Body = 1;
    }
    if (BodyCharInst[Body]->cur_state.cycle_time == 1.0f && DAT_00652cbc->IsConstracting == 0) {
        Anim_State = 0;
    }
}

// FUNCTION: BIONICLE 0x427090
void ToyResidentManager::toyMoveDizzyFrom() {
    int Body;

    TheDownloadManager->Toy.SetBodyAnim(0x79, 0);
    if (DAT_00652cbc == NULL || DAT_00652cbc->CurrentCharacterSlot < 6) {
        Body = 0;
    } else {
        Body = 1;
    }
    if (BodyCharInst[Body]->cur_state.cycle_time == 1.0f) {
        if (DAT_00652cbc->IsConstracting == 0) {
            Anim_State = 0;
        }
        Parent->Face.LaserLookOff = 0;
        Parent->Toy.WeaponAimOff = 0;
    }
}
