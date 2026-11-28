extern "C" {
#include "nuvec.h"
#include "nurand.h"
#include "nucamera.h"
}
#include <float.h>
#include <string.h>
#include "Geoms/KdTerrain.h"
#include "Engine/Collider.h"
#include "Toolkit/DynoDraw.h"
#include "Toolkit/GeometryFuncs.h"

/* The kd-tree terrain collider (PS2: gameapi/DynoSDK/Geoms/KdTerrain.cpp). The terrain is
 * a tree of nodes over buckets of quads; a quad is two triangles. */

// SYNTHETIC: BIONICLE 0x59c930
// KdTerrain::`scalar deleting destructor'

/* How far the debug render looks (an initialised static in the exe's data). */
// GLOBAL: BIONICLE 0x639028
static float RenderDistance = 20.0f;

/* Axis `i` of a vector (x, y, z). */
#define AXIS(v, i) ((&(v).x)[i])

// FUNCTION: BIONICLE 0x59b8e0
void DynoTri::CalculateNormal() {
    VuVec Edges[2];
    Edges[0].x = Verts[1].x - Verts[0].x;
    Edges[0].y = Verts[1].y - Verts[0].y;
    Edges[0].z = Verts[1].z - Verts[0].z;
    Edges[1].x = Verts[2].x - Verts[0].x;
    Edges[1].y = Verts[2].y - Verts[0].y;
    Edges[1].z = Verts[2].z - Verts[0].z;
    NuVecCross((NUVEC *)&Normal, (NUVEC *)&Edges[0], (NUVEC *)&Edges[1]);
    NuVecNorm((NUVEC *)&Normal, (NUVEC *)&Normal);
    Normal.w = 1.0f;
}

// FUNCTION: BIONICLE 0x59c900
void DynoTri::Init(VuVec &A, VuVec &B, VuVec &C, short Type, short Filter) {
    Init(A, B, C);
    *(short *)&Verts[0].w = Type;
    *(short *)&Verts[1].w = Filter;
}

// FUNCTION: BIONICLE 0x59b970
void KdTerrain::SetFilterMask(unsigned short mask) {
    FilterMask = mask;
}

// FUNCTION: BIONICLE 0x59b980
unsigned short KdTerrain::GetFilterMask() {
    return FilterMask;
}

// FUNCTION: BIONICLE 0x59b990
void KdTerrain::GetMinMax(VuVec &min, VuVec &max) {
    min = Min;
    max = Max;
}

// FUNCTION: BIONICLE 0x59b9d0
void KdTerrain::UpdateMinMax() {
    if (Proxy) {
        Proxy->SetMinMax(Min, Max);
    }
}

// FUNCTION: BIONICLE 0x59b9f0
void KdTerrain::CalcualteMinMax() {
    Min.x = FLT_MAX;
    Min.y = FLT_MAX;
    Min.z = FLT_MAX;
    Min.w = 1.0f;
    Max.w = 1.0f;
    Max.x = -FLT_MAX;
    Max.y = -FLT_MAX;
    Max.z = -FLT_MAX;
    for (int i = 0; i < NumBuckets; i++) {
        KdBucket *b = &Buckets[i];
        VuVec bmin, bmax;
        bmin = b->Min;
        bmax = b->Max;
        Min.x = bmin.x <= Min.x ? bmin.x : Min.x;
        Max.x = Max.x <= bmax.x ? bmax.x : Max.x;
        Min.y = Min.y < bmin.y ? Min.y : bmin.y;
        Max.y = Max.y <= bmax.y ? bmax.y : Max.y;
        Min.z = Min.z < bmin.z ? Min.z : bmin.z;
        Max.z = Max.z <= bmax.z ? bmax.z : Max.z;
    }
    if (Max.x - Min.x < 0.001f) {
        Max.x += 0.001f;
        Min.x -= 0.001f;
    }
    if (Max.y - Min.y < 0.001f) {
        Max.y += 0.001f;
        Min.y -= 0.001f;
    }
    if (Max.z - Min.z < 0.001f) {
        Max.z += 0.001f;
        Min.z -= 0.001f;
    }
}

