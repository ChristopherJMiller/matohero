#include "WeaponManager.h"
#include "gamesys.h"
#include "lev.h"
#include "player.h"

extern "C" {
#include <string.h>
#include "nufpar.h"
#include "nustring.h"
#include "numem.h"
}
#include "support.h"

/* Other files' globals (placeholders in src/stubs/ under their addresses). */
extern char *DAT_006509e8; /* the level's data (leveldata_s) */
extern char *DAT_0064d410;
extern VARIPTR *DAT_0064ecd0;
extern FPSPlayer *DAT_00652cbc;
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

// FUNCTION: BIONICLE 0x4b0860
BULLET *WeaponManager::GetFreeBullet() {
    BULLET *b;
    int i;

    b = Bullets;
    for (i = 0; i < 128; i++) {
        if (!b->Active) {
            return b;
        }
        b++;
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
    if (Owner == (TargetInfo *)((char *)DAT_00652cbc + 0x890)) {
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
        if (NuStrICmp(Fp->wbuff, "speed") == 0) {
            BulletDef->BeamSpeed = NuFParGetFloat(Fp);
        } else if (NuStrICmp(Fp->wbuff, "spacing") == 0) {
            BulletDef->BeamSpacing = NuFParGetFloat(Fp);
        } else if (NuStrICmp(Fp->wbuff, "wobble") == 0) {
            BulletDef->BeamAmp = NuFParGetFloat(Fp);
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
