#include "gcutscn.h"
#include "nuobject.h"
#include "nuwind.h"

/* Game functions the gamelib code uses, not decompiled yet. */

/* Game code (inline on PS2): a / b, or 0 when either is 0. */
// STUB: BIONICLE 0x4b44b0
float SlowButSafeDiv(float Numerator, float Denominator) {
    return 0.0f;
}

/* gamelib/pc/debris_pc.c (gamelib/ps2/debris_ps.c on PS2) */
// STUB: BIONICLE 0x533720
void GenericDebinfoDmaTypeUpdate(debinftype *debinfo) {
}

/* gamelib/NewTerrain.c */
// STUB: BIONICLE 0x521b30
void TerrainSetCur(void *CurrentScene) {
}

// STUB: BIONICLE 0x521b40
void *TerrainGetCur(void) {
    return NULL;
}

// STUB: BIONICLE 0x521d70
float NewShadow(NUVEC *ppos, float size, float ytol, int extramask) {
    return 0.0f;
}

/* The terrain normal under the last NewShadow. */
// GLOBAL: BIONICLE 0x6c89fc
NUVEC ShadNorm;

/* gamelib/ps2/nubridge.c on PS2; on PC it follows glutils. The index of instance in the
 * scene's instance table, or -1. */
// STUB: BIONICLE 0x565930
int NuBridgeLookupInstanceIndex(NUINSTANCE *instance, NUGSCN *scene) {
    return -1;
}
