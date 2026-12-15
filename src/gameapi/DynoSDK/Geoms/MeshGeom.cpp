extern "C" {
#include "nuvec.h"
#include "nuvu0.h"
}
#include "Geoms/MeshGeom.h"
#include "Engine/Collider.h"
#include "Toolkit/DynoDraw.h"
#include "Toolkit/GeometryFuncs.h"

/* A triangle mesh shape (PS2: gameapi/DynoSDK/Geoms/MeshGeom.cpp). */

/* UpdateMinMax and the scalar deleting destructor are CapsuleGeom's (0x5aa2f0, 0x5aa780;
 * folded); BionicleCast is EllipseCast's code (0x5b0d20). */

static __inline float AbsF(float f) {
    float r;

    *(int *)&r = *(int *)&f & 0x7fffffff;
    return r;
}

// FUNCTION: BIONICLE 0x5b1110
MeshGeom::MeshGeom(int numVerts, VuVec *verts, int numTris, unsigned short *indeces) {
    Type = MESH;
    Extents.x = 0.0f;
    Extents.y = 0.0f;
    Extents.z = 0.0f;
    Extents.w = 1.0f;
    NumVerts = numVerts;
    Verts = verts;
    NumTris = numTris;
    Indeces = indeces;
    CalculateExtents();
}

// FUNCTION: BIONICLE 0x5b0260
void MeshGeom::CalculateExtents() {
    Extents.x = 0.0f;
    Extents.y = 0.0f;
    Extents.z = 0.0f;
    Extents.w = 1.0f;
    for (int i = 0; i < NumVerts; i++) {
        for (int j = 0; j < 3; j++) {
            ((float *)&Extents)[j] = ((float *)&Extents)[j] > AbsF(((float *)&Verts[i])[j]) ? ((float *)&Extents)[j] : AbsF(((float *)&Verts[i])[j]);
        }
    }
}

// FUNCTION: BIONICLE 0x5b01f0
void MeshGeom::GetWorldTri(int Index, VuVec &A, VuVec &B, VuVec &C) {
    int i3 = Index * 3;
    NuVecMtxTransform((NUVEC *)&A, (NUVEC *)&Verts[Indeces[i3]], (NUMTX *)Transform);
    NuVecMtxTransform((NUVEC *)&B, (NUVEC *)&Verts[Indeces[i3 + 1]], (NUMTX *)Transform);
    NuVecMtxTransform((NUVEC *)&C, (NUVEC *)&Verts[Indeces[i3 + 2]], (NUMTX *)Transform);
}

/* Folded with CapsuleGeom::UpdateMinMax (0x5aa2f0, defined in CapsuleGeom.cpp). */
void MeshGeom::UpdateMinMax() {
    if (Proxy) {
        VuVec Min;
        VuVec Max;
        GetMinMax(Min, Max);
        Proxy->SetMinMax(Min, Max);
    }
}

extern "C" {
void (*DbgFileLine(const char *file, int line))(const char *, ...);
void (*DbgFileLine2(const char *file, int line))(const char *, ...);
}

// FUNCTION: BIONICLE 0x5b0360
void MeshGeom::GetMinMax(VuVec &min, VuVec &max) {
    VuMtx *T;
    VuMtx FabsTransform;
    T = Transform;
    FabsTransform.m[0][0] = AbsF(T->m[0][0]);
    FabsTransform.m[0][1] = AbsF(T->m[0][1]);
    FabsTransform.m[0][2] = AbsF(T->m[0][2]);
    FabsTransform.m[1][0] = AbsF(T->m[1][0]);
    FabsTransform.m[1][1] = AbsF(T->m[1][1]);
    FabsTransform.m[1][2] = AbsF(T->m[1][2]);
    FabsTransform.m[2][0] = AbsF(T->m[2][0]);
    FabsTransform.m[2][1] = AbsF(T->m[2][1]);
    FabsTransform.m[2][2] = AbsF(T->m[2][2]);
    VuVec Rad;
    Rad.x = (FabsTransform.m[0][0] * Extents.x + FabsTransform.m[1][0] * Extents.y) + FabsTransform.m[2][0] * Extents.z;
    Rad.y = (FabsTransform.m[0][1] * Extents.x + FabsTransform.m[2][1] * Extents.z) + FabsTransform.m[1][1] * Extents.y;
    Rad.z = (FabsTransform.m[0][2] * Extents.x + FabsTransform.m[2][2] * Extents.z) + FabsTransform.m[1][2] * Extents.y;
    min = SubFwd(*(VuVec *)&T->m[3][0], Rad);
    max = Rad.AddFwd(*(VuVec *)&T->m[3][0]);
    for (int i = 0; i < 3; i++) {
        if ((&min.x)[i] > (&max.x)[i]) {
            DbgFileLine(".\\Geoms\\MeshGeom.cpp", 0x68)("Extents(%f,%f,%f)", Extents.x, Extents.y, Extents.z);
            DbgFileLine(".\\Geoms\\MeshGeom.cpp", 0x69)("Rad(%f,%f,%f)", Rad.x, Rad.y, Rad.z);
            DbgFileLine2(".\\Geoms\\MeshGeom.cpp", 0x6a)("Jobs Fucked Gov Min(%f,%f,%f) Max(%f,%f,%f)", min.x, min.y, min.z, max.x, max.y, max.z);
        }
    }
}

