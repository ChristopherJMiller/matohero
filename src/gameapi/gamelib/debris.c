#include "debris.h"
#include "nufloat.h"
#include "numtx.h"
#include "nurand.h"
#include <stdlib.h>
#include "nuvec.h"
#include "nuportal.h"
#include "nucamera.h"
#include "gcutscn.h"
#include "audio.h"
#include "numtl.h"
#include "nuvu0.h"
#include "nutrig.h"
#include "nustring.h"
#include "nuapi.h"
#include "nutex.h"
#include "nutimebar.h"
#include "nurndr.h"
#include "folded.h"
#include "edbits.h"
#include "edptl.h"
#include "glutils.h"

#include <string.h>

/* Matrix rotations as static copies (register arguments: matrix in eax, angle in ecx):
 * the original's debris code has its own copies of NuMtxRotateX/Y/Z. The Z copy is folded
 * with vfx_sys.c's (0x4cc720). */
// FUNCTION: BIONICLE 0x4e35d0
static void DebrisMtxRotateX(NUMTX *m, NUANG a) {
    float cosx = NU_COS_LUT(a);
    float sinx = NU_SIN_LUT(a);
    float m01 = m->_01;
    float m11 = m->_11;
    float m21 = m->_21;
    float m31 = m->_31;

    m->_01 = m01 * cosx - m->_02 * sinx;
    m->_02 = m01 * sinx + m->_02 * cosx;
    m->_11 = m11 * cosx - m->_12 * sinx;
    m->_12 = m11 * sinx + m->_12 * cosx;
    m->_21 = m21 * cosx - m->_22 * sinx;
    m->_22 = m21 * sinx + m->_22 * cosx;
    m->_31 = m31 * cosx - m->_32 * sinx;
    m->_32 = m31 * sinx + m->_32 * cosx;
}

// FUNCTION: BIONICLE 0x4e36c0
static void DebrisMtxRotateY(NUMTX *m, NUANG a) {
    float cosx = NU_COS_LUT(a);
    float sinx = NU_SIN_LUT(a);
    float m00 = m->_00;
    float m10 = m->_10;
    float m20 = m->_20;
    float m30 = m->_30;

    m->_00 = m00 * cosx + m->_02 * sinx;
    m->_02 = m->_02 * cosx - m00 * sinx;
    m->_10 = m10 * cosx + m->_12 * sinx;
    m->_12 = m->_12 * cosx - m10 * sinx;
    m->_20 = m20 * cosx + m->_22 * sinx;
    m->_22 = m->_22 * cosx - m20 * sinx;
    m->_30 = m30 * cosx + m->_32 * sinx;
    m->_32 = m->_32 * cosx - m30 * sinx;
}

static void DebrisMtxRotateZ(NUMTX *m, NUANG a) {
    float cosx = NU_COS_LUT(a);
    float sinx = NU_SIN_LUT(a);
    float m00 = m->_00;
    float m10 = m->_10;
    float m20 = m->_20;
    float m30 = m->_30;

    m->_00 = m00 * cosx - m->_01 * sinx;
    m->_01 = m00 * sinx + m->_01 * cosx;
    m->_10 = m10 * cosx - m->_11 * sinx;
    m->_11 = m10 * sinx + m->_11 * cosx;
    m->_20 = m20 * cosx - m->_21 * sinx;
    m->_21 = (m20 * sinx) + m->_21 * cosx;
    m->_30 = m30 * cosx - m->_31 * sinx;
    m->_31 = (m30 * sinx) + (m->_31 * cosx);
}

/* The real roots of a*t^2 + b*t + c (both set; equal for a double or a linear root); 0 if there are none. */
// FUNCTION: BIONICLE 0x4e37b0
int SolveQuadratic(float a, float b, float c, float *t1, float *t2) {
    float disc;
    float bb;

    if (a == 0.0f) {
        if (b != 0.0f) {
            *t2 = -(c / b);
            *t1 = -(c / b);
            return 1;
        }
        return 0;
    }
    disc = a * c * 4.0f;
    bb = b * b;
    if (disc > bb) {
        return 0;
    }
    if (disc == bb) {
        a = -(b / (a + a));
        *t2 = a;
        *t1 = a;
        return 1;
    }
    bb = bb - disc;
    bb = NuFsqrt(bb);
    a = a + a;
    *t1 = (-b - bb) / a;
    *t2 = (bb - b) / a;
    return 1;
}

/* The game's particle ("debris") effects: effect types, running effects (keys) and the
 * chunks of particles they emit (gameapi/gamelib/debris.c on the PS2). */

// GLOBAL: BIONICLE 0x608c70
static int render_debris_enabled = 1;

// GLOBAL: BIONICLE 0x608c74
int update_debris_enabled = 1;

// GLOBAL: BIONICLE 0x608c78
float timeincrement = 1.0f / 60.0f;

// GLOBAL: BIONICLE 0x608c7c
int debrischunks = 256;

// GLOBAL: BIONICLE 0x608c80
int debrischunksglass = 32;

// GLOBAL: BIONICLE 0x608c8c
static unsigned int debrisseed = 0x5c0999;

// GLOBAL: BIONICLE 0x608c94
float debris_thinning_level = 1.0f;

// GLOBAL: BIONICLE 0x608c98
int debris_detail_level = 4;

// GLOBAL: BIONICLE 0x6c6f8c
float globaltime;

// GLOBAL: BIONICLE 0x6c6f90
float panelglobaltime;

// GLOBAL: BIONICLE 0x6c6f94
float renderglobaltime;

// GLOBAL: BIONICLE 0x6c6f98
float renderpanelglobaltime;

// GLOBAL: BIONICLE 0x6c6f9c
int globalframes;

// GLOBAL: BIONICLE 0x6c6f80
static float debrisv1;

// GLOBAL: BIONICLE 0x6c6f84
static float debrisu1;

// GLOBAL: BIONICLE 0x6c6fa4
NUVEC *CutoffCameraVec;

// GLOBAL: BIONICLE 0x6c6fa8
short *freedebkeys;

// GLOBAL: BIONICLE 0x6c6fb8
int maxdebkeys;

// GLOBAL: BIONICLE 0x6c6fb4
PartHeader **DmaDebTypes;

// GLOBAL: BIONICLE 0x6c6fbc
int EDPP_MAX_TYPES;

// GLOBAL: BIONICLE 0x6c6fc0
debinftype **debtab;

// GLOBAL: BIONICLE 0x6c6fc8
debkeydatatype *debkeydata;

// GLOBAL: BIONICLE 0x6c6fcc
debkeydatatype *debris_keystack;

// GLOBAL: BIONICLE 0x6c6fd4
int debris_render_group;

// GLOBAL: BIONICLE 0x6c6fd8
int forced_debris_thinning;

// GLOBAL: BIONICLE 0x6c6f88
static int DebrisCutSceneMode;

// GLOBAL: BIONICLE 0x608c90
static int DebrisSuspendDrawObjectSwitch = -1;

// GLOBAL: BIONICLE 0x6c6fd0
static int debris_rt;

// GLOBAL: BIONICLE 0x6c6fe4
static int debris_draw_toggle;

// GLOBAL: BIONICLE 0x6c6fec
static NUMTL *debris_copy_mtl;

// GLOBAL: BIONICLE 0x6c6ff0
static int debris_initialised;

// GLOBAL: BIONICLE 0x3556ae0
int freedebkeyptr;

// GLOBAL: BIONICLE 0x3556af0
int freeDmaDebType;

// GLOBAL: BIONICLE 0x3556aec
DEBRIS_CHUNK_CONTROL **freechunkcontrols;

// GLOBAL: BIONICLE 0x3556af8
DEBRIS_CHUNK_CONTROL *debris_chunk_control_stack[2];

// GLOBAL: BIONICLE 0x3556ae4
uv1debdatag **freedebchunksglass;

// GLOBAL: BIONICLE 0x3556ae8
uv1debdata **freedebchunks;

// GLOBAL: BIONICLE 0x3556b20
particlechunkrendertype *ParticleChunkRenderStack[5];

// GLOBAL: BIONICLE 0x3556b70
int freedebchkptrg;

// GLOBAL: BIONICLE 0x3556b78
int freedebchkptr;

// GLOBAL: BIONICLE 0x3556b6c
int freechunkcontrolsptr;

// GLOBAL: BIONICLE 0x3556b80
particlechunkrendertype *ParticleChunkToRender;

// GLOBAL: BIONICLE 0x3556b74
DEBRIS_CHUNK_CONTROL *debris_chunk_controls;

#define MAX(a, b) ((a) > (b) ? (a) : (b))

/* The debris materials (index 0 is the alpha-blended texture, the rest are copies of it
 * with other blend/filter settings). */
// GLOBAL: BIONICLE 0x3556b40
NUMTL *DebMat[10];

/* The PS2's particle collision tables: one {key, flags} per effect key (names ours). */
typedef struct {
    int key;
    unsigned int flags;
} particlecollisiondata;

// GLOBAL: BIONICLE 0x3556b68
particlecollisiondata *spherecolldata;

// GLOBAL: BIONICLE 0x3556b7c
particlecollisiondata *toruscolldata;

// GLOBAL: BIONICLE 0x3556b00
int numspherecolldata;

// GLOBAL: BIONICLE 0x3556adc
int numtoruscolldata;

// GLOBAL: BIONICLE 0x6c6fa0
int Debris_Init;

// GLOBAL: BIONICLE 0x608c84
int debrisstackoverride = -1;

// GLOBAL: BIONICLE 0x608c88
int EDPP_MAX_DMADEBTYPES = 0x40;

// GLOBAL: BIONICLE 0x6c6fc4
debinftype *effecttypes;

/* The effect type everything starts as (PS2: `debinftype nulleffecttype`; the words
 * are the original's data, laid out as the 0x420 bytes of a debinftype). */
// GLOBAL: BIONICLE 0x608850
unsigned int nulleffecttype[0x108] = {
    0x6c6c756e, 0x0, 0x0, 0x0, 0x0, 0x3c0064, 0x0, 0x3f800000,
    0x0, 0x0, 0x0, 0x0, 0x471c4000, 0x0, 0x41c80000, 0x0,
    0x0, 0x3f000000, 0x3f800000, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x3f800000, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x404040, 0x3f800000, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x42800000, 0x3f800000, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x3e000000, 0x3e000000, 0x0, 0x43fa0000, 0x0, 0x43fa0000, 0x3f800000, 0x43fa0000,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x43fa0000, 0x3f800000, 0x43fa0000,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, 0x0, 0xc3b40000, 0x43b40000, 0x0, 0x0,
    0x3f800000, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x3f800000, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x3f800000, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x43800000, 0x43800000, 0x0, 0x0, 0x0, 0x0, 0x3f800000, 0x0,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, 0x0, 0x30000, 0x40800000, 0x3f800000, 0x3f800000,
    0x3f800000, 0x3f800000, 0x3dcccccd, 0x0, 0x0, 0x0, 0x3f800000, 0x3f800000,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x3f800000, 0x3f800000,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x3f800000, 0x3f800000,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, 0x0, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff,
    0xffffffff, 0x0, 0x0, 0xffffffff, 0x0, 0x0, 0xffffffff, 0x0,
    0x0, 0xffffffff, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
};

/* Emits a particle at a random point of the box (variable_start) plus the start velocity's
 * travel, with a random velocity, and its ghosts after it. */
// FUNCTION: BIONICLE 0x4e38c0
uv1deb *GenDebIndex(debkeydatatype *current_deb_key, debinftype *debinfo, float emittime) {
    int i;
    uv1deb *deb;
    uv1deb *newdeb;
    NUVEC vec;
    NUVEC off;

    if (current_deb_key->pointer >= current_deb_key->debcount) {
        current_deb_key->pointer = 0;
    }
    if (debinfo->mat == 7) {
        deb = &current_deb_key->chunk[current_deb_key->pointer / 12].glass->debris[current_deb_key->pointer % 12];
    } else {
        deb = &current_deb_key->chunk[current_deb_key->pointer / 32].normal->debris[current_deb_key->pointer % 32];
    }
    current_deb_key->pointer++;
    deb->time = emittime;
    current_deb_key->lastpart = emittime;
    deb->etime = 64.0f / debinfo->etime;
    NuVecScale(&off, &debinfo->start_velocity, emittime - current_deb_key->ontime);
    vec.x = NuRandFloatSeeded(&debrisseed) * debinfo->variable_start.x * 2.0f - debinfo->variable_start.x;
    vec.y = NuRandFloatSeeded(&debrisseed) * debinfo->variable_start.y * 2.0f - debinfo->variable_start.y;
    vec.z = NuRandFloatSeeded(&debrisseed) * debinfo->variable_start.z * 2.0f - debinfo->variable_start.z;
    NuVecMtxTransform(&vec, &vec, &current_deb_key->emitrotmtx);
    deb->x = off.x + vec.x;
    deb->y = off.y + vec.y;
    deb->z = off.z + vec.z;
    vec.x = NuRandFloatSeeded(&debrisseed) * debinfo->variable_emit.x * 2.0f - debinfo->variable_emit.x;
    vec.y = NuRandFloatSeeded(&debrisseed) * debinfo->variable_emit.y * 2.0f - debinfo->variable_emit.y + debinfo->emitmag;
    vec.z = NuRandFloatSeeded(&debrisseed) * debinfo->variable_emit.z * 2.0f - debinfo->variable_emit.z;
    NuVecMtxTransform(&vec, &vec, &current_deb_key->emitrotmtx);
    deb->mx = vec.x;
    deb->my = vec.y;
    deb->mz = vec.z;
    if (current_deb_key->gencode != NULL) {
        current_deb_key->gencode(current_deb_key, debinfo, deb);
    }
    deb->x = current_deb_key->toffx + deb->x;
    deb->y = current_deb_key->toffy + deb->y;
    deb->z = current_deb_key->toffz + deb->z;
    deb->mx = current_deb_key->toffmx + deb->mx;
    deb->my = current_deb_key->toffmy + deb->my;
    deb->mz = current_deb_key->toffmz + deb->mz;
    for (i = 0; i < debinfo->numghosts;) {
        if (current_deb_key->pointer >= current_deb_key->debcount) {
            current_deb_key->pointer = 0;
        }
        if (debinfo->mat == 7) {
            newdeb = &current_deb_key->chunk[current_deb_key->pointer / 12].glass->debris[current_deb_key->pointer % 12];
        } else {
            newdeb = &current_deb_key->chunk[current_deb_key->pointer / 32].normal->debris[current_deb_key->pointer % 32];
        }
        current_deb_key->pointer++;
        *newdeb = *deb;
        newdeb->time = (float)(i + 1) * debinfo->ghosttime + newdeb->time;
        i++;
    }
    if (debinfo->DmaDebTypePointer == NULL) {
        GenericDebinfoDmaTypeUpdate(debinfo);
    }
    return deb;
}

/* Emits a particle on a ring or sphere shell around the emitter (radius variable_start.x,
 * grown over the ramp time), flying straight out. */
// FUNCTION: BIONICLE 0x4e3ba0
uv1deb *GenDebIndexRadial(debkeydatatype *current_deb_key, debinftype *debinfo, float emittime) {
    uv1deb *deb;
    uv1deb *newdeb;
    NUVEC vec;
    float since;
    int angy;
    int angz;
    int i;

    if (current_deb_key->pointer >= current_deb_key->debcount) {
        current_deb_key->pointer = 0;
    }
    if (debinfo->mat == 7) {
        return NULL;
    }
    deb = &current_deb_key->chunk[current_deb_key->pointer / 32].normal->debris[current_deb_key->pointer % 32];
    current_deb_key->pointer++;
    deb->time = emittime;
    current_deb_key->lastpart = emittime;
    deb->etime = 64.0f / debinfo->etime;
    angy = (int)(NuRandFloatSeeded(&debrisseed) * debinfo->variable_emit.y * 2.0f - debinfo->variable_emit.y + debinfo->variable_start.y);
    angz = (int)(NuRandFloatSeeded(&debrisseed) * debinfo->variable_emit.z * 2.0f - debinfo->variable_emit.z + debinfo->variable_start.z);
    if (debinfo->ramptime != 0.0f && (since = globaltime - current_deb_key->birth) < debinfo->ramptime) {
        vec.y = since / debinfo->ramptime * debinfo->variable_start.x;
    } else {
        vec.y = debinfo->variable_start.x;
    }
    vec.z = 0.0f;
    vec.x = 0.0f;
    NuVecRotateZ(&vec, &vec, angz);
    NuVecRotateY(&vec, &vec, angy);
    NuVecMtxTransform(&vec, &vec, &current_deb_key->emitrotmtx);
    deb->x = vec.x;
    deb->y = vec.y;
    deb->z = vec.z;
    vec.y = NuRandFloatSeeded(&debrisseed) * debinfo->variable_emit.x * 2.0f - debinfo->variable_emit.x + debinfo->emitmag;
    vec.z = 0.0f;
    vec.x = 0.0f;
    NuVecRotateZ(&vec, &vec, angz);
    NuVecRotateY(&vec, &vec, angy);
    NuVecMtxTransform(&vec, &vec, &current_deb_key->emitrotmtx);
    deb->mx = vec.x;
    deb->my = vec.y;
    deb->mz = vec.z;
    if (current_deb_key->gencode != NULL) {
        current_deb_key->gencode(current_deb_key, debinfo, deb);
    }
    deb->x = current_deb_key->toffx + deb->x;
    deb->y = current_deb_key->toffy + deb->y;
    deb->z = current_deb_key->toffz + deb->z;
    deb->mx = current_deb_key->toffmx + deb->mx;
    deb->my = current_deb_key->toffmy + deb->my;
    deb->mz = current_deb_key->toffmz + deb->mz;
    for (i = 0; i < debinfo->numghosts;) {
        if (current_deb_key->pointer >= current_deb_key->debcount) {
            current_deb_key->pointer = 0;
        }
        newdeb = &current_deb_key->chunk[current_deb_key->pointer / 32].normal->debris[current_deb_key->pointer % 32];
        current_deb_key->pointer++;
        *newdeb = *deb;
        newdeb->time = (float)(i + 1) * debinfo->ghosttime + newdeb->time;
        i++;
    }
    if (debinfo->DmaDebTypePointer == NULL) {
        GenericDebinfoDmaTypeUpdate(debinfo);
    }
    return deb;
}

/* As GenDebIndexRadial, but the ring turns: each particle's angles go on from the last
 * one's by variable_start's y and z. */
