extern "C" {
#include "nustring.h"
#include "nuvec.h"
#include "nuvec4.h"
#include "numtx.h"
#include "nucamera.h"
#include "nuqfnt.h"
#include "nutrig.h"
}
#include <math.h>
#include "nufloat.h"
#include "target.h"
#include "levelmgr.h"
#include "lev.h"
#include "gamesys.h"
#include "player.h"
#include "profile.h"
#include "support.h"
#include "gui/guimaker/guimaker.h"
#include "Entities/RigidBody.h"
#include "Entities/SpecialObj.h"
#include "Geoms/Geom.h"
#include "scenemgr.h"
#include "Engine/DynoScene.h"

/* game/target.cpp (PC 0x4a5b30-0x4a8e80; PS2: Bionicle.ps2/target.cpp). */

/* The debug draw call (empty on PC, folded into 0x5af030): a sphere. */
void NuEmptyFolded();
#define DrawDebugSphere ((void (*)(VuVec *, float, int, int, int, float))NuEmptyFolded)
#define DrawDebugSphere7 ((void (*)(VuVec *, float, float, int, int, int, float))NuEmptyFolded)

extern "C" float NuFsqrt(float f);

/* The masked-copy absolute value (the original's two-register form). */
static __inline float AbsCopy(float f) {
    int i = *(int *)&f & 0x7fffffff;
    return *(float *)&i;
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

/* The PS2's inline VuMtx::NonAlignedCopy (its mIn and pm1 are among HitTarget's and
 * HitTargetElectric's PS2 locals), as in game/pickup.cpp. As a member inline its `this` is not
 * shared with the caller's later &Mtx, so the address is recomputed after the call to the
 * folded NuMtxCopy (0x414140), as the original does (HitTarget 0x4a669e, HitTargetElectric
 * 0x4a6ec7), rather than kept in ecx across it. */
inline void VuMtx::NonAlignedCopy(VuMtx &mIn) {
    NuMtxCopy((NUMTX *)this, (NUMTX *)&mIn);
}

extern "C" int sprintf(char *buffer, const char *format, ...);

/* Placeholder globals of other game files. */
extern volatile int DAT_0069aacc;
extern TargetInfo *DAT_006076b4;
/* Placeholder name: the time a target's health bar stays up. */
// GLOBAL: BIONICLE 0x6076b0
static float DAT_006076b0 = 1.0f;
extern float DAT_006076c8;
extern float DAT_00607704;
extern float DAT_00607700;
extern FPSPlayer *DAT_00652cbc;
extern float FRAMETIME;
extern GUIMaker *theGuiMaker;
extern LevelManager *DAT_006517c0;
extern int DAT_006076dc;

// GLOBAL: BIONICLE 0x69aad4
TargetManager *TheTargetManager;

// FUNCTION: BIONICLE 0x4a5ac0
int LevelManager::ShootableUsesSpecialObj(SHOOTABLE *Shootable, NUHSPECIAL *Obj) {
    int i;

    for (i = 0; i < Shootable->NumOriginalObj; i++) {
        if (Shootable->OriginalObj[i] != NULL && CompareNuSpecialObj(Shootable->OriginalObj[i]->GetNuHSpecial(), Obj) != 0) {
            return 1;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4a5b30
void TargetManager::RemoveTargetDamage(GUIWindow *window) {
    int i;

    for (i = 0; i < 10; i++) {
        if (TargetHealthBars[i].window != NULL && TargetHealthBars[i].window == window) {
            TargetHealthBars[i].Target = NULL;
        }
    }
}

// FUNCTION: BIONICLE 0x4a5c10
void TargetManager::RemoveTargetDamage(TargetInfo *target) {
    int i;

    for (i = 0; i < 10; i++) {
        if (TargetHealthBars[i].Target != NULL && TargetHealthBars[i].Target == target) {
            TargetHealthBars[i].Target = NULL;
        }
    }
}

// FUNCTION: BIONICLE 0x4a5cf0
void TargetManager::RemoveTarget(TargetInfo *target) {
    int list;
    int i;
    int j;
    TargetInfo **TargetList;

    for (list = 0; list < 2; list++) {
        TargetList = Targets[list];
        for (i = NumTargets[list] - 1; i >= 0; i--) {
            if (target == TargetList[i]) {
                for (j = i; j < NumTargets[list]; j++) {
                    TargetList[j] = TargetList[j + 1];
                }
                NumTargets[list]--;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4a5d50
int TargetManager::RemoveDependancies(int DepType, bh_intptr_t Id) {
    if (DepType == 1) {
        RemoveTarget((TargetInfo *)Id);
        RemoveTargetDamage((TargetInfo *)Id);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4a5d80
void TargetManager::GetName(char *targetName, TargetInfo *Target) {
    sprintf(targetName, "_");
    if (Target->type > 0) {
        if (Target->type > 2) {
            if (Target->type == 5) {
                NuStrCpy(targetName, ((HITTARGET *)Target->DamageFnDataParent)->Data->Name);
            }
        } else {
            sprintf(targetName, ((Creature *)Target->DamageFnDataParent)->cdata->name);
        }
    }
    if (Target->Shootable != NULL) {
        sprintf(targetName, Target->Shootable->Name);
    } else if (Target->Constraction != NULL) {
        sprintf(targetName, Target->Constraction->CutsceneName);
    }
}

// FUNCTION: BIONICLE 0x4a5e10
int TargetManager::TargetValid(bh_intptr_t TargetId) {
    int i;
    TargetInfo **TargetList;

    if (TargetId != 0) {
        TargetList = Targets[1 - CurrentTargetList];
        for (i = 0; i < NumTargets[1 - CurrentTargetList]; i++) {
            if ((bh_intptr_t)TargetList[i] == TargetId) {
                return TargetId;
            }
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4a5e60
void TargetManager::RegisterTarget(TargetInfo *Target) {
    if (Target == DAT_006076b4) {
        DAT_0069aacc++;
    }
    if (NumTargets[CurrentTargetList] < 128) {
        Targets[CurrentTargetList][NumTargets[CurrentTargetList]] = Target;
        NumTargets[CurrentTargetList]++;
    }
}

// FUNCTION: BIONICLE 0x4a5ec0
void TargetManager::Initialise(int SoftReset, VARIPTR *Buffer, VARIPTR *BufferEnd) {
    char Name[32];
    int i;

    CurrentTargetList = 0;
    NumTargets[0] = 0;
    NumTargets[1] = 0;
    memset(TargetHealthBars, 0, sizeof(TargetHealthBars));
    for (i = 0; i < 10; i++) {
        // STRING: BIONICLE 0x5d8840
        sprintf(Name, "TargetHealthBar%.02d", i + 1);
        TargetHealthBars[i].window = theGuiMaker->FindWindow(Name, 1);
    }
}

// FUNCTION: BIONICLE 0x4a5f50
TargetManager::~TargetManager() {
    if (TheTargetManager == this) {
        TheTargetManager = NULL;
    }
}

// FUNCTION: BIONICLE 0x4a5f70
void TargetManager::Reset() {
    Initialise(1, NULL, NULL);
}

// FUNCTION: BIONICLE 0x4a5aa0
static float VuVecLengthSqr(VuVec *V) {
    return V->x * V->x + V->y * V->y + V->z * V->z;
}

static __forceinline float VecMagSqrInl(VuVec *V) {
    float result;
    result = V->z * V->z + V->x * V->x + V->y * V->y;
    return result;
}

// FUNCTION: BIONICLE 0x4a5f80
void TargetManager::SplashDamage(VuVec &Start, float InnerRadius, float OuterRadius, float RadiusA, float RadiusB, float BaseDamage, int DamageFlags, TargetInfo *Owner) {
    TargetInfo **TargetList;
    TargetInfo *Target;
    int NumTargets;
    VuVec Min;
    VuVec Max;
    VuVec Temp;
    VuVec Rel;
    VuVec TempStart;
    VuVec Impulse;
    float Dist;
    float DistSqr;
    float RadiusASqr;
    float RadiusBSqr;
    float Damage;
    float Scale;
    VuVec *TargetPos;
    int DamageVal;
    int Blocked;
    int i;

    RadiusASqr = RadiusA * RadiusA;
    RadiusBSqr = RadiusB * RadiusB;
    Min.x = Start.x - RadiusB;
    TargetList = TheTargetManager->Targets[1 - TheTargetManager->CurrentTargetList];
    NumTargets = TheTargetManager->NumTargets[1 - TheTargetManager->CurrentTargetList];
    DamageFlags |= 0x1000000;
    Min.y = Start.y - RadiusB;
    Temp.Set(RadiusB, RadiusB, RadiusB);
    Min.z = Start.z - RadiusB;
    Max.x = RadiusB + Start.x;
    Max.y = RadiusB + Start.y;
    Max.z = RadiusB + Start.z;
    if (Game.ViewTargetCollision) {
        DrawDebugSphere7(&Start, RadiusA, 1.0f, 0xff, 0, 2, 2500.0f);
        DrawDebugSphere7(&Start, RadiusB, 1.0f, 0xff00, 0, 2, 2500.0f);
    }
    for (i = 0; i < NumTargets; i++) {
        Target = TargetList[i];
        if (Target == Owner || Target->Constraction != NULL) {
            continue;
        }
        if (Target->Min != NULL &&
            (Target->Max->x < Min.x || Target->Max->y < Min.y || Target->Max->z < Min.z ||
             Max.x < Target->Min->x || Max.y < Target->Min->y || Max.z < Target->Min->z)) {
            continue;
        }
        DistSqr = VuVecDistSqr(&Start, (VuVec *)&Target->Mtx->m[3][0], &Rel);
        if (!(DistSqr >= RadiusASqr) || !(DistSqr < RadiusBSqr)) {
            continue;
        }
        Dist = NuFsqrt(DistSqr);
        Blocked = 0;
        if (Dist > 0.5f) {
            float Tofi;
            float Recip = 1.0f / Dist;
            Rel.x = Rel.x * Recip;
            Rel.y = Rel.y * Recip;
            Rel.z = Rel.z * Recip;
            Tofi = Dist - 0.5f;
            VuVecAddScale(&TempStart, &Start, &Rel, 0.5f);
            if (Game.GenFlags[0x10] && SceneMgr->RayCast(TempStart, Rel, Tofi, 6, NULL)) {
                VuVecAddScale(&Temp, &TempStart, &Rel, Tofi);
                if (Game.ViewTargetCollision) {
                    DrawDebugSphere(&Temp, 1.0f, 0xff0000, 0, 2, 2500.0f);
                }
                TargetPos = (VuVec *)&Target->Mtx->m[3][0];
                Rel.x = TargetPos->x - Temp.x;
                Rel.y = TargetPos->y - Temp.y;
                Rel.z = TargetPos->z - Temp.z;
                if (Target->RadiusYScale > 0.0f) {
                    Rel.y = Rel.y / Target->RadiusYScale;
                }
                if (VuVecLengthSqr(&Rel) > Target->RadiusSqr) {
                    Blocked = 1;
                }
            }
        }
        if (!Blocked) {
            if (Dist <= InnerRadius) {
                Damage = BaseDamage;
            } else {
                Damage = (1.0f - (Dist - InnerRadius) / (OuterRadius - InnerRadius)) * BaseDamage;
            }
            if (Game.ViewTargetCollision) {
                DrawDebugSphere((VuVec *)&Target->Mtx->m[3][0], 2.0f, 0xff00, 0, 2, 2500.0f);
            }
            DamageVal = (int)Damage;
            if (DamageVal != 0) {
                Impulse = Rel;
                NuVecNorm((NUVEC *)&Impulse, (NUVEC *)&Impulse);
                Scale = (float)DamageVal;
                TARGETDAMAGEFN fn = Target->DamageFn;
                Impulse.x = Impulse.x * Scale;
                Impulse.w = 1.0f;
                Impulse.y = Impulse.y * Scale;
                Impulse.z = Impulse.z * Scale;
                if (fn != NULL) {
                    fn(Target, DamageVal, DamageFlags, -1, Owner, 0, &Impulse);
                }
            }
        } else if (Game.ViewTargetCollision) {
            DrawDebugSphere((VuVec *)&Target->Mtx->m[3][0], 2.0f, 0xff, 0, 2, 2500.0f);
        }
    }
}

// FUNCTION: BIONICLE 0x4a8580
TargetInfo *TargetManager::GetTargetFromGeom(Geom *C) {
    int i;
    TargetInfo *Target;
    NUHSPECIAL *Special;
    TargetInfo **TargetList;

    if (C == NULL) {
        return NULL;
    }
    TargetList = Targets[1 - CurrentTargetList];
    if (C->Body != NULL && C->Body->MySpecial != NULL) {
        Special = &C->Body->MySpecial->Handle;
        for (i = 0; i < NumTargets[1 - CurrentTargetList]; i++) {
            Target = TargetList[i];
            if (Target != NULL && Target->Shootable != NULL) {
                if (DAT_006517c0->ShootableUsesSpecialObj(Target->Shootable, Special)) {
                    return Target;
                }
            }
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4a8620
TargetManager::TargetManager(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    Type = TT_TARGETMANAGER;
    TheTargetManager = this;
    Initialise(0, Buffer, BufferEnd);
}

// FUNCTION: BIONICLE 0x4a8a30
void TargetManager::Process(gamepad_s *GamePad, NUPAD **Pad) {
    CurrentTargetList = 1 - CurrentTargetList;
    NumTargets[CurrentTargetList] = 0;
    ProcessTargetDamage();
}

// FUNCTION: BIONICLE 0x4a8470
VuVec *GetTargetPos(bh_intptr_t TargetId) {
    if (TargetId != 0) {
        return (VuVec *)&((TargetInfo *)TargetId)->Mtx->m[3][0];
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4a7330
int TargetManager::NumTargetsWithinBounds(BIOSPLINE *Bounds, int CreaturesOnly) {
    int i;
    int Count;
    TargetInfo **TargetList = Targets[1 - CurrentTargetList];

    Count = 0;
    for (i = 0; i < NumTargets[1 - CurrentTargetList]; i++) {
        TargetInfo *Target = TargetList[i];

        if (Target->Creature || CreaturesOnly == 0) {
            if (InsideSpline(Bounds, (VuVec *)&Target->Mtx->m[3][0])) {
                Count++;
            }
        }
    }
    return Count;
}

// FUNCTION: BIONICLE 0x4a73b0
float TargetManager::FindTargetVal(bh_intptr_t TargetId, VuMtx *Mtx) {
    TargetInfo *Target = (TargetInfo *)TargetId;
    VuVec Pos;
    float Range;

    if (Target != NULL) {
        NuVecInvMtxTransform((NUVEC *)&Pos, (NUVEC *)&Target->Mtx->m[3][0], (NUMTX *)Mtx);
        Range = (Target->MaxTargetRange != 0.0f) ? Target->MaxTargetRange : 0.0f;
        if (Pos.z > DAT_006076c8 && Pos.z < Range) {
            return AbsCopy(Pos.x) / Pos.z;
        }
    }
    return 1000.0f;
}

// FUNCTION: BIONICLE 0x4a7450
int TargetMightBeTargetable(TargetInfo *Target) {
    VuVec Pos;
    float Recip;

    if (DAT_00652cbc == NULL) {
        return 1;
    }
    NuVecInvMtxTransform((NUVEC *)&Pos, (NUVEC *)&Target->Mtx->m[3][0], (NUMTX *)&DAT_00652cbc->UseCamMtx);
    if (Pos.z > 0.3f && Pos.z <= 30.0f) {
        Recip = 1.0f / Pos.z;
        float AbsX = AbsCopy(Pos.x);
        float Yr = Pos.y * Recip;
        float AbsY = AbsCopy(Yr);
        if (AbsX * Recip < 0.6f && AbsY < 0.6f) {
            return 1;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4a8690
void TargetManager::RegisterTargetDamage(TargetInfo *Target, float OldValue, float NewValue, int Numeric) {
    VuVec targetPos;
    GUIWindow *healthWin;
    int i;
    float TargetX = 0.0f;
    float TargetY = 0.0f;

    if (Target != NULL) {
        for (i = 0; i < 10; i++) {
            if (TargetHealthBars[i].Target == Target) {
                TargetHealthBars[i].newHealth = NewValue;
                TargetHealthBars[i].timer = DAT_006076b0;
                TargetHealthBars[i].window->Activate(1);
                return;
            }
        }
        for (i = 0; i < 10; i++) {
            if (TargetHealthBars[i].Target != NULL) {
                continue;
            }
            healthWin = TargetHealthBars[i].window;
            if (healthWin == NULL) {
                return;
            }
            targetPos = *(VuVec *)&Target->Mtx->m[3][0];
            targetPos.y = targetPos.y - Target->Radius;
            TargetHealthBars[i].LastPosition = targetPos;
            TargetManager::GenerateTargetScreenCoordsFromLoc((VuVec *)&Target->Mtx->m[3][0], &DAT_00652cbc->CameraMtx, &TargetX, &TargetY);
            TargetX = TargetX - healthWin->w * 0.5f;
            TargetY = TargetY - healthWin->h * 0.5f;
            healthWin->ax[0] = TargetX;
            healthWin->ax[1] = TargetX;
            healthWin->ax[2] = TargetX;
            healthWin->ay[0] = TargetY;
            healthWin->ay[1] = TargetY;
            healthWin->ay[2] = TargetY;
            healthWin->Activate(1);
            TargetHealthBars[i].numeric = Numeric;
            TargetHealthBars[i].window = healthWin;
            TargetHealthBars[i].Target = Target;
            TargetHealthBars[i].animHealth = NewValue;
            TargetHealthBars[i].newHealth = NewValue;
            TargetHealthBars[i].timer = DAT_006076b0;
            return;
        }
    }
}

// FUNCTION: BIONICLE 0x4a8830
void TargetManager::ProcessTargetDamage() {
    float TargetX = 0.0f;
    float TargetY = 0.0f;
    TargetInfo *targetedTarget = (TargetInfo *)DAT_00652cbc->UseTargetId;
    int i;
    VuVec targetPos;
    VuMtx *CamMtx;

    if (targetedTarget != NULL) {
        for (i = 0; i < 10; i++) {
            if (TargetHealthBars[i].Target == targetedTarget) {
                if (TargetHealthBars[i].numeric == 1) {
                    break;
                }
                if (TargetHealthBars[i].timer > 0.0f) {
                    TargetHealthBars[i].timer -= FRAMETIME;
                    TargetHealthBars[i].window->Activate(1);
                } else {
                    TargetHealthBars[i].window->Activate(0);
                }
            }
        }
    }
    for (i = 0; i < 10; i++) {
        if (TargetHealthBars[i].window != NULL && (!TargetHealthBars[i].window->active || TargetHealthBars[i].Target == NULL)) {
            TargetHealthBars[i].Target = NULL;
        }
    }
    for (i = 0; i < 10; i++) {
        if (TargetHealthBars[i].window != NULL && TargetHealthBars[i].Target != NULL) {
            if (!(TargetHealthBars[i].newHealth <= 0.0f)) {
                targetPos = *(VuVec *)&TargetHealthBars[i].Target->Mtx->m[3][0];
                TargetHealthBars[i].LastPosition = targetPos;
            }
            CamMtx = &DAT_00652cbc->CameraMtx;
            GenerateTargetScreenCoordsFromLoc(TargetHealthBars[i].Target != NULL ? (VuVec *)&TargetHealthBars[i].Target->Mtx->m[3][0] : NULL, CamMtx, &TargetX, &TargetY);
            if (TargetX < -20.0f) {
                TargetX = -20.0f;
            } else if (TargetX > 660.0f) {
                TargetX = 660.0f;
            }
            if (TargetY > 500.0f) {
                TargetY = 500.0f;
            } else if (TargetY < -20.0f) {
                TargetY = -20.0f;
            }
            TargetHealthBars[i].window->ax[0] = TargetX;
            TargetHealthBars[i].window->ax[1] = TargetX;
            TargetHealthBars[i].window->ax[2] = TargetX;
            TargetHealthBars[i].window->ay[0] = TargetY;
            TargetHealthBars[i].window->ay[1] = TargetY;
            TargetHealthBars[i].window->ay[2] = TargetY;
        }
    }
}

/* Thresholds of FindBestTarget (read from memory, so they stay variables). */
// GLOBAL: BIONICLE 0x6076c0
float TargetHeightCheck = 0.45f;
// GLOBAL: BIONICLE 0x6076c4
float PoiHeightCheck = 1.0f;
// GLOBAL: BIONICLE 0x6076e0
float LookIndirectOffset = 0.2f;
// GLOBAL: BIONICLE 0x6076e4
float LookIndirectRange = 0.1f;
// GLOBAL: BIONICLE 0x6076e8
float TargetRayStartDist = 1.0f;
// GLOBAL: BIONICLE 0x6076f0
float TargetBehindDot = 2.0f;
// GLOBAL: BIONICLE 0x6076f4
float ZoomHeightScale = 0.7f;
// GLOBAL: BIONICLE 0x6076f8
float ZoomWidthScale = 0.7f;
// GLOBAL: BIONICLE 0x69aadc
int DrawLookPoints;

#define DrawDebugSphere6 ((void (*)(VuVec *, float, int, int, int, float))NuEmptyFolded)

/* The auto-aim: collects the targets inside the cone of the view matrix Mtx (up to 16) and returns
 * the best one (or, in the look mode, the angle to look up or down by; Priority gets its weight). */
// FUNCTION: BIONICLE 0x4a7510
bh_intptr_t TargetManager::FindBestTarget(VuMtx &PlayerMtx, VuMtx &Mtx, bh_intptr_t TargetId, int SearchMode, float WidthCheck, float Range, float *Priority) {
    TargetInfo **TargetList;
    float FabsDist2DX;
    float Dist2DY;
    float FabsDistX;
    float FabsDist2DY;
    VuVec TempPosList[16];
    float TempList2DY[16];
    float TempVals[16];
    TargetInfo *TempList[16];
    float TempListFabs2DX[16];
    VuVec LocalPos;
    VuVec Line;
    VuVec Dir;
    float Best;
    float Time;
    float TotalPriorityCount;
    float TotalPriority2DY;
    float Look2DY;
    float LookPriority;
    float LookScale;
    float TempPriority;
    float MaxRange;
    int NumValidTargets;
    int BestIdent;
    int CalcYLook;
    int AbilityOnly;
    int NotAbility;
    int LegoOnly;
    int NotLego;
    int LockableOnly;
    int JustDraw;
    float HeightCheck;
    int OnlyTargetable;
    short XLookAng;
    int SniperOnly;
    int NotSniper;
    float UseMinTargetZ;
    float ClosestToCentreVal;
    VuVec Temp;
    int JustHighPriority;
    POINTOFINTEREST *Poi;
    Geom *Geo;
    int i;

    TargetList = Targets[1 - CurrentTargetList];
    CalcYLook = SearchMode == 2;
    AbilityOnly = SearchMode == 6;
    BestIdent = -1;
    if (SearchMode == 6 || CalcYLook) {
        NotAbility = 0;
    } else {
        NotAbility = 1;
    }
    LegoOnly = SearchMode == 5;
    NotLego = SearchMode != 5;
    LockableOnly = SearchMode == 0;
    if (!(SearchMode == 1 || SearchMode == 4)) {
        JustDraw = 0;
    } else {
        JustDraw = 1;
    }
    OnlyTargetable = 4 != SearchMode;
    HeightCheck = TargetHeightCheck;
    SniperOnly = SearchMode == 7;
    NotSniper = SearchMode == 7 || CalcYLook ? 0 : 1;
    UseMinTargetZ = DAT_006076c8;
    if (Game.GenFlags[0x7e] != 0) {
        return 0;
    }
    if (CalcYLook) {
        HeightCheck = TargetHeightCheck * 1.5f;
    }
    NumValidTargets = 0;
    NuVecInvMtxTransform((NUVEC *)&LocalPos, (NUVEC *)&PlayerMtx.m[3][0], (NUMTX *)&Mtx);
    UseMinTargetZ = LocalPos.z + UseMinTargetZ;
    if (DAT_00652cbc->ZoomState != 0) {
        WidthCheck = ZoomWidthScale * WidthCheck;
        HeightCheck = HeightCheck * ZoomHeightScale;
    }
    for (i = 0; i < NumTargets[1 - CurrentTargetList]; i++) {
        if (NumValidTargets >= 16 || (OnlyTargetable && !TargetList[i]->Targetable)) {
            continue;
        }
        if (!JustDraw) {
            if (NotAbility && TargetList[i]->AbilityTarget && !TargetList[i]->Critter) {
                continue;
            }
            if (AbilityOnly && !TargetList[i]->AbilityTarget) {
                continue;
            }
            if (NotLego && TargetList[i]->LegoTarget != 0) {
                continue;
            }
            if (LegoOnly && TargetList[i]->LegoTarget == 0) {
                continue;
            }
            if (!SniperOnly && TargetList[i]->SniperTarget) {
                continue;
            }
            if (!NotSniper && !TargetList[i]->SniperTarget) {
                continue;
            }
            if (!TargetList[i]->Lockable && LockableOnly) {
                continue;
            }
            if (CalcYLook && (TargetList[i]->LowPriority || (TargetList[i]->Creature && !TargetList[i]->Targetable))) {
                continue;
            }
        }
        NuVecInvMtxTransform((NUVEC *)&LocalPos, (NUVEC *)&TargetList[i]->Mtx->m[3][0], (NUMTX *)&Mtx);
        MaxRange = TargetList[i]->MaxTargetRange != 0.0f ? TargetList[i]->MaxTargetRange : Range;
        if (LocalPos.z > 0.3f && LocalPos.z <= MaxRange && (LocalPos.z > UseMinTargetZ || (TargetList[i]->AbilityTarget))) {
            if (TargetList[i]->Constraction != NULL && *(char **)((char *)TargetList[i]->Constraction + 0x130) != NULL &&
                (*(unsigned char *)(*(char **)((char *)TargetList[i]->Constraction + 0x130) + 0x4d) & 4) != 0 && DAT_00652cbc != NULL &&
                VuVecDotRel((VuVec *)&Mtx.m[2][0], (VuVec *)&TargetList[i]->Mtx->m[3][0], (VuVec *)&Mtx.m[3][0]) < TargetBehindDot) {
                DAT_00652cbc->RemoveTargetIdRef((bh_intptr_t)TargetList[i]);
            }
            FabsDistX = AbsCopy(LocalPos.x);
            FabsDist2DX = FabsDistX * (1.0f / LocalPos.z);
            Dist2DY = (1.0f / LocalPos.z) * LocalPos.y;
            FabsDist2DY = AbsCopy(Dist2DY);
            if (FabsDist2DX < WidthCheck + TargetList[i]->ExtraWidth && FabsDist2DY < HeightCheck) {
                TempList[NumValidTargets] = TargetList[i];
                TempPosList[NumValidTargets] = *(VuVec *)&TargetList[i]->Mtx->m[3][0];
                TempVals[NumValidTargets] = AbsCopy(LocalPos.y) * 0.5f + FabsDistX;
                TempListFabs2DX[NumValidTargets] = FabsDist2DX;
                TempList2DY[NumValidTargets] = Dist2DY;
                NumValidTargets++;
            }
        }
    }
    if (JustDraw) {
        if (Game.GenFlags[0x23] != 0) {
            i = 0;
            while (i < NumValidTargets) {
                DrawDebugSphere7((VuVec *)&TempList[i]->Mtx->m[3][0], TempList[i]->Radius, TempList[i]->RadiusYScale, 0xffffff, 0, 2, 2500.0f);
                i++;
            }
        }
        return NumValidTargets;
    }
    if (CalcYLook) {
        TotalPriorityCount = 0.0f;
        TotalPriority2DY = 0.0f;
        ClosestToCentreVal = 0.0f;
        for (i = 0; i < NumValidTargets; i++) {
            TargetInfo *Target;
            LookPriority = 1.0f - (1.0f / WidthCheck) * TempListFabs2DX[i];
            if (LookPriority > 0.0f) {
                Target = TempList[i];
                if (!Target->NoLineSightReq) {
                    Line = SubFwd(TempPosList[i], *(VuVec *)&Mtx.m[3][0]);
                    if (DrawLookPoints != 0) {
                        DrawDebugSphere6(&TempPosList[i], 10.0f, 0xffffff, 0, 2, 2500.0f);
                    }
                    Time = VuVecLength(&Line);
                    if (Time > TargetRayStartDist) {
                        Dir = ScaleBack(Line, 1.0f / Time);
                        float RayDist = Time - TargetRayStartDist;
                        Geo = SceneMgr->RayCast(*(VuVec *)&Mtx.m[3][0], Dir, RayDist, 6, NULL);
                        if (DAT_006517c0->ShootableIsGeomMine(Target->Shootable, Geo) == 0 && Geo != NULL) {
                            LookPriority = 0.0f;
                        }
                    }
                }
            }
            Look2DY = TempList2DY[i];
            if (!(LookPriority > 0.0f)) {
                continue;
            }
            if (Target->LookIndirectlyAt) {
                Look2DY = Look2DY - LookIndirectOffset;
                if (Look2DY <= 0.0f) {
                    continue;
                }
                if (Look2DY < LookIndirectRange) {
                    LookPriority = (Look2DY / LookIndirectRange) * LookPriority;
                }
            }
            if (LookPriority > 0.0f) {
                TotalPriorityCount = LookPriority + TotalPriorityCount;
                TotalPriority2DY = LookPriority * Look2DY + TotalPriority2DY;
                if (LookPriority > ClosestToCentreVal) {
                    ClosestToCentreVal = LookPriority;
                }
            }
        }
        if (DAT_006517c0 != NULL) {
            for (Poi = DAT_006517c0->GetPointOfInterest(1, &Mtx); Poi != NULL; Poi = DAT_006517c0->GetPointOfInterest(0, &Mtx)) {
                if (!Poi->Visible) {
                    continue;
                }
                if (DrawLookPoints != 0) {
                    DrawDebugSphere6(&Poi->Pos, 10.0f, 0xff00ff, 0, 2, 2500.0f);
                }
                NuVecInvMtxTransform((NUVEC *)&LocalPos, (NUVEC *)&Poi->Pos, (NUMTX *)&Mtx);
                if (!(LocalPos.z > UseMinTargetZ)) {
                    continue;
                }
                FabsDistX = AbsCopy(LocalPos.x);
                FabsDist2DX = FabsDistX * (1.0f / LocalPos.z);
                Dist2DY = (1.0f / LocalPos.z) * LocalPos.y;
                FabsDist2DY = AbsCopy(Dist2DY);
                if (FabsDist2DX < WidthCheck && FabsDist2DY < PoiHeightCheck) {
                    LookPriority = 1.0f - FabsDist2DX / WidthCheck;
                    if (LookPriority > 0.0f) {
                        if (!Poi->IgnoreHeightExtraCheck) {
                            Dist2DY -= LookIndirectOffset;
                            if (Dist2DY <= 0.0f) {
                                continue;
                            }
                            if (Dist2DY < LookIndirectRange) {
                                LookPriority = (Dist2DY / LookIndirectRange) * LookPriority;
                            }
                        }
                        if (LookPriority > 0.0f) {
                            float Half = 0.5f * LookPriority;
                            TotalPriorityCount = TotalPriorityCount + Half;
                            TotalPriority2DY = Half * Dist2DY + TotalPriority2DY;
                            if (LookPriority > ClosestToCentreVal) {
                                ClosestToCentreVal = LookPriority;
                            }
                        }
                    }
                }
            }
        }
        if (TotalPriorityCount > 0.0f) {
            TempPriority = TotalPriority2DY / TotalPriorityCount;
            Temp.x = 0.0f;
            Temp.y = TempPriority * 20.0f;
            Temp.z = 20.0f;
            Temp.w = 1.0f;
            NuVecMtxTransform((NUVEC *)&Temp, (NUVEC *)&Temp, (NUMTX *)&Mtx);
            XLookAng = NuAtan2D(-TempPriority, 1.0f) + DAT_00652cbc->AngX;
            if (ClosestToCentreVal > 0.5f) {
                LookScale = 1.0f;
            } else {
                LookScale = ClosestToCentreVal + ClosestToCentreVal;
            }
            if (Priority != NULL) {
                *Priority = LookScale;
            }
            return (int)XLookAng | 0x10000;
        }
        if (Priority != NULL) {
            *Priority = 0.0f;
        }
        return 0;
    }
    JustHighPriority = 1;
    if (1) {
        do {
            Best = 100000.0f;
            for (i = 0; i < NumValidTargets; i++) {
                if ((!JustHighPriority || (TempList[i]->HighPriority)) && Best > TempVals[i]) {
                    Best = TempVals[i];
                    BestIdent = i;
                }
            }
            if (Best == 100000.0f) {
                if (!JustHighPriority) {
                    return 0;
                }
                JustHighPriority = 0;
                continue;
            }
            if (TempList[BestIdent]->NoLineSightReq) {
                break;
            }
            Line = SubFwd(TempPosList[BestIdent], *(VuVec *)&Mtx.m[3][0]);
            Time = VuVecLength(&Line);
            if (!(Time > TargetRayStartDist)) {
                break;
            }
            Dir = ScaleBack(Line, 1.0f / Time);
            {
                DynoRay Ray;
                RayResult Result;
                Time -= TargetRayStartDist;
                Ray.Origin = *(VuVec *)&Mtx.m[3][0];
                Ray.Normal = Dir;
                Ray.Length = Time;
                Ray.MinTime = 0.0f;
                Ray.MaxTime = Time;
                Geo = SceneMgr->Scene->RayCast(Ray, Result, (RayFlags)0, 6);
            }
            if (DAT_006517c0->ShootableIsGeomMine(TempList[BestIdent]->Shootable, Geo) != 0 || Geo == NULL) {
                break;
            }
            TempVals[BestIdent] = 100000.0f;
        } while (1);
    }
    return (bh_intptr_t)TempList[BestIdent];
}

// FUNCTION: BIONICLE 0x4a8340
void TargetManager::GenerateTargetScreenCoordsFromLoc(VuVec *Pos, VuMtx *CamMtx, float *XPos, float *YPos) {
    VuVec Diff;
    NUVEC4 Scr;
    float Recip;

    if (Pos != NULL) {
        Diff = DAT_00652cbc->GetPos() - *Pos;
        if (Diff.Dot(*(VuVec *)&CamMtx->m[2][0]) > 0.0f) {
            *XPos = 1000.0f;
            *YPos = 1000.0f;
            return;
        }
        NuVec4MtxTransform(&Scr, (NUVEC *)Pos, NuCameraGetVPCMtx());
        Recip = 1.0f / Scr.w;
        float tx = DAT_00607704 * Scr.x;
        *XPos = tx * Recip + DAT_00607704;
        *YPos = DAT_00607700 - DAT_00607700 * Scr.y * Recip;
    } else {
        *XPos = 320.0f;
        *YPos = 240.0f;
    }
    if (TheProfile.GetPrefWideScreen()) {
        *XPos = *XPos * 1.333f;
    }
}

// FUNCTION: BIONICLE 0x4a6520
TargetInfo *TargetManager::HitTarget(VuVec &Start, VuVec &Dir, float &ToFi, int FavouredTargetId, TargetInfo *Self, int *SubTargetId) {
    VuVec RVecA;
    VuVec VecMin;
    TargetInfo **TargetList;
    TargetInfo *Target;
    TargetInfo *HitId;
    VuVec Min;
    VuVec Max;
    VuVec Stop;
    VuVec PAcrossQA;
    VuVec QA;
    VuVec PQ;
    VuVec PA;
    VuVec P1P3;
    VuVec LocalPos;
    VuVec LocalDir;
    VuVec LocalDirRec;
    VuVec VecA;
    VuVec VecB;
    VuVec VecMax;
    VuVec RVecB;
    VuMtx Mtx;
    float b;
    float c;
    float Root;
    float AnsB;
    float RootSqr;
    float TempDirMag;
    float ScaleSqr;
    float BestScaleSqr;
    float TimeIn;
    float TimeOut;
    float PQSqr;
    int i;
    int j;

    TargetList = Targets[1 - CurrentTargetList];
    VuVec TempDir = Dir;
    HitId = NULL;
    VuVecAddScale(&Stop, &Start, &Dir, ToFi);
    NuVecMin((NUVEC *)&Min, (NUVEC *)&Start, (NUVEC *)&Stop);
    NuVecMax((NUVEC *)&Max, (NUVEC *)&Start, (NUVEC *)&Stop);
    float Ans;
    for (i = 0; i < NumTargets[1 - CurrentTargetList]; i++) {
        Target = TargetList[i];
        if (Target == Self || Target->Constraction != NULL) {
            continue;
        }
        if (Target->Min != NULL &&
            (Target->Max->x < Min.x || Target->Max->y < Min.y || Target->Max->z < Min.z ||
             Max.x < Target->Min->x || Max.y < Target->Min->y || Max.z < Target->Min->z)) {
            continue;
        }
        if (Target->RadiusVec != NULL) {
            Mtx.NonAlignedCopy(*Target->Mtx);
            NuVecNorm((NUVEC *)&Mtx.m[0][0], (NUVEC *)&Mtx.m[0][0]);
            Mtx.m[0][3] = 1.0f;
            NuVecNorm((NUVEC *)&Mtx.m[1][0], (NUVEC *)&Mtx.m[1][0]);
            Mtx.m[1][3] = 1.0f;
            NuVecCross((NUVEC *)&Mtx.m[2][0], (NUVEC *)&Mtx.m[0][0], (NUVEC *)&Mtx.m[1][0]);
            NuVecCross((NUVEC *)&Mtx.m[1][0], (NUVEC *)&Mtx.m[2][0], (NUVEC *)&Mtx.m[0][0]);
            NuVecInvMtxTransform((NUVEC *)&LocalPos, (NUVEC *)&Start, (NUMTX *)&Mtx);
            NuVecInvMtxRotate((NUVEC *)&LocalDir, (NUVEC *)&Dir, (NUMTX *)&Mtx);
            TimeOut = ToFi;
            TimeIn = 0.0f;
            VecA.x = LocalPos.x - Target->RadiusVec->x;
            VecA.y = LocalPos.y - Target->RadiusVec->y;
            VecA.z = LocalPos.z - Target->RadiusVec->z;
            VecB.x = LocalPos.x + Target->RadiusVec->x;
            VecB.y = LocalPos.y + Target->RadiusVec->y;
            VecB.z = LocalPos.z + Target->RadiusVec->z;
            VecA.x = -VecA.x;
            VecA.y = -VecA.y;
            VecA.z = -VecA.z;
            VecB.x = -VecB.x;
            VecB.y = -VecB.y;
            VecB.z = -VecB.z;
            LocalDirRec.x = 1.0f / LocalDir.x;
            LocalDirRec.y = 1.0f / LocalDir.y;
            LocalDirRec.z = 1.0f / LocalDir.z;
            RVecA.x = VecA.x * LocalDirRec.x;
            RVecA.y = LocalDirRec.y * VecA.y;
            RVecA.z = LocalDirRec.z * VecA.z;
            RVecA.w = VecA.w * LocalDirRec.w;
            RVecB.x = LocalDirRec.x * VecB.x;
            RVecB.y = LocalDirRec.y * VecB.y;
            RVecB.z = LocalDirRec.z * VecB.z;
            RVecB.w = LocalDirRec.w * VecB.w;
            NuVecMin((NUVEC *)&VecMin, (NUVEC *)&RVecA, (NUVEC *)&RVecB);
            NuVecMax((NUVEC *)&VecMax, (NUVEC *)&RVecA, (NUVEC *)&RVecB);
            j = 0;
            do {
                if (((float *)&LocalDir)[j] != 0.0f) {
                    if (((float *)&VecMin)[j] > TimeIn) {
                        TimeIn = ((float *)&VecMin)[j];
                    }
                    if (((float *)&VecMax)[j] < TimeOut) {
                        TimeOut = ((float *)&VecMax)[j];
                    }
                    if (TimeIn > TimeOut) {
                        break;
                    }
                } else {
                    Ans = AbsCopy(((float *)&LocalPos)[j]);
                    if (Ans > ((float *)Target->RadiusVec)[j]) {
                        break;
                    }
                }
                j++;
            } while (j < 3);
            if (j == 3) {
                ToFi = TimeIn;
                HitId = Target;
            }
        } else {
            float *mp = Target->Mtx->m[3];
            P1P3.x = Start.x - mp[0];
            P1P3.y = Start.y - mp[1];
            P1P3.z = Start.z - mp[2];
            if (Target->RadiusYScale > 0.0f) {
                P1P3.y = P1P3.y / Target->RadiusYScale;
            }
            /* The sums parenthesised as the original groups them (0x4a69ca-0x4a69e4,
             * 0x4a6aa1-0x4a6abb): unparenthesised, MSVC regrouped them once the P1P3 stores
             * took the original's order. */
            c = ((P1P3.z * P1P3.z + P1P3.x * P1P3.x) + P1P3.y * P1P3.y) - Target->RadiusSqr;
            if (c <= 0.0f) {
                ToFi = 0.0f;
                HitId = Target;
            } else {
                if (Target->RadiusYScale != 1.0f) {
                    TempDir = Dir;
                    if (Target->RadiusYScale > 0.0f) {
                        TempDir.y = TempDir.y / Target->RadiusYScale;
                    }
                    TempDirMag = VuVecLength(&TempDir);
                    b = TempDirMag != 0.0f ? ((TempDir.z * P1P3.z + TempDir.x * P1P3.x) + TempDir.y * P1P3.y) / TempDirMag : -1.0f;
                } else {
                    TempDirMag = 1.0f;
                    b = P1P3.x * Dir.x + P1P3.y * Dir.y + P1P3.z * Dir.z;
                }
                RootSqr = b * b - c;
                if (RootSqr >= 0.0f) {
                    /* The original keeps Root on the x87 stack and rounds AnsB through memory
                     * (0x4a6b13-0x4a6b40: fst [AnsB], the then-arm reloads it, the else arm
                     * subtracts b from the unrounded Root); the multiply in each arm gives that. */
                    Root = NuFsqrt(RootSqr);
                    AnsB = -b - Root;
                    if (AnsB >= 0.0f) {
                        Ans = AnsB * TempDirMag;
                    } else {
                        Ans = (Root - b) * TempDirMag;
                    }
                    if (Ans >= 0.0f && ToFi >= Ans) {
                        ToFi = Ans;
                        HitId = Target;
                    }
                }
            }
        }
    }
    if (HitId != NULL) {
        VuVecAddScale(&Stop, &Start, &Dir, ToFi);
        if (NULL != SubTargetId) {
            if (HitId->SubTargetFn != NULL) {
                ((void (*)(TargetInfo *))HitId->SubTargetFn)(HitId);
            }
            *SubTargetId = -1;
            BestScaleSqr = 1.0f;
            PQ.x = Stop.x - Start.x;
            PQ.y = Stop.y - Start.y;
            PQ.z = Stop.z - Start.z;
            PQSqr = PQ.z * PQ.z + PQ.y * PQ.y + PQ.x * PQ.x;
            if (PQSqr > 0.01f && 0 < HitId->NumSubTargets) {
                i = 0;
                if (HitId->NumSubTargets > i) {
                    do {
                        {
                            VuVec *o = &HitId->SubTargetOffsets[i];
                            PA.x = o->x - Start.x;
                            PA.y = o->y - Start.y;
                            PA.z = o->z - Start.z;
                        }
                        {
                            VuVec *o;
                            o = &HitId->SubTargetOffsets[i];
                            QA.x = o->x - Stop.x;
                            QA.y = o->y - Stop.y;
                            QA.z = o->z - Stop.z;
                        }
                        NuVecCross((NUVEC *)&PAcrossQA, (NUVEC *)&PA, (NUVEC *)&QA);
                        ScaleSqr = ((PAcrossQA.x * PAcrossQA.x + (PAcrossQA.y * PAcrossQA.y + PAcrossQA.z * PAcrossQA.z)) * (1.0f / PQSqr)) /
                                   (HitId->SubTargetOffsets[i].w * HitId->SubTargetOffsets[i].w);
                        if (ScaleSqr <= BestScaleSqr) {
                            *SubTargetId = i;
                            BestScaleSqr = ScaleSqr;
                        }
                        i++;
                    } while (i < HitId->NumSubTargets);
                }
            }
            DAT_006076dc = *SubTargetId;
        }
    }
    return HitId;
}

/* The PS2 build transforms the ray into the box's space before the slab test (LocalPos and
 * LocalDir below); on PC those lines compile to nothing, so the test reads uninitialised
 * stack. Kept as it is. */
// FUNCTION: BIONICLE 0x4a6d50
TargetInfo *TargetManager::HitTargetElectric(VuVec &Start, VuVec &Dir, float &ToFi, float fWidth, TargetInfo *Self) {
    TargetInfo **TargetList;
    TargetInfo *Target;
    TargetInfo *HitId;
    VuVec VecMax;
    VuVec VecMin;
    VuVec RVecB;
    VuVec RVecA;
    VuVec VecB;
    VuVec VecA;
    VuVec LocalDirRec;
    VuVec LocalDir;
    VuVec LocalPos;
    VuVec Stop;
    VuVec Min;
    VuVec Max;
    VuVec PX;
    VuVec AP;
    VuMtx Mtx;
    float fMaxSrcOffSqr;
    float NewToFi;
    float TimeIn;
    float TimeOut;
    float fWidthSq;
    float fMagSqr;
    float fDot;
    float Ans;
    int i;
    int j;

    fWidthSq = fWidth * fWidth;
    TargetList = Targets[1 - CurrentTargetList];
    NewToFi = ToFi;
    HitId = NULL;
    fMaxSrcOffSqr = 0.0f;
    VuVecAddScale(&Stop, &Start, &Dir, ToFi);
    NuVecMin((NUVEC *)&Min, (NUVEC *)&Start, (NUVEC *)&Stop);
    NuVecMax((NUVEC *)&Max, (NUVEC *)&Start, (NUVEC *)&Stop);
    for (i = 0; i < NumTargets[1 - CurrentTargetList]; i++) {
        Target = TargetList[i];
        if (Target == Self) {
            continue;
        }
        if (Target->Min != NULL &&
            (Target->Max->x < Min.x || Target->Max->y < Min.y || Target->Max->z < Min.z ||
             Max.x < Target->Min->x || Max.y < Target->Min->y || Max.z < Target->Min->z)) {
            continue;
        }
        if (Target->Constraction != NULL) {
            continue;
        }
        if (Target->RadiusVec != NULL) {
            Mtx.NonAlignedCopy(*Target->Mtx);
            NuVecNorm((NUVEC *)&Mtx.m[0][0], (NUVEC *)&Mtx.m[0][0]);
            Mtx.m[0][3] = 1.0f;
            NuVecNorm((NUVEC *)&Mtx.m[1][0], (NUVEC *)&Mtx.m[1][0]);
            Mtx.m[1][3] = 1.0f;
            NuVecCross((NUVEC *)&Mtx.m[2][0], (NUVEC *)&Mtx.m[0][0], (NUVEC *)&Mtx.m[1][0]);
            NuVecCross((NUVEC *)&Mtx.m[1][0], (NUVEC *)&Mtx.m[2][0], (NUVEC *)&Mtx.m[0][0]);
            TimeIn = 0.0f;
            TimeOut = ToFi;
            VecA.x = LocalPos.x - Target->RadiusVec->x;
            VecA.y = LocalPos.y - Target->RadiusVec->y;
            VecA.z = LocalPos.z - Target->RadiusVec->z;
            VecB.x = LocalPos.x + Target->RadiusVec->x;
            VecB.y = LocalPos.y + Target->RadiusVec->y;
            VecB.z = LocalPos.z + Target->RadiusVec->z;
            VecA.x = -VecA.x;
            VecA.y = -VecA.y;
            VecA.z = -VecA.z;
            VecB.x = -VecB.x;
            VecB.y = -VecB.y;
            VecB.z = -VecB.z;
            if (LocalDir.x == 0.0f) {
                LocalDir.x = 0.001f;
            }
            if (LocalDir.y == 0.0f) {
                LocalDir.y = 0.001f;
            }
            if (LocalDir.z == 0.0f) {
                LocalDir.z = 0.001f;
            }
            LocalDirRec.x = 1.0f / LocalDir.x;
            LocalDirRec.y = 1.0f / LocalDir.y;
            LocalDirRec.z = 1.0f / LocalDir.z;
            RVecA.x = LocalDirRec.x * VecA.x;
            RVecA.y = LocalDirRec.y * VecA.y;
            RVecA.z = LocalDirRec.z * VecA.z;
            RVecA.w = VecA.w * LocalDirRec.w;
            RVecB.x = LocalDirRec.x * VecB.x;
            RVecB.y = LocalDirRec.y * VecB.y;
            RVecB.z = LocalDirRec.z * VecB.z;
            RVecB.w = LocalDirRec.w * VecB.w;
            NuVecMin((NUVEC *)&VecMin, (NUVEC *)&RVecA, (NUVEC *)&RVecB);
            NuVecMax((NUVEC *)&VecMax, (NUVEC *)&RVecA, (NUVEC *)&RVecB);
            j = 0;
            do {
                if (((float *)&LocalDir)[j] != 0.0f) {
                    if (((float *)&VecMin)[j] > TimeIn) {
                        TimeIn = ((float *)&VecMin)[j];
                    }
                    if (((float *)&VecMax)[j] < TimeOut) {
                        TimeOut = ((float *)&VecMax)[j];
                    }
                    if (TimeIn > TimeOut) {
                        break;
                    }
                } else {
                    Ans = AbsCopy(((float *)&LocalPos)[j]);
                    if (Ans > ((float *)Target->RadiusVec)[j]) {
                        break;
                    }
                }
                j++;
            } while (j < 3);
            if (j == 3) {
                ToFi = TimeIn;
                HitId = Target;
                fMaxSrcOffSqr = TimeIn * TimeIn;
            }
        } else {
            float *mp = Target->Mtx->m[3];
            AP.x = mp[0] - Start.x;
            AP.y = mp[1] - Start.y;
            AP.z = mp[2] - Start.z;
            fMagSqr = AP.x * AP.x + AP.y * AP.y + AP.z * AP.z;
            if (fMagSqr <= Target->RadiusSqr) {
                ToFi = 0.0f;
                HitId = Target;
                break;
            }
            fDot = AP.x * Dir.x + AP.y * Dir.y + AP.z * Dir.z;
            if (fDot > 0.0f) {
                if (VuVecLength(&AP) < ToFi + Target->Radius) {
                    VuVecAddScale(&PX, &Start, &Dir, fDot);
                    float d = VuVecDistSqr((VuVec *)&Target->Mtx->m[3][0], &PX);
                    if (d < fWidthSq + Target->RadiusSqr &&
                        fMagSqr > fMaxSrcOffSqr) {
                        fMaxSrcOffSqr = fMagSqr;
                        NewToFi = NuFsqrt(fMagSqr);
                        HitId = Target;
                    }
                }
            }
        }
    }
    ToFi = NewToFi;
    return HitId;
}

// FUNCTION: BIONICLE 0x4a63f0
int TargetManager::CollideContactDamageTargets(VuMtx &Mtx, VuVec &_Radius) {
    TargetInfo **TargetList;
    TargetInfo *Target;
    VuVec Min;
    VuVec Max;
    int i;

    TargetList = Targets[1 - CurrentTargetList];
    Min.x = Mtx.m[3][0] - _Radius.x;
    Min.y = Mtx.m[3][1] - _Radius.y;
    Min.z = Mtx.m[3][2] - _Radius.z;
    Max.x = _Radius.x + Mtx.m[3][0];
    Max.y = _Radius.y + Mtx.m[3][1];
    Max.z = _Radius.z + Mtx.m[3][2];
    for (i = 0; i < NumTargets[1 - CurrentTargetList]; i++) {
        Target = TargetList[i];
        if (Target->ContactDamage) {
            if (Target->Min == NULL ||
                (!(Target->Max->x < Min.x) && !(Target->Max->y < Min.y) && !(Target->Max->z < Min.z) &&
                 !(Max.x < Target->Min->x) && !(Max.y < Target->Min->y) && !(Max.z < Target->Min->z))) {
                if (Target->DamageFn != NULL) {
                    Target->DamageFn(Target, 1000, 0x40000, -1, 0, 0, 0);
                }
                return Target->ContactDamageAmount;
            }
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4a8490
void TargetManager::GenerateTargetMtx(VuMtx *MtxPtr, VuVec *TPos, VuMtx *CamMtxPtr) {
    VuVec *Row2;
    VuVec *CamPos;

    if (TPos == NULL) {
        NuMtxCopy((NUMTX *)MtxPtr, (NUMTX *)CamMtxPtr);
        return;
    }
    Row2 = (VuVec *)&MtxPtr->m[2][0];
    CamPos = (VuVec *)&CamMtxPtr->m[3][0];
    *Row2 = *TPos;
    Row2->x = Row2->x - CamMtxPtr->m[3][0];
    Row2->y = Row2->y - CamPos->y;
    Row2->z = Row2->z - CamPos->z;
    NuVecNorm((NUVEC *)Row2, (NUVEC *)Row2);
    Row2->w = 1.0f;
    NuVecCross((NUVEC *)&MtxPtr->m[0][0], (NUVEC *)&CamMtxPtr->m[1][0], (NUVEC *)Row2);
    NuVecNorm((NUVEC *)&MtxPtr->m[0][0], (NUVEC *)&MtxPtr->m[0][0]);
    MtxPtr->m[0][3] = 1.0f;
    NuVecCross((NUVEC *)&MtxPtr->m[1][0], (NUVEC *)Row2, (NUVEC *)&MtxPtr->m[0][0]);
    MtxPtr->m[0][3] = 0.0f;
    MtxPtr->m[1][3] = 0.0f;
    MtxPtr->m[2][3] = 0.0f;
    *(VuVec *)&MtxPtr->m[3][0] = *CamPos;
}

// FUNCTION: BIONICLE 0x4a8550
void TargetManager::GenerateTargetMtx(VuMtx *MtxPtr, bh_intptr_t TargetId, VuMtx *CamMtxPtr) {
    GenerateTargetMtx(MtxPtr, TargetId != 0 ? (VuVec *)&((TargetInfo *)TargetId)->Mtx->m[3][0] : NULL, CamMtxPtr);
}

/* Debug draw calls (empty on PC, folded into 0x5af030): a box from a matrix and radii, a box from
 * its corners, and a vector from a position. */
#define DrawDebugBoxMtx ((void (*)(VuMtx *, VuVec *, int, int, int, float))NuEmptyFolded)
#define DrawDebugBox ((void (*)(VuVec *, VuVec *, int, int, int, float))NuEmptyFolded)
#define DrawDebugVec ((void (*)(VuVec *, VuVec *, float, int, int, int, float))NuEmptyFolded)

extern char *DAT_0063a2cc;
extern float DrawTargMin;
extern float DrawTargMax;

// GLOBAL: BIONICLE 0x6076b8
int DrawTargetsHigh = -1;
// GLOBAL: BIONICLE 0x6076bc
float DrawTargetVecScale = 1.0f;
// GLOBAL: BIONICLE 0x607708
unsigned char TargetNameAlpha = 0x40;
// GLOBAL: BIONICLE 0x69aad8
int DrawTargetsLow;

// FUNCTION: BIONICLE 0x4a8a60
void TargetManager::Render(int Flags) {
    int DrawList;
    TargetInfo **TargetPntr;
    char Text[64];
    char TargetName[64];
    VuVec TargetDist;
    float x;
    float y;
    int Colour;
    float RadiusX;
    float RadiusY;
    VuVec TargetMin;
    VuVec TargetMax;
    int i;
    unsigned int col;
    TargetInfo *Target;

    if (Game.GenFlags[0x21] != 0) {
        DrawList = 1 - CurrentTargetList;
        TargetPntr = Targets[DrawList];
        for (i = 0; i < NumTargets[DrawList]; i++, TargetPntr++) {
            Target = *TargetPntr;
            if (i < DrawTargetsLow || i > DrawTargetsHigh) {
                Colour = 0xff00ff;
            } else {
                Colour = 0xff0000;
            }
            if (Game.OverrideTargetScale != 0) {
                RadiusX = Game.OverrideTargetScaleX;
                RadiusY = Game.OverrideTargetScaleY;
                if (Target->Min != NULL) {
                    VuVec Scale;
                    Scale.x = Game.OverrideTargetScaleX;
                    Scale.y = Game.OverrideTargetScaleY;
                    Scale.z = Game.OverrideTargetScaleZ;
                    NuVecSub((NUVEC *)&TargetMin, (NUVEC *)&Target->Mtx->m[3][0], (NUVEC *)&Scale);
                }
                if (Target->Max != NULL) {
                    VuVec Scale;
                    Scale.x = Game.OverrideTargetScaleX;
                    Scale.y = Game.OverrideTargetScaleY;
                    Scale.z = Game.OverrideTargetScaleZ;
                    NuVecAdd((NUVEC *)&TargetMax, (NUVEC *)&Target->Mtx->m[3][0], (NUVEC *)&Scale);
                }
            } else {
                RadiusX = Target->Radius;
                RadiusY = Target->RadiusYScale;
                if (Target->Min != NULL) {
                    VuVec t;
                    t = *Target->Min;
                    TargetMin = t;
                }
                if (Target->Max != NULL) {
                    VuVec t;
                    t = *Target->Max;
                    TargetMax = t;
                }
            }
            if (Target->RadiusVec != NULL) {
                DrawDebugBoxMtx(Target->Mtx, Target->RadiusVec, Colour, 1, 2, 2500.0f);
            } else {
                DrawDebugSphere7((VuVec *)&Target->Mtx->m[3][0], RadiusX, RadiusY, Colour, 1, 2, 2500.0f);
            }
            if (Target->Min != NULL) {
                DrawDebugBox(&TargetMin, &TargetMax, 0xffffff, 1, 2, 2500.0f);
            }
            if (Target->Velocity != NULL) {
                DrawDebugVec((VuVec *)&Target->Mtx->m[3][0], Target->Velocity, DrawTargetVecScale, Colour, 1, 2, 2500.0f);
            }
            if (Target->Mtx != NULL) {
                VuMtx *Mtx = Target->Mtx;
                TargetDist.x = ((VuVec *)&((Camera *)DAT_0063a2cc)->CamDrawMtx.m[3][0])->x - Mtx->m[3][0];
                TargetDist.y = ((VuVec *)&((Camera *)DAT_0063a2cc)->CamDrawMtx.m[3][0])->y - Mtx->m[3][1];
                TargetDist.z = ((VuVec *)&((Camera *)DAT_0063a2cc)->CamDrawMtx.m[3][0])->z - Mtx->m[3][2];
                float Dist = VuVecLength(&TargetDist);
                if (TheTargetManager != NULL) {
                    TheTargetManager->GetName(TargetName, Target);
                }
                if (Dist > DrawTargMin && Dist <= DrawTargMax) {
                    // STRING: BIONICLE 0x5d88bc
                    sprintf(Text, "%s: [%1.1f]", TargetName, (double)Dist);
                    col = (unsigned int)TargetNameAlpha << 24;
                    switch (Target->type) {
                    case 1:
                        col |= 0x80;
                        break;
                    case 2:
                        col |= 0x8000;
                        break;
                    default:
                        col |= 0x808080;
                        break;
                    }
                    NuQFntPushPrintMode(2);
                    NuQFntSet(NULL);
                    NuQFntSetScale(NULL, 2.0f, 2.0f);
                    NuQFntSetColour(NULL, col);
                    GenerateTargetScreenCoordsFromLoc((VuVec *)&Target->Mtx->m[3][0], &DAT_00652cbc->CameraMtx, &x, &y);
                    x = x * 0.0015625f;
                    x = x + x - 1.0f;
                    y = y * 0.0020833334f;
                    y = -(y + y - 1.0f);
                    NuQFntMove(NULL, x, y, 0.0f);
                    NuQFntPrintU(NULL, Text);
                    NuQFntSetScale(NULL, 1.0f, 1.0f);
                    NuQFntPopPrintMode();
                }
            }
        }
    }
}
