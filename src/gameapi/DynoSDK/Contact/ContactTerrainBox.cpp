#include "Contact/Manifold.h"
#include "Contact/ContactPoint.h"
#include "Geoms/KdTerrain.h"
#include "Geoms/TriangleGeom.h"

/* Which of a quad's two triangles is being tested (written, never read). */
// GLOBAL: BIONICLE 0x3543184
int TriIndex;

// FUNCTION: BIONICLE 0x5a4f80
ContactPoint2 *GetManifoldTerrainBox(Geom *terrain, Geom *box) {
    VuVec Min, Max;
    int QuadList[500];

    box->GetMinMax(Min, Max);
    int NumQuads = ((KdTerrain *)terrain)->GetQuadsInAABB(Min, Max, 500, QuadList);
    VuVec *Verts = ((KdTerrain *)terrain)->Verts;
    ContactPoint2 *Manifold = 0;
    TriangleGeom Tri;
    for (int i = 0; i < NumQuads; i++) {
        int PolyIndex = QuadList[i];
        KdQuad *Quad = &((KdTerrain *)terrain)->Quads[PolyIndex];
        VuVec *A = &Verts[Quad->Indeces[0]];
        VuVec *B = &Verts[Quad->Indeces[1]];
        VuVec *C = &Verts[Quad->Indeces[2]];
        VuVec *D = &Verts[Quad->Indeces[3]];
        TriIndex = 0;
        GetManifoldTriangleBox(Manifold, *C, *B, *A, box, Quad->Material, PolyIndex);
        TriIndex = 1;
        if (Quad->Indeces[2] != Quad->Indeces[3]) {
            GetManifoldTriangleBox(Manifold, *A, *D, *C, box, Quad->Material, PolyIndex | 0x20000);
        }
    }
    for (ContactPoint2 *Cp = Manifold; Cp; Cp = Cp->Next) {
        Cp->MaterialA = 0;
        Cp->MaterialB = box->MyMaterial;
    }
    return Manifold;
}
