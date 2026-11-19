#ifndef DYNO_ISLAND_H
#define DYNO_ISLAND_H

#include "Toolkit/ListNode.h"
#include "Toolkit/Memory.h"

struct RigidBody;
struct Joint;
struct Agent;

template <class T> struct LinkedList {
    T *Head;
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
};

#endif
