#ifndef DYNO_DYNOSCENE_H
#define DYNO_DYNOSCENE_H

extern "C" {
#include "nugscn.h"
}
#include <string.h>
#include "VuVec.h"
#include "DynoTerrain.h"
#include "Toolkit/Memory.h"
#include "Toolkit/ListNode.h"
#include "Engine/Island.h"
#include "Engine/DynoSetData.h"
#include "Engine/Collider.h"
#include "Engine/Material.h"
#include "Geoms/Geom.h"
#include "Geoms/BoxGeom.h"
#include "Geoms/SphereGeom.h"
#include "Geoms/KdTerrain.h"
#include "Geoms/EllipseGeom.h"
#include "Engine/RigidMass.h"
#include "Entities/RigidBody.h"
#include "Entities/SpecialObj.h"
#include "Geoms/CapsuleGeom.h"
#include "Geoms/ConvexMesh.h"
#include "Geoms/CompoundGeom.h"
#include "Joints/BallJoint.h"
#include "Joints/HingeJoint.h"

struct Encounter;
struct BroadPhase : DynoMem<BroadPhase> {
    char Layout[0x2c];
    int NumEncounters;
    int MaxEncounters;
    struct Encounter *EncounterList;

    BroadPhase(int MaxColliders, int MaxEncounters);
    void RenderColliders();
    bool AddCollider(Collider *C, VuVec &Min, VuVec &Max);
    void RemoveCollider(Collider *C);
    int AABBCastColliders2D(DynoRay &Ray, VuVec &Extents, Collider **List, int MaxColliders);
};
struct Encounter {
    Collider *C0;
    Collider *C1;
    int Type;
};
struct Constraint;
struct Platform : ListNode<Platform>, DynoMem<Platform> {
    RigidBody *Body;

    Platform(dynoPlatform &P, NUGSCN *Gscene, bool Debug);
};

/* gameapi/DynoSDK/Engine/DynoScene.cpp: the physics scene. PS2 names; the PC layout has no
 * vtable and no padding after the empty DynoMem base, and the members are public here. */
struct Pair {
    Agent *A;
    Geom *G0;
    Geom *G1;

    bool operator==(const Pair &p) const {
        return G0 == p.G0 && G1 == p.G1;
    }
    bool operator<(const Pair &p) const {
        return G0 < p.G0 || (G0 == p.G0 && G1 < p.G1);
    }
};

/* The PS2's NuSet: a sorted array. */
template <class T> struct NuSet {
    unsigned short NumItems;
    unsigned short MaxItems;
    T *Data;

    NuSet() {
        NumItems = 0;
        MaxItems = 0;
        Data = 0;
    }
    void Alloc(unsigned short maxitems) {
        NumItems = 0;
        MaxItems = maxitems;
        Data = (T *)Memory::AllocLarge(maxitems * sizeof(T));
    }
    void Erase(int Index) {
        memmove(&Data[Index], &Data[Index + 1], (NumItems - Index) * sizeof(T));
        NumItems--;
    }
    T *Insert(T &Item);
    void Erase(T &Item);
};

struct DynoScene : DynoMem<DynoScene> {
    int NumBodies;
    LinkedList<Island> IslandList;
    LinkedList<Platform> Platforms;
    LinkedList<SpecialObj> InstanceList;
    Material DefaultMaterial;
    bool useFancyCast;
    float dt;
    float invdt;
    bool Locked;
    BroadPhase *BPhase;
    NuSet<Pair> PairList;
    unsigned int PriorityMask;
    unsigned int GroupTable[32];
    KdTerrain *TerrainGeom;
    int NumIterations;
    int TimeBarHandle;
    int NumConstraints;
    int MaxConstraints;
    Constraint *Constraints;
    float Gravity;
    void (*AgentCallBack)();
    void *ManifoldTable[9][9];

    DynoScene(int MaxColliders, int MaxPairs);
    static RigidBody *CreateBox(float Mass, VuVec &Extents);
    static RigidBody *CreateSphere(float Mass, float Radius);
    static RigidBody *CreateEllipseY(float Mass, float Radius, float YScale);
    void LoadTerrainFromGscene(NUGSCN *Gscene);
    void RenderTerrain();
    void RenderContactPoints();
    bool AddBody(RigidBody *B);
    bool AddShape(Geom *Shape);
    void AddAgent(Agent *A);
    void AddJoint(Joint *J);
    void RemoveShape(Geom *Shape);
    void Evolve();
    void UpdatePlatforms();
    void Reset();
    void UpdateIslands();
    void ProcessEncounters();
    void EnableTerrainCollision(Geom *Shape);
    void LoadPlatforms(NUGSCN *Gscene);
    void LoadFromDynoBlock2(NUGSCN *Gscene);
    void LoadFromSpecialObjects(NUGSCN *Gscene);
    void LoadFromGscene(NUGSCN *Gscene);
    void RemoveAgents(Geom *G);
    void SetTimeStep(float dt_seconds);
    float GetTimeStep();
    void SetSolverAccuracy(int numiterations);
    Geom *OldRayCast(DynoRay &Ray, RayResult &Result, RayFlags Flags, unsigned short GroupMask);
    Geom *OldSphereCast(DynoRay &Ray, RayResult &Result, RayFlags Flags, unsigned short GroupMask);
    Geom *RayCast(DynoRay &Ray, RayResult &Result, RayFlags Flags, unsigned short GroupMask);
    Geom *SphereCast(DynoRay &Ray, RayResult &Result, RayFlags Flags, unsigned short GroupMask);
    Geom *OldBionicleCast(DynoRay &Ray, RayResult &Result, RayFlags Flags, unsigned short GroupMask);
    Geom *BionicleCast(DynoRay &Ray, RayResult &Result, RayFlags Flags, unsigned short GroupMask);
    int GetAllBodies(int MaxBodies, RigidBody **Array);
    void SetGroupPriority(char Group, bool High);
    void EnableAllGroups();
    void SolveConstraints();
    KdTerrain *GetTerrain();
    void InitManifoldTable();
    void SetPlatformGroup(int Group);
    void UseFancyCast(bool b);
    void RemoveBody(RigidBody *B);
    void RenderColliders();
    void RenderGeoms();
    void RenderIslands();
    void RenderInstances();
};

/* The Agent constructor, inline everywhere: the shape with the lower type comes first. */
__inline Agent::Agent(Geom *a, Geom *b) {
    MyIsland = 0;
    if (a->Type < b->Type) {
        GeomA = a;
        GeomB = b;
    } else {
        GeomA = b;
        GeomB = a;
    }
}

#endif