// FUNCTION: BIONICLE 0x4e3eb0
uv1deb *GenDebIndexRadialRotor(debkeydatatype *current_deb_key, debinftype *debinfo, float emittime) {
    uv1deb *deb;
    uv1deb *newdeb;
    NUVEC vec;
    NUVEC off;
    int angy;
    int angz;
    int i;

    if (current_deb_key->pointer >= current_deb_key->debcount) {
        current_deb_key->pointer = 0;
    }
    if (debinfo->mat == 7) {
        return NULL;
    }
    deb = &current_deb_key->chunk[current_deb_key->pointer / 32].normal->debris[current_deb_key->pointer % 32];
    current_deb_key->pointer++;
    deb->time = emittime;
    current_deb_key->lastpart = emittime;
    deb->etime = 64.0f / debinfo->etime;
    NuVecScale(&off, &debinfo->start_velocity, emittime - current_deb_key->ontime);
    NuVecAdd(&off, &off, &debinfo->variable_start);
    angy = (int)((float)current_deb_key->rotory + off.y);
    angz = (int)((float)current_deb_key->rotorz + off.z);
    vec.z = 0.0f;
    vec.x = 0.0f;
    vec.y = off.x;
    NuVecRotateZ(&vec, &vec, angz);
    NuVecRotateY(&vec, &vec, angy);
    NuVecMtxTransform(&vec, &vec, &current_deb_key->emitrotmtx);
    deb->x = vec.x;
    deb->y = vec.y;
    deb->z = vec.z;
    vec.y = NuRandFloatSeeded(&debrisseed) * debinfo->variable_emit.x * 2.0f - debinfo->variable_emit.x + debinfo->emitmag;
    vec.z = 0.0f;
    vec.x = 0.0f;
    NuVecRotateZ(&vec, &vec, angz);
    NuVecRotateY(&vec, &vec, angy);
    NuVecMtxTransform(&vec, &vec, &current_deb_key->emitrotmtx);
    deb->mx = vec.x;
    deb->my = vec.y;
    deb->mz = vec.z;
    if (current_deb_key->gencode != NULL) {
        current_deb_key->gencode(current_deb_key, debinfo, deb);
    }
    deb->x = current_deb_key->toffx + deb->x;
    deb->y = current_deb_key->toffy + deb->y;
    deb->z = current_deb_key->toffz + deb->z;
    deb->mx = current_deb_key->toffmx + deb->mx;
    deb->my = current_deb_key->toffmy + deb->my;
    deb->mz = current_deb_key->toffmz + deb->mz;
    for (i = 0; i < debinfo->numghosts;) {
        if (current_deb_key->pointer >= current_deb_key->debcount) {
            current_deb_key->pointer = 0;
        }
        newdeb = &current_deb_key->chunk[current_deb_key->pointer / 32].normal->debris[current_deb_key->pointer % 32];
        current_deb_key->pointer++;
        *newdeb = *deb;
        newdeb->time = (float)(i + 1) * debinfo->ghosttime + newdeb->time;
        i++;
    }
    if (debinfo->DmaDebTypePointer == NULL) {
        GenericDebinfoDmaTypeUpdate(debinfo);
    }
    if (debinfo->variable_emit.y == 0.0f) {
        current_deb_key->rotory = 0;
    } else {
        current_deb_key->rotory = (short)((float)current_deb_key->rotory + debinfo->variable_emit.y);
    }
    if (debinfo->variable_emit.z == 0.0f) {
        current_deb_key->rotorz = 0;
    } else {
        current_deb_key->rotorz = (short)((float)current_deb_key->rotorz + debinfo->variable_emit.z);
    }
    return deb;
}

/* Emits a particle on a spherical cap around the emitter: the angle about z is picked so
 * its sine is evenly spread over emit.z +- variable_emit.z, the one about y is turned by
 * variable_emit.y; flying straight out. */
// FUNCTION: BIONICLE 0x4e4230
uv1deb *GenDebIndexImprovedRadial(debkeydatatype *current_deb_key, debinftype *debinfo, float emittime) {
    uv1deb *deb;
    uv1deb *gdeb;
    int ry;
    NUVEC emit;
    NUVEC emitter;
    float minsinz;
    float maxsinz;
    int rz;
    int i;

    if (current_deb_key->pointer >= current_deb_key->debcount) {
        current_deb_key->pointer = 0;
    }
    if (debinfo->mat == 7) {
        return NULL;
    }
    deb = &current_deb_key->chunk[current_deb_key->pointer / 32].normal->debris[current_deb_key->pointer % 32];
    current_deb_key->pointer++;
    deb->time = emittime;
    current_deb_key->lastpart = emittime;
    deb->etime = 64.0f / debinfo->etime;
    NuVecScale(&emit, &debinfo->start_velocity, emittime - current_deb_key->ontime);
    NuVecAdd(&emit, &emit, &debinfo->variable_start);
    ry = (int)(NuRandFloatSeeded(&debrisseed) * 65536.0f - 32768.0f);
    minsinz = NU_SIN_LUT((int)(emit.z - debinfo->variable_emit.z));
    maxsinz = NU_SIN_LUT((int)(emit.z + debinfo->variable_emit.z));
    rz = NuASin((maxsinz - minsinz) * NuRandFloatSeeded(&debrisseed) + minsinz);
    ry = (int)((float)(int)((float)ry * debinfo->variable_emit.y / 32768.0f) + emit.y);
    emitter.z = 0.0f;
    emitter.y = 0.0f;
    emitter.x = emit.x;
    NuVecRotateZ(&emitter, &emitter, rz);
    NuVecRotateY(&emitter, &emitter, ry);
    NuVecMtxTransform(&emitter, &emitter, &current_deb_key->emitrotmtx);
    deb->x = emitter.x;
    deb->y = emitter.y;
    deb->z = emitter.z;
    emitter.x = NuRandFloatSeeded(&debrisseed) * debinfo->variable_emit.x * 2.0f - debinfo->variable_emit.x + debinfo->emitmag;
    emitter.z = 0.0f;
    emitter.y = 0.0f;
    NuVecRotateZ(&emitter, &emitter, rz);
    NuVecRotateY(&emitter, &emitter, ry);
    NuVecMtxTransform(&emitter, &emitter, &current_deb_key->emitrotmtx);
    deb->mx = emitter.x;
    deb->my = emitter.y;
    deb->mz = emitter.z;
    if (current_deb_key->gencode != NULL) {
        current_deb_key->gencode(current_deb_key, debinfo, deb);
    }
    deb->x = current_deb_key->toffx + deb->x;
    deb->y = current_deb_key->toffy + deb->y;
    deb->z = current_deb_key->toffz + deb->z;
    deb->mx = current_deb_key->toffmx + deb->mx;
    deb->my = current_deb_key->toffmy + deb->my;
    deb->mz = current_deb_key->toffmz + deb->mz;
    for (i = 0; i < debinfo->numghosts;) {
        if (current_deb_key->pointer >= current_deb_key->debcount) {
            current_deb_key->pointer = 0;
        }
        gdeb = &current_deb_key->chunk[current_deb_key->pointer / 32].normal->debris[current_deb_key->pointer % 32];
        current_deb_key->pointer++;
        *gdeb = *deb;
        gdeb->time = (float)(i + 1) * debinfo->ghosttime + gdeb->time;
        i++;
    }
    if (debinfo->DmaDebTypePointer == NULL) {
        GenericDebinfoDmaTypeUpdate(debinfo);
    }
    return deb;
}

/* A ring (as GenDebIndexRadial) whose radius is pinched into a star: starpoints points,
 * starratio the depth of the notches. */
// FUNCTION: BIONICLE 0x4e45a0
uv1deb *GenDebIndexRadialStar(debkeydatatype *current_deb_key, debinftype *debinfo, float emittime) {
    uv1deb *deb;
    uv1deb *newdeb;
    NUVEC vec;
    float since;
    float frac;
    float mult;
    float inv;
    int div;
    int ry;
    int rz;
    int i;

    if (current_deb_key->pointer >= current_deb_key->debcount) {
        current_deb_key->pointer = 0;
    }
    if (debinfo->mat == 7) {
        return NULL;
    }
    deb = &current_deb_key->chunk[current_deb_key->pointer / 32].normal->debris[current_deb_key->pointer % 32];
    current_deb_key->pointer++;
    deb->time = emittime;
    current_deb_key->lastpart = emittime;
    deb->etime = 64.0f / debinfo->etime;
    ry = (int)(NuRandFloatSeeded(&debrisseed) * debinfo->variable_emit.y * 2.0f - debinfo->variable_emit.y + debinfo->variable_start.y);
    rz = (int)(NuRandFloatSeeded(&debrisseed) * debinfo->variable_emit.z * 2.0f - debinfo->variable_emit.z + debinfo->variable_start.z);
    if (debinfo->ramptime != 0.0f && (since = globaltime - current_deb_key->birth) < debinfo->ramptime) {
        vec.y = since / debinfo->ramptime * debinfo->variable_start.x;
    } else {
        vec.y = debinfo->variable_start.x;
    }
    div = 65536 / debinfo->starpoints;
    frac = (float)((ry + 65536) % div) / (float)div;
    inv = 1.0f - NU_SIN_LUT((int)(frac * 32768.0f));
    mult = (1.0f - debinfo->starratio) * inv + debinfo->starratio;
    vec.z = 0.0f;
    vec.x = 0.0f;
    vec.y = mult * vec.y;
    NuVecRotateZ(&vec, &vec, rz);
    NuVecRotateY(&vec, &vec, ry);
    NuVecMtxTransform(&vec, &vec, &current_deb_key->emitrotmtx);
    deb->x = vec.x;
    deb->y = vec.y;
    deb->z = vec.z;
    vec.y = NuRandFloatSeeded(&debrisseed) * debinfo->variable_emit.x * 2.0f - debinfo->variable_emit.x + debinfo->emitmag;
    vec.z = 0.0f;
    vec.x = 0.0f;
    NuVecRotateZ(&vec, &vec, rz);
    NuVecRotateY(&vec, &vec, ry);
    NuVecMtxTransform(&vec, &vec, &current_deb_key->emitrotmtx);
    deb->mx = vec.x;
    deb->my = vec.y;
    deb->mz = vec.z;
    if (current_deb_key->gencode != NULL) {
        current_deb_key->gencode(current_deb_key, debinfo, deb);
    }
    deb->x = current_deb_key->toffx + deb->x;
    deb->y = current_deb_key->toffy + deb->y;
    deb->z = current_deb_key->toffz + deb->z;
    deb->mx = current_deb_key->toffmx + deb->mx;
    deb->my = current_deb_key->toffmy + deb->my;
    deb->mz = current_deb_key->toffmz + deb->mz;
    for (i = 0; i < debinfo->numghosts;) {
        if (current_deb_key->pointer >= current_deb_key->debcount) {
            current_deb_key->pointer = 0;
        }
        newdeb = &current_deb_key->chunk[current_deb_key->pointer / 32].normal->debris[current_deb_key->pointer % 32];
        current_deb_key->pointer++;
        *newdeb = *deb;
        newdeb->time = (float)(i + 1) * debinfo->ghosttime + newdeb->time;
        i++;
    }
    if (debinfo->DmaDebTypePointer == NULL) {
        GenericDebinfoDmaTypeUpdate(debinfo);
    }
    return deb;
}

/* The particle generation codes (debinftype.gencode, through gencodetab): each sets a new
 * particle's velocity from its start position (names ours; static on the PS2 too). */

/* Outward in x and z at twice the offset. */
// FUNCTION: BIONICLE 0x4e4940
static void GenCodeOutward2(debkeydatatype *current_deb_key, debinftype *debinfo, uv1deb *deb) {
    deb->mx = deb->x * 2.0f;
    deb->mz = deb->z * 2.0f;
}

/* Outward in all three axes at 5.4 times the offset. */
// FUNCTION: BIONICLE 0x4e4960
static void GenCodeBurst(debkeydatatype *current_deb_key, debinftype *debinfo, uv1deb *deb) {
    deb->mx = deb->x * 5.4f;
    deb->my = deb->y * 5.4f;
    deb->mz = deb->z * 5.4f;
}

/* Inward in x and z. */
// FUNCTION: BIONICLE 0x4e4990
static void GenCodeInward(debkeydatatype *current_deb_key, debinftype *debinfo, uv1deb *deb) {
    deb->mx = -deb->x;
    deb->mz = -deb->z;
}

/* Outward in x and z at four times the offset. */
// FUNCTION: BIONICLE 0x4e49b0
static void GenCodeOutward4(debkeydatatype *current_deb_key, debinftype *debinfo, uv1deb *deb) {
    deb->mx = deb->x * 4.0f;
    deb->mz = deb->z * 4.0f;
}

/* Outward in x and z at sixteen times the offset. */
// FUNCTION: BIONICLE 0x4e49d0
static void GenCodeOutward16(debkeydatatype *current_deb_key, debinftype *debinfo, uv1deb *deb) {
    deb->mx = deb->x * 16.0f;
    deb->mz = deb->z * 16.0f;
}

/* Pulled in towards the axis, the start lowered by the distance from it, with a random life. */
// FUNCTION: BIONICLE 0x4e49f0
static void GenCodeImplode(debkeydatatype *current_deb_key, debinftype *debinfo, uv1deb *deb) {
    float x;
    float z;

    z = deb->z;
    x = deb->x;
    deb->mx -= deb->x * 0.6f;
    deb->mz -= deb->z * 0.6f;
    deb->y -= NuFsqrt(z * z + x * x) * 0.4f;
    deb->etime = 64.0f / ((float)rand() * debinfo->etime / 1503238528.0f + debinfo->etime);
}

/* By debinftype.gencode (0: none). */
// GLOBAL: BIONICLE 0x608cd0
DEBGENCODEFN gencodetab[7] = {
    NULL, GenCodeOutward2, GenCodeInward, GenCodeOutward4, GenCodeOutward16, GenCodeImplode, GenCodeBurst,
};

/* A copy of a material with other settings. */
// FUNCTION: BIONICLE 0x4e4a90
NUMTL *CreateCopyMat(NUMTL *origmtl, int uvmode, int alphamod, int zcmp, int filter) {
    NUMTL *mtl;

    if (origmtl == NULL) {
        return NULL;
    }
    mtl = NuMtlCreate(1);
    mtl->diffuse.r = 1.0f;
    mtl->diffuse.g = 1.0f;
    mtl->diffuse.b = 1.0f;
    mtl->alpha = 0.999f;
    mtl->attrib.alpha = alphamod;
    mtl->attrib.filter = filter;
    mtl->attrib.cull = 2;
    mtl->attrib.zmode = zcmp;
    if (uvmode) {
        mtl->attrib.uvmode = 1;
    }
    mtl->attrib.utc = 1;
    mtl->attrib.vtc = 1;
    mtl->tid = origmtl->tid;
    mtl->sort_pri = origmtl->sort_pri;
    mtl->attrib.afail = 1;
    NuMtlUpdate(mtl);
    return mtl;
}

/* Lays out the chunk memory (normal chunks, glass chunks and the DMA type headers) in
 * the trashable buffer and sets up the free lists. */
// FUNCTION: BIONICLE 0x4e4b40
void DebrisTrashableSetup(VARIPTR *trashbuffer, VARIPTR end, int numchunks) {
    int i;
    int size;
    int left;
    bh_intptr_t addr;

    debrischunks = numchunks;
    memset(debris_chunk_controls, 0, (debrischunksglass + debrischunks) * (int)(2 * sizeof(DEBRIS_CHUNK_CONTROL)));
    memset(freechunkcontrols, 0, (debrischunksglass + debrischunks) * (int)(2 * sizeof(DEBRIS_CHUNK_CONTROL *)));
    memset(freedebchunks, 0, debrischunks * (int)sizeof(uv1debdata *));
    memset(freedebchunksglass, 0, debrischunksglass * (int)sizeof(uv1debdatag *));
    memset(ParticleChunkToRender, 0, (debrischunksglass + debrischunks) * (int)sizeof(particlechunkrendertype));
    trashbuffer->intaddr = (trashbuffer->intaddr + 15) & ~15;
    addr = trashbuffer->intaddr;
    left = debrischunks * 0x430;
    for (i = 0; i < debrischunks; i++) {
        size = left;
        freedebchunks[i] = DebrisInitChunk((void *)addr, &size);
        addr += size;
        left -= size;
    }
    left = debrischunksglass * 0x1b0;
    for (i = 0; i < debrischunksglass; i++) {
        size = left;
        freedebchunksglass[i] = DebrisInitChunk((void *)addr, &size);
        addr += size;
        left -= size;
    }
    freedebchkptr = 0;
    freedebchkptrg = 0;
    for (i = 0; i < EDPP_MAX_DMADEBTYPES; i++) {
        DmaDebTypes[i] = DebrisInitDmaDebType((void *)addr, &size);
        addr += size;
    }
    trashbuffer->intaddr = addr;
    debris_chunk_control_stack[0] = NULL;
    debris_chunk_control_stack[1] = NULL;
    for (i = 0; i < (debrischunksglass + debrischunks) * 2; i++) {
        freechunkcontrols[i] = &debris_chunk_controls[i];
    }
    freechunkcontrolsptr = 0;
    for (i = 0; i < debrischunksglass + debrischunks; i++) {
        ParticleChunkToRender[i].chunk.pointer = NULL;
        ParticleChunkToRender[i].debinfo = NULL;
        ParticleChunkToRender[i].debdata = NULL;
        ParticleChunkToRender[i].prev = NULL;
        ParticleChunkToRender[i].next = NULL;
    }
    for (i = 0; i < 5; i++) {
        ParticleChunkRenderStack[i] = NULL;
    }
}

/* Puts a chunk into a render stack, sorted by priority then material. */
// FUNCTION: BIONICLE 0x4e4d80
void AddChunkToRenderStack(particlechunkrendertype *chunk, particlechunkrendertype **stack) {
    particlechunkrendertype *current;
    particlechunkrendertype *next;

    chunk->next = NULL;
    chunk->prev = NULL;
    current = *stack;
    if (current == NULL) {
        *stack = chunk;
        return;
    }
    next = current->next;
    if (chunk->priority > current->priority) {
        chunk->next = current;
        current->prev = chunk;
        *stack = chunk;
        return;
    }
    if (chunk->priority == current->priority && chunk->debinfo->mat <= current->debinfo->mat) {
        chunk->next = current;
        current->prev = chunk;
        *stack = chunk;
        return;
    }
    while (next != NULL &&
           (chunk->priority < next->priority ||
            (chunk->priority == next->priority && chunk->debinfo->mat > next->debinfo->mat))) {
        current = next;
        next = next->next;
    }
    current->next = chunk;
    chunk->prev = current;
    if (next != NULL) {
        chunk->next = next;
        next->prev = chunk;
    }
}

/* Takes a chunk off a render stack. */
// FUNCTION: BIONICLE 0x4e4e20
__inline void RemoveChunkFromRenderStack(particlechunkrendertype *chunk, particlechunkrendertype **stack) {
    if (*stack == chunk) {
        *stack = chunk->next;
        if (*stack != NULL) {
            (*stack)->prev = NULL;
        }
    } else if (chunk->prev != NULL) {
        chunk->prev->next = chunk->next;
        if (chunk->next != NULL) {
            chunk->next->prev = chunk->prev;
        }
    }
    chunk->prev = NULL;
    chunk->next = NULL;
}

/* Takes a free key and clears it. */
// FUNCTION: BIONICLE 0x4e4e70
int DebAlloc(void) {
    int key;
    int i;

    if (freedebkeyptr >= maxdebkeys) {
        return -1;
    }
    key = freedebkeys[freedebkeyptr++];
    for (i = 0; i < 32; i++) {
        debkeydata[key].chunk[i].pointer = NULL;
    }
    debkeydata[key].count = 0;
    debkeydata[key].pointer = 0;
    debkeydata[key].debcount = 0;
    debkeydata[key].reqcount = 0;
    debkeydata[key].reqdebcount = 0;
    debkeydata[key].disposed = 0;
    debkeydata[key].room_id = -1;
    debkeydata[key].gscene = NULL;
    debkeydata[key].status = 1;
    debkeydata[key].renderflag = 1;
    debkeydata[key].drawflag = 1;
    debkeydata[key].user_data.voidptr = NULL;
    debkeydata[key].index = key;
    return key;
}

/* Puts a chunk control in a stack, sorted by time. */
// FUNCTION: BIONICLE 0x4e4f80
__inline void AddChunkControlToStack(DEBRIS_CHUNK_CONTROL *chunk, DEBRIS_CHUNK_CONTROL **stack) {
    DEBRIS_CHUNK_CONTROL **current;

    current = stack;
    while (*current != NULL && chunk->time > (*current)->time) {
        current = &(*current)->next;
    }
    chunk->next = *current;
    *current = chunk;
}

/* Takes a chunk control out of a stack. */
// FUNCTION: BIONICLE 0x4e4fc0
__inline void RemoveChunkControlFromStack(DEBRIS_CHUNK_CONTROL *chunk, DEBRIS_CHUNK_CONTROL **stack) {
    DEBRIS_CHUNK_CONTROL **current;

    for (current = stack; *current != NULL; current = &(*current)->next) {
        if (*current == chunk) {
            *current = chunk->next;
            break;
        }
    }
    chunk->next = NULL;
}

