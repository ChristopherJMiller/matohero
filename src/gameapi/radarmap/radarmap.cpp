#include "radarmap.h"

extern "C" {
#include "numem.h"
#include "numtx.h"
#include "nuvec.h"
#include "nutex.h"
#include "nustring.h"
#include "nurndr.h"
#include "nutrig.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
}

/* gameapi/radarmap/radarmap.cpp: the in-game radar (mini-map): the map is a 2x2 set of
 * textures streamed in around the player and drawn through a circular window. Names are
 * the originals from the PS2 prototype's debug info; the PC code is the same apart from
 * the 3D mode (drawSegment3D). Gameapi is built with /Op. */

/* The slot ident for "no segment", the map material's sort priority, and the segment
 * lookup's results. */
// GLOBAL: BIONICLE 0x63901c
static int ROGUEIDENT = 0x7fffffff;

// GLOBAL: BIONICLE 0x639020
static int col1 = 0x80808080;

// GLOBAL: BIONICLE 0x639024
static int radar_sort_pri = 9;

// GLOBAL: BIONICLE 0x3533330
int Column;

// GLOBAL: BIONICLE 0x3533344
int Row;

/* Empty in the PC build. */
static void NuDebugMsg(char *msg) {
}

/* Whether the two coordinates are within 0.01 of each other. */
static __forceinline int NearCoord(float a, float b) {
    return a == b || (a < b && a + 0.01f > b) || (a > b && a - 0.01f < b);
}

/* Inserts a corner of the window into the segment's outline at point i (the points from i on
 * move up one). */
#define RDR_INSERT(at, from, cx, cy)                                          \
    do {                                                                      \
        int k;                                                                \
        for (k = segment->numPoints; k > (from); k--) {                       \
            segment->coord[k] = segment->coord[k - 1];                        \
        }                                                                     \
        segment->coord[(at) + 1].x = (cx);                                    \
        segment->coord[(at) + 1].y = (cy);                                    \
        found = 1;                                                            \
    } while (0)

/* Cuts the radar's circle (as the 8 points of circlePoints) to the window (x1,y1)-(x2,y2) of
 * the map texture: the segment gets the outline of the circle's polygon inside the window,
 * the corners of the window it covers added, then the points outside the circle of the given
 * centre and radius pulled onto it. */
