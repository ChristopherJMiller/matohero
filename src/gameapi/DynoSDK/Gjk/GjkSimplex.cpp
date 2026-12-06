#include <math.h>
#include <string.h>
extern "C" {
#include "numtx.h"
#include "nuvec.h"
#include "nuvu0.h"
}
#include "Gjk/GjkSimplex.h"
#include "Gjk/GjkFacet.h"
#include "Gjk/GjkConvex.h"

/* gameapi/DynoSDK/Gjk/GjkSimplex.cpp: the expanding-polytope (EPA) penetration depth, with
 * its facet heap and pool (PS2 names; PC addresses). */

#define FLT_MAX_ 3.402823466e+38f

// GLOBAL: BIONICLE 0x3543c40
static GjkFacet *facetHeap[20];

// GLOBAL: BIONICLE 0x3543c90
static int num_facets;

// GLOBAL: BIONICLE 0x3543c94
static int freeFacet;

// GLOBAL: BIONICLE 0x3543c98
static int NumEdges;

// GLOBAL: BIONICLE 0x3543ca0
static VuVec pBuf[10];

// GLOBAL: BIONICLE 0x3543d40
static VuVec yBuf[10];

// GLOBAL: BIONICLE 0x3543de0
static DT_Edge EdgeBuffer[100];

// GLOBAL: BIONICLE 0x3544100
static GjkFacet facetBuf[20];

// GLOBAL: BIONICLE 0x3544880
static VuVec qBuf[10];

// GLOBAL: BIONICLE 0x63902c
int SmallestFace = -1;

// GLOBAL: BIONICLE 0x639030
float MinSqrDist = FLT_MAX_;

/* In this file, where UpdateEdgeCache and ComputeDeterminants are not defined, so each
 * call is preceded by the `mov ecx, esi` the original has. */
// FUNCTION: BIONICLE 0x5a8f70
void GjkSimplex::AddVertex(VuVec &v) {
    LastPointIndex = 0;
    LastPoint = 1;
    while (SimplexMap & LastPoint) {
        LastPointIndex++;
        LastPoint <<= 1;
    }
    Simplex[LastPointIndex] = v;
    Simplex[LastPointIndex].w = v.Dot(v);
    PointMap = SimplexMap | LastPoint;
    UpdateEdgeCache();
    ComputeDeterminants();
}

/* Copies the simplex's support points, compacted, out of the simplex. */
// FUNCTION: BIONICLE 0x5b2620
char GjkSimplex::GetSimplex(VuVec *p, VuVec *q, VuVec *y) {
    char i;
    char bit;
    char n;

    n = 0;
    for (i = 0, bit = 1; i < 4; i++, bit <<= 1) {
        if (SimplexMap & bit) {
            p[n] = SupportA[i];
            q[n] = SupportB[i];
            y[n] = Simplex[i];
            n++;
        }
    }
    return n;
}

// FUNCTION: BIONICLE 0x5b26e0
bool GjkFacet::isClosestInternal() {
    return m_lambda1 >= 0.0f && m_lambda2 >= 0.0f && m_lambda1 + m_lambda2 <= m_det;
}

// FUNCTION: BIONICLE 0x5b2720
VuVec GjkFacet::getClosestPoint(VuVec *verts) {
    VuVec &p0 = verts[m_indices[0]];

    return p0 + (((verts[m_indices[1]] - p0) * m_lambda1).AddFwd((verts[m_indices[2]] - p0) * m_lambda2)) * (1.0f / m_det);
}

// FUNCTION: BIONICLE 0x5b2920
void GjkFacet::silhouette(VuVec &w, DT_Edge *EdgeBuffer, int &NumEdges) {
    NumEdges = 0;
    m_obsolete = true;
    m_adjFacets[0]->silhouette(m_adjEdges[0], w, EdgeBuffer, NumEdges);
    m_adjFacets[1]->silhouette(m_adjEdges[1], w, EdgeBuffer, NumEdges);
    m_adjFacets[2]->silhouette(m_adjEdges[2], w, EdgeBuffer, NumEdges);
}

// FUNCTION: BIONICLE 0x5b2970
void PushFacet(GjkFacet *Facet) {
    facetHeap[num_facets++] = Facet;
    if (Facet->m_dist2 < MinSqrDist) {
        MinSqrDist = Facet->m_dist2;
        SmallestFace = num_facets - 1;
    }
}

