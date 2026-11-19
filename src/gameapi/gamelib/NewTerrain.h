#ifndef NEWTERRAIN_H
#define NEWTERRAIN_H

#include "nutypes.h"
#include "numath.h"

/* The game's terrain and shadow casting over the scene's kd-tree terrain
 * (gameapi/gamelib/NewTerrain.cpp on the PS2; types are the PS2's). */

/* What a shadow cast finds under a point: the floor, the roof, and the same for the
 * triangles with a terrain filter ("extra"). */
typedef struct shadinfo_s {
    float y;
    NUVEC norm;
    int info;
    float roof_y;
    NUVEC roof_norm;
    int roof_info;
    float extra_y;
    NUVEC extra_norm;
    int extra_info;
    float extra_roof_y;
    NUVEC extra_roof_norm;
    int extra_roof_info;
} SHADINFO;

#ifdef __cplusplus
extern "C" {
#endif

/* The normals under the last NewShadowEx. */
extern NUVEC ShadNorm;
extern NUVEC ShadRoofNorm;
extern NUVEC EShadNorm;
extern NUVEC EShadRoofNorm;

void TerrainSetCur(void *CurrentScene);
void *TerrainGetCur(void);
float NewRayCastGetTOFI(void);
int NewRayCastGetImpactTerrainType(void);
float NewRayCastGetEmbedDist(void);
void FullReflect(NUVEC *N, NUVEC *L, NUVEC *R);
float NewShadowEx(NUVEC *ppos, float size, float ytol, float eytol, int extra_mask);
float NewShadow(NUVEC *ppos, float size, float ytol, int extramask);

#ifdef __cplusplus
}

struct RayResult;
struct KdTerrain;

RayResult *NewTerrainGetRayCastResult(void);
void NuShadow(KdTerrain *t, NUVEC *ppos, float ytol, float eytol, int extra_mask, SHADINFO &rv);
#endif

#endif
