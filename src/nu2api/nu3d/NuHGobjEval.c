#include "nuanimbuffer.h"

#include "nuanim.h"
#include "nuanimv3.h"
#include "nuhgobj.h"
#include "numtx.h"
#include "nuvec.h"
#include "nuvu0.h"

#include <string.h>

/* Hierarchical object evaluation: joint matrices from the rest pose, procedural joint
 * animations and animation data (PS2: nu3d/NuHGobjEval.c), in PC order. */

// GLOBAL: BIONICLE 0x348c980
int ddmaxjoints;

/* Builds each joint's world matrix from its rest pose T, with the procedural offsets in
 * janim applied. */
// FUNCTION: BIONICLE 0x546150
void NuHGobjEval(NUHGOBJ *hgobj, int njanims, NUJOINTANIM *janim, NUMTX *mtx_array) {
    unsigned char i;
    NUMTX *WT;
    NUMTX *T;
    NUJOINTANIM *offset;
    NUJOINTANIM *janim_array[256];
    NUANGVEC rf;
    NUMTX LOCAL_T;
    NUMTX offset_mtx;

    if (njanims) {
        memset(janim_array, 0, hgobj->num_joints * sizeof(NUJOINTANIM *));
        for (i = 0; i < njanims; i++) {
            if (janim[i].joint_id < hgobj->num_joint_ixs && hgobj->joint_ixs[janim[i].joint_id] != 0xff) {
                janim_array[hgobj->joint_ixs[janim[i].joint_id]] = &janim[i];
            }
        }
    }
    for (i = 0; i < hgobj->num_joints; i++) {
        WT = mtx_array + i;
        if (njanims && NULL != janim_array[i]) {
            offset = janim_array[i];
            T = hgobj->T + i;
            LOCAL_T = *T;
            T = &LOCAL_T;
            rf.x = (NUANG)(offset->rx * 10430.378f);
            rf.y = (NUANG)(offset->ry * 10430.378f);
            rf.z = (NUANG)(offset->rz * 10430.378f);
            NuMtxSetRotateXYZVU0(&offset_mtx, &rf);
            NuMtxTranslate(&offset_mtx, (NUVEC *)&offset->tx);
            NuMtxMulVU0(T, &offset_mtx, T);
        } else {
            T = hgobj->T + i;
        }
        if (hgobj->joints[i].parent_ix == 0xff) {
            *WT = *T;
        } else {
            NuMtxMulVU0(WT, T, mtx_array + hgobj->joints[i].parent_ix);
        }
    }
}

/* As NuHGobjEval, with the matrices in xmtx applied to the joints listed in xid, and
 * the root callback called for the root joint. */
// FUNCTION: BIONICLE 0x5462f0
void NuHGobjEvalX(NUHGOBJ *hgobj, NUMTX *xmtx, short *xid, short xcnt, NUMTX *mtx_array, nuhgobjevalanimblendrootfn *rootfn, void *rootdata) {
    unsigned char i;
    NUMTX *WT;
    NUMTX *T;
    NUMTX *xmtx_array[256];
    NUMTX temp;
    NUMTX LOCAL_T;

    if (xcnt) {
        memset(xmtx_array, 0, hgobj->num_joints * sizeof(NUMTX *));
        for (i = 0; i < xcnt; i++) {
            if (xid[i] < hgobj->num_joint_ixs && hgobj->joint_ixs[xid[i]] != 0xff) {
                xmtx_array[hgobj->joint_ixs[xid[i]]] = xmtx + i;
            }
        }
    }
    for (i = 0; i < hgobj->num_joints; i++) {
        WT = mtx_array + i;
        if (xmtx != NULL && xmtx_array[i] != NULL && xcnt != 0) {
            T = hgobj->T + i;
            LOCAL_T = *T;
            T = &LOCAL_T;
            NuMtxMulVU0(T, xmtx_array[i], T);
        } else {
            T = hgobj->T + i;
        }
        if (i == 0 && rootfn != NULL) {
            temp = *T;
            T = &temp;
            rootfn(T, rootdata, NULL, NULL, NULL, 0.0f);
        }
        if (hgobj->joints[i].parent_ix == 0xff) {
            *WT = *T;
        } else {
            NuMtxMulVU0(WT, T, mtx_array + hgobj->joints[i].parent_ix);
        }
    }
}

