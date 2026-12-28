#define DYNO_EARLY_NEW
#include "DynoSDK/Toolkit/Memory.h"
struct DynoScene;
template <> struct DynoEarlyNew<DynoScene> {
    enum { value = 1 };
};
#include "scenemgr.h"
#include "DynoSDK/Engine/DynoScene.h"
#include "gamesys.h"
#include "support.h"
#include "WeaponManager.h"
#include "pickup.h"
#include "DynoSDK/Geoms/KdTerrain.h"
#include "DynoSDK/Toolkit/Memory.h"
#include "lev.h"
#include "DynoSDK/Entities/RigidBody.h"
#include "DynoSDK/Engine/RigidMass.h"
#include "creaturemgr.h"
#include "terrchar.h"
#include "target.h"

extern "C" {
#include "numemblk.h"
#include "nustring.h"
}

extern NUCAMERA global_camera;
extern float FRAMETIME;
#define TERRCHAR(c) (*CREATURE_TERRCHAR(c))
extern TargetManager *TheTargetManager;
extern CreatureManager *theCreatureManager;
extern "C" void edbitsRegisterBaseTerrain(void *ter);
void PartTerrInit(DynoScene *scene, int mode);
void EdTerrainSetRayTerrain(KdTerrain *terrain);
void EdTerrainSetTerrain(KdTerrain *terrain);
extern char *DAT_006509e8;
extern VARIPTR *DAT_0064ecd0;
extern ShockWaveDesc **DAT_0069a820;
extern VARIPTR *ParseBufferPtr;
extern float FRAMETIME;
char *readcfgStringAlloc(char *String);
unsigned int GetDamageType(NUFPAR *Fp);

/* game/SceneMgr.cpp (PS2: Bionicle.ps2/SceneMgr.cpp, PC 0x49fc30 here; the rest of it is not
 * decompiled yet). */

// FUNCTION: BIONICLE 0x49fc30
KdTerrain *SceneManager::GetTerrain() {
    return Scene->GetTerrain();
}

/* The settings the CFG's GLOBAL block gives (the PS2's initial values). */
// GLOBAL: BIONICLE 0x605c00
int SceneManager::MAXPAIRS = 0x800;
// GLOBAL: BIONICLE 0x605c04
int SceneManager::MAXCONTACTS = 0x800;
// GLOBAL: BIONICLE 0x605c08
int SceneManager::MAXCONSTRAINTS = 0x800;
// GLOBAL: BIONICLE 0x605c0c
int SceneManager::MAXBODIES = 100;
// GLOBAL: BIONICLE 0x605c10
int SceneManager::MAXBOXES = 50;
// GLOBAL: BIONICLE 0x605c14
int SceneManager::MAXELLIPSES = 100;
// GLOBAL: BIONICLE 0x69a834
int SceneManager::MAXSPHERES = 0;

/* Whether the terrain gets the PARTTERRAIN setting at level start. */
// GLOBAL: BIONICLE 0x605c18
static int PARTTERRAIN = 1;

/* What a SHOCKWAVE block starts from. */
// GLOBAL: BIONICLE 0x605c1c
static ShockWaveDesc ShockWaveDefault = {
    "default", 0.2f, 20.0f, 30.0f, 1.5f, 910.0f, 0.0f, 0.0f, 0.0f, 0};

// GLOBAL: BIONICLE 0x69a820
ShockWaveDesc **SceneManager::m_ShockWaveDescs;
// GLOBAL: BIONICLE 0x69a828
NUMEMBLK *ShockWave::memblk;
// GLOBAL: BIONICLE 0x69a82c
int SceneManager::m_MaxShockWaveDescs;
// GLOBAL: BIONICLE 0x67001c
int SceneManager::m_NumShockWaveDescs;

/* The physics time not yet stepped. */
// GLOBAL: BIONICLE 0x69a83c
static float TimeLeft;

// FUNCTION: BIONICLE 0x49fb30
SceneManager::~SceneManager() {
    SceneMgr = NULL;
}

