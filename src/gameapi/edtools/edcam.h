#ifndef EDCAM_H
#define EDCAM_H

#include "nupad.h"
#include "numath.h"

/* The editor camera: orbits (or, in fly mode, rotates about) a point at `dist`. */
typedef struct edcam_s {
    NUVEC pos;
    int ax;
    int ay;
    float dist;
    NUVEC offset;
    NUVEC snap_origin;
    NUVEC snap_gran;
    int snap_gran_ax;
    int snap_gran_ay;
    NUVEC snap_pos;
    int snap_ax;
    int snap_ay;
    NUVEC speed_pos;
    int speed_ax;
    int speed_ay;
    float speed_dist;
    float min_dist;
    float speed_min;
    float speed_scale;
    float dspeed_min;
    float dspeed_scale;
    int allow_px_adjust : 1;
    int allow_py_adjust : 1;
    int allow_pz_adjust : 1;
    int allow_ax_adjust : 1;
    int allow_ay_adjust : 1;
    int allow_dist_adjust : 1;
    int InvertJoystickY : 1;
} EDCAM;

extern int PadFlyMode;
extern NUMTX *ed_remap_mtx;

void do_Pad_flymode_camera(EDCAM *ed_cam, float _FRAMETIME, NUPAD *pad);
void do_Pad_Standard_camera(EDCAM *ed_cam, float _FRAMETIME, NUPAD *pad);
void edcamMoveEx(NUPAD *pad, float frametime);
void edcamMove(NUPAD *pad);
void edcamSetPos(NUVEC *pos);
void edcamSetAng(int ax, int ay);
void edcamSetPosAng(NUVEC *pos, int ax, int ay);
void edcamGetPosAng(NUVEC *pos, int *ax, int *ay);
/* Like edcamGetPosAng, but snapped (not decompiled yet). */
void edcamGetPosAngSnap(NUVEC *pos, int *ax, int *ay);
float edcamGetDist(void);
void edcamSet(void);
NUVEC *edcamGetPosPointer(void);

#endif
