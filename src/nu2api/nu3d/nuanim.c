#include "nuanim.h"

#include "nufile.h"
#include "nufloat.h"
#include "numtx.h"
#include "nuptrblock.h"
#include "nuvec.h"
#include "nuvu0.h"

/* Animation data: loading, time calculation and curve evaluation (PS2:
 * nu3d/nuanim.c), in PC order. */

// GLOBAL: BIONICLE 0x348c984
static float nu2api_paused;

/* Empty in the PC build. */
static void NuError(char *msg) {
}

/* Empty in the PC build. */
static void NuWarning(char *msg, char *arg) {
}

// GLOBAL: BIONICLE 0x348c988
static int isBitCountTable;

/* The number of set bits in each byte value. */
// GLOBAL: BIONICLE 0x35e9180
unsigned char BitCountTable[256];

/* A pointer saved relative to a file, moved by offset (NULL stays NULL). */
#define NUANIM_RELOC(p, offset) ((p) != NULL ? (void *)((int)(p) + (offset)) : NULL)

// FUNCTION: BIONICLE 0x546ee0
void buildBitCountTable(void) {
    int i;
    int j;

    for (i = 0; i < 256; i++) {
        BitCountTable[i] = 0;
        for (j = 0; j < 8; j++) {
            if ((i >> j) & 1) {
                BitCountTable[i]++;
            }
        }
    }
    isBitCountTable = 1;
}

// FUNCTION: BIONICLE 0x546f60
void NuAnimInit(int max_joints, VARIPTR *buff, VARIPTR buffend) {
    buildBitCountTable();
    NuAnimBuffInit(max_joints, buff, buffend);
}

/* Relocates version 2 data by address_offset (its curves, flags and each flagged
 * curve's arrays). 'ANI4'/'ANI5' data fixes itself up, against address_offset when
 * relocating or else its own address. */
// FUNCTION: BIONICLE 0x546f70
NUANIMDATA2 *NuAnimData2FixPtrs(NUANIMDATA2 *animdata, int address_offset, int RelocateFlag) {
    int i;
    int totncurves;
    NUANIMCURVE2 *curve;

    if (!isBitCountTable) {
        buildBitCountTable();
    }
    animdata = NUANIM_RELOC(animdata, address_offset);
    if (animdata != NULL) {
        if (*(int *)&animdata->_endframe >= 'ANI4' && *(int *)&animdata->_endframe <= 'ANI5') {
            if (RelocateFlag) {
                ANI_FixUpAddrs((ANI3_ANIMHEADER *)animdata, address_offset);
                return animdata;
            }
            ANI_FixUpAddrs((ANI3_ANIMHEADER *)animdata, (int)animdata);
            return animdata;
        }
        animdata->curves = NUANIM_RELOC(animdata->curves, address_offset);
        animdata->curveflags = NUANIM_RELOC(animdata->curveflags, address_offset);
        animdata->curvesetflags = NUANIM_RELOC(animdata->curvesetflags, address_offset);
        totncurves = animdata->_nnodes * animdata->ncurves;
        for (i = 0; i < totncurves; i++) {
            if (animdata->curveflags[i]) {
                curve = &animdata->curves[i];
                curve->data.curvedata = NUANIM_RELOC(curve->data.curvedata, address_offset);
                curve->data.curvedata->mask = NUANIM_RELOC(curve->data.curvedata->mask, address_offset);
                curve->data.curvedata->key_ixs =
                    NUANIM_RELOC(curve->data.curvedata->key_ixs, address_offset);
                curve->data.curvedata->key_array =
                    NUANIM_RELOC(curve->data.curvedata->key_array, address_offset);
            }
        }
    }
    return animdata;
}

/* Clamps a time to [1, end - 0.01] and splits it into 32-frame chunks. An end time of
 * exactly 1 pins every time to the first frame. */
