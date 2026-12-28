#include "terrchar.h"
#include "support.h"
#include "gamesys.h"
#include "creature.h"
#include "creaturemgr.h"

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
#define V000 (*(VuVec *)&v000)
extern VuVecData vp2p2p2;
#define VP2 vp2p2p2
#define MTXPOS(mx) (*(VuVec *)&(mx).m[3][0])

extern float FRAMETIME;
extern LevelManager *DAT_006517c0;
extern float CALCPOW_0_3f;

#include "scenemgr.h"
#include "scenemgr_raycast.h"
#include "scenemgr_spherecast.h"

/* The debug draw calls (empty on PC, folded into 0x5af030). */
#define DrawDebugSphere3 ((void (*)(VuVec *, float, int, int, int, float))NuEmptyFolded)
#define DrawDebugLine ((void (*)(VuVec *, VuVec *, int, int, int, float))NuEmptyFolded)
#define DrawDebugSphere ((void (*)(VuVec *, float, float, int, int, int, float))NuEmptyFolded)
#define DrawDebugSphere2 ((void (*)(VuMtx *, float, int, int, int, float))NuEmptyFolded)

/* A segment of a collision spline near the player (PS2: TERRSEGMENT). */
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
    Creature *Owner;
    COLLIDERDATA *Data;
    int Active;
    int Enabled;
    VuVec Pos;
};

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
int Cols[4] = {0xffffff, 0xff, 0xff00, 0xff0000};
// GLOBAL: BIONICLE 0x607774
int NormalCols[4] = {0xff00ff, 0xffff00, 0xff00ff, 0xffff};

/* The segment index to draw while debugging (-1: none). */
// GLOBAL: BIONICLE 0x607714
static int DebugTerrSegIndx = -1;

/* True if the box a (min amin, max amax) overlaps the box b (register arguments: the
 * original passes them in ecx, edx, edi and esi). */
// FUNCTION: BIONICLE 0x4a8e80
static __inline int BoxesOverlap(VuVec *bmin, VuVec *amax, VuVec *bmax, VuVec *amin) {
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
    VuVec *ro = &RadiusOffset;
    VuVec OldOffset = *ro;

    if (_Radius2D != 0.0f) {
        Radius2D = _Radius2D;
    } else {
        Radius2D = _Radius;
    }
    Radius = _Radius;
    ScaleY = _ScaleY;
    RadiusVec.y = _Radius * _ScaleY;
    RadiusVec.x = _Radius;
    RadiusVec.z = RadiusVec.x;
    RadiusVec.w = 0.0f;
    ro->x = 0.0f;
    ro->z = 0.0f;
    ro->y = _Radius * ScaleY;
    ro->w = 0.0f;
    float negr = -Radius;
    VuVec *fo = &FloorOffset;
    fo->x = negr * Upwards.x;
    fo->y = negr * Upwards.y;
    fo->z = negr * Upwards.z;
    RigidBody *body = Body;
    fo->y = ScaleY * fo->y;
    if (body == NULL) {
        return;
    }
    EllipseGeom *G = (EllipseGeom *)body->Geometry;
    G->Radius = Radius;
    G->SqrRadius = Radius * Radius;
    G->YScale = ScaleY;
    VuVec dv = RadiusOffset - OldOffset;
    if (dv.y < 0.0f) {
        dv.y = 0.0f;
    }
    MTXPOS(Body->GetTransform()) += dv;
    Body->GetTransform().m[3][3] = 1.0f;
    Body->UpdateTransforms();
    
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

static __forceinline void SetRow(float *r, float x, float y, float z, float w) {
    r[0] = x;
    r[1] = y;
    r[2] = z;
    r[3] = w;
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
    SetRow(M->m[1], 0.0f, 1.0f, 0.0f, M->m[1][3]);
    SetRow(M->m[2], s, 0.0f, c, M->m[2][3]);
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

/* VuVec::operator= inlined (the original inlines it here and calls it elsewhere). */
static __forceinline void VuVecCopyInl(VuVec &d, const VuVec &s) {
    d.x = s.x;
    d.y = s.y;
    d.z = s.z;
    d.w = s.w;
}

/* The difference of two vectors through pointers, inlined (the PS2 lists an inline with `_VUVEC *v1`
 * and `_VUVEC *v2` after the three copies). Written on the segment's fields, the segment pointer's
 * second copy is biased 0x18 instead of the original's 0x34 (0x4a8f83). */
static __forceinline void VuVecSubInl(VuVec *v0, VuVec *v1, VuVec *v2) {
    v0->x = v1->x - v2->x;
    v0->y = v1->y - v2->y;
    v0->z = v1->z - v2->z;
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
            if (BoxesOverlap(Min, &Spline->SegMax[i], Max, &Spline->SegMin[i]) && NumTerrSegs < 16) {
                TerrSeg->Spline = Spline;
                VuVecCopyInl(TerrSeg->A, Spline->Points[i]);
                VuVecCopyInl(TerrSeg->B, Spline->Points[i + 1]);
                VuVecCopyInl(TerrSeg->Tan, Spline->SegTan[i]);
                VuVecSubInl(&TerrSeg->AB, &TerrSeg->B, &TerrSeg->A);
                if (Spline->TwoD) {
                    TerrSeg->AB.y = 0.0f;
                }
                TerrSeg->EndTypeA = Spline->EndFlags[i] & 3;
                TerrSeg->EndTypeB = (Spline->EndFlags[i] & 0xc) >> 2;
                TerrSeg->Indx = i;
                TerrSeg->EndLinkB = NULL;
                if (LastSeg != NULL && LastSeg->Indx == i - 1) {
                    TerrSeg->EndLinkA = LastSeg;
                    LastSeg->EndLinkB = TerrSeg;
                } else {
                    TerrSeg->EndLinkA = NULL;
                }
                LastSeg = TerrSeg;
                TerrSeg++;
                NumTerrSegs++;
            }
        }
    }
}

