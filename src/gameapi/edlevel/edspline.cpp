#include "edspline.h"

#include <stdio.h>
#include <string.h>

extern "C" {
#include "nucamera.h"
#include "nufile.h"
#include "nufloat.h"
#include "nuqfnt.h"
#include "nurand.h"
#include "nurndr.h"
#include "numem.h"
#include "edtools/edcam.h"
#include "edtools/edui.h"
#include "nustring.h"
}

/* The out-of-line MemAlloc is shared with the GUI's buffer (gui/guimaker/guimaker.h's GuiMemBuf,
 * the same layout), stubbed at 0x41d8f0. */
struct GuiMemBuf {
    VARIPTR *MemPtr;
    VARIPTR *MemEnd;
    int Allocated;
    int Remaining;

    void *MemAllocCall(unsigned int Size, int Align, int Clear);
};

/* A plain 4-float point: the original's drawing code keeps its points in such locals (no 16-byte
 * alignment of the frame, unlike the VuVec ones). */
struct Pt4 {
    float x;
    float y;
    float z;
    float w;
};

/* VuVec::Magnitude expanded in place (MSVC 7.1 never inlines a function holding __asm); w is
 * not summed. */
#ifdef __clang__
/* The asm below in C (VuVec.h). */
#define VU_MAGNITUDE_OF(expr, result) \
    { \
        const VuVec &r_ = (expr); \
        (result) = bh_vu_magnitude(&r_); \
    }
#define VU_MAGNITUDE(vec, result) { (result) = bh_vu_magnitude(&(vec)); }
#else
#define VU_MAGNITUDE_OF(expr, result) \
    { \
        const VuVec &r_ = (expr); \
        VuVec *vp_ = (VuVec *)&r_; \
        __asm mov eax, vp_ \
        __asm movaps xmm0, [eax] \
        __asm mulps xmm0, xmm0 \
        __asm movaps xmm1, xmm0 \
        __asm shufps xmm1, xmm1, 0x55 \
        __asm addss xmm0, xmm1 \
        __asm movhlps xmm1, xmm0 \
        __asm addss xmm0, xmm1 \
        __asm sqrtss xmm0, xmm0 \
        __asm movss result, xmm0 \
    }
#define VU_MAGNITUDE(vec, result) \
    { \
        VuVec *vp_ = &(vec); \
        __asm mov eax, vp_ \
        __asm movaps xmm0, [eax] \
        __asm mulps xmm0, xmm0 \
        __asm movaps xmm1, xmm0 \
        __asm shufps xmm1, xmm1, 0x55 \
        __asm addss xmm0, xmm1 \
        __asm movhlps xmm1, xmm0 \
        __asm addss xmm0, xmm1 \
        __asm sqrtss xmm0, xmm0 \
        __asm movss result, xmm0 \
    }
#endif

/* The spline editor (gameapi/edlevel/edspline.cpp on the PS2): the editor for the
 * level's splines, each a chain of knots with two handles (a Bezier spline) or just the
 * knots (step under 0.1: a polyline), and the points generated along them. */

/* The selection: the spline, the knot in it and which of the knot's three control points. */
// GLOBAL: BIONICLE 0x611b78
static float Tolerance = 0.01f;

// GLOBAL: BIONICLE 0x611b7c
static int splineIx = -1;

// GLOBAL: BIONICLE 0x611b80
static int knotIx = -1;

// GLOBAL: BIONICLE 0x611b84
static int cpIx = -1;

// GLOBAL: BIONICLE 0x611b88
static float splineHeight = 0.1f;

// GLOBAL: BIONICLE 0x611b8c
static float InfoScaleX = 1.0f;

// GLOBAL: BIONICLE 0x611b90
static float InfoScaleY = 1.0f;

// GLOBAL: BIONICLE 0x611b94
static float SubdivideScale = 0.001f;

// GLOBAL: BIONICLE 0x6cb2c0
static NUQFNT *InfoFont;

// GLOBAL: BIONICLE 0x6cb2c4
static int BezierLengthDepth;

// GLOBAL: BIONICLE 0x6cb2fc
static int BezierDrawDepth;

// GLOBAL: BIONICLE 0x6cb2c8
SplineEditor theSplineEditor;

extern NUMTL *edLevel2dMtl;
extern NUMTL *edLevel3dMtl;

/* Everything the vtable names that has no address of its own here: the deleting destructor
 * (0x536400, shared) and the empty Enter (folded, 0x5af030). */
// SYNTHETIC: BIONICLE 0x536400
// SplineEditor::`scalar deleting destructor'

// FUNCTION: BIONICLE 0x52b100
SplineEditor::SplineEditor() {
    MaxSplines = 32;
    MaxKnots = 32;
    MaxPnts = 32;
    autoGenPnts = 1;
}

// FUNCTION: BIONICLE 0x529310
void SplineEditor::Initialise(VARIPTR &mem, VARIPTR &end, int editmode) {
    int i;

    ((BaseEditor *)this)->BaseEditor::Initialise(mem, end, editmode);
    if (EditMode == 1) {
        Splines = (EdBSpline *)((mem.intaddr + 0xf) & ~0xf);
        mem.intaddr = (mem.intaddr + 0xf) & ~0xf;
        mem.intaddr += MaxSplines * sizeof(EdBSpline);
        Knots = (EdKnot *)((mem.intaddr + 0xf) & ~0xf);
        mem.intaddr = (mem.intaddr + 0xf) & ~0xf;
        mem.intaddr += MaxSplines * MaxKnots * sizeof(EdKnot);
        for (i = 0; i < MaxSplines; i++) {
            Splines[i].knots = &Knots[MaxKnots * i];
        }
        Pnts = (EdPnt *)((mem.intaddr + 0xf) & ~0xf);
        mem.intaddr = (mem.intaddr + 0xf) & ~0xf;
        mem.intaddr += MaxPnts * sizeof(EdPnt);
    }
}

