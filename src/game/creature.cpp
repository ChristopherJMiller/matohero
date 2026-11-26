#include "creature.h"

extern "C" {
#include "nustring.h"
#include "nurand.h"
#include "folded.h"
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
#include "target.h"
#include "support.h"
#include "WeaponManager.h"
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

extern TargetManager *TheTargetManager;
struct VuVecData;
extern VuVecData v000;
extern "C" void AISysGetCharacterPathPos(void *aisys, void *apiobj, void *ai, int numchecks, int ground);
extern WeaponManager *TheWeaponManager;
extern "C" void AISysProcessCharacter(void *aisys, void *apiobj, void *ai, int ground, float _FRAMETIME, int move_3d, int full_process);
extern int *DAT_0064dc44; /* the front end */
#define DrawDebugSphere3 ((void (*)(VuVec *, float, int, int, int, float))NuEmptyFolded)
struct TERRCOLLIDER;
void AddTerrCollider(TERRCOLLIDER *Collider);

extern CreatureData CData;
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

// FUNCTION: BIONICLE 0x4058d0
VuVec Creature::GetFootPos() {
    VuVec r;
    VuVec v = -TERRCHAR(this).RadiusOffset;

    NuVecMtxTransform((NUVEC *)&r, (NUVEC *)&v, (NUMTX *)&TERRCHAR(this).Mtx);
    return r;
}

// FUNCTION: BIONICLE 0x405980
void Creature::GetFootMtx(VuMtx *Mtx) {
    NuMtxCopy((NUMTX *)Mtx, (NUMTX *)&TERRCHAR(this).Mtx);
    *(VuVec *)&Mtx->m[3][0] = GetFootPos();
    Mtx->m[3][3] = 1.0f;
}

// FUNCTION: BIONICLE 0x4059b0
int Creature::IsInvulnerable() {
    if ((Invulnerable != 0 || InvulnerableOneFrame != 0) && cdata->INVULNERABILITY >= 0) {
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
    int removed;

    for (i = 0, removed = 0; i < count; i++) {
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

// FUNCTION: BIONICLE 0x409000
void Creature::UpdateColliders() {
    int i;

    for (i = 0; i < cdata->NumColliderData; i++) {
        COLLIDER *c = &Colliders[i];
        if (c->Active != 0) {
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
            TheTargetManager->RegisterTargetDamage((TargetInfo *)Target, HealthValue, HealthValue, 0);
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
    VuVec vDir = VelIn;
    int retMoveDir;
    float dp;
    float fDot;

    if (speed != 0.0f) {
        vDir *= 1.0f / speed;
    }
    retMoveDir = 0;
    if (speed >= 0.05f || CPad.speed >= 0.05f) {
        vDir.y = 0.0f;
        NuVecNorm((NUVEC *)&vDir, (NUVEC *)&vDir);
        fDot = vDir.z * TERRCHAR(this).Mtx.m[2][2] + vDir.y * TERRCHAR(this).Mtx.m[2][1] + vDir.x * TERRCHAR(this).Mtx.m[2][0];
        if (CPad.strafe != 0) {
            if (fDot >= -0.70710677f) {
                if (fDot > 0.70710677f) {
                    return 2;
                }
                dp = vDir.z * TERRCHAR(this).Mtx.m[0][2] + vDir.y * TERRCHAR(this).Mtx.m[0][1] + vDir.x * TERRCHAR(this).Mtx.m[0][0];
                if (dp > 0.0f) {
                    return 3;
                }
                return 4;
            }
            return 1;
        } else {
            if (fDot >= 0.0f) {
                return 2;
            }
            return 1;
        }
    }
    return retMoveDir;
}

// FUNCTION: BIONICLE 0x406b10
void Creature::UpdateShield() {
    VuMtx ShieldMtx;
    int ShieldOn;
    VuVec to_opponent;
    VuVec *Dir;

    if ((Invulnerable == 0 && InvulnerableOneFrame == 0) || cdata->INVULNERABILITY < 0 || ForceShieldInvisible != 0) {
        ShieldOn = 0;
    } else {
        ShieldOn = 1;
    }
    if ((theCutSceneManager == NULL || (theCutSceneManager->Field0a0 == 0 && theCutSceneManager->Field0a4 == NULL)) && ShieldOn != 0) {
        if (ShieldVfxHandle == -1 && cdata->ShieldVfxId >= 0) {
            ShieldVfxHandle = VFX_Trigger(cdata->ShieldVfxId, (NUMTX *)&ShieldMtx);
        }
        if (ShieldVfxHandle >= 0) {
            if (Opponent == NULL) {
                Dir = NULL;
            } else {
                float *om = *(float **)((char *)Opponent + 0x8b0);
                to_opponent = *(VuVec *)(om + 12);
                to_opponent.x = to_opponent.x - TargetMtxPos.x;
                to_opponent.z = to_opponent.z - TargetMtxPos.z;
                to_opponent.y = 0.0f;
                NuVecNorm((NUVEC *)&to_opponent, (NUVEC *)&to_opponent);
                Dir = &to_opponent;
                to_opponent.w = 1.0f;
            }
            GetShieldMtx(ShieldMtx, Dir);
            VFX_UpdateMtx(ShieldVfxHandle, (NUMTX *)&ShieldMtx);
            if (VFX_IsPlaying(ShieldVfxHandle) == 0) {
                VFX_Release(ShieldVfxHandle);
                ShieldVfxHandle = VFX_Trigger(cdata->ShieldVfxId, (NUMTX *)&ShieldMtx);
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
                AISysProcessCharacter(*(void **)(DAT_0064dc80 + 0x10), (char *)this + 0x28, (char *)this + 0xa8, 1, FRAMETIME, 1, 1);
                UpdateHiddenNode();
                ChooseOpponent();
                if ((*(unsigned char *)((char *)this + 0x1fa) & 1) == 0) {
                    OffPathTime = FRAMETIME + OffPathTime;
                } else {
                    OffPathTime = 0.0f;
                }
                TimeSinceLastOnHit = FRAMETIME + TimeSinceLastOnHit;
                if (*(char **)((char *)DAT_00652cbc + 0x1410) == (char *)Target) {
                    TimeLastTargeted = DAT_0064ebb4;
                    if (*(int *)((char *)DAT_00652cbc + 0x146c) != 0) {
                        TimeLastShotAt = DAT_0064ebb4;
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
        ((TargetInfo *)Target)->Lockable = 1;
        ((TargetInfo *)Target)->Targetable = 1;
    } else {
        ((TargetInfo *)Target)->Lockable = 0;
        ((TargetInfo *)Target)->Targetable = 0;
    }
    {
        int inv;

        if ((Invulnerable != 0 || InvulnerableOneFrame != 0) && cdata->INVULNERABILITY >= 0) {
            inv = 1;
        } else {
            inv = 0;
        }
        ((TargetInfo *)Target)->ForceWeaponReflect = inv;
    }
    if (TheTargetManager != NULL && HitTargets == NULL) {
        TheTargetManager->RegisterTarget((TargetInfo *)Target);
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

// FUNCTION: BIONICLE 0x40c080
CHARINST *Creature::SetCharInst() {
    if (cdata->CharDef != NULL) {
        CharInst = charbaseAllocInstByCharDef((CHARDEF *)cdata->CharDef);
        if (CharInst != NULL) {
            CharInst->rootfn = (nuhgobjevalanimblendrootfn *)EvalAnimRootCallback;
            CharInst->rootdata = this;
            CharInst->poi_channel_data = this;
            CharInst->sem_data = this;
            AnimQueue.PushRaw(0, AnimSet, 1, 0, 0.5f, DAT_005f9d10[1].priority);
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
    CPad.movedir.x = 0.0f;
    CPad.movedir.y = 0.0f;
    CPad.movedir.z = 0.0f;
    CPad.movedir.w = 1.0f;
    CPad.speed = 0.0f;
    CPad.attacks = 0;
    RequiresReflection = 0;
    MadeANoise = 0;
    RenderMtx = TERRCHAR(this).Mtx;
    *(VuVec *)&RenderMtx.m[3][0] = GetFootPos();
    RenderMtx.m[3][3] = 1.0f;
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
    *(VuVec *)&AABBMax += TERRCHAR(this).RadiusVec;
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
        *(VuVec *)&RenderMtx.m[3][0] += JitterVec;
    }
    if (DAT_006517c0->GetReflectionMtx(*(VuVec *)&TERRCHAR(this).Mtx.m[3][0], RenderMtx, ReflectionMtx) != 0) {
        RequiresReflection = 1;
    }
    TERRCHAR(this).RequiresHeight = RequiresHeight;
    if (Invulnerable != 0 && InvulnerableTime < DAT_0064ebb4 && InvulnerableTime > 0.0f) {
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
        return DAT_005f9d10[id].priority;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x406cb0
void Creature::UpdateJump() {
    VuVec pos;
    int MoveDirection;
    int anim;

    if (CPad.jump != 0) {
        *(NUVEC *)&pos = ai_movep;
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

    if (CPad.defend != 0) {
        AnimQueue.PushRaw(0, AnimSet, 8, 2, 0.5f, AnimPriority(8));
    }
    CPad.defend = 0;
    if (TheWeaponManager != NULL && CPad.attacks != 0) {
        for (i = 0; i < 8; i++) {
            if ((CPad.attacks & (1 << i)) != 0 && cdata->Attacks[i].Fn[0] != 0) {
                if (cdata->Attacks[i].AnimSet >= 0) {
                    AnimSetAuto = AnimSet;
                    AnimSet = cdata->Attacks[i].AnimSet;
                } else if (cdata->Attacks[i].Anim >= 0) {
                    AnimQueue.PushRaw(1, 0, cdata->Attacks[i].Anim, 0, 10.0f, AnimPriority(11));
                } else {
                    AttackInfo[i].Attack = 1;
                    AttackInfo[i].Initialise = 1;
                }
            }
        }
    }
    CPad.attacks = 0;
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
            total += cdata->HitAnims[i].Weight;
            HitAnims[count] = &cdata->HitAnims[i];
            count++;
        }
    }
    if (count > 0) {
        total = 1.0f / total;
        rnd = NuRandFloat();
        val = 1.0f;
        for (i = 0; i < count; i++) {
            val -= total * HitAnims[i]->Weight;
            if (val < rnd) {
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
    int add;
    int count = 0;

    fallanim = -1;
    deathanim = -1;
    for (i = 0; i < cdata->NumDeathAnims; i++) {
        add = 1;
        if (cdata->DeathAnims[i].DamageFlags != 0 && (flags & cdata->DeathAnims[i].DamageFlags) == 0) {
            add = 0;
        }
        if ((cdata->DeathAnims[i].AnimSet < 0 || cdata->DeathAnims[i].AnimSet == AnimSet) && add) {
            total += cdata->DeathAnims[i].Weight;
            DeathAnims[count] = &cdata->DeathAnims[i];
            count++;
        }
    }
    if (count > 0) {
        total = 1.0f / total;
        rnd = NuRandFloat();
        val = 1.0f;
        for (i = 0; i < count; i++) {
            val -= total * DeathAnims[i]->Weight;
            if (val < rnd) {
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
    AISysGetCharacterPathPos(*(void **)(DAT_0064dc80 + 0x10), (char *)this + 0x28, (char *)this + 0xa8, 255, 1);
    ApiPos = *(NUVEC *)&TERRCHAR(this).Mtx.m[3][0];
    ApiAngY = Facing;
    AiLocatorPos = *(NUVEC *)&TERRCHAR(this).Mtx.m[3][0];
    UpdateApiObject();
    if (TheTargetManager != NULL) {
        TheTargetManager->RegisterTarget((TargetInfo *)Target);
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
