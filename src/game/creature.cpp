#include "creature.h"

extern "C" {
#include "nustring.h"
#include "nurand.h"
#include "nuportal.h"
#include "nuvec.h"
#include "nutrig.h"
#include "numtx.h"
#include "gamelib/audio.h"
#include "vfx/vfx_sys.h"
}
#include "charsys/charbase.h"
#include "gamesys.h"
#include "cutscn.h"
#include "lev.h"
#include "terrchar.h"
#include "Engine/DynoScene.h"
#include "Entities/RigidBody.h"
#include "Geoms/Geom.h"

/* game/creature.cpp (PC 0x404020-0x40fc50; PS2: Bionicle.ps2/creature.cpp). */

/* The terrain character, at 0x5e0 in the creature. */
#define TERRCHAR(c) (*(TerrainCharacter *)((c)->TerrCharMem))

/* Placeholder globals of other game files. */
extern char *DAT_006509e8;
extern LevelManager *DAT_006517c0;
extern FPSPlayer *DAT_00652cbc;
extern float DAT_0064ebb4; /* Game.LevelTime */
extern int DAT_0064e1c8; /* Game.NumPortalRooms */
extern char *DAT_0064e1cc; /* Game.PortalRoomList */
extern char *DAT_0064e1f8; /* Game.GenFlags */
extern float FRAMETIME;
extern int DAT_0064e684; /* Game.CreaturePhysics */
extern DynoScene *DAT_0069a830; /* the game's Dyno scene (SceneMgr->Dyno) */
struct CREATUREANIMINFO {
    char *name;
    int priority;
};
extern CREATUREANIMINFO DAT_005f9d10[]; /* CreatureData::m_Anims: the default priority per animation id */

extern "C" int AIScriptSetBaseScriptStateByName(void *processor, char *name);
extern "C" void AIScriptProcess(void *aisys, void *apiobj, void *ai, void *processor, float dt);
extern char *DAT_0064dc80;

int charbaseSetAnim(CHARINST *i, int state, int flags);
int TargetMightBeTargetable(TargetInfo *t);

/* The creature statics (PS2: static floats and ints, .data). */

// GLOBAL: BIONICLE 0x5f9a08
float idle_mutter_time = 5.0f;

// GLOBAL: BIONICLE 0x5f9a0c
float opponent_mutter_time = 3.0f;

// GLOBAL: BIONICLE 0x5f9a2c
int cr_portal = 1;

// GLOBAL: BIONICLE 0x5f9a30
float OneOverCreatureConstractionTime = 1.0f;

// GLOBAL: BIONICLE 0x5f9a34
float OneOverCreatureDeconstractionTime = 0.33333334f;

// GLOBAL: BIONICLE 0x5f9a40
float constract_sfx_delay = 0.25f;

// GLOBAL: BIONICLE 0x5f9a48
float KAMDAMTIME = 15.0f;

// GLOBAL: BIONICLE 0x5f9a4c
float KAMTARTIME = 15.0f;

// GLOBAL: BIONICLE 0x5f9a50
float KAMDAMTIME2 = 30.0f;

// GLOBAL: BIONICLE 0x5f9a54
float KAMTARTIME2 = 30.0f;

extern int HitTargetBufferUsed;
extern int ColliderBufferUsed;
extern int DAT_0063fd24; /* creatures on screen this frame (ProcessMove resets it) */

// FUNCTION: BIONICLE 0x405800
int CutSceneManager::Func_405800() {
    if ((Field0ac != NULL && Field0ac->cutscene->cameras != NULL) || Field0a0 != 0 || Field0a4 != NULL) {
        return 1;
    }
    return 0;
}

