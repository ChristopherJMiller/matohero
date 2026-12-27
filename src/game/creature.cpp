/* The attack function pointer type, formed while Creature is incomplete (16 bytes, as in
 * creaturedata.cpp's tables). */
#pragma pointers_to_members(full_generality, multiple_inheritance)
struct Creature;
struct ATTACKINFO;
struct CREATUREATTACKDATA;
typedef void (Creature::*AttackFn)(ATTACKINFO *Info, CREATUREATTACKDATA *Data, int Flags);
typedef void (Creature::*MoveFn)();
typedef int (Creature::*MoveAnimFn)();

#include <stdarg.h>
#include <stdio.h>
#include "creature.h"

extern "C" {
#include "nustring.h"
#include "nurand.h"
#include "folded.h"
#include "nuportal.h"
#include "nufloat.h"
#include "nurndr.h"
#include "nuqfnt.h"
#include "numtl.h"
#include "numem.h"
#include "rtl/rtl.h"
#include "nuvec.h"
#include "nucamera.h"
#include "nutrig.h"
#include "numtx.h"
#include "gamelib/audio.h"
#include "vfx/vfx_sys.h"
#include "debris.h"
}
#include "charsys/charbase.h"
#include "gamesys.h"
#include "creaturemgr.h"
#include "effectsmgr.h"
#include "gameai.h"
#include "pickup.h"
#include "aicreat.h"
#include "scenemgr.h"
#include "scenemgr_raycast.h"
#include "cutscn.h"
#include "lev.h"
#include "terrchar.h"
#include "target.h"
#include "support.h"
#include "WeaponManager.h"
#include "Engine/DynoScene.h"
#include "Entities/RigidBody.h"
#include "Engine/RigidMass.h"
#include "Geoms/Geom.h"
#include "Geoms/KdTerrain.h"
/* The plugin hook points (docs/plugins.md 2.6): empty unless the port build has BH_PLUGINS=ON. */
#include "../plugin/bh_hooks.h"

/* game/creature.cpp (PC 0x404020-0x40fc50; PS2: Bionicle.ps2/creature.cpp). */

/* The terrain character, at 0x5e0 in the creature. */
#define MTXPOS(mx) (*(VuVec *)&(mx).m[3][0])
#define TERRCHAR(c) (*CREATURE_TERRCHAR(c))

/* Placeholder globals of other game files. */
extern char *DAT_006509e8;
extern LevelManager *DAT_006517c0;
extern FPSPlayer *DAT_00652cbc;
extern float FRAMETIME;
extern DynoScene *DAT_0069a830; /* the game's Dyno scene (SceneMgr->Dyno) */

extern "C" int AIScriptSetBaseScriptStateByName(void *processor, char *name);
extern "C" void AIScriptProcess(void *aisys, void *apiobj, void *ai, void *processor, float dt);
extern char *DAT_0064dc80;

extern TargetManager *TheTargetManager;
struct VuVecData;
extern VuVecData v000;
extern "C" void AISysGetCharacterPathPos(void *aisys, void *apiobj, void *ai, int numchecks, int ground);
extern WeaponManager *TheWeaponManager;
extern "C" void AISysProcessCharacter(void *aisys, void *apiobj, void *ai, int ground, float _FRAMETIME, int move_3d, int full_process);
extern int *DAT_0064dc44; /* the front end */
#define DrawDebugSphere3 ((void (*)(VuVec *, float, int, int, int, float))NuEmptyFolded)
#define DrawDebugLine ((void (*)(VuVec *, VuVec *, int, int, int, float))NuEmptyFolded)
struct TERRCOLLIDER;
void AddTerrCollider(TERRCOLLIDER *Collider);

extern CreatureData CData;
extern float DAT_0063fd38;
extern NUPAD *jpad[2];
extern "C" float ai_moveradius; /* gameapi/ai/aisys */
int charbaseSetAnim(CHARINST *i, int state, int flags);
int TargetMightBeTargetable(TargetInfo *t);

/* The creature statics (PS2: static floats and ints, .data). */

// GLOBAL: BIONICLE 0x5f9a00
float CreatureConstractionJitter = 0.25f;

// GLOBAL: BIONICLE 0x5f9a04
float CreatureDeconstractionJitter = 0.1f;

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

// GLOBAL: BIONICLE 0x63fd18
Creature *CurrentBoss;

// GLOBAL: BIONICLE 0x63fd1c
static int HitTargetBufferUsed;
// GLOBAL: BIONICLE 0x63fd20
static int ColliderBufferUsed;
extern int DAT_0063fd24; /* creatures on screen this frame (ProcessMove resets it) */

// FUNCTION: BIONICLE 0x405800
int CutSceneManager::Func_405800() {
    if ((Field0ac != NULL && Field0ac->cutscene->cameras != NULL) || Field0a0 != 0 || Field0a4 != NULL) {
        return 1;
    }
    return 0;
}


/* NuMtxCopy as the original has it inlined in some callers (ProcessBegin) rather than
 * called: a second copy, forced inline. */
static __forceinline void NuMtxCopyInline(NUMTX *dst, NUMTX *src) {
    dst->_00 = src->_00;
    dst->_01 = src->_01;
    dst->_02 = src->_02;
    dst->_03 = src->_03;
    dst->_10 = src->_10;
    dst->_11 = src->_11;
    dst->_12 = src->_12;
    dst->_13 = src->_13;
    dst->_20 = src->_20;
    dst->_21 = src->_21;
    dst->_22 = src->_22;
    dst->_23 = src->_23;
    dst->_30 = src->_30;
    dst->_31 = src->_31;
    dst->_32 = src->_32;
    dst->_33 = src->_33;
}

// FUNCTION: BIONICLE 0x4058d0
VuVec Creature::GetFootPos() {
    VuVec r;
    VuVec v = -TERRCHAR(this).RadiusOffset;

    NuVecMtxTransform((NUVEC *)&r, (NUVEC *)&v, (NUMTX *)&TERRCHAR(this).Mtx);
    VuVec out;
    out = r;
    return out;
}

// FUNCTION: BIONICLE 0x405980
void Creature::GetFootMtx(VuMtx *Mtx) {
    NuMtxCopy((NUMTX *)Mtx, (NUMTX *)&TERRCHAR(this).Mtx);
    ((VuVec *)&Mtx->m[3][0])->VuVec::VuVec(GetFootPos());
    Mtx->m[3][3] = 1.0f;
}

