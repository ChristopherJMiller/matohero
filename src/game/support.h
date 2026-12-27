#ifndef SUPPORT_H
#define SUPPORT_H

extern "C" {
#include "nugscn.h"
#include "nuspecial.h"
}
#include "DynoSDK/VuVec.h"

/* game/support.cpp: the game's own utility code (splines, name tables, frame-time scale
 * factors, small vector and seek helpers). C++; names and layouts are the PS2's
 * (Bionicle.ps2/support.cpp), with VuMtx as the Dyno SDK's. */

/* The Dyno SDK's constant vectors: dynamic constructors on the PS2, static data on PC, so
 * plain structs (support.cpp has the data). */
struct __declspec(align(16)) VuVecData {
    float x;
    float y;
    float z;
    float w;
};
extern VuVecData v000;
extern VuVecData v111;
extern VuVecData v010;

void NuGScnRemoveEmpty(NUGSCN **ScenePtrPtr);

typedef enum splinetype {
    SPLINE_STANDARD = 0,
    SPLINE_EDBSPLINE = 1
} splinetype;

/* A spline the level can name: either a scene spline (SPLINE_STANDARD, an NUGSPLINE) or
 * one of the spline editor's (SPLINE_EDBSPLINE, an EdBSpline). */
struct SPLINEHOLDER {
    char *Name;
    void *Data;
    splinetype Type;
};

struct BIOSPLINE {
    VuVec Min;
    VuVec Max;
    int NumPoints;
    unsigned int Closed : 1;
    unsigned int FlagsUnusedAsYet : 15;
    unsigned int IdentType : 16;
    char *Name;
    VuVec *Points;
    VuVec *SegDir;
    VuVec *SegTan;
    float *SegMag;
    float *SegMagSqr;
    splinetype SourceType;
};

struct NAMEID {
    int Id;
    char *Name;
};

/* The power table's ids (support.cpp: InitPowNameTable, GetLiveCalcPowAddress). The original keeps each
 * multiplier's address in the int Id; where pointers are 8 bytes the id is the multiplier's offset from
 * CALCPOW_0_0f (all of them are support.cpp's globals), which fits an int and is never -1, ConvertNameToId's
 * "not found" (docs/64bit.md 5, step 8). */
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ != 4
#define POW_ID(var) ((int)((char *)&(var) - (char *)&CALCPOW_0_0f))
#define POW_ADDR(id) ((float *)((char *)&CALCPOW_0_0f + (id)))
#else
#define POW_ID(var) ((int)&(var))
#define POW_ADDR(id) ((float *)(id))
#endif

void TidyMtx(VuMtx *Mtx);

/* Inlined by-value-scale helpers: the original keeps the scale factor on the x87 stack and copies it per call.
   d[i] = s * v[i] and d[i] = v[i] * s (the operand order decides the fld/fmul form). Pass the scale as an
   expression, not a local, where the original's factor is popped per row. */
static __forceinline void ScaleRow3(float *d, float *v, float s) {
    d[0] = s * v[0];
    d[1] = s * v[1];
    d[2] = s * v[2];
}

static __forceinline void ScaleRow3b(float *d, float *v, float s) {
    d[0] = v[0] * s;
    d[1] = v[1] * s;
    d[2] = v[2] * s;
}

/* 0x439a10, defined in frontend.cpp. */
VuVec operator*(float s, VuVec &v);
void GenSplineGetPoint(SPLINEHOLDER *Holder, int AllPoints, int Indx, VuVec *Point);
char *GenSplineGetName(SPLINEHOLDER *Holder);
int GenSplineGetNumPoints(SPLINEHOLDER *Holder, int AllPoints);
float FindBestSplineKVal(BIOSPLINE *Spline, VuVec *Pos, int Linear);
float FindBestSplineKVal3d(BIOSPLINE *Spline, VuVec *Pos);
float FindBestSplineKVal(BIOSPLINE *Spline, VuVec *Pos, VuMtx *Axis, float MaxYDist, int Linear, int Style); /* 0x4a3ca0 */
int InsideSpline(BIOSPLINE *Spline, VuVec *Pos);
int FindBestSplineIndxForwards(BIOSPLINE *Spline, VuVec *Pos, int Indx);
void GenSplineGetDirMtx(SPLINEHOLDER *Holder, VuVec *Upwards, VuMtx *Mtx);
int GenSplineFindAllBeg(NUGSCN *Scene, char *Name, SPLINEHOLDER *GenSplines, int MaxSplines);
void GenSplineSort(SPLINEHOLDER *GenSplines, int NumSplines);
bh_intptr_t GenSplineFind(NUGSCN *Scene, char *Name, SPLINEHOLDER *Holder);
float MoveAlongSpline(BIOSPLINE *Spline, float KVal, float MoveDist);
void DrawSpline(BIOSPLINE *Spline, float Radius, int ColA, int ColB, int DrawNow, int DrawFlags, float ViewDistSqr);
/* A collision spline (PS2: collspline_s, 0x50 bytes): the segments' bounds and tangents
 * and the end flags GenerateCollSpline fills. */