/* The 'ANI4'/'ANI5' case of NuHGobjEvalAnim2Root, through the animation buffer. */
// FUNCTION: BIONICLE 0x546470
void NuHGobjEvalAnim2Root_3(NUHGOBJ *hgobj, ANI3_ANIMHEADER *animdata, float time, int njanims, NUJOINTANIM *janim, NUMTX *mtx_array, nuhgobjevalanimblendrootfn *rootfn, void *rootdata) {
    NUVEC loc_off;

    loc_off.x = loc_off.y = loc_off.z = 0.0f;
    NuAnimBuffAccumulate_3(NULL, animdata, time, 1, 0.0f, 0, hgobj, NULL);
    if (njanims) {
        NuAnimBuffProceduralAnimation(NULL, hgobj, njanims, janim);
    }
    NuAnimBuffEvaluate_3(NULL, hgobj, mtx_array, animdata, NULL, rootfn, &loc_off, rootdata);
}

/* Evaluates version 2 animation data at time into the joint matrices, with the
 * procedural offsets in janim; the root callback gets the root's matrix, its translation
 * and locator offset. */
// FUNCTION: BIONICLE 0x5464f0
void NuHGobjEvalAnim2Root(NUHGOBJ *hgobj, NUANIMDATA2 *animdata, float time, int njanims, NUJOINTANIM *janim, NUMTX *mtx_array, nuhgobjevalanimblendrootfn *rootfn, void *rootdata) {
    unsigned char i;
    NUMTX *WT;
    NUMTX LOCAL_T;
    NUVEC loc_off;
    NUVEC trans1;
    NUANIMTIME atime;
    NUJOINTANIM *offset;
    NUJOINTANIM *janim_array[256];
    NUVEC scale_array[256];
    NUANIMCURVE2 *curves;
    char *curveflags;
    int curvesetflags;

    if (*(int *)&animdata->_endframe >= 'ANI4' && *(int *)&animdata->_endframe <= 'ANI5') {
        NuHGobjEvalAnim2Root_3(hgobj, (ANI3_ANIMHEADER *)animdata, time, njanims, janim, mtx_array, rootfn, rootdata);
        return;
    }
    if (hgobj->num_joints > ddmaxjoints) {
        ddmaxjoints = hgobj->num_joints;
    }
    scale_array[255].x = 1.0f;
    scale_array[255].y = 1.0f;
    scale_array[255].z = 1.0f;
    NuAnimData2CalcTime(animdata, time, &atime);
    if (njanims) {
        memset(janim_array, 0, hgobj->num_joints * sizeof(NUJOINTANIM *));
        for (i = 0; i < njanims; i++) {
            if (janim[i].joint_id < hgobj->num_joint_ixs && hgobj->joint_ixs[janim[i].joint_id] != 0xff) {
                janim_array[hgobj->joint_ixs[janim[i].joint_id]] = &janim[i];
            }
        }
    }
    for (i = 0; i < hgobj->num_joints; i++) {
        WT = mtx_array + i;
        if (i >= animdata->_nnodes) {
            *WT = numtx_identity;
            continue;
        }
        if (njanims) {
            offset = janim_array[i];
        } else {
            offset = NULL;
        }
        curves = &animdata->curves[animdata->ncurves * i];
        curveflags = &animdata->curveflags[animdata->ncurves * i];
        curvesetflags = animdata->curvesetflags[i];
        if (i != 0) {
            NuAnimCurve2SetApplyToJoint(curves, curveflags, curvesetflags, &atime, hgobj->joints + i, scale_array + i, scale_array + hgobj->joints[i].parent_ix, &LOCAL_T, offset);
        } else {
            NuAnimCurve2SetApplyToJointTransLoc(curves, curveflags, curvesetflags, &atime, hgobj->joints + i, scale_array + i, scale_array + hgobj->joints[i].parent_ix, &LOCAL_T, offset, &trans1, &loc_off);
            if (rootfn != NULL) {
                rootfn(&LOCAL_T, rootdata, &trans1, NULL, &loc_off, 0.0f);
            }
        }
        if (hgobj->joints[i].parent_ix == 0xff) {
            if (curvesetflags & 0x40) {
                scale_array[i].x = 1.0f;
                scale_array[i].y = 1.0f;
                scale_array[i].z = 1.0f;
            }
            *WT = LOCAL_T;
        } else {
            NuMtxMulVU0(WT, &LOCAL_T, mtx_array + hgobj->joints[i].parent_ix);
        }
    }
}

