#ifndef PLAYER_H
#define PLAYER_H

extern "C" {
#include "nutypes.h"
#include "numtl.h"
#include "nugscn.h"
#include "nuvport.h"
#include "rtl/rtl.h"
}
#include "DynoSDK/VuVec.h"
#include "things.h"
#include "shootable.h"
#include "GenWeapon.h"
#include "creature.h"

/* game/player.cpp: the player (PS2: Bionicle.ps2/player.cpp, FPSPlayer: Thing, Creature).
 * Names are the PS2 prototype's (orig/ps2proto/stdump/types.h); offsets are the PC's. The
 * PC object starts with the vtable at 0x5d5498 (Thing, then the Creature up to ~0xf50; its
 * Pos is at 0x6e0) and its offsets are the PS2's plus 0x10 from GoldModePrice (0x1160 on the
 * PS2) to the weapons (0x17f0); the PC's TheMasks is at 0x1eec. Only fields the code
 * touches are spelled out, the rest is padding. */

class GUIWindow;
class GUIIcon;
struct BaseCamera;
struct FPSPlayer;
struct charinst_s;
struct FACEATTRIB;
struct gamepad_s;
/* The face window (PS2: FaceInfo, 0x230; the PC's layout is the same). */
struct FaceInfo {
    /* 0x00 */ NUVIEWPORT2 FaceVP;
    /* 0x40 */ BaseCamera *Cam;
    /* 0x44 */ NUHSPECIAL Window;
    /* 0x50 */ NUHSPECIAL Clock;
    /* 0x5c */ NUHSPECIAL ClockHand;
    char pad_068[8];
    /* 0x70 */ NUMTX LocalMtx;
    /* 0xb0 */ VuVec Scale;
    /* 0xc0 */ short AngX;
    /* 0xc2 */ short AngY;
    /* 0xc4 */ short AngZ;
    /* 0xc6 */ short Active;
    /* 0xc8 */ RTLDATA RtlLights;
    /* 0x20c */ FPSPlayer *Parent;
    /* 0x210 */ int Hurt;
    /* 0x214 */ int Dead;
    /* 0x218 */ int Attack;
    /* 0x21c */ float IdleTimer;
    /* 0x220 */ int RandomState;
    /* 0x224 */ int FaceState;

    void beginIdle();
    void InitOnce();
    void SetAnim(int Anim, int Flags, int Slot);
    void ManagePipWindow();
    void Process(gamepad_s *GPad);
    void stateIdle(FACEATTRIB *FaceAttrib, int Slot, charinst_s *CharInst);
    void stateWalk(FACEATTRIB *FaceAttrib, int Slot, charinst_s *CharInst);
    void stateRun(FACEATTRIB *FaceAttrib, int Slot, charinst_s *CharInst);
    void stateAttack(FACEATTRIB *FaceAttrib, int Slot, charinst_s *CharInst);
    void stateHurt(FACEATTRIB *FaceAttrib, int Slot, charinst_s *CharInst);
    void stateDead(FACEATTRIB *FaceAttrib, int Slot, charinst_s *CharInst);
};
typedef char chk_FaceInfo_Cam[(int)&((FaceInfo *)0)->Cam == 0x40 ? 1 : -1];
typedef char chk_FaceInfo_Mtx[BH_LAYOUT32((int)&((FaceInfo *)0)->LocalMtx == 0x70) ? 1 : -1];
typedef char chk_FaceInfo_Rtl[BH_LAYOUT32((int)&((FaceInfo *)0)->RtlLights == 0xc8) ? 1 : -1];
typedef char chk_FaceInfo_Parent[BH_LAYOUT32((int)&((FaceInfo *)0)->Parent == 0x20c) ? 1 : -1];
typedef char chk_FaceInfo_State[BH_LAYOUT32((int)&((FaceInfo *)0)->FaceState == 0x224) ? 1 : -1];
struct ABILITYTRIGGER;
struct GenWeapon;
struct weapattrib_s;
struct PUZZLESEGMENT;
struct gamepad_s;

/* One character's attributes (PS2: characterattrib_s, 0x690 bytes; the PC's is the same).
 * The table of them is DAT_0063a7c0. */
