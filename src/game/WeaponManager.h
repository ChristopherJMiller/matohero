#ifndef WEAPONMANAGER_H
#define WEAPONMANAGER_H

extern "C" {
#include "nutypes.h"
#include "numath.h"
#include "nugscn.h"
#include "nuspecial.h"
#include "nufpar.h"
}
#include <string.h>
#include "DynoSDK/VuVec.h"
#include "things.h"

/* game/WeaponManager.cpp (PS2: Bionicle.ps2/WeaponManager.cpp): the bullet pool, the
 * bullet definitions read from the weapon config, and the per-frame bullet movement and
 * hits. Names and layouts are the PS2's (orig/ps2proto/stdump/types.h); the PC's offsets
 * are the same (its vtable pointer comes first, as the PS2 dump shows it). */

struct TargetInfo;
struct RayResult;
struct Geom;

/* One kind of bullet, as the weapon config describes it (0x15c bytes). */
struct bulletdef_s {
    /* 0x000 */ char *Name;
    /* 0x004 */ char *ObjName;
    /* 0x008 */ char *TendrilMtlName;
    /* 0x00c */ char *TrailParticleName[3];
    /* 0x018 */ char *BeamVfxName;
    /* 0x01c */ char *BeamParticleName;
    /* 0x020 */ char *HitParticleName;
    /* 0x024 */ char *HitPartName;
    /* 0x028 */ char *MuzzleVfxName;
    /* 0x02c */ char *DetonateVfxName;
    /* 0x030 */ char *DetonateSfxName;
    /* 0x034 */ char *FireSfxName;
    /* 0x038 */ char *OnSfxName;
    /* 0x03c */ char *OffSfxName;
    /* 0x040 */ char *BounceSfxName;
    /* 0x044 */ char *ShockWaveName;
    /* 0x048 */ char *AttachedParticleName;
    /* 0x04c */ int NumTrailParticles;
    /* 0x050 */ NUHSPECIAL Object;
    /* 0x05c */ int TrailParticle[3];
    /* 0x068 */ int BeamVfx;
    /* 0x06c */ int BeamParticle;
    /* 0x070 */ int HitParticle;
    /* 0x074 */ int HitPart;
    /* 0x078 */ int MuzzleVfx;
    /* 0x07c */ int DetonateVfx;
    /* 0x080 */ int DetonateSfx;
    /* 0x084 */ int FireSfx;
    /* 0x088 */ int OnSfx;
    /* 0x08c */ int OffSfx;
    /* 0x090 */ int BounceSfx;
    /* 0x094 */ int ShockWave;
    /* 0x098 */ int InstantFire;
    /* 0x09c */ int TendrilMtlIndx;
    /* 0x0a0 */ int TendrilMtl;
    /* 0x0a4 */ int Lego;
    /* 0x0a8 */ int AttachedParticle;
    /* 0x0ac */ float AttachedParticleBehindDist;
    /* 0x0b0 */ int DetonateMode;
    /* 0x0b4 */ float Speed;
    /* 0x0b8 */ float Range;
    /* 0x0bc */ float Deflection;
    /* 0x0c0 */ float Damage;
    /* 0x0c4 */ float DamageAtRange;
    /* 0x0c8 */ float DamageDistScale;
    /* 0x0cc */ unsigned int DamageFlags;
    /* 0x0d0 */ float EffectStepSize;
    /* 0x0d4 */ float EffectStepSizeIncScale;
    /* 0x0d8 */ float LightRadius;
    /* 0x0dc */ int LightColour;
    /* 0x0e0 */ int LightBlend;
    /* 0x0e4 */ int PlasmaVfx;
    /* 0x0e8 */ char *PlasmaVfxName;
    /* 0x0ec */ float PlasmaRippleScale;
    /* 0x0f0 */ float PlasmaPulsateScale;
    /* 0x0f4 */ float BeamParticleOffset;
    /* 0x0f8 */ float BeamParticleWobble;
    /* 0x0fc */ NUANG BeamParticleAng;
    /* 0x100 */ NUANG BeamParticleRotate;
    /* 0x104 */ int Electric;
    /* 0x108 */ float ElecSizeW;
    /* 0x10c */ float ElecSizeL;
    /* 0x110 */ float ElecWibbleAmt;
    /* 0x114 */ float ElecArcSize;
    /* 0x118 */ float ErraticSpinSpeed;
    /* 0x11c */ float ErraticDist;
    /* 0x120 */ float BeamSpeed;
    /* 0x124 */ float BeamSpacing;
    /* 0x128 */ float BeamAmp;
    /* 0x12c */ float BeamAmpSpeed;
    /* 0x130 */ float BeamAmpScale;
    /* 0x134 */ float BeamFlickerOnBase;
    /* 0x138 */ float BeamFlickerOnSpread;
    /* 0x13c */ float BeamFlickerOffBase;
    /* 0x140 */ float BeamFlickerOffSpread;
    /* 0x144 */ float Gravity;
    /* 0x148 */ float ImpulseStrength;
    /* 0x14c */ float RecoilImpulse;
    /* 0x150 */ float GroundHugTolerance;
    /* 0x154:0 */ short GroundHugging : 1;
    /* 0x154:1 */ short unused : 15;
    /* 0x158 */ int Motion;
};
typedef bulletdef_s BULLETDEF;

