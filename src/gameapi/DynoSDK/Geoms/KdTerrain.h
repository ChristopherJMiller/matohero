#ifndef DYNO_KDTERRAIN_H
#define DYNO_KDTERRAIN_H

#include "Geoms/Geom.h"

/* gameapi/DynoSDK/Geoms/KdTerrain.cpp: the kd-tree terrain collision geometry. The PS2's
 * layouts, except the PC's Bucket (a VuVec-sized min and max, with the triangle count
 * and first index in their w words). The node, quad and bucket names are ours. */

/* A kd-tree node. A Norm_Index of 3 marks a leaf: Back_Index is its bucket. Otherwise the
 * node splits axis Norm_Index; the front child follows the node. */
struct KdNode {
    float Front_Plane;
    float Back_Plane;
    unsigned short Back_Index;
    unsigned char Norm_Index;
    unsigned char PackedFlags;
};

/* A terrain quad (two triangles; a triangle quad repeats its third index). MinMaxFlags
 * holds, in 2-bit fields, which corner has each axis's minimum then maximum. */
struct KdQuad {
    unsigned char EdgeFlags;
    unsigned char Material;
    unsigned short TerrainExtra;
    unsigned short Indeces[4];
    unsigned short MinMaxFlags;
};

struct KdBucket {
    VuVec Min; /* w: the triangle count */
    VuVec Max; /* w: the first quad */

    unsigned int NumTris() {
        return *(unsigned int *)&Min.w;
    }
    unsigned int TriIndex() {
        return *(unsigned int *)&Max.w;
    }
};

struct KdTerrainDescriptor {
    int Version;
    int NumVerts;
    int NumNodes;
    int NumQuads;
    int NumBuckets;
    VuVec *Verts;
    KdQuad *Quads;
    KdNode *Nodes;
    KdBucket *Buckets;
};

// VTABLE: BIONICLE 0x5f0d68
struct KdTerrain : Geom, DynoMem<KdTerrain> {
    int Version;
    int NumVerts;
    int NumNodes;
    int NumQuads;
    int NumBuckets;
    KdQuad *Quads;
    KdNode *Nodes;
    KdBucket *Buckets;
    VuVec *Verts;
    void *QuadFlags;
    VuVec Min;
    VuVec Max;
    unsigned short FilterMask;

    KdTerrain(KdTerrainDescriptor *Desc);
    virtual ~KdTerrain();
    virtual void UpdateMinMax();
    virtual void GetMinMax(VuVec &min, VuVec &max);
    virtual void Render();
    virtual bool RayCast(DynoRay &R, RayResult &Result, RayFlags Flags);
    virtual bool SphereCast(DynoRay &R, RayResult &Result, RayFlags Flags);
    virtual bool EllipseCast(DynoRay &R, RayResult &Result, RayFlags Flags);
    virtual bool BionicleCast(DynoRay &R, RayResult &Result, RayFlags Flags);

    void CalcualteMinMax();
    unsigned short GetFilterMask();
    void SetFilterMask(unsigned short mask);
    float SqrDistanceFromPoint(VuVec &P, VuVec &ClosestPoint, float Tolerance);
    int GetTrisNearVerticalLine(VuVec &Point, DynoTri *TriList, int MaxTris);
    int GetTrisInAABB(VuVec &Min, VuVec &Max, int MaxTris, DynoTri *TriList);
    int GetQuadsInAABB(VuVec &Min, VuVec &Max, int MaxQuads, int *QuadList);
    bool SphereCast(DynoRay &ray, RayResult &Result, int NumTris, DynoTri *TriList, RayFlags Flags);
    bool EllipseCast(DynoRay &ray, RayResult &Result, int NumTris, DynoTri *TriList, RayFlags Flags);
    bool BionicleCast(DynoRay &ray, RayResult &Result, int NumTris, DynoTri *TriList, RayFlags Flags);
};
DYNO_SIZE32(KdTerrain, 0x80);

#endif
