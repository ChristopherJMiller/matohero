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

/* The PS2's NuStack<T, 256>: a fixed array and a top pointer (its constructor sets it). */
template <class T> struct KdStack {
    T Stack[256];
    T *StackTop;
    KdStack() {
        StackTop = Stack;
    }
    void Push(T v) {
        *StackTop = v;
        StackTop++;
    }
    T Pop() {
        return *--StackTop;
    }
    bool IsEmpty() {
        return StackTop == Stack;
    }
};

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
        VuVec bmin, bmax;
        bmin = Buckets[i].Min;
        bmax = Buckets[i].Max;
        Min.x = bmin.x > Min.x ? Min.x : bmin.x;
        Max.x = Max.x > bmax.x ? Max.x : bmax.x;
        Min.y = Min.y < bmin.y ? Min.y : bmin.y;
        Max.y = Max.y > bmax.y ? Max.y : bmax.y;
        Min.z = Min.z < bmin.z ? Min.z : bmin.z;
        Max.z = Max.z > bmax.z ? Max.z : bmax.z;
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
    KdStack<short> NodeStack;
    int NumTris = 0;

    NodeStack.Push(0);
    do {
        int NodeIndex = NodeStack.Pop();
        KdNode *n = &Nodes[NodeIndex];
        if (n->Norm_Index != 3) {
            if (AXIS(Point, n->Norm_Index) >= n->Back_Plane) {
                NodeStack.Push(NodeIndex + 1);
            }
            if (AXIS(Point, n->Norm_Index) <= n->Front_Plane) {
                NodeStack.Push(n->Back_Index);
            }
        } else {
            KdBucket *b = &Buckets[n->Back_Index];
            if (Point.x >= b->Min.x && Point.x <= b->Max.x && Point.z >= b->Min.z && Point.z <= b->Max.z) {
                for (unsigned short i = 0; i < b->NumTris(); i++) {
                    KdQuad *q = &Quads[b->TriIndex() + i];
                    if (q->TerrainExtra == 0 || (FilterMask & q->TerrainExtra) == 0) {
                        if (Point.x >= CORNER(q, 0)->x && Point.z >= CORNER(q, 4)->z && Point.x <= CORNER(q, 6)->x &&
                            Point.z <= CORNER(q, 10)->z) {
                            VuVec *V0 = &Verts[q->Indeces[0]];
                            VuVec *V2 = &Verts[q->Indeces[2]];
                            VuVec *V3 = &Verts[q->Indeces[3]];
                            if (NumTris < MaxTris) {
                                TriList[NumTris++].Init(*V2, Verts[q->Indeces[1]], *V0, q->Material, q->TerrainExtra);
                            }
                            if (q->Indeces[2] != q->Indeces[3] && NumTris < MaxTris) {
                                TriList[NumTris++].Init(*V0, *V3, *V2, q->Material, q->TerrainExtra);
                            }
                        }
                    }
                }
            }
        }
    } while (!NodeStack.IsEmpty());
    return NumTris;
}

// FUNCTION: BIONICLE 0x59ccd0
int KdTerrain::GetTrisInAABB(VuVec &Min, VuVec &Max, int MaxTris, DynoTri *TriList) {
    KdStack<short> NodeStack;
    int NumTris;
    NumTris = 0;

    NodeStack.Push(0);
    do {
        int NodeIndex = NodeStack.Pop();
        KdNode *n = &Nodes[NodeIndex];
        if (3 != n->Norm_Index) {
            if (AXIS(Max, n->Norm_Index) >= n->Back_Plane) {
                NodeStack.Push(NodeIndex + 1);
            }
            if (AXIS(Min, n->Norm_Index) <= n->Front_Plane) {
                NodeStack.Push(n->Back_Index);
            }
        } else {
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
                            VuVec *V3 = &Verts[q->Indeces[3]];
                            if (NumTris < MaxTris) {
                                TriList[NumTris++].Init(*V2, Verts[q->Indeces[1]], *V0, q->Material, q->TerrainExtra);
                            }
                            if (q->Indeces[2] != q->Indeces[3] && NumTris < MaxTris) {
                                TriList[NumTris++].Init(*V0, *V3, *V2, q->Material, q->TerrainExtra);
                            }
                        }
                    }
                }
            }
        }
    } while (!NodeStack.IsEmpty());
    return NumTris;
}

