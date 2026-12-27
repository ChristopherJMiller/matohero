#ifndef EFFECTSMGR_H
#define EFFECTSMGR_H

extern "C" {
#include "nutypes.h"
#include "numath.h"
#include "nugscn.h"
#include "nuspecial.h"
#include "numtl.h"
}
#include <string.h>
#include "DynoSDK/VuVec.h"
#include "things.h"
#include "lev.h"
#include "support.h"

extern "C" {
#include "nurand.h"
}

/* game/effectsmgr.cpp (PC 0x42dad0-0x42f750; PS2: Bionicle.ps2/effectsmgr.cpp): the effects
 * manager (instance TheEffectsManager, 0x64d410): the general scene's lego and
 * achievement objects, the effect materials, the part pages, the weapon VFX load list, and
 * the beam effects (plasma, squiggles). Names and layouts are the PS2 prototype's
 * (orig/ps2proto/stdump/types.h); the PC's NUHSPECIAL is 12 bytes and its vtable pointer
 * comes first, so the members are 0x70 lower than the PS2's from SquigMgr on. */

struct bulletdef_s;
struct leveldata_s;
struct instNUGCUTSCENE_s;
struct gamepad_s;
struct EffectsManager;

/* The level buffer's bump pointer (a stub global, gamesys.h's type). */
extern VARIPTR *DAT_0064ecd0;

/* One bullet beam (PS2: Squiggle; 0x70 bytes). */
struct Squiggle {
    /* 0x00 */ VuVec A;
    /* 0x10 */ VuVec B;
    /* 0x20 */ bh_intptr_t UniqueId;
    /* 0x24 */ int iMtl;
    /* 0x28 */ float InitValidTime;
    /* 0x2c */ float ValidTime;
    /* 0x30 */ float Rotations;
    /* 0x34 */ float RotationOffsVal;
    /* 0x38 */ float fRandomLife;
    /* 0x3c */ unsigned int bRandomStateOn : 1;
    /* 0x40 */ float ElecSizeW;
    /* 0x44 */ float ElecSizeL;
    /* 0x48 */ float ElecWibbleAmt;
    /* 0x4c */ float ElecArcSize;
    /* 0x50 */ float BeamSpeed;
    /* 0x54 */ float BeamAmp;
    /* 0x58 */ float BeamAmpSpeed;
    /* 0x5c */ float BeamAmpScale;
    /* 0x60 */ float BeamFlickerOnBase;
    /* 0x64 */ float BeamFlickerOnSpread;
    /* 0x68 */ float BeamFlickerOffBase;
    /* 0x6c */ float BeamFlickerOffSpread;

    /* The PC build inlines Reset where it is called. */
    void Reset() {
        ValidTime = 0.0f;
        InitValidTime = 0.0f;
    }
    float GetRandomTime() {
        if (bRandomStateOn) {
            return NuRandFloat() * BeamFlickerOnSpread + BeamFlickerOnBase;
        }
        return NuRandFloat() * BeamFlickerOffSpread + BeamFlickerOffBase;
    }
    void Init(bh_intptr_t _UniqueId, VuVec &_A, VuVec &_B, bulletdef_s *pDef, float _ValidTime);
    void Update(VuVec &_A, VuVec &_B, float _ValidTime);
    void Process();
    void Render();
};

/* The bullet beams (PS2: SquiggleMgr, 0x380; at 0x1960 in the PC's EffectsManager, 0x19d0
 * on the PS2). */
struct SquiggleMgr {
    /* 0x000 */ Squiggle Squiggles[8];

    int Add(bh_intptr_t UniqueId, int &Indx, VuVec &A, VuVec &B, bulletdef_s *pDef, float fValidTime);
    void BeginLevel(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End);
    void Process();
    void Render();
    void Reset();
};

struct PlasmaMgr;

/* One plasma beam (PS2: Plasma; 0x2e0 bytes there, 0x2d4 on the PC: its matrices come at
 * 0x14). */
struct Plasma {
    /* 0x000 */ int m_PlasmaVfxHandle;
    /* 0x004 */ int m_PlasmaVfxUpdated;
    /* 0x008 */ int UniqueId;
    /* 0x00c */ float ValidTime;
    /* 0x010 */ PlasmaMgr *Mgr;
    /* 0x014 */ NUMTX plasma_mtx[11];

    Plasma() {
        m_PlasmaVfxHandle = -1;
        m_PlasmaVfxUpdated = 0;
        Mgr = 0;
    }
    int IsPlasmaCutscene(instNUGCUTSCENE_s *icut);
    /* Inlined by the PC build (the PS2 has it out of line). */
    int GetPlasmaJointMatrices(int num_joints, NUMTX **xmtx) {
        if (num_joints < 11) {
            *xmtx = plasma_mtx;
            return num_joints;
        }
        return 0;
    }
};

/* The plasma beams (PS2: PlasmaMgr; 0x171c bytes on the PC). */
struct PlasmaMgr {
    /* 0x0000 */ NUANG m_PlasmaSineRotation;
    /* 0x0004 */ NUANG m_PlasmaSineRotationSlow;
    /* 0x0008 */ float m_PlasmaSinePhase[12];
    /* 0x0038 */ float m_PlasmaSinePhaseSlow;
    /* 0x003c */ float m_PlasmaSinePhaseFast;
    /* 0x0040 */ Plasma Plasma_instances[8];
    /* 0x16e0 */ float m_BeamWidthScale;
    /* 0x16e4 */ bulletdef_s *m_PlasmaBulletDef;
    /* 0x16e8 */ int m_Ripple[6];
    /* 0x1700 */ int m_RippleVfxId[6];
    /* 0x1718 */ float m_RippleTimer;

