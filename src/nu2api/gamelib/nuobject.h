#ifndef NUOBJECT_H
#define NUOBJECT_H

#include "folded.h"
#include "nugscn.h"

/* Fading scenery objects (gamelib/ps2/nuobject.c on PS2): groups of terrain platforms
 * that fade with distance. Types are the PS2's. */

typedef struct {
    short plat;
} FadeInfo;

typedef struct {
    short allocated;
    short collide;
    NUGOBJ *ginstance;
    void *curter;
    short terinst;
    short pad;
    NUMTX *mtx;
    FadeInfo *data;
    NUVEC center;
    char onscreen;
    char inrange;
    short objcount;
    float radius;
    float fadenear;
    float fadefar;
    float fadefarrad2;
    float fadedist;
} NuFadeObjGType;

extern int NuFadeObjDataIndex;
extern int NuFadeObjWave;
extern int NuFadeObjDir;
extern int NuFadeObjDir2;

typedef void nufadeobjsetlights_fn(NUVEC *pos);

void NuFadeObjInit(void);
NUVEC NuFadeObjGetAngleTerrainValues(NUVEC *pos);
NuFadeObjGType *NuFadeObjCreateMtx(NUHSPECIAL *special, NUMTX *mtxin, short count, float nearfade, float farfade, int collide);
void NuFadeObjUpdateArray(NUVEC **pos);
void NuFadeObjUpdate(NUVEC *pos);
void NuFadeObjDraw(void);
void NuFadeObjSetup(VARIPTR *buffer, VARIPTR buffer_end, int mats, int groups);
NuFadeObjGType *NuFadeObjAllocateGrp(void);

/* Game functions (gamelib/NewTerrain.c), not decompiled yet; DeletePlatinst is in
 * folded.h. */
void TerrainSetCur(void *CurrentScene);
void *TerrainGetCur(void);
float NewShadow(NUVEC *ppos, float size, float ytol, int extramask);
extern NUVEC ShadNorm;

int NuBridgeLookupInstanceIndex(NUINSTANCE *instance, NUGSCN *scene);

#endif
