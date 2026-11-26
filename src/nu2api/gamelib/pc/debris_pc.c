#include "debris.h"
#include "numath.h"

/* The PC version of gamelib/ps2/debris_ps.c (the PS2's draws through the VU1 and DMA):
 * the emitter's particle batch builder, in pieces. Names ours. */

/* A box the particles repeat in: its corner and its size. */
// GLOBAL: BIONICLE 0x35bbb20
NUVEC debris_box_origin;

// GLOBAL: BIONICLE 0x35bbb40
NUVEC debris_box_size;

/* The matrix the batch's particles are placed with. */
// GLOBAL: BIONICLE 0x9239b0
NUMTX debris_mtx;

/* Wraps a position into the box, so particles loop around the camera. */
// FUNCTION: BIONICLE 0x5335c0
void DebrisWrapPosition(NUVEC *pos) {
    float fx, fy, fz;

    pos->x = (pos->x - debris_box_origin.x) / debris_box_size.x;
    pos->y = (pos->y - debris_box_origin.y) / debris_box_size.y;
    pos->z = (pos->z - debris_box_origin.z) / debris_box_size.z;
    fx = pos->x - (float)((int)(pos->x + 65536.0f) - 0x10000);
    pos->x = fx;
    fy = pos->y - (float)((int)(pos->y + 65536.0f) - 0x10000);
    pos->y = fy;
    fz = pos->z - (float)((int)(pos->z + 65536.0f) - 0x10000);
    pos->z = fz;
    pos->x = fx * debris_box_size.x + debris_box_origin.x;
    pos->y = fy * debris_box_size.y + debris_box_origin.y;
    pos->z = fz * debris_box_size.z + debris_box_origin.z;
}

/* Transforms a point by the batch's matrix. */
// FUNCTION: BIONICLE 0x533fd0
void DebrisTransformPoint(NUVEC *out, NUVEC *in) {
    out->x = debris_mtx._10 * in->y + debris_mtx._00 * in->x + debris_mtx._20 * in->z + debris_mtx._30;
    out->y = debris_mtx._11 * in->y + debris_mtx._01 * in->x + debris_mtx._21 * in->z + debris_mtx._31;
    out->z = debris_mtx._12 * in->y + debris_mtx._02 * in->x + debris_mtx._22 * in->z + debris_mtx._32;
}
