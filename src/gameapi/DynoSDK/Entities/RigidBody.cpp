extern "C" {
#include "nuspecial.h"
#include "numtx.h"
}
#include "Entities/RigidBody.h"
#include "Entities/SpecialObj.h"
#include "Engine/Island.h"
#include "Engine/RigidMass.h"
#include "Geoms/Geom.h"

/* A body of the Dyno physics scene (PS2: gameapi/DynoSDK/Entities/RigidBody.cpp): its
 * shape, mass, optional NuSpecial and transform. The PC exe keeps 19 of the PS2's
 * methods; Turn, Clone, Initialise, the render methods and a few more were dropped.
 *
 * Methods the original inlines into others (`SetShape`, `SetRigidMass`, the tail of
 * `UpdateTransforms`) are written out where they're used, as each also has an out-of-line
 * copy here. */

// FUNCTION: BIONICLE 0x59b740
RigidBody::RigidBody() {
    Previous = 0;
    Next = 0;
    Transform = *(VuMtx *)&numtx_identity;
    Pinned = 0;
    InScene = 0;
    Sleeping = 0;
    KeyFramed = 0;
    Hibernating = 0;
    OrigonalHState = 0;
    AppData = 0;
    MyIsland = 0;
    Geometry = 0;
    MySpecial = 0;
    MyRigidMass = 0;
    SleepCounter = 0;
}

// FUNCTION: BIONICLE 0x59b780
RigidBody::RigidBody(RigidMass *Motion, Geom *Shape) {
    Previous = 0;
    Next = 0;
    Transform = *(VuMtx *)&numtx_identity;
    Pinned = 0;
    InScene = 0;
    Sleeping = 0;
    KeyFramed = 0;
    Hibernating = 0;
    OrigonalHState = 0;
    AppData = 0;
    MyIsland = 0;
    Geometry = 0;
    MySpecial = 0;
    SleepCounter = 0;
    MyRigidMass = Motion;
    if (Motion) {
        Motion->SetTransform(&Transform);
    }
    Geometry = Shape;
    Shape->Transform = &Transform;
    Shape->UpdateMinMax();
    Geometry->SetBody(this);
}

// FUNCTION: BIONICLE 0x59b5e0
RigidBody::~RigidBody() {
    if (Geometry) {
        delete Geometry;
    }
    if (MySpecial) {
        delete MySpecial;
    }
    if (MyRigidMass) {
        delete MyRigidMass;
    }
}

// FUNCTION: BIONICLE 0x59b2b0
void RigidBody::SetRigidMass(RigidMass *Rm) {
    MyRigidMass = Rm;
    if (Rm) {
        Rm->SetTransform(&Transform);
    }
}

// FUNCTION: BIONICLE 0x59b620
void RigidBody::SetTransform(VuMtx &T) {
    Transform = T;
    Transform.m[0][3] = 0.0f;
    Transform.m[1][3] = 0.0f;
    Transform.m[2][3] = 0.0f;
    Transform.m[3][3] = 1.0f;
    if (MyRigidMass) {
        MyRigidMass->SetTransform(&Transform);
    }
    if (Geometry) {
        Geometry->SetTransform(&Transform);
    }
    if (MySpecial && !MySpecial->Instance) {
        MySpecial->SetTransform(&Transform);
    }
}

// FUNCTION: BIONICLE 0x59b2d0
VuMtx &RigidBody::GetTransform() {
    return Transform;
}

// FUNCTION: BIONICLE 0x59b2e0
void RigidBody::UpdateTransforms() {
    if (MyRigidMass) {
        MyRigidMass->SetTransform(&Transform);
    }
    if (Geometry) {
        Geometry->SetTransform(&Transform);
    }
    if (MySpecial && !MySpecial->Instance) {
        MySpecial->SetTransform(&Transform);
    }
}

// FUNCTION: BIONICLE 0x59b320
void RigidBody::SetShape(Geom *G) {
    Geometry = G;
    G->Transform = &Transform;
    G->UpdateMinMax();
    Geometry->SetBody(this);
}

// FUNCTION: BIONICLE 0x59b350
void RigidBody::SetUserData(DynoUserData *Ud) {
    AppData = Ud;
}

// FUNCTION: BIONICLE 0x59b360
void RigidBody::SetKeyFramed(bool KF) {
    KeyFramed = KF;
}

// FUNCTION: BIONICLE 0x59b380
void RigidBody::Sleep() {
    Sleeping = 1;
    SleepCounter = 0;
}