// FUNCTION: BIONICLE 0x59c960
KdTerrain::~KdTerrain() {
}

// FUNCTION: BIONICLE 0x59c970
KdTerrain::KdTerrain(KdTerrainDescriptor *Desc) {
    Type = KDTERRAIN;
    FilterMask = 0;
    if (Desc) {
        Version = Desc->Version;
        NumVerts = Desc->NumVerts;
        NumQuads = Desc->NumQuads;
        NumBuckets = Desc->NumBuckets;
        NumNodes = Desc->NumNodes;
        Verts = Desc->Verts;
        Quads = Desc->Quads;
        Nodes = Desc->Nodes;
        Buckets = Desc->Buckets;
        QuadFlags = 0;
        CalcualteMinMax();
    }
}

/* Index of quad corner `c` (the quad's MinMaxFlags names the corners that hold each
 * axis's extremes: x, y, z minima then maxima, two bits each). */
#define CORNER(q, shift) (&Verts[(q)->Indeces[((q)->MinMaxFlags >> (shift)) & 3]])

// FUNCTION: BIONICLE 0x59c9e0
int KdTerrain::GetTrisNearVerticalLine(VuVec &Point, DynoTri *TriList, int MaxTris) {
    short Stack[256];
    short *sp = Stack;
    int NumTris = 0;

    *sp++ = 0;
    do {
        short NodeIndex = *--sp;
        KdNode *n = &Nodes[NodeIndex];
        if (n->Norm_Index == 3) {
            KdBucket *b = &Buckets[n->Back_Index];
            if (b->Min.x <= Point.x && Point.x <= b->Max.x && b->Min.z <= Point.z && Point.z <= b->Max.z) {
                for (unsigned short i = 0; i < b->NumTris(); i++) {
                    KdQuad *q = &Quads[b->TriIndex() + i];
                    if (q->TerrainExtra == 0 || (FilterMask & q->TerrainExtra) == 0) {
                        if (CORNER(q, 0)->x <= Point.x && CORNER(q, 4)->z <= Point.z && Point.x <= CORNER(q, 6)->x &&
                            Point.z <= CORNER(q, 10)->z) {
                            VuVec *V0 = &Verts[q->Indeces[0]];
                            VuVec *V2 = &Verts[q->Indeces[2]];
                            if (NumTris < MaxTris) {
                                TriList[NumTris++].Init(*V2, Verts[q->Indeces[1]], *V0, q->Material, q->TerrainExtra);
                            }
                            if (q->Indeces[2] != q->Indeces[3] && NumTris < MaxTris) {
                                TriList[NumTris++].Init(*V0, Verts[q->Indeces[3]], *V2, q->Material, q->TerrainExtra);
                            }
                        }
                    }
                }
            }
        } else {
            if (AXIS(Point, n->Norm_Index) >= n->Back_Plane) {
                *sp++ = NodeIndex + 1;
            }
            if (AXIS(Point, n->Norm_Index) <= n->Front_Plane) {
                *sp++ = n->Back_Index;
            }
        }
    } while (sp != Stack);
    return NumTris;
}

