#include "download.h"
#include "gamesys.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>
extern "C" {
#include "numtx.h"
#include "bgproc.h"
void bgProcAbortAll(void);
}
extern "C" {
#include "edtools/edui.h"
}
#include "frontend.h"
#include "charsys/charbase.h"
#include "charsys/charvfx.h"
#include "WeaponManager.h"
#include "lev.h"
#include "cutscn.h"
#include "scenemgr.h"
#include "effectsmgr.h"
#include "pickup.h"
extern "C" {
#include "debris.h"
}
#include "DynoSDK/Geoms/KdTerrain.h"
extern "C" void PlaySfxById(int id, NUVEC *pos);
extern "C" void SetSfxBit_On(int sfx);
extern "C" void PlaySfxByIdAndSetVolume(int id, NUVEC *pos, float volume);
extern "C" unsigned int NuRandInt(void);

/* game/download.cpp part 1 (PS2: Bionicle.ps2/download.cpp, PC 0x423b20-0x42bab0): the
 * download manager and its background loader. */

extern int *DAT_0064dc44;
extern FPSPlayer *DAT_00652cbc;
extern float FRAMETIME;
extern CHARACTERATTRIB DAT_0063a7c0[13];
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
extern VuVecData v010;
extern TOYATTRIB DAT_0063a2f8[2];
extern WeaponManager *TheWeaponManager;
extern char *DAT_006509e8;
extern bh_uintptr_t DAT_0064eccc;
extern VARIPTR *DAT_0064ecd0;
extern int DAT_005fa70c;
/* The debug menu's refresh period (the PS2's file-local UPDATEMENUTIME). */
// GLOBAL: BIONICLE 0x5fa708
static float DAT_005fa708 = 0.1f;
extern NUFNT *DAT_006524ec;
extern EDUIATTR DAT_006052ec;
void cbEdMenuDestroy(EDUIMENU *menu, EDUIMENU *parent);
extern CreatureData CData;
bh_intptr_t LoadWeaponCutscenes(VARIPTR *Buffer, VARIPTR End);
#define TheFrontEnd ((FrontEnd *)DAT_0064dc44)
#define CURLEV ((leveldata_s *)DAT_006509e8)
/* creaturedata_s::LoadType, raw for ProcessEvenWhenPaused under cl: written as the field in all of this file's
 * uses, cl 7.1 compiles SpineResidentManager::ProcessLink with two loads in the other order (64bit.md 3.2). The
 * port builds read the field. */
#ifdef __clang__
#define CD_LOADTYPE(c) ((c)->LoadType)
#else
#define CD_LOADTYPE(c) (*(int *)((char *)(c) + 0x568))
#endif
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
#include "nuvu0.h"
}
int SafeCharBaseCloseCharDef(CHARDEF *CharDef);
int charbaseInitCharDef(CHARDEF *cd, VARIPTR *ptr, VARIPTR end, char *prefix);
int charbaseSetAnim(CHARINST *i, int state, int flags);
void TidyMtx(VuMtx *Mtx);

/* Layout checks against the PC's code. */
#define OFFCHK(name, off, expr) extern char name[BH_LAYOUT32((int)(expr) == (off)) ? 1 : -1]
OFFCHK(chk_player_cdata, 0x30, (int)offsetof(FPSPlayer, cdata));
OFFCHK(chk_player_terrtype, 0x684, (int)offsetof(FPSPlayer, TerrainType));
OFFCHK(chk_player_radoff, 0x744, (int)offsetof(FPSPlayer, TerrRadiusOffsetY));
OFFCHK(chk_player_pos, 0x6e0, (int)offsetof(FPSPlayer, TerrCharMem) + 0xf0);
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

/* Part 5's layout checks (the PC's offsets in the resident managers and the player). */
OFFCHK(chk_face_laseroff, 0x16c, (int)offsetof(FaceResidentManager, SpineLinkMtx) - 4);
OFFCHK(chk_face_scale, 0x1f0, (int)offsetof(FaceResidentManager, BodyScale));
OFFCHK(chk_face_targetpos, 0x200, (int)offsetof(FaceResidentManager, targetPos));
OFFCHK(chk_face_facepos, 0x210, (int)offsetof(FaceResidentManager, facePos));
OFFCHK(chk_face_delta, 0x220, (int)offsetof(FaceResidentManager, deltaTargetPos));
OFFCHK(chk_face_cross, 0x230, (int)offsetof(FaceResidentManager, crossPos));
OFFCHK(chk_spine_joffset, 0x10, (int)offsetof(SpineResidentManager, JointOffsetMtx));
OFFCHK(chk_spine_jnu, 0x510, (int)offsetof(SpineResidentManager, JointNuMtx));
OFFCHK(chk_spine_head, 0xb10, (int)offsetof(SpineResidentManager, HeadLinkMtx));
OFFCHK(chk_toy_aimscale, 0x24, (int)offsetof(ToyResidentManager, WeaponAimScale));
OFFCHK(chk_toy_aimdir, 0x30, (int)offsetof(ToyResidentManager, WeaponAimDirLoc));
OFFCHK(chk_toy_lefthand, 0xd0, (int)offsetof(ToyResidentManager, NewDefaultLeftHandLocMtx));
OFFCHK(chk_toy_aimtype, 0x49c, (int)offsetof(ToyResidentManager, CurrentWeaponAimType));
OFFCHK(chk_toy_lookang, 0x4a8, (int)offsetof(ToyResidentManager, LookAngX));
OFFCHK(chk_toy_evalmtx, 0x4c0, (int)offsetof(ToyResidentManager, EvalMtxBuffer));
OFFCHK(chk_toy_bodymtl, 0x1ec4, (int)offsetof(ToyResidentManager, BodyMtl));
OFFCHK(chk_toy_goldmtl, 0x1ef8, (int)offsetof(ToyResidentManager, GoldMtl));
OFFCHK(chk_toy_partvalid, 0x25e4, (int)offsetof(ToyResidentManager, BodyPartMtxValid));
OFFCHK(chk_toy_partmtx, 0x2620, (int)offsetof(ToyResidentManager, BodyPartMtx));
OFFCHK(chk_player_gold, 0x1164, (int)offsetof(FPSPlayer, GoldMode));
OFFCHK(chk_player_recoil, 0x123c, (int)offsetof(FPSPlayer, RecoilScale));
OFFCHK(chk_player_freelook, 0x1e3c, (int)offsetof(FPSPlayer, FreeLookScale));
OFFCHK(chk_player_angx, 0x1e48, (int)offsetof(FPSPlayer, AngX));
OFFCHK(chk_player_floorang, 0x1e4c, (int)offsetof(FPSPlayer, LookFloorAngX));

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
inline void DownloadManager::BGPostRequest(int Priority, DOWNLOADINFO *Info) {
    if (BGDoImmediately != 0) {
        Info->Func(Info);
    } else if (Priority > BGReq_Priority) {
        BGReq_Priority = Priority;
        BGReq = *Info;
    }
    BGRequestsPending++;
    BGRequestsPosted++;
}

/* The global wrapper other files call (name ours; 0x49ee60 posts a BG_LOADEXTERNAL through it). */
// FUNCTION: BIONICLE 0x429670
void DownloadBGPostRequest(int Priority, DOWNLOADINFO *Info) {
    TheDownloadManager->BGPostRequest(Priority, Info);
}