// FUNCTION: BIONICLE 0x5b29b0
GjkFacet *PopFacet() {
    GjkFacet *F;
    int i;

    if (num_facets == 0) {
        return 0;
    }
    F = facetHeap[SmallestFace];
    facetHeap[SmallestFace] = facetHeap[--num_facets];
    MinSqrDist = FLT_MAX_;
    for (i = 0; i < num_facets; i++) {
        if (facetHeap[i]->m_dist2 < MinSqrDist) {
            MinSqrDist = facetHeap[i]->m_dist2;
            SmallestFace = i;
        }
    }
    return F;
}

/* The facet pool: a bump allocator over facetBuf. */
__inline void *GjkFacet::operator new(size_t size) {
    return &facetBuf[freeFacet++];
}

/* Makes a facet of the polytope's vertices i0, i1, i2 and queues it if its closest point is
 * inside it and between the two depth bounds; 0 when the pool is full or it is degenerate. */
// FUNCTION: BIONICLE 0x5b2ae0
GjkFacet *AddFacet(int i0, int i1, int i2, float lower, float upper) {
    if (freeFacet < 20) {
        GjkFacet *Facet = new GjkFacet(i0, i1, i2);

        if (Facet->computeClosest(yBuf)) {
            if (Facet->isClosestInternal() && lower <= Facet->m_dist2 && Facet->m_dist2 <= upper) {
                PushFacet(Facet);
            }
            return Facet;
        }
    }
    return 0;
}

static __inline float AbsF(float f) {
    float r;

    *(int *)&r = *(int *)&f & 0x7fffffff;
    return r;
}

/* The dot products the original computed, each with its own term grouping. */
static __inline float DotYZX(VuVec &n, VuVec &v) {
    return (n.y * v.y + n.z * v.z) + n.x * v.x;
}
static __inline float DotXZY(VuVec &n, VuVec &v) {
    return (n.x * v.x + n.z * v.z) + n.y * v.y;
}
static __inline float DotZXY(VuVec &n, VuVec &v) {
    return (n.z * v.z + n.x * v.x) + n.y * v.y;
}

/* Whether the origin is inside the tetrahedron v0 v1 v2 v3: it is on the same side of each
 * face as the opposite vertex. */
// FUNCTION: BIONICLE 0x5b2b70
bool OriginInTetrahedron(VuVec &v0, VuVec &v1, VuVec &v2, VuVec &v3) {
    VuVec A;
    VuVec B;
    VuVec normal1;
    VuVec normal2;
    VuVec normal3;
    VuVec normal4;

    A = v1 - v0;
    B = v2 - v0;
    NuVecCross((NUVEC *)&normal1, (NUVEC *)&A, (NUVEC *)&B);
    A = v2 - v1;
    B = v3 - v1;
    NuVecCross((NUVEC *)&normal2, (NUVEC *)&A, (NUVEC *)&B);
    A = v3 - v2;
    B = v0 - v2;
    NuVecCross((NUVEC *)&normal3, (NUVEC *)&A, (NUVEC *)&B);
    A = v0 - v3;
    B = v1 - v3;
    NuVecCross((NUVEC *)&normal4, (NUVEC *)&A, (NUVEC *)&B);
    return (0.0f < DotYZX(normal1, v0)) != (0.0f < DotXZY(normal1, v3)) &&
           (0.0f < normal2.Dot(v1)) != (0.0f < DotZXY(normal2, v0)) &&
           (0.0f < DotXZY(normal3, v2)) != (0.0f < normal3.Dot(v1)) &&
           (0.0f < DotXZY(normal4, v3)) != (0.0f < DotXZY(normal4, v2));
}

/* The index of the component of v with the smallest magnitude. */
// FUNCTION: BIONICLE 0x5b3080
int SmallestAxis(VuVec &v) {
    VuVec absV;

    absV.x = AbsF(v.x);
    absV.y = AbsF(v.y);
    absV.z = AbsF(v.z);
    if (absV.x < absV.y) {
        if (absV.x < absV.z) {
            return 0;
        }
    } else if (absV.y < absV.z) {
        return 1;
    }
    return 2;
}

