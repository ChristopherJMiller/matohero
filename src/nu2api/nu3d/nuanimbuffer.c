#include "nuanimbuffer.h"

#include "numtx.h"
#include "nuvec.h"
#include "nuvu0.h"

#include <string.h>

/* The animation buffer: joint channels evaluated from 'ANI3' data, plus procedural
 * offsets (PS2: nu3d/Nuanimbuffer.c), in PC order. */

// GLOBAL: BIONICLE 0x3492890
static NUANIMBUFF *globalbuffer;

// GLOBAL: BIONICLE 0x3492894
static NUANIMBUFFEVALUATECB AnimBuffEvalCB;

// GLOBAL: BIONICLE 0x3492898
static void **AnimBuffEvalData;

// GLOBAL: BIONICLE 0x349289c
static int *AnimBuffEvalJoint;

/* Adds each joint animation's offsets to its joint in the buffer (the global one if
 * anim_buff2 is NULL). Rotations are rounded through NUANG, within the offset's limits
 * where its flags ask. */
// FUNCTION: BIONICLE 0x552700
void NuAnimBuffProceduralAnimation(NUANIMBUFF *anim_buff2, NUHGOBJ *hgobj, int njanims, NUJOINTANIM *janim) {
    int i;
    int cindex;
    NUANGVEC rf;
    NUJOINT *joint;
    unsigned char procanim_flags;
    NUANIMBUFF *anim_buff;

    anim_buff = anim_buff2 != NULL ? anim_buff2 : globalbuffer;
    for (i = 0; i < njanims; i++) {
        if (janim[i].joint_id >= hgobj->num_joint_ixs) {
            continue;
        }
        cindex = hgobj->joint_ixs[janim[i].joint_id];
        if (cindex == 0xff) {
            continue;
        }
        joint = &anim_buff->joints[cindex];
        procanim_flags = janim[i].flags;
        if (procanim_flags & NUJOINTANIM_ROTATE) {
            joint->r.x += janim[i].rx;
            joint->r.y += janim[i].ry;
            joint->r.z += janim[i].rz;
            rf.x = joint->r.x * 10430.378f;
            rf.y = joint->r.y * 10430.378f;
            rf.z = joint->r.z * 10430.378f;
            if (procanim_flags & NUJOINTANIM_APPLY_X_ROTATE_LIMITS) {
                rf.x &= 0xffff;
                if (rf.x >= 0x8000) {
                    rf.x -= 0x10000;
                }
                if (rf.x > janim[i].max_rx) {
                    rf.x = janim[i].max_rx;
                } else if (rf.x < janim[i].min_rx) {
                    rf.x = janim[i].min_rx;
                }
            }
            if (procanim_flags & NUJOINTANIM_APPLY_Y_ROTATE_LIMITS) {
                rf.y &= 0xffff;
                if (rf.y >= 0x8000) {
                    rf.y -= 0x10000;
                }
                if (rf.y > janim[i].max_ry) {
                    rf.y = janim[i].max_ry;
                } else if (rf.y < janim[i].min_ry) {
                    rf.y = janim[i].min_ry;
                }
            }
            if (procanim_flags & NUJOINTANIM_APPLY_Z_ROTATE_LIMITS) {
                rf.z &= 0xffff;
                if (rf.z >= 0x8000) {
                    rf.z -= 0x10000;
                }
                if (rf.z > janim[i].max_rz) {
                    rf.z = janim[i].max_rz;
                } else if (rf.z < janim[i].min_rz) {
                    rf.z = janim[i].min_rz;
                }
            }
            joint->r.x = rf.x * 9.58738019e-05f;
            joint->r.y = rf.y * 9.58738019e-05f;
            joint->r.z = rf.z * 9.58738019e-05f;
        }
        if (procanim_flags & NUJOINTANIM_SCALE) {
            joint->s.x += janim[i].sx;
            joint->s.y += janim[i].sy;
            joint->s.z += janim[i].sz;
        }
        if (procanim_flags & NUJOINTANIM_TRANSLATE) {
            joint->t.x += janim[i].tx;
            joint->t.y += janim[i].ty;
            joint->t.z += janim[i].tz;
        }
    }

}

