#include "effectsmgr.h"
#include "gamesys.h"
#include "lev.h"
#include "cutscn.h"
#include "scenemgr.h"
#include "WeaponManager.h"
#include "support.h"
#include "gui/guimaker/guimaker.h"

extern "C" {
#include <stdio.h>
#include "nustring.h"
#include "nufile.h"
#include "numem.h"
#include "gamelib/edbits.h"
#include "gamelib/edgra.h"
#include "gamelib/edptl.h"
#include "effects/objects/part.h"
#include "vfx/vfx_sys.h"
#include "nurand.h"
#include "nuvec.h"
#include "nutrig.h"
#include "gcutscn.h"
}

/* game/effectsmgr.cpp (PC 0x42dad0-0x42f750; PS2: Bionicle.ps2/effectsmgr.cpp). */

/* Other files' globals (placeholders in src/stubs/ under their addresses). */
extern char *DAT_006509e8; /* the level's data (leveldata_s) */
extern VARIPTR *DAT_0064ecd0;
extern unsigned int DAT_0064eccc;
extern float FRAMETIME;
extern int gui_input_blocked_65251c;

/* The VFX system's callbacks (cutscn.cpp and others, not decompiled yet; PS2 names). */
int fnGetNumCutscenes();
void fnGetCutsceneInfo(int id, char **name, int *info);
void fnGetCutsceneName(int id, char **name);
char fnRequestCutscene(char *name);
int fnGetNumGameFuncs();
int fnGetNumParams();
void fnGetParamInfo(int id, char **name, float **ptr);

#define CURLEV ((leveldata_s *)DAT_006509e8)

// GLOBAL: BIONICLE 0x64d410
EffectsManager *TheEffectsManager;
// GLOBAL: BIONICLE 0x64d414
RIGIDEXPLOSION *EffectsManager::RigidExplosion;
// GLOBAL: BIONICLE 0x64d41c
VFXCUTLIST *EffectsManager::VFXLoadList;

// FUNCTION: BIONICLE 0x42db00
int EffectsManager::GetPartDebris(char *Name) {
    if (Name != NULL && *Name != 0) {
        return PARTLookupType(Name);
    }
    return -1;
}

// FUNCTION: BIONICLE 0x42db20
int EffectsManager::GetPartDebrisPageOnly(char *Name, int Page) {
    if (Name != NULL && *Name != 0) {
        return PARTLookupTypePageOnly(Name, Page);
    }
    return -1;
}

// FUNCTION: BIONICLE 0x42db50
void EffectsManager::AddPartDebris(int Type, VuVec *Pos) {
    if (Type != -1) {
        AddFiniteShotPART(Type, (NUVEC *)Pos, 1);
    }
}

/* The shader description of a NUMTL, by offset (NUMTL::desc starts at 0xb8). */
#define MTL_INT(mtl, off) (*(unsigned int *)((char *)(mtl) + (off)))
#define MTL_FLOAT(mtl, off) (*(float *)((char *)(mtl) + (off)))

// FUNCTION: BIONICLE 0x42db70
void EffectsManager::InitEffectMtl(NUMTL *mtl) {
    int i;

    for (i = 3; i >= 0; i--) {
        MTL_INT(mtl, 0xcc + i * 4) = 0xff000000;
    }
    for (i = 3; i >= 0; i--) {
        MTL_INT(mtl, 0xbc + i * 4) = 0xffffffff;
    }
    for (i = 3; i >= 0; i--) {
        MTL_FLOAT(mtl, 0xdc + i * 4) = 1.0f;
    }
    for (i = 3; i >= 0; i--) {
        MTL_FLOAT(mtl, 0xec + i * 4) = 1.0f;
    }
    MTL_FLOAT(mtl, 0x130) = 1.0f;
    mtl->fxid = 0x9d;
    MTL_INT(mtl, 0xb8) = 0;
    MTL_FLOAT(mtl, 0x134) = 25.0f;
    mtl->shader_flags = mtl->shader_flags & 0xffffcfff | 0x909;
    mtl->unknown_b4 = 1;
}

// GLOBAL: BIONICLE 0x6001b0
static NAMEID EffectMtlNames[4] = {
    // STRING: BIONICLE 0x5ca078
    {3, "Silver"},
    {4, "Gold"},
    {5, "Blue"},
    {-1, 0},
};