// FUNCTION: BIONICLE 0x547080
void NuAnimDataCalcTime(NUANIMDATA *animdata, float time, NUANIMTIME *atime) {
    int frame;

    if (time >= animdata->time) {
        if (animdata->time == 1.0f) {
            atime->time = 1.0f;
            atime->chunk = 0;
            atime->time_byte = 0;
            atime->time_mask = 1;
            return;
        }
        atime->time = animdata->time - 0.01f;
    } else if (time < 1.0f) {
        atime->time = 1.0f;
    } else {
        atime->time = time;
    }
    atime->chunk = ((int)atime->time - 1) >> 5;
    if (atime->chunk >= animdata->nchunks) {
        atime->chunk = animdata->nchunks - 1;
    }
    atime->time_offset = atime->time - (atime->chunk << 5);
    frame = (int)NuFloor(atime->time_offset) - 1;
    atime->chunk_frame = frame;
    atime->time_byte = (unsigned char)(frame / 8);
    atime->time_mask = (unsigned char)((1 << (frame % 8 + 1)) - 1);
}

/* As NuAnimDataCalcTime; 'ANI4'/'ANI5' data only clamps the time to its frame count. */
// FUNCTION: BIONICLE 0x547170
void NuAnimData2CalcTime(NUANIMDATA2 *animdata, float time, NUANIMTIME *atime) {
    int frame;

    if (*(int *)&animdata->_endframe >= 'ANI4' && *(int *)&animdata->_endframe <= 'ANI5') {
        if (time < 1.0f) {
            atime->time = 1.0f;
        } else if (time >= (unsigned short)animdata->pad) {
            atime->time = (unsigned short)animdata->pad - 0.01f;
        } else {
            atime->time = time;
        }
        return;
    }
    if (time >= animdata->_endframe) {
        if (animdata->_endframe == 1.0f) {
            atime->time = 1.0f;
            atime->chunk = 0;
            atime->time_byte = 0;
            atime->time_mask = 1;
            return;
        }
        atime->time = animdata->_endframe - 0.01f;
    } else if (time < 1.0f) {
        atime->time = 1.0f;
    } else {
        atime->time = time;
    }
    atime->chunk = ((int)atime->time - 1) >> 5;
    if (atime->chunk >= animdata->nchunks) {
        atime->chunk = animdata->nchunks - 1;
    }
    atime->time_offset = atime->time - (atime->chunk << 5);
    frame = (int)NuFloor(atime->time_offset) - 1;
    atime->chunk_frame = frame;
    atime->time_byte = (unsigned char)(frame / 8);
    atime->time_mask = (unsigned char)((1 << (frame % 8 + 1)) - 1);
}

/* A curve's value at a time. The keys up to the time are counted from the curve's mask
 * bits (one per frame); the value is a Hermite spline between that key and the next,
 * or with flag 1 the key's value held (flag 2 snaps to the nearer key). */
// FUNCTION: BIONICLE 0x5472c0
float NuAnimCurveCalcVal2(NUANIMCURVE *animcurve, NUANIMTIME *atime) {
    NUANIMKEY *key;
    float dt;
    float r1;
    float r4;
    float time;
    int offset;

    offset = 0;
    switch (atime->time_byte) {
    case 0:
        offset = BitCountTable[((unsigned char *)&animcurve->mask)[0] & atime->time_mask];
        break;
    case 1:
        offset = BitCountTable[((unsigned char *)&animcurve->mask)[0]] +
                 BitCountTable[((unsigned char *)&animcurve->mask)[1] & atime->time_mask];
        break;
    case 2:
        offset = BitCountTable[((unsigned char *)&animcurve->mask)[0]] +
                 BitCountTable[((unsigned char *)&animcurve->mask)[1]] +
                 BitCountTable[((unsigned char *)&animcurve->mask)[2] & atime->time_mask];
        break;
    case 3:
        offset = BitCountTable[((unsigned char *)&animcurve->mask)[0]] +
                 BitCountTable[((unsigned char *)&animcurve->mask)[1]] +
                 BitCountTable[((unsigned char *)&animcurve->mask)[2]] +
                 BitCountTable[((unsigned char *)&animcurve->mask)[3] & atime->time_mask];
        break;
    }
    key = &animcurve->animkeys[offset - 1];
    if (animcurve->flags & 1) {
        if ((animcurve->flags & 2) && offset - 1 < animcurve->numkeys &&
            atime->time - key->time > key[1].time - atime->time) {
            return key[1].d;
        }
        return key->d;
    }
    time = (atime->time - key->time) * key->dtime;
    dt = key[1].time - key->time;
    r1 = key->c * dt;
    r4 = key[1].c * dt;
    return (((2.0f * (key->d - key[1].d) + r1 + r4) * time - 3.0f * (key->d - key[1].d) - 2.0f * r1 - r4) * time +
           r1) * time +
          key->d;
}