/* The last joint of the subtree starting at start: joints follow their parents, so
 * the subtree ends before the next joint sharing start's parent. */
// FUNCTION: BIONICLE 0x5528f0
int findrange(NUHGOBJ *hgobj, int start) {
    int numjoints;
    int firstparent;
    int s;

    numjoints = hgobj->num_joints;
    firstparent = hgobj->joints[start].parent_ix;
    for (s = start + 1; s < numjoints; s++) {
        if (hgobj->joints[s].parent_ix == firstparent) {
            return s - 1;
        }
    }
    return s - 1;
}

/* Evaluates an 'ANI3' animation into the buffer for every joint, or for start_joint's
 * subtree: replacing the buffer (trans1 gets the root translation, mirrored in z) or
 * blending into it. */
// FUNCTION: BIONICLE 0x552940
void NuAnimBuffAccumulate_3(NUANIMBUFF *anim_buff2, ANI3_ANIMHEADER *animdata, float time, int clear, float blend, int start_joint, NUHGOBJ *hgobj, NUVEC *trans1) {
    NUANIMBUFF *anim_buff;
    int ed;

    anim_buff = anim_buff2;
    if (anim_buff == NULL) {
        anim_buff = globalbuffer;
    }
    anim_buff->njoints = hgobj->num_joints;
    if (start_joint != 0) {
        ed = findrange(hgobj, start_joint) + 1;
    } else {
        ed = hgobj->num_joints;
    }
    if (clear) {
        ANI_SimpleAni3PlayerV4Joint(animdata, time - 1.0f, anim_buff, ed - start_joint, start_joint);
        if (trans1 != NULL) {
            trans1->x = anim_buff->joints->t.x;
            trans1->y = anim_buff->joints->t.y;
            trans1->z = -anim_buff->joints->t.z;
        }
    } else {
        ANI_SimpleAni3PlayerV4Joint_Blend(animdata, time - 1.0f, anim_buff, blend, ed - start_joint, start_joint, trans1);
    }
}

// FUNCTION: BIONICLE 0x5529f0
void NuAnimBuffEvaluateCallback(NUANIMBUFFEVALUATECB fn, void **data, int *joints) {
    AnimBuffEvalCB = fn;
    AnimBuffEvalData = data;
    AnimBuffEvalJoint = joints;
}

/* Carves a buffer for njoints joints out of buff. */
__inline NUANIMBUFF *NuAnimBuffCreate(int njoints, VARIPTR *buff, VARIPTR buffend) {
    NUANIMBUFF *abuff;

    abuff = (NUANIMBUFF *)((buff->intaddr + 15) & ~15);
    buff->intaddr = ((buff->intaddr + 15) & ~15) + sizeof(NUANIMBUFF);
    abuff->joints = (NUJOINT *)((buff->intaddr + 15) & ~15);
    buff->intaddr = ((buff->intaddr + 15) & ~15) + njoints * sizeof(NUJOINT);
    abuff->CurveSetFlags = buff->s8;
    buff->intaddr += njoints;
    abuff->max_joints = njoints;
    abuff->njoints = 0;
    return abuff;
}

/* As NuAnimBuffEvaluate_3, but joints listed in xid take an extra matrix from xmtx,
 * every joint is translated (around its locator offset if flagged), and the root
 * callback gets the two translations and the blend. */