// FUNCTION: BIONICLE 0x5b0610
void MeshGeom::Render() {
    for (int t = 0; t < NumTris * 3; t += 3) {
        VuVec C;
        VuVec A;
        VuVec B;
        VuVec Norm;
        NuVecMtxTransform((NUVEC *)&A, (NUVEC *)&Verts[Indeces[t]], (NUMTX *)Transform);
        NuVecMtxTransform((NUVEC *)&B, (NUVEC *)&Verts[Indeces[t + 1]], (NUMTX *)Transform);
        NuVecMtxTransform((NUVEC *)&C, (NUVEC *)&Verts[Indeces[t + 2]], (NUMTX *)Transform);
        VuVec Edge0 = SubFwd(B, A);
        VuVec Edge1 = SubFwd(C, A);
        NuVecCross((NUVEC *)&Norm, (NUVEC *)&Edge1, (NUVEC *)&Edge0);
        NuVecNorm((NUVEC *)&Norm, (NUVEC *)&Norm);
        Norm.w = 1.0f;
        VuVec AB = A.AddFwd(B);
        VuVec Sum = AB.AddFwd(C);
        VuVec Mid = ScaleBack(Sum, 1.0f / 3.0f);
        VuVec Tip;
        Tip.z = Mid.z + Norm.z;
        Tip.y = Mid.y + Norm.y;
        Tip.x = Mid.x + Norm.x;
        RenderTri(A, B, C, -1);
        RenderLine(Mid, Tip, 0xffff0000);
    }
}

// FUNCTION: BIONICLE 0x5b0960
bool MeshGeom::RayCast(DynoRay &R, RayResult &Result, RayFlags Flags) {
    VuVec Origin;
    Result.Tofi = R.Length;
    VuMtx *T = Transform;
    VuVec RayNorm;
    Origin = SubFwd(R.Origin, *(VuVec *)&T->m[3][0]);
    VuVec Local = Origin;
    NuVecInvMtxRotate((NUVEC *)&RayNorm, (NUVEC *)&R.Normal, (NUMTX *)T);
    NuVecInvMtxRotate((NUVEC *)&Origin, (NUVEC *)&Origin, (NUMTX *)Transform);
    for (int t = 0; t < NumTris; t++) {
        float d = RayCastTri(Verts[Indeces[t * 3 + 2]], Verts[Indeces[t * 3 + 1]], Verts[Indeces[t * 3]], Origin,
                             RayNorm, Local);
        if (d >= 0.0f && d <= Result.Tofi) {
            Result.Tofi = d;
            Result.HitNormal = Local;
        }
    }
    if (!(Result.Tofi >= R.Length)) {
        float x = Result.HitNormal.x;
        VuMtx *M = Transform;
        float y = Result.HitNormal.y;
        float z = Result.HitNormal.z;
        Result.HitNormal.x = M->m[0][0] * x + M->m[1][0] * y + M->m[2][0] * z;
        Result.HitNormal.z = M->m[0][2] * x + M->m[1][2] * y + M->m[2][2] * z;
        Result.HitNormal.y = M->m[0][1] * x + M->m[1][1] * y + M->m[2][1] * z;
        return true;
    }
    return false;
}

