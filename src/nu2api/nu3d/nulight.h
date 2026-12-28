#ifndef NULIGHT_H
#define NULIGHT_H

/* PS2: nu3d/ps2/nulight.c. On PC the slot between nuspline.o and nutexanm.o holds the
 * water helpers, fog, the add materials, the light slots and the arc lasers. */

#include "numtl.h"

/* The kinds of light (PS2: nulighttype_e). */
typedef enum nulighttype_e {
    NULIGHT_DIRECTIONAL = 0,
    NULIGHT_POINT = 1,
    NULIGHT_SPOT = 2,
    NULIGHT_AMBIENT = 3
} NULIGHTTYPE;

/* A light (the PS2 prototype's NULIGHT, 0x88 bytes; no pointers). */
typedef struct nulight_s {
    NULIGHTTYPE type;
    int flags;
    NUCOLOUR3 ambient;
    NUCOLOUR3 diffuse;
    NUCOLOUR3 specular;
    float range;
    float falloff;
    float attenuation[3];
    NUMTX mtx;
    float inner;
    float outer;
} NULIGHT;

/* A PC light slot (0x9c bytes): the PS2's PLIGHT (its light, index and assigned flag,
 * 0x90 bytes), one word more, then the PC's list links (indices into the slots; names
 * ours). Only NuLightInit touches the slots in the PC exe (it clears and links them):
 * nothing reads the light, so the extra word's place and meaning are a guess. */
typedef struct nulightslot_s {
    NULIGHT l;
    int ix;
    int assigned;
    int unknown_90;
    int next;
    int last;
} NULIGHTSLOT;

typedef char check_NULIGHTSLOT_size[sizeof(NULIGHTSLOT) == 0x9c && sizeof(NULIGHT) == 0x88 ? 1 : -1];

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
