#include "Contact/Manifold.h"
#include "Contact/ContactPoint.h"
#include "Geoms/MeshGeom.h"

// FUNCTION: BIONICLE 0x5a4020
ContactPoint2 *GetManifoldBoxMesh(Geom *mesh, Geom *box) {
    ContactPoint2 *Manifold = 0;
    for (int i = 0; i < ((MeshGeom *)mesh)->NumTris; i++) {
        VuVec A, B, C;
        ((MeshGeom *)mesh)->GetWorldTri(i, A, B, C);
        GetManifoldTriangleBox(Manifold, C, B, A, box, 0, i);
    }
    return Manifold;
}
