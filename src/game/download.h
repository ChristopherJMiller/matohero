#ifndef DOWNLOAD_H
#define DOWNLOAD_H

extern "C" {
#include "nutypes.h"
#include "nufpar.h"
#include "numath.h"
#include "nugscn.h"
#include "nuspecial.h"
#include "numtl.h"
#include "rtl/rtl.h"
}
#include "DynoSDK/VuVec.h"
#include "things.h"

/* game/download.cpp: the download manager (PS2: Bionicle.ps2/download.cpp, PC
 * 0x423b20-0x42bab0). It owns the resident data of the characters (the Toa and Piraka, their
 * weapons, faces, spine and the permanent creatures) and the background loader that streams
 * them in during play. Names and layouts are the PS2 prototype's
 * (orig/ps2proto/stdump/types.h); the PC's offsets are the same (the Thing base is 8 bytes
 * here but the first manager is 16-byte aligned). The one object is TheDownloadManager
 * (0x64ce84). */

struct DownloadManager;
struct leveldata_s;
struct charinst_s;
typedef charinst_s CHARINST;
struct chardef_s;
typedef chardef_s CHARDEF;
struct creaturedata_s;
typedef creaturedata_s CREATUREDATA;
/* The attributes of the resident data (PS2: the CHARACTERATTRIB's members; the PC's offsets
 * are the same: toy 0x8, face 0x260, spine 0x2a0, weapons 0x2b0 + level * 0x130). */
struct toyattrib_s {
    CHARDEF *CharDef;
    int Anim[149];
};
typedef toyattrib_s TOYATTRIB;
struct weapattrib_s; /* download.cpp has the layout (gamesys.cpp has its own partial one) */
typedef weapattrib_s WEAPATTRIB;
struct FACEATTRIB {
    CHARDEF *CharDef;
    int Anim[15];
};
struct SPINEATTRIB {
    CHARDEF *CharDef;
    int DefaultAnim;
};
typedef struct eduimenu_s EDUIMENU;
struct bgprocinfo_s;
struct csiPtrArray_s;
typedef csiPtrArray_s csiPtrArray;
struct gamepad_s;

/* A background load request. */
struct DOWNLOADINFO {
    void (*Func)(DOWNLOADINFO *Info);
    int BGAction; /* bgtype */
    int BGParamA;
    int BGParamB;
};

enum bgtype {
    BG_NULL = 0,
    BG_LOADFACE = 1,
    BG_LOADSPINE = 2,
    BG_LOADTOY = 3,
    BG_LOADWEAPON = 4,
    BG_LOADCHARACTER = 5,
    BG_LOADPERMCHARACTER = 6,
    BG_LOADIDLECUTSCENE = 7,
    BG_LOADEXTERNAL = 8,
    BG_LOADPIRCUTSCENE = 9
};

/* The resident data's effect handle (PS2: FXDATA). */
struct FXDATA {
    int Id;
    int Handle;
};

/* A permanent creature's buffer (PS2: permcre_s). */
struct PERMCRE {
    /* 0x00 */ VARIPTR BufferStart;
    /* 0x04 */ VARIPTR BufferPntr;
    /* 0x08 */ VARIPTR BufferEnd;
    /* 0x0c */ CREATUREDATA *CData;
    /* 0x10 */ CREATUREDATA *NewCData;
    /* 0x14 */ int MemUsed;
    /* 0x18 */ int MaxMemUsed;
    /* 0x1c */ int Blocked;
};

/* A weapon's buffer (PS2: permweap_s). */
struct PERMWEAP {
    /* 0x00 */ VARIPTR BufferStart;
    /* 0x04 */ VARIPTR BufferPntr;
    /* 0x08 */ VARIPTR BufferEnd;
    /* 0x0c */ CHARINST *CharInst;
    /* 0x10 */ WEAPATTRIB *RequestAttrib;
    /* 0x14 */ WEAPATTRIB *CurrentAttrib;
    /* 0x18 */ csiPtrArray *csi;
    /* 0x1c */ int NumCutscenes;
    /* 0x20 */ int MemUsed;
    /* 0x24 */ int MaxMemUsed;
    /* 0x28 */ int Blocked;
};

