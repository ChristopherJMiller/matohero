#ifndef RADARMAP_H
#define RADARMAP_H

extern "C" {
#include "numath.h"
#include "nutypes.h"
#include "numtl.h"
#include "nurndr.h"
}

/* gameapi/radarmap/radarmap.cpp: the in-game radar's map (original names and layouts from
 * the PS2 prototype's debug info). */

struct vertex2d {
    float x;
    float y;
};

/* The radar's texture cut to the circle, as a fan of up to 12 points. */
struct RDR_SEGMENT {
    vertex2d uv[12];
    vertex2d coord[12];
    int index[12];
    int numPoints;
};

/* One of the four map textures in memory. */
struct radarmemslot_s {
    int CurrentIdent;
    int DebugCol;
    int DebugRow;
    int BlockTimer;
    int Used;
    int TexId;
    NUMTL *Mtl;
    VARIPTR BufferStart;
    VARIPTR BufferPntr;
    VARIPTR BufferEnd;
};

typedef radarmemslot_s RADARMEMSLOT;

struct RadarMap {
    int mode_3d;
    NUMTX drawmtx;
    NUVEC pos3d;
    NUVEC scale3d;
    void (*MapLoadFN)(int, RADARMEMSLOT *);
    float origin_x;
    float origin_z;
    float facingAngle;
    vertex2d circlePoints[8];
    float mapRadius;
    float xPos;
    float yPos;
    float aspect;
    float mapScale;
    float ScalePlayerCoordX;
    float ScalePlayerCoordY;
    float MemSize;
    int ReqIdent[2][2];
    NUMTL *MapMtl[2][2];
    int activeQuadrant;
    float activeCoordX;
    float activeCoordY;
    int MapBlockTime;
    RADARMEMSLOT RadarMemSlot[2][2];
    int RadarMapActive;
    char *BaseMapPath;

    void Init(VARIPTR *Buffer, VARIPTR *BufferEnd, char *path, char *scenename, char *radarlevelname, void (*loadfn)(int, RADARMEMSLOT *), int mode_3d);
    void SetPosition(float x, float z, int ang);
    void Draw(NUMTX *mtx, float radius, float xScreenPos, float yScreenPos, float aspect, float radarmapscale);
    void Process(void);
    void FreeMapSegments(void);
    void cropToCircle2(vertex2d centrePoint, float radius, RDR_SEGMENT *segment, float x1, float y1, float x2, float y2);
    void drawSegment3D(RDR_SEGMENT *segment, float angle, float radius, float x1, float x2, float y1, float y2, float realWidth, float realHeight, vertex2d pos, NUMTL *material, NUCOLOUR32 col);
    void drawSegment(RDR_SEGMENT *segment, float angle, float radius, float x1, float x2, float y1, float y2, float realWidth, float realHeight, vertex2d pos, NUMTL *material, NUCOLOUR32 col);
    void CalcMapSegment(void);
    RADARMEMSLOT *FindRadarMemSlot(int ReqIdent);
    RADARMEMSLOT *FindRadarMemSlotNotUsed(void);
    void InitMap(char *BaseName, VARIPTR *Buffer, VARIPTR *BufferEnd);
    void InitMapSegmentSlot(RADARMEMSLOT *Slot, float SizeK, VARIPTR *Buffer, VARIPTR *BufferEnd);
    void BGLoadMapSegment(int id, RADARMEMSLOT *Slot);
};

#endif
