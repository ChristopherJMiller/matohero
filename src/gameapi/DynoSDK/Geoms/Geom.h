#ifndef DYNO_GEOM_H
#define DYNO_GEOM_H

#include "VuVec.h"
#include "DynoTerrain.h"
#include "Toolkit/Memory.h"

struct RigidBody;
struct Material;
struct Collider;
struct DynoScene;

enum GeomType {
    KDTERRAIN = 0,
    MESH = 1,
    TRIANGLE = 2,
    CONVEXMESH = 3,
    BOX = 4,
    SPHERE = 5,
    CAPSULE = 6,
    ELLIPSE = 7,
    COMPOUND = 8,
    NUMGEOMTYPES = 9
};

/* A convex shape's support feature (the PS2's GjkFeature). */
struct GjkFeature {
    VuVec Points[20];
    VuVec Normal;
    VuVec Cp;
    float Radius;
    int NumPoints;
    bool ReverseWinding;
};

/* gameapi/DynoSDK/Geoms/Geom.cpp: a collision shape. PS2 names; the PC vtable comes first
 * (PC slot k is the PS2's vtable[k+1]). The signatures of the virtuals nothing here
 * calls are guesses and may change as the shapes are decompiled. */
// VTABLE: BIONICLE 0x5f11b8
struct Geom {
    RigidBody *Body;
    VuMtx *Transform;
    Material *MyMaterial;
    Collider *Proxy;
    char Type;
    char Group;
    unsigned short GroupMask;
    char Convex : 1;
    char Castable : 1;
    char Terrainable : 1;
    char Swept : 1;
    float Tofi;

    VuVec &Position() {
        return *(VuVec *)&Transform->m[3][0];
    }

    void SetTransform(VuMtx *T) {
        Transform = T;
        UpdateMinMax();
    }

    Geom();
    bool OverlapsAABB(VuVec &Min, VuVec &Max);

    virtual ~Geom();
    virtual void SetGroup(char g);
    virtual void SetBody(RigidBody *b);
    virtual void UpdateMinMax();
    virtual void GetMinMax(VuVec &min, VuVec &max);
    virtual void Render();
    virtual float SqrDistance(VuVec &Point, VuVec &ClosestPoint, float MaxSqrDist);
    virtual bool RayCast(DynoRay &R, RayResult &Result, RayFlags Flags);
    virtual bool SphereCast(DynoRay &R, RayResult &Result, RayFlags Flags);
    virtual bool EllipseCast(DynoRay &R, RayResult &Result, RayFlags Flags);
    virtual bool BionicleCast(DynoRay &R, RayResult &Result, RayFlags Flags);
    virtual bool ShapeCast(DynoRay &R, RayResult &Result, RayFlags Flags);
    virtual Geom *Clone();
    virtual float Volume();
    virtual void GetCentreOfMass(VuVec &com);
    virtual void GetInertiaTensor(float Mass, VuMtx &I);
    virtual bool AddToScene(DynoScene *Scene);
    virtual void RemoveFromScene(DynoScene *Scene);
};

/* gameapi/DynoSDK/Gjk/GjkConvex.cpp: a shape with a GJK support mapping. The statics and
 * GjkRayCast keep their PS2 names; the PC's Distance is 0x5a9100, SqrDistance 0x5a94c0. */
#ifndef DYNO_GJKCTOR_ATTR
#define DYNO_GJKCTOR_ATTR __declspec(noinline)
#endif

// VTABLE: BIONICLE 0x5f0f98
struct GjkConvex : Geom {
    /* Both inline (the constructor into MinkowskiDiff's in Gjk/GjkConvex.cpp, which defines
     * DYNO_GJKCTOR_ATTR empty; the shapes' constructors call it out of line). */
    DYNO_GJKCTOR_ATTR GjkConvex();
    virtual ~GjkConvex();
    virtual float GetRadius();
    virtual VuVec SupportPoint(VuVec &v) = 0; /* _purecall in the GjkConvex vtable */
    virtual void SupportFeature(VuVec &Normal, GjkFeature &Feature);
    virtual bool RayCast(DynoRay &R, RayResult &Result, RayFlags Flags);

    /* Squared distance from P to the shape; v is the starting direction, then the closest
     * point's direction. */
    float SqrDistance(VuVec &P, VuVec &v);
    bool GjkRayCast(VuVec &Origin, VuVec &Direction, float &Tofi);
    static float PenDepth(GjkConvex &A, GjkConvex &B, VuVec &Pa, VuVec &Pb, VuVec &Norm);
    static float Distance(GjkConvex &A, GjkConvex &B, VuVec &Pa, VuVec &Pb, float SqrMaxDist);
    static bool TimeOfImpact(GjkConvex &A, GjkConvex &B, VuVec &VelA, VuVec &VelB, float &Tofi);
};

// FUNCTION: BIONICLE 0x5a8e70
inline GjkConvex::GjkConvex() {
    Convex = 1;
}

// FUNCTION: BIONICLE 0x5a82f0
inline GjkConvex::~GjkConvex() {
}

#endif