/* A packed curve's value at a time. Booleans are the frame's mask bit; otherwise the
 * keys up to the time are counted from the chunk's mask and the value interpolated
 * between that key and the next, in the curve's key format. Small and intermediate
 * keys are quantised against a header of scales (and a time scale). */
// FUNCTION: BIONICLE 0x5473e0
float NuAnimCurve2CalcValEx(NUANIMCURVE2 *animcurve, NUANIMTIME *atime, NUANIMKEYTYPES keytype) {
    unsigned int *mask;
    unsigned int chunk_start_ix;
    unsigned int offset;
    int frame;

    offset = 0;
    mask = &animcurve->data.curvedata->mask[atime->chunk];
    if (keytype == NUANIMKEYTYPE_BOOLEAN) {
        frame = (int)NuFloor(atime->time_offset) - 1;
        return (*mask >> frame) & 1;
    }
    switch (atime->time_byte) {
    case 0:
        offset = BitCountTable[((unsigned char *)mask)[0] & atime->time_mask];
        break;
    case 1:
        offset = BitCountTable[((unsigned char *)mask)[0]] +
                 BitCountTable[((unsigned char *)mask)[1] & atime->time_mask];
        break;
    case 2:
        offset = BitCountTable[((unsigned char *)mask)[0]] + BitCountTable[((unsigned char *)mask)[1]] +
                 BitCountTable[((unsigned char *)mask)[2] & atime->time_mask];
        break;
    case 3:
        offset = BitCountTable[((unsigned char *)mask)[0]] + BitCountTable[((unsigned char *)mask)[1]] +
                 BitCountTable[((unsigned char *)mask)[2]] +
                 BitCountTable[((unsigned char *)mask)[3] & atime->time_mask];
        break;
    }
    chunk_start_ix = animcurve->data.curvedata->key_ixs[atime->chunk];
    switch (keytype) {
    case NUANIMKEYTYPE_NONE:
        NuError("NuAnimCurve2CalcVal: should have already evaluated NUANIMKEYTYPE_NONE");
        break;
    case NUANIMKEYTYPE_BIG: {
        NUANIMKEYBIG *nextkey;
        NUANIMKEYBIG *key;
        float val;
        float dt;
        float r1;
        float r4;
        float time;

        key = &((NUANIMKEYBIG *)animcurve->data.curvedata->key_array)[chunk_start_ix + offset - 1];
        nextkey = key + 1;
        time = (atime->time - key->time) * key->dtime;
        dt = nextkey->time - key->time;
        r1 = key->grad * dt;
        r4 = nextkey->grad * dt;
        val = (((2.0f * (key->val - nextkey->val) + r1 + r4) * time - 3.0f * (key->val - nextkey->val) - 2.0f * r1 - r4) * time + r1) * time + key->val;
        return val;
    }
    case NUANIMKEYTYPE_INTERMEDIATE: {
        NUANIMKEYINTERMEDIATE *nextkey;
        NUANIMKEYINTERMEDIATE *key;
        float val;
        float dt;
        float r1;
        float r4;
        float time;
        float kv1;
        float kv2;
        float grad_scale;
        float value_range;
        float value_min;
        float dtime;
        float key_time;
        float nextkey_time;

        grad_scale = ((float *)animcurve->data.curvedata->key_array)[0];
        value_range = ((float *)animcurve->data.curvedata->key_array)[1];
        value_min = ((float *)animcurve->data.curvedata->key_array)[2];
        key = &((NUANIMKEYINTERMEDIATE *)animcurve->data.curvedata->key_array)[chunk_start_ix + offset + 2];
        nextkey = key + 1;
        key_time = key->time;
        nextkey_time = nextkey->time;
        dt = nextkey_time - key_time;
        r1 = key->grad * grad_scale * dt;
        r4 = nextkey->grad * grad_scale * dt;
        kv1 = key->val * value_range + value_min;
        kv2 = nextkey->val * value_range + value_min;
        dtime = 1.0f / dt;
        time = (atime->time - 1.0f - key_time) * dtime;
        val = (((2.0f * (kv1 - kv2) + r1 + r4) * time - 3.0f * (kv1 - kv2) - 2.0f * r1 - r4) * time + r1) * time + kv1;
        return val;
    }
    case NUANIMKEYTYPE_INTERMEDIATE_TIMESCALE: {
        NUANIMKEYSMALL *nextkey;
        NUANIMKEYSMALL *key;
        float val;
        float dt;
        float r1;
        float r4;
        float time;
        float kv1;
        float kv2;
        float grad_scale;
        float value_range;
        float value_min;
        float time_scale;
        float dtime;
        float key_time;
        float nextkey_time;

        key = &((NUANIMKEYSMALL *)animcurve->data.curvedata->key_array)[chunk_start_ix + offset + 3];
        nextkey = key + 1;
        grad_scale = ((float *)animcurve->data.curvedata->key_array)[0];
        value_range = ((float *)animcurve->data.curvedata->key_array)[1];
        value_min = ((float *)animcurve->data.curvedata->key_array)[2];
        time_scale = ((float *)animcurve->data.curvedata->key_array)[3];
        key_time = key->time * time_scale;
        nextkey_time = nextkey->time * time_scale;
        if (nextkey_time == key_time) {
            nextkey_time = key_time + 1.0f;
        }
        dt = nextkey_time - key_time;
        r1 = key->grad * grad_scale * dt;
        r4 = nextkey->grad * grad_scale * dt;
        kv1 = key->val * value_range + value_min;
        kv2 = nextkey->val * value_range + value_min;
        dtime = 1.0f / dt;
        time = (atime->time - 1.0f - key_time) * dtime;
        val = (((2.0f * (kv1 - kv2) + r1 + r4) * time - 3.0f * (kv1 - kv2) - 2.0f * r1 - r4) * time + r1) * time + kv1;
        return val;
    }
    case NUANIMKEYTYPE_SMALL: {
        NUANIMKEYSMALL *nextkey;
        NUANIMKEYSMALL *key;
        float val;
        float dt;
        float r1;
        float r4;
        float time;
        float kv1;
        float kv2;
        float grad_scale;
        float value_scale;
        float dtime;
        float key_time;

        key = &((NUANIMKEYSMALL *)animcurve->data.curvedata->key_array)[chunk_start_ix + offset + 1];
        nextkey = key + 1;
        key_time = key->time;
        dt = nextkey->time - key_time;
        dtime = dt == 0.0f ? 0.0f : 1.0f / dt;
        grad_scale = ((float *)animcurve->data.curvedata->key_array)[0];
        value_scale = ((float *)animcurve->data.curvedata->key_array)[1];
        r1 = key->grad * grad_scale * dt;
        r4 = nextkey->grad * grad_scale * dt;
        kv1 = key->val * value_scale;
        kv2 = nextkey->val * value_scale;
        time = (atime->time - 1.0f - key_time) * dtime;
        val = (((2.0f * (kv1 - kv2) + r1 + r4) * time - 3.0f * (kv1 - kv2) - 2.0f * r1 - r4) * time + r1) * time + kv1;
        return val;
    }
    case NUANIMKEYTYPE_INTEGER:
        return ((NUANIMKEYINTEGER *)animcurve->data.curvedata->key_array)[chunk_start_ix + offset - 1].val;
    case NUANIMKEYTYPE_BOOLEAN:
        NuError("NuAnimCurve2CalcVal: should have already evaluated NUANIMKEYTYPE_BOOLEAN");
        break;
    }
    return 0.0f;

}

