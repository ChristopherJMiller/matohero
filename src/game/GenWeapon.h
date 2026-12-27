#ifndef GENWEAPON_H
#define GENWEAPON_H

extern "C" {
#include "nutypes.h"
#include "numath.h"
#include "nuspecial.h"
#include "rtl/rtl.h"
}
#include "charsys/charbase.h"
#include "DynoSDK/VuVec.h"
#include <string.h>

/* The level buffer's bump pointer (a stub global). */
extern VARIPTR *DAT_0064ecd0;

/* game/GenWeapon.cpp (PS2: Bionicle.ps2/GenWeapon.cpp): the player's weapon (one per
 * character slot, FPSPlayer::Weapon[7]). Names and layouts are the PS2's (orig/ps2proto/
 * stdump/types.h, GenWeapon 0x8e0 bytes); the PC's offsets are the same (no vtable), and
 * the object is allocated 0x8e0 bytes at a time. */

struct TargetInfo;
struct bullet_s;
struct chardef_s;
typedef chardef_s CHARDEF;
struct charinst_s;
struct numtx_s;

/* The attribute blocks of the resident data (PS2: the CHARACTERATTRIB's members; the PC's offsets
 * are the same: toy 0x8, face 0x260, spine 0x2a0, weapons 0x2b0 + level * 0x130). */
struct toyattrib_s {
    CHARDEF *CharDef;
    int Anim[149];
};
typedef toyattrib_s TOYATTRIB;
struct FACEATTRIB {
    CHARDEF *CharDef;
    int Anim[15];
};
struct SPINEATTRIB {
    CHARDEF *CharDef;
    int DefaultAnim;
};
/* A weapon's attributes, from the character's config (PS2: weapattrib_s, 0x130 bytes; the
 * same on the PC; three per character at +0x2b0 of characterattrib_s). */
struct weapattrib_s {
    /* 0x000 */ CHARDEF *CharDef;
    /* 0x004 */ int Anim[8];
    /* 0x024 */ char *BulletTypeName;
    /* 0x028 */ int BulletType;
    /* 0x030 */ VuVec ShoulderCamBase;
    /* 0x040 */ int WeaponAimType;
    /* 0x044 */ int RecoilType;
    /* 0x048 */ float RecoilValue;
    /* 0x04c */ float RecoilThresh;
    /* 0x050 */ int ControlledDetonate;
    /* 0x054 */ int DebouncedFire;
    /* 0x058 */ int NumCutscenes;
    /* 0x05c */ void *CutRefName;
    /* 0x060 */ void *CutsceneName;
    /* 0x064 */ void *SceneName;
    /* 0x068 */ void *CharacterName;
    /* 0x06c */ int NumMuzzleObj;
    /* 0x070 */ char *MuzzleObjName[3];
    /* 0x07c */ float MuzzleObjScale[3];
    /* 0x088 */ NUHSPECIAL MuzzleObj[3];
    /* 0x0ac */ float MuzzleAngDelta;
    /* 0x0b0 */ float MuzzleAngOffset;
    /* 0x0b4 */ float MuzzleFadeScale;
    /* 0x0b8 */ int NumMuzzleVfx;
    /* 0x0bc */ char *MuzzleVfxName[3];
    /* 0x0c8 */ int MuzzleVfx[3];
    /* 0x0d4 */ int NumMuzzlePtl;
    /* 0x0d8 */ char *MuzzlePtlName[3];
    /* 0x0e4 */ int MuzzlePtl[3];
    /* 0x0f0 */ char *MuzzleOffVfxName;
    /* 0x0f4 */ int MuzzleOffVfx;
    /* 0x0f8 */ int ShotsPerRound;
    /* 0x0fc */ float Magnify;
    /* 0x100 */ float Spread;
    /* 0x104 */ float NewFireDelay[2];
    /* 0x10c */ float FireInitialDelay;
    /* 0x110 */ float Hot;
    /* 0x114 */ float NewHeat[2];
    /* 0x11c */ float Cool;
    /* 0x120:0 */ int LegoWeapon : 1;
    /* 0x120:1 */ int Unused : 31;
    char pad_124[0x130 - 0x124];
};
typedef weapattrib_s WEAPATTRIB;