// FUNCTION: BIONICLE 0x59ccd0
int KdTerrain::GetTrisInAABB(VuVec &Min, VuVec &Max, int MaxTris, DynoTri *TriList) {
    short Stack[256];
    short *sp = Stack;
    int NumTris = 0;

    *sp++ = 0;
    do {
        sp--;
        KdNode *n = &Nodes[*sp];
        if (n->Norm_Index == 3) {
            KdBucket *b = &Buckets[n->Back_Index];
            if (b->Min.x <= Max.x && b->Max.x >= Min.x && b->Min.y <= Max.y && b->Max.y >= Min.y && b->Min.z <= Max.z &&
                b->Max.z >= Min.z) {
                for (unsigned short i = 0; i < b->NumTris(); i++) {
                    KdQuad *q = &Quads[b->TriIndex() + i];
                    if (q->TerrainExtra == 0 || (FilterMask & q->TerrainExtra) == 0) {
                        if (CORNER(q, 0)->x <= Max.x && CORNER(q, 2)->y <= Max.y && CORNER(q, 4)->z <= Max.z &&
                            CORNER(q, 6)->x >= Min.x && CORNER(q, 8)->y >= Min.y && CORNER(q, 10)->z >= Min.z) {
                            VuVec *V0 = &Verts[q->Indeces[0]];
                            VuVec *V2 = &Verts[q->Indeces[2]];
                            if (NumTris < MaxTris) {
                                TriList[NumTris++].Init(*V2, Verts[q->Indeces[1]], *V0, q->Material, q->TerrainExtra);
                            }
                            if (q->Indeces[2] != q->Indeces[3] && NumTris < MaxTris) {
                                TriList[NumTris++].Init(*V0, Verts[q->Indeces[3]], *V2, q->Material, q->TerrainExtra);
                            }
                        }
                    }
                }
            }
        } else {
            if (AXIS(Max, n->Norm_Index) >= n->Back_Plane) {
                *sp = *sp + 1;
                sp++;
            }
            if (AXIS(Min, n->Norm_Index) <= n->Front_Plane) {
                *sp++ = n->Back_Index;
            }
        }
    } while (sp != Stack);
    return NumTris;
}

// FUNCTION: BIONICLE 0x59d040
int KdTerrain::GetQuadsInAABB(VuVec &Min, VuVec &Max, int MaxQuads, int *QuadList) {
    short Stack[256];
    short *sp = Stack;
    int NumQuads = 0;

    *sp++ = 0;
    do {
        sp--;
        KdNode *n = &Nodes[*sp];
        if (n->Norm_Index == 3) {
            KdBucket *b = &Buckets[n->Back_Index];
            if (b->Min.x <= Max.x && b->Max.x >= Min.x && b->Min.y <= Max.y && b->Max.y >= Min.y && b->Min.z <= Max.z &&
                b->Max.z >= Min.z) {
                for (unsigned short i = 0; i < b->NumTris(); i++) {
                    KdQuad *q = &Quads[b->TriIndex() + i];
                    if (q->TerrainExtra == 0 || (FilterMask & q->TerrainExtra) == 0) {
                        if (CORNER(q, 0)->x <= Max.x && CORNER(q, 2)->y <= Max.y && CORNER(q, 4)->z <= Max.z &&
                            CORNER(q, 6)->x >= Min.x && CORNER(q, 8)->y >= Min.y && CORNER(q, 10)->z >= Min.z &&
                            NumQuads < MaxQuads) {
                            QuadList[NumQuads] = b->TriIndex() + i;
                            NumQuads++;
                        }
                    }
                }
            }
        } else {
            if (AXIS(Max, n->Norm_Index) >= n->Back_Plane) {
                *sp = *sp + 1;
                sp++;
            }
            if (AXIS(Min, n->Norm_Index) <= n->Front_Plane) {
                *sp++ = n->Back_Index;
            }
        }
    } while (sp != Stack);
    return NumQuads;
}