struct COLLSPLINE {
    /* 0x00 */ VuVec Min;
    /* 0x10 */ VuVec Max;
    /* 0x20 */ int NumPoints;
    /* 0x24 */ char *Name;
    /* 0x28 */ void *Shootable; /* SHOOTABLE * */
    /* 0x2c */ void *Puzzle; /* PUZZLE * */
    /* 0x30 */ void *Message; /* AIMESSAGE * */
    /* 0x34 */ VuVec *Points;
    /* 0x38 */ VuVec *SegMin;
    /* 0x3c */ VuVec *SegMax;
    /* 0x40 */ VuVec *SegTan;
    /* 0x44 */ unsigned char *EndFlags;
    /* 0x48 */ unsigned int PuzzleTurnOn : 1;
    unsigned int NotWater : 1;
    unsigned int OnlyWater : 1;
    unsigned int NotFire : 1;
    unsigned int OnlyFire : 1;
    unsigned int NotClimb : 1;
    unsigned int OnlyClimb : 1;
    unsigned int TwoD : 1;
    unsigned int Damage : 1;
    /* 0x4c */ splinetype SourceType;
};
typedef char check_COLLSPLINE_SourceType[BH_LAYOUT32((int)&((COLLSPLINE *)0)->SourceType == 0x4c) ? 1 : -1];
typedef char check_COLLSPLINE_EndFlags[BH_LAYOUT32((int)&((COLLSPLINE *)0)->EndFlags == 0x44) ? 1 : -1];
void DrawSpline(COLLSPLINE *Spline, float Radius, int ColA, int ColB, int DrawNow, int DrawFlags);
/* A spline's header in the buffer, its points after it (GenerateBioSpline, GenerateCollSpline): cl's 0x50 bytes
 * where pointers are 4 bytes, the struct's size (a multiple of 16, VuVec's alignment) where they are 8
 * (docs/64bit.md 5, step 8). */
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ != 4
#define BIOSPLINE_HEAD ((int)sizeof(BIOSPLINE))
#define COLLSPLINE_HEAD ((int)sizeof(COLLSPLINE))
#else
#define BIOSPLINE_HEAD 0x50
#define COLLSPLINE_HEAD 0x50
#endif
int MaxNameIdList(NAMEID *List);
int ConvertNameToId(NAMEID *List, char *Name);
char *ConvertIdToName(NAMEID *List, int Id);
void NewSeekLinear(float *Val, float Target, float Inc, float Dec);
void NewSeekHalfLife(float *Val, float Target, float PowVal);
void NewSeekHalfLife(VuVec *Val, VuVec *Target, float PowVal);
void NewSeekHalfLife(short *Ang, short TargAng, float PowVal);
int ProcessTimer(float &Timer);
void CalcFrameTimes(); /* 0x4a2820 */
void SetPalNtsc(int Pal); /* 0x4a3000 */
class GUIWindow;
void AlternateFlashGuiWindows(GUIWindow *WinA, GUIWindow *WinB, int &Toggle);
float VuVecDistSqr(VuVec *A, VuVec *B);
float VuVecDistSqr(VuVec *A, VuVec *B, VuVec *Dist);
float VuVecDist(VuVec *A, VuVec *B);
float VuVecDist(VuVec *A, VuVec *B, VuVec *Dist);
void VuVecTween(VuVec *Dest, VuVec *A, VuVec *B, float Scale);
void VuVecAddScale(VuVec *Dest, VuVec *A, VuVec *B, float Scale);
void VuVecScaleAccum(VuVec *Dest, VuVec *A, float Scale);
void VuVecAverage2(VuVec *Dest, VuVec *A, VuVec *B);
float VuVecMtxZDist(VuVec *A, VuMtx *Mtx);
float VuVecDotRel(VuVec *Norm, VuVec *A, VuVec *B);
float VuVecDotXZNormFirst(VuVec *NormA, VuVec *NormB);
void VuVecWorldSpaceExtents(VuVec *wmin, VuVec *wmax, VuMtx *wm, VuVec *Range);
float NuRandFloatRange(float min, float max);
int NuRandIntRange(int min, int max);
int IfEqThenZero(bh_intptr_t &A, bh_intptr_t B); /* target ids (bh_intptr_t: int under cl) */
int CompareNuSpecialObj(NUHSPECIAL *ObjA, NUHSPECIAL *ObjB);
void VuVecSplinePoint(VuVec *Dest, VuVec *P, float TLocal, int Linear);
int RandomInt(int a, int b);
float RandomFloat(float a, float b);
void VuVecSplinePointSafe(VuVec *Dest, VuVec *P, float Val, int MaxSeg, int Linear);
void VuVecWorldSpaceExtents(VuVec *wmin, VuVec *wmax, VuMtx *wm, VuVec *lmin, VuVec *lmax);
int FindBestSplinePoint(BIOSPLINE *Spline, float KVal, VuVec *Pos, int Linear);
void FindSplineDirection(BIOSPLINE *Spline, float KVal, VuVec *Dir, int Linear);
void FindSplineMtx(BIOSPLINE *Spline, float KVal, VuVec *Upwards, VuMtx *Mtx, int Linear);
void FindSplineMtx_90(BIOSPLINE *Spline, float KVal, VuVec *Upwards, VuMtx *Mtx, int Linear);
int GenSplineAlreadyClosed(SPLINEHOLDER *Holder, int AllPoints);
BIOSPLINE *GenerateBioSpline(SPLINEHOLDER *Holder, int AllPoints, int Closed, int Simple, float MinMaxY, VARIPTR *Buffer, VARIPTR *BufferEnd);
BIOSPLINE *GenerateBioSpline(NUGSPLINE *Source, int AllPoints, int Closed, int Simple, float MinMaxY, VARIPTR *Buffer, VARIPTR *BufferEnd);
COLLSPLINE *GenerateCollSpline(SPLINEHOLDER *Holder, SPLINEHOLDER *MatchHolder, VARIPTR *Buffer, VARIPTR *BufferEnd);
void InitPowNameTable();
float *GetLiveCalcPowAddress(char *name);
int SafeCharBaseCloseCharDef(struct chardef_s *CharDef);

#endif