/* The length of a Bezier segment: halves it (de Casteljau) until it is nearly straight. */
// FUNCTION: BIONICLE 0x5293d0
float SplineEditor::BezierLineLength(VuVec *p1, VuVec *c1, VuVec *p2, VuVec *c2) {
    float d;
    VuVec pnts[6];
    float len;

    pnts[0] = (*c1 + *c2) * 0.5f;
    pnts[1] = (*p1 + *c1) * 0.5f;
    pnts[2] = (*p2 + *c2) * 0.5f;
    pnts[3] = (pnts[1] + pnts[0]) * 0.5f;
    pnts[4] = (pnts[2] + pnts[0]) * 0.5f;
    pnts[5] = (pnts[4] + pnts[3]) * 0.5f;
    VU_MAGNITUDE_OF((*p1 + *p2) * 0.5f - pnts[5], d);
    if (!(d < Tolerance) && BezierLengthDepth < 2) {
        BezierLengthDepth++;
        len = BezierLineLength(p1, &pnts[1], &pnts[5], &pnts[3]);
        len += BezierLineLength(&pnts[5], &pnts[4], p2, &pnts[2]);
        BezierLengthDepth--;
        return len;
    }
    VU_MAGNITUDE_OF(*p1 - *p2, len);
    return len;
}

// FUNCTION: BIONICLE 0x5299f0
void SplineEditor::GetPos(VuVec *pos, int ix, int kx, int cx) {
    *pos = Splines[ix].knots[kx].cp[cx];
}

