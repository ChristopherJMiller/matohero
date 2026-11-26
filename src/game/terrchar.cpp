#include "terrchar.h"
#include "support.h"
#include "gamesys.h"

extern "C" {
#include "nutrig.h"
#include "nurand.h"
#include "numtx.h"
#include "nuvec.h"
#include "nuvu0.h"
#include "folded.h"
}

#include "Engine/DynoScene.h"
#include <math.h>

/* game/terrchar.cpp (PS2: Bionicle.ps2/terrchar.cpp): 0x4a8e80-0x4aaea0. */

struct VuVecData;
extern VuVecData v010;
#define V010 (*(VuVec *)&v010)
#define MTXPOS(mx) (*(VuVec *)&(mx).m[3][0])

extern float FRAMETIME;
extern LevelManager *DAT_006517c0;
extern float CALCPOW_0_3f;

#include "scenemgr.h"

/* The debug draw calls (empty on PC, folded into 0x5af030). */
#define DrawDebugSphere3 ((void (*)(VuVec *, float, int, int, int, float))NuEmptyFolded)
#define DrawDebugLine ((void (*)(VuVec *, VuVec *, int, int, int, float))NuEmptyFolded)
#define DrawDebugSphere ((void (*)(VuVec *, float, float, int, int, int, float))NuEmptyFolded)
#define DrawDebugSphere2 ((void (*)(VuMtx *, float, int, int, int, float))NuEmptyFolded)

/* A segment of a collision spline near the player (PS2: TERRSEGMENT). */
struct COLLSPLINE {
    VuVec Min;
    VuVec Max;
    int NumPoints;
    char *Name;
    void *Shootable;
    void *Puzzle;
    void *Message;
    VuVec *Points;
    VuVec *SegMin;
    VuVec *SegMax;
    VuVec *SegTan;
    unsigned char *EndFlags;
    unsigned int PuzzleTurnOn : 1;
    unsigned int NotWater : 1;
    unsigned int OnlyWater : 1;
    unsigned int NotFire : 1;
    unsigned int OnlyFire : 1;
    unsigned int NotClimb : 1;
    unsigned int OnlyClimb : 1;
    unsigned int TwoD : 1;
    unsigned int Damage : 1;
    int SourceType;
};

struct TERRSEGMENT {
    VuVec A;
    VuVec B;
    VuVec AB;
    VuVec Tan;
    int EndTypeA;
    int EndTypeB;
    int Indx;
    COLLSPLINE *Spline;
    TERRSEGMENT *EndLinkA;
    TERRSEGMENT *EndLinkB;
};

struct TERRCOLLIDER {
    VuVec Pos;
    VuVec Radius;
};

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

// GLOBAL: BIONICLE 0x69aae0
static int NumTerrSegs;
// GLOBAL: BIONICLE 0x69aae8
static int NumTerrColliders;
// GLOBAL: BIONICLE 0x69ab10
static TERRCOLLIDER TerrColliders[4];
// GLOBAL: BIONICLE 0x69ab90
static TERRSEGMENT TerrSegs[16];

/* The floor-sensing triangle's corners, in the character's space (ProcessBegin). */
// GLOBAL: BIONICLE 0x607790
static VuVec FloorSenseDir[3] = {VuVec(0.0f, 0.0f, 1.0f), VuVec(-0.866f, 0.0f, -0.5f), VuVec(0.866f, 0.0f, -0.5f)};

/* ProcessBegin's cast distances and scale. */
// GLOBAL: BIONICLE 0x607744
static float FloorHeightCast = 1000.0f;
// GLOBAL: BIONICLE 0x607748
static float FloorSenseScale = 1.0f;
// GLOBAL: BIONICLE 0x60774c
static float FloorSenseRayLen = 3.0f;

/* Draws the floor-sensing debug lines. */
// GLOBAL: BIONICLE 0x69aaec
static int DrawSenseStuff;

/* SceneManager::RayCast (0x405840), inlined where the original inlined it. */
static __forceinline Geom *InlineRayCast(VuVec &Origin, VuVec &Dir, float &Tofi, int Flags, RayResult *Result) {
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
    Geom *g = SceneMgr->Scene->RayCast(ray, *Result, (RayFlags)0, (unsigned short)Flags);
    Tofi = Result->Tofi;
    return g;
}