    PlasmaMgr();
    int IsPlasmaCutscene(instNUGCUTSCENE_s *icut);
    int GetPlasmaJointMatrices(int plasma, int num_joints, NUMTX **xmtx);
    void Process();
    void Reset();
};

/* One pending request for a weapon's effects cutscenes (PS2: VFXCUTLIST; 0x18 bytes). */
enum VFXLoadType {
    VFX_LOAD_VFX = 0,
    VFX_LOAD_BULLET = 1,
    VFX_LOAD_BULLETNAME = 2
};

struct VFXCUTLIST {
    /* 0x00 */ union {
        bulletdef_s *bulDef;
        char *name;
        int vfx;
    };
    /* 0x04 */ char type;
    /* 0x08 */ VARIPTR *BuffPtr;
    /* 0x0c */ VARIPTR *BuffEnd;
    /* 0x10 */ char playerCutscene;
    /* 0x14 */ VFXCUTLIST *next;
};

// VTABLE: BIONICLE 0x5ca160
struct EffectsManager : Thing {
    /* 0x008 */ NUHSPECIAL AchievementObj[5];
    /* 0x044 */ NUHSPECIAL LegoObj[35];
    /* 0x1e8 */ NUHSPECIAL ShieldObj;
    /* 0x1f4 */ NUMTL *EffectMtl[10];
    /* 0x21c */ NUGSCN *GeneralScene;
    /* 0x220 */ int GeneralPartPage;
    /* 0x224 */ int LevelPartPage;
    /* 0x228 */ int PartId[4];
    /* 0x238 */ NUHSPECIAL LaserEyeObj;
    /* 0x244 */ PlasmaMgr PlasMgr;
    /* 0x1960 */ SquiggleMgr SquigMgr;
    /* 0x1ce0 */ int ParticlePage;
    /* 0x1ce4 */ int GrassPage;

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

    EffectsManager();

    static NAMEID PartNames[4];
    static VFXCUTLIST *VFXLoadList;
    static RIGIDEXPLOSION *RigidExplosion;

    virtual void BeginLevel(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End);
    virtual void ExitLevel(leveldata_s *Lev, int Completed);
    virtual void Process(gamepad_s *GamePad, NUPAD **Pad);
    virtual void ProcessEvenWhenPaused(gamepad_s *GamePad, NUPAD **Pad);
    virtual void PostRender(int Flags);
    virtual void Slot30();
    virtual void Reset();

    int GetPartDebris(char *Name);
    int GetPartDebrisPageOnly(char *Name, int Page);
    void AddPartDebris(int Type, VuVec *Pos);
    void InitPartIds();
    void InitLegoObj();
    void InitEffectMtl(NUMTL *mtl);
    void InitEffectMtls();
    void AddRigidObj();
    void LoadEffectsData(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End);
    void LoadGrassFile();
    void LoadWeaponVFXCutscenes();
    static void AddtoWeaponVFXLoadList(bulletdef_s *buldef, char slot, VARIPTR *ptr, VARIPTR *end);
    static void AddtoWeaponVFXLoadList(char *name, char type, char slot, VARIPTR *ptr, VARIPTR *end);
};

typedef char check_EffectsManager_AchievementObj[BH_LAYOUT32((int)&((EffectsManager *)0)->AchievementObj == 0x8) ? 1 : -1];
typedef char check_EffectsManager_LegoObj[BH_LAYOUT32((int)&((EffectsManager *)0)->LegoObj == 0x44) ? 1 : -1];
typedef char check_EffectsManager_ShieldObj[BH_LAYOUT32((int)&((EffectsManager *)0)->ShieldObj == 0x1e8) ? 1 : -1];
typedef char check_EffectsManager_EffectMtl[BH_LAYOUT32((int)&((EffectsManager *)0)->EffectMtl == 0x1f4) ? 1 : -1];
typedef char check_EffectsManager_GeneralScene[BH_LAYOUT32((int)&((EffectsManager *)0)->GeneralScene == 0x21c) ? 1 : -1];
typedef char check_EffectsManager_PartId[BH_LAYOUT32((int)&((EffectsManager *)0)->PartId == 0x228) ? 1 : -1];
typedef char check_EffectsManager_LaserEyeObj[BH_LAYOUT32((int)&((EffectsManager *)0)->LaserEyeObj == 0x238) ? 1 : -1];
typedef char check_EffectsManager_PlasMgr[BH_LAYOUT32((int)&((EffectsManager *)0)->PlasMgr == 0x244) ? 1 : -1];
typedef char check_EffectsManager_SquigMgr[BH_LAYOUT32((int)&((EffectsManager *)0)->SquigMgr == 0x1960) ? 1 : -1];
typedef char check_EffectsManager_ParticlePage[BH_LAYOUT32((int)&((EffectsManager *)0)->ParticlePage == 0x1ce0) ? 1 : -1];
typedef char check_PlasmaMgr_Plasma[(int)&((PlasmaMgr *)0)->Plasma_instances == 0x40 ? 1 : -1];
typedef char check_PlasmaMgr_Ripple[BH_LAYOUT32((int)&((PlasmaMgr *)0)->m_Ripple == 0x16e8) ? 1 : -1];
typedef char check_Plasma_size[BH_LAYOUT32(sizeof(Plasma) == 0x2d4) ? 1 : -1];
typedef char check_Squiggle_size[BH_LAYOUT32(sizeof(Squiggle) == 0x70) ? 1 : -1];

extern EffectsManager *TheEffectsManager;

#endif
