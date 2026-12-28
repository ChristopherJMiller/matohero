#include "WeaponManager.h"
#include "gamesys.h"
#include "lev.h"
#include "player.h"
#include "scenemgr.h"
#include "cutscn.h"
#include "levelmgr.h"
#include "shootable.h"
#include "target.h"
#include "terrchar.h"
#include "Engine/DynoScene.h"
#include "Engine/RigidMass.h"
#include "DynoSDK/DynoTerrain.h"

extern "C" {
#include <string.h>
#include "nufpar.h"
#include "nustring.h"
#include "numem.h"
}
#include "support.h"
extern "C" {
#include "debris.h"
#include "gamelib/audio.h"
#include "vfx/vfx_sys.h"
#include "nuspecial.h"
#include "nutrig.h"
#include "numtx.h"
}

/* Other files' globals (placeholders in src/stubs/ under their addresses). */
extern char *DAT_006509e8; /* the level's data (leveldata_s) */
extern VARIPTR *DAT_0064ecd0;
extern FPSPlayer *DAT_00652cbc;
extern int gui_text_raised_65245c;
extern float FRAMETIME;
extern float CALCPOW_0_2f;
extern LevelManager *DAT_006517c0;
extern TargetManager *TheTargetManager;
extern int DAT_006a7138;
extern int DAT_006a713c;
extern VuVecData v000;
extern NUPAD *jpad[2];
/* The pad rumble call (empty on PC, folded into 0x5af030). */
#define PadRumble ((void (*)(NUPAD *, int, int, float, int))NuEmptyFolded)
extern VuVecData v010;
#define V010 (*(VuVec *)&v010)
void NuEmptyFolded();
/* The debug draw calls (empty on PC, folded into 0x5af030). */
#define DrawDebugSphere3 ((void (*)(VuVec *, float, int, int, int, int))NuEmptyFolded)
char *readcfgStringAlloc(char *String);
char *readcfgStringAllocBuff(char *String, VARIPTR *Buff, VARIPTR End);
extern VARIPTR *ParseBufferPtr;
extern VARIPTR ParseBufferEnd;
extern NAMEID VulnerableList[24];
extern NUFPCOMJMP cfgtab_WeaponStuff[3];
extern NUFPCOMJMP cfgtab_BulletDef[44];
extern NAMEID MotionList[3];
extern NAMEID DetonateModeList[4];

#define LEV ((leveldata_s *)DAT_006509e8)

// GLOBAL: BIONICLE 0x69b2e0
BULLETDEF WeaponManager::BulletDefs[140];
// GLOBAL: BIONICLE 0x6a7130
int WeaponManager::NumBulletTypes;

/* The weapon manager and the bullet definition the config reader is filling in. */
// GLOBAL: BIONICLE 0x6a7134
WeaponManager *TheWeaponManager;
// GLOBAL: BIONICLE 0x6a7140
BULLETDEF *BulletDef;

/* The emitter specials the level's scene may hold, and the ammo types' (zero-terminated). */
// GLOBAL: BIONICLE 0x6079c8
char *EmitterNames[11] = {
    // STRING: BIONICLE 0x5d8ec4
    "DYNO_BOX_3",
    // STRING: BIONICLE 0x5d8eb8
    "DYNO_BOX_4",
    // STRING: BIONICLE 0x5d8eac
    "DYNO_BOX_5",
    // STRING: BIONICLE 0x5d8ea0
    "DYNO_BOX_6",
    // STRING: BIONICLE 0x5d8e94
    "DYNO_BOX_7",
    // STRING: BIONICLE 0x5d8e88
    "DYNO_BOX_8",
    // STRING: BIONICLE 0x5d8e7c
    "DYNO_BOX_9",
    // STRING: BIONICLE 0x5d8e70
    "DYNO_BOX_10",
    // STRING: BIONICLE 0x5d8e64
    "DYNO_BOX_11",
    // STRING: BIONICLE 0x5d8e58
    "DYNO_BOX_12",
    0,
};

// GLOBAL: BIONICLE 0x6079f4
char *AmmoTypeNames[4] = {
    // STRING: BIONICLE 0x5d8e4c
    "power_red",
    // STRING: BIONICLE 0x5d8e40
    "power_brown",
    // STRING: BIONICLE 0x5d8e34
    "power_green",
    0,
};

/* The matrix rotations the PS2 inlines: statics here, each with its own copy and arguments in
 * registers (the matrix in eax, the angle in ecx). */
// FUNCTION: BIONICLE 0x4afeb0
static void RotateYStatic(NUMTX *pm0, NUANG a) {
    float cosy = NU_COS_LUT(a);
    float siny = NU_SIN_LUT(a);
    float _00 = pm0->_00;
    float _10 = pm0->_10;
    float _20 = pm0->_20;
    float _30 = pm0->_30;

    pm0->_00 = _00 * cosy + siny * pm0->_02;
    pm0->_02 = cosy * pm0->_02 - _00 * siny;
    pm0->_10 = _10 * cosy + siny * pm0->_12;
    pm0->_12 = cosy * pm0->_12 - _10 * siny;
    pm0->_20 = _20 * cosy + siny * pm0->_22;
    pm0->_22 = cosy * pm0->_22 - _20 * siny;
    pm0->_30 = _30 * cosy + siny * pm0->_32;
    pm0->_32 = cosy * pm0->_32 - _30 * siny;
}

// FUNCTION: BIONICLE 0x4aff70
static void RotateZStatic(NUMTX *pm0, NUANG a) {
    float cosz = NU_COS_LUT(a);
    float sinz = NU_SIN_LUT(a);
    float _00 = pm0->_00;
    float _10 = pm0->_10;
    float _20 = pm0->_20;
    float _30 = pm0->_30;

    pm0->_00 = _00 * cosz - sinz * pm0->_01;
    pm0->_01 = _00 * sinz + cosz * pm0->_01;
    pm0->_10 = _10 * cosz - sinz * pm0->_11;
    pm0->_11 = _10 * sinz + cosz * pm0->_11;
    pm0->_20 = _20 * cosz - sinz * pm0->_21;
    pm0->_30 = _30 * cosz - sinz * pm0->_31;
    pm0->_21 = _20 * sinz + pm0->_21 * cosz;
    pm0->_31 = sinz * _30 + pm0->_31 * cosz;
}

// FUNCTION: BIONICLE 0x4b0090
void WeaponManager::Initialise() {
    NUHSPECIAL Special;
    AmmoType *ammo;
    int i;

    for (i = 0; EmitterNames[i] != 0; i++) {
        if (NuSpecialFind(LEV->Scene, &Special, EmitterNames[i], 0) != 0 && m_NumAmmoTypes < 32) {
            ammo = &m_AmmoTypes[m_NumAmmoTypes++];
            ammo->Type = 0;
            ammo->Special = Special;
        }
    }
    i = 0;
    m_NumEmitters = 0;
    for (; AmmoTypeNames[i] != 0; i++) {
        m_NumEmitters += NuSpecialFindMulti(LEV->Scene, &m_Emitters[m_NumEmitters], AmmoTypeNames[i], 32 - m_NumEmitters, 0);
    }
}

// FUNCTION: BIONICLE 0x4b18d0
WeaponManager::WeaponManager(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    BULLETDEF *Def;
    int i;
    int j;

    Type = TT_WEAPONMANAGER;
    Initialise();
    TheWeaponManager = this;
    LaserMtlCount = 0;
    m_ShortenImpactPosDist = 0.3f;
    BulletIndxCount = 0;
    Def = BulletDefs;
    for (i = 0; i < NumBulletTypes; i++, Def++) {
        NuSpecialFind(TheEffectsManager->GeneralScene, &Def->Object, Def->ObjName, 0);
        for (j = 0; j < Def->NumTrailParticles; j++) {
            Def->TrailParticle[j] = LookupDebrisEffectPage(Def->TrailParticleName[j], 0);
        }
        Def->TendrilMtl = -1;
        Def->BeamParticle = LookupDebrisEffectPage(Def->BeamParticleName, 0);
        Def->HitParticle = LookupDebrisEffectPage(Def->HitParticleName, 0);
        Def->HitPart = TheEffectsManager->GetPartDebrisPageOnly(Def->HitPartName, 0);
        Def->BeamVfx = VFX_GetByName(Def->BeamVfxName);
        Def->MuzzleVfx = VFX_GetByName(Def->MuzzleVfxName);
        Def->PlasmaVfx = VFX_GetByName(Def->PlasmaVfxName);
        Def->DetonateVfx = VFX_GetByName(Def->DetonateVfxName);
        Def->DetonateSfx = GetSfxId(Def->DetonateSfxName);
        Def->FireSfx = GetSfxId(Def->FireSfxName);
        Def->OnSfx = GetSfxId(Def->OnSfxName);
        Def->OffSfx = GetSfxId(Def->OffSfxName);
        Def->BounceSfx = GetSfxId(Def->BounceSfxName);
        Def->ShockWave = SceneMgr->GetShockWaveId(Def->ShockWaveName);
        if (Def->ShockWaveName != 0) {
            Def->DamageFlags |= 0x1000000;
        }
        if (Def->AttachedParticleName != 0) {
            Def->AttachedParticle = LookupDebrisEffectPage(Def->AttachedParticleName, 0);
        }
    }
    mpElecWpnArc = new (1) WaterWeaponArc(Buffer, BufferEnd);
}

// SYNTHETIC: BIONICLE 0x4b1b10
// WeaponManager::`scalar deleting destructor'

// FUNCTION: BIONICLE 0x4b0030
WeaponManager::~WeaponManager() {
    TheWeaponManager = 0;
    if (mpElecWpnArc != 0) {
        delete mpElecWpnArc;
    }
}

// FUNCTION: BIONICLE 0x4b1b20
void WeaponManager::ExitLevel(leveldata_s *Lev, int Completed) {
    BULLET *Bullet;
    int i;

    Bullet = Bullets;
    for (i = 0; i < 128; i++) {
        if (Bullet->Active) {
            Bullet->Active = 0;
            if (Bullet->AttachedParticleHandle != -1) {
                DebFreeInstantly(&Bullet->AttachedParticleHandle);
            }
            if (Bullet->AttachedReflectedParticleHandle != -1) {
                DebFreeInstantly(&Bullet->AttachedReflectedParticleHandle);
            }
        }
        Bullet++;
    }
}