static __forceinline Geom *InlineRayCastNoOut(VuVec &Origin, VuVec &Dir, float Tofi, int Flags, RayResult *Result) {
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
    return SceneMgr->Scene->RayCast(ray, *Result, (RayFlags)0, (unsigned short)Flags);
}

/* Draws SimpleTerrCast's debug lines (the PS2's DEBUGSIMPLETTERRCAST). */
// GLOBAL: BIONICLE 0x69aafc
static int DebugSimpleTerrCastOn;

/* Set when a cast starts embedded and errored in a slide mode 2 cast. */
// GLOBAL: BIONICLE 0x652ccc
static int TerrCastEmbedError;

/* A hit surface steeper than this (dot with Upwards) counts as a wall. */
// GLOBAL: BIONICLE 0x607734
static float SteepDot = 0.7f;

/* The debug cast's colours. */
// GLOBAL: BIONICLE 0x607764
static int DebugCastCols[8] = {0xffffff, 0xff, 0xff00, 0xff0000, 0xff00ff, 0xffff00, 0xff00ff, 0xffff};

/* The segment index to draw while debugging (-1: none). */
// GLOBAL: BIONICLE 0x607714
static int DebugTerrSegIndx = -1;

/* True if the box a (min amin, max amax) overlaps the box b (register arguments: the
 * original passes them in ecx, edx, edi and esi). */