/* The permanent creatures (0x40 bytes of buffers per area, 3 areas of 2). */
struct CharacterResidentManager {
    /* 0x00 */ DownloadManager *Parent;
    /* 0x04 */ VARIPTR BufferStart;
    /* 0x08 */ VARIPTR BufferPntr;
    /* 0x0c */ VARIPTR BufferEnd;
    /* 0x10 */ PERMCRE PermCre[3][2];
    /* 0xd0 */ EDUIMENU *DisplayMenu;
    /* 0xd4 */ CHARDEF *BossMaskCharDef;
    /* 0xd8 */ int ConsoleId;
    /* 0xdc */ int CurrentArea;
    /* 0xe0 */ int RequestArea;
    /* 0xe4 */ int AllDone;
    /* 0xe8 */ float UpdateMenuTimer;
    /* 0xec */ int UpdateMenu;

    void InitialiseOnce(VARIPTR *Buffer, VARIPTR End, DownloadManager *_Parent);
    void LoadLevelData(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End);
    void ProcessEvenWhenPaused(NUPAD **Pad);
    void BgProcStandard(DOWNLOADINFO *Info);
    void BgProcPermanent(DOWNLOADINFO *Info);
    void UpdatePermCreatures();
    void ProcessDebugStuff(NUPAD **Pad);
};

/* The Toa's face (the head's CHARINST, its look-at and the laser sight). */
struct FaceResidentManager {
    /* 0x000 */ DownloadManager *Parent;
    char pad_004[0xc];
    /* 0x010 */ VuMtx DrawMtx;
    /* 0x050 */ VuMtx BackupDrawMtx;
    /* 0x090 */ VuMtx eye1Mtx;
    /* 0x0d0 */ VuMtx eye2Mtx;
    /* 0x110 */ CHARINST *CharInst[7];
    /* 0x12c */ FACEATTRIB *RequestAttrib[7];
    /* 0x148 */ FACEATTRIB *CurrentAttrib[7];
    /* 0x164 */ int AllLoaded;
    /* 0x168 */ int ConsoleId;
    /* 0x16c */ int LaserLookOff : 1;
    /* 0x170 */ VuMtx SpineLinkMtx;
    /* 0x1b0 */ VuMtx PredictionLookMtx;
    /* 0x1f0 */ VuVec BodyScale;
    /* 0x200 */ VuVec targetPos;
    /* 0x210 */ VuVec facePos;
    /* 0x220 */ VuVec deltaTargetPos;
    /* 0x230 */ VuVec crossPos;
    /* 0x240 */ float LaserRange;

    void LoadAll(VARIPTR *Buffer, VARIPTR End);
    inline void InitialiseOnce(VARIPTR *Buffer, VARIPTR End, DownloadManager *_Parent);
    void BgProc(DOWNLOADINFO *Info);
    void ProcessEvenWhenPaused();
    void SetCharInst(int Slot);
    int ProcessCharInst();
    int Unload();
    void LookAt(VuMtx *target);
    void DrawLaser();
    int RenderCharInst(NUMTX *FlashMtl, RTLDATA *RtlLights, int PostRender);
    static void PoiFaceSpineLinkCallback(struct charinst_s *i, NUMTX *lmtx, void *Data, struct charanimpoiinfo_s *poi);
};

/* The Toa's spine (the body's joints between the legs and the head). */
struct SpineResidentManager {
    /* 0x000 */ DownloadManager *Parent;
    /* 0x004 */ CHARINST *CharInst;
    /* 0x008 */ SPINEATTRIB *RequestAttrib;
    /* 0x00c */ SPINEATTRIB *CurrentAttrib;
    /* 0x010 */ VuMtx JointOffsetMtx[20];
    /* 0x510 */ numtx_s JointNuMtx[24];
    /* 0xb10 */ VuMtx HeadLinkMtx;
    /* 0xb50 */ int AllLoaded;

    /* The PC's takes the parent too (the PS2's sets it itself). */
    void LoadAll(VARIPTR *Buffer, VARIPTR End, DownloadManager *_Parent);
    void BgProc(DOWNLOADINFO *Info);
    void ProcessEvenWhenPaused();
    int ProcessCharInst();
    int Unload();
    void DrawLinks();
    void ProcessLinks();
    void ProcessLink(int LockLast, int *Links, int NumLinks, float TweenMultDelta, float InitialTween);
    int RenderCharInst(NUMTX *FlashMtl, RTLDATA *RtlLights, int PostRender);
};

