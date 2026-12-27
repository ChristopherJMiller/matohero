#ifndef EDSPLINEDATA_H
#define EDSPLINEDATA_H

#include "nutypes.h"
#include "DynoSDK/VuVec.h"

/* The spline editor's splines and knots (edspline.h; the PS2's types and names), apart from the editor, for code
 * that can't include edbase.h (levelmgr.cpp: lev.h has its own MemoryBuffer and CStack). */

/* A knot: its position and the two control points (cp[0] is the knot, cp[1] and cp[2] the
 * handles either side of it). */
struct EdKnot {
    VuVec cp[3];
    int type;
    int pad[3];
};

/* A point generated along a spline. */
struct EdPnt {
    VuVec pos;
    int type;
    int pad[3];
};

struct EdBSpline {
    char name[32];
    EdKnot *knots;
    int numKnots;
    int pntIx;
    int numPnts;
    float step;
    int type;
    float height;
};

typedef char chk_EdKnot_size[sizeof(EdKnot) == 0x40 ? 1 : -1];
typedef char chk_EdBSpline_knots[BH_LAYOUT32((int)&((EdBSpline *)0)->knots == 0x20) ? 1 : -1];
typedef char chk_EdBSpline_numKnots[BH_LAYOUT32((int)&((EdBSpline *)0)->numKnots == 0x24) ? 1 : -1];

#endif