/* Cancels every pending control on a chunk. */
// FUNCTION: BIONICLE 0x4e5000
void RemoveAnyChunkControls(int *whichchunk) {
    DEBRIS_CHUNK_CONTROL *checkingnow;
    DEBRIS_CHUNK_CONTROL *checkingnext;
    int index;

    for (index = 0; index < 2; index++) {
        checkingnow = debris_chunk_control_stack[index];
        while (checkingnow != NULL) {
            checkingnext = checkingnow->next;
            if (checkingnow->chunk.pointer == whichchunk) {
                RemoveChunkControlFromStack(checkingnow, &debris_chunk_control_stack[index]);
                freechunkcontrols[--freechunkcontrolsptr] = checkingnow;
                checkingnow->chunk.pointer = NULL;
            }
            checkingnow = checkingnext;
        }
    }
}

// FUNCTION: BIONICLE 0x4e5070
void DebrisStatusAlwaysOff(int *key) {
    if (*key != -1) {
        debkeydata[*key].status = 0;
    }
}

/* (PS2 name DebrisStatusNormal; name ours for the address pairing) */
// FUNCTION: BIONICLE 0x4e5090
void DebrisStatusNormal(int *key) {
    if (*key != -1) {
        debkeydata[*key].status = 1;
    }
}

/* Frees an effect's chunks at once, queueing them to be sorted for drawing. */
// FUNCTION: BIONICLE 0x4e50b0
void DebFreeChunksInstantly(int *key) {
    debinftype *debinfo;
    int i;
    int list;

    if (debkeydata[*key].type == 0) {
        return;
    }
    debinfo = debtab[debkeydata[*key].type];
    if (debkeydata[*key].count == 0) {
        return;
    }
    for (i = 0; i < debkeydata[*key].count; i++) {
        RemoveAnyChunkControls(debkeydata[*key].chunk[i].pointer);
        freechunkcontrols[freechunkcontrolsptr]->chunk.pointer = debkeydata[*key].chunk[i].pointer;
        if (debinfo->mat == 7) {
            freechunkcontrols[freechunkcontrolsptr]->action = DEBRIS_CHUNK_CONTROL_SORT_DMA_GLASS;
        } else {
            freechunkcontrols[freechunkcontrolsptr]->action = DEBRIS_CHUNK_CONTROL_SORT_DMA;
        }
        freechunkcontrols[freechunkcontrolsptr]->owner = NULL;
        if (debinfo->drawflag == 4) {
            freechunkcontrols[freechunkcontrolsptr]->time = panelglobaltime;
            list = 1;
        } else {
            freechunkcontrols[freechunkcontrolsptr]->time = globaltime;
            list = 0;
        }
        AddChunkControlToStack(freechunkcontrols[freechunkcontrolsptr], &debris_chunk_control_stack[list]);
        freechunkcontrolsptr++;
    }
    for (i = 0; i < debrischunks + debrischunksglass; i++) {
        if (ParticleChunkToRender[i].chunk.pointer == debkeydata[*key].chunk[0].pointer) {
            if (debkeydata[*key].renderflag != 0) {
                RemoveChunkFromRenderStack(&ParticleChunkToRender[i], &ParticleChunkRenderStack[debinfo->drawflag]);
            }
            ParticleChunkToRender[i].chunk.pointer = NULL;
            ParticleChunkToRender[i].debinfo = NULL;
        }
    }
    for (i = 0; i < debkeydata[*key].count; i++) {
        debkeydata[*key].chunk[i].pointer = NULL;
    }
    debkeydata[*key].debcount = 0;
    debkeydata[*key].count = 0;
}

/* Frees the chunks left on screen by effects that no longer exist. */
// FUNCTION: BIONICLE 0x4e5370
void DebFreeOrphansInstantly(debinftype *dt) {
    int i;
    int list;

    for (i = 0; i < debrischunks + debrischunksglass; i++) {
        if (ParticleChunkToRender[i].debdata == NULL && ParticleChunkToRender[i].debinfo == dt) {
            RemoveAnyChunkControls(ParticleChunkToRender[i].chunk.pointer);
            freechunkcontrols[freechunkcontrolsptr]->chunk.pointer = ParticleChunkToRender[i].chunk.pointer;
            if (dt->mat == 7) {
                freechunkcontrols[freechunkcontrolsptr]->action = DEBRIS_CHUNK_CONTROL_SORT_DMA_GLASS;
            } else {
                freechunkcontrols[freechunkcontrolsptr]->action = DEBRIS_CHUNK_CONTROL_SORT_DMA;
            }
            freechunkcontrols[freechunkcontrolsptr]->owner = NULL;
            if (dt->drawflag == 4) {
                freechunkcontrols[freechunkcontrolsptr]->time = panelglobaltime;
                list = 1;
            } else {
                freechunkcontrols[freechunkcontrolsptr]->time = globaltime;
                list = 0;
            }
            AddChunkControlToStack(freechunkcontrols[freechunkcontrolsptr], &debris_chunk_control_stack[list]);
            freechunkcontrolsptr++;
            RemoveChunkFromRenderStack(&ParticleChunkToRender[i], &ParticleChunkRenderStack[dt->drawflag]);
            ParticleChunkToRender[i].chunk.pointer = NULL;
            ParticleChunkToRender[i].debinfo = NULL;
        }
    }
}

// FUNCTION: BIONICLE 0x4e5520
void DebFreeAllChunksInstantly(void) {
    int i;
    int key;

    for (i = 0; i < maxdebkeys; i++) {
        if (debkeydata[i].type != 0) {
            key = i;
            DebFreeChunksInstantly(&key);
        }
    }
}

// FUNCTION: BIONICLE 0x4e5570
void DebrisEmitterPos(int key, float x, float y, float z) {
    if (key != -1) {
        debkeydata[key].x = x;
        debkeydata[key].y = y;
        debkeydata[key].z = z;
        debkeydata[key].cliprad = 0.0f;
    }
}

// FUNCTION: BIONICLE 0x4e55d0
void DebrisPosOrientationMtx(int key, NUMTX *posrotmtx) {
    if (key != -1) {
        debkeydata[key].rotmtx = *posrotmtx;
        debkeydata[key].x = posrotmtx->_30;
        debkeydata[key].y = posrotmtx->_31;
        debkeydata[key].z = posrotmtx->_32;
        debkeydata[key].rotmtx._30 = 0.0f;
        debkeydata[key].rotmtx._31 = 0.0f;
        debkeydata[key].rotmtx._32 = 0.0f;
        debkeydata[key].cliprad = 0.0f;
    }
}

// FUNCTION: BIONICLE 0x4e5660
void DebrisOrientationMtx(int key, NUMTX *rotmtx) {
    if (key != -1) {
        debkeydata[key].rotmtx = *rotmtx;
        debkeydata[key].rotmtx._30 = 0.0f;
        debkeydata[key].rotmtx._31 = 0.0f;
        debkeydata[key].rotmtx._32 = 0.0f;
        debkeydata[key].cliprad = 0.0f;
    }
}

// FUNCTION: BIONICLE 0x4e56c0
void DebrisEmitterOrientationMtx(int key, NUMTX *emitrotmtx) {
    if (key != -1) {
        debkeydata[key].emitrotmtx = *emitrotmtx;
        debkeydata[key].emitrotmtx._30 = 0.0f;
        debkeydata[key].emitrotmtx._31 = 0.0f;
        debkeydata[key].emitrotmtx._32 = 0.0f;
        debkeydata[key].cliprad = 0.0f;
    }
}

// FUNCTION: BIONICLE 0x4e5730
void DebrisReflectionOrientation(int key, short refrotz, short refroty, float refoff, float refbounce) {
    if (key != -1) {
        debkeydata[key].refrotz = refrotz;
        debkeydata[key].refroty = refroty;
        debkeydata[key].refoff = refoff;
        debkeydata[key].refbounce = refbounce;
    }
}

// FUNCTION: BIONICLE 0x4e5790
int DebrisGetParticleCount(int key) {
    if (key == -1) {
        return 0;
    }
    return debkeydata[key].count;
}

/* Moves an effect's on/off cycle so that it starts `offset` seconds in. */
// FUNCTION: BIONICLE 0x4e57c0
void DebrisStartOffsetEx(debkeydatatype *dkey, float offset) {
    debinftype *debinfo;
    float curtime;
    float cycle;
    float whole;
    int frames;
    int cycles;

    frames = (int)(offset * 60.0f);
    if (dkey != NULL) {
        debinfo = debtab[dkey->type];
        if (debinfo->drawflag == 4) {
            curtime = panelglobaltime;
        } else {
            curtime = globaltime;
        }
        if (debinfo->ival_on_ran == 0.0f && debinfo->ival_off_ran == 0.0f) {
            cycle = debinfo->ival_on + debinfo->ival_off;
            cycles = (int)(curtime / cycle);
            whole = (float)cycles * cycle;
            if (debinfo->gensort == 7 && debinfo->ival_off == 0.0f) {
                offset = (float)frames;
                dkey->rotory = (short)(offset * debinfo->variable_emit.y);
                dkey->rotorz = (short)(offset * debinfo->variable_emit.z);
                dkey->ontime = whole + cycle;
            } else {
                dkey->ontime = whole + cycle + offset;
            }
            while (dkey->ontime > curtime) {
                dkey->ontime -= cycle;
            }
        } else {
            dkey->ontime = curtime;
        }
        dkey->offtime = NuRandFloatSeeded(&debrisseed) * debinfo->ival_on_ran + debinfo->ival_on + dkey->ontime;
        dkey->prev_ontime = -10.0f;
    }
}

// FUNCTION: BIONICLE 0x4e5930
void DebrisStartOffset(int key, float offset) {
    DebrisStartOffsetEx(&debkeydata[key], offset);
}

// FUNCTION: BIONICLE 0x4e5950
void DebrisSetTrigger(int key, int trigger_type, int trigger_id, float trigger_var) {
    if (key != -1) {
        debkeydata[key].trigger_type = trigger_type;
        debkeydata[key].trigger_id = trigger_id;
        debkeydata[key].trigger_var = trigger_var;
    }
}

// FUNCTION: BIONICLE 0x4e59a0
void DebrisSetGroupID(int key, short group_id) {
    if (key != -1) {
        debkeydata[key].group_id = group_id;
    }
}

// FUNCTION: BIONICLE 0x4e59d0
void DebrisSetPriority(int key, unsigned short priority, char dynamic_priority) {
    if (key != -1) {
        debkeydata[key].dynamic_priority = dynamic_priority;
        if (dynamic_priority == 0) {
            debkeydata[key].priority = priority;
        }
    }
}

