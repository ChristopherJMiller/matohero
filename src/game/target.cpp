extern "C" {
#include "nustring.h"
#include "nuvec.h"
#include "nuvec4.h"
#include "numtx.h"
#include "nucamera.h"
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

extern "C" int sprintf(char *buffer, const char *format, ...);

/* Placeholder globals of other game files. */
extern volatile int DAT_0069aacc;
extern TargetInfo *DAT_006076b4;
extern float DAT_006076b0;
extern float DAT_006076c8;
extern float DAT_00607704;
extern float DAT_00607700;
extern FPSPlayer *DAT_00652cbc;
extern float FRAMETIME;
extern GUIMaker *theGuiMaker;
extern LevelManager *DAT_006517c0;
extern int DAT_0064e240; /* Game.ViewTargetCollision */
extern int DAT_006076dc;
extern char *DAT_0064e1f8; /* Game.GenFlags */

// GLOBAL: BIONICLE 0x69aad4
TargetManager *TheTargetManager;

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
int TargetManager::RemoveDependancies(int DepType, int Id) {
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
                NuStrCpy(targetName, **(char ***)((char *)Target->DamageFnDataParent + 4));
            }
        } else {
            sprintf(targetName, **(char ***)((char *)Target->DamageFnDataParent + 0x20));
        }
    }
    if (Target->Shootable != NULL) {
        sprintf(targetName, Target->Shootable->Name);
    } else if (Target->Constraction != NULL) {
        sprintf(targetName, Target->Constraction->CutsceneName);
    }
}