// FUNCTION: BIONICLE 0x59de80
float KdTerrain::SqrDistanceFromPoint(VuVec &P, VuVec &ClosestPoint, float Tolerance) {
    VuVec Min, Max;
    int QuadList[500];
    float MinSqrDist = FLT_MAX;

    Min.x = P.x - Tolerance;
    Min.y = P.y - Tolerance;
    Min.z = P.z - Tolerance;
    Max.x = Tolerance + P.x;
    Max.y = Tolerance + P.y;
    Max.z = Tolerance + P.z;
    int NumQuads = GetQuadsInAABB(Min, Max, 500, QuadList);
    for (int i = 0; i < NumQuads; i++) {
        KdQuad *q = &Quads[QuadList[i]];
        DynoTri Tri;
        VuVec Closest;
        Tri.Init(Verts[q->Indeces[2]], Verts[q->Indeces[1]], Verts[q->Indeces[0]]);
        float SqrDist = Tri.SqrDistance(P, Closest);
        if (SqrDist < MinSqrDist) {
            MinSqrDist = SqrDist;
            ClosestPoint = Closest;
        }
        if (q->Indeces[2] != q->Indeces[3]) {
            Tri.Init(Verts[q->Indeces[0]], Verts[q->Indeces[3]], Verts[q->Indeces[2]]);
            SqrDist = Tri.SqrDistance(P, Closest);
            if (SqrDist < MinSqrDist) {
                MinSqrDist = SqrDist;
                ClosestPoint = Closest;
            }
        }
    }
    return MinSqrDist;
}

// FUNCTION: BIONICLE 0x59d2f0
bool KdTerrain::RayCast(DynoRay &R, RayResult &Result, RayFlags Flags) {
    short NearNodes[256];
    float NearTimes[256];
    short FarNodes[256];
    float FarTimes[256];
    short *nsp = NearNodes;
    float *ntp = NearTimes;
    short *fsp = FarNodes;
    float *ftp = FarTimes;

    Result.FaceIndex = -1;
    Result.Tofi = R.Length;
    NearNodes[0] = 0;
    nsp = &NearNodes[1];
    NearTimes[0] = 0.0f;
    ntp = &NearTimes[1];
    do {
        short NodeIndex;
        float t;
        if (nsp == NearNodes) {
            NodeIndex = *--fsp;
            t = *--ftp;
        } else {
            NodeIndex = *--nsp;
            t = *--ntp;
        }
        KdNode *n = &Nodes[NodeIndex];
        if (t <= Result.Tofi) {
            int axis = n->Norm_Index;
            if (axis == 3) {
                KdBucket *b = &Buckets[n->Back_Index];
                float d = RayCastAABB(b->Min, b->Max, R.Origin, R.Normal);
                if (0.0f <= d && d < Result.Tofi) {
                    for (unsigned int i = 0; i < b->NumTris(); i++) {
                        KdQuad *q = &Quads[b->TriIndex() + i];
                        if (q->TerrainExtra == 0 || (FilterMask & q->TerrainExtra) == 0) {
                            VuVec QMax, QMin;
                            QMin.x = CORNER(q, 0)->x;
                            QMin.y = CORNER(q, 2)->y;
                            QMin.z = CORNER(q, 4)->z;
                            QMax.x = CORNER(q, 6)->x;
                            QMax.y = CORNER(q, 8)->y;
                            QMax.z = CORNER(q, 10)->z;
                            d = RayCastAABB(QMin, QMax, R.Origin, R.Normal);
                            if (0.0f <= d && d < Result.Tofi) {
                                VuVec *V0 = &Verts[q->Indeces[0]];
                                VuVec *V2 = &Verts[q->Indeces[2]];
                                VuVec *V3 = &Verts[q->Indeces[3]];
                                VuVec Normal;
                                d = RayCastTri(*V2, Verts[q->Indeces[1]], *V0, R.Origin, R.Normal, Normal);
                                if (0.0f <= d && d <= Result.Tofi) {
                                    Result.Tofi = d;
                                    Result.HitNormal = Normal;
                                    Result.FaceIndex = b->TriIndex() + i;
                                }
                                if (q->Indeces[2] != q->Indeces[3]) {
                                    d = RayCastTri(*V0, *V3, *V2, R.Origin, R.Normal, Normal);
                                    if (0.0f <= d && d <= Result.Tofi) {
                                        Result.Tofi = d;
                                        Result.HitNormal = Normal;
                                        Result.FaceIndex = b->TriIndex() + i;
                                    }
                                }
                            }
                        }
                    }
                }
            } else {
                float p = t * AXIS(R.Normal, axis) + AXIS(R.Origin, axis);
                if (n->Back_Plane <= p) {
                    if (p <= n->Front_Plane) {
                        *nsp++ = n->Back_Index;
                        *nsp++ = NodeIndex + 1;
                        *ntp++ = t;
                        *ntp++ = t;
                    } else {
                        *nsp++ = NodeIndex + 1;
                        *ntp++ = t;
                        float dt = n->Front_Plane - p;
                        if (AXIS(R.Normal, n->Norm_Index) != 0.0f) {
                            dt = dt / AXIS(R.Normal, n->Norm_Index);
                        }
                        if (0.0f <= dt && dt < Result.Tofi) {
                            *fsp++ = n->Back_Index;
                            *ftp++ = dt;
                        }
                    }
                } else {
                    *nsp++ = n->Back_Index;
                    *ntp++ = t;
                    float dt = n->Back_Plane - p;
                    if (AXIS(R.Normal, n->Norm_Index) != 0.0f) {
                        dt = dt / AXIS(R.Normal, n->Norm_Index);
                    }
                    if (0.0f <= dt && dt < Result.Tofi) {
                        *fsp++ = NodeIndex + 1;
                        *ftp++ = dt;
                    }
                }
            }
        }
    } while (nsp != NearNodes || fsp != FarNodes);
    if (Result.FaceIndex == -1) {
        return false;
    }
    Result.HitPoint = R.Normal * Result.Tofi + R.Origin;
    Result.TerrainType = Quads[Result.FaceIndex].Material;
    Result.FilterType = Quads[Result.FaceIndex].TerrainExtra;
    return true;
}

