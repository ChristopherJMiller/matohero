#ifndef DYNOTERRAIN_H
#define DYNOTERRAIN_H

/* The parts of TT's Dyno physics SDK (gameapi/DynoSDK on the PS2) that NewTerrain.cpp
 * uses; PS2 names and layouts, C++ only. This header's name is ours. */

#include "VuVec.h"
#include "Toolkit/Memory.h"

enum RayFlags {
    RAY_DEFAULT = 0,
    RAY_NORMAL = 1,
    RAY_HITPOINT = 2,
    RAY_NOBACKFACE = 4,
    RAY_NOEMBED = 8,
    RAY_PENDEPTH = 16,
    RAY_NORMAL_AND_NOEMBED = 9
};

struct DynoRay {
    VuVec Origin;
    VuVec Normal;
    float Length;
    float MinTime;
    float MaxTime;
    float Radius;
    float YScale;

    DynoRay() {
    }
    DynoRay(VuVec &origin, VuVec &vel);
};

struct RayResult {
    float Tofi;
    VuVec HitPoint;
    VuVec HitNormal;
    int FaceIndex;
    short TerrainType;
    short FilterType;
    float EmbeddedDist;
    float MinDist;
    VuVec EPoint;
    bool Errored;
    bool Embedded;

    RayResult &operator=(const RayResult &r);
};

/* A terrain triangle: its normal and three corners. The corners' w words hold the
 * terrain type and filter. */
struct DynoTri {
    VuVec Normal;
    VuVec Verts[3];

    short GetTerrainType() {
        return *(short *)&Verts[0].w;
    }
    short GetTerrainFilter() {
        return *(short *)&Verts[1].w;
    }
    void CalculateNormal();
    // FUNCTION: BIONICLE 0x59c8a0
    void Init(VuVec &A, VuVec &B, VuVec &C) {
        Verts[0] = A;
        Verts[1] = B;
        Verts[2] = C;
        CalculateNormal();
    }
    void Init(VuVec &A, VuVec &B, VuVec &C, short Type, short Filter);
    float SqrDistance(VuVec &P, VuVec &ClosestPoint);
    bool RayCast(DynoRay &ray, RayResult &result, RayFlags flags);
    bool SphereCast(DynoRay &Ray, RayResult &Result, RayFlags Flags);
};

struct KdTerrain;

#endif
