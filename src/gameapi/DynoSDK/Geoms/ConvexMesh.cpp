extern "C" {
#include "nuvec.h"
#include "nuvu0.h"
}
#include "Geoms/ConvexMesh.h"
#include "Engine/Collider.h"
#include "Toolkit/DynoDraw.h"

/* A convex mesh shape (PS2: gameapi/DynoSDK/Geoms/ConvexMesh.cpp). */

/* UpdateMinMax is CapsuleGeom's (0x5aa2f0, folded: the same code), and the scalar deleting
 * destructor is CapsuleGeom's too (0x5aa780: same size class)... except the exe has its own
 * at 0x5acaa0, which is this one. */
// SYNTHETIC: BIONICLE 0x5acaa0
// ConvexMesh::`scalar deleting destructor'

static __inline float AbsF(float f) {
    float r;

    *(int *)&r = *(int *)&f & 0x7fffffff;
    return r;
}

// FUNCTION: BIONICLE 0x5acf70
ConvexMesh::ConvexMesh(dynoConvexMesh &Mesh) {
    Type = CONVEXMESH;
    Extents.w = 1.0f;
    Extents.x = 0.0f;
    Extents.y = 0.0f;
    Extents.z = 0.0f;
    int np = Mesh.NumPolys;
    int ni = Mesh.NumIndecies;
    unsigned short *ix = Mesh.Indecies;
    dynoPolygon *po = Mesh.Polys;
    VuVec *v = Mesh.Verts;
    unsigned short nv = Mesh.NumVerts;
    NumTris = np;
    NumPolys = np;
    NumVerts = nv;
    Verts = v;
    NumIndecies = ni;
    Indeces = ix;
    Polys = po;
    CalculateExtents();
    ComputeNormals();
    Initialise();
    ((Geom *)this)->UpdateMinMax();
}

// FUNCTION: BIONICLE 0x5acec0
ConvexMesh::ConvexMesh(ConvexMesh &Other) {
    Type = CONVEXMESH;
    Extents.w = 1.0f;
    Extents.x = 0.0f;
    Extents.y = 0.0f;
    Extents.z = 0.0f;
    int np = Other.NumPolys;
    int ni = Other.NumIndecies;
    unsigned short *ix = Other.Indeces;
    dynoPolygon *po = Other.Polys;
    VuVec *v = Other.Verts;
    unsigned short nv = Other.NumVerts;
    NumTris = np;
    NumPolys = np;
    NumVerts = nv;
    Verts = v;
    NumIndecies = ni;
    Indeces = ix;
    Polys = po;
    CalculateExtents();
    ComputeNormals();
    Initialise();
    ((Geom *)this)->UpdateMinMax();
}

// FUNCTION: BIONICLE 0x5ad020
Geom *ConvexMesh::Clone() {
    return new ConvexMesh(*this);
}

// FUNCTION: BIONICLE 0x5abc40
void ConvexMesh::GetPosition(VuVec &Pos) {
    Pos = Position();
}

// FUNCTION: BIONICLE 0x5abc70
void ConvexMesh::CalculateExtents() {
    int i;
    int j;

    Extents.x = 0.0f;
    Extents.y = 0.0f;
    Extents.z = 0.0f;
    Extents.w = 1.0f;
    for (i = 0; i < NumVerts; i++) {
        for (j = 0; j < 3; j++) {
            float f = AbsF(((float *)&Verts[i])[j]);
            if (f > ((float *)&Extents)[j]) {
                ((float *)&Extents)[j] = f;
            }
        }
    }
    Radius = -3.4028235e38f;
    for (int i = 0; i < NumVerts; i++) {
        float m = Verts[i].Magnitude();
        if (Radius < m) {
            Radius = m;
        }
    }
}

/* Folded with CapsuleGeom::UpdateMinMax (0x5aa2f0, defined in CapsuleGeom.cpp). */
void ConvexMesh::UpdateMinMax() {
    if (Proxy) {
        VuVec Min;
        VuVec Max;
        GetMinMax(Min, Max);
        Proxy->SetMinMax(Min, Max);
    }
}

