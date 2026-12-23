/* vfx_ed.c's and vfx_sys.c's stand-ins for C++ methods, for the Linux build (port/alternatename.cmake).
 * On Windows they are __fastcall declarations that /alternatename sends to the methods themselves:
 * `this` in ecx, a spare argument in edx, the rest on the stack, as thiscall takes them. On Linux all
 * of it is on the stack and the methods take `this` first, so each is a function calling its method.
 * Compiled with the game's flags (cmake/linux.cmake: bh_port_game). */
#include "VuVec.h"
#include "creature.h"

/* creature.cpp's stand-in for VuMtx::operator*= (declared there). */
struct VuMtxMulOps : VuMtx {
    VuMtx &MulAssign(VuMtx &b);
};

extern "C" {

/* vfx_sys.c: VuVecMagnitude(v); vfx_ed.c: VuVecMagnitude(v, spare). */
float VuVecMagnitude(VuVec *self) {
    return self->Magnitude();
}

/* VuVec::operator*(float): the result through the pointer the caller gives, as cl returns it. */
VuVec *VuVecScale(VuVec *self, int spare, VuVec *result, float s) {
    *result = *self * s;
    return result;
}

void VuVecAddAssign(VuVec *self, int spare, VuVec *b) {
    *self += *b;
}

void VuVecSubAssign(VuVec *self, int spare, VuVec *b) {
    *(PushVec *)self -= *b;
}

void VuMtxMulAssign(VuMtx *self, int spare, VuMtx *b) {
    ((VuMtxMulOps *)self)->MulAssign(*b);
}
}