/* Builds a joint's matrix T from packed curves plus the procedural offset: rotation
 * (with the offset's limits), the joint's orientation (flag 0x20), scale (into scale,
 * then by parentscale; flag 0x10 undoes the parent's scale) and translation. trans1
 * gets the curves' translation and loc_off where the locator ends up. Mirrored in z. */
// FUNCTION: BIONICLE 0x547840
void NuAnimCurve2SetApplyToJointTransLoc(NUANIMCURVE2 *animcurveset, char *curveflags, char curvesetflags, NUANIMTIME *atime, NUJOINTDATA *jointdata, NUVEC *scale, NUVEC *parentscale, NUMTX *T, NUJOINTANIM *offset, NUVEC *trans1, NUVEC *loc_off) {
    NUVEC t;
    NUVEC r;
    NUVEC lo;
    NUANGVEC rf;
    char procanim_flags;

    if (trans1 != NULL) {
        trans1->x = trans1->y = trans1->z = 0.0f;
    }
    if (loc_off != NULL) {
        loc_off->x = loc_off->y = loc_off->z = 0.0f;
    }
    if (offset != NULL) {
        procanim_flags = offset->flags;
    } else {
        procanim_flags = 0;
    }
    if ((curvesetflags & 1) || (procanim_flags & NUJOINTANIM_ROTATE)) {
        if (curvesetflags & 1) {
            if (curveflags[3] == 0) {
                r.x = animcurveset[3].data.constant;
            } else {
                r.x = NuAnimCurve2CalcValEx(&animcurveset[3], atime, curveflags[3]);
            }
            if (curveflags[4] == 0) {
                r.y = animcurveset[4].data.constant;
            } else {
                r.y = NuAnimCurve2CalcValEx(&animcurveset[4], atime, curveflags[4]);
            }
            if (curveflags[5] == 0) {
                r.z = animcurveset[5].data.constant;
            } else {
                r.z = NuAnimCurve2CalcValEx(&animcurveset[5], atime, curveflags[5]);
            }
        } else {
            r.x = r.y = r.z = 0.0f;
        }
        if (procanim_flags & NUJOINTANIM_ROTATE) {
            r.x += offset->rx;
            r.y += offset->ry;
            r.z += offset->rz;
            rf.x = r.x * 10430.378f;
            rf.y = r.y * 10430.378f;
            rf.z = r.z * 10430.378f;
            if (procanim_flags & NUJOINTANIM_APPLY_X_ROTATE_LIMITS) {
                rf.x &= 0xffff;
                if (rf.x >= 0x8000) {
                    rf.x -= 0x10000;
                }
                if (rf.x > offset->max_rx) {
                    rf.x = offset->max_rx;
                } else if (rf.x < offset->min_rx) {
                    rf.x = offset->min_rx;
                }
            }
            if (procanim_flags & NUJOINTANIM_APPLY_Y_ROTATE_LIMITS) {
                rf.y &= 0xffff;
                if (rf.y >= 0x8000) {
                    rf.y -= 0x10000;
                }
                if (rf.y > offset->max_ry) {
                    rf.y = offset->max_ry;
                } else if (rf.y < offset->min_ry) {
                    rf.y = offset->min_ry;
                }
            }
            if (procanim_flags & NUJOINTANIM_APPLY_Z_ROTATE_LIMITS) {
                rf.z &= 0xffff;
                if (rf.z >= 0x8000) {
                    rf.z -= 0x10000;
                }
                if (rf.z > offset->max_rz) {
                    rf.z = offset->max_rz;
                } else if (rf.z < offset->min_rz) {
                    rf.z = offset->min_rz;
                }
            }
        } else {
            rf.x = r.x * 10430.378f;
            rf.y = r.y * 10430.378f;
            rf.z = r.z * 10430.378f;
        }
        NuMtxSetRotateXYZVU0(T, &rf);
    } else {
        NuMtxSetIdentity(T);
    }
    if (curvesetflags & 0x20) {
        NuMtxMulRVU0(T, T, &jointdata->orient);
    }
    if ((curvesetflags & 8) || (procanim_flags & NUJOINTANIM_SCALE)) {
        if (curvesetflags & 8) {
            scale->x = curveflags[6] == 0 ? animcurveset[6].data.constant : NuAnimCurve2CalcValEx(&animcurveset[6], atime, curveflags[6]);
            scale->y = curveflags[7] == 0 ? animcurveset[7].data.constant : NuAnimCurve2CalcValEx(&animcurveset[7], atime, curveflags[7]);
            scale->z = curveflags[8] == 0 ? animcurveset[8].data.constant : NuAnimCurve2CalcValEx(&animcurveset[8], atime, curveflags[8]);
        } else {
            scale->x = scale->y = scale->z = 0.0f;
        }
        if (procanim_flags & NUJOINTANIM_SCALE) {
            scale->x += offset->sx;
            scale->y += offset->sy;
            scale->z += offset->sz;
        }
        NuMtxPreScaleVU0(T, scale);
        scale->x *= parentscale->x;
        scale->y *= parentscale->y;
        scale->z *= parentscale->z;
    } else {
        *scale = *parentscale;
    }
    if (curvesetflags & 0x10) {
        NUVEC inv_scale;

        if (parentscale->x == 0.0f || parentscale->y == 0.0f || parentscale->z == 0.0f) {
            inv_scale.x = 0.0f;
            inv_scale.y = 0.0f;
            inv_scale.z = 0.0f;
        } else {
            inv_scale.x = 1.0f / parentscale->x;
            inv_scale.y = 1.0f / parentscale->y;
            inv_scale.z = 1.0f / parentscale->z;
        }
        NuMtxScaleVU0(T, &inv_scale);
        scale->x *= inv_scale.x;
        scale->y *= inv_scale.y;
        scale->z *= inv_scale.z;
    }
    if (curveflags[0] == 0) {
        t.x = animcurveset[0].data.constant;
    } else {
        t.x = NuAnimCurve2CalcValEx(&animcurveset[0], atime, curveflags[0]);
    }
    if (curveflags[1] == 0) {
        t.y = animcurveset[1].data.constant;
    } else {
        t.y = NuAnimCurve2CalcValEx(&animcurveset[1], atime, curveflags[1]);
    }
    if (curveflags[2] == 0) {
        t.z = animcurveset[2].data.constant;
    } else {
        t.z = NuAnimCurve2CalcValEx(&animcurveset[2], atime, curveflags[2]);
    }
    if (trans1 != NULL) {
        trans1->x = t.x;
        trans1->y = t.y;
        trans1->z = -t.z;
    }
    if (procanim_flags & NUJOINTANIM_TRANSLATE) {
        t.x += offset->tx;
        t.y += offset->ty;
        t.z += offset->tz;
    }
    NuMtxTranslate(T, &t);
    if (jointdata->flags & 8) {
        NuMtxPreTranslate(T, &jointdata->locator_offset);
        lo.x = -jointdata->locator_offset.x;
        lo.y = -jointdata->locator_offset.y;
        lo.z = -jointdata->locator_offset.z;
        NuMtxTranslate(T, &lo);
        if (loc_off != NULL) {
            NuVecMtxRotate(loc_off, &jointdata->locator_offset, T);
            NuVecSub(loc_off, loc_off, &jointdata->locator_offset);
            loc_off->z *= -1.0f;
        }
    }
    T->_02 = -T->_02;
    T->_12 = -T->_12;
    T->_20 = -T->_20;
    T->_21 = -T->_21;
    T->_23 = -T->_23;
    T->_32 = -T->_32;
}