struct characterattrib_s {
    int Type;
    char *Name;
    /* 0x008 */ TOYATTRIB ToyAttrib;
    /* 0x260 */ FACEATTRIB FaceAttrib;
    /* 0x2a0 */ SPINEATTRIB SpineAttrib;
    /* 0x2b0 */ weapattrib_s NewWeaponAttrib[3];
    /* 0x640 */ float RadiusXZ;
    /* 0x644 */ float StandHeight;
    /* 0x648 */ float CrouchHeight;
    /* 0x64c */ float WalkSpeed;
    /* 0x650 */ float SideStepSpeed;
    /* 0x654 */ float TurnSpeed;
    /* 0x658 */ float GlideSpeed;
    /* 0x65c */ float GlideYSpeed;
    /* 0x660 */ float JumpYSpeed;
    /* 0x664 */ float SineMoveMagX;
    /* 0x668 */ float SineMoveMagY;
    /* 0x66c */ float SineMovePeriodX;
    /* 0x670 */ float SineMovePeriodY;
    /* 0x674 */ float FOV;
    /* 0x678 */ int HudType;
    /* 0x67c */ char *HudReticleName;
    /* 0x680 */ char *HudReticleTargetedName;
    /* 0x684 */ char *HudBorderName;
    /* 0x688 */ char *HeadExplosionPartName;
    /* 0x68c */ char *HeadExplosionParticleName;
};
typedef char chk_CharAttrib_Weap[BH_LAYOUT32((int)&((characterattrib_s *)0)->NewWeaponAttrib == 0x2b0) ? 1 : -1];
typedef char chk_CharAttrib_Radius[BH_LAYOUT32((int)&((characterattrib_s *)0)->RadiusXZ == 0x640) ? 1 : -1];
typedef char chk_CharAttrib_Face[BH_LAYOUT32((int)&((characterattrib_s *)0)->FaceAttrib == 0x260) ? 1 : -1];
typedef char chk_CharAttrib_Spine[BH_LAYOUT32((int)&((characterattrib_s *)0)->SpineAttrib == 0x2a0) ? 1 : -1];
/* A character's weapon attributes at a level (profile.cpp, gamesys.cpp, frontend.cpp; _DL: download.cpp): the member
 * in the port builds (docs/64bit.md 5, step 8), the original's arithmetic in its two operand orders under cl. */
#ifdef __clang__
#define CHARATTRIB_WEAPON_AT(c, l) (&((characterattrib_s *)(c))->NewWeaponAttrib[l])
#define CHARATTRIB_WEAPON_DL(c, l) (&((characterattrib_s *)(c))->NewWeaponAttrib[l])
#else
#define CHARATTRIB_WEAPON_DL(c, l) ((weapattrib_s *)((char *)(c) + 0x2b0 + (l) * 0x130)) /* download.cpp's order */
#define CHARATTRIB_WEAPON_AT(c, l) ((weapattrib_s *)((char *)(c) + (l) * 0x130 + 0x2b0))
#endif
typedef char chk_CharAttrib_Fov[BH_LAYOUT32((int)&((characterattrib_s *)0)->FOV == 0x674) ? 1 : -1];
typedef char chk_CharAttrib_Hud[BH_LAYOUT32((int)&((characterattrib_s *)0)->HudBorderName == 0x684) ? 1 : -1];
typedef char chk_CharAttrib_Size[BH_LAYOUT32(sizeof(characterattrib_s) == 0x690) ? 1 : -1];
typedef characterattrib_s CHARACTERATTRIB;

struct MASKDATA {
    int character;
};

struct ANIMMASKDATA {
    int character;
    int active;
    float DestOffset;
    float timer;
    float animOffset;
    float animSize;
};

struct PREDICTIONDATA {
    VuVec Pos;
    VuVec Vel;
    float Time;
    int pad[3];
};