/* Puts pos on the terrain, plus the spline's height. */
// FUNCTION: BIONICLE 0x529a30
__inline int SplineEditor::SnapTerrainHeight(VuVec *pos, EdBSpline *spline) {
    float y;

    y = EdTerrShadow((NUVEC *)pos, 0.0f, 100.0f, 0);
    if (spline) {
        y += spline->height;
    }
    if (y < 2000000.0f) {
        pos->y = y;
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x529a90
void SplineEditor::ShuffleKnots(int ix, int kx, int dist) {
    EdKnot knot;
    EdBSpline *spline;
    int i;

    spline = &Splines[ix];
    if (dist > 0) {
        for (i = spline->numKnots - 1; i >= kx; i--) {
            NuMemMove(&spline->knots[i + dist], &spline->knots[i], sizeof(EdKnot));
        }
    }
    if (dist < 0) {
        for (i = kx; i < spline->numKnots; i++) {
            NuMemMove(&spline->knots[i + dist], &spline->knots[i], sizeof(EdKnot));
        }
    }
}

/* Aims the handles of a knot along the line between its neighbours. */
// FUNCTION: BIONICLE 0x529b50
void SplineEditor::SmoothKnot(int ix, int kx) {
    EdBSpline *spline;
    VuVec prev;
    VuVec next;
    VuVec pos;
    VuVec dir;
    VuVec cp1;
    VuVec cp2;

    spline = &Splines[ix];
    prev.x = 0.0f;
    prev.y = 0.0f;
    prev.z = 0.0f;
    next.x = 0.0f;
    next.y = 0.0f;
    next.z = 0.0f;
    pos = spline->knots[kx].cp[0];
    if (kx > 0 && kx < spline->numKnots - 1) {
        next = spline->knots[kx + 1].cp[0];
        prev = spline->knots[kx - 1].cp[0];
    } else {
        if (kx > 0) {
            next = spline->knots[kx].cp[0];
            prev = spline->knots[kx - 1].cp[0];
        }
        if (kx < spline->numKnots - 1) {
            next = spline->knots[kx + 1].cp[0];
            prev = spline->knots[kx].cp[0];
        }
    }
    dir = (next - prev) * 0.1f;
    cp2 = pos + dir;
    cp1 = pos - dir;
    if (theLevelEditor.Settings.SnapTerrain) {
        SnapTerrainHeight(&cp2, spline);
        SnapTerrainHeight(&cp1, spline);
    }
    spline->knots[kx].cp[2] = cp2;
    spline->knots[kx].cp[1] = cp1;
}

// FUNCTION: BIONICLE 0x529dc0
void SplineEditor::AddPoint(int ix, int kx, VuVec *pos) {
    EdBSpline *spline;

    spline = &Splines[ix];
    if (spline->numKnots < MaxKnots) {
        if (kx < 0) {
            kx = 0;
        }
        if (kx > spline->numKnots) {
            kx = spline->numKnots;
        }
        if (kx < spline->numKnots) {
            ShuffleKnots(ix, kx, 1);
        }
        spline->numKnots++;
        spline->knots[kx].cp[0] = *pos;
        SmoothKnot(ix, kx);
        if (kx > 0) {
            SmoothKnot(ix, kx - 1);
        }
        if (kx < spline->numKnots - 1) {
            SmoothKnot(ix, kx + 1);
        }
    }
}

// FUNCTION: BIONICLE 0x529e60
void SplineEditor::DeletePoint(int ix, int kx) {
    EdKnot knot;
    EdBSpline *spline;

    spline = &Splines[ix];
    int i;
    if (kx >= 0 && kx < Splines[ix].numKnots) {
        for (i = kx + 1; i < spline->numKnots; i++) {
            NuMemMove(&spline->knots[i - 1], &spline->knots[i], sizeof(EdKnot));
        }
        spline->numKnots--;
    }
}

// FUNCTION: BIONICLE 0x529ec0
void SplineEditor::SmoothSpline(int ix) {
    EdBSpline *spline;
    int i;

    spline = &Splines[ix];
    for (i = 0; i < spline->numKnots; i++) {
        SmoothKnot(ix, i);
    }
}

// FUNCTION: BIONICLE 0x529f00
void SplineEditor::SmoothSpline() {
    EdBSpline *spline;
    int i;
    int j;

    for (i = 0; i < numSplines; i++) {
        spline = &Splines[i];
        for (j = 0; j < spline->numKnots; j++) {
            SmoothKnot(i, j);
        }
    }
}

// FUNCTION: BIONICLE 0x52a8c0
void SplineEditor::DrawInfo(int splineIx, int knotIx) {
    int dy;
    int y;

    NuQFntPushPrintMode(2);
    NuQFntPushCoordinateSystem(NUQFNT_CSMODE_PS2);
    NuQFntSet(InfoFont);
    NuQFntSetScale(InfoFont, InfoScaleX, InfoScaleY);
    NuQFntSetColour(InfoFont, 0x80000000);
    dy = (int)NuQFntHeight(InfoFont);
    NuRndrRect2di(0x1c20, 0x870, 0xaa0, dy, 0x60000000, edLevel2dMtl);
    NuRndrRect2di(0x1c20, dy + 0x870, 0xaa0, dy * 6, 0x60808080, edLevel2dMtl);
    y = (int)(NuQFntBaseline(InfoFont) + 2160.0f);
    NuQFntSet(InfoFont);
    NuQFntSetColour(InfoFont, 0x80808080);
    // STRING: BIONICLE 0x5df4f0
    NuQFntPrintEx(InfoFont, 0x1c20, y, 0, "Spline Editor");
    y += dy;
    NuQFntSetColour(InfoFont, 0x80000000);
    // STRING: BIONICLE 0x5df4e8
    NuQFntPrintEx(InfoFont, 0x1c20, y, 0, "Name %s", Splines[splineIx].name);
    y += dy;
    // STRING: BIONICLE 0x5df4d4
    NuQFntPrintEx(InfoFont, 0x1c20, y, 0, "Splines %d/%d/%d", splineIx, numSplines, MaxSplines);
    y += dy;
    // STRING: BIONICLE 0x5df4c4
    NuQFntPrintEx(InfoFont, 0x1c20, y, 0, "Knots %d/%d/%d", knotIx, Splines[splineIx].numKnots, MaxKnots);
    y += dy;
    if (splineIx >= 0 && splineIx < numSplines && knotIx >= 0 && knotIx < Splines[splineIx].numKnots) {
        // STRING: BIONICLE 0x5df4b4
        NuQFntPrintEx(InfoFont, 0x1c20, y, 0, "Knot Data %d", Splines[splineIx].knots[knotIx].type);
        y += dy;
    }
    // STRING: BIONICLE 0x5df4a0
    NuQFntPrintEx(InfoFont, 0x1c20, y, 0, "(%2.2f,%2.2f,%2.2f)", theLevelEditor.edCursorPos.x,
        theLevelEditor.edCursorPos.y, theLevelEditor.edCursorPos.z);
    NuQFntPopPrintMode();
    NuQFntPopCoordinateSystem();
}

// FUNCTION: BIONICLE 0x52aaf0
void SplineEditor::ReadSplines(DATAPTR *ptr) {
    BlockHeader *block;
    int i;
    int n;

    block = ptr->block;
    if (block->type == 3) {
        ptr->s8 += 0x10;
        numSplines = ((BlockMetaData *)ptr->voidptr)->count;
        ptr->s8 += 0x10;
        ReadBuffer((void **)&Splines, ptr->voidptr, numSplines * sizeof(EdBSpline));
        ptr->s8 += numSplines * sizeof(EdBSpline);
        if (EditMode != 0) {
            for (i = 0; i < MaxSplines; i++) {
                Splines[i].knots = &Knots[MaxKnots * i];
            }
        }
        for (i = 0; i < numSplines; i++) {
            n = Splines[i].numKnots;
            if (n > MaxKnots) {
                Splines[i].numKnots = MaxKnots;
            }
            ReadBuffer((void **)&Splines[i].knots, ptr->voidptr, Splines[i].numKnots * sizeof(EdKnot));
            ptr->s8 += n * sizeof(EdKnot);
        }
    }
    ptr->s8 = (char *)block + block->size;
}

// FUNCTION: BIONICLE 0x52ac00
void SplineEditor::WriteSplines(NUFILE fh) {
    int i;

    WriteBeginBlock(fh, 3);
    WriteMetaData(fh, -1, numSplines, 0);
    NuFileWrite(fh, Splines, numSplines * sizeof(EdBSpline));
    for (i = 0; i < numSplines; i++) {
        NuFileWrite(fh, Splines[i].knots, Splines[i].numKnots * sizeof(EdKnot));
    }
    WriteEndBlock(fh);
}

// FUNCTION: BIONICLE 0x52ac80
void SplineEditor::ReadPoints(DATAPTR *ptr) {
    BlockHeader *block;

    block = ptr->block;
    if (block->type == 4) {
        ptr->s8 += 0x10;
        numPnts = ((BlockMetaData *)ptr->voidptr)->count;
        ptr->s8 += 0x10;
        ReadBuffer((void **)&Pnts, ptr->voidptr, numPnts * sizeof(EdPnt));
        ptr->s8 += numPnts * 0x10;
    }
    ptr->s8 = (char *)block + block->size;
}

/* Selects the control point nearest pos (in the ground plane); none if none is within the
 * editor's range. */
// FUNCTION: BIONICLE 0x52acd0
static void SelectPoint(VuVec *pos) {
    int i;
    int j;
    int k;
    float nearest;
    float dist;
    EdKnot *knot;
    VuVec d;
    VuVec a;

    splineIx = -1;
    knotIx = -1;
    cpIx = -1;
    nearest = 3.4028235e38f;
    for (i = 0; i < theSplineEditor.numSplines; i++) {
        for (j = 0; j < theSplineEditor.Splines[i].numKnots; j++) {
            knot = &theSplineEditor.Splines[i].knots[j];
            for (k = 0; k < 3; k++) {
                if ((k == 1 && j == 0) || (k == 2 && j == theSplineEditor.Splines[i].numKnots - 1)) {
                    continue;
                }
                a.x = knot->cp[k].x;
                a.y = 0.0f;
                a.z = knot->cp[k].z;
                a.w = 1.0f;
                d = a - *pos;
                dist = d.Dot(d);
                if (dist < nearest) {
                    nearest = dist;
                    splineIx = i;
                    knotIx = j;
                    cpIx = k;
                }
            }
        }
    }
    if (NuFsqrt(nearest) > theLevelEditor.Settings.Range) {
        splineIx = -1;
        knotIx = -1;
        cpIx = -1;
    }
}

/* The position of the selected control point. */
// FUNCTION: BIONICLE 0x52af90
static int GetSelectedPos(VuVec *pos) {
    if (splineIx != -1 && knotIx != -1 && cpIx != -1) {
        *pos = theSplineEditor.Splines[splineIx].knots[knotIx].cp[cpIx];
        return 1;
    }
    return 0;
}

/* Starts a new, empty spline and selects it. */
// FUNCTION: BIONICLE 0x52aff0
static void NewSpline() {
    EdBSpline *spline;
    int ix;

    if (theSplineEditor.numSplines < theSplineEditor.MaxSplines) {
        ix = theSplineEditor.numSplines;
        knotIx = -1;
        cpIx = -1;
        spline = &theSplineEditor.Splines[ix];
        splineIx = ix;
        theSplineEditor.numSplines++;
        // STRING: BIONICLE 0x5df504
        sprintf(spline->name, "Spline%d", ix);
        spline->numKnots = 0;
        spline->pntIx = 0;
        spline->numPnts = 0;
        spline->step = 0.0f;
        spline->height = 0.5f;
    }
}

// FUNCTION: BIONICLE 0x52b050
void SplineEditor::SelectSpline(int ix) {
    VuVec pos;

    if (ix > 0 && ix < numSplines) {
        splineIx = ix;
        knotIx = 0;
        cpIx = 0;
        pos = Splines[ix].knots[0].cp[0];
        theLevelEditor.edCursorPos = pos;
        edcamSetPos((NUVEC *)&theLevelEditor.edCursorPos);
    }
}

// FUNCTION: BIONICLE 0x52b0c0
void SplineEditor::Render() {
    DrawSplines(splineIx, splineHeight);
    DrawInfo(splineIx, knotIx);
}

// FUNCTION: BIONICLE 0x52b0f0
void SplineEditor::Exit() {
    knotIx = -1;
    cpIx = -1;
}

/* The empty Enter is folded into 0x5af030. */
void SplineEditor::Enter() {
}

// FUNCTION: BIONICLE 0x52b140
char *SplineEditor::GetName() {
    // STRING: BIONICLE 0x5df53c
    return "Splines";
}

// FUNCTION: BIONICLE 0x52b150
static void cbEdSplineSelectSplineMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    theSplineEditor.SelectSpline((int)item->uval);
}

// FUNCTION: BIONICLE 0x52b170
static void cbEdSplineCreateSplineMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *submenu;
    int i;

    submenu = eduiMenuCreate(0xa0, 0x32, 300, 0xfa, EdLevelFnt, cbEdLevelDestroy, "Splines");
    if (submenu) {
        for (i = 0; i < theSplineEditor.numSplines; i++) {
            eduiMenuAddItem(submenu, eduiItemSelCreate(i, &EdLevelAttr, 0, 0, cbEdSplineSelectSplineMenu,
                (char *)&theSplineEditor.Splines[i]));
        }
        eduiMenuFitWidth(submenu, 5);
        eduiMenuAttach(menu, submenu);
    }
}

