#include "edcam.h"

#include "edmain.h"
#include "nufloat.h"
#include "nutime.h"
#include "nutypes.h"
#include "numtx.h"
#include "nuvec.h"

/* Editor camera: pad control (orbit mode and fly mode) and accessors. */

/* An absolute value through a separate result (the PS2's inlined abs.s; name ours). */
static __inline float EdCamFabs(float f) {
    float result;

    *(int *)&result = *(int *)&f & 0x7fffffff;
    return result;
}

// GLOBAL: BIONICLE 0x608f18
static EDCAM gp_cam = {
    {0.0f, 0.0f, 0.0f}, 0, 0, -2.0f,
    {0.0f, 0.0f, 0.0f},
    {0.0f, 0.0f, 0.0f},
    {1.0f, 1.0f, 1.0f}, 1, 1,
    {0.0f, 0.0f, 0.0f}, 0, 0,
    {0.0015625f, 0.0015625f, 0.0015625f}, 2, 2, 0.0078125f, 0.5f,
    0.15f, 0.2f, 0.01f, 0.1f,
    1, 1, 1, 1, 1, 1, 0,
};

// GLOBAL: BIONICLE 0x608fa0
static EDCAM *ed_cam = &gp_cam;

// GLOBAL: BIONICLE 0x6c759c
int PadFlyMode;

// GLOBAL: BIONICLE 0x3556ad8
NUMTX *ed_remap_mtx;

/* Fly mode: the right stick turns the camera about its own position, the left stick and
 * shoulder buttons move it. */
// FUNCTION: BIONICLE 0x4f62e0
void do_Pad_flymode_camera(EDCAM *ed_cam, float _FRAMETIME, NUPAD *pad) {
    NUVEC mdv;
    NUMTX mtx;
    float t;
    float speed_scale;
    float dspeed_scale;
    NUVEC NewCamPos;
    NUVEC OldCamPos;
    int axd;
    int ayd;

    t = _FRAMETIME / 0.016666668f;
    if (ed_cam->speed_scale != 0.0f) {
        speed_scale = EdCamFabs(ed_cam->dist) * ed_cam->speed_scale + ed_cam->speed_min;
    } else {
        speed_scale = 1.0f;
    }
    if (ed_cam->dspeed_scale != 0.0f) {
        dspeed_scale = EdCamFabs(ed_cam->dist) * ed_cam->dspeed_scale + ed_cam->dspeed_min;
    } else {
        dspeed_scale = 1.0f;
    }
    mdv.x = mdv.y = mdv.z = 0.0f;
    mtx = numtx_identity;
    NuMtxRotateX(&mtx, ed_cam->ax);
    NuMtxRotateY(&mtx, ed_cam->ay);
    mdv.z = -ed_cam->dist;
    NuVecMtxRotate(&mdv, &mdv, &mtx);
    NuVecAdd(&OldCamPos, &ed_cam->pos, &mdv);
    ayd = (int)((float)NuPs2ApplyDeadZone(pad->r_alg_x, 0x20) * (float)ed_cam->speed_ay * _FRAMETIME * 64.0f);
    axd = (int)((float)NuPs2ApplyDeadZone(pad->r_alg_y, 0x20) * (float)ed_cam->speed_ax * _FRAMETIME * 32.0f);
    if (ed_cam->InvertJoystickY) {
        axd = -axd;
    }
    if (ed_cam->allow_ax_adjust) {
        ed_cam->ax += axd;
        ed_cam->ax = ed_cam->ax > 0x4000 ? 0x4000 : ed_cam->ax;
        ed_cam->ax = ed_cam->ax < -0x4000 ? -0x4000 : ed_cam->ax;
    }
    if (ed_cam->allow_ay_adjust) {
        ed_cam->ay += ayd;
    }
    mtx = numtx_identity;
    NuMtxRotateX(&mtx, ed_cam->ax);
    NuMtxRotateY(&mtx, ed_cam->ay);
    mdv.x = mdv.y = 0.0f;
    mdv.z = -ed_cam->dist;
    NuVecMtxRotate(&mdv, &mdv, &mtx);
    NuVecAdd(&NewCamPos, &ed_cam->pos, &mdv);
    NuVecAdd(&ed_cam->pos, &ed_cam->pos, &OldCamPos);
    NuVecSub(&ed_cam->pos, &ed_cam->pos, &NewCamPos);
    mdv.x = mdv.y = mdv.z = 0.0f;
    axd = NuPs2ApplyDeadZone(pad->l_alg_x, 0x20);
    mdv.x -= (float)axd * ed_cam->dist * _FRAMETIME * 0.01f;
    axd = NuPs2ApplyDeadZone(pad->l_alg_y, 0x20);
    mdv.z += (float)axd * ed_cam->dist * _FRAMETIME * 0.01f;
    mdv.y += ((float)pad->l1_alg * speed_scale * t) * ed_cam->speed_pos.y / 2.0f;
    mdv.y -= ((float)pad->l2_alg * speed_scale * t) * ed_cam->speed_pos.y / 2.0f;
    if (ed_cam->allow_dist_adjust) {
        ed_cam->dist = ((float)pad->r1_alg * dspeed_scale * t) * ed_cam->speed_dist + ed_cam->dist;
        ed_cam->dist = ed_cam->dist - ((float)pad->r2_alg * dspeed_scale * t) * ed_cam->speed_dist;
        ed_cam->dist = -ed_cam->min_dist < ed_cam->dist ? -ed_cam->min_dist : ed_cam->dist;
    }
    NuVecMtxRotate(&mdv, &mdv, &mtx);
    if (ed_cam->allow_px_adjust) {
        ed_cam->pos.x += mdv.x;
    }
    if (ed_cam->allow_py_adjust) {
        ed_cam->pos.y += mdv.y;
    }
    if (ed_cam->allow_pz_adjust) {
        ed_cam->pos.z += mdv.z;
    }
}