/* One bullet in flight (0x120 bytes). */
struct bullet_s {
    /* 0x000 */ VuMtx ErraticMtx;
    /* 0x040 */ VuMtx Mtx;
    /* 0x080 */ VuMtx ReflectionMtx;
    /* 0x0c0 */ VuVec RayDir;
    /* 0x0d0 */ NUHSPECIAL *Obj;
    /* 0x0d4 */ short Type;
    /* 0x0d6 */ char Active;
    /* 0x0d7 */ char ColourId;
    /* 0x0d8 */ float GroundHugDropDist;
    /* 0x0dc */ float Speed;
    /* 0x0e0 */ BULLETDEF *Def;
    /* 0x0e4 */ char RequiresReflection;
    /* 0x0e5 */ char JustHitGround;
    /* 0x0e6 */ short shortPad;
    /* 0x0e8 */ float Radius;
    /* 0x0ec */ float Life;
    /* 0x0f0 */ float HitGroundTimer;
    /* 0x0f4 */ float GroundY;
    /* 0x0f8 */ float Damage;
    /* 0x0fc */ float ETA;
    /* 0x100 */ TargetInfo *Owner;
    /* 0x104 */ TargetInfo *Target;
    /* 0x108 */ int AttachedParticleHandle;
    /* 0x10c */ int AttachedReflectedParticleHandle;
    /* 0x110 */ int Flags;
    /* 0x114 */ int BulletIndx;
    /* 0x118 */ int DetonateImmediately;
};
typedef bullet_s BULLET;

/* An emitter special the weapons draw their effects from (PS2: AmmoType, 0x10). */
struct AmmoType {
    int Type;
    NUHSPECIAL Special;
};

/* The water weapon's arc (WaterWeaponArc.cpp; a Thing of 0x1d60 bytes, only what the manager
 * uses). Declared with the PC vtable's slot numbers: 4 RemoveDependancies, 5 Process,
 * 19 Render(). */
struct gamepad_s;
extern VARIPTR *DAT_0064ecd0;
struct WaterWeaponArc {
    WaterWeaponArc(VARIPTR *Buffer, VARIPTR *BufferEnd);
    virtual ~WaterWeaponArc();
    virtual void Slot1();
    virtual void Slot2();
    virtual void Slot3();
    virtual int RemoveDependancies(int DepType, int Id);
    virtual void Process(gamepad_s *GamePad, NUPAD **Pad);
    virtual void Slot6();
    virtual void Slot7();
    virtual void Slot8();
    virtual void Slot9();
    virtual void Slot10();
    virtual void Slot11();
    virtual void Slot12();
    virtual void Slot13();
    virtual void Slot14();
    virtual void Slot15();
    virtual void Slot16();
    virtual void Slot17();
    virtual void Slot18();
    virtual void Render();
    char Data[0x1d5c];

    /* Taken from the level's buffer, 16-byte aligned and cleared. */
    static void *operator new(size_t size) {
        void *mem;

        mem = (void *)((DAT_0064ecd0->intaddr + 0xf) & 0xfffffff0);
        DAT_0064ecd0->intaddr = (DAT_0064ecd0->intaddr + 0xf) & 0xfffffff0;
        DAT_0064ecd0->intaddr += size;
        DAT_0064ecd0->intaddr = (DAT_0064ecd0->intaddr + 0xf) & 0xfffffff0;
        memset(mem, 0, size);
        return mem;
    }
    static void operator delete(void *mem) {
    }
};

struct WeaponManager;
extern WeaponManager *TheWeaponManager;

struct WeaponManager : Thing {
    /* 0x008 */ int m_NumAmmoTypes;
    /* 0x00c */ AmmoType m_AmmoTypes[32];
    /* 0x20c */ int m_NumEmitters;
    /* 0x210 */ NUHSPECIAL m_Emitters[32];
    /* 0x390 */ BULLET Bullets[128];
    /* 0x9390 */ float m_ShortenImpactPosDist;
    /* 0x9394 */ WaterWeaponArc *mpElecWpnArc;
    /* 0x9398 */ int LegoIndx;
    /* 0x939c */ int LaserMtlCount;
    /* 0x93a0 */ int BulletIndxCount;

    static BULLETDEF BulletDefs[140];
    static int NumBulletTypes;

    WeaponManager(VARIPTR *Buffer, VARIPTR *BufferEnd);
    virtual ~WeaponManager();
    virtual void ExitLevel(leveldata_s *Lev, int Completed);
    virtual int RemoveDependancies(int DepType, int Id);
    virtual void Process(gamepad_s *GamePad, NUPAD **Pad);
    virtual void Render(int Flags);
    virtual void PostRender(int Flags);
    virtual void Reset();
    void Initialise();
    void ProcessBullets();
    void RenderBullets();
    Geom *BulletComplexMove(BULLET *Bullet, float &ToFi, RayResult &Result, VuVec &NewPos);
    Geom *BulletBrutakaSword(BULLET *Bullet, float &ToFi, RayResult &Result, VuVec &NewPos);
    void DrawWeaponEffect(BULLETDEF *BulletDef, VuVec *source_pos, VuVec *target_pos);
    BULLET *GetFreeBullet();
    BULLET *FireBullet(int BulletType, VuVec &StartPos, VuVec &RayDir, TargetInfo *Owner, TargetInfo *Target, float Speed, float Damage, int Flags);
    BULLETDEF *GetBulletDef(int BulletType);
    int FindBulletType(char *Name);
};

int DamageGetSourceFlags(TargetInfo *Owner);
unsigned int GetDamageType(struct nufpar_s *Fp); /* reads the damage type names of a config line */

/* Request the cutscenes a bullet's effects need (0x42e2b0, 0x42e350; not decompiled yet). */
void LoadBulletCutscenes(BULLETDEF *Bullet, int Slot, VARIPTR *Buffer, VARIPTR *End);
void LoadBulletNameCutscenes(char *Name, int Mode, int Slot, VARIPTR *Buffer, VARIPTR *End);

#endif
