#ifndef PLAYER_H
#define PLAYER_H

extern "C" {
#include "nutypes.h"
#include "numtl.h"
}
#include "DynoSDK/VuVec.h"

/* game/player.cpp: the player (PS2: Bionicle.ps2/player.cpp, FPSPlayer: Thing, Creature).
 * Names are the PS2 prototype's (orig/ps2proto/stdump/types.h); offsets are the PC's. The
 * PC object starts with the vtable at 0x5d5498 (Thing, then the Creature up to ~0xf50; its
 * Pos is at 0x6e0) and its offsets are the PS2's plus 0x10 from GoldModePrice (0x1160 on the
 * PS2) to the weapons (0x17f0); the PC's TheMasks is at 0x1eec. Only fields the code
 * touches are spelled out, the rest is padding. */

class GUIWindow;
class GUIIcon;
struct FaceInfo;
struct TargetInfo;
struct abilitytrigger_s;
struct GenWeapon;
struct weapattrib_s;
struct PUZZLESEGMENT;

/* One character's attributes (PS2: characterattrib_s, 0x690 bytes; the PC's is the same).
 * The table of them is DAT_0063a7c0. */
struct characterattrib_s {
    int Type;
    char *Name;
    char pad_008[0x690 - 8];
};
typedef characterattrib_s CHARACTERATTRIB;

struct MASKDATA {
    int character;
};

struct FPSPlayer {
    char pad_000[0x690];
    unsigned int unk690 : 2;
    unsigned int ClimbWallMode : 1;
    char pad_694[0x6e0 - 0x694];
    VuVec Pos;
    char pad_6f0[0x1160 - 0x6f0];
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
    /* 0x1260 */ int JumpTargetId;
    /* 0x1264 */ int ForcedTargetId;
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
    /* 0x1330 */ abilitytrigger_s *CurrentAbilityTrigger;
    /* 0x1334 */ abilitytrigger_s *ClimbAbilityTrigger;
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
    /* 0x1410 */ int CurrentTargetId;
    /* 0x1414 */ int UseTargetId;
    /* 0x1418 */ int FireTargetId;
    /* 0x141c */ float FireTargetTimer;
    /* 0x1420 */ int LastTargetId;
    /* 0x1424 */ int SniperTargetId;
    /* 0x1428 */ int LegoTargetId;
    /* 0x142c */ float LegoTargetTimer;
    /* 0x1430 */ int AbilityTargetId;
    /* 0x1434 */ int LockedToLego;
    /* 0x1438 */ int IncidentalTargetId;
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
    /* 0x17dc */ int ZoomTargetId;
    /* 0x17e0 */ int FullClimbMode;
    /* 0x17e4 */ int ClimbStrafeMode;
    /* 0x17e8 */ int ClimbStrafeSplineLookAhead;
    /* 0x17ec */ float ClimbWallModeEnterTimer;
    GenWeapon *Weapon[7];
    char pad_180c[0x1eec - 0x180c];
    MASKDATA TheMasks[7];

    CHARACTERATTRIB *GetCharacterFromSlot(int Slot);
    int GetCharacterIndxFromSlot(int Slot);
    int HasCharacter(int Slot);
    int IsHUDRequired();
    float GetGoldPrice();
    void ZamorWindowActivate();
    void ActivateLetterbox(bool bActivate);
    void ForceLookAtTarget(int TargetId);
    weapattrib_s *GetCurrentWeaponAttrib();
    void TakeEdgeCollisionDamage();
    void PickupMask(int Id, int Flag);
    void Func_499040(int Id, int Flag);
    void ResetToMtx(struct numtx_s *Mtx);
    void SetHealth(float Health, int Flags);
};

#endif