/* NuAnimCurve2SetApplyToJointTransLoc without the translation and locator offsets. */
// FUNCTION: BIONICLE 0x547de0
void NuAnimCurve2SetApplyToJoint(NUANIMCURVE2 *animcurveset, char *curveflags, char curvesetflags, NUANIMTIME *atime, NUJOINTDATA *jointdata, NUVEC *scale, NUVEC *parentscale, NUMTX *T, NUJOINTANIM *offset) {
    NuAnimCurve2SetApplyToJointTransLoc(animcurveset, curveflags, curvesetflags, atime, jointdata, scale,
                                        parentscale, T, offset, NULL, NULL);
}

/* Builds T from a curve set: rotation (flag 1, curves 3-5, radians), scale (flag 8,
 * curves 6-8) and translation (curves 0-2), each from its curve or its constant,
 * then mirrored in z. */
// FUNCTION: BIONICLE 0x547e20
void NuAnimCurveSetApplyToMatrix(NUANIMCURVESET *animcurveset, NUANIMTIME *atime, NUMTX *T) {
    NUVEC t;
    NUVEC r;
    NUANGVEC rf;
    NUVEC scale;

    if (animcurveset->flags & 1) {
        if (animcurveset->set[3] != NULL) {
            r.x = NuAnimCurveCalcVal2(animcurveset->set[3], atime);
        } else {
            r.x = animcurveset->constants[3];
        }
        if (animcurveset->set[4] != NULL) {
            r.y = NuAnimCurveCalcVal2(animcurveset->set[4], atime);
        } else {
            r.y = animcurveset->constants[4];
        }
        if (animcurveset->set[5] != NULL) {
            r.z = NuAnimCurveCalcVal2(animcurveset->set[5], atime);
        } else {
            r.z = animcurveset->constants[5];
        }
        rf.x = r.x * 10430.378f;
        rf.y = r.y * 10430.378f;
        rf.z = r.z * 10430.378f;
        NuMtxSetRotateXYZVU0(T, &rf);
    } else {
        NuMtxSetIdentity(T);
    }
    if (animcurveset->flags & 8) {
        if (animcurveset->set[6] != NULL) {
            scale.x = NuAnimCurveCalcVal2(animcurveset->set[6], atime);
        } else {
            scale.x = animcurveset->constants[6];
        }
        if (animcurveset->set[7] != NULL) {
            scale.y = NuAnimCurveCalcVal2(animcurveset->set[7], atime);
        } else {
            scale.y = animcurveset->constants[7];
        }
        if (animcurveset->set[8] != NULL) {
            scale.z = NuAnimCurveCalcVal2(animcurveset->set[8], atime);
        } else {
            scale.z = animcurveset->constants[8];
        }
        NuMtxPreScaleVU0(T, &scale);
    }
    if (animcurveset->set[0] != NULL) {
        t.x = NuAnimCurveCalcVal2(animcurveset->set[0], atime);
    } else {
        t.x = animcurveset->constants[0];
    }
    if (animcurveset->set[1] != NULL) {
        t.y = NuAnimCurveCalcVal2(animcurveset->set[1], atime);
    } else {
        t.y = animcurveset->constants[1];
    }
    if (animcurveset->set[2] != NULL) {
        t.z = NuAnimCurveCalcVal2(animcurveset->set[2], atime);
    } else {
        t.z = animcurveset->constants[2];
    }
    NuMtxTranslate(T, &t);
    T->_02 = -T->_02;
    T->_12 = -T->_12;
    T->_20 = -T->_20;
    T->_21 = -T->_21;
    T->_23 = -T->_23;
    T->_32 = -T->_32;
}

