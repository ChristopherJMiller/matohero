#include "scenemgr.h"
#include "DynoSDK/Engine/DynoScene.h"
#include "gamesys.h"
#include "support.h"

extern "C" {
#include "numemblk.h"
}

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
int SceneManager::MAXSPHERES;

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
    m_ShockWaveDescs = (ShockWaveDesc **)((ParseBufferPtr->intaddr + 3) & 0xfffffffc);
    ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 3) & 0xfffffffc;
    ParseBufferPtr->intaddr += m_MaxShockWaveDescs * 4;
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
    TheBodyPool.Reset();
}

// FUNCTION: BIONICLE 0x4a0000
int SceneManager::RemoveDependancies(int DepType, int Id) {
    ShockWave *wave;

    if (DepType == 1) {
        for (wave = m_ShockWaves.head; wave != NULL; wave = wave->next) {
            if ((int)wave->Owner == Id) {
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
    TheBodyPool.Clear();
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