// VTABLE: BIONICLE 0x5d5498
struct FPSPlayer : Thing, Creature {
    using Thing::operator new;
    using Thing::operator delete;
    /* TerrainCharacter.Mtx (0x6b0; its row 3 is Pos, 0x6e0). */
#ifdef __clang__
    VuMtx &TerrMtx() { return TerrCharMem.Mtx; }
#else
    VuMtx &TerrMtx() { return *(VuMtx *)((char *)this + 0x6b0); }
#endif
    /* The Creature subobject (0x10, up to 0xf50) is where Thing's 8 bytes and the
     * 16-aligned TerrCharMem leave it; the fields below it are the PS2's plus 0x10. */
    char pad_f50[0x10e0 - 0xf50];
    /* 0x10e0 */ VuMtx LastSafeMtx;
    char pad_1120[0x1160 - 0x1120];
    PUZZLESEGMENT *CurrentGoldConstraction;
    int GoldMode;
    int CanGoGold;
    int LegoAtGoldTime;
    /* 0x1170 */ float GoldModePrice;
    /* 0x1174 */ float GuarenteeBossFinishTimer;
    /* 0x1178 */ float ActivateLevelCompleteFlagTimer;
    /* 0x117c */ int StaticMaskCollected;
    /* 0x1180 */ int GlowMode;
    /* 0x1184 */ float GlowModeTimer;
    /* 0x1188 */ VuVec *AbilityHelpPoints[6];
    /* 0x11a0 */ VuVec EdgeNormal[7];
    /* 0x1210 */ float EdgeHitTimer[7];
    /* 0x122c */ float MainWalkSpeed;
    /* 0x1230 */ float MainTurnSpeed;
    /* 0x1234 */ float MainSideStepSpeed;
    /* 0x1238 */ float QuickResetTime;
    /* 0x123c */ float RecoilScale;
    /* 0x1240 */ float RecoilThreshHold;
    /* 0x1244 */ float MasterRecoilType;
    /* 0x1248 */ float MasterRecoilScale;
    /* 0x124c */ float *RecoilSpeed;
    /* 0x1250 */ float TurnPredictionSpeedFast;
    /* 0x1254 */ float TurnPredictionSpeedSlow;
    /* 0x1258 */ CHARACTERATTRIB *CharAttrib;
    /* 0x125c */ int AbilityToa;
    /* 0x1260 */ bh_intptr_t JumpTargetId;
    /* 0x1264 */ bh_intptr_t ForcedTargetId;
    /* 0x1268 */ float TargetTimer;
    /* 0x126c */ float TargetScale;
    /* 0x1270 */ int TargetSweet;
    /* 0x1274 */ char TargetSweetMet;
    /* 0x1278 */ int WasOnGround;
    /* 0x127c */ float InvulnerabilityTime;
    /* 0x1280 */ float Width;
    /* 0x1284 */ float Height;
    /* 0x1288 */ FaceInfo *Face;
    /* 0x128c */ int LevelProgressIndx;
    /* 0x1290 */ int MaxLevelProgressIndx;
    /* 0x1294 */ int MinLevelProgressIndx;
    /* 0x1298 */ float TimeTakesToDie;
    /* 0x129c */ float RespawnInvulTime;
    /* 0x12a0 */ int RespawnFullDeath;
    /* 0x12a4 */ int CurrentCharacterSlot;
    /* 0x12a8 */ int CurrentDeathSlot;
    /* 0x12ac */ int CharacterSlots[7];
    /* 0x12c8 */ float PlayerHealth;
    /* 0x12cc */ float CharacterDeathTime[7];
    /* 0x12e8 */ char CharacterPendingResurrection[7];
    /* 0x12f0 */ float DeathEffect;
    /* 0x12f4 */ float OffGroundTimer;
    /* 0x12f8 */ float LevelCompleteTimer;
    /* 0x12fc */ float SwitchFireTimer;
    /* 0x1300 */ int LastCharacterSlot;
    /* 0x1304 */ float AbilityWeaponHeldTimer;
    /* 0x1308 */ float DizzyTimer;
    /* 0x130c */ float DizzyNowTimer;
    /* 0x1310 */ float CharacterPlayerScale;
    /* 0x1314 */ float ZoomDriftTimer;
    /* 0x1318 */ float ZoomDriftTargetX;
    /* 0x131c */ float ZoomDriftTargetY;
    /* 0x1320 */ float ZoomDriftCurrentX;
    /* 0x1324 */ float ZoomDriftCurrentY;
    /* 0x1328 */ float ZoomDriftAccumulatedX;
    /* 0x132c */ float ZoomDriftAccumulatedY;
    /* 0x1330 */ ABILITYTRIGGER *CurrentAbilityTrigger;
    /* 0x1334 */ ABILITYTRIGGER *ClimbAbilityTrigger;
    /* 0x1338 */ float CurrentLegoCount;
    /* 0x133c */ float CollectedLegoCount;
    /* 0x1340 */ int RankingPoints;
    /* 0x1344 */ int NumMasksLost;
    /* 0x1348 */ int NumDeaths;
    /* 0x134c */ int BossFinalKill;
    /* 0x1350 */ int CreatureWeaponKills[13];
    /* 0x1384 */ int CreatureKills[3];
    /* 0x1390 */ int TotalCreatureKills;
    /* 0x1394 */ int HUDStatus;
    /* 0x1398 */ int CurrentZamorsCount;
    /* 0x139c */ GUIWindow *ZamorWindow;
    /* 0x13a0 */ GUIWindow *RadarWindow;
    /* 0x13a4 */ GUIWindow *CanistWinSilv;
    /* 0x13a8 */ GUIWindow *CanistWinGold;
    /* 0x13ac */ GUIWindow *TintWindow;
    /* 0x13b0 */ int ReticuleTargeted;
    /* 0x13b4 */ GUIWindow *CurrentGuiReticle;
    /* 0x13b8 */ GUIWindow *CurrentGuiReticle2;
    /* 0x13bc */ GUIWindow *CurrentGuiReticleConstract;
    /* 0x13c0 */ GUIWindow *CurrentGuiReticleShootable;
    /* 0x13c4 */ GUIWindow *CurrentGuiReticleJump;
    /* 0x13c8 */ GUIWindow *CurrentGuiReticleLego;
    /* 0x13cc */ GUIWindow *CurrentGuiBorder;
    /* 0x13d0 */ GUIWindow *CharacterAliveIcons[7];
    /* 0x13ec */ GUIWindow *CurrentHealthBorder;
    /* 0x13f0 */ GUIWindow *GoldBorder;
    /* 0x13f4 */ GUIWindow *GuiLetterbox;
    /* 0x13f8 */ GUIIcon *CurrentGuiReticleIcon;
    /* 0x13fc */ GUIIcon *CurrentGuiReticleTIcon;
    /* 0x1400 */ float BlockFireTimer;
    /* 0x1404 */ int InhibitCharacterChange;
    /* 0x1408 */ int InhibitStrafe;
    /* 0x140c */ float IdealCharacterChangeTimer;
    /* 0x1410 */ bh_intptr_t CurrentTargetId;
    /* 0x1414 */ bh_intptr_t UseTargetId;
    /* 0x1418 */ bh_intptr_t FireTargetId;
    /* 0x141c */ float FireTargetTimer;
    /* 0x1420 */ bh_intptr_t LastTargetId;
    /* 0x1424 */ bh_intptr_t SniperTargetId;
    /* 0x1428 */ bh_intptr_t LegoTargetId;
    /* 0x142c */ float LegoTargetTimer;
    /* 0x1430 */ bh_intptr_t AbilityTargetId;
    /* 0x1434 */ int LockedToLego;
    /* 0x1438 */ bh_intptr_t IncidentalTargetId;
    /* 0x143c */ int ChangedTarget;
    /* 0x1440 */ int AutoStraffe;
    /* 0x1444 */ int InsideContext;
    /* 0x1448 */ int IsTargetted;
    /* 0x144c */ struct TargetInfo *AbilityTargetInfo;
    /* 0x1450 */ struct TargetInfo *ShootableTargetInfo;
    /* 0x1454 */ struct TargetInfo *CritterTargetInfo;
    /* 0x1458 */ struct TargetInfo *RebuildTargetInfo;
    /* 0x145c */ int MoveState;
    /* 0x1460 */ int Hurt;
    /* 0x1464 */ int Dead;
    /* 0x1468 */ int Stunned;
    /* 0x146c */ int Attack;
    /* 0x1470 */ int NumPossibleTargets;
    /* 0x1474 */ int KillCount;
    /* 0x1478 */ int PendingLevelSelect;
    /* 0x147c */ float DeathCamHeightScale;
    /* 0x1480 */ float DeathTime;
    /* 0x1490 */ VuVec BaseShoulderCam;
    /* 0x14a0 */ float HealthPulseTimer;
    /* 0x14a4 */ float GoldPulseTimer;
    /* 0x14a8 */ float GoldFovOutTimer;
    /* 0x14ac */ float GoldFovInTimer;
    /* 0x14b0 */ float ForcedDirectionScale;
    /* 0x14b4 */ float ForcedVelocityScale;
    /* 0x14b8 */ float TargetWidth;
    /* 0x14bc */ float HudOffTimer;
    /* 0x14c0 */ int HealthBars;
    /* 0x14c4 */ float MagnetisedErrorVal;
    /* 0x14d0 */ VuMtx WasMagnetisedMtx;
    /* 0x1510 */ VuMtx CameraMtx;
    /* 0x1550 */ VuMtx OldPreZoomCameraMtx;
    /* 0x1590 */ VuMtx PreZoomCameraMtx;
    /* 0x15d0 */ VuMtx TargetMtx;
    /* 0x1610 */ VuMtx TargetMtx2;
    /* 0x1650 */ VuMtx TargetMtxLego;
    /* 0x1690 */ VuMtx WeaponTargetMtx;
    /* 0x16d0 */ VuMtx AutoStraffeMtx;
    /* 0x1710 */ VuMtx UseCamMtx;
    /* 0x1750 */ VuVec CameraOffset;
    /* 0x1760 */ VuVec ForcedDirection;
    /* 0x1770 */ VuVec ForcedVelocity;
    /* 0x1780 */ VuVec Resolved;
    /* 0x1790 */ VuVec MegaJumpVelocity;
    /* 0x17a0 */ VuVec ZoomTargetVec;
    /* 0x17b0 */ VuVec VortexJumpTarget;
    /* 0x17c0 */ VuVec VortexJumpStage2;
    /* 0x17d0 */ int VortexJumping;
    /* 0x17d4 */ float VortexScale;
    /* 0x17d8 */ int VortexAnim;
    /* 0x17dc */ bh_intptr_t ZoomTargetId;
    /* 0x17e0 */ int FullClimbMode;
    /* 0x17e4 */ int ClimbStrafeMode;
    /* 0x17e8 */ int ClimbStrafeSplineLookAhead;
    /* 0x17ec */ float ClimbWallModeEnterTimer;
    GenWeapon *Weapon[7];
    char pad_180c[4];
    /* 0x1810 */ PREDICTIONDATA PredictionData[32];
    /* 0x1e10 */ float PredictionStep;
    /* 0x1e14 */ int PredictionStart;
    /* 0x1e18 */ float ErroredInputTimer;
    /* 0x1e1c */ float CurrentTargetTime;
    /* 0x1e20 */ float TargetNotPressedTime;
    /* 0x1e24 */ float TargetHeldTime;
    /* 0x1e28 */ float ZoomTargetDistZ;
    /* 0x1e2c */ float StraffeScale;
    /* 0x1e30 */ int StrafeOn;
    /* 0x1e34 */ unsigned char JustJumpHeld;
    /* 0x1e35 */ unsigned char JustCrouched;
    /* 0x1e36 */ unsigned char CrouchAimMode;
    /* 0x1e37 */ unsigned char GlideMode;
    /* 0x1e38 */ unsigned char TargetLocked;
    /* 0x1e39 */ unsigned char FreeLookMode;
    /* 0x1e3a */ unsigned char NextFreeLookMode;
    /* 0x1e3b */ unsigned char JustEnteredFreeLook;
    /* 0x1e3c */ float FreeLookScale;
    /* 0x1e40 */ float MasterFreeLookScale;
    /* 0x1e44 */ float DestMasterFreeLookScale;
    /* 0x1e48 */ short AngX;
    /* 0x1e4a */ short Pad;
    /* 0x1e4c */ short LookFloorAngX;
    /* 0x1e4e */ short LookTargetsAngX;
    /* 0x1e50 */ short DeathCamAngX;
    /* 0x1e52 */ short DeathCamAngZ;
    /* 0x1e54 */ short MaxLookUp;
    /* 0x1e56 */ short MaxLookDown;
    /* 0x1e58 */ short AngOffX;
    /* 0x1e5a */ short AngOffY;
    /* 0x1e5c */ float ZoomLevel;
    /* 0x1e60 */ int TargetLookAngX;
    /* 0x1e64 */ bh_intptr_t SubTargetId;
    /* 0x1e68 */ int MegaJump;
    /* 0x1e6c */ float MegaJumpSafety1;
    /* 0x1e70 */ float MegaJumpSafety2;
    /* 0x1e74 */ int ZoomState;
    /* 0x1e78 */ float ZoomMagnification;
    /* 0x1e7c */ float ZoomLookScale;
    /* 0x1e80 */ float ZoomOutScale;
    /* 0x1e84 */ int SfxIdCollectLego;
    /* 0x1e88 */ int SfxIdCollectHealth;
    /* 0x1e8c */ int SfxIdCollectMask;
    /* 0x1e90 */ int SfxIdWearMask;
    /* 0x1e94 */ int SfxIdCollectSilverGold;
    /* 0x1e98 */ int SfxIdCollectBlue;
    /* 0x1e9c */ int SfxIdCollectHitCounter;
    /* 0x1ea0 */ int SfxIdCollectCanister;
    /* 0x1ea4 */ int SfxIdHeartBeat;
    /* 0x1ea8 */ int SfxIdGoldMode;
    /* 0x1eac */ int SfxIdLoseMask;
    /* 0x1eb0 */ int SfxIdDeath;
    /* 0x1eb4 */ int SfxIdCheckpoint;
    /* 0x1eb8 */ int ScopeOn;
    /* 0x1ebc */ float AngOffMomX;
    /* 0x1ec0 */ float AngOffMomY;
    /* 0x1ec4 */ float AngMomX;
    /* 0x1ec8 */ float AngMomY;
    /* 0x1ecc */ float TurnSpeedScale;
    /* 0x1ed0 */ bool bProcessOnFlag;
    /* 0x1ed4 */ int HurtSfxId;
    /* 0x1ed8 */ int OnDeathFlag;
    /* 0x1edc */ int JumpNow;
    /* 0x1ee0 */ int IsConstracting;
    /* 0x1ee4 */ int InFrontEnd;
    /* 0x1ee8 */ int ProhibitFire;
    MASKDATA TheMasks[7];
    /* 0x1f08 */ ANIMMASKDATA ClrAnmMasks[7];
    /* 0x1fb0 */ float mScrollOffset;

#ifdef __clang__
    struct TerrainCharacter *TerrChar() { return &TerrCharMem; }
#else
    struct TerrainCharacter *TerrChar() { return (struct TerrainCharacter *)((char *)this + 0x5f0); }
#endif
    void VortexJump(VuVec *JumpTo);
    void GetPredictedPosition(VuVec &pos, float delay, float amount);
    void CalcCameraMtx();
    void FreeWeaponsAndFace();
    void ProcessCharInst(gamepad_s *GamePad);
    void ProcessHealthBar();
    float GetHealthNormalised(int characterslot);
    void ProcessPrediction();
    void ProcessCrouchAim(gamepad_s *GPad);
    void TintWindowActivate();
    void ProcessLookLimits(gamepad_s *GPad);
    void ProcessFreeLook(gamepad_s *GPad);
    void ResetCharacterSlots();
    void ProcessMegaJump(gamepad_s *GPad);
    void ProcessRadiusChange(gamepad_s *GPad);
    int GetNextCharacterSlot();
    int GetPrevCharacterSlot();
    CHARACTERATTRIB *GetCharacterFromSlot(int Slot);
    int GetCharacterIndxFromSlot(int Slot);
    int HasCharacter(int Slot);
    int IsHUDRequired();
    float GetGoldPrice();
    void ZamorWindowActivate();
    void ActivateLetterbox(bool bActivate);
    void ActivateHUD(bool bActivate, bool SniperToo);
    void ForceLookAtTarget(bh_intptr_t TargetId);
    void RemoveTargetIdRef(bh_intptr_t Id);
    FPSPlayer(VARIPTR *Buffer, VARIPTR *BufferEnd);
    virtual ~FPSPlayer();
    virtual int RemoveDependancies(int DepType, bh_intptr_t Id);
    virtual void Process(gamepad_s *GamePad, NUPAD **Pad);
    virtual void ProcessEvenWhenPaused(gamepad_s *GamePad, NUPAD **Pad);
    virtual void Render(int Flags);
    virtual void PostFxRender(int Flags);
    virtual void Reset();
    virtual int CamInterest(char *Name, int LocalIndx) {
        return 0;
    }
    virtual int GetNumCamInterest() {
        return 0;
    }
    void ProcessHealthPulse();
    void ProcessContextMovement(gamepad_s *GPad);
    void OnDeath();
    void DropLegoPickups(int Quantity, int ZamorQuantity);
    weapattrib_s *GetCurrentWeaponAttrib();
    void TakeEdgeCollisionDamage();
    int PickupMask(int Id, int Flag);
    void ResetToCheckpoint(int Indx, int KeepMasks);
    void ResetToCheckpoint(char *Name, int KeepMasks);
    void ResetToMtx(struct numtx_s *Mtx);
    void SetHealth(float Health, int Flags);
    void SetPlayerToFinalPosition();
    void ProcessBossKill();
    void ProcessRecoil();
    void AddRecoil(int Type, float Amount, float ThreshHold);
    int CanIFireYet();
    void ProcessHitZone();
    void Jump();
    void ProcessMasks(gamepad_s *GamePad);
    void RotateMasksTo(int Character);
    void ProcessZoomDrift(gamepad_s *GPad);
    void ProcessWeapons(gamepad_s *GamePad);
    void ProcessCharacters(gamepad_s *GamePad);
    void ProcessCheckpoints(gamepad_s *GamePad);
    void UpdateTheMaskGivenChoice(int Character);
    void AddTheMask(int Character);
    void SetupCharacterFromSlot(int Slot);
    void InitCharacters(int SoftReset, VARIPTR *Buffer, VARIPTR *BufferEnd);
    void InitRadius();
    void SetupMasksFromCheckpoint(int Indx);
    void Initialise(int SoftReset, VARIPTR *Buffer, VARIPTR *BufferEnd);
    void ProcessGoldMode(gamepad_s *GamePad);
    void ProcessDeath(gamepad_s *GPad);
    void ProcessZoom(gamepad_s *GPad);
    void ProcessAbilityTrigger(gamepad_s *GamePad);
    void ProcessAutoLook(gamepad_s *GPad);
    void Terrain();
    void ProcessTarget(gamepad_s *GPad);
    void ProcessMove(gamepad_s *GPad);

