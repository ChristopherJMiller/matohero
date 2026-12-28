#ifndef DYNO_SPECIALOBJ_H
#define DYNO_SPECIALOBJ_H

extern "C" {
#include "nugscn.h"
}
#include "VuVec.h"
#include "Toolkit/Memory.h"

struct RigidBody;

/* gameapi/DynoSDK/Entities/SpecialObj.cpp: a body's NuSpecial (the visible object it
 * moves). PS2 names; the PC layout has no padding after the list links. */
struct SpecialObj : DynoMem<SpecialObj> {
    SpecialObj *Next;
    SpecialObj *Previous;
    NUHSPECIAL Handle;
    RigidBody *Body;
    float Scale[3];
    bool Instance;

    SpecialObj(NUHSPECIAL SpecialHandle, bool instance);
    void GetTransform(VuMtx &Mtx);
    void SetTransform(VuMtx *T);
    void Render(VuMtx &Transform);
    void Render();
};
DYNO_SIZE32(SpecialObj, 0x28);

#endif
