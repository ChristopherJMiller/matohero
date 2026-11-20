#ifndef DYNO_ISLAND_H
#define DYNO_ISLAND_H

#include "Toolkit/ListNode.h"
#include "Toolkit/Memory.h"
#include "Joints/ContactJoint.h"

struct RigidBody;
struct Geom;
struct DynoScene;
struct Island;

template <class T> struct LinkedList {
    T *Head;

    LinkedList() {
        Head = 0;
    }
    void AddHead(T *Node) {
        if (Node) {
            Node->Next = Head;
            Node->Previous = 0;
            if (Head) {
                Head->Previous = Node;
            }
            Head = Node;
        }
    }
    void Remove(T *Node) {
        if (Node) {
            if (Node->Next) {
                Node->Next->Previous = Node->Previous;
            }
            if (Node->Previous) {
                Node->Previous->Next = Node->Next;
            } else {
                Head = Node->Next;
            }
            Node->Next = 0;
            Node->Previous = 0;
        }
    }
};

/* gameapi/DynoSDK/Agents/Agent.cpp: a pair of geoms in contact. */
struct Constraint;

struct Agent : ListNode<Agent>, DynoMem<Agent> {
    Geom *GeomA;
    Geom *GeomB;
    Island *MyIsland;
    LinkedList<ContactJoint> Joints;

    Agent(Geom *a, Geom *b);
    void RenderManifold();
    bool UpdateManifold(DynoScene *Scene);
    void AddConstraints(DynoScene *Scene);
    void GetConstraints(DynoScene *Scene);
};

/* gameapi/DynoSDK/Joints/Joint.cpp: a constraint between two bodies (PS2 names; the PC has
 * the vtable first). AddConstraints fills in NumConstraints rows of the scene's constraint
 * array and GetLamdas reads the solved multipliers back. */
struct Joint : ListNode<Joint> {
    bool Enabled;
    RigidBody *Body1;
    RigidBody *Body2;
    int NumConstraints;
    int ConstraintIndex;
    virtual void Render() = 0;
    virtual void AddConstraints(Constraint *C) = 0;
    virtual void GetLamdas(Constraint *C) = 0;
    /* Two unit vectors perpendicular to N and each other (0x5ad6c0). */
    static void PlaneSpace(VuVec &N, VuVec &P, VuVec &Q);
};

/* gameapi/DynoSDK/Engine/Island.cpp: a group of touching bodies that sleep and wake
 * together. Layout so far as RigidBody needs it. */
struct Island : ListNode<Island>, DynoMem<Island> {
    short Active : 1;
    short Subdivide : 1;
    short HasSweptAgents : 1;
    LinkedList<RigidBody> BodyList;
    LinkedList<Joint> JointList;
    LinkedList<Agent> AgentList;

    __forceinline Island() {
        Active = 0;
        Subdivide = 0;
        HasSweptAgents = 0;
    }
    void Render();
    void Evolve(DynoScene *Scene);
    void Sweep(DynoScene *Scene);
    void MergeIsland(Island *Other, DynoScene *Scene);
    void AddBody(RigidBody *B);
    void ReleaseBody(RigidBody *B);
    void AddJoint(Joint *J);
    void ReleaseAgent(Agent *A);
    void AddAgent(Agent *A);
};

#endif