// FUNCTION: BIONICLE 0x42dc30
void EffectsManager::InitEffectMtls() {
    NAMEID *Obj;
    NUHSPECIAL Special;
    int i;
    NUMTL *mtl;
    NUMTL **pMtl;

    pMtl = EffectMtl;
    for (i = 0; i < 10; i++) {
        EffectMtl[i] = NULL;
    }
    for (Obj = EffectMtlNames; Obj->Name != NULL; Obj++) {
        if (NuSpecialFind(GeneralScene, &Special, Obj->Name, 0) != 0) {
            EffectMtl[Obj->Id] = NuSpecialGetMtl(&Special, 0);
        }
    }

    mtl = NuMtlCreate(1);
    mtl->diffuse.r = 2.0f;
    mtl->diffuse.g = 0.0f;
    mtl->diffuse.b = 0.0f;
    mtl->attrib.colour = 0;
    mtl->sort_pri = 0xcd;
    InitEffectMtl(mtl);
    mtl->attrib.alpha = 1;
    MTL_INT(mtl, 0xcc) = 0xff0000ff;
    NuMtlUpdate(mtl);
    *pMtl = mtl;

    mtl = NuMtlCreate(1);
    mtl->diffuse.r = 0.0f;
    mtl->diffuse.g = 2.0f;
    mtl->diffuse.b = 0.0f;
    mtl->attrib.colour = 0;
    mtl->sort_pri = 0xcd;
    InitEffectMtl(mtl);
    mtl->attrib.alpha = 1;
    MTL_INT(mtl, 0xcc) = 0xff00ff00;
    NuMtlUpdate(mtl);
    EffectMtl[1] = mtl;

    mtl = NuMtlCreate(1);
    mtl->attrib.colour = 0;
    mtl->diffuse.r = 0.0f;
    mtl->diffuse.g = 0.0f;
    mtl->diffuse.b = 2.0f;
    InitEffectMtl(mtl);
    MTL_INT(mtl, 0xcc) = 0xffff0000;
    NuMtlUpdate(mtl);
    EffectMtl[2] = mtl;

    if (EffectMtl[3] == NULL) {
        mtl = NuMtlCreate(1);
        mtl->diffuse.r = 2.0f;
        mtl->diffuse.g = 0.0f;
        mtl->diffuse.b = 0.0f;
        mtl->attrib.colour = 0;
        InitEffectMtl(mtl);
        MTL_INT(mtl, 0xcc) = 0xff0000ff;
        NuMtlUpdate(mtl);
        EffectMtl[3] = mtl;
    }
    if (EffectMtl[4] == NULL) {
        mtl = NuMtlCreate(1);
        mtl->diffuse.r = 0.0f;
        mtl->diffuse.g = 2.0f;
        mtl->diffuse.b = 0.0f;
        mtl->attrib.colour = 0;
        InitEffectMtl(mtl);
        MTL_INT(mtl, 0xcc) = 0xff00ff00;
        NuMtlUpdate(mtl);
        EffectMtl[4] = mtl;
    }
    if (EffectMtl[5] == NULL) {
        mtl = NuMtlCreate(1);
        mtl->diffuse.r = 0.0f;
        mtl->diffuse.g = 0.0f;
        mtl->diffuse.b = 2.0f;
        mtl->attrib.colour = 0;
        InitEffectMtl(mtl);
        MTL_INT(mtl, 0xcc) = 0xffff0000;
        NuMtlUpdate(mtl);
        EffectMtl[5] = mtl;
    }

    mtl = NuMtlCreate(1);
    mtl->attrib.colour = 0;
    mtl->diffuse.r = 2.0f;
    mtl->diffuse.g = 2.0f;
    mtl->diffuse.b = 2.0f;
    InitEffectMtl(mtl);
    MTL_INT(mtl, 0xcc) = 0xffffffff;
    NuMtlUpdate(mtl);
    EffectMtl[6] = mtl;

    mtl = NuMtlCreate(1);
    mtl->diffuse.r = 2.0f;
    mtl->diffuse.g = 2.0f;
    mtl->diffuse.b = 0.0f;
    mtl->attrib.colour = 0;
    mtl->sort_pri = 0xcd;
    InitEffectMtl(mtl);
    mtl->attrib.alpha = 1;
    MTL_INT(mtl, 0xcc) = 0xff008cff;
    NuMtlUpdate(mtl);
    EffectMtl[7] = mtl;

    mtl = NuMtlCreate(1);
    mtl->diffuse.r = 0.5f;
    mtl->diffuse.g = 0.5f;
    mtl->diffuse.b = 0.5f;
    mtl->fxid = 0x82;
    mtl->power = 0.0625f;
    mtl->sort_pri = 300;
    mtl->attrib.colour = 0;
    mtl->attrib.alpha = 1;
    InitEffectMtl(mtl);
    MTL_INT(mtl, 0xcc) = 0xff808080;
    MTL_INT(mtl, 300) = 0xffffffff;
    MTL_FLOAT(mtl, 0xdc) = 0.02f;
    MTL_INT(mtl, 0xb8) |= 0x40428;
    MTL_FLOAT(mtl, 0x140) = 0.25f;
    MTL_FLOAT(mtl, 0x144) = 1.0f;
    MTL_FLOAT(mtl, 0x130) = 1.0f;
    NuMtlUpdate(mtl);
    EffectMtl[9] = mtl;

    for (i = 10; i != 0; i--, pMtl++) {
        mtl = *pMtl;
        if (mtl != NULL) {
            unsigned int shaders[12];
            unsigned int f = mtl->shader_flags | 0x28020;

            shaders[0] = f;
            shaders[4] = f & 0xffffffdf;
            shaders[1] = shaders[4] | 0x400000;
            shaders[3] = shaders[1] & 0xffffc7ff;
            shaders[5] = shaders[4] & 0xfffd7fff;
            shaders[7] = f | 0x600;
            shaders[11] = f & 0xffffcfff | 0x428f29;
            shaders[2] = f & 0xffffc7ff;
            shaders[8] = shaders[4] | 0x600;
            shaders[9] = shaders[4] | 0x400600;
            shaders[6] = shaders[2] & 0xffffffdf;
            shaders[10] = 0x901;
            ((void (*)(NUMTL *, unsigned int *, int))NuMtlCreateVariants)(mtl, shaders, 12);
        }
    }
}

