/* The attack function pointer type, formed while Creature is incomplete (16 bytes, as in
 * creaturedata.cpp's tables). */
struct Creature;
struct ATTACKINFO;
struct CREATUREATTACKDATA;
typedef void (Creature::*AttackFn)(ATTACKINFO *Info, CREATUREATTACKDATA *Data, int Flags);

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
#include "creaturemgr.h"
#include "scenemgr.h"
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

// GLOBAL: BIONICLE 0x63fd18
Creature *CurrentBoss;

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
        room_id = NuPortalWhichRoom(*(NUGSCN **)(DAT_006509e8 + 0xc), (NUVEC *)((char *)this + 0x3c));
    }
    if (room_id >= 0) {
        if (cr_portal != 0) {
            if (NuPortalClipTest(*(NUGSCN **)(DAT_006509e8 + 0xc), (NUVEC *)((char *)this + 0x3c), *(float *)((char *)this + 0x38), room_id & 0xffff) == 0) {
                on_screen = 0;
            }
        } else if (room_id < Game.NumPortalRooms) {
            on_screen = (int)Game.PortalRoomList[room_id];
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
        if ((Game.LevelTime <= KAMDAMTIME2 + LastTimeDamaged || Game.LevelTime <= KAMTARTIME2 + LastTimeTargeted) && TargetMightBeTargetable((TargetInfo *)Target) != 0) {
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
        if (ShieldVfxHandle == -1 && cdata->ShieldVFX.Id >= 0) {
            ShieldVfxHandle = VFX_Trigger(cdata->ShieldVFX.Id, (NUMTX *)&ShieldMtx);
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
                    TimeLastTargeted = Game.LevelTime;
                    if (*(int *)((char *)DAT_00652cbc + 0x146c) != 0) {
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
            AnimQueue.PushRaw(0, AnimSet, 1, 0, 0.5f, CreatureData::m_Anims[1].priority);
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
        if (Game.GenFlags[0x7b] != 0) {
            frozen = *(int *)((char *)DAT_00652cbc + 0x1164);
        } else {
            frozen = *(int *)((char *)DAT_006517c0 + 0x21d4);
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

/* ---- part 3 ---- */

extern "C" void *CheckAIMessage(void *sys, char *name, void *message);

// GLOBAL: BIONICLE 0x5f9a80
float SHOW_HEALTH_TIME = 1.0f;

// FUNCTION: BIONICLE 0x405430
static void VuMtxMul(VuMtx *out, VuMtx *a, VuMtx *b) {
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
            VuVec dir = *(VuVec *)((char *)Opponent + 0x6d0) - *(VuVec *)(m.m[3]);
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
    char *message = (char *)CheckAIMessage(*(void **)(DAT_0064dc80 + 0x1564), data->name, NULL);

    if (message != NULL) {
        *(float *)(message + 0x28) = data->value + *(float *)(message + 0x28);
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
        if (HiddenNode != NULL && (((unsigned char *)HiddenNode)[0x29] & 2) == 0) {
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

// FUNCTION: BIONICLE 0x4141a0
int Creature::RoodakaMoveAnim() {
    if (CPad.strafe != 0) {
        VuMtx &m = *(VuMtx *)&TERRCHAR(this).Mtx;
        float dot = CPad.movedir.x * m.m[0][0] + CPad.movedir.z * m.m[0][2] + m.m[0][1] * 0.0f;

        if (dot > 0.0f) {
            return 6;
        }
        return 7;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x409880
void Creature::EvalAnimRoot(NUMTX *mtx, NUVEC *_t0, NUVEC *_t1, NUVEC *loc_off, float blend) {
    NUVEC RootDelta[2];
    NUVEC trans[2];

    trans[0] = CharInst->cur_state.root_trans;
    trans[1] = CharInst->next_state.root_trans;

    if (CharInst->cur_state.state != -1 && CharInst->cur_state.entry->track_root != 0) {
        if (RootAnimTime[0] > CharInst->cur_state.time || RootAnimState[0] != CharInst->cur_state.state) {
            RootOldPos[0].x = trans[0].x;
            RootOldPos[0].y = trans[0].y;
            RootOldPos[0].z = trans[0].z;
            RootOldPos[0].w = 1.0f;
            RootAnimState[0] = CharInst->cur_state.state;
        }
        RootDelta[0].x = trans[0].x - RootOldPos[0].x;
        RootDelta[0].y = 0.0f;
        RootDelta[0].z = trans[0].z - RootOldPos[0].z;
        RootOldPos[0].x = trans[0].x;
        RootOldPos[0].y = trans[0].y;
        RootOldPos[0].z = trans[0].z;
        RootOldPos[0].w = 1.0f;
        RootAnimTime[0] = CharInst->cur_state.time;
    } else {
        RootDelta[0] = nuvec_zero;
        RootAnimTime[0] = 3.4028235e38f;
    }
    if (CharInst->next_state.state != -1 && CharInst->next_state.entry->track_root != 0) {
        if (RootAnimTime[1] > CharInst->next_state.time || RootAnimState[1] != CharInst->next_state.state) {
            RootOldPos[1].x = trans[1].x;
            RootOldPos[1].y = trans[1].y;
            RootOldPos[1].z = trans[1].z;
            RootOldPos[1].w = 1.0f;
            RootAnimState[1] = CharInst->next_state.state;
        }
        RootDelta[1].x = trans[1].x - RootOldPos[1].x;
        RootDelta[1].y = 0.0f;
        RootDelta[1].z = trans[1].z - RootOldPos[1].z;
        RootOldPos[1].x = trans[1].x;
        RootOldPos[1].y = trans[1].y;
        RootOldPos[1].z = trans[1].z;
        RootOldPos[1].w = 1.0f;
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
    int i;
    int on;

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
                        GlassMtl[i]->sort_pri = (i != 0) - 1 & 10;
                        GlassMtl[i]->diffuse.r = cdata->GlassColR;
                        GlassMtl[i]->diffuse.g = cdata->GlassColG;
                        GlassMtl[i]->diffuse.b = cdata->GlassColB;
                        GlassMtl[i]->desc[(0xcc - 0xb8) / 4] = ((((int)(cdata->GlassColB * 255.0f) | 0xffffff00) << 8 | ((int)(cdata->GlassColG * 255.0f) & 0xff)) << 8) | ((int)(cdata->GlassColR * 255.0f) & 0xff);
                        NuMtlGetVariant(GlassMtl[i], GlassMtl[i]->shader_flags | 0x20)->desc[(0xcc - 0xb8) / 4] = GlassMtl[i]->desc[(0xcc - 0xb8) / 4];
                        NuMtlUpdate(GlassMtl[i]);
                    }
                    GlassAlpha = 0.0f;
                }
                if (GlassMtl[i] != NULL) {
                    if (GlassAlpha < 1.0f) {
                        if (i == 0) {
                            GlassAlpha = 1.0f / cdata->GlassFadeTime * FRAMETIME + GlassAlpha;
                        }
                        if (1.0f < GlassAlpha) {
                            GlassAlpha = 1.0f;
                        }
                        GlassMtl[i]->alpha = GlassAlpha;
                        GlassMtl[i]->power = GlassAlpha * 0.0625f;
                        NuMtlGetVariant(GlassMtl[i], GlassMtl[i]->shader_flags | 0x20)->power = GlassMtl[i]->power;
                        NuMtlUpdate(GlassMtl[i]);
                    }
                }
            }
            return;
        }
        for (i = 0; i < 2; i++) {
            if (0.0f < GlassAlpha) {
                if (i == 0) {
                    GlassAlpha = GlassAlpha - 1.0f / cdata->GlassFadeTime * FRAMETIME;
                }
                if (GlassMtl[i] != NULL) {
                    if (GlassAlpha > 0.0f) {
                        GlassMtl[i]->alpha = GlassAlpha;
                        GlassMtl[i]->power = GlassAlpha * 0.0625f;
                        NuMtlGetVariant(GlassMtl[i], GlassMtl[i]->shader_flags | 0x20)->power = GlassMtl[i]->power;
                        NuMtlUpdate(GlassMtl[i]);
                    } else {
                        theCreatureManager->ReleaseGlassMtl(GlassMtl[i]);
                        GlassMtl[i] = NULL;
                        GlassAlpha = 0.0f;
                    }
                }
            }
        }
    }
}

// GLOBAL: BIONICLE 0x5f9a68
float BossHaloX = 2.0f;

// GLOBAL: BIONICLE 0x5f9a6c
float BossHaloY = 2.0f;

// FUNCTION: BIONICLE 0x408de0
void Creature::UpdateHitTargets() {
    HITTARGET *active_hit;
    int active_hit_count = 0;
    int i;

    for (i = 0; i < cdata->NumSubTargets; i++) {
        HITTARGET *hit = &HitTargets[i];

        if (hit->Active != 0 && hit->Enabled != 0) {
            ((TargetInfo *)hit->Target)->Radius = hit->Data->Radius;
            ((TargetInfo *)hit->Target)->RadiusSqr = ((TargetInfo *)Target)->Radius * ((TargetInfo *)Target)->Radius;
            ((TargetInfo *)hit->Target)->RadiusYScale = hit->Data->YScale;
            VuMtxMul(&hit->Mtx, &hit->Mtx, &RenderMtx);
            hit->AABBMin = *(VuVec *)hit->Mtx.m[3] - TERRCHAR(this).RadiusVec;
            hit->AABBMax = TERRCHAR(this).RadiusVec + *(VuVec *)hit->Mtx.m[3];
            if (TheTargetManager != NULL) {
                TheTargetManager->RegisterTarget((TargetInfo *)hit->Target);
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

extern float DAT_0069a9e0; /* ONEOVERFRAMETIME */
extern float CALCPOW_0_1f;

__inline int Creature::IsFrozenInline() {
    int frozen = 0;

    if (cdata->GOLDFREEZE != 0) {
        if (Game.GenFlags[0x7b] != 0) {
            frozen = *(int *)((char *)DAT_00652cbc + 0x1164);
        } else {
            frozen = *(int *)((char *)DAT_006517c0 + 0x21d4);
        }
    }
    if (Game.GenFlags[0x7c] != 0) {
        frozen = 1;
    }
    return frozen;
}

// FUNCTION: BIONICLE 0x40cab0
void Creature::UpdateTargVel() {
    VuVec Vel;
    VuVec v;

    if (IsFrozenInline() != 0) {
        TargVel.x = 0.0f;
        TargVel.y = 0.0f;
        TargVel.z = 0.0f;
        TargVel.w = 1.0f;
    } else {
        v = GetPos() - TERRCHAR(this).OldPos;
        Vel.x = DAT_0069a9e0 * v.x;
        Vel.y = DAT_0069a9e0 * v.y;
        Vel.z = DAT_0069a9e0 * v.z;
        NewSeekHalfLife(&TargVel, &Vel, CALCPOW_0_1f);
    }
}

// GLOBAL: BIONICLE 0x5f9a38
float CreatureHaloX = 0.5f;

// GLOBAL: BIONICLE 0x5f9a3c
float CreatureHaloY = 0.5f;

// GLOBAL: BIONICLE 0x5f9a44
int use_halo_locator = 1;

// FUNCTION: BIONICLE 0x4057b0
static VuVec VuVecMtxTransform(VuVec &v, VuMtx &m) {
    VuVec r;

    NuVecMtxTransform((NUVEC *)&r, (NUVEC *)&v, (NUMTX *)&m);
    return r;
}

// FUNCTION: BIONICLE 0x40d2b0
void Creature::UpdateConstraction() {
    VuMtx FootMtx;

    if (((TargetInfo *)Target)->AbilityTarget != 0 && cdata->AutoConstractOffPath != 0 && OffPathTime > cdata->AutoConstractTime) {
        Constracting = 1;
    }
    if (((TargetInfo *)Target)->AbilityTarget != 0 && DAT_00652cbc->AbilityTargetInfo == (TargetInfo *)Target) {
        DAT_006517c0->m_NewHaloOn[0] = 1;
        DAT_006517c0->m_NewHaloScaleX[0] = CreatureHaloX;
        DAT_006517c0->m_NewHaloScaleY[0] = CreatureHaloY;
        if (HaloLocator != 0 && use_halo_locator != 0) {
            GetFootMtx(&FootMtx);
            *(VuVec *)DAT_006517c0->m_NewHaloMtx[0].m[3] = VuVecMtxTransform(HaloPos, FootMtx);
        } else {
            *(VuVec *)DAT_006517c0->m_NewHaloMtx[0].m[3] = GetPos();
        }
    }
    if (0.0f < ConstractionProgress) {
        if (ConstractionProgress > 1.0f) {
            ConstractionProgress = 0.0f;
            GenericDamage(Health, 0x7f, NULL, NULL, 0);
        } else {
            ConstractionProgress = ConstractionProgress - FRAMETIME * OneOverCreatureConstractionTime;
        }
    }
    if (ConstractionProgress < 0.0f) {
        if (-1.0f >= ConstractionProgress) {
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
        if (*(short *)((char *)this + 0x836) > 0 && TurnWithoutAnim == 0) {
            anim = 0xe;
        }
        if (*(short *)((char *)this + 0x836) < 0 && TurnWithoutAnim == 0) {
            anim = 0xf;
        } else if (anim == -1) {
            return anim;
        }
        break;
    }
    if (cdata->Anims[AnimSet][anim] != -1) {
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
        if (turn >= 0x40) {
            return anim;
        }
    }
    return 4;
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
                dv2 = -*(VuVec *)((char *)Opponent + 0x6c0);
                dv1 = *(VuVec *)((char *)Opponent + 0x6d0) - GetPos();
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
                AttackFn fn = *(AttackFn *)cdata->Attacks[i].Fn;

                if (cdata->Attacks[i].Fn[0] == 0) {
                    DefaultAttack(&AttackInfo[i], &cdata->Attacks[i], Flags);
                } else {
                    (this->*fn)(&AttackInfo[i], &cdata->Attacks[i], Flags);
                }
                AttackInfo[i].ShotsFired++;
            }
            MadeANoise = 1;
            AttackInfo[i].Attack = 0;
        }
    }
}

// FUNCTION: BIONICLE 0x405840
Geom *SceneManager::RayCast(VuVec &Origin, VuVec &Dir, float &Tofi, int Flags, RayResult *Result) {
    RayResult tmp;
    DynoRay ray;

    if (Result == NULL) {
        Result = &tmp;
    }
    ray.Origin = Origin;
    ray.Normal = Dir;
    ray.Length = Tofi;
    ray.MinTime = 0.0f;
    ray.MaxTime = ray.Length;
    Geom *g = Scene->RayCast(ray, *Result, (RayFlags)0, (unsigned short)Flags);
    Tofi = Result->Tofi;
    return g;
}
