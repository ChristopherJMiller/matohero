extern "C" {
#include "nuspecial.h"
#include "nuvec.h"
#include "numtx.h"
}
#include "Entities/SpecialObj.h"
#include "Entities/RigidBody.h"

/* A body's NuSpecial, the visible object it moves (PS2: gameapi/DynoSDK/Entities/
 * SpecialObj.cpp). Scale holds the lengths of the special's matrix rows, which the physics
 * transform (a rotation) doesn't carry. */

// FUNCTION: BIONICLE 0x5a3ea0
SpecialObj::SpecialObj(NUHSPECIAL SpecialHandle, bool instance) {
    Previous = 0;
    Handle = SpecialHandle;
    Scale[2] = 1.0f;
    Scale[1] = 1.0f;
    Scale[0] = 1.0f;
    Next = 0;
    Instance = instance;
    Body = 0;
    VuMtx M;
    NuMtxCopy((NUMTX *)&M, NuSpecialGetDrawMtx(&Handle));
    VuVec *row = (VuVec *)&M.m[0][0];
    Scale[0] = row->Magnitude();
    Scale[1] = ((VuVec *)&M.m[1][0])->Magnitude();
    Scale[2] = ((VuVec *)&M.m[2][0])->Magnitude();
}

// FUNCTION: BIONICLE 0x5a3cd0
void SpecialObj::GetTransform(VuMtx &Mtx) {
    Mtx = *(VuMtx *)NuSpecialGetDrawMtx(&Handle);
    Mtx.m[2][3] = 0.0f;
    Mtx.m[1][3] = 0.0f;
    Mtx.m[0][3] = 0.0f;
    Mtx.m[3][3] = 1.0f;
    NuVecNorm((NUVEC *)&Mtx.m[0][0], (NUVEC *)&Mtx.m[0][0]);
    Mtx.m[0][3] = 1.0f;
    VuVec *Row1 = (VuVec *)&Mtx.m[1][0];
    NuVecNorm((NUVEC *)Row1, (NUVEC *)Row1);
    Row1->w = 1.0f;
    VuVec *Row2 = (VuVec *)&Mtx.m[2][0];
    NuVecNorm((NUVEC *)Row2, (NUVEC *)Row2);
    Row2->w = 1.0f;
}

// FUNCTION: BIONICLE 0x5a3d40
void SpecialObj::SetTransform(VuMtx *T) {
    if (!Instance) {
        VuMtx *D = (VuMtx *)NuSpecialGetDrawMtx(&Handle);
        if (D) {
            *D = *T;
            NuVecScale((NUVEC *)&D->m[0][0], (NUVEC *)&D->m[0][0], Scale[0]);
            NuVecScale((NUVEC *)&D->m[1][0], (NUVEC *)&D->m[1][0], Scale[1]);
            NuVecScale((NUVEC *)&D->m[2][0], (NUVEC *)&D->m[2][0], Scale[2]);
            D->m[0][3] = 0.0f;
            D->m[1][3] = 0.0f;
            D->m[2][3] = 0.0f;
            D->m[3][3] = 1.0f;
        }
    }
}

// FUNCTION: BIONICLE 0x5a3db0
void SpecialObj::Render(VuMtx &Transform) {
    if (Instance) {
        if (NuSpecialGetDrawMtx(&Handle)) {
            float s = Scale[0];
            VuMtx M = Transform;
            M.m[0][0] = M.m[0][0] * s;
            M.m[0][1] = M.m[0][1] * s;
            M.m[0][2] = M.m[0][2] * s;
            M.m[3][3] = 1.0f;
            M.m[2][3] = 0.0f;
            s = Scale[1];
            M.m[1][3] = 0.0f;
            M.m[0][3] = 0.0f;
            M.m[1][0] = M.m[1][0] * s;
            M.m[1][1] = M.m[1][1] * s;
            M.m[1][2] = M.m[1][2] * s;
            s = Scale[2];
            M.m[2][0] = M.m[2][0] * s;
            M.m[2][1] = M.m[2][1] * s;
            M.m[2][2] = M.m[2][2] * s;
            NuSpecialDrawAt(&Handle, (NUMTX *)&M);
        }
    }
}

// FUNCTION: BIONICLE 0x5a3f20
void SpecialObj::Render() {
    if (Body) {
        Render(Body->GetTransform());
    }
}