// FUNCTION: BIONICLE 0x59bb90
bool KdTerrain::SphereCast(DynoRay &ray, RayResult &Result, int NumTris, DynoTri *TriList, RayFlags Flags) {
    RayResult TempResult;
    float MinSqrDist;
    int TriIndex;
    float MinTofi;

    Result.Embedded = false;
    Result.Errored = false;
    Result.EmbeddedDist = 0.0f;
    Result.Tofi = ray.Length;
    MinTofi = -ray.Radius;
    TriIndex = -1;
    MinSqrDist = FLT_MAX;
    if (Flags & RAY_NOEMBED) {
        MinTofi = -1e-6f;
    }
    for (int i = 0; i < NumTris; i++) {
        bool Hit = TriList[i].SphereCast(ray, TempResult, Flags);
        float SqrDist = TriList[i].SqrDistance(ray.Origin, TempResult.HitPoint);
        if (SqrDist < MinSqrDist) {
            MinSqrDist = SqrDist;
            Result.HitPoint = TempResult.HitPoint;
        }
        if (Hit && TempResult.Tofi > MinTofi && TempResult.Tofi <= Result.Tofi) {
            TriIndex = i;
            Result.Tofi = TempResult.Tofi;
        }
    }
    if (MinSqrDist < ray.Radius * ray.Radius) {
        Result.Embedded = true;
        Result.Tofi = -MinSqrDist;
        Result.EmbeddedDist = 0.0f;
        return true;
    }
    if (TriIndex != -1) {
        if (Result.Tofi < 0.0f) {
            Result.EmbeddedDist = 0.0f;
            Result.Embedded = true;
            Result.Tofi = -(ray.Radius * ray.Radius) + MinSqrDist;
            Result.HitNormal = ray.Origin - Result.HitPoint;
        } else {
            Result.EmbeddedDist = 0.0f;
            Result.Embedded = false;
            VuVec NewPos = ray.Origin + ray.Normal * Result.Tofi;
            TriList[TriIndex].SqrDistance(NewPos, Result.HitPoint);
            Result.HitNormal = NewPos - Result.HitPoint;
            NuVecNorm((NUVEC *)&Result.HitNormal, (NUVEC *)&Result.HitNormal);
            Result.HitNormal.w = 1.0f;
        }
        Result.TerrainType = TriList[TriIndex].GetTerrainType();
        Result.FilterType = TriList[TriIndex].GetTerrainFilter();
    }
    return TriIndex != -1;
}

