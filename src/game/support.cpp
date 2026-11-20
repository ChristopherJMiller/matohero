#include "support.h"

extern "C" {
#include "nuvec.h"
#include "nutrig.h"
#include "nuspline.h"
#include "nugscn.h"
#include "nustring.h"
#include "numem.h"
#include "nurand.h"
#include "folded.h"
#include "nuspecial.h"
#include "nufloat.h"
#include "nuvu0.h"
#include <stdlib.h>
#include <string.h>
#include <float.h>
}
#include "edlevel/edspline.h"
#include "charsys/charbase.h"

/* game/support.cpp (PC 0x4a1650-0x4a5e10). */

/* The Dyno SDK's constant vectors: dynamic constructors on the PS2, static data on PC, so
 * plain structs here. */
struct __declspec(align(16)) VuVecData {
    float x;
    float y;
    float z;
    float w;
};

// GLOBAL: BIONICLE 0x607610
VuVecData v000 = {0.0f, 0.0f, 0.0f, 1.0f};

// GLOBAL: BIONICLE 0x607620
VuVecData v100 = {1.0f, 0.0f, 0.0f, 1.0f};

// GLOBAL: BIONICLE 0x607630
VuVecData v010 = {0.0f, 1.0f, 0.0f, 1.0f};

// GLOBAL: BIONICLE 0x607640
VuVecData v001 = {0.0f, 0.0f, 1.0f, 1.0f};

// GLOBAL: BIONICLE 0x607650
VuVecData v111 = {1.0f, 1.0f, 1.0f, 1.0f};

// GLOBAL: BIONICLE 0x607660
VuVecData v121 = {1.0f, 2.0f, 1.0f, 1.0f};

// GLOBAL: BIONICLE 0x607670
VuVecData vp2p2p2 = {0.2f, 0.2f, 0.2f, 1.0f};

// GLOBAL: BIONICLE 0x607680
VuVecData v0m10 = {0.0f, -1.0f, 0.0f, 1.0f};

// GLOBAL: BIONICLE 0x607690
VuVecData v00m1 = {0.0f, 0.0f, -1.0f, 1.0f};

// GLOBAL: BIONICLE 0x6076a0
VuVecData vHundredthXZ = {0.01f, 0.0f, 0.01f, 1.0f};

#define V000 (*(VuVec *)&v000)
#define V010 (*(VuVec *)&v010)

// GLOBAL: BIONICLE 0x69aac0
float FRAMETIME;

extern SplineEditor theSplineEditor;

/* The debug draw calls (empty on PC, folded into 0x5af030): a sphere and a line. */
#define DrawDebugSphere ((void (*)(VuVec *, float, int, int, int, float))NuEmptyFolded)
#define DrawDebugLine ((void (*)(VuVec *, VuVec *, int, int, int, float))NuEmptyFolded)

/* Only what the flash helper touches of the GUI's window (gui/guimaker/guimaker.h has the
 * rest, but its templates clash with the editor's headers): the active flag and the
 * eleventh virtual, Activate. */
class GUIWindow {
public:
    char pad[0x54];
    unsigned short active : 1;

    virtual void Slot0();
    virtual void Slot1();
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot4();
    virtual void Slot5();
    virtual void Slot6();
    virtual void Slot7();
    virtual void Slot8();
    virtual void Slot9();
    virtual void Activate(int b);
};

struct GameSystem {
    int RemoveDependancies(int DepType, int Id);
};
extern GameSystem Game;

/* True if the point is strictly inside the box on all three axes (register arguments:
 * the original passes them in ecx, edx and esi). */
// FUNCTION: BIONICLE 0x4a1650
static int InsideBox(VuVec *Pos, VuVec *Min, VuVec *Max) {
    return Pos->x > Min->x && Pos->x < Max->x && Pos->y > Min->y && Pos->y < Max->y && Pos->z > Min->z && Pos->z < Max->z;
}

// FUNCTION: BIONICLE 0x4a16b0
void NuGScnRemoveEmpty(NUGSCN **ScenePtrPtr) {
    if (ScenePtrPtr != NULL && *ScenePtrPtr != NULL) {
        NuGScnRemove(*ScenePtrPtr);
        *ScenePtrPtr = NULL;
    }
}

// FUNCTION: BIONICLE 0x4a16d0
int SafeCharBaseCloseCharDef(CHARDEF *CharDef) {
    if (CharDef == NULL) {
        return 0;
    }
    Game.RemoveDependancies(0, (int)CharDef);
    charbaseCloseCharDef(CharDef);
    return CharDef->refcnt;
}

// FUNCTION: BIONICLE 0x4a1700
int FindBestSplineIndxForwards(BIOSPLINE *Spline, VuVec *Pos, int Indx) {
    int BestIndx;
    int Count;
    float ABdotAP;
    float SegMagSqr;
    VuVec AP;
    VuVec SegDir;
    int Last;

    Count = 4;
    if (Spline == NULL) {
        return -1;
    }
    if (Indx < 0) {
        Indx = 0;
    }
    Last = Spline->NumPoints - 1;
    BestIndx = Indx;
    while (Indx < Last) {
        AP.x = Pos->x - Spline->Points[Indx].x;
        AP.y = Pos->y - Spline->Points[Indx].y;
        AP.z = Pos->z - Spline->Points[Indx].z;
        if (Spline->SegDir != NULL && Spline->SegMagSqr != NULL) {
            ABdotAP = AP.x * Spline->SegDir[Indx].x + AP.y * Spline->SegDir[Indx].y + AP.z * Spline->SegDir[Indx].z;
            SegMagSqr = Spline->SegMagSqr[Indx];
        } else {
            SegDir.x = Spline->Points[Indx + 1].x - Spline->Points[Indx].x;
            SegDir.y = Spline->Points[Indx + 1].y - Spline->Points[Indx].y;
            SegDir.z = Spline->Points[Indx + 1].z - Spline->Points[Indx].z;
            ABdotAP = AP.x * SegDir.x + AP.y * SegDir.y + AP.z * SegDir.z;
            SegMagSqr = SegDir.x * SegDir.x + SegDir.y * SegDir.y + SegDir.z * SegDir.z;
        }
        if (Indx == 0 && ABdotAP <= 0.0f) {
            return -1;
        }
        if (ABdotAP > SegMagSqr) {
            Indx++;
            BestIndx = Indx;
            Count = 4;
        } else {
            Count--;
            if (Count <= 0) {
                break;
            }
            Indx++;
        }
    }
    return BestIndx;
}