// FUNCTION: BIONICLE 0x594210
void RadarMap::cropToCircle2(vertex2d centrePoint, float radius, RDR_SEGMENT *segment, float x1, float y1, float x2, float y2) {
    float r2;
    int i;
    int within_x;
    NUVEC seg2;
    NUVEC radar1;
    NUVEC radar2;
    NUVEC scaled;
    int within_y;
    int found;
    int other_point;
    float xx, yy;

    segment->numPoints = 0;
    NUVEC seg1;
    seg1.z = 0.0f;
    radar1.z = 0.0f;
    {
    vertex2d mins, maxs;
    mins.y = 999999.0f;
    mins.x = 999999.0f;
    maxs.x = -999999.0f;
    maxs.y = -999999.0f;
    i = 0;
    if (i < 8) {
        do {
            float s, t;
            vertex2d *cp;
            cp = &circlePoints[i];

            if (cp->x < mins.x) {
                mins.x = cp->x;
            }
            if (cp->x > maxs.x) {
                maxs.x = cp->x;
            }
            if (cp->y < mins.y) {
                mins.y = cp->y;
            }
            if (cp->y > maxs.y) {
                maxs.y = cp->y;
            }
            within_x = 0;
            if (x1 < cp->x) {
                within_x = 1;
            }
            if (x2 > cp->x) {
                within_x--;
            }
            within_y = 0;
            if (y1 < cp->y) {
                within_y = 1;
            }
            if (y2 > cp->y) {
                within_y--;
            }
            if (!within_x && !within_y) {
                segment->index[segment->numPoints] = segment->numPoints;
                other_point = segment->numPoints;
                segment->coord[other_point].x = cp->x;
                segment->coord[other_point].y = cp->y;
                segment->numPoints++;
            } else {
                if (1 == within_y) {
                    yy = y2;
                } else if (within_y == -1) {
                    yy = y1;
                }
                if (within_y == 1 || within_y == -1) {
                    seg2.x = x2 - x1;
                    seg2.z = 0.0f;
                    seg2.y = 0.0f;
                    seg1.z = 0.0f;
                    other_point = (i + 7) % 8;
                    seg1.x = x1;
                    seg1.y = yy;
                    radar1.x = circlePoints[other_point].x;
                    radar1.y = circlePoints[other_point].y;
                    radar2.x = cp->x - radar1.x;
                    radar2.y = cp->y - radar1.y;
                    if (NuLineLineIntersect(&radar1, &radar2, &seg1, &seg2, &s, &t) && s > 0.0f && s < 1.0f && t > 0.0f && t < 1.0f) {
                        NuVecScale(&scaled, &radar2, s);
                        scaled.z = 0.0f;
                        scaled.y = scaled.y + radar1.y;
                        scaled.x = scaled.x + radar1.x;
                        segment->index[segment->numPoints] = segment->numPoints;
                        segment->coord[segment->numPoints].x = scaled.x;
                        segment->coord[segment->numPoints].y = scaled.y;
                        segment->numPoints++;
                    }
                    other_point = (i + 1) % 8;
                    radar1.x = cp->x;
                    radar1.y = cp->y;
                    radar2.x = circlePoints[other_point].x - radar1.x;
                    radar2.y = circlePoints[other_point].y - radar1.y;
                    if (NuLineLineIntersect(&radar1, &radar2, &seg1, &seg2, &s, &t) && s > 0.0f && s < 1.0f && t > 0.0f && t < 1.0f) {
                        NuVecScale(&scaled, &radar2, s);
                        scaled.z = 0.0f;
                        scaled.y = scaled.y + radar1.y;
                        scaled.x = scaled.x + radar1.x;
                        segment->index[segment->numPoints] = segment->numPoints;
                        segment->coord[segment->numPoints].x = scaled.x;
                        segment->coord[segment->numPoints].y = scaled.y;
                        segment->numPoints++;
                    }
                }
                if (1 == within_x) {
                    xx = x2;
                } else if (within_x == -1) {
                    xx = x1;
                }
                if (within_x == 1 || within_x == -1) {
                    seg2.y = y2 - y1;
                    seg2.x = 0.0f;
                    seg2.z = 0.0f;
                    seg1.z = 0.0f;
                    seg1.y = y1;
                    other_point = (i + 7) % 8;
                    seg1.x = xx;
                    radar1.x = circlePoints[other_point].x;
                    radar1.y = circlePoints[other_point].y;
                    radar2.x = cp->x - radar1.x;
                    radar2.y = cp->y - radar1.y;
                    if (NuLineLineIntersect(&seg1, &seg2, &radar1, &radar2, &s, &t) && s > 0.0f && s < 1.0f && t > 0.0f && t < 1.0f) {
                        NuVecScale(&scaled, &seg2, s);
                        scaled.z = 0.0f;
                        scaled.y = scaled.y + seg1.y;
                        scaled.x = scaled.x + seg1.x;
                        segment->index[segment->numPoints] = segment->numPoints;
                        segment->coord[segment->numPoints].x = scaled.x;
                        segment->coord[segment->numPoints].y = scaled.y;
                        segment->numPoints++;
                    }
                    other_point = (i + 1) % 8;
                    radar1.x = cp->x;
                    radar1.y = cp->y;
                    radar2.x = circlePoints[other_point].x - radar1.x;
                    radar2.y = circlePoints[other_point].y - radar1.y;
                    if (NuLineLineIntersect(&seg1, &seg2, &radar1, &radar2, &s, &t) && s > 0.0f && s < 1.0f && t > 0.0f && t < 1.0f) {
                        NuVecScale(&scaled, &seg2, s);
                        scaled.x = scaled.x + seg1.x;
                        scaled.z = 0.0f;
                        scaled.y = scaled.y + seg1.y;
                        segment->index[segment->numPoints] = segment->numPoints;
                        segment->coord[segment->numPoints].x = scaled.x;
                        segment->coord[segment->numPoints].y = scaled.y;
                        segment->numPoints++;
                    }
                }
            }
            i++;
        } while (8 > i);
    }
    }
    found = 0;
    i = 0;
    do {
        int nxt;
        if (segment->numPoints <= i) {
            break;
        }
        nxt = (i + 1) % segment->numPoints;
        if ((NearCoord(segment->coord[i].x, x1) && NearCoord(segment->coord[nxt].y, y1)) || (NearCoord(segment->coord[nxt].x, x1) && NearCoord(segment->coord[i].y, y1))) {
            RDR_INSERT(i, i, x1, y1);
        }
        if ((NearCoord(segment->coord[i].x, x1) && NearCoord(segment->coord[nxt].y, y2)) || (NearCoord(segment->coord[nxt].x, x1) && NearCoord(segment->coord[i].y, y2))) {
            RDR_INSERT(i, i, x1, y2);
        }
        if ((NearCoord(segment->coord[i].x, x2) && NearCoord(segment->coord[nxt].y, y1)) || (NearCoord(segment->coord[nxt].x, x2) && NearCoord(segment->coord[i].y, y1))) {
            RDR_INSERT(i, i + 1, x2, y1);
        }
        if ((NearCoord(segment->coord[i].x, x2) && NearCoord(segment->coord[nxt].y, y2)) || (NearCoord(segment->coord[nxt].x, x2) && NearCoord(segment->coord[i].y, y2))) {
            RDR_INSERT(i, i, x2, y2);
            segment->index[segment->numPoints] = segment->numPoints;
            segment->numPoints++;
        } else if (found) {
            segment->index[segment->numPoints] = segment->numPoints;
            segment->numPoints++;
        }
        i = i + 1;
    } while (!found);
    r2 = radius * radius;
    segment->coord[segment->numPoints] = segment->coord[0];
    segment->index[segment->numPoints] = segment->numPoints;
    segment->numPoints++;
    for (i = 0; i < segment->numPoints; i++) {
        NUVEC point;
        point.x = segment->coord[i].x - centrePoint.x;
        point.z = 0.0f;
        point.y = segment->coord[i].y - centrePoint.y;
        if (!(NuVecMagSqr(&point) > r2)) {
            continue;
        }
        NuVecNorm(&point, &point);
        NuVecScale(&point, &point, radius);
        segment->coord[i].x = point.x + centrePoint.x;
        segment->coord[i].y = point.y + centrePoint.y;
    }
}

