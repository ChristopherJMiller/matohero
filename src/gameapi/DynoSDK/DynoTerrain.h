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
    bool RayCast(DynoRay &ray, RayResult &result, RayFlags flags);
};

/* The kd-tree terrain collision geometry (only its methods the game's terrain layer
 * calls). */
struct KdTerrain : DynoMem<KdTerrain> {
    char Layout[0x80]; /* the Geom and the terrain's tables: gameapi/DynoSDK/Geoms/KdTerrain.cpp */

    KdTerrain(void *Descriptor);
    unsigned short GetFilterMask();
    void SetFilterMask(unsigned short mask);
    int GetTrisNearVerticalLine(VuVec &origin, DynoTri *tri_list, int max_tris);
};

#endif