// FUNCTION: BIONICLE 0x52bb40
void SplineEditor::ShufflePoints(int px, int dist) {
    int i;

    if (dist > 0) {
        for (i = numPnts - 1; i >= px; i--) {
            Pnts[i + dist] = Pnts[i];
        }
    }
    if (dist < 0) {
        for (i = px; i < numPnts; i++) {
            Pnts[i + dist] = Pnts[i];
        }
    }
    numPnts += dist;
    for (i = 0; i < numSplines; i++) {
        if (Splines[i].pntIx >= px) {
            Splines[i].pntIx += dist;
        }
    }
}

/* Moves the spline's points to the end of the point list. */
// FUNCTION: BIONICLE 0x52bff0
void SplineEditor::ShufflePoints(int ix) {
    EdBSpline *spline;
    EdPnt tmp[256];
    int n;

    spline = &Splines[ix];
    n = spline->numPnts;
    if (spline->pntIx + n != numPnts) {
        NuMemMove(tmp, &Pnts[spline->pntIx], n * sizeof(EdPnt));
        ShufflePoints(spline->pntIx + spline->numPnts, -n);
        NuMemMove(&Pnts[numPnts], tmp, n * sizeof(EdPnt));
        spline->pntIx = numPnts;
        numPnts += n;
    }
}

// FUNCTION: BIONICLE 0x52bf60
int SplineEditor::ReadBlock(DATAPTR *ptr) {
    int type;
    int ret;

    ret = 0;
    type = *(int *)ptr->voidptr;
    if (type == 3) {
        ReadSplines(ptr);
        ret = 1;
    } else if (type == 4) {
        ReadPoints(ptr);
        ret = 1;
    }
    return ret;
}

// FUNCTION: BIONICLE 0x52bfa0
void SplineEditor::WriteBlock(NUFILE fh) {
    WriteSplines(fh);
    WriteBeginBlock(fh, 4);
    WriteMetaData(fh, 0x20, numPnts, 0);
    NuFileWrite(fh, Pnts, numPnts * sizeof(EdPnt));
    WriteEndBlock(fh);
}

// FUNCTION: BIONICLE 0x52c4a0
void SplineEditor::GenPoints() {
    int i;

    numPnts = 0;
    for (i = 0; i < numSplines; i++) {
        Splines[i].numPnts = 0;
        Splines[i].pntIx = 0;
    }
    for (i = 0; i < numSplines; i++) {
        GenPoints(i);
    }
}

// FUNCTION: BIONICLE 0x52c870
static void cbEdSplineGenPnts(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (splineIx != -1) {
        theSplineEditor.GenPoints(splineIx);
    }
}

// FUNCTION: BIONICLE 0x52c8b0
static void cbEdSplineGenAllPnts(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    theSplineEditor.GenPoints();
}

// FUNCTION: BIONICLE 0x52c8c0
static void cbEdSplineSmooth(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (splineIx != -1) {
        theSplineEditor.SmoothSpline(splineIx);
        theSplineEditor.GenPoints(splineIx);
    }
}

// FUNCTION: BIONICLE 0x52c910
static void cbEdSplineSmoothAll(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    theSplineEditor.SmoothSpline();
    theSplineEditor.GenPoints();
}

// FUNCTION: BIONICLE 0x52c930
static void cbEdSplineReverseSpline(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (splineIx != -1) {
        theSplineEditor.ReverseSpline(splineIx);
        theSplineEditor.GenPoints(splineIx);
    }
}

// FUNCTION: BIONICLE 0x52c980
void SplineEditor::DeleteSpline(int ix) {
    if (Splines[ix].numPnts > 0) {
        ShufflePoints(ix);
        numPnts -= Splines[ix].numPnts;
    }
    if (ix >= 0 && ix < numSplines) {
        numSplines--;
        for (; ix < numSplines; ix++) {
            NuMemMove(&Splines[ix], &Splines[ix + 1], sizeof(EdBSpline));
        }
        Splines[ix].numKnots = 0;
    }
}

// FUNCTION: BIONICLE 0x52d2c0
static void cbEdSplineDeleteSpline(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (splineIx != -1) {
        theSplineEditor.DeleteSpline(splineIx);
    }
}