// FUNCTION: BIONICLE 0x4a1850
void TidyMtx(VuMtx *Mtx) {
    Mtx->m[0][3] = 0.0f;
    Mtx->m[1][3] = 0.0f;
    Mtx->m[2][3] = 0.0f;
    Mtx->m[3][3] = 1.0f;
}

// FUNCTION: BIONICLE 0x4a1ae0
int InsideSpline(BIOSPLINE *Spline, VuVec *Pos) {
    VuVec *Pnts;
    int Count;
    float PosX;
    float PosZ;
    float KVal;
    float IntersectZ;
    int j;

    if (Spline == NULL || !InsideBox(Pos, &Spline->Min, &Spline->Max)) {
        return 0;
    }
    PosX = Pos->x;
    PosZ = Pos->z;
    Pnts = Spline->Points;
    Count = 0;
    for (j = 0; j < Spline->NumPoints - 1; j++, Pnts++) {
        if ((Pnts[0].x < PosX && Pnts[1].x >= PosX) || (Pnts[0].x > PosX && Pnts[1].x <= PosX)) {
            if (Pnts[0].z >= PosZ && Pnts[1].z >= PosZ) {
                Count++;
            } else if (Pnts[0].z >= PosZ || Pnts[1].z >= PosZ) {
                KVal = (PosX - Pnts[0].x) / (Pnts[1].x - Pnts[0].x);
                IntersectZ = KVal * (Pnts[1].z - Pnts[0].z) + Pnts[0].z;
                if (IntersectZ >= PosZ) {
                    Count++;
                }
            }
        }
    }
    return Count & 1;
}

// FUNCTION: BIONICLE 0x4a1e50
void DrawSpline(BIOSPLINE *Spline, float Radius, int ColA, int ColB, int DrawNow, int DrawFlags, float ViewDistSqr) {
    int i;

    if (Spline != NULL) {
        for (i = 0; i < Spline->NumPoints - 1; i++) {
            if (i != 0) {
                DrawDebugSphere(&Spline->Points[i], Radius, ColA, DrawNow, DrawFlags, ViewDistSqr);
            } else {
                DrawDebugSphere(Spline->Points, Radius + Radius, ColB, DrawNow, DrawFlags, ViewDistSqr);
            }
            DrawDebugLine(&Spline->Points[i], &Spline->Points[i + 1], ColB, DrawNow, DrawFlags, ViewDistSqr);
        }
        if (!Spline->Closed) {
            DrawDebugSphere(&Spline->Points[Spline->NumPoints - 1], Radius, ColA, DrawNow, DrawFlags, ViewDistSqr);
        }
    }
}

/* The spline's size: the scene spline's point count, or the editor spline's knots (or, with
 * AllPoints, its generated points when it has more). */
__inline int GenSplineGetNumPoints(void *Source, splinetype Type, int AllPoints) {
    switch (Type) {
    case SPLINE_STANDARD:
        return ((NUGSPLINE *)Source)->len;
    case SPLINE_EDBSPLINE:
        if (AllPoints && ((EdBSpline *)Source)->numPnts > ((EdBSpline *)Source)->numKnots) {
            return ((EdBSpline *)Source)->numPnts;
        }
        return ((EdBSpline *)Source)->numKnots;
    }
    return 0;
}

/* GenSplineGetPoint's body, for the callers that inline it. */
__inline void GenSplineGetPointInline(void *Source, splinetype Type, int AllPoints, int Indx, VuVec *Point) {
    if (Indx >= 0 && Indx < GenSplineGetNumPoints(Source, Type, AllPoints)) {
        switch (Type) {
        case SPLINE_STANDARD: {
            NUVEC *p = &((NUVEC *)((NUGSPLINE *)Source)->pts)[Indx];

            Point->x = p->x;
            Point->y = p->y;
            Point->z = p->z;
            Point->w = 0.0f;
            return;
        }
        case SPLINE_EDBSPLINE: {
            EdBSpline *s = (EdBSpline *)Source;

            if (AllPoints && s->numPnts > s->numKnots) {
                NuMemMove(Point, &theSplineEditor.Pnts[s->pntIx + Indx], 16);
            } else {
                NuMemMove(Point, &s->knots[Indx], 16);
            }
            return;
        }
        }
    } else {
        *Point = V000;
    }
}

// FUNCTION: BIONICLE 0x4a1f20
void GenSplineGetPoint(void *Source, splinetype Type, int AllPoints, int Indx, VuVec *Point) {
    if (Indx >= 0 && Indx < GenSplineGetNumPoints(Source, Type, AllPoints)) {
        switch (Type) {
        case SPLINE_STANDARD: {
            NUVEC *p = &((NUVEC *)((NUGSPLINE *)Source)->pts)[Indx];

            Point->x = p->x;
            Point->y = p->y;
            Point->z = p->z;
            Point->w = 0.0f;
            return;
        }
        case SPLINE_EDBSPLINE: {
            EdBSpline *s = (EdBSpline *)Source;

            if (AllPoints && s->numPnts > s->numKnots) {
                NuMemMove(Point, &theSplineEditor.Pnts[s->pntIx + Indx], 16);
            } else {
                NuMemMove(Point, &s->knots[Indx], 16);
            }
            return;
        }
        }
    } else {
        *Point = V000;
    }
}