/* Shifts a triangle's three texture coordinates (every other float) back into 0..1 when they
 * lie past one edge. */
// FUNCTION: BIONICLE 0x595230
static void FixTC(float *tc) {
    int n;
    int gt;
    int lt;

    lt = 0;
    gt = 0;
    for (n = 0; n < 3; n++) {
        if (tc[n * 2] > 1.0f) {
            gt = 1;
        }
        if (tc[n * 2] < 0.0f) {
            lt = 1;
        }
    }
    if (gt) {
        if (lt) {
            NuDebugMsg("Texture coord out of range in both positive and negative aspect");
        }
        for (n = 0; n < 3; n++) {
            tc[n * 2] -= 1.0f;
        }
    } else if (lt) {
        for (n = 0; n < 3; n++) {
            tc[n * 2] += 1.0f;
        }
    }
}

/* The same, for coordinates within a hair of the edges: counts them, shifts, then clamps. */
// FUNCTION: BIONICLE 0x595310
static void FixTC2(float *tc) {
    int n;
    int gt;
    int lt;

    lt = 0;
    gt = 0;
    for (n = 0; n < 3; n++) {
        if (tc[n * 2] >= 0.9999f) {
            gt++;
        }
        if (tc[n * 2] <= 0.0001f) {
            lt++;
        }
    }
    if (lt == 3) {
        for (n = 0; n < 3; n++) {
            tc[n * 2] += 1.0f;
        }
    }
    if (gt == 3) {
        for (n = 0; n < 3; n++) {
            tc[n * 2] -= 1.0f;
        }
    }
    for (n = 0; n < 3; n++) {
        if (tc[n * 2] > 1.0f) {
            tc[n * 2] = 1.0f;
        }
        if (tc[n * 2] < 0.0f) {
            tc[n * 2] = 0.0f;
        }
    }
}

/* Draws one fan of the map's circular window as 2D triangles, rotated by angle. */
// FUNCTION: BIONICLE 0x595460
void RadarMap::drawSegment(RDR_SEGMENT *segment, float angle, float radius, float x1, float x2, float y1, float y2, float realWidth, float realHeight, vertex2d pos, NUMTL *material, NUCOLOUR32 col) {
    float rndrPoints[26];
    float sin;
    float cos;
    vertex2d cornerPoint;
    vertex2d centrePoint;
    float cornerPointX;
    float cornerPointY;
    int triPoints[6];
    float triUV[6];
    float uoff, voff;
    int i;

    if (segment->numPoints > 0) {
        centrePoint.x = 0.0f;
        centrePoint.y = 0.0f;
        for (i = 0; i < segment->numPoints; i++) {
            centrePoint.x += segment->coord[i].x;
            centrePoint.y += segment->coord[i].y;
        }
        centrePoint.x /= (float)segment->numPoints;
        centrePoint.y /= (float)segment->numPoints;
        sin = NU_SIN_LUT((int)(angle * 182.04445f));
        cos = NU_SIN_LUT(0x4000 - (int)(angle * -182.04445f));
        for (i = 0; i < segment->numPoints; i++) {
            if (i > 11) {
                return;
            }
            cornerPoint.x = segment->coord[i].x - radius;
            cornerPoint.y = segment->coord[i].y - radius;
            rndrPoints[i * 2] = (cos * cornerPoint.x - cornerPoint.y * sin) + radius;
            rndrPoints[i * 2 + 1] = cornerPoint.x * sin + cornerPoint.y * cos + radius;
        }
        for (i = 0; i < segment->numPoints; i++) {
            if (i > 11) {
                return;
            }
            rndrPoints[i * 2] = pos.x + rndrPoints[i * 2];
            rndrPoints[i * 2 + 1] = aspect * rndrPoints[i * 2 + 1] + pos.y;
        }
        cornerPoint.x = centrePoint.x - radius;
        cornerPoint.y = centrePoint.y - radius;
        cornerPointY = cornerPoint.y * cos + cornerPoint.x * sin + radius;
        cornerPointX = (cornerPoint.x * cos - cornerPoint.y * sin) + radius;
        cornerPointX = cornerPointX + pos.x;
        cornerPointY = cornerPointY * aspect + pos.y;
        for (i = 0; i < segment->numPoints - 1; i++) {
            if (i > 10) {
                return;
            }
            triPoints[0] = (int)cornerPointX;
            triPoints[1] = (int)cornerPointY;
            triPoints[2] = (int)rndrPoints[i * 2];
            triPoints[3] = (int)rndrPoints[i * 2 + 1];
            triPoints[4] = (int)rndrPoints[i * 2 + 2];
            triPoints[5] = (int)rndrPoints[i * 2 + 3];
            if (x1 != 0.0f) {
                triUV[0] = (centrePoint.x - x1) / realWidth;
                triUV[2] = (segment->coord[i].x - x1) / realWidth;
                triUV[4] = (segment->coord[i + 1].x - x1) / realWidth;
            } else {
                uoff = 1.0f - x2 / realWidth;
                triUV[0] = centrePoint.x / realWidth + uoff;
                triUV[2] = segment->coord[i].x / realWidth + uoff;
                triUV[4] = segment->coord[i + 1].x / realWidth + uoff;
            }
            if (y1 != 0.0f) {
                triUV[1] = (centrePoint.y - y1) / realWidth;
                triUV[3] = (segment->coord[i].y - y1) / realWidth;
                triUV[5] = (segment->coord[i + 1].y - y1) / realWidth;
            } else {
                voff = 1.0f - y2 / realHeight;
                triUV[1] = centrePoint.y / realWidth + voff;
                triUV[3] = segment->coord[i].y / realWidth + voff;
                triUV[5] = segment->coord[i + 1].y / realWidth + voff;
            }
            FixTC2(&triUV[0]);
            FixTC2(&triUV[1]);
            if (material != NULL) {
                NuRndrTriStrip2di(triPoints, triUV, 3, col, material);
            }
        }
        triPoints[0] = (int)cornerPointX;
        triPoints[1] = (int)cornerPointY;
        triPoints[2] = (int)rndrPoints[segment->numPoints * 2 - 2];
        triPoints[3] = (int)rndrPoints[segment->numPoints * 2 - 1];
        triPoints[4] = (int)rndrPoints[0];
        triPoints[5] = (int)rndrPoints[1];
        {
            float triUV[6];

            if (x1 != 0.0f) {
                triUV[0] = (centrePoint.x - x1) / realWidth;
                triUV[2] = (segment->coord[segment->numPoints - 1].x - x1) / realWidth;
                triUV[4] = (segment->coord[0].x - x1) / realWidth;
            } else {
                uoff = 1.0f - x2 / realWidth;
                triUV[0] = centrePoint.x / realWidth + uoff;
                triUV[2] = segment->coord[segment->numPoints - 1].x / realWidth + uoff;
                triUV[4] = segment->coord[0].x / realWidth + uoff;
            }
            if (y1 != 0.0f) {
                triUV[1] = (centrePoint.y - y1) / realWidth;
                triUV[3] = (segment->coord[segment->numPoints - 1].y - y1) / realWidth;
                triUV[5] = (segment->coord[0].y - y1) / realWidth;
            } else {
                voff = 1.0f - y2 / realHeight;
                triUV[1] = centrePoint.y / realWidth + voff;
                triUV[3] = segment->coord[segment->numPoints - 1].y / realWidth + voff;
                triUV[5] = segment->coord[0].y / realWidth + voff;
            }
            FixTC2(&triUV[0]);
            FixTC2(&triUV[1]);
            if (material != NULL) {
                NuRndrTriStrip2di(triPoints, triUV, 3, col, material);
            }
        }
    }
}