// FUNCTION: BIONICLE 0x552a10
void NuAnimBuffEvaluateX_3(NUANIMBUFF *anim_buff2, NUHGOBJ *hgobj, NUMTX *mtx_array, ANI3_ANIMHEADER *animdata, ANI3_ANIMHEADER *animdata2, nuhgobjevalanimblendrootfn *rootfn, NUVEC *loc_off, void *rootdata, NUMTX *xmtx, short *xid, short xcnt, NUVEC *lptrans1, NUVEC *lptrans2, float blend) {
    int i;
    NUMTX *WT;
    NUJOINT *ajoint;
    NUVEC *scale;
    NUVEC *parentscale;
    // GLOBAL: BIONICLE 0x3490490
    static NUVEC scale_array[256];
    NUMTX *xmtx_array[256];
    NUVEC lo;
    NUJOINTDATA *jointdata;
    char curvesetflags;
    unsigned char *pCurveSetFlags;
    NUANIMBUFF *anim_buff;
    NUVEC t;
    NUVEC r;
    NUANGVEC rf;
    int NumJoints;
    int Parent;
    NUVEC inv_scale;

    anim_buff = anim_buff2 == NULL ? globalbuffer : anim_buff2;
    if (xcnt != 0) {
        memset(xmtx_array, 0, hgobj->num_joints * sizeof(NUMTX *));
        for (i = 0; i < xcnt; i++) {
            if (xid[i] < hgobj->num_joint_ixs && hgobj->joint_ixs[xid[i]] != 0xff) {
                xmtx_array[hgobj->joint_ixs[xid[i]]] = &xmtx[i];
            }
        }
    }
    scale_array[255].x = scale_array[255].y = scale_array[255].z = 1.0f;
    WT = mtx_array;
    jointdata = hgobj->joints;
    NumJoints = hgobj->num_joints;
    ajoint = anim_buff->joints;
    if (animdata->NumNodes < NumJoints) {
        NumJoints = animdata->NumNodes;
    }
    if (animdata2 != NULL && animdata2->NumNodes < NumJoints) {
        NumJoints = animdata2->NumNodes;
    }
    pCurveSetFlags = (unsigned char *)anim_buff->CurveSetFlags;
    scale = &scale_array[0];
    for (i = 0; i < NumJoints; i++, jointdata++, ajoint++, WT++, scale++) {
        curvesetflags = *pCurveSetFlags++;
        Parent = jointdata->parent_ix;
        if (curvesetflags & 1) {
            r = ajoint->r;
            rf.x = r.x * 10430.378f;
            rf.z = r.z * 10430.378f;
            rf.y = r.y * 10430.378f;
            NuMtxSetRotateXYZVU0(WT, &rf);
            if (curvesetflags & 0x20) {
                NuMtxMulRVU0(WT, WT, &jointdata->orient);
            }
        } else if (curvesetflags & 0x20) {
            *WT = jointdata->orient;
        } else {
            *WT = numtx_identity;
        }
        if (curvesetflags & 8) {
            scale->x = ajoint->s.x;
            scale->y = ajoint->s.y;
            scale->z = ajoint->s.z;
            NuMtxPreScaleVU0(WT, scale);
            parentscale = &scale_array[Parent];
            scale->x *= parentscale->x;
            scale->y *= parentscale->y;
            scale->z *= parentscale->z;
        } else {
            *scale = scale_array[hgobj->joints[i].parent_ix];
        }
        if (curvesetflags & 0x10) {
            parentscale = &scale_array[Parent];
            if (parentscale->x == 0.0f || parentscale->y == 0.0f || parentscale->z == 0.0f) {
                inv_scale.x = inv_scale.y = inv_scale.z = 0.0f;
                scale->x = scale->y = scale->z = 0.0f;
            } else {
                inv_scale.x = 1.0f / parentscale->x;
                inv_scale.y = 1.0f / parentscale->y;
                inv_scale.z = 1.0f / parentscale->z;
                scale->x *= inv_scale.x;
                scale->y *= inv_scale.y;
                scale->z *= inv_scale.z;
            }
            NuMtxScaleVU0(WT, &inv_scale);
        }
        t.x = ajoint->t.x;
        t.y = ajoint->t.y;
        t.z = ajoint->t.z;
        NuMtxTranslate(WT, &t);
        if (jointdata->flags & 8) {
            NuMtxPreTranslate(WT, &jointdata->locator_offset);
            lo.x = -jointdata->locator_offset.x;
            lo.y = -jointdata->locator_offset.y;
            lo.z = -jointdata->locator_offset.z;
            NuMtxTranslate(WT, &lo);
        }
        WT->_02 = -WT->_02;
        WT->_12 = -WT->_12;
        WT->_20 = -WT->_20;
        WT->_21 = -WT->_21;
        WT->_23 = -WT->_23;
        WT->_32 = -WT->_32;
        if (rootfn != NULL) {
            rootfn(WT, rootdata, lptrans1, lptrans2, loc_off, blend);
            lptrans2 = NULL;
            lptrans1 = NULL;
            rootfn = NULL;
        }
        if (xcnt != 0 && xmtx_array[i] != NULL) {
            NuMtxMulVU0(WT, xmtx_array[i], WT);
        }
        if (Parent == 0xff) {
            if (curvesetflags & 0x40) {
                scale->x = scale->y = scale->z = 1.0f;
            }
        } else {
            NuMtxMulVU0(WT, WT, &mtx_array[Parent]);
        }
    }
    for (; i < hgobj->num_joints; i++, WT++) {
        *WT = numtx_identity;
    }
}