// FUNCTION: BIONICLE 0x52d2e0
void SplineEditor::AddMenuItems(EDUIMENU *menu) {
    EdBSpline *spline;
    char *dst;
    char *src;
    char c;

    // STRING: BIONICLE 0x5df5d4
    eduiMenuAddItem(menu, eduiItemSelCreate(1, &EdLevelAttr, 0, 0, cbEdSplineCreateSplineMenu, "Splines.."));
    if (splineIx != -1) {
        spline = &theSplineEditor.Splines[splineIx];
        eduiMenuAddItem(menu, eduiItemTextPickCreate((bh_uintptr_t)spline->name, &EdLevelAttr, cbEdLevelSetText,
            // STRING: BIONICLE 0x5df5c8
            "Spline Name"));
        src = spline->name;
        dst = ((EDUIITEM_TEXTPICK *)edui_last_item)->buff;
        do {
            c = *src++;
            *dst++ = c;
        } while (c);
        ((EDUIITEM_TEXTPICK *)edui_last_item)->maxlen = 32;
        ((EDUIITEM_TEXTPICK *)edui_last_item)->clipbuffer = 1;
        eduiMenuAddItem(menu, eduiItemSliderCreate((bh_uintptr_t)&spline->step, &EdLevelAttr, 0,
            // STRING: BIONICLE 0x5df5bc
            cbEdLevelSetSliderFloat, 0.0f, 50.0f, spline->step, "Spline Step"));
        eduiMenuAddItem(menu, eduiItemSliderCreate((bh_uintptr_t)&spline->height, &EdLevelAttr, 0,
            // STRING: BIONICLE 0x5df5ac
            cbEdLevelSetSliderFloat, 0.0f, 50.0f, spline->height, "Spline Height"));
        eduiMenuAddItem(menu, eduiItemSelCreate(1, &EdLevelAttr, 0, 0, cbEdSplineReverseSpline, "Reverse"));
        // STRING: BIONICLE 0x5df5a4
        eduiMenuAddItem(menu, eduiItemSelCreate(1, &EdLevelAttr, 0, 0, cbEdSplineDeleteSpline, "Delete"));
        eduiMenuAddItem(menu, eduiItemCheckCreate((bh_uintptr_t)&autoGenPnts, &EdLevelAttr, autoGenPnts, 0,
            // STRING: BIONICLE 0x5df594
            cbEdLevelToggleInt, "Auto Gen Pnts"));
        // STRING: BIONICLE 0x5df584
        eduiMenuAddItem(menu, eduiItemSelCreate(1, &EdLevelAttr, 0, 0, cbEdSplineGenPnts, "Gen Spline Pnts"));
        // STRING: BIONICLE 0x5df574
        eduiMenuAddItem(menu, eduiItemSelCreate(1, &EdLevelAttr, 0, 0, cbEdSplineGenAllPnts, "Gen All Pnts"));
        // STRING: BIONICLE 0x5df564
        eduiMenuAddItem(menu, eduiItemSelCreate(0, &EdLevelAttr, 0, 0, cbEdSplineSmooth, "Smooth Spline"));
        // STRING: BIONICLE 0x5df558
        eduiMenuAddItem(menu, eduiItemSelCreate(0, &EdLevelAttr, 0, 0, cbEdSplineSmoothAll, "Smooth All"));
        if (splineIx >= 0 && splineIx < numSplines && knotIx >= 0) {
            if (knotIx < Splines[splineIx].numKnots) {
                eduiMenuAddItem(menu, eduiItemSliderCreateInt((bh_uintptr_t)&Splines[splineIx].knots[knotIx].type,
                    &EdLevelAttr, 0, cbEdLevelSetSliderInt, 0, 100, Splines[splineIx].knots[knotIx].type,
                    // STRING: BIONICLE 0x5df54c
                    "Knot Data"));
            }
        }
    }
}

/* The Bezier segment's point at distance dist along it: bisects t until the length up to
 * the point is dist. */
// FUNCTION: BIONICLE 0x52b200
int SplineEditor::BezierLinePos(VuVec *pos, VuVec *p1, VuVec *c1, VuVec *p2, VuVec *c2, float dist) {
    VuVec pnts[6];
    float t;
    float dt;
    float len;
    float err;
    int i;

    i = 0;
    t = 0.5f;
    dt = 0.25f;
    do {
        {
            VuVec sd;
            VuVec sc = ScaleFwd(1.0f - t, *c2);
            sd = ScaleFwd(t, *c1);
            pnts[0] = sc.AddFwd(sd);
        }
        {
            VuVec sd;
            VuVec sc = ScaleFwd(1.0f - t, *c1);
            sd = ScaleFwd(t, *p1);
            pnts[1] = sc.AddFwd(sd);
        }
        {
            VuVec sd;
            VuVec sc = ScaleFwd(1.0f - t, *p2);
            sd = ScaleFwd(t, *c2);
            pnts[2] = sc.AddFwd(sd);
        }
        {
            VuVec sd;
            VuVec sc = ScaleFwd(1.0f - t, pnts[0]);
            sd = ScaleFwd(t, pnts[1]);
            pnts[3] = sc.AddFwd(sd);
        }
        {
            VuVec sd;
            VuVec sc = ScaleFwd(1.0f - t, pnts[2]);
            sd = ScaleFwd(t, pnts[0]);
            pnts[4] = sc.AddFwd(sd);
        }
        {
            VuVec sd;
            VuVec sc = ScaleFwd(1.0f - t, pnts[4]);
            sd = ScaleFwd(t, pnts[3]);
            pnts[5] = sc.AddFwd(sd);
        }
        pnts[5].w = 1.0f;
        len = BezierLineLength(p1, &pnts[1], &pnts[5], &pnts[3]);
        err = dist - len;
        if (err < 0.0f) {
            err = -err;
        }
        if (!(err > Tolerance)) {
            break;
        }
        if (len > dist) {
            t = dt + t;
        } else {
            t = t - dt;
        }
        i++;
        dt = dt * 0.5f;
    } while (i < 256);
    pos->y = pnts[5].y;
    pos->x = pnts[5].x;
    pos->w = pnts[5].w;
    pos->z = pnts[5].z;
    return 1;
}

// FUNCTION: BIONICLE 0x52bc70
void SplineEditor::ReverseSpline(int ix) {
    EdBSpline *spline;
    EdKnot tmp;
    VuVec v;
    int n;
    int i;

    spline = &Splines[ix];
    n = spline->numKnots / 2;
    for (i = 0; i < n; i++) {
        NuMemMove(&tmp, &spline->knots[i], sizeof(EdKnot));
        NuMemMove(&spline->knots[i], &spline->knots[spline->numKnots - i - 1], sizeof(EdKnot));
        NuMemMove(&spline->knots[spline->numKnots - i - 1], &tmp, sizeof(EdKnot));
    }
    n = spline->numKnots;
    for (i = 0; i < n; i++) {
        v = spline->knots[i].cp[1];
        spline->knots[i].cp[1] = spline->knots[i].cp[2];
        spline->knots[i].cp[2] = v;
    }
}