// FUNCTION: BIONICLE 0x4a8e80
static int BoxesOverlap(VuVec *bmin, VuVec *amax, VuVec *bmax, VuVec *amin) {
    if (amax->x < bmin->x || amax->y < bmin->y || amax->z < bmin->z || bmax->x < amin->x || bmax->y < amin->y || bmax->z < amin->z) {
        return 0;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4a8ee0
void ClearTerrColliders() {
    NumTerrColliders = 0;
}

// FUNCTION: BIONICLE 0x4aa940
void AddTerrCollider(TERRCOLLIDER *Collider) {
    if (NumTerrColliders < 4) {
        TerrColliders[NumTerrColliders++] = *Collider;
    }
}

// FUNCTION: BIONICLE 0x4a9520
void TerrainCharacter::Render() {
    int col = 0xffffff;
    if (OnGround != 0) {
        col = 0xff00ff;
    }
    DrawDebugSphere(&MTXPOS(Mtx), Radius, ScaleY, col, 1, 2, 2500.0f);
    DrawDebugSphere2(&Mtx, Radius, col, 1, 2, 2500.0f);
}

// FUNCTION: BIONICLE 0x4a9580
void TerrainCharacter::SetRadius(float _Radius, float _ScaleY, float _Radius2D) {
    VuVec OldOffset;
    VuVec dv;

    OldOffset = RadiusOffset;
    if (_Radius2D != 0.0f) {
        Radius2D = _Radius2D;
    } else {
        Radius2D = _Radius;
    }
    ScaleY = _ScaleY;
    Radius = _Radius;
    RadiusVec.y = _Radius * _ScaleY;
    RadiusVec.x = _Radius;
    RadiusVec.z = _Radius;
    RadiusVec.w = 0.0f;
    RadiusOffset.x = 0.0f;
    RadiusOffset.z = 0.0f;
    RadiusOffset.y = _Radius * ScaleY;
    RadiusOffset.w = 0.0f;
    FloorOffset.x = -Radius * Upwards.x;
    FloorOffset.y = -Radius * Upwards.y;
    FloorOffset.z = -Radius * Upwards.z;
    FloorOffset.y = ScaleY * FloorOffset.y;
    if (Body != NULL) {
        EllipseGeom *G = (EllipseGeom *)Body->Geometry;
        G->Radius = Radius;
        G->SqrRadius = Radius * Radius;
        G->YScale = ScaleY;
        dv = RadiusOffset - OldOffset;
        if (dv.y < 0.0f) {
            dv.y = 0.0f;
        }
        MTXPOS(Body->GetTransform()) += dv;
        Body->GetTransform().m[3][3] = 1.0f;
        Body->UpdateTransforms();
    }
}

// FUNCTION: BIONICLE 0x4a9730
void TerrainCharacter::Initialise(Creature *Parent, float _Mass, float _Radius, float _ScaleY, int _TerrMode) {
    Mass = _Mass;
    Active = 1;
    SomeContact = 0;
    Velocity.Set(0.0f, 0.0f, 0.0f);
    InputVelocity.Set(0.0f, 0.0f, 0.0f);
    TargetMove.Set(0.0f, 0.0f, 0.0f);
    Upwards = V010;
    ClimbWallMode = 0;
    WalkWaterMode = 0;
    WalkFireMode = 0;
    OkToUnembedBigStyle = 0;
    OnGround = 0;
    WasOnGround = 0;
    ShouldBeOnGround = 0;
    TerrainMode = _TerrMode;
    SetRadius(_Radius, _ScaleY, 0.0f);
}

// FUNCTION: BIONICLE 0x4a97f0
void TerrainCharacter::Activate() {
    if (Body != NULL && Active == 0) {
        SceneMgr->Scene->AddBody(Body);
        Active = 1;
    }
}

// FUNCTION: BIONICLE 0x4a9820
void TerrainCharacter::Deactivate() {
    if (Body != NULL && Active != 0) {
        if (SceneMgr != NULL) {
            SceneMgr->Scene->RemoveBody(Body);
        }
        Body->Next = NULL;
        Active = 0;
    }
}

// FUNCTION: BIONICLE 0x4a9860
void TerrainCharacter::SetPos(VuVec &pos) {
    MTXPOS(Mtx) = pos;
    OldPos = MTXPOS(Mtx);
    if (Body != NULL) {
        MTXPOS(Body->GetTransform()) = pos;
        Body->GetTransform().m[3][3] = 1.0f;
        Body->UpdateTransforms();
    }
}

/* Sets a Y rotation, leaving the matrix's last column alone (register arguments: the
 * matrix in eax, the angle in ecx). */
// FUNCTION: BIONICLE 0x4053d0
static void VuMtxSetRotY(VuMtx *M, int a) {
    float c = NU_COS_LUT(a);
    float s = NU_SIN_LUT(a);
    M->m[0][1] = 0.0f;
    M->m[0][0] = c;
    M->m[0][2] = -s;
    M->m[1][0] = 0.0f;
    M->m[1][3] = M->m[1][3];
    M->m[1][2] = 0.0f;
    M->m[1][1] = 1.0f;
    M->m[2][0] = s;
    M->m[2][1] = 0.0f;
    M->m[2][2] = c;
    M->m[2][3] = M->m[2][3];
}

// FUNCTION: BIONICLE 0x4a9900
void TerrainCharacter::SetPos(VuVec &pos, int rot) {
    VuMtx *m = &Mtx;
    VuMtxSetRotY(m, rot);
    MTXPOS(*m) = pos;
    MTXPOS(*m).w = 1.0f;
    OldPos = MTXPOS(Mtx);
    if (Body != NULL) {
        NuMtxCopy((NUMTX *)&Body->GetTransform(), (NUMTX *)m);
        Body->GetTransform().m[3][3] = 1.0f;
        Body->UpdateTransforms();
    }
}

// FUNCTION: BIONICLE 0x4a99a0
void TerrainCharacter::SetMtx(VuMtx &mtx, int SmallMove) {
    OldPos = MTXPOS(Mtx);
    NuMtxCopy((NUMTX *)&Mtx, (NUMTX *)&mtx);
    if (SmallMove == 0) {
        OldPos = MTXPOS(Mtx);
        OkToUnembedBigStyle = 1;
    }
    if (Body != NULL) {
        NuMtxCopy((NUMTX *)&Body->GetTransform(), (NUMTX *)&mtx);
        Body->GetTransform().m[3][3] = 1.0f;
        Body->UpdateTransforms();
    }
}

// FUNCTION: BIONICLE 0x4a9a60
void TerrainCharacter::Reset(int FullReset) {
    float KeepA = MaxStepUp;
    float KeepB = ExtraStepDown;
    FPSPlayer *KeepPlayer = ParentPlayer;

    if (Body != NULL) {
        Body->MyRigidMass->LinearVelocity.Set(0.0f, 0.0f, 0.0f);
    }
    Active = 0;
    Upwards = V010;
    if (FullReset == 0) {
        MaxStepUp = KeepA;
        ExtraStepDown = KeepB;
        ParentPlayer = KeepPlayer;
    }
    OldPos = MTXPOS(Mtx);
    OnGround = 0;
    WasOnGround = 0;
    ShouldBeOnGround = 0;
}

// FUNCTION: BIONICLE 0x4aa990
TerrainCharacter::TerrainCharacter() {
    Reset(1);
    MaxStepUp = 0.3f;
    ExtraStepDown = 0.3f;
    ParentPlayer = NULL;
    EdgeCollision = 0;
    SetRadius(1.0f, 1.0f, 0.0f);
    RequiresHeight = 1;
    JumpClearanceTimer = 0.0f;
    UpSeekSpeed = CALCPOW_0_3f;
}

// FUNCTION: BIONICLE 0x4aa9f0
void TerrainCharacter::Destroy() {
    if (Body != NULL) {
        if (Active != 0) {
            if (SceneMgr != NULL) {
                SceneMgr->Scene->RemoveBody(Body);
            }
            Body->Next = NULL;
            Active = 0;
        }
        if (SceneMgr != NULL && Body != NULL) {
            delete Body;
        }
    }
}

// FUNCTION: BIONICLE 0x4aaa50
void TerrainCharacter::ProcessEnd() {
    UpdateWallNorms();
    WasOnGround = OnGround;
    SomeContact = 0;
}

// FUNCTION: BIONICLE 0x4aa380
void TerrainCharacter::UpdateWallNorms() {
    int i;

    WallNormActive = 0;
    if (OnGround != 0) {
        for (i = 0; i < 4; i++) {
            WallNormTimer[i] = 0.0f;
        }
        return;
    }
    for (i = 0; i < 4; i++) {
        if (WallNormTimer[i] != 0.0f) {
            WallNormTimer[i] -= FRAMETIME;
            if (WallNormTimer[i] <= 0.0f) {
                WallNormTimer[i] = 0.0f;
            } else {
                WallNormActive = 1;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4a8ef0
void AddTerrSegmentsFromSpline(COLLSPLINE *Spline, VuVec *Min, VuVec *Max) {
    TERRSEGMENT *TerrSeg = &TerrSegs[NumTerrSegs];
    TERRSEGMENT *LastSeg = NULL;
    int i;

    if (Spline != NULL && BoxesOverlap(Min, &Spline->Max, Max, &Spline->Min)) {
        for (i = 0; i < Spline->NumPoints - 1; i++) {
            if (DebugTerrSegIndx == i) {
                DrawDebugLine(&Spline->SegMin[i], &Spline->SegMax[i], NuRandInt() & 0xffffff, 0, 3, 2500.0f);
            }
            if (Spline->SegMax[i].x >= Min->x && Spline->SegMax[i].y >= Min->y && Spline->SegMax[i].z >= Min->z && Max->x >= Spline->SegMin[i].x && Max->y >= Spline->SegMin[i].y && Max->z >= Spline->SegMin[i].z && NumTerrSegs < 16) {
                TerrSeg->Spline = Spline;
                TerrSeg->A = Spline->Points[i];
                TerrSeg->B = Spline->Points[i + 1];
                TerrSeg->Tan = Spline->SegTan[i];
                TerrSeg->AB.x = TerrSeg->B.x - TerrSeg->A.x;
                TerrSeg->AB.y = TerrSeg->B.y - TerrSeg->A.y;
                TerrSeg->AB.z = TerrSeg->B.z - TerrSeg->A.z;
                if (Spline->TwoD) {
                    TerrSeg->AB.y = 0.0f;
                }
                TerrSeg->EndTypeA = Spline->EndFlags[i] & 3;
                TerrSeg->Indx = i;
                TerrSeg->EndTypeB = (Spline->EndFlags[i] & 0xc) >> 2;
                TerrSeg->EndLinkB = NULL;
                if (LastSeg != NULL && LastSeg->Indx == i - 1) {
                    TerrSeg->EndLinkA = LastSeg;
                    LastSeg->EndLinkB = TerrSeg;
                } else {
                    TerrSeg->EndLinkA = NULL;
                }
                NumTerrSegs++;
                LastSeg = TerrSeg;
                TerrSeg++;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4a9120
int CollideTerrSegmentCache(VuVec *Pos, VuVec *Move, VuVec *EdgeNormals, float *EdgeHitTimers, FPSPlayer *Player) {
    TERRSEGMENT *TerrSeg;
    VuVec End;
    VuVec AQ;
    float DotP;
    int Hit;
    int Reject;
    float MaxEmbed;
    int CouldWalkFire;
    int CouldWalkWater;
    int i;

    Hit = 0;
    CouldWalkFire = Player != NULL && Player->CurrentCharacterSlot == 0;
    CouldWalkWater = Player != NULL && Player->CurrentCharacterSlot == 1;
    if (NumTerrSegs == 0) {
        return 0;
    }
    MaxEmbed = VuVecLength(Move) + 0.5f;
    End.x = Pos->x + Move->x;
    End.y = Move->y + Pos->y;
    End.z = Move->z + Pos->z;
    if (*(char *)(Game.GenFlags + 0x1e) != 0 && GameDebug.DrawEnabled != 0) {
        DrawDebugSphere3(Pos, 0.5f, 0xff0000, 0, 3, 2500.0f);
        DrawDebugLine(Pos, &End, 0xffff00, 0, 3, 2500.0f);
    }
    TerrSeg = TerrSegs;
    for (i = 0; i < NumTerrSegs; i++, TerrSeg++) {
        AQ.x = End.x - TerrSeg->A.x;
        AQ.y = End.y - TerrSeg->A.y;
        AQ.z = End.z - TerrSeg->A.z;
        DotP = AQ.y * TerrSeg->Tan.y + AQ.x * TerrSeg->Tan.x + AQ.z * TerrSeg->Tan.z;
        if (DotP < 0.0f && -MaxEmbed < DotP) {
            Reject = 0;
            if ((TerrSeg->EndTypeA & 1) == 0 || AQ.y * TerrSeg->AB.y + AQ.x * TerrSeg->AB.x + AQ.z * TerrSeg->AB.z >= 0.0f) {
                if ((TerrSeg->EndTypeB & 1) != 0) {
                    if (VuVecDotRel(&TerrSeg->AB, &End, &TerrSeg->B) >= 0.0f) {
                        continue;
                    }
                }
                if (((TerrSeg->EndTypeB | TerrSeg->EndTypeA) & 2) != 0) {
                    float fDot = VuVecDotRel(&TerrSeg->Tan, Pos, &TerrSeg->A);
                    if (fDot < 0.0f) {
                        if ((TerrSeg->EndTypeA & 2) != 0 && TerrSeg->EndLinkA != NULL) {
                            if (fDot < VuVecDotRel(&TerrSeg->EndLinkA->Tan, Pos, &TerrSeg->EndLinkA->A)) {
                                continue;
                            }
                        }
                        if ((TerrSeg->EndTypeB & 2) != 0 && TerrSeg->EndLinkB != NULL) {
                            if (fDot < VuVecDotRel(&TerrSeg->EndLinkB->Tan, Pos, &TerrSeg->EndLinkB->A)) {
                                continue;
                            }
                        }
                    }
                }
                Hit |= 1;
                if (TerrSeg->Spline != NULL && TerrSeg->Spline->NotWater) {
                    if (EdgeNormals != NULL) {
                        EdgeNormals[2] = TerrSeg->Tan;
                        EdgeHitTimers[2] = 0.0f;
                    }
                    Hit |= 4;
                    if (CouldWalkWater) {
                        Reject = 1;
                    }
                }
                if (TerrSeg->Spline != NULL && TerrSeg->Spline->NotFire) {
                    Hit |= 2;
                    if (EdgeNormals != NULL) {
                        EdgeNormals[1] = TerrSeg->Tan;
                        EdgeHitTimers[1] = 0.0f;
                    }
                    if (CouldWalkFire) {
                        Reject = 1;
                    }
                }
                if (TerrSeg->Spline != NULL && TerrSeg->Spline->NotClimb) {
                    Hit |= 8;
                    if (EdgeNormals != NULL) {
                        EdgeNormals[6] = TerrSeg->Tan;
                        EdgeHitTimers[6] = 0.0f;
                    }
                }
                if (!Reject) {
                    if (Player != NULL) {
                        if (TerrSeg->Spline->Damage) {
                            Player->TakeEdgeCollisionDamage();
                        }
                        if (DAT_006517c0 != NULL) {
                            *(COLLSPLINE **)((char *)DAT_006517c0 + 0x968) = TerrSeg->Spline;
                            *(int *)((char *)DAT_006517c0 + 0x964) = 2;
                        }
                    }
                    VuVecScaleAccum(Move, &TerrSeg->Tan, -DotP);
                    End.x = Pos->x + Move->x;
                    End.y = Move->y + Pos->y;
                    End.z = Move->z + Pos->z;
                }
            }
        }
    }
    return Hit;
}

// FUNCTION: BIONICLE 0x4a9b20
void TerrainCharacter::ProcessBegin() {
    VuVec Point[3];
    VuVec Norm;
    VuVec AB;
    VuVec BC;
    VuVec Down;
    VuVec Dir;
    VuVec Start;
    VuVec Delta;
    VuMtx *pm0;
    int i;
    int AnyHit;
    float ToFi;
    RayResult Result;
    RayResult Result2;

    if (OnGround != 0 && JumpClearanceTimer == 0.0f) {
        ShouldBeOnGround = 1;
    }
    if (MTXPOS(Mtx).x == MTXPOS(Mtx).x) {
        if (ClimbWallMode) {
            AnyHit = 0;
            ToFi = 0.0f;
            pm0 = &Mtx;
            Down.x = -Upwards.x;
            Down.y = -Upwards.y;
            Down.z = -Upwards.z;
            for (i = 0; i < 3; i++) {
                Delta.x = FloorSenseScale * FloorSenseDir[i].x;
                Delta.y = FloorSenseScale * FloorSenseDir[i].y;
                Delta.z = FloorSenseScale * FloorSenseDir[i].z;
                NuVecMtxTransform((NUVEC *)&Delta, (NUVEC *)&Delta, (NUMTX *)pm0);
                if (InlineRayCastNoOut(Delta, Down, FloorSenseRayLen, 6, &Result) != NULL) {
                    AnyHit = 1;
                    Point[i] = Delta + Down * Result.Tofi;
                } else {
                    Start = MTXPOS(Mtx);
                    Dir.z = pm0->m[1][2] * FloorSenseDir[i].y + pm0->m[0][2] * FloorSenseDir[i].x + pm0->m[2][2] * FloorSenseDir[i].z;
                    Dir.x = pm0->m[1][0] * FloorSenseDir[i].y + pm0->m[2][0] * FloorSenseDir[i].z + FloorSenseDir[i].x * pm0->m[0][0];
                    Dir.y = pm0->m[1][1] * FloorSenseDir[i].y + pm0->m[0][1] * FloorSenseDir[i].x + pm0->m[2][1] * FloorSenseDir[i].z;
                    ToFi = FloorSenseScale;
                    if (InlineRayCast(Start, Dir, ToFi, 6, &Result2) == NULL) {
                        VuVecScaleAccum(&Start, &Down, FloorSenseRayLen);
                        Dir.x = -Dir.x;
                        Dir.y = -Dir.y;
                        Dir.z = -Dir.z;
                        ToFi = FloorSenseScale;
                        if (SceneMgr->RayCast(Start, Dir, ToFi, 6, NULL) == NULL && SomeContact != 0) {
                            break;
                        }
                        Point[i] = Start + Dir * ToFi;
                    }
                    Point[i] = Start + Dir * ToFi;
                    if (DrawSenseStuff != 0) {
                        DrawDebugSphere3(&Point[i], 0.3f, 0xff0000, 0, 2, 2500.0f);
                        DrawDebugLine(&MTXPOS(Mtx), &Point[i], 0xffff00, 0, 2, 2500.0f);
                    }
                }
            }
            if (AnyHit == 0) {
                Norm = V010;
            } else {
                AB.x = Point[1].x - Point[0].x;
                AB.y = Point[1].y - Point[0].y;
                AB.z = Point[1].z - Point[0].z;
                BC.x = Point[2].x - Point[1].x;
                BC.y = Point[2].y - Point[1].y;
                BC.z = Point[2].z - Point[1].z;
                NuVecCross((NUVEC *)&Norm, (NUVEC *)&BC, (NUVEC *)&AB);
                NuVecNorm((NUVEC *)&Norm, (NUVEC *)&Norm);
                Norm.w = 1.0f;
                if (DrawSenseStuff != 0) {
                    for (i = 0; i < 3; i++) {
                        DrawDebugSphere3(&Point[i], 0.3f, 0xff0000, 0, 2, 2500.0f);
                        DrawDebugLine(&Point[i], &Norm, 0xffff00, 0, 2, 2500.0f);
                    }
                }
            }
            NewSeekHalfLife(&Upwards, &Norm, UpSeekSpeed);
            NuVecNorm((NUVEC *)&Upwards, (NUVEC *)&Upwards);
            Upwards.w = 1.0f;
            if (DrawSenseStuff != 0) {
                DrawDebugLine(&MTXPOS(Mtx), &Upwards, 0xff00, 0, 2, 2500.0f);
                DrawDebugLine(&MTXPOS(Mtx), &Norm, 0xff0000, 0, 2, 2500.0f);
            }
        } else if (Upwards.y > 0.99f) {
            Upwards = V010;
        } else {
            NewSeekHalfLife(&Upwards, &V010, UpSeekSpeed);
            NuVecNorm((NUVEC *)&Upwards, (NUVEC *)&Upwards);
            Upwards.w = 1.0f;
        }
        if (RequiresHeight && OnGround == 0 && SceneMgr != NULL) {
            Down.x = -Upwards.x;
            Down.y = -Upwards.y;
            Down.z = -Upwards.z;
            ToFi = FloorHeightCast;
            SceneMgr->RayCast(MTXPOS(Mtx), Down, ToFi, 6, NULL);
            Height = ToFi - RadiusOffset.y;
            if (Height >= 0.0f) {
                return;
            }
        }
        Height = 0.0f;
    }
}

// FUNCTION: BIONICLE 0x4aa4c0
int TerrainCharacter::DebugSimpleTerrCast(VuVec *Pos, VuVec *FinalMove, VuVec *MoveDir, float MoveMag, int SlideFlags) {
    RayResult Result;
    VuVec TempPos;
    VuVec TempDir;
    float ToFi;
    float RemainingToMoveDist;
    int Depth;
    int Exit;
    int NewHitFlags;
    int TFlag;
    int Steep;
    Geom *C;
    float fDot;
    float fMag;
    float Push;

    TempPos = *Pos;
    TempDir = *MoveDir;
    RemainingToMoveDist = MoveMag;
    Depth = 3;
    Exit = 0;
    NewHitFlags = 0;
    FloorNormal = Upwards;
    TerrainType = 0;
    TFlag = 0;
    while (1) {
        ToFi = RemainingToMoveDist;
        C = SceneMgr->SphereCast(TempPos, TempDir, Radius, ScaleY, ToFi, &Result);
        RemainingToMoveDist -= ToFi;
        VuVecScaleAccum(&TempPos, &TempDir, ToFi);
        HitNormal = Result.HitNormal;
        if (C != NULL) {
            fDot = Result.HitNormal.x * TempDir.x + Result.HitNormal.y * TempDir.y + Result.HitNormal.z * TempDir.z;
            if (TerrainType == 0) {
                TerrainType = Result.TerrainType;
            }
            if (Result.Embedded) {
                if (SlideFlags == 2 && Result.Errored != 0) {
                    TerrCastEmbedError = 1;
                    Result.Embedded = 0;
                }
                if (SlideFlags == 2) {
                    DrawDebugLine(&Result.HitPoint, &Result.HitNormal, DebugCastCols[Depth], 0, 2, 2500.0f);
                    DrawDebugSphere3(&Result.HitPoint, 0.2f, DebugCastCols[Depth], 0, 2, 2500.0f);
                }
                if (SlideFlags == 2 && fDot >= 0.0f) {
                    Result.Embedded = 0;
                    Push = Result.EmbeddedDist;
                } else {
                    Push = Result.EmbeddedDist + 0.01f;
                }
                VuVecScaleAccum(&TempPos, &Result.HitNormal, Push);
                if (TFlag != 0) {
                    Exit = 1;
                }
            }
            if (!Result.Embedded) {
                NewHitFlags |= 1;
                Steep = Result.HitNormal.x * Upwards.x + Result.HitNormal.y * Upwards.y + Result.HitNormal.z * Upwards.z < SteepDot;
                if (SlideFlags == 2) {
                    DrawDebugLine(&Result.HitPoint, &Result.HitNormal, DebugCastCols[Depth + 4], 0, 2, 2500.0f);
                    DrawDebugSphere3(&Result.HitPoint, 0.2f, DebugCastCols[Depth], 0, 2, 2500.0f);
                }
                if (TFlag == 0) {
                    FloorNormal = Result.HitNormal;
                    TFlag = !Steep + 1;
                }
                if (SlideFlags == 2 || (SlideFlags == 1 && Steep)) {
                    VuVecScaleAccum(&TempPos, &Result.HitNormal, 0.01f);
                    if (fDot < 0.0f) {
                        VuVecScaleAccum(&TempDir, &Result.HitNormal, -fDot);
                        fMag = VuVecLength(&TempDir);
                        if (fMag != 0.0f) {
                            fDot = 1.0f / fMag;
                            TempDir.x = TempDir.x * fDot;
                            TempDir.y = TempDir.y * fDot;
                            TempDir.z = TempDir.z * fDot;
                        }
                        RemainingToMoveDist = fMag * RemainingToMoveDist;
                    }
                } else {
                    Exit = 1;
                }
                if (Result.Errored) {
                    Exit = 1;
                    VuVecScaleAccum(&TempPos, &TempDir, RemainingToMoveDist);
                }
            }
        }
        Depth--;
        if (Depth == 0 || C == NULL || Exit) {
            HitFlags |= NewHitFlags;
            FinalMove->x = TempPos.x - Pos->x;
            FinalMove->y = TempPos.y - Pos->y;
            FinalMove->z = TempPos.z - Pos->z;
            return TFlag;
        }
    }
}

// FUNCTION: BIONICLE 0x4aaa70
int TerrainCharacter::SimpleTerrCast(VuVec *Pos, VuVec *FinalMove, VuVec *MoveDir, float MoveMag, int SlideFlags) {
    RayResult Result;
    VuVec TempPos;
    VuVec TempDir;
    float ToFi;
    float RemainingToMoveDist;
    int Depth;
    int Exit;
    int NewHitFlags;
    int TFlag;
    int Steep;
    Geom *C;
    float fDot;
    float fMag;
    float Push;

    TempPos = *Pos;
    TempDir = *MoveDir;
    RemainingToMoveDist = MoveMag;
    Depth = 3;
    Exit = 0;
    NewHitFlags = 0;
    if (DebugSimpleTerrCastOn != 0) {
        return DebugSimpleTerrCast(Pos, FinalMove, MoveDir, MoveMag, SlideFlags);
    }
    FloorNormal = Upwards;
    TerrainType = 0;
    TFlag = 0;
    while (1) {
        ToFi = RemainingToMoveDist;
        C = SceneMgr->SphereCast(TempPos, TempDir, Radius, ScaleY, ToFi, &Result);
        RemainingToMoveDist -= ToFi;
        VuVecScaleAccum(&TempPos, &TempDir, ToFi);
        HitNormal = Result.HitNormal;
        if (C != NULL) {
            fDot = Result.HitNormal.x * TempDir.x + Result.HitNormal.y * TempDir.y + Result.HitNormal.z * TempDir.z;
            if (TerrainType == 0) {
                TerrainType = Result.TerrainType;
            }
            if (Result.Embedded) {
                if (SlideFlags == 2 && Result.Errored != 0) {
                    TerrCastEmbedError = 1;
                    Result.Embedded = 0;
                }
                if (SlideFlags == 2 && fDot >= 0.0f) {
                    Result.Embedded = 0;
                    Push = Result.EmbeddedDist;
                } else {
                    Push = Result.EmbeddedDist + 0.01f;
                }
                VuVecScaleAccum(&TempPos, &Result.HitNormal, Push);
                if (TFlag != 0) {
                    Exit = 1;
                }
            }
            if (!Result.Embedded) {
                NewHitFlags |= 1;
                Steep = Result.HitNormal.x * Upwards.x + Result.HitNormal.y * Upwards.y + Result.HitNormal.z * Upwards.z < SteepDot;
                if (TFlag == 0) {
                    FloorNormal = Result.HitNormal;
                    TFlag = !Steep + 1;
                }
                if (SlideFlags == 2 || (SlideFlags == 1 && Steep)) {
                    VuVecScaleAccum(&TempPos, &Result.HitNormal, 0.01f);
                    if (fDot < 0.0f) {
                        VuVecScaleAccum(&TempDir, &Result.HitNormal, -fDot);
                        fMag = VuVecLength(&TempDir);
                        if (fMag != 0.0f) {
                            fDot = 1.0f / fMag;
                            TempDir.x = TempDir.x * fDot;
                            TempDir.y = TempDir.y * fDot;
                            TempDir.z = TempDir.z * fDot;
                        }
                        RemainingToMoveDist = fMag * RemainingToMoveDist;
                    }
                } else {
                    Exit = 1;
                }
                if (Result.Errored) {
                    Exit = 1;
                    VuVecScaleAccum(&TempPos, &TempDir, RemainingToMoveDist);
                }
            }
        }
        Depth--;
        if (Depth == 0 || C == NULL || Exit) {
            HitFlags |= NewHitFlags;
            FinalMove->x = TempPos.x - Pos->x;
            FinalMove->y = TempPos.y - Pos->y;
            FinalMove->z = TempPos.z - Pos->z;
            return TFlag;
        }
    }
}