// FUNCTION: BIONICLE 0x552ef0
void NuAnimBuffInit(int njoints, VARIPTR *buff, VARIPTR buffend) {
    globalbuffer = NuAnimBuffCreate(njoints, buff, buffend);
}

/* Evaluates node NodeNum's curves at current_frame into the global buffer, returned as
 * a float array. */
// FUNCTION: BIONICLE 0x552f40
float *NuAnimCurveExtractAllNodeCurves_3(ANI3_ANIMHEADER *animdata, int NodeNum, float current_frame, signed char *CurveFilter) {
    float *Results;

    Results = (float *)globalbuffer->joints;
    ANI_Ani3ExtractAllNodeCurves(animdata, current_frame - 1.0f, Results, NodeNum, CurveFilter);
    return Results;
}

/* Builds Mat from node NodeNum: rotation (flag 1) from curves 3-5, scale (flag 8) from
 * 6-8 and translation from 0-2, mirrored in z. */
// FUNCTION: BIONICLE 0x552f80
void NuAnimCurve2SetApplyToMatrix_3(ANI3_ANIMHEADER *animdata, int NodeNum, float current_frame, NUMTX *Mat) {
    NUANGVEC rf;
    int curvesetflags;
    float *Results;

    curvesetflags = ANI3_PTR(animdata, curvesetflags, unsigned char *)[NodeNum];
    Results = (float *)globalbuffer->joints;
    ANI_Ani3ExtractAllNodeCurves(animdata, current_frame - 1.0f, Results, NodeNum, NULL);
    if (curvesetflags & 1) {
        rf.x = Results[3] * 10430.378f;
        rf.y = Results[4] * 10430.378f;
        rf.z = Results[5] * 10430.378f;
        NuMtxSetRotateXYZVU0(Mat, &rf);
    } else {
        NuMtxSetIdentity(Mat);
    }
    if (curvesetflags & 8) {
        NuMtxPreScaleVU0(Mat, (NUVEC *)&Results[6]);
    }
    NuMtxTranslate(Mat, (NUVEC *)&Results[0]);
    Mat->_02 = -Mat->_02;
    Mat->_12 = -Mat->_12;
    Mat->_20 = -Mat->_20;
    Mat->_21 = -Mat->_21;
    Mat->_23 = -Mat->_23;
    Mat->_32 = -Mat->_32;
}

/* NuMtxCopy as the original inlined it at the identity copies of NuAnimBuffEvaluate_3 (the
 * copy from the joint's orient stays a call); the header's `static` one is never inlined. */