/* The 'ANI4'/'ANI5' case of NuHGobjEvalAnim2X, through the animation buffer. */
// FUNCTION: BIONICLE 0x5467b0
void NuHGobjEvalAnim2X_3(NUHGOBJ *hgobj, NUMTX *xmtx, short *xid, short xcnt, ANI3_ANIMHEADER *animdata, float time, NUMTX *mtx_array, nuhgobjevalanimblendrootfn *rootfn, void *rootdata) {
    NUVEC trans1;

    NuAnimBuffAccumulate_3(NULL, animdata, time, 1, 0.0f, 0, hgobj, &trans1);
    NuAnimBuffEvaluateX_3(NULL, hgobj, mtx_array, animdata, NULL, rootfn, NULL, rootdata, xmtx, xid, xcnt, &trans1, NULL, 0.0f);
}

/* As NuHGobjEvalAnim2Root, with the matrices in xmtx applied to the joints listed in
 * xid (and no procedural offsets). */
// FUNCTION: BIONICLE 0x546820
void NuHGobjEvalAnim2X(NUHGOBJ *hgobj, NUMTX *xmtx, short *xid, short xcnt, NUANIMDATA2 *animdata, float time, NUMTX *mtx_array, nuhgobjevalanimblendrootfn *rootfn, void *rootdata) {
    unsigned char i;
    NUMTX *WT;
    NUMTX LOCAL_T;
    NUANIMTIME atime;
    NUMTX *xmtx_array[256];
    NUVEC scale_array[256];
    NUANIMCURVE2 *curves;
    char *curveflags;
    int curvesetflags;

    if (*(int *)&animdata->_endframe >= 'ANI4' && *(int *)&animdata->_endframe <= 'ANI5') {
        NuHGobjEvalAnim2X_3(hgobj, xmtx, xid, xcnt, (ANI3_ANIMHEADER *)animdata, time, mtx_array, rootfn, rootdata);
        return;
    }
    if (hgobj->num_joints > ddmaxjoints) {
        ddmaxjoints = hgobj->num_joints;
    }
    scale_array[255].x = 1.0f;
    scale_array[255].y = 1.0f;
    scale_array[255].z = 1.0f;
    NuAnimData2CalcTime(animdata, time, &atime);
    if (xcnt) {
        memset(xmtx_array, 0, hgobj->num_joints * sizeof(NUMTX *));
        for (i = 0; i < xcnt; i++) {
            if (xid[i] < hgobj->num_joint_ixs && hgobj->joint_ixs[xid[i]] != 0xff) {
                xmtx_array[hgobj->joint_ixs[xid[i]]] = xmtx + i;
            }
        }
    }
    for (i = 0; i < hgobj->num_joints; i++) {
        WT = mtx_array + i;
        if (i >= animdata->_nnodes) {
            *WT = numtx_identity;
            continue;
        }
        curves = animdata->curves + animdata->ncurves * i;
        curveflags = animdata->curveflags + animdata->ncurves * i;
        curvesetflags = animdata->curvesetflags[i];
        NuAnimCurve2SetApplyToJoint(curves, curveflags, curvesetflags, &atime, hgobj->joints + i, scale_array + i, scale_array + hgobj->joints[i].parent_ix, &LOCAL_T, NULL);
        if (i == 0 && rootfn != NULL) {
            rootfn(&LOCAL_T, rootdata, NULL, NULL, NULL, 0.0f);
        }
        if (xmtx != NULL && xmtx_array[i] != NULL && xcnt != 0) {
            NuMtxMulVU0(&LOCAL_T, xmtx_array[i], &LOCAL_T);
        }
        if (hgobj->joints[i].parent_ix == 0xff) {
            if (curvesetflags & 0x40) {
                scale_array[i].x = 1.0f;
                scale_array[i].y = 1.0f;
                scale_array[i].z = 1.0f;
            }
            *WT = LOCAL_T;
        } else {
            NuMtxMulVU0(WT, &LOCAL_T, mtx_array + hgobj->joints[i].parent_ix);
        }
    }
}

