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

/* game/target.cpp (PC 0x4a5b30-0x4a8e80; PS2: Bionicle.ps2/target.cpp). */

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
            if (TargetList[i] == target) {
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
    int Count = 0;
    TargetInfo **TargetList = Targets[1 - CurrentTargetList];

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
