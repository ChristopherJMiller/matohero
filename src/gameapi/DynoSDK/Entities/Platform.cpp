#include "Engine/DynoScene.h"
#include "Geoms/MeshGeom.h"

/* A static triangle mesh a level moves around (PS2: gameapi/DynoSDK/Entities/
 * Platform.cpp). */

// FUNCTION: BIONICLE 0x5ae200
Platform::Platform(dynoPlatform &P, NUGSCN *Gscene, bool Debug) {
    Previous = 0;
    Next = 0;
    NUHSPECIAL Special;
    NuGScnGetSpecial(&Special, Gscene, P.specialIndex);
    MeshGeom *G = new (0) MeshGeom(P.NumVerts, P.Verts, P.NumTris, P.Indecies);
    RigidMass *M;
    if (Debug) {
        M = new (0) RigidMass();
    } else {
        M = 0;
    }
    Body = new (0) RigidBody(M, G);
    Body->SetSpecial(Special, false);
}
