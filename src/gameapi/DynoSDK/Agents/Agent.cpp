#define DYNO_EARLY_NEW
#include "Toolkit/Memory.h"
struct ContactJoint;
template <> struct DynoEarlyNew<ContactJoint> {
    enum { value = 1 };
};
#include "Engine/DynoScene.h"
#include "Contact/ContactPoint.h"
#include "Joints/Constraint.h"
#include "Toolkit/DynoDraw.h"

/* A pair of geoms that may be touching, and the contact joints of their manifold (PS2:
 * gameapi/DynoSDK/Agents/Agent.cpp). */

typedef ContactPoint2 *(*GetManifoldFunc)(Geom *A, Geom *B);

// FUNCTION: BIONICLE 0x5a9b20
void Agent::RenderManifold() {
    for (ContactJoint *Cj = Joints.Head; Cj; Cj = Cj->Next) {
        float Depth = Cj->Point.w;
        VuVec Norm = ScaleFwd(Depth, Cj->Normal);
        VuVec P2 = Norm.AddFwd(Cj->Point);
        RenderPoint(P2, 0.01f, 0xffff0000);
        RenderPoint(Cj->Point, 0.01f, 0xffffffff);
        RenderLine(Cj->Point, P2, 0xfffffff);
    }
}

// FUNCTION: BIONICLE 0x5a9c00
void Agent::AddConstraints(DynoScene *Scene) {
    Constraint *C = &Scene->Constraints[Scene->NumConstraints];
    int NumConstraints = Scene->NumConstraints;
    int Limit = Scene->MaxConstraints - 5;
    for (ContactJoint *Cj = Joints.Head; Cj && NumConstraints < Limit; Cj = Cj->Next) {
        Cj->AddConstraints(C);
        NumConstraints = NumConstraints + 3;
        C += 3;
    }
    Scene->NumConstraints = NumConstraints;
}

// FUNCTION: BIONICLE 0x5a9c60
void Agent::GetConstraints(DynoScene *Scene) {
    for (ContactJoint *Cj = Joints.Head; Cj; Cj = Cj->Next) {
        Constraint *C = &Scene->Constraints[Scene->NumConstraints];
        Cj->Lamda[0] = C[0].Lamda;
        Cj->Lamda[1] = C[1].Lamda;
        Cj->Lamda[2] = C[2].Lamda;
        Scene->NumConstraints += 3;
    }
}

// FUNCTION: BIONICLE 0x5a9cb0
bool Agent::UpdateManifold(DynoScene *Engine) {
    Geom *A = GeomA;
    Geom *B = GeomB;
    RigidBody *BodyA = A->Body;
    RigidBody *BodyB = B->Body;
    if ((!BodyA || BodyA->Sleeping) && (!BodyB || BodyB->Sleeping)) {
        return false;
    }
    GetManifoldFunc ManifoldFunction = (GetManifoldFunc)Engine->ManifoldTable[A->Type][B->Type];
    ContactPoint2 *NewManifold = 0;
    if (ManifoldFunction) {
        NewManifold = ManifoldFunction(A, B);
    }
    LinkedList<ContactJoint> NewJointList;
    for (ContactPoint2 *NewP = NewManifold; NewP; NewP = NewP->Next) {
        if (Joints.Head) {
            ContactJoint *Cj = Joints.Head;
            ContactJoint *NextCj;
            do {
                NextCj = Cj->Next;
                if (Cj->Hash == NewP->Hash) {
                    Joints.Remove(Cj);
                    NewJointList.AddHead(Cj);
                    Cj->Update(NewP->Point, NewP->Normal, NewP->Depth);
                    goto found;
                }
                Cj = NextCj;
            } while (NextCj);
        }
        {
            Material *MA = NewP->MaterialA ? NewP->MaterialA : &Engine->DefaultMaterial;
            Material *MB = NewP->MaterialB;
            if (!MB) {
                MB = &Engine->DefaultMaterial;
            }
            float Friction = (MB->Friction + MA->Friction) * 0.5f;
            ContactJoint *NewCj = new ContactJoint(BodyA, BodyB, Friction, NewP->Hash);
            NewCj->Update(NewP->Point, NewP->Normal, NewP->Depth);
            NewJointList.AddHead(NewCj);
        }
    found:;
    }
    ContactJoint *Cj = Joints.Head;
    while (Cj) {
        ContactJoint *NextCj = Cj->Next;
        delete Cj;
        Cj = NextCj;
    }
    Joints.Head = NewJointList.Head;
    if (NewManifold && Engine->AgentCallBack) {
        Engine->AgentCallBack(this, NewManifold);
    }
    ContactPoint2 *P = NewManifold;
    while (P) {
        ContactPoint2 *Next = P->Next;
        delete P;
        P = Next;
    }
    return NewManifold != 0;
}
