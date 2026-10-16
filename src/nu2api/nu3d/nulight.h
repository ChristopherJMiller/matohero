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

/* Not decompiled yet (nu3d_stubs.c). */
void NuWaterSpeed(float speed);

#endif