// FUNCTION: BIONICLE 0x4059b0
int Creature::IsInvulnerable() {
    return (Invulnerable != 0 || InvulnerableOneFrame != 0) && cdata->INVULNERABILITY >= 0 ? 1 : 0;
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
                    entries[i].expires = Game.LevelTime + expires;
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
            entries[count].expires = Game.LevelTime + expires;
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
            priority = CreatureData::m_Anims[id].priority;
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
            priority = CreatureData::m_Anims[id].priority;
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
    int removed;

    for (i = 0, removed = 0; i < count; i++) {
        if (entries[i].expires <= Game.LevelTime) {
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
    if (Game.CreaturePhysics != 0) {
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

// GLOBAL: BIONICLE 0x5f99fc
float velscale = 1.0f;

// FUNCTION: BIONICLE 0x405df0
void Creature::MovePhysicsShadow(VuVec &NewPos) {
    if (Body != NULL) {
        VuVec v;
        VuVec *vel = &Body->MyRigidMass->LinearVelocity;

        v = NewPos - *(VuVec *)Body->GetTransform().m[3];
        v = v * 30.0f;
        vel->w = v.w;
        vel->x = velscale * v.x;
        vel->y = v.y * velscale;
        vel->z = v.z * velscale;
        Body->WakeUp();
        *(VuVec *)Body->GetTransform().m[3] = NewPos;
        Body->UpdateTransforms();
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
    } else if (NuStrICmp(name, "ShortAttackRange") == 0) {
        found = 1;
        *param = cdata->SHORTATTACKRANGE;
    // STRING: BIONICLE 0x5c8608
    } else if (NuStrICmp(name, "LongAttackRange") == 0) {
        found = 1;
        *param = cdata->SHORTATTACKRANGE;
    // STRING: BIONICLE 0x5c85f8
    } else if (NuStrICmp(name, "JumpAttackRange") == 0) {
        found = 1;
        *param = cdata->ChargeAttack.Range;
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
        int a = NuAtan2D(DAT_00652cbc->WasMagnetisedMtx.m[2][0], DAT_00652cbc->WasMagnetisedMtx.m[2][2]);
        int b = NuAtan2D(Mtx->m[2][0], Mtx->m[2][2]);
        NuMtxPreRotateY((NUMTX *)&TERRCHAR(this).Mtx, (short)(b - a));
    }
    NuMtxSetIdentity((NUMTX *)&MagnetisedMtx);
    NuVecMtxTransform((NUVEC *)&MagnetisedMtx.m[3][0], (NUVEC *)&TERRCHAR(this).RadiusOffset, (NUMTX *)Mtx);
    if (m_IsPlayer != 0) {
        NuMtxCopy((NUMTX *)&DAT_00652cbc->WasMagnetisedMtx, (NUMTX *)Mtx);
    }
}

// FUNCTION: BIONICLE 0x406130
void Creature::UpdateSFX() {
    if ((theCutSceneManager == NULL || !CinematicInProgress(theCutSceneManager)) && Game.LevelTime > MutterSFXTime) {
        if (MutterSFXTime > 0.0f) {
            PlaySfxById(cdata->MutterSFX.Id, (NUVEC *)&TERRCHAR(this).Mtx.m[3][0]);
        }
        if (Opponent != NULL) {
            MutterSFXTime = (NuRandFloat() + 1.0f) * opponent_mutter_time + Game.LevelTime;
        } else {
            MutterSFXTime = (NuRandFloat() + 1.0f) * idle_mutter_time + Game.LevelTime;
        }
    }
}

// FUNCTION: BIONICLE 0x408200
void Creature::UpdateOnScreen() {
    on_screen = 1;
    if ((ApiFlags & 4) == 0) {
        room_id = NuPortalWhichRoom(((leveldata_s *)DAT_006509e8)->Scene, &ApiPos);
    }
    if (room_id >= 0) {
        if (cr_portal != 0) {
            if (NuPortalClipTest(((leveldata_s *)DAT_006509e8)->Scene, &ApiPos, ApiRadius, room_id & 0xffff) == 0) {
                on_screen = 0;
            }
        } else if (room_id < Game.NumPortalRooms) {
            on_screen = (int)Game.PortalRoomList[0][room_id];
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
    if (HitSFXTime < Game.LevelTime) {
        PlaySfxById(cdata->HitSFX.Id, (NUVEC *)&TERRCHAR(this).Mtx.m[3][0]);
        HitSFXTime = (NuRandFloat() + 1.0f) * constract_sfx_delay + Game.LevelTime;
    }
}

// FUNCTION: BIONICLE 0x408670
void Creature::Deconstract() {
    if (CharInst->cur_state.loopcnt > 0) {
        ConstractionProgress -= OneOverCreatureDeconstractionTime * FRAMETIME * 2.0f;
    }
    if (Game.LevelTime > MutterSFXTime) {
        PlaySfxById(cdata->MutterSFX.Id, (NUVEC *)&TERRCHAR(this).Mtx.m[3][0]);
        MutterSFXTime = (NuRandFloat() + 1.0f) * constract_sfx_delay + Game.LevelTime;
    }
}

// FUNCTION: BIONICLE 0x408bc0
void Creature::Kamikazee() {
    if (LastTimeDamaged == 0.0f) {
        LastTimeDamaged = Game.LevelTime;
    }
    if (LastTimeTargeted == 0.0f) {
        LastTimeTargeted = Game.LevelTime;
    }
    if (!(KAMDAMTIME + LastTimeDamaged >= Game.LevelTime) && !(KAMTARTIME + LastTimeTargeted >= Game.LevelTime)) {
        if ((Game.LevelTime <= KAMDAMTIME2 + LastTimeDamaged || Game.LevelTime <= KAMTARTIME2 + LastTimeTargeted) && TargetMightBeTargetable(CREATURE_TARGET(this)) != 0) {
            return;
        }
        DestroyImmediately = 1;
    }
}

// FUNCTION: BIONICLE 0x409000
void Creature::UpdateColliders() {
    int i;

    for (i = 0; i < cdata->NumColliderData; i++) {
        if (Colliders[i].Active != 0) {
            COLLIDER *c = &Colliders[i];
            if (c->Enabled != 0) {
                NuVecMtxTransform((NUVEC *)c->Pos, (NUVEC *)c->Pos, (NUMTX *)&RenderMtx);
                AddTerrCollider((TERRCOLLIDER *)c);
                c->Active = 0;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x409b60
void Creature::ProcessHealthGraphic() {
    float HealthValue = (float)Health / (float)MaxHealth;

    if (Boss == 0 && cdata->IsBoss == 0) {
        if (m_IsPlayer == 0 && ShowHealthTimer != 0.0f) {
            TheTargetManager->RegisterTargetDamage(CREATURE_TARGET(this), HealthValue, HealthValue, 0);
        }
        if (ShowHealthTimer <= 0.0f) {
            ShowHealthTimer = 0.0f;
        } else {
            ShowHealthTimer -= FRAMETIME;
        }
    }
}

// FUNCTION: BIONICLE 0x40ab40
void Creature::DefaultMoveMagnetism() {
    TERRCHAR(this).Velocity = *(VuVec *)&v000;
    NuMtxCopy((NUMTX *)&TERRCHAR(this).Mtx, (NUMTX *)&MagnetisedMtx);
    if (TERRCHAR(this).Body != NULL) {
        TERRCHAR(this).Body->SetTransform(TERRCHAR(this).Mtx);
        TERRCHAR(this).InputVelocity = *(VuVec *)(*(char **)((char *)TERRCHAR(this).Body + 0x10) + 0x20);
    }
}

// FUNCTION: BIONICLE 0x40ad10
void Creature::UpdateApiObject() {
    VuVec FootPos = GetFootPos();

    ApiPos = *(NUVEC *)&FootPos;
    ApiMin = AABBMin;
    ApiMax = AABBMax;
    ApiAngY = Facing;
    ApiAngZ = 0;
    AiLocatorPos = *(NUVEC *)&FootPos;
}

// FUNCTION: BIONICLE 0x4065b0
int Creature::GetMoveDirection2D(VuVec &VelIn, float speed) {
    int retMoveDir = 0;
    VuVec vDir = VelIn;
    float dp;
    float fDot;

    if (speed != 0.0f) {
        float inv = 1.0f / speed;

        vDir.x = vDir.x * inv;
        vDir.y = inv * vDir.y;
        vDir.z = inv * vDir.z;
    }
    if (speed >= 0.05f || CPad.speed >= 0.05f) {
        vDir.y = 0.0f;
        NuVecNorm((NUVEC *)&vDir, (NUVEC *)&vDir);
        fDot = vDir.z * TERRCHAR(this).Mtx.m[2][2] + vDir.y * TERRCHAR(this).Mtx.m[2][1] + vDir.x * TERRCHAR(this).Mtx.m[2][0];
        if (CPad.strafe != 0) {
            if (fDot < -0.70710677f) {
                retMoveDir = 1;
            } else if (fDot > 0.70710677f) {
                retMoveDir = 2;
            } else {
                dp = vDir.z * TERRCHAR(this).Mtx.m[0][2] + vDir.y * TERRCHAR(this).Mtx.m[0][1] + vDir.x * TERRCHAR(this).Mtx.m[0][0];
                if (dp > 0.0f) {
                    retMoveDir = 3;
                } else {
                    retMoveDir = 4;
                }
            }
        } else {
            if (fDot < 0.0f) {
                retMoveDir = 1;
            } else {
                retMoveDir = 2;
            }
        }
    }
    return retMoveDir;
}

// FUNCTION: BIONICLE 0x406b10
void Creature::UpdateShield() {
    VuMtx ShieldMtx;
    int ShieldOn;
    VuVec to_opponent;

    if ((Invulnerable == 0 && InvulnerableOneFrame == 0) || cdata->INVULNERABILITY < 0 || ForceShieldInvisible != 0) {
        ShieldOn = 0;
    } else {
        ShieldOn = 1;
    }
    if ((theCutSceneManager == NULL || (theCutSceneManager->Field0a0 == 0 && theCutSceneManager->Field0a4 == NULL)) && ShieldOn != 0) {
        if (ShieldVfxHandle == -1 && cdata->ShieldVFX.Id >= 0) {
            ShieldVfxHandle = VFX_Trigger(cdata->ShieldVFX.Id, (NUMTX *)&ShieldMtx);
        }
        if (ShieldVfxHandle >= 0) {
            if (Opponent != NULL) {
                float *om = (float *)CREATURE_TARGET(Opponent)->Mtx;
                to_opponent = *(VuVec *)(om + 12);
                to_opponent.x = to_opponent.x - MTXPOS(TargetMtx).x;
                to_opponent.z = to_opponent.z - MTXPOS(TargetMtx).z;
                to_opponent.y = 0.0f;
                NuVecNorm((NUVEC *)&to_opponent, (NUVEC *)&to_opponent);
                to_opponent.w = 1.0f;
                GetShieldMtx(ShieldMtx, &to_opponent);
            } else {
                GetShieldMtx(ShieldMtx, NULL);
            }
            VFX_UpdateMtx(ShieldVfxHandle, (NUMTX *)&ShieldMtx);
            if (VFX_IsPlaying(ShieldVfxHandle) == 0) {
                VFX_Release(ShieldVfxHandle);
                ShieldVfxHandle = VFX_Trigger(cdata->ShieldVFX.Id, (NUMTX *)&ShieldMtx);
            }
        }
    } else if (ShieldVfxHandle >= 0) {
        VFX_Release(ShieldVfxHandle);
        ShieldVfxHandle = -1;
    }
}

// FUNCTION: BIONICLE 0x40f940
void Creature::ProcessAi() {
    if (CharInst != NULL || cdata->CharDef == NULL) {
        if ((ApiFlags & 0x1000) != 0) {
            TERRCHAR(this).Activate();
        } else {
            TERRCHAR(this).Deactivate();
        }
        if (ContextMove == 1) {
            TERRCHAR(this).EdgeCollision = 0;
            TERRCHAR(this).EdgeCollisionTime = 0.5f;
        } else if (TERRCHAR(this).EdgeCollisionTime > 0.0f) {
            if (ProcessTimer(TERRCHAR(this).EdgeCollisionTime) != 0) {
                TERRCHAR(this).EdgeCollision = cdata->EDGECOLLISION;
            }
        }
        if ((ApiFlags & 0x1000) != 0 && ApiDead == 0) {
            if (IsFrozen() == 0) {
                AISysProcessCharacter(((GameAI *)DAT_0064dc80)->aisys, CREATURE_APIOBJ(this), CREATURE_AI(this), 1, FRAMETIME, 1, 1);
                UpdateHiddenNode();
                ChooseOpponent();
                if (((AIPATHINFO_s *)ai_pathinfo)->onpath == 0) {
                    OffPathTime = FRAMETIME + OffPathTime;
                } else {
                    OffPathTime = 0.0f;
                }
                TimeSinceLastOnHit = FRAMETIME + TimeSinceLastOnHit;
                if (DAT_00652cbc->CurrentTargetId == (bh_intptr_t)CREATURE_TARGET(this)) {
                    TimeLastTargeted = Game.LevelTime;
                    if (DAT_00652cbc->Attack != 0) {
                        TimeLastShotAt = Game.LevelTime;
                    }
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x40faa0
void Creature::ProcessMove() {
    if ((CharInst == NULL && cdata->CharDef != NULL) || (ApiFlags & 0x1000) == 0) {
        return;
    }
    if (IsFrozen() == 0 || ApiDead != 0) {
        UpdateAiPad();
        UpdateJump();
        UpdateAttack();
        UpdateAnimState();
        UpdateAiJump();
        UpdateTerrChar();
        UpdateWeapon();
        UpdateShield();
        UpdateHitTargets();
        UpdateOnScreen();
        UpdateGlass();
        UpdateConstraction();
        if (ApiDead != 0) {
            goto end;
        }
    }
    if (Targetable != 0 && (GlassAlpha < 0.5f || DAT_0064dc44 != NULL)) {
        CREATURE_TARGET(this)->Lockable = 1;
        CREATURE_TARGET(this)->Targetable = 1;
    } else {
        CREATURE_TARGET(this)->Lockable = 0;
        CREATURE_TARGET(this)->Targetable = 0;
    }
    {
        int inv;

        if ((Invulnerable != 0 || InvulnerableOneFrame != 0) && cdata->INVULNERABILITY >= 0) {
            inv = 1;
        } else {
            inv = 0;
        }
        CREATURE_TARGET(this)->ForceWeaponReflect = inv;
    }
    if (TheTargetManager != NULL && HitTargets == NULL) {
        TheTargetManager->RegisterTarget(CREATURE_TARGET(this));
    }
    if (theRadar != NULL && NoRadarBlip == 0) {
        theRadar->AddBlip(this);
    }
end:
    UpdateTargVel();
    WasMagnetised = Magnetised;
    Magnetised = 0;
    UpdateSFX();
    TERRCHAR(this).ProcessEnd();
}

// FUNCTION: BIONICLE 0x40c030
void Creature::EvalAnimRootCallback(NUMTX *mtx, void *data, NUVEC *trans1, NUVEC *trans2, NUVEC *loc_off, float blend) {
    ((Creature *)data)->EvalAnimRoot(mtx, trans1, trans2, loc_off, blend);
}

/* CreatureAnimQueue::PushAnim and PushState as the original expands them in this file's
 * callers (it also keeps the out-of-line copies above, which gameaiscript.cpp calls). */
static __forceinline void PushAnimInl(CreatureAnimQueue *q, int set, int id, int flags, float expires, int priority) {
    if (priority < 0) {
        if (id >= 0) {
            priority = CreatureData::m_Anims[id].priority;
        } else {
            priority = 0;
        }
    }
    q->PushRaw(0, set, id, flags, expires, priority);
}

static __forceinline void PushStateInl(CreatureAnimQueue *q, int state, int id, int flags, float expires, int priority) {
    if (priority < 0) {
        if (id >= 0) {
            priority = CreatureData::m_Anims[id].priority;
        } else {
            priority = 0;
        }
    }
    q->PushRaw(1, 0, state, flags, expires, priority);
}

// FUNCTION: BIONICLE 0x40c080
CHARINST *Creature::SetCharInst() {
    if (cdata->CharDef != NULL) {
        CharInst = charbaseAllocInstByCharDef((CHARDEF *)cdata->CharDef);
        if (CharInst != NULL) {
            CharInst->rootfn = (nuhgobjevalanimblendrootfn *)EvalAnimRootCallback;
            CharInst->rootdata = this;
            CharInst->poi_channel_data = this;
            CharInst->sem_data = this;
            PushAnimInl(&AnimQueue, AnimSet, 1, 0, 0.5f, -1);
        }
    }
    return CharInst;
}

// FUNCTION: BIONICLE 0x40c640
void Creature::ProcessBegin() {
    int i;
    float amount;

    if (CharInst == NULL && cdata->CharDef != NULL && SetCharInst() == NULL) {
        return;
    }
    for (i = 0; i < cdata->NumSubTargets; i++) {
        HitTargets[i].Active = 0;
    }
    TERRCHAR(this).ProcessBegin();
    UpdateApiObject();
    CPad.movedir.Set(0.0f, 0.0f, 0.0f);
    CPad.speed = 0.0f;
    CPad.attacks = 0;
    RequiresReflection = 0;
    MadeANoise = 0;
    VuMtx *rm = &RenderMtx;
    NuMtxCopyInline((NUMTX *)rm, (NUMTX *)&TERRCHAR(this).Mtx);
    ((VuVec *)&rm->m[3][0])->VuVec::VuVec(GetFootPos());
    rm->m[3][3] = 1.0f;
    *(VuVec *)&RenderMtx.m[0][0] *= cdata->SCALE;
    *(VuVec *)&RenderMtx.m[1][0] *= cdata->SCALE;
    *(VuVec *)&RenderMtx.m[2][0] *= cdata->SCALE;
    RenderMtx.m[0][3] = 0.0f;
    RenderMtx.m[1][3] = 0.0f;
    RenderMtx.m[2][3] = 0.0f;
    *(VuVec *)&AABBMin = *(VuVec *)&TERRCHAR(this).Mtx.m[3][0];
    AABBMin.x = AABBMin.x - TERRCHAR(this).RadiusVec.x;
    AABBMin.y = AABBMin.y - TERRCHAR(this).RadiusVec.y;
    AABBMin.z = AABBMin.z - TERRCHAR(this).RadiusVec.z;
    *(VuVec *)&AABBMax = *(VuVec *)&TERRCHAR(this).Mtx.m[3][0];
    AABBMax.x = AABBMax.x + TERRCHAR(this).RadiusVec.x;
    AABBMax.y = TERRCHAR(this).RadiusVec.y + AABBMax.y;
    AABBMax.z = TERRCHAR(this).RadiusVec.z + AABBMax.z;
    if (ConstractionProgress != 0.0f) {
        amount = 0.0f;
        if (ConstractionProgress > 0.0f) {
            amount = CreatureConstractionJitter * ConstractionProgress;
        } else if (ConstractionProgress < 0.0f) {
            amount = CreatureDeconstractionJitter * ConstractionProgress;
        }
        JitterVec.x = NuRandFloatRange(-amount, amount);
        JitterVec.y = NuRandFloatRange(-amount, amount);
        JitterVec.z = NuRandFloatRange(-amount, amount);
        JitterVec.w = 0.0f;
        /* A pointer for the position (no lea in the original): it loads the destination's x first,
         * 0x40c985 fld [esi+0x4a0]; fadd [esi+0x4b0]. */
        VuVec *rp = (VuVec *)&RenderMtx.m[3][0];
        *rp += JitterVec;
    }
    if (DAT_006517c0->GetReflectionMtx(*(VuVec *)&TERRCHAR(this).Mtx.m[3][0], RenderMtx, ReflectionMtx) != 0) {
        RequiresReflection = 1;
    }
    if (RequiresHeight != 0) {
        TERRCHAR(this).RequiresHeight = 1;
    } else {
        TERRCHAR(this).RequiresHeight = 0;
    }
    if (Invulnerable != 0 && InvulnerableTime < Game.LevelTime && InvulnerableTime > 0.0f) {
        Invulnerable = 0;
        InvulnerableTime = 0.0f;
    }
    if (Boss != 0) {
        if ((Invulnerable != 0 || InvulnerableOneFrame != 0) && cdata->INVULNERABILITY >= 0 && cdata->BossContactDamage != NULL) {
            ContactDamage = cdata->BossContactDamage;
            UpdateColliders();
            ProcessHealthGraphic();
            return;
        }
        ContactDamage = NULL;
    }
    UpdateColliders();
    ProcessHealthGraphic();
}

/* The default priority of an animation id (PS2: CreatureData::m_Anims[id].priority; an
 * inline there, with the range check). */
static __forceinline int AnimPriority(int id) {
    if (id >= 0) {
        return CreatureData::m_Anims[id].priority;
    }
    return 0;
}

// GLOBAL: BIONICLE 0x648610
VuVecData BadJumpPos;

// FUNCTION: BIONICLE 0x406db0
void Creature::UpdateAiJump() {
    NUVEC Dest;
    VuVec Dest2;
    VuVec Rel;
    VuVec Nrm;
    float Ratio;
    float Sxz;
    float Jxz;
    float Sy;
    int Flags;
    int mask;

    Flags = *(int *)((char *)&CPad + 0x28);
    int i;
    if (CPad.aijump != 0 || (Flags & 0x30) != 0) {
        if (ContextMove == 0) {
            ContextMove = 1;
            ContextStage = 0;
            if (CPad.aijump != 0) {
                JumpRatio = 0;
            }
            if ((Flags & 0x10) != 0) {
                JumpRatio = 2;
            }
            if ((Flags & 0x20) != 0) {
                JumpRatio = 1;
            }
            JumpData = cdata->Jumps[0];
            mask = 3;
            if (ai_x218 != NULL || JumpToPos != NULL) {
                if (JumpToPos != NULL) {
                    Sy = JumpToPos->y;
                } else {
                    Dest = *(NUVEC *)(ai_x218 + 4);
                    Sy = Dest.y;
                }
                if (Sy > GetPos().y) {
                    mask = 1;
                } else {
                    mask = 2;
                }
            }
            for (i = 0; i < cdata->NumJumps; i++) {
                if (!(cdata->Jumps[i]->Set == AnimSet && (mask & cdata->Jumps[i]->Flags) != 0)) {
                    continue;
                }
                JumpData = cdata->Jumps[i];
                break;
            }
        }
        *(int *)((char *)&CPad + 0x28) = Flags & ~0x38;
    }
    if (ContextMove != 1) {
        return;
    }
    if (ContextStage == 0) {
        AnimQueue.PushRaw(1, 0, JumpData->Anim[0], 0, 1.0f, 3);
        if (((1 << CData.AF_JUMP) & CharInst->anim_flags) == 0) {
            return;
        }
        ContextStage = 1;
        if (ai_x218 == NULL && JumpToPos == NULL) {
            *(VuVec *)&BadJumpPos = GetPos();
            return;
        }
        /* The PS2 builds Dest from JumpToPos' x, y, z (UpdateAiJump 0x406954: lwc1 x3, w = 1.0f) and copies
         * the 12 bytes at ai_x218 + 4 in the other arm (ldl/ldr/lw at 0x406990); PC 0x406faa-0x406fd3. */
        if (JumpToPos != NULL) {
            Dest2 = VuVec(JumpToPos->x, JumpToPos->y, JumpToPos->z);
        } else {
            *(NUVEC *)&Dest2 = *(NUVEC *)(ai_x218 + 4);
        }
        /* The original rounds Dest2.z - Pos.z into Rel.z before adding the radius offset (0x406ff4, reloaded at
         * 0x40700c); x and y stay on the x87 stack. */
        Rel.x = Dest2.x - GetPos().x;
        Rel.y = Dest2.y - GetPos().y;
        Rel.z = Dest2.z - GetPos().z;
        Rel += TERRCHAR(this).RadiusOffset;
        Sxz = NuFsqrt(Rel.x * Rel.x + Rel.z * Rel.z);
        if (Sxz == 0.0f) {
            Sxz = 0.0001f;
        }
        Nrm = Rel;
        NuVecNorm((NUVEC *)&Nrm, (NUVEC *)&Nrm);
        VuVec JumpDir;
        {
            VuVec Up = VuVec(0.0f, 1.0f, 0.0f);
            JumpDir = Nrm + Up;
        }
        NuVecNorm((NUVEC *)&JumpDir, (NUVEC *)&JumpDir);
        JumpDir.w = 1.0f;
        if (JumpRatio == 2) {
            JumpDir.y += 1.0f;
            NuVecNorm((NUVEC *)&JumpDir, (NUVEC *)&JumpDir);
            JumpDir.w = 1.0f;
        } else if (JumpRatio == 1) {
            JumpDir += Nrm;
            NuVecNorm((NUVEC *)&JumpDir, (NUVEC *)&JumpDir);
            JumpDir.w = 1.0f;
        }
        Jxz = NuFsqrt(JumpDir.x * JumpDir.x + JumpDir.z * JumpDir.z);
        if (Jxz == 0.0f) {
            Jxz = 0.001f;
        }
        Ratio = JumpDir.y / Jxz;
        Sy = Rel.y - Sxz * Ratio;
        Sy = NuFsqrt(Sxz * AIGravityAccel * Sxz / (Sy + Sy));
        TERRCHAR(this).Velocity.x = Rel.x * (Sy / Sxz);
        TERRCHAR(this).Velocity.y = 0.0f * (Sy / Sxz);
        TERRCHAR(this).Velocity.z = (Sy / Sxz) * Rel.z;
        VuVecScaleAccum(&TERRCHAR(this).Velocity, (VuVec *)&v010, Sy * Ratio);
        JumpFlag = 1;
        JumpTime = Game.LevelTime + 0.5f;
        return;
    }
    if (ContextStage == 1) {
        /* One PushRaw per arm, as the PS2 has (0x406c18, 0x406c44); the PC pushes 3, 1.0f, 0 before the test (0x407249). */
        if (TERRCHAR(this).OnGround != 0) {
            ContextMove = 0;
            ContextStage = 0;
            JumpToPos = NULL;
            AnimQueue.PushRaw(1, 0, JumpData->Anim[2], 0, 1.0f, 3);
        } else {
            AnimQueue.PushRaw(1, 0, JumpData->Anim[1], 0, 1.0f, 3);
        }
    }
}

// FUNCTION: BIONICLE 0x406cb0
void Creature::UpdateJump() {
    VuVec pos;
    int MoveDirection;
    int anim;

    if (CPad.jump != 0) {
        pos.x = ai_movep.x;
        pos.y = ai_movep.y;
        pos.z = ai_movep.z;
        pos.w = 1.0f;
        DrawDebugSphere3(&pos, 3.0f, NuRandInt(), 0, 2, 2500.0f);
        MoveDirection = GetMoveDirection2D(CPad.movedir, CPad.speed);
        switch (MoveDirection) {
        case 1:
            anim = 0x10;
            break;
        case 2:
            anim = 0x11;
            break;
        case 3:
            anim = 0x12;
            break;
        case 4:
            anim = 0x13;
            break;
        default:
            CPad.jump = 0;
            return;
        }
        if (cdata->Anims[AnimSet][anim] != -1) {
            AnimQueue.PushRaw(0, AnimSet, anim, 2, 0.5f, AnimPriority(anim));
        }
        CPad.jump = 0;
    }
}

// FUNCTION: BIONICLE 0x406720
void Creature::UpdateAttack() {
    int i;

    if (CPad.defend) {
        PushAnimInl(&AnimQueue, AnimSet, 8, 2, 0.5f, -1);
    }
    CPad.defend = 0;
    if (TheWeaponManager != NULL && CPad.attacks != 0) {
        for (i = 0; i < 8; i++) {
            if ((CPad.attacks & (1 << i)) != 0 && cdata->Attacks[i].Fn[0] != 0) {
                if (cdata->Attacks[i].AnimSet >= 0) {
                    AnimSetAuto = AnimSet;
                    AnimSet = cdata->Attacks[i].AnimSet;
                } else if (cdata->Attacks[i].Anim >= 0) {
                    PushStateInl(&AnimQueue, cdata->Attacks[i].Anim, 11, 0, 10.0f, -1);
                } else {
                    AttackInfo[i].Attack = 1;
                    AttackInfo[i].Initialise = 1;
                }
            }
        }
    }
    CPad.attacks = 0;
}

static __forceinline void AddVec3(VuVec &a, const VuVec &b) {
    a.x = a.x + b.x;
    a.y = a.y + b.y;
    a.z = a.z + b.z;
}

// GLOBAL: BIONICLE 0x5f9a20
float PredictionDelay = 1.0f;

// GLOBAL: BIONICLE 0x5f9a24
float PredictionAmount = 1.0f;

// GLOBAL: BIONICLE 0x5f9a28
float FFSCALE = 1.0f;

/* VuVec::Magnitude expanded in place (SSE inline assembly on PC; see creaturemgr.cpp). */
#ifdef __clang__
#define VU_MAGNITUDE(vec, result) { (result) = bh_vu_magnitude(&(vec)); } /* the asm below in C (VuVec.h) */
#else
#define VU_MAGNITUDE(vec, result) \
    { \
        VuVec *vp_ = &(vec); \
        __asm mov eax, vp_ \
        __asm movaps xmm0, [eax] \
        __asm mulps xmm0, xmm0 \
        __asm movaps xmm1, xmm0 \
        __asm shufps xmm1, xmm1, 0x55 \
        __asm addss xmm0, xmm1 \
        __asm movhlps xmm1, xmm0 \
        __asm addss xmm0, xmm1 \
        __asm sqrtss xmm0, xmm0 \
        __asm movss result, xmm0 \
    }
#endif

// FUNCTION: BIONICLE 0x4074b0
void Creature::GetPredictedTargetPos(VuVec &FirePos, int BulletType, VuVec &TargetPos, int PredictedPos) {
    VuVec TargetVel;
    BULLETDEF *BulletDef;
    float dt;
    float fMag;

    if (Opponent != NULL) {
        if (Opponent->m_IsPlayer != 0 && PredictedPos != 0) {
            FPSPlayer *player = (FPSPlayer *)((char *)Opponent - 0x10);
            player->GetPredictedPosition(TargetPos, PredictionDelay, PredictionAmount);
            TargetVel = player->TerrChar()->Velocity;
        } else {
            TargetPos = Opponent->GetPos();
            TargetVel = Opponent->TargVel;
        }
        BulletDef = TheWeaponManager->GetBulletDef(BulletType);
        if (BulletDef != NULL && BulletDef->Speed > 0.0f) {
            VuVec dv = TargetPos - FirePos;
            VU_MAGNITUDE(dv, fMag);
            dt = fMag / BulletDef->Speed;
            AddVec3(TargetPos, TargetVel * dt);
        }
    }
}

// FUNCTION: BIONICLE 0x407610
void Creature::AdjustTargetPos(VuVec &TargetPos) {
    VuVec LocalPos;
    float f;
    float z;

    NuVecInvMtxTransform((NUVEC *)&LocalPos, (NUVEC *)&TargetPos, (NUMTX *)&TERRCHAR(this).Mtx);
    z = LocalPos.z;
    *(int *)&f = *(int *)&z & 0x7fffffff;
    f = FFSCALE * f;
    if (LocalPos.x > 0.0f) {
        if (LocalPos.x > f) {
            LocalPos.x = f;
            NuVecMtxTransform((NUVEC *)&TargetPos, (NUVEC *)&LocalPos, (NUMTX *)&TERRCHAR(this).Mtx);
        }
    } else if (LocalPos.x < -f) {
        LocalPos.x = -f;
        NuVecMtxTransform((NUVEC *)&TargetPos, (NUVEC *)&LocalPos, (NUMTX *)&TERRCHAR(this).Mtx);
    }
}

// FUNCTION: BIONICLE 0x4076c0
void Creature::AdjustTrajectory(VuVec &Dir, int BulletType) {
    BULLETDEF *BulletDef = TheWeaponManager->GetBulletDef(BulletType);
    float Time;

    if (BulletDef->Gravity != 0.0f && BulletDef->Speed > 0.0f) {
        Time = NuFsqrt(Dir.z * Dir.z + Dir.x * Dir.x) / BulletDef->Speed;
        Dir.y = (Dir.y / (FRAMETIME + Time) - Time * BulletDef->Gravity * 0.5f) * Time;
    }
}

// FUNCTION: BIONICLE 0x407750
void Creature::LimitTrajectory(VuVec &Dir, int Limit) {
    VuVec Local;
    int ang;

    NuVecInvMtxRotate((NUVEC *)&Local, (NUVEC *)&Dir, (NUMTX *)&TERRCHAR(this).Mtx);
    ang = NuAtan2D(-Local.x, -Local.z);
    if (ang > Limit) {
        Dir = -*(VuVec *)TERRCHAR(this).Mtx.m[2];
    } else if (ang < -Limit) {
        Dir = -*(VuVec *)TERRCHAR(this).Mtx.m[2];
    }
}

static __forceinline VuVec XformByMtx(NUVEC *p, NUMTX *m) {
    VuVec v;

    NuVecMtxTransform((NUVEC *)&v, p, m);
    return v;
}

// FUNCTION: BIONICLE 0x407840
void Creature::DefaultAttack(ATTACKINFO *Info, CREATUREATTACKDATA *Data, int Flags) {
    VuVec FirePos;
    VuVec TargetPos;
    VuVec Dir;

    if (Info->Initialise != 0) {
        Info->StartTime = Game.LevelTime;
    }
    if (Info->FireTime < Game.LevelTime) {
        FirePos = XformByMtx((NUVEC *)&Info->FirePos, (NUMTX *)&RenderMtx);
        GetPredictedTargetPos(FirePos, Data->BulletType, TargetPos, 1);
        if (Vezon == 0) {
            AdjustTargetPos(TargetPos);
        }
        if (Opponent != NULL) {
            Dir = TargetPos - FirePos;
            if (Dir.x * Dir.x + Dir.y * Dir.y + Dir.z * Dir.z > 1.4210855e-14f) {
                VuVec Up;
                VuVec Left;
                float r;
                float r2;

                Up.Set(0.0f, 1.0f, 0.0f);
                NuVecCross((NUVEC *)&Left, (NUVEC *)&Up, (NUVEC *)&Dir);
                NuVecCross((NUVEC *)&Up, (NUVEC *)&Dir, (NUVEC *)&Left);
                NuVecNorm((NUVEC *)&Left, (NUVEC *)&Left);
                Left.w = 1.0f;
                NuVecNorm((NUVEC *)&Up, (NUVEC *)&Up);
                Up.w = 1.0f;
                r = (NuRandFloat() - 0.5f) * Data->Accuracy;
                r = r + r;
                Left.x = Left.x * r;
                Left.y = Left.y * r;
                Left.z = Left.z * r;
                r2 = (NuRandFloat() - 0.5f) * Data->Accuracy;
                r2 = r2 + r2;
                Up.x = Up.x * r2;
                Up.y = Up.y * r2;
                Up.z = Up.z * r2;
                TargetPos.x = TargetPos.x + Left.x;
                TargetPos.y = TargetPos.y + Left.y;
                TargetPos.z = TargetPos.z + Left.z;
                TargetPos.x = TargetPos.x + Up.x;
                TargetPos.y = TargetPos.y + Up.y;
                TargetPos.z = TargetPos.z + Up.z;
            }
        }
        Dir = TargetPos - FirePos;
        AdjustTrajectory(Dir, Data->BulletType);
        NuVecNorm((NUVEC *)&Dir, (NUVEC *)&Dir);
        Dir.w = 1.0f;
        if (Vezon == 0) {
            LimitTrajectory(Dir, 0x2000);
            NuVecNorm((NUVEC *)&Dir, (NUVEC *)&Dir);
            Dir.w = 1.0f;
        }
        if (DAT_00652cbc != NULL && DAT_00652cbc->InFrontEnd == 0) {
            TheWeaponManager->FireBullet(Data->BulletType, FirePos, Dir, CREATURE_TARGET(this), NULL, 0.0f, 0.0f, Flags);
        }
        FireCount++;
        Info->FireTime = Game.LevelTime + Data->Reload;
    }
}

// FUNCTION: BIONICLE 0x407bd0
void Creature::SweepAttack(ATTACKINFO *Info, CREATUREATTACKDATA *Data, int Flags) {
    VuVec FirePos;
    VuVec TargetPos;
    VuVec Dir;
    int behind;

    FirePos = XformByMtx((NUVEC *)&Info->FirePos, (NUMTX *)&RenderMtx);
    if (Info->Initialise != 0 && Opponent != NULL) {
        GetPredictedTargetPos(FirePos, Data->BulletType, TargetPos, 0);
        Dir = TargetPos - FirePos;
        if (Dir.x * Dir.x + Dir.y * Dir.y + Dir.z * Dir.z > 1.4210855e-14f) {
            VuVec Up;
            VuVec Left;

            Up.Set(0.0f, 1.0f, 0.0f);
            NuVecCross((NUVEC *)&Left, (NUVEC *)&Up, (NUVEC *)&Dir);
            NuVecCross((NUVEC *)&Up, (NUVEC *)&Dir, (NUVEC *)&Left);
            NuVecNorm((NUVEC *)&Left, (NUVEC *)&Left);
            Left.w = 1.0f;
            NuVecNorm((NUVEC *)&Up, (NUVEC *)&Up);
            Up.w = 1.0f;
            if (NuRandFloat() < 0.5f) {
                Left = -Left;
            }
            Info->FireAcc1 = TargetPos + Left * Data->Accuracy;
            Info->FireAcc2 = TargetPos - Left * Data->Accuracy;
            Info->FireAcc2 = Info->FireAcc2 - Info->FireAcc1;
            Info->StartTime = Game.LevelTime;
            Info->FireTime = 0.0f;
        }
    }
    behind = 0;
    {
        VuVec Along = ScaleFwd((Game.LevelTime - Info->StartTime) / Data->Duration, Info->FireAcc2);
        TargetPos = Along.AddFwd(Info->FireAcc1);
    }
    if (Opponent != NULL) {
        VuVec v1;
        VuVec v2;

        v1.x = TargetPos.x - FirePos.x;
        v1.y = TargetPos.y - FirePos.y;
        v1.z = TargetPos.z - FirePos.z;
        v2.x = Opponent->GetPos().x - FirePos.x;
        v2.y = Opponent->GetPos().y - FirePos.y;
        v2.z = Opponent->GetPos().z - FirePos.z;
        v2.y = 0.0f;
        v1.y = 0.0f;
        NuVecNorm((NUVEC *)&v1, (NUVEC *)&v1);
        v1.w = 1.0f;
        NuVecNorm((NUVEC *)&v2, (NUVEC *)&v2);
        if (v2.x * v1.x + v2.y * v1.y + v2.z * v1.z < 0.8f) {
            behind = 1;
        }
    }
    if (Opponent == NULL || behind != 0) {
        Dir = -*(VuVec *)TERRCHAR(this).Mtx.m[2];
        NuVecNorm((NUVEC *)&Dir, (NUVEC *)&Dir);
        TargetPos.x = Dir.x + FirePos.x;
        TargetPos.y = Dir.y + FirePos.y;
        TargetPos.z = Dir.z + FirePos.z;
    } else {
        Dir = TargetPos - FirePos;
        NuVecNorm((NUVEC *)&Dir, (NUVEC *)&Dir);
    }
    AttackPos = TargetPos;
    ai_facepos = (NUVEC *)&AttackPos;
    CPad.facedir.x = Dir.x;
    CPad.facedir.y = Dir.y;
    CPad.facedir.z = Dir.z;
    CPad.facedir.w = 1.0f;
    Dir.w = 1.0f;
    if (Info->FireTime < Game.LevelTime) {
        AdjustTrajectory(Dir, Data->BulletType);
        NuVecNorm((NUVEC *)&Dir, (NUVEC *)&Dir);
        Dir.w = 1.0f;
        if (DAT_00652cbc != NULL && DAT_00652cbc->InFrontEnd == 0) {
            TheWeaponManager->FireBullet(Data->BulletType, FirePos, Dir, CREATURE_TARGET(this), NULL, 0.0f, 0.0f, Flags);
        }
        FireCount++;
        Info->FireTime = Game.LevelTime + Data->Reload;
    }
}

// FUNCTION: BIONICLE 0x4086f0
int Creature::GetHitAnim(int flags) {
    HITANIM *HitAnims[4];
    float total = 0.0f;
    float rnd;
    float val;
    int i;
    int add;
    int count = 0;

    for (i = 0; i < cdata->NumHitAnims; i++) {
        add = 1;
        if (cdata->HitAnims[i].DamageFlags != 0 && (flags & cdata->HitAnims[i].DamageFlags) == 0) {
            add = 0;
        }
        if ((cdata->HitAnims[i].AnimSet < 0 || cdata->HitAnims[i].AnimSet == AnimSet) && add) {
            HitAnims[count] = &cdata->HitAnims[i];
            total += cdata->HitAnims[i].Weight;
            count++;
        }
    }
    if (count > 0) {
        total = 1.0f / total;
        rnd = NuRandFloat();
        val = 1.0f;
        for (i = 0; i < count; i++) {
            val -= total * HitAnims[i]->Weight;
            if (rnd > val) {
                return HitAnims[i]->Anim;
            }
        }
    }
    return -1;
}

// FUNCTION: BIONICLE 0x408910
void Creature::GetDeathAnim(int flags, int &deathanim, int &fallanim, float &cycletime) {
    DEATHANIM *DeathAnims[5];
    float total = 0.0f;
    float rnd;
    float val;
    int i;
    int count = 0;
    int add;

    fallanim = -1;
    deathanim = -1;
    for (i = 0; i < cdata->NumDeathAnims; i++) {
        add = 1;
        if (cdata->DeathAnims[i].DamageFlags != 0 && (flags & cdata->DeathAnims[i].DamageFlags) == 0) {
            add = 0;
        }
        if ((cdata->DeathAnims[i].AnimSet < 0 || cdata->DeathAnims[i].AnimSet == AnimSet) && add) {
            DeathAnims[count] = &cdata->DeathAnims[i];
            total += cdata->DeathAnims[i].Weight;
            count++;
        }
    }
    if (count > 0) {
        total = 1.0f / total;
        rnd = NuRandFloat();
        val = 1.0f;
        for (i = 0; i < count; i++) {
            val -= total * DeathAnims[i]->Weight;
            if (rnd > val) {
                if (DeathAnims[i]->MinTime >= 0.0f && DeathAnims[i]->MaxTime <= 1.0f) {
                    cycletime = (DeathAnims[i]->MaxTime - DeathAnims[i]->MinTime) * NuRandFloat() + DeathAnims[i]->MinTime;
                } else {
                    cycletime = 1.0f;
                }
                deathanim = DeathAnims[i]->Anim;
                fallanim = DeathAnims[i]->FallAnim;
                return;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x40bcc0
void Creature::RequestSpecialAnim(char *animstate, char *animname, float expires, float priority) {
    int id;
    int state;

    if (cdata != NULL) {
        id = CData.GetAnimIdFromName(animname);
        state = charbaseFindAnimStateByDef((CHARDEF *)cdata->CharDef, animstate);
        if (state >= 0 && id >= 0) {
            AnimQueue.PushState(state, id, 0, expires, (int)priority);
        }
    }
}

// FUNCTION: BIONICLE 0x40cbc0
void Creature::ProcessPlayer() {
    AISysGetCharacterPathPos(((GameAI *)DAT_0064dc80)->aisys, CREATURE_APIOBJ(this), CREATURE_AI(this), 255, 1);
    ApiPos = *(NUVEC *)&TERRCHAR(this).Mtx.m[3][0];
    ApiAngY = Facing;
    AiLocatorPos = *(NUVEC *)&TERRCHAR(this).Mtx.m[3][0];
    UpdateApiObject();
    if (TheTargetManager != NULL) {
        TheTargetManager->RegisterTarget(CREATURE_TARGET(this));
    }
}

// FUNCTION: BIONICLE 0x409b10
int Creature::IsFrozen() {
    int frozen = 0;

    if (cdata->GOLDFREEZE != 0) {
        if (Game.GenFlags[0x7b] != 0) {
            frozen = DAT_00652cbc->GoldMode;
        } else {
            frozen = DAT_006517c0->GoldPuzzleActive;
        }
    }
    if (Game.GenFlags[0x7c] != 0) {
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
__forceinline int Creature::RemoveDependancies(int DepType, bh_intptr_t Id) {
    if (DepType == 0) {
        if (CharInst != NULL && (bh_intptr_t)CharInst->cd == Id) {
            charbaseFreeInst(CharInst);
            CharInst = NULL;
        }
    } else if (DepType == 2) {
        if ((bh_intptr_t)LastHitBy == Id) {
            LastHitBy = NULL;
        }
        if ((bh_intptr_t)KilledBy == Id) {
            KilledBy = NULL;
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x40ece0
int CreatureList::RemoveDependancies(int DepType, bh_intptr_t Id) {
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
            AIScriptProcess(((GameAI *)DAT_0064dc80)->aisys, CREATURE_APIOBJ(cr), &cr->ai_base_aiscript, &cr->ai_base_aiscript, FRAMETIME);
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

/* ---- part 3 ---- */

extern "C" void *CheckAIMessage(void *sys, char *name, void *message);

// GLOBAL: BIONICLE 0x5f9a80
float SHOW_HEALTH_TIME = 1.0f;

// FUNCTION: BIONICLE 0x405430
static void VuMtxMul(VuMtx *out, VuMtx *a, VuMtx *b) {
    VuMtx r;
    r.m[0][3] = 0.0f;
    r.m[1][3] = 0.0f;
    {float x = a->m[0][0] * b->m[0][0]; float y = a->m[0][2] * b->m[2][0]; r.m[0][0] = (x + y) + b->m[1][0] * a->m[0][1];}
    {float x = a->m[0][2] * b->m[2][1]; float y = b->m[1][1] * a->m[0][1]; float z = b->m[0][1] * a->m[0][0]; r.m[0][1] = x + y + z;}
    {float x = b->m[2][2] * a->m[0][2]; float y = b->m[1][2] * a->m[0][1]; float z = a->m[0][0] * b->m[0][2]; r.m[0][2] = x + y + z;}
    {float x = a->m[1][2] * b->m[2][0]; float y = a->m[1][0] * b->m[0][0]; float z = a->m[1][1] * b->m[1][0]; r.m[1][0] = x + y + z;}
    {float x = a->m[1][2] * b->m[2][1]; float y = a->m[1][1] * b->m[1][1]; float z = b->m[0][1] * a->m[1][0]; r.m[1][1] = x + y + z;}
    {float x = a->m[1][1] * b->m[1][2]; float y = a->m[1][0] * b->m[0][2]; float z = a->m[1][2] * b->m[2][2]; r.m[1][2] = x + y + z;}
    {float x = a->m[2][2] * b->m[2][0]; float y = a->m[2][0] * b->m[0][0]; r.m[2][0] = (x + y) + b->m[1][0] * a->m[2][1];}
    {float x = a->m[2][2] * b->m[2][1]; float y = b->m[0][1] * a->m[2][0]; float z = b->m[1][1] * a->m[2][1]; r.m[2][1] = x + y + z;}
    {float x = b->m[1][2] * a->m[2][1]; float y = a->m[2][0] * b->m[0][2]; r.m[2][2] = (x + y) + a->m[2][2] * b->m[2][2];}
    {float x = a->m[3][1] * b->m[1][0]; float y = a->m[3][2] * b->m[2][0]; float z = a->m[3][0] * b->m[0][0]; r.m[3][0] = x + y + z + b->m[3][0];}
    {float x = a->m[3][1] * b->m[1][1]; float y = a->m[3][0] * b->m[0][1]; float z = a->m[3][2] * b->m[2][1]; r.m[3][1] = x + y + z + b->m[3][1];}
    {float x = a->m[3][0] * b->m[0][2]; float y = b->m[2][2] * a->m[3][2]; float z = b->m[1][2] * a->m[3][1]; r.m[3][2] = x + y + z + b->m[3][2];}
    r.m[2][3] = 0.0f;
    r.m[3][3] = 1.0f;
    NuMtxCopy((NUMTX *)out, (NUMTX *)&r);
}

/* The PS2's VuMtx::operator*= (in place), out of line. Declared here as a method of a
 * derived stand-in: any new declaration in VuVec.h (even a free function) shifted
 * GetManifoldTerrainBox's register allocation. */
struct VuMtxMulOps : VuMtx {
    VuMtx &MulAssign(VuMtx &b);
};

// FUNCTION: BIONICLE 0x405790
VuMtx &VuMtxMulOps::MulAssign(VuMtx &b) {
    VuMtxMul(this, this, &b);
    return *this;
}

// FUNCTION: BIONICLE 0x409c00
void Creature::PoiAttackSrc(NUMTX *lmtx, CHARANIMPOIINFO *poi) {
    ATTACKINFO *attack = &AttackInfo[((POIATTACK *)poi->data)->slot];

    *(NUVEC *)&attack->FireAcc1 = *(NUVEC *)&lmtx->_30;
    NuVecMtxTransform((NUVEC *)&attack->FireAcc1, (NUVEC *)&attack->FireAcc1, (NUMTX *)&RenderMtx);
}

// FUNCTION: BIONICLE 0x409c50
void Creature::PoiObject(NUMTX *lmtx, CHARANIMPOIINFO *poi) {
    POIOBJECT *obj = (POIOBJECT *)poi->data;
    float time = 0.0f;
    VuMtx m;

    if (CharInst->cur_state.state == poi->state_id) {
        time = CharInst->cur_state.time;
    } else if (CharInst->next_state.state == poi->state_id) {
        time = CharInst->next_state.time;
    }
    if (obj->start <= time && time <= obj->end) {
        m = *(VuMtx *)lmtx;
        VuMtxMul(&m, &m, &RenderMtx);
        if (Opponent != NULL) {
            VuVec dir = Opponent->GetPos() - *(VuVec *)(m.m[3]);
            NuVecNorm((NUVEC *)&dir, (NUVEC *)&dir);
            dir.w = 1.0f;
            NuMtxAlignZ((NUMTX *)&m, (NUVEC *)&dir);
        }
        NuSpecialSetMtx(&obj->obj, (NUMTX *)&m);
    }
}

// FUNCTION: BIONICLE 0x409d50
void Creature::PoiIncMessage(NUMTX *lmtx, CHARANIMPOIINFO *poi) {
    POIINCMESSAGE *data = (POIINCMESSAGE *)poi->data;
    char *message = (char *)CheckAIMessage(((GameAI *)DAT_0064dc80)->aimessagesys, data->name, NULL);

    if (message != NULL) {
        ((AIMESSAGE *)message)->val = data->value + ((AIMESSAGE *)message)->val;
    }
}

// FUNCTION: BIONICLE 0x409d90
void Creature::PoiAbilityHalo(NUMTX *lmtx, CHARANIMPOIINFO *poi) {
    HaloLocator = 1;
    *(NUVEC *)&HaloPos = *(NUVEC *)&lmtx->_30;
}

// FUNCTION: BIONICLE 0x409dc0
void Creature::PoiCameraShake(NUMTX *lmtx, CHARANIMPOIINFO *poi) {
    if (Game.CameraShake < 0.1f) {
        Game.CameraShake = 0.1f;
    }
}

// FUNCTION: BIONICLE 0x409de0
void Creature::PoiAttachment(NUMTX *lmtx, CHARANIMPOIINFO *poi) {
    VuMtx m;

    AttachedMtx = *(VuMtx *)lmtx;
    m = *(VuMtx *)&TERRCHAR(this).Mtx;
    NuVecNorm((NUVEC *)m.m[0], (NUVEC *)m.m[0]);
    m.m[0][3] = 1.0f;
    NuVecNorm((NUVEC *)m.m[1], (NUVEC *)m.m[1]);
    m.m[1][3] = 1.0f;
    NuVecNorm((NUVEC *)m.m[2], (NUVEC *)m.m[2]);
    m.m[2][3] = 1.0f;
    m.m[0][3] = 0.0f;
    m.m[1][3] = 0.0f;
    m = *(VuMtx *)&CharInst->mtx;
    VuMtxMul(&AttachedMtx, &AttachedMtx, &m);
    DrawDebugSphere3((VuVec *)AttachedMtx.m[3], 1.0f, NuRandInt(), 0, 3, 2500.0f);
}

// FUNCTION: BIONICLE 0x409ec0
void Creature::PoiTarget(NUMTX *lmtx, CHARANIMPOIINFO *poi) {
    HITTARGET *hit = &HitTargets[((POITARGET *)poi->data)->ix];

    hit->Active = 1;
    hit->Mtx = *(VuMtx *)lmtx;
}

// FUNCTION: BIONICLE 0x409f00
void Creature::PoiCollider(NUMTX *lmtx, CHARANIMPOIINFO *poi) {
    COLLIDER *col = &Colliders[((POICOLLIDER *)poi->data)->ix];

    col->Active = 1;
    *(NUVEC *)col->Pos = *(NUVEC *)&lmtx->_30;
}

// FUNCTION: BIONICLE 0x409f40
void Creature::PoiTurn(NUMTX *lmtx, CHARANIMPOIINFO *poi) {
    float time = 0.0f;

    if (poi->state_id == CharInst->cur_state.state) {
        time = CharInst->cur_state.cycle_time;
    }
    if (poi->state_id == CharInst->next_state.state) {
        time = CharInst->next_state.cycle_time;
    }
    AnimTurn = (short)(int)((float)poi->datatype * time);
}

// FUNCTION: BIONICLE 0x40bb80
void Creature::SetInvulnerability(CHARANIMPOIINFO *poi, NUMTX *lmtx) {
    InvulnerableOneFrame = 1;
}

// FUNCTION: BIONICLE 0x40d940
void Creature::PoiAttack(NUMTX *lmtx, CHARANIMPOIINFO *poi) {
    ATTACKINFO *attack = &AttackInfo[poi->datatype];

    *(NUVEC *)&attack->FirePos = *(NUVEC *)&lmtx->_30;
    attack->Attack = 1;
    attack->Initialise = (poi->first_call && CharInst->cur_state.loopcnt < 1 && poi->data == NULL) ? 1 : 0;
    ShowHealthTimer = SHOW_HEALTH_TIME;
}

// FUNCTION: BIONICLE 0x4063e0
void Creature::UpdateHiddenNode() {
    if (RequiresHiddenNode != 0) {
        if (HiddenNode != NULL && (((AIPATHNODE_s *)HiddenNode)->appflags & 2) == 0) {
            HiddenNode = NULL;
        }
        if (HiddenNode == NULL) {
            HiddenNode = FindHiddenNode();
        }
    } else {
        HiddenNode = NULL;
    }
}

// FUNCTION: BIONICLE 0x40e810
void Creature::NidhikiMove() {
    Flying = 0;
    NewDefaultMove();
}

// FUNCTION: BIONICLE 0x409880
void Creature::EvalAnimRoot(NUMTX *mtx, NUVEC *_t0, NUVEC *_t1, NUVEC *loc_off, float blend) {
    NUVEC RootDelta[2];
    NUVEC trans[2];
    VuVec *ro = RootOldPos;

    trans[0] = CharInst->cur_state.root_trans;
    trans[1] = CharInst->next_state.root_trans;

    if (CharInst->cur_state.state != -1 && CharInst->cur_state.entry->track_root != 0) {
        if (RootAnimTime[0] > CharInst->cur_state.time || RootAnimState[0] != CharInst->cur_state.state) {
            ro[0].x = trans[0].x;
            ro[0].y = trans[0].y;
            ro[0].z = trans[0].z;
            ro[0].w = 1.0f;
            RootAnimState[0] = CharInst->cur_state.state;
        }
        RootDelta[0].x = trans[0].x - ro[0].x;
        RootDelta[0].y = 0.0f;
        RootDelta[0].z = trans[0].z - ro[0].z;
        ro[0].x = trans[0].x;
        ro[0].y = trans[0].y;
        ro[0].z = trans[0].z;
        ro[0].w = 1.0f;
        RootAnimTime[0] = CharInst->cur_state.time;
    } else {
        RootDelta[0] = nuvec_zero;
        RootAnimTime[0] = 3.4028235e38f;
    }
    if (CharInst->next_state.state != -1 && CharInst->next_state.entry->track_root != 0) {
        if (RootAnimTime[1] > CharInst->next_state.time || RootAnimState[1] != CharInst->next_state.state) {
            ro[1].x = trans[1].x;
            ro[1].y = trans[1].y;
            ro[1].z = trans[1].z;
            ro[1].w = 1.0f;
            RootAnimState[1] = CharInst->next_state.state;
        }
        RootDelta[1].x = trans[1].x - ro[1].x;
        RootDelta[1].y = 0.0f;
        RootDelta[1].z = trans[1].z - ro[1].z;
        ro[1].x = trans[1].x;
        ro[1].y = trans[1].y;
        ro[1].z = trans[1].z;
        ro[1].w = 1.0f;
        RootAnimTime[1] = CharInst->next_state.time;
    } else {
        RootDelta[1] = nuvec_zero;
        RootAnimTime[1] = 3.4028235e38f;
    }
    mtx->_32 = 0.0f;
    mtx->_30 = 0.0f;
    NuVecMtxRotate(&RootDelta[0], &RootDelta[0], &CharInst->mtx);
    RootDelta[0].y = 0.0f;
    NuVecMtxRotate(&RootDelta[1], &RootDelta[1], &CharInst->mtx);
    RootDelta[1].y = 0.0f;
    NuVecLerp((NUVEC *)&RootMove, &RootDelta[1], &RootDelta[0], blend);
}

// FUNCTION: BIONICLE 0x4082a0
void Creature::UpdateGlass() {
    /* The original computes the variant's flags into eax with the material in ecx and pushes both
     * afterwards (0x4083ee-0x4083ff, 0x4084bc-0x4084cd, 0x408599-0x4085aa). */
    unsigned int flags;
    int i;
    int on;
    NUMTL *vm;

    if (cdata->GlassFadeTime != 0.0f) {
        on = Opponent != NULL;
        if (Game.LevelTime < GlassDisabledTime) {
            on = 0;
        }
        if (ForceGlassOn != 0) {
            on = 1;
        } else if (ForceGlassOff != 0) {
            on = 0;
        }
        if (DAT_0064dc44 == NULL && on != 0) {
            for (i = 0; i < 2; i++) {
                if (GlassMtl[i] == NULL) {
                    GlassMtl[i] = theCreatureManager->GetGlassMtl();
                    if (GlassMtl[i] != NULL) {
                        GlassMtl[i]->sort_pri = i == 0 ? 10 : 0;
                        GlassMtl[i]->diffuse.r = cdata->GlassColR;
                        GlassMtl[i]->diffuse.g = cdata->GlassColG;
                        GlassMtl[i]->diffuse.b = cdata->GlassColB;
                        GlassMtl[i]->desc[(0xcc - 0xb8) / 4] = ((((int)(cdata->GlassColB * 255.0f) | 0xffffff00) << 8 | ((int)(cdata->GlassColG * 255.0f) & 0xff)) << 8) | ((int)(cdata->GlassColR * 255.0f) & 0xff);
                        flags = GlassMtl[i]->shader_flags | 0x20;
                        vm = NuMtlGetVariant(GlassMtl[i], flags);
                        vm->desc[(0xcc - 0xb8) / 4] = GlassMtl[i]->desc[(0xcc - 0xb8) / 4];
                        NuMtlUpdate(GlassMtl[i]);
                    }
                    GlassAlpha = 0.0f;
                }
                if (GlassMtl[i] != NULL) {
                    if (GlassAlpha < 1.0f) {
                        if (i == 0) {
                            GlassAlpha = (float)(1.0f / cdata->GlassFadeTime) * FRAMETIME + GlassAlpha;
                        }
                        if (GlassAlpha > 1.0f) {
                            GlassAlpha = 1.0f;
                        }
                        GlassMtl[i]->alpha = GlassAlpha;
                        GlassMtl[i]->power = GlassAlpha * 0.0625f;
                        flags = GlassMtl[i]->shader_flags | 0x20;
                        vm = NuMtlGetVariant(GlassMtl[i], flags);
                        vm->power = GlassMtl[i]->power;
                        NuMtlUpdate(GlassMtl[i]);
                    }
                }
            }
            return;
        }
        for (i = 0; i < 2; i++) {
            if (GlassAlpha > 0.0f) {
                if (i == 0) {
                    GlassAlpha = GlassAlpha - (float)(1.0f / cdata->GlassFadeTime) * FRAMETIME;
                }
                if (GlassMtl[i] != NULL) {
                    if (GlassAlpha <= 0.0f) {
                        theCreatureManager->ReleaseGlassMtl(GlassMtl[i]);
                        GlassMtl[i] = NULL;
                        GlassAlpha = 0.0f;
                    } else {
                        GlassMtl[i]->alpha = GlassAlpha;
                        GlassMtl[i]->power = GlassAlpha * 0.0625f;
                        flags = GlassMtl[i]->shader_flags | 0x20;
                        vm = NuMtlGetVariant(GlassMtl[i], flags);
                        vm->power = GlassMtl[i]->power;
                        NuMtlUpdate(GlassMtl[i]);
                    }
                }
            }
        }
    }
}

// GLOBAL: BIONICLE 0x5f9a68
static float BossHaloX = 2.0f;

// GLOBAL: BIONICLE 0x5f9a6c
static float BossHaloY = 2.0f;

// FUNCTION: BIONICLE 0x408de0
void Creature::UpdateHitTargets() {
    int i;
    HITTARGET *active_hit;
    int active_hit_count = 0;

    for (i = 0; i < cdata->NumSubTargets; i++) {
        if (HitTargets[i].Active != 0 && HitTargets[i].Enabled != 0) {
            HITTARGET *hit = &HitTargets[i];
            HITTARGET_TARGET(hit)->Radius = hit->Data->Radius;
            HITTARGET_TARGET(hit)->RadiusSqr = CREATURE_TARGET(this)->Radius * CREATURE_TARGET(this)->Radius;
            HITTARGET_TARGET(hit)->RadiusYScale = hit->Data->YScale;
            VuMtxMul(&hit->Mtx, &hit->Mtx, &RenderMtx);
            hit->AABBMin = *(VuVec *)hit->Mtx.m[3] - TERRCHAR(this).RadiusVec;
            hit->AABBMax = TERRCHAR(this).RadiusVec + *(VuVec *)hit->Mtx.m[3];
            if (TheTargetManager != NULL) {
                TheTargetManager->RegisterTarget(HITTARGET_TARGET(hit));
                if (0.0f < (float)hit->Data->InitialHealth) {
                    active_hit_count++;
                    active_hit = hit;
                }
            }
        }
    }
    if (active_hit_count == 1 && Creature::HitTargetHaloEnabled != 0) {
        DAT_006517c0->m_NewHaloOn[0] = 1;
        DAT_006517c0->m_NewHaloScaleX[0] = BossHaloX;
        DAT_006517c0->m_NewHaloScaleY[0] = BossHaloY;
        *(VuVec *)DAT_006517c0->m_NewHaloMtx[0].m[3] = *(VuVec *)active_hit->Mtx.m[3];
    }
}

extern NUQFNT *DAT_006524f0;
extern float DAT_0069a9e0; /* ONEOVERFRAMETIME */
extern float CALCPOW_0_1f;

__inline int Creature::IsFrozenInline() {
    int frozen = 0;

    if (cdata->GOLDFREEZE != 0) {
        if (Game.GenFlags[0x7b] != 0) {
            frozen = DAT_00652cbc->GoldMode;
        } else {
            frozen = DAT_006517c0->GoldPuzzleActive;
        }
    }
    if (Game.GenFlags[0x7c] != 0) {
        frozen = 1;
    }
    return frozen;
}

// FUNCTION: BIONICLE 0x40cab0
void Creature::UpdateTargVel() {
    if (IsFrozenInline() != 0) {
        TargVel.x = 0.0f;
        TargVel.y = 0.0f;
        TargVel.z = 0.0f;
        TargVel.w = 1.0f;
    } else {
        VuVec v = GetPos() - TERRCHAR(this).OldPos;
        v.x *= DAT_0069a9e0;
        v.y *= DAT_0069a9e0;
        v.z *= DAT_0069a9e0;
        NewSeekHalfLife(&TargVel, &v, CALCPOW_0_1f);
    }
}

// GLOBAL: BIONICLE 0x5f9a38
static float CreatureHaloX = 0.5f;

// GLOBAL: BIONICLE 0x5f9a3c
static float CreatureHaloY = 0.5f;

// GLOBAL: BIONICLE 0x5f9a44
int use_halo_locator = 1;

// FUNCTION: BIONICLE 0x4057b0
VuVec VuVecMtxTransform(VuVec &v, VuMtx &m) {
    VuVec r;

    NuVecMtxTransform((NUVEC *)&r, (NUVEC *)&v, (NUMTX *)&m);
    return r;
}

// FUNCTION: BIONICLE 0x40d2b0
void Creature::UpdateConstraction() {
    VuMtx FootMtx;

    if (CREATURE_TARGET(this)->AbilityTarget != 0 && cdata->AutoConstractOffPath != 0 && OffPathTime > cdata->AutoConstractTime) {
        Constracting = 1;
    }
    if (CREATURE_TARGET(this)->AbilityTarget != 0 && DAT_00652cbc->AbilityTargetInfo == CREATURE_TARGET(this)) {
        DAT_006517c0->m_NewHaloOn[0] = 1;
        DAT_006517c0->m_NewHaloScaleX[0] = CreatureHaloX;
        DAT_006517c0->m_NewHaloScaleY[0] = CreatureHaloY;
        if (HaloLocator != 0 && use_halo_locator != 0) {
            GetFootMtx(&FootMtx);
            VuVec *halo = (VuVec *)DAT_006517c0->m_NewHaloMtx[0].m[3];
            *halo = VuVecMtxTransform(HaloPos, FootMtx);
        } else {
            *(VuVec *)DAT_006517c0->m_NewHaloMtx[0].m[3] = GetPos();
        }
    }
    if (ConstractionProgress > 0.0f) {
        if (ConstractionProgress > 1.0f) {
            ConstractionProgress = 0.0f;
            GenericDamage(Health, 0x7f, NULL, NULL, 0);
        } else {
            ConstractionProgress = ConstractionProgress - OneOverCreatureConstractionTime * FRAMETIME;
        }
    }
    if (ConstractionProgress < 0.0f) {
        if (ConstractionProgress < -1.0f) {
            ConstractionProgress = 0.0f;
            Constracting = 0;
        } else {
            ConstractionProgress = OneOverCreatureDeconstractionTime * FRAMETIME + ConstractionProgress;
        }
    }
    HaloLocator = 0;
}

// FUNCTION: BIONICLE 0x40d9c0
void Creature::FootstepPoiCB(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi) {
    VuMtx tm;
    VuMtx m;
    VuMtx WorldPos;
    int soundEffect;
    Creature *cr = (Creature *)Data;

    if (cr != NULL && !(Game.LevelTime < 0.5f)) {
        WorldPos = *(VuMtx *)lmtx;
        m = *(VuMtx *)&TERRCHAR(cr).Mtx;
        VuMtxMul(&tm, &WorldPos, &m);
        switch (TERRCHAR(cr).TerrainType) {
        case 1:
            soundEffect = cr->cdata->SfxIdFootSteps[1];
            break;
        case 2:
            soundEffect = cr->cdata->SfxIdFootSteps[2];
            cr->CheckFeetInWater(lmtx);
            break;
        case 6:
            soundEffect = cr->cdata->SfxIdFootSteps[6];
            break;
        case 4:
            soundEffect = cr->cdata->SfxIdFootSteps[4];
            break;
        case 5:
            soundEffect = cr->cdata->SfxIdFootSteps[5];
            break;
        default:
            if (TERRCHAR(cr).OnGround == 0) {
                return;
            }
            soundEffect = cr->cdata->SfxIdFootSteps[5];
            break;
        }
        if (soundEffect >= 0) {
            if (Game.GenFlags[0x2c] != 0) {
                PlaySfxByIdAndSetVolume(soundEffect, (NUVEC *)tm.m[3], 0.2f);
                return;
            }
            PlaySfxById(soundEffect, (NUVEC *)tm.m[3]);
        }
    }
}

/* VuVec::Magnitude, inlined (SSE inline assembly on PC). */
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

// FUNCTION: BIONICLE 0x40adb0
int Creature::DefaultMoveAnim() {
    int anim = 1;
    VuVec vel;
    float fMag;
    int MoveDirection;

    vel.x = TERRCHAR(this).Velocity.x;
    vel.z = TERRCHAR(this).Velocity.z;
    vel.w = TERRCHAR(this).Velocity.w;
    vel.y = 0.0f;
    fMag = VuVecLength(&vel);
    MoveDirection = GetMoveDirection2D(vel, fMag);
    switch (MoveDirection) {
    case 1:
        if (fMag > cdata->WALKSPEED + 0.1f && cdata->Anims[AnimSet][4] != -1) {
            anim = 4;
        } else {
            anim = 2;
        }
        break;
    case 2:
        if (fMag > cdata->WALKSPEED + 0.1f && cdata->Anims[AnimSet][5] != -1) {
            anim = 5;
        } else {
            anim = 3;
        }
        break;
    case 3:
        anim = 6;
        break;
    case 4:
        anim = 7;
        break;
    case 0:
        if (RotY > 0 && TurnWithoutAnim == 0) {
            anim = 0xe;
        }
        if (RotY < 0 && TurnWithoutAnim == 0) {
            anim = 0xf;
        }
        break;
    }
    if (anim == -1 || cdata->Anims[AnimSet][anim] != -1) {
        return anim;
    }
    return (cdata->Anims[AnimSet][2] != -1) + 1;
}

// FUNCTION: BIONICLE 0x40af40
int Creature::NidhikiMoveAnim() {
    int anim;

    if (TERRCHAR(this).OnGround != 0) {
        int turn = (int)(FRAMETIME * CharInst->ratecontrols[0] * 65536.0f);

        anim = 0xe;
        if (turn < 0) {
            turn = -turn;
        }
        if (turn < 0x40) {
            anim = 4;
        }
    } else {
        anim = 4;
    }
    return anim;
}

// FUNCTION: BIONICLE 0x40d0c0
void Creature::UpdateWeapon() {
    int i;
    int Flags;
    int CanShoot;
    VuVec dv1;
    VuVec dv2;
    float fDot;

    for (i = 0; i < 8; i++) {
        if (AttackInfo[i].Attack != 0) {
            CanShoot = 1;
            Flags = 0;
            if (!((Game.GenFlags[0x18] == 0 && Game.GenFlags[0x19] != 0) || Opponent == NULL)) {
                dv2 = -*(VuVec *)TERRCHAR(Opponent).Mtx.m[2];
                dv1 = Opponent->GetPos() - GetPos();
                NuVecNorm((NUVEC *)&dv1, (NUVEC *)&dv1);
                dv1.w = 1.0f;
                fDot = dv1.x * dv2.x + dv1.y * dv2.y + dv1.z * dv2.z;
                if (fDot < 0.70710677f) {
                    if (Game.GenFlags[0x18] != 0) {
                        CanShoot = 0;
                    }
                    if (Game.GenFlags[0x19] == 0) {
                        Flags = 1;
                    }
                }
            }
            if (CanShoot != 0) {
                if (*(AttackFn *)cdata->Attacks[i].Fn != 0) {
                    (this->*(*(AttackFn *)cdata->Attacks[i].Fn))(&AttackInfo[i], &cdata->Attacks[i], Flags);
                } else {
                    DefaultAttack(&AttackInfo[i], &cdata->Attacks[i], Flags);
                }
                AttackInfo[i].ShotsFired++;
            }
            MadeANoise = 1;
            AttackInfo[i].Attack = 0;
        }
    }
}

// FUNCTION: BIONICLE 0x40ec50
void CreatureList::Add(Creature *link) {
    Creature *at;

    for (at = head; at != NULL; at = at->next) {
        if (at->cdata->PRIORITY > link->cdata->PRIORITY) {
            /* CSListHeader::InsertBefore, folded with GameProgressList's. */
            ((GameProgressList *)this)->InsertBefore((GameProgress *)link, (GameProgress *)at);
            return;
        }
    }
    link->next = NULL;
    link->prev = tail;
    if (tail != NULL) {
        tail->next = link;
    }
    tail = link;
    if (head == NULL) {
        head = link;
    }
    m_count++;
}

// FUNCTION: BIONICLE 0x40f540
void Creature::ResetAICreature(AISYS_s *aisys) {
    AICREATURE *aicreat;
    VuVec dp;
    VuVec pos;
    int roty;
    AIPATHINFO_s *pathinfo;
    AILOCATOR *respawn_locator = NULL;

    if (aisys != NULL) {
        aicreat = &aisys->creatures[AiIndex];
        LastTimeDamaged = 0.0f;
        LastTimeTargeted = 0.0f;
        dp.x = (float)((ai_formx + 1) / 2) * aicreat->xspacing;
        if (ai_formx & 1) {
            dp.x = -dp.x;
        }
        dp.y = 0.0f;
        dp.z = -((float)ai_formz * aicreat->zspacing);
        if (ai_respawn_locator != NULL) {
            respawn_locator = (AILOCATOR *)ai_respawn_locator;
        }
        if ((unsigned)ai_n_times_spawned > 0 && respawn_locator != NULL) {
            roty = respawn_locator->roty + 0x8000;
            NuVecRotateY((NUVEC *)&dp, (NUVEC *)&dp, roty);
            NuVecAdd((NUVEC *)&pos, (NUVEC *)&dp, &respawn_locator->pos);
#ifdef __clang__
            pathinfo = &respawn_locator->pathinfo; /* the port builds' AILOCATOR is aisys.h's */
#else
            pathinfo = (AIPATHINFO_s *)respawn_locator->pathinfo;
#endif
        } else {
            roty = aicreat->roty + 0x8000;
            NuVecRotateY((NUVEC *)&dp, (NUVEC *)&dp, roty);
            NuVecAdd((NUVEC *)&pos, (NUVEC *)&dp, &aicreat->pos);
#ifdef __clang__
            pathinfo = &aicreat->pathinfo; /* an AIPATHINFO in the port builds (aicreat.h) */
#else
            pathinfo = (AIPATHINFO_s *)aicreat->pathinfo;
#endif
        }
        ResetDynamicCreature(pos, roty, aicreat->scriptname, pathinfo, ai_group, aicreat, 1, aicreat->set);
        if (aicreat->flags & 1) {
            ai_flags |= 0x80;
        } else {
            ai_flags &= ~0x80;
        }
        ai_flags |= 0x20000;
        ApiViewDistance = aicreat->viewdistance;
        ApiHearDistance = aicreat->heardistance;
        ApiMaxViewHeight = aicreat->maxviewheight;
        ApiMinViewHeight = aicreat->minviewheight;
        ApiFlags0 |= 0x4000;
    }
}

extern "C" void AISysCharacterSetPath(void *ai, void *path);
extern "C" void AISysCharacterSetPathCnx(void *ai, NUVEC *pos, void *cnx, int dir);
extern "C" void AIScriptProcessorInit(void *aisys, void *ai, void *processor, void *aicreat, char *scriptname, char *startstatename, int can_use_default_script, void *aiscript, void *startstate);

/* A group's row of the AI system (AIROW) as ResetDynamicCreature fills it in: where the row's
 * leader is and what path it is on. */
struct DYNROW {
    int pathinfo[6];
    NUVEC p;
    int roty;
    void *nextcnx;
    unsigned char nextdir;
    unsigned char alive;
    char pad[2];
    unsigned int clockwise : 1;
    unsigned int turning : 1;
};
struct DYNPATHINFO {
    int w[6];
};

// FUNCTION: BIONICLE 0x40c1a0
void Creature::ResetDynamicCreature(VuVec &pos, int yrot, char *scriptname, AIPATHINFO_s *pathinfo, AIGROUP_s *group, void *aicreat, int set_on_surface, char creature_set) {
    void *aisys;
    aisys = ((GameAI *)DAT_0064dc80)->aisys;
    DYNROW *row;

    ApiFlags0 |= 0x400;
    ApiFlags |= 0x1000;
    LastTimeDamaged = 0.0f;
    LastTimeTargeted = 0.0f;
    ApiDead = 0;
    ApiViewDistance = cdata->VIEWDISTANCE;
    ApiHearDistance = cdata->HEARDISTANCE;
    ApiMaxViewHeight = cdata->MAX_VIEWHEIGHT;
    ApiMinViewHeight = cdata->MIN_VIEWHEIGHT;
    ApiPos = *(NUVEC *)&pos;
    ApiAngY = (short)yrot;
    ai_working_nearest_opponent_range = 3.4028235e38f;
    ai_working_opponent_rng = 3.4028235e38f;
    ai_n_times_spawned++;
    ai_goalp = ApiPos;
    ai_flags &= 0xfefbafff;
    ai_x220 = 0;
    ai_nearest_opponent = NULL;
    ai_working_nearest_opponent = NULL;
    ai_opponent = NULL;
    ai_working_opponent = NULL;
    *(int *)&ai_knows_about = 0;
    *((int *)&ai_knows_about + 1) = 0;
    ai_state = 2;
    ai_goalr = 0.0f;
    ai_x218 = 0;
    memset(ai_pathinfo, 0, sizeof(ai_pathinfo));
    ai_insidenodeix = -1;
    ai_current_route = 0xff;
    ai_next_route = 0;
    if (NULL != pathinfo) {
        AISysCharacterSetPath(&ai_base_aiscript, *(void **)pathinfo);
        AISysCharacterSetPathCnx(&ai_base_aiscript, &ApiPos, *((void **)pathinfo + 1), *((unsigned char *)pathinfo + 8));
    }
    AISysGetCharacterPathPos(aisys, CREATURE_APIOBJ(this), &ai_base_aiscript, 0xff, ApiGround);
    AIScriptProcessorInit(aisys, &ai_base_aiscript, &ai_base_aiscript, aicreat, scriptname, NULL, 1, NULL, NULL);
    SetAiScriptParams();
    if (ai_group != NULL) {
        ai_group->alive |= (int)((__int64)1 << ai_groupix);
        row = (DYNROW *)((char *)ai_group + ai_formz * 0x34 + 0x54);
        row->alive |= (unsigned char)((__int64)1 << (ai_groupix - ai_group->nacross * ai_formz));
        if (ai_formx == 0) {
            row->p = ApiPos;
            *(DYNPATHINFO *)row->pathinfo = *(DYNPATHINFO *)ai_pathinfo;
            row->roty = (unsigned short)ApiAngY;
            row->turning = 0;
            row->nextcnx = NULL;
        }
    }
    Set = creature_set;
    VuVec NewPos = pos + TERRCHAR(this).RadiusOffset;
    TERRCHAR(this).SetPos(NewPos, yrot);
    field_424 = 0;
    room_id = (short)NuPortalWhichRoom(((leveldata_s *)DAT_006509e8)->Scene, &ApiPos);
    on_screen = 1;
    RootMove.Set(0.0f, 0.0f, 0.0f);
    RootOldPos[0].Set(0.0f, 0.0f, 0.0f);
    RootOldPos[1].Set(0.0f, 0.0f, 0.0f);
    RootAnimState[0] = -1;
    RootAnimState[1] = -1;
    RootAnimTime[0] = 0.0f;
    AnimSetAuto = -1;
    RootAnimTime[1] = 0.0f;
    AnimSet = 0;
    TERRCHAR(this).Velocity.Set(0.0f, 0.0f, 0.0f);
    Facing = (short)yrot;
    LastHitFlag = 0;
    DeathAnimState = -1;
    Health = MaxHealth;
    LastHitBy = NULL;
    TimeLastHit = 0.0f;
    DeathTime = 0.0f;
    memset(AttackInfo, 0, sizeof(AttackInfo));
    AIGravityAccel = -19.6f;
    CruisingHeight = 0.0f;
    MovementMode = 0;
    AimUp = *(VuVec *)&v010;
    FollowingSpline = NULL;
    ContactDamage = NULL;
    ContactDamageTime = 0.0f;
    ClampTurnSpeed = 0.0f;
    FireCount = 0;
    HiddenNode = NULL;
    DestroyImmediately = 0;
    CPad.facedir.Set(0.0f, 0.0f, 1.0f);
    theCreatureManager->m_SharedInfo[cdata->id].NumActive++;
}

// FUNCTION: BIONICLE 0x4097d0
void Creature::ApplyContactDamage(Creature *Aggressor, POIDODAMAGEDATA *DamageParams) {
    if (this == Aggressor->Opponent) {
        if (Aggressor->LastTouched != this) {
            Aggressor->ContactDamageTime = 0.0f;
            Aggressor->ContactDamageHits = 0;
        }
        if (Aggressor->ContactDamageTime < Game.LevelTime && (DamageParams->DamageHits == 0 || Aggressor->ContactDamageHits < DamageParams->DamageHits)) {
            Aggressor->ContactDamageHits++;
            Aggressor->ContactDamageTime = Game.LevelTime + DamageParams->DamageDelay;
            GenericDamage(DamageParams->DamageAmount, DamageParams->DamageType, NULL, NULL, 0);
            if (m_IsPlayer != 0 && DamageParams->CameraShake > Game.CameraShake) {
                Game.CameraShake = DamageParams->CameraShake;
            }
        }
    }
}

/* The AI path system's path and node (AIPATH, AIPATHNODE): only what the hidden-node search reads. */
struct HIDPATHNODE {
    char pad_00[4];
    NUVEC p;
    char pad_10[0x29 - 0x10];
    unsigned char appflags;
    char pad_2a[0x58 - 0x2a];
};
struct HIDPATH {
    char pad_00[0x10];
    unsigned char nnodes;
    char pad_11[0x7c - 0x11];
    HIDPATHNODE *nodes;
    char pad_80[4];
    char **hidetable; /* per connection, per node: -1 when not hidden */
};

// FUNCTION: BIONICLE 0x406200
void *Creature::FindHiddenNode() {
    struct {
        void *node;
        float dist;
    } list[4];
    HIDPATH *path = (HIDPATH *)ai_pathinfo[0];
    HIDPATHNODE *node;
    int cnxix = *((unsigned char *)ai_pathinfo[1] + 0x10);
    int n = 0;
    int i;
    int j;

    if (path != NULL) {
        node = path->nodes;
        for (i = 0; i < path->nnodes; i++, node++) {
            if ((node->appflags & 2) != 0 && path->hidetable[cnxix][i] != -1) {
                VuVec dv;
                float dist;

                VuVec np(&path->nodes[i].p.x);

                dv = np - GetPos();
                dist = dv.x * dv.x + (dv.y * dv.y + dv.z * dv.z);
                j = 0;
                while (j < n && !(dist < list[j].dist)) {
                    j++;
                }
                if (j < 4) {
                    if (n < 4) {
                        list[n].dist = dist;
                        list[n].node = node;
                        n++;
                    } else {
                        if (j < 3) {
                            int k;
                            k = 3;
                            while (k > j) {
                                list[k] = list[k - 1];
                                k--;
                            }
                        }
                        list[j].dist = dist;
                        list[j].node = node;
                    }
                }
            }
        }
        if (n != 0) {
            return list[NuRandInt() % n].node;
        }
    }
    return NULL;
}

// GLOBAL: BIONICLE 0x5f9a14
int ShieldGrow = 1;

// GLOBAL: BIONICLE 0x5f9a18
float ShieldGrowScale = 1.3f;

#define SHIELD_SCALE_MTX(M, sxz, sy) \
    (M).m[0][0] = sxz; \
    (M).m[0][1] = 0.0f; \
    (M).m[0][2] = 0.0f; \
    (M).m[0][3] = 0.0f; \
    (M).m[1][0] = 0.0f; \
    (M).m[1][1] = sy; \
    (M).m[1][2] = 0.0f; \
    (M).m[1][3] = 0.0f; \
    (M).m[2][0] = 0.0f; \
    (M).m[2][1] = 0.0f; \
    (M).m[2][2] = sxz; \
    (M).m[2][3] = 0.0f; \
    (M).m[3][0] = 0.0f; \
    (M).m[3][1] = 0.0f; \
    (M).m[3][2] = 0.0f; \
    (M).m[3][3] = Align.w;

// FUNCTION: BIONICLE 0x406820
void Creature::GetShieldMtx(VuMtx &ShieldMtx, VuVec *Dir) {
    VuVec Align;
    float sxz;
    float sy;
    float scale;

    if (MTXPOS(InvulnerableMtx).Magnitude() > 0.0f) {
        if (ShieldGrow != 0) {
            sy = ShieldGrowScale * TERRCHAR(this).ScaleY * TERRCHAR(this).Radius;
            sxz = ShieldGrowScale * TERRCHAR(this).Radius;
            SHIELD_SCALE_MTX(ShieldMtx, sxz, sy)
            MTXPOS(ShieldMtx) = MTXPOS(InvulnerableMtx);
            Align = GetPos();
            Align.y = Align.y - sy * 0.5f;
            ShieldMtx.m[3][0] = Align.x + ShieldMtx.m[3][0];
            ShieldMtx.m[3][1] = Align.y + ShieldMtx.m[3][1];
            ShieldMtx.m[3][2] = Align.z + ShieldMtx.m[3][2];
        } else {
            sy = TERRCHAR(this).ScaleY * TERRCHAR(this).Radius;
            sxz = TERRCHAR(this).Radius;
            SHIELD_SCALE_MTX(ShieldMtx, sxz, sy)
            MTXPOS(ShieldMtx) = MTXPOS(InvulnerableMtx);
            Align = GetPos();
            Align.y = Align.y - sy * 0.5f;
            ShieldMtx.m[3][0] = Align.x + ShieldMtx.m[3][0];
            ShieldMtx.m[3][1] = Align.y + ShieldMtx.m[3][1];
            ShieldMtx.m[3][2] = Align.z + ShieldMtx.m[3][2];
        }
    } else {
        sxz = TERRCHAR(this).Radius;
        sy = TERRCHAR(this).ScaleY * TERRCHAR(this).Radius;
        SHIELD_SCALE_MTX(ShieldMtx, sxz, sy)
        if (Dir == NULL) {
            return;
        }
        scale = TERRCHAR(this).ScaleY;
        Dir->x = scale * Dir->x;
        Dir->y = scale * Dir->y;
        Dir->z = scale * Dir->z;
        ShieldMtx.m[3][0] = Dir->x + GetPos().x;
        ShieldMtx.m[3][1] = GetPos().y + Dir->y;
        ShieldMtx.m[3][2] = GetPos().z + Dir->z;
        NuVecNorm((NUVEC *)Dir, (NUVEC *)Dir);
        Dir->w = 1.0f;
    }
    if (Dir != NULL) {
        Align = *Dir;
        NuMtxAlignZ((NUMTX *)&ShieldMtx, (NUVEC *)&Align);
    }
}

// FUNCTION: BIONICLE 0x40a910
void Creature::UpdateAiPad() {
    VuVec to_move;
    float mag;

    if (ApiDead == 0 && Constracting == 0) {
        if (ForceLookAtOpponent != 0 && Opponent != NULL) {
            ai_facepos = &Opponent->ApiPos;
        }
        VuVec FootPos = GetFootPos();
        VuVec *mv = &CPad.movedir;
        to_move.x = ai_movep.x;
        to_move.y = ai_movep.y;
        to_move.z = ai_movep.z;
        *mv = to_move - FootPos;
        if (TERRCHAR(this).CanWalkOnWalls == 0 && TERRCHAR(this).ClimbWallMode == 0 && TERRCHAR(this).OnGround != 0) {
            CPad.movedir.y = 0.0f;
        }
        mag = mv->Magnitude();
        if (mag > 0.0f) {
            mv->x = 1.0f / mag * mv->x;
            mv->y = 1.0f / mag * mv->y;
            mv->z = 1.0f / mag * mv->z;
        }
        if (ai_moveradius < ai_mover) {
            CPad.speed = mag / ai_moveradius;
        } else {
            CPad.speed = mag / ai_mover;
        }
        if (CPad.speed > 1.0f) {
            CPad.speed = 1.0f;
        }
        if (ai_x1bf == 1 && CPad.speed > 0.05f) {
            CPad.speed = 0.05f;
        }
        if (ai_facepos != NULL) {
            VuVec face;
            face.x = ai_facepos->x;
            face.y = ai_facepos->y;
            face.z = ai_facepos->z;
            face.w = 1.0f;
            CPad.facedir = face - FootPos;
            VuVec *fd = &CPad.facedir;
            NuVecNorm((NUVEC *)fd, (NUVEC *)fd);
            fd->w = 1.0f;
        } else if (CPad.speed > 0.0f) {
            CPad.facedir = CPad.movedir;
        }
    }
}

// FUNCTION: BIONICLE 0x409fa0
void Creature::CheckFeetInWater(NUMTX *poiMtx) {
    VuVec ray;
    VuVec poiPos;
    VuVec hitPos;
    VuVec upOffset;
    NUMTX WorldPos;
    float tofi;
    KdTerrain *scene;
    unsigned short lastMask;
    DynoRay Ray;
    RayResult Result;

    ray.x = 0.0f;
    ray.y = -1.0f;
    ray.z = 0.0f;
    ray.w = 1.0f;
    NuMtxMul(&WorldPos, poiMtx, (NUMTX *)&TERRCHAR(this).Mtx);
    /* x, y, z copied as dwords through registers (0x409ff6-0x40a00a); w stays unset. */
    *(NUVEC *)&poiPos = *(NUVEC *)&WorldPos._30;
    upOffset = poiPos;
    upOffset.y += 2.0f;
    tofi = TERRCHAR(this).Radius + 2.5f;
    scene = SceneMgr->GetTerrain();
    if (scene != NULL) {
        lastMask = scene->GetFilterMask();
    }
    if ((lastMask & 1) != 0 && scene != NULL) {
        scene->SetFilterMask(lastMask - 1);
    }
    Ray.Normal = ray;
    /* A plain 16-byte copy (the PS2's _VUVEC), not VuVec::operator=: the original copies upOffset through three rotating
     * registers at 0x40a075-0x40a0b7. */
    *(_VUVEC *)&Ray.Origin = *(_VUVEC *)&upOffset;
    Ray.Length = tofi;
    Ray.MinTime = 0.0f;
    Ray.MaxTime = tofi;
    if (SceneMgr->Scene->RayCast(Ray, Result, (RayFlags)0, 2) != NULL) {
        NuVecScale((NUVEC *)&hitPos, (NUVEC *)&ray, Result.Tofi);
        hitPos = hitPos + upOffset;
        /* Block-scoped: the original's key2 shares a stack slot with another local (0x409fa0 frame, slot
         * with refs w r w a), which a function-scope address-taken local never does. */
        int key;
        int key2;
        key = -1;
        key2 = -1;
        if (FootWaterFx[0] != -1) {
            AddFiniteShotDebrisEffect(&key, FootWaterFx[0], (NUVEC *)&hitPos, 1);
        }
        if (FootWaterFx[1] != -1) {
            AddFiniteShotDebrisEffect(&key2, FootWaterFx[1], (NUVEC *)&hitPos, 1);
        }
        WorldPos._30 = hitPos.x;
        WorldPos._31 = hitPos.y;
        WorldPos._32 = hitPos.z;
    }
    if (scene == NULL) {
        return;
    }
    scene->SetFilterMask(lastMask);
    
}

/* The sum into a vector's x, y, z from a returned temporary (its address, not a copy). */
// FUNCTION: BIONICLE 0x407290
void Creature::GetAimDirection(VuVec &FirePos, int BulletType, float Delay, VuVec &vAimDirOut) {
    VuVec TargetPos;
    VuVec TargetVel;
    BULLETDEF *BulletDef;
    float dt;

    if (Opponent != NULL) {
        if (Opponent->m_IsPlayer != 0) {
            FPSPlayer *player = (FPSPlayer *)((char *)Opponent - 0x10);
            player->GetPredictedPosition(TargetPos, Delay, 1.0f);
            TargetVel = player->TerrChar()->Velocity;
        } else {
            TargetPos = Opponent->GetPos();
            TargetVel = Opponent->TargVel;
        }
        BulletDef = TheWeaponManager->GetBulletDef(BulletType);
        if (BulletDef != NULL && BulletDef->Speed > 0.0f) {
            vAimDirOut = TargetPos - FirePos;
            dt = vAimDirOut.Magnitude() / BulletDef->Speed;
            AddVec3(TargetPos, TargetVel * dt);
        }
        vAimDirOut = TargetPos - FirePos;
        NuVecNorm((NUVEC *)&vAimDirOut, (NUVEC *)&vAimDirOut);
        vAimDirOut.w = 1.0f;
    } else {
        vAimDirOut = -*(VuVec *)TERRCHAR(this).Mtx.m[2];
    }
}

extern "C" void DestroyAIGroup(void *group);
extern int DAT_00648c1c; /* set while the level is ending: every creature dies */

// GLOBAL: BIONICLE 0x5f99f4
static float default_mover_extra = 1.0f;

// GLOBAL: BIONICLE 0x63fd3c
float DBG_terr_sy;

// GLOBAL: BIONICLE 0x63fd40
float DBG_terr_r;

// GLOBAL: BIONICLE 0x640610
VuMtx Creature::EvalMtxBuffer[512];

extern int DAT_0063fd10; /* Creature::EvalMtxCount */

typedef char CharInstCheck_terr_r[BH_LAYOUT32((int)&((CHARINST *)0)->terr_r == 0x150) ? 1 : -1];
typedef char CharInstCheck_terr_sy[BH_LAYOUT32((int)&((CHARINST *)0)->terr_sy == 0x154) ? 1 : -1];

/* PS2: statics of creature.cpp (DRAWJOINTS and the JointBase pair are in .bss on the PC). */
// GLOBAL: BIONICLE 0x5f9a84
int LOOKJOINTS = 1;
// GLOBAL: BIONICLE 0x63fd2c
int DRAWJOINTS;
// GLOBAL: BIONICLE 0x63fd30
float JointBaseY;
// GLOBAL: BIONICLE 0x63fd34
float JointBaseX;

#define LJD ((LOOKJOINTDATA *)lookjoint->Data)

// FUNCTION: BIONICLE 0x40a210
void Creature::JointLookAt(CHARINST *i, NUMTX *WT, CREATURELOOKJOINT *lookjoint) {
    VuMtx mWT;
    NUMTX mRotY;
    NUMTX mRotX;
    VuVec LookPos;
    VuVec Axis;
    VuVec Origin;
    short AngY;
    short AngX;
    float fMag;

    mWT = *(VuMtx *)WT;
    if (DRAWJOINTS != 0) {
        Origin.x = 0.0f;
        Origin.y = 0.0f;
        Origin.z = 0.0f;
        Origin.w = 1.0f;
        NuVecMtxTransform((NUVEC *)&Origin, (NUVEC *)&Origin, (NUMTX *)&mWT);
        NuVecMtxTransform((NUVEC *)&Origin, (NUVEC *)&Origin, (NUMTX *)&TERRCHAR(this).Mtx);
        Axis.x = 1.0f;
        Axis.y = 0.0f;
        Axis.z = 0.0f;
        Axis.w = 1.0f;
        NuVecMtxTransform((NUVEC *)&Axis, (NUVEC *)&Axis, (NUMTX *)&mWT);
        NuVecMtxTransform((NUVEC *)&Axis, (NUVEC *)&Axis, (NUMTX *)&TERRCHAR(this).Mtx);
        DrawDebugLine(&Origin, &Axis, 0xff000040, 0, 2, 2500.0f);
        Axis.x = 0.0f;
        Axis.y = 1.0f;
        Axis.z = 0.0f;
        Axis.w = 1.0f;
        NuVecMtxTransform((NUVEC *)&Axis, (NUVEC *)&Axis, (NUMTX *)&mWT);
        NuVecMtxTransform((NUVEC *)&Axis, (NUVEC *)&Axis, (NUMTX *)&TERRCHAR(this).Mtx);
        DrawDebugLine(&Origin, &Axis, 0xff004000, 0, 2, 2500.0f);
        Axis.x = 0.0f;
        Axis.y = 0.0f;
        Axis.z = 1.0f;
        Axis.w = 1.0f;
        NuVecMtxTransform((NUVEC *)&Axis, (NUVEC *)&Axis, (NUMTX *)&mWT);
        NuVecMtxTransform((NUVEC *)&Axis, (NUVEC *)&Axis, (NUMTX *)&TERRCHAR(this).Mtx);
        DrawDebugLine(&Origin, &Axis, 0xff400000, 0, 2, 2500.0f);
    }
    if (ai_facepos != NULL && LOOKJOINTS != 0) {
        if (LJD->Ang > LookAng) {
            LookAng = (short)LJD->Ang;
        }
        *(NUVEC *)&LookPos = *ai_facepos;
        if (DRAWJOINTS != 0) {
            DrawDebugSphere3(&LookPos, 1.0f, NuRandInt(), 1, 2, 2500.0f);
        }
        NuVecInvMtxTransform((NUVEC *)&LookPos, (NUVEC *)&LookPos, (NUMTX *)&TERRCHAR(this).Mtx);
        NuVecInvMtxTransform((NUVEC *)&LookPos, (NUVEC *)&LookPos, (NUMTX *)&mWT);
        VU_MAGNITUDE(LookPos, fMag);
        if (DRAWJOINTS != 0) {
            Origin.x = LookPos.x;
            Origin.y = LookPos.y;
            Origin.z = LookPos.z;
            Origin.w = LookPos.w;
            NuVecMtxTransform((NUVEC *)&Origin, (NUVEC *)&Origin, (NUMTX *)&mWT);
            NuVecMtxTransform((NUVEC *)&Origin, (NUVEC *)&Origin, (NUMTX *)&TERRCHAR(this).Mtx);
            DrawDebugSphere3(&Origin, 1.0f, NuRandInt(), 1, 2, 2500.0f);
        }
        if (LJD->Type == 0) {
            AngY = (short)(int)((float)NuAtan2D(-LookPos.x, -LookPos.z) * LJD->InitialLookY);
            AngX = (short)(int)((float)NuAtan2D(LookPos.y, fMag) * LJD->InitialLookX);
            AngY += (unsigned short)((short)LJD->BaseAngY - (short)(int)(JointBaseY * -182.04445f));
            AngX += (unsigned short)((short)LJD->BaseAngX - (short)(int)(JointBaseX * -182.04445f));
            if (AngY > LJD->Ang) {
                AngY = (short)LJD->Ang;
            }
            if (AngY < -LJD->Ang) {
                AngY = -(short)LJD->Ang;
            }
            if (AngX > LJD->Ang) {
                AngX = (short)LJD->Ang;
            }
            if (AngX < -LJD->Ang) {
                AngX = -(short)LJD->Ang;
            }
            NewSeekHalfLife(&lookjoint->AngY, AngY, *LJD->InitialSeekY);
            NewSeekHalfLife(&lookjoint->AngX, AngX, *LJD->InitialSeekX);
            NuMtxSetRotationY(&mRotY, lookjoint->AngY);
            NuMtxMul(WT, &mRotY, WT);
            NuMtxSetRotationX(&mRotX, lookjoint->AngX);
            NuMtxMul(WT, &mRotX, WT);
        }
        if (LJD->Type == 1) {
            AngY = (short)(int)((float)NuAtan2D(LookPos.z, LookPos.y) * LJD->InitialLookY);
            AngX = (short)(int)((float)NuAtan2D(-LookPos.x, fMag) * LJD->InitialLookX);
            AngX += (unsigned short)((short)LJD->BaseAngX - (short)(int)(JointBaseX * -182.04445f));
            AngY += (unsigned short)((short)LJD->BaseAngY - (short)(int)(JointBaseY * -182.04445f));
            NewSeekHalfLife(&lookjoint->AngY, AngY, *LJD->InitialSeekY);
            NewSeekHalfLife(&lookjoint->AngX, AngX, *LJD->InitialSeekX);
            NuMtxSetRotationX(&mRotY, lookjoint->AngY);
            NuMtxMul(WT, &mRotY, WT);
            NuMtxSetRotationZ(&mRotX, lookjoint->AngX);
            NuMtxMul(WT, &mRotX, WT);
        }
        if (DRAWJOINTS != 0) {
            mWT = *(VuMtx *)WT;
            Origin.x = 0.0f;
            Origin.y = 0.0f;
            Origin.z = 0.0f;
            Origin.w = 1.0f;
            NuVecMtxTransform((NUVEC *)&Origin, (NUVEC *)&Origin, (NUMTX *)&mWT);
            NuVecMtxTransform((NUVEC *)&Origin, (NUVEC *)&Origin, (NUMTX *)&TERRCHAR(this).Mtx);
            Axis.x = 1.0f;
            Axis.y = 0.0f;
            Axis.z = 0.0f;
            Axis.w = 1.0f;
            NuVecMtxTransform((NUVEC *)&Axis, (NUVEC *)&Axis, (NUMTX *)&mWT);
            NuVecMtxTransform((NUVEC *)&Axis, (NUVEC *)&Axis, (NUMTX *)&TERRCHAR(this).Mtx);
            DrawDebugLine(&Origin, &Axis, 0xff0000ff, 0, 2, 2500.0f);
            Axis.x = 0.0f;
            Axis.y = 1.0f;
            Axis.z = 0.0f;
            Axis.w = 1.0f;
            NuVecMtxTransform((NUVEC *)&Axis, (NUVEC *)&Axis, (NUMTX *)&mWT);
            NuVecMtxTransform((NUVEC *)&Axis, (NUVEC *)&Axis, (NUMTX *)&TERRCHAR(this).Mtx);
            DrawDebugLine(&Origin, &Axis, 0xff00ff00, 0, 2, 2500.0f);
            Axis.x = 0.0f;
            Axis.y = 0.0f;
            Axis.z = 1.0f;
            Axis.w = 1.0f;
            NuVecMtxTransform((NUVEC *)&Axis, (NUVEC *)&Axis, (NUMTX *)&mWT);
            NuVecMtxTransform((NUVEC *)&Axis, (NUVEC *)&Axis, (NUMTX *)&TERRCHAR(this).Mtx);
            DrawDebugLine(&Origin, &Axis, 0xffff0000, 0, 2, 2500.0f);
        }
    }
}

#undef LJD

// FUNCTION: BIONICLE 0x40c060
void Creature::JointLookAtCallback(CHARINST *i, NUMTX *mtx, void *Data) {
    ((CREATURELOOKJOINT *)Data)->Owner->JointLookAt(i, mtx, (CREATURELOOKJOINT *)Data);
}

// GLOBAL: BIONICLE 0x5f9a88
short MINROTY = 0xe39;

// GLOBAL: BIONICLE 0x5f9ad0
float FRICTION_FLYING_SCALE = 0.01f;

// GLOBAL: BIONICLE 0x5f9ad4
float FRICTIONZ = 10.0f;

// GLOBAL: BIONICLE 0x5f9ad8
float FRICTIONX = 10.0f;

extern float DAT_0069a9e0;
extern float CALCPOW_0_5f;
extern float CALCPOW_0_2f;

#define RTLD CREATURE_RTL(this)

// FUNCTION: BIONICLE 0x40af80
void Creature::SetShadow(RTLDATA *RtlLights, int always) {
    VuVec pos;

    if (Game.GenFlags[0x88] != 0) {
        DAT_006517c0->SetDefaultComplexShadows();
        return;
    }
    if (Flying == 0 && !(TERRCHAR(this).Height > 2.0f)) {
        if (RtlLights->shadow_intensity >= 1.0f) {
            *(NUVEC *)&pos = RtlLights->shadow_dir;
        } else if (RtlLights->shadow_intensity != 0.0f) {
            NuVecLerp((NUVEC *)&pos, &RtlLights->shadow_dir, (NUVEC *)&DAT_006517c0->DefaultShadowLightDir, RtlLights->shadow_intensity);
            pos.Normalise();
        } else {
            pos = DAT_006517c0->DefaultShadowLightDir;
        }
        if (CharInst != NULL) {
            if (cdata->NoShadow != 0) {
                CharInst->disable_shadow = 1;
            } else {
                CharInst->disable_shadow = 0;
            }
        }
        VuVec dv = GetFootPos();

        NuCameraTransformScreenClip((NUVEC *)&dv, (NUVEC *)&dv, 1, 0);
        if (!(dv.z < 0.3f)) {
            float f;

            f = dv.x;
            *(int *)&dv.x = *(int *)&f & 0x7fffffff;
            f = dv.y;
            *(int *)&dv.y = *(int *)&f & 0x7fffffff;
            if (dv.x > dv.y) {
                dv.y = dv.x;
            }
            if (!(dv.y < 1.0f) && always == 0) {
                if (dv.y < 1.2f) {
                    float a = (1.2f - dv.y) * 5.0f;
                    NuRndrShadowDirCol((NUVEC *)&pos, (int)(a * 32.0f) << 24, DAT_006517c0->DefaultShadowFadeDist, DAT_006517c0->DefaultShadowFadeFar);
                    return;
                }
                if (CharInst != NULL) {
                    CharInst->disable_shadow = 1;
                }
                NuRndrShadowDirCol((NUVEC *)&pos, 0, DAT_006517c0->DefaultShadowFadeDist, DAT_006517c0->DefaultShadowFadeFar);
                return;
            }
            NuRndrShadowDirCol((NUVEC *)&pos, 0x20000000, DAT_006517c0->DefaultShadowFadeDist, DAT_006517c0->DefaultShadowFadeFar);
            return;
        }
    }
    if (CharInst != NULL) {
        CharInst->disable_shadow = 1;
    }
}

// FUNCTION: BIONICLE 0x40b210
void Creature::Render() {
    int HitFlash = 0;
    int TargetFlash = 0;
    NUMTL *mtlmap[32];
    int i;
    int j;

    CREATURE_TARGET(this)->NumSubTargets = 0;
    ContactDamage = NULL;
    if (CharInst != NULL && CutsceneControl == 0) {
        if (Game.LevelTime < DamageFlashTime) {
            HitFlash = 1;
            NuSpecialForceMtl(TheEffectsManager->EffectMtl[DamageFlashHits]);
        } else {
            memset(mtlmap, 0, sizeof(mtlmap));
            for (j = 0; j < cdata->NumSubTargets; j++) {
                if (HitTargets[j].Active != 0 && Game.LevelTime < HitTargets[j].FlashTime) {
                    TargetFlash = 1;
                    for (i = 0; i < cdata->SubTargets[j].NumMtlIds; i++) {
                        mtlmap[cdata->SubTargets[j].MtlIds[i]] = TheEffectsManager->EffectMtl[DamageFlashHits];
                    }
                }
            }
            if (TargetFlash != 0) {
                NuSpecialMtlMap(0x20, mtlmap);
            } else {
                rtlApplySetScale(DAT_006517c0->rtl, RTLD, (NUVEC *)&GetPos(), NULL, -1, 1.0f);
            }
        }
        if (HitFlash != 0 || TargetFlash != 0) {
            ((NUVEC *)&RTLD->amb)->x = 2.0f;
            ((NUVEC *)&RTLD->amb)->y = 2.0f;
            ((NUVEC *)&RTLD->amb)->z = 2.0f;
            RTLD->cols[0].b = 0.0f;
            RTLD->cols[0].g = 0.0f;
            RTLD->cols[0].r = 0.0f;
            RTLD->cols[1].b = 0.0f;
            RTLD->cols[1].g = 0.0f;
            RTLD->cols[1].r = 0.0f;
            RTLD->cols[2].b = 0.0f;
            RTLD->cols[2].g = 0.0f;
            RTLD->cols[2].r = 0.0f;
        }
        if (DAT_006517c0 != NULL) {
            DAT_006517c0->SetLights(&RTLD->cols[0], &RTLD->dirs[0], &RTLD->cols[1], &RTLD->dirs[1], &RTLD->cols[2], &RTLD->dirs[2], (NUVEC *)&RTLD->amb, &RTLD->specular_dir, RTLD->specular_intensity);
        }
        SetShadow(RTLD, 0);
        if (HitFlash != 0 || GlassAlpha < 1.0f) {
            charbaseRenderInst(CharInst, NULL, (NUMTX *)EvalMtxArray, &EvalLayerMask, 0);
            if (RequiresReflection != 0 && TERRCHAR(this).Height >= 0.0f) {
                NUVEC dirs[3];

                NuMemMove(dirs, RTLD->dirs, 0x24);
                dirs[0].y = dirs[0].y * -1.0f;
                dirs[1].y = dirs[1].y * -1.0f;
                dirs[2].y = dirs[2].y * -1.0f;
                DAT_006517c0->SetLights(&RTLD->cols[0], &dirs[0], &RTLD->cols[1], &dirs[1], &RTLD->cols[2], &dirs[2], (NUVEC *)&RTLD->amb, &RTLD->specular_dir, RTLD->specular_intensity);
                if (Game.GenFlags[0x49] == 0) {
                    NuRndrShadowDirCol((NUVEC *)&v000, 0, 0.0f, 0.0f);
                }
                charbaseRenderInst(CharInst, (NUMTX *)&ReflectionMtx, (NUMTX *)EvalMtxArray, &EvalLayerMask, 0);
            }
            if (HitFlash != 0) {
                NuSpecialForceMtl(NULL);
            }
        }
        if (TargetFlash != 0) {
            NuSpecialMtlMap(0, NULL);
        }
    }
    CutsceneControl = 0;
    if (Game.GenFlags[0x33] != 0 && TERRCHAR(this).Body != NULL) {
        TERRCHAR(this).Body->RenderGeoms();
    }
    if (Game.GenFlags[0x32] != 0) {
        VuVec end;
        VuVec start;

        TERRCHAR(this).Render();
        start = GetPos();
        end = PushVel;
        NuVecNorm((NUVEC *)&end, (NUVEC *)&end);
        end.w = 1.0f;
        end *= 3.0f;
        end += start;
        DrawDebugLine(&start, &end, NuRandInt(), 1, 3, 2500.0f);
    }
    if (Game.GenFlags[0x3a] != 0) {
        VuVec a;
        VuVec b;
        VuVec c;

        a = GetPos();
        c = *(VuVec *)TERRCHAR(this).Mtx.m[2] * 2.0f;
        b = GetPos() - c;
        DrawDebugLine(&a, &b, 0x80808080, 1, 3, 2500.0f);
    }
    if (Game.GenFlags[0x52] != 0) {
        VuVec p;
        int col;

        *(NUVEC *)&p = ai_movep;
        col = NuRandInt();
        DrawDebugSphere3(&p, 1.0f, col, 1, 3, 2500.0f);
    }
    if (Game.GenFlags[0x53] != 0) {
        VuVec p;
        int col;

        *(NUVEC *)&p = ai_goalp;
        col = NuRandInt();
        DrawDebugSphere3(&p, 1.0f, col, 1, 3, 2500.0f);
    }
    if (Game.GenFlags[0x3b] != 0) {
        VuVec p;
        int col;

        if (ai_locator != NULL) {
            *(NUVEC *)&p = ((AILOCATOR *)ai_locator)->pos;
        } else {
            *(NUVEC *)&p = CREATURE_LOCATOR(this)->pos;
        }
        col = NuRandInt();
        DrawDebugSphere3(&p, 1.0f, col, 1, 3, 2500.0f);
    }
    if (Game.GenFlags[0x81] != 0) {
        int col = NuRandInt();

        if (AttachedTo != NULL) {
            DrawDebugSphere3(&MTXPOS(AttachedTo->AttachedMtx), 1.0f, col, 1, 3, 2500.0f);
        }
    }
    if (Game.GenFlags[0x82] != 0) {
        int col = NuRandInt();

        DrawDebugSphere3(&MTXPOS(AttachedMtx), 1.0f, col, 1, 3, 2500.0f);
    }
    if (Game.GenFlags[0x82] != 0) {
        int col = NuRandInt();

        DrawDebugSphere3(&MTXPOS(MagnetisedMtx), 1.0f, col, 1, 3, 2500.0f);
    }
}

// FUNCTION: BIONICLE 0x40b990
void Creature::PostRender() {
    nuhgobjevalanimblendrootfn *fn;

    if (GlassMtl[0] != NULL && GlassAlpha > 0.0f && Game.LevelTime > DamageFlashTime) {
        DAT_006517c0->SetLights(&RTLD->cols[0], &RTLD->dirs[0], &RTLD->cols[1], &RTLD->dirs[1], &RTLD->cols[2], &RTLD->dirs[2], (NUVEC *)&RTLD->amb, &RTLD->specular_dir, RTLD->specular_intensity);
        fn = CharInst->rootfn;
        CharInst->rootfn = NULL;
        NuSpecialForceMtl(GlassMtl[0]);
        charbaseRenderInst(CharInst, NULL, (NUMTX *)EvalMtxArray, &EvalLayerMask, 0);
        if (GlassMtl[1] != NULL && RequiresReflection != 0) {
            NuSpecialForceMtl(GlassMtl[1]);
            if (TERRCHAR(this).Height >= 0.0f) {
                NUVEC dirs[3];

                NuMemMove(dirs, RTLD->dirs, 0x24);
                dirs[0].y = dirs[0].y * -1.0f;
                dirs[1].y = dirs[1].y * -1.0f;
                dirs[2].y = dirs[2].y * -1.0f;
                DAT_006517c0->SetLights(&RTLD->cols[0], &dirs[0], &RTLD->cols[1], &dirs[1], &RTLD->cols[2], &dirs[2], (NUVEC *)&RTLD->amb, &RTLD->specular_dir, RTLD->specular_intensity);
                if (Game.GenFlags[0x49] == 0) {
                    NuRndrShadowDirCol((NUVEC *)&v000, 0, 0.0f, 0.0f);
                }
                charbaseRenderInst(CharInst, (NUMTX *)&ReflectionMtx, (NUMTX *)EvalMtxArray, &EvalLayerMask, 0);
            }
        }
        CharInst->rootfn = fn;
        NuSpecialForceMtl(NULL);
    }
}

/* Debug text at (x, y) on a shaded background; origin 1 right-aligns, 2 centres. */
// FUNCTION: BIONICLE 0x40bb90
void DbgPrint(int x, int y, int origin, unsigned int colour, char *fmt, ...) {
    char text[1024];
    int len;
    int h;
    va_list args;

    va_start(args, fmt);
    vsprintf(text, fmt, args);
    len = (int)NuQFntPrintLenU(DAT_006524f0, text);
    va_end(args);
    switch (origin) {
    case 1:
        x = x - len;
        break;
    case 2:
        x = x - (len >> 1);
        break;
    }
    h = (int)NuQFntHeight(DAT_006524f0);
    NuRndrRect2di(x, y, len + 0x40, h, colour, numtl_defaultmtl2d);
    NuQFntSet(DAT_006524f0);
    y = y + (int)NuQFntBaseline(DAT_006524f0);
    NuQFntMove(DAT_006524f0, (float)x, (float)y, 0.0f);
    NuQFntPrintU(DAT_006524f0, text);
}

// GLOBAL: BIONICLE 0x5f9a8c
float CreatureDbgScale = 0.75f;

// FUNCTION: BIONICLE 0x40bd30
void Creature::Display() {
    int dy;
    int x;
    int y;
    char *action_name;
    VuVec LocalPos;
    VuVec Temp;

    Game.CreatureDbg = Game.GenFlags[0xc] != 0;
    NuQFntPushPrintMode(2);
    NuQFntPushCoordinateSystem((NUQFNT_CSMODE)1);
    NuQFntSet(DAT_006524f0);
    NuQFntSetScale(DAT_006524f0, CreatureDbgScale, CreatureDbgScale);
    NuQFntSetColour(DAT_006524f0, 0x80808080);
    dy = (int)NuQFntHeight(DAT_006524f0);
    if (Game.CreatureDbg != 0) {
        GameDebug.DrawEnabled = 1;
    }
    /* the default action name is set between the first two tests (the comma keeps the original's scheduling) */
    if (Game.CreatureDbg == 1 && (action_name = "None", on_screen != 0) && (ApiFlags & 0x1000) != 0 && ApiDead == 0) {
        LocalPos.x = GetPos().x;
        LocalPos.y = GetPos().y - TERRCHAR(this).RadiusOffset.y;
        LocalPos.z = GetPos().z;
        LocalPos.w = GetPos().w;
        NuCameraTransformScreen((NUVEC *)&Temp, (NUVEC *)&LocalPos, 1, 0);
        if (Temp.z > 0.3f) {
            x = (int)Temp.x << 4;
            y = (int)Temp.y << 3;
            // STRING: BIONICLE 0x5c86fc
            DbgPrint(x, y, 2, 0, "script %s", *(char **)(ai_aiscript + 8));
            y += dy;
            // STRING: BIONICLE 0x5c86f0
            DbgPrint(x, y, 2, 0, "state %s", ai_aistate->name);
            y += dy;
            if (ai_aiactionlnk != NULL && ((AIACTION_s *)ai_aiactionlnk)->actiondef != NULL) {
                action_name = ((AIACTION_s *)ai_aiactionlnk)->actiondef->name;
            }
            // STRING: BIONICLE 0x5c86e4
            DbgPrint(x, y, 2, 0, "action %s", action_name);
            y += dy;
            if (CharInst != NULL && CharInst->cur_state.group != NULL) {
                // STRING: BIONICLE 0x5c86dc
                char *locked = " LOCKED";

                if (!(CharInst->cur_state.lock_before_time > CharInst->cur_state.cycle_time)) {
                    /* "" is pooled with nufile.c's (0x5c86d9). */
                    locked = "";
                }
                // STRING: BIONICLE 0x5c86c8
                DbgPrint(x, y, 2, 0, "%s (%s)%s t:%.2f", CharInst->cd->text_base + CharInst->cur_state.group->name, CharInst->cd->text_base + CharInst->cur_state.entry->name, locked, (double)CharInst->cur_state.cycle_time);
                y += dy;
            }
            if (CharInst != NULL && CharInst->next_state.group != NULL) {
                char *locked = " LOCKED";

                if (!(CharInst->next_state.lock_before_time > CharInst->next_state.cycle_time)) {
                    locked = "";
                }
                DbgPrint(x, y, 2, 0, "%s (%s)%s t:%.2f", CharInst->cd->text_base + CharInst->next_state.group->name, CharInst->cd->text_base + CharInst->next_state.entry->name, locked, (double)CharInst->next_state.cycle_time);
                y += dy;
            }
            // STRING: BIONICLE 0x5c86b8
            DbgPrint(x, y, 2, 0, "AnimTurn %d(%d)", AnimTurn, AnimTurnPrev);
        }
    }
    NuQFntPopCoordinateSystem();
    NuQFntPopPrintMode();
}

#undef RTLD

// FUNCTION: BIONICLE 0x40ed50
void CreatureList::Render() {
    Creature *cr;

    for (cr = head; cr != NULL; cr = cr->next) {
        if ((cr->ApiFlags & 0x1000) != 0 && cr->on_screen != 0) {
            cr->Render();
        }
    }
}

// FUNCTION: BIONICLE 0x40ed80
void CreatureList::PostRender() {
    Creature *cr;

    for (cr = head; cr != NULL; cr = cr->next) {
        if ((cr->ApiFlags & 0x1000) != 0 && cr->on_screen != 0) {
            cr->PostRender();
        }
    }
}

// FUNCTION: BIONICLE 0x40edb0
void CreatureList::PostFxRender() {
    Creature *cr;

    for (cr = head; cr != NULL; cr = cr->next) {
    }
}

// FUNCTION: BIONICLE 0x40edc0
void CreatureList::Display() {
    Creature *cr;

    for (cr = head; cr != NULL; cr = cr->next) {
        cr->Display();
    }
}

// GLOBAL: BIONICLE 0x5f9a78
int FRAMECREATUREDEATHSTHRESHOLD = 9;

// GLOBAL: BIONICLE 0x5f9a7c
int FRAMECREATUREDEATHSINC = 4;

// GLOBAL: BIONICLE 0x604a98
float DAT_00604a98 = 0.1f;

// GLOBAL: BIONICLE 0x63fd28
int FORCECREBOSSMASK;

extern "C" void *SetAIMessage(void *sys, char *name, float val, void *message);
extern float DAT_00604a74;

// FUNCTION: BIONICLE 0x40d5e0
void Creature::GenerateLegoParts() {
    int i;
    DYNAMICPICKUPINIT InitPickups;
    VuMtx PickupMtx;

    for (i = 0; i < cdata->NumLegoParts; i++) {
        if (cdata->LegoParts[i].Id >= 0) {
            TheEffectsManager->AddPartDebris(cdata->LegoParts[i].Id, &GetPos());
        }
    }
    if (Game.GenFlags[0x9d] == 0 || theCreatureManager->FrameCreatureDeaths < FRAMECREATUREDEATHSTHRESHOLD) {
        VFX_Trigger(cdata->DeathVFX.Id, (NUMTX *)&TERRCHAR(this).Mtx);
        if ((RequiresReflection & 1) != 0) {
            VFX_Trigger(cdata->DeathVFX.Id, (NUMTX *)&ReflectionMtx);
        }
    }
    theCreatureManager->FrameCreatureDeaths = theCreatureManager->FrameCreatureDeaths + FRAMECREATUREDEATHSINC;
    PlaySfxById(cdata->DeathSFX.Id, (NUVEC *)&GetPos());
    memset(&InitPickups, 0, sizeof(InitPickups));
    InitPickups.Mtx = (VuMtx *)&TERRCHAR(this).Mtx;
    InitPickups.ImpScaleXZMin = 2.0f;
    InitPickups.ImpScaleXZMax = 4.0f;
    InitPickups.ImpScaleYMin = 3.0f;
    InitPickups.ImpScaleYMax = 5.0f;
    InitPickups.NumRandomLego = RandomInt(cdata->MinLegoPickups, cdata->MaxLegoPickups);
    InitPickups.BaseTime = DAT_00604a74;
    InitPickups.Radius = CREATURE_TARGET(this)->Radius;
    InitPickups.RadiusYScale = CREATURE_TARGET(this)->RadiusYScale;
    InitPickups.InstantCollect = cdata->InstantCollect;
    if (PickupLocator != NULL) {
        NuMtxCopyInline((NUMTX *)&PickupMtx, &numtx_identity);
        *(NUVEC *)&MTXPOS(PickupMtx) = ((AILOCATOR *)PickupLocator)->pos;
        MTXPOS(PickupMtx).y = MTXPOS(PickupMtx).y + 2.0f;
        InitPickups.Mtx = &PickupMtx;
    }
    if (cdata->HealthPickupChance != 0.0f) {
        if (NuRandFloat() < cdata->HealthPickupChance) {
            if (NuRandFloat() < DAT_00604a98) {
                InitPickups.NumGoldHealth = 1;
            } else {
                InitPickups.NumHealth = 1;
            }
        }
    }
    i = Constracting != 0 ? 3 : 0;
    InitPickups.NumZamorSpheres[0] = cdata->NumZamorspheres[i];
    InitPickups.NumZamorSpheres[1] = cdata->NumZamorspheres[i + 1];
    InitPickups.NumZamorSpheres[2] = cdata->NumZamorspheres[i + 2];
    /* The original loads the field once into esi, tests it, then adds (0x40d8ad, 0x40d8bf). */
    int lm = cdata->LegoMaskPickup;
    if (lm != 0) {
        InitPickups.MaskType = lm + 99;
        if (DAT_00652cbc != NULL && InitPickups.MaskType == 0x6a && DAT_006517c0->FinalBossPositionsActive != 0) {
            InitPickups.Mtx = &DAT_006517c0->FinalBossPositions[1];
            DAT_00652cbc->SetPlayerToFinalPosition();
            // STRING: BIONICLE 0x5c8714
            SetAIMessage(((GameAI *)DAT_0064dc80)->aimessagesys, "BossMaskDrop", 1.0f, NULL);
        }
    }
    if (FORCECREBOSSMASK != 0) {
        InitPickups.MaskType = 0x6a;
    }
    ThePickupManager->GenerateDynamicEllipse(&InitPickups);
}

// FUNCTION: BIONICLE 0x40abd0
void Creature::SetTargetFlyingHeight(float AbsoluteHeight) {
    AIPATHINFO_s *pi = (AIPATHINFO_s *)ai_pathinfo;
    float h = AbsoluteHeight;

    if (pi->onpath != 0) {
        AIPATHNODE_s *fromnode = &pi->path->nodes[pi->cnx->ix[pi->dir]];
        AIPATHNODE_s *tonode = &pi->path->nodes[pi->cnx->ix[pi->dir == 0]];
        float betweenratio = pi->dist;
        float minheight;
        float maxheight;
        float groundy;

        if (betweenratio < 0.0f) {
            betweenratio = 0.0f;
        } else if (betweenratio > 1.0f) {
            betweenratio = 1.0f;
        }
        minheight = betweenratio * tonode->miny + (1.0f - betweenratio) * fromnode->miny + TERRCHAR(this).RadiusVec.y;
        maxheight = betweenratio * tonode->maxy + (1.0f - betweenratio) * fromnode->maxy - TERRCHAR(this).RadiusVec.y;
        groundy = GetPos().y - TERRCHAR(this).Height + CruisingHeightBob;
        if (groundy > minheight) {
            minheight = groundy;
        }
        if (h > maxheight) {
            h = maxheight;
        }
        if (h < minheight) {
            TargetFlyingHeight = minheight;
            return;
        }
    }
    TargetFlyingHeight = h;
}

// FUNCTION: BIONICLE 0x40acf0
void Creature::SetTargetFlyingHeightAboveGround(float Height) {
    SetTargetFlyingHeight(GetPos().y - TERRCHAR(this).Height + Height);
}

/* |f| through a masked copy of its bits: the original's code in NewDefaultMove loads the bits into a
 * register, masks them and stores the copy to a second slot (NuFabs masks in place). */
static __inline float FabsCopy(float f) {
    int i;

    i = *(int *)&f & 0x7fffffff;
    return *(float *)&i;
}

// FUNCTION: BIONICLE 0x40de20
void Creature::NewDefaultMove() {
    float vy;
    short ang;
    float rate;
    float vz;
    int AnimLocked;
    VuVec LocalFaceDir;
    VuVec Target2;
    VuVec LocalMoveDir;
    VuMtx NewMtx;
    VuVec &up = *(VuVec *)NewMtx.m[1];
    VuVec Up0;
    VuVec LocalVel;
    float Speed;
    float FrictionX;
    float x;
    short DeltaY;
    float dh;
    VuVec *grav;
    float vx;

    Speed = 0.0f;
    AnimLocked = 0;
    DeltaY = 0;
    Up0.Set(0.0f, 1.0f, 0.0f);
    if (0 != Flying) {
        if (CPad.speed >= 0.05f) {
            Speed = cdata->FLYINGSPEED;
        }
    } else if (CPad.speed >= 0.65f) {
        Speed = cdata->RUNSPEED;
    } else Speed = CPad.speed >= 0.05f ? cdata->WALKSPEED : 0.0f;
    if (ai_x1bf == 2) {
        Speed = cdata->CHARGESPEED;
    }
    if (CharInst->cur_state.lock_before_time > CharInst->cur_state.cycle_time) goto locked;
    if ((CharInst->anim_flags & (1 << CData.AF_LOCKED)) != 0) {
    locked:
        AnimLocked = 1;
        Speed = 0.0f;
    } else if (Speed > 0.0f) {
        Speed = (float)m_id * 0.0078125f + Speed;
    }
    if (0 != JumpFlag) {
        TERRCHAR(this).ShouldBeOnGround = 0;
        TERRCHAR(this).OnGround = 0;
    }
    NuVecInvMtxRotate((NUVEC *)&LocalMoveDir, (NUVEC *)&CPad.movedir, (NUMTX *)&TERRCHAR(this).Mtx);
    NuVecInvMtxRotate((NUVEC *)&LocalFaceDir, (NUVEC *)&CPad.facedir, (NUMTX *)&TERRCHAR(this).Mtx);
    int LocalAng;
    LocalAng = NuAtan2D(-LocalFaceDir.x, -LocalFaceDir.z);
    if ((AnimLocked == 0 || 0 != Flying || AllowedToTurnWhilstAnimLocked != 0) && (CPad.speed > 0.0f || ai_facepos != NULL)) {
        ang = (short)LocalAng;
        if (ai_facepos != NULL && (float)LookAng > FabsCopy((float)ang) && ai_x1b9 == 0) {
            FacingGoal = ang;
        } else {
            RotY = ang;
            FacingGoal = 0;
        }
        LookAng = 0;
        if (Speed < 0.01f && ai_x1b9 == 0 && RotY <= MINROTY && RotY >= -MINROTY) {
            RotY = 0;
        }
    }
    float Turn;
    if ((AnimLocked == 0 || AllowedToTurnWhilstAnimLocked != 0) && RotY != 0) {
        Turn = (float)RotY * DAT_0069a9e0;
        if (Turn < -cdata->TURNSPEED) {
            Turn = -cdata->TURNSPEED;
        }
        if (Turn > cdata->TURNSPEED) {
            Turn = cdata->TURNSPEED;
        }
        NewSeekHalfLife(&AngVelY, Turn, CALCPOW_0_1f);
        DeltaY = (short)(int)(FRAMETIME * AngVelY);
        if ((RotY < 0 && DeltaY < RotY) || (RotY > 0 && DeltaY > RotY)) {
            AngVelY = 0.0f;
            DeltaY = RotY;
        }
        RotY = RotY - DeltaY;
    } else {
        NewSeekHalfLife(&AngVelY, 0.0f, CALCPOW_0_1f);
        DeltaY = 0;
    }
    ang = AnimTurn;
    if (ang != 0) {
        DeltaY = AnimTurnPrev - ang;
        if ((ang < 0 && (short)LocalAng < 0) || (ang > 0 && (short)LocalAng > 0)) {
            DeltaY = 0;
            RotY = 0;
        } else if (DeltaY != 0) {
            RotY = RotY - DeltaY;
        } else {
            RotY = 0;
        }
    }
    AnimTurnPrev = ang;
    AnimTurn = 0;
    if (TERRCHAR(this).CanWalkOnWalls != 0 && ContextMove == 0) {
        up = *(VuVec *)&TERRCHAR(this).Upwards;
    } else {
        up = Up0;
    }
    NuVecCross((NUVEC *)NewMtx.m[0], (NUVEC *)&up, (NUVEC *)TERRCHAR(this).Mtx.m[2]);
    NuVecNorm((NUVEC *)NewMtx.m[0], (NUVEC *)NewMtx.m[0]);
    NewMtx.m[0][3] = 1.0f;
    NuVecCross((NUVEC *)NewMtx.m[2], (NUVEC *)NewMtx.m[0], (NUVEC *)&up);
    NewMtx.m[0][3] = 0.0f;
    up.w = 0.0f;
    NewMtx.m[2][3] = 0.0f;
    NuMtxPreRotateY((NUMTX *)&NewMtx, DeltaY);
    if (0 != Flying && ApiDead == 0 && Constracting == 0) {
        if (((AIPATHINFO_s *)ai_pathinfo)->onpath != 0) {
            if (Opponent != NULL) {
                SetTargetFlyingHeight(CruisingHeight + Opponent->GetPos().y);
            } else {
                SetTargetFlyingHeightAboveGround(CruisingHeight);
            }
        } else {
            SetTargetFlyingHeight(ai_pathpos.y);
        }
        dh = TargetFlyingHeight - GetPos().y;
        if (FabsCopy(dh) > 0.05f) {
            TERRCHAR(this).ShouldBeOnGround = 0;
            TERRCHAR(this).OnGround = 0;
            NewSeekHalfLife(&TERRCHAR(this).Velocity.y, dh, CALCPOW_0_5f);
        } else {
            if (CruisingHeight == 0.0f) {
                TERRCHAR(this).ShouldBeOnGround = 1;
                TERRCHAR(this).OnGround = 1;
            }
            NewSeekHalfLife(&TERRCHAR(this).Velocity.y, 0.0f, CALCPOW_0_2f);
        }
    }
    if (0 == Flying || ApiDead != 0) {
        if (TERRCHAR(this).CanWalkOnWalls != 0 && ContextMove == 0) {
            grav = (VuVec *)&TERRCHAR(this).Upwards;
        } else {
            grav = &Up0;
        }
        VuVecScaleAccum(&TERRCHAR(this).Velocity, grav, FRAMETIME * AIGravityAccel);
    }
    float FrictionZ;
    if (Flying != 0 || (JumpFlag == 0 && TERRCHAR(this).OnGround != 0)) {
        NuVecInvMtxRotate((NUVEC *)&LocalVel, (NUVEC *)&TERRCHAR(this).Velocity, (NUMTX *)&TERRCHAR(this).Mtx);
        FrictionX = FRAMETIME * FRICTIONX;
        FrictionZ = FRICTIONZ * FRAMETIME;
        if (Flying != 0) {
            FrictionX = FrictionX * FRICTION_FLYING_SCALE;
            FrictionZ = FRICTION_FLYING_SCALE * FrictionZ;
        }
        if (LocalVel.x > FrictionX) {
            LocalVel.x = LocalVel.x - FrictionX;
        } else if (-FrictionX > LocalVel.x) {
            LocalVel.x = LocalVel.x + FrictionX;
        } else {
            LocalVel.x = 0.0f;
        }
        if (LocalVel.z > FrictionZ) {
            LocalVel.z = LocalVel.z - FrictionZ;
        } else if (-FrictionZ > LocalVel.z) {
            LocalVel.z = LocalVel.z + FrictionZ;
        } else {
            LocalVel.z = 0.0f;
        }
        Target2 = LocalMoveDir * Speed;
        rate = CALCPOW_0_5f;
        if (Flying == 0) {
            rate = CALCPOW_0_1f;
        }
        NewSeekHalfLife(&LocalVel, &Target2, rate);
        TERRCHAR(this).Velocity.z = NewMtx.m[1][2] * LocalVel.y + (NewMtx.m[0][2] * LocalVel.x + NewMtx.m[2][2] * LocalVel.z);
        TERRCHAR(this).Velocity.x = NewMtx.m[1][0] * LocalVel.y + (NewMtx.m[0][0] * LocalVel.x + NewMtx.m[2][0] * LocalVel.z);
        TERRCHAR(this).Velocity.y = NewMtx.m[1][1] * LocalVel.y + (NewMtx.m[0][1] * LocalVel.x + NewMtx.m[2][1] * LocalVel.z);
    }
    if (FallSpeedCap > 0.0f && TERRCHAR(this).Velocity.y < -FallSpeedCap) {
        TERRCHAR(this).Velocity.y = -FallSpeedCap;
    }
    /* Plain 16-byte copies through a pointer (the PS2's _VUVEC), not VuVec::operator= (0x40e605-0x40e66d). */
    *(_VUVEC *)TERRCHAR(this).Mtx.m[0] = *(_VUVEC *)NewMtx.m[0];
    *(_VUVEC *)TERRCHAR(this).Mtx.m[1] = *(_VUVEC *)NewMtx.m[1];
    *(_VUVEC *)TERRCHAR(this).Mtx.m[2] = *(_VUVEC *)NewMtx.m[2];
    VuVec Move;
    /* The three products first, as the original (0x40e670-0x40e69d): it stores FRAMETIME * Velocity.z to Move.z and
     * reloads it, rounded, before adding RootMove.z (0x40e6a3, 0x40e6bd); x and y are rounded after RootMove is added
     * (0x40e6af, 0x40e6b9). */
    Move.x = FRAMETIME * TERRCHAR(this).Velocity.x;
    Move.y = FRAMETIME * TERRCHAR(this).Velocity.y;
    Move.z = FRAMETIME * TERRCHAR(this).Velocity.z;
    Move.x = Move.x + RootMove.x;
    Move.y = Move.y + RootMove.y;
    Move.z = Move.z + RootMove.z;
    RootMove.w = 1.0f;
    RootMove.x = 0.0f;
    RootMove.y = 0.0f;
    RootMove.z = 0.0f;
    Move.x = Move.x + PushVel.x;
    Move.y = Move.y + PushVel.y;
    Move.z = Move.z + PushVel.z;
    PushVel.w = 1.0f;
    PushVel.x = 0.0f;
    PushVel.y = 0.0f;
    PushVel.z = 0.0f;
    TERRCHAR(this).TargetMove = Move;
    TERRCHAR(this).Move(NULL, NULL);
    MovePhysicsShadow(GetPos());
    NuMtxCopy((NUMTX *)&TargetMtx, (NUMTX *)&TERRCHAR(this).Mtx);
    if (cdata->TARGETHEIGHT != 0.0f) {
        /* x, z and w copied through registers around the y sum (0x40e76f-0x40e79f): a vector copy modified in y. */
        VuVec t = MTXPOS(TargetMtx);
        t.y = cdata->TARGETHEIGHT + t.y;
        MTXPOS(TargetMtx).x = t.x;
        MTXPOS(TargetMtx).y = t.y;
        MTXPOS(TargetMtx).z = t.z;
        MTXPOS(TargetMtx).w = t.w;
    }
    if (!(JumpFlag != 0 && JumpTime < Game.LevelTime && TERRCHAR(this).OnGround != 0 && Up0.x * TERRCHAR(this).Upwards.x + Up0.y * TERRCHAR(this).Upwards.y + Up0.z * TERRCHAR(this).Upwards.z > 0.9f)) {
        return;
    }
    JumpFlag = 0;
    
}

// FUNCTION: BIONICLE 0x40e820
void Creature::UpdateAnimState() {
    int i;

    if (AttachedTo != NULL) {
        CHARINST *inst = AttachedTo->CharInst;
        /* A value local for the argument (not in the PS2's list): the original has the whole name
         * (0x40e82d-0x40e83c) before it loads CharInst->cd at 0x40e83f and pushes at 0x40e845. */
        char *name = inst->cd->text_base + inst->cur_state.group->name;
        int state = charbaseFindAnimStateByDef(CharInst->cd, name);

        if (CharInst->cur_state.state != state) {
            charbaseSetAnim(CharInst, state, 0);
        }
    } else {
        int id;

        if (ApiDead != 0) {
            if (Flying != 0 && TERRCHAR(this).OnGround == 0 && DeathFallMode >= 0) {
                PushStateInl(&AnimQueue, DeathFallMode, 10, 2, 0.5f, -1);
            } else {
                PushStateInl(&AnimQueue, DeathAnimState, 10, 2, 0.5f, -1);
            }
        }
        if (Constracting != 0) {
            PushAnimInl(&AnimQueue, 0, 0x14, 2, 0.5f, -1);
        } else {
            if (Magnetised != 0 || ContextMove != 0 || (id = (this->*(*(MoveAnimFn *)cdata->MoveAnimFn))()) == -1) {
                id = 1;
            }
            PushAnimInl(&AnimQueue, AnimSet, id, 0, 0.5f, -1);
        }
    }
    AnimQueue.Process(cdata, CharInst);
    memcpy(CharInst, &RenderMtx, 0x40);
    charbaseUpdateInst(CharInst, FRAMETIME);
    InvulnerableOneFrame = 0;
    for (i = 0; i < cdata->NumLookJoints; i++) {
        if (cdata->LookJoints[i].AnimFlag < 0 || (CharInst->anim_flags & (1 << cdata->LookJoints[i].AnimFlag)) != 0) {
            charbaseRequestJoint(CharInst, cdata->LookJoints[i].JointId, (charjointfn *)Creature::JointLookAtCallback, &LookJoints[i]);
        }
    }
    if (0x200 - DAT_0063fd10 > CharInst->cd->obj->num_joints) {
        EvalMtxArray = &EvalMtxBuffer[DAT_0063fd10];
        DAT_0063fd10 += CharInst->cd->obj->num_joints;
    } else {
        EvalMtxArray = NULL;
    }
    charbaseEvalInst(CharInst, NULL, (NUMTX *)EvalMtxArray, &EvalLayerMask, 0);
    if ((Invulnerable != 0 || InvulnerableOneFrame != 0) && cdata->INVULNERABILITY >= 0) {
        NuMtxCopyInline((NUMTX *)&InvulnerableMtx, &numtx_identity);
        charbaseGetPOIMtx(CharInst, (NUMTX *)EvalMtxArray, "centre", (NUMTX *)&InvulnerableMtx);
    }
    if (DBG_terr_r != 0.0f) {
        CharInst->terr_r = DBG_terr_r;
    }
    if (DBG_terr_sy != 0.0f) {
        CharInst->terr_sy = DBG_terr_sy;
    }
    if (!(TERRCHAR(this).CanWalkOnWalls == 0 && TERRCHAR(this).ClimbWallMode == 0)) {
        TERRCHAR(this).SetRadius(CharInst->terr_r, 1.0f, 0.0f);
        CREATURE_TARGET(this)->RadiusYScale = 1.0f;
    } else {
        TERRCHAR(this).SetRadius(CharInst->terr_r, CharInst->terr_sy, 0.0f);
        CREATURE_TARGET(this)->RadiusYScale = CharInst->terr_sy;
    }
    ApiRadius = CharInst->terr_r;
    ai_mover = default_mover_extra + CharInst->terr_r;
    CPad.strafe = 0;
    if (AnimSetAuto >= 0) {
        AnimSet = AnimSetAuto;
        AnimSetAuto = -1;
    }
}

// FUNCTION: BIONICLE 0x40f6f0
int Creature::ManageAiState() {
    int remove_me = 0;
    int kill_group;
    int i;
    int j;
    char *group;

    if (DAT_00648c1c != 0) {
        ApiDead = 1;
    }
    if ((ApiFlags & 0x1000) != 0) {
        if (ApiDead != 0) {
            if (Flying == 0 || TERRCHAR(this).OnGround != 0 || DeathFallMode == -1 || DeathTime + 2.0f < Game.LevelTime) {
                if ((CharInst->cur_state.state == DeathAnimState && CharInst->cur_state.cycle_time >= DeathCycleTime) || DeathAnimState == -1 || DeathTime + 3.0f < Game.LevelTime) {
                    GenerateLegoParts();
                    if (DAT_00652cbc != NULL) {
                        if (cdata->DiffRemapIndxA >= 0 && cdata->DiffRemapIndxA < 3) {
                            DAT_00652cbc->CreatureKills[cdata->DiffRemapIndxA] = DAT_00652cbc->CreatureKills[cdata->DiffRemapIndxA] + 1;
                        }
                        DAT_00652cbc->TotalCreatureKills++;
                        if (DAT_00652cbc->CharacterSlots[DAT_00652cbc->CurrentCharacterSlot] != 13) {
                            DAT_00652cbc->CreatureWeaponKills[DAT_00652cbc->CharacterSlots[DAT_00652cbc->CurrentCharacterSlot]] = DAT_00652cbc->CreatureWeaponKills[DAT_00652cbc->CharacterSlots[DAT_00652cbc->CurrentCharacterSlot]] + 1;
                        }
                    }
                    if ((ApiFlags0 & 0x4000) != 0) {
                        if ((ApiFlags0 & 0x400) != 0) {
                            ApiFlags &= ~0x1000;
                            ai_state = 3;
                            remove_me = 1;
                        }
                    } else {
                        group = (char *)ai_group;
                        if (group != NULL) {
                            kill_group = 1;
                            for (i = 0; i < 4; i++) {
                                if (*(group + 0x81 + i * 0x34) != 0) {
                                    kill_group = 0;
                                    break;
                                }
                            }
                            if (kill_group) {
                                DestroyAIGroup(group);
                            } else {
                                for (j = 0; j < ai_group->nmembers; j++) {
                                    if (ai_group->members[j] == CREATURE_APIOBJ(this)) {
                                        *(char **)((char *)ai_group + 0xc + j * 4) = NULL;
                                    }
                                }
                            }
                        }
                        remove_me = 1;
                    }
                }
            }
        } else {
            if (TERRCHAR(this).TerrainType == 0x23 || GetPos().y < ((leveldata_s *)DAT_006509e8)->CreatureKillY) {
                GenerateLegoParts();
                DestroyImmediately = 1;
            }
        }
    }
    if (DestroyImmediately != 0) {
        // STRING: BIONICLE 0x5c8678
        if (AIScriptSetBaseScriptStateByName(&ai_base_aiscript, "OnDead") != 0) {
            AIScriptProcess(((GameAI *)DAT_0064dc80)->aisys, CREATURE_APIOBJ(this), &ai_base_aiscript, &ai_base_aiscript, FRAMETIME);
        }
        ApiFlags &= ~0x1000;
        ApiDead = 1;
        ai_state = 3;
        return 1;
    }
    return remove_me;
}

/* terrchar.cpp's row setter, for the copy of VuMtxSetRotY below. */
static __forceinline void SetRow(float *r, float x, float y, float z, float w) {
    r[0] = x;
    r[1] = y;
    r[2] = z;
    r[3] = w;
}

/* Sets a Y rotation, leaving the matrix's last column alone (terrchar.cpp's static, at
 * 0x4053d0: register arguments; a copy here, the original is not callable from outside).
 * The original's linker folded the two copies, so this one is written as terrchar.cpp's and
 * compiles to the same bytes: the last column is reloaded and stored back (0x4053fa fld [eax+0x1c],
 * 0x405400 fstp [eax+0x1c]; 0x40540d mov edx,[eax+0x2c], 0x405421 mov [eax+0x2c],ecx). */
static void VuMtxSetRotY(VuMtx *M, int a) {
    float c = NU_COS_LUT(a);
    float s = NU_SIN_LUT(a);
    M->m[0][1] = 0.0f;
    M->m[0][0] = c;
    M->m[0][2] = -s;
    SetRow(M->m[1], 0.0f, 1.0f, 0.0f, M->m[1][3]);
    SetRow(M->m[2], s, 0.0f, c, M->m[2][3]);
}

// FUNCTION: BIONICLE 0x40daf0
void Creature::UpdateTerrChar() {
    if (AttachedTo != NULL) {
        NuMtxCopy((NUMTX *)&MagnetisedMtx, (NUMTX *)&AttachedTo->AttachedMtx);
        float *row = MagnetisedMtx.m[0];
        NuVecNorm((NUVEC *)row, (NUVEC *)row);
        row[3] = 1.0f;
        row = MagnetisedMtx.m[1];
        NuVecNorm((NUVEC *)row, (NUVEC *)row);
        row[3] = 1.0f;
        row = MagnetisedMtx.m[2];
        NuVecNorm((NUVEC *)row, (NUVEC *)row);
        row[3] = 1.0f;
        NuVecMtxTransform((NUVEC *)&MagnetisedMtx.m[3][0], (NUVEC *)&TERRCHAR(this).RadiusOffset, (NUMTX *)&MagnetisedMtx);
        Magnetised = 1;
        TERRCHAR(this).OnGround = 1;
    }
    if (Magnetised != 0) {
        DefaultMoveMagnetism();
    } else {
        (this->*(*(MoveFn *)cdata->MoveFn))();
    }
    NuMtxCopy((NUMTX *)&FacingMtx, (NUMTX *)&TERRCHAR(this).Mtx);
    VuMtxSetRotY(&FacingMtx, FacingGoal);
    VuMtx *rm = &RenderMtx;
    NuMtxCopy((NUMTX *)rm, (NUMTX *)&TERRCHAR(this).Mtx);
    ((VuVec *)&rm->m[3][0])->VuVec::VuVec(GetFootPos());
    rm->m[3][3] = 1.0f;
    *(VuVec *)&RenderMtx.m[0][0] *= cdata->SCALE;
    *(VuVec *)&RenderMtx.m[1][0] *= cdata->SCALE;
    *(VuVec *)&RenderMtx.m[2][0] *= cdata->SCALE;
    *(VuVec *)&RenderMtx.m[3][0] += JitterVec;
    RenderMtx.m[0][3] = 0.0f;
    RenderMtx.m[1][3] = 0.0f;
    RenderMtx.m[2][3] = 0.0f;
    RenderMtx.m[3][3] = 1.0f;
    *(VuVec *)&AABBMin = *(VuVec *)&TERRCHAR(this).Mtx.m[3][0];
    AABBMin.x = AABBMin.x - TERRCHAR(this).RadiusVec.x;
    AABBMin.y = AABBMin.y - TERRCHAR(this).RadiusVec.y;
    AABBMin.z = AABBMin.z - TERRCHAR(this).RadiusVec.z;
    *(VuVec *)&AABBMax = *(VuVec *)&TERRCHAR(this).Mtx.m[3][0];
    AABBMax.x = AABBMax.x + TERRCHAR(this).RadiusVec.x;
    AABBMax.y = TERRCHAR(this).RadiusVec.y + AABBMax.y;
    AABBMax.z = TERRCHAR(this).RadiusVec.z + AABBMax.z;
    UpdateApiObject();
    if (cdata->YOFFSET != 0.0f) {
        RenderMtx.m[3][1] = cdata->SCALE * cdata->YOFFSET + RenderMtx.m[3][1];
    }
    if (CPad.speed > 0.0f && (TERRCHAR(this).TargetMove.z * TERRCHAR(this).TargetMove.z + TERRCHAR(this).TargetMove.y * TERRCHAR(this).TargetMove.y + TERRCHAR(this).TargetMove.x * TERRCHAR(this).TargetMove.x) / FRAMETIME < 0.25f) {
        StuckTime = FRAMETIME + StuckTime;
    } else {
        StuckTime = 0.0f;
    }
    if (DAT_0063fd38 > 0.0f) {
        StuckTime = DAT_0063fd38;
    }
}

// GLOBAL: BIONICLE 0x5f9a10
float opponent_stick_bonus = 5.0f;

/* Whether a creature at dist (direction dv from here) is inside the view cone, or heard. */
// FUNCTION: BIONICLE 0x406430
int Creature::CanSeeOpponent(Creature *other, float dist, VuVec &dv) {
    float dot;
    VuVec back = -dv;

    dot = back.x * TERRCHAR(this).Mtx.m[2][0] + back.y * TERRCHAR(this).Mtx.m[2][1] + back.z * TERRCHAR(this).Mtx.m[2][2];
    if (dist > 0.0f) {
        dot = dot / dist;
    }
    if (dot >= cdata->COSVIEWANGLE) {
        return 1;
    }
    if (dist < cdata->HEARDISTANCE && other->MadeANoise != 0) {
        return 1;
    }
    return 0;
}

struct PATHINFO24 {
    int w[6];
};

// FUNCTION: BIONICLE 0x40cc50
void Creature::ChooseOpponent() {
    unsigned __int64 known;
    Creature *other;
    unsigned __int64 bit;
    VuVec dv;
    Creature *nearest = NULL;
    Creature *others[32];
    float dist;
    float nearest_dist = 3.4028235e38f;
    int ix;
    int numothers;

    Creature *first = DAT_00652cbc != NULL ? FPSPLAYER_CREATURE(DAT_00652cbc) : NULL;
    others[0] = first;
    numothers = 1;
    if (cdata->AbilityTarget != 0) {
        for (other = theCreatureManager->m_Creatures.head; other != NULL; other = other->next) {
            if (other != this && other->cdata->AbilityTarget != 0) {
                others[numothers] = other;
                numothers++;
            }
        }
    }
    if (LastHitBy != NULL && LastHitFlag != 0) {
        if (cdata != LastHitBy->cdata && NuRandFloat() < cdata->VENGEANCE) {
            Opponent = LastHitBy;
            OpponentLockTime = Game.LevelTime + 30.0f;
            m_KnowsAbout |= (unsigned __int64)1 << LastHitBy->m_id;
        }
        LastHitFlag = 0;
    }
    SeekingVengeance = 0;
    for (ix = 0; ix < numothers; ix++) {
        if ((others[ix]->ApiFlags & 0x1000) != 0 && others[ix]->ApiDead == 0 && Constracting == 0 && (TeamId != others[ix]->TeamId || SeekingVengeance != 0 || (cdata->AbilityTarget != 0 && others[ix]->cdata->AbilityTarget != 0 && others[ix]->Constracting != 0))) {
            dist = VuVecDist((VuVec *)&TERRCHAR(this).Mtx.m[3][0], (VuVec *)&TERRCHAR(others[ix]).Mtx.m[3][0], &dv);
            bit = (unsigned __int64)1 << others[ix]->m_id;
            known = m_KnowsAbout;
            if ((m_KnowsAbout & bit) != 0) {
                if (dist >= cdata->VIEWDISTANCE) {
                    m_KnowsAbout = known & ~bit;
                } else {
                    if ((ai_flags & 0x20000) == 0 || theCreatureManager->GotLOS(this, others[ix]) != 0) {
                        OpponentLOSTime = Game.LevelTime;
                    } else if (Game.LevelTime - 15.0f > OpponentLOSTime) {
                        m_KnowsAbout = known & ~bit;
                    }
                }
            } else if (((ai_flags & 0x20000) == 0 || theCreatureManager->GotLOS(this, others[ix]) != 0) && CanSeeOpponent(others[ix], dist, dv) != 0) {
                m_KnowsAbout = known | bit;
                OpponentLOSTime = Game.LevelTime;
            }
            if ((m_KnowsAbout & ((unsigned __int64)1 << others[ix]->m_id)) != 0) {
                if ((ai_opponent == CREATURE_APIOBJ(others[ix]) ? dist - opponent_stick_bonus : dist) < nearest_dist) {
                    nearest_dist = dist;
                    nearest = others[ix];
                }
            }
        }
    }
    if (Game.ForcePlayerOpponent != 0) {
        if (DAT_00652cbc != NULL) {
            nearest = FPSPLAYER_CREATURE(DAT_00652cbc);
        } else {
            nearest = NULL;
        }
    }
    if ((!CutCameraActive(theCutSceneManager) || theCutSceneManager->m_CamPanning == 0) && nearest != NULL) {
        ai_opponent = CREATURE_APIOBJ(nearest);
        ai_opponent_rng = nearest_dist;
        ai_flags |= 0x800;
        Opponent = nearest;
        if ((theCreatureManager->m_LOSTable[m_id] & ((unsigned __int64)1 << nearest->m_id)) != 0) {
            AimTime = FRAMETIME + AimTime;
        } else {
            AimTime = 0.0f;
        }
        CREATURE_LASTSEEN(this)->pos = ((AIPACKET_s *)nearest->ApiAi)->pathpos;
#ifdef __clang__
        CREATURE_LASTSEEN(this)->pathinfo = ((AIPACKET_s *)nearest->ApiAi)->pathinfo;
#else
        *(PATHINFO24 *)CREATURE_LASTSEEN(this)->pathinfo = *(PATHINFO24 *)&((AIPACKET_s *)nearest->ApiAi)->pathinfo;
#endif
        return;
    }
    theCreatureManager->SetAttackStatus(this, 0);
    Opponent = NULL;
    ai_opponent = NULL;
    AimTime = 0.0f;
}

// GLOBAL: BIONICLE 0x5f9a1c
float shield_hit_delay = 0.5f;

/* The shield's hit effect (PS2: inlined into GenericDamage). */
// FUNCTION: BIONICLE 0x406a80
void Creature::ProcessShieldHit() {
    VuMtx ShieldMtx;

    if ((Invulnerable != 0 || InvulnerableOneFrame != 0) && cdata->INVULNERABILITY >= 0 && ShieldHitTime < Game.LevelTime && ForceShieldInvisible == 0) {
        GetShieldMtx(ShieldMtx, &LastHitVec);
        VFX_Trigger(cdata->ShieldHitVFX.Id, (NUMTX *)&ShieldMtx);
        ShieldHitTime = shield_hit_delay + Game.LevelTime;
    }
}

// GLOBAL: BIONICLE 0x5f9a64
float damage_flash_time = 0.25f;

// GLOBAL: BIONICLE 0x5f9a70
float damage_glass_off_time = 5.0f;

// GLOBAL: BIONICLE 0x5f9a74
float hit_sfx_delay = 0.25f;

#define PadRumble ((void (*)(NUPAD *, float, int, float, int))NuEmptyFolded)

// FUNCTION: BIONICLE 0x409070
int Creature::GenericDamage(int Damage, int DamageType, TargetInfo *Aggressor, SUBTARGET *sub, int Flags) {
    int DeadThisFrame = 0;
    int *HealthPntr = &Health;
    int PHealth;
    int LastHealth = Health;
    int CanDamage = ((unsigned char)~(unsigned char)Flags) & 1;
    int i;
    int count;
    float mul;
    int anim;

    BH_FILTER_DAMAGE(this, &Damage, &DamageType, Aggressor, return 0);
    if (m_IsPlayer != 0) {
        HealthPntr = &PHealth;
        PHealth = (int)DAT_00652cbc->PlayerHealth;
        TheDownloadManager->Toy.ResetIdleTimer();
    }
    if (Aggressor == NULL || Aggressor->DamageFnDataParent == NULL) {
        LastHitBy = NULL;
    } else {
        LastHitBy = (Creature *)Aggressor->DamageFnDataParent;
        LastHitVec = GetPos() - LastHitBy->GetPos();
    }
    TimeLastHit = Game.LevelTime;
    LastHitFlag = 1;
    if ((Invulnerable != 0 || InvulnerableOneFrame != 0) && cdata->INVULNERABILITY >= 0 && (DamageType & 0x80) == 0) {
        Damage = 0;
    }
    if (((DamageType & 0x20000) != 0 && m_IsPlayer == 0) || ((DamageType & 0x40000) != 0 && m_IsPlayer != 0) || ((DamageType & 0x80) != 0 && cdata->GOLDDAMAGE == 0)) {
        return 0;
    }
    if ((DamageType & 0x7f) != 0) {
        mul = 0.0f;
        count = 0;
        for (i = 0; i < 16; i++) {
            if ((DamageType & (1 << i)) != 0) {
                mul += cdata->VS_ELEMENTAL[i];
                count++;
            }
        }
        if (count > 0) {
            Damage = (int)((mul / (float)count) * Damage);
        }
    }
    if (sub != NULL) {
        Damage = (int)(sub->DamageMultiplyer * (float)Damage);
    }
    if (Damage > 0) {
        if (Game.LevelTime > NextHitTime) {
            DamageFlashTime = damage_flash_time + Game.LevelTime;
            DamageFlashHits = 0;
        }
        GlassDisabledTime = damage_glass_off_time + Game.LevelTime;
        GlassAlpha = 0.0f;
        if (m_IsPlayer != 0) {
            DAT_00652cbc->Hurt = 1;
            // STRING: BIONICLE 0x5c8690
            VFX_TriggerByName("PLAYER_HIT", (NUMTX *)&TERRCHAR(this).Mtx);
            PadRumble(jpad[0], 0.05f, 0x2d, 0.05f, 0);
            mul = TheProfile.GetToaStrengthLevel(DAT_00652cbc->CurrentCharacterSlot);
            *HealthPntr = *HealthPntr - (int)(mul * (float)Damage);
            DAT_00652cbc->SetHealth((float)*HealthPntr, 0);
            *HealthPntr = (int)DAT_00652cbc->PlayerHealth;
        } else if (CanDamage != 0) {
            *HealthPntr = *HealthPntr - Damage;
        }
        if (UnDead != 0 && *HealthPntr < 1) {
            *HealthPntr = 1;
        }
        if (*HealthPntr <= MinHealth) {
            *HealthPntr = MinHealth;
        }
        if (*HealthPntr <= 0) {
            *HealthPntr = 0;
            ApiDead = 1;
            DeadThisFrame = 1;
            DeathTime = Game.LevelTime;
            if (sub != NULL && sub->DeathAnim >= 0) {
                DeathAnimState = sub->DeathAnim;
            } else {
                GetDeathAnim(DamageType, DeathAnimState, DeathFallMode, DeathCycleTime);
                if (DeathAnimState < 0) {
                    DeathAnimState = cdata->Anims[AnimSet][10];
                }
            }
            theCreatureManager->m_SharedInfo[cdata->id].NumActive--;
            if (HasSetAttackMode != 0) {
                theCreatureManager->SetAttackStatus(this, 0);
            }
            ((GameAI *)DAT_0064dc80)->LocatorGroups->ReleaseLocator(this);
            ai_locator = NULL;
        } else if (Game.LevelTime > NextHitTime) {
            NextHitTime = Game.LevelTime + cdata->HITDELAYTIME;
            if (sub != NULL && sub->HitAnim >= 0) {
                PushStateInl(&AnimQueue, sub->HitAnim, 9, 6, 0.5f, -1);
            } else {
                anim = GetHitAnim(DamageType);
                if (anim >= 0 && IgnoreHitAnim == 0) {
                    PushStateInl(&AnimQueue, anim, 9, 6, 0.5f, -1);
                } else if (!IgnoreHitAnim) {
                    PushAnimInl(&AnimQueue, AnimSet, 9, 6, 0.5f, -1);
                }
            }
        }
        if (MaxHealth != 0 && m_IsPlayer == 0 && Boss == 0) {
            TheTargetManager->RegisterTargetDamage(CREATURE_TARGET(this), (float)LastHealth / (float)MaxHealth, (float)Health / (float)MaxHealth, 0);
        }
        if (LastHitBy != NULL && LastHitBy->MaxHealth != 0 && m_IsPlayer != 0 && LastHitBy->Boss == 0 && NuCameraClipTestSphere((NUVEC *)((VuVec *)CREATURE_TARGET(LastHitBy)->Mtx->m[3]), CREATURE_TARGET(LastHitBy)->Radius, &numtx_identity) == 0) {
            mul = (float)LastHitBy->Health / (float)LastHitBy->MaxHealth;
            TheTargetManager->RegisterTargetDamage(CREATURE_TARGET(LastHitBy), mul, mul, 0);
        }
        if (DeadThisFrame != 0) {
            /* The original loads this->cdata after the call (0x409659 call, 0x40965e mov ecx,[esi+0x20]);
             * with the call as an operand of the compare MSVC loads the pointer before it. */
            float r;
            if (sub == NULL && Resurected == 0 && (r = NuRandFloat()) < cdata->RESURECTION) {
                ApiDead = 0;
                DeadThisFrame = 0;
                Health = (int)cdata->RESURECTIONHEALTH;
                Resurected = 1;
                if (OnResurrectedEnabled == 0) {
                    goto done;
                }
                // STRING: BIONICLE 0x5c8680
                if (AIScriptSetBaseScriptStateByName(&ai_base_aiscript, "OnResurrected") != 0) {
                    AIScriptProcess(((GameAI *)DAT_0064dc80)->aisys, CREATURE_APIOBJ(this), &ai_base_aiscript, &ai_base_aiscript, FRAMETIME);
                }
            } else {
                if (OnDeadEnabled == 0) {
                    goto done;
                }
                if (AIScriptSetBaseScriptStateByName(&ai_base_aiscript, "OnDead") != 0) {
                    AIScriptProcess(((GameAI *)DAT_0064dc80)->aisys, CREATURE_APIOBJ(this), &ai_base_aiscript, &ai_base_aiscript, FRAMETIME);
                }
            }
            goto done;
        }
        if (OnHitEnabled != 0 && TimeSinceLastOnHit > MaxOnHitFrequency) {
            TimeSinceLastOnHit = 0.0f;
            // STRING: BIONICLE 0x5c8670
            if (AIScriptSetBaseScriptStateByName(&ai_base_aiscript, "OnHit") != 0) {
                AIScriptProcess(((GameAI *)DAT_0064dc80)->aisys, CREATURE_APIOBJ(this), &ai_base_aiscript, &ai_base_aiscript, FRAMETIME);
            }
        }
    }
    if (m_IsPlayer == 0) {
        if (HitSFXTime < Game.LevelTime) {
            PlaySfxById(cdata->HitSFX.Id, (NUVEC *)&GetPos());
            HitSFXTime = (NuRandFloat() + 1.0f) * hit_sfx_delay + Game.LevelTime;
        }
        ProcessShieldHit();
    }
    done:
    BH_HOOK_DAMAGE_APPLIED(this, Damage, DamageType, Aggressor, DeadThisFrame);
    return DeadThisFrame;
}

// GLOBAL: BIONICLE 0x5f9a58
float damage_to_lego = 0.16666667f;

// GLOBAL: BIONICLE 0x5f9a5c
int min_damage_lego = 1;

// GLOBAL: BIONICLE 0x5f9a60
int max_damage_lego = 10;

// GLOBAL: BIONICLE 0x604a74
float DAT_00604a74 = 8.0f;

// FUNCTION: BIONICLE 0x40d4b0
void Creature::TargetDamage(int Damage, int DamageType, int HitLocation, TargetInfo *Aggressor, int Flags, VuVec *Impulse) {
    DYNAMICPICKUPINIT InitPickups;
    int iDropAmt;

    if (m_IsPlayer == 0 || Aggressor != CREATURE_TARGET(DAT_00652cbc)) {
        if (Game.GenFlags[0x92] != 0 && m_IsPlayer == 0) {
            Damage = Damage * 4;
        }
        LastTimeDamaged = Game.LevelTime;
        if (Health > 0) {
            GenericDamage(Damage, DamageType, Aggressor, NULL, Flags);
        }
        if (DropLegoOnDamage != 0) {
            iDropAmt = (int)((float)Damage * damage_to_lego);
            if (iDropAmt < min_damage_lego) {
                iDropAmt = min_damage_lego;
            } else if (iDropAmt > max_damage_lego) {
                iDropAmt = max_damage_lego;
            }
            memset(&InitPickups, 0, sizeof(InitPickups));
            InitPickups.Mtx = (VuMtx *)&TERRCHAR(this).Mtx;
            InitPickups.NumRandomLego = iDropAmt;
            InitPickups.Radius = CREATURE_TARGET(this)->Radius;
            InitPickups.RadiusYScale = CREATURE_TARGET(this)->RadiusYScale;
            InitPickups.BaseTime = DAT_00604a74;
            InitPickups.ImpScaleXZMin = 2.0f;
            InitPickups.ImpScaleXZMax = 4.0f;
            InitPickups.ImpScaleYMin = 3.0f;
            InitPickups.ImpScaleYMax = 5.0f;
            InitPickups.InstantCollect = cdata->InstantCollect;
            ThePickupManager->GenerateDynamicEllipse(&InitPickups);
        }
    }
}

// FUNCTION: BIONICLE 0x408c90
void Creature::HitTargetDamage(HITTARGET *Hit, int Damage, int DamageType, int HitLocation, TargetInfo *Aggressor, int Flags, VuVec *Impulse) {
    char *Message;

    if ((Invulnerable != 0 || InvulnerableOneFrame != 0) && cdata->INVULNERABILITY >= 0) {
        return;
    }
    if (Hit->Enabled == 0) {
        return;
    }
    if (m_IsPlayer != 0 && Aggressor == CREATURE_TARGET(DAT_00652cbc)) {
        return;
    }
    if (Damage > Hit->Data->MaxShotDamage) {
        Damage = Hit->Data->MaxShotDamage;
    }
    if (Hit->Health > 0) {
        Hit->Health = Hit->Health - Damage;
        if (Hit->Health <= 0) {
            Hit->Health = 0;
            if (Hit->Data->MessageName != NULL) {
                Message = (char *)CheckAIMessage(((GameAI *)DAT_0064dc80)->aimessagesys, Hit->Data->MessageName, NULL);
                switch (Hit->Data->MessageMode) {
                case -1:
                    ((AIMESSAGE *)Message)->val = ((AIMESSAGE *)Message)->val - Hit->Data->MessageVal;
                    break;
                case 0:
                    ((AIMESSAGE *)Message)->val = Hit->Data->MessageVal;
                    break;
                case 1:
                    ((AIMESSAGE *)Message)->val = Hit->Data->MessageVal + ((AIMESSAGE *)Message)->val;
                    break;
                }
            }
        }
        if (Hit->Data->ScriptState != NULL && ((Hit->Health - 1) / Hit->Data->ScriptHealthDrop != (Hit->Health - 1 + Damage) / Hit->Data->ScriptHealthDrop || (Hit->Health == 0 && Damage > 0))) {
            if (AIScriptSetBaseScriptStateByName(&ai_base_aiscript, Hit->Data->ScriptState) != 0) {
                AIScriptProcess(((GameAI *)DAT_0064dc80)->aisys, CREATURE_APIOBJ(this), &ai_base_aiscript, &ai_base_aiscript, FRAMETIME);
            }
        }
    }
    Hit->FlashTime = Game.LevelTime + damage_flash_time;
}

// FUNCTION: BIONICLE 0x40ee30
void Creature::TargetDamageCallback(TargetInfo *Who, int DamageAmount, int DamageType, int SubTargetId, TargetInfo *Aggressor, int Flags, VuVec *Impulse) {
    ((Creature *)Who->DamageFnDataParent)->TargetDamage(DamageAmount, DamageType, SubTargetId, Aggressor, Flags, Impulse);
}

// FUNCTION: BIONICLE 0x40c000
void Creature::HitTargetDamageCallback(TargetInfo *Who, int DamageAmount, int DamageType, int SubTargetId, TargetInfo *Aggressor, int Flags, VuVec *Impulse) {
    HITTARGET *Hit = (HITTARGET *)Who->DamageFnDataParent;

    Hit->Owner->HitTargetDamage(Hit, DamageAmount, DamageType, SubTargetId, Aggressor, Flags, Impulse);
}

extern "C" unsigned char (*LevelCharacterTypeIDFn)(char *);
extern float CALCPOW_0_05f;

// GLOBAL: BIONICLE 0x5f99f8
int PhysicsShadowsEnabled = 1;

// GLOBAL: BIONICLE 0x63fd50
HITTARGET HitTargetBuffer[10];

// GLOBAL: BIONICLE 0x648620
COLLIDER ColliderBuffer[8];

// FUNCTION: BIONICLE 0x40ee60
Creature::Creature(int id, int isplayer) {
    NUVEC startpos;
    int i;

    if (this != NULL) {
        next = NULL;
        prev = NULL;
    }
    CREATURE_TERRCHAR(this)->TerrainCharacter::TerrainCharacter();
    AnimQueue.count = 0;
    startpos.x = 0.0f;
    startpos.y = 0.0f;
    startpos.z = 0.0f;
    m_ok = 0;
    if (isplayer != 0) {
        m_id = 0x2f;
        TeamId = 1;
    } else {
        m_id = (unsigned int)((char *)this - (char *)CreatureList::memblk) / 0xf40;
        TeamId = 0;
        if (m_id >= 0x2f) {
            return;
        }
    }
    if (0 > id) {
        return;
    }
    cdata = CData.m_CData[id];
    if (cdata == NULL) {
        return;
    }
    if (cdata->CharDef != NULL && SetCharInst() == NULL) {
        return;
    }
    ApiAi = &ai_base_aiscript;
    ApiPos = startpos;
    ApiFlags = (ApiFlags & ~4) | 0x1001;
    ApiId = (unsigned char)m_id;
    LastTimeDamaged = 0.0f;
    LastTimeTargeted = 0.0f;
    ApiOwner = this;
    ApiFlags0 = 0;
    ApiType = 0xff;
    /* RADIUS read and ApiRadius stored before PUSHPRIORITY is read, as the original (0x40ef6b-0x40ef86). */
    ApiRadius = cdata->RADIUS;
    ApiPushPriority = (short)cdata->PUSHPRIORITY * 64 + (short)m_id;
    ApiAngZ = 0;
    ai_apiobj = CREATURE_APIOBJ(this);
    ai_mover = 1.0f;
    AiIndex = 0xff;
    {
        int mask = LevelCharacterTypeIDFn(cdata->name);

        if (mask != 0xff) {
            if (mask < 0x40) {
                ai_typemask = (unsigned __int64)1 << mask;
            } else {
                ai_typemask = (unsigned __int64)-1;
            }
        }
    }
    ai_abilities = cdata->ABILITIES;
    rtlResetEx(CREATURE_RTL(this), 1);
    RootAnimState[0] = -1;
    RootAnimState[1] = -1;
    DeathFallMode = -1;
    DeathAnimState = -1;
    if (PhysicsShadowsEnabled != 0) {
        CreatePhysicsShadow();
    }
    TERRCHAR(this).Initialise(this, 40.0f, 1.0f, 1.0f, 1);
    TERRCHAR(this).Reset(0);
    TERRCHAR(this).TargetMove = *(VuVec *)&v000;
    NuMtxCopy((NUMTX *)&TERRCHAR(this).Mtx, &numtx_identity);
    TERRCHAR(this).EdgeCollision = cdata->EDGECOLLISION;
    TERRCHAR(this).UpSeekSpeed = CALCPOW_0_05f;
    TERRCHAR(this).ParentCreature = this;
    TERRCHAR(this).CreatureCollision = 1;
    TERRCHAR(this).TerrainMode = cdata->TERRAINMODE;
    LookJoints[0].Owner = this;
    LookJoints[1].Owner = this;
    LookJoints[1].Data = &cdata->LookJoints[1];
    LookJoints[0].Data = &cdata->LookJoints[0];
    LookJoints[2].Owner = this;
    LookJoints[2].Data = &cdata->LookJoints[2];
    LookJoints[3].Owner = this;
    LookJoints[3].Data = &cdata->LookJoints[3];
    TargVel = *(VuVec *)&v000;
    CREATURE_TARGET(this)->Velocity = &TargVel;
    CREATURE_TARGET(this)->Radius = 1.0f;
    CREATURE_TARGET(this)->RadiusSqr = 1.0f;
    CREATURE_TARGET(this)->RadiusYScale = 1.0f;
    CREATURE_TARGET(this)->Creature = (isplayer == 0);
    if (cdata->TARGETHEIGHT == 0.0f) {
        CREATURE_TARGET(this)->Mtx = (VuMtx *)&TERRCHAR(this).Mtx;
    } else {
        CREATURE_TARGET(this)->Mtx = &TargetMtx;
    }
    CREATURE_TARGET(this)->Min = (VuVec *)&AABBMin;
    CREATURE_TARGET(this)->Max = (VuVec *)&AABBMax;
    CREATURE_TARGET(this)->Lockable = 1;
    CREATURE_TARGET(this)->Targetable = 1;
    CREATURE_TARGET(this)->HighPriority = 1;
    CREATURE_TARGET(this)->DamageFn = Creature::TargetDamageCallback;
    CREATURE_TARGET(this)->DamageFnDataParent = this;
    CREATURE_TARGET(this)->type = 1;
    CREATURE_TARGET(this)->AbilityTarget = cdata->AbilityTarget;
    if (0 != cdata->AbilityTarget) {
        CREATURE_TARGET(this)->Lockable = 0;
        CREATURE_TARGET(this)->LowPriority = 1;
        CREATURE_TARGET(this)->Critter = 1;
        CREATURE_TARGET(this)->MaxTargetRange = 20.0f;
    }
    if (cdata->SubTargets != NULL) {
        HitTargets = HitTargetBuffer;
        HitTargetBufferUsed = 1;
        for (i = 0; i < cdata->NumSubTargets; i++) {
            HitTargets[i].Owner = this;
            HitTargets[i].Data = &cdata->SubTargets[i];
            HitTargets[i].Health = cdata->SubTargets[i].InitialHealth;
            HitTargets[i].Enabled = 1;
            HitTargets[i].FlashTime = 0.0f;
            HITTARGET_TARGET(&HitTargets[i])->Radius = cdata->SubTargets[i].Radius;
            HITTARGET_TARGET(&HitTargets[i])->RadiusSqr = CREATURE_TARGET(this)->Radius * CREATURE_TARGET(this)->Radius;
            HITTARGET_TARGET(&HitTargets[i])->RadiusYScale = cdata->SubTargets[0].YScale;
            HITTARGET_TARGET(&HitTargets[i])->Creature = 1;
            HITTARGET_TARGET(&HitTargets[i])->Mtx = &HitTargets[i].Mtx;
            HITTARGET_TARGET(&HitTargets[i])->Min = &HitTargets[i].AABBMin;
            HITTARGET_TARGET(&HitTargets[i])->Max = &HitTargets[i].AABBMax;
            HITTARGET_TARGET(&HitTargets[i])->Lockable = 1;
            HITTARGET_TARGET(&HitTargets[i])->Targetable = 1;
            HITTARGET_TARGET(&HitTargets[i])->HighPriority = 1;
            HITTARGET_TARGET(&HitTargets[i])->DamageFn = Creature::HitTargetDamageCallback;
            HITTARGET_TARGET(&HitTargets[i])->DamageFnDataParent = &HitTargets[i];
            HITTARGET_TARGET(&HitTargets[i])->type = 5;
        }
    }
    if (cdata->ColliderData != NULL) {
        ColliderBufferUsed = 1;
        Colliders = ColliderBuffer;
        for (i = 0; i < cdata->NumColliderData; i++) {
            Colliders[i].Owner = this;
            Colliders[i].Data = &cdata->ColliderData[i];
            Colliders[i].Enabled = 1;
            Colliders[i].Active = 0;
        }
    }
    if (isplayer != 0) {
        CREATURE_TARGET(this)->LowPriority = 1;
        CREATURE_TARGET(this)->type = 2;
    }
    /* HEALTH read before the flag-word stores, and DropLegoOnDamage read before Magnetised is cleared, as the original
     * (0x40f460-0x40f4b0: Magnetised is cleared in the one store after that read). */
    MaxHealth = Health = cdata->HEALTH;
    NoShockwaveImpulse = cdata->NoShockwaveImpulse;
    DropLegoOnDamage = cdata->DropLegoOnDamage;
    Magnetised = 0;
    WasMagnetised = 0;
    Targetable = 1;
    Pushable = 1;
    OnResurrectedEnabled = 1;
    OnDeadEnabled = 1;
    OnHitEnabled = 1;
    TimeSinceLastOnHit = 0.0f;
    MaxOnHitFrequency = 0.0f;
    AIGravityAccel = -19.6f;
    CruisingHeight = 4.0f;
    CruisingHeightBob = 0.25f;
    // STRING: BIONICLE 0x5c8758
    FootWaterFx[0] = LookupDebrisEffectPage("NME_WATERSPLASH", 0);
    // STRING: BIONICLE 0x5c8748
    FootWaterFx[1] = LookupDebrisEffectPage("WATER_RIPPLES", 0);
    FrozenVFX = -1;
    ShieldVfxHandle = -1;
    ShieldHitVfxHandle = -1;
    ForceGlassOn = 0;
    ForceGlassOff = 0;
    ForceLookAtOpponent = 0;
    m_ok = 1;
    ShowHealthTimer = 0.0f;
    SpeedOverride = 0.0f;
    
}
