#include "nuanimbuffer.h"

#include "numtx.h"
#include "nuvu0.h"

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

    curvesetflags = animdata->curvesetflags[NodeNum];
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
