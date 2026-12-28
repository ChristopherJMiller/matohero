#ifndef DYNO_COMPOUNDGEOM_H
#define DYNO_COMPOUNDGEOM_H

#include "Geoms/Geom.h"

#ifndef DYNO_CTOR_ATTR
#define DYNO_CTOR_ATTR
#endif

/* gameapi/DynoSDK/Geoms/CompoundGeom.cpp: several shapes acting as one. PS2 names; the PC
 * layout is 4 bytes shorter than the PS2's. Each child's Transform points at its entry in
 * WorldTransforms; LocalTransforms hold the offsets from the compound's own. */
// VTABLE: BIONICLE 0x5f1100
struct CompoundGeom : Geom, DynoMem<CompoundGeom> {
    int NumChildren;
    int MaxChildren;
    Geom **Children;
    VuMtx *LocalTransforms;
    VuMtx *WorldTransforms;

    CompoundGeom(int MaxChildren);
    void AddChild(Geom *Child);
    /* Inline in CompoundGeom::Clone, out of line for DynoScene (DYNO_CTOR_ATTR). */
    // FUNCTION: BIONICLE 0x5abaf0
    DYNO_CTOR_ATTR void AddChild(Geom *Child, VuMtx &Offset) {
        AddChild(Child);
        int Index = NumChildren - 1;
        if (Index >= 0 && Index < NumChildren) {
            LocalTransforms[Index] = Offset;
        }
    }
    virtual ~CompoundGeom();
    virtual void SetGroup(char g);
    virtual void SetBody(RigidBody *b);
    virtual void UpdateMinMax();
    virtual void GetMinMax(VuVec &min, VuVec &max);
    virtual void Render();
    virtual float SqrDistance(VuVec &Point, VuVec &ClosestPoint, float MaxSqrDist);
    virtual bool RayCast(DynoRay &R, RayResult &Result, RayFlags Flags);
    virtual Geom *Clone();
    virtual float Volume();
    virtual void GetCentreOfMass(VuVec &com);
    virtual void GetInertiaTensor(float Mass, VuMtx &I);
    virtual bool AddToScene(DynoScene *Scene);
    virtual void RemoveFromScene(DynoScene *Scene);
};
DYNO_SIZE32(CompoundGeom, 0x34);

#endif