// FUNCTION: BIONICLE 0x5abd80
void ConvexMesh::GetMinMax(VuVec &min, VuVec &max) {
    VuMtx *T = Transform;
    VuMtx FabsTransform;
    VuVec Rad;
    FabsTransform.m[0][0] = AbsF(T->m[0][0]);
    FabsTransform.m[0][1] = AbsF(T->m[0][1]);
    FabsTransform.m[0][2] = AbsF(T->m[0][2]);
    FabsTransform.m[1][0] = AbsF(T->m[1][0]);
    FabsTransform.m[1][1] = AbsF(T->m[1][1]);
    FabsTransform.m[1][2] = AbsF(T->m[1][2]);
    FabsTransform.m[2][0] = AbsF(T->m[2][0]);
    FabsTransform.m[2][1] = AbsF(T->m[2][1]);
    FabsTransform.m[2][2] = AbsF(T->m[2][2]);
    Rad.x = FabsTransform.m[0][0] * Extents.x + FabsTransform.m[1][0] * Extents.y + FabsTransform.m[2][0] * Extents.z;
    Rad.y = FabsTransform.m[0][1] * Extents.x + FabsTransform.m[1][1] * Extents.y + FabsTransform.m[2][1] * Extents.z;
    Rad.z = FabsTransform.m[0][2] * Extents.x + FabsTransform.m[1][2] * Extents.y + FabsTransform.m[2][2] * Extents.z;
    min = Position() - Rad;
    max = Rad + Position();
}

/* The PS2 checks each polygon's vertices against its plane here (a Validate with no
 * effect in release); the exe still runs the loops, whose results nothing reads. */