/* The rotation matrix of the quaternion q (x, y, z, w). */
// FUNCTION: BIONICLE 0x5b3110
void RotMtxFromQuart(VuMtx &M, VuVec &q) {
    float d;
    float s;
    float xs;
    float ys;
    float zs;
    float wx;
    float wy;
    float wz;
    float xx;
    float xy;
    float xz;
    float yy;
    float yz;
    float zz;

    memcpy(&M, &numtx_identity, sizeof(VuMtx));
    d = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
    s = 2.0f / d;
    xs = s * q.x;
    ys = s * q.y;
    zs = s * q.z;
    wx = xs * q.w;
    wy = ys * q.w;
    wz = zs * q.w;
    xx = xs * q.x;
    xy = ys * q.x;
    xz = zs * q.x;
    yy = ys * q.y;
    yz = zs * q.y;
    zz = zs * q.z;
    M.m[0][0] = 1.0f - (yy + zz);
    M.m[1][0] = xy - wz;
    M.m[2][0] = xz + wy;
    M.m[0][1] = xy + wz;
    M.m[1][1] = 1.0f - (xx + zz);
    M.m[2][1] = yz - wx;
    M.m[0][2] = xz - wy;
    M.m[1][2] = yz + wx;
    M.m[2][2] = 1.0f - (xx + yy);
}

/* GJK found the origin inside A - B; this expands the simplex into a polytope (the EPA) and
 * grows it towards the origin's nearest face of the Minkowski difference: v is the
 * penetration direction, pa and pb the contact points on A and B. */
