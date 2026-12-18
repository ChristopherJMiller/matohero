#include "nurain.h"
#include "debris.h"
#include "nucamera.h"
#include "nufloat.h"
#include "nurand.h"
#include "nutimebar.h"
#include "nutrig.h"

/* The PC version of gamelib/ps2/nurain.c: the PS2's emitter without its renderer. */

/* An absolute value through a separate result, as the PS2's (abs.s) has one; this
 * file's differs from NuFabs. */
static __inline float NuRainFabs(float f) {
    float result;

    *(int *)&result = *(int *)&f & 0x7fffffff;
    return result;
}

/* The rain's debris effect, or -1. */
// GLOBAL: BIONICLE 0x617180
int NuRainKey = -1;

// GLOBAL: BIONICLE 0x617184
int testrain = 1;

/* The camera last frame (123456 until the first). */
// GLOBAL: BIONICLE 0x617188
NUMTX NuRainOld = {
    123456.0f, 123456.0f, 123456.0f, 123456.0f,
    123456.0f, 123456.0f, 123456.0f, 123456.0f,
    123456.0f, 123456.0f, 123456.0f, 123456.0f,
    123456.0f, 123456.0f, 123456.0f, 123456.0f,
};

/* The PS2 renderer's drop texture coordinates, unused on PC. */
// GLOBAL: BIONICLE 0x6171c8
float NuRainUTL = 0.7265625f;

// GLOBAL: BIONICLE 0x6171cc
float NuRainVTL = 0.171875f;

// GLOBAL: BIONICLE 0x6171d0
float NuRainUBR = 0.75f;

// GLOBAL: BIONICLE 0x6171d4
float NuRainVBR = 0.20703125f;

// GLOBAL: BIONICLE 0x6171d8
float NuRain2UTL = 0.75f;

// GLOBAL: BIONICLE 0x6171dc
float NuRain2VTL = 0.171875f;

// GLOBAL: BIONICLE 0x6171e0
float NuRain2UBR = 0.7734375f;

// GLOBAL: BIONICLE 0x6171e4
float NuRain2VBR = 0.0087890625f;

/* PC only and unused: four more floats after the PS2's (name ours). */
// GLOBAL: BIONICLE 0x6171e8
float nurain_unknown_6171e8[4] = {0.25f, 0.75f, 0.375f, 1.0f};

/* How hard it rains, 0 to 1 (NuRainSetFall). */
// GLOBAL: BIONICLE 0x34b72f0
float NuRainFall = 0.0f;

/* The camera's pitch and heading (NuAtan2D units) and the pitch steepened. */
// GLOBAL: BIONICLE 0x3607a8c
int NuCamAngx;

// GLOBAL: BIONICLE 0x3607a84
int NuCamAngy;

// GLOBAL: BIONICLE 0x3607a88
int NuCamAngxEx;

// GLOBAL: BIONICLE 0x3607a80
int NuRainTwist;

// GLOBAL: BIONICLE 0x3607a94
int NuRainWob;

// GLOBAL: BIONICLE 0x3607a90
int NuRainInactive;

/* Starts the rain effect when NuRainFall becomes non-zero and lets it die out when it
 * returns to 0. Each frame its particles are carried along when the camera jumps, and
 * (unpaused) up to 16 new drops start ahead of the camera, spread across the view. */
