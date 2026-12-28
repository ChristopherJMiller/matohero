#include <float.h>
#include <math.h>
#include <stdlib.h>
#include "Engine/DynoScene.h"
#include "Joints/Constraint.h"
#include "Toolkit/DynoDraw.h"
#include "Gjk/GjkConvex.h"
#include "Contact/ContactPoint.h"

extern "C" void *NuScratchAlloc64(int size);
extern "C" void NuScratchRelease(void);

/* A group of touching bodies that sleep and wake together (PS2: gameapi/DynoSDK/Engine/
 * Island.cpp). The small list methods are in DynoScene.cpp, where the original has them. */

// FUNCTION: BIONICLE 0x5a30f0
void Island::Render() {
    VuVec Min;
    Min.x = -FLT_MAX;
    Min.y = -FLT_MAX;
    Min.z = -FLT_MAX;
    VuVec Lo(FLT_MAX, FLT_MAX, FLT_MAX);
    VuVec Max = Min;
    VuVec Hi;
    float *a = &Min.x;
    float *b = &Lo.x;
    float *c = &Max.x;
    float *d = &Hi.x;
    int i;
    for (RigidBody *R = BodyList.Head; R; R = R->Next) {
        R->Geometry->GetMinMax(Min, Hi);
        for (i = 0; i < 3; i++) {
            if (a[i] < b[i]) {
                b[i] = a[i];
            }
            if (d[i] > c[i]) {
                c[i] = d[i];
            }
        }
    }
    RenderBox(Lo, Max, Active ? 0xffffffff : 0xffff0000);
}

/* The scalar times the vector, as a temporary (the PS2's VuVec has it as a friend). */
static __forceinline VuVec Scaled(float s, VuVec &v) {
    VuVec r;
    r.x = s * v.x;
    r.y = s * v.y;
    r.z = s * v.z;
    return r;
}

/* An agent with a fast shape and when in the step its shapes first touch. */
struct SweptAgent {
    Agent *A;
    float Tofi;
};

// FUNCTION: BIONICLE 0x5a31e0
static int SweptAgentComp(const void *a, const void *b) {
    return ((SweptAgent *)a)->Tofi < ((SweptAgent *)b)->Tofi;
}

/* Moves the shapes of the agents with a fast body back by their velocity, finds each pair's
 * time of impact, and moves them forward again as far as their earliest impact allows. */
// FUNCTION: BIONICLE 0x5a3200
void Island::Sweep(DynoScene *Scene) {
    int NumSweptAgents = 0;
    SweptAgent SweptAgentList[50];
    for (Agent *A = AgentList.Head; A; A = A->Next) {
        if (A->GeomA->Convex && A->GeomB->Convex && (A->GeomA->Swept || A->GeomB->Swept)) {
            SweptAgentList[NumSweptAgents].A = A;
            SweptAgentList[NumSweptAgents].Tofi = 1.0f;
            A->GeomA->Tofi = -1.0f;
            NumSweptAgents++;
            A->GeomB->Tofi = -1.0f;
        }
    }
    for (int a = 0; a < NumSweptAgents; a++) {
        Agent &A = *SweptAgentList[a].A;
        RigidMass *MassA = A.GeomA->Body->MyRigidMass;
        VuVec VelA = Scaled(Scene->dt, MassA->LinearVelocity);
        RigidMass *MassB = A.GeomB->Body->MyRigidMass;
        VuVec VelB = Scaled(Scene->dt, MassB->LinearVelocity);
        VuVec RelVel = SubFwd(A.GeomA->Body->MyRigidMass->LinearVelocity, A.GeomB->Body->MyRigidMass->LinearVelocity);
        if (A.GeomA->Tofi < 0.0f) {
            A.GeomA->Tofi = 1.0f;
            A.GeomA->Position() -= VelA;
        }
        if (A.GeomB->Tofi < 0.0f) {
            A.GeomB->Tofi = 1.0f;
            A.GeomB->Position() -= VelB;
        }
        GjkConvex *GjkA = (GjkConvex *)A.GeomA;
        GjkConvex *GjkB = (GjkConvex *)A.GeomB;
        float fMag;
        VU_MAGNITUDE(RelVel, fMag);
        if (fMag > 20.0f) {
            float Tofi = 1.0f;
            if (GjkConvex::TimeOfImpact(*GjkA, *GjkB, VelA, VelB, Tofi) && Tofi > 0.0f) {
                SweptAgentList[a].Tofi = Tofi;
            }
        }
    }
    qsort(SweptAgentList, NumSweptAgents, sizeof(SweptAgent), SweptAgentComp);
    for (int i = 0; i < NumSweptAgents; i++) {
        Agent *A = SweptAgentList[i].A;
        float MinGeomTofi = A->GeomA->Tofi < A->GeomB->Tofi ? A->GeomA->Tofi : A->GeomB->Tofi;
        if (!(MinGeomTofi < SweptAgentList[i].Tofi)) {
            A->GeomA->Tofi = SweptAgentList[i].Tofi < A->GeomA->Tofi ? SweptAgentList[i].Tofi : A->GeomA->Tofi;
            A->GeomB->Tofi = SweptAgentList[i].Tofi < A->GeomB->Tofi ? SweptAgentList[i].Tofi : A->GeomB->Tofi;
        }
    }
    for (int i = 0; i < NumSweptAgents; i++) {
        Agent *A = SweptAgentList[i].A;
        if (A->GeomA->Tofi > 0.0f) {
            float dt = Scene->dt;
            VuVec Vel = Scaled(dt, A->GeomA->Body->MyRigidMass->LinearVelocity);
            A->GeomA->Tofi += 0.05f;
            if (A->GeomA->Tofi > 1.0f) {
                A->GeomA->Tofi = 1.0f;
            }
            float t = A->GeomA->Tofi;
            VuVec Move = Scaled(t, Vel);
            A->GeomA->Position() += Move;
            A->GeomA->Tofi = -1.0f;
            A->GeomA->Body->UpdateTransforms();
        }
        if (A->GeomB->Tofi > 0.0f) {
            A->GeomB->Tofi += 0.05f;
            if (A->GeomB->Tofi > 1.0f) {
                A->GeomB->Tofi = 1.0f;
            }
            float dt = Scene->dt;
            VuVec Vel = Scaled(dt, A->GeomB->Body->MyRigidMass->LinearVelocity);
            float t = A->GeomB->Tofi;
            VuVec Move = Scaled(t, Vel);
            A->GeomB->Position() += Move;
            A->GeomB->Tofi = -1.0f;
            A->GeomB->Body->UpdateTransforms();
        }
    }
}