/* As NuAnimCurveSetApplyToMatrix for the packed curves: curveflags gives each curve's
 * key type, 0 for a constant. */
// FUNCTION: BIONICLE 0x548010
void NuAnimCurve2SetApplyToMatrix(NUANIMCURVE2 *animcurveset, char *curveflags, char curvesetflags, NUANIMTIME *atime, NUMTX *T) {
    NUVEC t;
    NUVEC r;
    NUANGVEC rf;
    NUVEC scale;

    if (curvesetflags & 1) {
        if (curveflags[3] == 0) {
            r.x = animcurveset[3].data.constant;
        } else {
            r.x = NuAnimCurve2CalcValEx(&animcurveset[3], atime, curveflags[3]);
        }
        if (curveflags[4] == 0) {
            r.y = animcurveset[4].data.constant;
        } else {
            r.y = NuAnimCurve2CalcValEx(&animcurveset[4], atime, curveflags[4]);
        }
        if (curveflags[5] == 0) {
            r.z = animcurveset[5].data.constant;
        } else {
            r.z = NuAnimCurve2CalcValEx(&animcurveset[5], atime, curveflags[5]);
        }
        rf.x = r.x * 10430.378f;
        rf.y = r.y * 10430.378f;
        rf.z = r.z * 10430.378f;
        NuMtxSetRotateXYZVU0(T, &rf);
    } else {
        NuMtxSetIdentity(T);
    }
    if (curvesetflags & 8) {
        if (curveflags[6] == 0) {
            scale.x = animcurveset[6].data.constant;
        } else {
            scale.x = NuAnimCurve2CalcValEx(&animcurveset[6], atime, curveflags[6]);
        }
        if (curveflags[7] == 0) {
            scale.y = animcurveset[7].data.constant;
        } else {
            scale.y = NuAnimCurve2CalcValEx(&animcurveset[7], atime, curveflags[7]);
        }
        if (curveflags[8] == 0) {
            scale.z = animcurveset[8].data.constant;
        } else {
            scale.z = NuAnimCurve2CalcValEx(&animcurveset[8], atime, curveflags[8]);
        }
        NuMtxPreScaleVU0(T, &scale);
    }
    if (curveflags[0] == 0) {
        t.x = animcurveset[0].data.constant;
    } else {
        t.x = NuAnimCurve2CalcValEx(&animcurveset[0], atime, curveflags[0]);
    }
    if (curveflags[1] == 0) {
        t.y = animcurveset[1].data.constant;
    } else {
        t.y = NuAnimCurve2CalcValEx(&animcurveset[1], atime, curveflags[1]);
    }
    if (curveflags[2] == 0) {
        t.z = animcurveset[2].data.constant;
    } else {
        t.z = NuAnimCurve2CalcValEx(&animcurveset[2], atime, curveflags[2]);
    }
    NuMtxTranslate(T, &t);
    T->_02 = -T->_02;
    T->_12 = -T->_12;
    T->_20 = -T->_20;
    T->_21 = -T->_21;
    T->_23 = -T->_23;
    T->_32 = -T->_32;
}