// FUNCTION: BIONICLE 0x52c090
void SplineEditor::GenBezierPoints(int ix) {
    EdBSpline *spline;
    VuVec pnts[2][3];
    int px;
    unsigned int b;
    int kx;
    int full;
    float dist;
    float len;

    spline = &Splines[ix];
    full = 0;
    if (spline->numPnts == 0) {
        spline->pntIx = numPnts;
    } else {
        if (spline->pntIx + spline->numPnts != numPnts) {
            ShufflePoints(ix);
        }
        numPnts -= spline->numPnts;
        spline->numPnts = 0;
    }
    px = numPnts;
    pnts[0][0] = Splines[ix].knots[0].cp[0];
    pnts[0][1] = Splines[ix].knots[0].cp[1];
    pnts[0][2] = Splines[ix].knots[0].cp[2];
    dist = 0.0f;
    b = 1;
    for (kx = 1; kx < spline->numKnots; kx++) {
        pnts[b][0].x = Splines[ix].knots[kx].cp[0].x;
        pnts[b][0].y = Splines[ix].knots[kx].cp[0].y;
        pnts[b][0].z = Splines[ix].knots[kx].cp[0].z;
        pnts[b][0].w = Splines[ix].knots[kx].cp[0].w;
        pnts[b][1].x = Splines[ix].knots[kx].cp[1].x;
        pnts[b][1].y = Splines[ix].knots[kx].cp[1].y;
        pnts[b][1].z = Splines[ix].knots[kx].cp[1].z;
        pnts[b][1].w = Splines[ix].knots[kx].cp[1].w;
        pnts[b][2] = Splines[ix].knots[kx].cp[2];
        len = BezierLineLength(&pnts[b ^ 1][0], &pnts[b ^ 1][2], &pnts[b][0], &pnts[b][1]);
        while (dist < len) {
            BezierLinePos(&Pnts[px].pos, &pnts[b ^ 1][0], &pnts[b ^ 1][2], &pnts[b][0], &pnts[b][1], dist);
            if (theLevelEditor.Settings.SnapTerrain) {
                SnapTerrainHeight(&Pnts[px].pos, spline);
            }
            spline->numPnts++;
            px++;
            if (spline->numPnts >= 256 || px >= MaxPnts) {
                full = 1;
                break;
            }
            dist += spline->step;
        }
        dist = dist - len;
        if (spline->numPnts >= 256) {
            return;
        }
        if (px >= MaxPnts) {
            return;
        }
        b ^= 1;
    }
    if (!full) {
        numPnts = px;
    }
}

// FUNCTION: BIONICLE 0x52c370
void SplineEditor::GenLinearPoints(int ix) {
    EdBSpline *spline;
    EdKnot *knot;
    int px;
    int kx;

    spline = &Splines[ix];
    if (spline->numPnts == 0) {
        spline->pntIx = numPnts;
    } else {
        if (spline->pntIx + spline->numPnts != numPnts) {
            ShufflePoints(ix);
        }
        numPnts -= spline->numPnts;
        spline->numPnts = 0;
    }
    px = numPnts;
    for (kx = 0; kx < spline->numKnots; kx++) {
        knot = &Splines[ix].knots[kx];
        *(_VUVEC *)&Pnts[px].pos = *(_VUVEC *)&knot->cp[0]; // PS2's _VUVEC copy, as the original (0x52c3e3-0x52c403)
        if (theLevelEditor.Settings.SnapTerrain) {
            SnapTerrainHeight(&Pnts[px].pos, spline);
        }
        spline->numPnts++;
        px++;
        if (spline->numPnts >= 256) {
            return;
        }
        if (px >= MaxPnts) {
            return;
        }
    }
    numPnts = px;
}

// FUNCTION: BIONICLE 0x529f60
void SplineEditor::DrawBezierLine(VuVec *p1, VuVec *c1, VuVec *p2, VuVec *c2, NUMTL *mtl, NUCOLOUR32 col) {
    float d1;
    float d2;
    VuVec pnts[6];
    VuVec cp;
    VuVec &a = pnts[0];
    VuVec &b = pnts[1];
    VuVec &c = pnts[2];
    VuVec &ab = pnts[3];
    VuVec &bc = pnts[4];
    VuVec &abc = pnts[5];
    VuVec d;

    cp.x = global_camera.mtx._30;
    cp.y = global_camera.mtx._31;
    cp.z = global_camera.mtx._32;
    d = *p1 - cp;
    d1 = d.Dot(d);
    d = *p2 - cp;
    d2 = d.Dot(d);
    if (d2 < d1) {
        d1 = d2;
    }
    if (d1 < 5.5f) {
        d1 = 5.5f;
    }
    d = *p2 - *p1;
    d2 = d.Dot(d);
    if (d2 > SubdivideScale * d1 && BezierDrawDepth < 16) {
        BezierDrawDepth++;
        a = (*c1 + *c2) * 0.5f;
        b = (*c1 + *p1) * 0.5f;
        c = (*c2 + *p2) * 0.5f;
        ab = (a + b) * 0.5f;
        bc = (a + c) * 0.5f;
        abc = (ab + bc) * 0.5f;
        DrawBezierLine(p1, &b, &abc, &ab, mtl, col);
        DrawBezierLine(&abc, &bc, p2, &c, mtl, col);
        BezierDrawDepth--;
        return;
    }
    NUVTX_TC1 vtx[2];
    vtx[0].pnt.x = p1->x;
    vtx[0].pnt.y = p1->y;
    vtx[0].pnt.z = p1->z;
    vtx[0].diffuse = col;
    vtx[1].pnt.x = p2->x;
    vtx[1].pnt.y = p2->y;
    vtx[1].pnt.z = p2->z;
    vtx[1].diffuse = col;
    NuRndrLine3d(vtx, mtl, NULL);
}

