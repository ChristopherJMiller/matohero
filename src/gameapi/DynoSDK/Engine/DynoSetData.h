#ifndef DYNO_DYNOSETDATA_H
#define DYNO_DYNOSETDATA_H

#include "VuVec.h"

/* The physics data the level file carries (NUGSCN's DynoBlock2; PS2 names and layouts,
 * PS2 DynoSDK/Engine). DynoScene's loaders and CreateShape read it. */
struct dynoRigidBody {
    float mass;
    float Damping;
    char *Name;
    char passive;
    char Hibernating;
    short specialIndex;
    float LocalCom[3];
};

struct dynoConstraint {
    int type;
    float pos[3];
    float axis[3];
    int rigidBodyIdx[2];
};

struct dynoGeom {
    char Type;
    short specialIndex;
    short TransformIndex;
    float Extents[3];
};

struct dynoPlatform {
    VuVec *Verts;
    unsigned short *Indecies;
    unsigned short NumVerts;
    unsigned short NumTris;
    short specialIndex;
};

struct dynoPolygon {
    unsigned short NumPoints;
    unsigned short IndeciesIndex;
};

struct dynoConvexMesh {
    short specialIndex;
    short TransformIndex;
    VuVec *Verts;
    dynoPolygon *Polys;
    unsigned short *Indecies;
    unsigned short NumPolys;
    unsigned short NumVerts;
    unsigned short NumIndecies;
};

struct DynoSetData {
    int Version;
    int NumBodies;
    dynoRigidBody *Bodies;
    int NumConstraints;
    dynoConstraint *Constraints;
    int NumGeoms;
    dynoGeom *Geoms;
    int NumPlatforms;
    dynoPlatform *Platforms;
    int NumMeshes;
    dynoConvexMesh *MeshGeoms;
    int NumTransforms;
    VuMtx *Transforms;
};

#endif