// FUNCTION: BIONICLE 0x548220
void NuPause(int paused) {
    nu2api_paused = paused;
}

// FUNCTION: BIONICLE 0x548230
int NuIsPaused(void) {
    return nu2api_paused;
}

/* Relocates a loaded file's data and returns it. 'ANI5' files carry a pointer block,
 * 'ANI3'/'ANI4' fix themselves up, and version 2 is relocated by the address it was
 * saved at (the header then records the file size and its new address). */
// FUNCTION: BIONICLE 0x548240
NUANIMDATA2 *NuAnimData2Fixup(int fsize, NUANIMDATAHDR **animhdr) {
    NUANIMDATAHDR *hdr;
    int Version;
    int offset;

    hdr = *animhdr;
    Version = hdr->version;
    if (hdr->address_offset == 'ANI5') {
        return NuPtrBlockFix(hdr);
    }
    if (Version == 'ANI3' || Version == 'ANI4') {
        ANI_FixUpAddrs((ANI3_ANIMHEADER *)hdr, (int)hdr);
        return (NUANIMDATA2 *)hdr;
    }
    if (Version != 2) {
        NuError("NuAnimDataLoadBuff: Is in old format, expecting new format.");
    }
    hdr->version = fsize;
    offset = (int)*animhdr - (*animhdr)->address_offset;
    (*animhdr)->animdata = NuAnimData2FixPtrs((*animhdr)->animdata, offset, 0);
    (*animhdr)->address_offset = (int)*animhdr;
    return (*animhdr)->animdata;
}