/* The same fan as 3D vertices, transformed by the map's draw matrix. */
// FUNCTION: BIONICLE 0x595aa0
void RadarMap::drawSegment3D(RDR_SEGMENT *segment, float angle, float radius, float x1, float x2, float y1, float y2, float realWidth, float realHeight, vertex2d pos, NUMTL *material, NUCOLOUR32 col) {
    float rndrPoints[26];
    float sin;
    float cos;
    NUMTX mtx;
    NUVTX_TC1 vtx[6];
    int n;
    vertex2d cornerPoint;
    vertex2d centrePoint;
    float cornerPointX;
    float cornerPointY;
    float triPoints[6];
    float triUV[6];
    float uoff, voff;
    int i;

    NuMtxSetTranslation(&mtx, &pos3d);
    NuMtxPreScale(&mtx, &scale3d);
    NuMtxMul(&mtx, &mtx, &drawmtx);
    if (segment->numPoints != 0) {
        centrePoint.x = 0.0f;
        centrePoint.y = 0.0f;
        for (i = 0; i < segment->numPoints; i++) {
            centrePoint.x += segment->coord[i].x;
            centrePoint.y += segment->coord[i].y;
        }
        centrePoint.x /= (float)segment->numPoints;
        centrePoint.y /= (float)segment->numPoints;
        sin = NU_SIN_LUT((int)(angle * 182.04445f));
        cos = -NU_SIN_LUT(0x4000 - (int)(angle * -182.04445f));
        for (i = 0; i < segment->numPoints; i++) {
            if (i > 11) {
                return;
            }
            cornerPoint.x = segment->coord[i].x - radius;
            cornerPoint.y = segment->coord[i].y - radius;
            rndrPoints[i * 2] = (cornerPoint.x * cos - cornerPoint.y * sin) + radius;
            rndrPoints[i * 2 + 1] = cornerPoint.x * sin + cornerPoint.y * cos + radius;
        }
        for (i = 0; i < segment->numPoints; i++) {
            if (i > 11) {
                return;
            }
            rndrPoints[i * 2] = pos.x + rndrPoints[i * 2];
            rndrPoints[i * 2 + 1] = aspect * rndrPoints[i * 2 + 1] + pos.y;
        }
        cornerPoint.x = centrePoint.x - radius;
        cornerPoint.y = centrePoint.y - radius;
        cornerPointX = (cornerPoint.x * cos - cornerPoint.y * sin) + radius;
        cornerPointY = cornerPoint.y * cos + cornerPoint.x * sin + radius;
        cornerPointX = cornerPointX + pos.x;
        cornerPointY = cornerPointY * aspect + pos.y;
        for (i = 0; i < segment->numPoints - 1; i++) {
            if (i > 10) {
                return;
            }
            triPoints[0] = cornerPointX;
            triPoints[1] = cornerPointY;
            triPoints[2] = rndrPoints[i * 2];
            triPoints[3] = rndrPoints[i * 2 + 1];
            triPoints[4] = rndrPoints[i * 2 + 2];
            triPoints[5] = rndrPoints[i * 2 + 3];
            if (x1 != 0.0f) {
                triUV[0] = (centrePoint.x - x1) / realWidth;
                triUV[2] = (segment->coord[i].x - x1) / realWidth;
                triUV[4] = (segment->coord[i + 1].x - x1) / realWidth;
            } else {
                uoff = 1.0f - x2 / realWidth;
                triUV[0] = centrePoint.x / realWidth + uoff;
                triUV[2] = segment->coord[i].x / realWidth + uoff;
                triUV[4] = segment->coord[i + 1].x / realWidth + uoff;
            }
            if (y1 != 0.0f) {
                triUV[1] = (centrePoint.y - y1) / realWidth;
                triUV[3] = (segment->coord[i].y - y1) / realWidth;
                triUV[5] = (segment->coord[i + 1].y - y1) / realWidth;
            } else {
                voff = 1.0f - y2 / realHeight;
                triUV[1] = centrePoint.y / realWidth + voff;
                triUV[3] = segment->coord[i].y / realWidth + voff;
                triUV[5] = segment->coord[i + 1].y / realWidth + voff;
            }
            FixTC(&triUV[0]);
            FixTC(&triUV[1]);
            if (material != NULL) {
                for (n = 0; n < 3; n++) {
                    vtx[n].pnt.x = triPoints[n * 2];
                    vtx[n].pnt.y = triPoints[n * 2 + 1];
                    vtx[n].pnt.z = 0.0f;
                    vtx[n].diffuse = col;
                    vtx[n].tc[0] = triUV[n * 2];
                    vtx[n].tc[1] = triUV[n * 2 + 1];
                }
                vtx[5] = vtx[2];
                vtx[4] = vtx[2];
                vtx[3] = vtx[2];
                NuRndrTriStrip3dClip(vtx, 3, &mtx, material);
            }
        }
        triPoints[0] = (float)(int)cornerPointX;
        triPoints[1] = (float)(int)cornerPointY;
        triPoints[2] = (float)(int)rndrPoints[segment->numPoints * 2 - 2];
        triPoints[3] = (float)(int)rndrPoints[segment->numPoints * 2 - 1];
        triPoints[4] = (float)(int)rndrPoints[0];
        triPoints[5] = (float)(int)rndrPoints[1];
        if (x1 != 0.0f) {
            triUV[0] = (centrePoint.x - x1) / realWidth;
            triUV[2] = (segment->coord[segment->numPoints - 1].x - x1) / realWidth;
            triUV[4] = (segment->coord[0].x - x1) / realWidth;
        } else {
            uoff = 1.0f - x2 / realWidth;
            triUV[0] = centrePoint.x / realWidth + uoff;
            triUV[2] = segment->coord[segment->numPoints - 1].x / realWidth + uoff;
            triUV[4] = segment->coord[0].x / realWidth + uoff;
        }
        if (y1 != 0.0f) {
            triUV[1] = (centrePoint.y - y1) / realWidth;
            triUV[3] = (segment->coord[segment->numPoints - 1].y - y1) / realWidth;
            triUV[5] = (segment->coord[0].y - y1) / realWidth;
        } else {
            voff = 1.0f - y2 / realHeight;
            triUV[1] = centrePoint.y / realWidth + voff;
            triUV[3] = segment->coord[segment->numPoints - 1].y / realWidth + voff;
            triUV[5] = segment->coord[0].y / realWidth + voff;
        }
        FixTC(&triUV[0]);
        FixTC(&triUV[1]);
        if (material != NULL) {
            for (n = 0; n < 3; n++) {
                vtx[n].pnt.x = triPoints[n * 2];
                vtx[n].pnt.y = triPoints[n * 2 + 1];
                vtx[n].pnt.z = 0.0f;
                vtx[n].diffuse = col;
                vtx[n].tc[0] = triUV[n * 2];
                vtx[n].tc[1] = triUV[n * 2 + 1];
            }
            vtx[5] = vtx[2];
            vtx[4] = vtx[2];
            vtx[3] = vtx[2];
            NuRndrTriStrip3dClip(vtx, 3, &mtx, material);
        }
    }
}