// FUNCTION: BIONICLE 0x49fb50
void SceneManager::xMaxPairs(NUFPAR *Fp) {
    MAXPAIRS = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x49fb70
void SceneManager::xMaxContacts(NUFPAR *Fp) {
    MAXCONTACTS = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x49fb90
void SceneManager::xMaxConstraints(NUFPAR *Fp) {
    MAXCONSTRAINTS = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x49fbb0
void SceneManager::xMaxBodies(NUFPAR *Fp) {
    MAXBODIES = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x49fbd0
void SceneManager::xMaxBoxes(NUFPAR *Fp) {
    MAXBOXES = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x49fbf0
void SceneManager::xMaxSpheres(NUFPAR *Fp) {
    MAXSPHERES = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x49fc10
void SceneManager::xMaxEllipses(NUFPAR *Fp) {
    MAXELLIPSES = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x49fd40
void SceneManager::Render(int Param) {
    Scene->RenderInstances();
    if (Game.GenFlags[0x34] != 0) {
        Scene->RenderTerrain();
    }
    if (Game.GenFlags[0x35] != 0) {
        Scene->RenderColliders();
    }
    if (Game.GenFlags[0x36] != 0) {
        Scene->RenderGeoms();
    }
    if (Game.GenFlags[0x37] != 0) {
        Scene->RenderContactPoints();
    }
    if (Game.GenFlags[0x38] != 0) {
        Scene->RenderIslands();
    }
}

// FUNCTION: BIONICLE 0x49fde0
void SceneManager::xMaxShockWaves(NUFPAR *Fp) {
    m_MaxShockWaveDescs = NuFParGetInt(Fp);
    m_ShockWaveDescs = (ShockWaveDesc **)((ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3);
    ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3;
    ParseBufferPtr->intaddr += m_MaxShockWaveDescs * (int)sizeof(ShockWaveDesc *);
}

// FUNCTION: BIONICLE 0x49fe30
void SceneManager::xShockWave(NUFPAR *Fp) {
    ShockWaveDesc *desc;

    desc = (ShockWaveDesc *)ParseBufferPtr->intaddr;
    ParseBufferPtr->intaddr += sizeof(ShockWaveDesc);
    *desc = ShockWaveDefault;
    NuFParGetWord(Fp);
    desc->Name = readcfgStringAlloc(Fp->wbuff);
    desc->Time = NuFParGetFloat(Fp);
    desc->InnerRadius = NuFParGetFloat(Fp);
    desc->OuterRadius = NuFParGetFloat(Fp);
    desc->Velocity = NuFParGetFloat(Fp);
    desc->Deviation = (float)(int)(NuFParGetFloat(Fp) * 182.04445f);
    desc->CameraShake = NuFParGetFloat(Fp);
    desc->Damage = NuFParGetFloat(Fp);
    desc->DamageFlags = GetDamageType(Fp);
    m_ShockWaveDescs[m_NumShockWaveDescs] = desc;
    m_NumShockWaveDescs++;
}

// FUNCTION: BIONICLE 0x49fdc0
void SceneManager::Reset() {
    Scene->Reset();
    theRigidHelper.Reset();
}

// FUNCTION: BIONICLE 0x4a0000
int SceneManager::RemoveDependancies(int DepType, bh_intptr_t Id) {
    ShockWave *wave;

    if (DepType == 1) {
        for (wave = m_ShockWaves.head; wave != NULL; wave = wave->next) {
            if ((bh_intptr_t)wave->Owner == Id) {
                wave->Owner = NULL;
            }
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4a0030
void SceneManager::ClearShockWaves() {
    ShockWave *wave;
    ShockWave *next;

    wave = m_ShockWaves.head;
    while (wave != NULL) {
        next = wave->next;
        if (next != NULL) {
            next->prev = wave->prev;
        } else {
            m_ShockWaves.tail = wave->prev;
        }
        if (wave->prev != NULL) {
            wave->prev->next = wave->next;
        } else {
            m_ShockWaves.head = wave->next;
        }
        wave->next = NULL;
        wave->prev = NULL;
        m_ShockWaves.m_count--;
        NuMemBlkFree(ShockWave::memblk, wave);
        wave = next;
    }
}

// FUNCTION: BIONICLE 0x4a0660
void SceneManager::ExitLevel(leveldata_s *Lev, int Completed) {
    theRigidHelper.ClearAll();
    ClearShockWaves();
}

// FUNCTION: BIONICLE 0x4a0980
void SceneManager::Process(gamepad_s *GamePad, NUPAD **Pad) {
    float dt;
    float t;

    ProcessShockWaves();
    ProcessBodies();
    Scene->UseFancyCast(Game.GenFlags[0x59] == 0);
    dt = Scene->GetTimeStep();
    t = FRAMETIME + TimeLeft;
    if (t >= 0.1f) {
        t = 0.1f;
    }
    while (t >= dt) {
        Scene->Evolve();
        t -= dt;
    }
    TimeLeft = t;
}

// FUNCTION: BIONICLE 0x4a0970
void SceneManager::LoadLevelData(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End) {
    Initialise();
}

// FUNCTION: BIONICLE 0x49fee0
int SceneManager::GetShockWaveId(char *Name) {
    int i;

    for (i = 0; i < m_NumShockWaveDescs; i++) {
        if (NuStrICmp(Name, m_ShockWaveDescs[i]->Name) == 0) {
            return i;
        }
    }
    return -1;
}

// FUNCTION: BIONICLE 0x4a0810
void SceneManager::AddShockWave(int Id, VuVec &Pos, TargetInfo *Owner, int DamageFlags) {
    ShockWave *wave;

    wave = (ShockWave *)NuMemBlkAlloc(ShockWave::memblk);
    if (wave != NULL) {
        memset(wave, 0, sizeof(ShockWave));
        wave->next = NULL;
        wave->prev = NULL;
        wave->Pos = Pos;
        wave->T = 0.0f;
        wave->R = 0.0f;
        wave->Desc = m_ShockWaveDescs[Id];
        wave->Owner = Owner;
        wave->DamageFlags = DamageGetSourceFlags(Owner) | wave->Desc->DamageFlags | DamageFlags;
        wave->next = NULL;
        wave->prev = m_ShockWaves.tail;
        if (m_ShockWaves.tail != NULL) {
            m_ShockWaves.tail->next = wave;
        }
        m_ShockWaves.tail = wave;
        if (m_ShockWaves.head == NULL) {
            m_ShockWaves.head = wave;
        }
        m_ShockWaves.m_count++;
    }
}

// FUNCTION: BIONICLE 0x4a0a30
void SceneManager::AddShockWave(char *name, VuVec &Pos, TargetInfo *Owner, int DamageFlags) {
    int id;

    id = GetShockWaveId(name);
    if (id != -1) {
        AddShockWave(id, Pos, Owner, 0);
    }
}

// FUNCTION: BIONICLE 0x4a0090
int ShockWave::Process(int NumBodies, RigidBody **BodyList) {
    RigidBodyData *BodyData;
    VuVec dv;
    VuVec im_vec;
    float dist2;
    float oldR;
    float oldR2;
    float R2;
    float InnerRadius2;
    float l;
    float im;
    int done;
    int i;
    RigidBody *Body;
    VuMtx *T;
    Creature *cr;

    oldR = R;
    oldR2 = oldR * oldR;
    R = FRAMETIME / Desc->Time * Desc->OuterRadius + R;
    if (R > Desc->OuterRadius) {
        R = Desc->OuterRadius;
    }
    R2 = R * R;
    InnerRadius2 = Desc->InnerRadius * Desc->InnerRadius;
    for (i = 0; i < NumBodies; i++) {
        Body = BodyList[i];
        BodyData = (RigidBodyData *)Body->AppData;
        if (BodyData != NULL && (BodyData->Flags & 2) != 0 &&
            (BodyData->Owner == NULL || ((Creature *)BodyData->Owner)->NoShockwaveImpulse == 0)) {
            T = &Body->GetTransform();
            dist2 = VuVecDistSqr(&Pos, (VuVec *)&T->m[3][0], &dv);
            if (dist2 >= oldR2 && dist2 < R2 && (Desc->DamageFlags & 0xc00000) != 0) {
                if (dist2 < InnerRadius2) {
                    im = Desc->Velocity;
                } else {
                    l = NuFsqrt(dist2);
                    im = (1.0f - (l - Desc->InnerRadius) / (Desc->OuterRadius - Desc->InnerRadius)) * Desc->Velocity;
                }
                Body->WakeUp();
                if ((Desc->DamageFlags & 0x400000) != 0) {
                    im_vec = BodyData->ContactNormal;
                    if (Desc->Deviation > 0.0f) {
                        NuVecRotateX((NUVEC *)&im_vec, (NUVEC *)&im_vec, (NUANG)(NuRandFloat() * Desc->Deviation));
                        NuVecRotateY((NUVEC *)&im_vec, (NUVEC *)&im_vec, (NUANG)(NuRandFloat() * Desc->Deviation));
                        NuVecRotateZ((NUVEC *)&im_vec, (NUVEC *)&im_vec, (NUANG)(NuRandFloat() * Desc->Deviation));
                    }
                    im_vec.x = im_vec.x * im;
                    im_vec.y = im_vec.y * im;
                    im_vec.z = im_vec.z * im;
                    T = &Body->GetTransform();
                    Body->MyRigidMass->ApplyContactImpulse(*(VuVec *)&T->m[3][0], BodyData->ContactNormal, im_vec, 0.0f, Desc->Restitution);
                }
                if ((Desc->DamageFlags & 0x800000) != 0) {
                    im_vec = dv;
                    NuVecNorm((NUVEC *)&im_vec, (NUVEC *)&im_vec);
                    im_vec.x = im_vec.x * im;
                    im_vec.w = 1.0f;
                    im_vec.y = im_vec.y * im;
                    im_vec.z = im_vec.z * im;
                    T = &Body->GetTransform();
                    Body->MyRigidMass->ApplyImpulseForce(im_vec, *(VuVec *)&T->m[3][0]);
                }
            }
        }
    }
    if ((Desc->DamageFlags & 0x400000) != 0) {
        for (cr = theCreatureManager->m_Creatures.head; cr != NULL; cr = cr->next) {
            if (cr->cdata->PUSHPRIORITY < 300) {
                dist2 = VuVecDistSqr(&Pos, &cr->GetPos(), &dv);
                if (dist2 >= oldR2 && dist2 < R2 && TERRCHAR(cr).OnGround != 0) {
                    if (dist2 < InnerRadius2) {
                        im = Desc->Velocity;
                    } else {
                        l = NuFsqrt(dist2);
                    im = (1.0f - (l - Desc->InnerRadius) / (Desc->OuterRadius - Desc->InnerRadius)) * Desc->Velocity;
                    }
                    im = NuRandFloat() * Desc->Velocity * 0.1f + im;
                    im_vec = TERRCHAR(cr).Upwards;
                    if (Desc->Deviation > 0.0f) {
                        NuVecRotateX((NUVEC *)&im_vec, (NUVEC *)&im_vec, (NUANG)(NuRandFloat() * Desc->Deviation));
                        NuVecRotateY((NUVEC *)&im_vec, (NUVEC *)&im_vec, (NUANG)(NuRandFloat() * Desc->Deviation));
                        NuVecRotateZ((NUVEC *)&im_vec, (NUVEC *)&im_vec, (NUANG)(NuRandFloat() * Desc->Deviation));
                    }
                    im_vec.x = im_vec.x * im;
                    im_vec.y = im_vec.y * im;
                    im_vec.z = im_vec.z * im;
                    TERRCHAR(cr).Velocity.x = im_vec.x + TERRCHAR(cr).Velocity.x;
                    TERRCHAR(cr).Velocity.y = im_vec.y + TERRCHAR(cr).Velocity.y;
                    TERRCHAR(cr).Velocity.z = im_vec.z + TERRCHAR(cr).Velocity.z;
                }
            }
        }
    }
    TheTargetManager->SplashDamage(Pos, Desc->InnerRadius, Desc->OuterRadius, oldR, R, Desc->Damage, DamageFlags, Owner);
    if (SceneMgr != NULL) {
        VuVec campos(global_camera.mtx._30, global_camera.mtx._31, global_camera.mtx._32);

        dist2 = VuVecDistSqr(&Pos, &campos);
        if (dist2 >= oldR2 && dist2 < R2) {
            SceneMgr->AddTremor(Desc->CameraShake, Desc->InnerRadius, Desc->OuterRadius, Pos);
        }
    }
    done = 0;
    if (R >= Desc->OuterRadius) {
        done = 1;
    }
    return done;
}

// FUNCTION: BIONICLE 0x4a08d0
void SceneManager::ProcessShockWaves() {
    RigidBody *bodies[500];
    int n;
    ShockWave *wave;
    ShockWave *next;

    n = Scene->GetAllBodies(500, bodies);
    for (wave = m_ShockWaves.head; wave != NULL; wave = next) {
        next = wave->next;
        if (wave->Process(n, bodies) != 0) {
            if (wave->next != NULL) {
                wave->next->prev = wave->prev;
            } else {
                m_ShockWaves.tail = wave->prev;
            }
            if (wave->prev != NULL) {
                wave->prev->next = wave->next;
            } else {
                m_ShockWaves.head = wave->next;
            }
            wave->next = NULL;
            wave->prev = NULL;
            m_ShockWaves.m_count--;
            NuMemBlkFree(ShockWave::memblk, wave);
        }
    }
}

// FUNCTION: BIONICLE 0x49ff30
void SceneManager::AddTremor(float strength, float inner, float outer, VuVec &Pos) {
    VuVec campos(global_camera.mtx._30, global_camera.mtx._31, global_camera.mtx._32);

    if (VuVecDist(&Pos, &campos) <= outer && strength > Game.CameraShake) {
        Game.CameraShake = strength;
    }
}

// FUNCTION: BIONICLE 0x49ffa0
void SceneManager::ProcessBodies() {
    RigidBody *bodies[500];
    int n;
    int i;
    RigidBodyData *data;

    n = Scene->GetAllBodies(500, bodies);
    for (i = 0; i < n; i++) {
        if (!bodies[i]->Sleeping) {
            data = (RigidBodyData *)bodies[i]->AppData;
            if (data != NULL) {
                data->Flags &= ~2;
            }
        }
    }
}

// TEMPLATE: BIONICLE 0x49ffe0
// DynoMem<DynoScene>::operator delete

/* The Dyno SDK's pool (0x2a800 bytes) and the two bump pointers handed to Memory::Initialise. Its bodies, shapes,
 * colliders and pairs hold pointers, so where pointers are 8 bytes the same scene needs more room; Memory's bump
 * allocator has no end check, and past the end it carved physic_mem itself (docs/64bit.md step 12). */
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ != 4
#define BH_DYNO_POOL_BYTES (DYNO_POOL32_BYTES * 2)
#else
#define BH_DYNO_POOL_BYTES 0x2a800
#endif
/* The exe's pool is at 0x670020, on 16 bytes, and Memory's first carve rounds up to 16; the clang builds' links put
 * the array where they like (i686's and clang-cl's were 12 bytes past 16), so their pool held 4 bytes less and the
 * solver's room for contacts was at times one constraint less than the exe's (docs/64bit.md step 14). */
#ifdef __clang__
#define BH_DYNO_POOL_ALIGN __attribute__((aligned(16)))
#else
#define BH_DYNO_POOL_ALIGN
#endif
/* The PS2's names and linkage (physic_mem_buffer external, the two bump pointers static): MSVC lays a file's
 * uninitialised globals out by a hash of their names, the decorated ones for externals, so these, and SceneManager's
 * statics being protected, give the original's order (the pool's end is m_ShockWaveDescs's address, 0x4a06ae). */
// GLOBAL: BIONICLE 0x670018
static DynoVariPtr physic_memend;
// GLOBAL: BIONICLE 0x670020
BH_DYNO_POOL_ALIGN unsigned char physic_mem_buffer[BH_DYNO_POOL_BYTES];
// GLOBAL: BIONICLE 0x69a824
static DynoVariPtr physic_mem;

/* The game's Dyno scene (SceneMgr->Scene). */
// GLOBAL: BIONICLE 0x69a830
DynoScene *GlobalDynoScene = NULL;

// FUNCTION: BIONICLE 0x49fc40
void SceneManager::SetCollisioGroups() {
    KdTerrain *Terrain;
    RigidBody *BodyList[500];
    int NumBodies;
    int i;

    Terrain = Scene->GetTerrain();
    if (Terrain != NULL) {
        Terrain->SetGroup(1);
    }
    Scene->SetPlatformGroup(2);
    Scene->SetGroupPriority(4, 0);
    NumBodies = Scene->GetAllBodies(500, BodyList);
    for (i = 0; i < NumBodies; i++) {
        BodyList[i]->Geometry->SetGroup(2);
    }
}

// FUNCTION: BIONICLE 0x49fcb0
void SceneManager::AttachRigidBodyData() {
    RigidBody *Body;
    RigidBodyData *BodyData;
    RigidBody *BodyList[500];
    int NumBodies;
    int i;

    NumBodies = Scene->GetAllBodies(500, BodyList);
    for (i = 0; i < NumBodies; i++) {
        Body = BodyList[i];
        BodyData = (RigidBodyData *)((DAT_0064ecd0->intaddr + 0xf) & ~(bh_uintptr_t)0xf);
        DAT_0064ecd0->intaddr = (DAT_0064ecd0->intaddr + 0xf) & ~(bh_uintptr_t)0xf;
        DAT_0064ecd0->intaddr += sizeof(RigidBodyData);
        BodyData->Type = 0;
        BodyData->Owner = NULL;
        BodyData->Damage = 0;
        BodyData->DamageType = 0;
        BodyData->Flags = (BodyData->Flags & 0xfc) | 4;
        Body->SetUserData((DynoUserData *)BodyData);
    }
}

// FUNCTION: BIONICLE 0x4a05e0
SceneManager::SceneManager() {
    Scene = NULL;
    Type = TT_SCENEMANAGER;
    SceneMgr = this;
}

// FUNCTION: BIONICLE 0x4a0680
void SceneManager::Initialise() {
    KdTerrain *terrain;
    VARIPTR *Buffer;
    int size;

    physic_mem.addr = (bh_uintptr_t)physic_mem_buffer;
    physic_memend.addr = physic_mem.addr + sizeof(physic_mem_buffer);
    Memory::Initialise(physic_mem, physic_memend);
    Scene = new DynoScene(MAXBODIES, MAXPAIRS);
    GlobalDynoScene = Scene;
    theRigidHelper.Scene = Scene;
    Scene->SetTimeStep(1.0f / 30.0f);
    Scene->SetSolverAccuracy(4);
    Scene->LoadFromGscene(((leveldata_s *)DAT_006509e8)->Scene);
    edbitsRegisterBaseTerrain(Scene->GetTerrain());
    terrain = Scene->GetTerrain();
    if (terrain != NULL) {
        terrain->SetFilterMask(1);
    }
    PlayerMaterial.Friction = 0.0f;
    SetCollisioGroups();
    AttachRigidBodyData();
    if (PARTTERRAIN != 0) {
        PartTerrInit(Scene, 2);
    }
    terrain = Scene->GetTerrain();
    EdTerrainSetRayTerrain(terrain);
    EdTerrainSetTerrain(terrain);
    Buffer = DAT_0064ecd0;
    size = NuMemBlkSize(sizeof(ShockWave), 8, 0xf);
    Buffer->intaddr = (Buffer->intaddr + 15) & ~15;
    ShockWave::memblk = NuMemBlkCreateEx(sizeof(ShockWave), 8, 0xf, Buffer->voidptr);
    Buffer->intaddr += size;
}