/* Blend weights per layer from a version 2 animation's curves at vtxtime: one array per
 * layer, a layer's curve values (or constants) as its blend factors. Returns NULL when
 * there is no animation. */
// FUNCTION: BIONICLE 0x546aa0
DEFORMERWEIGHTSARRAY **NuHGobjEvalDwa2(int nlayers, short *layers, NUANIMDATA2 *vtxanim, float vtxtime) {
    DEFORMERWEIGHTSARRAY **array_dwa;
    DEFORMERWEIGHTSARRAY *dwa;
    NUANIMTIME atimeblendanim;
    int i;
    int j;
    float val;
    int blend_cnt;
    int layer;
    int size;
    NUANIMCURVE2 *curves;
    char *curveflags;

    array_dwa = NULL;
    if (vtxanim != NULL && nlayers != 0) {
        NuAnimData2CalcTime(vtxanim, vtxtime, &atimeblendanim);
        if (layers == NULL) {
            nlayers = 1;
        }
        array_dwa = NuRndrCreateBlendShapeDWAPointers(nlayers);
        size = (nlayers * sizeof(DEFORMERWEIGHTSARRAY *) + 15) >> 4;
        memset(array_dwa, 0, size);
        if (array_dwa != NULL) {
            for (i = 0; i < nlayers; i++) {
                if (layers != NULL) {
                    layer = layers[i];
                    if (layer < 0) {
                        continue;
                    }
                    if (layer >= NuAnimNumNodes(vtxanim)) {
                        array_dwa[i] = NuRndrCreateBlendShapeDeformerWeightsArray(0);
                        continue;
                    }
                } else {
                    layer = 0;
                }
                blend_cnt = vtxanim->ncurves;
                dwa = NuRndrCreateBlendShapeDeformerWeightsArray(blend_cnt);
                array_dwa[i] = dwa;
                curves = vtxanim->curves + vtxanim->ncurves * layer;
                curveflags = vtxanim->curveflags + vtxanim->ncurves * layer;
                if (dwa != NULL) {
                    for (j = 0; j < blend_cnt; j++) {
                        if (curveflags[j] == 0) {
                            val = curves[j].data.constant;
                        } else {
                            val = NuAnimCurve2CalcValEx(&curves[j], &atimeblendanim, curveflags[j]);
                        }
                        dwa->blend_factors[j] = val;
                    }
                }
            }
        }
    }
    return array_dwa;
}

/* As NuHGobjEvalDwa2, blending the weights of two animations (vtxanim1 by 1 - blend,
 * vtxanim2 by blend); a layer is as long as the longer of the two. */