// FUNCTION: BIONICLE 0x5b3230
bool GjkSimplex::penDepth(GjkConvex &a, GjkConvex &b, VuVec &v, VuVec &pa, VuVec &pb) {
    GjkFacet *facet;
    int num_verts;
    GjkFacet *f1;
    GjkFacet *f0;
    GjkFacet *f2;
    GjkFacet *f3;
    float upper_bound2;

    MinSqrDist = FLT_MAX_;
    SmallestFace = -1;
    num_verts = GetSimplex(pBuf, qBuf, yBuf);
    switch (num_verts) {
    case 1:
        return false;
    case 2: {
        VuVec dir = SubFwd(yBuf[1], yBuf[0]);
        int axis;
        VuMtx rot_mat;
        VuVec Quart;
        VuVec Temp;
        VuVec aux1;
        VuVec aux2;
        VuVec aux3;
        VuVec vNeg;

        NuVecNorm((NUVEC *)&dir, (NUVEC *)&dir);
        dir.w = 1.0f;
        axis = SmallestAxis(dir);
        // GLOBAL: BIONICLE 0x3544920
        static float sin_60 = (float)sqrt(3.0) * 0.5f;
        Quart.x = dir.x * sin_60;
        Quart.y = dir.y * sin_60;
        Quart.w = 0.5f;
        Quart.z = dir.z * sin_60;
        RotMtxFromQuart(rot_mat, Quart);
        {
            VuVec axisVec;

            axisVec.x = (float)(axis == 0);
            axisVec.y = (float)(axis == 1);
            axisVec.z = (float)(axis == 2);
            axisVec.w = 1.0f;
            NuVecCross((NUVEC *)&aux1, (NUVEC *)&dir, (NUVEC *)&axisVec);
        }
        NuVecMtxTransform((NUVEC *)&Temp, (NUVEC *)&aux1, (NUMTX *)&rot_mat);
        aux2 = Temp;
        NuVecMtxTransform((NUVEC *)&Temp, (NUVEC *)&aux2, (NUMTX *)&rot_mat);
        aux3 = Temp;
        pBuf[2] = a.SupportPoint(aux1);
        vNeg = -aux1;
        qBuf[2] = b.SupportPoint(vNeg);
        yBuf[2] = pBuf[2] - qBuf[2];
        pBuf[3] = a.SupportPoint(aux2);
        vNeg = -aux2;
        qBuf[3] = b.SupportPoint(vNeg);
        yBuf[3] = pBuf[3] - qBuf[3];
        pBuf[4] = a.SupportPoint(aux3);
        vNeg = -aux3;
        qBuf[4] = b.SupportPoint(vNeg);
        yBuf[4] = pBuf[4] - qBuf[4];
        if (OriginInTetrahedron(yBuf[0], yBuf[2], yBuf[3], yBuf[4])) {
            pBuf[1] = pBuf[4];
            qBuf[1] = qBuf[4];
            yBuf[1] = yBuf[4];
        } else {
            if (!OriginInTetrahedron(yBuf[1], yBuf[2], yBuf[3], yBuf[4])) {
                return false;
            }
            pBuf[0] = pBuf[4];
            qBuf[0] = qBuf[4];
            yBuf[0] = yBuf[4];
        }
        num_verts = 4;
        break;
    }
    case 3: {
        VuVec v1 = SubFwd(yBuf[1], yBuf[0]);
        VuVec v2 = SubFwd(yBuf[2], yBuf[0]);
        VuVec vv;
        VuVec vNeg;

        NuVecCross((NUVEC *)&vv, (NUVEC *)&v1, (NUVEC *)&v2);
        pBuf[3] = a.SupportPoint(vv);
        vNeg = -vv;
        qBuf[3] = b.SupportPoint(vNeg);
        yBuf[3] = pBuf[3] - qBuf[3];
        pBuf[4] = a.SupportPoint(vNeg);
        qBuf[4] = b.SupportPoint(vv);
        yBuf[4] = pBuf[4] - qBuf[4];
        if (OriginInTetrahedron(yBuf[0], yBuf[1], yBuf[2], yBuf[4])) {
            pBuf[3] = pBuf[4];
            qBuf[3] = qBuf[4];
            yBuf[3] = yBuf[4];
        } else if (!OriginInTetrahedron(yBuf[0], yBuf[1], yBuf[2], yBuf[3])) {
            return false;
        }
        num_verts = 4;
        break;
    }
    case 4:
        break;
    }
    if (OriginInTetrahedron(yBuf[0], yBuf[1], yBuf[2], yBuf[3])) {
        num_facets = 0;
        freeFacet = 0;
        SmallestFace = -1;
        f0 = AddFacet(0, 1, 2, 0.0f, FLT_MAX_);
        f1 = AddFacet(0, 3, 1, 0.0f, FLT_MAX_);
        f2 = AddFacet(0, 2, 3, 0.0f, FLT_MAX_);
        f3 = AddFacet(1, 3, 2, 0.0f, FLT_MAX_);
        if (f0 && !(f0->m_dist2 <= 9.9999997e-05f) && f1 && !(f1->m_dist2 <= 9.9999997e-05f) && f2 &&
            !(f2->m_dist2 <= 9.9999997e-05f) && f3 && !(f3->m_dist2 <= 9.9999997e-05f)) {
            f0->link(0, f1, 2);
            f0->link(1, f3, 2);
            f0->link(2, f2, 0);
            f1->link(0, f2, 2);
            f1->link(1, f3, 0);
            f2->link(1, f3, 1);
            if (num_facets != 0) {
                NumEdges = 0;
                upper_bound2 = FLT_MAX_;
                do {
                    facet = PopFacet();
                    if (!facet->m_obsolete) {
                        int index;
                        float far_dist;
                        GjkFacet *first;
                        GjkFacet *last;
                        GjkFacet *nf;
                        int i;

                        VuVec vNeg = -facet->getClosest();

                        pBuf[num_verts] = a.SupportPoint(facet->getClosest());
                        qBuf[num_verts] = b.SupportPoint(vNeg);
                        yBuf[num_verts] = pBuf[num_verts] - qBuf[num_verts];
                        index = num_verts++;
                        far_dist = yBuf[index].Dot(facet->getClosest());
                        far_dist = far_dist / facet->m_dist2 * far_dist;
                        if (!(upper_bound2 < far_dist)) {
                            upper_bound2 = far_dist;
                        }
                        if (upper_bound2 <= facet->m_dist2 * 9.99999975e-06f) {
                            goto done;
                        }
                        facet->silhouette(yBuf[index], EdgeBuffer, NumEdges);
                        if (NumEdges == 0) {
                            return false;
                        }
                        first = AddFacet(EdgeBuffer[0].getTarget(), EdgeBuffer[0].getSource(), index, facet->getDist2(),
                                         upper_bound2);
                        if (!first) {
                            goto done;
                        }
                        first->link(0, EdgeBuffer[0].m_facet, EdgeBuffer[0].m_index);
                        i = 1;
                        last = first;
                        while (i != NumEdges) {
                            nf = AddFacet(EdgeBuffer[i].getTarget(), EdgeBuffer[i].getSource(), index,
                                          facet->getDist2(), upper_bound2);
                            if (!nf || !nf->link(0, EdgeBuffer[i].m_facet, EdgeBuffer[i].m_index) ||
                                !nf->link(2, last, 1)) {
                                break;
                            }
                            last = nf;
                            i++;
                        }
                        if (i != NumEdges) {
                            goto done;
                        }
                        first->link(2, last, 1);
                    }
                } while (num_facets > 0 && MinSqrDist <= upper_bound2);
            done:
                v = facet->m_closest;
                pa = facet->getClosestPoint(pBuf);
                pb = facet->getClosestPoint(qBuf);
                return true;
            }
        }
    }
    return false;
}