// FUNCTION: BIONICLE 0x5a39a0
void Island::Evolve(DynoScene *Scene) {
    if (HasSweptAgents) {
        Sweep(Scene);
    }
    for (Agent *A = AgentList.Head; A; A = A->Next) {
        A->UpdateManifold(Scene);
    }
    Active = 0;
    VuMtx *WI = (VuMtx *)NuScratchAlloc64(0x3200);
    for (RigidBody *B = BodyList.Head; B; B = B->Next) {
        if (!B->Hibernating && B->MyRigidMass && !B->Pinned) {
            B->MyRigidMass->CalculateWorldInertia(*WI);
            B->MyRigidMass->WorldInertia = WI;
            WI++;
            if (!B->KeyFramed) {
                B->MyRigidMass->NetForce.y = B->MyRigidMass->Mass * Scene->Gravity + B->MyRigidMass->NetForce.y;
                B->MyRigidMass->IntegrateVelocity(Scene->dt);
            }
        }
    }
    Scene->Constraints = (Constraint *)((Memory_MemPool->addr + 0xf) & ~0xf);
    Scene->MaxConstraints = (int)((Memory_PoolEnd->addr - Memory_MemPool->addr) / sizeof(Constraint));
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ != 4
    /* No more than i686's room (Memory_Pool32), so that Agent::AddConstraints drops the contacts i686 drops (the
     * maintainer's decision of 2026-12-28, docs/decisions.md). This pool, twice cl's, leaves more. */
    if (Scene->MaxConstraints > Memory::Room32(DynoSize32<Constraint>::value)) {
        Scene->MaxConstraints = Memory::Room32(DynoSize32<Constraint>::value);
    }
#endif
    Scene->NumConstraints = 0;
    for (Joint *J = JointList.Head; J; J = J->Next) {
        if (J->Enabled) {
            J->ConstraintIndex = Scene->NumConstraints;
            J->AddConstraints(&Scene->Constraints[Scene->NumConstraints]);
            Scene->NumConstraints += J->NumConstraints;
        }
    }
    int ContactStart = Scene->NumConstraints;
    for (Agent *A = AgentList.Head; A; A = A->Next) {
        A->AddConstraints(Scene);
    }
    Scene->SolveConstraints();
    Scene->NumConstraints = 0;
    for (Joint *J = JointList.Head; J; J = J->Next) {
        if (J->Enabled) {
            J->GetLamdas(Scene->Constraints);
            Scene->NumConstraints += J->NumConstraints;
        }
    }
    Scene->NumConstraints = ContactStart;
    for (Agent *A = AgentList.Head; A; A = A->Next) {
        A->GetConstraints(Scene);
    }
    for (RigidBody *B = BodyList.Head; B; B = B->Next) {
        if (!B->Hibernating && B->MyRigidMass && !B->Pinned) {
            B->MyRigidMass->IntegratePosition(Scene->dt);
            B->MyRigidMass->GetTransform(&B->Transform);
            B->UpdateSpecial();
            B->UpdateGeometry();
            B->SleepTest(Scene->invdt);
            if (!B->Sleeping) {
                Active = 1;
            }
        }
    }
    NuScratchRelease();
}

// FUNCTION: BIONICLE 0x5a3bb0
void Island::MergeIsland(Island *I, DynoScene *S) {
    HasSweptAgents |= I->HasSweptAgents;
    for (RigidBody *B = I->BodyList.Head; B; B = B->Next) {
        B->MyIsland = this;
        if (!B->Sleeping) {
            Active = 1;
        }
    }
    for (Agent *A = I->AgentList.Head; A; A = A->Next) {
        A->MyIsland = this;
    }
    if (I->BodyList.Head) {
        RigidBody *Tail = BodyList.Head;
        if (!Tail) {
            BodyList.Head = I->BodyList.Head;
        } else {
            while (Tail->Next) {
                Tail = Tail->Next;
            }
            Tail->Next = I->BodyList.Head;
            I->BodyList.Head->Previous = Tail;
        }
    }
    if (I->AgentList.Head) {
        Agent *Tail = AgentList.Head;
        if (!Tail) {
            AgentList.Head = I->AgentList.Head;
        } else {
            while (Tail->Next) {
                Tail = Tail->Next;
            }
            Tail->Next = I->AgentList.Head;
            I->AgentList.Head->Previous = Tail;
        }
    }
    if (I->JointList.Head) {
        Joint *Tail = JointList.Head;
        if (!Tail) {
            JointList.Head = I->JointList.Head;
        } else {
            while (Tail->Next) {
                Tail = Tail->Next;
            }
            Tail->Next = I->JointList.Head;
            I->JointList.Head->Previous = Tail;
        }
    }
    S->IslandList.Remove(I);
    delete I;
}