/* Draws the radar at (xScreenPos, yScreenPos): the circle's outline points, then the four
 * map textures around the player, each cropped to the circle, flat or in 3D. */
// FUNCTION: BIONICLE 0x5962e0
void RadarMap::Draw(NUMTX *mtx, float radius, float xScreenPos, float yScreenPos, float aspect, float radarmapscale) {
    float diameter;
    RDR_SEGMENT segments[4];
    float segWidth;
    float segHeight;
    float middleX;
    float middleY;
    float oneX;
    float oneY;
    float twoX;
    float twoY;
    float threeX;
    float threeY;
    vertex2d cp;
    vertex2d drawPos;
    int ang;
    int i;

    if (RadarMapActive) {
        mapScale = radarmapscale;
        xPos = xScreenPos;
        mapRadius = radius;
        yPos = yScreenPos;
        this->aspect = aspect;
        if (mtx != NULL) {
            drawmtx = *mtx;
        }
        diameter = radius + radius;
        for (i = 0, ang = 0; i < 8; i++, ang += 0x2000) {
            circlePoints[i].x = NU_SIN_LUT(ang) * radius;
            circlePoints[i].y = -NU_COS_LUT(ang) * radius;
        }
        for (i = 0; i < 8; i++) {
            circlePoints[i].x += radius;
            circlePoints[i].y += radius;
        }
        segWidth = diameter * mapScale;
        segHeight = diameter * mapScale;
        middleX = radius - segWidth * activeCoordX;
        middleY = radius - segHeight * activeCoordY;
        switch (activeQuadrant) {
        case 1:
            oneX = middleX - segWidth;
            oneY = middleY;
            twoX = middleX - segWidth;
            twoY = middleY - segHeight;
            threeX = middleX;
            threeY = middleY - segHeight;
            break;
        case 2:
            oneX = middleX;
            oneY = middleY - segHeight;
            twoX = middleX + segWidth;
            twoY = middleY - segHeight;
            threeX = middleX + segWidth;
            threeY = middleY;
            break;
        case 3:
            oneX = middleX;
            oneY = middleY + segHeight;
            twoX = middleX - segWidth;
            twoY = middleY + segHeight;
            threeX = middleX - segWidth;
            threeY = middleY;
            break;
        case 4:
            oneX = middleX + segWidth;
            oneY = middleY;
            twoX = middleX + segWidth;
            twoY = middleY + segHeight;
            threeX = middleX;
            threeY = middleY + segHeight;
            break;
        default:
            oneX = 0.0f;
            oneY = 0.0f;
            twoX = 0.0f;
            twoY = 0.0f;
            threeX = 0.0f;
            threeY = 0.0f;
            break;
        }
        cp.x = radius;
        cp.y = radius;
        cropToCircle2(cp, radius, &segments[0], middleX, middleY, middleX + segWidth, middleY + segHeight);
        cropToCircle2(cp, radius, &segments[1], oneX, oneY, oneX + segWidth, oneY + segHeight);
        cropToCircle2(cp, radius, &segments[2], twoX, twoY, twoX + segWidth, twoY + segHeight);
        cropToCircle2(cp, radius, &segments[3], threeX, threeY, threeX + segWidth, threeY + segHeight);
        drawPos.x = xPos;
        drawPos.y = yPos;
        NuRndrPushCoordMode(0);
        if (mode_3d) {
            drawSegment3D(&segments[0], facingAngle, radius, middleX, middleX + segWidth, middleY, middleY + segHeight, segWidth, segHeight, drawPos, MapMtl[0][0], 0x80808080);
            drawSegment3D(&segments[1], facingAngle, radius, middleX, middleX + segWidth, middleY, middleY + segHeight, segWidth, segHeight, drawPos, MapMtl[0][1], 0x80808080);
            drawSegment3D(&segments[2], facingAngle, radius, middleX, middleX + segWidth, middleY, middleY + segHeight, segWidth, segHeight, drawPos, MapMtl[1][0], 0x80808080);
            drawSegment3D(&segments[3], facingAngle, radius, middleX, middleX + segWidth, middleY, middleY + segHeight, segWidth, segHeight, drawPos, MapMtl[1][1], 0x80808080);
        } else {
            drawSegment(&segments[0], facingAngle, radius, middleX, middleX + segWidth, middleY, middleY + segHeight, segWidth, segHeight, drawPos, MapMtl[0][0], 0x80808080);
            drawSegment(&segments[1], facingAngle, radius, middleX, middleX + segWidth, middleY, middleY + segHeight, segWidth, segHeight, drawPos, MapMtl[0][1], 0x80808080);
            drawSegment(&segments[2], facingAngle, radius, middleX, middleX + segWidth, middleY, middleY + segHeight, segWidth, segHeight, drawPos, MapMtl[1][0], 0x80808080);
            drawSegment(&segments[3], facingAngle, radius, middleX, middleX + segWidth, middleY, middleY + segHeight, segWidth, segHeight, drawPos, MapMtl[1][1], 0x80808080);
        }
        NuRndrPopCoordMode();
    }
}