/* A weapon-attack effect slot (PS2: WPNATTACKINFO, 0x10). */
struct WPNATTACKINFO {
    /* 0x0 */ VuVec *PosA;
    /* 0x4 */ VuVec *PosB;
    /* 0x8 */ int iSquigID;
    /* 0xc:0 */ unsigned int MidEffect : 1;
};

/* An effect following a point of interest in the weapon's animation (PS2:
 * POI_TRACKING_EFFECT, 0x10). type: 1 = vfx, 2 = debris effect. */
struct POI_TRACKING_EFFECT {
    /* 0x0 */ int poi_id;
    /* 0x4 */ int fx_id;
    /* 0x8 */ int handle;
    /* 0xc:0 */ short type : 4;
    /* 0xc:4 */ short first_frame : 1;
    /* 0xc:5 */ short looping : 1;
    /* 0xc:6 */ short duration : 8;
    /* 0xd:6 */ short unused : 2;
};

/* The effect a DOEFFECT point of interest carries (PS2: WEAPONFX, 0x10; allocated from the
 * level's buffer when the animation's config is read). */
struct WEAPONFX {
    /* 0x0 */ char *name;
    /* 0x4 */ int id;
    /* 0x8:0 */ short type : 4;
    /* 0x8:4 */ short triggered : 1;
    /* 0x8:5 */ short disconnect : 1;
    /* 0x8:6 */ short looping : 1;
    /* 0x8:7 */ short pad : 9;
    /* 0xc */ int triggered_id;
};

/* The point of interest data of SNAPBEAM and DOTENDRIL (PS2: GENERICPOI). */
struct GENERICPOI {
    int iSlot;
};

struct GenWeapon {
    /* 0x000 */ VuMtx MuzzleLocalMtx;
    /* 0x040 */ TargetInfo *m_Self;
    /* 0x044 */ float m_NextFireTime;
    /* 0x048 */ int MuzzleIndx;
    /* 0x04c */ float MuzzleAlpha;
    /* 0x050 */ short MuzzleAngZ;
    /* 0x052 */ short DrawMuzzleIndx;
    /* 0x054 */ int MuzzlePOI;
    /* 0x058 */ int OutOfLegoSfx;
    /* 0x060 */ VuMtx WeaponBarrelLocatorRight;
    /* 0x0a0 */ VuMtx WeaponBarrelLocatorLeft;
    /* 0x0e0 */ int NumWeaponLocatorsFound;
    /* 0x0e4 */ float FireHeldTimer;
    /* 0x0e8 */ int poiElbowLeft;
    /* 0x0ec */ int poiElbowRight;
    /* 0x0f0 */ int poiSpinner;
    /* 0x0f4 */ POI_TRACKING_EFFECT poiTrackingFx[16];
    /* 0x200 */ VuMtx poiMtx[8];
    /* 0x400 */ VuMtx poiMtxLastFrame[8];
    /* 0x600 */ bullet_s *ControlledBullet;
    /* 0x604 */ int ControlledBulletIndx;
    /* 0x608 */ float ControlledBulletTime;
    /* 0x60c */ charinst_s *CharInst;
    /* 0x610 */ weapattrib_s *WeapAttrib;
    /* 0x614 */ RTLDATA RtlLights;
    /* 0x760 */ VuMtx DrawMtx;
    /* 0x7a0 */ VuMtx ElbowMtx;
    /* 0x7e0 */ VuMtx FirePositionMtx;
    /* 0x820 */ int FirePositionActive;
    /* 0x824 */ int FireState;
    /* 0x828 */ int WasDead;
    /* 0x82c */ int WasFiring;
    /* 0x830 */ WPNATTACKINFO mWpnSlot[4];
    /* 0x870 */ float TargetRange;
    /* 0x874 */ float TargetTime;
    /* 0x878 */ float TargetMagnification;
    /* 0x87c */ float TargetTurnScale;
    /* 0x880 */ float m_NewFireDelay[2];
    /* 0x888 */ int FireJustPressed;
    /* 0x88c */ int FirePressed;
    /* 0x890 */ int SquiggleIndx;
    /* 0x894 */ float Temperature;
    /* 0x898 */ int Overheated;
    /* 0x89c */ int Slot;
    /* 0x8a0 */ int Holstered;
    /* 0x8a4 */ int Selected;
    /* 0x8a8 */ int NumShotsPerRound;
    /* 0x8ac */ float Spread;
    /* 0x8b0 */ int ParticleEffect;
    /* 0x8b4 */ int HitParticleEffect;
    /* 0x8b8 */ float AnimFrame[8];
    /* 0x8d8 */ int AnimNum;
    char pad_8dc[4];