// FUNCTION: BIONICLE 0x4a2020
void GenSplineGetPoint(SPLINEHOLDER *Holder, int AllPoints, int Indx, VuVec *Point) {
    GenSplineGetPoint(Holder->Data, Holder->Type, AllPoints, Indx, Point);
}

// FUNCTION: BIONICLE 0x4a2050
char *GenSplineGetName(SPLINEHOLDER *Holder) {
    if (Holder->Data != NULL) {
        switch (Holder->Type) {
        case SPLINE_STANDARD:
            return ((NUGSPLINE *)Holder->Data)->name;
        case SPLINE_EDBSPLINE:
            return (char *)Holder->Data;
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4a2070
int GenSplineGetNumPoints(SPLINEHOLDER *Holder, int AllPoints) {
    if (Holder != NULL && Holder->Data != NULL) {
        return GenSplineGetNumPoints(Holder->Data, Holder->Type, AllPoints);
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4a20b0
void GenSplineGetDirMtx(SPLINEHOLDER *Holder, VuVec *Upwards, VuMtx *Mtx) {
    VuVec B;
    VuVec *Row0;
    VuVec *Row1;
    VuVec *Row2;
    VuVec *Row3;

    if (Holder != NULL) {
        Row0 = (VuVec *)Mtx->m[0];
        Row1 = (VuVec *)Mtx->m[1];
        Row2 = (VuVec *)Mtx->m[2];
        Row3 = (VuVec *)Mtx->m[3];
        GenSplineGetPointInline(Holder->Data, Holder->Type, 0, 0, Row3);
        GenSplineGetPointInline(Holder->Data, Holder->Type, 0, 1, &B);
        if (Upwards != NULL) {
            *Row1 = *Upwards;
        } else {
            *Row1 = V010;
        }
        Row2->x = B.x - Row3->x;
        Row2->y = B.y - Row3->y;
        Row2->z = B.z - Row3->z;
        NuVecCross((NUVEC *)Row0, (NUVEC *)Row1, (NUVEC *)Row2);
        if (Upwards != NULL) {
            NuVecCross((NUVEC *)Row2, (NUVEC *)Row0, (NUVEC *)Row1);
        } else {
            NuVecCross((NUVEC *)Row1, (NUVEC *)Row2, (NUVEC *)Row0);
        }
        NuVecNorm((NUVEC *)Row0, (NUVEC *)Row0);
        Row0->w = 1.0f;
        NuVecNorm((NUVEC *)Row1, (NUVEC *)Row1);
        Row1->w = 1.0f;
        NuVecNorm((NUVEC *)Row2, (NUVEC *)Row2);
        Row2->w = 1.0f;
        TidyMtx(Mtx);
    }
}

// FUNCTION: BIONICLE 0x4a22a0
int GenSplineFindAllBeg(NUGSCN *Scene, char *Name, SPLINEHOLDER *GenSplines, int MaxSplines) {
    NUGSPLINE *Splines[100];
    int Num;
    int Max;
    int i;

    Num = 0;
    if (MaxSplines <= 0) {
        return 0;
    }
    Max = 100;
    if (MaxSplines < 100) {
        Max = MaxSplines;
    }
    if (Scene != NULL) {
        Num = NuSplineFindAllBeg(Scene, Name, Splines, Max);
    }
    for (i = 0; i < Num; i++) {
        GenSplines[i].Data = Splines[i];
        GenSplines[i].Name = Splines[i]->name;
        GenSplines[i].Type = SPLINE_STANDARD;
    }
    for (i = 0; i < theSplineEditor.numSplines && Num < MaxSplines; i++) {
        if (NuStrNICmp(Name, theSplineEditor.Splines[i].name, -1) == 0) {
            GenSplines[Num].Data = &theSplineEditor.Splines[i];
            GenSplines[Num].Name = theSplineEditor.Splines[i].name;
            GenSplines[Num].Type = SPLINE_EDBSPLINE;
            Num++;
        }
    }
    return Num;
}

/* GenSplineGetName's switch, inlined into the sort (no null test on the holder). */
__inline char *GenSplineGetNameInline(SPLINEHOLDER *Holder) {
    if (Holder->Data != NULL) {
        switch (Holder->Type) {
        case SPLINE_STANDARD:
            return ((NUGSPLINE *)Holder->Data)->name;
        case SPLINE_EDBSPLINE:
            return (char *)Holder->Data;
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4a2380
void GenSplineSort(SPLINEHOLDER *GenSplines, int NumSplines) {
    int Sorted;
    char *NameA;
    char *NameB;
    SPLINEHOLDER TempSpline;
    int i;
    int j;

    do {
        Sorted = 1;
        for (i = 0; i < NumSplines; i++) {
            NameA = GenSplineGetNameInline(&GenSplines[i]);
            for (j = i + 1; j < NumSplines; j++) {
                NameB = GenSplineGetNameInline(&GenSplines[j]);
                if (NuStrICmp(NameA, NameB) > 0) {
                    TempSpline = GenSplines[i];
                    GenSplines[i] = GenSplines[j];
                    GenSplines[j] = TempSpline;
                    NameA = NameB;
                    Sorted = 0;
                }
            }
        }
    } while (!Sorted);
}

// FUNCTION: BIONICLE 0x4a24a0
int GenSplineFind(NUGSCN *Scene, char *Name, SPLINEHOLDER *Holder) {
    int i;

    Holder->Data = NuSplineFind(Scene, Name);
    if (Holder->Data != NULL) {
        Holder->Type = SPLINE_STANDARD;
        Holder->Name = ((NUGSPLINE *)Holder->Data)->name;
        return (int)Holder->Data;
    }
    for (i = 0; i < theSplineEditor.numSplines; i++) {
        if (NuStrICmp(Name, theSplineEditor.Splines[i].name) == 0) {
            Holder->Name = theSplineEditor.Splines[i].name;
            Holder->Data = &theSplineEditor.Splines[i];
            Holder->Type = SPLINE_EDBSPLINE;
            break;
        }
    }
    return (int)Holder->Data;
}

// FUNCTION: BIONICLE 0x4a2520
float MoveAlongSpline(BIOSPLINE *Spline, float KVal, float MoveDist) {
    int Indx;
    float Frac;
    float Remain;
    int NumSegs;

    Indx = (int)KVal;
    Frac = KVal - (float)Indx;
    NumSegs = Spline->NumPoints - 1;
    if (Indx >= 0 && Indx <= NumSegs) {
        while (MoveDist > 0.0f && Indx <= NumSegs) {
            Remain = (1.0f - Frac) * Spline->SegMag[Indx];
            if (Remain >= MoveDist) {
                KVal = MoveDist / Spline->SegMag[Indx] + KVal;
                MoveDist = 0.0f;
            } else {
                KVal = (float)Indx + 1.0f;
                MoveDist -= Remain;
            }
            Frac = 0.0f;
            Indx++;
        }
        while (MoveDist < 0.0f && Indx >= 0) {
            Remain = Frac * Spline->SegMag[Indx];
            if (Remain >= -MoveDist) {
                KVal = MoveDist / Spline->SegMag[Indx] + KVal;
                MoveDist = 0.0f;
            } else {
                KVal = (float)Indx;
                MoveDist += Remain;
            }
            Frac = 1.0f;
            Indx--;
        }
    }
    return MoveDist + KVal;
}

// FUNCTION: BIONICLE 0x4a2650
int MaxNameIdList(NAMEID *List) {
    int Max;

    Max = 0;
    while (List->Name != NULL) {
        if (List->Id > Max) {
            Max = List->Id;
        }
        List++;
    }
    return Max;
}

// FUNCTION: BIONICLE 0x4a2680
int ConvertNameToId(NAMEID *List, char *Name) {
    while (List->Name != NULL) {
        if (NuStrICmp(Name, List->Name) == 0) {
            return List->Id;
        }
        List++;
    }
    return -1;
}

// FUNCTION: BIONICLE 0x4a26c0
char *ConvertIdToName(NAMEID *List, int Id) {
    while (List->Name != NULL) {
        if (Id == List->Id) {
            return List->Name;
        }
        List++;
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4a26f0
void NewSeekLinear(float *Val, float Target, float Inc, float Dec) {
    float v;

    v = *Val;
    if (v > Target) {
        v = v - FRAMETIME * Dec;
        if (v < Target) {
            v = Target;
        }
    } else {
        v = v + FRAMETIME * Inc;
        if (v > Target) {
            v = Target;
        }
    }
    *Val = v;
}

// FUNCTION: BIONICLE 0x4a2740
void NewSeekHalfLife(float *Val, float Target, float PowVal) {
    *Val = (Target - *Val) * PowVal + *Val;
}

// FUNCTION: BIONICLE 0x4a2760
void NewSeekHalfLife(VuVec *Val, VuVec *Target, float PowVal) {
    VuVec D;
    VuVec R;

    D.x = Target->x - Val->x;
    D.y = Target->y - Val->y;
    D.z = Target->z - Val->z;
    R.x = D.x * PowVal;
    R.y = D.y * PowVal;
    R.z = D.z * PowVal;
    Val->x = R.x + Val->x;
    Val->y = R.y + Val->y;
    Val->z = R.z + Val->z;
}

// FUNCTION: BIONICLE 0x4a27b0
void NewSeekHalfLife(short *Ang, short TargAng, float PowVal) {
    *Ang = (short)((short)(TargAng - *Ang) * PowVal + *Ang);
}

// FUNCTION: BIONICLE 0x4a27f0
int ProcessTimer(float &Timer, float Speed) {
    Timer -= FRAMETIME;
    if (Timer <= 0.0f) {
        Timer = 0.0f;
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4a3be0
void AlternateFlashGuiWindows(GUIWindow *WinA, GUIWindow *WinB, int &Toggle) {
    if (WinA != NULL) {
        if (WinB != NULL) {
            if (Toggle) {
                if (!WinA->active) {
                    WinB->Activate(1);
                    Toggle = !Toggle;
                }
            } else if (!WinB->active) {
                WinA->Activate(1);
                Toggle = !Toggle;
            }
        } else if (!WinA->active) {
            WinA->Activate(1);
        }
    } else if (WinB != NULL && !WinB->active) {
        WinB->Activate(1);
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

/* NuVecNorm, then the Dyno vector's w back to 1. */
__inline void VuVecNormalise(VuVec *v) {
    NuVecNorm((NUVEC *)v, (NUVEC *)v);
    v->w = 1.0f;
}

// FUNCTION: BIONICLE 0x4a3450
float VuVecDistSqr(VuVec *A, VuVec *B) {
    VuVec D;

    D.x = B->x - A->x;
    D.y = B->y - A->y;
    D.z = B->z - A->z;
    return D.x * D.x + D.y * D.y + D.z * D.z;
}

// FUNCTION: BIONICLE 0x4a3490
float VuVecDistSqr(VuVec *A, VuVec *B, VuVec *Dist) {
    Dist->x = B->x - A->x;
    Dist->y = B->y - A->y;
    Dist->z = B->z - A->z;
    return Dist->x * Dist->x + Dist->y * Dist->y + Dist->z * Dist->z;
}

// FUNCTION: BIONICLE 0x4a34d0
float VuVecDist(VuVec *A, VuVec *B) {
    VuVec D;

    D.x = B->x - A->x;
    D.y = B->y - A->y;
    D.z = B->z - A->z;
    return VuVecLength(&D);
}

// FUNCTION: BIONICLE 0x4a3540
float VuVecDist(VuVec *A, VuVec *B, VuVec *Dist) {
    Dist->x = B->x - A->x;
    Dist->y = B->y - A->y;
    Dist->z = B->z - A->z;
    return VuVecLength(Dist);
}

// FUNCTION: BIONICLE 0x4a3590
void VuVecTween(VuVec *Dest, VuVec *A, VuVec *B, float Scale) {
    VuVec D;
    VuVec R;

    D.x = B->x - A->x;
    D.y = B->y - A->y;
    D.z = B->z - A->z;
    R.x = D.x * Scale;
    R.y = D.y * Scale;
    R.z = D.z * Scale;
    Dest->x = R.x + A->x;
    Dest->y = R.y + A->y;
    Dest->z = R.z + A->z;
}

// FUNCTION: BIONICLE 0x4a35f0
void VuVecAddScale(VuVec *Dest, VuVec *A, VuVec *B, float Scale) {
    VuVec R;

    R.x = Scale * B->x;
    R.y = Scale * B->y;
    R.z = Scale * B->z;
    Dest->x = R.x + A->x;
    Dest->y = R.y + A->y;
    Dest->z = R.z + A->z;
}

// FUNCTION: BIONICLE 0x4a3640
void VuVecScaleAccum(VuVec *Dest, VuVec *A, float Scale) {
    VuVec R;

    R.x = Scale * A->x;
    R.y = Scale * A->y;
    R.z = Scale * A->z;
    Dest->x = R.x + Dest->x;
    Dest->y = R.y + Dest->y;
    Dest->z = R.z + Dest->z;
}

// FUNCTION: BIONICLE 0x4a3680
void VuVecAverage2(VuVec *Dest, VuVec *A, VuVec *B) {
    Dest->x = A->x + B->x;
    Dest->y = A->y + B->y;
    Dest->z = A->z + B->z;
    Dest->x = Dest->x * 0.5f;
    Dest->y = Dest->y * 0.5f;
    Dest->z = Dest->z * 0.5f;
}

// FUNCTION: BIONICLE 0x4a36d0
float VuVecMtxZDist(VuVec *A, VuMtx *Mtx) {
    VuVec D;

    D.x = A->x - Mtx->m[3][0];
    D.y = A->y - Mtx->m[3][1];
    D.z = A->z - Mtx->m[3][2];
    return D.x * Mtx->m[2][0] + D.y * Mtx->m[2][1] + D.z * Mtx->m[2][2];
}

// FUNCTION: BIONICLE 0x4a3710
float VuVecDotRel(VuVec *Norm, VuVec *A, VuVec *B) {
    VuVec D;

    D.x = A->x - B->x;
    D.y = A->y - B->y;
    D.z = A->z - B->z;
    return D.x * Norm->x + D.y * Norm->y + D.z * Norm->z;
}

// FUNCTION: BIONICLE 0x4a3750
float VuVecDotXZNormFirst(VuVec *NormA, VuVec *NormB) {
    VuVec A;
    VuVec B;

    A = *NormA;
    B = *NormB;
    A.y = 0.0f;
    B.y = 0.0f;
    VuVecNormalise(&A);
    VuVecNormalise(&B);
    return A.x * B.x + A.y * B.y + A.z * B.z;
}

/* The float's absolute value by masking its sign bit. */
__inline float FabsBits(float f) {
    int i = *(int *)&f & 0x7fffffff;

    return *(float *)&i;
}

// FUNCTION: BIONICLE 0x4a3a40
void VuVecWorldSpaceExtents(VuVec *wmin, VuVec *wmax, VuMtx *wm, VuVec *Range) {
    VuVec Ext;

    Ext.x = FabsBits(wm->m[0][0]) * Range->x + FabsBits(wm->m[1][0]) * Range->y + FabsBits(wm->m[2][0]) * Range->z;
    Ext.y = FabsBits(wm->m[0][1]) * Range->x + FabsBits(wm->m[1][1]) * Range->y + FabsBits(wm->m[2][1]) * Range->z;
    Ext.z = FabsBits(wm->m[0][2]) * Range->x + FabsBits(wm->m[1][2]) * Range->y + FabsBits(wm->m[2][2]) * Range->z;
    wmin->x = wm->m[3][0] - Ext.x;
    wmin->y = wm->m[3][1] - Ext.y;
    wmin->z = wm->m[3][2] - Ext.z;
    wmax->x = Ext.x + wm->m[3][0];
    wmax->y = Ext.y + wm->m[3][1];
    wmax->z = Ext.z + wm->m[3][2];
}

// FUNCTION: BIONICLE 0x4a3b80
float NuRandFloatRange(float min, float max) {
    return NuRandFloat() * (max - min) + min;
}

// FUNCTION: BIONICLE 0x4a3ba0
int NuRandIntRange(int min, int max) {
    return NuRandInt() % (max - min + 1) + min;
}

// FUNCTION: BIONICLE 0x4a3bc0
int IfEqThenZero(int &A, int B) {
    if (A == B) {
        A = 0;
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4a3c60
int CompareNuSpecialObj(NUHSPECIAL *ObjA, NUHSPECIAL *ObjB) {
    if (ObjA != NULL && ObjB != NULL) {
        if ((ObjA->special != NULL && ObjA->special == ObjB->special) || (ObjA->special_obj != NULL && ObjA->special_obj == ObjB->special_obj)) {
            return 1;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4a37f0
void VuVecSplinePoint(VuVec *Dest, VuVec *P, float TLocal, int Linear) {
    VuVec D;
    VuVec E;
    float T2;
    float T3;

    if (Linear) {
        D.x = P[2].x - P[1].x;
        D.y = P[2].y - P[1].y;
        D.z = P[2].z - P[1].z;
        Dest->x = D.x * TLocal + P[1].x;
        Dest->y = D.y * TLocal + P[1].y;
        Dest->z = D.z * TLocal + P[1].z;
    } else {
        T2 = TLocal * TLocal;
        T3 = T2 * TLocal;
        D.x = P[2].x - P[0].x;
        D.y = P[2].y - P[0].y;
        D.z = P[2].z - P[0].z;
        E.x = P[0].x * 2.0f - P[1].x * 5.0f + P[2].x * 4.0f - P[3].x;
        E.y = P[0].y * 2.0f - P[1].y * 5.0f + P[2].y * 4.0f - P[3].y;
        E.z = P[0].z * 2.0f - P[1].z * 5.0f + P[2].z * 4.0f - P[3].z;
        Dest->w = 1.0f;
        Dest->x = (P[1].x * 2.0f + D.x * TLocal + E.x * T2 + ((P[1].x - P[2].x) * 3.0f - P[0].x + P[3].x) * T3) * 0.5f;
        Dest->y = (P[1].y * 2.0f + D.y * TLocal + E.y * T2 + ((P[1].y - P[2].y) * 3.0f - P[0].y + P[3].y) * T3) * 0.5f;
        Dest->z = (P[1].z * 2.0f + D.z * TLocal + E.z * T2 + ((P[1].z - P[2].z) * 3.0f - P[0].z + P[3].z) * T3) * 0.5f;
    }
}

// FUNCTION: BIONICLE 0x4a55f0
int RandomInt(int a, int b) {
    int r;
    float f;
    float n;

    f = (float)(rand() % 0x4000) * 6.1035156e-05f;
    n = (float)(b - a + 1);
    r = (int)(f * n) + a;
    if (r < a) {
        r = a;
    }
    if (r > b) {
        r = b;
    }
    return r;
}

// FUNCTION: BIONICLE 0x4a5650
float RandomFloat(float a, float b) {
    float r;

    r = (float)(rand() % 0x4000) * 6.1035156e-05f * (b - a + 0.1f) + a;
    if (r < a) {
        r = a;
    }
    if (r > b) {
        r = b;
    }
    return r;
}

// FUNCTION: BIONICLE 0x4a56b0
void VuVecSplinePointSafe(VuVec *Dest, VuVec *P, float Val, int MaxSeg, int Linear) {
    int Seg;
    float T;
    VuVec D;

    Seg = (int)Val;
    T = Val - (float)Seg;
    if (Seg <= 0) {
        D.x = (P[1].x - P[0].x) * (T + (float)Seg);
        D.y = (P[1].y - P[0].y) * (T + (float)Seg);
        D.z = (P[1].z - P[0].z) * (T + (float)Seg);
        Dest->x = D.x + P[0].x;
        Dest->y = D.y + P[0].y;
        Dest->z = D.z + P[0].z;
    } else if (Seg >= MaxSeg - 1) {
        VuVecTween(Dest, &P[MaxSeg - 1], &P[MaxSeg], (float)(Seg - MaxSeg + 1) + T);
    } else {
        VuVecSplinePoint(Dest, &P[Seg - 1], T, Linear);
    }
}

// FUNCTION: BIONICLE 0x4a5790
void VuVecWorldSpaceExtents(VuVec *wmin, VuVec *wmax, VuMtx *wm, VuVec *lmin, VuVec *lmax) {
    VuVec Range;

    Range.x = (lmax->x - lmin->x) * 0.5f;
    Range.y = (lmax->y - lmin->y) * 0.5f;
    Range.z = (lmax->z - lmin->z) * 0.5f;
    VuVecWorldSpaceExtents(wmin, wmax, wm, &Range);
}

// FUNCTION: BIONICLE 0x4a5800
int FindBestSplinePoint(BIOSPLINE *Spline, float KVal, VuVec *Pos, int Linear) {
    int NumSegs;
    float Max;

    if (KVal < 0.0f) {
        KVal = 0.0f;
    }
    NumSegs = Spline->NumPoints - 1;
    Max = (float)NumSegs;
    if (KVal > Max) {
        KVal -= 0.00001f;
    }
    VuVecSplinePointSafe(Pos, Spline->Points, KVal, NumSegs, Linear);
    return 1;
}

// FUNCTION: BIONICLE 0x4a58c0
void FindSplineDirection(BIOSPLINE *Spline, float KVal, VuVec *Dir, int Linear) {
    VuVec A;
    VuVec B;

    FindBestSplinePoint(Spline, KVal - 0.1f, &A, Linear);
    FindBestSplinePoint(Spline, KVal + 0.1f, &B, Linear);
    Dir->x = B.x - A.x;
    Dir->y = B.y - A.y;
    Dir->z = B.z - A.z;
}

// FUNCTION: BIONICLE 0x4a5940
void FindSplineMtx(BIOSPLINE *Spline, float KVal, VuVec *Upwards, VuMtx *Mtx, int Linear) {
    VuVec Dir;
    VuVec *Row0;
    VuVec *Row1;
    VuVec *Row2;

    FindSplineDirection(Spline, KVal, &Dir, Linear);
    Row0 = (VuVec *)Mtx->m[0];
    Row1 = (VuVec *)Mtx->m[1];
    Row2 = (VuVec *)Mtx->m[2];
    *Row1 = *Upwards;
    NuVecCross((NUVEC *)Row0, (NUVEC *)Row1, (NUVEC *)&Dir);
    NuVecNorm((NUVEC *)Row0, (NUVEC *)Row0);
    Row0->w = 1.0f;
    NuVecCross((NUVEC *)Row2, (NUVEC *)Row0, (NUVEC *)Row1);
    FindBestSplinePoint(Spline, KVal, (VuVec *)Mtx->m[3], Linear);
    TidyMtx(Mtx);
}

// FUNCTION: BIONICLE 0x4a59e0
void FindSplineMtx_90(BIOSPLINE *Spline, float KVal, VuVec *Upwards, VuMtx *Mtx, int Linear) {
    VuVec Dir;
    VuVec *Row0;
    VuVec *Row1;
    VuVec *Row2;

    FindSplineDirection(Spline, KVal, &Dir, Linear);
    Row0 = (VuVec *)Mtx->m[0];
    Row1 = (VuVec *)Mtx->m[1];
    Row2 = (VuVec *)Mtx->m[2];
    Dir.x = -Dir.x;
    Dir.y = -Dir.y;
    Dir.z = -Dir.z;
    *Row1 = *Upwards;
    NuVecCross((NUVEC *)Row2, (NUVEC *)&Dir, (NUVEC *)Row1);
    NuVecNorm((NUVEC *)Row2, (NUVEC *)Row2);
    Row2->w = 1.0f;
    NuVecCross((NUVEC *)Row0, (NUVEC *)Row1, (NUVEC *)Row2);
    FindBestSplinePoint(Spline, KVal, (VuVec *)Mtx->m[3], Linear);
    TidyMtx(Mtx);
}

/* Two points closer than this (squared) make a spline's ends meet. */
// GLOBAL: BIONICLE 0x607600
static float ClosedPointMaxDistSqr = 0.01f;

// FUNCTION: BIONICLE 0x4a51e0
int GenSplineAlreadyClosed(SPLINEHOLDER *Holder, int AllPoints) {
    VuVec A;
    VuVec B;
    int NumPoints;
    float DistSqr;

    NumPoints = 0;
    if (Holder != NULL && Holder->Data != NULL) {
        NumPoints = GenSplineGetNumPoints(Holder->Data, Holder->Type, AllPoints);
    }
    GenSplineGetPoint(Holder->Data, Holder->Type, AllPoints, 0, &A);
    GenSplineGetPoint(Holder->Data, Holder->Type, AllPoints, NumPoints - 1, &B);
    DistSqr = (B.y - A.y) * (B.y - A.y) + (B.x - A.x) * (B.x - A.x) + (B.z - A.z) * (B.z - A.z);
    if (DistSqr > ClosedPointMaxDistSqr) {
        return 0;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4a52b0
BIOSPLINE *GenerateBioSpline(SPLINEHOLDER *Holder, int AllPoints, int Closed, int Simple, float MinMaxY, VARIPTR *Buffer, VARIPTR *BufferEnd) {
    int NumOriginalPoints;
    BIOSPLINE *Dest;
    int AlreadyClosed;
    int ForceClosed;
    int NumPoints;
    int MemSize;
    int i;

    if (Holder == NULL || Holder->Data == NULL) {
        return NULL;
    }
    NumOriginalPoints = GenSplineGetNumPoints(Holder->Data, Holder->Type, AllPoints);
    if (NumOriginalPoints < 2) {
        return NULL;
    }
    AlreadyClosed = GenSplineAlreadyClosed(Holder, AllPoints);
    ForceClosed = Closed && !AlreadyClosed;
    if (!Closed && AlreadyClosed) {
        NumOriginalPoints--;
    }
    NumPoints = NumOriginalPoints;
    if (ForceClosed) {
        NumPoints++;
    }
    MemSize = (NumPoints + 5) * 16;
    if (!Simple) {
        MemSize = MemSize - 0x28 + NumPoints * 0x28;
    }
    Dest = (BIOSPLINE *)((Buffer->intaddr + 15) & ~15);
    Buffer->intaddr = (Buffer->intaddr + 15 & ~15) + MemSize;
    memset(Dest, 0, MemSize);
    Buffer->intaddr = (Buffer->intaddr + 15) & ~15;
    Dest->SourceType = Holder->Type;
    Dest->NumPoints = NumPoints;
    Dest->Name = GenSplineGetNameInline(Holder);
    Dest->Points = (VuVec *)((char *)Dest + 0x50);
    if (!Simple) {
        Dest->SegDir = Dest->Points + NumPoints;
        Dest->SegTan = Dest->SegDir + (NumPoints - 1);
        Dest->SegMag = (float *)(Dest->SegTan + (NumPoints - 1));
        Dest->SegMagSqr = Dest->SegMag + (NumPoints - 1);
    }
    for (i = 0; i < NumOriginalPoints; i++) {
        GenSplineGetPoint(Holder->Data, Holder->Type, AllPoints, i, &Dest->Points[i]);
    }
    Dest->Min = Dest->Points[0];
    Dest->Max = Dest->Points[0];
    for (i = 1; i < NumOriginalPoints; i++) {
        NuVecMin((NUVEC *)&Dest->Min, (NUVEC *)&Dest->Min, (NUVEC *)&Dest->Points[i]);
        NuVecMax((NUVEC *)&Dest->Max, (NUVEC *)&Dest->Max, (NUVEC *)&Dest->Points[i]);
    }
    if (MinMaxY == 0.0f) {
        Dest->Min.y = -FLT_MAX;
        Dest->Max.y = FLT_MAX;
    } else {
        Dest->Min.y = Dest->Min.y - MinMaxY;
        Dest->Max.y = MinMaxY + Dest->Max.y;
    }
    if (Closed) {
        Dest->Points[NumOriginalPoints] = Dest->Points[0];
    }
    Dest->Closed = Closed;
    if (!Simple) {
        for (i = 0; i < Dest->NumPoints - 1; i++) {
            Dest->SegDir[i].x = Dest->Points[i + 1].x - Dest->Points[i].x;
            Dest->SegDir[i].y = Dest->Points[i + 1].y - Dest->Points[i].y;
            Dest->SegDir[i].z = Dest->Points[i + 1].z - Dest->Points[i].z;
            Dest->SegMagSqr[i] = Dest->SegDir[i].z * Dest->SegDir[i].z + Dest->SegDir[i].y * Dest->SegDir[i].y + Dest->SegDir[i].x * Dest->SegDir[i].x;
            Dest->SegMag[i] = NuFsqrt(Dest->SegMagSqr[i]);
            Dest->SegTan[i].x = -Dest->SegDir[i].z;
            Dest->SegTan[i].y = 0.0f;
            Dest->SegTan[i].z = Dest->SegDir[i].x;
            NuVecNorm((NUVEC *)&Dest->SegTan[i], (NUVEC *)&Dest->SegTan[i]);
            Dest->SegTan[i].w = 1.0f;
        }
    }
    return Dest;
}

// FUNCTION: BIONICLE 0x4a5870
BIOSPLINE *GenerateBioSpline(NUGSPLINE *Source, int AllPoints, int Closed, int Simple, float MinMaxY, VARIPTR *Buffer, VARIPTR *BufferEnd) {
    SPLINEHOLDER Holder;

    Holder.Name = NULL;
    Holder.Data = Source;
    Holder.Type = SPLINE_STANDARD;
    return GenerateBioSpline(&Holder, AllPoints, Closed, Simple, MinMaxY, Buffer, BufferEnd);
}

/* The seek-rate multipliers CalcFrameTimes derives from the frame time (PS2: CALCPOW_*). */
// GLOBAL: BIONICLE 0x69aa5c
float CALCPOW_0_0f;

// GLOBAL: BIONICLE 0x69a85c
float CALCPOW_0_03f;

// GLOBAL: BIONICLE 0x69aa84
float CALCPOW_0_05f;

// GLOBAL: BIONICLE 0x69aab8
float CALCPOW_0_075f;

// GLOBAL: BIONICLE 0x69aa88
float CALCPOW_0_1f;

// GLOBAL: BIONICLE 0x69aa60
float CALCPOW_0_125f;

// GLOBAL: BIONICLE 0x69a994
float CALCPOW_0_2f;

// GLOBAL: BIONICLE 0x69aa8c
float CALCPOW_0_25f;

// GLOBAL: BIONICLE 0x69aa9c
float CALCPOW_0_3f;

// GLOBAL: BIONICLE 0x69aa6c
float CALCPOW_0_4f;

// GLOBAL: BIONICLE 0x69a9d8
float CALCPOW_0_5f;

// GLOBAL: BIONICLE 0x69aaa8
float CALCPOW_0_75f;

// GLOBAL: BIONICLE 0x69aab4
float CALCPOW_1_0f;

// GLOBAL: BIONICLE 0x69a850
float CALCPOW_1_5f;

// GLOBAL: BIONICLE 0x69a9b8
float CALCPOW_2_0f;

// GLOBAL: BIONICLE 0x69a98c
float CALCPOW_3_0f;

// GLOBAL: BIONICLE 0x69a9f0
float CALCPOW_4_0f;

/* The name table behind GetLiveCalcPowAddress: Id holds the multiplier's address. */
// GLOBAL: BIONICLE 0x69a880
NAMEID PowNameTable[18];

// GLOBAL: BIONICLE 0x69aa70
static int NumPowNames;

// GLOBAL: BIONICLE 0x69aac8
static int PowNameTableInitialised;

#define ADD_POW_NAME(name, var)               \
    PowNameTable[NumPowNames].Name = name;    \
    PowNameTable[NumPowNames].Id = (int)&var; \
    NumPowNames++

// FUNCTION: BIONICLE 0x4a2e20
void InitPowNameTable() {
    if (!PowNameTableInitialised) {
        // STRING: BIONICLE 0x5d8824
        ADD_POW_NAME("SEEK_0_0", CALCPOW_0_0f);
        // STRING: BIONICLE 0x5d8818
        ADD_POW_NAME("SEEK_0_03", CALCPOW_0_03f);
        // STRING: BIONICLE 0x5d880c
        ADD_POW_NAME("SEEK_0_05", CALCPOW_0_05f);
        // STRING: BIONICLE 0x5d8800
        ADD_POW_NAME("SEEK_0_075", CALCPOW_0_075f);
        // STRING: BIONICLE 0x5d87f4
        ADD_POW_NAME("SEEK_0_1", CALCPOW_0_1f);
        // STRING: BIONICLE 0x5d87e8
        ADD_POW_NAME("SEEK_0_125", CALCPOW_0_125f);
        // STRING: BIONICLE 0x5d87dc
        ADD_POW_NAME("SEEK_0_2", CALCPOW_0_2f);
        // STRING: BIONICLE 0x5d87d0
        ADD_POW_NAME("SEEK_0_25", CALCPOW_0_25f);
        // STRING: BIONICLE 0x5d87c4
        ADD_POW_NAME("SEEK_0_3", CALCPOW_0_3f);
        // STRING: BIONICLE 0x5d87b8
        ADD_POW_NAME("SEEK_0_4", CALCPOW_0_4f);
        // STRING: BIONICLE 0x5d87ac
        ADD_POW_NAME("SEEK_0_5", CALCPOW_0_5f);
        // STRING: BIONICLE 0x5d87a0
        ADD_POW_NAME("SEEK_0_75", CALCPOW_0_75f);
        // STRING: BIONICLE 0x5d8794
        ADD_POW_NAME("SEEK_1_0", CALCPOW_1_0f);
        // STRING: BIONICLE 0x5d8788
        ADD_POW_NAME("SEEK_1_5", CALCPOW_1_5f);
        // STRING: BIONICLE 0x5d877c
        ADD_POW_NAME("SEEK_2_0", CALCPOW_2_0f);
        // STRING: BIONICLE 0x5d8770
        ADD_POW_NAME("SEEK_3_0", CALCPOW_3_0f);
        // STRING: BIONICLE 0x5d8764
        ADD_POW_NAME("SEEK_4_0", CALCPOW_4_0f);
        PowNameTable[NumPowNames].Name = NULL;
        PowNameTableInitialised = 1;
    }
}

// FUNCTION: BIONICLE 0x4a2fe0
float *GetLiveCalcPowAddress(char *name) {
    int Id;

    Id = ConvertNameToId(PowNameTable, name);
    if (Id == -1) {
        return NULL;
    }
    return (float *)Id;
}
