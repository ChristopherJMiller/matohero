#ifndef NUANIMBUFFER_H
#define NUANIMBUFFER_H

#include "nuanimv3.h"
#include "nuhgobj.h"

/* A joint's evaluated channels. */
typedef struct nujoint_s {
    NUVEC t;
    NUVEC r;
    NUVEC s;
} NUJOINT;

/* Per-joint results of an animation evaluation, and each joint's curve set flags. */
typedef struct nuanimbuff_s {
    int njoints;
    int max_joints;
    NUJOINT *joints;
    char *CurveSetFlags;
} NUANIMBUFF;

typedef void (*NUANIMBUFFEVALUATECB)();

void NuAnimBuffProceduralAnimation(NUANIMBUFF *anim_buff2, NUHGOBJ *hgobj, int njanims, NUJOINTANIM *janim);
int findrange(NUHGOBJ *hgobj, int start);
void NuAnimBuffAccumulate_3(NUANIMBUFF *anim_buff2, ANI3_ANIMHEADER *animdata, float time, int clear, float blend, int start_joint, NUHGOBJ *hgobj, NUVEC *trans1);
void NuAnimBuffEvaluateCallback(NUANIMBUFFEVALUATECB fn, void **data, int *joints);
float *NuAnimCurveExtractAllNodeCurves_3(ANI3_ANIMHEADER *animdata, int NodeNum, float current_frame, signed char *CurveFilter);
void NuAnimCurve2SetApplyToMatrix_3(ANI3_ANIMHEADER *animdata, int NodeNum, float current_frame, NUMTX *Mat);

/* nuanimv3 (stubbed) */
int ANI_SimpleAni3PlayerV4Joint(ANI3_ANIMHEADER *AHdr, float Frame, NUANIMBUFF *AnimBuf, int NumJoints, int StartJoint);
int ANI_SimpleAni3PlayerV4Joint_Blend(ANI3_ANIMHEADER *AHdr, float Frame, NUANIMBUFF *AnimBuf, float ABlend, int NumJoints, int StartJoint, NUVEC *Trans1);

#endif
