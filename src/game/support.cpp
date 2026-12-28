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
 * plain structs here (VuVecData, in support.h). */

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
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ != 4
    /* where pointers are 8 bytes the real class has `active` at 0xa0, not 0x58: after the vtable pointer come
     * GUINamed's links and name, six styles, the child list and three window pointers (docs/64bit.md step 12) */
    char pad[0x98];
#else
    char pad[0x54];
#endif
    unsigned short active : 1;

#if defined(_MSC_VER)
    virtual void Slot0();
#else
    /* The real class's first virtual is its destructor: one slot in MSVC's ABI (the scalar deleting
     * destructor), two in the Itanium ABI of the Linux build (complete and deleting), where a plain
     * Slot0 put Activate one slot early, on ContainsRotRectPoint (docs/linux.md 1.19). */
    virtual ~GUIWindow();
#endif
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

#include "gamesys.h"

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
    Game.RemoveDependancies(0, (bh_intptr_t)CharDef);
    charbaseCloseCharDef(CharDef);
    return CharDef->refcnt;
}

#define MROW(k) ((VuVec *)Mtx->m[k])

// FUNCTION: BIONICLE 0x4a1700
int FindBestSplineIndxForwards(BIOSPLINE *Spline, VuVec *Pos, int Indx) {
    int BestIndx;
    int Count;
    float ABdotAP;
    float SegMagSqr;
    VuVec AP;
    VuVec SegDir;
    int Last;
    VuVec *Dirs;
    VuVec *Points;

    Count = 4;
    if (Spline == NULL) {
        return -1;
    }
    if (Indx < 0) {
        Indx = 0;
    }
    BestIndx = Indx;
    Last = Spline->NumPoints - 1;
    if (Indx < Last) {
        Dirs = Spline->SegDir;
        Points = Spline->Points;
        while (Indx < Last) {
            AP.x = Pos->x - Points[Indx].x;
            AP.y = Pos->y - Points[Indx].y;
            AP.z = Pos->z - Points[Indx].z;
            if (Dirs != NULL && Spline->SegMagSqr != NULL) {
                ABdotAP = AP.x * Dirs[Indx].x + AP.y * Dirs[Indx].y + AP.z * Dirs[Indx].z;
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
    float KVal;
    VuVec *Pnts;
    int Count;
    float PosX;
    float PosZ;
    int j;

    if (Spline == NULL || !InsideBox(Pos, &Spline->Min, &Spline->Max)) {
        return 0;
    }
    PosX = Pos->x;
    Pnts = Spline->Points;
    PosZ = Pos->z;
    Count = 0;
    float IntersectZ;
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
    if (Source != NULL) {
        switch (Type) {
        case SPLINE_STANDARD:
            return ((NUGSPLINE *)Source)->len;
        case SPLINE_EDBSPLINE:
            if (AllPoints && ((EdBSpline *)Source)->numPnts > ((EdBSpline *)Source)->numKnots) {
                return ((EdBSpline *)Source)->numPnts;
            }
            return ((EdBSpline *)Source)->numKnots;
        }
    }
    return 0;
}

/* GenSplineGetPoint's body, for the callers that inline it. */
__inline void GenSplineGetPointInline(void *Source, splinetype Type, int AllPoints, int Indx, VuVec *Point) {
    if (Indx < 0 || Indx >= GenSplineGetNumPoints(Source, Type, AllPoints)) {
        *Point = V000;
    } else {
        switch (Type) {
        case SPLINE_STANDARD: {
            NUVEC *p = &((NUVEC *)((NUGSPLINE *)Source)->pts)[Indx];

            *(NUVEC *)Point = *p;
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
    }
}

// FUNCTION: BIONICLE 0x4a1f20
void GenSplineGetPoint(void *Source, splinetype Type, int AllPoints, int Indx, VuVec *Point) {
    if (Indx >= 0 && Indx < GenSplineGetNumPoints(Source, Type, AllPoints)) {
        switch (Type) {
        case SPLINE_STANDARD: {
            *(NUVEC *)Point = ((NUVEC *)((NUGSPLINE *)Source)->pts)[Indx];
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

/* GenSplineGetNumPoints(Holder, AllPoints) as GenerateCollSpline and GenSplineAlreadyClosed have it: expanded in place. */
__inline int GenSplineGetNumPointsInline(SPLINEHOLDER *Holder, int AllPoints) {
    if (Holder != NULL && Holder->Data != NULL) {
        return GenSplineGetNumPoints(Holder->Data, Holder->Type, AllPoints);
    }
    return 0;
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
    VuVec *r1;
    VuVec *r2;

    if (Holder != NULL) {
        GenSplineGetPointInline(Holder->Data, Holder->Type, 0, 0, MROW(3));
        GenSplineGetPointInline(Holder->Data, Holder->Type, 0, 1, &B);
        r1 = MROW(1);
        int w;
        if (Upwards != NULL) {
            r1->x = Upwards->x;
            r1->y = Upwards->y;
            r1->z = Upwards->z;
            w = *(int *)&Upwards->w;
        } else {
            r1->x = V010.x;
            r1->y = V010.y;
            r1->z = V010.z;
            w = *(int *)&V010.w;
        }
        *(int *)&r1->w = w;
        r2 = MROW(2);
        r2->x = B.x - MROW(3)->x;
        r2->y = B.y - MROW(3)->y;
        r2->z = B.z - MROW(3)->z;
        NuVecCross((NUVEC *)MROW(0), (NUVEC *)r1, (NUVEC *)r2);
        if (Upwards != NULL) {
            NuVecCross((NUVEC *)r2, (NUVEC *)MROW(0), (NUVEC *)r1);
        } else {
            NuVecCross((NUVEC *)r1, (NUVEC *)r2, (NUVEC *)MROW(0));
        }
        NuVecNorm((NUVEC *)MROW(0), (NUVEC *)MROW(0));
        MROW(0)->w = 1.0f;
        NuVecNorm((NUVEC *)r1, (NUVEC *)r1);
        r1->w = 1.0f;
        NuVecNorm((NUVEC *)r2, (NUVEC *)r2);
        r2->w = 1.0f;
        Mtx->m[0][3] = 0.0f;
        Mtx->m[1][3] = 0.0f;
        Mtx->m[2][3] = 0.0f;
        Mtx->m[3][3] = 1.0f;
    }
}

// FUNCTION: BIONICLE 0x4a22a0
int GenSplineFindAllBeg(NUGSCN *Scene, char *Name, SPLINEHOLDER *GenSplines, int MaxSplines) {
    NUGSPLINE *Splines[100];
    int Num;
    int Max;
    int i;
    EdBSpline *Spline;

    Num = 0;
    Max = 100;
    if (MaxSplines <= 0) {
        return 0;
    }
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
    Spline = theSplineEditor.Splines;
    for (i = 0; i < theSplineEditor.numSplines && Num < MaxSplines; i++, Spline++) {
        if (NuStrNICmp(Name, Spline->name, -1) == 0) {
            GenSplines[Num].Data = Spline;
            GenSplines[Num].Type = SPLINE_EDBSPLINE;
            GenSplines[Num].Name = Spline->name;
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
    splinetype Type;
    void *Source;

    /* GenSplineGetName's switch is expanded in place, twice, with its Type and Source locals (the PS2 lists both
     * in the sort); GenSplineGetNameInline's single-return form scores 56.8 against this 75. */
    do {
        Sorted = 1;
        for (i = 0; i < NumSplines; i++) {
            Source = GenSplines[i].Data;
            NameA = NULL;
            if (Source != NULL) {
                Type = GenSplines[i].Type;
                switch (Type) {
                case SPLINE_STANDARD:
                    NameA = ((NUGSPLINE *)Source)->name;
                    break;
                case SPLINE_EDBSPLINE:
                    NameA = (char *)Source;
                    break;
                }
            }
            for (j = i + 1; j < NumSplines; j++) {
                Source = GenSplines[j].Data;
                NameB = NULL;
                if (Source != NULL) {
                    Type = GenSplines[j].Type;
                    switch (Type) {
                    case SPLINE_STANDARD:
                        NameB = ((NUGSPLINE *)Source)->name;
                        break;
                    case SPLINE_EDBSPLINE:
                        NameB = (char *)Source;
                        break;
                    }
                }
                if (NuStrICmp(NameA, NameB) > 0) {
                    TempSpline = GenSplines[j];
                    GenSplines[j] = GenSplines[i];
                    GenSplines[i] = TempSpline;
                    NameA = NameB;
                    Sorted = 0;
                }
            }
        }
    } while (!Sorted);
}

// FUNCTION: BIONICLE 0x4a24a0
bh_intptr_t GenSplineFind(NUGSCN *Scene, char *Name, SPLINEHOLDER *Holder) {
    int i;
    EdBSpline *sp;

    Holder->Data = NuSplineFind(Scene, Name);
    if (Holder->Data != NULL) {
        Holder->Type = SPLINE_STANDARD;
        Holder->Name = ((NUGSPLINE *)Holder->Data)->name;
        return (bh_intptr_t)Holder->Data;
    }
    sp = theSplineEditor.Splines;
    for (i = 0; i < theSplineEditor.numSplines; i++, sp++) {
        if (NuStrICmp(Name, sp->name) == 0) {
            Holder->Name = sp->name;
            Holder->Data = sp;
            Holder->Type = SPLINE_EDBSPLINE;
            break;
        }
    }
    return (bh_intptr_t)Holder->Data;
}

// FUNCTION: BIONICLE 0x4a2520
float MoveAlongSpline(BIOSPLINE *Spline, float KVal, float MoveDist) {
    int Segment;
    float Fraction;
    float Accum;
    float RemainderDist;

    Segment = (int)KVal;
    Fraction = KVal - (float)Segment;
    Accum = KVal;
    if (Segment >= 0 && Segment <= Spline->NumPoints - 1) {
        while (MoveDist > 0.0f && Segment <= Spline->NumPoints - 1) {
            RemainderDist = (1.0f - Fraction) * Spline->SegMag[Segment];
            if (RemainderDist >= MoveDist) {
                Accum = MoveDist / Spline->SegMag[Segment] + Accum;
                MoveDist = 0.0f;
            } else {
                Accum = (float)Segment + 1.0f;
                MoveDist -= RemainderDist;
            }
            Fraction = 0.0f;
            Segment++;
        }
        while (MoveDist < 0.0f && Segment >= 0) {
            RemainderDist = Fraction * Spline->SegMag[Segment];
            if (RemainderDist >= -MoveDist) {
                Accum = MoveDist / Spline->SegMag[Segment] + Accum;
                MoveDist = 0.0f;
            } else {
                Accum = (float)Segment;
                MoveDist += RemainderDist;
            }
            Fraction = 1.0f;
            Segment--;
        }
    }
    return MoveDist + Accum;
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

    D.x = Target->x - Val->x;
    D.y = Target->y - Val->y;
    D.z = Target->z - Val->z;
    D.x *= PowVal;
    D.y *= PowVal;
    D.z *= PowVal;
    Val->x = D.x + Val->x;
    Val->y = D.y + Val->y;
    Val->z = D.z + Val->z;
}

// FUNCTION: BIONICLE 0x4a27b0
void NewSeekHalfLife(short *Ang, short TargAng, float PowVal) {
    *Ang = (short)((short)(TargAng - *Ang) * PowVal + *Ang);
}

// FUNCTION: BIONICLE 0x4a27f0
int ProcessTimer(float &Timer) {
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
    /* The original joins z^2 + x^2 first, then y^2 (0x4a346c-0x4a347a). */
    return (D.z * D.z + D.x * D.x) + D.y * D.y;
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

    D.x = B->x - A->x;
    D.y = B->y - A->y;
    D.z = B->z - A->z;
    D.x *= Scale;
    D.y *= Scale;
    D.z *= Scale;
    Dest->x = D.x + A->x;
    Dest->y = D.y + A->y;
    Dest->z = D.z + A->z;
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
    VuVec A = *NormA;
    VuVec B = *NormB;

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
    VuMtx absmtx;
    float a01, a02, a11, a12, a21, a22;

    absmtx.m[0][0] = FabsBits(wm->m[0][0]);
    a01 = FabsBits(wm->m[0][1]);
    a02 = FabsBits(wm->m[0][2]);
    absmtx.m[1][0] = FabsBits(wm->m[1][0]);
    a11 = FabsBits(wm->m[1][1]);
    a12 = FabsBits(wm->m[1][2]);
    absmtx.m[2][0] = FabsBits(wm->m[2][0]);
    a21 = FabsBits(wm->m[2][1]);
    a22 = FabsBits(wm->m[2][2]);
    Ext.z = (a12 * Range->y + a02 * Range->x) + a22 * Range->z;
    Ext.x = (absmtx.m[1][0] * Range->y + absmtx.m[0][0] * Range->x) + absmtx.m[2][0] * Range->z;
    Ext.y = (a11 * Range->y + a01 * Range->x) + a21 * Range->z;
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
int IfEqThenZero(bh_intptr_t &A, bh_intptr_t B) {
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

/* VuVec's add and scale as the original's VuVecSplinePoint has them inlined: the scale's float parameter is its own
 * stack copy (0x4a392b, 0x4a39c9) and the add reads both operands from memory (0x4a384d). */
static __forceinline void VecAddInl(VuVec *Dest, VuVec *A, VuVec *B) {
    Dest->x = A->x + B->x;
    Dest->y = A->y + B->y;
    Dest->z = A->z + B->z;
}

static __forceinline void VecScaleInl(VuVec *V, float s) {
    V->x *= s;
    V->y *= s;
    V->z *= s;
}

// FUNCTION: BIONICLE 0x4a37f0
void VuVecSplinePoint(VuVec *Dest, VuVec *P, float TLocal, int Linear) {
    VuVec V1;
    VuVec V2;
    VuVec V3;
    VuVec Temp;
    float T2;
    float s;

    if (Linear) {
        V3.x = P[2].x - P[1].x;
        V3.y = P[2].y - P[1].y;
        V3.z = P[2].z - P[1].z;
        V3.x *= TLocal;
        V3.y *= TLocal;
        V3.z *= TLocal;
        Dest->x = V3.x + P[1].x;
        Dest->y = V3.y + P[1].y;
        Dest->z = V3.z + P[1].z;
    } else {
        VecAddInl(&Temp, &P[1], &P[1]);
        V3.x = P[2].x - P[0].x;
        V3.y = P[2].y - P[0].y;
        V3.z = P[2].z - P[0].z;
        /* The scale goes through `s` (the PS2 lists a float s): the original stores TLocal * TLocal,
         * pops it and multiplies V2 from the slot (0x4a3935-0x4a394d), which MSVC does for a
         * variable the function has used before, here for V3. The last scale keeps its factor
         * on the x87 stack for V1.x (0x4a39c9-0x4a39cd), as the inline's fresh parameter does. */
        s = TLocal;
        V3.x *= s;
        V3.y *= s;
        V3.z *= s;
        V2.x = P[0].x + P[0].x;
        V2.y = P[0].y + P[0].y;
        V2.z = P[0].z + P[0].z;
        V1.x = P[1].x * 5.0f;
        V1.y = P[1].y * 5.0f;
        V1.z = P[1].z * 5.0f;
        V2.x -= V1.x;
        V2.y -= V1.y;
        V2.z -= V1.z;
        V1.x = P[2].x * 4.0f;
        V1.y = P[2].y * 4.0f;
        V1.z = P[2].z * 4.0f;
        V2.x += V1.x;
        V2.y += V1.y;
        V2.z += V1.z;
        V2.x -= P[3].x;
        V2.y -= P[3].y;
        V2.z -= P[3].z;
        T2 = TLocal * TLocal;
        s = TLocal * TLocal;
        V2.x *= s;
        V2.y *= s;
        V2.z *= s;
        V1.x = P[1].x - P[2].x;
        V1.y = P[1].y - P[2].y;
        V1.z = P[1].z - P[2].z;
        V1.x *= 3.0f;
        V1.y *= 3.0f;
        V1.z *= 3.0f;
        V1.x -= P[0].x;
        V1.y -= P[0].y;
        V1.z -= P[0].z;
        V1.x += P[3].x;
        V1.y += P[3].y;
        V1.z += P[3].z;
        Dest->w = 1.0f;
        VecScaleInl(&V1, T2 * TLocal);
        Dest->x = (((V1.x + V2.x) + V3.x) + Temp.x) * 0.5f;
        Dest->y = (((V1.y + V2.y) + V3.y) + Temp.y) * 0.5f;
        Dest->z = (((V1.z + V2.z) + V3.z) + Temp.z) * 0.5f;
    }
}

// FUNCTION: BIONICLE 0x4a55f0
int RandomInt(int a, int b) {
    int r;
    float f;
    float n;

    f = (float)(rand() % 0x4000);
    n = (float)(b - a + 1);
    r = (int)((f * 6.1035156e-05f) * n) + a;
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

    r = (float)(rand() % 0x4000);
    r = (r * 6.1035156e-05f) * (b - a + 0.1f) + a;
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
        float S = T + (float)Seg;
        D.x = P[1].x - P[0].x;
        D.y = P[1].y - P[0].y;
        D.z = P[1].z - P[0].z;
        D.x *= S;
        D.y *= S;
        D.z *= S;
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

    Range.x = lmax->x - lmin->x;
    Range.y = lmax->y - lmin->y;
    Range.z = lmax->z - lmin->z;
    Range.x *= 0.5f;
    Range.y *= 0.5f;
    Range.z *= 0.5f;
    VuVecWorldSpaceExtents(wmin, wmax, wm, &Range);
}

// FUNCTION: BIONICLE 0x4a5800
int FindBestSplinePoint(BIOSPLINE *Spline, float KVal, VuVec *Pos, int Linear) {
    if (KVal < 0.0f) {
        KVal = 0.0f;
    }
    if (KVal > (float)(Spline->NumPoints - 1)) {
        KVal = (float)(Spline->NumPoints - 1) - 0.00001f;
    }
    VuVecSplinePointSafe(Pos, Spline->Points, KVal, Spline->NumPoints - 1, Linear);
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

    FindSplineDirection(Spline, KVal, &Dir, Linear);
    *(_VUVEC *)MROW(1) = *(_VUVEC *)Upwards;
    NuVecCross((NUVEC *)MROW(0), (NUVEC *)MROW(1), (NUVEC *)&Dir);
    NuVecNorm((NUVEC *)MROW(0), (NUVEC *)MROW(0));
    MROW(0)->w = 1.0f;
    NuVecCross((NUVEC *)MROW(2), (NUVEC *)MROW(0), (NUVEC *)MROW(1));
    FindBestSplinePoint(Spline, KVal, (VuVec *)Mtx->m[3], Linear);
    Mtx->m[0][3] = 0.0f;
    Mtx->m[1][3] = 0.0f;
    Mtx->m[2][3] = 0.0f;
    Mtx->m[3][3] = 1.0f;
}

// FUNCTION: BIONICLE 0x4a59e0
void FindSplineMtx_90(BIOSPLINE *Spline, float KVal, VuVec *Upwards, VuMtx *Mtx, int Linear) {
    VuVec Dir;
    VuVec *v0;

    FindSplineDirection(Spline, KVal, &Dir, Linear);
    Dir.x = -Dir.x;
    Dir.y = -Dir.y;
    Dir.z = -Dir.z;
    *(_VUVEC *)MROW(1) = *(_VUVEC *)Upwards;
    NuVecCross((NUVEC *)MROW(2), (NUVEC *)&Dir, (NUVEC *)MROW(1));
    v0 = MROW(2);
    NuVecNorm((NUVEC *)v0, (NUVEC *)v0);
    v0->w = 1.0f;
    NuVecCross((NUVEC *)MROW(0), (NUVEC *)MROW(1), (NUVEC *)MROW(2));
    FindBestSplinePoint(Spline, KVal, (VuVec *)Mtx->m[3], Linear);
    Mtx->m[0][3] = 0.0f;
    Mtx->m[1][3] = 0.0f;
    Mtx->m[2][3] = 0.0f;
    Mtx->m[3][3] = 1.0f;
}

/* The point count through the holder alone (a NULL Data falls into the inner function's own
 * test), as GenSplineAlreadyClosed inlines it. */
__inline int GenSplineNumPointsOfHolder(SPLINEHOLDER *Holder, int AllPoints) {
    if (Holder != NULL) {
        return GenSplineGetNumPoints(Holder->Data, Holder->Type, AllPoints);
    }
    return 0;
}

/* Two points closer than this (squared) make a spline's ends meet. */
// GLOBAL: BIONICLE 0x607600
static float ClosedPointMaxDistSqr = 0.01f;

// FUNCTION: BIONICLE 0x4a51e0
int GenSplineAlreadyClosed(SPLINEHOLDER *Holder, int AllPoints) {
    VuVec A;
    VuVec B;
    int NumPoints;

    NumPoints = GenSplineNumPointsOfHolder(Holder, AllPoints);
    GenSplineGetPoint(Holder->Data, Holder->Type, AllPoints, 0, &A);
    GenSplineGetPoint(Holder->Data, Holder->Type, AllPoints, NumPoints - 1, &B);
    float dx = B.x - A.x;
    float dy = B.y - A.y;
    float dz = B.z - A.z;
    if ((dz * dz + dx * dx) + dy * dy <= ClosedPointMaxDistSqr) {
        return 1;
    }
    return 0;
}

/* The PS2 lists an inline with two vector pointers (v0, v1) in GenerateBioSpline's segment loop: the
 * normalise with separate destination and source, both the tangent there (0x4a55ad-0x4a55c9). */
static __forceinline void VuVecNorm2(VuVec *v0, VuVec *v1) {
    NuVecNorm((NUVEC *)v0, (NUVEC *)v1);
    v0->w = 1.0f;
}

// FUNCTION: BIONICLE 0x4a52b0
BIOSPLINE *GenerateBioSpline(SPLINEHOLDER *Holder, int AllPoints, int Closed, int Simple, float MinMaxY, VARIPTR *Buffer, VARIPTR *BufferEnd) {
    int NumPoints;
    int NumOriginalPoints;
    BIOSPLINE *Dest;
    int AlreadyClosed;
    int ForceClosed;
    int ForceOpen;
    int MemSize;
    int NumSegs;
    int i;

    if (Holder != NULL && Holder->Data != NULL) {
        NumOriginalPoints = GenSplineGetNumPointsInline(Holder, AllPoints);
        if (NumOriginalPoints < 2) {
            return NULL;
        }
        AlreadyClosed = GenSplineAlreadyClosed(Holder, AllPoints);
        ForceClosed = Closed && !AlreadyClosed;
        ForceOpen = !Closed && AlreadyClosed;
        if (ForceOpen) {
            NumOriginalPoints--;
        }
        NumPoints = NumOriginalPoints;
        if (ForceClosed) {
            NumPoints++;
        }
        MemSize = (NumPoints + BIOSPLINE_HEAD / 16) * 16;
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
        Dest->Points = (VuVec *)((char *)Dest + BIOSPLINE_HEAD);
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
            NumSegs = Dest->NumPoints - 1;
            for (i = 0; i < NumSegs; i++) {
                VuVec *p = &Dest->Points[i];
                VuVec *d = &Dest->SegDir[i];

                d->x = p[1].x - p->x;
                d->y = p[1].y - p->y;
                d->z = p[1].z - p->z;
                Dest->SegMagSqr[i] = Dest->SegDir[i].z * Dest->SegDir[i].z + Dest->SegDir[i].y * Dest->SegDir[i].y + Dest->SegDir[i].x * Dest->SegDir[i].x;
                Dest->SegMag[i] = NuFsqrt(Dest->SegMagSqr[i]);
                Dest->SegTan[i].x = -Dest->SegDir[i].z;
                Dest->SegTan[i].y = 0.0f;
                Dest->SegTan[i].z = Dest->SegDir[i].x;
                VuVecNorm2(&Dest->SegTan[i], &Dest->SegTan[i]);
            }
        }
        return Dest;
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4a5870
BIOSPLINE *GenerateBioSpline(NUGSPLINE *Source, int AllPoints, int Closed, int Simple, float MinMaxY, VARIPTR *Buffer, VARIPTR *BufferEnd) {
    SPLINEHOLDER Holder;

    Holder.Data = Source;
    Holder.Type = SPLINE_STANDARD;
    Holder.Name = NULL;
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

#define ADD_POW_NAME(name, var)                 \
    PowNameTable[NumPowNames].Name = name;      \
    PowNameTable[NumPowNames].Id = POW_ID(var); \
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
    return POW_ADDR(Id);
}

/* The other multipliers in CalcFrameTimes's family (the stubs held them as placeholders). */
// GLOBAL: BIONICLE 0x69a854
float CALCPOW_0_01f;

// GLOBAL: BIONICLE 0x69a858
float CALCPOW_0_02f;

// GLOBAL: BIONICLE 0x69a9d0
float CALCPOW_0_04f;

// GLOBAL: BIONICLE 0x69a874
float CALCPOW_0_06f;

// GLOBAL: BIONICLE 0x69a9c8
float DAT_0069a9c8; /* CALCPOW_0_07 */

// GLOBAL: BIONICLE 0x69a9ac
float CALCPOW_0_08f;

// GLOBAL: BIONICLE 0x69aa74
float CALCPOW_0_09f;

// GLOBAL: BIONICLE 0x69aa20
float CALCPOW_0_11f;

// GLOBAL: BIONICLE 0x69a9bc
float DAT_0069a9bc; /* CALCPOW_0_15 */

/* Frame-time derived values (PS2: FRAMESCALE and friends). */
// GLOBAL: BIONICLE 0x69aa64
float FrameAccelBase;

// GLOBAL: BIONICLE 0x69aa90
float FrameAccel;

// GLOBAL: BIONICLE 0x69a9f4
float FrameAccelSqr;

// GLOBAL: BIONICLE 0x69aa14
float FrameTimeScale; /* zero: off */

// GLOBAL: BIONICLE 0x69a998
int FramesPerSecond;

// GLOBAL: BIONICLE 0x69aa58
float FRAMESCALE;

// GLOBAL: BIONICLE 0x69a9ec
float FrameScaleFps;

// GLOBAL: BIONICLE 0x69a9a8
float ONEOVERFRAMESCALE;

// GLOBAL: BIONICLE 0x69aa18
float FrameTimeBase;

// GLOBAL: BIONICLE 0x69aa54
float FrameTimeBaseScaled;

// GLOBAL: BIONICLE 0x69a9e0
float DAT_0069a9e0; /* ONEOVERFRAMETIME */

// GLOBAL: BIONICLE 0x69a9c4
float FrameTimeFixed;

// GLOBAL: BIONICLE 0x69aa50
float OneOverFrameTimeFixed;

// GLOBAL: BIONICLE 0x69aabc
float FRAMESCALE2;

#define CALC_POW(var, k) var = 1.0f - 1.0f / NuPow(2.0f, FRAMETIME * (k))

// FUNCTION: BIONICLE 0x4a2820
void CalcFrameTimes() {
    float NumFrames;

    if (Game.IntoLevelTime < 1.0f && FRAMETIME > 0.1f) {
        FRAMETIME = 0.1f;
    } else if (FRAMETIME > 0.5f) {
        FRAMETIME = 0.5f;
    }
    NumFrames = FRAMETIME * 60.0f;
    FrameAccel = FrameAccelBase * NumFrames * NumFrames;
    FrameAccelSqr = FrameAccel * FrameAccel;
    if (FrameTimeScale != 0.0f) {
        FRAMETIME = FrameTimeScale * FRAMETIME;
    }
    CALCPOW_0_0f = 1.0f;
    CALC_POW(CALCPOW_0_02f, 100.0f);
    CALC_POW(CALCPOW_0_01f, 50.0f);
    CALC_POW(CALCPOW_0_03f, 33.333336f);
    CALC_POW(CALCPOW_0_04f, 25.0f);
    CALC_POW(CALCPOW_0_05f, 20.0f);
    CALC_POW(CALCPOW_0_06f, 16.666668f);
    CALC_POW(DAT_0069a9c8, 14.285714f);
    CALC_POW(CALCPOW_0_075f, 13.333333f);
    CALC_POW(CALCPOW_0_08f, 12.5f);
    CALC_POW(CALCPOW_0_09f, 11.111111f);
    CALC_POW(CALCPOW_0_1f, 10.0f);
    CALC_POW(CALCPOW_0_11f, 9.090909f);
    CALC_POW(CALCPOW_0_125f, 8.0f);
    CALC_POW(DAT_0069a9bc, 6.6666665f);
    CALC_POW(CALCPOW_0_2f, 5.0f);
    CALC_POW(CALCPOW_0_25f, 4.0f);
    CALC_POW(CALCPOW_0_3f, 3.3333333f);
    CALC_POW(CALCPOW_0_4f, 2.5f);
    CALCPOW_0_5f = 1.0f - 1.0f / NuPow(2.0f, FRAMETIME + FRAMETIME);
    CALC_POW(CALCPOW_0_75f, 1.3333334f);
    CALCPOW_1_0f = 1.0f - 1.0f / NuPow(2.0f, FRAMETIME);
    CALC_POW(CALCPOW_1_5f, 0.6666667f);
    CALC_POW(CALCPOW_2_0f, 0.5f);
    CALC_POW(CALCPOW_3_0f, 0.33333334f);
    CALC_POW(CALCPOW_4_0f, 0.25f);
    FrameScaleFps = (float)FramesPerSecond * NumFrames;
    FRAMESCALE = NumFrames;
    if (NumFrames != 0.0f) {
        ONEOVERFRAMESCALE = 1.0f / NumFrames;
    } else {
        ONEOVERFRAMESCALE = 1.0f;
    }
    FrameTimeBaseScaled = FrameTimeBase * NumFrames;
    if (FRAMETIME != 0.0f) {
        DAT_0069a9e0 = 1.0f / FRAMETIME;
    } else {
        DAT_0069a9e0 = 1.0f;
    }
    FrameTimeFixed = FRAMETIME * 65536.0f;
    if (FrameTimeFixed != 0.0f) {
        OneOverFrameTimeFixed = 1.0f / FrameTimeFixed;
    } else {
        OneOverFrameTimeFixed = 1.0f;
    }
    FRAMESCALE2 = NumFrames;
}

/* SetPalNtsc's tables: the seek decay factors per frame rate and their working copies
 * (names are placeholders). */
// GLOBAL: BIONICLE 0x69aa48
float DAT_0069aa48;

// GLOBAL: BIONICLE 0x69a87c
float DAT_0069a87c;

// GLOBAL: BIONICLE 0x69a9f8
float DAT_0069a9f8;

// GLOBAL: BIONICLE 0x69a984
float DAT_0069a984;

// GLOBAL: BIONICLE 0x69aa80
float DAT_0069aa80;

// GLOBAL: BIONICLE 0x69a9a0
float DAT_0069a9a0;

// GLOBAL: BIONICLE 0x69aa3c
float DAT_0069aa3c;

// GLOBAL: BIONICLE 0x69a980
float DAT_0069a980;

// GLOBAL: BIONICLE 0x69aa7c
float DAT_0069aa7c;

// GLOBAL: BIONICLE 0x69aa44
float DAT_0069aa44;

// GLOBAL: BIONICLE 0x69a860
float DAT_0069a860;

// GLOBAL: BIONICLE 0x69a990
float DAT_0069a990;

// GLOBAL: BIONICLE 0x69aa68
float DAT_0069aa68;

// GLOBAL: BIONICLE 0x69a99c
float DAT_0069a99c;

// GLOBAL: BIONICLE 0x69aa0c
float DAT_0069aa0c;

// GLOBAL: BIONICLE 0x69a9b4
float DAT_0069a9b4;

// GLOBAL: BIONICLE 0x69a9c0
float DAT_0069a9c0;

// GLOBAL: BIONICLE 0x69aa30
float DAT_0069aa30;

// GLOBAL: BIONICLE 0x69aa28
float DAT_0069aa28;

// GLOBAL: BIONICLE 0x69aa24
float DAT_0069aa24;

// GLOBAL: BIONICLE 0x69aa34
float DAT_0069aa34;

// GLOBAL: BIONICLE 0x69aaa4
float DAT_0069aaa4;

// GLOBAL: BIONICLE 0x69a9dc
float DAT_0069a9dc;

// GLOBAL: BIONICLE 0x69aa40
float DAT_0069aa40;

// GLOBAL: BIONICLE 0x69a86c
float DAT_0069a86c;

// GLOBAL: BIONICLE 0x69aa94
float DAT_0069aa94;

// GLOBAL: BIONICLE 0x69aa2c
float DAT_0069aa2c;

// GLOBAL: BIONICLE 0x69aa10
float DAT_0069aa10;

// GLOBAL: BIONICLE 0x69aa38
float DAT_0069aa38;

// GLOBAL: BIONICLE 0x69aaa0
float DAT_0069aaa0;

// GLOBAL: BIONICLE 0x69a9d4
float DAT_0069a9d4;

// GLOBAL: BIONICLE 0x69aa04
float DAT_0069aa04;

// GLOBAL: BIONICLE 0x69a870
float DAT_0069a870;

// GLOBAL: BIONICLE 0x69aa78
float DAT_0069aa78;

// GLOBAL: BIONICLE 0x69a864
float DAT_0069a864;

// GLOBAL: BIONICLE 0x69aa08
float DAT_0069aa08;

// GLOBAL: BIONICLE 0x69aaac
float DAT_0069aaac;

// GLOBAL: BIONICLE 0x69a988
float DAT_0069a988;

// GLOBAL: BIONICLE 0x69a9e4
float DAT_0069a9e4;

// GLOBAL: BIONICLE 0x69aa00
float DAT_0069aa00;

// GLOBAL: BIONICLE 0x69aa98
float DAT_0069aa98;

// GLOBAL: BIONICLE 0x69a868
float DAT_0069a868;

// GLOBAL: BIONICLE 0x69aab0
float DAT_0069aab0;

// GLOBAL: BIONICLE 0x69aa1c
float DAT_0069aa1c;

// GLOBAL: BIONICLE 0x69aa4c
float DAT_0069aa4c;

// GLOBAL: BIONICLE 0x69a9b0
float DAT_0069a9b0;

// GLOBAL: BIONICLE 0x69a9e8
float DAT_0069a9e8;

// GLOBAL: BIONICLE 0x69a9fc
float DAT_0069a9fc;

// GLOBAL: BIONICLE 0x69a9cc
int DAT_0069a9cc;

// GLOBAL: BIONICLE 0x69a878
int DAT_0069a878;

// GLOBAL: BIONICLE 0x69a9a4
int DAT_0069a9a4;


// FUNCTION: BIONICLE 0x4a3000
void SetPalNtsc(int Pal) {
    InitPowNameTable();
    DAT_0069a9b4 = 1.0f;
    if (Pal) {
        *(int *)&DAT_0069aa48 = 0x3e77f401;
        DAT_0069aaac = 0.370039463f;
        *(int *)&DAT_0069a87c = 0x3e2ccff7;
        FrameTimeBase = 0.0399999991f;
        *(int *)&DAT_0069a9f8 = 0x3e048e63;
        *(int *)&DAT_0069a984 = 0x3dd6fd1b;
        *(int *)&DAT_0069aa80 = 0x3d8925fa;
        *(int *)&DAT_0069a9a0 = 0x3d5cf2a8;
        *(int *)&DAT_0069aa3c = 0x3d38f807;
        *(int *)&DAT_0069a980 = 0x3d0b8664;
        *(int *)&DAT_0069aa7c = 0x3ce002c3;
        *(int *)&DAT_0069aa44 = 0x3c96077b;
        *(int *)&DAT_0069a860 = 0x3c61906a;
        *(int *)&DAT_0069a990 = 0x3c16b93e;
        *(int *)&DAT_0069aa68 = 0x3be257f8;
        *(int *)&DAT_0069a99c = 0x3b9711e0;
        *(int *)&DAT_0069aa0c = 0x3b62bc7c;
        DAT_0069a9b0 = 0.02f;
        DAT_0069aa04 = 50.0f;
        DAT_0069a988 = 65536.0f * DAT_0069a9e8;
        DAT_0069a9e4 = DAT_0069a988 != 0.0f ? 1.0f / DAT_0069a988 : 1.0f;
        FramesPerSecond = 50;
        DAT_0069a870 = 1.2f;
        DAT_0069aa78 = 1.0f;
        DAT_0069a878 = -4;
    } else {
        *(int *)&DAT_0069aa48 = 0x3e53402c;
        DAT_0069aaac = 0.3196050227f;
        *(int *)&DAT_0069a87c = 0x3e122ea3;
        *(int *)&DAT_0069a9f8 = 0x3ddf707d;
        *(int *)&DAT_0069a984 = 0x3db4cada;
        *(int *)&DAT_0069aa80 = 0x3d65e418;
        *(int *)&DAT_0069a9a0 = 0x3d38f807;
        *(int *)&DAT_0069aa3c = 0x3d1abb26;
        *(int *)&DAT_0069a980 = 0x3ce935da;
        *(int *)&DAT_0069aa7c = 0x3cbb1aeb;
        *(int *)&DAT_0069aa44 = 0x3c7a6ed7;
        *(int *)&DAT_0069a860 = 0x3c3c2fba;
        *(int *)&DAT_0069a990 = 0x3bfb656f;
        *(int *)&DAT_0069aa68 = 0x3bbcbb1d;
        *(int *)&DAT_0069a99c = 0x3b7be138;
        *(int *)&DAT_0069aa0c = 0x3b3d0010;
        DAT_0069a988 = DAT_0069a9e8 * 65536.0f;
        if (DAT_0069a988 != 0.0f) {
            DAT_0069a9e4 = 1.0f / DAT_0069a988;
        } else {
            DAT_0069a9e4 = 1.0f;
        }
        FrameTimeBase = 0.0333333351f;
        DAT_0069a9b0 = 0.016666668f;
        DAT_0069aa04 = 60.0f;
        FramesPerSecond = 60;
        DAT_0069a870 = 1.0f;
        DAT_0069aa78 = 0.93333334f;
        DAT_0069a878 = 0;
    }
    DAT_0069a9cc = 1;
    FrameAccelBase = 0.002f;
    DAT_0069aa00 = 4.00000044e-06f;
    if (DAT_0069a870 != 0.0f) {
        DAT_0069aa98 = 1.0f / DAT_0069a870;
    } else {
        DAT_0069aa98 = 1.0f;
    }
    DAT_0069a9c0 = DAT_0069aa48;
    DAT_0069a864 = DAT_0069aaac;
    DAT_0069aa08 = FrameTimeBase;
    DAT_0069aa24 = DAT_0069a9f8;
    DAT_0069aa30 = DAT_0069a984;
    DAT_0069aaa4 = DAT_0069aa80;
    DAT_0069aa28 = DAT_0069a9a0;
    DAT_0069aa40 = DAT_0069aa3c;
    DAT_0069aa34 = DAT_0069a980;
    DAT_0069aa94 = DAT_0069aa7c;
    DAT_0069a9dc = DAT_0069aa44;
    DAT_0069aa10 = DAT_0069a860;
    DAT_0069a86c = DAT_0069a990;
    DAT_0069aa38 = DAT_0069aa68;
    DAT_0069aa2c = DAT_0069a99c;
    DAT_0069aaa0 = 1.0f;
    DAT_0069a9d4 = DAT_0069aa0c;
    DAT_0069a9fc = DAT_0069a870;
    DAT_0069a9a4 = FramesPerSecond;
    DAT_0069a9e8 = DAT_0069a9b0;
    if (DAT_0069a9b0 != 0.0f) {
        DAT_0069a868 = 1.0f / DAT_0069a9b0;
    } else {
        DAT_0069a868 = 1.0f;
    }
    DAT_0069aab0 = DAT_0069a9b0 * 65536.0f;
    if (DAT_0069aab0 != 0.0f) {
        DAT_0069aa1c = 1.0f / DAT_0069aab0;
    } else {
        DAT_0069aa1c = 1.0f;
    }
    if (DAT_0069a870 != 0.0f) {
        DAT_0069aa4c = 1.0f / DAT_0069a870;
        CalcFrameTimes();
        return;
    }
    DAT_0069aa4c = 1.0f;
    CalcFrameTimes();
}

/* A dot product summed z, y, x (as the original groups it). */
static __inline float DotZYX(VuVec *a, VuVec *b) {
    return a->z * b->z + a->y * b->y + a->x * b->x;
}

// FUNCTION: BIONICLE 0x4a1870
float FindBestSplineKVal3d(BIOSPLINE *Spline, VuVec *Pos) {
    float BestDistSqr;
    float BestK;
    int NumSegs;
    int BestIndx;
    int i;
    float ABdotAP;
    float SegMagSqr;
    float DistSqr;
    float t;
    VuVec v;
    VuVec AP;

    BestDistSqr = FLT_MAX;
    BestIndx = -1;
    NumSegs = Spline->NumPoints - 1;
    for (i = 0; i < NumSegs; i++) {
        VuVec *p = &Spline->Points[i];
        AP.x = Pos->x - p->x;
        AP.y = Pos->y - p->y;
        AP.z = Pos->z - p->z;
        VuVec *d = &Spline->SegDir[i];
        ABdotAP = AP.x * d->x + AP.z * d->z + AP.y * d->y;
        if (ABdotAP <= 0.0f) {
            DistSqr = AP.z * AP.z + AP.y * AP.y + AP.x * AP.x;
            if (DistSqr < BestDistSqr) {
                BestDistSqr = DistSqr;
                BestIndx = i;
                BestK = 0.0f;
            }
        } else {
            SegMagSqr = DotZYX(&Spline->SegDir[i], &Spline->SegDir[i]);
            if (SegMagSqr <= ABdotAP) {
                VuVec *q = &Spline->Points[i + 1];
                AP.x = Pos->x - q->x;
                AP.y = Pos->y - q->y;
                AP.z = Pos->z - q->z;
                DistSqr = AP.z * AP.z + AP.y * AP.y + AP.x * AP.x;
                if (DistSqr < BestDistSqr) {
                    BestDistSqr = DistSqr;
                    BestIndx = i;
                    BestK = 1.0f;
                }
            } else {
                t = ABdotAP / SegMagSqr;
                v = Spline->SegDir[i] * t + Spline->Points[i];
                AP.x = Pos->x - v.x;
                AP.y = Pos->y - v.y;
                AP.z = Pos->z - v.z;
                DistSqr = AP.z * AP.z + AP.y * AP.y + AP.x * AP.x;
                if (DistSqr < BestDistSqr) {
                    BestDistSqr = DistSqr;
                    BestIndx = i;
                    BestK = t;
                }
            }
        }
    }
    if (BestIndx == -1) {
        return -10000.0f;
    }
    return (float)BestIndx + BestK;
}

/* The PS2's VuVec subtract and add into a vector through a pointer: one base load for the three components. */
static __forceinline void VecSubFromInl(VuVec *V, VuVecData *W) {
    V->x = V->x - W->x;
    V->y = V->y - W->y;
    V->z = V->z - W->z;
}

static __forceinline void VecAddToInl(VuVec *V, VuVecData *W) {
    V->x = W->x + V->x;
    V->y = W->y + V->y;
    V->z = W->z + V->z;
}

// FUNCTION: BIONICLE 0x4a4cf0
COLLSPLINE *GenerateCollSpline(SPLINEHOLDER *Holder, SPLINEHOLDER *MatchHolder, VARIPTR *Buffer, VARIPTR *BufferEnd) {
    COLLSPLINE *Dest;
    VuVec Norm;
    Norm = V010;
    VuVec SegDir;
    VuVec C;
    VuVec D;
    VuVec AC;
    VuVec BD;
    int NumSegments;
    int NumOriginalPoints;
    int MemSize;
    int NumMatchPoints;
    int i;
    float fDot;

    if (Holder == NULL || Holder->Data == NULL) {
        return NULL;
    }
    NumOriginalPoints = GenSplineGetNumPoints(Holder->Data, Holder->Type, 1);
    NumMatchPoints = GenSplineGetNumPointsInline(MatchHolder, 1);
    if (NumOriginalPoints < 2 || (NumMatchPoints != 0 && NumOriginalPoints != NumMatchPoints)) {
        return NULL;
    }
    MemSize = NumOriginalPoints * 0x41 + (COLLSPLINE_HEAD - 0x31);
    Dest = (COLLSPLINE *)((Buffer->intaddr + 15) & ~15);
    Buffer->intaddr = (Buffer->intaddr + 15 & ~15) + MemSize;
    memset(Dest, 0, MemSize);
    Buffer->intaddr = (Buffer->intaddr + 15) & ~15;
    Dest->SourceType = Holder->Type;
    Dest->NumPoints = NumOriginalPoints;
    Dest->Name = GenSplineGetNameInline(Holder);
    Dest->Points = (VuVec *)((char *)Dest + COLLSPLINE_HEAD);
    VuVec *q = Dest->Points + NumOriginalPoints;
    Dest->SegMin = q;
    q += NumOriginalPoints - 1;
    Dest->SegMax = q;
    q += NumOriginalPoints - 1;
    Dest->EndFlags = (unsigned char *)(q + (NumOriginalPoints - 1));
    Dest->SegTan = q;
    Dest->TwoD = NumMatchPoints == 0;
    i = 0;
    while (i < NumOriginalPoints) {
        GenSplineGetPoint(Holder->Data, Holder->Type, 1, i, &Dest->Points[i]);
        i++;
    }
    Dest->Min = Dest->Points[0];
    Dest->Max = Dest->Points[0];
    for (i = 1; i < NumOriginalPoints; i++) {
        NuVecMin((NUVEC *)&Dest->Min, (NUVEC *)&Dest->Min, (NUVEC *)&Dest->Points[i]);
        NuVecMax((NUVEC *)&Dest->Max, (NUVEC *)&Dest->Max, (NUVEC *)&Dest->Points[i]);
    }
    Dest->Min.x = Dest->Min.x - v111.x;
    Dest->Min.y = Dest->Min.y - v111.y;
    Dest->Min.z = Dest->Min.z - v111.z;
    VuVec *Mx;
    Mx = &Dest->Max;
    Mx->x = v121.x + Mx->x;
    Mx->y = v121.y + Mx->y;
    Mx->z = v121.z + Mx->z;
    NumSegments = Dest->NumPoints - 1;
    for (i = 0; NumSegments > i; i++) {
        VuVec *A;
        A = &Dest->Points[i];
        VuVec *B;
        B = &Dest->Points[i + 1];
        SegDir.x = B->x - A->x;
        SegDir.y = B->y - A->y;
        SegDir.z = B->z - A->z;
        NuVecMin((NUVEC *)&Dest->SegMin[i], (NUVEC *)A, (NUVEC *)B);
        NuVecMax((NUVEC *)&Dest->SegMax[i], (NUVEC *)A, (NUVEC *)B);
        if (NumMatchPoints != 0) {
            GenSplineGetPoint(MatchHolder->Data, MatchHolder->Type, 1, i + 1, &C);
            GenSplineGetPoint(MatchHolder->Data, MatchHolder->Type, 1, i, &D);
            AC.x = C.x - A->x;
            AC.y = C.y - A->y;
            AC.z = C.z - A->z;
            BD.x = D.x - B->x;
            BD.y = D.y - B->y;
            BD.z = D.z - B->z;
            NuVecCross((NUVEC *)&Dest->SegTan[i], (NUVEC *)&AC, (NUVEC *)&BD);
        } else {
            NuVecCross((NUVEC *)&Dest->SegTan[i], (NUVEC *)&SegDir, (NUVEC *)&Norm);
            Dest->SegTan[i].y = 0.0f;
        }
        NuVecNorm((NUVEC *)&Dest->SegTan[i], (NUVEC *)&Dest->SegTan[i]);
        Dest->SegTan[i].w = 1.0f;
        VecSubFromInl(&Dest->SegMin[i], &v111);
        VecAddToInl(&Dest->SegMax[i], &v121);
    }
    for (i = 0; NumSegments > i; i++) {
        Dest->EndFlags[i] = 0;
        if (i > 0) {
            Dest->EndFlags[i] |= (Dest->EndFlags[i - 1] >> 2) & 3;
        }
        if (i < NumSegments - 1) {
            fDot = (Dest->Points[i + 2].x - Dest->Points[i + 1].x) * Dest->SegTan[i].x + ((Dest->Points[i + 2].y - Dest->Points[i + 1].y) * Dest->SegTan[i].y + (Dest->Points[i + 2].z - Dest->Points[i + 1].z) * Dest->SegTan[i].z);
            if (fDot <= 0.0f) {
                Dest->EndFlags[i] |= 4;
                fDot = Dest->SegTan[i].x * Dest->SegTan[i + 1].x + Dest->SegTan[i + 1].y * Dest->SegTan[i].y + Dest->SegTan[i].z * Dest->SegTan[i + 1].z;
                if (fDot <= 0.0f) {
                    Dest->EndFlags[i] |= 8;
                }
            }
        }
    }
    return Dest;
}

/* The collision spline's debug draw settings (placeholder names). */
// GLOBAL: BIONICLE 0x6075e0
float CollDrawViewDistSqr = 625.0f;
// GLOBAL: BIONICLE 0x6075e4
float CollDrawNormScale = -1.0f;
// GLOBAL: BIONICLE 0x6075e8
int CollDrawLinesOnly = 1;

#define DrawDebugQuad ((void (*)(VuVec *, VuVec *, VuVec *, VuVec *, int, int, int, float))NuEmptyFolded)
#define DrawDebugArrow ((void (*)(VuVec *, VuVec *, float, int, int, int, float))NuEmptyFolded)

/* VuVecAddScale's body (0x4a35f0), inlined: DrawSpline's original builds C and D through two such R
 * temporaries (its frame, 0x84, and the x87 spills at 0x4a4b77 and 0x4a4bbd); the PS2 calls VuVecAddScale. */
static __forceinline void AddScaleInl(VuVec *Dest, VuVec *A, VuVec *B, float Scale) {
    VuVec R;

    R.x = Scale * B->x;
    R.y = Scale * B->y;
    R.z = Scale * B->z;
    Dest->x = R.x + A->x;
    Dest->y = R.y + A->y;
    Dest->z = R.z + A->z;
}

// FUNCTION: BIONICLE 0x4a4ae0
void DrawSpline(COLLSPLINE *Spline, float Radius, int ColA, int ColB, int DrawNow, int DrawFlags) {

    VuVec Temp;
    VuVec Rel;
    VuVec DrawNorm;
    VuVec C;
    VuVec D;
    VuVec Mid;
    int j;

    if (Spline != NULL) {
        for (j = 0; j < Spline->NumPoints - 1; j++) {
            Rel.x = Spline->Points[j + 1].x - Spline->Points[j].x;
            Rel.y = Spline->Points[j + 1].y - Spline->Points[j].y;
            Rel.z = Spline->Points[j + 1].z - Spline->Points[j].z;
            NuVecCross((NUVEC *)&Temp, (NUVEC *)&Rel, (NUVEC *)&Spline->SegTan[j]);
            NuVecNorm((NUVEC *)&Temp, (NUVEC *)&Temp);
            Temp.w = 1.0f;
            AddScaleInl(&C, &Spline->Points[j + 1], &Temp, CollDrawNormScale);
            AddScaleInl(&D, &Spline->Points[j], &Temp, CollDrawNormScale);
            if (CollDrawLinesOnly != 0) {
                DrawDebugLine(&Spline->Points[j], &Spline->Points[j + 1], ColA, DrawNow, DrawFlags, CollDrawViewDistSqr);
            } else {
                DrawDebugQuad(&Spline->Points[j], &Spline->Points[j + 1], &C, &D, ColA, DrawNow, DrawFlags, CollDrawViewDistSqr);
            }
            Mid.x = Spline->Points[j].x + Spline->Points[j + 1].x;
            Mid.y = Spline->Points[j].y + Spline->Points[j + 1].y;
            Mid.z = Spline->Points[j].z + Spline->Points[j + 1].z;
            Mid.x += C.x;
            Mid.y += C.y;
            Mid.z += C.z;
            Mid.x += D.x;
            Mid.y += D.y;
            Mid.z += D.z;
            Mid.x *= 0.25f;
            Mid.y *= 0.25f;
            Mid.z *= 0.25f;
            DrawDebugArrow(&Mid, &Spline->SegTan[j], -0.5f, ColB, DrawNow, DrawFlags, CollDrawViewDistSqr);
        }
    }
}

/* VuVec::Magnitude expanded in place (SSE inline assembly; see creature.cpp). */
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

// FUNCTION: BIONICLE 0x4a3ca0
float FindBestSplineKVal(BIOSPLINE *Spline, VuVec *Pos, VuMtx *Axis, float MaxYDist, int Linear, int Style) {
    VuVec AP;
    float KVal[100];
    float YDist[100];
    float PlaneDistSqr[100];
    float PerpDist[100];
    int NumSegs;
    int i;
    int BestIndx;
    float BestDist;
    float BestK;
    float AlongZ;
    float AlongX;
    float dx;
    float dy;
    float dz;
    float Dist;
    float fDot;
    float fAbs;

    NumSegs = Spline->NumPoints - 1;
    for (i = 0; NumSegs > i; i++) {
        dx = Pos->x - Spline->Points[i].x;
        dy = Pos->y - Spline->Points[i].y;
        dz = Pos->z - Spline->Points[i].z;
        KVal[i] = ((dx * Spline->SegDir[i].x + dy * Spline->SegDir[i].y) + dz * Spline->SegDir[i].z) / Spline->SegMagSqr[i];
        AlongX = dy * Axis->m[0][1] + (dz * Axis->m[0][2] + dx * Axis->m[0][0]);
        AlongZ = dx * Axis->m[2][0] + (dy * Axis->m[2][1] + dz * Axis->m[2][2]);
        fDot = (Spline->SegDir[i].x * Axis->m[2][0] + (Spline->SegDir[i].y * Axis->m[2][1] + Spline->SegDir[i].z * Axis->m[2][2])) * AlongX - ((Spline->SegDir[i].z * Axis->m[0][2] + Spline->SegDir[i].y * Axis->m[0][1]) + Spline->SegDir[i].x * Axis->m[0][0]) * AlongZ;
        *(int *)&fAbs = *(int *)&fDot & 0x7fffffff;
        PerpDist[i] = fAbs / Spline->SegMag[i];
        fDot = (dx * Axis->m[1][0] + dy * Axis->m[1][1]) + dz * Axis->m[1][2];
        *(int *)&fAbs = *(int *)&fDot & 0x7fffffff;
        YDist[i] = fAbs;
        PlaneDistSqr[i] = AlongZ * AlongZ + AlongX * AlongX;
    }
    BestIndx = -1;
    BestDist = 100.0f;
    if (Style == 0 || Style == 2) {
        i = 0;
        while (i < NumSegs) {
            if (PerpDist[i] < BestDist && KVal[i] >= 0.0f && KVal[i] <= 1.0f && YDist[i] <= MaxYDist) {
                BestK = KVal[i];
                BestDist = PerpDist[i];
                BestIndx = i;
            }
            i++;
        }
    }
    if (Style == 1 || Style == 2) {
        BestDist = BestDist * BestDist;
        for (i = 0; i < NumSegs; i++) {
            if (PlaneDistSqr[i] < BestDist && KVal[i] >= 0.0f && KVal[i] <= 1.0f && YDist[i] <= MaxYDist) {
                BestK = KVal[i];
                BestDist = PlaneDistSqr[i];
                BestIndx = i;
            }
        }
        BestDist = NuFsqrt(BestDist);
    }
    i = 1;
    while (i < NumSegs) {
        if (KVal[i - 1] > 1.0f && KVal[i] < 0.0f && YDist[i] <= MaxYDist) {
            AP.x = Spline->Points[i].x - Pos->x;
            AP.y = Spline->Points[i].y - Pos->y;
            AP.z = Spline->Points[i].z - Pos->z;
            VU_MAGNITUDE(AP, Dist);
            if (Dist < BestDist) {
                BestK = 0.0f;
                BestIndx = i;
                BestDist = Dist;
            }
        }
        i++;
    }
    if (BestIndx != -1) {
        return (float)BestIndx + BestK;
    }
    BestIndx = -1;
    BestDist = 10000.0f;
    for (i = 0; Spline->NumPoints > i; i++) {
        dx = Spline->Points[i].x - Pos->x;
        dy = Spline->Points[i].y - Pos->y;
        dz = Spline->Points[i].z - Pos->z;
        Dist = dz * dz + dy * dy + dx * dx;
        if (!(Dist < BestDist)) {
            continue;
        }
        BestIndx = i;
        BestDist = Dist;
    }
    if (BestIndx == -1) {
        return -10000.0f;
    }
    return (float)BestIndx;
}

/* The KVal dot product, inlined: (x, y, z) . *v1. As a call it gives the original's sum
 * grouping in every copy of the 4x-unrolled first loop below: (y + x) + z in copies 1, 2 and
 * the remainder, (y + z) + x in copies 3 and 4, z always reloaded from AP.z (0x4a45e6-0x4a45f6,
 * 0x4a4646-0x4a465a, 0x4a46ad-0x4a46ce, 0x4a4725-0x4a473a, 0x4a47fb-0x4a480c); written out in
 * the loop, MSVC grouped copy 2 as (z + y) + x. The PS2 build's locals for this function show
 * an inlined dot product with a `_VUVEC *v1` parameter. */
static __forceinline float SplineDotXYZ(float x, float y, float z, VuVec *v1) {
    return x * v1->x + y * v1->y + z * v1->z;
}

// FUNCTION: BIONICLE 0x4a4510
float FindBestSplineKVal(BIOSPLINE *Spline, VuVec *Pos, int Linear) {
    VuVec AP;
    float SegmentKVal[100];
    float SegmentDist2D[100];
    int NumSegments;
    int BestSegment;
    float Dist;
    float BestDist;
    float fDot;
    float fAbs;
    int i;
    int j;

    NumSegments = Spline->NumPoints - 1;
    for (i = 0; i < NumSegments; i++) {
        VuVec *p = &Spline->Points[i];
        float dx = Pos->x - p->x;
        float dy = Pos->y - p->y;
        AP.z = Pos->z - p->z;
        VuVec *d = &Spline->SegDir[i];
        SegmentKVal[i] = SplineDotXYZ(dx, dy, AP.z, &Spline->SegDir[i]) / Spline->SegMagSqr[i];
        fDot = dx * d->z - AP.z * d->x;
        *(int *)&fAbs = *(int *)&fDot & 0x7fffffff;
        SegmentDist2D[i] = fAbs / Spline->SegMag[i];
    }
    BestSegment = -1;
    BestDist = 100.0f;
    float BestSegmentFraction;
    j = 0;
    while (j < NumSegments) {
        if (SegmentDist2D[j] < BestDist && SegmentKVal[j] >= 0.0f && SegmentKVal[j] <= 1.0f) {
            BestSegment = j;
            BestSegmentFraction = SegmentKVal[j];
            BestDist = SegmentDist2D[j];
        }
        j++;
    }
    for (i = 1; NumSegments > i; i++) {
        if (SegmentKVal[i - 1] > 1.0f && SegmentKVal[i] < 0.0f) {
            AP.x = Spline->Points[i].x - Pos->x;
            AP.y = Spline->Points[i].y - Pos->y;
            AP.z = Spline->Points[i].z - Pos->z;
            VU_MAGNITUDE(AP, Dist);
            if (Dist < BestDist) {
                BestSegmentFraction = 0.0f;
                BestDist = Dist;
                BestSegment = i;
            }
        }
    }
    if (BestSegment != -1) {
        return (float)BestSegment + BestSegmentFraction;
    }
    return -10000.0f;
}