// FUNCTION: BIONICLE 0x564c50
void NuRainProcess(int paused) {
    uv1deb *deb;
    float scale;
    int cone;
    int lp;
    int emit;
    float dist;
    float yoff;
    NUVEC move;

    // STRING: BIONICLE 0x5e07e4
    _NuTimeBarSlotBegin(0, 3, "cre");
    if (NuRainOld._00 == 123456.0f) {
        NuRainOld = global_camera.mtx;
    }
    if (testrain) {
        if (NuRainKey == -1) {
            if (NuRainFall != 0.0f) {
                NuRainInactive = 0;
                NuRainKey = DebAlloc();
                if (NuRainKey == -1) {
                    goto end;
                }
                // STRING: BIONICLE 0x5e07d4
                debkeydata[NuRainKey].type = LookupDebrisEffectPage("DAVE_RAIN", 0);
                debkeydata[NuRainKey].renderflag = 0;
                if (debkeydata[NuRainKey].type != -1) {
                    DebReAlloc(&debkeydata[NuRainKey], 0x280);
                    debkeydata[NuRainKey].pointer = 0;
                    GenericDebinfoDmaTypeUpdate(debtab[debkeydata[NuRainKey].type]);
                }
            }
            if (NuRainKey == -1) {
                goto end;
            }
        }
        if (NuRainFall == 0.0f) {
            DebReAlloc(&debkeydata[NuRainKey], 0);
            if (debkeydata[NuRainKey].count == 0) {
                NuRainKey = -1;
            }
        }
        if (NuRainKey != -1 && NuRainFall != 0.0f) {
            if (debkeydata[NuRainKey].reqcount < debkeydata[NuRainKey].count) {
                DebReAlloc2(&debkeydata[NuRainKey]);
            }
            if (NuRainFabs(global_camera.mtx._30 - NuRainOld._30) > 1.0f || NuRainFabs(global_camera.mtx._31 - NuRainOld._31) > 1.0f ||
                NuRainFabs(global_camera.mtx._32 - NuRainOld._32) > 1.0f) {
                move.x = global_camera.mtx._20 * 3.5f + global_camera.mtx._30 - NuRainOld._30 - NuRainOld._20 * 3.5f;
                move.y = global_camera.mtx._21 * 3.5f + global_camera.mtx._31 - NuRainOld._31 - NuRainOld._21 * 3.5f;
                move.z = global_camera.mtx._22 * 3.5f + global_camera.mtx._32 - NuRainOld._32 - NuRainOld._22 * 3.5f;
                for (lp = 0; lp < debkeydata[NuRainKey].count * 32; lp++) {
                    deb = &debkeydata[NuRainKey].chunk[lp / 32].normal->debris[lp % 32];
                    deb->x += move.x;
                    deb->y += move.y;
                    deb->z += move.z;
                }
                NuRainOld._30 = global_camera.mtx._30;
                NuRainOld._31 = global_camera.mtx._31;
                NuRainOld._32 = global_camera.mtx._32;
            }
            if (debkeydata[NuRainKey].count > 0 && !paused) {
                if (NuRainFall < 0.25f) {
                    emit = (int)(NuRainFall * 64.0f);
                    if (emit == 0) {
                        emit = 1;
                    }
                } else {
                    emit = 16;
                }
                NuRainWob += 0x2db;
                NuRainTwist += 0x377;
                NuCamAngx = 0x4000 - NuAtan2D(global_camera.mtx._11, global_camera.mtx._21);
                NuCamAngy = NuAtan2D(-global_camera.mtx._20, -global_camera.mtx._22) - 0x8000;
                NuCamAngxEx = NuCamAngx * 15 / 8;
                if (NuCamAngxEx > 0x4000) {
                    NuCamAngxEx = 0x4000;
                }
                if (NuCamAngxEx < -0x4000) {
                    NuCamAngxEx = -0x4000;
                }
                for (lp = 0; lp < emit; lp++) {
                    if (debkeydata[NuRainKey].pointer >= debkeydata[NuRainKey].count * 32) {
                        debkeydata[NuRainKey].pointer = 0;
                    }
                    deb = &debkeydata[NuRainKey].chunk[debkeydata[NuRainKey].pointer / 32].normal->debris[debkeydata[NuRainKey].pointer % 32];
                    deb->time = globaltime + timeincrement;
                    deb->etime = 106.666664f;
                    scale = (1.0f - NU_COS_LUT(NuCamAngxEx)) * 3.0f + 1.0f;
                    cone = (int)(NuWindRand() * scale * 0.125f - scale * 4096.0f);
                    dist = NuWindRand() / scale * 3.0517578e-05f;
                    dist = (NU_COS_LUT(NuCamAngxEx) * 0.25f + 0.75f) * ((dist + 8.0f) * dist);
                    yoff = dist * 0.25f + 1.0f + NU_SIN_LUT(NuCamAngxEx);
                    deb->mx = (NU_COS_LUT(NuCamAngx) * 3.0f + NuWindRand() * 7.6295109e-06f) - 0.25f;
                    deb->my = -15.0f;
                    deb->mz = NU_COS_LUT(NuCamAngx) * 3.0f + NuWindRand() * 7.6295109e-06f - 0.25f;
                    deb->x = global_camera.mtx._30 + NU_SIN_LUT(NuCamAngy + cone) * dist -
                             2.0f * NU_SIN_LUT(NuCamAngy) * (NU_COS_LUT(NuCamAngxEx) * 0.75f + 0.25f) +
                             deb->mx * (1.0f / deb->my) * yoff;
                    deb->y = global_camera.mtx._31 + yoff;
                    deb->z = global_camera.mtx._32 + NU_COS_LUT(NuCamAngy + cone) * dist -
                             2.0f * NU_COS_LUT(NuCamAngy) * (NU_COS_LUT(NuCamAngxEx) * 0.75f + 0.25f) +
                             deb->mz * (1.0f / deb->my) * yoff;
                    deb->mx += (global_camera.mtx._30 - NuRainOld._30) * 60.0f;
                    deb->my += (global_camera.mtx._31 - NuRainOld._31) * 60.0f;
                    deb->mz += (global_camera.mtx._32 - NuRainOld._32) * 60.0f;
                    debkeydata[NuRainKey].pointer++;
                }
            }
        }
    }
end:
    NuRainOld = global_camera.mtx;
    _NuTimeBarSlotEnd(0, 3);
}

/* Sets NuRainFall, clamped to 0..1. */
// FUNCTION: BIONICLE 0x565470
void NuRainSetFall(float fall) {
    if (fall < 0.0f) {
        NuRainFall = 0.0f;
    } else if (fall > 1.0f) {
        NuRainFall = 1.0f;
    } else {
        NuRainFall = fall;
    }
}