/* Loads one map segment's texture into a slot (a background-load callback). */
// FUNCTION: BIONICLE 0x596a30
void RadarMap::BGLoadMapSegment(int id, RADARMEMSLOT *Slot) {
    char FileName[256];
    int Column;
    int Row;
    int FileRowIdent;
    int FileColIdent;

    Slot->CurrentIdent = id;
    Column = id / 1000;
    Row = id - Column * 1000 - 500;
    Slot->DebugRow = Row;
    FileRowIdent = abs(Row);
    Column -= 500;
    Slot->DebugCol = Column;
    FileColIdent = abs(Column);
    sprintf(FileName, "%s", BaseMapPath);
    if (Column < 0) {
        // STRING: BIONICLE 0x5f0ccc
        sprintf(FileName, "%sm%03d", FileName, FileColIdent);
    } else {
        // STRING: BIONICLE 0x5f0cc4
        sprintf(FileName, "%sp%03d", FileName, FileColIdent);
    }
    if (Row < 0) {
        sprintf(FileName, "%sm%03d", FileName, FileRowIdent);
    } else {
        sprintf(FileName, "%sp%03d", FileName, FileRowIdent);
    }
    Slot->BufferPntr = Slot->BufferStart;
    Slot->TexId = NuTexRead(FileName, &Slot->BufferPntr, Slot->BufferEnd);
    if (Slot->TexId == 0) {
        // STRING: BIONICLE 0x5f0cb8
        sprintf(FileName, "%smissing", BaseMapPath);
        Slot->TexId = NuTexRead(FileName, &Slot->BufferPntr, Slot->BufferEnd);
    }
    if (Slot->TexId != 0) {
        if (mode_3d != 0) {
            Slot->Mtl = NuMtlCreate(1);
            Slot->Mtl->sort_pri = (short)radar_sort_pri;
        } else {
            Slot->Mtl = NuMtlCreate(1);
        }
        Slot->Mtl->attrib.alpha = 1;
        Slot->Mtl->attrib.atst = 1;
        Slot->Mtl->attrib.zmode = 3;
        Slot->Mtl->attrib.aref = 0;
        Slot->Mtl->attrib.cull = 2;
        Slot->Mtl->attrib.lighting = 2;
        Slot->Mtl->tid = (short)Slot->TexId;
        Slot->Mtl->attrib.utc = 1;
        Slot->Mtl->attrib.vtc = 1;
        NuMtlUpdate(Slot->Mtl);
    } else {
        Slot->Mtl = NULL;
    }
}