// FUNCTION: BIONICLE 0x59be90
bool KdTerrain::EllipseCast(DynoRay &ray, RayResult &Result, int NumTris, DynoTri *TriList, RayFlags Flags) {
    RayResult TempResult;
    DynoRay EllipseRay;
    DynoTri Tri;
    int TriIndex = -1;
    float MinTofi = -ray.Radius;
    float InvScale = 1.0f / ray.YScale;

    Result.Tofi = ray.Length;
    memcpy(&EllipseRay, &ray, sizeof(DynoRay));
    EllipseRay.Origin.y = EllipseRay.Origin.y * InvScale;
    EllipseRay.Normal.y = EllipseRay.Normal.y * InvScale;
    for (int i = 0; i < NumTris; i++) {
        memcpy(&Tri, &TriList[i], sizeof(DynoTri));
        Tri.Verts[0].y = Tri.Verts[0].y * InvScale;
        Tri.Verts[1].y = Tri.Verts[1].y * InvScale;
        Tri.Verts[2].y = Tri.Verts[2].y * InvScale;
        Tri.CalculateNormal();
        bool Hit = Tri.SphereCast(EllipseRay, TempResult, Flags);
        if (Hit && TempResult.Tofi > MinTofi && TempResult.Tofi <= Result.Tofi) {
            TriIndex = i;
            Result.Tofi = TempResult.Tofi;
        }
    }
    if (TriIndex != -1) {
        Result.TerrainType = TriList[TriIndex].GetTerrainType();
        Result.FilterType = TriList[TriIndex].GetTerrainFilter();
        memcpy(&Tri, &TriList[TriIndex], sizeof(DynoTri));
        Tri.Verts[0].y = Tri.Verts[0].y * InvScale;
        Tri.Verts[1].y = Tri.Verts[1].y * InvScale;
        Tri.Verts[2].y = Tri.Verts[2].y * InvScale;
        VuVec NewPos = ray.Normal * Result.Tofi + EllipseRay.Origin;
        Tri.SqrDistance(NewPos, Result.HitPoint);
        Result.HitNormal = NewPos - Result.HitPoint;
        Result.HitPoint.y = Result.HitPoint.y * ray.YScale;
        Result.HitNormal.y = Result.HitNormal.y / ray.YScale;
        NuVecNorm((NUVEC *)&Result.HitNormal, (NUVEC *)&Result.HitNormal);
        Result.HitNormal.w = 1.0f;
        Result.TerrainType = Tri.GetTerrainType();
        Result.FilterType = Tri.GetTerrainFilter();
    }
    return TriIndex != -1;
}