// FUNCTION: BIONICLE 0x546c00
DEFORMERWEIGHTSARRAY **NuHGobjEvalDwaBlend2(int nlayers, short *layers, NUANIMDATA2 *vtxanim1, float vtxtime1, NUANIMDATA2 *vtxanim2, float vtxtime2, float blend) {
    DEFORMERWEIGHTSARRAY **array_dwa;
    DEFORMERWEIGHTSARRAY *dwa;
    NUANIMTIME atimeblendanim1;
    NUANIMTIME atimeblendanim2;
    int i;
    int j;
    int blend_cnt;
    float val1;
    float val2;
    int ncurves1;
    int ncurves2;
    int layer;
    int size;
    NUANIMCURVE2 *curves1;
    NUANIMCURVE2 *curves2;
    char *curveflags1;
    char *curveflags2;

    array_dwa = NULL;
    curves1 = NULL;
    curves2 = NULL;
    curveflags1 = NULL;
    curveflags2 = NULL;
    if ((vtxanim1 != NULL || vtxanim2 != NULL) && nlayers != 0) {
        if (vtxanim1 != NULL) {
            NuAnimData2CalcTime(vtxanim1, vtxtime1, &atimeblendanim1);
        }
        if (vtxanim2 != NULL) {
            NuAnimData2CalcTime(vtxanim2, vtxtime2, &atimeblendanim2);
        }
        if (layers == NULL) {
            nlayers = 1;
        }
        array_dwa = NuRndrCreateBlendShapeDWAPointers(nlayers);
        size = (nlayers * sizeof(DEFORMERWEIGHTSARRAY *) + 15) >> 4;
        memset(array_dwa, 0, size);
        if (array_dwa != NULL) {
            for (i = 0; i < nlayers; i++) {
                if (layers != NULL) {
                    layer = layers[i];
                    if (layer < 0) {
                        continue;
                    }
                } else {
                    layer = 0;
                }
                if (vtxanim1 != NULL && layer < NuAnimNumNodes(vtxanim1)) {
                    ncurves1 = vtxanim1->ncurves;
                    curves1 = vtxanim1->curves + vtxanim1->ncurves * layer;
                    curveflags1 = vtxanim1->curveflags + vtxanim1->ncurves * layer;
                } else {
                    ncurves1 = 0;
                }
                if (vtxanim2 != NULL && layer < NuAnimNumNodes(vtxanim2)) {
                    ncurves2 = vtxanim2->ncurves;
                    curves2 = vtxanim2->curves + vtxanim2->ncurves * layer;
                    curveflags2 = vtxanim2->curveflags + vtxanim2->ncurves * layer;
                } else {
                    ncurves2 = 0;
                }
                blend_cnt = ncurves1 > ncurves2 ? ncurves1 : ncurves2;
                dwa = NuRndrCreateBlendShapeDeformerWeightsArray(blend_cnt);
                array_dwa[i] = dwa;
                if (dwa != NULL) {
                    for (j = 0; j < blend_cnt; j++) {
                        if (j < ncurves1) {
                            if (curveflags1[j] == 0) {
                                val1 = curves1[j].data.constant;
                            } else {
                                val1 = NuAnimCurve2CalcValEx(&curves1[j], &atimeblendanim1, curveflags1[j]);
                            }
                        } else {
                            val1 = 0.0f;
                        }
                        if (j < ncurves2) {
                            if (curveflags2[j] == 0) {
                                val2 = curves2[j].data.constant;
                            } else {
                                val2 = NuAnimCurve2CalcValEx(&curves2[j], &atimeblendanim2, curveflags2[j]);
                            }
                        } else {
                            val2 = 0.0f;
                        }
                        dwa->blend_factors[j] = val1 * (1.0f - blend) + val2 * blend;
                    }
                }
            }
        }
    }
    return array_dwa;
}

/* NuHGobjEvalAnim2Root without a root callback. */
// FUNCTION: BIONICLE 0x546eb0
void NuHGobjEvalAnim2(NUHGOBJ *hgobj, NUANIMDATA2 *animdata, float time, int njanims, NUJOINTANIM *janim, NUMTX *mtx_array) {
    NuHGobjEvalAnim2Root(hgobj, animdata, time, njanims, janim, mtx_array, NULL, NULL);
}