// FUNCTION: BIONICLE 0x52a410
void SplineEditor::DrawBezierSpline(int sx, float h, int hilight) {
    EdBSpline *spline;
    Pt4 pnts[2][3];
    int cols[3] = {0x80008000, 0x80800000, 0x80000080};
    VuVec *src;
    int a;
    int i;
    int k;

    spline = &Splines[sx];
    a = 0;
    for (i = 0; i < 3; i++) {
        src = &Splines[sx].knots[0].cp[i];
        *(VuVec *)&pnts[0][i] = *src;
        pnts[0][i].y += h;
        if (hilight && i != 1 && (spline->numKnots != 1 || i != 2)) {
            EdDrawCircle((VuVec &)pnts[0][i], 0.2f, cols[i]);
        }
    }
    EdDrawCross((VuVec &)pnts[0][0], 0.5f, NuRandInt());
    for (k = 1; k < spline->numKnots; k++) {
        a ^= 1;
        for (i = 0; i < 3; i++) {
            src = &Splines[sx].knots[k].cp[i];
            *(VuVec *)&pnts[a][i] = *src;
            pnts[a][i].y += h;
            if (hilight && (k != spline->numKnots - 1 || i != 2)) {
                EdDrawCircle((VuVec &)pnts[a][i], 0.2f, cols[i]);
            }
        }
        if (hilight) {
            DrawBezierLine((VuVec *)&pnts[a ^ 1][0], (VuVec *)&pnts[a ^ 1][2], (VuVec *)&pnts[a][0],
                (VuVec *)&pnts[a][1], edLevel3dMtl, 0x80008080);
        } else {
            EdDrawLine((VuVec &)pnts[a ^ 1][0], (VuVec &)pnts[a][0], 0x80808080);
        }
    }
    if (hilight) {
        for (i = 0; i < spline->numPnts; i++) {
            EdDrawCross(Pnts[spline->pntIx + i].pos, 0.5f, 0xffffffff);
        }
    }
}

// FUNCTION: BIONICLE 0x52a680
void SplineEditor::DrawLinearSpline(int sx, float h, int hilight) {
    EdBSpline *spline;
    Pt4 pnts[2][3];
    int a;
    int k;
    int i;

    spline = &Splines[sx];
    pnts[0][0] = *(Pt4 *)&spline->knots[0].cp[0];
    pnts[0][0].y += h;
    a = 0;
    if (hilight) {
        EdDrawCircle((VuVec &)pnts[0][0], 0.2f, 0x80008000);
    }
    EdDrawCross((VuVec &)pnts[0][0], 0.5f, NuRandInt());
    for (k = 1; k < spline->numKnots; k++) {
        a ^= 1;
        pnts[a][0] = *(Pt4 *)&Splines[sx].knots[k].cp[0];
        pnts[a][0].y += h;
        if (hilight) {
            EdDrawCircle((VuVec &)pnts[a][0], 0.2f, 0x80008000);
            EdDrawLine((VuVec &)pnts[a ^ 1][0], (VuVec &)pnts[a][0], 0x80008080);
        } else {
            EdDrawLine((VuVec &)pnts[a ^ 1][0], (VuVec &)pnts[a][0], 0x80808080);
        }
    }
    if (hilight) {
        for (i = 0; i < spline->numPnts; i++) {
            EdDrawCross(Pnts[spline->pntIx + i].pos, 0.5f, 0xffffffff);
        }
    }
}

// FUNCTION: BIONICLE 0x52a840
void SplineEditor::DrawSplines(int splineIx, float h) {
    int i;

    for (i = 0; i < numSplines; i++) {
        if (Splines[i].step < 0.1f) {
            DrawLinearSpline(i, h, i == splineIx);
        } else {
            DrawBezierSpline(i, h, i == splineIx);
        }
    }
}

// FUNCTION: BIONICLE 0x52c510
void SplineEditor::Serialise(EdStream &Stream) {
    int i;
    int j;
    int k;
    EdBSpline *spline;
    EdKnot *knot;
    EdPnt *pnt;

    if (Stream.BeginBlock("Splines")) {
        Stream.SerialiseBuffer(&numSplines, 4, 1);
        Stream.SerialiseBuffer(&numPnts, 4, 1);
        Stream.SerialiseBuffer(&autoGenPnts, 4, 1);
        if (Stream.Direction == 1 && EditMode == 0) {
            Splines = (EdBSpline *)((GuiMemBuf *)Stream.Mem)->MemAllocCall(numSplines * sizeof(EdBSpline), 16, 1);
        }
        for (i = 0; i < numSplines; i++) {
            spline = &Splines[i];
            // STRING: BIONICLE 0x5d30b0
            if (Stream.BeginBlock("Spline")) {
                Stream.SerialiseString(spline->name, 0x20);
                Stream.SerialiseBuffer(&spline->numKnots, 4, 1);
                Stream.SerialiseBuffer(&spline->pntIx, 4, 1);
                Stream.SerialiseBuffer(&spline->numPnts, 4, 1);
                Stream.SerialiseBuffer(&spline->step, 4, 1);
                Stream.SerialiseBuffer(&spline->type, 4, 1);
                if (Stream.Version < 2) {
                    spline->height = 0.5f;
                } else {
                    Stream.SerialiseBuffer(&spline->height, 4, 1);
                }
                if (Stream.Direction == 1 && EditMode == 0) {
                    spline->knots = (EdKnot *)Stream.Mem->MemAllocClear(spline->numKnots * sizeof(EdKnot), 16);
                }
                for (j = 0; j < spline->numKnots; j++) {
                    knot = &spline->knots[j];
                    for (k = 0; k < 3; k++) {
                        Stream.SerialiseBuffer(&knot->cp[k].x, 4, 1);
                        Stream.SerialiseBuffer(&knot->cp[k].y, 4, 1);
                        Stream.SerialiseBuffer(&knot->cp[k].z, 4, 1);
                    }
                    Stream.SerialiseBuffer(&knot->type, 4, 1);
                }
                Stream.EndBlock();
            }
        }
        if (Stream.Direction == 1 && EditMode == 0) {
            Pnts = (EdPnt *)Stream.Mem->MemAllocClear(numPnts * sizeof(EdPnt), 16);
        }
        // STRING: BIONICLE 0x5df544
        if (Stream.BeginBlock("Points")) {
            for (i = 0; i < numPnts; i++) {
                pnt = &Pnts[i];
                Stream.SerialiseBuffer(&pnt->pos.x, 4, 1);
                Stream.SerialiseBuffer(&pnt->pos.y, 4, 1);
                Stream.SerialiseBuffer(&pnt->pos.z, 4, 1);
                Stream.SerialiseBuffer(&pnt->type, 4, 1);
            }
            Stream.EndBlock();
        }
        if (Stream.Direction == 1 && numPnts < 0 && EditMode == 1) {
            GenPoints();
        }
        Stream.EndBlock();
    }
}