    void PickupCounter(int CounterType, int Indx);
    int CalcRanking(int level_no);
};

#ifdef __clang__
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof" /* FPSPlayer isn't standard-layout; cl's layout is meant */
/* clang folds &((FPSPlayer *)0)->Target with the null pointer converted to Creature * first,
 * which stays null: the Creature subobject's offset (0x10) is lost. offsetof keeps it. */
typedef char chk_FPSPlayer_Target[BH_LAYOUT32(__builtin_offsetof(FPSPlayer, Target) == 0x890) ? 1 : -1];
typedef char chk_FPSPlayer_Hurt[BH_LAYOUT32(__builtin_offsetof(FPSPlayer, MaxHealth) == 0xb10) ? 1 : -1];
/* The terrain character, where TerrChar() and TerrMtx() found it by offset (cl's; they hold on i686). */
typedef char chk_FPSPlayer_TerrChar[BH_LAYOUT32(__builtin_offsetof(FPSPlayer, TerrCharMem) == 0x5f0) ? 1 : -1];
typedef char chk_FPSPlayer_TerrMtx[BH_LAYOUT32(__builtin_offsetof(FPSPlayer, TerrCharMem.Mtx) == 0x6b0) ? 1 : -1];
#pragma clang diagnostic pop
#else
typedef char chk_FPSPlayer_Target[(int)&((FPSPlayer *)0)->Target == 0x890 ? 1 : -1];
typedef char chk_FPSPlayer_Hurt[(int)&((FPSPlayer *)0)->MaxHealth == 0xb10 ? 1 : -1];
#endif