/* The Toa's weapons (one per slot) and their animation states. */
struct WeaponResidentManager {
    /* 0x000 */ DownloadManager *Parent;
    /* 0x004 */ PERMWEAP PermWeap[7];
    /* 0x140 */ VuMtx DrawMtx;
    /* 0x180 */ int AllLoaded;
    /* 0x184 */ int ConsoleId;
    /* 0x188 */ int AnimState[7];

    void InitialiseOnce(VARIPTR *Buffer, VARIPTR End, DownloadManager *_Parent);
    int GetCurrentSlot();
    int ProcessCharInst();
    int RenderCharInst(NUMTX *FlashMtl, RTLDATA *RtlLights, int PostRender);
    void BeginFire(int WeapId);
    void MoveFire(int WeapId);
    void MoveIdle(int WeapId);
    void MoveConstract(int WeapId);
    int SetAnim(int newAnim, int WeapId, int Flags);
    void BgProc(DOWNLOADINFO *Info);
    void ProcessEvenWhenPaused();
    void SetCharInst(int Slot);
    int Unload(int Slot);
    int UnloadSlot6();
    void LoadAll();
    void ProcessAnims();
};

/* The Toa and Piraka bodies (the player's and the front end's). */
/* One joint of the weapon-holding arms (PS2: WEAPONJOINTSTUFF, 0xc0; same on the PC). */
struct WEAPONJOINTSTUFF {
    /* 0x00 */ short JointId;
    /* 0x02 */ short BaseAngX;
    /* 0x04 */ short BaseAngY;
    /* 0x06 */ short BaseAngZ;
    /* 0x08 */ float SeekSpeedRatio;
    /* 0x0c */ VuMtx *JointMtx;
    /* 0x10 */ VuVec RatioVec;
    /* 0x20 */ VuVec RecoilVec;
    /* 0x30 */ VuVec TargetVec;
    /* 0x40 */ VuMtx DirMtx;
    /* 0x80 */ VuMtx InvDirMtx;
};
typedef char check_wjs[BH_LAYOUT32(sizeof(WEAPONJOINTSTUFF) == 0xc0) ? 1 : -1];