// FUNCTION: BIONICLE 0x5b0b20
bool MeshGeom::SphereCast(DynoRay &R, RayResult &Result, RayFlags Flags) {
    float MinTofi = -R.Radius;
    int TriIndex = -1;
    Result.Tofi = R.Length;
    for (int i = 0; i < NumTris; i++) {
        DynoTri Tri;
        VuVec E1;
        RayResult TempResult;
        VuVec E2;
        NuVecMtxTransform((NUVEC *)&Tri.Verts[0], (NUVEC *)&Verts[Indeces[i + 2]], (NUMTX *)Transform);
        NuVecMtxTransform((NUVEC *)&Tri.Verts[1], (NUVEC *)&Verts[Indeces[i + 1]], (NUMTX *)Transform);
        NuVecMtxTransform((NUVEC *)&Tri.Verts[2], (NUVEC *)&Verts[Indeces[i]], (NUMTX *)Transform);
        E1.x = Tri.Verts[1].x - Tri.Verts[0].x;
        E1.y = Tri.Verts[1].y - Tri.Verts[0].y;
        E1.z = Tri.Verts[1].z - Tri.Verts[0].z;
        E2.x = Tri.Verts[2].x - Tri.Verts[0].x;
        E2.y = Tri.Verts[2].y - Tri.Verts[0].y;
        E2.z = Tri.Verts[2].z - Tri.Verts[0].z;
        NuVecCross((NUVEC *)&Tri.Normal, (NUVEC *)&E1, (NUVEC *)&E2);
        NuVecNorm((NUVEC *)&Tri.Normal, (NUVEC *)&Tri.Normal);
        Tri.Normal.w = 1.0f;
        bool Hit = Tri.SphereCast(R, TempResult, Flags);
        if (Hit && TempResult.Tofi > MinTofi && TempResult.Tofi <= Result.Tofi) {
            Result.Tofi = TempResult.Tofi;
            Result.HitPoint = TempResult.HitPoint;
            TriIndex = i;
            Result.HitNormal = TempResult.HitNormal;
        }
    }
    return TriIndex != -1;
}

// FUNCTION: BIONICLE 0x5b0d20
bool MeshGeom::EllipseCast(DynoRay &R, RayResult &Result, RayFlags Flags) {
    float MinTofi;
    MinTofi = -R.Radius;
    float InvScale = 1.0f / R.YScale;
    Result.Tofi = R.Length;
    int TriIndex = -1;
    DynoRay EllipseRay = R;
    EllipseRay.Origin.y = EllipseRay.Origin.y * InvScale;
    EllipseRay.Normal.y = EllipseRay.Normal.y * InvScale;
    for (int t = 0, i = 0; t < NumTris; t++, i += 3) {
        DynoTri Tri;
        RayResult TempResult;
        NuVecMtxTransform((NUVEC *)&Tri.Verts[0], (NUVEC *)&Verts[Indeces[i + 2]], (NUMTX *)Transform);
        NuVecMtxTransform((NUVEC *)&Tri.Verts[1], (NUVEC *)&Verts[Indeces[i + 1]], (NUMTX *)Transform);
        NuVecMtxTransform((NUVEC *)&Tri.Verts[2], (NUVEC *)&Verts[Indeces[i]], (NUMTX *)Transform);
        Tri.Verts[0].y = InvScale * Tri.Verts[0].y;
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
        DynoTri Tri;
        NuVecMtxTransform((NUVEC *)&Tri.Verts[0], (NUVEC *)&Verts[Indeces[TriIndex]], (NUMTX *)Transform);
        NuVecMtxTransform((NUVEC *)&Tri.Verts[1], (NUVEC *)&Verts[Indeces[TriIndex + 1]], (NUMTX *)Transform);
        NuVecMtxTransform((NUVEC *)&Tri.Verts[2], (NUVEC *)&Verts[Indeces[TriIndex + 2]], (NUMTX *)Transform);
        Tri.Verts[0].y = Tri.Verts[0].y * InvScale;
        Tri.Verts[1].y = Tri.Verts[1].y * InvScale;
        Tri.Verts[2].y = Tri.Verts[2].y * InvScale;
        VuVec NewPos = EllipseRay.Origin.AddFwd(ScaleFwd(Result.Tofi, R.Normal));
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

/* EllipseCast's code (0x5b0d20): the PS2 has two copies, the linker folded them. */
bool MeshGeom::BionicleCast(DynoRay &R, RayResult &Result, RayFlags Flags) {
    return EllipseCast(R, Result, Flags);
}