// FUNCTION: BIONICLE 0x59d040
int KdTerrain::GetQuadsInAABB(VuVec &Min, VuVec &Max, int MaxQuads, int *QuadList) {
    KdStack<short> NodeStack;
    int NumQuads = 0;

    NodeStack.Push(0);
    do {
        int NodeIndex = NodeStack.Pop();
        KdNode *n = &Nodes[NodeIndex];
        if (n->Norm_Index != 3) {
            if (AXIS(Max, n->Norm_Index) >= n->Back_Plane) {
                NodeStack.Push(NodeIndex + 1);
            }
            if (AXIS(Min, n->Norm_Index) <= n->Front_Plane) {
                NodeStack.Push(n->Back_Index);
            }
        } else {
            KdBucket *b = &Buckets[n->Back_Index];
            if (b->Min.x <= Max.x && b->Max.x >= Min.x && b->Min.y <= Max.y && b->Max.y >= Min.y && b->Min.z <= Max.z &&
                b->Max.z >= Min.z) {
                for (unsigned short i = 0; i < b->NumTris(); i++) {
                    int QuadIndex = b->TriIndex() + i;
                    KdQuad *q = &Quads[QuadIndex];
                    if (q->TerrainExtra == 0 || (FilterMask & q->TerrainExtra) == 0) {
                        if (CORNER(q, 0)->x <= Max.x && CORNER(q, 2)->y <= Max.y && CORNER(q, 4)->z <= Max.z &&
                            CORNER(q, 6)->x >= Min.x && CORNER(q, 8)->y >= Min.y && CORNER(q, 10)->z >= Min.z &&
                            NumQuads < MaxQuads) {
                            QuadList[NumQuads] = QuadIndex;
                            NumQuads++;
                        }
                    }
                }
            }
        }
    } while (!NodeStack.IsEmpty());
    return NumQuads;
}