// FUNCTION: BIONICLE 0x429690
void DownloadManager::BGPostRequest(int Priority, int Type, bh_intptr_t ParamA, bh_intptr_t ParamB) {
    DOWNLOADINFO DownloadInfo;

    DownloadInfo.BGAction = Type;
    DownloadInfo.BGParamA = ParamA;
    DownloadInfo.Func = BGPostRequestCallback;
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
        ((FrontEnd *)DAT_0064dc44)->PlayGround.BgLoadCutScene(Info);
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
    DOWNLOADINFO *Req = (DOWNLOADINFO *)Info->wkspace;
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
    if (Game.GenFlags[0x29] == 0) {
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
    if (Game.GenFlags[0x29] == 0) {
        Weapon.ProcessEvenWhenPaused();
        Face.ProcessEvenWhenPaused();
        Spine.ProcessEvenWhenPaused();
        if (Game.DebugToyLoading != 0 && Toy.ConsoleId == -1) {
            Toy.ConsoleId = -1;
        }
        Character.ProcessEvenWhenPaused(Pad);
    }
    BGActionRequest();
    BGLoadTimer--;
    if (BGLoadTimer <= 0) {
        BGLoadTimer = 0;
    }
    if (Game.GenFlags[0xa5] == 0 && BGProc == NULL && BGLoadTimer == 0 && BGInfo.BGAction != 0) {
        if (Game.QuitLevelNow == 0) {
#if defined(__clang__) && !defined(BH_NO_BGPROC_FIX)
            /* Port builds (docs/linux.md 1.20): the original stores the request after bgPostRequest has
             * woken the loader thread, whose BGDo/BGAck set BGProc = NULL when done; a job finished
             * before the store leaves the stale pointer for good (a data race), no download is queued
             * again and MainLevelLoop never ends at the next level change: a black screen (wine1).
             * BGProc is only ever tested against NULL, so mark it busy first and let the thread's
             * NULL stand. BH_NO_BGPROC_FIX (a scratch build's -D) leaves the original's order, for
             * the race test (port/shim/sync.c's BH_TEST_SETEVENT_WAIT, wine2). */
            BGProc = (bgprocinfo_s *)&BGInfo;
            if (bgPostRequest((void (*)())BGDo, (void (*)())BGAck, &BGInfo, sizeof(DOWNLOADINFO)) == NULL) {
                BGProc = NULL; /* the list was full: nothing queued, retried next frame as before */
            }
#else
            BGProc = bgPostRequest((void (*)())BGDo, (void (*)())BGAck, &BGInfo, sizeof(DOWNLOADINFO));
#endif
        } else {
            bgProcAbortAll();
        }
    }
}

inline void FaceResidentManager::InitialiseOnce(VARIPTR *Buffer, VARIPTR End, DownloadManager *_Parent) {
    Parent = _Parent;
    LoadAll(Buffer, End);
    AllLoaded = 1;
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
        Face.InitialiseOnce(Buffer, *BufferEnd, this);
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
            PermWeap[WeapId].CharInst->cur_state.state = -1;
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

void NuEmptyFolded();
void InitCharBaseToys();
void xPoiToyWristLink(NUFPAR *Fp, struct charanimpoiinfo_s *PoiInfo);
void PoiToyWristLinkCallback(CHARINST *i, NUMTX *lmtx, void *Data, struct charanimpoiinfo_s *poi);
extern float CALCPOW_0_03f;
extern float CALCPOW_0_3f;
extern float CALCPOW_0_05f;
extern float CALCPOW_0_2f;
extern float CALCPOW_0_0f;
extern float CALCPOW_0_25f;
extern LevelManager *DAT_006517c0;

static __forceinline void ScaleRow(VuVec *d, VuVec *r, float s) {
    d->x = s * r->x;
    d->y = s * r->y;
    d->z = s * r->z;
}

// GLOBAL: BIONICLE 0x5fa520
static float TURNPREDICTIONANGSCALE = 4096.0f;

// FUNCTION: BIONICLE 0x424e60
int ToyResidentManager::ProcessCharInst() {
    int Body;
    CHARINST *Inst;
    float DeltaAngY;
    VuMtx Mtx;

    if (DAT_00652cbc != NULL && DAT_00652cbc->CurrentCharacterSlot >= 6) {
        Body = 1;
    } else {
        Body = 0;
    }
    Inst = BodyCharInst[Body];
    if (Inst != NULL) {
    if (DAT_00652cbc->CurrentCharacterSlot == 2 || DAT_00652cbc->CurrentCharacterSlot == 4
        || (DAT_00652cbc->CurrentCharacterSlot == 0 && TheProfile.GetToaWeaponLevel(0) == 1)
        || (DAT_00652cbc->CurrentCharacterSlot == 5 && TheProfile.GetToaWeaponLevel(5) == 2)
        || (Inst->anim_flags & (1 << CData.AF_DONTDRAWGUN)) != 0) {
        Inst->layer_on_mask = 3;
    } else {
        Inst->layer_on_mask = 1;
    }
    if (DAT_00652cbc != NULL) {
    DeltaAngY = DAT_00652cbc->TurnPredictionSpeedFast * TURNPREDICTIONANGSCALE;
    Mtx = DAT_00652cbc->TerrMtx();
    NuMtxPreRotateY((NUMTX *)&Mtx, (short)DeltaAngY);
    VuVec *r0 = (VuVec *)&ToyMtx.m[0][0];
    NewSeekHalfLife(r0, (VuVec *)&Mtx.m[0][0], CALCPOW_0_03f);
    VuVec *r1 = (VuVec *)&ToyMtx.m[1][0];
    NewSeekHalfLife(r1, (VuVec *)&Mtx.m[1][0], CALCPOW_0_03f);
    NewSeekHalfLife((VuVec *)&ToyMtx.m[2][0], (VuVec *)&Mtx.m[2][0], CALCPOW_0_03f);
    NuVecNorm((NUVEC *)r0, (NUVEC *)r0);
    r0->w = 1.0f;
    NuVecNorm((NUVEC *)r1, (NUVEC *)r1);
    r1->w = 1.0f;
    NuVecNorm((NUVEC *)&ToyMtx.m[2][0], (NUVEC *)&ToyMtx.m[2][0]);
    ((VuVec *)&ToyMtx.m[2][0])->w = 1.0f;
    *(VuVec *)&ToyMtx.m[3][0] = DAT_00652cbc->GetPos();
    ScaleRow((VuVec *)&DrawMtx.m[0][0], r0, DAT_00652cbc->CharacterPlayerScale);
    ScaleRow((VuVec *)&DrawMtx.m[1][0], r1, DAT_00652cbc->CharacterPlayerScale);
    ScaleRow((VuVec *)&DrawMtx.m[2][0], (VuVec *)&ToyMtx.m[2][0], DAT_00652cbc->CharacterPlayerScale);
    *(VuVec *)&DrawMtx.m[3][0] = *(VuVec *)&ToyMtx.m[3][0];
    NuMtxPreRotateY180((NUMTX *)&DrawMtx);
    VuVecScaleAccum((VuVec *)&DrawMtx.m[3][0], r1, -DAT_00652cbc->TerrRadiusOffsetY);
    DrawMtx.m[0][3] = 0.0f;
    DrawMtx.m[1][3] = 0.0f;
    DrawMtx.m[2][3] = 0.0f;
    DrawMtx.m[3][3] = 1.0f;
    Inst->mtx = *(NUMTX *)&DrawMtx;
    if (DAT_006517c0 != NULL) {
        rtlApplySetScale(DAT_006517c0->rtl, &RtlLights, (NUVEC *)&DrawMtx.m[3][0], NULL, -1, 1.0f);
    }
    charbaseUpdateInst(Inst, FRAMETIME);
    if (Body != 0) {
        Parent->Spine.ProcessCharInst();
    }
    return 1;
    }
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

/* The character attributes (PS2: CharacterAttrib[]): the PC's CHARACTERATTRIB holds them as its members. */
#define CHARATTR_FACE(Char) (&((CHARACTERATTRIB *)(Char))->FaceAttrib)
#define CHARATTR_SPINE(Char) (&((CHARACTERATTRIB *)(Char))->SpineAttrib)
#define CHARATTR_WEAPON(Char, Level) CHARATTRIB_WEAPON_DL(Char, Level)

/* The matrix product at 0x423b20 (an inline VuMtx multiply, one copy per file): dst = A * B,
 * rotation and translation only. Same code as GenWeapon.cpp's. */
// FUNCTION: BIONICLE 0x423b20
static void MtxMul(VuMtx *dst, VuMtx *A, VuMtx *B) {
    VuMtx R;

    R.m[0][3] = 0.0f;
    R.m[1][3] = 0.0f;
    {float x = A->m[0][0] * B->m[0][0]; float y = A->m[0][2] * B->m[2][0]; R.m[0][0] = (x + y) + B->m[1][0] * A->m[0][1];}
    {float x = A->m[0][2] * B->m[2][1]; float y = B->m[1][1] * A->m[0][1]; float z = B->m[0][1] * A->m[0][0]; R.m[0][1] = x + y + z;}
    {float x = B->m[2][2] * A->m[0][2]; float y = B->m[1][2] * A->m[0][1]; float z = A->m[0][0] * B->m[0][2]; R.m[0][2] = x + y + z;}
    {float x = A->m[1][2] * B->m[2][0]; float y = A->m[1][0] * B->m[0][0]; float z = A->m[1][1] * B->m[1][0]; R.m[1][0] = x + y + z;}
    {float x = A->m[1][2] * B->m[2][1]; float y = A->m[1][1] * B->m[1][1]; float z = B->m[0][1] * A->m[1][0]; R.m[1][1] = x + y + z;}
    {float x = A->m[1][1] * B->m[1][2]; float y = A->m[1][0] * B->m[0][2]; float z = A->m[1][2] * B->m[2][2]; R.m[1][2] = x + y + z;}
    {float x = A->m[2][2] * B->m[2][0]; float y = A->m[2][0] * B->m[0][0]; R.m[2][0] = (x + y) + B->m[1][0] * A->m[2][1];}
    {float x = A->m[2][2] * B->m[2][1]; float y = B->m[0][1] * A->m[2][0]; float z = B->m[1][1] * A->m[2][1]; R.m[2][1] = x + y + z;}
    {float x = B->m[1][2] * A->m[2][1]; float y = A->m[2][0] * B->m[0][2]; R.m[2][2] = (x + y) + A->m[2][2] * B->m[2][2];}
    {float x = A->m[3][1] * B->m[1][0]; float y = A->m[3][2] * B->m[2][0]; float z = A->m[3][0] * B->m[0][0]; R.m[3][0] = x + y + z + B->m[3][0];}
    {float x = A->m[3][1] * B->m[1][1]; float y = A->m[3][0] * B->m[0][1]; float z = A->m[3][2] * B->m[2][1]; R.m[3][1] = x + y + z + B->m[3][1];}
    {float x = A->m[3][0] * B->m[0][2]; float y = B->m[2][2] * A->m[3][2]; float z = B->m[1][2] * A->m[3][1]; R.m[3][2] = x + y + z + B->m[3][2];}
    R.m[2][3] = 0.0f;
    R.m[3][3] = 1.0f;
    NuMtxCopy((NUMTX *)dst, (NUMTX *)&R);
}

// FUNCTION: BIONICLE 0x424420
int WeaponResidentManager::RenderCharInst(NUMTX *FlashMtl, RTLDATA *RtlLights, int PostRender) {
    CHARINST *Inst;
    int slot;

    slot = GetCurrentSlotInline();
    Inst = PermWeap[slot].CharInst;
    if (Inst != NULL) {
        MtxMul(&DrawMtx, &Parent->Toy.WeaponPositionMtx[0], &Parent->Toy.DrawMtx);
        if (DAT_006517c0 != NULL) {
            DAT_006517c0->SetLights(&RtlLights->cols[0], &RtlLights->dirs[0], &RtlLights->cols[1], &RtlLights->dirs[1], &RtlLights->cols[2], &RtlLights->dirs[2], (NUVEC *)&RtlLights->amb, &RtlLights->specular_dir, RtlLights->specular_intensity);
        }
        Inst->mtx = *(NUMTX *)&DrawMtx;
        if (FlashMtl != NULL) {
            NuSpecialForceMtl((NUMTL *)FlashMtl);
        }
        charbaseRenderInst(Inst, NULL, NULL, NULL, 0);
        NuSpecialForceMtl(NULL);
        return 1;
    }
    return 0;
}

/* dst = src * inverse(m): rotation rows and translation (PS2: inline in the wrist link). */
// FUNCTION: BIONICLE 0x425180
void MtxInvTransform(VuMtx *dst, VuMtx *src, VuMtx *m) {
    NuVecInvMtxRotate((NUVEC *)&dst->m[0][0], (NUVEC *)&src->m[0][0], (NUMTX *)m);
    NuVecInvMtxRotate((NUVEC *)&dst->m[1][0], (NUVEC *)&src->m[1][0], (NUMTX *)m);
    NuVecInvMtxRotate((NUVEC *)&dst->m[2][0], (NUVEC *)&src->m[2][0], (NUMTX *)m);
    NuVecInvMtxTransform((NUVEC *)&dst->m[3][0], (NUVEC *)&src->m[3][0], (NUMTX *)m);
    TidyMtx(dst);
}

/* Set while the wrist links are rebuilt every frame (0x5fa8d8). */
// GLOBAL: BIONICLE 0x5fa8d8
static int WristLinkAlways = 1;

// FUNCTION: BIONICLE 0x425ee0
void ToyResidentManager::PoiWristLink(VuMtx *lmtx, CHARANIMPOIINFO *poi, int Indx) {
    VuMtx m;

    if ((NewDefaultLeftHandLocMtxInitialised[Indx] == 0 || WristLinkAlways != 0) && NewWeaponJoint[Indx][4].JointMtx != NULL) {
        m = *lmtx;
        NewDefaultLeftHandLocMtxInitialised[Indx] = 1;
        MtxInvTransform(&NewDefaultLeftHandLocMtx[Indx], &m, NewWeaponJoint[Indx][4].JointMtx);
    }
}

// FUNCTION: BIONICLE 0x425ec0
void xPoiToyWristLink(NUFPAR *Fp, CHARANIMPOIINFO *PoiInfo) {
    PoiInfo->data = (void *)(bh_intptr_t)NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x425f60
void PoiToyWristLinkCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi) {
    TheDownloadManager->Toy.PoiWristLink((VuMtx *)lmtx, poi, (int)(bh_intptr_t)poi->data);
}

// FUNCTION: BIONICLE 0x429340
void ToyResidentManager::PoiSpineLinkCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi) {
    if (TheDownloadManager != NULL && (int)(bh_intptr_t)poi->data >= 0 && (int)(bh_intptr_t)poi->data <= 20) {
        TheDownloadManager->Toy.SpineJointsMtx[(int)(bh_intptr_t)poi->data] = *(VuMtx *)lmtx;
    }
}

static __forceinline int GetCurrentBodyInline() {
    if (DAT_00652cbc != NULL && DAT_00652cbc->CurrentCharacterSlot >= 6) {
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x429380
void ToyResidentManager::SetIdleCamMtx(NUMTX *lmtx) {
    VuMtx Body;
    VuMtx m;

    Body = *(VuMtx *)BodyCharInst[GetCurrentBodyInline()];
    m = *(VuMtx *)lmtx;
    MtxMul(&m, &m, &Body);
    IdleCamMtx = m;
}

// FUNCTION: BIONICLE 0x42ac20
void ToyResidentManager::PoiToyIdleCameraCB(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi) {
    if (TheDownloadManager != NULL) {
        TheDownloadManager->Toy.SetIdleCamMtx(lmtx);
    }
}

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
    WEAPATTRIB *Attrib = PermWeap[Slot].RequestAttrib;

    if (Attrib != NULL) {
        PermWeap[Slot].CharInst = charbaseAllocInstByCharDef(Attrib->CharDef);
        if (PermWeap[Slot].CharInst != NULL) {
            GenWeapon::FixUpAnims(PermWeap[Slot].CharInst->cd);
            PermWeap[Slot].CharInst->rootfn = NULL;
            PermWeap[Slot].CharInst->rootdata = (void *)(bh_intptr_t)(Slot * 2);
            PermWeap[Slot].CharInst->poi_channel_data = PermWeap[Slot].CharInst->rootdata;
        }
        PermWeap[Slot].CurrentAttrib = Attrib;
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
    BULLETDEF *Bullet;

    if (Slot < 0 || Slot > 6) {
        return 0;
    }
    if (PermWeap[Slot].CurrentAttrib != NULL) {
        Bullet = TheWeaponManager->GetBulletDef(PermWeap[Slot].CurrentAttrib->BulletType);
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
    if (PermWeap[Slot].CharInst != NULL) {
        charbaseFreeInst(PermWeap[Slot].CharInst);
        PermWeap[Slot].CharInst = NULL;
    }
    if (PermWeap[Slot].CurrentAttrib != NULL && SafeCharBaseCloseCharDef(PermWeap[Slot].CurrentAttrib->CharDef) == 0) {
        PermWeap[Slot].CurrentAttrib = NULL;
    }
    if (PermWeap[Slot].CurrentAttrib == NULL && PermWeap[Slot].CharInst == NULL) {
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

/* The debug menu of the character memory: the area's use, then each character of the level
 * with the size it takes. It is rebuilt when a load starts or finishes, or every 0.1 s. */
// FUNCTION: BIONICLE 0x427800
void CharacterResidentManager::ProcessDebugStuff(NUPAD **Pad) {
    int i;
    int Shown[96];
    char Text[64];
    EDUIITEM *Item;
    creaturedata_s **p;
    int Type;
    int Active;

    if (Game.DebugCharacterLoading != 0) {
        if (TheDownloadManager->BGLoadTimer != 0 || TheDownloadManager->BGProc != NULL || TheDownloadManager->BGInfo.BGAction != 0) {
            UpdateMenu = 1;
            UpdateMenuTimer = DAT_005fa708;
        }
        if (UpdateMenuTimer != 0.0f && ProcessTimer(UpdateMenuTimer) != 0) {
            UpdateMenu = 1;
        }
        if (UpdateMenu != 0) {
            eduiMenuDestroy(DisplayMenu);
            DisplayMenu = NULL;
            UpdateMenu = 0;
        }
        if (ConsoleId == -1) {
            ConsoleId = -1;
        }
        if (DisplayMenu == NULL) {
            // STRING: BIONICLE 0x5c9894
            sprintf(Text, "Wot cre's we got");
            DisplayMenu = eduiMenuCreate(0x1a4, 200, 200, 200, DAT_006524ec, cbEdMenuDestroy, Text);
            if (DisplayMenu != NULL) {
                p = CURLEV->LevelChars;
                if (RequestArea >= 0) {
                    // STRING: BIONICLE 0x5c987c
                    sprintf(Text, "%s %1.2f/%1.2f", CURLEV->CharAreaName[RequestArea],
                            ((float)BufferPntr.intaddr - (float)BufferStart.intaddr) * 0.00000095367431640625f,
                            ((float)BufferEnd.intaddr - (float)BufferStart.intaddr) * 0.00000095367431640625f);
                    Item = eduiMenuAddItem(DisplayMenu, eduiItemSelCreate(0, &DAT_006052ec, 0, 0, NULL, Text));
                    Item->text_alignment = 2;
                }
                for (Type = CURLEV->NumLevelChars; Type > 0; Type--) {
                    Shown[(*p)->id] = 0;
                    p++;
                }
                p = CURLEV->LevelChars;
                i = 0;
                while (i < CURLEV->NumLevelChars) {
                    if (*p != NULL && (*p)->CharDef != NULL && Shown[(*p)->id] == 0 && (*p)->LoadType != 0) {
                        Type = (*p)->LoadType;
                        Active = Type != 1;
                        // STRING: BIONICLE 0x5c9870
                        sprintf(Text, "%s [%1.2f]", (*p)->CharDef->text_base + (*p)->CharDef->obj_name,
                                Active != 0 ? ((float)(*p)->MemEnd.intaddr - (float)(*p)->MemStart.intaddr) * 0.00000095367431640625f : 0.0f);
                        if ((*p)->LoadType == 3) {
                            Item = eduiMenuAddItem(DisplayMenu, eduiItemSelCreate(0, &DAT_006052ec, 0, 0, NULL, Text));
                            Item->highlight = 1;
                        } else {
                            Item = eduiMenuAddItem(DisplayMenu, eduiItemToggleCreate(0, &DAT_006052ec, Active, i, NULL, Text));
                        }
                        Item->text_alignment = 0;
                        Shown[(*p)->id] = 1;
                    }
                    i++;
                    p++;
                }
            }
        }
        if (DisplayMenu != NULL) {
            eduiMenuProcess(DisplayMenu, FRAMETIME, *Pad);
        }
    } else if (DisplayMenu != NULL) {
        eduiMenuDestroy(DisplayMenu);
        DisplayMenu = NULL;
    }
}

// FUNCTION: BIONICLE 0x427ba0
void WeaponResidentManager::MoveFire(int WeapId) {
    int a;

    if (PermWeap[WeapId].CharInst != NULL) {
        a = PermWeap[WeapId].CurrentAttrib->Anim[2];
        if (a != -1) {
            charbaseSetAnim(PermWeap[WeapId].CharInst, a, 0);
        }
    }
    if (PermWeap[WeapId].CharInst != NULL && PermWeap[WeapId].CharInst->cur_state.cycle_time >= 1.0f && WeapId >= 0 && WeapId < 7) {
        AnimState[WeapId] = 0;
    }
}

// FUNCTION: BIONICLE 0x427c00
int FaceResidentManager::ProcessCharInst() {
    int slot;
    CHARINST *ci;

    if (DAT_00652cbc == NULL) {
        slot = 0;
    } else {
        slot = DAT_00652cbc->GetCharacterIndxFromSlot(-1);
        if (slot >= 6) {
            slot = 6;
        }
    }
    ci = CharInst[slot];
    if (ci != NULL) {
        ci->mtx = *(NUMTX *)&DrawMtx;
        charbaseUpdateInst(ci, FRAMETIME);
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x429df0
void WeaponResidentManager::ProcessEvenWhenPaused() {
    CHARACTERATTRIB *Char;
    int Level;
    int i;
    DOWNLOADINFO Info;

    if (AllLoaded == 0) {
        AllLoaded = 1;
        for (i = 0; i < 6; i++) {
            Char = &DAT_0063a7c0[i];
            Level = TheProfile.GetToaWeaponLevel(i);
            if (Char != NULL && PermWeap[i].Blocked == 0) {
                PermWeap[i].RequestAttrib = CHARATTR_WEAPON(Char, Level);
                if (PermWeap[i].RequestAttrib != NULL && PermWeap[i].RequestAttrib != PermWeap[i].CurrentAttrib && PermWeap[i].RequestAttrib->CharDef != NULL) {
                    AllLoaded = 0;
                    if (PermWeap[i].CharInst != NULL) {
                        charbaseFreeInst(PermWeap[i].CharInst);
                        PermWeap[i].CharInst = NULL;
                    }
                    if (PermWeap[i].CurrentAttrib != NULL) {
                        if (SafeCharBaseCloseCharDef(PermWeap[i].CurrentAttrib->CharDef) == 0) {
                            Unload(i);
                            PermWeap[i].CurrentAttrib = NULL;
                        } else {
                            PermWeap[i].Blocked = 2;
                            continue;
                        }
                    }
                    TheDownloadManager->BGPostRequest(1, 4, Level, i);
                }
            }
        }
    }
    if (Parent->Toy.PirakaBufferStage == 1) {
        PermWeap[6].RequestAttrib = CHARATTR_WEAPON(&DAT_0063a7c0[Parent->Toy.RequestPirakaCharacterIndx], 0);
        Info.BGParamB = Parent->Toy.RequestPirakaCharacterIndx;
        Info.BGAction = 4;
        Info.BGParamA = 0;
        Info.Func = DownloadManager::BGPostRequestCallback;
        TheDownloadManager->BGPostRequest(1, &Info);
    }
    if (Game.DebugWeaponLoading != 0 && ConsoleId == -1) {
        ConsoleId = -1;
    }
}

// FUNCTION: BIONICLE 0x42a160
void FaceResidentManager::ProcessEvenWhenPaused() {
    DOWNLOADINFO Info;

    if (Parent->Toy.PirakaBufferStage == 3) {
        RequestAttrib[6] = CHARATTR_FACE(&DAT_0063a7c0[Parent->Toy.RequestPirakaCharacterIndx]);
        Info.BGAction = 1;
        Info.BGParamA = 0;
        Info.BGParamB = 0;
        Info.Func = DownloadManager::BGPostRequestCallback;
        TheDownloadManager->BGPostRequest(1, &Info);
    }
    if (Game.DebugFaceLoading != 0 && ConsoleId == -1) {
        ConsoleId = -1;
    }
}

// FUNCTION: BIONICLE 0x42a430
void SpineResidentManager::ProcessEvenWhenPaused() {
    DOWNLOADINFO Info;

    if (Parent->Toy.PirakaBufferStage == 2) {
        RequestAttrib = CHARATTR_SPINE(&DAT_0063a7c0[Parent->Toy.RequestPirakaCharacterIndx]);
        Info.BGAction = 2;
        Info.BGParamA = 0;
        Info.BGParamB = 0;
        Info.Func = DownloadManager::BGPostRequestCallback;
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

// FUNCTION: BIONICLE 0x42b5f0
void InitCharBaseToys() {
    // STRING: BIONICLE 0x5c9a10
    charbaseAddPOIDataHandler("TOYWRISTLINK", xPoiToyWristLink, PoiToyWristLinkCallback);
    // STRING: BIONICLE 0x5c9a08
    charbaseAddPOIDataHandler("TOYHEAD", (charbasepoidataparsefn *)NuEmptyFolded, PoiToyHeadCallback);
    // STRING: BIONICLE 0x5c99fc
    charbaseAddPOIDataHandler("TOYFOOTSTEP", NULL, DownloadManager::ToyFootstepPoiCB);
    // STRING: BIONICLE 0x5c99f0
    charbaseAddPOIDataHandler("TOYWEAPON", (charbasepoidataparsefn *)NuEmptyFolded, PoiToyWeaponCallback);
    // STRING: BIONICLE 0x5c99e4
    charbaseAddPOIDataHandler("TOYBODYBIT", xPoiToyBodyBit, PoiToyBodyBitCallback);
    // STRING: BIONICLE 0x5c99dc
    charbaseAddPOIDataHandler("SPINE", ToyResidentManager::xPoiToySpineLink, ToyResidentManager::PoiSpineLinkCallback);
    // STRING: BIONICLE 0x5c99d0
    charbaseAddPOIDataHandler("LINKSPINE", (charbasepoidataparsefn *)NuEmptyFolded, FaceResidentManager::PoiFaceSpineLinkCallback);
    // STRING: BIONICLE 0x5c99c4
    charbaseAddPOIDataHandler("IDLECAMERA", NULL, ToyResidentManager::PoiToyIdleCameraCB);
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
            Buffer->intaddr += Game.CharPermMemSize[i];
            PermCre[i][j].BufferEnd.intaddr = Buffer->intaddr;
            PermCre[i][j].BufferPntr = PermCre[i][j].BufferStart;
            PermCre[i][j].CData = NULL;
            PermCre[i][j].NewCData = NULL;
            PermCre[i][j].MemUsed = 0;
            PermCre[i][j].MaxMemUsed = 0;
        }
    }
    Game.MemWatchStop();
    for (i = 0; i < Game.NumPermCreatures; i++) {
        Game.PermCreature[i] = CData.GetCData(Game.PermCreatureName[i]);
        if (Game.PermCreature[i] != NULL) {
            Game.MemWatchStart(Game.PermCreatureName[i]);
            Game.PermCreature[i]->DiffRemapIndxA = -2;
            charbaseInitCharDef(Game.PermCreature[i]->CharDef, Buffer, End, NULL);
            CData.FixUpCreatureData(Game.PermCreature[i]);
            Game.MemWatchStop();
        }
    }
}

// FUNCTION: BIONICLE 0x423dc0
void CharacterResidentManager::BgProcStandard(DOWNLOADINFO *Info) {
    creaturedata_s *c = (creaturedata_s *)Info->BGParamA;

    c->MemStart.intaddr = BufferPntr.intaddr;
    charbaseInitCharDef(c->CharDef, &BufferPntr, BufferEnd, NULL);
    c->MemEnd.intaddr = BufferPntr.intaddr;
    CData.FixUpCreatureData(c);
    c->LoadType = 2;
}

// FUNCTION: BIONICLE 0x423e10
void CharacterResidentManager::BgProcPermanent(DOWNLOADINFO *Info) {
    PERMCRE *p = (PERMCRE *)Info->BGParamA;
    int Used;

    p->Blocked = 1;
    p->BufferPntr = p->BufferStart;
    charbaseInitCharDef(p->NewCData->CharDef, &p->BufferPntr, p->BufferEnd, NULL);
    Used = (int)(p->BufferPntr.intaddr - p->BufferStart.intaddr);
    p->CData = p->NewCData;
    p->MemUsed = Used;
    if (Used > p->MaxMemUsed) {
        p->MaxMemUsed = Used;
    }
    CData.FixUpCreatureData(p->NewCData);
    p->CData->LoadType = 3;
    p->Blocked = 0;
}

// FUNCTION: BIONICLE 0x429950
void CharacterResidentManager::LoadLevelData(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End) {
    int NumNow;
    int i;

    UpdateMenu = 1;
    CurrentArea = -1;
    RequestArea = -1;
    BufferStart.intaddr = (Pntr->intaddr + 15) & ~15;
    Pntr->intaddr = (Pntr->intaddr + 15) & ~15;
    Pntr->intaddr += Lev->CharacterMemSize;
    BufferEnd.intaddr = (Pntr->intaddr + 15) & ~15;
    BufferPntr = BufferStart;
    UpdatePermCreatures();
    BossMaskCharDef = NULL;
    NumNow = CURLEV->CharAreaStart[1];
    for (i = 0; i < NumNow; i++) {
#define LC CURLEV->LevelChars[i]
        Game.MemWatchStart(CHARDEF_NAME(LC->CharDef));
        LC->MemStart.intaddr = DAT_0064ecd0->intaddr;
        if (LC->DiffRemapIndxA == -1) {
            charbaseInitCharDef(LC->CharDef, DAT_0064ecd0, *(VARIPTR *)&DAT_0064eccc, NULL);
            if (BossMaskCharDef == NULL && LC->IsBossMask != 0) {
                BossMaskCharDef = LC->CharDef;
            }
        }
        LC->MemEnd.intaddr = DAT_0064ecd0->intaddr;
        LC->LoadType = 3;
        Game.MemWatchStop();
#undef LC
    }
    for (i = NumNow; i < CURLEV->NumLevelChars; i++) {
        CURLEV->LevelChars[i]->LoadType = 0;
    }
}

/* DownloadManager::BGPostRequest(int, int, int, int), which the original expands in UpdatePermCreatures only
 * (its other callers, e.g. WeaponResidentManager::LoadAll, call 0x429690). */
static __forceinline void PostRequestInl(DownloadManager *dm, int Priority, int Type, bh_intptr_t ParamA, bh_intptr_t ParamB) {
    DOWNLOADINFO DownloadInfo;

    DownloadInfo.BGAction = Type;
    DownloadInfo.BGParamA = ParamA;
    DownloadInfo.Func = DownloadManager::BGPostRequestCallback;
    DownloadInfo.BGParamB = ParamB;
    dm->BGPostRequest(Priority, &DownloadInfo);
}

// FUNCTION: BIONICLE 0x4296f0
void CharacterResidentManager::UpdatePermCreatures() {
    int StoreRemap;
    int i;
    int j;
    int k;

    StoreRemap = CURLEV->CanIgnoreCreatureRemaps;
    CURLEV->CanIgnoreCreatureRemaps = 0;
    Game.IgnoreDiffRemap = 0;
    for (i = 0; i < 3; i++) {
        creaturedata_s *NewCData[2];
        int AlreadyGot[2];
        for (j = 0; j < 2; j++) {
            NewCData[j] = Game.CreatureDiffRemaps[Game.CreatureDiffLevels[TheProfile.CreatureDiffLev][i][j] + i * 6];
        }
        for (j = 0; j < 2; j++) {
            PermCre[i][j].NewCData = NULL;
            AlreadyGot[j] = 0;
        }
        for (k = 0; k < 2; k++) {
            for (j = 0; j < 2; j++) {
                if (NewCData[k] == PermCre[i][j].CData) {
                    PermCre[i][j].NewCData = NewCData[k];
                    AlreadyGot[k] = 1;
                }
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
            if (PermCre[i][j].NewCData != NULL && PermCre[i][j].CData == NULL && PermCre[i][j].NewCData != PermCre[i][j].CData) {
                PostRequestInl(Parent, 2, 6, (bh_intptr_t)&PermCre[i][j], 0);
            }
        }
    }
    CURLEV->CanIgnoreCreatureRemaps = StoreRemap;
}

// FUNCTION: BIONICLE 0x42b470
void WeaponResidentManager::InitialiseOnce(VARIPTR *Buffer, VARIPTR End, DownloadManager *_Parent) {
    int i;
    char Name[32];

    Parent = _Parent;
    for (i = 0; i < 7; i++) {
        if (Game.WeapPermMemSize[i] != 0) {
            // STRING: BIONICLE 0x5c99b4
            sprintf(Name, "Perm Buff %d", i);
            Game.MemWatchStart(Name);
            PermWeap[i].BufferStart.intaddr = (Buffer->intaddr + 15) & ~15;
            Buffer->intaddr = (Buffer->intaddr + 15) & ~15;
            Buffer->intaddr += Game.WeapPermMemSize[i];
            Game.MemWatchStop();
        } else {
            PermWeap[i].BufferStart.intaddr = 0;
        }
        PermWeap[i].BufferEnd.intaddr = Buffer->intaddr;
        PermWeap[i].BufferPntr = PermWeap[i].BufferStart;
        PermWeap[i].CharInst = NULL;
        PermWeap[i].RequestAttrib = NULL;
        PermWeap[i].CurrentAttrib = NULL;
        PermWeap[i].MemUsed = 0;
        PermWeap[i].MaxMemUsed = 0;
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

    for (i = 0; i < 6; i++) {
        Char = &DAT_0063a7c0[i];
        if (Char != NULL) {
            Level = TheProfile.GetToaWeaponLevel(i);
            Attrib = CHARATTR_WEAPON(Char, Level);
            PermWeap[i].RequestAttrib = Attrib;
            if (Attrib != NULL && Attrib != PermWeap[i].CurrentAttrib && Attrib->CharDef != NULL) {
                Info.BGAction = 4;
                Info.BGParamA = TheProfile.GetToaWeaponLevel(i);
                Info.BGParamB = i;
                Info.Func = DownloadManager::BGPostRequestCallback;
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

inline int WeaponResidentManager::SetAnim(int newAnim, int WeapId, int Flags) {
    CHARINST *WeaponInst;
    int Anim;

    WeaponInst = PermWeap[WeapId].CharInst;
    if (WeaponInst != NULL) {
        Anim = PermWeap[WeapId].CurrentAttrib->Anim[newAnim];
        if (Anim != -1) {
            charbaseSetAnim(WeaponInst, Anim, Flags);
            return 1;
        }
    }
    return 0;
}

inline void WeaponResidentManager::MoveIdle(int WeapId) {
    SetAnim(0, WeapId, 0);
}

inline void WeaponResidentManager::MoveConstract(int WeapId) {
    SetAnim(1, WeapId, 0);
}

// FUNCTION: BIONICLE 0x429f50
void WeaponResidentManager::ProcessAnims() {
    int i;

    for (i = 0; i < 7; i++) {
        if (DAT_00652cbc != NULL && DAT_00652cbc->IsConstracting != 0) {
            TheDownloadManager->Weapon.MoveConstract(i);
        } else {
            switch (AnimState[i]) {
            case 0:
                MoveIdle(i);
                break;
            case 1:
                MoveConstract(i);
                break;
            case 2:
                MoveFire(i);
                break;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4291d0
int ToyResidentManager::DirectLoadPiraka(int PirakaId) {
    DOWNLOADINFO DownloadInfo;

    if (PirakaBufferStage != 0) {
        return 0;
    }
    NuGScnRemoveEmpty(&PirakaScene);
    if (PirakaCharacterIndx != 13) {
        BodyMtl[PirakaCharacterIndx] = NULL;
    }
    if (PirakaScene != NULL) {
        return 0;
    }
    if (Parent->Face.Unload() == 0) {
        return 0;
    }
    if (Parent->Weapon.UnloadSlot6() == 0) {
        return 0;
    }
    if (Parent->Spine.Unload() == 0) {
        return 0;
    }
    OfflineRequestPirakaCharacterIndx = PirakaId;
    RequestPirakaCharacterIndx = PirakaId;
    PirakaCharacterIndx = 13;
    PirakaBufferPntr = PirakaBufferStart;
    BgProc(NULL);
    PirakaBufferStage = 1;
    Parent->Weapon.PermWeap[6].RequestAttrib = CHARATTR_WEAPON(&DAT_0063a7c0[RequestPirakaCharacterIndx], 0);
    DownloadInfo.Func = DownloadManager::BGPostRequestCallback;
    DownloadInfo.BGAction = 4;
    DownloadInfo.BGParamA = 0;
    DownloadInfo.BGParamB = RequestPirakaCharacterIndx;
    Parent->Weapon.BgProc(&DownloadInfo);
    PirakaBufferStage = 2;
    Parent->Spine.RequestAttrib = CHARATTR_SPINE(&DAT_0063a7c0[RequestPirakaCharacterIndx]);
    Parent->Spine.BgProc(&DownloadInfo);
    PirakaBufferStage = 3;
    Parent->Face.RequestAttrib[6] = CHARATTR_FACE(&DAT_0063a7c0[RequestPirakaCharacterIndx]);
    Parent->Face.BgProc(&DownloadInfo);
    PirakaCharacterIndx = PirakaId;
    PirakaBufferStage = 0;
    return 1;
}

// FUNCTION: BIONICLE 0x42a010
void FaceResidentManager::LoadAll(VARIPTR *Buffer, VARIPTR End) {
    int i;
    CHARACTERATTRIB *Char;
    FACEATTRIB *Attrib;
    DOWNLOADINFO Info;

    for (i = 0; i < 6; i++) {
        Char = &DAT_0063a7c0[i];
        if (Char != NULL) {
            RequestAttrib[i] = CHARATTR_FACE(Char);
            if (RequestAttrib[i] != NULL && RequestAttrib[i] != CurrentAttrib[i] && RequestAttrib[i]->CharDef != NULL) {
                Game.MemWatchStart(CHARDEF_NAME(RequestAttrib[i]->CharDef));
                charbaseInitCharDef(RequestAttrib[i]->CharDef, Buffer, End, NULL);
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
                Info.BGParamA = 0;
                Info.BGParamB = 0;
                Info.BGAction = 1;
                Info.Func = DownloadManager::BGPostRequestCallback;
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
        }
        CurrentAttrib = Attrib;
    }
    CurrentAttrib = RequestAttrib;
    Parent->Toy.PirakaBufferStage = 3;
    AllLoaded = 1;
}

void ToyRootFn(NUMTX *m, void *rootdata, NUVEC *t1, NUVEC *t2, NUVEC *loc_off, float blend);

// FUNCTION: BIONICLE 0x424e00
int ToyResidentManager::SetBodyAnim(int Anim, int Flags) {
    int Body;

    if (DAT_00652cbc == NULL || DAT_00652cbc->CurrentCharacterSlot < 6) {
        Body = 0;
    } else {
        Body = 1;
    }
    if (BodyCurrentAttrib[Body] != NULL && BodyCharInst[Body] != NULL) {
        Anim = BodyCurrentAttrib[Body]->Anim[Anim];
        if (Anim != -1) {
            charbaseSetAnim(BodyCharInst[Body], Anim, Flags);
            return 1;
        }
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
        BodyCharInst[Body]->cur_state.cycle_time = 0.0f;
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

// GLOBAL: BIONICLE 0x600100
static float IDLELOADTIME = 2.0f;

// FUNCTION: BIONICLE 0x424d70
void ToyResidentManager::BgLoadIdle(DOWNLOADINFO *Info) {
    int Anim = (int)Info->BGParamA;
    int Body = (int)Info->BGParamB;

    CurrentSelectedAnimState = -10;
    CurrentSelectedAnimBody = -10;
    charbaseUnloadAnimations(BodyCharInst[Body]->cd);
    IdleBufferPntr = IdleBufferStart;
    charbaseLoadAnimationStateId(BodyCharInst[Body]->cd, Anim, &IdleBufferPntr, IdleBufferEnd);
    CurrentSelectedAnimBody = Body;
    IdleLoadTimer = IDLELOADTIME;
    CurrentSelectedAnimState = Anim;
}

// FUNCTION: BIONICLE 0x42a9a0
void ToyResidentManager::InitialiseOnce(VARIPTR *Buffer, VARIPTR End, DownloadManager *_Parent) {
    int i;
    int Slot;
    TOYATTRIB *Attrib;

    Parent = _Parent;
    // STRING: BIONICLE 0x5c9910
    Game.MemWatchStart(" Piraka Buffer");
    if (Game.PirakaMemSlotSize == 0 || Game.GenFlags[0x51] != 0) {
        PirakaBufferStart.intaddr = 0;
        PirakaBufferEnd.intaddr = 0;
    } else {
        PirakaBufferStart.intaddr = (Buffer->intaddr + 15) & ~15;
        Buffer->intaddr = (Buffer->intaddr + 15) & ~15;
        Buffer->intaddr += Game.PirakaMemSlotSize;
        PirakaBufferEnd.intaddr = (Buffer->intaddr + 15) & ~15;
    }
    Game.MemWatchStop();
    if (Game.IdleAnimMemSize != 0) {
        IdleBufferStart.intaddr = (Buffer->intaddr + 15) & ~15;
        Buffer->intaddr = (Buffer->intaddr + 15) & ~15;
        Buffer->intaddr += Game.IdleAnimMemSize;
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
    for (Slot = 0; Slot < 2; Slot++) {
        BodyRequestAttrib[Slot] = &DAT_0063a2f8[Slot];
        if (BodyRequestAttrib[Slot] != NULL && BodyRequestAttrib[Slot] != BodyCurrentAttrib[Slot] && BodyRequestAttrib[Slot]->CharDef != NULL) {
            Game.MemWatchStart(CHARDEF_NAME(BodyRequestAttrib[Slot]->CharDef));
            charbaseInitCharDef(BodyRequestAttrib[Slot]->CharDef, Buffer, End, NULL);
            Game.MemWatchStop();
            Attrib = BodyRequestAttrib[Slot];
            if (Attrib != NULL) {
                BodyCharInst[Slot] = charbaseAllocInstByCharDef(Attrib->CharDef);
                if (BodyCharInst[Slot] != NULL) {
                    BodyCharInst[Slot]->rootfn = ToyRootFn;
                    BodyCharInst[Slot]->rootdata = this;
                    BodyCharInst[Slot]->poi_channel_data = BodyCharInst[Slot]->rootdata;
                }
            }
            BodyCurrentAttrib[Slot] = Attrib;
        }
    }
    InitWeaponJoints();
    AllLoaded = 1;
    IdleTimer = 30.0f;
    Parent->Face.LaserLookOff = 0;
    Parent->Toy.WeaponAimOff = 0;
    JumpSfxId[0] = GetSfxId("Jump");
    JumpSfxId[1] = GetSfxId("Land");
    JumpSfxId[2] = GetSfxId("vortex_suck");
    PirakaIdleTimer = 0.0f;
}

// FUNCTION: BIONICLE 0x4277d0
void ToyRootFn(NUMTX *m, void *rootdata, NUVEC *t1, NUVEC *t2, NUVEC *loc_off, float blend) {
    if (rootdata != NULL) {
        ((ToyResidentManager *)rootdata)->RootMotion(m, t1, t2, loc_off, blend);
    }
}

// FUNCTION: BIONICLE 0x425920
void ToyResidentManager::RootMotion(NUMTX *m, NUVEC *t1, NUVEC *t2, NUVEC *loc_off, float blend) {
    CHARINST *ci;
    NUVEC b;
    NUVEC a;

    int Body;
    if (DAT_00652cbc == NULL || DAT_00652cbc->CurrentCharacterSlot < 6) {
        Body = 0;
    } else {
        Body = 1;
    }
    ci = BodyCharInst[Body];
    if (ci->cur_state.state == -1 || !ci->cur_state.entry->track_root) {
        a = nuvec_zero;
        RootAnimTime[0] = 3.4028235e+38f;
    } else {
        if (RootAnimTime[0] > ci->cur_state.time || RootAnimState[0] != ci->cur_state.state) {
            {
                float tz = t1->z;
                float tx = t1->x;
                float ty = t1->y;
                RootOldPos[0].x = tx;
                RootOldPos[0].y = ty;
                RootOldPos[0].w = 1.0f;
                RootOldPos[0].z = tz;
            }
            RootAnimState[0] = BodyCharInst[Body]->cur_state.state;
        }
        a.y = 0.0f;
        a.x = t1->x - RootOldPos[0].x;
        a.z = t1->z - RootOldPos[0].z;
        {
            float tz = t1->z;
            float ty = t1->y;
            float tx = t1->x;
            RootOldPos[0].x = tx;
            RootOldPos[0].y = ty;
            RootOldPos[0].w = 1.0f;
            RootOldPos[0].z = tz;
        }
        RootAnimTime[0] = BodyCharInst[Body]->cur_state.time;
    }
    ci = BodyCharInst[Body];
    if (ci->next_state.state == -1 || !ci->next_state.entry->track_root) {
        b = nuvec_zero;
        RootAnimTime[1] = 3.4028235e+38f;
    } else {
        if (RootAnimTime[1] > ci->next_state.time || RootAnimState[1] != ci->next_state.state) {
            {
                float tz = t2->z;
                float ty = t2->y;
                float tx = t2->x;
                RootOldPos[1].x = tx;
                RootOldPos[1].y = ty;
                RootOldPos[1].w = 1.0f;
                RootOldPos[1].z = tz;
            }
            RootAnimState[1] = BodyCharInst[Body]->next_state.state;
        }
        b.y = 0.0f;
        b.x = t2->x - RootOldPos[1].x;
        b.z = t2->z - RootOldPos[1].z;
        {
            float tz = t2->z;
            float ty = t2->y;
            float tx = t2->x;
            RootOldPos[1].x = tx;
            RootOldPos[1].y = ty;
            RootOldPos[1].w = 1.0f;
            RootOldPos[1].z = tz;
        }
        RootAnimTime[1] = BodyCharInst[Body]->next_state.time;
    }
    m->_32 = 0.0f;
    m->_30 = 0.0f;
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
    case 12:
        SetBodyAnim(0x60, 0);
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
    }
}

// FUNCTION: BIONICLE 0x42b6a0
void ToyResidentManager::ProcessCharAnim(gamepad_s *GamePad) {
    switch (Anim_State) {
    case 0:
        toyMoveIdle();
        return;
    case 8:
    case 9:
    case 10:
    case 11:
    case 12:
        toyMoveHit();
        return;
    case 0x16:
        toyMoveJump();
        return;
    case 13:
    case 14:
    case 15:
    case 16:
        toyMoveRecoil();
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
    case 0x19:
        toyMoveJumpToJumpIdle();
        return;
    case 0x17:
        toyMoveJumpIdle();
        return;
    case 0x18:
        toyMoveJumpIdleToLand();
        return;
    case 0x1a:
        toyMoveVortexJump();
        return;
    case 0x28:
        toyMoveHero();
        return;
    case 0x21:
    case 0x22:
    case 0x23:
    case 0x24:
    case 0x25:
    case 0x26:
    case 0x27:
        toyMoveConstract();
        return;
    case 0x15:
        toyMoveLand();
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
    }
}

// FUNCTION: BIONICLE 0x423ef0
void WeaponResidentManager::BgProc(DOWNLOADINFO *Info) {
    int Slot;
    PERMWEAP *Perm;
    CHARACTERATTRIB *Char;
    BULLETDEF *Bullet;

    Slot = (int)Info->BGParamB;
    if (Slot > 6) {
        Slot = 6;
    }
    Perm = &PermWeap[Slot];
    Char = &DAT_0063a7c0[Info->BGParamB];
    Perm->Blocked = 100;
#define WA CHARATTR_WEAPON(Char, Info->BGParamA)
    if (Char != NULL && WA->CharDef != NULL) {
        Perm->Blocked = 10000;
        if (Perm->BufferStart.intaddr != 0) {
            Perm->BufferPntr = Perm->BufferStart;
        } else {
            Perm->BufferPntr.intaddr = Parent->Toy.PirakaBufferPntr.intaddr;
        }
        if (TheProfile.Preferences.Field18 == 0) {
            charbaseInitCharDef(WA->CharDef, &Perm->BufferPntr, Perm->BufferEnd, NULL);
        } else {
            charbaseInitCharDef(WA->CharDef, &Perm->BufferPntr, Perm->BufferEnd, (char *)"hr_");
        }
        FIX_BODY_MATERIALS(WA->CharDef);
        if (WA->BulletType != 0 && TheWeaponManager != NULL && TheEffectsManager == NULL) {
            EffectsManager::AddtoWeaponVFXLoadList(TheWeaponManager->GetBulletDef(WA->BulletType), Slot, &Perm->BufferPntr, &Perm->BufferEnd);
        } else if (WA->BulletTypeName != NULL && TheEffectsManager == NULL) {
            EffectsManager::AddtoWeaponVFXLoadList(WA->BulletTypeName, 2, Slot, &Perm->BufferPntr, &Perm->BufferEnd);
        } else {
            theCutSceneManager->LoadingGlobal(&Perm->BufferPntr, &Perm->BufferEnd, Slot);
            Bullet = TheWeaponManager->GetBulletDef(WA->BulletType);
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
        if (Perm->BufferStart.intaddr != 0) {
            Perm->MemUsed = (int)(Perm->BufferPntr.intaddr - Perm->BufferStart.intaddr);
        } else {
            Parent->Toy.PirakaBufferPntr = Perm->BufferPntr;
        }
        if (Perm->MemUsed > Perm->MaxMemUsed) {
            Perm->MaxMemUsed = Perm->MemUsed;
        }
    }
    if (TheFrontEnd != NULL && TheFrontEnd->ShopRoom.bActive != 0 && TheFrontEnd->ShopRoom.ShopState == 7) {
        TheFrontEnd->ShopRoom.CleanUpgradeWindow();
        TheFrontEnd->ShopRoom.InitUpgradeWindow();
    }
#undef WA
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
    if (CurrentArea != RequestArea || AllDone == 0) {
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
                    Info.BGParamA = (bh_intptr_t)CData.m_CData[i];
                    Info.BGAction = 5;
                    Info.BGParamB = 0;
                    Info.Func = DownloadManager::BGPostRequestCallback;
                    TheDownloadManager->BGPostRequest(0, &Info);
                    AllDone = 0;
                    break;
                }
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

// FUNCTION: BIONICLE 0x426ca0
void ToyResidentManager::toyMoveRecoil() {
    int Body;

    switch (Anim_State) {
    case 0xf:
        SetBodyAnim(0x64, 0);
        break;
    case 0x10:
        SetBodyAnim(0x65, 0);
        break;
    case 0xd:
        SetBodyAnim(0x62, 0);
        break;
    case 0xe:
        SetBodyAnim(0x63, 0);
        break;
    }
    if (DAT_00652cbc == NULL || DAT_00652cbc->CurrentCharacterSlot < 6) {
        Body = 0;
    } else {
        Body = 1;
    }
    if (BodyCharInst[Body]->cur_state.cycle_time == 1.0f && DAT_00652cbc->IsConstracting == 0) {
        Anim_State = 0;
    }
}

// FUNCTION: BIONICLE 0x426d90
void ToyResidentManager::toyMoveJump() {
    int Body;

    TheDownloadManager->Toy.SetBodyAnim(0x6a, 0);
    if (DAT_00652cbc == NULL || DAT_00652cbc->CurrentCharacterSlot < 6) {
        Body = 0;
    } else {
        Body = 1;
    }
    if (BodyCharInst[Body]->cur_state.cycle_time >= 0.5f) {
        Anim_State = 0x19;
        PlaySfxById(JumpSfxId[0], (NUVEC *)&DAT_00652cbc->GetPos());
        DAT_00652cbc->JumpNow = 1;
    }
}

// FUNCTION: BIONICLE 0x426e90
void ToyResidentManager::toyMoveJumpIdleToLand() {
    int Body;

    TheDownloadManager->Toy.SetBodyAnim(0x6d, 0);
    if (DAT_00652cbc == NULL || DAT_00652cbc->CurrentCharacterSlot < 6) {
        Body = 0;
    } else {
        Body = 1;
    }
    if (BodyCharInst[Body]->cur_state.cycle_time >= 1.0f) {
        toyAnmBeginLand();
    }
}

// FUNCTION: BIONICLE 0x426a20
void ToyResidentManager::toyAnmBeginLand() {
    int Body;

    Anim_State = 0x15;
    SceneMgr->AddTremor(1.0f, 1.0f, 30.0f, DAT_00652cbc->GetPos());
    if (DAT_00652cbc == NULL || DAT_00652cbc->CurrentCharacterSlot < 6) {
        Body = 0;
    } else {
        Body = 1;
    }
    if (BodyCharInst[Body]->cur_state.cycle_time == 1.0f && DAT_00652cbc->IsConstracting == 0) {
        Anim_State = 0;
    }
    PlaySfxById(JumpSfxId[1], (NUVEC *)&DAT_00652cbc->GetPos());
}

// FUNCTION: BIONICLE 0x426f50
void ToyResidentManager::toyMoveConstract() {
    int Anim;

    Anim = -1;
    switch (Anim_State) {
    case 0x21:
        Anim = 0x7a;
        break;
    case 0x22:
        Anim = 0x7c;
        break;
    case 0x23:
        Anim = 0x7b;
        break;
    case 0x26:
        Anim = 0x7d;
        break;
    case 0x27:
        Anim = 0x7e;
        break;
    case 0x24:
        Anim = 0x7f;
        break;
    case 0x25:
        Anim = 0x80;
        break;
    }
    TheDownloadManager->Toy.SetBodyAnim(Anim, 0);
    if (DAT_00652cbc->ForcedTargetId == 0 && DAT_00652cbc->IsConstracting == 0) {
        Anim_State = 0;
    }
}

// FUNCTION: BIONICLE 0x427110
int ToyResidentManager::RemapAnim(int *anim) {
    int Slot;
    int Level;
    int instance;

    Slot = DAT_00652cbc->CurrentCharacterSlot;
    Level = TheProfile.GetToaWeaponLevel(Slot);
    if (Slot == 2 && Level == 0) {
        instance = 1;
    } else if (Slot == 0 && Level == 1) {
        instance = 2;
    } else if (Slot == 2 && Level == 2) {
        instance = 3;
    } else if ((Slot == 0 && Level == 0) || (Slot == 1 && (Level == 0 || Level == 1))) {
        instance = 4;
    } else {
        instance = 0;
    }
    *anim = *anim + instance;
    return 1;
}

// FUNCTION: BIONICLE 0x429590
void ToyResidentManager::toyMoveVortexJump() {
    int Anim;

    Anim = 0x6f;
    RemapAnim(&Anim);
    TheDownloadManager->Character.AllDone = 0;
    TheDownloadManager->Toy.SetBodyAnim(Anim, 0);
    DAT_00652cbc->VortexAnim = TheDownloadManager->Toy.BodyCurrentAttrib[0]->Anim[Anim];
}

// FUNCTION: BIONICLE 0x4295f0
void ToyResidentManager::toyMoveHero() {
    int Body;
    int Anim;

    Anim = 0x87;
    RemapAnim(&Anim);
    TheDownloadManager->Toy.SetBodyAnim(Anim, 0);
    if (DAT_00652cbc == NULL || DAT_00652cbc->CurrentCharacterSlot < 6) {
        Body = 0;
    } else {
        Body = 1;
    }
    if (BodyCharInst[Body]->cur_state.cycle_time == 1.0f && DAT_00652cbc->IsConstracting == 0) {
        Anim_State = 0;
    }
}

/* The weapon arm's joints, by id (PS2: the name list of InitWeaponJoints' first loop). */
// GLOBAL: BIONICLE 0x5fa888
static NAMEID WeapJointNames[10] = {
    // STRING: BIONICLE 0x5c95d0
    {0, "shoulder_root"},
    // STRING: BIONICLE 0x5c95c4
    {1, "r_shoulder"},
    // STRING: BIONICLE 0x5c95b8
    {2, "r_upper_arm"},
    // STRING: BIONICLE 0x5c95ac
    {3, "r_forearm"},
    // STRING: BIONICLE 0x5c95a4
    {4, "r_wrist"},
    // STRING: BIONICLE 0x5c9598
    {5, "l_shoulder"},
    // STRING: BIONICLE 0x5c958c
    {6, "l_upper_arm"},
    // STRING: BIONICLE 0x5c9580
    {7, "l_forearm"},
    // STRING: BIONICLE 0x5c9578
    {8, "l_wrist"},
    {-1, NULL}};

/* Each body's nine weapon joints: the joint, its base angles, the seek speed, and the ratio,
 * recoil and target vectors (the original's data; the matrices are set at run time). */
// GLOBAL: BIONICLE 0x5fa900
WEAPONJOINTSTUFF ToyResidentManager::NewWeaponJoint[13][9] = {
    {
        {0, 4500, 0x8000, 0, 0.0f, NULL, VuVec(0.75f, 0.3f, 0.75f, 1.0f), VuVec(0.2f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {1, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {2, 0, 15500, 12000, 0.6f, NULL, VuVec(0.5f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, -0.8f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {3, 0, 0xc000, 1800, 0.8f, NULL, VuVec(0.6f, 0.9f, 1.0f, 1.0f), VuVec(0.15f, -0.15f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {4, 0, 18600, 16384, 1.0f, NULL, VuVec(1.0f, 1.0f, 1.0f, 1.0f), VuVec(0.0f, 0.35f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {5, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {6, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {7, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {8, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
    },
    {
        {0, 4500, 0x8000, 0, 0.0f, NULL, VuVec(0.75f, 0.3f, 0.75f, 1.0f), VuVec(0.2f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {1, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {2, 0, 15500, 12000, 0.6f, NULL, VuVec(0.5f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.2f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {3, 0, 0xc000, 1800, 0.8f, NULL, VuVec(0.6f, 0.9f, 1.0f, 1.0f), VuVec(0.15f, -0.15f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {4, 0, 18600, 16384, 1.0f, NULL, VuVec(1.0f, 1.0f, 1.0f, 1.0f), VuVec(0.0f, -0.35f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {5, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {6, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {7, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {8, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
    },
    {
        {0, 4500, 0x8000, 0, 0.0f, NULL, VuVec(0.75f, 0.3f, 0.75f, 1.0f), VuVec(0.2f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {1, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {2, 0, 15500, 12000, 0.6f, NULL, VuVec(0.5f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.2f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {3, 0, 0xc000, 1800, 0.8f, NULL, VuVec(0.6f, 0.9f, 1.0f, 1.0f), VuVec(0.15f, -0.15f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {4, 0, 18600, 16384, 1.0f, NULL, VuVec(1.0f, 1.0f, 1.0f, 1.0f), VuVec(0.0f, -0.35f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {5, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {6, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {7, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {8, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
    },
    {
        {0, 4500, 0x8000, 0, 0.0f, NULL, VuVec(0.75f, 0.3f, 0.75f, 1.0f), VuVec(0.2f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {1, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {2, 0, 15500, 12000, 0.6f, NULL, VuVec(0.5f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.2f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {3, 0, 0xc000, 1800, 0.8f, NULL, VuVec(0.6f, 0.9f, 1.0f, 1.0f), VuVec(0.15f, -0.15f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {4, 0, 18600, 16384, 1.0f, NULL, VuVec(1.0f, 1.0f, 1.0f, 1.0f), VuVec(0.0f, -0.35f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {5, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {6, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {7, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {8, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
    },
    {
        {0, 4500, 0x8000, 0, 0.0f, NULL, VuVec(0.75f, 0.3f, 0.75f, 1.0f), VuVec(0.2f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {1, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {2, 0, 15500, 12000, 0.6f, NULL, VuVec(0.5f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.2f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {3, 0, 0xc000, 1800, 0.8f, NULL, VuVec(0.6f, 0.9f, 1.0f, 1.0f), VuVec(0.15f, -0.15f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {4, 0, 18600, 16384, 1.0f, NULL, VuVec(1.0f, 1.0f, 1.0f, 1.0f), VuVec(0.0f, -0.35f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {5, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {6, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {7, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {8, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
    },
    {
        {0, 4500, 0x8000, 0, 0.0f, NULL, VuVec(0.75f, 0.3f, 0.75f, 1.0f), VuVec(0.2f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {1, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {2, 0, 15500, 12000, 0.6f, NULL, VuVec(0.5f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.2f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {3, 0, 0xc000, 1800, 0.8f, NULL, VuVec(0.6f, 0.9f, 1.0f, 1.0f), VuVec(0.15f, -0.15f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {4, 0, 18600, 16384, 1.0f, NULL, VuVec(1.0f, 1.0f, 1.0f, 1.0f), VuVec(0.0f, -0.35f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {5, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {6, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {7, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {8, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
    },
    {
        {0, 4500, 0x8000, 0, 0.0f, NULL, VuVec(0.75f, 0.3f, 0.75f, 1.0f), VuVec(0.2f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {1, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {2, 0, 15500, 12000, 0.6f, NULL, VuVec(0.5f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.2f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {3, 0, 0xc000, 1800, 0.8f, NULL, VuVec(0.6f, 0.9f, 1.0f, 1.0f), VuVec(0.15f, -0.15f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {4, 0, 18600, 16384, 1.0f, NULL, VuVec(1.0f, 1.0f, 1.0f, 1.0f), VuVec(0.0f, -0.35f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {5, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {6, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {7, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {8, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
    },
    {
        {0, 0, 6144, 0, 0.0f, NULL, VuVec(0.75f, 0.3f, 0.75f, 1.0f), VuVec(0.2f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {1, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {2, 0, 15500, 12000, 0.6f, NULL, VuVec(0.5f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.2f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {3, 0, 0xc000, 1800, 0.8f, NULL, VuVec(0.6f, 0.1f, 1.0f, 1.0f), VuVec(0.15f, -0.15f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {4, 0xdf80, 300, 0, 1.0f, NULL, VuVec(1.0f, 1.0f, 1.0f, 1.0f), VuVec(0.0f, -0.35f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {5, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {6, 0, 16384, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {7, 0, 16384, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {8, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
    },
    {
        {0, 0, 6144, -3067, 0.2f, NULL, VuVec(0.75f, 0.3f, 0.75f, 1.0f), VuVec(0.1f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {1, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {2, 0, 16384, 24000, 0.6f, NULL, VuVec(0.5f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.2f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {3, 0, 0xc000, -1000, 0.8f, NULL, VuVec(0.6f, 0.9f, 1.0f, 1.0f), VuVec(0.15f, -0.15f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {4, -3900, 0, 0, 1.0f, NULL, VuVec(1.0f, 1.0f, 1.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {5, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {6, 0, 16384, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {7, 0, 16384, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {8, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
    },
    {
        {0, 0, 12000, 2000, 0.1f, NULL, VuVec(0.75f, 0.3f, 0.75f, 1.0f), VuVec(0.4f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {1, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {2, 0, 15500, 12000, 0.6f, NULL, VuVec(0.5f, 0.9f, 0.0f, 1.0f), VuVec(0.0f, -0.8f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {3, 0, 0xc000, -1000, 0.8f, NULL, VuVec(0.6f, 0.9f, 1.0f, 1.0f), VuVec(0.15f, -0.15f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {4, 0xc000, 0, 0, 1.0f, NULL, VuVec(1.0f, 1.0f, 1.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {5, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {6, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {7, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {8, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
    },
    {
        {0, 0, 6144, 0, 0.0f, NULL, VuVec(0.75f, 0.3f, 0.75f, 1.0f), VuVec(0.2f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {1, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {2, 0, 15500, 12000, 0.8f, NULL, VuVec(0.5f, 0.9f, 0.0f, 1.0f), VuVec(0.1f, -0.1f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {3, 0, 0xc000, 1800, 0.8f, NULL, VuVec(0.6f, 0.9f, 1.0f, 1.0f), VuVec(0.25f, -0.15f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {4, 16364, 0xb9b0, 0xc014, 1.0f, NULL, VuVec(1.0f, 1.0f, 1.0f, 1.0f), VuVec(0.0f, -0.35f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {5, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {6, 0, 16384, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {7, 0, 16384, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {8, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
    },
    {
        {0, 0, 6144, 0, 0.0f, NULL, VuVec(0.75f, 0.3f, 0.75f, 1.0f), VuVec(0.2f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {1, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {2, 0, 15500, 12000, 0.8f, NULL, VuVec(0.5f, 0.9f, 0.0f, 1.0f), VuVec(0.0f, -0.8f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {3, 0, 0xc000, 1800, 0.8f, NULL, VuVec(0.6f, 0.9f, 1.0f, 1.0f), VuVec(0.15f, -0.15f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {4, 16364, 0xbd98, 0xc014, 1.0f, NULL, VuVec(1.0f, 1.0f, 1.0f, 1.0f), VuVec(0.0f, -0.15f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {5, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {6, 0, 16384, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {7, 0, 16384, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {8, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
    },
    {
        {0, 0, 12000, 2000, 0.1f, NULL, VuVec(0.75f, 0.3f, 0.75f, 1.0f), VuVec(0.4f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {1, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {2, 0, 15500, 12000, 0.6f, NULL, VuVec(0.5f, 0.9f, 0.0f, 1.0f), VuVec(0.5f, -0.8f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {3, 0, 0xc000, -1000, 0.8f, NULL, VuVec(0.6f, 0.9f, 1.0f, 1.0f), VuVec(0.0f, 0.4f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {4, 0xc000, 0, 0, 1.0f, NULL, VuVec(1.0f, 1.0f, 1.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {5, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {6, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {7, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
        {8, 0, 0, 0, 0.0f, NULL, VuVec(0.0f, 0.0f, 0.0f, 1.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f), VuVec(0.0f, 0.0f, 0.0f, 0.0f)},
    },
};

// FUNCTION: BIONICLE 0x425da0
void ToyResidentManager::InitWeaponJoints() {
    char Name[64];
    int i;
    int j;
    char *JointName;

    for (i = 0; i < 13; i++) {
        for (j = 0; j < 9; j++) {
            JointName = ConvertIdToName(WeapJointNames, j);
            if (JointName == NULL || BodyCharInst[i < 7] == NULL) {
                NewWeaponJoint[i][j].JointId = -1;
            } else {
                NewWeaponJoint[i][j].JointId = charbaseFindJoint(BodyCharInst[i < 7], JointName);
            }
            NuMtxSetRotationY((NUMTX *)&NewWeaponJoint[i][j].DirMtx, NewWeaponJoint[i][j].BaseAngY);
            NuMtxRotateX((NUMTX *)&NewWeaponJoint[i][j].DirMtx, NewWeaponJoint[i][j].BaseAngX);
            NuMtxRotateZ((NUMTX *)&NewWeaponJoint[i][j].DirMtx, NewWeaponJoint[i][j].BaseAngZ);
            NuMtxInv((NUMTX *)&NewWeaponJoint[i][j].InvDirMtx, (NUMTX *)&NewWeaponJoint[i][j].DirMtx);
        }
    }
    for (i = 0; i < 2; i++) {
        for (j = 0; j < 8; j++) {
            // STRING: BIONICLE 0x5c9864
            sprintf(Name, "l_finger_%d", j + 1);
            if (BodyCharInst[i] != NULL) {
                NewWeaponJointExtraIds[i][j] = charbaseFindJoint(BodyCharInst[i], Name);
            }
        }
    }
}

/* The Toa and Piraka material scenes' file names (PS2: ToaDonorName, PirakaDonorName). */
// GLOBAL: BIONICLE 0x5fa87c
static char *ToaDonorName = "Toys\\Toa\\Toa_Materials.Gsc";
// GLOBAL: BIONICLE 0x5fa880
static char *PirakaDonorName = "Toys\\Piraka\\Piraka_Material_%s.Gsc";

/* The Toa body parts' objects, by ToaBodyPartObj slot (PS2: BodyPartList). */
// GLOBAL: BIONICLE 0x5fa620
NAMEID BodyPartList[8] = {
    // STRING: BIONICLE 0x5c9708
    {0, "Body"},
    // STRING: BIONICLE 0x5c96fc
    {1, "Arm_Upper"},
    // STRING: BIONICLE 0x5c96f0
    {2, "Fore_Arm"},
    // STRING: BIONICLE 0x5c96e8
    {3, "Thigh"},
    // STRING: BIONICLE 0x5c96e0
    {4, "Shin"},
    // STRING: BIONICLE 0x5c96d8
    {5, "Hand"},
    // STRING: BIONICLE 0x5c96d0
    {6, "Foot"},
    {-1, NULL}};

/* The body materials' colour names (PS2: BodyMtlColourList). */
// GLOBAL: BIONICLE 0x5f91c0
static NAMEID BodyMtlColourList[14] = {
    // STRING: BIONICLE 0x5c85d4
    {0, "Red"},
    // STRING: BIONICLE 0x5c85cc
    {1, "Blue"},
    // STRING: BIONICLE 0x5c85c4
    {2, "Green"},
    // STRING: BIONICLE 0x5c85bc
    {3, "White"},
    // STRING: BIONICLE 0x5c85b4
    {4, "Brown"},
    // STRING: BIONICLE 0x5c85ac
    {5, "Black"},
    {6, "Red"},
    {7, "Blue"},
    {8, "Green"},
    {9, "White"},
    {10, "Brown"},
    {11, "Black"},
    // STRING: BIONICLE 0x5c85a4
    {12, "Vezon"},
    {-1, NULL}};

typedef void CREATEVARIANTS3(NUMTL *forced, unsigned int *shaders, int n);
#define CreateVariants3 ((CREATEVARIANTS3 *)NuMtlCreateVariants)

// FUNCTION: BIONICLE 0x425400
void ToyResidentManager::LoadFixToaMaterialScene(VARIPTR *Buffer, VARIPTR End) {
    NUHSPECIAL Special;
    unsigned int shaders[4];
    int i;
    int NumMtls;
    NUMTL *Mtl;
    NAMEID *Obj;

    GoldGeneralMtl = numtl_defaultmtl3d;
    if (ToaScene == NULL) {
        ToaScene = NuGScnRead(Buffer, End, ToaDonorName);
    }
    if (ToaScene != NULL) {
        // STRING: BIONICLE 0x5c9858
        if (NuSpecialFind(ToaScene, &Special, "gold_face", 0) != 0) {
            NumMtls = NuSpecialNumMtls(&Special);
            for (i = 0; i < NumMtls; i++) {
                Mtl = NuSpecialGetMtl(&Special, i);
                if (Mtl->fxid != 0x81 && Mtl->fxid != 0x83) {
                    GoldGeneralMtl = Mtl;
                    GoldMtl[0] = Mtl;
                    break;
                }
            }
            shaders[0] = GoldMtl[0]->shader_flags | 0x28000;
            shaders[1] = shaders[0] | 0x20;
            shaders[2] = (GoldGeneralMtl->shader_flags & 0xffffcfff) | 0x28820;
            CreateVariants3(GoldMtl[0], shaders, 2);
            CreateVariants3(GoldGeneralMtl, &shaders[2], 1);
        }
        // STRING: BIONICLE 0x5c9850
        if (NuSpecialFind(ToaScene, &Special, "Gold", 0) != 0) {
            NumMtls = NuSpecialNumMtls(&Special);
            for (i = 0; i < NumMtls; i++) {
                Mtl = NuSpecialGetMtl(&Special, i);
                if (Mtl->fxid != 0x81 && Mtl->fxid != 0x83) {
                    GoldMtl[0] = Mtl;
                    break;
                }
            }
            shaders[0] = GoldMtl[0]->shader_flags | 0x28000;
            shaders[1] = (shaders[0] & 0xffffffdf) | 0x400000;
            CreateVariants3(GoldMtl[0], shaders, 2);
        }
        for (i = 0; i <= 5; i++) {
            if (NuSpecialFind(ToaScene, &Special, ConvertIdToName(BodyMtlColourList, i), 0) != 0) {
                BodyMtl[i] = NuSpecialGetMtl(&Special, 0);
                BodyMtl[i]->sort_pri = 0xd2;
                BodyMtl[i]->attrib.alpha = 1;
                shaders[0] = BodyMtl[i]->shader_flags | 0x28000;
                shaders[1] = (shaders[0] & 0xffffffdf) | 0x400000;
                CreateVariants3(BodyMtl[i], shaders, 2);
            }
        }
        for (Obj = BodyPartList; Obj->Name != NULL; Obj++) {
            NuSpecialFind(ToaScene, &ToaBodyPartObj[Obj->Id], Obj->Name, 0);
        }
    }
}

// FUNCTION: BIONICLE 0x425670
void ToyResidentManager::LoadFixPirakaGoldMaterialScene(VARIPTR *Buffer, VARIPTR End) {
    NUHSPECIAL Special;
    char Name[128];
    unsigned int shaders[4];
    NUMTL *Mtl;

    if (PirakaGoldScene == NULL) {
        sprintf(Name, PirakaDonorName, "Gold");
        PirakaGoldScene = NuGScnRead(Buffer, End, Name);
    }
    if (PirakaGoldScene != NULL) {
        if (NuSpecialFind(PirakaGoldScene, &Special, "Gold", 0) != 0) {
            Mtl = NuSpecialGetMtl(&Special, 0);
            GoldMtl[1] = Mtl;
            shaders[0] = Mtl->shader_flags | 0x28020;
            shaders[1] = (Mtl->shader_flags & 0xffffffdf) | 0x428000;
            shaders[2] = (Mtl->shader_flags & 0xffffffdf) | 0x28000;
            shaders[3] = Mtl->shader_flags;
            CreateVariants3(Mtl, shaders, 4);
        }
    }
}

// FUNCTION: BIONICLE 0x425770
void ToyResidentManager::LoadFixPirakaMaterialScene(VARIPTR *Buffer, VARIPTR End) {
    NUHSPECIAL Special;
    char Name[128];
    unsigned int shaders[5];

    if (PirakaScene == NULL) {
        if (RequestPirakaCharacterIndx != 13) {
            sprintf(Name, PirakaDonorName, ConvertIdToName(BodyMtlColourList, RequestPirakaCharacterIndx));
            PirakaScene = NuGScnRead(Buffer, End, Name);
        }
        if (PirakaScene == NULL) {
            return;
        }
    }
    if (NuSpecialFind(PirakaScene, &Special, ConvertIdToName(BodyMtlColourList, RequestPirakaCharacterIndx), 0) != 0) {
        BodyMtl[RequestPirakaCharacterIndx] = NuSpecialGetMtl(&Special, 0);
        BodyMtl[RequestPirakaCharacterIndx]->sort_pri = 0xd2;
        BodyMtl[RequestPirakaCharacterIndx]->attrib.alpha = 1;
        shaders[0] = BodyMtl[RequestPirakaCharacterIndx]->shader_flags | 0x28000;
        shaders[1] = (shaders[0] & 0xffffffdf) | 0x400000;
        shaders[2] = shaders[0] & 0xffffffdf;
        shaders[3] = (BodyMtl[RequestPirakaCharacterIndx]->shader_flags & 0xfffd7fff) | 0x20;
        shaders[4] = BodyMtl[RequestPirakaCharacterIndx]->shader_flags | 0x428020;
        CreateVariants3(BodyMtl[RequestPirakaCharacterIndx], shaders, 5);
    }
}

// FUNCTION: BIONICLE 0x429420
void ToyResidentManager::toyMoveRun() {
    int Anim;

    Anim = -1;
    if (Game.GenFlags[0x63] != 0) {
        switch (Anim_State) {
        case 1:
            if (DAT_00652cbc->CurrentCharacterSlot > 2) {
                TheDownloadManager->Toy.SetBodyAnim(7, 0);
                return;
            }
            TheDownloadManager->Toy.SetBodyAnim(0, 0);
            return;
        case 2:
            TheDownloadManager->Toy.SetBodyAnim(8, 0);
            return;
        case 6:
            TheDownloadManager->Toy.SetBodyAnim(0x4a, 0);
            return;
        case 7:
            TheDownloadManager->Toy.SetBodyAnim(0x51, 0);
            return;
        case 4:
            TheDownloadManager->Toy.SetBodyAnim(0x3c, 0);
            return;
        case 5:
            TheDownloadManager->Toy.SetBodyAnim(0x43, 0);
            return;
        }
    } else {
        switch (Anim_State) {
        case 1:
            Anim = 0;
            break;
        case 2:
            Anim = 8;
            break;
        case 6:
            Anim = 0x4a;
            break;
        case 7:
            Anim = 0x51;
            break;
        case 4:
            Anim = 0x3c;
            break;
        case 5:
            Anim = 0x43;
            break;
        }
        RemapAnim(&Anim);
        TheDownloadManager->Toy.SetBodyAnim(Anim, 0);
    }
}

// FUNCTION: BIONICLE 0x426820
void ToyResidentManager::toyAnmBeginIdle() {
    if (DAT_00652cbc->IsConstracting == 0) {
        Anim_State = 0;
    }
}

// FUNCTION: BIONICLE 0x426840
void ToyResidentManager::toyAnmBeginRun(int type) {
    if (DAT_00652cbc->IsConstracting == 0) {
        switch (type) {
        case 3:
            Anim_State = 1;
            break;
        case 5:
            Anim_State = 6;
            break;
        case 6:
            Anim_State = 7;
            break;
        case 4:
            Anim_State = 2;
            break;
        case 1:
            Anim_State = 4;
            break;
        case 2:
            Anim_State = 5;
            break;
        }
        IdleTimer = 30.0f;
        Parent->Face.LaserLookOff = 0;
        Parent->Toy.WeaponAimOff = 0;
    }
}

// FUNCTION: BIONICLE 0x4268e0
void ToyResidentManager::toyAnmBeginClimb(int state) {
    switch (state) {
    case 0:
        Anim_State = 0xc;
        break;
    case 1:
        Anim_State = 8;
        break;
    case 2:
        Anim_State = 9;
        break;
    case 3:
        Anim_State = 0xb;
        break;
    case 4:
        Anim_State = 10;
        break;
    }
    IdleTimer = 30.0f;
    Parent->Face.LaserLookOff = 0;
    Parent->Toy.WeaponAimOff = 0;
}

// FUNCTION: BIONICLE 0x426960
void ToyResidentManager::toyAnmBeginJump() {
    int Body;

    if (Anim_State != 0x19 && Anim_State != 0x16 && DAT_00652cbc->TerrEdgeFlag != 0) {
        Anim_State = 0x16;
        IdleTimer = 30.0f;
        if (DAT_00652cbc == NULL || DAT_00652cbc->CurrentCharacterSlot < 6) {
            Body = 0;
        } else {
            Body = 1;
        }
        BodyCharInst[Body]->cur_state.realtime = 0.0f;
        if (DAT_00652cbc == NULL || DAT_00652cbc->CurrentCharacterSlot < 6) {
            Body = 0;
        } else {
            Body = 1;
        }
        BodyCharInst[Body]->cur_state.cycle_time = 0.0f;
        Parent->Face.LaserLookOff = 1;
        Parent->Toy.WeaponAimOff = 1;
        if (DAT_00652cbc != NULL) {
            DAT_00652cbc->JumpTargetId = DAT_00652cbc->AbilityTargetId;
        }
    }
}

// FUNCTION: BIONICLE 0x426ac0
void ToyResidentManager::toyAnmBeginVortexJump() {
    Anim_State = 0x1a;
    IdleTimer = 30.0f;
    Parent->Face.LaserLookOff = 1;
    Parent->Toy.WeaponAimOff = 1;
    PlaySfxById(JumpSfxId[0], (NUVEC *)&DAT_00652cbc->GetPos());
}

// FUNCTION: BIONICLE 0x426b10
void ToyResidentManager::toyAnmBeginConstract(bh_intptr_t type) {
    int slot;
    int idx;
    int correct_vfx;
    CHARDEF *cd;

    DAT_00652cbc->IsConstracting = 1;
    DAT_00652cbc->BlockFireTimer = 0.25f;
    switch (type) {
    case 0:
        Anim_State = 0x21;
        break;
    case 3:
        Anim_State = 0x22;
        break;
    case 5:
        Anim_State = 0x26;
        break;
    case 6:
        Anim_State = 0x27;
        break;
    case 4:
        Anim_State = 0x23;
        break;
    case 1:
        Anim_State = 0x24;
        break;
    case 2:
        Anim_State = 0x25;
        break;
    }
    if (DAT_00652cbc == NULL || (slot = DAT_00652cbc->CurrentCharacterSlot) < 6) {
        slot = DAT_00652cbc->CurrentCharacterSlot;
        idx = slot;
    } else {
        idx = PirakaCharacterIndx;
    }
    if (idx >= 6) {
        idx = 6;
    }
    correct_vfx = HandVFX[idx];
    if (CurrentHandVFX != correct_vfx) {
        cd = BodyCharInst[slot >= 6]->cd;
        if (cd) {
            CHARITERATOR iterator;
            memset(&iterator, 0, sizeof(iterator));
            while (charbaseIteratePOIData(cd, charvfxPoiCB, &iterator, (void **)&type) != 0) {
                ((CHARVFXPOI *)type)->id = correct_vfx;
            }
        }
        CurrentHandVFX = correct_vfx;
    }
    Parent->Toy.WeaponAimOff = 1;
}

// FUNCTION: BIONICLE 0x426c80
void ToyResidentManager::toyAnmBeginHero() {
    Anim_State = 0x28;
    Parent->Toy.WeaponAimOff = 1;
}

/* The spine's joints in the PC's order (PS2: SpineJointConversion). */
// GLOBAL: BIONICLE 0x5fa528
int SpineJointConversion[20] = {5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 0, 1, 2, 3, 4};

/* The spine's joints by id (PS2: SpineTwinningList). */
// GLOBAL: BIONICLE 0x5fa578
NAMEID SpineTwinningList[21] = {
    // STRING: BIONICLE 0x5c97d0
    {0, "Tail1"},
    // STRING: BIONICLE 0x5c97c8
    {1, "Tail2"},
    // STRING: BIONICLE 0x5c97c0
    {2, "Tail3"},
    // STRING: BIONICLE 0x5c97b8
    {3, "Tail4"},
    // STRING: BIONICLE 0x5c97b0
    {4, "Tail5"},
    // STRING: BIONICLE 0x5c97a8
    {5, "Spine1"},
    // STRING: BIONICLE 0x5c97a0
    {6, "Spine2"},
    // STRING: BIONICLE 0x5c9798
    {7, "Spine3"},
    // STRING: BIONICLE 0x5c9790
    {8, "Spine4"},
    // STRING: BIONICLE 0x5c9788
    {9, "Spine5"},
    // STRING: BIONICLE 0x5c977c
    {10, "R_Spine1"},
    // STRING: BIONICLE 0x5c9770
    {11, "R_Spine2"},
    // STRING: BIONICLE 0x5c9764
    {12, "R_Spine3"},
    // STRING: BIONICLE 0x5c9758
    {13, "R_Spine4"},
    // STRING: BIONICLE 0x5c974c
    {14, "R_Spine5"},
    // STRING: BIONICLE 0x5c9740
    {15, "L_Spine1"},
    // STRING: BIONICLE 0x5c9734
    {16, "L_Spine2"},
    // STRING: BIONICLE 0x5c9728
    {17, "L_Spine3"},
    // STRING: BIONICLE 0x5c971c
    {18, "L_Spine4"},
    // STRING: BIONICLE 0x5c9710
    {19, "L_Spine5"},
    {-1, NULL}};

/* Which of BodyPartList's parts each of the 13 unique body parts hangs on (PS2: BodyPartRemapTable). */
// GLOBAL: BIONICLE 0x5fa660
int BodyPartRemapTable[13] = {0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6};

/* The 13 unique body parts' names (PS2: UniqueBodyPartList). */
// GLOBAL: BIONICLE 0x5fa698
NAMEID UniqueBodyPartList[14] = {
    {0, "Body"},
    // STRING: BIONICLE 0x5c96c0
    {1, "LeftUpperArm"},
    // STRING: BIONICLE 0x5c96b0
    {2, "RightUpperArm"},
    // STRING: BIONICLE 0x5c96a0
    {3, "LeftLowerArm"},
    // STRING: BIONICLE 0x5c9690
    {4, "RightLowerArm"},
    // STRING: BIONICLE 0x5c9680
    {5, "LeftUpperLeg"},
    // STRING: BIONICLE 0x5c9670
    {6, "RightUpperLeg"},
    // STRING: BIONICLE 0x5c9660
    {7, "LeftLowerLeg"},
    // STRING: BIONICLE 0x5c9650
    {8, "RightLowerLeg"},
    // STRING: BIONICLE 0x5c9644
    {9, "LeftHand"},
    // STRING: BIONICLE 0x5c9638
    {10, "RightHand"},
    // STRING: BIONICLE 0x5c962c
    {11, "LeftFoot"},
    // STRING: BIONICLE 0x5c9620
    {12, "RightFoot"},
    {-1, NULL}};

// FUNCTION: BIONICLE 0x424520
void FaceResidentManager::PoiFaceSpineLinkCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi) {
    TheDownloadManager->Face.SpineLinkMtx = *(VuMtx *)lmtx;
}

// FUNCTION: BIONICLE 0x425ba0
void PoiToyHeadCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi) {
    TheDownloadManager->Toy.HeadPositionMtx[0] = *(VuMtx *)lmtx;
}

// FUNCTION: BIONICLE 0x425bc0
void xPoiToyBodyBit(NUFPAR *Fp, CHARANIMPOIINFO *PoiInfo) {
    NuFParGetWord(Fp);
    PoiInfo->data = (void *)(bh_intptr_t)ConvertNameToId(UniqueBodyPartList, Fp->wbuff);
}

// FUNCTION: BIONICLE 0x425c60
void DownloadManager::ToyFootstepPoiCB(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi) {
    NUMTX WorldPos;
    int soundEffect;
    int terrType;
    KdTerrain *scene;

    NuMtxMul(&WorldPos, lmtx, (NUMTX *)&DAT_00652cbc->TerrMtx());
    terrType = DAT_00652cbc->TerrainType;
    scene = SceneMgr->GetTerrain();
    if (scene != NULL) {
        scene->GetFilterMask();
    }
    switch (terrType) {
    case 1:
        soundEffect = DAT_00652cbc->cdata->SfxIdFootSteps[1];
        break;
    case 2:
        soundEffect = DAT_00652cbc->cdata->SfxIdFootSteps[2];
        break;
    case 6:
        soundEffect = DAT_00652cbc->cdata->SfxIdFootSteps[6];
        break;
    case 4:
        soundEffect = DAT_00652cbc->cdata->SfxIdFootSteps[4];
        break;
    case 5:
        soundEffect = DAT_00652cbc->cdata->SfxIdFootSteps[5];
        break;
    default:
        soundEffect = DAT_00652cbc->cdata->SfxIdFootSteps[4];
        break;
    }
    if (Game.GenFlags[0x2c] != 0) {
        PlaySfxByIdAndSetVolume(soundEffect, (NUVEC *)&WorldPos._30, 0.5f);
    } else if (soundEffect >= 0) {
        PlaySfxById(soundEffect, (NUVEC *)&WorldPos._30);
    }
}

// FUNCTION: BIONICLE 0x425d70
void ToyResidentManager::xPoiToySpineLink(NUFPAR *Fp, CHARANIMPOIINFO *PoiInfo) {
    NuFParGetWord(Fp);
    PoiInfo->data = (void *)(bh_intptr_t)ConvertNameToId(SpineTwinningList, Fp->wbuff);
}

// FUNCTION: BIONICLE 0x425bf0
void PoiToyBodyBitCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi) {
    ToyResidentManager *Toy;
    int Id;

    Toy = &TheDownloadManager->Toy;
    Id = (int)(bh_intptr_t)poi->data;
    Toy->BodyPartMtxValid[Id] = 1;
    Toy->BodyPartMtx[Id] = *(VuMtx *)lmtx;
}

// FUNCTION: BIONICLE 0x425c30
void PoiToyWeaponCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi) {
    if (TheDownloadManager->Toy.BodyCharInst[0] != NULL) {
        TheDownloadManager->Toy.WeaponPositionMtx[0] = *(VuMtx *)lmtx;
    }
}

/* The idle variant chosen last (PS2: chosenAltIdle). */
// GLOBAL: BIONICLE 0x5fa8f8
static int chosenAltIdle = -1;

extern char *DAT_0063a2cc;

// FUNCTION: BIONICLE 0x42ac40
void ToyResidentManager::toyMoveIdle() {
    int Anim;
    int PirakaAnimIdle;
    int Sfx;
    int Body;
    int slot;
    int chosen;

    PirakaAnimIdle = 0;
    if (Game.GenFlags[0x63] != 0) {
        if (IdleTimer > 0.0f) {
            chosenAltIdle = -1;
            IdleTimer = IdleTimer - FRAMETIME;
        }
        chosen = chosenAltIdle;
        if (IdleTimer <= 0.0f) {
            if (chosen == -1) {
                chosen = NuRandInt() & 3;
                chosenAltIdle = chosen;
            }
            switch (chosen) {
            case 0:
                // STRING: BIONICLE 0x5c9964
                Sfx = GetSfxId("screen_tap_idle");
                PlaySfxById(Sfx, (NUVEC *)&DAT_00652cbc->GetPos());
                SetBodyAnim(0x1f, 0);
                break;
            case 1:
                // STRING: BIONICLE 0x5c9950
                Sfx = GetSfxId("football_idle_01");
                PlaySfxById(Sfx, (NUVEC *)&DAT_00652cbc->GetPos());
                SetBodyAnim(0x26, 0);
                break;
            case 2:
                // STRING: BIONICLE 0x5c828c
                Sfx = GetSfxId("idle_asleep");
                PlaySfxById(Sfx, (NUVEC *)&DAT_00652cbc->GetPos());
                SetBodyAnim(0x2d, 0);
                break;
            case 3:
                // STRING: BIONICLE 0x5c9944
                Sfx = GetSfxId("scratching");
                PlaySfxById(Sfx, (NUVEC *)&DAT_00652cbc->GetPos());
                SetBodyAnim(0x34, 0);
                break;
            }
            Parent->Face.LaserLookOff = 1;
            Parent->Toy.WeaponAimOff = 1;
            if (DAT_00652cbc == NULL || DAT_00652cbc->CurrentCharacterSlot < 6) {
                Body = 0;
            } else {
                Body = 1;
            }
            if (BodyCharInst[Body]->cur_state.cycle_time == 1.0f) {
                IdleTimer = 30.0f;
                Parent->Face.LaserLookOff = 0;
                Parent->Toy.WeaponAimOff = 0;
            }
        } else {
            Parent->Face.LaserLookOff = 0;
            Parent->Toy.WeaponAimOff = 0;
            if (DAT_00652cbc->ScopeOn != 0) {
                SetBodyAnim(0x3b, 0);
            } else {
                SetBodyAnim(0x11, 0);
            }
        }
        return;
    }
    Anim = -1;
    if (IdleTimer > 0.0f) {
        IdleLoadTimer = 0.0f;
        chosenAltIdle = -1;
        IdleTimer = IdleTimer - FRAMETIME;
    }
    chosen = chosenAltIdle;
    if (IdleTimer <= 0.0f) {
        if (chosen == -1) {
            PirakaIdleTimer = 0.0f;
            chosen = NuRandInt() & 3;
            chosenAltIdle = chosen;
            TheDownloadManager->Character.AllDone = 0;
        }
        if (DAT_00652cbc == NULL || DAT_00652cbc->CurrentCharacterSlot < 6) {
            slot = DAT_00652cbc->CurrentCharacterSlot;
        } else {
            slot = PirakaCharacterIndx;
        }
        if (slot < 6) {
            switch (chosen) {
            case 0:
                Sfx = GetSfxId("screen_tap_idle");
                Anim = 0x1f;
                break;
            case 1:
                Sfx = GetSfxId("football_idle_01");
                Anim = 0x26;
                break;
            case 2:
                Sfx = GetSfxId("idle_asleep");
                PlaySfxById(Sfx, (NUVEC *)&DAT_00652cbc->GetPos());
                Anim = 0x2d;
                break;
            case 3:
                // STRING: BIONICLE 0x5c81f0
                Sfx = GetSfxId("idle_scratching");
                PlaySfxById(Sfx, (NUVEC *)&DAT_00652cbc->GetPos());
                Anim = 0x34;
                break;
            default:
                Sfx = PirakaAnimIdle;
                break;
            }
        } else if (((Camera *)DAT_0063a2cc)->IsColliding == 0) {
            // STRING: BIONICLE 0x5c9930
            Sfx = GetSfxId("screen_grab_idle_01");
            Anim = 0x1f;
            PirakaAnimIdle = 1;
        } else {
            IdleTimer = 30.0f;
            Sfx = PirakaAnimIdle;
        }
        RemapAnim(&Anim);
        if (DAT_00652cbc == NULL || DAT_00652cbc->CurrentCharacterSlot < 6) {
            Body = 0;
        } else {
            Body = 1;
        }
        if (TheDownloadManager->Character.AllDone == 0) {
            TheDownloadManager->BGPostRequest(0, 7, TheDownloadManager->Toy.BodyCurrentAttrib[Body]->Anim[Anim], Body);
            Anim = 0x11;
            RemapAnim(&Anim);
            SetBodyAnim(Anim, 0);
            return;
        }
        Parent->Face.LaserLookOff = 1;
        Parent->Toy.WeaponAimOff = 1;
        if (Sfx >= 0) {
            SetSfxBit_On(Sfx);
        }
        if (IdleLoadTimer > 0.0f) {
            IdleLoadTimer = IdleLoadTimer - FRAMETIME;
            Anim = 0x11;
            RemapAnim(&Anim);
            SetBodyAnim(Anim, 0);
            return;
        }
        if (Sfx >= 0 && IdleLoadTimer <= 0.0) {
            PlaySfxById(Sfx, (NUVEC *)&DAT_00652cbc->GetPos());
        }
        if (BodyCharInst[Body]->cur_state.cycle_time == 1.0f) {
            IdleTimer = 30.0f;
            Parent->Face.LaserLookOff = 0;
            Parent->Toy.WeaponAimOff = 0;
        }
    } else {
        Parent->Face.LaserLookOff = 0;
        Parent->Toy.WeaponAimOff = 0;
        if (DAT_00652cbc->ScopeOn != 0) {
            Anim = 0x3b;
            RemapAnim(&Anim);
        } else if ((DAT_00652cbc->Flags2 & 0x8000000) != 0) {
            Anim = 0x8e;
            RemapAnim(&Anim);
        } else if (DAT_00652cbc->StrafeOn == 0) {
            Anim = 0x11;
            RemapAnim(&Anim);
        } else {
            Anim = ((DAT_00652cbc->CurrentCharacterSlot == 6) - 1 & 7) + 0x11;
            RemapAnim(&Anim);
        }
    }
    SetBodyAnim(Anim, 0);
    if (PirakaAnimIdle != 0) {
        IdleCamActive = 1;
        if (PirakaIdleTimer > 0.4f && PirakaIdleTimer < 1.0f) {
            IdleCamActive = 2;
        } else if (PirakaIdleTimer >= 1.0f && PirakaIdleTimer < 8.5f) {
            IdleCamActive = 3;
        } else if (PirakaIdleTimer >= 8.5f) {
            IdleCamActive = 4;
        } else {
            NuMtxCopy((NUMTX *)&IdleCamMtx, (NUMTX *)&DAT_00652cbc->CameraMtx);
        }
        PirakaIdleTimer = FRAMETIME + PirakaIdleTimer;
    }
}

/* The debug draw calls (empty on PC, folded into 0x5af030). */
#define DrawDebugSphere2 ((void (*)(VuMtx *, float, int, int, int, float))NuEmptyFolded)
#define DrawDebugSphere3 ((void (*)(VuVec *, float, int, int, int, float))NuEmptyFolded)
#define DrawDebugLine ((void (*)(VuVec *, VuVec *, int, int, int, float))NuEmptyFolded)

/* The spine's link table: the joints of each chain (PS2: SpineLinks; a negative last entry
 * locks that end), their colours and how many are active. */
// GLOBAL: BIONICLE 0x5fa71c
static int SpineCols[6] = {0x00ff0000, 0x0000ff00, 0x000000ff, 0x00ffffff, 0x0000ff00, 0x000000ff};
// GLOBAL: BIONICLE 0x5fa750
static int SpineLinks[6][10] = {
    {5, 5, 6, 7, 8, 9, 0, 0, 0, 0},
    {6, 6, 10, 11, 12, 13, -14, 0, 0, 0},
    {6, 6, 15, 16, 17, 18, -19, 0, 0, 0},
    {5, 0, -1, -2, -3, -4, 0, 0, 0, 0},
    {6, 14, 13, 12, 11, 10, -6, 0, 0, 0},
    {6, 19, 18, 17, 16, 15, -6, 0, 0, 0}};
// GLOBAL: BIONICLE 0x5fa858
static int NUMSPINESDRAW = 4;
// GLOBAL: BIONICLE 0x5fa868
static int DRAWLINKSMETHOD = 1;

/* A matrix copied float by float (the compiler copies each through a register). */
static __forceinline void CopyMtx16(VuMtx *d, VuMtx *s) {
    d->m[0][0] = s->m[0][0];
    d->m[0][1] = s->m[0][1];
    d->m[0][2] = s->m[0][2];
    d->m[0][3] = s->m[0][3];
    d->m[1][0] = s->m[1][0];
    d->m[1][1] = s->m[1][1];
    d->m[1][2] = s->m[1][2];
    d->m[1][3] = s->m[1][3];
    d->m[2][0] = s->m[2][0];
    d->m[2][1] = s->m[2][1];
    d->m[2][2] = s->m[2][2];
    d->m[2][3] = s->m[2][3];
    d->m[3][0] = s->m[3][0];
    d->m[3][1] = s->m[3][1];
    d->m[3][2] = s->m[3][2];
    d->m[3][3] = s->m[3][3];
}

// FUNCTION: BIONICLE 0x424b30
void SpineResidentManager::DrawLinks() {
    int NumLinks;
    VuMtx Mtx[20];
    VuMtx OrigMtx[20];
    int *Links;
    int i;
    int j;

    for (i = 0; i < 20; i++) {
        MtxMul(&OrigMtx[i], &Parent->Toy.SpineJointsMtx[i], &Parent->Toy.DrawMtx);
        CopyMtx16(&Mtx[i], &Parent->Toy.SpineJointsMtx[i]);
        MtxMul(&Mtx[i], &JointOffsetMtx[i], &Parent->Toy.SpineJointsMtx[i]);
        Mtx[i].m[3][2] = Parent->Toy.SpineJointsMtx[i].m[3][2] + JointOffsetMtx[i].m[3][2];
        Mtx[i].m[3][0] = JointOffsetMtx[i].m[3][0] + Parent->Toy.SpineJointsMtx[i].m[3][0];
        Mtx[i].m[3][1] = JointOffsetMtx[i].m[3][1] + Parent->Toy.SpineJointsMtx[i].m[3][1];
        MtxMul(&Mtx[i], &Mtx[i], &Parent->Toy.DrawMtx);
    }
    if (DRAWLINKSMETHOD == 0) {
        for (i = 0; i < 20; i++) {
            DrawDebugSphere2(&Mtx[i], 0.3f, 0xff, 1, 2, 2500.0f);
        }
    }
    if (DRAWLINKSMETHOD == 1) {
        for (i = 0; i < NUMSPINESDRAW; i++) {
            Links = &SpineLinks[i][1];
            NumLinks = Links[-1];
            for (j = 1; NumLinks > j; j++) {
                DrawDebugLine((VuVec *)&OrigMtx[Links[j]].m[3][0], (VuVec *)&OrigMtx[abs(Links[j - 1])].m[3][0], 0xff, 1, 2, 2500.0f);
            }
            j = 1;
            while (j < NumLinks) {
                DrawDebugLine((VuVec *)&Mtx[Links[j]].m[3][0], (VuVec *)&Mtx[abs(Links[j - 1])].m[3][0], SpineCols[i], 1, 2, 2500.0f);
                j++;
            }
        }
    }
}

/* VuVec::Magnitude, inlined (SSE inline assembly on PC). */
static __inline float VuVecMag(VuVec *v) {
#ifdef __clang__
    return bh_vu_magnitude(v); /* the asm below in C (VuVec.h) */
#else
    float result;

    __asm {
        mov eax, v
        movaps xmm0, [eax]
        mulps xmm0, xmm0
        movaps xmm1, xmm0
        shufps xmm1, xmm1, 0x55
        addss xmm0, xmm1
        movhlps xmm1, xmm0
        addss xmm0, xmm1
        sqrtss xmm0, xmm0
        movss result, xmm0
    }
    return result;
#endif
}

/* The face's look-at state (PS2: statics of download.cpp; zero-initialised ones are bss on
 * the PC). */
// GLOBAL: BIONICLE 0x64ce88
static float hadTargetTimer;
// GLOBAL: BIONICLE 0x64ce8c
static float HadTargetScale;
// GLOBAL: BIONICLE 0x64ce90
static short HACKANGLOOKY;
// GLOBAL: BIONICLE 0x64ce94
static short HACKANGLOOKX;
// GLOBAL: BIONICLE 0x64ce98
static short ActHackAngLookY;
// GLOBAL: BIONICLE 0x64ce9c
static float alpha;
// GLOBAL: BIONICLE 0x5fa710
static float eyeOffsetX = 0.1f;
// GLOBAL: BIONICLE 0x5fa714
static float eyeOffsetY = 0.3f;
// GLOBAL: BIONICLE 0x5fa718
static float eyeOffsetZ = 0.2f;
// GLOBAL: BIONICLE 0x64cebc
static int DRAWSPINEANYWAY;

// FUNCTION: BIONICLE 0x4246a0
void FaceResidentManager::LookAt(VuMtx *target) {
    VuVec LookVec;
    NUVEC lookRay;
    VuMtx Mtx;
    VuVec *dtp;

    LookVec = *(VuVec *)&v000;
    facePos = *(VuVec *)&DrawMtx.m[3][0];
    NewSeekHalfLife(&ActHackAngLookY, HACKANGLOOKY, CALCPOW_0_3f);
    if (LaserLookOff == 0 || HACKANGLOOKY != 0) {
        if (target == NULL || HACKANGLOOKY != 0) {
            Mtx = DAT_00652cbc->TerrMtx();
            if (HACKANGLOOKY != 0) {
                NuMtxPreRotateY((NUMTX *)&Mtx, ActHackAngLookY);
            } else {
                NuMtxPreRotateY((NUMTX *)&Mtx, 0);
            }
            if (HACKANGLOOKX != 0) {
                NuMtxPreRotateX((NUMTX *)&Mtx, HACKANGLOOKX);
            } else {
                NuMtxPreRotateX((NUMTX *)&Mtx, Parent->Toy.LookAngX);
            }
            VuVecAddScale(&targetPos, (VuVec *)&DrawMtx.m[3][0], (VuVec *)&Mtx.m[2][0], 5.0f);
            NewSeekHalfLife(&deltaTargetPos, &targetPos, CALCPOW_0_05f);
        } else {
            VuVec tmp2;
            tmp2 = *(VuVec *)&target->m[3][0];
            targetPos = tmp2;
            NewSeekHalfLife(&deltaTargetPos, &targetPos, CALCPOW_0_05f);
            crossPos = deltaTargetPos;
            hadTargetTimer = 1.0f;
            NewSeekHalfLife(&HadTargetScale, 1.0f, CALCPOW_0_2f);
        }
    } else {
        lookRay.x = v000.x;
        lookRay.y = v000.y;
        lookRay.z = v000.z;
        VuVec tmp;
        VuVec *tp = &targetPos;
        tmp = *(VuVec *)&DrawMtx.m[3][0];
        *tp = tmp;
        NuVecScale(&lookRay, (NUVEC *)&DrawMtx.m[2][0], 10.0f);
        tp->x = tp->x - lookRay.x;
        tp->y = tp->y - lookRay.y;
        tp->z = tp->z - lookRay.z;
        NewSeekHalfLife(&deltaTargetPos, tp, CALCPOW_0_05f);
        crossPos = deltaTargetPos;
        hadTargetTimer = 1.0f;
        NewSeekHalfLife(&HadTargetScale, 1.0f, CALCPOW_0_0f);
    }
    dtp = &deltaTargetPos;
    LookVec.x = dtp->x - facePos.x;
    LookVec.y = dtp->y - facePos.y;
    LookVec.z = dtp->z - facePos.z;
    VuVec *r2 = (VuVec *)&DrawMtx.m[2][0];
    NuVecNorm((NUVEC *)r2, (NUVEC *)&LookVec);
    r2->w = 1.0f;
    VuVec *r0 = (VuVec *)&DrawMtx.m[0][0];
    NuVecCross((NUVEC *)r0, (NUVEC *)&DAT_00652cbc->TerrMtx().m[1][0], (NUVEC *)r2);
    NuVecNorm((NUVEC *)r0, (NUVEC *)r0);
    r0->w = 1.0f;
    NuVecCross((NUVEC *)&DrawMtx.m[1][0], (NUVEC *)r2, (NUVEC *)r0);
    NuMtxPreRotateY180((NUMTX *)&DrawMtx);
    DrawMtx.m[0][3] = 0.0f;
    DrawMtx.m[1][3] = 0.0f;
    DrawMtx.m[2][3] = 0.0f;
    DrawMtx.m[3][3] = 1.0f;
}

extern "C" int NuSpecialExistsFn(NUHSPECIAL *sph);

static __forceinline void SetTransInl(VuMtx *m, VuVec &v) {
    m->m[3][0] = v.x;
    m->m[3][1] = v.y;
    m->m[3][2] = v.z;
    m->m[3][3] = v.w;
}

// FUNCTION: BIONICLE 0x427c60
void FaceResidentManager::DrawLaser() {
    VuVec eye1;
    VuVec eye2;
    VuMtx eye1Draw;
    VuMtx eye2Draw;
    float targetAlpha;
    float fMag;
    VuMtx *e1;
    VuMtx *e2;

    if (LaserLookOff != 0 || DAT_00652cbc->UseTargetId == 0) {
        targetAlpha = 0.0f;
    } else {
        targetAlpha = 1.0f;
    }
    NewSeekHalfLife(&alpha, targetAlpha, CALCPOW_0_25f);
    if (targetAlpha == 0.0f && alpha <= 0.01f) {
        alpha = 0.0f;
    }
    eye1.w = facePos.w;
    eye2.w = facePos.w;
    eye1.x = eyeOffsetX;
    eye1.y = eyeOffsetY;
    eye1.z = eyeOffsetZ;
    eye2.x = -eyeOffsetX;
    eye2.y = eyeOffsetY;
    eye2.z = eyeOffsetZ;
    VuVec v = SubFwd(deltaTargetPos, facePos);
    fMag = VuVecMag(&v);
    e1 = &eye1Mtx;
    NuMtxCopy((NUMTX *)e1, &numtx_identity);
    e2 = &eye2Mtx;
    NuMtxCopy((NUMTX *)e2, &numtx_identity);
    e1->m[0][0] = 20.0f;
    e1->m[1][1] = 1.0f;
    e1->m[2][2] = fMag;
    e1->m[3][3] = 1.0f;
    e2->m[0][0] = 20.0f;
    e2->m[1][1] = 1.0f;
    e2->m[2][2] = fMag;
    e2->m[3][3] = 1.0f;
    NuMtxRotateZ((NUMTX *)e1, 0x4000);
    NuMtxRotateZ((NUMTX *)e2, 0x4000);
    *(VuVec *)&e1->m[3][0] = eye1;
    e1->m[3][3] = 1.0f;
    *(VuVec *)&e2->m[3][0] = eye2;
    e2->m[3][3] = 1.0f;
    NuMtxMul((NUMTX *)&eye1Draw, (NUMTX *)e1, (NUMTX *)&DrawMtx);
    NuMtxMul((NUMTX *)&eye2Draw, (NUMTX *)e2, (NUMTX *)&DrawMtx);
    NuMtxLookAtZ((NUMTX *)&eye1Draw, (NUVEC *)&deltaTargetPos);
    NuMtxLookAtZ((NUMTX *)&eye2Draw, (NUVEC *)&deltaTargetPos);
    NuMtxPreRotateY180((NUMTX *)&eye1Draw);
    NuMtxPreRotateY180((NUMTX *)&eye2Draw);
    if (NuSpecialExistsFn(&TheEffectsManager->LaserEyeObj) != 0) {
        NuSpecialDrawAtAlpha(&TheEffectsManager->LaserEyeObj, (NUMTX *)&eye1Draw, alpha);
        NuSpecialDrawAtAlpha(&TheEffectsManager->LaserEyeObj, (NUMTX *)&eye2Draw, alpha);
    }
    if (Game.GenFlags[0x2b] != 0) {
        DrawDebugSphere3(&crossPos, 0.2f, 0xff00ffff, 1, 2, 2500.0f);
    }
}

// FUNCTION: BIONICLE 0x428f80
int SpineResidentManager::RenderCharInst(NUMTX *FlashMtl, RTLDATA *RtlLights, int PostRender) {
    CHARINST *Inst;
    VuMtx Mtx;
    short layerlist[1];
    int JIndx;
    int JId;

    Inst = CharInst;
    layerlist[0] = 0;
    if (PostRender == 0 && Game.GenFlags[0x50] != 0) {
        DrawLinks();
    }
    if (Inst != NULL) {
        if (DAT_006517c0 != NULL) {
            DAT_006517c0->SetLights(&RtlLights->cols[0], &RtlLights->dirs[0], &RtlLights->cols[1], &RtlLights->dirs[1], &RtlLights->cols[2], &RtlLights->dirs[2], (NUVEC *)&RtlLights->amb, &RtlLights->specular_dir, RtlLights->specular_intensity);
        }
        Inst->mtx = Parent->Toy.BodyCharInst[1]->mtx;
        if (FlashMtl != NULL) {
            NuSpecialForceMtl((NUMTL *)FlashMtl);
        } else if (DAT_00652cbc != NULL && DAT_00652cbc->GoldMode != 0) {
            NuSpecialForceMtl(Parent->Toy.GoldGeneralMtl);
        }
        NuMtxSetIdentity((NUMTX *)&JointNuMtx[0]);
        ProcessLinks();
        for (JIndx = 0; JIndx < 20; JIndx++) {
            VuMtx *Spine = &Parent->Toy.SpineJointsMtx[JIndx];
            CopyMtx16(&Mtx, Spine);
            MtxMul(&Mtx, &JointOffsetMtx[JIndx], Spine);
            /* The offset's translation row through a pointer of its own: the original adds the rows in
             * order x, y, z with the table's walking pointer on the row's z (0x429109 fld [ebx-8],
             * 0x429120 fld [ebx-4], 0x429144 fadd [ebx]); indexed each time, MSVC puts it on y. */
            float *t = JointOffsetMtx[JIndx].m[3];
            Mtx.m[3][0] = t[0] + Spine->m[3][0];
            Mtx.m[3][1] = t[1] + Spine->m[3][1];
            Mtx.m[3][2] = t[2] + Spine->m[3][2];
            JId = Inst->cd->obj->joint_ixs[JIndx];
            *(VuMtx *)&JointNuMtx[JId] = Mtx;
        }
        if (Game.GenFlags[0x50] == 0 || DRAWSPINEANYWAY != 0) {
            NuHGobjRndrMtxDwa(Inst->cd->obj, &Inst->mtx, 1, layerlist, JointNuMtx, NULL, 0);
        }
        NuSpecialForceMtl(NULL);
        return 1;
    }
    return 0;
}
// FUNCTION: BIONICLE 0x42a1e0
int FaceResidentManager::RenderCharInst(NUMTX *FlashMtl, RTLDATA *RtlLights, int PostRender) {
    CHARINST *Inst;
    int slot;

    if (DAT_00652cbc == NULL) {
        slot = 0;
    } else {
        int idx = DAT_00652cbc->GetCharacterIndxFromSlot(-1);
        slot = idx < 6 ? idx : 6;
    }
    Inst = CharInst[slot];
    if (Inst != NULL) {
        if (DAT_006517c0 != NULL) {
            DAT_006517c0->SetLights(&RtlLights->cols[0], &RtlLights->dirs[0], &RtlLights->cols[1], &RtlLights->dirs[1], &RtlLights->cols[2], &RtlLights->dirs[2], (NUVEC *)&RtlLights->amb, &RtlLights->specular_dir, RtlLights->specular_intensity);
        }
        if (PostRender != 0) {
            Inst->mtx = *(NUMTX *)&BackupDrawMtx;
        } else {
            *(NUVEC *)&BodyScale = NuMtxGetScale(&CharInst[slot]->mtx);
            MtxMul(&DrawMtx, &Parent->Toy.HeadPositionMtx[0], &Parent->Toy.DrawMtx);
            BodyScale.x = VuVecMag((VuVec *)&DrawMtx.m[0][0]);
            BodyScale.y = VuVecMag((VuVec *)&DrawMtx.m[1][0]);
            BodyScale.z = VuVecMag((VuVec *)&DrawMtx.m[2][0]);
            if (DAT_00652cbc->UseTargetId != 0) {
                LookAt(((TargetInfo *)DAT_00652cbc->UseTargetId)->Mtx);
            } else {
                LookAt(NULL);
            }
            NuMtxPreScaleVU0((NUMTX *)&DrawMtx, (NUVEC *)&BodyScale);
            DrawLaser();
            Inst->mtx = *(NUMTX *)&DrawMtx;
        }
        if (FlashMtl != NULL) {
            NuSpecialForceMtl((NUMTL *)FlashMtl);
        } else if (DAT_00652cbc != NULL && DAT_00652cbc->GoldMode != 0) {
            NuSpecialForceMtl(Parent->Toy.GoldGeneralMtl);
        }
        charbaseRenderInst(Inst, NULL, NULL, NULL, 0);
        NuSpecialForceMtl(NULL);
        if (PostRender == 0) {
            MtxMul(&Parent->Spine.HeadLinkMtx, &SpineLinkMtx, &DrawMtx);
            NuMtxCopy((NUMTX *)&BackupDrawMtx, (NUMTX *)&DrawMtx);
        }
        return 1;
    }
    return 0;
}

/* The spine links' tuning (PS2: SpineLinksDelta, SpineLinksInitTween; the zero-initialised
 * InitTween is bss on the PC), the head's angles and VuMtx::SetTrans inline. */
// GLOBAL: BIONICLE 0x5fa734
static float SpineLinksDelta[6] = {2.5f, 2.5f, 2.5f, 2.5f, 2.5f, 2.5f};
// GLOBAL: BIONICLE 0x64cea0
static float SpineLinksInitTween[6];
// GLOBAL: BIONICLE 0x5fa85c
static short HEADANGOFFZ = -6144;
// GLOBAL: BIONICLE 0x5fa860
static short HEADANGMAKEFLATZ = -4258;
// GLOBAL: BIONICLE 0x5fa864
static float FIXUPANGZ = 12144.0f;

#define ROW(mtx_, k_) (*(VuVec *)&(mtx_).m[k_][0])

static __forceinline void SetMtxIdentityInl(VuMtx *d) {
    d->m[0][0] = numtx_identity._00;
    d->m[0][1] = numtx_identity._01;
    d->m[0][2] = numtx_identity._02;
    d->m[0][3] = numtx_identity._03;
    d->m[1][0] = numtx_identity._10;
    d->m[1][1] = numtx_identity._11;
    d->m[1][2] = numtx_identity._12;
    d->m[1][3] = numtx_identity._13;
    d->m[2][0] = numtx_identity._20;
    d->m[2][1] = numtx_identity._21;
    d->m[2][2] = numtx_identity._22;
    d->m[2][3] = numtx_identity._23;
    d->m[3][0] = numtx_identity._30;
    d->m[3][1] = numtx_identity._31;
    d->m[3][2] = numtx_identity._32;
    d->m[3][3] = numtx_identity._33;
}

// FUNCTION: BIONICLE 0x428950
void SpineResidentManager::ProcessLinks() {
    VuMtx HeadControlMtx;
    VuMtx TempMtx;
    VuMtx TempMtx2;
    float AngOffZ;
    float fDot;
    int DestIndx;
    int i;

    for (i = 0; i < 20; i++) {
        SetMtxIdentityInl(&JointOffsetMtx[i]);
    }
    AngOffZ = (float)HEADANGOFFZ;
    CopyMtx16(&HeadControlMtx, &HeadLinkMtx);
    NuMtxPreRotateZ((NUMTX *)&HeadControlMtx, HEADANGMAKEFLATZ);
    fDot = ROW(HeadControlMtx, 0).Dot(ROW(Parent->Toy.DrawMtx, 1));
    if (fDot > 0.0f) {
        AngOffZ = fDot * FIXUPANGZ + AngOffZ;
    }
    CopyMtx16(&TempMtx, &HeadLinkMtx);
    NuMtxPreRotateZ((NUMTX *)&TempMtx, (short)AngOffZ);
    NuVecInvMtxRotate((NUVEC *)&TempMtx.m[0][0], (NUVEC *)&TempMtx.m[0][0], (NUMTX *)&Parent->Toy.DrawMtx);
    NuVecInvMtxRotate((NUVEC *)&TempMtx.m[1][0], (NUVEC *)&TempMtx.m[1][0], (NUMTX *)&Parent->Toy.DrawMtx);
    NuVecInvMtxRotate((NUVEC *)&TempMtx.m[2][0], (NUVEC *)&TempMtx.m[2][0], (NUMTX *)&Parent->Toy.DrawMtx);
    NuVecInvMtxTransform((NUVEC *)&TempMtx.m[3][0], (NUVEC *)&HeadLinkMtx.m[3][0], (NUMTX *)&Parent->Toy.DrawMtx);
    TidyMtx(&TempMtx);
    MtxMul(&HeadControlMtx, &TempMtx, &Parent->Toy.DrawMtx);
    DestIndx = abs(SpineLinks[0][1]);
    TempMtx2.m[3][0] = TempMtx.m[3][0] - Parent->Toy.SpineJointsMtx[DestIndx].m[3][0];
    TempMtx2.m[3][1] = TempMtx.m[3][1] - Parent->Toy.SpineJointsMtx[DestIndx].m[3][1];
    TempMtx2.m[3][2] = TempMtx.m[3][2] - Parent->Toy.SpineJointsMtx[DestIndx].m[3][2];
    NuVecInvMtxRotate((NUVEC *)&TempMtx2.m[0][0], (NUVEC *)&TempMtx.m[0][0], (NUMTX *)&Parent->Toy.SpineJointsMtx[DestIndx]);
    NuVecInvMtxRotate((NUVEC *)&TempMtx2.m[1][0], (NUVEC *)&TempMtx.m[1][0], (NUMTX *)&Parent->Toy.SpineJointsMtx[DestIndx]);
    NuVecInvMtxRotate((NUVEC *)&TempMtx2.m[2][0], (NUVEC *)&TempMtx.m[2][0], (NUMTX *)&Parent->Toy.SpineJointsMtx[DestIndx]);
    TempMtx2.m[0][3] = 0.0f;
    TempMtx2.m[1][3] = 0.0f;
    TempMtx2.m[2][3] = 0.0f;
    CopyMtx16(&JointOffsetMtx[DestIndx], &TempMtx2);
    for (i = 0; i < 4; i++) {
        ProcessLink(0, &SpineLinks[i][1], SpineLinks[i][0], SpineLinksDelta[i], SpineLinksInitTween[i]);
    }
    SetMtxIdentityInl(&JointOffsetMtx[abs(SpineLinks[4][1])]);
    SetMtxIdentityInl(&JointOffsetMtx[abs(SpineLinks[5][1])]);
    for (i = 4; i < 6; i++) {
        ProcessLink(0, &SpineLinks[i][1], SpineLinks[i][0], SpineLinksDelta[i], SpineLinksInitTween[i]);
    }
}

extern VuVecData v100;
extern VuVecData v001;

// FUNCTION: BIONICLE 0x427f40
void SpineResidentManager::ProcessLink(int LockLast, int *Links, int NumLinks, float TweenMultDelta, float InitialTween) {
    VuVec TempVec;
    VuVec TweenVec;
    float BaseTweenVal;
    VuMtx LastJointMtx;
    VuMtx CurrentJointMtx;
    VuMtx DMtx;
    VuMtx TempMtx;
    VuVec NewTempVec;
    VuMtx DefaultLocalMtx[20];
    VuVec DefaultLocalPos[20];
    VuMtx *LinkMtxCurrent;
    VuMtx *LinkMtxLast;
    VuMtx *OffsetLast;
    VuMtx *OffsetCurrent;
    VuMtx *First;
    int i;
    int JointIdCurrent;
    int j;

    if (InitialTween != 0.0f) {
        First = &JointOffsetMtx[abs(Links[0])];
        VuVecTween(&ROW(*First, 0), &ROW(*First, 0), (VuVec *)&v100, InitialTween);
        VuVecTween(&ROW(*First, 1), &ROW(*First, 1), (VuVec *)&v010, InitialTween);
        VuVecTween(&ROW(*First, 2), &ROW(*First, 2), (VuVec *)&v001, InitialTween);
        NuVecNorm((NUVEC *)&ROW(*First, 0), (NUVEC *)&ROW(*First, 0));
        First->m[0][3] = 1.0f;
        NuVecNorm((NUVEC *)&ROW(*First, 1), (NUVEC *)&ROW(*First, 1));
        First->m[1][3] = 1.0f;
        NuVecCross((NUVEC *)&ROW(*First, 2), (NUVEC *)&ROW(*First, 0), (NUVEC *)&ROW(*First, 1));
        NuVecCross((NUVEC *)&ROW(*First, 1), (NUVEC *)&ROW(*First, 2), (NUVEC *)&ROW(*First, 0));
        First->m[0][3] = 0.0f;
        First->m[1][3] = 0.0f;
        First->m[2][3] = 0.0f;
    }
    if (NumLinks < 2) {
        return;
    }
    int JointIdLast;
    for (int i1 = 1; i1 < NumLinks; i1++) {
        JointIdCurrent = abs(Links[i1]);
        JointIdLast = abs(Links[i1 - 1]);
        LinkMtxCurrent = &Parent->Toy.SpineJointsMtx[JointIdCurrent];
        LinkMtxLast = &Parent->Toy.SpineJointsMtx[JointIdLast];
        if (i1 == 1) {
            CopyMtx16(&LastJointMtx, LinkMtxLast);
        } else {
            OffsetLast = &JointOffsetMtx[JointIdLast];
            CopyMtx16(&LastJointMtx, LinkMtxLast);
            MtxMul(&LastJointMtx, OffsetLast, LinkMtxLast);
            LastJointMtx.m[3][0] = OffsetLast->m[3][0] + LinkMtxLast->m[3][0];
            LastJointMtx.m[3][1] = OffsetLast->m[3][1] + LinkMtxLast->m[3][1];
            LastJointMtx.m[3][2] = OffsetLast->m[3][2] + LinkMtxLast->m[3][2];
        }
        OffsetCurrent = &JointOffsetMtx[JointIdCurrent];
        CopyMtx16(&CurrentJointMtx, LinkMtxCurrent);
        MtxMul(&CurrentJointMtx, OffsetCurrent, LinkMtxCurrent);
        CurrentJointMtx.m[3][0] = OffsetCurrent->m[3][0] + LinkMtxCurrent->m[3][0];
        CurrentJointMtx.m[3][1] = OffsetCurrent->m[3][1] + LinkMtxCurrent->m[3][1];
        CurrentJointMtx.m[3][2] = OffsetCurrent->m[3][2] + LinkMtxCurrent->m[3][2];
        NuVecInvMtxTransform((NUVEC *)&DefaultLocalPos[JointIdCurrent], (NUVEC *)&ROW(CurrentJointMtx, 3), (NUMTX *)&LastJointMtx);
        NuVecNorm((NUVEC *)&ROW(DefaultLocalMtx[JointIdCurrent], 2), (NUVEC *)&DefaultLocalPos[JointIdCurrent]);
        DefaultLocalMtx[JointIdCurrent].m[2][3] = 1.0f;
        NuVecCross((NUVEC *)&ROW(DefaultLocalMtx[JointIdCurrent], 0), (NUVEC *)&v010, (NUVEC *)&ROW(DefaultLocalMtx[JointIdCurrent], 2));
        NuVecCross((NUVEC *)&ROW(DefaultLocalMtx[JointIdCurrent], 1), (NUVEC *)&ROW(DefaultLocalMtx[JointIdCurrent], 2), (NUVEC *)&ROW(DefaultLocalMtx[JointIdCurrent], 0));
        DefaultLocalMtx[JointIdCurrent].m[0][3] = 0.0f;
        DefaultLocalMtx[JointIdCurrent].m[1][3] = 0.0f;
        DefaultLocalMtx[JointIdCurrent].m[2][3] = 0.0f;
        SetTransInl(&DefaultLocalMtx[JointIdCurrent], *(VuVec *)&v000);
        DefaultLocalMtx[JointIdCurrent].m[3][3] = 1.0f;
    }
    SetTransInl(&DefaultLocalMtx[0], *(VuVec *)&v000);
    *(VuVec *)&DefaultLocalMtx[0].m[0] = *(VuVec *)&DefaultLocalMtx[1].m[0];
    *(VuVec *)&DefaultLocalMtx[0].m[1] = *(VuVec *)&DefaultLocalMtx[1].m[1];
    *(VuVec *)&DefaultLocalMtx[0].m[2] = *(VuVec *)&DefaultLocalMtx[1].m[2];
    BaseTweenVal = 1.0f;
    for (j = 0; j < NumLinks - 2; j++) {
        BaseTweenVal = (1.0f / TweenMultDelta) * BaseTweenVal;
    }
    if (0 != LockLast) {
        NumLinks--;
    }
    VuVec TempVec2;
    for (i = 1; NumLinks > i; i++) {
        if (Links[i] >= 0) {
            JointIdLast = abs(Links[i - 1]);
            JointIdCurrent = abs(Links[i]);
            LinkMtxCurrent = &Parent->Toy.SpineJointsMtx[JointIdCurrent];
            LinkMtxLast = &Parent->Toy.SpineJointsMtx[JointIdLast];
            CopyMtx16(&LastJointMtx, LinkMtxLast);
            MtxMul(&LastJointMtx, &JointOffsetMtx[JointIdLast], LinkMtxLast);
            LastJointMtx.m[3][0] = JointOffsetMtx[JointIdLast].m[3][0] + LinkMtxLast->m[3][0];
            LastJointMtx.m[3][1] = JointOffsetMtx[JointIdLast].m[3][1] + LinkMtxLast->m[3][1];
            LastJointMtx.m[3][2] = JointOffsetMtx[JointIdLast].m[3][2] + LinkMtxLast->m[3][2];
            CopyMtx16(&CurrentJointMtx, LinkMtxCurrent);
            OffsetCurrent = &JointOffsetMtx[JointIdCurrent];
            MtxMul(&CurrentJointMtx, OffsetCurrent, LinkMtxCurrent);
            CurrentJointMtx.m[3][0] = OffsetCurrent->m[3][0] + LinkMtxCurrent->m[3][0];
            CurrentJointMtx.m[3][2] = OffsetCurrent->m[3][2] + LinkMtxCurrent->m[3][2];
            CurrentJointMtx.m[3][1] = OffsetCurrent->m[3][1] + LinkMtxCurrent->m[3][1];
            NuVecMtxTransform((NUVEC *)&TempVec, (NUVEC *)&DefaultLocalPos[JointIdCurrent], (NUMTX *)&LastJointMtx);
            VuVecTween(&TweenVec, &TempVec, &ROW(CurrentJointMtx, 3), BaseTweenVal);
            MtxMul(&DMtx, &DefaultLocalMtx[JointIdCurrent], &LastJointMtx);
            DMtx.m[0][3] = 0.0f;
            DMtx.m[1][3] = 0.0f;
            DMtx.m[2][3] = 0.0f;
            DMtx.m[3][3] = 1.0f;
            NuVecInvMtxTransform((NUVEC *)&TempVec2, (NUVEC *)&TweenVec, (NUMTX *)&DMtx);
            NuVecNorm((NUVEC *)&ROW(TempMtx, 2), (NUVEC *)&TempVec2);
            TempMtx.m[2][3] = 1.0f;
            NuVecCross((NUVEC *)&ROW(TempMtx, 0), (NUVEC *)&v010, (NUVEC *)&ROW(TempMtx, 2));
            NuVecCross((NUVEC *)&ROW(TempMtx, 1), (NUVEC *)&ROW(TempMtx, 2), (NUVEC *)&ROW(TempMtx, 0));
            ROW(TempMtx, 3) = *(VuVec *)&v000;
            TempMtx.m[0][3] = 0.0f;
            TempMtx.m[1][3] = 0.0f;
            TempMtx.m[2][3] = 0.0f;
            NewTempVec.x = TweenVec.x - LinkMtxCurrent->m[3][0];
            NewTempVec.y = TweenVec.y - LinkMtxCurrent->m[3][1];
            NewTempVec.z = TweenVec.z - LinkMtxCurrent->m[3][2];
            SetMtxIdentityInl(OffsetCurrent);
            CopyMtx16(OffsetCurrent, &TempMtx);
            *(_VUVEC *)&ROW(*OffsetCurrent, 3) = *(_VUVEC *)&NewTempVec;
            OffsetCurrent->m[0][3] = 0.0f;
            OffsetCurrent->m[1][3] = 0.0f;
            OffsetCurrent->m[2][3] = 0.0f;
            OffsetCurrent->m[3][3] = 1.0f;
        }
        BaseTweenVal = BaseTweenVal * TweenMultDelta;
    }
    
}

/* The weapon arms' aim tuning (PS2: OVERRIDEWEAPONAIMTYPE, WEAPONTERRAINANGA/B). */
// GLOBAL: BIONICLE 0x5fa870
static int OVERRIDEWEAPONAIMTYPE = -1;
// GLOBAL: BIONICLE 0x5fa874
static float WEAPONTERRAINANGA = 500.0f;
// GLOBAL: BIONICLE 0x5fa878
static float WEAPONTERRAINANGB = 1500.0f;

extern float CALCPOW_0_1f;
VuVec *GetTargetPos(bh_intptr_t TargetId);
int charbaseEvalInst(CHARINST *i, NUMTX *altmtx, NUMTX *mtx_array, unsigned short *layer_mask, int simple_eval);

/* The joint request callback of the extra (finger) joints: it stores the joint's matrix by
 * index (name ours). */
// FUNCTION: BIONICLE 0x426490
void ToyResidentManager::ExtraJointCB(CHARINST *Inst, NUMTX *Mtx, void *Data) {
    int Body;
    ToyResidentManager *Toy = &TheDownloadManager->Toy;

    if (DAT_00652cbc != NULL && DAT_00652cbc->CurrentCharacterSlot >= 6) {
        Body = 1;
    } else {
        Body = 0;
    }
    Toy->NewWeaponJointExtraMtxs[Body][(int)(bh_intptr_t)Data] = (VuMtx *)Mtx;
}

/* The callback of the arms' joints (name ours): the joint stuff of the current weapon. */
// FUNCTION: BIONICLE 0x429400
void ToyResidentManager::WeaponJointCB(CHARINST *Inst, NUMTX *Mtx, void *Data) {
    TheDownloadManager->Toy.WeaponJointFunc(Inst, (VuMtx *)Mtx, Data);
}

// FUNCTION: BIONICLE 0x42a480
int ToyResidentManager::RenderCharInst(NUMTX *MtlOveride, RTLDATA *UseRtlLights, int PostRender) {
    int Body;
    int Slot;
    CHARINST *Inst;
    VuMtx Mtx;
    weapattrib_s *WeapAttrib;
    VuVec *TargetPos;
    float DestWeaponAimScale;
    VuVec TargetRel;
    VuVec Temp;
    VuMtx TempM;
    int i;

    if (DAT_00652cbc != NULL && DAT_00652cbc->CurrentCharacterSlot >= 6) {
        Body = 1;
    } else {
        Body = 0;
    }
    if (DAT_00652cbc != NULL && DAT_00652cbc->CurrentCharacterSlot >= 6) {
        Slot = PirakaCharacterIndx;
    } else {
        Slot = DAT_00652cbc->CurrentCharacterSlot;
    }
    Inst = BodyCharInst[Body];
    CurrentWeaponAimType = -1;
    if (DAT_00652cbc != NULL) {
        RecoilScale = DAT_00652cbc->RecoilScale;
        WeapAttrib = DAT_00652cbc->GetCurrentWeaponAttrib();
        if (WeapAttrib != NULL) {
            CurrentWeaponAimType = WeapAttrib->WeaponAimType;
        }
        LookAngX = (short)((float)DAT_00652cbc->LookFloorAngX * (1.0f - DAT_00652cbc->FreeLookScale) + (float)DAT_00652cbc->AngX * DAT_00652cbc->FreeLookScale);
    } else {
        LookAngX = 0;
    }
    if (OVERRIDEWEAPONAIMTYPE != -1) {
        CurrentWeaponAimType = OVERRIDEWEAPONAIMTYPE;
    }
    if (CurrentWeaponAimType == -1) {
        WeaponAimOff = 1;
        RecoilScale = 0.0f;
        WeaponAimScale = 0.0f;
        WeaponAimQuickSeekVal = 0.0f;
        WeaponAimQuickSeekValDest = 0.0f;
    }
    if (Inst != NULL) {
        Inst->disable_shadow = 1;
        DestWeaponAimScale = -0.1f;
        if (DAT_00652cbc->UseTargetId != 0 && (TargetPos = GetTargetPos(DAT_00652cbc->UseTargetId)) != NULL) {
            NuVecMtxTransform((NUVEC *)&Temp, (NUVEC *)&WeaponPositionMtx[0].m[3][0], (NUMTX *)&DrawMtx);
            if (WeaponAimOff == 0) {
                DestWeaponAimScale = 1.0f;
            }
            TargetRel.x = TargetPos->x - Temp.x;
            TargetRel.y = TargetPos->y - Temp.y;
            TargetRel.z = TargetPos->z - Temp.z;
            VuVec *dl = &WeaponAimDirLoc;
            NuVecInvMtxRotate((NUVEC *)dl, (NUVEC *)&TargetRel, (NUMTX *)&DrawMtx);
            NuVecNorm((NUVEC *)dl, (NUVEC *)dl);
            dl->w = 1.0f;
        } else {
            NuMtxSetRotationX((NUMTX *)&Mtx, -LookAngX);
            WeaponAimDirLoc.x = -Mtx.m[2][0];
            WeaponAimDirLoc.y = -Mtx.m[2][1];
            WeaponAimDirLoc.z = -Mtx.m[2][2];
            if (WeaponAimOff == 0) {
                float TempF;
                float TempAbs;
                TempF = (float)LookAngX;
                *(int *)&TempAbs = *(int *)&TempF & 0x7fffffff;
                if (TempAbs > WEAPONTERRAINANGB) {
                    DestWeaponAimScale = 1.0f;
                } else if (TempAbs > WEAPONTERRAINANGA) {
                    DestWeaponAimScale = (TempAbs - WEAPONTERRAINANGA) * 1.1f / (WEAPONTERRAINANGB - WEAPONTERRAINANGA) - 0.1f;
                }
                DestWeaponAimScale = (1.0f - DAT_00652cbc->FreeLookScale) * DestWeaponAimScale + DAT_00652cbc->FreeLookScale;
            }
        }
        NewSeekHalfLife(&WeaponAimScale, DestWeaponAimScale, CALCPOW_0_1f);
        NewSeekHalfLife(&WeaponAimQuickSeekVal, WeaponAimQuickSeekValDest, CALCPOW_0_1f);
        NewSeekHalfLife(&WeaponAimQuickSeekValDest, 0.0f, CALCPOW_0_2f);
        if (WeaponAimScale < 0.0f) {
            WeaponAimScale = 0.0f;
        }
        if (PostRender == 0) {
            if (Game.GenFlags[0x84] == 0 && WeaponAimOff == 0 && CurrentWeaponAimType != -1) {
                for (i = 0; i < 9; i++) {
                    if (NewWeaponJoint[CurrentWeaponAimType][i].JointId != -1) {
                        charbaseRequestJoint(Inst, NewWeaponJoint[CurrentWeaponAimType][i].JointId, (charjointfn *)WeaponJointCB, (void *)(bh_intptr_t)i);
                    }
                }
                for (i = 0; i < 8; i++) {
                    if (NewWeaponJointExtraIds[Body][i] != -1) {
                        charbaseRequestJoint(Inst, NewWeaponJointExtraIds[Body][i], (charjointfn *)ExtraJointCB, (void *)(bh_intptr_t)i);
                    }
                }
            }
            charbaseEvalInst(Inst, NULL, (NUMTX *)EvalMtxBuffer, &EvalLayerMask, 0);
            if (Game.GenFlags[0x84] == 0 && CurrentWeaponAimType != -1) {
                HoldWeaponTwoHands();
            }
        }
        if (DAT_006517c0 != NULL) {
            DAT_006517c0->SetLights(&UseRtlLights->cols[0], &UseRtlLights->dirs[0], &UseRtlLights->cols[1], &UseRtlLights->dirs[1], &UseRtlLights->cols[2], &UseRtlLights->dirs[2], (NUVEC *)&UseRtlLights->amb, &UseRtlLights->specular_dir, UseRtlLights->specular_intensity);
        }
        if (MtlOveride != NULL) {
            NuSpecialForceMtl((NUMTL *)MtlOveride);
        } else if (DAT_00652cbc->GoldMode != 0) {
            NuSpecialForceMtl((NUMTL *)GoldMtl[Body]);
        } else {
            NuSpecialForceMtl((NUMTL *)BodyMtl[Slot]);
        }
        charbaseRenderInst(Inst, NULL, (NUMTX *)EvalMtxBuffer, &EvalLayerMask, 0);
        NuSpecialForceMtl(NULL);
        if (Game.GenFlags[0x3f] != 0) {
            for (i = 0; i < 13; i++) {
                if (BodyPartMtxValid[i] != 0) {
                    MtxMul(&TempM, &BodyPartMtx[i], &DrawMtx);
                    DrawDebugSphere2(&TempM, 0.5f, 0xff, 1, 2, 2500.0f);
                }
            }
        }
        return 1;
    }
    return 0;
}

/* The arms' aim debug switches and tuning (PS2: DRAWTEST, ALLOWIT, RECALCJOINTS). */
// GLOBAL: BIONICLE 0x5fa8f0
static int DRAWTEST = -1;
// GLOBAL: BIONICLE 0x5fa8f4
static int ALLOWIT = 1;
// GLOBAL: BIONICLE 0x64cec4
static int RECALCJOINTS;
extern float CALCPOW_1_0f;

/* The PS2 lists six inlined dot products (fDot, result) here. With the sum's parentheses written,
 * MSVC keeps the original's y, z, x order in RegenVecB.y (0x42665e); the member VuVec::Dot's
 * unparenthesised sum is reordered there. */
static __forceinline float JointDot(const VuVec &a, const VuVec &b) {
    return a.x * b.x + (a.y * b.y + a.z * b.z);
}

// FUNCTION: BIONICLE 0x4264d0
void ToyResidentManager::WeaponJointFunc(CHARINST *Inst, VuMtx *Mtx, void *Data) {
    int Indx;
    WEAPONJOINTSTUFF *Joint;
    VuMtx OriginalMtx;
    VuMtx TempMtx;
    VuVec ScaleVec;
    VuVec RegenVecA;
    VuVec RegenVecB;
    float UseSeekSpeedRatio;
    float s;
    VuVec *v0;
    VuVec *v1;

    Indx = (int)(bh_intptr_t)Data;
    Joint = &NewWeaponJoint[CurrentWeaponAimType][Indx];
    UseSeekSpeedRatio = (1.0f - WeaponAimQuickSeekVal) * Joint->SeekSpeedRatio + WeaponAimQuickSeekVal;
    if (UseSeekSpeedRatio < Joint->SeekSpeedRatio) {
        UseSeekSpeedRatio = Joint->SeekSpeedRatio;
    }
    s = WeaponAimScale;
    // Set, not three field stores: the group itself compiles the same (MSVC drops Set's dead w store; the
    // original has none), but the later products' registers and slots follow the original (0x4266f4-0x42670c).
    // The JointMtx store still comes before the group in ours, after it in the original (0x42654b).
    ScaleVec.Set(s * Joint->RatioVec.x, s * Joint->RatioVec.y, s * Joint->RatioVec.z);
    Joint->JointMtx = Mtx;
    if (RECALCJOINTS != 0) {
        NuMtxSetRotationY((NUMTX *)&Joint->DirMtx, Joint->BaseAngY);
        NuMtxRotateX((NUMTX *)&Joint->DirMtx, Joint->BaseAngX);
        NuMtxRotateZ((NUMTX *)&Joint->DirMtx, Joint->BaseAngZ);
        NuMtxInv((NUMTX *)&Joint->InvDirMtx, (NUMTX *)&Joint->DirMtx);
    }
    NuMtxCopy((NUMTX *)&OriginalMtx, (NUMTX *)Mtx);
    MtxMul(&TempMtx, &Joint->DirMtx, &OriginalMtx);
    if (Indx == DRAWTEST) {
        MtxMul(&OriginalMtx, &TempMtx, &DrawMtx);
        DrawDebugSphere2(&OriginalMtx, 0.5f, 0xff0000, 1, 2, 2500.0f);
    }
    if (ALLOWIT != 0) {
        NewSeekHalfLife(&Joint->TargetVec, &WeaponAimDirLoc, CALCPOW_0_05f * UseSeekSpeedRatio + (1.0f - UseSeekSpeedRatio) * CALCPOW_1_0f);
        RegenVecB.x = JointDot(ROW(TempMtx, 0), ROW(TempMtx, 2));
        RegenVecB.y = JointDot(ROW(TempMtx, 1), ROW(TempMtx, 2));
        RegenVecB.z = JointDot(ROW(TempMtx, 2), ROW(TempMtx, 2));
        RegenVecA.x = JointDot(ROW(TempMtx, 0), Joint->TargetVec);
        RegenVecA.y = JointDot(ROW(TempMtx, 1), Joint->TargetVec);
        RegenVecA.z = JointDot(ROW(TempMtx, 2), Joint->TargetVec);
        s = ((1.0f - ScaleVec.z) * RegenVecB.z + Joint->RecoilVec.z * RecoilScale) + ScaleVec.z * RegenVecA.z;
        ROW(TempMtx, 2).x = ROW(TempMtx, 2).x * s;
        ROW(TempMtx, 2).y = ROW(TempMtx, 2).y * s;
        ROW(TempMtx, 2).z = ROW(TempMtx, 2).z * s;
        VuVecScaleAccum(&ROW(TempMtx, 2), &ROW(TempMtx, 1), (1.0f - ScaleVec.y) * RegenVecB.y + Joint->RecoilVec.y * RecoilScale + ScaleVec.y * RegenVecA.y);
        VuVecScaleAccum(&ROW(TempMtx, 2), &ROW(TempMtx, 0), (1.0f - ScaleVec.x) * RegenVecB.x + Joint->RecoilVec.x * RecoilScale + ScaleVec.x * RegenVecA.x);
        NuVecCross((NUVEC *)&ROW(TempMtx, 0), (NUVEC *)&ROW(TempMtx, 1), (NUVEC *)&ROW(TempMtx, 2));
        NuVecCross((NUVEC *)&ROW(TempMtx, 1), (NUVEC *)&ROW(TempMtx, 2), (NUVEC *)&ROW(TempMtx, 0));
        MtxMul(Mtx, &Joint->InvDirMtx, &TempMtx);
        NuVecNorm((NUVEC *)&Mtx->m[0][0], (NUVEC *)&Mtx->m[0][0]);
        Mtx->m[0][3] = 1.0f;
        v0 = &ROW(*Mtx, 1);
        NuVecNorm((NUVEC *)v0, (NUVEC *)v0);
        v0->w = 1.0f;
        v1 = &ROW(*Mtx, 2);
        NuVecNorm((NUVEC *)v1, (NUVEC *)v1);
        v1->w = 1.0f;
        TidyMtx(Mtx);
    }
}

/* The two-hand IK's tuning (PS2: TWOHANDSDEPTH, TESTSHOULDERSCALE, ACCEPTABLEERROR,
 * ACCEPTABLEERROR2, WEAPFIVVAL2). */
// GLOBAL: BIONICLE 0x5fa8dc
static int TWOHANDSDEPTH = 5;
// GLOBAL: BIONICLE 0x5fa8e0
static int TESTSHOULDERSCALE = 1;
// GLOBAL: BIONICLE 0x5fa8e4
static float ACCEPTABLEERROR = 0.01f;
// GLOBAL: BIONICLE 0x5fa8e8
static float ACCEPTABLEERROR2 = 0.05f;
// GLOBAL: BIONICLE 0x5fa8ec
static float WEAPFIVVAL2 = 0.5f;

/* VuVec::Magnitude's out-of-line copy: player.cpp (0x48e980). */
float VuVecMagOut(VuVec *v);

static __forceinline void SubRow3(VuVec *d, VuVec *a, VuVec *b) {
    d->x = a->x - b->x;
    d->y = a->y - b->y;
    d->z = a->z - b->z;
}

static __forceinline float FabsInl(float v) {
    float r;
    *(int *)&r = *(int *)&v & 0x7fffffff;
    return r;
}

// FUNCTION: BIONICLE 0x425f80
void ToyResidentManager::HoldWeaponTwoHands() {
    int Body;
    VuMtx ShoulderElbow;
    VuMtx TempMtx;
    VuMtx ApparantElbowMtx;
    VuMtx NewWristMtx;
    VuVec ForearmRel;
    VuVec ForearmOff;
    VuVec UpperarmRel;
    float Scale;
    float NegScale;
    float fMag;
    int i;
    WEAPONJOINTSTUFF *LeftWrist;
    WEAPONJOINTSTUFF *LeftElbow;
    WEAPONJOINTSTUFF *LeftShoulder;
    WEAPONJOINTSTUFF *RightWrist;

    if (DAT_00652cbc != NULL && DAT_00652cbc->CurrentCharacterSlot >= 6) {
        Body = 1;
    } else {
        Body = 0;
    }
    if ((WeaponAimScale != 0.0f || WeaponAimOff == 0) && NewDefaultLeftHandLocMtxInitialised[CurrentWeaponAimType] != 0) {
        LeftWrist = &NewWeaponJoint[CurrentWeaponAimType][8];
        LeftElbow = &NewWeaponJoint[CurrentWeaponAimType][7];
        LeftShoulder = &NewWeaponJoint[CurrentWeaponAimType][6];
        RightWrist = &NewWeaponJoint[CurrentWeaponAimType][4];
        if (LeftWrist->JointMtx != NULL && LeftElbow->JointMtx != NULL && LeftShoulder->JointMtx != NULL && RightWrist->JointMtx != NULL) {
            MtxInvTransform(&ShoulderElbow, LeftElbow->JointMtx, LeftShoulder->JointMtx);
            SubRow3(&ForearmRel, (VuVec *)&LeftWrist->JointMtx->m[3][0], (VuVec *)&LeftElbow->JointMtx->m[3][0]);
            Scale = VuVecMagOut(&ForearmRel);
            SubRow3(&UpperarmRel, (VuVec *)&LeftElbow->JointMtx->m[3][0], (VuVec *)&LeftShoulder->JointMtx->m[3][0]);
            fMag = VuVecMagOut(&UpperarmRel);
            MtxMul(&NewWristMtx, &NewDefaultLeftHandLocMtx[CurrentWeaponAimType], RightWrist->JointMtx);
            TidyMtx(&NewWristMtx);
            for (i = 0; i < 8; i++) {
                if (NewWeaponJointExtraMtxs[Body][i] != NULL) {
                    MtxInvTransform(&TempMtx, NewWeaponJointExtraMtxs[Body][i], LeftWrist->JointMtx);
                    MtxMul(NewWeaponJointExtraMtxs[Body][i], &TempMtx, &NewWristMtx);
                    TidyMtx(NewWeaponJointExtraMtxs[Body][i]);
                }
            }
            NuMtxCopy((NUMTX *)LeftWrist->JointMtx, (NUMTX *)&NewWristMtx);
            i = TWOHANDSDEPTH;
            if (i > 0) {
                NegScale = -Scale;
                fMag = 1.0f / fMag;
                do {
                    MtxMul(&ApparantElbowMtx, &ShoulderElbow, LeftShoulder->JointMtx);
                    SubRow3(&ForearmRel, (VuVec *)&LeftWrist->JointMtx->m[3][0], (VuVec *)&ApparantElbowMtx.m[3][0]);
                    MtxMul(&TempMtx, &LeftElbow->DirMtx, &ApparantElbowMtx);
                    NuVecNorm((NUVEC *)&ROW(TempMtx, 2), (NUVEC *)&ForearmRel);
                    TempMtx.m[2][3] = 1.0f;
                    VuVecAddScale(&ForearmOff, &ForearmRel, &ROW(TempMtx, 2), NegScale);
                    NuVecCross((NUVEC *)&ROW(TempMtx, 0), (NUVEC *)&ROW(TempMtx, 1), (NUVEC *)&ROW(TempMtx, 2));
                    NuVecNorm((NUVEC *)&ROW(TempMtx, 0), (NUVEC *)&ROW(TempMtx, 0));
                    TempMtx.m[0][3] = 1.0f;
                    NuVecCross((NUVEC *)&ROW(TempMtx, 1), (NUVEC *)&ROW(TempMtx, 2), (NUVEC *)&ROW(TempMtx, 0));
                    MtxMul(LeftElbow->JointMtx, &LeftElbow->InvDirMtx, &TempMtx);
                    TidyMtx(LeftElbow->JointMtx);
                    {
                        VuMtx *em = LeftElbow->JointMtx;
                        em->m[3][0] = ForearmOff.x + em->m[3][0];
                        em->m[3][1] = ForearmOff.y + em->m[3][1];
                        em->m[3][2] = ForearmOff.z + em->m[3][2];
                    }
                    SubRow3(&UpperarmRel, (VuVec *)&LeftElbow->JointMtx->m[3][0], (VuVec *)&LeftShoulder->JointMtx->m[3][0]);
                    MtxMul(&TempMtx, &LeftShoulder->DirMtx, LeftShoulder->JointMtx);
                    NuVecNorm((NUVEC *)&ROW(TempMtx, 2), (NUVEC *)&UpperarmRel);
                    TempMtx.m[2][3] = 1.0f;
                    NuVecCross((NUVEC *)&ROW(TempMtx, 0), (NUVEC *)&ROW(TempMtx, 1), (NUVEC *)&ROW(TempMtx, 2));
                    NuVecNorm((NUVEC *)&ROW(TempMtx, 0), (NUVEC *)&ROW(TempMtx, 0));
                    TempMtx.m[0][3] = 1.0f;
                    NuVecCross((NUVEC *)&ROW(TempMtx, 1), (NUVEC *)&ROW(TempMtx, 2), (NUVEC *)&ROW(TempMtx, 0));
                    Scale = VuVecMag(&UpperarmRel) * fMag;
                    if (FabsInl(Scale - 1.0f) < ACCEPTABLEERROR || (i == 1 && TESTSHOULDERSCALE != 0)) {
                        ROW(TempMtx, 2).x = ROW(TempMtx, 2).x * Scale;
                        ROW(TempMtx, 2).y = ROW(TempMtx, 2).y * Scale;
                        ROW(TempMtx, 2).z = ROW(TempMtx, 2).z * Scale;
                    }
                    MtxMul(LeftShoulder->JointMtx, &LeftShoulder->InvDirMtx, &TempMtx);
                    TidyMtx(LeftShoulder->JointMtx);
                    i--;
                } while (i > 0);
            }
            if (FabsInl(Scale - 1.0f) >= ACCEPTABLEERROR2) {
                WeaponAimQuickSeekValDest = WEAPFIVVAL2;
            }
        }
    }
}

/* The mask's and weapon's debris boxes (PS2: MASKBOXCOLLSIZE, MASKBOXOFFSET,
 * WEAPONBOXCOLLSIZE, WEAPONBOXOFFSET). */
// GLOBAL: BIONICLE 0x6000c0
static VuVecData MASKBOXCOLLSIZE = {0.25f, 0.25f, 0.25f, 1.0f};
// GLOBAL: BIONICLE 0x6000d0
static VuVecData MASKBOXOFFSET = {0.0f, -0.18f, 0.1f, 1.0f};
// GLOBAL: BIONICLE 0x6000e0
static VuVecData WEAPONBOXCOLLSIZE = {0.3f, 0.4f, 1.3f, 1.0f};
// GLOBAL: BIONICLE 0x6000f0
static VuVecData WEAPONBOXOFFSET = {0.0f, 0.0f, 0.9f, 1.0f};

// FUNCTION: BIONICLE 0x4271c0
void ToyResidentManager::DieExplode(int Slot, int FullBodyExplosion) {
    VuMtx Mtx;
    DYNDEBRISINIT DebrisInit;
    int ObjId;
    int i;

    if (ThePickupManager != NULL) {
        if (FullBodyExplosion != 0) {
            for (i = 0; i < 13; i++) {
                if (BodyPartMtxValid[i] != 0) {
                    ObjId = BodyPartRemapTable[i];
                    if (NuSpecialExistsFn(&ToaBodyPartObj[ObjId]) != 0) {
                        MtxMul(&Mtx, &BodyPartMtx[i], &DrawMtx);
                        memset(&DebrisInit, 0, sizeof(DebrisInit));
                        DebrisInit.Parent.Pntr = DAT_00652cbc;
                        DebrisInit.Mtx = &Mtx;
                        DebrisInit.Parent.Type = PARENT_PLAYER;
                        DebrisInit.Special = &ToaBodyPartObj[ObjId];
                        DebrisInit.Life = 10.0f;
                        DebrisInit.Mtl = BodyMtl[Slot];
                        ThePickupManager->AddDynDebris(&DebrisInit);
                    }
                }
            }
        } else {
            CHARACTERATTRIB *CharAttrib;
            VuVec PartVec;
            int Key;
            int DetonatePartId;
            int DetonateParticleId;

            CharAttrib = DAT_00652cbc->GetCharacterFromSlot(Slot);
            MtxMul(&Mtx, &HeadPositionMtx[0], &DrawMtx);
            PartVec = *(VuVec *)&Mtx.m[3][0];
            Key = -1;
            DetonatePartId = TheEffectsManager->GetPartDebris(CharAttrib->HeadExplosionPartName);
            if (DetonatePartId != -1) {
                TheEffectsManager->AddPartDebris(DetonatePartId, &PartVec);
            }
            DetonateParticleId = LookupDebrisEffectPage(CharAttrib->HeadExplosionParticleName, 0);
            if (DetonateParticleId != -1) {
                AddFiniteShotDebrisEffect(&Key, DetonateParticleId, (NUVEC *)&PartVec, 1);
            }
        }
        if (Parent->Face.CharInst[Slot] != NULL) {
            MtxMul(&Mtx, &HeadPositionMtx[0], &DrawMtx);
            memset(&DebrisInit, 0, sizeof(DebrisInit));
            DebrisInit.Parent.Pntr = DAT_00652cbc;
            DebrisInit.Mtx = &Mtx;
            DebrisInit.Parent.Type = PARENT_PLAYER;
            DebrisInit.CharDef = Parent->Face.CharInst[Slot]->cd;
            DebrisInit.BoxSize = (VuVec *)&MASKBOXCOLLSIZE;
            DebrisInit.Offset = (VuVec *)&MASKBOXOFFSET;
            DebrisInit.Life = 10.0f;
            ThePickupManager->AddDynDebris(&DebrisInit);
        }
        if (Parent->Weapon.PermWeap[Slot].CharInst != NULL) {
            MtxMul(&Mtx, &WeaponPositionMtx[0], &DrawMtx);
            memset(&DebrisInit, 0, sizeof(DebrisInit));
            DebrisInit.Parent.Pntr = DAT_00652cbc;
            DebrisInit.Mtx = &Mtx;
            DebrisInit.Parent.Type = PARENT_PLAYER;
            DebrisInit.CharDef = Parent->Weapon.PermWeap[Slot].CharInst->cd;
            DebrisInit.BoxSize = (VuVec *)&WEAPONBOXCOLLSIZE;
            DebrisInit.Offset = (VuVec *)&WEAPONBOXOFFSET;
            DebrisInit.Life = 10.0f;
            ThePickupManager->AddDynDebris(&DebrisInit);
        }
    }
}

#ifndef _MSC_VER
/* Linux: cl emits an inline function out of line wherever it doesn't inline a call, and other
 * files call that copy (the declarations they see aren't inline); clang keeps a copy only when
 * asked. These are the ones other files call (docs/linux.md 1.11). */
static void (DownloadManager::*const bh_keep_BGPostRequest)(int, DOWNLOADINFO *) __attribute__((used)) =
    &DownloadManager::BGPostRequest;
#endif
