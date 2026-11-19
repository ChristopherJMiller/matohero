#include "Geom.h"

/* gameapi/DynoSDK/Geoms/Geom.cpp: the base collision shape's virtuals. Several have bodies
 * the linker folded into shared copies elsewhere in the exe (docs/matching.md, "Virtual
 * functions the linker folded"); those are defined here without annotations, with the
 * address they went to. */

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