// FUNCTION: BIONICLE 0x59de80
float KdTerrain::SqrDistanceFromPoint(VuVec &P, VuVec &ClosestPoint, float Tolerance) {
    int QuadList[500];
    float MinSqrDist = FLT_MAX;
    VuVec Rad(Tolerance, Tolerance, Tolerance);

    VuVec Min = SubFwd(P, Rad);
    VuVec Max = Rad.AddFwd(P);
    int NumQuads = GetQuadsInAABB(Min, Max, 500, QuadList);
    for (int i = 0; i < NumQuads; i++) {
        KdQuad *q = &Quads[QuadList[i]];
        unsigned short bi = q->Indeces[1];
        unsigned short ci = q->Indeces[2];
        unsigned short di = q->Indeces[3];
        DynoTri Tri;
        VuVec Closest;
        Tri.Init(Verts[ci], Verts[bi], Verts[q->Indeces[0]]);
        float SqrDist = Tri.SqrDistance(P, Closest);
        if (SqrDist < MinSqrDist) {
            MinSqrDist = SqrDist;
            ClosestPoint = Closest;
        }
        if (ci != di) {
            DynoTri Tri2;
            Tri2.Init(Verts[ci], Verts[di], Verts[bi]);
            SqrDist = Tri2.SqrDistance(P, Closest);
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
    KdStack<short> NearStack;
    KdStack<short> FarStack;
    KdStack<float> NearMinStack;
    KdStack<float> FarMinStack;

    Result.FaceIndex = -1;
    Result.Tofi = R.Length;
    NearStack.Push(0);
    NearMinStack.Push(0.0f);
    do {
        int NodeIndex;
        float t;
        if (NearStack.IsEmpty()) {
            NodeIndex = FarStack.Pop();
            t = FarMinStack.Pop();
        } else {
            NodeIndex = NearStack.Pop();
            t = NearMinStack.Pop();
        }
        KdNode *n = &Nodes[NodeIndex];
        float *Nrm = &R.Normal.x;
        if (!(t > Result.Tofi)) {
            unsigned char axis = n->Norm_Index;
            if (axis != 3) {
                float p = t * Nrm[axis] + AXIS(R.Origin, axis);
                if (p < n->Back_Plane) {
                    NearStack.Push(n->Back_Index);
                    NearMinStack.Push(t);
                    float dt = n->Back_Plane - p;
                    if (Nrm[n->Norm_Index] != 0.0f) {
                        dt = dt / Nrm[n->Norm_Index];
                    }
                    if (dt >= 0.0f && dt < Result.Tofi) {
                        FarStack.Push(NodeIndex + 1);
                        FarMinStack.Push(dt);
                    }
                } else if (p > n->Front_Plane) {
                    NearStack.Push(NodeIndex + 1);
                    NearMinStack.Push(t);
                    float dt;
                    dt = n->Front_Plane - p;
                    if (Nrm[n->Norm_Index] != 0.0f) {
                        dt /= Nrm[n->Norm_Index];
                    }
                    if (dt >= 0.0f && dt < Result.Tofi) {
                        FarStack.Push(n->Back_Index);
                        FarMinStack.Push(dt);
                    }
                } else {
                    NearStack.Push(n->Back_Index);
                    NearStack.Push(NodeIndex + 1);
                    NearMinStack.Push(t);
                    NearMinStack.Push(t);
                }
            } else {
                float d;
                KdBucket *b = &Buckets[n->Back_Index];
                d = RayCastAABB(b->Min, b->Max, R.Origin, R.Normal);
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
                            if (d >= 0.0f && d < Result.Tofi) {
                                VuVec *V0 = &Verts[q->Indeces[0]];
                                VuVec *V1 = &Verts[q->Indeces[1]];
                                VuVec *V3 = &Verts[q->Indeces[3]];
                                VuVec *V2 = &Verts[q->Indeces[2]];
                                VuVec Normal;
                                d = RayCastTri(*V2, *V1, *V0, R.Origin, R.Normal, Normal);
                                if (d >= 0.0f && d <= Result.Tofi) {
                                    Result.Tofi = d;
                                    Result.HitNormal = Normal;
                                    Result.FaceIndex = b->TriIndex() + i;
                                }
                                if (q->Indeces[2] != q->Indeces[3]) {
                                    d = RayCastTri(*V0, *V3, *V2, R.Origin, R.Normal, Normal);
                                    if (d >= 0.0f && d <= Result.Tofi) {
                                        Result.Tofi = d;
                                        Result.HitNormal = Normal;
                                        Result.FaceIndex = b->TriIndex() + i;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    } while (!NearStack.IsEmpty() || !FarStack.IsEmpty());
    if (Result.FaceIndex != -1) {
        Result.HitPoint = R.Origin + R.Normal * Result.Tofi;
        Result.TerrainType = Quads[Result.FaceIndex].Material;
        Result.FilterType = Quads[Result.FaceIndex].TerrainExtra;
        return true;
    }
    return false;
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
    MinTofi = -ray.Radius;
    Result.Tofi = ray.Length;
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
            float r = ray.Radius;
            float rr = -(r * r);
            Result.EmbeddedDist = 0.0f;
            Result.Embedded = true;
            Result.Tofi = rr + MinSqrDist;
            Result.HitNormal = ray.Origin - Result.HitPoint;
        } else {
            Result.EmbeddedDist = 0.0f;
            Result.Embedded = false;
            VuVec NewPos = ray.Origin + ray.Normal * Result.Tofi;
            TriList[TriIndex].SqrDistance(NewPos, Result.HitPoint);
            Result.HitNormal = NewPos - Result.HitPoint;
            VuVec *N = &Result.HitNormal;
            NuVecNorm((NUVEC *)N, (NUVEC *)N);
            N->w = 1.0f;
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
        VuVec *N = &Result.HitNormal;
        NuVecNorm((NUVEC *)N, (NUVEC *)N);
        N->w = 1.0f;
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
    bool PenDepth = (Flags & RAY_PENDEPTH) != 0;
    EllipseRay.Origin.y = EllipseRay.Origin.y * InvScale;
    EllipseRay.Normal.y = EllipseRay.Normal.y * InvScale;
    for (int i = 0; i < NumTris; i++) {
        memcpy(&Tri, &TriList[i], sizeof(DynoTri));
        Tri.Verts[0].y = Tri.Verts[0].y * InvScale;
        Tri.Verts[1].y = Tri.Verts[1].y * InvScale;
        Tri.Verts[2].y = Tri.Verts[2].y * InvScale;
        Tri.CalculateNormal();
        bool Hit = Tri.SphereCast(EllipseRay, TempResult, Flags);
        if (PenDepth) {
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
        Result.HitPoint.y = ray.YScale * Result.HitPoint.y;
        Result.HitNormal.y = Result.HitNormal.y / ray.YScale;
        VuVec *N = &Result.HitNormal;
        NuVecNorm((NUVEC *)N, (NUVEC *)N);
        N->w = 1.0f;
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

    Rad.x = R.Radius;
    Rad.y = R.Radius;
    Rad.z = R.Radius;
    VuVec Velocity = ScaleFwd(R.Length, R.Normal);
    VuVec min = SubFwd(R.Origin, Rad);
    VuVec max = R.Origin.AddFwd(Rad);
    if (R.Normal.x > 0.0f) {
        max.x = max.x + Velocity.x;
    } else {
        min.x = min.x + Velocity.x;
    }
    if (R.Normal.y > 0.0f) {
        max.y = max.y + Velocity.y;
    } else {
        min.y = min.y + Velocity.y;
    }
    if (R.Normal.z > 0.0f) {
        max.z = max.z + Velocity.z;
    } else {
        min.z = min.z + Velocity.z;
    }
    int NumTris = GetTrisInAABB(min, max, 500, TriList);
    return SphereCast(R, Result, NumTris, TriList, Flags);
}

// FUNCTION: BIONICLE 0x59db40
bool KdTerrain::EllipseCast(DynoRay &R, RayResult &Result, RayFlags Flags) {
    VuVec Rad;

    Rad.x = R.Radius;
    Rad.y = R.YScale * R.Radius;
    Rad.z = R.Radius;
    VuVec Velocity = ScaleFwd(R.Length, R.Normal);
    VuVec min = SubFwd(R.Origin, Rad);
    VuVec max = R.Origin.AddFwd(Rad);
    if (R.Normal.x > 0.0f) {
        max.x = Velocity.x + max.x;
    } else {
        min.x = min.x + Velocity.x;
    }
    if (R.Normal.y > 0.0f) {
        max.y = Velocity.y + max.y;
    } else {
        min.y = min.y + Velocity.y;
    }
    if (R.Normal.z > 0.0f) {
        max.z = Velocity.z + max.z;
    } else {
        min.z = min.z + Velocity.z;
    }
    // GLOBAL: BIONICLE 0x3533760
    static DynoTri TriList[500];
    int NumTris = GetTrisInAABB(min, max, 500, TriList);
    return EllipseCast(R, Result, NumTris, TriList, Flags);
}

// FUNCTION: BIONICLE 0x59dce0
bool KdTerrain::BionicleCast(DynoRay &R, RayResult &Result, RayFlags Flags) {
    VuVec Rad;

    Rad.x = R.Radius;
    Rad.y = R.YScale * R.Radius;
    Rad.z = R.Radius;
    VuVec Velocity = ScaleFwd(R.Length, R.Normal);
    VuVec min = SubFwd(R.Origin, Rad);
    VuVec max = R.Origin.AddFwd(Rad);
    if (R.Normal.x > 0.0f) {
        max.x = Velocity.x + max.x;
    } else {
        min.x = min.x + Velocity.x;
    }
    if (R.Normal.y > 0.0f) {
        max.y = Velocity.y + max.y;
    } else {
        min.y = min.y + Velocity.y;
    }
    if (R.Normal.z > 0.0f) {
        max.z = Velocity.z + max.z;
    } else {
        min.z = min.z + Velocity.z;
    }
    // GLOBAL: BIONICLE 0x353b470
    static DynoTri TriList[500];
    int NumTris = GetTrisInAABB(min, max, 500, TriList);
    return BionicleCast(R, Result, NumTris, TriList, Flags);
}

// FUNCTION: BIONICLE 0x59c500
void RenderMyTri(VuVec &A, VuVec &B, VuVec &C, int Colour) {
    VuVec FaceNorm;
    VuVec Edge0 = SubFwd(B, A);
    VuVec Edge1;
    Edge1 = SubFwd(C, A);
    VuVec Mid = A + B + C;
    Mid = Mid * (1.0f / 3.0f);
    FaceNorm = Mid;
    NuVecCross((NUVEC *)&FaceNorm, (NUVEC *)&Edge0, (NUVEC *)&Edge1);
    NuVecNorm((NUVEC *)&FaceNorm, (NUVEC *)&FaceNorm);
    FaceNorm.w = 1.0f;
    VuVec Tip = FaceNorm.AddFwd(Mid);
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