// FUNCTION: BIONICLE 0x59c190
bool KdTerrain::BionicleCast(DynoRay &ray, RayResult &Result, int NumTris, DynoTri *TriList, RayFlags Flags) {
    RayResult TempResult;
    DynoRay EllipseRay;
    DynoTri Tri;
    int TriIndex = -1;
    float MinTofi = -ray.Radius;
    float InvScale = 1.0f / ray.YScale;

    Result.Tofi = ray.Length;
    memcpy(&EllipseRay, &ray, sizeof(DynoRay));
    EllipseRay.Origin.y = EllipseRay.Origin.y * InvScale;
    EllipseRay.Normal.y = EllipseRay.Normal.y * InvScale;
    for (int i = 0; i < NumTris; i++) {
        memcpy(&Tri, &TriList[i], sizeof(DynoTri));
        Tri.Verts[0].y = Tri.Verts[0].y * InvScale;
        Tri.Verts[1].y = Tri.Verts[1].y * InvScale;
        Tri.Verts[2].y = Tri.Verts[2].y * InvScale;
        Tri.CalculateNormal();
        bool Hit = Tri.SphereCast(EllipseRay, TempResult, Flags);
        if (Flags & RAY_PENDEPTH) {
            float SqrDist = Tri.SqrDistance(EllipseRay.Origin, TempResult.HitPoint);
            if (SqrDist < Result.MinDist) {
                Result.MinDist = SqrDist;
                Result.EPoint = TempResult.HitPoint;
            }
        }
        if (Hit && TempResult.Tofi > MinTofi && TempResult.Tofi <= Result.Tofi) {
            TriIndex = i;
            Result.Tofi = TempResult.Tofi;
        }
    }
    if (TriIndex != -1) {
        Result.TerrainType = TriList[TriIndex].GetTerrainType();
        Result.FilterType = TriList[TriIndex].GetTerrainFilter();
        memcpy(&Tri, &TriList[TriIndex], sizeof(DynoTri));
        Tri.Verts[0].y = Tri.Verts[0].y * InvScale;
        Tri.Verts[1].y = Tri.Verts[1].y * InvScale;
        Tri.Verts[2].y = Tri.Verts[2].y * InvScale;
        VuVec NewPos = ray.Normal * Result.Tofi + EllipseRay.Origin;
        Tri.SqrDistance(NewPos, Result.HitPoint);
        Result.HitNormal = NewPos - Result.HitPoint;
        Result.HitPoint.y = Result.HitPoint.y * ray.YScale;
        Result.HitNormal.y = Result.HitNormal.y / ray.YScale;
        NuVecNorm((NUVEC *)&Result.HitNormal, (NUVEC *)&Result.HitNormal);
        Result.HitNormal.w = 1.0f;
        Result.TerrainType = Tri.GetTerrainType();
        Result.FilterType = Tri.GetTerrainFilter();
    }
    return TriIndex != -1;
}

/* The sphere, ellipse and Bionicle casts: the triangles in the swept box, then the cast
 * against them. */

// FUNCTION: BIONICLE 0x59d9b0
bool KdTerrain::SphereCast(DynoRay &R, RayResult &Result, RayFlags Flags) {
    DynoTri TriList[500];
    VuVec Rad;
    VuVec Velocity;
    VuVec min;
    VuVec max;
    VuVec v;

    Rad.x = R.Radius;
    Rad.y = R.Radius;
    Rad.z = R.Radius;
    Velocity = R.Normal * R.Length;
    min = R.Origin - Rad;
    v = R.Origin + Rad;
    if (R.Normal.x > 0.0f) {
        max.x = v.x + Velocity.x;
    } else {
        min.x = min.x + Velocity.x;
        max.x = v.x;
    }
    if (R.Normal.y > 0.0f) {
        max.y = v.y + Velocity.y;
    } else {
        min.y = min.y + Velocity.y;
        max.y = v.y;
    }
    if (R.Normal.z > 0.0f) {
        max.z = v.z + Velocity.z;
    } else {
        min.z = min.z + Velocity.z;
        max.z = v.z;
    }
    int NumTris = GetTrisInAABB(min, max, 500, TriList);
    return SphereCast(R, Result, NumTris, TriList, Flags);
}

// FUNCTION: BIONICLE 0x59db40
bool KdTerrain::EllipseCast(DynoRay &R, RayResult &Result, RayFlags Flags) {
    static DynoTri TriList[500];
    VuVec Rad;
    VuVec Velocity;
    VuVec min;
    VuVec max;
    VuVec v;

    Rad.x = R.Radius;
    Rad.y = R.YScale * R.Radius;
    Rad.z = R.Radius;
    Velocity = R.Normal * R.Length;
    min = R.Origin - Rad;
    v = R.Origin + Rad;
    if (R.Normal.x > 0.0f) {
        max.x = v.x + Velocity.x;
    } else {
        min.x = min.x + Velocity.x;
        max.x = v.x;
    }
    if (R.Normal.y > 0.0f) {
        max.y = v.y + Velocity.y;
    } else {
        min.y = min.y + Velocity.y;
        max.y = v.y;
    }
    if (R.Normal.z > 0.0f) {
        max.z = v.z + Velocity.z;
    } else {
        min.z = min.z + Velocity.z;
        max.z = v.z;
    }
    int NumTris = GetTrisInAABB(min, max, 500, TriList);
    return EllipseCast(R, Result, NumTris, TriList, Flags);
}

