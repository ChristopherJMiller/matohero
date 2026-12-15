#include "nushader.h"

extern "C" {
#include "nuapi.h"
#include "nucamera.h"
#include "numath.h"
#include "numtl.h"
#include "nurand.h"
#include "nutrig.h"
#include "nuvec.h"
#include "numtx.h"
}

/* The water shader's table of 32 random displacements (names after opensagadev/saga-pc's
 * nushaderobjectbase.cpp, written from our own assembly; PS2: nuwater.c). */

void NuShaderObjectSetElementfv(PCSHADEROBJECT *obj, int index, int offset, const void *data);

/* How far the wave phase advances a frame (set by NuWaterSpeed), the size of the
 * displacements, the phase, and the frame and material the table was built for. */
// GLOBAL: BIONICLE 0x61a944
float water_theta_step = 0.26666668f;

// GLOBAL: BIONICLE 0x61a948
float water_amplitude = 4.0f;

// GLOBAL: BIONICLE 0x61a94c
float water_theta = 0.7f;

// GLOBAL: BIONICLE 0x61a950
int water_table_frame = -1;

/* Initialised, so both stay in this object's .bss in source order (not commons): the table, then
 * the material, then BuildWaterTable's static guard, as in the original, whose loops over the
 * table end at the material's address. */
// GLOBAL: BIONICLE 0x3532c20
NUVEC4 water_table[32] = {0};

// GLOBAL: BIONICLE 0x3532e20
NUMTL *water_table_mtl = NULL;

/* Sine and cosine of an angle in radians through NuTrigTable (65536 units a turn). */
#define WATER_SIN(x) NuTrigTable[((int)((x) * 10430.378f) >> 1) & 0x7fff]
#define WATER_COS(x) NuTrigTable[((0x4000 - (int)((x) * -10430.378f)) >> 1) & 0x7fff]

/* theta_step = speed * 0.1. */
// FUNCTION: BIONICLE 0x58baf0
extern "C" void NuWaterSpeed(float speed) {
    water_theta_step = speed * 0.1f;
}

struct WaterGuard {
    WaterGuard() {
    }
};

/* Rebuilds the table of displacements for a material, at most once a frame, and hands its
 * entries to the shader's parameter 0x1f. */
// FUNCTION: BIONICLE 0x58bb10
void BuildWaterTable(PCSHADEROBJECT *obj, NUMTL *mtl) {
    NUVEC pos;
    NUVEC scale;
    NUMTX m;
    float size;
    unsigned int seed;
    int i;

    scale.x = 0.5f;
    scale.y = 0.5f;
    scale.z = 0.5f;
    static WaterGuard guard;
    if (water_table_frame != nuapi.frame_count) {
        water_theta = water_theta_step * mtl->power + water_theta;
    }
    if (water_table_mtl != mtl || water_table_frame != nuapi.frame_count) {
        NuMtxInvR(&m, &global_camera.mtx);
        NuMtxScale(&m, &scale);
        size = mtl->unknown_6c * 0.1f;
        m._23 = 0.0f;
        m._13 = 0.0f;
        m._03 = 0.0f;
        seed = 0x11;
        NuRandFloatSeeded(&seed);
        for (i = 0; i < 32; i++) {
            pos.x = water_amplitude * WATER_SIN((NuRandFloatSeeded(&seed) * 0.4f + 0.8f) * water_theta + NuRandFloatSeeded(&seed) * 6.283f) * size;
            pos.y = water_amplitude * WATER_COS((NuRandFloatSeeded(&seed) * 0.8f + 0.6f) * water_theta + NuRandFloatSeeded(&seed) * 5.717f) * size;
            pos.z = size * WATER_SIN((NuRandFloatSeeded(&seed) * 0.4f + 0.7f) * water_theta + NuRandFloatSeeded(&seed) * 6.283f);
            water_table[i].w = pos.x / water_amplitude;
            NuVecMtxTransformH((NUVEC *)&water_table[i], &pos, &m);
        }
    }
    for (i = 0; i < 32; i++) {
        NuShaderObjectSetElementfv(obj, 0x1f, i, &water_table[i]);
    }
    water_table_mtl = mtl;
    water_table_frame = nuapi.frame_count;
}
