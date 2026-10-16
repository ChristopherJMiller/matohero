#include "gcutscn.h"
#include "nuobject.h"
#include "nuwind.h"

/* Game functions the gamelib code uses, not decompiled yet. */

/* Game code (inline on PS2): a / b, or 0 when either is 0. */
// STUB: BIONICLE 0x4b44b0
float SlowButSafeDiv(float Numerator, float Denominator) {
    return 0.0f;
}

// STUB: BIONICLE 0x4e7cc0
int LookupDebrisEffectPageOnly(char *name, char pageid) {
    return -1;
}

// STUB: BIONICLE 0x4ea0a0
void DebFreeInstantly(int *key) {
}

/* gamelib/debris.c */
// GLOBAL: BIONICLE 0x6c6fc0
debinftype **debtab;

// GLOBAL: BIONICLE 0x6c6fc8
debkeydatatype *debkeydata;

// GLOBAL: BIONICLE 0x608c78
float timeincrement;

// GLOBAL: BIONICLE 0x6c6f8c
float globaltime;

// STUB: BIONICLE 0x4e4e70
int DebAlloc(void) {
    return -1;
}

// STUB: BIONICLE 0x4e7ca0
int LookupDebrisEffectPage(char *name, char pageid) {
    return -1;
}

// STUB: BIONICLE 0x4e9250
void DebReAlloc2(debkeydatatype *debkey) {
}

// STUB: BIONICLE 0x4e9b20
void DebReAlloc(debkeydatatype *debkey, int newdebcount) {
}

/* gamelib/pc/debris_pc.c (gamelib/ps2/debris_ps.c on PS2) */
// STUB: BIONICLE 0x533720
void GenericDebinfoDmaTypeUpdate(debinftype *debinfo) {
}

// STUB: BIONICLE 0x4ebce0
void AddFiniteShotDebrisEffect(int *key, int type, NUVEC *pos, int repeats) {
}

// STUB: BIONICLE 0x4ea3f0
void AddDebrisEffect(int *keyptr, int type, float x, float y, float z) {
}

// STUB: BIONICLE 0x4ea7d0
void DebrisPopulateInstance(int key, float time) {
}

// STUB: BIONICLE 0x4e6800
void AddVariableShotDebrisEffectTimed3(int type, NUVEC *pos, NUVEC *mom, int partspersec, float timeincrement, NUMTX *emitrotmtx, NUMTX *rotmtx) {
}

// STUB: BIONICLE 0x4e5660
void DebrisOrientationMtx(int key, NUMTX *rotmtx) {
}

// STUB: BIONICLE 0x4e55d0
void DebrisPosOrientationMtx(int key, NUMTX *posrotmtx) {
}

// STUB: BIONICLE 0x4e56c0
void DebrisEmitterOrientationMtx(int key, NUMTX *emitrotmtx) {
}

// STUB: BIONICLE 0x4e5570
void DebrisEmitterPos(int key, float x, float y, float z) {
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