// FUNCTION: BIONICLE 0x5abf40
void ConvexMesh::Initialise() {
    for (int p = 0; p < NumPolys; p++) {
        float max = -3.4028235e38f;
        float min = 3.4028235e38f;
        for (int i = 0; i < Polys[p].NumPoints; i++) {
            VuVec &V = Verts[Indeces[Polys[p].IndeciesIndex + i]];
            float d = Normals[p].x * V.x + V.y * Normals[p].y + V.z * Normals[p].z;
            if (max <= d) {
                max = d;
            }
            if (d <= min) {
                min = d;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x5ac440
void ConvexMesh::ComputeNormals() {
    Normals = (VuVec *)Memory::Alloc16(NumPolys * sizeof(VuVec));
    for (int p = 0; p < NumPolys; p++) {
        VuVec E0;
        VuVec E1;
        VuVec &a = Verts[Indeces[Polys[p].IndeciesIndex]];
        VuVec &b = Verts[Indeces[Polys[p].IndeciesIndex + 1]];
        E0.x = b.x - a.x;
        E0.y = b.y - a.y;
        E0.z = b.z - a.z;
        VuVec e0 = E0;
        dynoPolygon *poly = &Polys[p];
        VuVec &c = Verts[Indeces[poly->IndeciesIndex]];
        VuVec &d = Verts[Indeces[poly->IndeciesIndex + 2]];
        E1.x = d.x - c.x;
        E1.y = d.y - c.y;
        E1.z = d.z - c.z;
        VuVec e1 = E1;
        VuVec *n = &Normals[p];
        NuVecCross((NUVEC *)n, (NUVEC *)&e1, (NUVEC *)&e0);
        n = &Normals[p];
        NuVecNorm((NUVEC *)n, (NUVEC *)n);
        n->w = 1.0f;
    }
}

// FUNCTION: BIONICLE 0x5ac1a0
void ConvexMesh::Render() {
    for (int p = 0; p < NumPolys; p++) {
        int n = Polys[p].NumPoints;
        int first = Polys[p].IndeciesIndex;
        VuVec Mid;
        Mid.x = 0.0f;
        Mid.y = 0.0f;
        Mid.z = 0.0f;
        for (int i = 0; i < n; i++) {
            VuVec A;
            VuVec B;
            NuVecMtxTransform((NUVEC *)&A, (NUVEC *)&Verts[Indeces[first + i]], (NUMTX *)Transform);
            NuVecMtxTransform((NUVEC *)&B, (NUVEC *)&Verts[Indeces[first + (i + 1) % n]], (NUMTX *)Transform);
            VuMtx *T = Transform;
            VuVec N;
            N.x = Normals[p].x * T->m[0][0] + T->m[1][0] * Normals[p].y + T->m[2][0] * Normals[p].z;
            N.y = Normals[p].x * T->m[0][1] + T->m[1][1] * Normals[p].y + T->m[2][1] * Normals[p].z;
            N.z = Normals[p].x * T->m[0][2] + T->m[1][2] * Normals[p].y + T->m[2][2] * Normals[p].z;
            A = A + N * GetRadius();
            B = B + N * GetRadius();
            RenderLine(A, B, -1);
            Mid += A;
        }
    }
}

/* The matrix transform of a vertex, inline in the original (ours: the out-of-line copy at
 * 0x4057b0 is in creature.cpp). */
static __forceinline VuVec InlineMtxTransform(VuVec &v, VuMtx &m) {
    VuVec r;

    r.z = m.m[0][2] * v.x + m.m[1][2] * v.y + m.m[2][2] * v.z + m.m[3][2];
    r.x = m.m[0][0] * v.x + m.m[1][0] * v.y + m.m[2][0] * v.z + m.m[3][0];
    r.y = m.m[0][1] * v.x + m.m[1][1] * v.y + m.m[2][1] * v.z + m.m[3][1];
    return r;
}

// FUNCTION: BIONICLE 0x5ac5a0
VuVec ConvexMesh::SupportPoint(VuVec &v) {
    VuVec Norm;
    int Maxi;
    float MaxV;
    int i;
    float fDot;

    NuVecInvMtxRotate((NUVEC *)&Norm, (NUVEC *)&v, (NUMTX *)Transform);
    Maxi = -1;
    MaxV = -3.4028235e38f;
    for (i = 0; i < NumVerts; i++) {
        fDot = Norm.z * Verts[i].z + Norm.x * Verts[i].x + Norm.y * Verts[i].y;
        if (fDot > MaxV) {
            Maxi = i;
            MaxV = fDot;
        }
    }
    return InlineMtxTransform(Verts[Maxi], *Transform);
}

// FUNCTION: BIONICLE 0x5ac7a0
void ConvexMesh::SupportFeature(VuVec &Normal, GjkFeature &Feature) {
    VuVec L;
    NuVecInvMtxRotate((NUVEC *)&L, (NUVEC *)&Normal, (NUMTX *)Transform);
    int Best = -1;
    float MaxV = -3.4028235e38f;
    for (int i = 0; i < NumTris; i++) {
        float d = L.y * Normals[i].y + L.z * Normals[i].z + L.x * Normals[i].x;
        if (d > MaxV) {
            Best = i;
            MaxV = d;
        }
    }
    Feature.Radius = GetRadius();
    Feature.NumPoints = 0;
    VuMtx *T = Transform;
    VuVec &Nb = Normals[Best];
    Feature.Normal.x = T->m[0][0] * Nb.x + T->m[1][0] * Nb.y + T->m[2][0] * Nb.z;
    Feature.Normal.y = T->m[0][1] * Nb.x + T->m[1][1] * Nb.y + T->m[2][1] * Nb.z;
    Feature.Normal.z = T->m[0][2] * Nb.x + T->m[1][2] * Nb.y + T->m[2][2] * Nb.z;
    Feature.ReverseWinding = false;
    dynoPolygon *P = &Polys[Best];
    for (int j = 0; j < P->NumPoints; j++) {
        VuVec &V = Verts[Indeces[P->IndeciesIndex + j]];
        T = Transform;
        VuVec &Out = Feature.Points[Feature.NumPoints];
        Out.x = T->m[0][0] * V.x + T->m[1][0] * V.y + T->m[2][0] * V.z;
        Out.y = T->m[0][1] * V.x + T->m[1][1] * V.y + T->m[2][1] * V.z;
        Out.z = T->m[0][2] * V.x + T->m[1][2] * V.y + T->m[2][2] * V.z;
        Feature.Points[Feature.NumPoints].x = Transform->m[3][0] + Feature.Points[Feature.NumPoints].x;
        Feature.Points[Feature.NumPoints].y = Transform->m[3][1] + Feature.Points[Feature.NumPoints].y;
        Feature.Points[Feature.NumPoints].z = Transform->m[3][2] + Feature.Points[Feature.NumPoints].z;
        Feature.NumPoints++;
    }
    if (Feature.NumPoints < 2) {
        Feature.NumPoints = 1;
        Feature.Points[0] = Feature.Cp;
    }
}

static __forceinline VuVec ScaleFwd(float s, const VuVec &v) {
    VuVec r;
    r.x = s * v.x;
    r.y = s * v.y;
    r.z = s * v.z;
    return r;
}

static __forceinline VuVec SubFwd(const VuVec &a, const VuVec &b) {
    VuVec r;
    r.x = a.x - b.x;
    r.y = a.y - b.y;
    r.z = a.z - b.z;
    return r;
}

// FUNCTION: BIONICLE 0x5acad0
bool ConvexMesh::EllipseCast(DynoRay &R, RayResult &Result, RayFlags Flags) {
    float MinTofi = -R.Radius;
    float InvScale = 1.0f / R.YScale;
    Result.Tofi = R.Length;
    DynoRay EllipseRay = R;
    int TriIndex = -1;
    EllipseRay.Origin.y = EllipseRay.Origin.y * InvScale;
    EllipseRay.Normal.y = EllipseRay.Normal.y * InvScale;
    for (int i = 0, t = 0; t < NumTris; t++, i += 3) {
        DynoTri Tri;
        RayResult TempResult;
        NuVecMtxTransform((NUVEC *)&Tri.Verts[0], (NUVEC *)&Verts[Indeces[i + 2]], (NUMTX *)Transform);
        NuVecMtxTransform((NUVEC *)&Tri.Verts[1], (NUVEC *)&Verts[Indeces[i + 1]], (NUMTX *)Transform);
        NuVecMtxTransform((NUVEC *)&Tri.Verts[2], (NUVEC *)&Verts[Indeces[i]], (NUMTX *)Transform);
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
        if (Hit && TempResult.Tofi > MinTofi && TempResult.Tofi < Result.Tofi) {
            Result.Tofi = TempResult.Tofi;
            TriIndex = i;
        }
    }
    if (TriIndex != -1) {
        DynoTri Tri;
        NuVecMtxTransform((NUVEC *)&Tri.Verts[0], (NUVEC *)&Verts[Indeces[TriIndex]], (NUMTX *)Transform);
        NuVecMtxTransform((NUVEC *)&Tri.Verts[1], (NUVEC *)&Verts[Indeces[TriIndex + 1]], (NUMTX *)Transform);
        NuVecMtxTransform((NUVEC *)&Tri.Verts[2], (NUVEC *)&Verts[Indeces[TriIndex + 2]], (NUMTX *)Transform);
        Tri.Verts[0].y = Tri.Verts[0].y * InvScale;
        Tri.Verts[1].y = Tri.Verts[1].y * InvScale;
        Tri.Verts[2].y = Tri.Verts[2].y * InvScale;
        VuVec Along = ScaleFwd(Result.Tofi, R.Normal);
        VuVec NewPos = Along.AddFwd(EllipseRay.Origin);
        Tri.SqrDistance(NewPos, Result.HitPoint);
        Result.HitNormal = SubFwd(NewPos, Result.HitPoint);
        Result.HitPoint.y = Result.HitPoint.y * R.YScale;
        Result.HitNormal.y = Result.HitNormal.y / R.YScale;
        NuVecNorm((NUVEC *)&Result.HitNormal, (NUVEC *)&Result.HitNormal);
        Result.HitNormal.w = 1.0f;
        Result.TerrainType = 0;
        Result.FilterType = 0;
    }
    return TriIndex != -1;
}
