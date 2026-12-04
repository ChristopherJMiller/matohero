#ifndef DYNO_GJKFACET_H
#define DYNO_GJKFACET_H

#include <stddef.h>
#include "VuVec.h"

struct GjkFacet;

/* An edge of a facet (the PS2's DT_Edge): the facet and the edge's index in it. */
struct DT_Edge {
    GjkFacet *m_facet;
    int m_index;

    DT_Edge() {
    }
    DT_Edge(GjkFacet *f, int i) {
        m_facet = f;
        m_index = i;
    }
    int getSource();
    int getTarget();
};

/* gameapi/DynoSDK/Gjk/GjkFacet.cpp: a triangle of the expanding polytope in EPA
 * (GjkSimplex::penDepth). PS2 names and layout. */
struct GjkFacet {
    int m_indices[3];
    bool m_obsolete;
    GjkFacet *m_adjFacets[3];
    int m_adjEdges[3];
    float m_det;
    float m_lambda1;
    float m_lambda2;
    VuVec m_closest;
    float m_dist2;

    GjkFacet() {
    }
    GjkFacet(int i0, int i1, int i2) {
        m_indices[0] = i0;
        m_obsolete = false;
        m_indices[1] = i1;
        m_indices[2] = i2;
    }
    static void *operator new(size_t size);
    static void operator delete(void *p) {
    }

    bool link(int edge0, GjkFacet *facet, int edge1);
    bool computeClosest(VuVec *verts);
    bool isClosestInternal();
    VuVec &getClosest() {
        return m_closest;
    }
    bool isObsolete() {
        return m_obsolete;
    }
    float getDist2() {
        return m_dist2;
    }
    VuVec getClosestPoint(VuVec *verts);
    void silhouette(int index, VuVec &w, DT_Edge *EdgeBuffer, int &NumEdges);
    void silhouette(VuVec &w, DT_Edge *EdgeBuffer, int &NumEdges);
};

inline int DT_Edge::getSource() {
    return m_facet->m_indices[m_index];
}
inline int DT_Edge::getTarget() {
    return m_facet->m_indices[(m_index + 1) % 3];
}

#endif
