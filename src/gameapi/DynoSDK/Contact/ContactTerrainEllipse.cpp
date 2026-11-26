#include "Contact/Manifold.h"
#include "Contact/ContactPoint.h"
#include "Geoms/KdTerrain.h"

// FUNCTION: BIONICLE 0x5a4bf0
ContactPoint2 *GetManifoldTerrainEllipse(Geom *terrain, Geom *ellipse) {
    VuVec Min, Max;
    int QuadList[50];

    ellipse->GetMinMax(Min, Max);
    int NumQuads = ((KdTerrain *)terrain)->GetQuadsInAABB(Min, Max, 50, QuadList);
    VuVec *Verts = ((KdTerrain *)terrain)->Verts;
    ContactPoint2 *Manifold = 0;
    for (int i = 0; NumQuads > i; i++) {
        int PolyIndex = QuadList[i];
        KdQuad *Quad = &((KdTerrain *)terrain)->Quads[PolyIndex];
        VuVec *A = &Verts[Quad->Indeces[0]];
        VuVec *C = &Verts[Quad->Indeces[2]];
        VuVec *D = &Verts[Quad->Indeces[3]];
        GetManifoldTriangleEllipse(Manifold, *C, Verts[Quad->Indeces[1]], *A, ellipse, PolyIndex, Quad->Material);
        if (Quad->Indeces[2] != Quad->Indeces[3]) {
            GetManifoldTriangleEllipse(Manifold, *A, *D, *C, ellipse, PolyIndex | 0x20000, Quad->Material);
        }
    }
    return Manifold;
}