/* Orbit mode: sticks and shoulder buttons turn, zoom and move the camera, with the
 * position snapped to a grid. */
// FUNCTION: BIONICLE 0x4f66d0
void do_Pad_Standard_camera(EDCAM *ed_cam, float _FRAMETIME, NUPAD *pad) {
    NUVEC tmppos;
    NUVEC dv;
    NUVEC mdv;
    NUMTX mtx;
    float t;
    float speed_scale;
    float dspeed_scale;
    float f;

    mdv.x = mdv.y = mdv.z = 0.0f;
    if (pad->valid) {
        t = _FRAMETIME / 0.016666668f;
        if (ed_cam->speed_scale != 0.0f) {
            speed_scale = EdCamFabs(ed_cam->dist) * ed_cam->speed_scale + ed_cam->speed_min;
        } else {
            speed_scale = 1.0f;
        }
        if (ed_cam->dspeed_scale != 0.0f) {
            dspeed_scale = EdCamFabs(ed_cam->dist) * ed_cam->dspeed_scale + ed_cam->dspeed_min;
        } else {
            dspeed_scale = 1.0f;
        }
        if (ed_cam->allow_dist_adjust) {
            f = (float)pad->r1_alg * ed_cam->speed_dist * dspeed_scale;
            f = f > 1.0f ? 1.0f : f;
            ed_cam->dist += f * t;
            f = (float)pad->r2_alg * ed_cam->speed_dist * dspeed_scale;
            f = f > 1.0f ? 1.0f : f;
            ed_cam->dist = ed_cam->dist - f * t;
            ed_cam->dist = -ed_cam->min_dist < ed_cam->dist ? -ed_cam->min_dist : ed_cam->dist;
        }
        if (ed_cam->allow_ax_adjust) {
            ed_cam->ax = (int)((float)ed_cam->ax - (float)(NuPs2ApplyDeadZone(pad->r_alg_y, 0x20) * ed_cam->speed_ax) * _FRAMETIME * 64.0f);
            ed_cam->ax = ed_cam->ax > 0x4000 ? 0x4000 : ed_cam->ax;
            ed_cam->ax = ed_cam->ax < -0x4000 ? -0x4000 : ed_cam->ax;
        }
        if (ed_cam->allow_ay_adjust) {
            ed_cam->ay = (int)((float)ed_cam->ay - (float)(NuPs2ApplyDeadZone(pad->r_alg_x, 0x20) * ed_cam->speed_ay) * _FRAMETIME * 64.0f);
        }
        if (ed_cam->allow_py_adjust) {
            mdv.y += (float)pad->l1_alg * speed_scale * t * ed_cam->speed_pos.y / 2.0f;
            mdv.y -= (float)pad->l2_alg * speed_scale * t * ed_cam->speed_pos.y / 2.0f;
        }
        if (ed_cam->allow_pz_adjust) {
            mdv.z = -((float)NuPs2ApplyDeadZone(pad->l_alg_y, 0x20) * ed_cam->speed_pos.y * speed_scale * t);
        }
        if (ed_cam->allow_px_adjust) {
            mdv.x = (float)NuPs2ApplyDeadZone(pad->l_alg_x, 0x20) * ed_cam->speed_pos.y * speed_scale * t;
        }
        NuVecRotateY(&mdv, &mdv, ed_cam->ay);
        NuVecAdd(&ed_cam->pos, &ed_cam->pos, &mdv);
        NuVecSub(&tmppos, &ed_cam->pos, &ed_cam->snap_origin);
        tmppos.x = tmppos.x / ed_cam->snap_gran.x;
        tmppos.y = tmppos.y / ed_cam->snap_gran.y;
        tmppos.z = tmppos.z / ed_cam->snap_gran.z;
        ed_cam->snap_pos.x = NuFloor(tmppos.x) * ed_cam->snap_gran.x + ed_cam->snap_origin.x;
        ed_cam->snap_pos.y = NuFloor(tmppos.y) * ed_cam->snap_gran.y + ed_cam->snap_origin.y;
        ed_cam->snap_pos.z = NuFloor(tmppos.z) * ed_cam->snap_gran.z + ed_cam->snap_origin.z;
    }
}

