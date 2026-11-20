#ifndef DYNO_ISLAND_H
#define DYNO_ISLAND_H

#include "Toolkit/ListNode.h"
#include "Toolkit/Memory.h"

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

/* gameapi/DynoSDK/Agents/Agent.cpp: a pair of geoms in contact (only what Island needs). */
struct ContactJoint : ListNode<ContactJoint>, DynoMem<ContactJoint> {
    char Layout[0x30]; /* gameapi/DynoSDK/Joints/ContactJoint.cpp: 0x38 bytes in all */
};

struct Agent : ListNode<Agent>, DynoMem<Agent> {
    Geom *GeomA;
    Geom *GeomB;
    Island *MyIsland;
    LinkedList<ContactJoint> Joints;

    Agent(Geom *a, Geom *b);
    void RenderManifold();
};

/* gameapi/DynoSDK/Joints/Joint.cpp: the PC has the vtable first. */
struct Joint : ListNode<Joint> {
    bool Enabled;
    RigidBody *Body1;
    RigidBody *Body2;
    virtual void Render();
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
    void MergeIsland(Island *Other, DynoScene *Scene);
    void AddBody(RigidBody *B);
    void ReleaseBody(RigidBody *B);
    void AddJoint(Joint *J);
    void ReleaseAgent(Agent *A);
    void AddAgent(Agent *A);
};

#endif
