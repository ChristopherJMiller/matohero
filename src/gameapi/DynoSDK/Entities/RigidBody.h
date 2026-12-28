#ifndef DYNO_RIGIDBODY_H
#define DYNO_RIGIDBODY_H

extern "C" {
#include "nugscn.h"
}
#include "VuVec.h"
#include "Toolkit/ListNode.h"
#include "Toolkit/Memory.h"

struct Geom;
struct Island;
struct RigidMass;
struct SpecialObj;
struct DynoUserData;

/* gameapi/DynoSDK/Entities/RigidBody.cpp: a body of the Dyno physics scene (the PS2's
 * layout; its members are private there, public here so the other Dyno files can reach
 * them without the friend declarations). */
struct RigidBody : ListNode<RigidBody>, DynoMem<RigidBody> {
    Geom *Geometry;
    Island *MyIsland;
    RigidMass *MyRigidMass;
    SpecialObj *MySpecial;
    DynoUserData *AppData;
    short SleepCounter;
    short Pinned : 1;
    short InScene : 1;
    short Sleeping : 1;
    short KeyFramed : 1;
    short Hibernating : 1;
    short OrigonalHState : 1;
    VuMtx Transform;

    RigidBody();
    RigidBody(RigidMass *Motion, Geom *Shape);
    ~RigidBody();
    void SetTransform(VuMtx &T);
    VuMtx &GetTransform();
    void UpdateTransforms();
    void SetShape(Geom *G);
    void SetRigidMass(RigidMass *Rm);
    void SetUserData(DynoUserData *Ud);
    void SetKeyFramed(bool KF);
    void Sleep();
    void WakeUp();
    void Hibernate();
    bool SetSpecial(NUHSPECIAL &Special, bool IsInstance);
    void RenderGeoms();
    void RenderSpecial();
    void Reset();
    void UpdateSpecial();
    void UpdateGeometry();
    void SleepTest(float invdt);
    void IntegrateKeyFramed(float invdt);
};
DYNO_SIZE32(RigidBody, 0x60);

#endif
