#include "Contact/Manifold.h"
#include "Contact/ContactPoint.h"
#include "Geoms/MeshGeom.h"

// FUNCTION: BIONICLE 0x5a3f40
ContactPoint2 *GetManifoldEllipseMesh(Geom *mesh, Geom *ellipse) {
    ContactPoint2 *Manifold = 0;
    for (int i = 0; i < ((MeshGeom *)mesh)->NumTris; i++) {
        VuVec A, B, C;
        ((MeshGeom *)mesh)->GetWorldTri(i, A, B, C);
        GetManifoldTriangleEllipse(Manifold, C, B, A, ellipse, i, 0);
    }
    return Manifold;
}