// FUNCTION: BIONICLE 0x4b1b70
void WeaponManager::ResetBullets() {
    BULLET *Bullet;
    int i;

    Bullet = Bullets;
    for (i = 0; i < 128; i++) {
        Bullet->Active = 0;
        if (Bullet->AttachedParticleHandle != -1) {
            DebFreeInstantly(&Bullet->AttachedParticleHandle);
        }
        if (Bullet->AttachedReflectedParticleHandle != -1) {
            DebFreeInstantly(&Bullet->AttachedReflectedParticleHandle);
        }
        Bullet++;
    }
}

// FUNCTION: BIONICLE 0x4b4490
void WeaponManager::Reset() {
    ResetBullets();
}

// FUNCTION: BIONICLE 0x4b0b40
int WeaponManager::RemoveDependancies(int DepType, bh_intptr_t Id) {
    BULLET *Bullet;
    int i;

    if (DepType == 1 && Id != 0) {
        Bullet = Bullets;
        for (i = 0; i < 128; i++) {
            if (Bullet->Active) {
                if (Id == (bh_intptr_t)Bullet->Owner) {
                    Bullet->Owner = 0;
                }
                if (Id == (bh_intptr_t)Bullet->Target) {
                    Bullet->Target = 0;
                }
            }
            Bullet++;
        }
        mpElecWpnArc->RemoveDependancies(1, Id);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4b4460
void WeaponManager::Process(gamepad_s *GamePad, NUPAD **Pad) {
    ProcessBullets();
}

// FUNCTION: BIONICLE 0x4b0ab0
void WeaponManager::Render(int Flags) {
    RenderBullets();
}

// FUNCTION: BIONICLE 0x4b0ac0
void WeaponManager::PostRender(int Flags) {
    if (mpElecWpnArc != 0) {
        mpElecWpnArc->Process(0, 0);
        if (mpElecWpnArc != 0) {
            mpElecWpnArc->Render();
        }
    }
}

// FUNCTION: BIONICLE 0x4b0650
void WeaponManager::RenderBullets() {
    BULLET *Bullet;
    int i;
    VuMtx mtx;
    VuVec Rel;

    Bullet = Bullets;
    for (i = 0; i < 128; i++, Bullet++) {
        if (!Bullet->Active) {
            continue;
        }
        if (Bullet->Def->GroundHugging) {
            mtx = Bullet->Mtx;
            mtx.m[3][1] = Bullet->GroundY;
            if (Bullet->Def->LightColour != 0 && gui_text_raised_65245c == 0) {
                DrawDebugSphere3((VuVec *)&mtx.m[3][0], Bullet->Def->LightRadius, Bullet->Def->LightColour, Bullet->Def->LightBlend, 0, 0);
            }
            Rel.x = mtx.m[3][0] - DAT_00652cbc->UseCamMtx.m[3][0];
            Rel.y = mtx.m[3][1] - DAT_00652cbc->UseCamMtx.m[3][1];
            Rel.z = mtx.m[3][2] - DAT_00652cbc->UseCamMtx.m[3][2];
            if ((theCutSceneManager->CutCameraInUseCount != 0 || theCutSceneManager->CutCameraScene != 0) && theCutSceneManager->CutCameraScene != 0) {
                NuVecSub((NUVEC *)&Rel, (NUVEC *)&mtx.m[3][0], (NUVEC *)&((instNUGCUTSCENE_s *)theCutSceneManager->CutCameraScene)->cutscene->cameras->cutcams[theCutSceneManager->CutCameraInUseCount].mtx._30);
            }
            Rel.y = 0.0f;
            NuVecNorm((NUVEC *)&mtx.m[2][0], (NUVEC *)&Rel);
            mtx.m[1][0] = v010.x;
            mtx.m[1][1] = v010.y;
            mtx.m[1][2] = v010.z;
            mtx.m[1][3] = v010.w;
            mtx.m[2][3] = 1.0f;
            NuVecCross((NUVEC *)&mtx.m[0][0], (NUVEC *)&mtx.m[1][0], (NUVEC *)&mtx.m[2][0]);
            TidyMtx(&mtx);
            if (Bullet->Obj != 0) {
                NuSpecialDrawAt(Bullet->Obj, (NUMTX *)&mtx);
                if (Bullet->RequiresReflection && !Bullet->Def->GroundHugging) {
                    NuSpecialDrawAt(Bullet->Obj, (NUMTX *)&Bullet->ReflectionMtx);
                }
            }
        } else {
            if (Bullet->Def->LightColour != 0 && gui_text_raised_65245c == 0) {
                DrawDebugSphere3((VuVec *)Bullet->Mtx.m[3], Bullet->Def->LightRadius, Bullet->Def->LightColour, Bullet->Def->LightBlend, 0, 0);
            }
            if (Bullet->Obj != 0) {
                NuSpecialDrawAt(Bullet->Obj, (NUMTX *)&Bullet->Mtx);
                if (Bullet->RequiresReflection && !Bullet->Def->GroundHugging) {
                    NuSpecialDrawAt(Bullet->Obj, (NUMTX *)&Bullet->ReflectionMtx);
                }
            }
        }
    }
}

/* VuVec::Magnitude, inlined (SSE inline assembly on PC; support.cpp has the same). */
__inline float VuVecLength(VuVec *v) {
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

/* Trail particle spacing along a beam: the step grows by StepMulScale * EffectStepSizeIncScale. */
// GLOBAL: BIONICLE 0x607ba0
float global_step_scale = 10.0f;
// GLOBAL: BIONICLE 0x607ba4
float global_step_mul_scale = 1.0f;

// FUNCTION: BIONICLE 0x4b08b0
void WeaponManager::DrawWeaponEffect(BULLETDEF *BulletDef, VuVec *source_pos, VuVec *target_pos) {
    VuVec ReflectionPos;
    int key;
    int i;

    key = -1;
    for (i = 0; i < BulletDef->NumTrailParticles; i++) {
        if (BulletDef->TrailParticle[i] != -1) {
            VuVec step = *target_pos - *source_pos;
            VuVec Pos;
            float stepmultiplier;
            float stepsize;
            float l;
            float t;

            l = VuVecLength(&step);
            stepmultiplier = global_step_mul_scale * BulletDef->EffectStepSizeIncScale;
            if (l > 0.0f) {
                stepsize = BulletDef->EffectStepSize / l * global_step_scale;
                t = 0.0f;
                do {
                    VuVecAddScale(&Pos, source_pos, &step, t);
                    for (i = 0; i < BulletDef->NumTrailParticles; i++) {
                        AddVariableShotDebrisEffect(BulletDef->TrailParticle[i], (NUVEC *)&Pos, 3, 0, 0);
                    }
                    stepsize = stepsize * stepmultiplier;
                    t += stepsize;
                } while (t < 1.0f);
            }
            break;
        }
    }
    if (BulletDef->HitParticle != -1) {
        AddFiniteShotDebrisEffect(&key, BulletDef->HitParticle, (NUVEC *)target_pos, 1);
        key = -1;
        if (DAT_006517c0->GetReflectionPos(*target_pos, ReflectionPos) != 0) {
            AddFiniteShotDebrisEffect(&key, BulletDef->HitParticle, (NUVEC *)&ReflectionPos, 1);
        }
    }
    if (BulletDef->HitPart != -1) {
        TheEffectsManager->AddPartDebris(BulletDef->HitPart, target_pos);
        if (DAT_006517c0->GetReflectionPos(*target_pos, ReflectionPos) != 0) {
            TheEffectsManager->AddPartDebris(BulletDef->HitPart, &ReflectionPos);
        }
    }
}

// FUNCTION: BIONICLE 0x4b0860
BULLET *WeaponManager::GetFreeBullet() {
    BULLET *b;
    int i;

    b = Bullets;
    for (i = 0; i < 128; i++, b++) {
        if (!b->Active) {
            return b;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4b0890
BULLETDEF *WeaponManager::GetBulletDef(int BulletType) {
    if (BulletType < 0) {
        return 0;
    }
    return &WeaponManager::BulletDefs[BulletType];
}

// FUNCTION: BIONICLE 0x4b0af0
int WeaponManager::FindBulletType(char *Name) {
    int i;

    if (Name) {
        for (i = 0; i < WeaponManager::NumBulletTypes; i++) {
            if (NuStrICmp(Name, WeaponManager::BulletDefs[i].Name) == 0) {
                return i;
            }
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4b0ba0
int DamageGetSourceFlags(TargetInfo *Owner) {
    if (Owner == CREATURE_TARGET(DAT_00652cbc)) {
        return 0x40000;
    }
    if (Owner) {
        return 0x20000;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4b0bd0
void DefineWeaponStuff(NUFPAR *Fp) {
    NuFParPushCom(Fp, cfgtab_WeaponStuff);
    NuFParGetWord(Fp);
}

// FUNCTION: BIONICLE 0x4b0bf0
static void xEndBullet(NUFPAR *Fp) {
    if (BulletDef->DamageAtRange >= 0.0f && BulletDef->Range > 0.0f) {
        BulletDef->DamageDistScale = (BulletDef->Damage - BulletDef->DamageAtRange) / BulletDef->Range;
    }
    NuFParPopCom(Fp);
    BulletDef = 0;
}

// FUNCTION: BIONICLE 0x4b0c50
static void xBulletObj(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    BulletDef->ObjName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x4b0c90
static void xBulletParticle(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    if (BulletDef->NumTrailParticles < 3) {
        BulletDef->TrailParticleName[BulletDef->NumTrailParticles] = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
        BulletDef->NumTrailParticles++;
    }
}

// FUNCTION: BIONICLE 0x4b0cf0
static void xBulletHitParticle(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    BulletDef->HitParticleName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x4b0d30
static void xBulletAttachedParticle(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    BulletDef->AttachedParticleName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    BulletDef->AttachedParticleBehindDist = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x4b0d80
static void xBulletHitPart(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    BulletDef->HitPartName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x4b0dc0
static void xBulletMuzzleVfx(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    BulletDef->MuzzleVfxName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x4b0e00
static void xBulletDetonateVfx(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    BulletDef->DetonateVfxName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x4b0e40
static void xBulletShockWave(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    BulletDef->ShockWaveName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x4b0e80
static void xBulletDetonateSfx(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    BulletDef->DetonateSfxName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x4b0ec0
static void xBulletFireSfx(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    BulletDef->FireSfxName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x4b0f00
static void xBulletOnSfx(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    BulletDef->OnSfxName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x4b0f40
static void xBulletOffSfx(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    BulletDef->OffSfxName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x4b0f80
static void xBulletBounceSfx(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    BulletDef->BounceSfxName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x4b0fc0
static void xBulletSpeed(NUFPAR *Fp) {
    BulletDef->Speed = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x4b0fe0
static void xBulletRange(NUFPAR *Fp) {
    BulletDef->Range = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x4b1000
static void xBulletDeflection(NUFPAR *Fp) {
    BulletDef->Deflection = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x4b1020
static void xBulletDamage(NUFPAR *Fp) {
    BulletDef->Damage = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x4b1040
static void xBulletDamageAtRange(NUFPAR *Fp) {
    BulletDef->DamageAtRange = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x4b1060
unsigned int GetDamageType(NUFPAR *Fp) {
    unsigned int Type;
    int Id;

    Type = 0;
    NuFParGetWord(Fp);
    while (Fp->wbuff[0] != '\0' && Fp->wbuff[0] != ';') {
        Id = ConvertNameToId(VulnerableList, Fp->wbuff);
        if (Id != -1) {
            Type |= Id;
        }
        NuFParGetWord(Fp);
    }
    return Type;
}

// FUNCTION: BIONICLE 0x4b10c0
static void xBulletGravity(NUFPAR *Fp) {
    BulletDef->Gravity = -NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x4b10e0
static void xBulletImpulseStrength(NUFPAR *Fp) {
    BulletDef->ImpulseStrength = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x4b1100
static void xBulletRecoilImpulse(NUFPAR *Fp) {
    BulletDef->RecoilImpulse = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x4b1120
static void xBulletStepSize(NUFPAR *Fp) {
    BulletDef->EffectStepSize = NuFParGetFloat(Fp);
    BulletDef->EffectStepSizeIncScale = NuFParGetFloat(Fp);
    if (BulletDef->EffectStepSizeIncScale == 0.0f) {
        BulletDef->EffectStepSizeIncScale = 1.0f;
    }
}

// FUNCTION: BIONICLE 0x4b1180
static void xBulletLightRadius(NUFPAR *Fp) {
    BulletDef->LightRadius = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x4b11a0
static void xBulletLightColour(NUFPAR *Fp) {
    int a, b, c, d;

    a = NuFParGetInt(Fp);
    b = NuFParGetInt(Fp);
    c = NuFParGetInt(Fp);
    d = NuFParGetInt(Fp);
    BulletDef->LightColour = ((((c & 0xff) | (d << 8)) << 8 | (b & 0xff)) << 8) | (a & 0xff);
}

// FUNCTION: BIONICLE 0x4b1200
static void xBulletLightBlend(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    if (NuStrIStr(Fp->wbuff, "ADD")) {
        BulletDef->LightBlend = 2;
    } else if (NuStrIStr(Fp->wbuff, "MOD")) {
        BulletDef->LightBlend = 1;
    } else if (NuStrIStr(Fp->wbuff, "SUB")) {
        BulletDef->LightBlend = 0;
    }
}

// FUNCTION: BIONICLE 0x4b1290
static void xBulletPlasma(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    BulletDef->PlasmaVfxName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    BulletDef->PlasmaRippleScale = NuFParGetFloat(Fp);
    BulletDef->PlasmaPulsateScale = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x4b12f0
static void xBulletNewBeam(NUFPAR *Fp) {
    BulletDef->Electric = 1;
    while (NuFParGetWord(Fp)) {
        // STRING: BIONICLE 0x5d8f9c
        if (NuStrICmp(Fp->wbuff, "speed") == 0) {
            BulletDef->BeamSpeed = NuFParGetFloat(Fp);
        } else {
            // STRING: BIONICLE 0x5d8f94
            if (NuStrICmp(Fp->wbuff, "spacing") == 0) {
                BulletDef->BeamSpacing = NuFParGetFloat(Fp);
            } else {
                // STRING: BIONICLE 0x5d8f8c
                if (NuStrICmp(Fp->wbuff, "wobble") == 0) {
                    BulletDef->BeamAmp = NuFParGetFloat(Fp);
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4b13c0
static void xBulletElectric(NUFPAR *Fp) {
    BulletDef->Electric = 1;
}

// FUNCTION: BIONICLE 0x4b13d0
static void xBulletElectricSegment(NUFPAR *Fp) {
    BulletDef->ElecSizeW = NuFParGetFloat(Fp);
    BulletDef->ElecSizeL = NuFParGetFloat(Fp);
    BulletDef->ElecWibbleAmt = NuFParGetFloat(Fp);
    BulletDef->ElecArcSize = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x4b1420
static void xBulletElectricBeam(NUFPAR *Fp) {
    BulletDef->BeamSpeed = NuFParGetFloat(Fp);
    BulletDef->BeamAmp = NuFParGetFloat(Fp);
    BulletDef->BeamAmpSpeed = NuFParGetFloat(Fp);
    BulletDef->BeamAmpScale = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x4b1470
static void xBulletElectricStreamParticle(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    BulletDef->BeamParticleName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    BulletDef->BeamParticleOffset = NuFParGetFloat(Fp);
    BulletDef->BeamParticleWobble = NuFParGetFloat(Fp);
    BulletDef->BeamParticleAng = (NUANG)((NuFParGetFloat(Fp) * 0.0027777778f) * 65536.0f);
    BulletDef->BeamParticleRotate = (NUANG)((NuFParGetFloat(Fp) * 0.0027777778f) * 65536.0f);
}

// FUNCTION: BIONICLE 0x4b1510
static void xBulletElectricStreamVfx(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    BulletDef->BeamVfxName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x4b1550
static void xBulletElectricFlicker(NUFPAR *Fp) {
    float OnMin, OnMax, OffMin, OffMax;

    OnMin = NuFParGetFloat(Fp);
    OnMax = NuFParGetFloat(Fp);
    OffMin = NuFParGetFloat(Fp);
    OffMax = NuFParGetFloat(Fp);
    BulletDef->BeamFlickerOnBase = OnMin;
    BulletDef->BeamFlickerOnSpread = OnMax - OnMin;
    BulletDef->BeamFlickerOffBase = OffMin;
    BulletDef->BeamFlickerOffSpread = OffMax - OffMin;
}

// FUNCTION: BIONICLE 0x4b15d0
static void xBulletInstantFire(NUFPAR *Fp) {
    BulletDef->InstantFire = 1;
}

// FUNCTION: BIONICLE 0x4b15e0
static void xBulletLego(NUFPAR *Fp) {
    BulletDef->Lego = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x4b1600
static void xBulletSetMotion(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    BulletDef->Motion = ConvertNameToId(MotionList, Fp->wbuff);
}

// FUNCTION: BIONICLE 0x4b1630
static void xBulletSetErratic(NUFPAR *Fp) {
    BulletDef->ErraticDist = NuFParGetFloat(Fp);
    BulletDef->ErraticSpinSpeed = NuFParGetFloat(Fp) * 182.0f;
}

// FUNCTION: BIONICLE 0x4b1670
static void xBulletSetDetonateMode(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    BulletDef->DetonateMode = ConvertNameToId(DetonateModeList, Fp->wbuff);
}

// FUNCTION: BIONICLE 0x4b16a0
static void xBulletTendrilMtlSrc(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    BulletDef->TendrilMtlName = readcfgStringAlloc(Fp->wbuff);
    BulletDef->TendrilMtlIndx = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x4b16e0
static void xBulletGroundHugging(NUFPAR *Fp) {
    BulletDef->GroundHugging = 1;
    BulletDef->GroundHugTolerance = NuFParGetFloat(Fp);
}

/* The bullets' movement settings (names ours). */
// GLOBAL: BIONICLE 0x607a10
float BulletBounceBoost = 0.1f;
// GLOBAL: BIONICLE 0x607a14
float BulletSphereRadius = 0.3f;
// GLOBAL: BIONICLE 0x607a18
int BulletMaxBounces = 3;

// FUNCTION: BIONICLE 0x4b0180
Geom *WeaponManager::BulletComplexMove(BULLET *Bullet, float &ToFi, RayResult &Result, VuVec &NewPos) {
    float RemainingToMoveDist;
    Geom *C;
    VuVec Temp;
    int Depth;
    float s;

    Depth = BulletMaxBounces;
    if (Bullet->Def->Gravity != 0.0f) {
        s = Bullet->Speed;
        Temp.x = s * Bullet->RayDir.x;
        Temp.y = s * Bullet->RayDir.y;
        Temp.z = s * Bullet->RayDir.z;
        Temp.y = FRAMETIME * Bullet->Def->Gravity + Temp.y;
        if (Bullet->HitGroundTimer != 0.0f) {
            NewSeekHalfLife(&Temp.x, 0.0f, CALCPOW_0_2f);
            NewSeekHalfLife(&Temp.z, 0.0f, CALCPOW_0_2f);
        }
        float fMag = VuVecLength(&Temp);
        Bullet->Speed = fMag;
        if (fMag != 0.0f) {
            s = 1.0f / fMag;
            Bullet->RayDir.x = Temp.x * s;
            Bullet->RayDir.y = Temp.y * s;
            Bullet->RayDir.z = Temp.z * s;
        }
        *(VuVec *)&Bullet->Mtx.m[2][0] = -Bullet->RayDir;
        NuVecCross((NUVEC *)&Bullet->Mtx.m[0][0], (NUVEC *)&Bullet->Mtx.m[1][0], (NUVEC *)&Bullet->Mtx.m[2][0]);
        {
            VuVec *Mx = (VuVec *)&Bullet->Mtx.m[0][0];
            NuVecNorm((NUVEC *)Mx, (NUVEC *)Mx);
            Mx->w = 1.0f;
            NuVecCross((NUVEC *)&Bullet->Mtx.m[1][0], (NUVEC *)&Bullet->Mtx.m[2][0], (NUVEC *)Mx);
        }
        Bullet->Mtx.m[0][3] = 0.0f;
        Bullet->Mtx.m[1][3] = 0.0f;
        Bullet->Mtx.m[2][3] = 0.0f;
    }
    Bullet->JustHitGround = 0;
    if (BulletSphereRadius != 0.0f) {
        VuVec *Dir = &Bullet->RayDir;

        RemainingToMoveDist = FRAMETIME * Bullet->Speed;
        NewPos = *(VuVec *)&Bullet->Mtx.m[3][0];
        do {
            ToFi = RemainingToMoveDist;
            C = SceneMgr->SphereCast(NewPos, *Dir, BulletSphereRadius, 1.0f, ToFi, &Result);
            RemainingToMoveDist = RemainingToMoveDist - ToFi;
            VuVecScaleAccum(&NewPos, Dir, ToFi);
            if (C != 0) {
                if (Result.Embedded) {
                    VuVecScaleAccum(&NewPos, &Result.HitNormal, Result.EmbeddedDist + 0.01f);
                } else {
                    VuVecScaleAccum(&NewPos, &Result.HitNormal, 0.01f);
                }
                float fDot = Dir->Dot(Result.HitNormal);
                if (fDot < 0.0f) {
                    VuVecScaleAccum(Dir, &Result.HitNormal, BulletBounceBoost - fDot);
                    float fMag = VuVecLength(Dir);
                    if (fMag != 0.0f) {
                        s = 1.0f / fMag;
                        Dir->x = s * Dir->x;
                        Dir->y = s * Dir->y;
                        Dir->z = s * Dir->z;
                    }
                    RemainingToMoveDist = fMag * RemainingToMoveDist;
                    Bullet->Speed = fMag * Bullet->Speed;
                }
            }
            Depth--;
        } while (Depth != 0 && C != 0);
        if (Bullet->HitGroundTimer != 0.0f) {
            Bullet->HitGroundTimer = FRAMETIME + Bullet->HitGroundTimer;
            return C;
        } else {
            if (Depth != BulletMaxBounces - 1) {
                PlaySfxById(Bullet->Def->BounceSfx, (NUVEC *)&NewPos);
                if (Result.HitNormal.y > 0.5f) {
                    Bullet->HitGroundTimer = FRAMETIME;
                    Bullet->Speed = Bullet->Speed * 0.5f;
                    return C;
                }
            }
        }
    } else {
        ToFi = FRAMETIME * Bullet->Speed;
        C = SceneMgr->RayCast(*(VuVec *)&Bullet->Mtx.m[3][0], Bullet->RayDir, ToFi, 6, &Result);
        NewPos = Bullet->RayDir * ToFi + *(VuVec *)&Bullet->Mtx.m[3][0];
    }
    return C;
}

// FUNCTION: BIONICLE 0x4b1bc0
Geom *WeaponManager::BulletBrutakaSword(BULLET *Bullet, float &ToFi, RayResult &Result, VuVec &NewPos) {
    float max_life;
    float percent_through;
    float range_percent;

    ToFi = FRAMETIME * Bullet->Speed;
    max_life = Bullet->Def->Range / Bullet->Speed;
    VuVec direction = Bullet->RayDir;
    percent_through = 1.0f - Bullet->Life / max_life;
    NuVecNorm((NUVEC *)&direction, (NUVEC *)&direction);
    direction.w = 1.0f;
    if (!Bullet->JustHitGround) {
        if (Bullet->Life < max_life * 0.5f) {
            Bullet->JustHitGround = 1;
        }
    }
    if (!Bullet->JustHitGround) {
        range_percent = NU_SIN_LUT((int)(percent_through * 16384.0f));
    } else {
        range_percent = NU_SIN_LUT((int)((1.0f - percent_through) * 16384.0f));
    }
    NuMtxCopy((NUMTX *)&Bullet->Mtx, &numtx_identity);
    RotateYStatic((NUMTX *)&Bullet->Mtx, (int)(percent_through * -524288.0f));
    RotateZStatic((NUMTX *)&Bullet->Mtx, (int)(percent_through * 25486.0f + 6372.0f));
    range_percent = range_percent * Bullet->Def->Range;
    direction *= range_percent;
    NewPos = direction + *(VuVec *)&Bullet->ReflectionMtx.m[3][0];
    return 0;
}

// FUNCTION: BIONICLE 0x4b34f0
void WeaponManager::DamageTarget(TargetInfo *Target, TargetInfo *Owner, int *SubPntr, int TargetSweet, int SubTargetIndx, BULLETDEF *BulletDef, VuVec &RayDir, VuVec &HitPos, VuVec &StartPos, float Damage, int Flags) {
    int DamageType;
    unsigned int iDamageFlags;
    VuVec Impulse;

    if (Target != 0) {
        /* the player's own TargetInfo is at FPSPlayer+0x890 */
        if (Owner == CREATURE_TARGET(DAT_00652cbc)) {
            DamageType = 0x40000;
        } else {
            DamageType = Owner != 0 ? 0x20000 : 0;
        }
        iDamageFlags = BulletDef->DamageFlags | DamageType;
        if (BulletDef->DamageDistScale > 0.0f) {
            Damage -= (StartPos - HitPos).Magnitude() * BulletDef->DamageDistScale;
        }
        if (SubPntr == 0 && TargetSweet != 0) {
            if (Target->SubTargetFn != 0) {
                ((void (*)(TargetInfo *))Target->SubTargetFn)(Target);
            }
            if (Target->NumSubTargets != 0) {
                SubTargetIndx = RandomInt(0, Target->NumSubTargets - 1);
            }
        }
        Impulse = RayDir;
        NuVecNorm((NUVEC *)&Impulse, (NUVEC *)&Impulse);
        float s = BulletDef->ImpulseStrength;
        TARGETDAMAGEFN fn = Target->DamageFn;
        Impulse.x = Impulse.x * s;
        Impulse.w = 1.0f;
        Impulse.y = Impulse.y * s;
        Impulse.z = Impulse.z * s;
        if (fn != 0) {
            fn(Target, (int)Damage, iDamageFlags, SubTargetIndx, Owner, Flags, &Impulse);
        }
    }
}

/* The recoil impulse's divisor when it moves a creature without a body (name ours). */
// GLOBAL: BIONICLE 0x607a20
float RecoilVelDivisor = 15.0f;

/* A 16-byte row copied as four ints (the original's copies of Pos/Dir keep no float in a register). */
struct IntVec4 {
    int a, b, c, d;
};

/* The Lego bullets' objects: LegoObj at 0x44, 12 bytes each, where pointers are 4 bytes (the original's - 4). */
typedef char chk_legoobj[BH_LAYOUT32((int)&((EffectsManager *)0)->LegoObj == 0x44 && sizeof(NUHSPECIAL) == 12) ? 1 : -1];

// FUNCTION: BIONICLE 0x4b3640
BULLET *WeaponManager::FireBullet(int BulletType, VuVec &StartPos, VuVec &RayDir, TargetInfo *Owner, TargetInfo *Target, float Speed, float Damage, int Flags) {
    BULLETDEF *BulletDef;
    BULLET *Bullet;

    if (BulletType < 0) {
        BulletDef = 0;
    } else {
        BulletDef = &BulletDefs[BulletType];
    }
    Bullet = 0;
    if (BulletDef != 0 && (RayDir.x != 0.0f || RayDir.y != 0.0f || RayDir.z != 0.0f)) {
        if (Damage == 0.0f) {
            Damage = BulletDef->Damage;
        }
        if (BulletDef->Speed != 0.0f) {
            Bullet = GetFreeBullet();
            if (Bullet != 0) {
                NUVEC cntr;
                VuMtx *tm;
                VuVec *Z;
                VuVec drawpos;
                int Ang;
                Bullet->BulletIndx = ++BulletIndxCount;
                Bullet->DetonateImmediately = 0;
                Bullet->HitGroundTimer = 0.0f;
                Bullet->JustHitGround = 0;
                Bullet->Def = BulletDef;
                Bullet->Damage = Damage;
                Bullet->Active = 1;
                Bullet->Life = BulletDef->Range / BulletDef->Speed;
                if (Speed == 0.0f) {
                    Bullet->Speed = BulletDef->Speed;
                } else {
                    Bullet->Speed = Speed;
                }
                if (BulletDef->Motion == 1) {
                    *(VuVec *)&Bullet->ReflectionMtx.m[3][0] = StartPos;
                }
                Bullet->RayDir = RayDir;
                Bullet->Owner = Owner;
                Bullet->Target = Target;
                Bullet->Type = (short)BulletType;
                Bullet->Flags = Flags;
                Bullet->GroundY = 9999.9f;
                Bullet->GroundHugDropDist = 0.0f;
                Bullet->Obj = &BulletDef->Object;
                Bullet->ColourId = 0;
                Bullet->AttachedParticleHandle = -1;
                Bullet->AttachedReflectedParticleHandle = -1;
                if (Bullet->Def->Lego != 0) {
#ifdef __clang__
                    /* the original's (NUHSPECIAL *)((char *)TheEffectsManager - 4) + (LegoIndx + Lego * 6): LegoObj's
                     * 0x44 less six NUHSPECIALs of 12 bytes, where pointers are 4 bytes; by member here (docs/64bit.md
                     * 5, step 13) */
                    Bullet->Obj = TheEffectsManager->LegoObj + (LegoIndx + (Bullet->Def->Lego - 1) * 6);
#else
                    Bullet->Obj = (NUHSPECIAL *)((char *)TheEffectsManager - 4) + (LegoIndx + Bullet->Def->Lego * 6);
#endif
                    Bullet->ColourId = (char)DAT_00652cbc->CurrentCharacterSlot;
                }
                LegoIndx++;
                if (LegoIndx >= 6) {
                    LegoIndx = 0;
                }
                if (NuSpecialExistsFn(Bullet->Obj) == 0) {
                    Bullet->Obj = 0;
                }
                if (Bullet->Obj != 0) {
                    NuSpecialGetRadius(Bullet->Obj, &cntr, &Bullet->Radius);
                } else {
                    Bullet->Radius = 0.1f;
                }
                Ang = (short)NuAtan2D(RayDir.x, RayDir.z);
                NuVecRotateY(&cntr, (NUVEC *)&RayDir, -Ang);
                NuMtxSetRotationX((NUMTX *)&Bullet->Mtx, (short)NuAtan2D(cntr.y, -cntr.z));
                NuMtxRotateY((NUMTX *)&Bullet->Mtx, Ang);
                *(NUVEC *)&Bullet->Mtx.m[3][0] = *(NUVEC *)&StartPos;
                if (Bullet->Def->AttachedParticle != -1) {
                    AddDebrisEffect(&Bullet->AttachedParticleHandle, BulletDef->AttachedParticle, StartPos.x, StartPos.y, StartPos.z);
                    Ang = Bullet->AttachedParticleHandle;
                    if (Ang != -1) {
                        VuMtx fxMtx;
                        /* the original calls these out of line (0x41d8d0, 0x405610, 0x405690, 0x4056e0) */
                        VuVec &(VuVec::*Assign)(const VuVec &) = &VuVec::operator=;
                        VuVec (VuVec::*Neg)() const = &VuVec::operator-;
                        VuVec (VuVec::*Mul)(float) = &VuVec::operator*;
                        VuVec &(VuVec::*Add)(const VuVec &) = &VuVec::operator+=;
                        (((VuVec *)&fxMtx.m[0][0])->*Assign)(*(VuVec *)&Bullet->Mtx.m[0][0]);
                        (((VuVec *)&fxMtx.m[1][0])->*Assign)(*(VuVec *)&Bullet->Mtx.m[2][0]);
                        (((VuVec *)&fxMtx.m[2][0])->*Assign)((((VuVec *)&Bullet->Mtx.m[1][0])->*Neg)());
                        (((VuVec *)&fxMtx.m[3][0])->*Assign)(*(VuVec *)&Bullet->Mtx.m[3][0]);
                        fxMtx.m[2][3] = 0.0f;
                        if (Bullet->Def->GroundHugging) {
                            fxMtx.m[3][1] = Bullet->GroundY;
                        }
                        if (Bullet->Def->AttachedParticleBehindDist != 0.0f) {
                            drawpos = *(VuVec *)&fxMtx.m[3][0];
                            (drawpos.*Add)((((VuVec *)&Bullet->Mtx.m[2][0])->*Mul)(Bullet->Def->AttachedParticleBehindDist));
                            *(VuVec *)&fxMtx.m[3][0] = drawpos;
                        }
                        DebrisPosOrientationMtx(Ang, (NUMTX *)&fxMtx);
                    }
                }
                if (Bullet->Def->ErraticDist != 0.0f) {
                    if (Target != 0 && (tm = Target->Mtx) != 0) {
                        VuVec *Zt = (VuVec *)&Bullet->ErraticMtx.m[2][0];
                        Zt->x = Bullet->Mtx.m[3][0] - tm->m[3][0];
                        Zt->y = Bullet->Mtx.m[3][1] - tm->m[3][1];
                        Zt->z = Bullet->Mtx.m[3][2] - tm->m[3][2];
                    } else {
                        *(VuVec *)&Bullet->ErraticMtx.m[2][0] = -RayDir;
                    }
                    Z = (VuVec *)&Bullet->ErraticMtx.m[2][0];
                    NuVecNorm((NUVEC *)Z, (NUVEC *)Z);
                    Z->w = 1.0f;
                    NuVecCross((NUVEC *)&Bullet->ErraticMtx.m[0][0], (NUVEC *)&Bullet->Mtx.m[1][0], (NUVEC *)Z);
                    NuVecNorm((NUVEC *)&Bullet->ErraticMtx.m[0][0], (NUVEC *)&Bullet->ErraticMtx.m[0][0]);
                    Bullet->ErraticMtx.m[0][3] = 1.0f;
                    NuVecCross((NUVEC *)&Bullet->ErraticMtx.m[1][0], (NUVEC *)&Bullet->ErraticMtx.m[2][0], (NUVEC *)&Bullet->ErraticMtx.m[0][0]);
                    Bullet->ErraticMtx.m[0][3] = 0.0f;
                    Bullet->ErraticMtx.m[1][3] = 0.0f;
                    Bullet->ErraticMtx.m[2][3] = 0.0f;
                    *(VuVec *)&Bullet->ErraticMtx.m[3][0] = StartPos;
                    if (Target != 0 && (tm = Target->Mtx) != 0 && Bullet->Speed != 0.0f) {
                        drawpos = *(VuVec *)&tm->m[3][0];
                        Bullet->ETA = VuVecDist(&StartPos, &drawpos) / Bullet->Speed;
                    } else {
                        Bullet->ETA = Bullet->Life;
                    }
                }
                PlaySfxById(BulletDef->FireSfx, (NUVEC *)&StartPos);
                PadRumble(jpad[0], 0, 0x40, 0.1f, 0);
            }
        } else {
            if (BulletDef->Electric != 0) {
                mpElecWpnArc->Trigger(StartPos, RayDir, BulletDef, Owner);
                PlaySfxById(BulletDef->FireSfx, (NUVEC *)&StartPos);
            } else {
                VuVec TempPos;
                VuVec TempDir;
                VuVec HitPos;
                VuVec R;
                VuVec N;
                VuVec NextDir;
                VuVec Pos;
                VuVec Dir;
                DynoRay Ray;
                RayResult Result;
                TargetInfo *HitTarget;
                int *SubPntr;
                int SubTargetIndx;
                int TargetSweet;
                int Reflected;
                float Time;
                float fMagSqr;
                float Range;
                float fDot;

                SubTargetIndx = -1;
                SubPntr = 0;
                TargetSweet = 0;
                if (Owner == CREATURE_TARGET(DAT_00652cbc)) {
                    if (DAT_00652cbc->ZoomState != 0) {
                        SubPntr = &SubTargetIndx;
                    }
                    TargetSweet = DAT_00652cbc->TargetSweet;
                }
                Range = BulletDef->Range;
                Pos = StartPos;
                Dir = RayDir;
                NextDir = RayDir;
                do {
                    *(IntVec4 *)&Ray.Origin = *(IntVec4 *)&Pos;
                    *(IntVec4 *)&Ray.Normal = *(IntVec4 *)&Dir;
                    Reflected = 0;
                    Time = Range;
                    Ray.Length = Range;
                    Ray.MinTime = 0.0f;
                    Ray.MaxTime = Range;
                    Geom *Hit = SceneMgr->Scene->RayCast(Ray, Result, (RayFlags)0, 6);
                    Time = Result.Tofi;
                    HitTarget = TheTargetManager->GetTargetFromGeom(Hit);
                    if (HitTarget == 0) {
                        HitTarget = TheTargetManager->HitTarget(Pos, Dir, Time, 0, Owner, SubPntr);
                    }
                    if (Time > m_ShortenImpactPosDist) {
                        Time = Time - m_ShortenImpactPosDist;
                    }
                    TempDir = Dir * Time;
                    TempPos = TempDir + Pos;
                    HitPos = TempPos;
                    if (HitTarget != 0) {
                        if ((HitTarget->ForceWeaponReflect) && Range > 1.0f) {
                            N = HitPos - *(VuVec *)&HitTarget->Mtx->m[3][0];
                            fMagSqr = N.x * N.x + N.y * N.y + N.z * N.z;
                            fDot = N.y * Dir.y + N.x * Dir.x + Dir.z * N.z;
                            if (fDot < 0.0f && fMagSqr != 0.0f) {
                                R = RayDir;
                                VuVecScaleAccum(&R, &N, (fDot / fMagSqr) * -2.0f);
                                R.Normalise();
                                NuVecLerp((NUVEC *)&NextDir, (NUVEC *)&R, (NUVEC *)&Dir, BulletDef->Deflection);
                                NextDir.Normalise();
                                Reflected = 1;
                            }
                        }
                        DamageTarget(HitTarget, Owner, SubPntr, TargetSweet, SubTargetIndx, BulletDef, Dir, HitPos, Pos, Damage, Flags);
                    }
                    DrawWeaponEffect(BulletDef, &Pos, &HitPos);
                    {
                        VuMtx fx;
                        fx.m[3][0] = HitPos.x;
                        fx.m[3][1] = HitPos.y;
                        fx.m[0][0] = 1.0f;
                        fx.m[0][1] = 0.0f;
                        fx.m[0][2] = 0.0f;
                        fx.m[0][3] = 0.0f;
                        fx.m[1][0] = 0.0f;
                        fx.m[1][1] = 1.0f;
                        fx.m[1][2] = 0.0f;
                        fx.m[1][3] = 0.0f;
                        fx.m[2][0] = 0.0f;
                        fx.m[2][1] = 0.0f;
                        fx.m[2][2] = 1.0f;
                        fx.m[2][3] = 0.0f;
                        fx.m[3][2] = HitPos.z;
                        fx.m[3][3] = 1.0f;
                        VFX_Trigger(BulletDef->DetonateVfx, (NUMTX *)&fx);
                    }
                    Range -= Time;
                    Pos = HitPos;
                    *(IntVec4 *)&Dir = *(IntVec4 *)&NextDir;
                } while (Reflected != 0);
                PlaySfxById(BulletDef->FireSfx, (NUVEC *)&StartPos);
                PlaySfxById(BulletDef->DetonateSfx, (NUVEC *)&HitPos);
                if (BulletDef->ShockWave >= 0) {
                    SceneMgr->AddShockWave(BulletDef->ShockWave, HitPos, Owner, BulletDef->DamageFlags);
                }
            }
        }
        if (BulletDef->MuzzleVfx >= 0) {
            VuMtxAt mtx;
            mtx.SetIdentityAt(StartPos);
            VuVec look = RayDir;
            NuVecNorm((NUVEC *)&look, (NUVEC *)&look);
            look.w = 1.0f;
            *(IntVec4 *)&mtx.m[2][0] = *(IntVec4 *)&look;
            *(VuVec *)&mtx.m[1][0] = V010;
            NuVecCross((NUVEC *)&mtx.m[0][0], (NUVEC *)&mtx.m[1][0], (NUVEC *)&mtx.m[2][0]);
            NuVecNorm((NUVEC *)&mtx.m[0][0], (NUVEC *)&mtx.m[0][0]);
            mtx.m[0][3] = 1.0f;
            NuVecCross((NUVEC *)&mtx.m[1][0], (NUVEC *)&mtx.m[2][0], (NUVEC *)&mtx.m[0][0]);
            NuVecNorm((NUVEC *)&mtx.m[1][0], (NUVEC *)&mtx.m[1][0]);
            mtx.m[0][3] = 0.0f;
            mtx.m[1][3] = 0.0f;
            mtx.m[2][3] = 0.0f;
            mtx.m[3][3] = 1.0f;
            VFX_Trigger(BulletDef->MuzzleVfx, (NUMTX *)&mtx);
        }
        if (BulletDef->RecoilImpulse != 0.0f && (DAT_00652cbc->Flags2 & 0x8000000) == 0) {
            Creature *Cre;
            Cre = (Creature *)Owner->DamageFnDataParent;
            if (Cre != 0 && Cre->m_IsPlayer != 0) {
                VuVec impulse;
                impulse.z = -BulletDef->RecoilImpulse;
                impulse.x = impulse.z * CREATURE_TERRCHAR(Cre)->Mtx.m[2][0];
                impulse.y = impulse.z * CREATURE_TERRCHAR(Cre)->Mtx.m[2][1];
                impulse.z = impulse.z * CREATURE_TERRCHAR(Cre)->Mtx.m[2][2];
                if (CREATURE_TERRCHAR(Cre)->Body != 0) {
                    CREATURE_TERRCHAR(Cre)->Body->MyRigidMass->ApplyImpulseForce(impulse, *CREATURE_TERRPOS(Cre));
                } else {
                    VuVecScaleAccum(&CREATURE_TERRCHAR(Cre)->Velocity, &impulse, 1.0f / RecoilVelDivisor);
                }
            }
        }
        return Bullet;
    }
    return 0;
}

// GLOBAL: BIONICLE 0x607a08
float ErraticBackDist = 2.0f;
// GLOBAL: BIONICLE 0x607a0c
float ErraticFadeTime = 1.0f;
// GLOBAL: BIONICLE 0x607a1c
float BulletMaxHitGroundTime = 0.75f;
// GLOBAL: BIONICLE 0x607ba8
int trail_rate = 30;
// GLOBAL: BIONICLE 0x607bac
float trail_scale = 1.0f;

/* The debug draws (empty on PC, folded into 0x5af030): a sphere, a line, a ray. */
#define DrawDebugSphere2 ((void (*)(VuVec *, float, int, int, int, float))NuEmptyFolded)
#define DrawDebugLine2 ((void (*)(VuVec *, VuVec *, int, int, int, float))NuEmptyFolded)
#define DrawDebugRay ((void (*)(VuVec *, VuVec *, float, int, int, int, float))NuEmptyFolded)

// FUNCTION: BIONICLE 0x4b1d90
void WeaponManager::ProcessBullets() {
    int HitSomething;
    BULLET *Bullet;
    int i;
    RayResult Result;
    VuVec NewPos;
    VuVec RayImpulse;
    VuVec Temp;
    VuVec Normal;
    VuVec down;
    int Detonate;
    int Reflected;
    int key;
    TargetInfo *Target;
    Geom *C;
    unsigned int iDamageFlags;
    float ToFi;

    Bullet = Bullets;
    down.x = 0.0f;
    down.y = -1.0f;
    down.z = 0.0f;
    down.w = 1.0f;
    key = -1;
    i = 0;
    do {
        if (Bullet->Active) {
            unsigned int DefFlags = Bullet->Def->DamageFlags;
            if (Bullet->Owner == CREATURE_TARGET(DAT_00652cbc)) {
                iDamageFlags = 0x40000;
            } else {
                iDamageFlags = Bullet->Owner != 0 ? 0x20000 : 0;
            }
            iDamageFlags = iDamageFlags | DefFlags;
            HitSomething = 0;
            Detonate = 0;
            Reflected = 0;
            if (Bullet->Def->ErraticDist != 0.0f) {
                VuVec TPos;
                VuVec start;
                VuVec end;
                VuVec *E2;
                VuVec *E3;
                VuVec *Mz;
                VuVec *Mx;
                float tImpact;
                float f;

                E2 = (VuVec *)&Bullet->ErraticMtx.m[2][0];
                E3 = (VuVec *)&Bullet->ErraticMtx.m[3][0];
                VuVecScaleAccum(E3, E2, -(FRAMETIME * Bullet->Speed));
                f = 1.0f;
                if (Bullet->ETA < ErraticFadeTime) {
                    f = Bullet->ETA < 0.0f ? 0.0f : Bullet->ETA / ErraticFadeTime;
                }
                TPos = VuVec(f * Bullet->Def->ErraticDist, 0.0f, -ErraticBackDist, 1.0f);
                NuVecMtxTransform((NUVEC *)&TPos, (NUVEC *)&TPos, (NUMTX *)&Bullet->ErraticMtx);
                NuMtxPreRotateZ((NUMTX *)&Bullet->ErraticMtx, (short)(int)(FRAMETIME * Bullet->Def->ErraticSpinSpeed));
                if (DAT_006a7138 != 0) {
                    DrawDebugSphere2(&TPos, 0.5f, 0xff00, 0, 2, 2500.0f);
                    DrawDebugSphere2((VuVec *)Bullet, 0.5f, 0xff, 0, 2, 2500.0f);
                    start = *E3;
                    tImpact = Bullet->ETA;
                    if (tImpact > 0.0f) {
                        do {
                            float s = -Bullet->Speed;
                            end.x = E2->x * s + start.x;
                            end.y = E2->y * s + start.y;
                            end.z = start.z + E2->z * s;
                            end.w = E2->w;
                            DrawDebugLine2(&start, &end, 0xffff, 0, 2, 2500.0f);
                            start = end;
                            tImpact = tImpact - 1.0f;
                        } while (tImpact > 0.0f);
                    }
                }
                Mz = (VuVec *)&Bullet->Mtx.m[2][0];
                Mz->x = Bullet->Mtx.m[3][0] - TPos.x;
                Mz->y = Bullet->Mtx.m[3][1] - TPos.y;
                Mz->z = Bullet->Mtx.m[3][2] - TPos.z;
                NuVecNorm((NUVEC *)Mz, (NUVEC *)Mz);
                Mz->w = 1.0f;
                Mx = (VuVec *)&Bullet->Mtx.m[0][0];
                NuVecCross((NUVEC *)Mx, (NUVEC *)&Bullet->Mtx.m[1][0], (NUVEC *)Mz);
                NuVecNorm((NUVEC *)Mx, (NUVEC *)Mx);
                Mx->w = 1.0f;
                NuVecCross((NUVEC *)&Bullet->Mtx.m[1][0], (NUVEC *)&Bullet->Mtx.m[2][0], (NUVEC *)Mx);
                Bullet->Mtx.m[0][3] = 0.0f;
                Bullet->Mtx.m[1][3] = 0.0f;
                Bullet->Mtx.m[2][3] = 0.0f;
                Bullet->Mtx.m[3][3] = 1.0f;
                Bullet->RayDir = -*Mz;
                Temp = Bullet->RayDir;
                Bullet->ETA = Bullet->ETA - FRAMETIME;
                if (DAT_006a7138 != 0 && Bullet->Target != 0 && Bullet->Target->Mtx != 0) {
                    VuVec targetpos;
                    targetpos = *(VuVec *)&Bullet->Target->Mtx->m[3][0];
                    DrawDebugSphere2(&targetpos, 4.0f, 0xffffff, 0, 2, 2500.0f);
                }
            }
            if (Bullet->Def->Motion == 1) {
                C = BulletBrutakaSword(Bullet, ToFi, Result, NewPos);
            } else if (Bullet->Def->Gravity != 0.0f && DAT_006a713c == 0) {
                C = BulletComplexMove(Bullet, ToFi, Result, NewPos);
            } else {
                ToFi = FRAMETIME * Bullet->Speed;
                if (DAT_006a7138 != 0) {
                    DrawDebugRay((VuVec *)&Bullet->Mtx.m[3][0], &Bullet->RayDir, ToFi, 0xff00ff, 0, 2, 2500.0f);
                }
                VuVec *Dir = &Bullet->RayDir;
                C = SceneMgr->RayCast(*(VuVec *)&Bullet->Mtx.m[3][0], *Dir, ToFi, 6, &Result);
                NewPos = *Dir * ToFi + *(VuVec *)&Bullet->Mtx.m[3][0];
            }
            if (C != 0) {
                Target = TheTargetManager->GetTargetFromGeom(C);
            } else {
                Target = TheTargetManager->HitTarget(*(VuVec *)&Bullet->Mtx.m[3][0], Bullet->RayDir, ToFi, 0, Bullet->Owner, 0);
            }
            if (Target != 0) {
                VuVec R;
                VuVec TPos;
                VuVec N;
                float fMagSqr;
                float fDot;
                VuVec *Dir = &Bullet->RayDir;

                HitSomething = 1;
                NewPos = *Dir * ToFi + *(VuVec *)&Bullet->Mtx.m[3][0];
                if ((Target->ForceWeaponReflect) || (Bullet->Def->Lego != 0 && Target->LegoTarget == 0)) {
                    TPos.x = Target->Mtx->m[3][0];
                    TPos.y = Target->Mtx->m[3][1];
                    TPos.z = Target->Mtx->m[3][2];
                    VuVecAddScale(&Temp, (VuVec *)&Bullet->Mtx.m[3][0], Dir, ToFi);
                    N.x = Temp.x - TPos.x;
                    N.y = Temp.y - TPos.y;
                    N.z = Temp.z - TPos.z;
                    fMagSqr = (N.x * N.x + N.z * N.z) + N.y * N.y;
                    fDot = (N.z * Dir->z + N.y * Dir->y) + N.x * Dir->x;
                    if (fDot < 0.0f && fMagSqr != 0.0f) {
                        R = *Dir;
                        VuVecScaleAccum(&R, &N, (fDot / fMagSqr) * -2.0f);
                        NuVecNorm((NUVEC *)&R, (NUVEC *)&R);
                        R.w = 1.0f;
                        NuVecLerp((NUVEC *)Dir, (NUVEC *)&R, (NUVEC *)Dir, Bullet->Def->Deflection);
                        NuVecNorm((NUVEC *)Dir, (NUVEC *)Dir);
                        Dir->w = 1.0f;
                        {
                            VuVec (VuVec::*Neg)() const = &VuVec::operator-;
#ifdef __clang__ /* the temporary ends at the ';' in clang, which may reuse its slot; cl's stays put */
                            VuVec negDir = (Dir->*Neg)();
                            NUVEC *NegDir = (NUVEC *)&negDir;
#else
                            NUVEC *NegDir = (NUVEC *)&(Dir->*Neg)();
#endif
                            NuMtxAlignZ((NUMTX *)&Bullet->ErraticMtx, NegDir);
                            NuMtxAlignZ((NUMTX *)&Bullet->Mtx, NegDir);
                        }
                        Reflected = 1;
                    }
                    HitSomething = 0;
                }
                if (Bullet->Def->DetonateMode != 1) {
                    VuVec Impulse;
                    float s;
                    TARGETDAMAGEFN fn;

                    Impulse = *Dir;
                    NuVecNorm((NUVEC *)&Impulse, (NUVEC *)&Impulse);
                    fn = Target->DamageFn;
                    Impulse.w = 1.0f;
                    s = Bullet->Def->ImpulseStrength;
                    Impulse.x = Impulse.x * s;
                    Impulse.y = Impulse.y * s;
                    Impulse.z = Impulse.z * s;
                    if (fn != 0) {
                        fn(Target, (int)Bullet->Damage, iDamageFlags, -1, Bullet->Owner, Bullet->Flags, &Impulse);
                    }
                }
            }
            if (C != 0) {
                RigidBody *Body = C->Body;

                HitSomething = 1;
                if (Body != 0 && Body->MyRigidMass != 0 && (*((unsigned char *)Body->AppData + 7) & 4) != 0) {
                    Body->WakeUp();
                    if (Bullet->Def->ImpulseStrength != 0.0f && Bullet->Speed != 0.0f) {
                        float s = Bullet->Def->ImpulseStrength / Bullet->Speed;
                        RayImpulse.x = s * Bullet->RayDir.x;
                        RayImpulse.y = Bullet->RayDir.y * s;
                        RayImpulse.z = s * Bullet->RayDir.z;
                        Body->MyRigidMass->ApplyImpulseForce(RayImpulse, NewPos);
                    }
                }
            }
            Bullet->Mtx.m[3][1] = NewPos.y;
            Bullet->Mtx.m[3][2] = NewPos.z;
            Bullet->Mtx.m[3][0] = NewPos.x;
            Bullet->Mtx.m[3][3] = NewPos.w;
            Bullet->Mtx.m[3][3] = 1.0f;
            if (HitSomething != 0 && Bullet->Def->DetonateMode == 1) {
                if (Target != 0) {
                    float *tp = &Target->Mtx->m[3][0];
                    Normal.x = NewPos.x - tp[0];
                    Normal.y = NewPos.y - tp[1];
                    Normal.z = NewPos.z - tp[2];
                    NuVecNorm((NUVEC *)&Normal, (NUVEC *)&Normal);
                    Normal.w = 1.0f;
                } else if (C != 0) {
                    Normal = Result.HitNormal;
                } else {
                    Normal = V010;
                }
                if (Bullet->Def->Motion == 0) {
                    VuVec *Dir = &Bullet->RayDir;
                    float fDot;
                    float fMag;

                    fDot = Normal.x * Dir->x + (Normal.y * Dir->y + Normal.z * Dir->z);
                    if (fDot < 0.0f) {
                        VuVecScaleAccum(Dir, &Normal, -((BulletBounceBoost + 1.0f) * fDot));
                        fMag = VuVecLength(&Bullet->RayDir);
                        if (fMag != 0.0f) {
                            float s = 1.0f / fMag;
                            Dir->x = s * Dir->x;
                            Dir->y = s * Dir->y;
                            Dir->z = s * Dir->z;
                            Bullet->Speed = fMag * Bullet->Speed;
                        } else {
                            *Dir = *(VuVec *)&v000;
                            Bullet->Speed = fMag * Bullet->Speed;
                        }
                    }
                }
            }
            Bullet->Life = Bullet->Life - FRAMETIME;
            if (Bullet->Def->GroundHugging) {
                float fMag;
                VuVec *Dir;
                Dir = &Bullet->RayDir;
                float s = Bullet->Speed;

                Temp.x = s * Dir->x;
                Temp.z = s * Dir->z;
                Temp.y = s * Dir->y - FRAMETIME * 9.8f;
                fMag = VuVecLength(&Temp);
                Bullet->Speed = fMag;
                if (fMag != 0.0f) {
                    s = 1.0f / fMag;
                    Dir->x = Temp.x * s;
                    Dir->y = Temp.y * s;
                    Dir->z = Temp.z * s;
                }
                Bullet->GroundHugDropDist = FRAMETIME + FRAMETIME + Bullet->GroundHugDropDist;
                if (Bullet->GroundHugDropDist > 2.0f) {
                    Bullet->GroundHugDropDist = 2.0f;
                }
                ToFi = Bullet->GroundHugDropDist;
                if (SceneMgr->RayCast(*(VuVec *)&Bullet->Mtx.m[3][0], down, ToFi, 2, &Result) != 0) {
                    VuVecScaleAccum(Dir, &Result.HitNormal, -((Result.HitNormal.y * Dir->y + Result.HitNormal.z * Dir->z) + Result.HitNormal.x * Dir->x));
                    NuVecNorm((NUVEC *)Dir, (NUVEC *)Dir);
                    Dir->w = 1.0f;
                    Bullet->GroundY = Bullet->Mtx.m[3][1] - ToFi;
                    VuVec *Mx = (VuVec *)&Bullet->Mtx.m[0][0];
                    *(VuVec *)&Bullet->Mtx.m[2][0] = -*Dir;
                    Temp = *(VuVec *)&Bullet->Mtx.m[2][0];
                    NuVecCross((NUVEC *)Mx, (NUVEC *)&Bullet->Mtx.m[1][0], (NUVEC *)&Bullet->Mtx.m[2][0]);
                    NuVecNorm((NUVEC *)Mx, (NUVEC *)Mx);
                    Mx->w = 1.0f;
                    NuVecCross((NUVEC *)&Bullet->Mtx.m[1][0], (NUVEC *)&Bullet->Mtx.m[2][0], (NUVEC *)Mx);
                    TidyMtx(&Bullet->Mtx);
                } else {
                    Bullet->GroundY = Bullet->Mtx.m[3][1] - ToFi;
                }
                Bullet->Mtx.m[3][1] = ToFi + Bullet->GroundY;
                NewPos.y = Bullet->GroundY;
            }
            if ((HitSomething != 0 && 0 == Bullet->Def->DetonateMode) ||
                (Bullet->Def->DetonateMode == 1 && (Bullet->Life <= 0.0f || Bullet->HitGroundTimer > BulletMaxHitGroundTime)) ||
                Bullet->DetonateImmediately != 0) {
                VuVec Back = Bullet->RayDir;

                /* The original copies RayDir whole, loads the scale once and keeps only Back.x on the x87
                 * stack; Back.y and Back.z are rounded to their slots before both subtractions
                 * (0x4b2d7f-0x4b2e2e). */
                Back *= m_ShortenImpactPosDist;
                Bullet->Mtx.m[3][0] = Bullet->Mtx.m[3][0] - Back.x;
                Bullet->Mtx.m[3][1] = Bullet->Mtx.m[3][1] - Back.y;
                Bullet->Mtx.m[3][2] = Bullet->Mtx.m[3][2] - Back.z;
                NewPos.x = NewPos.x - Back.x;
                NewPos.y = NewPos.y - Back.y;
                NewPos.z = NewPos.z - Back.z;
                Detonate = 1;
            }
            Bullet->RequiresReflection = (char)DAT_006517c0->GetReflectionMtx(NewPos, *(VuMtx *)&Bullet->Mtx, Bullet->ReflectionMtx);
            if (Detonate == 0 && Reflected == 0) {
                VuVec Mom;
                int j;

                Mom = Bullet->RayDir * Bullet->Speed;
                Mom = Mom * trail_scale;
                j = 0;
                while (j < Bullet->Def->NumTrailParticles) {
                    if (Bullet->Def->TrailParticle[j] != -1) {
                        AddVariableShotDebrisEffectTimed3(Bullet->Def->TrailParticle[j], (NUVEC *)&NewPos, 0, trail_rate, FRAMETIME, 0, 0);
                        if (Bullet->RequiresReflection) {
                            AddVariableShotDebrisEffectTimed3(Bullet->Def->TrailParticle[j], (NUVEC *)&Bullet->ReflectionMtx.m[3][0], (NUVEC *)&Mom, trail_rate, FRAMETIME, 0, 0);
                        }
                    }
                    j++;
                }
            } else {
                if (Bullet->Def->HitParticle != -1) {
                    AddFiniteShotDebrisEffect(&key, Bullet->Def->HitParticle, (NUVEC *)&Bullet->Mtx.m[3][0], 1);
                    key = -1;
                    if (Bullet->RequiresReflection) {
                        AddFiniteShotDebrisEffect(&key, Bullet->Def->HitParticle, (NUVEC *)&Bullet->ReflectionMtx.m[3][0], 1);
                    }
                }
                if (Bullet->Def->HitPart != -1) {
                    TheEffectsManager->AddPartDebris(Bullet->Def->HitPart, (VuVec *)&Bullet->Mtx.m[3][0]);
                    if (Bullet->RequiresReflection) {
                        TheEffectsManager->AddPartDebris(Bullet->Def->HitPart, (VuVec *)&Bullet->ReflectionMtx.m[3][0]);
                    }
                }
                if (Bullet->Def->DetonateVfx != -1) {
                    VuMtx boom;

                    NuMtxCopy((NUMTX *)&boom, &numtx_identity);
                    boom.m[3][0] = NewPos.x;
                    boom.m[3][1] = NewPos.y;
                    boom.m[3][2] = NewPos.z;
                    boom.m[3][3] = NewPos.w;
                    VFX_Trigger(Bullet->Def->DetonateVfx, (NUMTX *)&boom);
                    if (Bullet->RequiresReflection) {
                        boom.m[3][0] = Bullet->ReflectionMtx.m[3][0];
                        boom.m[3][1] = Bullet->ReflectionMtx.m[3][1];
                        boom.m[3][2] = Bullet->ReflectionMtx.m[3][2];
                        boom.m[3][3] = Bullet->ReflectionMtx.m[3][3];
                        boom.m[1][1] = -1.0f;
                        VFX_Trigger(Bullet->Def->DetonateVfx, (NUMTX *)&boom);
                    }
                }
                PlaySfxById(Bullet->Def->DetonateSfx, (NUVEC *)&NewPos);
                if (Detonate != 0) {
                    if (Bullet->Def->ShockWave >= 0) {
                        SceneMgr->AddShockWave(Bullet->Def->ShockWave, NewPos, Bullet->Owner, Bullet->Def->DamageFlags);
                    }
                    Bullet->Life = 0.0f;
                }
            }
            if (Bullet->AttachedParticleHandle != -1) {
                VuMtx fxMtx;
                VuMtx fxMtxReflect;
                VuVec drawpos;
                VuVec v;

                *(VuVec *)&fxMtx.m[0][0] = *(VuVec *)&Bullet->Mtx.m[0][0];
                v = -*(VuVec *)&Bullet->Mtx.m[1][0];
                *(VuVec *)&fxMtx.m[1][0] = *(VuVec *)&Bullet->Mtx.m[2][0];
                *(VuVec *)&fxMtx.m[2][0] = v;
                *(VuVec *)&fxMtx.m[3][0] = *(VuVec *)&Bullet->Mtx.m[3][0];
                fxMtx.m[2][3] = 0.0f;
                if (Bullet->Def->AttachedParticleBehindDist != 0.0f) {
                    drawpos = NewPos;
                    v = *(VuVec *)&Bullet->Mtx.m[2][0] * Bullet->Def->AttachedParticleBehindDist;
                    /* fxMtx.m[3][3] takes drawpos.w (NewPos.w), as the original's (0x4b331c, 0x4b3359, 0x4b3383);
                     * drawpos + v left it an unwritten slot of the sum's temporary. */
                    drawpos += v;
                    *(VuVec *)&fxMtx.m[3][0] = drawpos;
                }
                DebrisPosOrientationMtx(Bullet->AttachedParticleHandle, (NUMTX *)&fxMtx);
                if (Bullet->RequiresReflection) {
                    DAT_006517c0->GetReflectionMtx(*(VuVec *)&fxMtx.m[3][0], fxMtx, fxMtxReflect);
                    if (Bullet->AttachedReflectedParticleHandle == -1) {
                        AddDebrisEffect(&Bullet->AttachedReflectedParticleHandle, Bullet->Def->AttachedParticle, fxMtxReflect.m[3][0], fxMtxReflect.m[3][1], fxMtxReflect.m[3][2]);
                    } else {
                        DebrisPosOrientationMtx(Bullet->AttachedReflectedParticleHandle, (NUMTX *)&fxMtxReflect);
                    }
                } else if (Bullet->AttachedReflectedParticleHandle != -1) {
                    DebFreeInstantly(&Bullet->AttachedReflectedParticleHandle);
                    Bullet->AttachedReflectedParticleHandle = -1;
                }
            }
            if (Bullet->Life <= 0.0f) {
                Bullet->Active = 0;
                if (Bullet->AttachedParticleHandle != -1) {
                    DebFreeInstantly(&Bullet->AttachedParticleHandle);
                }
                if (Bullet->AttachedReflectedParticleHandle != -1) {
                    DebFreeInstantly(&Bullet->AttachedReflectedParticleHandle);
                }
            }
        }
        i++;
        Bullet++;
    } while (i < 128);
}

// FUNCTION: BIONICLE 0x4b1710
static void xBulletDef(NUFPAR *Fp) {
    BulletDef = &WeaponManager::BulletDefs[WeaponManager::NumBulletTypes++];
    memset(BulletDef, 0, sizeof(BULLETDEF));
    NuFParGetWord(Fp);
    BulletDef->Name = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    BulletDef->Speed = 0.0f;
    BulletDef->Range = 50.0f;
    BulletDef->Deflection = 1.0f;
    BulletDef->Damage = 25.0f;
    BulletDef->DamageAtRange = -1.0f;
    BulletDef->DamageDistScale = 0.0f;
    BulletDef->DamageFlags = 0x40;
    BulletDef->Gravity = 0.0f;
    BulletDef->ImpulseStrength = 0.0f;
    BulletDef->RecoilImpulse = 0.0f;
    BulletDef->NumTrailParticles = 0;
    BulletDef->ElecSizeW = 0.5f;
    BulletDef->ElecSizeL = 1.0f;
    BulletDef->ElecWibbleAmt = 0.003f;
    BulletDef->ElecArcSize = 0.2f;
    BulletDef->BeamSpeed = 1.1f;
    BulletDef->BeamAmp = 0.5f;
    BulletDef->BeamAmpSpeed = 0.8f;
    BulletDef->BeamAmpScale = 0.2f;
    BulletDef->BeamFlickerOnBase = 3.4028235e38f;
    BulletDef->PlasmaRippleScale = 1.0f;
    BulletDef->PlasmaPulsateScale = 1.0f;
    BulletDef->Motion = -1;
    BulletDef->DetonateMode = 0;
    NuFParPushCom(Fp, cfgtab_BulletDef);
    NuFParGetWord(Fp);
}

/* The "}" of the weapon block and the bullet's unused BULLETVFX: the exe folded both with
 * identical functions (0x434670, 0x4688d0). */
static void xEndWeaponStuff(NUFPAR *Fp) {
    NuFParPopCom(Fp);
}

static void xBulletBulletVfx(NUFPAR *Fp) {
    NuFParGetWord(Fp);
}

// FUNCTION: BIONICLE 0x4b4470
static void xBulletDamageType(NUFPAR *Fp) {
    BulletDef->DamageFlags = GetDamageType(Fp);
}

// GLOBAL: BIONICLE 0x607948
NAMEID MotionList[3] = {
    // STRING: BIONICLE 0x5d8f0c
    {0, "GrenadeType1"},
    // STRING: BIONICLE 0x5d8efc
    {1, "BrutakaSword"},
    {-1, 0},
};

// GLOBAL: BIONICLE 0x607960
NAMEID DetonateModeList[4] = {
    // STRING: BIONICLE 0x5d8ef4
    {0, "Contact"},
    // STRING: BIONICLE 0x5d8eec
    {1, "Time"},
    {2, "None"},
    {-1, 0},
};

// GLOBAL: BIONICLE 0x607a24
NUFPCOMJMP cfgtab_WeaponStuff[3] = {
    // STRING: BIONICLE 0x5d8e24
    {"ENDWEAPONSTUFF", xEndWeaponStuff},
    // STRING: BIONICLE 0x5c8ab0
    {"BULLET", xBulletDef},
    {0, 0},
};

// GLOBAL: BIONICLE 0x607a40
NUFPCOMJMP cfgtab_BulletDef[44] = {
    // STRING: BIONICLE 0x5c7a40
    {"END", xEndBullet},
    // STRING: BIONICLE 0x5d3098
    {"OBJ", xBulletObj},
    // STRING: BIONICLE 0x5d8e18
    {"PARTICLE", xBulletParticle},
    // STRING: BIONICLE 0x5d8e0c
    {"HITPARTICLE", xBulletHitParticle},
    // STRING: BIONICLE 0x5d8e04
    {"HITPART", xBulletHitPart},
    // STRING: BIONICLE 0x5d8df8
    {"MUZZLEVFX", xBulletMuzzleVfx},
    // STRING: BIONICLE 0x5d8dec
    {"BULLETVFX", xBulletBulletVfx},
    // STRING: BIONICLE 0x5d8de0
    {"DETONATEVFX", xBulletDetonateVfx},
    // STRING: BIONICLE 0x5d3030
    {"DETONATESFX", xBulletDetonateSfx},
    // STRING: BIONICLE 0x5d8dd8
    {"FIRESFX", xBulletFireSfx},
    // STRING: BIONICLE 0x5d8dd0
    {"ONSFX", xBulletOnSfx},
    // STRING: BIONICLE 0x5d8dc8
    {"OFFSFX", xBulletOffSfx},
    // STRING: BIONICLE 0x5c8d10
    {"BOUNCESFX", xBulletBounceSfx},
    // STRING: BIONICLE 0x5d8dc0
    {"SPEED", xBulletSpeed},
    // STRING: BIONICLE 0x5c8a6c
    {"RANGE", xBulletRange},
    // STRING: BIONICLE 0x5d8db4
    {"DEFLECTION", xBulletDeflection},
    // STRING: BIONICLE 0x5c8a4c
    {"DAMAGE", xBulletDamage},
    // STRING: BIONICLE 0x5d8da4
    {"DAMAGEATRANGE", xBulletDamageAtRange},
    // STRING: BIONICLE 0x5d8d98
    {"DAMAGETYPE", xBulletDamageType},
    // STRING: BIONICLE 0x5d8d8c
    {"STEPSIZE", xBulletStepSize},
    // STRING: BIONICLE 0x5d8d84
    {"GRAVITY", xBulletGravity},
    // STRING: BIONICLE 0x5d8d74
    {"IMPULSESTRENGTH", xBulletImpulseStrength},
    // STRING: BIONICLE 0x5d8d64
    {"RECOILIMPULSE", xBulletRecoilImpulse},
    // STRING: BIONICLE 0x5d2e18
    {"SHOCKWAVE", xBulletShockWave},
    // STRING: BIONICLE 0x5d8d58
    {"LIGHTRADIUS", xBulletLightRadius},
    // STRING: BIONICLE 0x5d8d4c
    {"LIGHTCOLOUR", xBulletLightColour},
    // STRING: BIONICLE 0x5d8d40
    {"LIGHTBLEND", xBulletLightBlend},
    // STRING: BIONICLE 0x5d8d38
    {"PLASMA", xBulletPlasma},
    // STRING: BIONICLE 0x5d8d2c
    {"ELECTRIC", xBulletElectric},
    // STRING: BIONICLE 0x5d8d1c
    {"ELECTRICSEGMENT", xBulletElectricSegment},
    // STRING: BIONICLE 0x5d8d0c
    {"ELECTRICBEAM", xBulletElectricBeam},
    // STRING: BIONICLE 0x5d8cf4
    {"ELECTRICSTREAMPARTICLE", xBulletElectricStreamParticle},
    // STRING: BIONICLE 0x5d8ce0
    {"ELECTRICSTREAMVFX", xBulletElectricStreamVfx},
    // STRING: BIONICLE 0x5d8cd0
    {"ELECTRICFLICKER", xBulletElectricFlicker},
    // STRING: BIONICLE 0x5d8cc4
    {"INSTANTFIRE", xBulletInstantFire},
    // STRING: BIONICLE 0x5d8cb8
    {"TENDRILMTL", xBulletTendrilMtlSrc},
    // STRING: BIONICLE 0x5d8cb0
    {"MOTION", xBulletSetMotion},
    // STRING: BIONICLE 0x5d8ca8
    {"ERRATIC", xBulletSetErratic},
    // STRING: BIONICLE 0x5d8c98
    {"DETONATEMODE", xBulletSetDetonateMode},
    // STRING: BIONICLE 0x5cdbfc
    {"LEGO", xBulletLego},
    // STRING: BIONICLE 0x5d8c84
    {"ATTACHEDPARTICLE", xBulletAttachedParticle},
    // STRING: BIONICLE 0x5d8c78
    {"GROUNDHUG", xBulletGroundHugging},
    // STRING: BIONICLE 0x5d8c70
    {"NEWBEAM", xBulletNewBeam},
    {0, 0},
};
