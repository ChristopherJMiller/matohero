#include "lev.h"

/* The handlers (game/lev.cpp). */
void xContextCameraBounds(NUFPAR *Fp);
void xContextCameraClosed(NUFPAR *Fp);
void xContextCameraDist(NUFPAR *Fp);
void xContextCameraInactive(NUFPAR *Fp);
void xContextCameraNoAuto(NUFPAR *Fp);
void xContextCameraSpline(NUFPAR *Fp);
void xEndContextCamera(NUFPAR *Fp);

// GLOBAL: BIONICLE 0x604410
NUFPCOMJMP cfgtab_ContextCamera[8] = {
    {"END", xEndContextCamera},
    {"CAMDIST", xContextCameraDist},
    {"Bounds", xContextCameraBounds},
    {"NoAuto", xContextCameraNoAuto},
    {"Spline", xContextCameraSpline},
    {"Inactive", xContextCameraInactive},
    {"Closed", xContextCameraClosed},
    {0, 0},
};