struct ToyResidentManager {
    /* 0x0000 */ DownloadManager *Parent;
    /* 0x0004 */ VARIPTR PirakaBufferStart;
    /* 0x0008 */ VARIPTR PirakaBufferPntr;
    /* 0x000c */ VARIPTR PirakaBufferEnd;
    /* 0x0010 */ int PirakaCharacterIndx;
    /* 0x0014 */ int RequestPirakaCharacterIndx;
    /* 0x0018 */ int OfflineRequestPirakaCharacterIndx;
    /* 0x001c */ int PirakaLoadBlocked;
    /* 0x0020 */ int PirakaBufferStage;
    /* 0x0024 */ float WeaponAimScale;
    /* 0x0028 */ float RecoilScale;
    char pad_002c[0x4];
    /* 0x0030 */ VuVec WeaponAimDirLoc;
    /* 0x0040 */ VARIPTR IdleBufferStart;
    /* 0x0044 */ VARIPTR IdleBufferPntr;
    /* 0x0048 */ VARIPTR IdleBufferEnd;
    /* 0x004c */ float IdleLoadTimer;
    static WEAPONJOINTSTUFF NewWeaponJoint[13][9];
    /* 0x0050 */ VuMtx *NewWeaponJointExtraMtxs[2][8];
    /* 0x0090 */ int NewWeaponJointExtraIds[2][8];
    /* 0x00d0 */ VuMtx NewDefaultLeftHandLocMtx[13];
    /* 0x0410 */ int NewDefaultLeftHandLocMtxInitialised[13];
    /* 0x0450 */ VuMtx IdleCamMtx;
    /* 0x0490 */ int IdleCamActive;
    /* 0x0494 */ float PirakaIdleTimer;
    /* 0x0498 */ int WeaponAimOff;
    /* 0x049c */ int CurrentWeaponAimType;
    /* 0x04a0 */ float WeaponAimQuickSeekVal;
    /* 0x04a4 */ float WeaponAimQuickSeekValDest;
    /* 0x04a8 */ short LookAngX;
    /* 0x04ac */ int CurrentSelectedAnimState;
    /* 0x04b0 */ int CurrentSelectedAnimBody;
    /* 0x04b4 */ NUGSCN *ToaScene;
    /* 0x04b8 */ NUGSCN *PirakaGoldScene;
    /* 0x04bc */ NUGSCN *PirakaScene;
    /* 0x04c0 */ VuMtx EvalMtxBuffer[104];
    /* 0x1ec0 */ unsigned short EvalLayerMask;
    /* 0x1ec4 */ NUMTL *BodyMtl[13];
    /* 0x1ef8 */ NUMTL *GoldMtl[2];
    /* 0x1f00 */ NUMTL *GoldGeneralMtl;
    /* 0x1f04 */ NUHSPECIAL ToaBodyPartObj[7];
    /* 0x1f58 */ int PirakaMemUsed[13];
    /* 0x1f8c */ int PirakaMemUsedMax;
    /* 0x1f90 */ CHARINST *BodyCharInst[2];
    char pad_1f98[0x8];
    /* 0x1fa0 */ VuMtx SpineJointsMtx[20];
    /* 0x24a0 */ RTLDATA RtlLights;
    /* 0x25e4 */ int BodyPartMtxValid[13];
    /* 0x2618 */ char pad_2618[0x8];
    /* 0x2620 */ VuMtx BodyPartMtx[13];
    /* 0x2960 */ VuMtx DrawMtx;
    /* 0x29a0 */ VuMtx ToyMtx;
    /* 0x29e0 */ VuMtx HeadPositionMtx[7];
    /* 0x2ba0 */ VuMtx WeaponPositionMtx[7];
    /* 0x2d60 */ VuMtx FirePositionMtx[7];
    /* 0x2f20 */ int HandVFX[7];
    /* 0x2f3c */ int CurrentHandVFX;
    /* 0x2f40 */ TOYATTRIB *BodyRequestAttrib[2];
    /* 0x2f48 */ TOYATTRIB *BodyCurrentAttrib[2];
    /* 0x2f50 */ FXDATA DeathVFX;
    /* 0x2f58 */ FXDATA LegoParts[16];
    /* 0x2fd8 */ char *RigidExplosionName[5];
    /* 0x2fec */ int MinLegoPickups;
    /* 0x2ff0 */ int MaxLegoPickups;
    /* 0x2ff4 */ int AllLoaded;
    /* 0x2ff8 */ int ConsoleId;
    char pad_2ffc[0x4];
    /* 0x3000 */ VuVec RootMove;
    /* 0x3010 */ VuVec RootOldPos[2];
    /* 0x3030 */ float RootAnimTime[2];
    /* 0x3038 */ int RootAnimState[2];
    /* 0x3040 */ float IdleTimer;
    /* 0x3044 */ float MoveAnimSpeedOffset;
    /* 0x3048 */ float CurTurnSpeed;
    /* 0x304c */ int JumpSfxId[3];
    /* 0x3058 */ int Anim_State;