/* Func_405800 as the inline the PS2 has in UpdateSFX. */
static __forceinline int CinematicInProgress(CutSceneManager *m) {
    if ((m->Field0ac != NULL && m->Field0ac->cutscene->cameras != NULL) || m->Field0a0 != 0 || m->Field0a4 != NULL) {
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x405a20
void CreatureAnimQueue::PushRaw(int type, int set, int id, int flags, float expires, int priority) {
    int i;
    ANIMENTRY temp;

    if (count < 16) {
        for (i = 0; i < count; i++) {
            if (entries[i].type == type && entries[i].id == id) {
                if (priority > entries[i].priority) {
                    entries[i].priority = priority;
                    entries[i].flags = flags;
                    entries[i].expires = DAT_0064ebb4 + expires;
                }
                break;
            }
        }
        if (i == count) {
            entries[count].type = type;
            entries[count].set = set;
            entries[count].id = id;
            entries[count].priority = priority;
            entries[count].flags = flags;
            entries[count].expires = DAT_0064ebb4 + expires;
            count++;
        }
        while (i > 0 && entries[i].priority > entries[i - 1].priority) {
            temp = entries[i - 1];
            entries[i - 1] = entries[i];
            entries[i] = temp;
            i--;
        }
    }
}

// FUNCTION: BIONICLE 0x405ba0
void CreatureAnimQueue::PushAnim(int set, int id, int flags, float expires, int priority) {
    if (priority < 0) {
        if (id >= 0) {
            priority = DAT_005f9d10[id].priority;
        } else {
            priority = 0;
        }
    }
    PushRaw(0, set, id, flags, expires, priority);
}

// FUNCTION: BIONICLE 0x405be0
void CreatureAnimQueue::PushState(int state, int id, int flags, float expires, int priority) {
    if (priority < 0) {
        if (id >= 0) {
            priority = DAT_005f9d10[id].priority;
        } else {
            priority = 0;
        }
    }
    PushRaw(1, 0, state, flags, expires, priority);
}

// FUNCTION: BIONICLE 0x405c20
void CreatureAnimQueue::Remove(int id) {
    int i;

    if (id < count) {
        count--;
        for (i = id; i < count; i++) {
            entries[i] = entries[i + 1];
        }
    }
}

// FUNCTION: BIONICLE 0x405c80
void CreatureAnimQueue::RemoveExpired() {
    int i;
    int removed = 0;

    for (i = 0; i < count; i++) {
        if (entries[i].expires <= DAT_0064ebb4) {
            removed++;
        } else {
            entries[i - removed] = entries[i];
        }
    }
    count -= removed;
}

// FUNCTION: BIONICLE 0x405cf0
int CreatureAnimQueue::Exists(int id) {
    int i;

    for (i = 0; i < count; i++) {
        if (entries[i].id == id) {
            return 1;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x405d20
void CreatureAnimQueue::Process(creaturedata_s *cdata, charinst_s *inst) {
    int state;

    if (count > 0) {
        if (entries[0].type == 0) {
            state = cdata->Anims[entries[0].set][entries[0].id];
        } else {
            state = entries[0].id;
        }
        charbaseSetAnim(inst, state, entries[0].flags);
        if (inst->cur_state.state == state) {
            Remove(0);
        }
    }
    RemoveExpired();
}

// FUNCTION: BIONICLE 0x405d80
void Creature::CreatePhysicsShadow() {
    if (DAT_0064e684 != 0) {
        Body = DynoScene::CreateEllipseY(0.0f, cdata->RADIUS, cdata->SCALE);
        if (Body != NULL) {
            Body->Pinned = 1;
            Body->SetKeyFramed(true);
            Body->Geometry->Castable = 0;
            Body->Geometry->Terrainable = 0;
            DAT_0069a830->AddBody(Body);
        }
    }
}

// FUNCTION: BIONICLE 0x405f20
int Creature::GetParam(char *name, float *param) {
    int found = 0;

    // STRING: BIONICLE 0x5c8650
    if (NuStrICmp(name, "ShortRange") == 0) {
        found = 1;
        *param = cdata->SHORTRANGE;
    // STRING: BIONICLE 0x5c8644
    } else if (NuStrICmp(name, "LongRange") == 0) {
        found = 1;
        *param = cdata->LONGRANGE;
    // STRING: BIONICLE 0x5c8638
    } else if (NuStrICmp(name, "MinRange") == 0) {
        found = 1;
        *param = cdata->MINRANGE;
    // STRING: BIONICLE 0x5c862c
    } else if (NuStrICmp(name, "MaxRange") == 0) {
        found = 1;
        *param = cdata->MAXRANGE;
    // STRING: BIONICLE 0x5c8618
    } else if (NuStrICmp(name, "ShortAttackRange") == 0 ||
               // STRING: BIONICLE 0x5c8608
               NuStrICmp(name, "LongAttackRange") == 0) {
        found = 1;
        *param = cdata->SHORTATTACKRANGE;
    // STRING: BIONICLE 0x5c85f8
    } else if (NuStrICmp(name, "JumpAttackRange") == 0) {
        found = 1;
        *param = cdata->JumpAttackRange;
    // STRING: BIONICLE 0x5c85f0
    } else if (NuStrICmp(name, "Health") == 0) {
        if (MaxHealth != 0) {
            *param = (float)Health / MaxHealth;
        } else {
            *param = 0.0f;
        }
        found = 1;
    // STRING: BIONICLE 0x5c85e4
    } else if (NuStrICmp(name, "HealthVal") == 0) {
        *param = (float)Health;
        found = 1;
    }
    return found;
}

// FUNCTION: BIONICLE 0x40c100
Creature::~Creature() {
    if (CharInst != NULL) {
        charbaseFreeInst(CharInst);
        CharInst = NULL;
    }
    TERRCHAR(this).Destroy();
    if (Body != NULL) {
        DAT_0069a830->RemoveBody(Body);
        delete Body;
        Body = NULL;
    }
    if (HitTargets != NULL) {
        HitTargetBufferUsed = 0;
    }
    ColliderBufferUsed = 0;
    if (ShieldVfxHandle >= 0) {
        VFX_Release(ShieldVfxHandle);
        ShieldVfxHandle = -1;
    }
}

// FUNCTION: BIONICLE 0x4060d0
void Creature::SetAiScriptParams() {
    int i;

    for (i = 0; i < 4; i++) {
        GetParam(*(char **)(ai_aiscript + 0x18 + i * 8), &ai_scriptparams[i]);
    }
}

// FUNCTION: BIONICLE 0x406110
void Creature::UpdateMagnetised() {
    WasMagnetised = Magnetised;
    Magnetised = 0;
}

// FUNCTION: BIONICLE 0x4064f0
void Creature::MagnetiseToPoint(VuMtx *Mtx) {
    Magnetised = 1;
    TERRCHAR(this).OnGround = 1;
    if (m_IsPlayer != 0 && WasMagnetised != 0) {
        int a = NuAtan2D(*(float *)((char *)DAT_00652cbc + 0x14f0), *(float *)((char *)DAT_00652cbc + 0x14f8));
        int b = NuAtan2D(Mtx->m[2][0], Mtx->m[2][2]);
        NuMtxPreRotateY((NUMTX *)&TERRCHAR(this).Mtx, (short)(b - a));
    }
    NuMtxSetIdentity((NUMTX *)&MagnetisedMtx);
    NuVecMtxTransform((NUVEC *)&MagnetisedMtx.m[3][0], (NUVEC *)&TERRCHAR(this).RadiusOffset, (NUMTX *)Mtx);
    if (m_IsPlayer != 0) {
        NuMtxCopy((NUMTX *)((char *)DAT_00652cbc + 0x14d0), (NUMTX *)Mtx);
    }
}

// FUNCTION: BIONICLE 0x406130
void Creature::UpdateSFX() {
    if ((theCutSceneManager == NULL || !CinematicInProgress(theCutSceneManager)) && DAT_0064ebb4 > MutterSFXTime) {
        if (MutterSFXTime > 0.0f) {
            PlaySfxById(cdata->MutterSFXId, (NUVEC *)&TERRCHAR(this).Mtx.m[3][0]);
        }
        if (Opponent != NULL) {
            MutterSFXTime = (NuRandFloat() + 1.0f) * opponent_mutter_time + DAT_0064ebb4;
        } else {
            MutterSFXTime = (NuRandFloat() + 1.0f) * idle_mutter_time + DAT_0064ebb4;
        }
    }
}

// FUNCTION: BIONICLE 0x408200
void Creature::UpdateOnScreen() {
    on_screen = 1;
    if ((ApiFlags & 4) == 0) {
        room_id = NuPortalWhichRoom(*(NUGSCN **)(DAT_006509e8 + 0xc), (NUVEC *)((char *)this + 0x3c));
    }
    if (room_id >= 0) {
        if (cr_portal != 0) {
            if (NuPortalClipTest(*(NUGSCN **)(DAT_006509e8 + 0xc), (NUVEC *)((char *)this + 0x3c), *(float *)((char *)this + 0x38), room_id & 0xffff) == 0) {
                on_screen = 0;
            }
        } else if (room_id < DAT_0064e1c8) {
            on_screen = (int)DAT_0064e1cc[room_id];
        }
    }
    if (on_screen != 0) {
        DAT_0063fd24++;
    }
}

// FUNCTION: BIONICLE 0x4085e0
void Creature::Constract() {
    Constracting = 1;
    if (CharInst->cur_state.loopcnt > 0) {
        ConstractionProgress += OneOverCreatureConstractionTime * FRAMETIME * 2.0f;
    }
    if (HitSFXTime < DAT_0064ebb4) {
        PlaySfxById(cdata->HitSFXId, (NUVEC *)&TERRCHAR(this).Mtx.m[3][0]);
        HitSFXTime = (NuRandFloat() + 1.0f) * constract_sfx_delay + DAT_0064ebb4;
    }
}

// FUNCTION: BIONICLE 0x408670
void Creature::Deconstract() {
    if (CharInst->cur_state.loopcnt > 0) {
        ConstractionProgress -= OneOverCreatureDeconstractionTime * FRAMETIME * 2.0f;
    }
    if (DAT_0064ebb4 > MutterSFXTime) {
        PlaySfxById(cdata->MutterSFXId, (NUVEC *)&TERRCHAR(this).Mtx.m[3][0]);
        MutterSFXTime = (NuRandFloat() + 1.0f) * constract_sfx_delay + DAT_0064ebb4;
    }
}

// FUNCTION: BIONICLE 0x408bc0
void Creature::Kamikazee() {
    if (LastTimeDamaged == 0.0f) {
        LastTimeDamaged = DAT_0064ebb4;
    }
    if (LastTimeTargeted == 0.0f) {
        LastTimeTargeted = DAT_0064ebb4;
    }
    if (!(KAMDAMTIME + LastTimeDamaged >= DAT_0064ebb4) && !(KAMTARTIME + LastTimeTargeted >= DAT_0064ebb4)) {
        if ((DAT_0064ebb4 <= KAMDAMTIME2 + LastTimeDamaged || DAT_0064ebb4 <= KAMTARTIME2 + LastTimeTargeted) && TargetMightBeTargetable((TargetInfo *)Target) != 0) {
            return;
        }
        DestroyImmediately = 1;
    }
}

// FUNCTION: BIONICLE 0x409b10
int Creature::IsFrozen() {
    int frozen = 0;

    if (cdata->GOLDFREEZE != 0) {
        if (DAT_0064e1f8[0x7b] != 0) {
            frozen = *(int *)((char *)DAT_00652cbc + 0x1164);
        } else {
            frozen = *(int *)((char *)DAT_006517c0 + 0x21d4);
        }
    }
    if (DAT_0064e1f8[0x7c] != 0) {
        frozen = 1;
    }
    return frozen;
}

// FUNCTION: BIONICLE 0x40ecc0
void CreatureList::ProcessBegin() {
    Creature *cr;

    for (cr = head; cr != NULL; cr = cr->next) {
        cr->ProcessBegin();
    }
}

/* PS2: Creature::RemoveDependancies, inlined into the list's. */
__forceinline int Creature::RemoveDependancies(int DepType, int Id) {
    if (DepType == 0) {
        if (CharInst != NULL && *(int *)((char *)CharInst + 0x40) == Id) {
            charbaseFreeInst(CharInst);
            CharInst = NULL;
        }
    } else if (DepType == 2) {
        if ((int)LastHitBy == Id) {
            LastHitBy = NULL;
        }
        if ((int)KilledBy == Id) {
            KilledBy = NULL;
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x40ece0
int CreatureList::RemoveDependancies(int DepType, int Id) {
    Creature *cr;
    int ret = 1;

    for (cr = head; cr != NULL; cr = cr->next) {
        ret &= cr->RemoveDependancies(DepType, Id);
    }
    return ret;
}

// FUNCTION: BIONICLE 0x40ede0
void CreatureList::ProcessOnPlayerDeath() {
    Creature *cr;

    for (cr = head; cr != NULL; cr = cr->next) {
        // STRING: BIONICLE 0x5c8738
        if (AIScriptSetBaseScriptStateByName(&cr->ai_base_aiscript, "OnPlayerDeath") != 0) {
            AIScriptProcess(*(void **)(DAT_0064dc80 + 0x10), (char *)cr + 0x28, &cr->ai_base_aiscript, &cr->ai_base_aiscript, FRAMETIME);
        }
    }
}

// FUNCTION: BIONICLE 0x40fc30
void CreatureList::ProcessAi() {
    Creature *cr;

    for (cr = head; cr != NULL; cr = cr->next) {
        cr->ProcessAi();
    }
}

// FUNCTION: BIONICLE 0x40fc50
void CreatureList::ProcessMove() {
    Creature *cr;

    cr = head;
    DAT_0063fd24 = 0;
    for (; cr != NULL; cr = cr->next) {
        cr->ProcessMove();
    }
}