/* The dot products of CollideTerrSegmentCache's loop, inlined (the PS2 lists an inline with a float
 * fDot twice). The original groups the first (y + x) + z (0x4a9253-0x4a9269) and the second
 * (z + x) + y (0x4a92a3-0x4a92ba); written in the loop as plain expressions, the segment pointer's
 * bias is the tangent's z, not its y as the original's (0x4a9229). */
static __forceinline float DotYXZ(VuVec *v1, VuVec *v2) {
    float fDot;

    fDot = (v1->y * v2->y + v1->x * v2->x) + v1->z * v2->z;
    return fDot;
}

static __forceinline float DotZXY(VuVec *v1, VuVec *v2) {
    float fDot;

    fDot = (v1->z * v2->z + v1->x * v2->x) + v1->y * v2->y;
    return fDot;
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
        DotP = DotYXZ(&AQ, &TerrSeg->Tan);
        if (DotP < 0.0f && -MaxEmbed < DotP) {
            Reject = 0;
            if ((TerrSeg->EndTypeA & 1) == 0 || !(DotZXY(&AQ, &TerrSeg->AB) < 0.0f)) {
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
                    Hit |= 4;
                    if (EdgeNormals != NULL) {
                        VuVec tan2;
                        tan2 = TerrSeg->Tan;
                        EdgeNormals[2] = tan2;
                        EdgeHitTimers[2] = 0.0f;
                    }
                    if (CouldWalkWater) {
                        Reject = 1;
                    }
                }
                if (TerrSeg->Spline != NULL && TerrSeg->Spline->NotFire) {
                    Hit |= 2;
                    if (EdgeNormals != NULL) {
                        VuVec tan1;
                        tan1 = TerrSeg->Tan;
                        EdgeNormals[1] = tan1;
                        EdgeHitTimers[1] = 0.0f;
                    }
                    if (CouldWalkFire) {
                        Reject = 1;
                    }
                }
                if (TerrSeg->Spline != NULL && TerrSeg->Spline->NotClimb) {
                    Hit |= 8;
                    if (EdgeNormals != NULL) {
                        VuVec tan6;
                        tan6 = TerrSeg->Tan;
                        EdgeNormals[6] = tan6;
                        EdgeHitTimers[6] = 0.0f;
                    }
                }
                if (!Reject) {
                    if (Player != NULL) {
                        if (TerrSeg->Spline->Damage) {
                            Player->TakeEdgeCollisionDamage();
                        }
                        if (DAT_006517c0 != NULL) {
                            DAT_006517c0->DebugEdgeCollisionSpline = TerrSeg->Spline;
                            DAT_006517c0->DebugEdgeCollisionSplineTimer = 2.0f;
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

/* The original keeps one slot for the first sense ray's Delta and the second cast's Start (the PS2 lists both;
 * the PC slot at 0x4a9bb6/0x4a9dd5 is shared), one for AnyHit and the final cast's ToFi (blocks that don't
 * overlap), another for the loop's ToFi, and a final Down of its own in the temporary pool. */
// FUNCTION: BIONICLE 0x4a9b20
void TerrainCharacter::ProcessBegin() {
    VuVec BC;
    VuVec Delta;
    VuVec Down;
    VuVec Point[3];
    VuVec AB;
    VuVec Norm;
    VuVec Dir;
    int i;
    VuMtx *pm0;
    RayResult Result;
    RayResult Result2;

    if (OnGround != 0 && JumpClearanceTimer == 0.0f) {
        ShouldBeOnGround = 1;
    }
    if (MTXPOS(Mtx).x != MTXPOS(Mtx).x) {
        return;
    }
    if (ClimbWallMode) {
        int AnyHit = 0;
        pm0 = &Mtx;
        Down.x = -Upwards.x;
        Down.y = -Upwards.y;
        Down.z = -Upwards.z;
        for (i = 0; 3 > i; i++) {
            Delta.x = FloorSenseScale * FloorSenseDir[i].x;
            Delta.y = FloorSenseScale * FloorSenseDir[i].y;
            Delta.z = FloorSenseScale * FloorSenseDir[i].z;
            NuVecMtxTransform((NUVEC *)&Delta, (NUVEC *)&Delta, (NUMTX *)pm0);
            if (InlineRayCastNoOut(Delta, Down, FloorSenseRayLen, 6, &Result) != NULL) {
                AnyHit = 1;
                Point[i] = Delta + Down * Result.Tofi;
            } else {
                Dir.z = (pm0->m[1][2] * FloorSenseDir[i].y + pm0->m[0][2] * FloorSenseDir[i].x) + pm0->m[2][2] * FloorSenseDir[i].z;
                Dir.x = pm0->m[1][0] * FloorSenseDir[i].y + pm0->m[2][0] * FloorSenseDir[i].z + FloorSenseDir[i].x * pm0->m[0][0];
                Dir.y = (pm0->m[1][1] * FloorSenseDir[i].y + pm0->m[0][1] * FloorSenseDir[i].x) + pm0->m[2][1] * FloorSenseDir[i].z;
                Delta = MTXPOS(Mtx);
                float ToFi = FloorSenseScale;
                if (InlineRayCast(Delta, Dir, ToFi, 6, &Result2) == NULL) {
                    VuVecScaleAccum(&Delta, &Down, FloorSenseRayLen);
                    Dir.x = -Dir.x;
                    Dir.y = -Dir.y;
                    Dir.z = -Dir.z;
                    ToFi = FloorSenseScale;
                    if (SceneMgr->RayCast(Delta, Dir, ToFi, 6, NULL) == NULL && SomeContact != 0) {
                        break;
                    }
                    Point[i] = Delta + Dir * ToFi;
                }
                Point[i] = Delta + Dir * ToFi;
                if (0 != DrawSenseStuff) {
                    DrawDebugSphere3(&Point[i], 0.3f, 0xff0000, 0, 2, 2500.0f);
                    DrawDebugLine(&MTXPOS(Mtx), &Point[i], 0xffff00, 0, 2, 2500.0f);
                }
            }
        }
        if (AnyHit != 0) {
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
        } else {
            Norm = V010;
        }
        NewSeekHalfLife(&Upwards, &Norm, UpSeekSpeed);
        NuVecNorm((NUVEC *)&Upwards, (NUVEC *)&Upwards);
        Upwards.w = 1.0f;
        if (DrawSenseStuff != 0) {
            DrawDebugLine(&MTXPOS(Mtx), &Upwards, 0xff00, 0, 2, 2500.0f);
            DrawDebugLine(&MTXPOS(Mtx), &Norm, 0xff0000, 0, 2, 2500.0f);
        }
    } else if (Upwards.y <= 0.99f) {
        NewSeekHalfLife(&Upwards, &V010, UpSeekSpeed);
        NuVecNorm((NUVEC *)&Upwards, (NUVEC *)&Upwards);
        Upwards.w = 1.0f;
    } else {
        Upwards = V010;
    }
    if (RequiresHeight && OnGround == 0 && SceneMgr != NULL) {
        VuVec Down;
        Down.x = -Upwards.x;
        Down.y = -Upwards.y;
        Down.z = -Upwards.z;
        float ToFi = FloorHeightCast;
        SceneMgr->RayCast(MTXPOS(Mtx), Down, ToFi, 6, NULL);
        Height = ToFi - RadiusOffset.y;
        if (!(Height < 0.0f)) {
            return;
        }
    }
    Height = 0.0f;
    
}

// FUNCTION: BIONICLE 0x4aa4c0
int TerrainCharacter::DebugSimpleTerrCast(VuVec *Pos, VuVec *FinalMove, VuVec *MoveDir, float MoveMag, int SlideFlags) {
    RayResult Result;
    float ToFi;
    float RemainingToMoveDist;
    int Depth;
    int Exit;
    int NewHitFlags;
    int TFlag;
    int Steep;
    float fDot;
    float fMag;

    VuVec TempPos = *Pos;
    VuVec TempDir = *MoveDir;
    RemainingToMoveDist = MoveMag;
    Depth = 3;
    Exit = 0;
    NewHitFlags = 0;
    FloorNormal = Upwards;
    TFlag = 0;
    TerrainType = 0;
    Geom *C;
    while (1) {
        ToFi = RemainingToMoveDist;
        C = SceneMgr->SphereCast(TempPos, TempDir, Radius, ScaleY, ToFi, &Result);
        RemainingToMoveDist -= ToFi;
        VuVecScaleAccum(&TempPos, &TempDir, ToFi);
        if (C != NULL) {
            fDot = Result.HitNormal.x * TempDir.x + Result.HitNormal.y * TempDir.y + Result.HitNormal.z * TempDir.z;
            if (TerrainType == 0) {
                TerrainType = Result.TerrainType;
            }
            if (Result.Embedded) {
                if (Result.Errored != 0 && SlideFlags == 2) {
                    TerrCastEmbedError = 1;
                    Result.Embedded = 0;
                }
                if (SlideFlags == 2) {
                    DrawDebugLine(&Result.HitPoint, &Result.HitNormal, Cols[Depth], 0, 2, 2500.0f);
                    DrawDebugSphere3(&Result.HitPoint, 0.2f, Cols[Depth], 0, 2, 2500.0f);
                }
                if (SlideFlags == 2 && fDot >= 0.0f) {
                    Result.Embedded = 0;
                    VuVecScaleAccum(&TempPos, &Result.HitNormal, Result.EmbeddedDist);
                } else {
                    VuVecScaleAccum(&TempPos, &Result.HitNormal, Result.EmbeddedDist + 0.01f);
                }
                if (TFlag != 0) {
                    Exit = 1;
                }
            }
            if (!Result.Embedded) {
                NewHitFlags |= 1;
                Steep = Result.HitNormal.x * Upwards.x + Upwards.y * Result.HitNormal.y + Upwards.z * Result.HitNormal.z < SteepDot;
                if (SlideFlags == 2) {
                    DrawDebugLine(&Result.HitPoint, &Result.HitNormal, NormalCols[Depth], 0, 2, 2500.0f);
                    DrawDebugSphere3(&Result.HitPoint, 0.2f, Cols[Depth], 0, 2, 2500.0f);
                }
                if (0 == TFlag) {
                    FloorNormal = Result.HitNormal;
                    TFlag = !Steep + 1;
                }
                if (2 == SlideFlags || (SlideFlags == 1 && Steep)) {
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
    float ToFi;
    float RemainingToMoveDist;
    int Exit;
    int Depth;
    int NewHitFlags;
    int TFlag;
    int Steep;
    Geom *C;
    float fDot;
    float fMag;

    VuVec TempPos = *Pos;
    VuVec TempDir = *MoveDir;
    RemainingToMoveDist = MoveMag;
    Depth = 3;
    Exit = 0;
    NewHitFlags = 0;
    TFlag = 0;
    if (DebugSimpleTerrCastOn != 0) {
        return DebugSimpleTerrCast(Pos, FinalMove, MoveDir, MoveMag, SlideFlags);
    }
    FloorNormal = Upwards;
    TerrainType = 0;
#ifdef __clang__
    /* A cast that hits nothing leaves Result.HitNormal as it was (DynoScene::BionicleCast only normalises it), and
     * the loop stores it in HitNormal, which the AI's landing and bounce read (gameaiscript.cpp): where the first
     * cast misses, the original stores the uninitialised local's garbage. The port builds start it as up, (0,1,0),
     * so a miss stores up; a later cast's miss keeps the hit before it, as in the original (docs/linux.md 1.31) */
    Result.HitNormal = V010;
#endif
    while (1) {
        ToFi = RemainingToMoveDist;
        C = SceneMgr->SphereCast(TempPos, TempDir, Radius, ScaleY, ToFi, &Result);
        RemainingToMoveDist = RemainingToMoveDist - ToFi;
        VuVecScaleAccum(&TempPos, &TempDir, ToFi);
        HitNormal = Result.HitNormal;
        if (C != NULL) {
            fDot = Result.HitNormal.x * TempDir.x + Result.HitNormal.y * TempDir.y + Result.HitNormal.z * TempDir.z;
            if (TerrainType == 0) {
                TerrainType = Result.TerrainType;
            }
            if (Result.Embedded) {
                if (Result.Errored != 0 && SlideFlags == 2) {
                    TerrCastEmbedError = 1;
                    Result.Embedded = 0;
                }
                if (SlideFlags == 2 && fDot >= 0.0f) {
                    Result.Embedded = 0;
                    VuVecScaleAccum(&TempPos, &Result.HitNormal, Result.EmbeddedDist);
                } else {
                    VuVecScaleAccum(&TempPos, &Result.HitNormal, Result.EmbeddedDist + 0.01f);
                }
                if (TFlag != 0) {
                    Exit = 1;
                }
            }
            if (!Result.Embedded) {
                NewHitFlags |= 1;
                Steep = Result.HitNormal.x * Upwards.x + Result.HitNormal.y * Upwards.y + Result.HitNormal.z * Upwards.z < SteepDot;
                if (0 == TFlag) {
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

/* Creatures push each other apart (the master switch, 1 in the shipped data). */
// GLOBAL: BIONICLE 0x607784
static int TerrCreatureCollisions = 1;

// GLOBAL: BIONICLE 0x607788
static float MaxCreaturePush = 0.3f;

// GLOBAL: BIONICLE 0x60778c
static float ConstractPushSpeed = 5.0f;

// GLOBAL: BIONICLE 0x60773c
static int TerrEdgeCollisions = 1;

// GLOBAL: BIONICLE 0x607740
static float EdgeSeekDownLimit = -5.0f;

/* Debug: force the airborne path; skip the airborne cast. */
// GLOBAL: BIONICLE 0x69ab00
static int DebugForceAirborne;

// GLOBAL: BIONICLE 0x69ab04
static int DebugNoAirCast;

float __fastcall VuVecMagnitudeSqr(VuVec *v);
extern float DAT_0069a9e0;
extern FPSPlayer *DAT_00652cbc;
extern float CALCPOW_0_05f;
extern float CALCPOW_0_1f;

/* dst = (src.x, 0, src.z): reads a returned temporary in place. */
static __forceinline void SetXZ(VuVec &dst, const VuVec &src) {
    dst.x = src.x;
    dst.z = src.z;
    dst.y = 0.0f;
    dst.w = 1.0f;
}

static __forceinline void CopyXZ(VuVec &dst, const VuVec &src) {
    dst.x = src.x;
    dst.z = src.z;
}

// FUNCTION: BIONICLE 0x4aaea0
void TerrainCharacter::Move(VuVec *EdgeNormals, float *EdgeHitTimers) {
    VuVec Start;
    VuVec Dir;
    float Mag;
    int Hit;
    int i;
    Creature *PlayerCreature;
    Creature *OtherCreature;
    VuVec (VuVec::*pAdd)(const VuVec &) const = &VuVec::operator+;
    VuVec (VuVec::*pSub)(const VuVec &) const = &VuVec::operator-;
    VuVec &(VuVec::*pMulAssign)(float) = &VuVec::operator*=;
    VuVec &(VuVec::*pAddAssign)(const VuVec &) = &VuVec::operator+=;

    FPSPlayer *Player;
    FPSPlayer *pp;
    VuVec *cpos;
    VuVec *tm;
    VuVec *up;
    VuVec *vel;

    TerrCastEmbedError = 0;
    HitFlags = 0;
    OldPos = MTXPOS(Mtx);
    Player = DAT_00652cbc;
    if (CreatureCollision && TerrCreatureCollisions != 0 && ParentCreature != NULL && Game.NoAiCreatures == 0 && ((pp = ParentPlayer) == NULL || Player->MegaJump == 0)) {
        VuVec dv;
        VuVec terr_pos;

        terr_pos = (MTXPOS(Mtx).*pAdd)(TargetMove);
        if (pp == NULL && Player != NULL) {
            PlayerCreature = FPSPLAYER_CREATURE(Player);
        } else {
            PlayerCreature = NULL;
        }
        OtherCreature = PlayerCreature;
        if (OtherCreature == NULL) {
            OtherCreature = theCreatureManager->m_Creatures.head;
        }
        while (OtherCreature != NULL) {
            if (OtherCreature != ParentCreature && (OtherCreature->ApiFlags & 0x1000) != 0 && OtherCreature->ApiDead == 0 && OtherCreature->NoCollision == 0 && (ParentCreature->ApiPushPriority < OtherCreature->ApiPushPriority || OtherCreature->m_IsPlayer != 0)) {
                TerrainCharacter *OtherTC = CREATURE_TERRCHAR(OtherCreature);
                float cr_height = OtherTC->RadiusVec.y;
                VuVec *cr_pos = &MTXPOS(OtherTC->Mtx);
                if (Game.GenFlags[0x9f] != 0 && ParentPlayer != NULL) {
                    DrawDebugSphere3(cr_pos, OtherTC->Radius2D, 0xff0000, 0, 3, 2500.0f);
                }
                if (terr_pos.y + RadiusVec.y > cr_pos->y - cr_height && terr_pos.y - RadiusVec.y < cr_height + cr_pos->y) {
                    SetXZ(dv, (terr_pos.*pSub)(*cr_pos));
                    float mindist2 = VuVecMagnitudeSqr(&dv);
                    float mindist = OtherTC->Radius2D + Radius2D;
                    if (mindist2 < mindist * mindist) {
                        mindist2 = NuFsqrt(mindist2);
                        if (mindist2 > 0.0f) {
                            (dv.*pMulAssign)(1.0f / mindist2);
                            float move = mindist - mindist2;
                            if (move > MaxCreaturePush) {
                                move = MaxCreaturePush;
                            }
                            (dv.*pMulAssign)(move);
                            (TargetMove.*pAddAssign)(dv);
                        }
                        if (ParentCreature->ContactDamage != NULL) {
                            OtherCreature->ApplyContactDamage(ParentCreature, ParentCreature->ContactDamage);
                        }
                        if (OtherCreature->ContactDamage != NULL) {
                            ParentCreature->ApplyContactDamage(OtherCreature, OtherCreature->ContactDamage);
                        }
                        ParentCreature->LastTouched = OtherCreature;
                        OtherCreature->LastTouched = ParentCreature;
                        if (Game.GenFlags[0x97] == 0) {
                            if (!ParentCreature->Flying) {
                                CREATURE_TERRCHAR(ParentCreature)->EdgeCollision = 1;
                                CREATURE_TERRCHAR(ParentCreature)->EdgeCollisionTime = 2.0f;
                            }
                            if (!OtherCreature->Flying) {
                                OtherTC->EdgeCollision = 1;
                                OtherTC->EdgeCollisionTime = 2.0f;
                            }
                        }
                    }
                }
            }
            if (PlayerCreature != NULL) {
                OtherCreature = theCreatureManager->m_Creatures.head;
                PlayerCreature = NULL;
            } else {
                OtherCreature = OtherCreature->next;
            }
        }
    }
    if ((GoldCollision || ParentPlayer != NULL) && DAT_006517c0->ConstractionCollisionActive != 0 && (cpos = DAT_006517c0->ConstractionCollisionPos) != NULL) {
        tm = &TargetMove;
        VuVec terr_pos;

        terr_pos = (MTXPOS(Mtx).*pAdd)(*tm);
        VuVec sv;
        VuVec *svp = &sv;
        CopyXZ(sv, (terr_pos.*pSub)(*cpos));
        float d2 = sv.x * sv.x + sv.z * sv.z;
        float sum = Radius2D + DAT_006517c0->ConstractionCollisionRadius2D;
        float sum2 = sum * sum;
        if (Game.GenFlags[0x9f] != 0) {
            DrawDebugSphere3(cpos, DAT_006517c0->ConstractionCollisionRadius2D, 0xff00, 0, 3, 2500.0f);
        }
        if (d2 < sum2) {
            Mag = NuFsqrt(d2);
            if (Mag > 0.0f) {
                float s = 1.0f / Mag;
                svp->x = svp->x * s;
                svp->y = 0.0f * s;
                svp->z = s * svp->z;
                float push = sum - Mag;
                if (push > MaxCreaturePush) {
                    push = MaxCreaturePush;
                }
                svp->x = svp->x * push;
                svp->y = svp->y * push;
                svp->z = svp->z * push;
                tm->x = svp->x + tm->x;
                tm->y = svp->y + tm->y;
                tm->z = svp->z + tm->z;
            }
        }
    }
    if (NumTerrColliders != 0 && ParentCreature != NULL && ParentCreature->m_IsPlayer != 0) {
        for (i = 0; i < NumTerrColliders; i++) {
            VuVec dv;
            VuVec terr_pos;

            terr_pos = MTXPOS(Mtx) + TargetMove;
            VuVec cr_pos;
            cr_pos = TerrColliders[i].Pos;
            if (Game.GenFlags[0x9f] != 0) {
                DrawDebugSphere3(&cr_pos, TerrColliders[i].Data->Radius, 0xff, 0, 3, 2500.0f);
            }
            dv = terr_pos - cr_pos;
            float d2 = dv.x * dv.x + dv.z * dv.z;
            float sum = TerrColliders[i].Data->Radius + Radius2D;
            if (d2 < sum * sum) {
                Mag = NuFsqrt(d2);
                if (Mag > 0.0f) {
                    float s = 1.0f / Mag;
                    dv.x = dv.x * s;
                    dv.y = 0.0f * s;
                    dv.z = s * dv.z;
                    float push = sum - Mag;
                    if (push > MaxCreaturePush) {
                        push = MaxCreaturePush;
                    }
                    dv.x = dv.x * push;
                    dv.y = dv.y * push;
                    dv.z = dv.z * push;
                    TargetMove.x = dv.x + TargetMove.x;
                    TargetMove.y = dv.y + TargetMove.y;
                    TargetMove.z = dv.z + TargetMove.z;
                    ParentCreature->ApplyContactDamage(TerrColliders[i].Owner, &TerrColliders[i].Data->Damage);
                }
            }
        }
    }
    if ((GoldCollision || ParentPlayer != NULL) && DAT_006517c0->ConstractionCollisionActive != 0 && DAT_006517c0->ConstractionCollisionSpline != NULL) {
        tm = &TargetMove;
        VuVec ClosestPoint = (MTXPOS(Mtx).*pAdd)(*tm);
        VuVec Rel;
        VuVec TanDir;
        VuVec A;
        VuVec B;
        VuVec Dir2;
        float KVal = FindBestSplineKVal(DAT_006517c0->ConstractionCollisionSpline, &ClosestPoint, &Mtx, 50.0f, 1, 0);
        if (Game.GenFlags[0x9f] != 0) {
            DrawSpline(DAT_006517c0->ConstractionCollisionSpline, 0.1f, 0xff00, 0xff00, 0, 3, 2500.0f);
        }
        FindBestSplinePoint(DAT_006517c0->ConstractionCollisionSpline, KVal, &A, 0);
        Rel.x = A.x - ClosestPoint.x;
        Rel.z = A.z - ClosestPoint.z;
        FindBestSplinePoint(DAT_006517c0->ConstractionCollisionSpline, KVal - 0.1f, &B, 1);
        FindBestSplinePoint(DAT_006517c0->ConstractionCollisionSpline, KVal + 0.1f, &TanDir, 1);
        TanDir.x = TanDir.x - B.x;
        TanDir.z = TanDir.z - B.z;
        TanDir.y = 0.0f;
        NuVecCross((NUVEC *)&Dir2, (NUVEC *)&TanDir, (NUVEC *)&V010);
        float Dot = Dir2.y * 0.0f + Dir2.z * Rel.z + Rel.x * Dir2.x;
        if (Dot < 0.0f) {
            NuVecNorm((NUVEC *)&Dir2, (NUVEC *)&Dir2);
            Dir2.w = 1.0f;
            float move = -(ConstractPushSpeed * FRAMETIME);
            Mag = Dir2.x * tm->x + Dir2.y * tm->y + Dir2.z * tm->z;
            if (Mag > 0.0f) {
                move = move - Mag;
            }
            if (move < Dot) {
                move = Dot;
            }
            VuVecScaleAccum(tm, &Dir2, move);
            Mag = Dir2.x * Velocity.x + Dir2.y * Velocity.y + Dir2.z * Velocity.z;
            if (Mag < 0.0f) {
                VuVecScaleAccum(&Velocity, &Dir2, ConstractPushSpeed - Mag);
            }
        }
    }
    if (EdgeCollision != 0 && TerrEdgeCollisions != 0) {
        VuVec Min;
        VuVec Max;
        VuVec Base;
        VuVec Before;
        VuVec Delta;
        VuVec Norm;

        VuVec *pos = &MTXPOS(Mtx);
        tm = &TargetMove;

        Base.x = pos->x + FloorOffset.x;
        Base.y = pos->y + FloorOffset.y;
        Base.z = pos->z + FloorOffset.z;
        NuVecMin((NUVEC *)&Min, (NUVEC *)&v000, (NUVEC *)tm);
        NuVecMax((NUVEC *)&Max, (NUVEC *)&v000, (NUVEC *)tm);
        NumTerrSegs = 0;
        Min.x = Min.x + Base.x;
        Min.y = Min.y + Base.y;
        Min.z = Min.z + Base.z;
        Max.x = Max.x + Base.x;
        Max.y = Max.y + Base.y;
        Max.z = Max.z + Base.z;
        Min.x = Min.x - VP2.x;
        Min.y = Min.y - VP2.y;
        Min.z = Min.z - VP2.z;
        Max.x = Max.x + VP2.x;
        Max.y = Max.y + VP2.y;
        Max.z = VP2.z + Max.z;
        DAT_006517c0->AddEdgeCollisionToTerrSeg(&Min, &Max, this);
        Before = *tm;
        if (CollideTerrSegmentCache(pos, tm, EdgeNormals, EdgeHitTimers, ParentPlayer) != 0) {
            Delta.x = tm->x - Before.x;
            Delta.y = tm->y - Before.y;
            Delta.z = tm->z - Before.z;
            NuVecNorm((NUVEC *)&Norm, (NUVEC *)&Delta);
            Norm.w = 1.0f;
            vel = &Velocity;
            float Dot = Norm.x * vel->x + Norm.y * vel->y + Norm.z * vel->z;
            if (Dot < 0.0f) {
                VuVecScaleAccum(vel, &Norm, -Dot);
            }
            if (OnGround == 0) {
                up = &Upwards;
                Dot = vel->z * up->z + vel->y * up->y + vel->x * up->x;
                if (Dot > EdgeSeekDownLimit) {
                    float EdgeUp = Dot;
                    NewSeekHalfLife(&EdgeUp, EdgeSeekDownLimit, CALCPOW_0_05f);
                    VuVecScaleAccum(vel, up, EdgeUp - Dot);
                }
            }
        }
    }
    if (TerrainMode == 1 && DebugForceAirborne != 0) {
        OnGround = 0;
    }
    float UpVel;
    VuVec Move_;
    tm = &TargetMove;
    up = &Upwards;
    if (OnGround != 0) {
        VuVec Down;

        Start = MTXPOS(Mtx);
        Move_ = TargetMove;
        float UpMove = up->x * tm->x + tm->y * up->y + tm->z * up->z;
        Down.x = V000.x - up->x;
        Down.y = V000.y - up->y;
        Down.z = V000.z - up->z;
        Down.w = 0.0f;
        SimpleTerrCast(&Start, &Move_, up, MaxStepUp, 0);
        Move_.x = Move_.x * 0.9f;
        Move_.y = Move_.y * 0.9f;
        Move_.z = Move_.z * 0.9f;
        UpVel = Move_.z * up->z + Move_.y * up->y + Move_.x * up->x;
        Start.x = Move_.x + Start.x;
        Start.y = Move_.y + Start.y;
        Start.z = Move_.z + Start.z;
        VuVecAddScale(&Move_, tm, up, -UpMove);
        Mag = VuVecLength(&Move_);
        if (Mag != 0.0f) {
            float s = 1.0f / Mag;
            Dir.x = Move_.x * s;
            Dir.y = Move_.y * s;
            Dir.z = Move_.z * s;
        } else {
            Dir = V000;
        }
        Hit = SimpleTerrCast(&Start, &Move_, &Dir, Mag, 2);
        Start.x = Move_.x + Start.x;
        Start.y = Move_.y + Start.y;
        Start.z = Move_.z + Start.z;
        if (Hit != 0) {
            HitFlags |= 2;
        }
        float Fall = UpMove - UpVel;
        Hit = SimpleTerrCast(&Start, &Move_, &Down, ExtraStepDown - Fall, 1);
        float Div = Move_.z * up->z + Move_.y * up->y + Move_.x * up->x;
        if (Div == 0.0f) {
            Div = 1.0f;
        }
        if (Hit == 2 || (Hit != 0 && Div > Fall)) {
            Start.x = Move_.x + Start.x;
            Start.y = Move_.y + Start.y;
            Start.z = Move_.z + Start.z;
        } else {
            VuVecScaleAccum(&Start, &Move_, Fall / Div);
        }
        if (Hit >= 0) {
            if (Hit <= 1) {
                OnGround = 0;
            } else if (Hit == 2) {
                OnGround = 1;
            }
        }
        MTXPOS(Mtx).x = Start.x;
        MTXPOS(Mtx).y = Start.y;
    } else {
        Start = MTXPOS(Mtx);
        Move_ = TargetMove;
        Mag = VuVecLength(tm);
        if (Mag == 0.0f) {
            Dir = V000;
        } else {
            float s = 1.0f / Mag;
            Dir.x = s * tm->x;
            Dir.y = tm->y * s;
            Dir.z = s * tm->z;
        }
        if (DebugNoAirCast != 0) {
            Hit = 0;
        } else {
            Hit = SimpleTerrCast(&Start, &Move_, &Dir, Mag, 2);
        }
        Start.x = Move_.x + Start.x;
        Start.y = Move_.y + Start.y;
        Start.z = Move_.z + Start.z;
        if (Hit == 2) {
            OnGround = 1;
        }
        MTXPOS(Mtx).x = Start.x;
        MTXPOS(Mtx).y = Start.y;
    }
    MTXPOS(Mtx).z = Start.z;
    MTXPOS(Mtx).w = Start.w;
    VuVec *up2 = &Upwards;
    VuVec *vel2 = &Velocity;
    tm->x = MTXPOS(Mtx).x - OldPos.x;
    tm->y = MTXPOS(Mtx).y - OldPos.y;
    tm->z = MTXPOS(Mtx).z - OldPos.z;
    UpVel = (vel2->z * up2->z + vel2->y * up2->y) + vel2->x * up2->x;
    if ((HitFlags & 2) != 0) {
        float k = DAT_0069a9e0;
        vel2->x = k * tm->x;
        vel2->y = k * tm->y;
        vel2->z = k * tm->z;
        /* Read through Velocity, not vel2: through vel2 MSVC forwards the stored z and regroups the sum (z + x) + y. */
        VuVecScaleAccum(vel2, up2, UpVel - (Velocity.z * up2->z + Velocity.y * up2->y + Velocity.x * up2->x));
    }
    if (OnGround != 0) {
        float Dot = UpVel;
        NewSeekHalfLife(&Dot, ((tm->z * up2->z + tm->y * up2->y) + tm->x * up2->x) * DAT_0069a9e0, CALCPOW_0_1f);
        VuVecScaleAccum(vel2, up2, Dot - UpVel);
        return;
    }
    if (ShouldBeOnGround != 0 && UpVel > 0.0f) {
        float Dot = UpVel;
        NewSeekHalfLife(&Dot, 0.0f, CALCPOW_0_1f);
        VuVecScaleAccum(vel2, up2, Dot - UpVel);
    }
}
