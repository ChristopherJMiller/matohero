#include "Contact/Manifold.h"
#include "Contact/ContactPoint.h"
#include "Geoms/MeshGeom.h"

// FUNCTION: BIONICLE 0x5a3fb0
ContactPoint2 *GetManifoldSphereMesh(Geom *mesh, Geom *sphere) {
    ContactPoint2 *Manifold = 0;
    for (int i = 0; i < ((MeshGeom *)mesh)->NumTris; i++) {
        VuVec C, B, A;
        ((MeshGeom *)mesh)->GetWorldTri(i, A, B, C);
        GetManifoldTriangleSphere(Manifold, A, B, C, sphere, i, 0);
    }
    return Manifold;
}