/* Clears a slot and gives it SizeK kilobytes of the buffer. */
__inline void RadarMap::InitMapSegmentSlot(RADARMEMSLOT *Slot, float SizeK, VARIPTR *Buffer, VARIPTR *BufferEnd) {
    int SizeBytes;

    SizeBytes = (int)(SizeK * 1024.0f);
    memset(Slot, 0, sizeof(RADARMEMSLOT));
    Slot->CurrentIdent = ROGUEIDENT;
    Slot->BlockTimer = 2;
    Slot->BufferStart.intaddr = (Buffer->intaddr + 15) & ~15;
    Buffer->intaddr = ((Buffer->intaddr + 15) & ~15) + SizeBytes;
    Slot->BufferEnd.intaddr = (Buffer->intaddr + 15) & ~15;
    Slot->BufferPntr = *Buffer;
}

/* Sets up the four slots' buffers and the map's base path. */
// FUNCTION: BIONICLE 0x596c60
void RadarMap::InitMap(char *BaseName, VARIPTR *Buffer, VARIPTR *BufferEnd) {
    int i;
    int j;

    if (MemSize == 0.0f) {
        MemSize = 40.0f;
    }
    BaseMapPath = BaseName;
    for (i = 0; i < 2; i++) {
        for (j = 0; j < 2; j++) {
            InitMapSegmentSlot(&RadarMemSlot[i][j], MemSize, Buffer, BufferEnd);
        }
    }
    RadarMapActive = 1;
}

/* A slot not wanted by the current four segments, or NULL. */
__inline RADARMEMSLOT *RadarMap::FindRadarMemSlotNotUsed(void) {
    int i;
    int j;

    for (i = 0; i < 2; i++) {
        for (j = 0; j < 2; j++) {
            if (RadarMemSlot[i][j].Used == 0) {
                return &RadarMemSlot[i][j];
            }
        }
    }
    return NULL;
}

/* The slot holding a segment, or NULL. */
// FUNCTION: BIONICLE 0x596d60
RADARMEMSLOT *RadarMap::FindRadarMemSlot(int ReqIdent) {
    int i;
    int j;

    if (ReqIdent != ROGUEIDENT) {
        for (i = 0; i < 2; i++) {
            for (j = 0; j < 2; j++) {
                if (RadarMemSlot[i][j].CurrentIdent == ReqIdent) {
                    return &RadarMemSlot[i][j];
                }
            }
        }
    }
    return NULL;
}

/* Works out which four segments the player's position needs, frees slots not wanted and
 * requests the missing ones. */