// FUNCTION: BIONICLE 0x59b390
void RigidBody::WakeUp() {
    Sleeping = 0;
    Hibernating = 0;
    SleepCounter = 0;
    if (MyIsland) {
        MyIsland->Active = 1;
    }
}

// FUNCTION: BIONICLE 0x59b3b0
void RigidBody::Hibernate() {
    Hibernating = 1;
}

// FUNCTION: BIONICLE 0x59b3c0
void RigidBody::RenderGeoms() {
    if (Geometry && Geometry->Type) {
        Geometry->Render();
    }
}

// FUNCTION: BIONICLE 0x59b3e0
void RigidBody::RenderSpecial() {
    if (MySpecial) {
        MySpecial->Render(Transform);
    }
}

// FUNCTION: BIONICLE 0x59b400
void RigidBody::IntegrateKeyFramed(float invdt) {
    VuMtx T;
    MySpecial->GetTransform(T);
    if (MyRigidMass) {
        MyRigidMass->BodgeVelocities(Transform, T, invdt);
    }
    Transform = T;
    if (MyRigidMass) {
        MyRigidMass->SetTransform(&Transform);
    }
    if (Geometry) {
        Geometry->SetTransform(&Transform);
    }
}

// FUNCTION: BIONICLE 0x59b480
void RigidBody::UpdateSpecial() {
    if (MySpecial) {
        MySpecial->SetTransform(&Transform);
    }
}

// FUNCTION: BIONICLE 0x59b4a0
void RigidBody::UpdateGeometry() {
    if (Geometry) {
        Geometry->UpdateMinMax();
    }
}

// FUNCTION: BIONICLE 0x59b4b0
void RigidBody::SleepTest(float invdt) {
    RigidMass *m = MyRigidMass;
    if (m) {
        float lin = m->LinearVelocity.x * m->LinearVelocity.x + m->LinearVelocity.y * m->LinearVelocity.y +
                    m->LinearVelocity.z * m->LinearVelocity.z;
        float ang = m->AngularVelocity.x * m->AngularVelocity.x + m->AngularVelocity.y * m->AngularVelocity.y +
                    m->AngularVelocity.z * m->AngularVelocity.z;
        if (lin < 0.002f && ang < 0.003f) {
            if (!Sleeping) {
                SleepCounter++;
                Sleeping = SleepCounter > (int)(invdt * 0.5f);
            }
        } else if (Sleeping) {
            if (lin > 0.0001f || ang > 0.0001f) {
                SleepCounter = 0;
                Sleeping = 0;
            }
        }
        if (Sleeping) {
            SleepCounter = 0;
            m->LinearVelocity.Set(0.0f, 0.0f, 0.0f);
            MyRigidMass->AngularVelocity.Set(0.0f, 0.0f, 0.0f);
        }
    }
}

// FUNCTION: BIONICLE 0x59b680
void RigidBody::Reset() {
    SpecialObj *sp = MySpecial;
    if (sp && !sp->Instance) {
        VuMtx T;
        /* The copy's destination through the row operator (the PS2 lists an inlined VuMtx
         * member with `_VUMTX *pm0` here): with a plain &T, MSVC keeps ecx across the static
         * NuMtxCopy; the original reloads it (lea ecx, [esp+0x10] at 0x59b6aa and 0x59b6b3). */
        NuMtxCopy((NUMTX *)&T[0], NuSpecialGetMtx(&sp->Handle));
        sp->SetTransform(&T);
        VuMtx S;
        MySpecial->GetTransform(S);
        SetTransform(S);
    }
    Sleeping = 0;
    Hibernating = OrigonalHState;
    if (MyRigidMass) {
        MyRigidMass->Reset();
    }
    if (MyRigidMass) {
        MyRigidMass->SetTransform(&Transform);
    }
    if (Geometry) {
        Geometry->SetTransform(&Transform);
    }
    if (MySpecial && !MySpecial->Instance) {
        MySpecial->SetTransform(&Transform);
    }
}

// FUNCTION: BIONICLE 0x59b7f0
bool RigidBody::SetSpecial(NUHSPECIAL &Special, bool IsInstance) {
    if (!NuSpecialExistsFn(&Special)) {
        return false;
    }
    MySpecial = new SpecialObj(Special, IsInstance);
    MySpecial->Body = this;
    VuMtx T;
    MySpecial->GetTransform(T);
    SetTransform(T);
    return true;
}