// FUNCTION: BIONICLE 0x4e5a10
unsigned short DebrisQueryPriority(int type) {
    if (type >= 0 && type < EDPP_MAX_TYPES && debtab[type] != NULL) {
        switch (debtab[type]->mat) {
        case 0:
            return 30000;
        case 2:
            return 50000;
        case 3:
            return 40000;
        case 7:
            return 20000;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4e5a80
void DebrisSetRoomID(int key, NUGSCN *scene) {
    if (scene != NULL) {
        debkeydata[key].room_id = NuPortalWhichRoom(scene, (NUVEC *)&debkeydata[key].x);
        debkeydata[key].gscene = debkeydata[key].room_id == -1 ? NULL : scene;
    } else {
        debkeydata[key].room_id = -1;
        debkeydata[key].gscene = NULL;
    }
}

// FUNCTION: BIONICLE 0x4e5b10
void DebrisSetDetailLevels(int key, int levels) {
    debkeydata[key].detail_levels = levels;
}

/* Takes an effect out of the key stack. */
// FUNCTION: BIONICLE 0x4e5b30
void RemoveDebrisEffectFromStack(debkeydatatype *effect) {
    if (effect->prev == NULL) {
        debris_keystack = effect->next;
        if (debris_keystack != NULL) {
            debris_keystack->prev = NULL;
        }
    } else {
        effect->prev->next = effect->next;
        if (effect->next != NULL) {
            effect->next->prev = effect->prev;
        }
    }
    effect->prev = NULL;
    effect->next = NULL;
}

/* Records where a particle is, for the effect's collision spheres. */
// FUNCTION: BIONICLE 0x4e5ba0
void DebrisProcessSpheres(uv1deb *deb, float nextemit, debinftype *debinfo, debkeydatatype *current_deb_key, int offsetting) {
    if (nextemit >= current_deb_key->sphere_next_emit) {
        if (current_deb_key->sphere_offset > 0) {
            current_deb_key->sphere_offset--;
        } else {
            current_deb_key->spheres[current_deb_key->sphere_next].t = nextemit;
            current_deb_key->spheres[current_deb_key->sphere_next].pos.x = current_deb_key->x + deb->x;
            current_deb_key->spheres[current_deb_key->sphere_next].pos.y = current_deb_key->y + deb->y;
            current_deb_key->spheres[current_deb_key->sphere_next].pos.z = current_deb_key->z + deb->z;
            current_deb_key->spheres[current_deb_key->sphere_next].mom = *(NUVEC *)&deb->mx;
            current_deb_key->sphere_next++;
            if (current_deb_key->sphere_next >= debinfo->numspheres) {
                current_deb_key->sphere_next = 0;
            }
            if (offsetting) {
                current_deb_key->sphere_offset = current_deb_key->sphere_next;
            }
            current_deb_key->sphere_next_emit = nextemit + debinfo->etime / (float)debinfo->numspheres;
        }
    }
}

/* Starts (or tops up) the effect of `type` at `pos` for one frame: finds or allocates an
 * effect key whose chunks have room for the particles due in [whichtime, whichtime +
 * timeincrement), takes the chunks it lacks from the free lists, queues them for
 * drawing and for disposal, then has the effect's generator emit the particles. */
// FUNCTION: BIONICLE 0x4e5cd0
void AddVariableShotDebrisEffectTimed5(int type, NUVEC *pos, NUVEC *mom, NUVEC *emitmom, int partspersec, float timeincrement, NUMTX *emitrotmtx, NUMTX *rotmtx, unsigned short priority, int dynamic_priority) {
    debinftype *debinfo;
    uv1deb *deb;
    int i;
    int j;
    int chunks_needed;
    int new_total_chunks;
    DEBRIS_CHUNK_CONTROL *controlfound;
    int dkeyindex;
    debkeydatatype *dkey;
    int tnumdeb;
    float emitival;
    float nextemit;
    float whichtime;
    float endtime;
    int iterations;
    int index;
    float lastvspart;
    float emitdt;
    NUVEC4 pos4;
    NUVEC4 extent;

    if (render_debris_enabled != 0 && type != -1 && type != 0 && type < EDPP_MAX_TYPES &&
        (debinfo = debtab[type]) != NULL && debinfo->disposallock == 0) {
        if (partspersec == -1) {
            partspersec = debinfo->partspersec;
        }
        if (partspersec >= 1) {
            if (debinfo->drawflag != 4) {
                pos4.x = pos->x;
                pos4.y = pos->y;
                pos4.z = pos->z;
                extent.x = extent.y = extent.z = 1.0f;
                if (!NuCameraClipTestExtentsAxisAligned(&pos4, &extent, debinfo->cutoff)) {
                    return;
                }
            }
            emitival = forced_debris_thinning != 0 ? SlowButSafeDiv(1.0f, SlowButSafeDiv((float)partspersec, debris_thinning_level)) : SlowButSafeDiv(1.0f, SlowButSafeDiv((float)partspersec, debinfo->maxthin < debris_thinning_level ? debinfo->maxthin : debris_thinning_level));
            if (emitrotmtx == NULL) {
                emitrotmtx = &numtx_identity;
            }
            if (rotmtx == NULL) {
                rotmtx = &numtx_identity;
            }
            if (debinfo->drawflag == 4) {
                index = 1;
                whichtime = panelglobaltime;
            } else {
                index = 0;
                whichtime = globaltime;
            }
            endtime = whichtime + timeincrement;
            lastvspart = (float)(int)SlowButSafeDiv(whichtime, emitival) * emitival;
            iterations = 0;
            j = 0;
            nextemit = lastvspart + emitival;
            while (nextemit <= endtime) {
                j++;
                if (j >= 100) {
                    break;
                }
                iterations++;
                nextemit += emitival;
            }
            if (iterations == 0) {
                return;
            }
            tnumdeb = (debinfo->numghosts + 1) * iterations;
            dkey = NULL;
            dkeyindex = -1;
            for (i = 0; i < 8; i++) {
                if (debinfo->variable_key[i] != -1) {
                    dkey = &debkeydata[debinfo->variable_key[i]];
                    if (debinfo->mat == 7) {
                        if (dkey->debcount + tnumdeb <= 0x180) {
                            dkeyindex = i;
                            break;
                        }
                    } else if (dkey->debcount + tnumdeb <= 0x400) {
                        dkeyindex = i;
                        break;
                    }
                } else if (freedebkeyptr < maxdebkeys) {
                    dkey = &debkeydata[debinfo->variable_key[i] = DebAlloc()];
                    dkey->type = type;
                    dkey->instances = 0;
                    dkey->genptr = gensorttab[debinfo->gensort];
                    dkey->gencode = gencodetab[debinfo->gencode];
                    dkey->rotmtx = *rotmtx;
                    dkey->rotmtx._30 = 0.0f;
                    dkey->rotmtx._31 = 0.0f;
                    dkey->rotmtx._32 = 0.0f;
                    DebrisEmitterPos(debinfo->variable_key[i], 0.0f, 0.0f, 0.0f);
                    dkey->priority = priority;
                    dkey->dynamic_priority = dynamic_priority;
                    dkeyindex = i;
                    break;
                }
            }
            if (dkey == NULL) {
                return;
            }
            if (debinfo->mat == 7) {
                /* The PS2's form: the sum is written in the test and again in the division (the
                 * PS2 reloads debcount for it); MSVC reads debcount once in each arm, as the
                 * original does (0x4e6022, 0x4e6238). */
                if (dkey->debcount + tnumdeb > dkey->count * 12) {
                    if (dkey->count < 0) {
                        dkey->count = 0;
                    }
                    new_total_chunks = (dkey->debcount + tnumdeb + 11) / 12;
                    chunks_needed = new_total_chunks - dkey->count;
                    if (freedebchkptrg + chunks_needed >= debrischunksglass) {
                        return;
                    }
                    if (new_total_chunks > 32) {
                        return;
                    }
                    for (i = 0; i < chunks_needed; i++) {
                        dkey->chunk[dkey->count].glass = freedebchunksglass[freedebchkptrg];
                        freedebchkptrg++;
                        for (j = 0; j < 12; j++) {
                            dkey->chunk[dkey->count].glass->debris[j].time = 0.0f;
                            dkey->chunk[dkey->count].glass->debris[j].etime = 32768.0f;
                        }
                        dkey->count++;
                    }
                    dkey->count = new_total_chunks;
                    LinkDmaParticalSets((int **)dkey->chunk, new_total_chunks);
                    if (new_total_chunks == chunks_needed) {
                        for (i = 0; i < debrischunksglass + debrischunks; i++) {
                            if (ParticleChunkToRender[i].chunk.pointer == NULL) {
                                ParticleChunkToRender[i].chunk.pointer = dkey->chunk[0].pointer;
                                ParticleChunkToRender[i].debinfo = debinfo;
                                ParticleChunkToRender[i].debdata = dkey;
                                ParticleChunkToRender[i].priority = priority;
                                AddChunkToRenderStack(&ParticleChunkToRender[i],
                                                      &ParticleChunkRenderStack[debinfo->drawflag]);
                                break;
                            }
                        }
                    }
                }
            } else {
                if (dkey->debcount + tnumdeb > dkey->count * 32) {
                    if (dkey->count < 0) {
                        dkey->count = 0;
                    }
                    new_total_chunks = (dkey->debcount + tnumdeb + 31) / 32;
                    chunks_needed = new_total_chunks - dkey->count;
                    if (freedebchkptr + chunks_needed >= debrischunks) {
                        return;
                    }
                    if (new_total_chunks > 32) {
                        return;
                    }
                    for (i = 0; i < chunks_needed; i++) {
                        dkey->chunk[dkey->count].normal = freedebchunks[freedebchkptr];
                        freedebchkptr++;
                        for (j = 0; j < 32; j++) {
                            dkey->chunk[dkey->count].normal->debris[j].time = 0.0f;
                            dkey->chunk[dkey->count].normal->debris[j].etime = 32768.0f;
                        }
                        dkey->count++;
                    }
                    dkey->count = new_total_chunks;
                    LinkDmaParticalSets((int **)dkey->chunk, new_total_chunks);
                    if (new_total_chunks == chunks_needed) {
                        for (i = 0; i < debrischunksglass + debrischunks; i++) {
                            if (ParticleChunkToRender[i].chunk.pointer == NULL) {
                                ParticleChunkToRender[i].chunk.pointer = dkey->chunk[0].pointer;
                                ParticleChunkToRender[i].debinfo = debinfo;
                                ParticleChunkToRender[i].debdata = dkey;
                                ParticleChunkToRender[i].priority = priority;
                                AddChunkToRenderStack(&ParticleChunkToRender[i],
                                                      &ParticleChunkRenderStack[debinfo->drawflag]);
                                break;
                            }
                        }
                    }
                }
            }
            dkey->debcount += tnumdeb;
            if (NULL != mom) {
                dkey->toffmx = mom->x;
                dkey->toffmy = mom->y;
                dkey->toffmz = mom->z;
            } else {
                dkey->toffmx = 0.0f;
                dkey->toffmy = 0.0f;
                dkey->toffmz = 0.0f;
            }
            DebrisEmitterOrientationMtx(debinfo->variable_key[dkeyindex], emitrotmtx);
            dkey->lastpart = lastvspart;
            nextemit = lastvspart + emitival;
            iterations = 0;
            if (nextemit <= endtime) {
                do {
                    iterations++;
                    if (iterations >= 100) {
                        break;
                    }
                    if (emitmom != NULL) {
                        emitdt = nextemit - endtime;
                        NuVecAddScale((NUVEC *)&dkey->toffx, pos, emitmom, emitdt);
                    } else {
                        /* x, y, z in the original's order (0x4e65c2-0x4e65d6): each read of pos
                         * comes before the next store to dkey. */
                        dkey->toffx = pos->x;
                        dkey->toffy = pos->y;
                        dkey->toffz = pos->z;
                    }
                    dkey->ontime = nextemit;
                    deb = dkey->genptr(dkey, debinfo, nextemit);
                    if (debinfo->numspheres != 0 && iterations == 1 && deb != NULL) {
                        DebrisProcessSpheres(deb, nextemit, debinfo, dkey, 1);
                    }
                    nextemit = emitival + dkey->lastpart;
                } while (nextemit <= endtime);
            }
            if (dkey->disposed < dkey->count) {
                for (i = dkey->disposed; i < dkey->count; i++) {
                    if (freechunkcontrolsptr < (debrischunksglass + debrischunks) * 2) {
                        freechunkcontrols[freechunkcontrolsptr]->chunk.pointer = dkey->chunk[i].pointer;
                        freechunkcontrols[freechunkcontrolsptr]->time =
                            (float)debinfo->numghosts * debinfo->ghosttime + debinfo->etime + whichtime;
                        freechunkcontrols[freechunkcontrolsptr]->action = 1;
                        freechunkcontrols[freechunkcontrolsptr]->owner = dkey;
                        AddChunkControlToStack(freechunkcontrols[freechunkcontrolsptr],
                                               &debris_chunk_control_stack[index]);
                        freechunkcontrolsptr++;
                        dkey->disposed++;
                    }
                }
            }
            if (dkey->disposed == dkey->count) {
                for (controlfound = debris_chunk_control_stack[index]; controlfound != NULL;
                     controlfound = controlfound->next) {
                    if (controlfound->chunk.pointer == dkey->chunk[dkey->count - 1].pointer) {
                        RemoveChunkControlFromStack(controlfound, &debris_chunk_control_stack[index]);
                        controlfound->time =
                            (float)debinfo->numghosts * debinfo->ghosttime + debinfo->etime + whichtime;
                        AddChunkControlToStack(controlfound, &debris_chunk_control_stack[index]);
                        break;
                    }
                }
            }
            dkey->reqdebcount = dkey->debcount;
            dkey->reqcount = dkey->count;
        }
    }
}

/* The box (in the effect's own space) that the particles stay within, for clipping. The
 * original copies the matrices with the header-static NuMtxCopy (0x414140; tools/offsetmatch.py
 * maps calls to any copy of it to the original). */
// FUNCTION: BIONICLE 0x4e68f0
void DebrisDrawCalculateClipBoxes(debinftype *dt, debkeydatatype *dk) {
    NUMTX mtx;
    NUVEC minvec;
    NUVEC maxvec;
    float temp;

    NuMtxCopy(&mtx, &dk->rotmtx);
    NuMtxTranslate(&mtx, (NUVEC *)&dk->x);
    maxvec.x = (dt->ival_on_ran + dt->ival_on) * NuFabs(dt->start_velocity.x) + dt->variable_emit.x * dt->etime +
               dt->variable_start.x;
    maxvec.y = (dt->ival_on_ran + dt->ival_on) * NuFabs(dt->start_velocity.y) +
               (NuFabs(dt->emitmag) + dt->variable_emit.y) * dt->etime + dt->variable_start.y;
    maxvec.z = (dt->ival_on_ran + dt->ival_on) * NuFabs(dt->start_velocity.z) + dt->variable_emit.z * dt->etime +
               dt->variable_start.z;
    NuVecMtxRotate(&maxvec, &maxvec, &dk->emitrotmtx);
    if (maxvec.x < 0.0f) {
        maxvec.x = -maxvec.x;
    }
    if (maxvec.y < 0.0f) {
        maxvec.y = -maxvec.y;
    }
    if (maxvec.z < 0.0f) {
        maxvec.z = -maxvec.z;
    }
    temp = dt->maxsize * 0.0001f;
    maxvec.x += temp;
    maxvec.y += temp;
    maxvec.z += temp;
    maxvec.x += 0.2f;
    maxvec.y += 0.2f;
    maxvec.z += 0.2f;
    minvec.x = -maxvec.x;
    minvec.y = -maxvec.y;
    minvec.z = -maxvec.z;
    if (dt->grav > 0.0f) {
        temp = dt->etime;
        maxvec.y += (temp * temp) * dt->grav;
    } else if (dt->grav < 0.0f) {
        temp = dt->etime;
        minvec.y += (temp * temp) * dt->grav;
    }
    dk->cliprad = MAX(MAX(maxvec.x, maxvec.z), MAX(maxvec.y, -minvec.y));
    dk->clipminvec = minvec;
    dk->clipmaxvec = maxvec;
    NuMtxCopy(&dk->clipmtx, &mtx);
}

/* (name ours for the signature: the PS2 function of the same address is Timed3) */
// FUNCTION: BIONICLE 0x4e6800
void AddVariableShotDebrisEffectTimed3(int type, NUVEC *pos, NUVEC *mom, int partspersec, float timeincrement, NUMTX *emitrotmtx, NUMTX *rotmtx) {
    unsigned short priority;

    if (type >= 0 && debtab[type] != NULL) {
        switch (debtab[type]->mat) {
        case 2:
            priority = 50000;
            break;
        case 3:
            priority = 40000;
            break;
        case 7:
            priority = 20000;
            break;
        default:
            priority = 30000;
            break;
        }
        AddVariableShotDebrisEffectTimed5(type, pos, mom, NULL, partspersec, timeincrement, emitrotmtx, rotmtx,
                                          priority, 0);
    }
}

/* (PS2 name AddVariableShotDebrisEffectMtx3) */
// FUNCTION: BIONICLE 0x4e6870
void AddVariableShotDebrisEffectMtx3(int type, NUVEC *pos, NUVEC *mom, int numdeb, NUMTX *emitrotmtx, NUMTX *rotmtx) {
    unsigned short priority;

    if (type >= 0 && debtab[type] != NULL) {
        switch (debtab[type]->mat) {
        case 2:
            priority = 50000;
            break;
        case 3:
            priority = 40000;
            break;
        case 7:
            priority = 20000;
            break;
        default:
            priority = 30000;
            break;
        }
        AddVariableShotDebrisEffectTimed5(type, pos, mom, NULL, numdeb * 30, timeincrement, emitrotmtx, rotmtx,
                                          priority, 0);
    }
}

// FUNCTION: BIONICLE 0x4ea260
void DebrisOrientation(int key, short rotz, short roty) {
    if (key != -1) {
        NuMtxCopy(&debkeydata[key].rotmtx, &numtx_identity);
        DebrisMtxRotateZ(&debkeydata[key].rotmtx, rotz);
        DebrisMtxRotateY(&debkeydata[key].rotmtx, roty);
        debkeydata[key].cliprad = 0.0f;
    }
}

// FUNCTION: BIONICLE 0x4ea2c0
void DebrisEmitterOrientation(int key, short emitrotz, short emitroty, short emitrotx) {
    if (key != -1) {
        NuMtxCopy(&debkeydata[key].emitrotmtx, &numtx_identity);
        DebrisMtxRotateZ(&debkeydata[key].emitrotmtx, emitrotz);
        DebrisMtxRotateY(&debkeydata[key].emitrotmtx, emitroty);
        DebrisMtxRotateX(&debkeydata[key].emitrotmtx, emitrotx);
        debkeydata[key].cliprad = 0.0f;
    }
}

// FUNCTION: BIONICLE 0x4ea340
void AddVariableShotDebrisEffectTimed1(int type, NUVEC *pos, int partspersec, float timeincrement, short emitrotz, short emitroty, NUMTX *rotmtx) {
    NUMTX tmtx;

    NuMtxCopy(&tmtx, &numtx_identity);
    DebrisMtxRotateZ(&tmtx, emitrotz);
    DebrisMtxRotateY(&tmtx, emitroty);
    AddVariableShotDebrisEffectTimed3(type, pos, &nuvec_zero, partspersec, timeincrement, &tmtx, rotmtx);
}

// FUNCTION: BIONICLE 0x4ea3a0
void AddVariableShotDebrisEffect(int type, NUVEC *pos, int numdeb, short emitrotz, short emitroty) {
    NUMTX emitrotmtx;

    NuMtxCopy(&emitrotmtx, &numtx_identity);
    DebrisMtxRotateZ(&emitrotmtx, emitrotz);
    DebrisMtxRotateY(&emitrotmtx, emitroty);
    AddVariableShotDebrisEffectMtx3(type, pos, &nuvec_zero, numdeb, &emitrotmtx, NULL);
}

/* Runs the control actions that have come due on one clock (0: game, 1: panel): bounces
 * of particles off the reflection plane, returning chunks to the free lists, putting
 * them back into draw order and freeing effects whose last chunk is gone. */
// FUNCTION: BIONICLE 0x4e6bc0
void DebrisProcessControlChunks(int index) {
    float nexttime;
    int lp;
    uv1deb *deb;
    int i;
    debinftype *debinfo;
    DEBRIS_CHUNK_CONTROL *current_control;
    float whichtime;
    DEBRIS_CHUNK_CONTROL **current;

    current_control = debris_chunk_control_stack[index];
    whichtime = index == 1 ? panelglobaltime : globaltime;
    while (current_control != NULL && current_control->time <= whichtime) {
        debris_chunk_control_stack[index] = current_control->next;
        i = current_control->action;
        current_control->next = NULL;
        if (i == DEBRIS_CHUNK_CONTROL_DO_BOUNCEY) {
            float oldut;
            float newut;
            float quad1;
            float quad2;
            float a;

            debinfo = debtab[current_control->type];
            deb = &current_control->chunk.normal->debris[current_control->ivariable];
            a = debinfo->grav * current_control->fvariable * 2.0f;
            newut = a + deb->my;
            oldut = deb->my * current_control->fvariable;
            newut = -(newut * current_control->refbounce);
            a = newut - a;
            deb->my = a;
            newut = a * current_control->fvariable;
            a = deb->y - (newut - oldut);
            deb->y = a;
            if (SolveQuadratic(debinfo->grav, deb->my, a - current_control->refoff, &quad1, &quad2)) {
                if (MAX(quad1, quad2) < debinfo->etime) {
                    nexttime = MAX(quad1, quad2) - current_control->fvariable;
                    current_control->fvariable = MAX(quad1, quad2);
                    if (!(nexttime <= 0.02f)) {
                        current_control->time += nexttime;
                        goto add_to_stack;
                    }
                }
            }
            goto free_control;
        } else if (i == DEBRIS_CHUNK_CONTROL_DO_BOUNCEXZ) {
            float olddx;
            float newdx;
            float olddz;
            float newdz;
            NUVEC normal;
            float dotp;

            deb = &current_control->chunk.normal->debris[current_control->ivariable];
            normal.x = 1.0f;
            normal.y = 0.0f;
            normal.z = 0.0f;
            NuVecRotateY(&normal, &normal, current_control->refroty);
            dotp = normal.x * deb->mx + normal.z * deb->mz;
            dotp = -((current_control->refbounce + 1.0f) * dotp);
            olddx = deb->mx * current_control->fvariable;
            olddz = deb->mz * current_control->fvariable;
            deb->mx = dotp * normal.x + deb->mx;
            newdz = dotp * normal.z + deb->mz;
            deb->mz = newdz;
            newdx = deb->mx * current_control->fvariable;
            newdz = newdz * current_control->fvariable;
            deb->x = deb->x - (newdx - olddx);
            deb->z = deb->z - (newdz - olddz);
        free_control:
            freechunkcontrols[--freechunkcontrolsptr] = current_control;
            current_control->chunk.pointer = NULL;
        } else if (i == DEBRIS_CHUNK_CONTROL_RETURN_TO_STACK) {
            freedebchunks[--freedebchkptr] = current_control->chunk.normal;
            for (i = 0; i < 32; i++) {
                current_control->chunk.normal->debris[i].time = 10000000000.0f;
                current_control->chunk.normal->debris[i].etime = 128.0f;
            }
            freechunkcontrols[--freechunkcontrolsptr] = current_control;
            current_control->chunk.pointer = NULL;
        } else if (i == DEBRIS_CHUNK_CONTROL_RETURN_TO_STACK_GLASS) {
            freedebchunksglass[--freedebchkptrg] = current_control->chunk.glass;
            for (i = 0; i < 12; i++) {
                current_control->chunk.glass->debris[i].time = 10000000000.0f;
                current_control->chunk.glass->debris[i].etime = 128.0f;
            }
            freechunkcontrols[--freechunkcontrolsptr] = current_control;
            current_control->chunk.pointer = NULL;
        } else if (i == DEBRIS_CHUNK_CONTROL_SORT_DMA) {
            LinkDmaParticalSets((int **)current_control, 1);
            current_control->time += 0.1f;
            current_control->action = DEBRIS_CHUNK_CONTROL_RETURN_TO_STACK;
            AddChunkControlToStack(current_control, &debris_chunk_control_stack[index]);
        } else if (i == DEBRIS_CHUNK_CONTROL_SORT_DMA_GLASS) {
            LinkDmaParticalSets((int **)current_control, 1);
            current_control->time += 0.1f;
            current_control->action = DEBRIS_CHUNK_CONTROL_RETURN_TO_STACK_GLASS;
            AddChunkControlToStack(current_control, &debris_chunk_control_stack[index]);
        } else if (i == DEBRIS_CHUNK_CONTROL_FREE || i == DEBRIS_CHUNK_CONTROL_FREE_GLASS) {
            for (i = 0; i < debrischunks + debrischunksglass; i++) {
                if (ParticleChunkToRender[i].chunk.pointer == current_control->chunk.pointer) {
                    RemoveChunkFromRenderStack(&ParticleChunkToRender[i],
                                               &ParticleChunkRenderStack[ParticleChunkToRender[i].debinfo->drawflag]);
                    ParticleChunkToRender[i].chunk.pointer = NULL;
                    ParticleChunkToRender[i].debinfo = NULL;
                    ParticleChunkToRender[i].debdata = NULL;
                    break;
                }
            }
            current_control->time += 0.1f;
            if (current_control->action == DEBRIS_CHUNK_CONTROL_FREE) {
                current_control->action = DEBRIS_CHUNK_CONTROL_SORT_DMA;
            } else if (current_control->action == DEBRIS_CHUNK_CONTROL_FREE_GLASS) {
                current_control->action = DEBRIS_CHUNK_CONTROL_SORT_DMA_GLASS;
            }
        add_to_stack:
            AddChunkControlToStack(current_control, &debris_chunk_control_stack[index]);
        } else if (i == DEBRIS_CHUNK_CONTROL_FREE_AND_UNLINK) {
            debinfo = debtab[current_control->owner->type];
            lp = 0;
            for (i = 0; i < current_control->owner->count; i++) {
                if (current_control->owner->chunk[i].pointer == current_control->chunk.pointer) {
                    lp = i;
                    break;
                }
            }
            for (i = lp; i < current_control->owner->count - 1; i++) {
                current_control->owner->chunk[i].pointer = current_control->owner->chunk[i + 1].pointer;
            }
            current_control->owner->chunk[current_control->owner->count - 1].pointer = NULL;
            current_control->owner->count--;
            current_control->owner->reqcount--;
            current_control->owner->disposed--;
            if (current_control->owner->count > 0) {
                if (debinfo->mat == 7) {
                    current_control->owner->debcount -= 12;
                    current_control->owner->reqdebcount -= 12;
                    i = (lp + 1) * 12;
                    if (current_control->owner->pointer > i) {
                        current_control->owner->pointer -= 12;
                    }
                } else {
                    current_control->owner->debcount -= 32;
                    current_control->owner->reqdebcount -= 32;
                    i = (lp + 1) * 32;
                    if (current_control->owner->pointer > i) {
                        current_control->owner->pointer -= 32;
                    }
                }
            } else {
                current_control->owner->debcount = 0;
                current_control->owner->reqdebcount = 0;
            }
            if (current_control->owner->count > 0) {
                LinkDmaParticalSets((int **)current_control->owner->chunk, current_control->owner->count);
            } else {
                for (i = 0; i < 8; i++) {
                    if (debinfo->variable_key[i] != -1 &&
                        &debkeydata[debinfo->variable_key[i]] == current_control->owner) {
                        current_control->owner->type = 0;
                        current_control->owner->index = -1;
                        freedebkeys[--freedebkeyptr] = debinfo->variable_key[i];
                        debinfo->variable_key[i] = -1;
                    }
                }
                current_control->owner->chunk[0].pointer = NULL;
            }
            if (lp == 0) {
                for (i = 0; i < debrischunks + debrischunksglass; i++) {
                    if (ParticleChunkToRender[i].chunk.pointer != current_control->chunk.pointer) {
                        continue;
                    }
                    ParticleChunkToRender[i].chunk.pointer = current_control->owner->chunk[0].pointer;
                    if (current_control->owner->count == 0) {
                        RemoveChunkFromRenderStack(&ParticleChunkToRender[i],
                                                   &ParticleChunkRenderStack[debinfo->drawflag]);
                        ParticleChunkToRender[i].debinfo = NULL;
                        ParticleChunkToRender[i].debdata = NULL;
                    }
                    break;
                }
            }
            nexttime = current_control->time + 0.1f;
            current_control->time = nexttime;
            current_control->action = debinfo->mat == 7 ? DEBRIS_CHUNK_CONTROL_SORT_DMA_GLASS
                                                        : DEBRIS_CHUNK_CONTROL_SORT_DMA;
            current = &debris_chunk_control_stack[index];
            while (*current != NULL && current_control->time > (*current)->time) {
                current = &(*current)->next;
            }
            current_control->next = *current;
            *current = current_control;
        }
        current_control = debris_chunk_control_stack[index];
    }
}

// FUNCTION: BIONICLE 0x4e73b0
void DebrisSetTimeIncrement(float ti) {
    timeincrement = ti;
}

/* Subtracts the 800 seconds the draw clock wrapped by from everything timed on it. */
// FUNCTION: BIONICLE 0x4e73c0
void DebrisTimeSlip(int whichtimer) {
    DEBRIS_CHUNK_CONTROL *control;
    int i;
    int j;
    int k;
    int glassflag;

    if (whichtimer == 0) {
        globaltime = renderglobaltime;
        for (control = debris_chunk_control_stack[0]; control != NULL; control = control->next) {
            control->time -= 800.0f;
        }
    } else if (whichtimer == 1) {
        panelglobaltime = renderpanelglobaltime;
        for (control = debris_chunk_control_stack[1]; control != NULL; control = control->next) {
            control->time -= 800.0f;
        }
    }
    for (i = 0; i < maxdebkeys; i++) {
        if ((debtab[debkeydata[i].type]->drawflag == 4 && whichtimer == 1) ||
            (debtab[debkeydata[i].type]->drawflag != 4 && whichtimer == 0)) {
            glassflag = debtab[debkeydata[i].type]->mat == 7;
            debkeydata[i].birth -= 800.0f;
            debkeydata[i].lastpart -= 800.0f;
            debkeydata[i].ontime -= 800.0f;
            debkeydata[i].prev_ontime -= 800.0f;
            debkeydata[i].offtime -= 800.0f;
            for (j = 0; j < 32; j++) {
                if (debkeydata[i].chunk[j].pointer != NULL) {
                    if (glassflag) {
                        for (k = 0; k < 12; k++) {
                            debkeydata[i].chunk[j].glass->debris[k].time -= 800.0f;
                        }
                    } else {
                        for (k = 0; k < 32; k++) {
                            debkeydata[i].chunk[j].normal->debris[k].time -= 800.0f;
                        }
                    }
                }
            }
        }
    }
    for (i = 1; i < EDPP_MAX_TYPES; i++) {
        if (debtab[i] != NULL) {
            if ((debtab[i]->drawflag == 4 && whichtimer == 1) || (debtab[i]->drawflag != 4 && whichtimer == 0)) {
                debtab[i]->timeused -= 800.0f;
                if (debtab[i]->DmaDebTypePointer != NULL) {
                    ((PartHeader *)debtab[i]->DmaDebTypePointer)->grav -= 800.0f;
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4e77a0
void DebrisProcessTimeSlip(void) {
    if (globaltime - 1.0f > renderglobaltime) {
        DebrisTimeSlip(0);
    } else if (globaltime > 900.0f) {
        renderglobaltime -= 800.0f;
    }
    if (panelglobaltime - 1.0f > renderpanelglobaltime) {
        DebrisTimeSlip(1);
    } else if (panelglobaltime > 900.0f) {
        renderpanelglobaltime -= 800.0f;
    }
}

/* Hands back one idle DMA type per call. */
// FUNCTION: BIONICLE 0x4e7840
void DebrisCleanUpDmaDebTypeTables(void) {
    float whichtime;
    // GLOBAL: BIONICLE 0x6c6fe8
    static int count1 = 0;
    // GLOBAL: BIONICLE 0x608cf4
    static int count2 = 1;

    count1++;
    if (count1 > 5) {
        count1 = 0;
        if (debtab[count2] != NULL) {
            if (debtab[count2]->DmaDebTypePointer != NULL) {
                if (debtab[count2]->drawflag == 4) {
                    whichtime = panelglobaltime;
                } else {
                    whichtime = globaltime;
                }
                if (debtab[count2]->timeused + 5.0f < whichtime) {
                    DmaDebTypes[--freeDmaDebType] = debtab[count2]->DmaDebTypePointer;
                    debtab[count2]->DmaDebTypePointer = NULL;
                }
            }
        }
        count2++;
        if (count2 >= EDPP_MAX_TYPES) {
            count2 = 1;
        }
    }
}

/* Scales an effect type's sizes and emitter by `scale`. */
// FUNCTION: BIONICLE 0x4e7900
void DebrisReScale(int type, float scale) {
    int i;
    debinftype *dt;

    if (type >= 0 && type < EDPP_MAX_TYPES && debtab[type] != NULL) {
        dt = debtab[type];
        for (i = 0; i < 8; i++) {
            dt->wslot[i].w *= scale;
            dt->hslot[i].h *= scale;
        }
        dt->minsize *= scale;
        dt->maxsize *= scale;
        dt->emitmag *= scale;
        dt->grav *= scale;
        if (dt->gensort == 0 || dt->gensort == 8 || dt->gensort == 9 || dt->gensort == 10) {
            dt->variable_start.x *= scale;
            dt->variable_start.y *= scale;
            dt->variable_start.z *= scale;
            dt->variable_emit.x *= scale;
            dt->variable_emit.y *= scale;
            dt->variable_emit.z *= scale;
        } else if (dt->gensort == 6 || dt->gensort == 7 || dt->gensort == 11 || dt->gensort == 12) {
            dt->variable_start.x *= scale;
            dt->variable_emit.x *= scale;
        }
        dt->jibxamp *= scale;
        dt->jibyamp *= scale;
        GenericDebinfoDmaTypeUpdate(dt);
    }
}

// FUNCTION: BIONICLE 0x4e7b10
char *DebrisGetName(int type) {
    if (type >= 0 && type < EDPP_MAX_TYPES && debtab[type] != NULL) {
        return debtab[type]->id;
    }
    return NULL;
}

/* An effect type's cycle length: how long it runs, emitting and idle, at the longest. */
// FUNCTION: BIONICLE 0x4e7b30
float DebrisGetDuration(int type) {
    if (type >= 0 && type < EDPP_MAX_TYPES && debtab[type] != NULL) {
        return debtab[type]->ival_on + debtab[type]->ival_on_ran + debtab[type]->ival_off + debtab[type]->ival_off_ran;
    }
    return 0.0f;
}

/* Finds an effect type by name, preferring the given page, then the common pages 0 and 1
 * (when loaded), then any loaded page; never `ignoreid`. -1 when there is none. */
// FUNCTION: BIONICLE 0x4e7b70
int LookupDebrisEffectPageIgnore(char *name, char pageid, int ignoreid) {
    int i;

    if (name == NULL) {
        return -1;
    }
    if (pageid >= 0 && pageid < 8 && edpp_page_used[pageid] != 0) {
        for (i = 1; i < EDPP_MAX_TYPES; i++) {
            if (i != ignoreid && debtab[i] != NULL && debtab[i]->pageid == pageid &&
                NuStrICmp(debtab[i]->id, name) == 0) {
                return i;
            }
        }
    }
    for (i = 1; i < EDPP_MAX_TYPES; i++) {
        if (i != ignoreid && debtab[i] != NULL &&
            ((debtab[i]->pageid == 0 && edpp_page_used[0] != 0) ||
             (debtab[i]->pageid == 1 && edpp_page_used[1] != 0)) &&
            NuStrICmp(debtab[i]->id, name) == 0) {
            return i;
        }
    }
    for (i = 1; i < EDPP_MAX_TYPES; i++) {
        if (i != ignoreid && debtab[i] != NULL && edpp_page_used[debtab[i]->pageid] != 0 &&
            NuStrICmp(debtab[i]->id, name) == 0) {
            return i;
        }
    }
    return -1;
}

// FUNCTION: BIONICLE 0x4e7ca0
int LookupDebrisEffectPage(char *name, char pageid) {
    return LookupDebrisEffectPageIgnore(name, pageid, 0);
}

/* Like LookupDebrisEffectPageIgnore, but only the given page and the common pages. */
// FUNCTION: BIONICLE 0x4e7cc0
int LookupDebrisEffectPageOnly(char *name, char pageid) {
    int i;

    if (name == NULL) {
        return -1;
    }
    if (pageid >= 0 && pageid < 8 && edpp_page_used[pageid] != 0) {
        for (i = 1; i < EDPP_MAX_TYPES; i++) {
            if (debtab[i] != NULL && debtab[i]->pageid == pageid && NuStrICmp(debtab[i]->id, name) == 0) {
                return i;
            }
        }
    }
    for (i = 1; i < EDPP_MAX_TYPES; i++) {
        if (debtab[i] != NULL &&
            ((debtab[i]->pageid == 0 && edpp_page_used[0] != 0) ||
             (debtab[i]->pageid == 1 && edpp_page_used[1] != 0)) &&
            NuStrICmp(debtab[i]->id, name) == 0) {
            return i;
        }
    }
    return -1;
}

// FUNCTION: BIONICLE 0x4e7da0
int LookupDebrisEffect(char *name) {
    return LookupDebrisEffectPageIgnore(name, 0, 0);
}

// FUNCTION: BIONICLE 0x4e7dc0
void DebrisRegisterCutoffCameraVec(NUVEC *vec) {
    CutoffCameraVec = vec;
}

/* How far `pos` is from the cutoff camera, 0 when none is registered. */
// FUNCTION: BIONICLE 0x4e7dd0
__inline float CameraEmitterDistance(NUVEC *pos) {
    if (CutoffCameraVec == NULL) {
        return 0.0f;
    }
    return NuVecDist(pos, CutoffCameraVec, NULL);
}

/* Works out the glass texture's UV extent in its power-of-two surface and makes the
 * material the glass particles are drawn with, once. */
// FUNCTION: BIONICLE 0x4e7e00
void DebrisGlassInit(void) {
    float p2w;
    float p2h;

    if (debris_initialised == 0) {
        p2w = (float)NuPower2(nurndr_pixel_width);
        debrisu1 = ((float)nurndr_pixel_width - 1.0f) / p2w;
        p2h = (float)NuPower2(nurndr_pixel_height);
        debrisv1 = ((float)nurndr_pixel_height - 1.0f) / p2h;
        if (debris_copy_mtl == NULL) {
            debris_copy_mtl = NuMtlCreate(1);
            debris_copy_mtl->diffuse.r = 1.0f;
            debris_copy_mtl->diffuse.g = 1.0f;
            debris_copy_mtl->diffuse.b = 1.0f;
            debris_copy_mtl->alpha = 0.999f;
            debris_copy_mtl->attrib.alpha = 0;
            debris_copy_mtl->attrib.filter = 0;
            debris_copy_mtl->attrib.utc = 1;
            debris_copy_mtl->attrib.vtc = 1;
            debris_copy_mtl->attrib.cull = 2;
            debris_copy_mtl->attrib.zmode = 3;
            debris_copy_mtl->attrib.lighting = 2;
            debris_copy_mtl->attrib.colour = 1;
            debris_copy_mtl->tid = 1;
            NuMtlUpdate(debris_copy_mtl);
        }
        debris_initialised = 1;
    }
}

// FUNCTION: BIONICLE 0x4e7ee0
void DebrisSetSeed(unsigned int seed) {
    debrisseed = seed;
}

// FUNCTION: BIONICLE 0x4e7ef0
void DebrisSetThinningLevel(float level) {
    if (level > 1.0f) {
        debris_thinning_level = level;
    } else {
        debris_thinning_level = 1.0f;
    }
}

// FUNCTION: BIONICLE 0x4e7f20
void DebrisSetForcedThinning(int forced) {
    forced_debris_thinning = forced;
}

/* Emits a particle at a random point of the sphere (scaled by variable_start), flying out
 * with a random velocity, and its ghosts after it. */
// FUNCTION: BIONICLE 0x4e7f30
uv1deb *GenDebIndexSpheroid(debkeydatatype *current_deb_key, debinftype *debinfo, float emittime) {
    uv1deb *deb;
    uv1deb *newdeb;
    NUVEC vec;
    NUMTX mtx;
    int angy;
    int angz;
    int i;

    if (current_deb_key->pointer >= current_deb_key->debcount) {
        current_deb_key->pointer = 0;
    }
    deb = debinfo->mat == 7 ? &current_deb_key->chunk[current_deb_key->pointer / 12].glass->debris[current_deb_key->pointer % 12] : &current_deb_key->chunk[current_deb_key->pointer / 32].normal->debris[current_deb_key->pointer % 32];
    current_deb_key->pointer++;
    deb->time = emittime;
    current_deb_key->lastpart = emittime;
    deb->etime = 64.0f / debinfo->etime;
    vec.x = NuFsqrt(NuRandFloatSeeded(&debrisseed));
    vec.z = 0.0f;
    vec.y = 0.0f;
    angy = (int)(NuRandFloatSeeded(&debrisseed) * 65536.0f);
    angz = NuASin(NuRandFloatSeeded(&debrisseed) * 2.0f - 1.0f);
    NuVecRotateZ(&vec, &vec, angz);
    NuVecRotateY(&vec, &vec, angy);
    NuMtxCopy(&mtx, &numtx_identity);
    mtx._00 = debinfo->variable_start.x;
    mtx._11 = debinfo->variable_start.y;
    mtx._22 = debinfo->variable_start.z;
    NuVecMtxTransform(&vec, &vec, &mtx);
    NuVecMtxTransform(&vec, &vec, &current_deb_key->emitrotmtx);
    deb->x = vec.x;
    deb->y = vec.y;
    deb->z = vec.z;
    vec.x = NuRandFloatSeeded(&debrisseed) * debinfo->variable_emit.x * 2.0f - debinfo->variable_emit.x;
    vec.y = NuRandFloatSeeded(&debrisseed) * debinfo->variable_emit.y * 2.0f - debinfo->variable_emit.y + debinfo->emitmag;
    vec.z = NuRandFloatSeeded(&debrisseed) * debinfo->variable_emit.z * 2.0f - debinfo->variable_emit.z;
    NuVecMtxTransform(&vec, &vec, &current_deb_key->emitrotmtx);
    deb->mx = vec.x;
    deb->my = vec.y;
    deb->mz = vec.z;
    if (current_deb_key->gencode != NULL) {
        current_deb_key->gencode(current_deb_key, debinfo, deb);
    }
    deb->x = current_deb_key->toffx + deb->x;
    deb->y = current_deb_key->toffy + deb->y;
    deb->z = current_deb_key->toffz + deb->z;
    deb->mx = current_deb_key->toffmx + deb->mx;
    deb->my = current_deb_key->toffmy + deb->my;
    deb->mz = current_deb_key->toffmz + deb->mz;
    for (i = 0; i < debinfo->numghosts;) {
        if (current_deb_key->pointer >= current_deb_key->debcount) {
            current_deb_key->pointer = 0;
        }
        newdeb = debinfo->mat == 7 ? &current_deb_key->chunk[current_deb_key->pointer / 12].glass->debris[current_deb_key->pointer % 12] : &current_deb_key->chunk[current_deb_key->pointer / 32].normal->debris[current_deb_key->pointer % 32];
        current_deb_key->pointer++;
        *newdeb = *deb;
        newdeb->time = (float)(i + 1) * debinfo->ghosttime + newdeb->time;
        i++;
    }
    if (NULL == debinfo->DmaDebTypePointer) {
        GenericDebinfoDmaTypeUpdate(debinfo);
    }
    return deb;
}

/* Emits a particle that bounces off the reflection plane (y = refoff): queues the bounce
 * as a control for when it lands. */
// FUNCTION: BIONICLE 0x4e8250
uv1deb *GenDebIndexBounceY(debkeydatatype *current_deb_key, debinftype *debinfo, float emittime) {
    uv1deb *deb;
    uv1debdata *chunk;
    NUVEC vec;
    float quad1;
    float quad2;
    float whichtime;

    if (current_deb_key->pointer >= current_deb_key->debcount) {
        current_deb_key->pointer = 0;
    }
    if (debinfo->mat == 7) {
        return NULL;
    }
    chunk = current_deb_key->chunk[current_deb_key->pointer / 32].normal;
    deb = &chunk->debris[current_deb_key->pointer % 32];
    deb->time = emittime;
    current_deb_key->lastpart = emittime;
    deb->etime = 64.0f / debinfo->etime;
    vec.x = NuRandFloatSeeded(&debrisseed) * debinfo->variable_start.x * 2.0f - debinfo->variable_start.x;
    vec.y = NuRandFloatSeeded(&debrisseed) * debinfo->variable_start.y * 2.0f - debinfo->variable_start.y;
    vec.z = NuRandFloatSeeded(&debrisseed) * debinfo->variable_start.z * 2.0f - debinfo->variable_start.z;
    NuVecMtxTransform(&vec, &vec, &current_deb_key->emitrotmtx);
    deb->x = vec.x;
    deb->y = vec.y;
    deb->z = vec.z;
    vec.x = NuRandFloatSeeded(&debrisseed) * debinfo->variable_emit.x * 2.0f - debinfo->variable_emit.x;
    vec.y = NuRandFloatSeeded(&debrisseed) * debinfo->variable_emit.y * 2.0f - debinfo->variable_emit.y + debinfo->emitmag;
    vec.z = NuRandFloatSeeded(&debrisseed) * debinfo->variable_emit.z * 2.0f - debinfo->variable_emit.z;
    NuVecMtxTransform(&vec, &vec, &current_deb_key->emitrotmtx);
    deb->mx = vec.x;
    deb->my = vec.y;
    deb->mz = vec.z;
    if (SolveQuadratic(debinfo->grav, deb->my, deb->y - current_deb_key->refoff, &quad1, &quad2)) {
        if (MAX(quad1, quad2) > 0.0f) {
            if (MAX(quad1, quad2) < debinfo->etime && freechunkcontrolsptr < debrischunks + debrischunksglass) {
                freechunkcontrols[freechunkcontrolsptr]->chunk.normal = chunk;
                freechunkcontrols[freechunkcontrolsptr]->time = MAX(quad1, quad2) + emittime;
                freechunkcontrols[freechunkcontrolsptr]->action = DEBRIS_CHUNK_CONTROL_DO_BOUNCEY;
                freechunkcontrols[freechunkcontrolsptr]->owner = NULL;
                freechunkcontrols[freechunkcontrolsptr]->type = current_deb_key->type;
                freechunkcontrols[freechunkcontrolsptr]->refroty = 0;
                freechunkcontrols[freechunkcontrolsptr]->refrotz = 0;
                freechunkcontrols[freechunkcontrolsptr]->refoff = current_deb_key->refoff;
                freechunkcontrols[freechunkcontrolsptr]->refbounce = current_deb_key->refbounce;
                freechunkcontrols[freechunkcontrolsptr]->ivariable = current_deb_key->pointer % 32;
                freechunkcontrols[freechunkcontrolsptr]->fvariable = MAX(quad1, quad2);
                AddChunkControlToStack(freechunkcontrols[freechunkcontrolsptr], &debris_chunk_control_stack[0]);
                freechunkcontrolsptr++;
            }
        }
    }
    if (current_deb_key->gencode != NULL) {
        current_deb_key->gencode(current_deb_key, debinfo, deb);
    }
    current_deb_key->pointer++;
    deb->x = current_deb_key->toffx + deb->x;
    deb->y = current_deb_key->toffy + deb->y;
    deb->z = current_deb_key->toffz + deb->z;
    deb->mx = current_deb_key->toffmx + deb->mx;
    deb->my = current_deb_key->toffmy + deb->my;
    deb->mz = current_deb_key->toffmz + deb->mz;
    if (debinfo->DmaDebTypePointer == NULL) {
        GenericDebinfoDmaTypeUpdate(debinfo);
    }
    return deb;
}

/* Like GenDebIndexBounceY, but off a vertical plane (turned by refroty, refoff away). */
// FUNCTION: BIONICLE 0x4e8620
uv1deb *GenDebIndexBounceXZ(debkeydatatype *current_deb_key, debinftype *debinfo, float emittime) {
    uv1deb *deb;
    uv1debdata *chunk;
    NUVEC vec;
    NUVEC normal;
    NUVEC onplane;
    NUVEC endpos;
    NUVEC d0;
    NUVEC d1;
    float dot0;
    float dot1;
    float hit;

    normal.x = 1.0f;
    normal.y = 0.0f;
    normal.z = 0.0f;
    if (current_deb_key->pointer >= current_deb_key->debcount) {
        current_deb_key->pointer = 0;
    }
    if (debinfo->mat == 7) {
        return NULL;
    }
    chunk = current_deb_key->chunk[current_deb_key->pointer / 32].normal;
    deb = &chunk->debris[current_deb_key->pointer % 32];
    deb->time = emittime;
    current_deb_key->lastpart = emittime;
    deb->etime = 64.0f / debinfo->etime;
    vec.x = NuRandFloatSeeded(&debrisseed) * debinfo->variable_start.x * 2.0f - debinfo->variable_start.x;
    vec.y = NuRandFloatSeeded(&debrisseed) * debinfo->variable_start.y * 2.0f - debinfo->variable_start.y;
    vec.z = NuRandFloatSeeded(&debrisseed) * debinfo->variable_start.z * 2.0f - debinfo->variable_start.z;
    NuVecMtxTransform(&vec, &vec, &current_deb_key->emitrotmtx);
    deb->x = vec.x;
    deb->y = vec.y;
    deb->z = vec.z;
    vec.x = NuRandFloatSeeded(&debrisseed) * debinfo->variable_emit.x * 2.0f - debinfo->variable_emit.x;
    vec.y = NuRandFloatSeeded(&debrisseed) * debinfo->variable_emit.y * 2.0f - debinfo->variable_emit.y + debinfo->emitmag;
    vec.z = NuRandFloatSeeded(&debrisseed) * debinfo->variable_emit.z * 2.0f - debinfo->variable_emit.z;
    NuVecMtxTransform(&vec, &vec, &current_deb_key->emitrotmtx);
    deb->mx = vec.x;
    deb->my = vec.y;
    deb->mz = vec.z;
    NuVecRotateY(&normal, &normal, current_deb_key->refroty);
    NuVecScale(&onplane, &normal, current_deb_key->refoff);
    endpos.x = debinfo->etime * deb->mx + deb->x;
    endpos.y = 0.0f;
    endpos.z = deb->mz * debinfo->etime + deb->z;
    NuVecSub(&d0, &onplane, (NUVEC *)deb);
    NuVecSub(&d1, &onplane, &endpos);
    dot0 = d0.x * normal.x + d0.z * normal.z;
    dot1 = d1.x * normal.x + d1.z * normal.z;
    if ((dot0 < 0.0f && dot1 > 0.0f) || (dot0 > 0.0f && dot1 < 0.0f)) {
        hit = ((0.0f - dot0) / (dot1 - dot0)) * debinfo->etime;
        if (freechunkcontrolsptr < debrischunks + debrischunksglass) {
            freechunkcontrols[freechunkcontrolsptr]->chunk.normal = chunk;
            freechunkcontrols[freechunkcontrolsptr]->time = hit + emittime;
            freechunkcontrols[freechunkcontrolsptr]->action = DEBRIS_CHUNK_CONTROL_DO_BOUNCEXZ;
            freechunkcontrols[freechunkcontrolsptr]->owner = NULL;
            freechunkcontrols[freechunkcontrolsptr]->type = current_deb_key->type;
            freechunkcontrols[freechunkcontrolsptr]->refroty = current_deb_key->refroty;
            freechunkcontrols[freechunkcontrolsptr]->refrotz = 0;
            freechunkcontrols[freechunkcontrolsptr]->refoff = current_deb_key->refoff;
            freechunkcontrols[freechunkcontrolsptr]->refbounce = current_deb_key->refbounce;
            freechunkcontrols[freechunkcontrolsptr]->ivariable = current_deb_key->pointer % 32;
            freechunkcontrols[freechunkcontrolsptr]->fvariable = hit;
            AddChunkControlToStack(freechunkcontrols[freechunkcontrolsptr], &debris_chunk_control_stack[0]);
            freechunkcontrolsptr++;
        }
    }
    if (current_deb_key->gencode != NULL) {
        current_deb_key->gencode(current_deb_key, debinfo, deb);
    }
    current_deb_key->pointer++;
    deb->x = current_deb_key->toffx + deb->x;
    deb->y = current_deb_key->toffy + deb->y;
    deb->z = current_deb_key->toffz + deb->z;
    deb->mx = current_deb_key->toffmx + deb->mx;
    deb->my = current_deb_key->toffmy + deb->my;
    deb->mz = current_deb_key->toffmz + deb->mz;
    if (debinfo->DmaDebTypePointer == NULL) {
        GenericDebinfoDmaTypeUpdate(debinfo);
    }
    return deb;
}

/* Creates the debris materials: a copy of the alpha-blended texture with the given
 * attributes (the PS2 code repeats this inline for each). */
// FUNCTION: BIONICLE 0x4e8a50
void DebrisSetup2(VARIPTR *buffer, VARIPTR buffer_end, VARIPTR *trashbuffer, VARIPTR trashend, char *texturename, int numchunks, int numkeys, int numtypes) {
    int lp;
    int i;
    NUMTL *mtl;
    NUMTL *origmtl;
    NUMTL *mtl8;

    debrischunks = numchunks;
    maxdebkeys = numkeys;
    EDPP_MAX_TYPES = numtypes;
    Debris_Init = 1;
    NuRegisterEndFrameCallBackFn(DebrisProcessTimeSlip);
    if (trashbuffer == NULL) {
        trashbuffer = buffer;
    }
    buffer->intaddr = (buffer->intaddr + 15) & ~15;
    debris_chunk_controls = buffer->voidptr;
    buffer->intaddr += (debrischunksglass + debrischunks) * (int)(2 * sizeof(DEBRIS_CHUNK_CONTROL));
    freechunkcontrols = buffer->voidptr;
    buffer->intaddr += (debrischunksglass + debrischunks) * (int)(2 * sizeof(DEBRIS_CHUNK_CONTROL *));
    freedebchunks = buffer->voidptr;
    buffer->intaddr += debrischunks * (int)sizeof(uv1debdata *);
    freedebchunksglass = buffer->voidptr;
    buffer->intaddr += debrischunksglass * (int)sizeof(uv1debdatag *);
    ParticleChunkToRender = buffer->voidptr;
    buffer->intaddr = (buffer->intaddr + (debrischunksglass + debrischunks) * (int)sizeof(particlechunkrendertype) + 15) & ~15;
    debkeydata = buffer->voidptr;
    buffer->intaddr += maxdebkeys * (int)sizeof(debkeydatatype);
    freedebkeys = buffer->voidptr;
    buffer->intaddr += maxdebkeys * 2;
    effecttypes = buffer->voidptr;
    buffer->intaddr += EDPP_MAX_TYPES * (int)sizeof(debinftype);
    debtab = buffer->voidptr;
    buffer->intaddr += EDPP_MAX_TYPES * (int)sizeof(debinftype *);
    DmaDebTypes = buffer->voidptr;
    buffer->intaddr += EDPP_MAX_DMADEBTYPES * (int)sizeof(PartHeader *);
    spherecolldata = buffer->voidptr;
    buffer->intaddr += maxdebkeys * 8;
    toruscolldata = buffer->voidptr;
    buffer->intaddr += maxdebkeys * 8;
    memset(freedebkeys, 0, maxdebkeys * 2);
    memset(debkeydata, 0, maxdebkeys * (int)sizeof(debkeydatatype));
    memset(effecttypes, 0, EDPP_MAX_TYPES * (int)sizeof(debinftype));
    memset(debtab, 0, EDPP_MAX_TYPES * (int)sizeof(debinftype *));
    for (i = 0; i < maxdebkeys; i++) {
        spherecolldata[i].key = i;
        spherecolldata[i].flags = 3;
        toruscolldata[i].key = i;
        toruscolldata[i].flags = 3;
    }
    DEBRIS_NULLEFFECTTYPE(effecttypes, nulleffecttype);
    debtab[0] = effecttypes;
    numspherecolldata = maxdebkeys;
    numtoruscolldata = maxdebkeys;
    edpp_types_used = 1;
    DebMat[0] = CreateAlphaBlendTexture(buffer, buffer_end, texturename, 1, 2, 0x100, 0);
    origmtl = DebMat[0];
    if (DebMat[0] == NULL) {
        mtl = NULL;
    } else {
        mtl = NuMtlCreate(1);
        mtl->attrib.alpha = 0;
        mtl->attrib.filter = 0;
        mtl->attrib.utc = 1;
        mtl->attrib.vtc = 1;
        mtl->attrib.cull = 2;
        mtl->attrib.zmode = 3;
        mtl->diffuse.r = 1.0f;
        mtl->diffuse.g = 1.0f;
        mtl->diffuse.b = 1.0f;
        mtl->alpha = 0.999f;
        mtl->tid = origmtl->tid;
        mtl->sort_pri = origmtl->sort_pri;
        mtl->attrib.afail = 1;
        NuMtlUpdate(mtl);
    }
    DebMat[1] = mtl;
    DebMat[2] = CreateCopyMat(DebMat[0], 1, 1, 1, 1);
    DebMat[3] = CreateCopyMat(DebMat[0], 1, 3, 1, 1);
    origmtl = DebMat[0];
    if (DebMat[0] == NULL) {
        mtl = NULL;
    } else {
        mtl = NuMtlCreate(1);
        mtl->attrib.alpha = 1;
        mtl->attrib.filter = 1;
        mtl->attrib.utc = 1;
        mtl->attrib.vtc = 1;
        mtl->attrib.cull = 2;
        mtl->attrib.zmode = 1;
        mtl->diffuse.r = 1.0f;
        mtl->diffuse.g = 1.0f;
        mtl->diffuse.b = 1.0f;
        mtl->alpha = 0.999f;
        mtl->tid = origmtl->tid;
        mtl->sort_pri = origmtl->sort_pri;
        mtl->attrib.afail = 1;
        NuMtlUpdate(mtl);
    }
    DebMat[4] = mtl;
    origmtl = DebMat[0];
    if (DebMat[0] == NULL) {
        mtl = NULL;
    } else {
        mtl = NuMtlCreate(1);
        mtl->attrib.alpha = 2;
        mtl->attrib.filter = 1;
        mtl->attrib.utc = 1;
        mtl->attrib.vtc = 1;
        mtl->attrib.cull = 2;
        mtl->attrib.zmode = 1;
        mtl->diffuse.r = 1.0f;
        mtl->diffuse.g = 1.0f;
        mtl->diffuse.b = 1.0f;
        mtl->alpha = 0.999f;
        mtl->tid = origmtl->tid;
        mtl->sort_pri = origmtl->sort_pri;
        mtl->attrib.afail = 1;
        NuMtlUpdate(mtl);
    }
    DebMat[5] = mtl;
    origmtl = DebMat[0];
    if (DebMat[0] == NULL) {
        mtl = NULL;
    } else {
        mtl = NuMtlCreate(1);
        mtl->attrib.alpha = 0;
        mtl->attrib.filter = 1;
        mtl->attrib.utc = 1;
        mtl->attrib.vtc = 1;
        mtl->attrib.cull = 2;
        mtl->attrib.zmode = 0;
        mtl->diffuse.r = 1.0f;
        mtl->diffuse.g = 1.0f;
        mtl->diffuse.b = 1.0f;
        mtl->alpha = 0.999f;
        mtl->tid = origmtl->tid;
        mtl->sort_pri = origmtl->sort_pri;
        mtl->attrib.afail = 1;
        NuMtlUpdate(mtl);
    }
    DebMat[6] = mtl;
    DebMat[7] = NuMtlCreate(1);
    DebMat[7]->diffuse.r = 1.0f;
    DebMat[7]->diffuse.g = 1.0f;
    DebMat[7]->diffuse.b = 1.0f;
    DebMat[7]->attrib.cull = 2;
    DebMat[7]->attrib.zmode = 1;
    DebMat[7]->attrib.filter = 0;
    DebMat[7]->attrib.lighting = 2;
    DebMat[7]->attrib.colour = 1;
    DebMat[7]->attrib.utc = 1;
    DebMat[7]->attrib.vtc = 1;
    DebMat[7]->alpha = 0.999f;
    DebMat[7]->attrib.alpha = 1;
    DebMat[7]->attrib.afail = 1;
    DebMat[7]->tid = 1;
    DebMat[7]->sort_pri = 0x80;
    DebMat[7]->fxid = 0x82;
    NuMtlUpdate(DebMat[7]);
    origmtl = DebMat[0];
    if (DebMat[0] == NULL) {
        mtl8 = NULL;
    } else {
        mtl = NuMtlCreate(1);
        mtl->attrib.alpha = 6;
        mtl->attrib.filter = 1;
        mtl->attrib.utc = 1;
        mtl->attrib.vtc = 1;
        mtl->attrib.cull = 2;
        mtl->attrib.zmode = 0;
        mtl->diffuse.r = 1.0f;
        mtl->diffuse.g = 1.0f;
        mtl->diffuse.b = 1.0f;
        mtl->alpha = 0.999f;
        mtl->tid = origmtl->tid;
        mtl->sort_pri = origmtl->sort_pri;
        mtl->attrib.afail = 1;
        NuMtlUpdate(mtl);
        mtl8 = mtl;
    }
    DebMat[8] = mtl8;
    for (lp = 0; debtab[lp] != NULL; lp++) {
        if (debtab[lp]->rate == 0) {
            debtab[lp]->rate = 1;
        }
        debtab[lp]->uvanim = (float)((debtab[lp]->uw * 60) / debtab[lp]->rate);
        *(unsigned int *)&debtab[lp]->uvanim =
            (((debtab[lp]->frames - 1) * debtab[lp]->uw) & 0x3ff) + (*(unsigned int *)&debtab[lp]->uvanim & 0xfffff800);
        debtab[lp]->alpslot[0].a = debtab[lp]->alpslot[0].a / debtab[lp]->etime;
        debtab[lp]->u1 = debtab[lp]->u1 + 524288.0f;
        debtab[lp]->u2 = debtab[lp]->u2 + 524288.0f;
        debtab[lp]->v1 = debtab[lp]->v1 + 524288.0f;
        debtab[lp]->v2 = debtab[lp]->v2 + 524288.0f;
    }
    for (i = 0; i < EDPP_MAX_TYPES; i++) {
        effecttypes[i].DmaDebTypePointer = NULL;
    }
    freeDmaDebType = 0;
    DebrisTrashableSetup(trashbuffer, trashend, numchunks);
    for (i = 0; i < maxdebkeys; i++) {
        freedebkeys[i] = i;
    }
    for (i = 0; i < maxdebkeys; i++) {
        debkeydata[i].active = 0;
        debkeydata[i].pointer = 0;
        debkeydata[i].rotory = 0;
        debkeydata[i].rotorz = 0;
        debkeydata[i].instances = 0;
        debkeydata[i].type = 0;
        debkeydata[i].index = -1;
    }
}

// FUNCTION: BIONICLE 0x4e9220
void DebrisSetup(VARIPTR *buffer, VARIPTR buffer_end, char *texturename, int numchunks, int numkeys, int numtypes) {
    VARIPTR trashend;

    trashend.intaddr = -1;
    DebrisSetup2(buffer, buffer_end, buffer, trashend, texturename, numchunks, numkeys, numtypes);
}

/* Changes how many chunks an effect holds to `reqcount`: takes the chunks it lacks from
 * the free lists, or queues the surplus ones to be freed, keeping the render stack
 * entries in step. */
// FUNCTION: BIONICLE 0x4e9250
void DebReAlloc2(debkeydatatype *debkey) {
    debinftype *dt;
    int newchunksneeded;
    int i;
    int j;
    int panel;

    dt = debtab[debkey->type];
    newchunksneeded = debkey->reqcount - debkey->count;
    if (newchunksneeded == 0) {
        return;
    }
    if (newchunksneeded > 0) {
        if (dt->mat == 7) {
            if (freedebchkptrg + newchunksneeded >= debrischunksglass) {
                return;
            }
            for (i = 0; i < newchunksneeded; i++) {
                debkey->chunk[debkey->count + i].glass = freedebchunksglass[freedebchkptrg + i];
                for (j = 0; j < 12; j++) {
                    debkey->chunk[debkey->count + i].glass->debris[j].time = 0.0f;
                    debkey->chunk[debkey->count + i].glass->debris[j].etime = 32768.0f;
                }
            }
            if (debkey->count == 0) {
                for (i = 0; i < debrischunks + debrischunksglass; i++) {
                    if (ParticleChunkToRender[i].chunk.pointer == NULL) {
                        ParticleChunkToRender[i].chunk.pointer = debkey->chunk[0].pointer;
                        ParticleChunkToRender[i].debinfo = dt;
                        ParticleChunkToRender[i].debdata = debkey;
                        ParticleChunkToRender[i].priority = debkey->priority;
                        if (debkey->renderflag != 0) {
                            AddChunkToRenderStack(&ParticleChunkToRender[i], &ParticleChunkRenderStack[dt->drawflag]);
                        }
                        break;
                    }
                }
            }
            debkey->count += newchunksneeded;
            if (debkey->count == debkey->reqcount) {
                debkey->debcount = debkey->reqdebcount;
            } else {
                debkey->debcount += 12;
            }
            freedebchkptrg += newchunksneeded;
            LinkDmaParticalSets((int **)debkey->chunk, debkey->count);
        } else {
            if (freedebchkptr + newchunksneeded >= debrischunks) {
                return;
            }
            for (i = 0; i < newchunksneeded; i++) {
                debkey->chunk[debkey->count + i].normal = freedebchunks[freedebchkptr + i];
                for (j = 0; j < 32; j++) {
                    debkey->chunk[debkey->count + i].normal->debris[j].time = 0.0f;
                    debkey->chunk[debkey->count + i].normal->debris[j].etime = 32768.0f;
                }
            }
            if (debkey->count == 0) {
                for (i = 0; i < debrischunksglass + debrischunks; i++) {
                    if (ParticleChunkToRender[i].chunk.pointer == NULL) {
                        ParticleChunkToRender[i].chunk.pointer = debkey->chunk[0].pointer;
                        ParticleChunkToRender[i].debinfo = dt;
                        ParticleChunkToRender[i].debdata = debkey;
                        ParticleChunkToRender[i].priority = debkey->priority;
                        if (debkey->renderflag != 0) {
                            AddChunkToRenderStack(&ParticleChunkToRender[i], &ParticleChunkRenderStack[dt->drawflag]);
                        }
                        break;
                    }
                }
            }
            debkey->count += newchunksneeded;
            if (debkey->count == debkey->reqcount) {
                debkey->debcount = debkey->reqdebcount;
            } else {
                debkey->debcount += 32;
            }
            freedebchkptr += newchunksneeded;
            LinkDmaParticalSets((int **)debkey->chunk, debkey->count);
        }
    } else {
        if (freechunkcontrolsptr - newchunksneeded > (debrischunks + debrischunksglass) * 2) {
            return;
        }
        for (i = newchunksneeded; i < 0; i++) {
            freechunkcontrols[freechunkcontrolsptr]->chunk.pointer = debkey->chunk[debkey->count + i].pointer;
            if (dt->mat == 7) {
                freechunkcontrols[freechunkcontrolsptr]->action = DEBRIS_CHUNK_CONTROL_FREE_GLASS;
            } else {
                freechunkcontrols[freechunkcontrolsptr]->action = DEBRIS_CHUNK_CONTROL_FREE;
            }
            if (dt->drawflag == 4) {
                freechunkcontrols[freechunkcontrolsptr]->time =
                    (float)debtab[debkey->type]->numghosts * debtab[debkey->type]->ghosttime +
                    debtab[debkey->type]->etime + panelglobaltime;
                panel = 1;
            } else {
                freechunkcontrols[freechunkcontrolsptr]->time =
                    (float)debtab[debkey->type]->numghosts * debtab[debkey->type]->ghosttime +
                    debtab[debkey->type]->etime + globaltime;
                panel = 0;
            }
            AddChunkControlToStack(freechunkcontrols[freechunkcontrolsptr], &debris_chunk_control_stack[panel]);
            freechunkcontrolsptr++;
        }
        if (newchunksneeded == -debkey->count) {
            for (i = 0; i < debrischunks + debrischunksglass; i++) {
                if (ParticleChunkToRender[i].chunk.pointer == debkey->chunk[0].pointer) {
                    ParticleChunkToRender[i].debinfo = debtab[debkey->type];
                    ParticleChunkToRender[i].debdata = NULL;
                    ParticleChunkToRender[i].rotmtx = debkey->rotmtx;
                    ParticleChunkToRender[i].x = debkey->x;
                    ParticleChunkToRender[i].y = debkey->y;
                    ParticleChunkToRender[i].z = debkey->z;
                    ParticleChunkToRender[i].priority = debkey->priority;
                    break;
                }
            }
        } else {
            LinkDmaParticalSets((int **)&debkey->chunk[debkey->count + newchunksneeded], -newchunksneeded);
            for (i = 0; i < debrischunksglass + debrischunks; i++) {
                if (ParticleChunkToRender[i].chunk.pointer == NULL) {
                    ParticleChunkToRender[i].chunk.pointer = debkey->chunk[debkey->count + newchunksneeded].pointer;
                    ParticleChunkToRender[i].debinfo = debtab[debkey->type];
                    ParticleChunkToRender[i].debdata = NULL;
                    ParticleChunkToRender[i].rotmtx = debkey->rotmtx;
                    ParticleChunkToRender[i].x = debkey->x;
                    ParticleChunkToRender[i].y = debkey->y;
                    ParticleChunkToRender[i].z = debkey->z;
                    ParticleChunkToRender[i].priority = debkey->priority;
                    if (debkey->renderflag != 0) {
                        AddChunkToRenderStack(&ParticleChunkToRender[i],
                                              &ParticleChunkRenderStack[debtab[debkey->type]->drawflag]);
                    }
                    break;
                }
            }
        }
        for (i = newchunksneeded; i < 0; i++) {
            debkey->chunk[debkey->count + i].pointer = NULL;
        }
        debkey->count = debkey->reqcount;
        debkey->debcount = debkey->reqdebcount;
        if (debkey->reqdebcount == 0) {
            return;
        }
        LinkDmaParticalSets((int **)debkey->chunk, debkey->reqcount);
    }
}

/* Sets how many particles an effect keeps room for, and has the chunks it lacks allocated. */
// FUNCTION: BIONICLE 0x4e9b20
void DebReAlloc(debkeydatatype *debkey, int newdebcount) {
    debinftype *dt;

    dt = debtab[debkey->type];
    debkey->reqdebcount = newdebcount;
    if (dt->mat == 7) {
        debkey->reqcount = (newdebcount + 11) / 12;
    } else {
        debkey->reqcount = (newdebcount + 31) / 32;
    }
    if (debkey->reqcount > 32) {
        debkey->reqcount = 32;
        debkey->reqdebcount = dt->mat == 7 ? 384 : 1024;
    }
    if (debkey->reqcount == debkey->count) {
        debkey->debcount = debkey->reqdebcount;
        return;
    }
    if (debkey->reqcount != 0 && debkey->count == 0) {
        DebReAlloc2(debkey);
    }
}

/* Frees an effect: queues its chunks to be freed once their particles have finished
 * (or, with no chunk left to draw, hands the last one's drawing over to the render
 * stack), and clears the caller's key. */
// FUNCTION: BIONICLE 0x4e9be0
void DebFree(int *key) {
    int i;
    int j;
    debinftype *dt;
    int isvariable;
    int index;
    DEBRIS_CHUNK_CONTROL *chunk;
    DEBRIS_CHUNK_CONTROL **current;
    debkeydatatype *effect;

    if (*key != -1 && debkeydata[*key].disposallock == 0) {
        debkeydata[*key].disposallock = 1;
        for (i = freedebkeyptr; i < maxdebkeys; i++) {
            if (freedebkeys[i] == *key) {
                debkeydata[*key].disposallock = 0;
                *key = -1;
                return;
            }
        }
        if (debkeydata[*key].type == 0) {
            debkeydata[*key].disposallock = 0;
            return;
        }
        dt = debtab[debkeydata[*key].type];
        if (debkeydata[*key].count != 0) {
            for (j = 0; j < debkeydata[*key].count; j++) {
                RemoveAnyChunkControls(debkeydata[*key].chunk[j].pointer);
                freechunkcontrols[freechunkcontrolsptr]->chunk.pointer = debkeydata[*key].chunk[j].pointer;
                if (dt->mat == 7) {
                    freechunkcontrols[freechunkcontrolsptr]->action = DEBRIS_CHUNK_CONTROL_FREE_GLASS;
                } else {
                    freechunkcontrols[freechunkcontrolsptr]->action = DEBRIS_CHUNK_CONTROL_FREE;
                }
                freechunkcontrols[freechunkcontrolsptr]->owner = NULL;
                if (dt->drawflag == 4) {
                    freechunkcontrols[freechunkcontrolsptr]->time =
                        (float)debtab[debkeydata[*key].type]->numghosts * debtab[debkeydata[*key].type]->ghosttime +
                        debtab[debkeydata[*key].type]->etime + panelglobaltime;
                    index = 1;
                } else {
                    freechunkcontrols[freechunkcontrolsptr]->time =
                        (float)debtab[debkeydata[*key].type]->numghosts * debtab[debkeydata[*key].type]->ghosttime +
                        debtab[debkeydata[*key].type]->etime + globaltime;
                    index = 0;
                }
                chunk = freechunkcontrols[freechunkcontrolsptr];
                current = &debris_chunk_control_stack[index];
                while (*current != NULL && chunk->time > (*current)->time) {
                    current = &(*current)->next;
                }
                chunk->next = *current;
                *current = chunk;
                freechunkcontrolsptr++;
            }
            for (i = 0; i < debrischunks + debrischunksglass; i++) {
                if (ParticleChunkToRender[i].chunk.pointer == debkeydata[*key].chunk[0].pointer) {
                    ParticleChunkToRender[i].debinfo = dt;
                    ParticleChunkToRender[i].debdata = NULL;
                    ParticleChunkToRender[i].rotmtx = debkeydata[*key].rotmtx;
                    ParticleChunkToRender[i].x = debkeydata[*key].x;
                    ParticleChunkToRender[i].y = debkeydata[*key].y;
                    ParticleChunkToRender[i].z = debkeydata[*key].z;
                    break;
                }
            }
        }
        isvariable = 0;
        for (j = 0; j < 8; j++) {
            if (dt->variable_key[j] == *key) {
                dt->variable_key[j] = -1;
                isvariable = 1;
            }
        }
        if (!isvariable) {
            effect = &debkeydata[*key];
            if (effect->prev == NULL) {
                debris_keystack = effect->next;
                if (debris_keystack != NULL) {
                    debris_keystack->prev = NULL;
                }
            } else {
                effect->prev->next = effect->next;
                if (effect->next != NULL) {
                    effect->next->prev = effect->prev;
                }
            }
            effect->prev = NULL;
            effect->next = NULL;
        }
        for (j = 0; j < debkeydata[*key].count; j++) {
            debkeydata[*key].chunk[j].pointer = NULL;
        }
        debkeydata[*key].count = 0;
        debkeydata[*key].type = 0;
        debkeydata[*key].index = -1;
        freedebkeys[--freedebkeyptr] = *key;
        debkeydata[*key].disposallock = 0;
        *key = -1;
    }
}

/* Frees an effect at once, with its chunks, and clears the caller's key. */
// FUNCTION: BIONICLE 0x4ea0a0
void DebFreeInstantly(int *key) {
    debinftype *debinfo;
    int i;
    int found;

    if (*key != -1 && debkeydata[*key].disposallock == 0) {
        debkeydata[*key].disposallock = 1;
        for (i = freedebkeyptr; i < maxdebkeys; i++) {
            if (freedebkeys[i] == *key) {
                debkeydata[*key].disposallock = 0;
                *key = -1;
                return;
            }
        }
        if (debkeydata[*key].type == 0) {
            debkeydata[*key].disposallock = 0;
            return;
        }
        debinfo = debtab[debkeydata[*key].type];
        DebFreeChunksInstantly(key);
        found = 0;
        for (i = 0; i < 8; i++) {
            if (debinfo->variable_key[i] == *key) {
                found = 1;
                debinfo->variable_key[i] = -1;
            }
        }
        if (!found) {
            RemoveDebrisEffectFromStack(&debkeydata[*key]);
        }
        debkeydata[*key].type = 0;
        debkeydata[*key].index = -1;
        freedebkeys[--freedebkeyptr] = *key;
        debkeydata[*key].disposallock = 0;
        *key = -1;
    }
}

// FUNCTION: BIONICLE 0x4ea200
void DebFreeAllCreatedEffects(void) {
    int j;
    int key;

    for (j = 0; j < maxdebkeys; j++) {
        if (debkeydata[j].type != 0 && debkeydata[j].created != 0) {
            key = j;
            DebFreeInstantly(&key);
        }
    }
}

/* Starts (or restarts) an effect at a position: sets a key up, with the sound and
 * collision-sphere bookkeeping its type needs. `*keyptr` is -1 for a new effect. */
// FUNCTION: BIONICLE 0x4ea3f0
void AddDebrisEffect(int *keyptr, int type, float x, float y, float z) {
    debinftype *debinfo;
    int i;
    int key;
    int newkey;
    float whichtime;
    debkeydatatype *effect;

    newkey = 0;
    if (type != -1 && type != 0 && type < EDPP_MAX_TYPES && (debinfo = debtab[type]) != NULL &&
        debinfo->disposallock == 0) {
        if (*keyptr == -1) {
            *keyptr = DebAlloc();
            newkey = 1;
        }
        key = *keyptr;
        if (key != -1) {
            if (debinfo->drawflag == 4) {
                whichtime = panelglobaltime;
            } else {
                whichtime = globaltime;
            }
            debkeydata[key].type = type;
            debkeydata[key].active = 0;
            DebrisStartOffset(key, debinfo->ival_offset);
            debkeydata[key].genptr = gensorttab[debinfo->gensort];
            debkeydata[key].gencode = gencodetab[debinfo->gencode];
            debkeydata[key].instances = 0;
            debkeydata[key].rotory = 0;
            debkeydata[key].rotorz = 0;
            debkeydata[key].sphere_next = 0;
            debkeydata[key].sphere_next_emit = 0.0f;
            for (i = 0; i < debtab[type]->numspheres; i++) {
                debkeydata[key].spheres[i].t = -1.0f;
            }
            debkeydata[key].toffx = 0.0f;
            debkeydata[key].toffy = 0.0f;
            debkeydata[key].toffz = 0.0f;
            debkeydata[key].toffmx = 0.0f;
            debkeydata[key].toffmy = 0.0f;
            debkeydata[key].toffmz = 0.0f;
            debkeydata[key].emitmx = 0.0f;
            debkeydata[key].emitmy = 0.0f;
            debkeydata[key].emitmz = 0.0f;
            debkeydata[key].room_id = -1;
            debkeydata[key].detail_levels = 7;
            debkeydata[key].gscene = NULL;
            debkeydata[key].cliprad = 0.0f;
            debkeydata[key].camdist = 999999.0f;
            debkeydata[key].sounds = 0;
            debkeydata[key].birth = whichtime;
            debkeydata[key].created = 1;
            debkeydata[key].user_data.voidptr = NULL;
            if (debkeydata[key].offtime < whichtime) {
                debkeydata[key].lastpart = debkeydata[key].offtime;
            } else {
                debkeydata[key].lastpart = whichtime;
            }
            debkeydata[key].delay = 0;
            switch (debinfo->mat) {
            case 2:
                debkeydata[key].priority = 50000;
                break;
            case 3:
                debkeydata[key].priority = 40000;
                break;
            case 7:
                debkeydata[key].priority = 20000;
                break;
            default:
                debkeydata[key].priority = 30000;
                break;
            }
            for (i = 0; i < 4; i++) {
                debkeydata[key].sound_next[i] = 9999;
                if (debinfo->sounds[i].id != -1) {
                    if (debinfo->sounds[i].type == 4 || debinfo->sounds[i].type == 3) {
                        debkeydata[key].sound_next[i] = 1;
                    }
                    debkeydata[key].sounds = 1;
                }
            }
            DebrisEmitterPos(key, x, y, z);
            DebrisEmitterOrientation(key, 0, 0, 0);
            DebrisOrientation(key, 0, 0);
            DebrisReflectionOrientation(key, 0, 0, 0.0f, 0.9f);
            debkeydata[key].trigger_type = 0;
            debkeydata[key].trigger_id = -1;
            debkeydata[key].trigger_var = 0.0f;
            if (newkey) {
                effect = &debkeydata[key];
                if (debris_keystack != NULL) {
                    debris_keystack->prev = effect;
                }
                effect->next = debris_keystack;
                debris_keystack = effect;
            }
        }
    }
}

/* Emits an effect's particles for the `time` seconds before now, so that it starts out
 * already running. */
// FUNCTION: BIONICLE 0x4ea7d0
void DebrisPopulateInstance(int key, float time) {
    debkeydatatype *current_deb_key;
    debinftype *debinfo;
    uv1deb *deb;
    float localtime;
    float endtime;
    int iterations;
    float nextemit;
    float emitival;

    if (!(time < 0.0f) && key != -1) {
        current_deb_key = &debkeydata[key];
        debinfo = debtab[current_deb_key->type];
        if ((float)debinfo->partspersec != 0.0f) {
            if (time == 0.0f) {
                time = debinfo->etime;
            }
            if (debinfo->drawflag == 4) {
                endtime = panelglobaltime + timeincrement;
                localtime = panelglobaltime - time;
            } else {
                endtime = globaltime + timeincrement;
                localtime = globaltime - time;
            }
            if (current_deb_key->reqcount == 0) {
                if (forced_debris_thinning != 0) {
                    DebReAlloc(current_deb_key, (int)((float)debinfo->debnum / debris_thinning_level));
                } else {
                    DebReAlloc(current_deb_key,
                               (int)((float)debinfo->debnum / (debinfo->maxthin < debris_thinning_level
                                                                  ? debinfo->maxthin
                                                                  : debris_thinning_level)));
                }
            }
            current_deb_key->active = 1;
            if (current_deb_key->count > 0) {
                iterations = 0;
                if (forced_debris_thinning != 0) {
                    emitival = 1.0f / ((float)debinfo->partspersec / debris_thinning_level);
                } else {
                    emitival = 1.0f / ((float)debinfo->partspersec / (debinfo->maxthin < debris_thinning_level
                                                                         ? debinfo->maxthin
                                                                         : debris_thinning_level));
                }
                current_deb_key->lastpart = localtime;
                nextemit = emitival + localtime;
                while (nextemit < endtime) {
                    iterations++;
                    if (iterations >= 1000) {
                        break;
                    }
                    deb = current_deb_key->genptr(current_deb_key, debinfo, nextemit);
                    if (debinfo->numspheres != 0 && deb != NULL) {
                        DebrisProcessSpheres(deb, nextemit, debinfo, current_deb_key, 0);
                    }
                    nextemit = emitival + current_deb_key->lastpart;
                }
            }
        }
    }
}

/* Reacts to the object switches the effects are triggered by: starts the ones switched
 * on (with their sounds) and writes back the switch states that change. */
// FUNCTION: BIONICLE 0x4eaea0
void DebrisProcessTriggers(void) {
    debinftype *debinfo;
    debkeydatatype *current_deb_key;
    debkeydatatype *next_deb_key;
    int setswitch[32][2];
    int setswitchptr;
    int i;
    float timediff;
    float localsoundcutoff;
    float localvolmul;

    setswitchptr = -1;
    for (current_deb_key = debris_keystack; current_deb_key != NULL; current_deb_key = next_deb_key) {
        next_deb_key = current_deb_key->next;
        debinfo = debtab[current_deb_key->type];
        switch (current_deb_key->trigger_type) {
        case 1:
            if (current_deb_key->active != 2) {
                if (current_deb_key->trigger_id != -1) {
                    switch (object_switches[current_deb_key->trigger_id]) {
                    case 0:
                        current_deb_key->active = 0;
                        break;
                    case 1:
                        current_deb_key->active = 1;
                        break;
                    case 2:
                        setswitchptr = (setswitchptr + 1) & 0x1f;
                        setswitch[setswitchptr][1] = 3;
                        current_deb_key->active = 2;
                        setswitch[setswitchptr][0] = current_deb_key->trigger_id;
                        break;
                    case 3:
                        setswitchptr = (setswitchptr + 1) & 0x1f;
                        setswitch[setswitchptr][1] = 0;
                        setswitch[setswitchptr][0] = current_deb_key->trigger_id;
                        break;
                    case 4:
                        setswitchptr = (setswitchptr + 1) & 0x1f;
                        setswitch[setswitchptr][1] = 0;
                        current_deb_key->active = 2;
                        setswitch[setswitchptr][0] = current_deb_key->trigger_id;
                        break;
                    }
                }
                if (current_deb_key->active == 2) {
                    DebrisStartOffsetEx(current_deb_key, 0.0f);
                    current_deb_key->delay = 0;
                    timediff = current_deb_key->ontime - globaltime;
                    current_deb_key->ontime = current_deb_key->ontime - timediff;
                    current_deb_key->offtime = current_deb_key->offtime - timediff;
                    current_deb_key->lastpart = globaltime;
                    if (current_deb_key->sounds != 0) {
                        localvolmul = 0.0f;
                        current_deb_key->camdist = CameraEmitterDistance((NUVEC *)&current_deb_key->x);
                        if (debinfo->soundcutoff == 0.0f) {
                            if (debinfo->drawcutoff == 0.0f) {
                                localsoundcutoff = debinfo->cutoff;
                            } else {
                                localsoundcutoff = debinfo->drawcutoff;
                            }
                        } else {
                            localsoundcutoff = debinfo->soundcutoff;
                        }
                        if (current_deb_key->camdist < localsoundcutoff) {
                            for (i = 0; i < 4; i++) {
                                if (debinfo->sounds[i].id != -1) {
                                    SetSfxBit_On(debinfo->sounds[i].id);
                                }
                            }
                            localvolmul = (localsoundcutoff - current_deb_key->camdist) / localsoundcutoff;
                        }
                        if (current_deb_key->camdist < localsoundcutoff) {
                            for (i = 0; i < 4; i++) {
                                if (debinfo->sounds[i].id != -1 && debinfo->sounds[i].type == 1) {
                                    PlaySfxByIdEx(debinfo->sounds[i].id, (NUVEC *)&current_deb_key->x, localvolmul, 1.0f);
                                }
                            }
                        }
                    }
                }
            }
            break;
        }
    }
    for (i = 0; i <= setswitchptr; i++) {
        object_switches[setswitch[i][0]] = (unsigned char)setswitch[i][1];
    }
}

/* One frame of every running effect: switches them on and off by distance and group,
 * runs their on/off cycles and has them generate the particles that are due, with the
 * sounds that go with each step. */
// FUNCTION: BIONICLE 0x4eb150
void DebrisProcessGeneration(void) {
    debinftype *debinfo;
    debkeydatatype *current_deb_key;
    debkeydatatype *next_deb_key;
    uv1deb *deb;
    float localsoundcutoff;
    float whichtime;
    int iterations;
    int iterations2;
    float nextemit;
    float emitival;
    float timeoff;
    float birthoff;
    float localvolmul;
    int key;
    int i;

    for (current_deb_key = debris_keystack; current_deb_key != NULL; current_deb_key = next_deb_key) {
        next_deb_key = current_deb_key->next;
        debinfo = debtab[current_deb_key->type];
        iterations = 0;
        emitival = 0.0f;
        timeoff = 0.0f;
        localvolmul = 1.0f;
        if (debinfo->drawflag == 4) {
            whichtime = panelglobaltime;
        } else {
            whichtime = globaltime;
        }
        if (current_deb_key->delay != 0) {
            continue;
        }
        current_deb_key->camdist = CameraEmitterDistance((NUVEC *)&current_deb_key->x);
        if (current_deb_key->active != 0) {
            if ((current_deb_key->camdist < debinfo->cuton ||
                 (debinfo->cutoff > 0.0f && current_deb_key->camdist > debinfo->cutoff)) &&
                debinfo->repeatflag == 0 && debinfo->drawflag != 4) {
                current_deb_key->active = 0;
            }
            if (debris_render_group != 0 && current_deb_key->group_id != 0 &&
                current_deb_key->group_id != debris_render_group) {
                current_deb_key->active = 0;
            }
            if ((debris_detail_level & current_deb_key->detail_levels) == 0) {
                current_deb_key->active = 0;
            }
        }
        if (debinfo->soundcutoff == 0.0f) {
            if (debinfo->drawcutoff == 0.0f) {
                localsoundcutoff = debinfo->cutoff;
            } else {
                localsoundcutoff = debinfo->drawcutoff;
            }
        } else {
            localsoundcutoff = debinfo->soundcutoff;
        }
        if (current_deb_key->camdist < localsoundcutoff) {
            for (i = 0; i < 4; i++) {
                if (debinfo->sounds[i].id != -1) {
                    SetSfxBit_On(debinfo->sounds[i].id);
                }
            }
            localvolmul = (localsoundcutoff - current_deb_key->camdist) / localsoundcutoff;
        }
        if (current_deb_key->sounds != 0 && current_deb_key->active != 0 && current_deb_key->camdist < localsoundcutoff) {
            for (i = 0; i < 4; i++) {
                if (debinfo->sounds[i].id != -1 && debinfo->sounds[i].type == 4) {
                    PlaySfxByIdEx(debinfo->sounds[i].id, (NUVEC *)&current_deb_key->x, localvolmul, 1.0f);
                }
            }
        }
        if (current_deb_key->status == 0) {
            current_deb_key->active = 0;
        }
        if (current_deb_key->status == 2) {
            current_deb_key->active = 1;
        }
        if (current_deb_key->active != 0 && current_deb_key->reqcount == 0) {
            DebReAlloc(current_deb_key, debinfo->debnum);
            if (forced_debris_thinning != 0) {
                DebReAlloc(current_deb_key, (int)((float)debinfo->debnum / debris_thinning_level));
            } else {
                DebReAlloc(current_deb_key,
                           (int)((float)debinfo->debnum /
                                 (debinfo->maxthin < debris_thinning_level ? debinfo->maxthin : debris_thinning_level)));
            }
        }
        birthoff = whichtime - current_deb_key->birth;
        current_deb_key->toffx = birthoff * current_deb_key->emitmx;
        current_deb_key->toffy = birthoff * current_deb_key->emitmy;
        current_deb_key->toffz = birthoff * current_deb_key->emitmz;
        if ((float)debinfo->partspersec > 0.0f) {
            if (forced_debris_thinning != 0) {
                emitival = 1.0f / ((float)debinfo->partspersec / debris_thinning_level);
            } else {
                emitival = 1.0f / ((float)debinfo->partspersec /
                                   (debinfo->maxthin < debris_thinning_level ? debinfo->maxthin : debris_thinning_level));
            }
        }
        nextemit = emitival + current_deb_key->lastpart;
        if (nextemit < timeincrement + whichtime) {
            do {
                iterations++;
                if (iterations >= 100) {
                    break;
                }
                iterations2 = 0;
                if (nextemit > current_deb_key->offtime) {
                    do {
                        if (!(nextemit > current_deb_key->ontime)) {
                            break;
                        }
                        iterations2++;
                        if (iterations2 >= 100) {
                            break;
                        }
                        timeoff = 0.0f;
                        if (current_deb_key->ontime >= current_deb_key->offtime) {
                            current_deb_key->offtime =
                                NuRandFloatSeeded(&debrisseed) * debinfo->ival_on_ran + debinfo->ival_on +
                                current_deb_key->ontime;
                            if (current_deb_key->instances > 0 && --current_deb_key->instances == 0) {
                                key = current_deb_key->index;
                                DebFree(&key);
                                current_deb_key->sounds = 0;
                                nextemit = nextemit + 99999.0f;
                            }
                            if (current_deb_key->instances < 0 && ++current_deb_key->instances == 0) {
                                current_deb_key->status = 0;
                                current_deb_key->active = 0;
                            }
                            if (current_deb_key->sounds != 0 && current_deb_key->active != 0 &&
                                current_deb_key->camdist < localsoundcutoff) {
                                for (i = 0; i < 4; i++) {
                                    if (debinfo->sounds[i].id != -1 && debinfo->sounds[i].type == 1) {
                                        PlaySfxByIdEx(debinfo->sounds[i].id, (NUVEC *)&current_deb_key->x,
                                                      localvolmul, 1.0f);
                                    }
                                }
                            }
                        } else {
                            current_deb_key->prev_ontime = current_deb_key->ontime;
                            timeoff = NuRandFloatSeeded(&debrisseed) * debinfo->ival_off_ran + debinfo->ival_off;
                            current_deb_key->ontime = timeoff + current_deb_key->offtime;
                            if (current_deb_key->active == 2) {
                                current_deb_key->active = 0;
                            }
                            if (current_deb_key->sounds != 0 && current_deb_key->active != 0 &&
                                current_deb_key->camdist < localsoundcutoff) {
                                for (i = 0; i < 4; i++) {
                                    if (debinfo->sounds[i].id != -1 && debinfo->sounds[i].type == 2) {
                                        PlaySfxByIdEx(debinfo->sounds[i].id, (NUVEC *)&current_deb_key->x,
                                                      localvolmul, 1.0f);
                                    }
                                }
                            }
                        }
                    } while (nextemit > current_deb_key->offtime);
                }
                if (timeoff > 0.0f) {
                    nextemit = timeoff + nextemit;
                } else {
                    if (current_deb_key->count > 0 && current_deb_key->active != 0) {
                        deb = current_deb_key->genptr(current_deb_key, debinfo, nextemit);
                        if (debinfo->numspheres != 0 && iterations == 1 && deb != NULL) {
                            DebrisProcessSpheres(deb, nextemit, debinfo, current_deb_key, 0);
                        }
                        if (current_deb_key->sounds != 0 && current_deb_key->camdist < localsoundcutoff) {
                            for (i = 0; i < 4; i++) {
                                if (debinfo->sounds[i].id != -1 && debinfo->sounds[i].type == 3) {
                                    PlaySfxByIdEx(debinfo->sounds[i].id, (NUVEC *)&current_deb_key->x,
                                                  localvolmul, 1.0f);
                                }
                            }
                        }
                    }
                }
                current_deb_key->lastpart = nextemit;
                nextemit = emitival + nextemit;
            } while (nextemit < timeincrement + whichtime);
        }
        if (current_deb_key->active == 0) {
            if (current_deb_key->status != 0 && current_deb_key->trigger_id == -1 &&
                current_deb_key->camdist >= debinfo->cuton &&
                (debinfo->cutoff == 0.0f || current_deb_key->camdist <= debinfo->cutoff) &&
                (debris_render_group == 0 || current_deb_key->group_id == 0 ||
                 current_deb_key->group_id == debris_render_group) &&
                (debris_detail_level & current_deb_key->detail_levels) != 0) {
                current_deb_key->active = 1;
            }
            if (current_deb_key->active == 0 && current_deb_key->reqcount != 0) {
                DebReAlloc(current_deb_key, 0);
            }
        }
    }
}

/* Reallocates the chunks of every effect whose particle count has changed. (Name ours.) */
// FUNCTION: BIONICLE 0x4eb110
void DebrisReAllocPending(void) {
    debkeydatatype *debkey;
    debkeydatatype *next;

    for (debkey = debris_keystack; debkey != NULL; debkey = next) {
        next = debkey->next;
        if (debkey->reqdebcount != debkey->debcount) {
            DebReAlloc2(debkey);
        }
    }
}

/* One frame of the particle system: advances the clocks and runs the queued controls,
 * triggers, reallocations and the generation of new particles. */
// FUNCTION: BIONICLE 0x4eb8c0
void Debris(int pause) {
    if (render_debris_enabled != 0 && update_debris_enabled != 0) {
        panelglobaltime = timeincrement + panelglobaltime;
        renderpanelglobaltime = renderpanelglobaltime + timeincrement;
        DebrisProcessControlChunks(1);
        if (pause == 0) {
            globaltime = globaltime + timeincrement;
            globalframes++;
            renderglobaltime = renderglobaltime + timeincrement;
            DebrisCleanUpDmaDebTypeTables();
            DebrisProcessTriggers();
            DebrisReAllocPending();
            DebrisProcessGeneration();
            DebrisProcessControlChunks(0);
        }
    }
}

/* Draws the chunks in one render stack (which: the stack index, 4 for the panel). */
// FUNCTION: BIONICLE 0x4eaa20
void DebrisDraw(int pause, int which) {
    NUMTX mtx;
    int j;
    NUVEC tv;
    int drawflag;
    int varkeyflag;
    debinftype *dt;
    debkeydatatype *dk;
    int t;
    particlechunkrendertype *ChunkToRender;
    int renderedDebrisThisPass;
    float ltime;
    float dist;

    renderedDebrisThisPass = varkeyflag = 0;
    // STRING: BIONICLE 0x5dae30
    _NuTimeBarSlotBegin(0, 12, "deb");
    DebMat[7]->tid = debris_rt;
    ChunkToRender = ParticleChunkRenderStack[which];
    if (ChunkToRender != NULL) {
        do {
            if (ChunkToRender->chunk.pointer == NULL) {
                goto next_chunk;
            }
            dt = ChunkToRender->debinfo;
            dk = ChunkToRender->debdata;
            if (DebrisCutSceneMode != 0 && dt->csdisable != 0) {
                goto next_chunk;
            }
            if (DebrisSuspendDrawObjectSwitch != -1 && dk != NULL && dk->trigger_id == DebrisSuspendDrawObjectSwitch) {
                goto next_chunk;
            }
            if (dt->DmaDebTypePointer == NULL) {
                GenericDebinfoDmaTypeUpdate(dt);
                if (dt->DmaDebTypePointer == NULL) {
                    goto next_chunk;
                }
            }
            drawflag = 1;
            if (dk != NULL) {
                for (j = 0; j < 8; j++) {
                    if (dt->variable_key[j] != -1 && &debkeydata[dt->variable_key[j]] == dk) {
                        varkeyflag = 1;
                        goto keyed;
                    }
                }
                if (dt->drawcutoff > 0.0f && dt->repeatflag == 0 && dk->camdist > dt->drawcutoff) {
                    drawflag = 0;
                }
            keyed:
                if (dk->drawflag == 0) {
                    drawflag = 0;
                }
                if (which != 4) {
                    if (drawflag == 0) {
                        goto next_chunk;
                    }
                    if (dt->gensort == 0 && dt->repeatflag == 0 && varkeyflag == 0) {
                        if (dk->cliprad == 0.0f || *edbits_editor_enabled != 0) {
                            DebrisDrawCalculateClipBoxes(dt, dk);
                        }
                        if (edbits_editmode == 0 && dk->gscene != NULL && dk->room_id != -1 &&
                            NuPortalClipTest(dk->gscene, (NUVEC *)&dk->x, dk->cliprad, dk->room_id) == 0) {
                            drawflag = 0;
                        }
                        if (NuCameraClipTestExtents(&dk->clipminvec, &dk->clipmaxvec, &dk->clipmtx, 0.0f, 0) == 0) {
                            goto next_chunk;
                        }
                    }
                }
                if (drawflag == 0) {
                    goto next_chunk;
                }
                mtx._00 = dk->rotmtx._00;
                mtx._01 = dk->rotmtx._01;
                mtx._02 = dk->rotmtx._02;
                mtx._03 = dk->rotmtx._03;
                mtx._10 = dk->rotmtx._10;
                mtx._11 = dk->rotmtx._11;
                mtx._12 = dk->rotmtx._12;
                mtx._13 = dk->rotmtx._13;
                mtx._20 = dk->rotmtx._20;
                mtx._21 = dk->rotmtx._21;
                mtx._22 = dk->rotmtx._22;
                mtx._23 = dk->rotmtx._23;
                mtx._30 = dk->rotmtx._30;
                mtx._31 = dk->rotmtx._31;
                mtx._32 = dk->rotmtx._32;
                mtx._33 = dk->rotmtx._33;
                tv.x = dk->x;
                tv.y = dk->y;
                tv.z = dk->z;
            } else {
                if (dt->drawcutoff > 0.0f && dt->repeatflag == 0) {
                    if (CutoffCameraVec == NULL) {
                        dist = 0.0f;
                    } else {
                        dist = NuVecDist((NUVEC *)&ChunkToRender->x, CutoffCameraVec, NULL);
                    }
                    if (dist > dt->drawcutoff) {
                        goto next_chunk;
                    }
                }
                mtx = ChunkToRender->rotmtx;
                tv.x = ChunkToRender->x;
                tv.y = ChunkToRender->y;
                tv.z = ChunkToRender->z;
            }
            renderedDebrisThisPass = 1;
            NuMtxTranslate(&mtx, &tv);
            if (which == 4) {
                NuMtxMulVU0(&mtx, &mtx, NuCameraGetMtx());
                ltime = renderpanelglobaltime;
                dt->timeused = panelglobaltime;
            } else {
                ltime = renderglobaltime;
                dt->timeused = globaltime;
            }
            if (dt->mat == 7) {
                NuPartDrawChunk(ChunkToRender->chunk.pointer, (PartHeader *)ChunkToRender->debinfo->DmaDebTypePointer,
                                DebMat[ChunkToRender->debinfo->mat], ltime, &mtx, 4, dt->distortx, dt->distorty,
                                dt->cutoff, dt->camcutoff);
            } else if (dt->repeatflag != 0) {
                NuPartSetRepeatBox(&dt->repeatbox);
                NuPartDrawChunk(ChunkToRender->chunk.pointer, (PartHeader *)ChunkToRender->debinfo->DmaDebTypePointer,
                                DebMat[ChunkToRender->debinfo->mat], ltime, &mtx, 6, dt->distortx, dt->distorty,
                                dt->cutoff, dt->camcutoff);
            } else {
                NuPartDrawChunk(ChunkToRender->chunk.pointer, (PartHeader *)ChunkToRender->debinfo->DmaDebTypePointer,
                                DebMat[ChunkToRender->debinfo->mat], ltime, &mtx, 0, dt->distortx, dt->distorty,
                                dt->cutoff, dt->camcutoff);
            }
        next_chunk:
            ChunkToRender = ChunkToRender->next;
            varkeyflag = 0;
        } while (ChunkToRender != NULL);
        if (renderedDebrisThisPass) {
            debris_draw_toggle = debris_draw_toggle == 0;
        }
    }
    _NuTimeBarSlotEnd(0, 12);
}

int NuRndrBeginSceneEx(int hRT, int hZB, int use_ho);
void NuRndrEndSceneEx(int endflags);

/* Draws the panel debris stack into the debris render target (name ours). */
// FUNCTION: BIONICLE 0x4eb970
void DebrisRenderToTarget(void) {
    int reserve;

    if (debris_initialised) {
        reserve = ((int (*)(int))NuTexReserveEx)(((int (*)(int, int))NuTexTypeFlag)(debris_rt, 0));
        if (freedebchkptrg > 0) {
            NuPCEmptyFolded(1);
        }
        NuRndrBeginSceneEx(1, 2, 1);
        if (freedebchkptrg > 0) {
            DebrisDraw(0, 2);
        }
        NuEmptyFolded(reserve);
        NuRndrEndSceneEx(0);
        ((void (*)(void))NuTexUnReserveEx)();
    }
}

/* An effect's momentum, and the momentum added to each of its particles. */
__inline void DebrisEmitterMomentum(int key, float x, float y, float z) {
    if (key != -1) {
        debkeydata[key].emitmx = x;
        debkeydata[key].emitmy = y;
        debkeydata[key].emitmz = z;
    }
}

__inline void DebrisParticleMomentum(int key, float x, float y, float z) {
    if (key != -1) {
        debkeydata[key].toffmx = x;
        debkeydata[key].toffmy = y;
        debkeydata[key].toffmz = z;
    }
}

/* Starts a finite effect (one that plays `repeats` times) at a position, with the
 * sounds its type has, and sets its momentum. */
// FUNCTION: BIONICLE 0x4eb9e0
void AddFiniteShotDebrisEffect2(int *key, int type, NUVEC *pos, NUVEC *emitmom, NUVEC *ptlmom, int repeats) {
    float whichtime;
    float soundvol;
    float cutoff;
    float timediff;
    int i;
    float *dist;

    if (render_debris_enabled != 0) {
        AddDebrisEffect(key, type, pos->x, pos->y, pos->z);
        if (*key != -1) {
            debkeydata[*key].instances = repeats;
            if (debtab[type]->drawflag == 4) {
                whichtime = panelglobaltime;
            } else {
                whichtime = globaltime;
            }
            debkeydata[*key].delay = 0;
            timediff = debkeydata[*key].ontime - whichtime;
            debkeydata[*key].ontime = debkeydata[*key].ontime - timediff;
            debkeydata[*key].offtime = debkeydata[*key].offtime - timediff;
            debkeydata[*key].lastpart = debkeydata[*key].birth;
            debkeydata[*key].active = 1;
            debkeydata[*key].camdist = CameraEmitterDistance(pos);
            if (debkeydata[*key].sounds != 0) {
                soundvol = 0.0f;
                if (debtab[type]->soundcutoff == 0.0f) {
                    if (debtab[type]->drawcutoff == 0.0f) {
                        cutoff = debtab[type]->cutoff;
                    } else {
                        cutoff = debtab[type]->drawcutoff;
                    }
                } else {
                    cutoff = debtab[type]->soundcutoff;
                }
                dist = &debkeydata[*key].camdist;
                if (debkeydata[*key].camdist < cutoff) {
                    for (i = 0; i < 4; i++) {
                        if (debtab[type]->sounds[i].id != -1) {
                            SetSfxBit_On(debtab[type]->sounds[i].id);
                        }
                    }
                    dist = &debkeydata[*key].camdist;
                    soundvol = (cutoff - debkeydata[*key].camdist) / cutoff;
                }
                if (*dist < cutoff) {
                    for (i = 0; i < 4; i++) {
                        if (debtab[type]->sounds[i].id != -1 && debtab[type]->sounds[i].type == 1) {
                            PlaySfxByIdEx(debtab[type]->sounds[i].id, pos, soundvol, 1.0f);
                        }
                    }
                }
            }
            if (emitmom != NULL) {
                DebrisEmitterMomentum(*key, emitmom->x, emitmom->y, emitmom->z);
            }
            if (ptlmom != NULL) {
                DebrisParticleMomentum(*key, ptlmom->x, ptlmom->y, ptlmom->z);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4ebce0
void AddFiniteShotDebrisEffect(int *key, int type, NUVEC *pos, int repeats) {
    AddFiniteShotDebrisEffect2(key, type, pos, NULL, NULL, repeats);
}

#if BH_REPLAY
/* The replay harness (port/replay/state.cpp, docs/replay.md): the debris generator's state, for its state line. */
unsigned int *bh_replay_debris_seed(void) {
    return &debrisseed;
}
#endif