/* Process's knot-moving loop (0x52d06f-0x52d1c6), an inline in the PS2 (its stdump lists k, cx, knot, fence
 * under Process): inlined, kx and the loop's slots land where the original has them. The knot gets all four
 * floats of each moved point (0x52d17e: the w copy). */
static __forceinline void ShiftKnots(SplineEditor *ed, VuVec *cps, VuVec &delta) {
    EdBSpline *spline;
    EdKnot *knot;
    int kx;
    int i;

    spline = &ed->Splines[splineIx];
    for (kx = 0; kx < spline->numKnots; kx++) {
        cps[1] = spline->knots[kx].cp[1];
        cps[2] = spline->knots[kx].cp[2];
        cps[0] = spline->knots[kx].cp[0];
        knot = &spline->knots[kx];
        for (i = 0; i < 3; i++) {
            cps[i].x += delta.x;
            cps[i].y += delta.y;
            cps[i].z += delta.z;
            if (theLevelEditor.Settings.SnapTerrain) {
                ed->SnapTerrainHeight(&cps[i], NULL);
            }
            knot->cp[i] = cps[i];
        }
        spline = &ed->Splines[splineIx];
    }
}

// FUNCTION: BIONICLE 0x52ca00
void SplineEditor::Process(EdInputContext &Input) {
    VuVec pos;
    VuVec probe;
    VuVec delta;
    VuVec cps[3];
    EdBSpline *spline;
    EdKnot *knot;
    int pressed;
    int buttons;
    int released;
    int i;
    int kx;

    pressed = Input.pressed;
    buttons = Input.buttons;
    released = Input.released;
    if (numSplines != 0) {
        if (pressed & 0x1000) {
            splineIx++;
            if (splineIx < 0 || splineIx >= numSplines) {
                splineIx = 0;
            }
            if (knotIx < 0 || knotIx >= Splines[splineIx].numKnots) {
                knotIx = 0;
            }
            pos = Splines[splineIx].knots[knotIx].cp[0];
            theLevelEditor.edCursorPos = pos;
            edcamSetPos((NUVEC *)&theLevelEditor.edCursorPos);
            knotIx = 0;
        }
        if (pressed & 0x4000) {
            splineIx--;
            if (splineIx < 0 || splineIx >= numSplines) {
                splineIx = numSplines - 1;
            }
            if (knotIx < 0 || knotIx >= Splines[splineIx].numKnots) {
                knotIx = 0;
            }
            pos = Splines[splineIx].knots[knotIx].cp[0];
            theLevelEditor.edCursorPos = pos;
            edcamSetPos((NUVEC *)&theLevelEditor.edCursorPos);
            knotIx = 0;
        }
        if (pressed & 0x2000) {
            knotIx++;
            if (splineIx < 0 || splineIx >= numSplines) {
                splineIx = 0;
            }
            if (knotIx < 0 || knotIx >= Splines[splineIx].numKnots) {
                knotIx = 0;
            }
            pos = Splines[splineIx].knots[knotIx].cp[0];
            theLevelEditor.edCursorPos = pos;
            edcamSetPos((NUVEC *)&theLevelEditor.edCursorPos);
        }
        if (pressed & 0x8000) {
            knotIx--;
            if (splineIx < 0 || splineIx >= numSplines) {
                splineIx = 0;
            }
            if (knotIx < 0 || knotIx >= Splines[splineIx].numKnots) {
                knotIx = Splines[splineIx].numKnots - 1;
            }
            pos = Splines[splineIx].knots[knotIx].cp[0];
            theLevelEditor.edCursorPos = pos;
            edcamSetPos((NUVEC *)&theLevelEditor.edCursorPos);
        }
    }
    pos = theLevelEditor.edCursorPos;
    if (theLevelEditor.Settings.SnapTerrain) {
        float cy;
        int snapped;

        snapped = SnapTerrainHeight(&pos, NULL);
        cy = pos.y;
        if (snapped) {
            cy = pos.y + splineHeight;
        }
        theLevelEditor.edCursorPos.Set(pos.x, cy, pos.z);
        edcamSetPos((NUVEC *)&theLevelEditor.edCursorPos);
    }
    probe = pos;
    probe.y = 0.0f;
    if (pressed & 0xc0) {
        SelectPoint(&probe);
        if (GetSelectedPos(&pos)) {
            theLevelEditor.edCursorPos.Set(pos.x, pos.y + splineHeight, pos.z);
            edcamSetPos((NUVEC *)&theLevelEditor.edCursorPos);
            probe = pos;
            probe.y = 0.0f;
        }
    }
    if (splineIx != -1) {
        if (knotIx != -1 && cpIx != -1 && (buttons & 0x40)) {
            spline = &Splines[splineIx];
            knot = &spline->knots[knotIx];
            if (cpIx == 0) {
                cps[0] = spline->knots[knotIx].cp[0];
                cps[1] = spline->knots[knotIx].cp[1];
                cps[2] = spline->knots[knotIx].cp[2];
                delta = pos - cps[0];
                for (i = 0; i < 3; i++) {
                    cps[i].x += delta.x;
                    cps[i].y += delta.y;
                    cps[i].z += delta.z;
                    if (theLevelEditor.Settings.SnapTerrain) {
                        SnapTerrainHeight(&cps[i], NULL);
                    }
                    knot->cp[i] = cps[i];
                }
            } else {
                knot->cp[cpIx] = pos;
            }
        }
        if (splineIx != -1 && knotIx != -1 && cpIx != -1 && (buttons & 0x40) && (buttons & 0x1000)) {
            GetPos(&probe, splineIx, knotIx, cpIx);
            delta = pos - probe;
            ShiftKnots(this, cps, delta);
        }
    }
    if (pressed & 0x20) {
        if (splineIx == -1) {
            NewSpline();
        }
        if (splineIx != -1) {
            AddPoint(splineIx, knotIx, &pos);
        }
    }
    if (splineIx != -1 && knotIx != -1 && cpIx != -1 && (pressed & 0x10)) {
        DeletePoint(splineIx, knotIx);
        cpIx = knotIx = -1;
        if (Splines[splineIx].numKnots == 0) {
            DeleteSpline(splineIx);
            splineIx = -1;
        }
    }
    if (!((released & 0x70) && autoGenPnts)) {
        return;
    }
    GenPoints(splineIx);
    
}
