#ifndef NULIGHT_H
#define NULIGHT_H

/* PS2: nu3d/ps2/nulight.c. On PC the slot between nuspline.o and nutexanm.o holds the
 * water helpers, fog, the add materials, the light slots and the arc lasers. */

#include "numtl.h"

/* A PC light slot (0x9c bytes; only the list links are placed, names ours). The PS2's
 * PLIGHT is 0x90 bytes and has no links. */
typedef struct nulightslot_s {
    unsigned char unknown_00[0x94];
    int next;
    int last;
} NULIGHTSLOT;

/* A laser beam to draw this frame (PS2 layout). */
typedef struct {
    NUVEC start;
    NUVEC end;
    float sizew;
    float sizel; /* segment length */
    float sizewab; /* wobble */
    float endw; /* width scale at the far end */
    float enddist; /* the distance over which the width scales */
    unsigned char type;
    unsigned char fade;
    unsigned char p2;
    unsigned char p3;
    unsigned int col;
    int seed;
} NuLgtLaserDataType;

/* An arcing laser: a beam bent sideways by lasdir (PS2 layout). */
typedef struct {
    NUVEC start;
    NUVEC target;
    NUVEC lasdir;
    float sizew;
    float sizel;
    float sizewob;
    float arcsize;
    unsigned char type;
    unsigned char p1;
    unsigned char p2;
    unsigned char p3;
    unsigned int col;
    int mtlidx;
    int seed;
} NuLgtArcLaserDataType;

/* A laser material and its UV rectangle (PS2 layout). */
typedef struct {
    NUMTL *Mtl;
    float U0;
    float V0;
    float U1;
    float V1;
} NULGTARCMTL;

extern int NuLgtSeed;
extern NuLgtLaserDataType NuLgtLaserData[64];
extern int NuLgtLaserCnt;
extern int NuLgtLaserOldCnt;
extern NULGTARCMTL NuLgtArcMtl[4];
extern NuLgtArcLaserDataType NuLgtArcLaserData[16];
extern int NuLgtArcLaserFrame;
extern NUMTL *NuLightAddMat;
extern NUMTL *NuLightAddMat2;
extern int NuLgtArcLaserCnt;
extern int NuLgtArcLaserOldCnt;

void NuWaterReset(void);
void NuWaterReleaseForReset(void);
void NuWaterTimeScale(float scale);
void NuLightFogG(float fognear, float fogfar, unsigned int colour, int blur, int haze, int unknown, float density);
void NuLightMatInit(void);
void NuLightInit(void);
void NuLgtArcLaserDraw(int paused);
void NuLgtLaserDraw(int paused);

/* Not decompiled yet (nu3d_stubs.c). */
void NuWaterSpeed(float speed);
void *NuScratchAlloc32(int size);
void NuScratchRelease(void);
int NuRndrBeginSceneEx(int id, int layer, int mode);
void NuRndrEndSceneEx(int id);

#endif