    void InitialiseOnce(VARIPTR *Buffer, VARIPTR End, DownloadManager *_Parent);
    void ResetIdleTimer();
    int GetCurrentBody();
    void FixupVFX();
    void LoadFixToaMaterialScene(VARIPTR *Buffer, VARIPTR End);
    void LoadFixPirakaGoldMaterialScene(VARIPTR *Buffer, VARIPTR End);
    void InitWeaponJoints();
    void LoadFixPirakaMaterialScene(VARIPTR *Buffer, VARIPTR End);
    void RootMotion(NUMTX *m, NUVEC *t1, NUVEC *t2, NUVEC *loc_off, float blend);
    int ProcessCharInst();
    void ProcessCharAnim(gamepad_s *GamePad);
    void toyMoveIdle();
    void toyMoveRun();
    void toyMoveRecoil();
    void toyMoveLand();
    void toyMoveJump();
    void toyMoveJumpIdle();
    void toyMoveJumpIdleToLand();
    void toyMoveJumpToJumpIdle();
    void toyMoveVortexJump();
    void toyMoveDead();
    void toyMoveDizzy();
    void toyMoveDizzyTo();
    void toyMoveDizzyFrom();
    void toyMoveConstract();
    void toyMoveHero();
    void toyMoveHit();
    int RemapAnim(int *anim);
    void toyAnmBeginIdle();
    void toyAnmBeginRun(int type);
    void toyAnmBeginClimb(int state);
    void toyAnmBeginJump();
    void toyAnmBeginLand();
    void toyAnmBeginConstract(int type);
    void toyAnmBeginHero();
    static void xPoiToySpineLink(NUFPAR *Fp, struct charanimpoiinfo_s *PoiInfo);
    void toyAnmBeginVortexJump();
    int SetBodyAnim(int Anim, int Flags);
    void ResetToy();
    void BgProc(DOWNLOADINFO *Info);
    void BgLoadIdle(DOWNLOADINFO *Info);
    void EnterLevel();
    int DirectLoadPiraka(int PirakaId);
    void PoiWristLink(VuMtx *lmtx, struct charanimpoiinfo_s *poi, int Indx);
    void SetIdleCamMtx(NUMTX *lmtx);
    static void PoiSpineLinkCallback(CHARINST *i, NUMTX *lmtx, void *Data, struct charanimpoiinfo_s *poi);
    static void PoiToyIdleCameraCB(CHARINST *i, NUMTX *lmtx, void *Data, struct charanimpoiinfo_s *poi);
    static void ExtraJointCB(CHARINST *Inst, NUMTX *Mtx, void *Data);
    static void WeaponJointCB(CHARINST *Inst, NUMTX *Mtx, void *Data);
    void WeaponJointFunc(CHARINST *Inst, VuMtx *Mtx, void *Data);
    void HoldWeaponTwoHands();
    void DieExplode(int Slot, int FullBodyExplosion);
    int RenderCharInst(NUMTX *MtlOveride, RTLDATA *UseRtlLights, int PostRender);
};

void PoiToyHeadCallback(CHARINST *i, NUMTX *lmtx, void *Data, struct charanimpoiinfo_s *poi);
void PoiToyBodyBitCallback(CHARINST *i, NUMTX *lmtx, void *Data, struct charanimpoiinfo_s *poi);
void PoiToyWeaponCallback(CHARINST *i, NUMTX *lmtx, void *Data, struct charanimpoiinfo_s *poi);
void xPoiToyBodyBit(NUFPAR *Fp, struct charanimpoiinfo_s *PoiInfo);

// VTABLE: BIONICLE 0x5c98a8
struct DownloadManager : Thing {
    /* 0x0010 */ ToyResidentManager Toy;
    /* 0x3070 */ SpineResidentManager Spine;
    /* 0x3bd0 */ FaceResidentManager Face;
    /* 0x3e20 */ WeaponResidentManager Weapon;
    /* 0x3fd0 */ CharacterResidentManager Character;
    /* 0x40c0 */ bgprocinfo_s *BGProc;
    /* 0x40c4 */ int BGDoImmediately;
    /* 0x40c8 */ int BGLoadTimer;
    /* 0x40cc */ int BGReq_Priority;
    /* 0x40d0 */ DOWNLOADINFO BGReq;
    /* 0x40e0 */ DOWNLOADINFO BGInfo;
    /* 0x40f0 */ int ConsoleId;

    DownloadManager(VARIPTR *Buffer, VARIPTR *BufferEnd);
    virtual ~DownloadManager();
    void Initialise(int SoftReset, VARIPTR *Buffer, VARIPTR *BufferEnd);
    int BGLoading();
    static void BGPostRequestCallback(DOWNLOADINFO *Info);
    void BGPostRequest(int Priority, DOWNLOADINFO *Info);
    void BGPostRequest(int Priority, int Type, int ParamA, int ParamB);
    void BGActionRequest();
    static void BGDo(bgprocinfo_s *Info);
    static void BGAck(bgprocinfo_s *Info);
    virtual void LoadLevelData(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End);
    virtual void BeginLevel(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End);
    virtual void ExitLevel(leveldata_s *Lev, int Completed);
    virtual void ProcessEvenWhenPaused(gamepad_s *GamePad, NUPAD **Pad);
    virtual void Render(int Param);
    virtual void Reset();
    static void ToyFootstepPoiCB(CHARINST *i, NUMTX *lmtx, void *Data, struct charanimpoiinfo_s *poi);
};

void DownloadBGPostRequest(int Priority, DOWNLOADINFO *Info);

/* Toy, Spine, Face, Weapon and Character BgProc handlers (the background load callbacks). */
extern DownloadManager *TheDownloadManager;

void InitCharBaseToys();

#endif