// FUNCTION: BIONICLE 0x4a5e10
int TargetManager::TargetValid(int TargetId) {
    int i;
    TargetInfo **TargetList;

    if (TargetId != 0) {
        TargetList = Targets[1 - CurrentTargetList];
        for (i = 0; i < NumTargets[1 - CurrentTargetList]; i++) {
            if ((int)TargetList[i] == TargetId) {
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
    float Tofi;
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
    if (DAT_0064e240) {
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
            float Recip = 1.0f / Dist;
            Rel.x = Rel.x * Recip;
            Rel.y = Rel.y * Recip;
            Rel.z = Rel.z * Recip;
            Tofi = Dist - 0.5f;
            VuVecAddScale(&TempStart, &Start, &Rel, 0.5f);
            if (DAT_0064e1f8[0x10] && SceneMgr->RayCast(TempStart, Rel, Tofi, 6, NULL)) {
                VuVecAddScale(&Temp, &TempStart, &Rel, Tofi);
                if (DAT_0064e240) {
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
            if (DAT_0064e240) {
                DrawDebugSphere((VuVec *)&Target->Mtx->m[3][0], 2.0f, 0xff00, 0, 2, 2500.0f);
            }
            DamageVal = (int)Damage;
            if (DamageVal != 0) {
                Impulse = Rel;
                NuVecNorm((NUVEC *)&Impulse, (NUVEC *)&Impulse);
                Scale = (float)DamageVal;
                Impulse.x = Impulse.x * Scale;
                Impulse.w = 1.0f;
                Impulse.y = Impulse.y * Scale;
                Impulse.z = Impulse.z * Scale;
                if (Target->DamageFn != NULL) {
                    Target->DamageFn(Target, DamageVal, DamageFlags, -1, Owner, 0, &Impulse);
                }
            }
        } else if (DAT_0064e240) {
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
VuVec *GetTargetPos(int TargetId) {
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
float TargetManager::FindTargetVal(int TargetId, VuMtx *Mtx) {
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

    if (DAT_00652cbc != NULL) {
        NuVecInvMtxTransform((NUVEC *)&Pos, (NUVEC *)&Target->Mtx->m[3][0], (NUMTX *)&DAT_00652cbc->UseCamMtx);
        if (Pos.z > 0.3f && Pos.z <= 30.0f) {
            Recip = 1.0f / Pos.z;
            float Yr = Pos.y * Recip;
            if (AbsCopy(Pos.x) * Recip < 0.6f && NuFabs(Yr) < 0.6f) {
                return 1;
            }
        }
        return 0;
    }
    return 1;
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

// FUNCTION: BIONICLE 0x4a8340
void TargetManager::GenerateTargetScreenCoordsFromLoc(VuVec *Pos, VuMtx *CamMtx, float *XPos, float *YPos) {
    VuVec Diff;
    NUVEC4 Scr;
    float Recip;

    if (Pos != NULL) {
        Diff = DAT_00652cbc->Pos - *Pos;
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

// FUNCTION: BIONICLE 0x4a6520
TargetInfo *TargetManager::HitTarget(VuVec &Start, VuVec &Dir, float &ToFi, int FavouredTargetId, TargetInfo *Self, int *SubTargetId) {
    TargetInfo **TargetList;
    TargetInfo *Target;
    TargetInfo *HitId;
    VuVec TempDir;
    VuVec Min;
    VuVec Max;
    VuVec Stop;
    VuVec PAcrossQA;
    VuVec QA;
    VuVec PA;
    VuVec Rel;
    VuVec LocalPos;
    VuVec LocalDir;
    VuVec LocalDirRec;
    VuVec VecA;
    VuVec VecB;
    VuVec VecMin;
    VuVec VecMax;
    VuVec RVecA;
    VuVec RVecB;
    VuMtx Mtx;
    float b;
    float c;
    float Root;
    float RootSqr;
    float AnsB;
    float Ans;
    float TempDirMag;
    float ScaleSqr;
    float BestScaleSqr;
    float TimeIn;
    float TimeOut;
    float PQSqr;
    int i;
    int j;

    TargetList = Targets[1 - CurrentTargetList];
    TempDir = Dir;
    HitId = NULL;
    VuVecAddScale(&Stop, &Start, &Dir, ToFi);
    NuVecMin((NUVEC *)&Min, (NUVEC *)&Start, (NUVEC *)&Stop);
    NuVecMax((NUVEC *)&Max, (NUVEC *)&Start, (NUVEC *)&Stop);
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
        if (Target->RadiusVec == NULL) {
            Rel.x = Start.x - Target->Mtx->m[3][0];
            Rel.y = Start.y - Target->Mtx->m[3][1];
            Rel.z = Start.z - Target->Mtx->m[3][2];
            if (Target->RadiusYScale > 0.0f) {
                Rel.y = Rel.y / Target->RadiusYScale;
            }
            c = (Rel.z * Rel.z + Rel.x * Rel.x + Rel.y * Rel.y) - Target->RadiusSqr;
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
                    if (TempDirMag != 0.0f) {
                        b = (TempDir.z * Rel.z + TempDir.x * Rel.x + TempDir.y * Rel.y) / TempDirMag;
                    } else {
                        b = -1.0f;
                    }
                } else {
                    TempDirMag = 1.0f;
                    b = Rel.z * Dir.z + Rel.y * Dir.y + Rel.x * Dir.x;
                }
                RootSqr = b * b - c;
                if (RootSqr >= 0.0f) {
                    Root = NuFsqrt(RootSqr);
                    AnsB = -b - Root;
                    if (AnsB < 0.0f) {
                        Ans = Root - b;
                    } else {
                        Ans = AnsB;
                    }
                    Ans = Ans * TempDirMag;
                    if (Ans >= 0.0f && Ans <= ToFi) {
                        ToFi = Ans;
                        HitId = Target;
                    }
                }
            }
        } else {
            NuMtxCopy((NUMTX *)&Mtx, (NUMTX *)Target->Mtx);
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
            VecA.x = -(LocalPos.x - Target->RadiusVec->x);
            VecA.z = LocalPos.z - Target->RadiusVec->z;
            LocalDirRec.x = 1.0f / LocalDir.x;
            LocalDirRec.y = 1.0f / LocalDir.y;
            LocalDirRec.z = 1.0f / LocalDir.z;
            RVecA.x = LocalDirRec.x * VecA.x;
            RVecA.y = LocalDirRec.y * -(LocalPos.y - Target->RadiusVec->y);
            RVecA.z = LocalDirRec.z * -VecA.z;
            RVecA.w = LocalDirRec.w * VecA.w;
            RVecB.x = LocalDirRec.x * -(LocalPos.x + Target->RadiusVec->x);
            RVecB.y = LocalDirRec.y * -(LocalPos.y + Target->RadiusVec->y);
            RVecB.z = LocalDirRec.z * -(LocalPos.z + Target->RadiusVec->z);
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
        }
    }
    if (HitId != NULL) {
        VuVecAddScale(&Stop, &Start, &Dir, ToFi);
        if (SubTargetId != NULL) {
            if (HitId->SubTargetFn != NULL) {
                ((void (*)(TargetInfo *))HitId->SubTargetFn)(HitId);
            }
            *SubTargetId = -1;
            BestScaleSqr = 1.0f;
            PQSqr = (Stop.x - Start.x) * (Stop.x - Start.x) + (Stop.y - Start.y) * (Stop.y - Start.y) +
                    (Stop.z - Start.z) * (Stop.z - Start.z);
            if (PQSqr > 0.01f && HitId->NumSubTargets > 0) {
                float InvPQSqr = 1.0f / PQSqr;
                for (i = 0; i < HitId->NumSubTargets; i++) {
                    PA.x = HitId->SubTargetOffsets[i].x - Start.x;
                    PA.y = HitId->SubTargetOffsets[i].y - Start.y;
                    PA.z = HitId->SubTargetOffsets[i].z - Start.z;
                    QA.x = HitId->SubTargetOffsets[i].x - Stop.x;
                    QA.y = HitId->SubTargetOffsets[i].y - Stop.y;
                    QA.z = HitId->SubTargetOffsets[i].z - Stop.z;
                    NuVecCross((NUVEC *)&PAcrossQA, (NUVEC *)&PA, (NUVEC *)&QA);
                    ScaleSqr = ((PAcrossQA.x * PAcrossQA.x + PAcrossQA.y * PAcrossQA.y + PAcrossQA.z * PAcrossQA.z) * InvPQSqr) /
                               (HitId->SubTargetOffsets[i].w * HitId->SubTargetOffsets[i].w);
                    if (ScaleSqr <= BestScaleSqr) {
                        *SubTargetId = i;
                        BestScaleSqr = ScaleSqr;
                    }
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
    VuVec Stop;
    VuVec Off;
    VuVec Min;
    VuVec Max;
    VuVec PX;
    VuVec LocalPos;
    VuVec LocalDir;
    VuVec LocalDirRec;
    VuVec VecA;
    VuVec VecB;
    VuVec RVecA;
    VuVec RVecB;
    VuVec VecMin;
    VuVec VecMax;
    VuMtx Mtx;
    float fMaxSrcOffSqr;
    float NewToFi;
    float TimeIn;
    float TimeOut;
    float fWidthSq;
    float fMagSqr;
    float fMag;
    float fDot;
    float Abs;
    int i;
    int j;

    fWidthSq = fWidth * fWidth;
    NewToFi = ToFi;
    TargetList = Targets[1 - CurrentTargetList];
    HitId = NULL;
    fMaxSrcOffSqr = 0.0f;
    VuVecAddScale(&Stop, &Start, &Dir, NewToFi);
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
        if (Target->RadiusVec == NULL) {
            Off.x = Target->Mtx->m[3][0] - Start.x;
            Off.y = Target->Mtx->m[3][1] - Start.y;
            Off.z = Target->Mtx->m[3][2] - Start.z;
            fMagSqr = Off.x * Off.x + Off.y * Off.y + Off.z * Off.z;
            if (fMagSqr <= Target->RadiusSqr) {
                ToFi = 0.0f;
                HitId = Target;
                break;
            }
            fDot = Off.x * Dir.x + Off.y * Dir.y + Off.z * Dir.z;
            if (fDot > 0.0f) {
                fMag = VuVecLength(&Off);
                if (fMag < ToFi + Target->Radius) {
                    VuVecAddScale(&PX, &Start, &Dir, fDot);
                    if (VuVecDistSqr((VuVec *)&Target->Mtx->m[3][0], &PX) < fWidthSq + Target->RadiusSqr &&
                        fMaxSrcOffSqr < fMagSqr) {
                        NewToFi = NuFsqrt(fMagSqr);
                        HitId = Target;
                        fMaxSrcOffSqr = fMagSqr;
                    }
                }
            }
        } else {
            NuMtxCopy((NUMTX *)&Mtx, (NUMTX *)Target->Mtx);
            NuVecNorm((NUVEC *)&Mtx.m[0][0], (NUVEC *)&Mtx.m[0][0]);
            Mtx.m[0][3] = 1.0f;
            NuVecNorm((NUVEC *)&Mtx.m[1][0], (NUVEC *)&Mtx.m[1][0]);
            Mtx.m[1][3] = 1.0f;
            NuVecCross((NUVEC *)&Mtx.m[2][0], (NUVEC *)&Mtx.m[0][0], (NUVEC *)&Mtx.m[1][0]);
            NuVecCross((NUVEC *)&Mtx.m[1][0], (NUVEC *)&Mtx.m[2][0], (NUVEC *)&Mtx.m[0][0]);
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
            RVecA.w = LocalDirRec.w * VecA.w;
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
                    Abs = AbsCopy(((float *)&LocalPos)[j]);
                    if (Abs > ((float *)Target->RadiusVec)[j]) {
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
void TargetManager::GenerateTargetMtx(VuMtx *MtxPtr, int TargetId, VuMtx *CamMtxPtr) {
    GenerateTargetMtx(MtxPtr, TargetId != 0 ? (VuVec *)&((TargetInfo *)TargetId)->Mtx->m[3][0] : NULL, CamMtxPtr);
}