static __forceinline void NuMtxCopyInl(NUMTX *dst, NUMTX *src) {
    dst->_00 = src->_00;
    dst->_01 = src->_01;
    dst->_02 = src->_02;
    dst->_03 = src->_03;
    dst->_10 = src->_10;
    dst->_11 = src->_11;
    dst->_12 = src->_12;
    dst->_13 = src->_13;
    dst->_20 = src->_20;
    dst->_21 = src->_21;
    dst->_22 = src->_22;
    dst->_23 = src->_23;
    dst->_30 = src->_30;
    dst->_31 = src->_31;
    dst->_32 = src->_32;
    dst->_33 = src->_33;
}

/* Builds each joint's world matrix from the buffer's channels (curve set flags: 1
 * rotate, 0x20 the joint's orientation, 8 scale, 0x10 undo the parent's scale, 2
 * translate, 0x40 root scale 1), mirrored in z and multiplied by its parent's. The
 * root callback sees the root's matrix and translation; joints given data through
 * NuAnimBuffEvaluateCallback get the evaluate callback. Joints beyond the animation's
 * nodes get identity. The callbacks are one-shot. */
// FUNCTION: BIONICLE 0x553070
void NuAnimBuffEvaluate_3(NUANIMBUFF *anim_buff2, NUHGOBJ *hgobj, NUMTX *mtx_array, ANI3_ANIMHEADER *animdata, ANI3_ANIMHEADER *animdata2, nuhgobjevalanimblendrootfn *rootfn, NUVEC *loc_off, void *rootdata) {
    NUJOINT *ajoint;
    int i;
    NUMTX *WT;
    NUVEC *scale;
    NUVEC *parentscale;
    // GLOBAL: BIONICLE 0x3491090
    static NUVEC scale_array[256];
    NUJOINTDATA *jointdata;
    char curvesetflags;
    unsigned char *pCurveSetFlags;
    NUANIMBUFF *anim_buff;
    int NumJoints;
    int Parent;
    int cindex;
    /* The original's frame is 8-aligned (and esp, -8); some 8-byte local is behind it. The alignment sits on
     * cb_data_array, the frame's first local, since the original's trans1 (0x34) is not 8-aligned. */
    __declspec(align(8)) void *cb_data_array[256];
    NUVEC r;
    NUANGVEC rf;
    NUVEC t;
    NUVEC trans1;
    NUVEC inv_scale;

    anim_buff = anim_buff2 != NULL ? anim_buff2 : globalbuffer;
    if (NULL != AnimBuffEvalData && AnimBuffEvalJoint != NULL) {
        memset(cb_data_array, 0, hgobj->num_joints * sizeof(void *));
        for (i = 0; NULL != AnimBuffEvalData[i]; i++) {
            cindex = AnimBuffEvalJoint[i];
            if (0 <= cindex && cindex < hgobj->num_joint_ixs) {
                cindex = hgobj->joint_ixs[cindex];
                if (cindex != 0xff) {
                    cb_data_array[cindex] = AnimBuffEvalData[i];
                }
            }
        }
    }
    WT = mtx_array;
    scale_array[255].x = scale_array[255].y = scale_array[255].z = 1.0f;
    jointdata = hgobj->joints;
    NumJoints = hgobj->num_joints;
    ajoint = anim_buff->joints;
    if (animdata->NumNodes < hgobj->num_joints) {
        NumJoints = animdata->NumNodes;
    }
    pCurveSetFlags = (unsigned char *)anim_buff->CurveSetFlags;
    trans1.x = trans1.y = trans1.z = 0.0f;
    for (i = 0; i < NumJoints; i++, jointdata++, ajoint++, WT++) {
        Parent = jointdata->parent_ix;
        curvesetflags = *pCurveSetFlags++;
        if (curvesetflags & 1) {
            r.x = ajoint->r.x;
            r.y = ajoint->r.y;
            r.z = ajoint->r.z;
            rf.x = 10430.378f * r.x;
            rf.y = r.y * 10430.378f;
            rf.z = 10430.378f * r.z;
            NuMtxSetRotateXYZVU0(WT, &rf);
            if (curvesetflags & 0x20) {
                NuMtxMulRVU0(WT, WT, &jointdata->orient);
            }
        } else if (curvesetflags & 0x20) {
            NuMtxCopy(WT, &jointdata->orient);
        } else {
            NuMtxCopyInl(WT, &numtx_identity);
        }
        scale = &scale_array[i];
        if (curvesetflags & 8) {
            scale->x = ajoint->s.x;
            scale->y = ajoint->s.y;
            scale->z = ajoint->s.z;
            NuMtxPreScaleVU0(WT, scale);
            parentscale = &scale_array[Parent];
            scale->x *= parentscale->x;
            scale->y *= parentscale->y;
            scale->z *= parentscale->z;
        } else {
            *scale = scale_array[hgobj->joints[i].parent_ix];
        }
        if (curvesetflags & 0x10) {
            parentscale = &scale_array[Parent];
            if (!(parentscale->x == 0.0f || parentscale->y == 0.0f || parentscale->z == 0.0f)) {
                inv_scale.x = 1.0f / parentscale->x;
                inv_scale.y = 1.0f / parentscale->y;
                inv_scale.z = 1.0f / parentscale->z;
                scale->x *= inv_scale.x;
                scale->y *= inv_scale.y;
                scale->z *= inv_scale.z;
            } else {
                inv_scale.x = inv_scale.y = inv_scale.z = 0.0f;
                scale->x = scale->y = scale->z = 0.0f;
            }
            NuMtxScaleVU0(WT, &inv_scale);
        }
        if (curvesetflags & 2) {
            t.x = ajoint->t.x;
            t.y = ajoint->t.y;
            t.z = ajoint->t.z;
            trans1.x = t.x;
            trans1.y = t.y;
            trans1.z = -t.z;
            NuMtxTranslate(WT, &t);
        }
        WT->_02 = -WT->_02;
        WT->_12 = -WT->_12;
        WT->_20 = -WT->_20;
        WT->_21 = -WT->_21;
        WT->_23 = -WT->_23;
        WT->_32 = -WT->_32;
        if (NULL != rootfn) {
            rootfn(WT, rootdata, &trans1, &trans1, loc_off, 0);
            rootfn = NULL;
        }
        if (Parent == 0xff) {
            if (curvesetflags & 0x40) {
                scale->x = scale->y = scale->z = 1.0f;
            }
        } else {
            NuMtxMulVU0(WT, WT, &mtx_array[Parent]);
        }
        if (NULL != AnimBuffEvalCB && NULL != cb_data_array[i]) {
            AnimBuffEvalCB(WT, cb_data_array[i]);
        }
    }
    for (; i < hgobj->num_joints; i++, WT++) {
        NuMtxCopyInl(WT, &numtx_identity);
    }
    AnimBuffEvalCB = NULL;
    AnimBuffEvalData = NULL;
    AnimBuffEvalJoint = NULL;
}

/* Builds Mat from node NodeNum of an animation at current_frame: 'ANI4'/'ANI5' data
 * through the buffer, version 1 data through its curve set. */
// FUNCTION: BIONICLE 0x553620
void NuAnimData2CalcMatrix(NUANIMDATA *animdata, int NodeNum, float current_frame, NUMTX *Mat) {
    NUANIMTIME atime;
    NUANIMDATACHUNK *chunk;

    if (*(int *)&animdata->time >= 'ANI4' && *(int *)&animdata->time <= 'ANI5') {
        NuAnimCurve2SetApplyToMatrix_3((ANI3_ANIMHEADER *)animdata, NodeNum, current_frame, Mat);
        return;
    }
    NuAnimDataCalcTime(animdata, current_frame, &atime);
    chunk = animdata->chunks[atime.chunk];
    NuAnimCurveSetApplyToMatrix(chunk->animcurvesets[NodeNum * chunk->animcurvesets[0]->ncurves], &atime, Mat);
}
