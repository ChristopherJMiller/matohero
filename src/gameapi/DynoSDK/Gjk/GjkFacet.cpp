#include "Gjk/GjkFacet.h"

/* gameapi/DynoSDK/Gjk/GjkFacet.cpp (PS2 names; PC addresses). */

// FUNCTION: BIONICLE 0x5b45f0
bool GjkFacet::link(int edge0, GjkFacet *facet, int edge1) {
    m_adjFacets[edge0] = facet;
    m_adjEdges[edge0] = edge1;
    facet->m_adjFacets[edge1] = this;
    facet->m_adjEdges[edge1] = edge0;
    if (m_indices[edge0] == facet->m_indices[(edge1 + 1) % 3]) {
        if (m_indices[(edge0 + 1) % 3] == facet->m_indices[edge1]) {
            return true;
        }
    }
    return false;
}

// FUNCTION: BIONICLE 0x5b4980
void GjkFacet::silhouette(int index, VuVec &w, DT_Edge *EdgeBuffer, int &NumEdges) {
    if (!m_obsolete) {
        if (w.x * m_closest.x + m_closest.y * w.y + m_closest.z * w.z < m_dist2) {
            EdgeBuffer[NumEdges] = DT_Edge(this, index);
            NumEdges++;
        } else {
            int i;

            m_obsolete = true;
            i = (index + 1) % 3;
            m_adjFacets[i]->silhouette(m_adjEdges[i], w, EdgeBuffer, NumEdges);
            i = (i + 1) % 3;
            m_adjFacets[i]->silhouette(m_adjEdges[i], w, EdgeBuffer, NumEdges);
        }
    }
}

// FUNCTION: BIONICLE 0x5b4650
bool GjkFacet::computeClosest(VuVec *verts) {
    VuVec &p0 = verts[m_indices[0]];
    VuVec v1 = verts[m_indices[1]] - p0;
    VuVec v2 = verts[m_indices[2]] - p0;
    float v1v1 = v1.Dot(v1);
    float v1v2 = v2.Dot(v1);
    float v2v2 = v2.Dot(v2);
    float v1p0 = v1.Dot(p0);
    float v2p0 = v2.Dot(p0);

    m_det = v2v2 * v1v1 - v1v2 * v1v2;
    m_lambda1 = v2p0 * v1v2 - v1p0 * v2v2;
    m_lambda2 = v1p0 * v1v2 - v2p0 * v1v1;
    if (m_det > 0.0f) {
        m_closest = p0 + (v1 * m_lambda1).AddFwd(v2 * m_lambda2) * (1.0f / m_det);
        m_dist2 = m_closest.z * m_closest.z + m_closest.y * m_closest.y + m_closest.x * m_closest.x;
        return true;
    }
    return false;
}