// FUNCTION: BIONICLE 0x42e0a0
void EffectsManager::AddRigidObj() {
    RIGIDEXPLOSION *currentRigid;
    NUHSPECIAL Special;
    NUHSPECIAL *obj;
    int i;

    for (currentRigid = RigidExplosion; currentRigid != NULL; currentRigid = currentRigid->next) {
        obj = LegoObj;
        for (i = 28; i < 35; i++, obj++) {
            if (NuSpecialExistsFn(obj) == 0) {
                if (NuSpecialFind(GeneralScene, &Special, currentRigid->Name, 0) != 0) {
                    LegoObj[i] = Special;
                    currentRigid->Id = i;
                }
                break;
            }
            if (NuStrICmp(NuSpecialGetName(obj), currentRigid->Name) == 0) {
                currentRigid->Id = i;
                break;
            }
        }
    }
}

// GLOBAL: BIONICLE 0x6002d4
NAMEID EffectsManager::PartNames[4] = {
    // STRING: BIONICLE 0x5c9e90
    {1, "LEV01"},
    // STRING: BIONICLE 0x5c9e88
    {2, "GEN01"},
    // STRING: BIONICLE 0x5c9e80
    {3, "NOTHERE"},
    {4, 0},
};

// FUNCTION: BIONICLE 0x42e140
void EffectsManager::InitPartIds() {
    NAMEID *NameId;
    int Id;
    int i;

    for (i = 0; i < 4; i++) {
        PartId[i] = -1;
    }
    for (NameId = PartNames; NameId->Name != NULL; NameId++) {
        if (NameId->Name != NULL && *NameId->Name != 0) {
            Id = PARTLookupType(NameId->Name);
            if (Id != -1) {
                PartId[NameId->Id] = Id;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x42e1a0
void EffectsManager::LoadEffectsData(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End) {
    char Name[128];

    if (Lev != NULL && Lev->Scene != NULL) {
        edbitsRegisterBaseScene(Lev->Scene);
        // STRING: BIONICLE 0x5ca0a8
        sprintf(Name, "%s\\Level.ptl", Lev->Path);
        edbitsRegisterSaveFormat(
            // STRING: BIONICLE 0x5ca090
            "misc",
            // STRING: BIONICLE 0x5ca098
            "general", 0, Lev->Path,
            "Level", 0);
        if (NuFileExists(Name) != 0) {
            ParticlePage = edppLoadPage(Name, 1, Lev->Scene);
            edppStartPage((char)ParticlePage);
        }
        // STRING: BIONICLE 0x5ca080
        sprintf(Name, "%s/Level.par", Lev->Path);
        if (NuFileExists(Name) != 0) {
            LevelPartPage = edpartLoadPage(Name, 1, Lev->Scene);
            if (LevelPartPage != -1) {
                edpartStartPage((char)LevelPartPage);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x42e2b0
void EffectsManager::AddtoWeaponVFXLoadList(bulletdef_s *buldef, char slot, VARIPTR *ptr, VARIPTR *end) {
    VFXCUTLIST *cur;

    for (cur = VFXLoadList; cur != NULL; cur = cur->next) {
        if (cur->type == VFX_LOAD_BULLET && NuStrCmp(buldef->Name, cur->bulDef->Name) == 0) {
            return;
        }
    }
    cur = (VFXCUTLIST *)((BigBuffer.MemPtr->intaddr + 15) & 0xfffffff0);
    BigBuffer.MemPtr->intaddr = (BigBuffer.MemPtr->intaddr + 15) & 0xfffffff0;
    BigBuffer.MemPtr->intaddr += sizeof(VFXCUTLIST);
    if (cur != NULL) {
        memset(cur, 0, sizeof(VFXCUTLIST));
        cur->BuffPtr = ptr;
        cur->BuffEnd = end;
        cur->playerCutscene = slot;
        cur->next = VFXLoadList;
        cur->type = VFX_LOAD_BULLET;
        cur->bulDef = buldef;
        VFXLoadList = cur;
    }
}

// FUNCTION: BIONICLE 0x42e350
void EffectsManager::AddtoWeaponVFXLoadList(char *name, char type, char slot, VARIPTR *ptr, VARIPTR *end) {
    VFXCUTLIST *cur;

    for (cur = VFXLoadList; cur != NULL; cur = cur->next) {
        if (cur->type == VFX_LOAD_BULLETNAME && NuStrCmp(cur->name, name) == 0) {
            return;
        }
    }
    cur = (VFXCUTLIST *)((BigBuffer.MemPtr->intaddr + 15) & 0xfffffff0);
    BigBuffer.MemPtr->intaddr = (BigBuffer.MemPtr->intaddr + 15) & 0xfffffff0;
    BigBuffer.MemPtr->intaddr += sizeof(VFXCUTLIST);
    if (cur != NULL) {
        memset(cur, 0, sizeof(VFXCUTLIST));
        cur->BuffPtr = ptr;
        cur->BuffEnd = end;
        cur->playerCutscene = slot;
        cur->next = VFXLoadList;
        cur->type = type;
        cur->name = name;
        VFXLoadList = cur;
    }
}

// FUNCTION: BIONICLE 0x42e3f0
void EffectsManager::LoadWeaponVFXCutscenes() {
    VFXCUTLIST *curVFX;
    BULLETDEF *bulletDef;
    char forceVFXLoad;

    for (curVFX = VFXLoadList; curVFX != NULL; curVFX = curVFX->next) {
        theCutSceneManager->LoadingGlobal(curVFX->BuffPtr, curVFX->BuffEnd, curVFX->playerCutscene);
        forceVFXLoad = curVFX->playerCutscene != 0;
        switch (curVFX->type) {
        case VFX_LOAD_BULLETNAME:
            bulletDef = TheWeaponManager->GetBulletDef(TheWeaponManager->FindBulletType(curVFX->name));
            if (bulletDef != NULL) {
                break;
            }
        case VFX_LOAD_BULLET:
            bulletDef = curVFX->bulDef;
            break;
        default:
            continue;
        }
        if (bulletDef != NULL) {
            if (bulletDef->BeamVfx >= 0) {
                VFX_RequestCutscenes(bulletDef->BeamVfx, forceVFXLoad);
            }
            if (bulletDef->MuzzleVfx >= 0) {
                VFX_RequestCutscenes(bulletDef->MuzzleVfx, forceVFXLoad);
            }
            if (bulletDef->DetonateVfx >= 0) {
                VFX_RequestCutscenes(bulletDef->DetonateVfx, forceVFXLoad);
            }
            if (bulletDef->PlasmaVfx >= 0) {
                VFX_RequestCutscenes(bulletDef->PlasmaVfx, forceVFXLoad);
            }
        }
    }
    theCutSceneManager->LoadingGlobal(NULL, NULL, -1);
}

// FUNCTION: BIONICLE 0x42e4d0
void EffectsManager::LoadGrassFile() {
    char Name[256];

    // STRING: BIONICLE 0x5ca0d8
    Game.MemWatchStart("Grass");
    GrassPage = -1;
    edgraClumpsReset();
    // STRING: BIONICLE 0x5ca0c8
    sprintf(Name, "%s/level.gra", CURLEV->Path);
    if (NuFileSize(Name) > 0) {
        GrassPage = edgraLoadPage(Name, CURLEV->Scene, SceneMgr->GetTerrain(), DAT_0064ecd0, (VARIPTR *)&DAT_0064eccc);
        edgraStartPage((char)GrassPage);
    }
    Game.MemWatchStop();
}

/* The last four frame times (the particle thinning follows the slowest). */
// GLOBAL: BIONICLE 0x64d424
static float FrameTimes[4];
// GLOBAL: BIONICLE 0x64d434
static int FrameTimeIndx;

// FUNCTION: BIONICLE 0x42e590
void EffectsManager::ProcessEvenWhenPaused(gamepad_s *GamePad, NUPAD **Pad) {
    float slowest;

    if (Game.GenFlags[0x68] == 0) {
        FrameTimes[FrameTimeIndx] = FRAMETIME;
        FrameTimeIndx = (FrameTimeIndx + 1) % 4;
        slowest = FrameTimes[0] > FrameTimes[1] ? FrameTimes[0] : FrameTimes[1];
        slowest = FrameTimes[2] > slowest ? FrameTimes[2] : slowest;
        slowest = FrameTimes[3] > slowest ? FrameTimes[3] : slowest;
        slowest *= 50.0f;
        Game.ParticleThinning = slowest < 4.0f ? slowest : 4.0f;
        DebrisSetThinningLevel(Game.ParticleThinning);
        UpdateParts(Game.Field3c0 != 0 && gui_input_blocked_65251c == 0 ? 0.0f : FRAMETIME);
    }
}

// FUNCTION: BIONICLE 0x42e690
void EffectsManager::Slot30() {
    int paused;

    if (Game.Field3c0 != 0 && gui_input_blocked_65251c == 0) {
        paused = 1;
    } else {
        paused = 0;
    }
    DrawParts(paused);
}

// FUNCTION: BIONICLE 0x42e6c0
void Squiggle::Update(VuVec &_A, VuVec &_B, float _ValidTime) {
    A = _A;
    B = _B;
    ValidTime = _ValidTime;
    InitValidTime = _ValidTime;
}

// FUNCTION: BIONICLE 0x42e710
void Squiggle::Process() {
    float t;
    float fStep;
    int a;

    t = ValidTime - FRAMETIME;
    ValidTime = t > 0.0f ? t : 0.0f;
    fRandomLife -= FRAMETIME;
    if (fRandomLife <= 0.0f) {
        bRandomStateOn = 0xffffffff - bRandomStateOn;
        if (bRandomStateOn != 0) {
            fRandomLife = NuRandFloat() * BeamFlickerOnSpread + BeamFlickerOnBase;
        } else {
            fRandomLife = NuRandFloat() * BeamFlickerOffSpread + BeamFlickerOffBase;
        }
    }
    a = (int)(RotationOffsVal * 65536.0f);
    fStep = NU_SIN_LUT(a) * BeamAmp * FRAMETIME;
    fStep *= BeamSpeed;
    Rotations = fStep + FRAMETIME * BeamSpeed + Rotations;
    if (Rotations > 1.0f) {
        Rotations -= 1.0f;
    } else if (Rotations < 0.0f) {
        Rotations += 1.0f;
    }
    RotationOffsVal = FRAMETIME * BeamAmpSpeed + RotationOffsVal;
    if (RotationOffsVal > 1.0f) {
        RotationOffsVal -= 1.0f;
    }
}

// FUNCTION: BIONICLE 0x42e820
int Plasma::IsPlasmaCutscene(instNUGCUTSCENE_s *icut) {
    int i;

    if (m_PlasmaVfxHandle >= 0) {
        for (i = 0; i < 2; i++) {
            if (icut == VFX_GetIcut(m_PlasmaVfxHandle, i)) {
                return 1;
            }
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x42e860
int PlasmaMgr::IsPlasmaCutscene(instNUGCUTSCENE_s *icut) {
    int i;

    if (icut != NULL && icut->ichars != NULL) {
        for (i = 0; i < 8; i++) {
            if (Plasma_instances[i].IsPlasmaCutscene(icut) != 0) {
                return Plasma_instances[i].UniqueId + 1;
            }
        }
        return 0;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x42e8c0
int PlasmaMgr::GetPlasmaJointMatrices(int plasma, int num_joints, NUMTX **xmtx) {
    if (plasma >= 0 && plasma < 8) {
        return Plasma_instances[plasma].GetPlasmaJointMatrices(num_joints, xmtx);
    }
    return 0;
}

// GLOBAL: BIONICLE 0x6002f8
static int PlasmaRippleLife = 8;
// GLOBAL: BIONICLE 0x6002fc
static int PlasmaSineSteps = 10;

// FUNCTION: BIONICLE 0x42e8f0
void PlasmaMgr::Process() {
    int i;
    int increment;
    Plasma *plasma;

    if (m_BeamWidthScale > 1.0f) {
        m_BeamWidthScale = 1.0f;
    }
    plasma = Plasma_instances;
    for (i = 0; i < 8; i++, plasma++) {
        if (plasma->m_PlasmaVfxHandle >= 0 && plasma->m_PlasmaVfxUpdated == 0) {
            VFX_Release(plasma->m_PlasmaVfxHandle);
            plasma->m_PlasmaVfxHandle = -1;
            plasma->ValidTime = 0.0f;
        }
        plasma->m_PlasmaVfxUpdated = 0;
    }
    increment = 0;
    m_RippleTimer = FRAMETIME + m_RippleTimer;
    if (m_RippleTimer > 1.0f / 30.0f) {
        do {
            m_RippleTimer -= 1.0f / 30.0f;
            increment++;
        } while (m_RippleTimer > 1.0f / 30.0f);
        if (increment > 0) {
            for (i = 0; i < 6; i++) {
                if (i < 1 || m_Ripple[i] != -1 || NuRandFloat() >= 0.05f) {
                    if (m_Ripple[i] >= 0) {
                        m_Ripple[i] += increment;
                        if (i > 0 && m_Ripple[i] > PlasmaRippleLife * 4) {
                            m_Ripple[i] = -1;
                            if (m_RippleVfxId[i] >= 0) {
                                VFX_Release(m_RippleVfxId[i]);
                                m_RippleVfxId[i] = -1;
                            }
                        }
                    }
                } else {
                    m_Ripple[i] = 0;
                }
            }
        }
    }
    m_PlasmaSineRotation += (int)(FRAMETIME * 32768.0f);
    m_PlasmaSineRotationSlow += (int)(FRAMETIME * 21845.0f);
    for (i = 0; i < PlasmaSineSteps; i++) {
        m_PlasmaSinePhase[i] = NU_SIN_LUT(m_PlasmaSineRotation - 65536 * i / PlasmaSineSteps);
    }
    m_PlasmaSinePhaseSlow = NU_SIN_LUT(m_PlasmaSineRotationSlow);
    m_PlasmaSinePhaseFast = NU_SIN_LUT(m_PlasmaSineRotationSlow * 3);
}

// FUNCTION: BIONICLE 0x42eb70
void PlasmaMgr::Reset() {
    int i;

    m_PlasmaSineRotation = 0;
    m_BeamWidthScale = 0.0f;
    m_RippleTimer = 0.0f;
    for (i = 0; i < 6; i++) {
        m_Ripple[i] = -1;
        m_RippleVfxId[i] = -1;
    }
    for (i = 0; i < 8; i++) {
        Plasma_instances[i].Mgr = this;
    }
}

// GLOBAL: BIONICLE 0x600200
static NAMEID LegoObjNames[26] = {
    // STRING: BIONICLE 0x5ca024
    {0, "LegoAmmo_A_Lvl1"},
    // STRING: BIONICLE 0x5ca014
    {1, "LegoAmmo_B_Lvl1"},
    // STRING: BIONICLE 0x5ca004
    {2, "LegoAmmo_C_Lvl1"},
    // STRING: BIONICLE 0x5c9ff4
    {3, "LegoAmmo_D_Lvl1"},
    // STRING: BIONICLE 0x5c9fe4
    {4, "LegoAmmo_E_Lvl1"},
    // STRING: BIONICLE 0x5c9fd4
    {5, "LegoAmmo_F_Lvl1"},
    // STRING: BIONICLE 0x5c9fc4
    {6, "LegoAmmo_A_Lvl2"},
    // STRING: BIONICLE 0x5c9fb4
    {7, "LegoAmmo_B_Lvl2"},
    // STRING: BIONICLE 0x5c9fa4
    {8, "LegoAmmo_C_Lvl2"},
    // STRING: BIONICLE 0x5c9f94
    {9, "LegoAmmo_D_Lvl2"},
    // STRING: BIONICLE 0x5c9f84
    {10, "LegoAmmo_E_Lvl2"},
    // STRING: BIONICLE 0x5c9f74
    {11, "LegoAmmo_F_Lvl2"},
    // STRING: BIONICLE 0x5c9f64
    {12, "LegoAmmo_A_Lvl3"},
    // STRING: BIONICLE 0x5c9f54
    {13, "LegoAmmo_B_Lvl3"},
    // STRING: BIONICLE 0x5c9f44
    {14, "LegoAmmo_C_Lvl3"},
    // STRING: BIONICLE 0x5c9f34
    {15, "LegoAmmo_D_Lvl3"},
    // STRING: BIONICLE 0x5c9f24
    {16, "LegoAmmo_E_Lvl3"},
    // STRING: BIONICLE 0x5c9f14
    {17, "LegoAmmo_F_Lvl3"},
    // STRING: BIONICLE 0x5c9f04
    {18, "Canister_Chrome"},
    // STRING: BIONICLE 0x5c9ef4
    {19, "Canister_Blue"},
    // STRING: BIONICLE 0x5c9edc
    {20, "Bionicle_HealthHeart"},
    // STRING: BIONICLE 0x5c9ec0
    {21, "Bionicle_Gold_HealthHeart"},
    // STRING: BIONICLE 0x5c9eb0
    {25, "Zamor_Silver"},
    // STRING: BIONICLE 0x5c9ea4
    {26, "Zamor_Gold"},
    // STRING: BIONICLE 0x5c9e98
    {27, "Zamor_Black"},
    {-1, 0},
};

// GLOBAL: BIONICLE 0x6001d0
static NAMEID AchievementObjNames[6] = {
    // STRING: BIONICLE 0x5ca064
    {0, "achievementlocked"},
    {1, "ACHLEVEL_4"},
    {2, "ACHLEVEL_3"},
    {3, "ACHLEVEL_2"},
    {4, "ACHLEVEL_1"},
    {-1, 0},
};

// FUNCTION: BIONICLE 0x42ec00
void EffectsManager::InitLegoObj() {
    NAMEID *Obj;
    NUHSPECIAL Special;

    for (Obj = LegoObjNames; Obj->Name != NULL; Obj++) {
        if (NuSpecialFind(GeneralScene, &Special, Obj->Name, 0) != 0) {
            LegoObj[Obj->Id] = Special;
        }
    }
    for (Obj = AchievementObjNames; Obj->Name != NULL; Obj++) {
        if (NuSpecialFind(GeneralScene, &Special, Obj->Name, 0) != 0) {
            AchievementObj[Obj->Id] = Special;
        }
    }
    AddRigidObj();
}

// FUNCTION: BIONICLE 0x42ecd0
PlasmaMgr::PlasmaMgr() {
}

// FUNCTION: BIONICLE 0x42eda0
void SquiggleMgr::Process() {
    int i;

    for (i = 0; i < 8; i++) {
        if (Squiggles[i].ValidTime != 0.0f) {
            Squiggles[i].Process();
        }
    }
}

// FUNCTION: BIONICLE 0x42ede0
void SquiggleMgr::Reset() {
    int i;

    for (i = 0; i < 8; i++) {
        Squiggles[i].Reset();
    }
}

// FUNCTION: BIONICLE 0x42ee40
void Squiggle::Init(int _UniqueId, VuVec &_A, VuVec &_B, bulletdef_s *pDef, float _ValidTime) {
    A = _A;
    B = _B;
    UniqueId = _UniqueId;
    ValidTime = _ValidTime;
    InitValidTime = _ValidTime;
    Rotations = 0.0f;
    if (pDef != NULL) {
        ElecSizeW = pDef->ElecSizeW;
        ElecSizeL = pDef->ElecSizeL;
        ElecWibbleAmt = pDef->ElecWibbleAmt;
        ElecArcSize = pDef->ElecArcSize;
        BeamSpeed = pDef->BeamSpeed;
        BeamAmp = pDef->BeamAmp;
        BeamAmpSpeed = pDef->BeamAmpSpeed;
        BeamAmpScale = pDef->BeamAmpScale;
        BeamFlickerOnBase = pDef->BeamFlickerOnBase;
        BeamFlickerOnSpread = pDef->BeamFlickerOnSpread;
        BeamFlickerOffBase = pDef->BeamFlickerOffBase;
        BeamFlickerOffSpread = pDef->BeamFlickerOffSpread;
        iMtl = pDef->TendrilMtl;
    } else {
        ElecSizeW = 0.5f;
        ElecSizeL = 1.0f;
        ElecWibbleAmt = 0.0f;
        ElecArcSize = 0.2f;
        BeamSpeed = 1.1f;
        BeamAmp = 0.5f;
        BeamAmpSpeed = 0.8f;
        BeamAmpScale = 0.2f;
        BeamFlickerOnBase = 3.4028235e+38f;
        BeamFlickerOnSpread = 0.0f;
        BeamFlickerOffBase = 0.0f;
        BeamFlickerOffSpread = 0.0f;
        iMtl = -1;
    }
    bRandomStateOn = 1;
    fRandomLife = GetRandomTime();
    RotationOffsVal = 0.0f;
}

// FUNCTION: BIONICLE 0x42f380
int SquiggleMgr::Add(int UniqueId, int &Indx, VuVec &A, VuVec &B, bulletdef_s *pDef, float fValidTime) {
    if (Indx >= 0 && Squiggles[Indx].ValidTime != 0.0f && Squiggles[Indx].UniqueId == UniqueId) {
        Squiggles[Indx].Update(A, B, fValidTime);
        return 1;
    }
    if (Indx == -2) {
        Indx = 0;
        do {
            if (Squiggles[Indx].ValidTime != 0.0f && Squiggles[Indx].UniqueId == UniqueId) {
                Squiggle *s = &Squiggles[Indx];
                s->A = A;
                s->B = B;
                s->ValidTime = fValidTime;
                s->InitValidTime = fValidTime;
                return 1;
            }
            Indx++;
        } while (Indx < 8);
    }
    Indx = 0;
    do {
        if (Squiggles[Indx].ValidTime == 0.0f) {
            Squiggles[Indx].Init(UniqueId, A, B, pDef, fValidTime);
            return 1;
        }
        Indx++;
    } while (Indx < 8);
    Indx = -1;
    return 0;
}

// FUNCTION: BIONICLE 0x42f4d0
void SquiggleMgr::BeginLevel(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End) {
    int i;

    for (i = 0; i < 8; i++) {
        Squiggles[i].Reset();
    }
}

// FUNCTION: BIONICLE 0x42f530
void Squiggle::Render() {
    VuVec Points[3];
    VuVec Forward;
    int i;

    if (bRandomStateOn) {
        Points[0] = A;
        for (i = 1; i > -1; i--) {
            NuVecLerp((NUVEC *)&Points[2 - i], (NUVEC *)&B, (NUVEC *)&A, 1.0f / (float)(1 << i));
        }
        Forward = Points[2] - Points[1];
        NuVecNorm((NUVEC *)&Forward, (NUVEC *)&Forward);
    }
}

// FUNCTION: BIONICLE 0x42f6a0
void SquiggleMgr::Render() {
    int i;

    for (i = 0; i < 8; i++) {
        if (Squiggles[i].ValidTime != 0.0f) {
            Squiggles[i].Render();
        }
    }
}

// FUNCTION: BIONICLE 0x42f250
void EffectsManager::ExitLevel(leveldata_s *Lev, int Completed) {
    if (LevelPartPage >= 0) {
        edpartStopPage((char)LevelPartPage);
        edpartClearPage((char)LevelPartPage);
        LevelPartPage = -1;
    }
    if (ParticlePage >= 0) {
        edppStopPage((char)ParticlePage);
        edppClearPage((char)ParticlePage);
        ParticlePage = -1;
    }
    InitPartIds();
    VFXLoadList = NULL;
    edgraStopPage((char)GrassPage);
}

// FUNCTION: BIONICLE 0x42f2e0
void EffectsManager::Reset() {
    VFX_Reset();
    ResetParts();
    SquigMgr.Reset();
    PlasMgr.Reset();
}

// FUNCTION: BIONICLE 0x42f310
void EffectsManager::Process(gamepad_s *GamePad, NUPAD **Pad) {
    if (Game.GenFlags[0x68] == 0) {
        SquigMgr.Process();
        PlasMgr.Process();
        VFX_Process(Game.Field3c0 != 0 && gui_input_blocked_65251c == 0 ? 0.0f : FRAMETIME);
        Game.PlayerTint = 0;
    }
}

// FUNCTION: BIONICLE 0x42f620
void EffectsManager::BeginLevel(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End) {
    NUHSPECIAL Special;

    Reset();
    InitPartIds();
    // STRING: BIONICLE 0x5ca0b8
    if (NuSpecialFind(GeneralScene, &Special, "ENEMY_SHIELD", 0) != 0) {
        ShieldObj = Special;
    }
    LoadWeaponVFXCutscenes();
    LoadGrassFile();
    SquigMgr.BeginLevel(Lev, Pntr, End);
}

// FUNCTION: BIONICLE 0x42f6e0
void EffectsManager::PostRender(int Flags) {
    if (Game.GenFlags[0x68] == 0) {
        VFX_Render(Game.Field3c0 != 0 && gui_input_blocked_65251c == 0 ? 1 : 0);
        DrawParts(Game.Field3c0 != 0 && gui_input_blocked_65251c == 0 ? 1 : 0);
        SquigMgr.Render();
    }
}

/* The PS2's VuMtx product, out of line (a in ecx, b in eax, the destination on the stack):
 * the same code as creature.cpp's copy at 0x405430, called only from the front end
 * (0x4384c1, 0x4384fa). Written as a global the compiler passes everything on the stack
 * (61%); the register convention needs an in-file caller of a static. */
// FUNCTION: BIONICLE 0x42f750
void EffectsMtxMul(VuMtx *out, VuMtx *a, VuMtx *b) {
    VuMtx r;

    r.m[0][0] = a->m[0][0] * b->m[0][0] + a->m[0][1] * b->m[1][0] + a->m[0][2] * b->m[2][0];
    r.m[0][1] = a->m[0][0] * b->m[0][1] + a->m[0][1] * b->m[1][1] + a->m[0][2] * b->m[2][1];
    r.m[0][2] = a->m[0][0] * b->m[0][2] + a->m[0][1] * b->m[1][2] + a->m[0][2] * b->m[2][2];
    r.m[0][3] = 0.0f;
    r.m[1][0] = a->m[1][0] * b->m[0][0] + a->m[1][1] * b->m[1][0] + a->m[1][2] * b->m[2][0];
    r.m[1][1] = a->m[1][0] * b->m[0][1] + a->m[1][1] * b->m[1][1] + a->m[1][2] * b->m[2][1];
    r.m[1][2] = a->m[1][0] * b->m[0][2] + a->m[1][1] * b->m[1][2] + a->m[1][2] * b->m[2][2];
    r.m[1][3] = 0.0f;
    r.m[2][0] = a->m[2][0] * b->m[0][0] + a->m[2][1] * b->m[1][0] + a->m[2][2] * b->m[2][0];
    r.m[2][1] = a->m[2][0] * b->m[0][1] + a->m[2][1] * b->m[1][1] + a->m[2][2] * b->m[2][1];
    r.m[2][2] = a->m[2][0] * b->m[0][2] + a->m[2][1] * b->m[1][2] + a->m[2][2] * b->m[2][2];
    r.m[2][3] = 0.0f;
    r.m[3][0] = a->m[3][0] * b->m[0][0] + a->m[3][1] * b->m[1][0] + a->m[3][2] * b->m[2][0] + b->m[3][0];
    r.m[3][1] = a->m[3][0] * b->m[0][1] + a->m[3][1] * b->m[1][1] + a->m[3][2] * b->m[2][1] + b->m[3][1];
    r.m[3][2] = a->m[3][0] * b->m[0][2] + a->m[3][1] * b->m[1][2] + a->m[3][2] * b->m[2][2] + b->m[3][2];
    r.m[3][3] = 1.0f;
    NuMtxCopy((NUMTX *)out, (NUMTX *)&r);
}

// FUNCTION: BIONICLE 0x42f240
EffectsManager::~EffectsManager() {
}

// FUNCTION: BIONICLE 0x42ef90
EffectsManager::EffectsManager() {
    char Name[128];

    Type = TT_EFFECTSMANAGER;
    TheEffectsManager = this;
    LevelPartPage = -1;
    GeneralPartPage = -1;
    ParticlePage = -1;
    // STRING: BIONICLE 0x5ca154
    Game.MemWatchStart("Init Parts");
    InitParts(110, DAT_0064ecd0, (VARIPTR *)&DAT_0064eccc);
    Game.MemWatchStop();
    // STRING: BIONICLE 0x5ca14c
    Game.MemWatchStart("Scene");
    DAT_0064ecd0->intaddr = (DAT_0064ecd0->intaddr + 0x3f) & 0xffffffc0;
    // STRING: BIONICLE 0x5ca13c
    GeneralScene = theCutSceneManager->FindScene("misc/things.gsc");
    edbitsRegisterThingsScene(GeneralScene);
    Game.MemWatchStop();
    InitLegoObj();
    InitEffectMtls();
    NuMtlSetCurrentRenderPlane(0xf);
    // STRING: BIONICLE 0x5ca134
    Game.MemWatchStart("Gen.Par");
    // STRING: BIONICLE 0x5ca120
    NuStrCpy(Name, "Misc\\General.PAR");
    if (NuFileExists(Name) != 0) {
        GeneralPartPage = edpartLoadPage(Name, 0, GeneralScene);
        if (GeneralPartPage != -1) {
            edpartStartPage((char)GeneralPartPage);
        }
    }
    NuMtlSetCurrentRenderPlane(0);
    Game.MemWatchStop();
    InitPartIds();
    // STRING: BIONICLE 0x5ca114
    Game.MemWatchStart("VFX Init");
    VFX_Init(DAT_0064ecd0, *(VARIPTR *)&DAT_0064eccc, 20, 0x1000, (char)(Game.GenFlags[0x62] | Game.GenFlags[0x2e]));
    Game.MemWatchStop();
    VFX_RegisterScene(GeneralScene);
    VFX_RegisterCallback(VFX_CB_GETNUMPARAMS, (void *)fnGetNumParams);
    VFX_RegisterCallback(VFX_CB_GETPARAMINFO, (void *)fnGetParamInfo);
    VFX_RegisterCallback(VFX_CB_REQUESTCUTSCENE, (void *)fnRequestCutscene);
    VFX_RegisterCallback(VFX_CB_GETCUTSCENENAME, (void *)fnGetCutsceneName);
    VFX_RegisterCallback(VFX_CB_GETNUMCUTSCENES, (void *)fnGetNumCutscenes);
    VFX_RegisterCallback(VFX_CB_GETCUTSCENEINFO, (void *)fnGetCutsceneInfo);
    VFX_RegisterCallback(VFX_CB_GETNUMGAMEFUNCS, (void *)fnGetNumGameFuncs);
    // STRING: BIONICLE 0x5ca108
    Game.MemWatchStart("VFX Load");
    VFX_LoadData("VFX.cfg", DAT_0064ecd0, *(VARIPTR *)&DAT_0064eccc, (char)Game.GenFlags[0x2e]);
    Game.MemWatchStop();
    VFX_SetFailsafeTimeout(10);
    // STRING: BIONICLE 0x5ca0f4
    NuSpecialFind(GeneralScene, &LaserEyeObj, "green_laser", 0);
}
