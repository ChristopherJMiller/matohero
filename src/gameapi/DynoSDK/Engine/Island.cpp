#include <float.h>
#include <math.h>
#include <stdlib.h>
#include "Engine/DynoScene.h"
#include "Joints/Constraint.h"
#include "Toolkit/DynoDraw.h"
#include "Gjk/GjkConvex.h"

extern "C" void *NuScratchAlloc64(int size);
extern "C" void NuScratchRelease(void);

/* A group of touching bodies that sleep and wake together (PS2: gameapi/DynoSDK/Engine/
 * Island.cpp). The small list methods are in DynoScene.cpp, where the original has them. */

// FUNCTION: BIONICLE 0x5a30f0
void Island::Render() {
    VuVec Min(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    VuVec Max(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    VuVec Lo(FLT_MAX, FLT_MAX, FLT_MAX);
    VuVec Hi;
    for (RigidBody *R = BodyList.Head; R; R = R->Next) {
        R->Geometry->GetMinMax(Min, Hi);
        for (int i = 0; i < 3; i++) {
            float *a = &Min.x;
            float *b = &Lo.x;
            float *c = &Max.x;
            float *d = &Hi.x;
            if (a[i] < b[i]) {
                b[i] = a[i];
            }
            if (c[i] < d[i]) {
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
    SweptAgent SweptAgentList[50];
    int NumSweptAgents = 0;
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
        VuVec VelA;
        VelA = Scaled(Scene->dt, MassA->LinearVelocity);
        RigidMass *MassB = A.GeomB->Body->MyRigidMass;
        VuVec VelB;
        VelB = Scaled(Scene->dt, MassB->LinearVelocity);
        VuVec RelVel;
        RelVel.x = A.GeomA->Body->MyRigidMass->LinearVelocity.x - A.GeomB->Body->MyRigidMass->LinearVelocity.x;
        RelVel.y = A.GeomA->Body->MyRigidMass->LinearVelocity.y - A.GeomB->Body->MyRigidMass->LinearVelocity.y;
        RelVel.z = A.GeomA->Body->MyRigidMass->LinearVelocity.z - A.GeomB->Body->MyRigidMass->LinearVelocity.z;
        if (A.GeomA->Tofi < 0.0f) {
            A.GeomA->Tofi = 1.0f;
            A.GeomA->Position().x -= VelA.x;
            A.GeomA->Position().y -= VelA.y;
            A.GeomA->Position().z -= VelA.z;
        }
        if (A.GeomB->Tofi < 0.0f) {
            A.GeomB->Tofi = 1.0f;
            A.GeomB->Position().x -= VelB.x;
            A.GeomB->Position().y -= VelB.y;
            A.GeomB->Position().z -= VelB.z;
        }
        float fMag = (float)sqrt(RelVel.x * RelVel.x + RelVel.y * RelVel.y + RelVel.z * RelVel.z);
        if (fMag > 20.0f) {
            float Tofi = 1.0f;
            if (GjkConvex::TimeOfImpact(*(GjkConvex *)A.GeomA, *(GjkConvex *)A.GeomB, VelA, VelB, Tofi) && Tofi > 0.0f) {
                SweptAgentList[a].Tofi = Tofi;
            }
        }
    }
    qsort(SweptAgentList, NumSweptAgents, sizeof(SweptAgent), SweptAgentComp);
    for (int i = 0; i < NumSweptAgents; i++) {
        Agent *A = SweptAgentList[i].A;
        float MinGeomTofi = A->GeomB->Tofi <= A->GeomA->Tofi ? A->GeomB->Tofi : A->GeomA->Tofi;
        if (SweptAgentList[i].Tofi <= MinGeomTofi) {
            A->GeomA->Tofi = A->GeomA->Tofi <= SweptAgentList[i].Tofi ? A->GeomA->Tofi : SweptAgentList[i].Tofi;
            A->GeomB->Tofi = A->GeomB->Tofi <= SweptAgentList[i].Tofi ? A->GeomB->Tofi : SweptAgentList[i].Tofi;
        }
    }
    for (int i = 0; i < NumSweptAgents; i++) {
        Agent *A = SweptAgentList[i].A;
        if (A->GeomA->Tofi > 0.0f) {
            VuVec Vel;
            Vel.x = Scene->dt * A->GeomA->Body->MyRigidMass->LinearVelocity.x;
            Vel.y = Scene->dt * A->GeomA->Body->MyRigidMass->LinearVelocity.y;
            Vel.z = Scene->dt * A->GeomA->Body->MyRigidMass->LinearVelocity.z;
            A->GeomA->Tofi += 0.05f;
            if (A->GeomA->Tofi > 1.0f) {
                A->GeomA->Tofi = 1.0f;
            }
            float t = A->GeomA->Tofi;
            VuVec Move;
            Move.x = Vel.x * t;
            Move.y = Vel.y * t;
            Move.z = Vel.z * t;
            A->GeomA->Position().x += Move.x;
            A->GeomA->Position().y += Move.y;
            A->GeomA->Position().z += Move.z;
            A->GeomA->Tofi = -1.0f;
            A->GeomA->Body->UpdateTransforms();
        }
        if (A->GeomB->Tofi > 0.0f) {
            A->GeomB->Tofi += 0.05f;
            if (A->GeomB->Tofi > 1.0f) {
                A->GeomB->Tofi = 1.0f;
            }
            VuVec Vel;
            Vel.x = Scene->dt * A->GeomB->Body->MyRigidMass->LinearVelocity.x;
            Vel.y = Scene->dt * A->GeomB->Body->MyRigidMass->LinearVelocity.y;
            Vel.z = Scene->dt * A->GeomB->Body->MyRigidMass->LinearVelocity.z;
            float t = A->GeomB->Tofi;
            VuVec Move;
            Move.x = Vel.x * t;
            Move.y = Vel.y * t;
            Move.z = Vel.z * t;
            A->GeomB->Position().x += Move.x;
            A->GeomB->Position().y += Move.y;
            A->GeomB->Position().z += Move.z;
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
    Scene->MaxConstraints = (Memory_PoolEnd->addr - Memory_MemPool->addr) / sizeof(Constraint);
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