    /* Out of the level's buffer (16-byte aligned), zeroed when clear is set (see
     * BaseCamera::operator new). */
    static void *operator new(size_t size, int clear) {
        void *mem;

        mem = (void *)((DAT_0064ecd0->intaddr + 0xf) & ~(bh_uintptr_t)0xf);
        DAT_0064ecd0->intaddr = (DAT_0064ecd0->intaddr + 0xf) & ~(bh_uintptr_t)0xf;
        DAT_0064ecd0->intaddr += size;
        DAT_0064ecd0->intaddr = (DAT_0064ecd0->intaddr + 0xf) & ~(bh_uintptr_t)0xf;
        if (clear != 0) {
            memset(mem, 0, size);
        }
        return mem;
    }
    static void operator delete(void *mem) {
    }
    static void operator delete(void *mem, int clear) {
    }

    GenWeapon(int SlotIndx);
    void Reset();
    void Render();
    int RemoveDependancies(int DepType, bh_intptr_t Id);
    void LoadSfxForBullet(struct bulletdef_s *bullet);
    void InitWeapon(weapattrib_s *Attrib);
    void ProcessEvenWhenPaused(int Current);
    void ProcessFire();
    void SetAnim(int Anim, int Flags);
    void Animate();
    int Attack(int TriggerPressed, int CanIFire);
    int AddPoiTrackingEffect(int fx_id, int type, int poi_id, int looping);
    int KillPoiTrackingEffect(int fx_id, int type, int poi_id);
    void ProcessPoiTrackingEffects();
    void FlushPoiTrackingEffects();
    void Process(int Current);
    void UpdateLights();
    void PoiPlayerFire(NUMTX *lmtx, CHARANIMPOIINFO *poi);
    void PoiSnapBeam(NUMTX *lmtx, CHARANIMPOIINFO *poi);
    void PoiDoEffect(NUMTX *lmtx, CHARANIMPOIINFO *poi);
    void PoiTendril(NUMTX *lmtx, CHARANIMPOIINFO *poi);
    void PoiMoveMuzzle(NUMTX *lmtx, CHARANIMPOIINFO *poi);
    static void PoiPlayerFireCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi);
    static void PoiSnapBeamCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi);
    static void PoiDoEffectCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi);
    static void PoiTendrilCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi);
    static void PoiMoveMuzzleCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi);
    static void FixUpAnims(CHARDEF *cd);
};

void InitCharBaseWeapons();

typedef char check_genweapon_size[BH_LAYOUT32(sizeof(GenWeapon) == 0x8e0) ? 1 : -1];
#define GW_OFFSET(m, off) typedef char check_gw_##m[BH_LAYOUT32((int)&((GenWeapon *)0)->m == (off)) ? 1 : -1]
GW_OFFSET(MuzzlePOI, 0x54);
GW_OFFSET(poiTrackingFx, 0xf4);
GW_OFFSET(poiMtx, 0x200);
GW_OFFSET(poiMtxLastFrame, 0x400);
GW_OFFSET(ControlledBullet, 0x600);
GW_OFFSET(CharInst, 0x60c);
GW_OFFSET(RtlLights, 0x614);
GW_OFFSET(DrawMtx, 0x760);
GW_OFFSET(FirePositionMtx, 0x7e0);
GW_OFFSET(mWpnSlot, 0x830);
GW_OFFSET(TargetRange, 0x870);
GW_OFFSET(Slot, 0x89c);
GW_OFFSET(AnimNum, 0x8d8);

#endif