/* Move the camera from the pad for a given frame time. */
// FUNCTION: BIONICLE 0x4f6a60
void edcamMoveEx(NUPAD *pad, float frametime) {
    if (PadFlyMode == 0) {
        do_Pad_Standard_camera(ed_cam, frametime, pad);
    } else {
        do_Pad_flymode_camera(ed_cam, frametime, pad);
    }
}

/* As edcamMoveEx, using the engine's frame time. */
// FUNCTION: BIONICLE 0x4f6a90
void edcamMove(NUPAD *pad) {
    float frametime;

    frametime = NuTimeGetFrameTime();
    if (PadFlyMode == 0) {
        do_Pad_Standard_camera(ed_cam, frametime, pad);
    } else {
        do_Pad_flymode_camera(ed_cam, frametime, pad);
    }
}

/* Jump to a position, clearing the offset. */
// FUNCTION: BIONICLE 0x4f6ad0
void edcamSetPos(NUVEC *pos) {
    NUVEC *v;

    v = &ed_cam->pos;
    *v = *pos;
    ed_cam->offset.x = ed_cam->offset.y = ed_cam->offset.z = 0.0f;
}

// FUNCTION: BIONICLE 0x4f6b00
void edcamSetAng(int ax, int ay) {
    ed_cam->ax = ax;
    ed_cam->ay = ay;
}

// FUNCTION: BIONICLE 0x4f6b20
void edcamSetPosAng(NUVEC *pos, int ax, int ay) {
    NUVEC *v;

    v = &ed_cam->pos;
    *v = *pos;
    ed_cam->ax = ax;
    ed_cam->ay = ay;
    ed_cam->offset.x = ed_cam->offset.y = ed_cam->offset.z = 0.0f;
}

/* Read back any of position, pitch and yaw (NULL to skip one). */
// FUNCTION: BIONICLE 0x4f6b60
void edcamGetPosAng(NUVEC *pos, int *ax, int *ay) {
    if (pos != NULL) {
        *pos = ed_cam->pos;
    }
    if (ax != NULL) {
        *ax = ed_cam->ax;
    }
    if (ay != NULL) {
        *ay = ed_cam->ay;
    }
}

/* The same for the snapped position and angles. */
// FUNCTION: BIONICLE 0x4f6ba0
void edcamGetPosAngSnap(NUVEC *pos, int *ax, int *ay) {
    if (pos != NULL) {
        *pos = ed_cam->snap_pos;
    }
    if (ax != NULL) {
        *ax = ed_cam->snap_ax;
    }
    if (ay != NULL) {
        *ay = ed_cam->snap_ay;
    }
}

// FUNCTION: BIONICLE 0x4f6be0
float edcamGetDist(void) {
    return ed_cam->dist;
}

/* Hand the camera's view matrix to the editor. */
// FUNCTION: BIONICLE 0x4f6bf0
void edcamSet(void) {
    NUMTX mtx;
    NUVEC pos;

    pos.x = 0.0f;
    pos.y = 0.0f;
    pos.z = ed_cam->dist;
    NuMtxSetTranslation(&mtx, &pos);
    NuMtxRotateX(&mtx, ed_cam->ax);
    NuMtxRotateY(&mtx, ed_cam->ay);
    NuMtxTranslate(&mtx, &ed_cam->pos);
    NuMtxTranslate(&mtx, &ed_cam->offset);
    if (ed_remap_mtx != NULL) {
        NuMtxMul(&mtx, &mtx, ed_remap_mtx);
        ed_remap_mtx = NULL;
    }
    edmainSetCamera(&mtx);
}

/* Also stands for edcamGetEdCam (same code, folded). */
// FUNCTION: BIONICLE 0x4f6ca0
NUVEC *edcamGetPosPointer(void) {
    return &ed_cam->pos;
}
