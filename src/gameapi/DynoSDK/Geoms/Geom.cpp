extern "C" {
#include "numtx.h"
}
#include "Geom.h"
#include "Engine/DynoScene.h"

/* gameapi/DynoSDK/Geoms/Geom.cpp: the base collision shape's virtuals. Several have bodies
 * the linker folded into shared copies elsewhere in the exe (docs/matching.md, "Virtual
 * functions the linker folded"); those are defined here without annotations, with the
 * address they went to. */

// SYNTHETIC: BIONICLE 0x5af0a0
// Geom::`scalar deleting destructor'

// FUNCTION: BIONICLE 0x5af070
Geom::Geom() {
    Body = 0;
    Proxy = 0;
    MyMaterial = 0;
    Transform = 0;
    Group = 0;
    Convex = 0;
    Castable = 1;
    Terrainable = 1;
    Swept = 0;
    GroupMask = 1;
}

// FUNCTION: BIONICLE 0x5aeff0
Geom::~Geom() {
}

// FUNCTION: BIONICLE 0x5af010
void Geom::SetGroup(char g) {
    if (g >= 0 && g <= 15) {
        Group = g;
        GroupMask = 1 << g;
    }
}

// FUNCTION: BIONICLE 0x5af050
bool Geom::AddToScene(DynoScene *Scene) {
    return Scene->AddShape(this);
}

// FUNCTION: BIONICLE 0x5af060
void Geom::RemoveFromScene(DynoScene *Scene) {
    Scene->RemoveShape(this);
}

// FUNCTION: BIONICLE 0x59b950
void Geom::GetCentreOfMass(VuVec &com) {
    com.x = 0.0f;
    com.y = 0.0f;
    com.z = 0.0f;
    com.w = 1.0f;
}

// FUNCTION: BIONICLE 0x59c880
void Geom::GetInertiaTensor(float Mass, VuMtx &I) {
    I = *(VuMtx *)&numtx_identity;
}

// FUNCTION: BIONICLE 0x5af000
void Geom::SetBody(RigidBody *b) {
    Body = b;
}

// FUNCTION: BIONICLE 0x5af040
float Geom::SqrDistance(VuVec &Point, VuVec &ClosestPoint, float MaxSqrDist) {
    return 3.4028235e38f;
}

/* Empty: folded into 0x5af030 (NuEmptyFolded). */
void Geom::UpdateMinMax() {
}

void Geom::Render() {
}

/* Empty, two arguments: folded into the `ret 8` at 0x49ef90. */
void Geom::GetMinMax(VuVec &min, VuVec &max) {
}

/* The casts all fail: one `xor al, al; ret 0xc` at 0x59ebb0 (src/stubs) serves all five. */
bool Geom::SphereCast(DynoRay &R, RayResult &Result, RayFlags Flags) {
    return false;
}

bool Geom::EllipseCast(DynoRay &R, RayResult &Result, RayFlags Flags) {
    return false;
}

bool Geom::BionicleCast(DynoRay &R, RayResult &Result, RayFlags Flags) {
    return false;
}

bool Geom::ShapeCast(DynoRay &R, RayResult &Result, RayFlags Flags) {
    return false;
}

/* No copy: folded into 0x4b44a0 (NuZeroFolded). */
Geom *Geom::Clone() {
    return 0;
}

/* Folded into a shared `return 1.0f` at 0x42ba70. */
float Geom::Volume() {
    return 1.0f;
}

/* GjkConvex's two folded defaults, here until Gjk/GjkConvex.cpp has a decompiled function
 * of its own: tools/hook.py only takes objects with a matched function, and the hook DLL
 * needs these for the vtables. */

/* No radius: folded into a `return 0.0f` at 0x59f230 (nu3d_stubs.c's NuRndrItemDistance). */
float GjkConvex::GetRadius() {
    return 0.0f;
}

/* Empty, two arguments: folded into the `ret 8` at 0x49ef90. */
void GjkConvex::SupportFeature(VuVec &Normal, GjkFeature &Feature) {
}
