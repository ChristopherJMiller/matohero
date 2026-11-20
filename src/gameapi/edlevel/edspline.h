#ifndef EDSPLINE_H
#define EDSPLINE_H

#include "edcontrol.h"

/* The spline editor (gameapi/edlevel/edspline.cpp). C++; the types and names are the PS2's. */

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

// VTABLE: BIONICLE 0x5df510
class SplineEditor : public BaseEditor {
public:
    int MaxSplines;
    int MaxKnots;
    int MaxPnts;
    int numSplines;
    EdBSpline *Splines;
    EdKnot *Knots;
    int numPnts;
    EdPnt *Pnts;
    int autoGenPnts;

    SplineEditor();
    void SetDefaults(int MAXSPLINES, int MAXKNOTS, int MAXPNTS);
    virtual void Initialise(VARIPTR &mem, VARIPTR &end, int editmode);
    virtual char *GetName();
    virtual int ReadBlock(DATAPTR *ptr);
    virtual void WriteBlock(NUFILE fh);
    virtual void Serialise(EdStream &Stream);
    virtual void Enter();
    virtual void Exit();
    virtual void Process(EdInputContext &Input);
    virtual void Render();
    virtual void AddMenuItems(EDUIMENU *menu);

    float BezierLineLength(VuVec *p1, VuVec *c1, VuVec *p2, VuVec *c2);
    int BezierLinePos(VuVec *pos, VuVec *p1, VuVec *c1, VuVec *p2, VuVec *c2, float dist);
    void GetPos(VuVec *pos, int ix, int kx, int cx);
    __inline int SnapTerrainHeight(VuVec *pos, EdBSpline *spline);
    void ShuffleKnots(int ix, int kx, int dist);
    void SmoothKnot(int ix, int kx);
    void AddPoint(int ix, int kx, VuVec *pos);
    void DeletePoint(int ix, int kx);
    void DeleteSpline(int ix);
    void ShufflePoints(int px, int dist);
    void ShufflePoints(int ix);
    void GenBezierPoints(int ix);
    void GenLinearPoints(int ix);
    __inline void GenPoints(int ix) {
        if (Splines[ix].step < 0.1f) {
            GenLinearPoints(ix);
        } else {
            GenBezierPoints(ix);
        }
    }
    void GenPoints();
    void SmoothSpline(int ix);
    void SmoothSpline();
    void ReverseSpline(int ix);
    void DrawBezierLine(VuVec *p1, VuVec *c1, VuVec *p2, VuVec *c2, NUMTL *mtl, NUCOLOUR32 col);
    void DrawBezierSpline(int sx, float h, int hilight);
    void DrawLinearSpline(int sx, float h, int hilight);
    void DrawSplines(int splineIx, float h);
    void DrawInfo(int splineIx, int knotIx);
    void ReadSplines(DATAPTR *ptr);
    void WriteSplines(NUFILE fh);
    void ReadPoints(DATAPTR *ptr);
    void SelectSpline(int ix);
};

extern SplineEditor theSplineEditor;

#endif