/* The player's terrain character, its matrix and its position, which the original's code finds at
 * fixed offsets of the player (0x5f0, 0x6b0, 0x6e0): by name in the port builds, cl's text under cl. */
#ifdef __clang__
#define FPSPLAYER_TERRCHAR(p) (&(p)->TerrCharMem)
#define FPSPLAYER_TERRMTX(p) (&(p)->TerrCharMem.Mtx)
#define FPSPLAYER_TERRPOS(p) ((VuVec *)&(p)->TerrCharMem.Mtx.m[3][0])
#else
#define FPSPLAYER_TERRCHAR(p) ((TerrainCharacter *)((char *)(p) + 0x5f0))
#define FPSPLAYER_TERRMTX(p) ((VuMtx *)((char *)(p) + 0x6b0))
#define FPSPLAYER_TERRPOS(p) ((VuVec *)((char *)(p) + 0x6e0))
#endif

/* The player's creature, its Creature base (cl's + 0x10), with no null test (the original tests where it needs
 * to): a reference's cast in the port builds; cl's offset under cl, where the cast tests the pointer for null. */
#ifdef __clang__
#define FPSPLAYER_CREATURE(p) (&static_cast<Creature &>(*(p)))
#else
#define FPSPLAYER_CREATURE(p) ((Creature *)((char *)(p) + 0x10))
#endif

#endif