// FUNCTION: BIONICLE 0x596dc0
void RadarMap::CalcMapSegment(void) {
    float Xcoord;
    float Ycoord;
    RADARMEMSLOT *Slot;
    int i;
    int j;

    Xcoord = origin_x;
    Ycoord = origin_z;
    Xcoord /= ScalePlayerCoordX;
    Ycoord /= ScalePlayerCoordY;
    Column = (int)Xcoord;
    Row = (int)Ycoord;
    activeCoordX = Xcoord - (float)Column;
    activeCoordY = Ycoord - (float)Row;
    if (activeCoordX < 0.0f) {
        activeCoordX += 1.0f;
        Column--;
    }
    if (activeCoordY < 0.0f) {
        activeCoordY += 1.0f;
        Row--;
    }
    activeQuadrant = 1;
    if (activeCoordX >= 0.5f) {
        activeQuadrant = 2;
    }
    if (activeCoordY >= 0.5f) {
        activeQuadrant += 2;
    }
    ReqIdent[0][0] = Column * 1000 + 500500 + Row;
    switch (activeQuadrant) {
    case 1:
        ReqIdent[0][1] = ReqIdent[0][0] - 1000;
        ReqIdent[1][0] = ReqIdent[0][0] - 1001;
        ReqIdent[1][1] = ReqIdent[0][0] - 1;
        break;
    case 2:
        ReqIdent[0][1] = ReqIdent[0][0] - 1;
        ReqIdent[1][0] = ReqIdent[0][0] + 999;
        ReqIdent[1][1] = ReqIdent[0][0] + 1000;
        break;
    case 3:
        ReqIdent[0][1] = ReqIdent[0][0] + 1;
        ReqIdent[1][0] = ReqIdent[0][0] - 999;
        ReqIdent[1][1] = ReqIdent[0][0] - 1000;
        break;
    case 4:
        ReqIdent[0][1] = ReqIdent[0][0] + 1000;
        ReqIdent[1][0] = ReqIdent[0][0] + 1001;
        ReqIdent[1][1] = ReqIdent[0][0] + 1;
        break;
    }
    for (i = 0; i < 2; i++) {
        for (j = 0; j < 2; j++) {
            RadarMemSlot[i][j].Used = 0;
        }
    }
    for (i = 0; i < 2; i++) {
        for (j = 0; j < 2; j++) {
            Slot = FindRadarMemSlot(ReqIdent[i][j]);
            if (Slot != NULL) {
                Slot->Used = 1;
            }
        }
    }
    for (i = 0; i < 2; i++) {
        for (j = 0; j < 2; j++) {
            int Ident = ReqIdent[i][j];

            Slot = FindRadarMemSlot(Ident);
            if (Slot != NULL) {
                MapMtl[i][j] = Slot->Mtl;
            } else if (Ident != ROGUEIDENT) {
                MapMtl[i][j] = NULL;
                Slot = FindRadarMemSlotNotUsed();
                if (Slot != NULL) {
                    if (Slot->CurrentIdent != ROGUEIDENT) {
                        if (Slot->TexId != 0) {
                            NuTexDestroy(Slot->TexId);
                        }
                        Slot->TexId = 0;
                        if (Slot->Mtl != NULL) {
                            NuMtlDestroy(Slot->Mtl);
                        }
                        Slot->Mtl = NULL;
                        Slot->BlockTimer = MapBlockTime;
                        Slot->CurrentIdent = ROGUEIDENT;
                    } else if (Slot->BlockTimer != 0) {
                        Slot->BlockTimer--;
                    } else if (MapLoadFN != NULL) {
                        MapLoadFN(Ident, Slot);
                    }
                }
            }
        }
    }
}

/* Releases the slots' textures and materials. */
// FUNCTION: BIONICLE 0x597130
void RadarMap::FreeMapSegments(void) {
    int i;
    int j;

    if (RadarMapActive != 0) {
        for (i = 0; i < 2; i++) {
            for (j = 0; j < 2; j++) {
                if (RadarMemSlot[i][j].TexId != 0) {
                    NuTexDestroy(RadarMemSlot[i][j].TexId);
                }
                RadarMemSlot[i][j].TexId = 0;
                if (RadarMemSlot[i][j].Mtl != NULL) {
                    NuMtlDestroy(RadarMemSlot[i][j].Mtl);
                }
                RadarMemSlot[i][j].Mtl = NULL;
            }
        }
    }
}

/* Sets the player's map position and facing (a 16.16 angle, as degrees from 180). */
// FUNCTION: BIONICLE 0x597190
void RadarMap::SetPosition(float x, float z, int ang) {
    if (this != NULL) {
        origin_x = x;
        origin_z = z;
        facingAngle = (float)ang / 65536.0f * 360.0f + 180.0f;
    }
}

/* Starts the radar: the map's files are "<path>/map/<scenename>_<radarlevelname>...". */
// FUNCTION: BIONICLE 0x5971d0
void RadarMap::Init(VARIPTR *Buffer, VARIPTR *BufferEnd, char *path, char *scenename, char *radarlevelname, void (*loadfn)(int, RADARMEMSLOT *), int mode_3d) {
    char *BaseName;

    mapRadius = 0.0f;
    xPos = 0.0f;
    yPos = 0.0f;
    MapLoadFN = loadfn;
    MapBlockTime = 0;
    RadarMapActive = 0;
    MemSize = 0.0f;
    mapScale = 1.0f;
    this->mode_3d = mode_3d;
    ScalePlayerCoordX = 73.2f;
    ScalePlayerCoordY = -73.2f;
    if (path != NULL) {
        BaseName = Buffer->s8;
        // STRING: BIONICLE 0x5f0cd4
        sprintf(BaseName, "%s/map/%s_%s", path, scenename, radarlevelname);
        Buffer->intaddr = (NuStrLen(BaseName) + 0x10 + Buffer->intaddr) & ~0xf;
        InitMap(BaseName, Buffer, BufferEnd);
    }
}

/* Streams segments in once the radar is running. */
// FUNCTION: BIONICLE 0x597280
void RadarMap::Process(void) {
    if (RadarMapActive != 0) {
        CalcMapSegment();
    }
}