// FUNCTION: BIONICLE 0x59dce0
bool KdTerrain::BionicleCast(DynoRay &R, RayResult &Result, RayFlags Flags) {
    static DynoTri TriList[500];
    VuVec Rad;
    VuVec Velocity;
    VuVec min;
    VuVec max;
    VuVec v;

    Rad.x = R.Radius;
    Rad.y = R.YScale * R.Radius;
    Rad.z = R.Radius;
    Velocity = R.Normal * R.Length;
    min = R.Origin - Rad;
    v = R.Origin + Rad;
    if (R.Normal.x > 0.0f) {
        max.x = v.x + Velocity.x;
    } else {
        min.x = min.x + Velocity.x;
        max.x = v.x;
    }
    if (R.Normal.y > 0.0f) {
        max.y = v.y + Velocity.y;
    } else {
        min.y = min.y + Velocity.y;
        max.y = v.y;
    }
    if (R.Normal.z > 0.0f) {
        max.z = v.z + Velocity.z;
    } else {
        min.z = min.z + Velocity.z;
        max.z = v.z;
    }
    int NumTris = GetTrisInAABB(min, max, 500, TriList);
    return BionicleCast(R, Result, NumTris, TriList, Flags);
}

// FUNCTION: BIONICLE 0x59c500
void RenderMyTri(VuVec &A, VuVec &B, VuVec &C, int Colour) {
    VuVec FaceNorm;
    VuVec Edge0;
    VuVec Edge1;
    VuVec Mid;
    VuVec Tip;

    Edge0.x = B.x - A.x;
    Edge0.y = B.y - A.y;
    Edge0.z = B.z - A.z;
    Edge1.x = C.x - A.x;
    Edge1.y = C.y - A.y;
    Edge1.z = C.z - A.z;
    Mid = A + B + C;
    Mid = Mid * (1.0f / 3.0f);
    FaceNorm = Mid;
    NuVecCross((NUVEC *)&FaceNorm, (NUVEC *)&Edge0, (NUVEC *)&Edge1);
    NuVecNorm((NUVEC *)&FaceNorm, (NUVEC *)&FaceNorm);
    FaceNorm.w = 1.0f;
    Tip = FaceNorm + Mid;
    RenderLine(Mid, Tip, 0xfffffff);
    RenderTri(A, B, C, Colour);
}

// FUNCTION: BIONICLE 0x59c700
void KdTerrain::Render() {
    NuRandSeed(1);
    for (int i = 0; i < NumBuckets; i++) {
        unsigned char r = (unsigned char)(int)(NuRandFloat() * 255.0f);
        unsigned char g = (unsigned char)(int)(NuRandFloat() * 255.0f);
        unsigned char b = (unsigned char)(int)(NuRandFloat() * 255.0f);
        unsigned int Colour = (((0xffffff00u | b) << 8 | g) << 8) | r;
        KdBucket *Bucket = &Buckets[i];
        float MinZ;
        if (NuCameraClipTestExtentsGeneric((NUVEC *)&Bucket->Min, (NUVEC *)&Bucket->Max, 0, RenderDistance, 0, &MinZ)) {
            for (unsigned int j = 0; j < Bucket->NumTris(); j++) {
                KdQuad *q = &Quads[Bucket->TriIndex() + j];
                VuVec *V0 = &Verts[q->Indeces[0]];
                VuVec *V1 = &Verts[q->Indeces[1]];
                VuVec *V2 = &Verts[q->Indeces[2]];
                VuVec *V3 = &Verts[q->Indeces[3]];
                RenderMyTri(*V2, *V1, *V0, Colour);
                if (q->Indeces[2] != q->Indeces[3]) {
                    RenderMyTri(*V0, *V3, *V2, Colour);
                }
            }
        }
    }
}
