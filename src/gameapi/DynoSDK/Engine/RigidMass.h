#ifndef DYNO_RIGIDMASS_H
#define DYNO_RIGIDMASS_H

#include "VuVec.h"
#include "Toolkit/Memory.h"

/* gameapi/DynoSDK/Engine/RigidMass.cpp: a body's mass and motion state. PS2 layout; the
 * members are public here (the PS2 has them private with RigidBody a friend). */
struct RigidMass : DynoMem<RigidMass> {
    VuVec WorldCom;
    VuVec Rotation;
    VuVec LinearVelocity;
    VuVec AngularVelocity;
    VuVec LocalCom;
    VuVec NetForce;
    VuVec NetTorque;
    float Mass;
    float InverseMass;
    float InverseInertia[6];
    int Damped : 1;
    VuMtx *WorldInertia;

    RigidMass(float Mass, VuVec &Extents); /* a box's mass and inertia */
    RigidMass(float Mass, float Radius); /* a sphere's */
    RigidMass(float Mass, VuMtx &Inertia); /* from an inertia tensor */
    void SetCentreOfMass(VuVec &Com);
    void SetTransform(VuMtx *T);
    void Reset();
    void BodgeVelocities(VuMtx &OldT, VuMtx &NewT, float invdt);
};

/* Shifts an inertia tensor to a centre of mass offset by `Offset` (the parallel axis
 * theorem; 0x5ab540, name ours). */
void InertiaParallelAxis(VuMtx &I, float Mass, VuVec &Offset);

#endif