/* Loads an animation file into buff (16-byte aligned) and fixes it up. */
// FUNCTION: BIONICLE 0x5482b0
NUANIMDATA2 *NuAnimData2LoadBuffEx(char *file, VARIPTR *buff, VARIPTR *endbuff, NUANIMDATAHDR **animhdr) {
    int fsize;
    int use_autoptr_load;

    use_autoptr_load = 0;
    buff->intaddr = (buff->intaddr + 15) & ~15;
    fsize = NuFileLoadBuffer(file, buff->voidptr, (int)(endbuff->intaddr - buff->intaddr));
    if (fsize == 0) {
        NuWarning("******** MISSING ANIMATION %s ***********\n", file);
        return NULL;
    }
    if (((NUANIMDATAHDR *)buff->voidptr)->address_offset == 'ANI5') {
        use_autoptr_load = 1;
        buff->voidptr = NuPtrBlockFix(buff->voidptr);
    }
    *animhdr = buff->voidptr;
    buff->intaddr += fsize;
    if (use_autoptr_load) {
        return (NUANIMDATA2 *)*animhdr;
    }
    return NuAnimData2Fixup(fsize, animhdr);
}

// FUNCTION: BIONICLE 0x548330
NUANIMDATA2 *NuAnimData2LoadBuff(char *file, VARIPTR *buff, VARIPTR *endbuff) {
    NUANIMDATAHDR *animhdr;

    return NuAnimData2LoadBuffEx(file, buff, endbuff, &animhdr);
}
