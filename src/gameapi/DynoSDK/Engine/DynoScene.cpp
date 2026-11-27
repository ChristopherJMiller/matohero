extern "C" {
#include "nucamera.h"
#include "nuvec.h"
#include "nuspecial.h"
#include "numtx.h"
#include "nustring.h"
}
#include <string.h>
#include <math.h>
/* CreateBox and CreateSphere call the geoms' constructors out of line. */
#define DYNO_CTOR_ATTR __declspec(noinline)
#define DYNO_INLINE_NEW
#include "Engine/DynoScene.h"
#include "Contact/Manifold.h"
#include "Joints/Constraint.h"

/* The Dyno physics scene (PS2: gameapi/DynoSDK/Engine/DynoScene.cpp), PC part 1:
 * 0x597290-0x598ef0. The out-of-line copies of Island's and RayResult's inline methods
 * the compiler emitted into this object are defined here too. */

// FUNCTION: BIONICLE 0x597290
bool Geom::OverlapsAABB(VuVec &Min, VuVec &Max) {
    VuVec gmin, gmax;
    GetMinMax(gmin, gmax);
    return gmin.x < Max.x && gmax.x > Min.x && gmin.y < Max.y && gmax.y > Min.y &&
           gmin.z < Max.z && gmax.z > Min.z;
}

// FUNCTION: BIONICLE 0x597340
RayResult &RayResult::operator=(const RayResult &r) {
    Tofi = r.Tofi;
    HitPoint = r.HitPoint;
    HitNormal = r.HitNormal;
    FaceIndex = r.FaceIndex;
    TerrainType = r.TerrainType;
    FilterType = r.FilterType;
    EmbeddedDist = r.EmbeddedDist;
    MinDist = r.MinDist;
    EPoint = r.EPoint;
    Errored = r.Errored;
    Embedded = r.Embedded;
    return *this;
}

// FUNCTION: BIONICLE 0x5973d0
void DynoScene::SetTimeStep(float dt_seconds) {
    dt = dt_seconds;
    invdt = 1.0f / dt_seconds;
}

// FUNCTION: BIONICLE 0x5973f0
float DynoScene::GetTimeStep() {
    return dt;
}

// FUNCTION: BIONICLE 0x597400
void DynoScene::SetSolverAccuracy(int numiterations) {
    NumIterations = numiterations;
}

// FUNCTION: BIONICLE 0x597e60
int DynoScene::GetAllBodies(int MaxBodies, RigidBody **Array) {
    int n = 0;
    for (Island *I = IslandList.Head; I; I = I->Next) {
        for (RigidBody *B = I->BodyList.Head; B; B = B->Next) {
            Array[n++] = B;
            if (n == MaxBodies) {
                return n;
            }
        }
    }
    return n;
}

// FUNCTION: BIONICLE 0x597ea0
void DynoScene::SetGroupPriority(char Group, bool High) {
    if (High) {
        PriorityMask |= 1 << Group;
    } else {
        PriorityMask &= ~(1 << Group);
    }
}

// FUNCTION: BIONICLE 0x598880
KdTerrain *DynoScene::GetTerrain() {
    return TerrainGeom;
}

// FUNCTION: BIONICLE 0x597ed0
void DynoScene::EnableAllGroups() {
    for (int i = 0; i < 32; i++) {
        GroupTable[i] = 0xffffffff;
    }
}

// FUNCTION: BIONICLE 0x597f40
void DynoScene::RenderColliders() {
    if (BPhase) {
        BPhase->RenderColliders();
    }
}

// FUNCTION: BIONICLE 0x597f50
void DynoScene::RenderGeoms() {
    for (Island *I = IslandList.Head; I; I = I->Next) {
        for (RigidBody *B = I->BodyList.Head; B; B = B->Next) {
            Geom *G = B->Geometry;
            if (G) {
                VuVec Min, Max;
                float MinZ;
                G->GetMinMax(Min, Max);
                if (NuCameraClipTestExtentsGeneric((NUVEC *)&Min, (NUVEC *)&Max, 0, 200.0f, 0, &MinZ)) {
                    B->Geometry->Render();
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x598840
void DynoScene::RenderIslands() {
    for (Island *I = IslandList.Head; I; I = I->Next) {
        I->Render();
    }
}

// FUNCTION: BIONICLE 0x598860
void DynoScene::RenderInstances() {
    for (SpecialObj *S = InstanceList.Head; S; S = S->Next) {
        S->Render();
    }
}

// FUNCTION: BIONICLE 0x598980
void DynoScene::SetPlatformGroup(int Group) {
    for (Platform *P = Platforms.Head; P; P = P->Next) {
        P->Body->Geometry->SetGroup(Group);
    }
}

// FUNCTION: BIONICLE 0x5989b0
void DynoScene::UseFancyCast(bool b) {
    useFancyCast = b;
}

// TEMPLATE: BIONICLE 0x598a80
// LinkedList<Island>::AddHead

// TEMPLATE: BIONICLE 0x598ab0
// LinkedList<Island>::Remove

// FUNCTION: BIONICLE 0x598b00
template <> Pair *NuSet<Pair>::Insert(Pair &Item) {
    int Left = 0;
    int Right = NumItems - 1;
    while (Left <= Right) {
        int Mid = (Left + Right) / 2;
        if (Data[Mid] == Item) {
            return &Data[Mid];
        }
        if (Data[Mid] < Item) {
            Left = Mid + 1;
        } else {
            Right = Mid - 1;
        }
    }
    if (Left != NumItems) {
        if (Data[Left] == Item) {
            return &Data[Left];
        }
        memmove(&Data[Left + 1], &Data[Left], (NumItems - Left) * sizeof(Pair));
    }
    Data[Left] = Item;
    NumItems++;
    return &Data[Left];
}

// FUNCTION: BIONICLE 0x598c00
template <> void NuSet<Pair>::Erase(Pair &Item) {
    int Left = 0;
    int Right = NumItems - 1;
    while (Left <= Right) {
        int Mid = (Left + Right) / 2;
        if (Data[Mid] == Item) {
            Item = Data[Mid];
            memmove(&Data[Mid], &Data[Mid + 1], (NumItems - Mid) * sizeof(Pair));
            NumItems--;
            return;
        }
        if (Data[Mid] < Item) {
            Left = Mid + 1;
        } else {
            Right = Mid - 1;
        }
    }
}

// FUNCTION: BIONICLE 0x598cb0
void *Memory::AllocLarge(size_t size) {
    DynoLargeBlock *Best = 0;
    DynoLargeBlock *BestPrevious = 0;
    DynoLargeBlock *Previous = 0;
    unsigned int BestSize = 0x7fffffff;
    for (DynoLargeBlock *B = Memory_LargePool; B; B = B->next) {
        if (B->size >= size && B->size < BestSize) {
            BestSize = B->size;
            Best = B;
            BestPrevious = Previous;
        }
        Previous = B;
    }
    if (!Best) {
        Memory_MemPool->addr += 0xf;
        Memory_MemPool->addr &= ~0xf;
        void *r = (void *)Memory_MemPool->addr;
        Memory_MemPool->addr += size;
        return r;
    }
    if (BestPrevious) {
        BestPrevious->next = Best->next;
    } else {
        Memory_LargePool = Best->next;
    }
    return Best;
}

// FUNCTION: BIONICLE 0x598d30
void Island::AddJoint(Joint *J) {
    JointList.AddHead(J);
}

// FUNCTION: BIONICLE 0x598d60
void Island::ReleaseAgent(Agent *A) {
    AgentList.Remove(A);
    A->MyIsland = 0;
}

// FUNCTION: BIONICLE 0x598da0
void Island::ReleaseBody(RigidBody *B) {
    BodyList.Remove(B);
    B->MyIsland = 0;
}

// FUNCTION: BIONICLE 0x598de0
void Island::AddBody(RigidBody *B) {
    if (B) {
        BodyList.AddHead(B);
        B->MyIsland = this;
        if (!B->Sleeping) {
            Active = 1;
        }
    }
}

// FUNCTION: BIONICLE 0x598e20
void Island::AddAgent(Agent *A) {
    A->MyIsland = this;
    AgentList.AddHead(A);
    if (A->GeomA->Swept || A->GeomB->Swept) {
        HasSweptAgents = 1;
    }
}

// FUNCTION: BIONICLE 0x598e60
void DynoScene::RemoveBody(RigidBody *B) {
    if (B && B->InScene) {
        if (B->Geometry) {
            B->Geometry->RemoveFromScene(this);
        }
        if (B->MySpecial && B->MySpecial->Instance) {
            /* The linker folded LinkedList<SpecialObj>::Remove into <Island>'s (same code). */
            ((LinkedList<Island> *)&InstanceList)->Remove((Island *)B->MySpecial);
        }
        Island *I = B->MyIsland;
        if (I) {
            I->ReleaseBody(B);
            if (!I->BodyList.Head && !I->JointList.Head && !I->AgentList.Head) {
                IslandList.Remove(I);
                delete I;
            }
        }
        NumBodies--;
        B->InScene = 0;
        B->MyIsland = 0;
    }
}

// FUNCTION: BIONICLE 0x597410
Geom *DynoScene::OldRayCast(DynoRay &Ray, RayResult &Result, RayFlags Flags, unsigned short GroupMask) {
    DynoRay TempRay;
    RayResult TempResult;
    VuVec Min, Max;
    Geom *Closest;

    Result.Tofi = TempResult.Tofi = Ray.Length;
    memcpy(&TempRay, &Ray, sizeof(DynoRay));
    Min = Ray.Origin;
    Max = Ray.Origin;
    Closest = 0;
    if (Ray.Normal.x > 0.0f) {
        Max.x += Ray.Normal.x * Ray.Length;
    } else {
        Min.x += Ray.Normal.x * Ray.Length;
    }
    if (Ray.Normal.y > 0.0f) {
        Max.y += Ray.Normal.y * Ray.Length;
    } else {
        Min.y += Ray.Normal.y * Ray.Length;
    }
    if (Ray.Normal.z > 0.0f) {
        Max.z += Ray.Normal.z * Ray.Length;
    } else {
        Min.z += Ray.Normal.z * Ray.Length;
    }
    for (Island *I = IslandList.Head; I; I = I->Next) {
        for (RigidBody *B = I->BodyList.Head; B; B = B->Next) {
            Geom *G = B->Geometry;
            if (G && G->Castable && (G->GroupMask & GroupMask)) {
                if (G->OverlapsAABB(Min, Max) && B->Geometry->RayCast(TempRay, TempResult, Flags) &&
                    TempResult.Tofi < TempRay.Length) {
                    TempRay.Length = TempResult.Tofi;
                    Result = TempResult;
                    Closest = G;
                }
            }
        }
    }
#define TERRAIN ((Geom *)TerrainGeom)
    if (TERRAIN && (TERRAIN->GroupMask & GroupMask)) {
        if (TERRAIN->RayCast(TempRay, TempResult, Flags) && TempResult.Tofi < TempRay.Length) {
            TempRay.Length = TempResult.Tofi;
            Result = TempResult;
            Closest = TERRAIN;
        }
    }
    VuVec *N = &Result.HitNormal;
    NuVecNorm((NUVEC *)N, (NUVEC *)N);
    N->w = 1.0f;
    return Closest;
}

// FUNCTION: BIONICLE 0x598ef0
Geom *DynoScene::RayCast(DynoRay &Ray, RayResult &Result, RayFlags Flags, unsigned short GroupMask) {
    DynoRay TempRay;
    RayResult TempResult;
    Collider *List[500];
    Geom *ClosestBody;

    if (!useFancyCast) {
        return OldRayCast(Ray, Result, Flags, GroupMask);
    }
    Result.Tofi = Ray.Length;
    memcpy(&TempRay, &Ray, sizeof(DynoRay));
    VuVec Extents(0.0f, 0.0f, 0.0f);
    ClosestBody = 0;
    int NumColliders = BPhase->AABBCastColliders2D(Ray, Extents, List, 500);
    int i = 0;
    if (NumColliders > 0) {
        do {
            Geom *G = List[i]->Shape;
            if (G && G->Castable && (G->GroupMask & GroupMask)) {
                if (G->RayCast(TempRay, TempResult, Flags) && TempResult.Tofi < TempRay.Length) {
                    TempRay.Length = TempResult.Tofi;
                    Result = TempResult;
                    ClosestBody = G;
                }
            }
            i++;
        } while (i < NumColliders);
    }
    if (TERRAIN && (TERRAIN->GroupMask & GroupMask)) {
        if (TERRAIN->RayCast(TempRay, TempResult, Flags) && TempResult.Tofi < TempRay.Length) {
            TempRay.Length = TempResult.Tofi;
            Result = TempResult;
            ClosestBody = TERRAIN;
        }
    }
    VuVec *N = &Result.HitNormal;
    NuVecNorm((NUVEC *)N, (NUVEC *)N);
    N->w = 1.0f;
    return ClosestBody;
}

// FUNCTION: BIONICLE 0x599090
Geom *DynoScene::SphereCast(DynoRay &Ray, RayResult &Result, RayFlags Flags, unsigned short GroupMask) {
    Collider *List[500];
    Geom *ClosestBody;

    if (!useFancyCast) {
        return OldSphereCast(Ray, Result, Flags, GroupMask);
    }
    Result.Tofi = Ray.Length;
    VuVec Extents(Ray.Radius, Ray.Radius, Ray.Radius);
    ClosestBody = 0;
    int NumColliders = BPhase->AABBCastColliders2D(Ray, Extents, List, 500);
    int i = 0;
    if (NumColliders > 0) {
        do {
            Geom *G = List[i]->Shape;
            if (G && G->Castable && (G->GroupMask & GroupMask)) {
                if (G->SphereCast(Ray, Result, Flags) && Result.Tofi < Ray.Length) {
                    Ray.Length = Result.Tofi;
                    ClosestBody = G;
                }
            }
            i++;
        } while (i < NumColliders);
    }
    if (TERRAIN && (TERRAIN->GroupMask & GroupMask)) {
        if (TERRAIN->SphereCast(Ray, Result, Flags) && Result.Tofi < Ray.Length) {
            Ray.Length = Result.Tofi;
            ClosestBody = TERRAIN;
        }
    }
    Result.Tofi = Ray.Length;
    VuVec *N = &Result.HitNormal;
    NuVecNorm((NUVEC *)N, (NUVEC *)N);
    N->w = 1.0f;
    return ClosestBody;
}

// FUNCTION: BIONICLE 0x599590
void DynoScene::RenderTerrain() {
    Geom *T = (Geom *)TerrainGeom;
    if (T) {
        T->Render();
    }
}

// FUNCTION: BIONICLE 0x5995a0
void DynoScene::RenderContactPoints() {
    for (int i = 0; i < PairList.NumItems; i++) {
        PairList.Data[i].A->RenderManifold();
    }
}

// FUNCTION: BIONICLE 0x599620
DynoScene::DynoScene(int MaxColliders, int MaxPairs) {
    Locked = false;
    NumBodies = 0;
    PriorityMask = 0xfffff;
    EnableAllGroups();
    Gravity = -9.8f;
    TerrainGeom = 0;
    useFancyCast = true;
    BPhase = new BroadPhase(MaxColliders, MaxPairs);
    PairList.Alloc(MaxPairs);
    Locked = false;
    dt = 1.0f / 60.0f;
    invdt = 59.999996f;
    NumIterations = 5;
    AgentCallBack = 0;
    InitManifoldTable();
    TimeBarHandle = -1;
}

// FUNCTION: BIONICLE 0x599740
bool DynoScene::AddBody(RigidBody *B) {
    Island *I;
    if (B && !B->InScene) {
        if (B->Geometry && !B->Geometry->AddToScene(this)) {
            return false;
        }
        if (B->MySpecial && B->MySpecial->Instance) {
            /* The linker folded LinkedList<SpecialObj>::AddHead into <Island>'s. */
            ((LinkedList<Island> *)&InstanceList)->AddHead((Island *)B->MySpecial);
        }
        if (!B->MyIsland) {
            I = new Island();
            I->AddBody(B);
            IslandList.AddHead(I);
        }
        NumBodies++;
        B->InScene = 1;
        return true;
    }
    return false;
}

// FUNCTION: BIONICLE 0x599930
void DynoScene::LoadTerrainFromGscene(NUGSCN *Gscene) {
    if (Gscene) {
        void *Block = Gscene->TerrainKd;
        if (Block) {
            TerrainGeom = new KdTerrain((KdTerrainDescriptor *)Block);
        }
    }
}

// FUNCTION: BIONICLE 0x5999a0
void DynoScene::RemoveAgents(Geom *G) {
    for (int i = 0; i < PairList.NumItems; i++) {
        if (G == PairList.Data[i].G0 || G == PairList.Data[i].G1) {
            Agent *A = PairList.Data[i].A;
            if (A) {
                Island *I = A->MyIsland;
                if (I) {
                    I->Subdivide = 1;
                    I->AgentList.Remove(A);
                    A->MyIsland = 0;
                }
                ContactJoint *J = A->Joints.Head;
                while (J) {
                    ContactJoint *Next = J->Next;
                    delete J;
                    J = Next;
                }
                A->Joints.Head = 0;
                delete A;
            }
            PairList.Erase(i);
            i--;
        }
    }
}

// FUNCTION: BIONICLE 0x599a90
RigidBody *DynoScene::CreateBox(float Mass, VuVec &Extents) {
    BoxGeom *G = new BoxGeom(Extents);
    if (G) {
        RigidMass *M = new RigidMass(Mass, Extents);
        if (M) {
            RigidBody *B = new (0) RigidBody(M, G);
            if (B) {
                return B;
            }
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x599bd0
RigidBody *DynoScene::CreateSphere(float Mass, float Radius) {
    SphereGeom *G = new SphereGeom(Radius);
    if (G) {
        RigidMass *M = new RigidMass(Mass, Radius);
        if (M) {
            RigidBody *B = new (0) RigidBody(M, G);
            if (B) {
                return B;
            }
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x599d10
RigidBody *DynoScene::CreateEllipseY(float Mass, float Radius, float YScale) {
    EllipseGeom *G = new EllipseGeom(Radius, YScale);
    if (G) {
        RigidMass *M = new RigidMass(Mass, Radius);
        if (M) {
            RigidBody *B = new (0) RigidBody(M, (Geom *)G);
            if (B) {
                return B;
            }
        }
    }
    return 0;
}

/* The pool `operator delete` copies the unwind code of `new` expressions calls. Same
 * class size (pool), same code, so the original linker folded some of them: 0x5989c0 is
 * Island's and Agent's, 0x5989e0 BroadPhase's and ContactJoint's, 0x598a60 SphereGeom's
 * and EllipseGeom's (0x598a00, Platform's, comes with the code that creates platforms). */

// TEMPLATE: BIONICLE 0x597320
// DynoMem<RigidMass>::operator delete

// TEMPLATE: BIONICLE 0x5989c0
// DynoMem<Island>::operator delete

// TEMPLATE: BIONICLE 0x5989e0
// DynoMem<BroadPhase>::operator delete

// TEMPLATE: BIONICLE 0x598a00
// DynoMem<Platform>::operator delete

// TEMPLATE: BIONICLE 0x598a20
// DynoMem<BoxGeom>::operator delete

// TEMPLATE: BIONICLE 0x598a40
// DynoMem<KdTerrain>::operator delete

// TEMPLATE: BIONICLE 0x598a60
// DynoMem<SphereGeom>::operator delete

// FUNCTION: BIONICLE 0x598890
void DynoScene::InitManifoldTable() {
    memset(ManifoldTable, 0, sizeof(ManifoldTable));
    ManifoldTable[4][4] = (void *)GetManifoldBoxBox;
    ManifoldTable[4][7] = (void *)GetManifoldBoxEllipse;
    ManifoldTable[4][6] = (void *)GetManifoldConvexConvex;
    ManifoldTable[4][5] = (void *)GetManifoldBoxSphere;
    ManifoldTable[5][5] = (void *)GetManifoldSphereSphere;
    ManifoldTable[5][7] = (void *)GetManifoldSphereEllipse;
    ManifoldTable[5][6] = (void *)GetManifoldSphereCapsule;
    ManifoldTable[0][4] = (void *)GetManifoldTerrainBox;
    ManifoldTable[0][5] = (void *)GetManifoldTerrainSphere;
    ManifoldTable[0][7] = (void *)GetManifoldTerrainEllipse;
    ManifoldTable[0][6] = (void *)GetManifoldTerrainConvex;
    ManifoldTable[6][7] = (void *)GetManifoldConvexConvex;
    ManifoldTable[7][6] = (void *)GetManifoldConvexConvex;
    ManifoldTable[7][7] = (void *)GetManifoldEllipseEllipse;
    ManifoldTable[6][6] = (void *)GetManifoldCapsuleCapsule;
    ManifoldTable[1][4] = (void *)GetManifoldBoxMesh;
    ManifoldTable[1][5] = (void *)GetManifoldSphereMesh;
    ManifoldTable[1][7] = (void *)GetManifoldEllipseMesh;
    ManifoldTable[3][5] = (void *)GetManifoldConvexConvex;
    ManifoldTable[3][7] = (void *)GetManifoldConvexConvex;
    ManifoldTable[3][6] = (void *)GetManifoldConvexConvex;
    ManifoldTable[3][3] = (void *)GetManifoldConvexConvex;
    ManifoldTable[0][3] = (void *)GetManifoldTerrainConvex;
    ManifoldTable[3][4] = (void *)GetManifoldConvexConvex;
}

static __inline bool PlatformCollides(RigidBody *B) {
    return NuSpecialGetCollision(&B->MySpecial->Handle) > 0;
}

// FUNCTION: BIONICLE 0x59a930
void DynoScene::UpdatePlatforms() {
    for (Platform *P = Platforms.Head; P; P = P->Next) {
        if (!PlatformCollides(P->Body)) {
            if (P->Body->InScene) {
                RemoveBody(P->Body);
                return;
            }
        } else if (!P->Body->InScene) {
            AddBody(P->Body);
        }
        P->Body->IntegrateKeyFramed(invdt);
    }
}

// FUNCTION: BIONICLE 0x59aed0
void DynoScene::LoadFromGscene(NUGSCN *Gscene) {
    LoadTerrainFromGscene(Gscene);
    LoadPlatforms(Gscene);
    LoadFromDynoBlock2(Gscene);
    LoadFromSpecialObjects(Gscene);
}

// FUNCTION: BIONICLE 0x59b0d0
bool DynoScene::AddShape(Geom *Shape) {
    if (Shape) {
        Shape->Proxy = new Collider(Shape);
        Shape->UpdateMinMax();
        VuVec Min, Max;
        Shape->GetMinMax(Min, Max);
        if (!BPhase->AddCollider(Shape->Proxy, Min, Max)) {
            delete Shape->Proxy;
            Shape->Proxy = 0;
            return false;
        }
        ProcessEncounters();
        if (Shape->Terrainable) {
            EnableTerrainCollision(Shape);
        }
        return true;
    }
    return false;
}

// FUNCTION: BIONICLE 0x59b1e0
void DynoScene::RemoveShape(Geom *Shape) {
    if (Shape) {
        if (Shape->Proxy) {
            BPhase->RemoveCollider(Shape->Proxy);
            ProcessEncounters();
            delete Shape->Proxy;
            Shape->Proxy = 0;
        }
        RemoveAgents(Shape);
    }
}

// FUNCTION: BIONICLE 0x59b230
void DynoScene::Evolve() {
    Locked = true;
    ProcessEncounters();
    UpdateIslands();
    for (Island *I = IslandList.Head; I; I = I->Next) {
        if (I->Active) {
            I->Evolve(this);
        }
    }
    ProcessEncounters();
    Locked = false;
}

// FUNCTION: BIONICLE 0x59aa70
void DynoScene::Reset() {
    RigidBody *List = 0;
    Island *I = IslandList.Head;
    while (I) {
        Island *NextIsland = I->Next;
        RigidBody *B = I->BodyList.Head;
        while (B) {
            RigidBody *NextBody = B->Next;
            RemoveBody(B);
            B->Next = List;
            B->Previous = 0;
            if (List) {
                List->Previous = B;
            }
            List = B;
            B = NextBody;
        }
        I = NextIsland;
    }
    RigidBody *B = List;
    while (B) {
        RigidBody *NextBody = B->Next;
        B->Reset();
        if (B->Next) {
            B->Next->Previous = B->Previous;
        }
        if (B->Previous) {
            B->Previous->Next = B->Next;
        }
        B->Next = 0;
        B->Previous = 0;
        AddBody(B);
        B = NextBody;
    }
    UpdatePlatforms();
}

// FUNCTION: BIONICLE 0x59ab20
void DynoScene::AddAgent(Agent *A) {
    Geom *GA = A->GeomA;
    Geom *GB = A->GeomB;
    if (GA != GB) {
        RigidBody *BodyA = GA->Body;
        if (BodyA && !BodyA->KeyFramed && !BodyA->MyRigidMass) {
            BodyA = 0;
        }
        RigidBody *BodyB = GB->Body;
        if (BodyB && !BodyB->KeyFramed && !BodyB->MyRigidMass) {
            BodyB = 0;
        }
        if (BodyA != BodyB) {
            Island *IslandA = BodyA ? BodyA->MyIsland : 0;
            Island *IslandB = BodyB ? BodyB->MyIsland : 0;
            if (!IslandA) {
                if (!IslandB) {
                    Island *I = new Island();
                    IslandList.AddHead(I);
                    I->AddAgent(A);
                    I->AddBody(BodyA);
                    I->AddBody(BodyB);
                } else {
                    IslandB->AddBody(BodyA);
                    IslandB->AddAgent(A);
                }
            } else if (IslandA == IslandB) {
                IslandA->AddAgent(A);
            } else if (!IslandB) {
                IslandA->AddBody(BodyB);
                IslandA->AddAgent(A);
            } else {
                IslandA->MergeIsland(IslandB, this);
                IslandA->AddAgent(A);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x5997f0
void DynoScene::AddJoint(Joint *J) {
    if (J) {
        RigidBody *BodyA = J->Body1;
        RigidBody *BodyB = J->Body2;
        Island *IslandA = BodyA ? BodyA->MyIsland : 0;
        Island *IslandB = BodyB ? BodyB->MyIsland : 0;
        if (!IslandA) {
            if (!IslandB) {
                Island *I = new Island();
                IslandList.AddHead(I);
                I->AddBody(BodyA);
                I->AddBody(BodyB);
                I->JointList.AddHead(J);
            } else {
                IslandB->AddBody(BodyA);
                IslandB->AddJoint(J);
            }
        } else if (IslandA != IslandB) {
            if (IslandB) {
                IslandA->MergeIsland(IslandB, this);
                IslandA->AddJoint(J);
            } else {
                IslandA->AddBody(BodyB);
                IslandA->AddJoint(J);
            }
        } else {
            IslandA->JointList.AddHead(J);
        }
    }
}

// FUNCTION: BIONICLE 0x59ac70
void DynoScene::UpdateIslands() {
    Island *Next = IslandList.Head;
    Island *I;
    while ((I = Next) != 0) {
        Next = I->Next;
        if (I->Subdivide) {
            RigidBody *Bodies = I->BodyList.Head;
            Joint *Joints = I->JointList.Head;
            Agent *Agents = I->AgentList.Head;
            IslandList.Remove(I);
            delete I;
            for (RigidBody *B = Bodies; B; B = B->Next) {
                B->MyIsland = 0;
            }
            while (Agents) {
                Agent *NextA = Agents->Next;
                Agents->MyIsland = 0;
                AddAgent(Agents);
                Agents = NextA;
            }
            while (Joints) {
                Joint *NextJ = Joints->Next;
                if (NextJ) {
                    NextJ->Previous = Joints->Previous;
                }
                if (Joints->Previous) {
                    Joints->Previous->Next = Joints->Next;
                }
                Joints->Next = 0;
                Joints->Previous = 0;
                AddJoint(Joints);
                Joints = NextJ;
            }
            while (Bodies) {
                RigidBody *NextB = Bodies->Next;
                if (!Bodies->MyIsland) {
                    Island *NI = new Island();
                    IslandList.AddHead(NI);
                    NI->BodyList.AddHead(Bodies);
                    Bodies->MyIsland = NI;
                    if (!Bodies->Sleeping) {
                        NI->Active = 1;
                    }
                }
                Bodies = NextB;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x59ae10
void DynoScene::EnableTerrainCollision(Geom *Shape) {
    if (TerrainGeom) {
        Pair P;
        if ((Geom *)TerrainGeom < Shape) {
            P.G0 = (Geom *)TerrainGeom;
            P.G1 = Shape;
        } else {
            P.G0 = Shape;
            P.G1 = (Geom *)TerrainGeom;
        }
        Agent *A = new Agent((Geom *)TerrainGeom, Shape);
        P.A = A;
        PairList.Insert(P);
        AddAgent(A);
        Shape->Terrainable = 1;
    }
}

// FUNCTION: BIONICLE 0x59af00
void DynoScene::ProcessEncounters() {
    for (int i = 0; i < BPhase->NumEncounters; i++) {
        Encounter &E = BPhase->EncounterList[i];
        if (E.Type == 0) {
            Geom *GeomB = E.C1->Shape;
            Geom *GeomA = E.C0->Shape;
            if ((GroupTable[(unsigned short)GeomA->Group] & (1 << GeomB->Group)) > 0) {
                Pair P;
                if (GeomA < GeomB) {
                    P.G0 = GeomA;
                    P.G1 = GeomB;
                } else {
                    P.G0 = GeomB;
                    P.G1 = GeomA;
                }
                P.A = 0;
                Pair *p = PairList.Insert(P);
                if (!p->A) {
                    p->A = new Agent(P.G0, P.G1);
                    AddAgent(p->A);
                }
            }
        } else {
            Pair P;
            Geom *GeomA = E.C0->Shape;
            Geom *GeomB = E.C1->Shape;
            if (GeomA < GeomB) {
                P.G0 = GeomA;
                P.G1 = GeomB;
            } else {
                P.G0 = GeomB;
                P.G1 = GeomA;
            }
            P.A = 0;
            PairList.Erase(P);
            Agent *A = P.A;
            if (A) {
                if (A->MyIsland) {
                    A->MyIsland->Subdivide = 1;
                    A->MyIsland->ReleaseAgent(A);
                }
                ContactJoint *J = A->Joints.Head;
                while (J) {
                    ContactJoint *NextJ = J->Next;
                    delete J;
                    J = NextJ;
                }
                A->Joints.Head = 0;
                delete A;
            }
        }
    }
    BPhase->NumEncounters = 0;
}

// FUNCTION: BIONICLE 0x59a9a0
void DynoScene::LoadPlatforms(NUGSCN *Gscene) {
    if (Gscene) {
        DynoSetData *Set = Gscene->DynoBlock2;
        if (Set && Set->Version >= 6) {
            for (int i = 0; i < Set->NumPlatforms; i++) {
                dynoPlatform &P = Set->Platforms[i];
                if (P.specialIndex >= 0) {
                    Platform *Plat = new Platform(P, Gscene, false);
                    Platforms.AddHead(Plat);
                }
            }
        }
    }
}

/* The VuMtx copy, inline as sixteen moves. */
static __forceinline void CopyMtx(VuMtx &d, NUMTX *s) {
    d.m[0][0] = s->_00;
    d.m[0][1] = s->_01;
    d.m[0][2] = s->_02;
    d.m[0][3] = s->_03;
    d.m[1][0] = s->_10;
    d.m[1][1] = s->_11;
    d.m[1][2] = s->_12;
    d.m[1][3] = s->_13;
    d.m[2][0] = s->_20;
    d.m[2][1] = s->_21;
    d.m[2][2] = s->_22;
    d.m[2][3] = s->_23;
    d.m[3][0] = s->_30;
    d.m[3][1] = s->_31;
    d.m[3][2] = s->_32;
    d.m[3][3] = s->_33;
}

// FUNCTION: BIONICLE 0x59a5f0
void DynoScene::LoadFromSpecialObjects(NUGSCN *Gscene) {
    NUHSPECIAL Specials[1000];
    int NumSpecials = NuSpecialFindMulti(Gscene, Specials, "Dyno_", 1000, 0);
    for (int i = 0; i < NumSpecials; i++) {
        if (NuSpecialGetVisibilityFn(&Specials[i])) {
            char *Name = NuSpecialGetName(&Specials[i]);
            VuMtx VMtx;
            CopyMtx(VMtx, NuSpecialGetDrawMtx(&Specials[i]));
            VuVec Min, Max;
            NuSpecialGetBounds(&Specials[i], (NUVEC *)&Min, (NUVEC *)&Max);
            VuVec Extents = Max - Min;
            VuVec Half = Extents * 0.5f;
            VuVec v = Half;
            v.x *= ((VuVec *)VMtx.m[0])->Magnitude();
            v.y *= ((VuVec *)VMtx.m[1])->Magnitude();
            v.z *= ((VuVec *)VMtx.m[2])->Magnitude();
            RigidBody *Body;
            if (!NuStrIStr(Name, "DYNO_SphereMesh_")) {
                if (NuStrIStr(Name, "DYNO_Box_") || NuStrIStr(Name, "DYNO_Hinge_") ||
                    NuStrIStr(Name, "DYNO_seesaw_1")) {
                    Body = CreateBox(5.0f, v);
                    if (!Body) {
                        continue;
                    }
                } else {
                    if (NuStrIStr(Name, "DYNO_Sphere_51")) {
                        NuSpecialSetVisibility(&Specials[i], 0);
                        Body = CreateEllipseY(5.0f, 1.0f, 1.5f);
                    } else if (NuStrIStr(Name, "DYNO_Sphere_")) {
                        Body = CreateSphere(5.0f, v.x);
                    } else {
                        continue;
                    }
                    if (!Body) {
                        continue;
                    }
                    NuSpecialSetDrawMtx(&Specials[i], NuSpecialGetMtx(&Specials[i]));
                }
                Body->SetSpecial(Specials[i], false);
                AddBody(Body);
            } else if (!NuStrIStr(Name, "DYNO_SphereMesh_2")) {
                NuSpecialSetVisibility(&Specials[i], 0);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x597650
Geom *DynoScene::OldSphereCast(DynoRay &Ray, RayResult &Result, RayFlags Flags, unsigned short GroupMask) {
    Result.Embedded = false;
    Result.EmbeddedDist = 0.0f;
    Result.Errored = false;
    Result.Tofi = Ray.Length;
    VuVec Rad(Ray.Radius, Ray.Radius, Ray.Radius);
    VuVec Vel = Ray.Normal * Ray.Length;
    Geom *Closest = 0;
    VuVec Min = Ray.Origin - Rad;
    VuVec Max = Ray.Origin + Rad;
    if (Ray.Normal.x > 0.0f) {
        Max.x += Vel.x;
    } else {
        Min.x += Vel.x;
    }
    if (Ray.Normal.y > 0.0f) {
        Max.y += Vel.y;
    } else {
        Min.y += Vel.y;
    }
    if (Ray.Normal.z > 0.0f) {
        Max.z += Vel.z;
    } else {
        Min.z += Vel.z;
    }
    for (Island *I = IslandList.Head; I; I = I->Next) {
        for (RigidBody *B = I->BodyList.Head; B; B = B->Next) {
            Geom *G = B->Geometry;
            if (G && G->Castable && (G->GroupMask & GroupMask)) {
                if (G->OverlapsAABB(Min, Max) && B->Geometry->SphereCast(Ray, Result, Flags) &&
                    Result.Tofi < Ray.Length) {
                    Ray.Length = Result.Tofi;
                    Closest = G;
                }
            }
        }
    }
    if (TERRAIN && TERRAIN->SphereCast(Ray, Result, Flags) && Result.Tofi < Ray.Length) {
        Ray.Length = Result.Tofi;
        Closest = TERRAIN;
    }
    Result.EmbeddedDist = 0.0f;
    if (Result.Tofi < 0.0f) {
        Result.Tofi = 0.0f;
        Result.Embedded = true;
        VuVec d = Ray.Origin - Result.EPoint;
        Result.HitNormal = d;
        float Mag = d.Magnitude();
        float Inv = 1.0f / Mag;
        Result.HitNormal.x *= Inv;
        Result.HitNormal.y *= Inv;
        Result.HitNormal.z *= Inv;
        float Depth = Ray.Radius - Mag;
        Result.HitNormal.x *= Depth;
        Result.HitNormal.y *= Depth;
        Result.HitNormal.z *= Depth;
        return Closest;
    }
    Result.Embedded = false;
    Result.Tofi = Ray.Length;
    VuVec *N = &Result.HitNormal;
    NuVecNorm((NUVEC *)N, (NUVEC *)N);
    N->w = 1.0f;
    return Closest;
}

// FUNCTION: BIONICLE 0x597990
Geom *DynoScene::OldBionicleCast(DynoRay &Ray, RayResult &Result, RayFlags Flags, unsigned short GroupMask) {
    Result.Errored = false;
    Result.Embedded = false;
    Result.EmbeddedDist = 0.0f;
    Result.MinDist = 3.4028235e+38f;
    Result.Tofi = Ray.Length;
    float Radius = Ray.Radius;
    VuVec Vel = Ray.Normal * Ray.Length;
    Geom *Closest = 0;
    VuVec Min, Max;
    Min.x = Ray.Origin.x - Radius;
    Min.y = Ray.Origin.y - Ray.YScale * Ray.Radius;
    Min.z = Ray.Origin.z - Radius;
    Max.x = Ray.Radius + Ray.Origin.x;
    Max.y = Ray.YScale * Ray.Radius + Ray.Origin.y;
    Max.z = Radius + Ray.Origin.z;
    if (Ray.Normal.x > 0.0f) {
        Max.x += Vel.x;
    } else {
        Min.x += Vel.x;
    }
    if (Ray.Normal.y > 0.0f) {
        Max.y += Vel.y;
    } else {
        Min.y += Vel.y;
    }
    if (Ray.Normal.z > 0.0f) {
        Max.z += Vel.z;
    } else {
        Min.z += Vel.z;
    }
    for (Island *I = IslandList.Head; I; I = I->Next) {
        for (RigidBody *B = I->BodyList.Head; B; B = B->Next) {
            Geom *G = B->Geometry;
            if (G && G->Castable && (G->GroupMask & GroupMask)) {
                if (G->OverlapsAABB(Min, Max) && B->Geometry->BionicleCast(Ray, Result, Flags) &&
                    Result.Tofi < Ray.Length) {
                    Ray.Length = Result.Tofi;
                    Closest = G;
                }
            }
        }
    }
    if (TERRAIN && TERRAIN->EllipseCast(Ray, Result, Flags) && Result.Tofi < Ray.Length) {
        Ray.Length = Result.Tofi;
        Closest = TERRAIN;
    }
    if ((Flags & 0x10) && Ray.Length < 0.0f && Result.MinDist < Ray.Radius * Ray.Radius) {
        Result.Embedded = true;
        Result.HitPoint = Result.EPoint;
        VuVec O;
        O.x = Ray.Origin.x;
        O.y = Ray.Origin.y / Ray.YScale;
        O.z = Ray.Origin.z;
        O.w = Ray.Origin.w;
        VuVec d = Result.HitPoint - O;
        Result.HitNormal = d;
        NuVecNorm((NUVEC *)&Result.HitNormal, (NUVEC *)&Result.HitNormal);
        Result.HitNormal.w = 1.0f;
        float R = Ray.Radius;
        float Y = Ray.YScale;
        Result.HitPoint.y = Ray.YScale * Result.HitPoint.y;
        VuVec e;
        e.x = Result.HitPoint.x - (R * Result.HitNormal.x + O.x);
        e.y = Result.HitPoint.y - (R * Result.HitNormal.y + O.y) * Y;
        e.z = Result.HitPoint.z - (R * Result.HitNormal.z + O.z);
        Result.HitNormal = e;
        float Mag = Result.HitNormal.Magnitude();
        Result.EmbeddedDist = Mag;
        if (Result.Tofi < 0.0f) {
            Result.Tofi = 0.0f;
        }
        if (0.0f < Mag) {
            float Inv = 1.0f / Mag;
            Result.HitNormal.x *= Inv;
            Result.HitNormal.y *= Inv;
            Result.HitNormal.z *= Inv;
            return Closest;
        }
        Result.Errored = true;
        Result.EmbeddedDist = 0.0f;
        return Closest;
    }
    Result.Embedded = false;
    Result.Tofi = Ray.Length;
    VuVec *N = &Result.HitNormal;
    NuVecNorm((NUVEC *)N, (NUVEC *)N);
    N->w = 1.0f;
    return Closest;
}

// FUNCTION: BIONICLE 0x5991e0
Geom *DynoScene::BionicleCast(DynoRay &Ray, RayResult &Result, RayFlags Flags, unsigned short GroupMask) {
    Collider *List[500];
    Geom *Closest;

    if (!useFancyCast) {
        return OldBionicleCast(Ray, Result, Flags, GroupMask);
    }
    Result.Errored = false;
    Result.Embedded = false;
    Result.EmbeddedDist = 0.0f;
    Result.MinDist = 3.4028235e+38f;
    Result.Tofi = Ray.Length;
    VuVec Extents(Ray.Radius, Ray.YScale * Ray.Radius, Ray.Radius);
    Closest = 0;
    int NumColliders = BPhase->AABBCastColliders2D(Ray, Extents, List, 500);
    int i = 0;
    if (NumColliders > 0) {
        do {
            Geom *G = List[i]->Shape;
            if (G && G->Castable && (G->GroupMask & GroupMask)) {
                if (G->BionicleCast(Ray, Result, Flags) && Result.Tofi < Ray.Length) {
                    Ray.Length = Result.Tofi;
                    Closest = G;
                }
            }
            i++;
        } while (i < NumColliders);
    }
    if (TERRAIN && TERRAIN->EllipseCast(Ray, Result, Flags) && Result.Tofi < Ray.Length) {
        Ray.Length = Result.Tofi;
        Closest = TERRAIN;
    }
    if ((Flags & 0x10) && Ray.Length < 0.0f && Result.MinDist < Ray.Radius * Ray.Radius) {
        Result.Embedded = true;
        Result.HitPoint = Result.EPoint;
        float OX = Ray.Origin.x;
        float OY = Ray.Origin.y;
        float OZ = Ray.Origin.z;
        float Y = Ray.YScale;
        VuVec *N = &Result.HitNormal;
        N->x = Result.HitPoint.x - OX;
        N->y = Result.HitPoint.y - OY / Y;
        N->z = Result.HitPoint.z - OZ;
        NuVecNorm((NUVEC *)N, (NUVEC *)N);
        N->w = 1.0f;
        float R = Ray.Radius;
        float Y2 = Ray.YScale;
        Result.HitPoint.y = Ray.YScale * Result.HitPoint.y;
        N->x = Result.HitPoint.x - (R * N->x + OX);
        N->y = Result.HitPoint.y - (R * N->y + OY / Y) * Y2;
        N->z = Result.HitPoint.z - (R * N->z + OZ);
        float Mag = N->Magnitude();
        Result.EmbeddedDist = Mag;
        if (Result.Tofi < 0.0f) {
            Result.Tofi = 0.0f;
        }
        if (Mag <= 0.0f) {
            Result.Errored = true;
            Result.EmbeddedDist = 0.0f;
            return Closest;
        }
        float Inv = 1.0f / Mag;
        N->x *= Inv;
        N->y *= Inv;
        N->z *= Inv;
        return Closest;
    }
    Result.Embedded = false;
    Result.Tofi = Ray.Length;
    VuVec *N = &Result.HitNormal;
    NuVecNorm((NUVEC *)N, (NUVEC *)N);
    N->w = 1.0f;
    return Closest;
}

// FUNCTION: BIONICLE 0x597fd0
void DynoScene::SolveConstraints() {
    int i;
    for (i = 0; i < NumConstraints; i++) {
        Constraint &C = Constraints[i];
        float Denom;
        float RelVel = 0.0f;
        if (!C.Body1) {
            Denom = 0.0f;
        } else {
            RelVel = C.J1a.x * C.Body1->AngularVelocity.x + C.Body1->AngularVelocity.y * C.J1a.y +
                     C.Body1->AngularVelocity.z * C.J1a.z + C.Body1->LinearVelocity.x * C.J1l.x +
                     C.Body1->LinearVelocity.y * C.J1l.y + C.Body1->LinearVelocity.z * C.J1l.z;
            if (!C.Body1->WorldInertia) {
                C.Body1 = 0;
                Denom = 0.0f;
            } else {
                float InvMass = C.Body1->InverseMass;
                C.B1l = C.J1l * InvMass;
                float *W = (float *)C.Body1->WorldInertia;
                C.B1a.z = W[6] * C.J1a.y + W[10] * C.J1a.z + W[2] * C.J1a.x;
                C.B1a.x = W[0] * C.J1a.x + W[4] * C.J1a.y + W[8] * C.J1a.z;
                C.B1a.y = W[5] * C.J1a.y + W[9] * C.J1a.z + W[1] * C.J1a.x;
                Denom = C.J1a.x * C.B1a.x + C.B1a.y * C.J1a.y + C.B1a.z * C.J1a.z +
                        C.B1l.x * C.J1l.x + C.B1l.y * C.J1l.y + C.B1l.z * C.J1l.z;
                float L = C.Lamda;
                C.Body1->NetForce.x = L * C.B1l.x + C.Body1->NetForce.x;
                C.Body1->NetForce.y = L * C.B1l.y + C.Body1->NetForce.y;
                C.Body1->NetForce.z = L * C.B1l.z + C.Body1->NetForce.z;
                L = C.Lamda;
                C.Body1->NetTorque.x = L * C.B1a.x + C.Body1->NetTorque.x;
                C.Body1->NetTorque.y = L * C.B1a.y + C.Body1->NetTorque.y;
                C.Body1->NetTorque.z = L * C.B1a.z + C.Body1->NetTorque.z;
            }
        }
        if (C.Body2) {
            RelVel = C.J2a.x * C.Body2->AngularVelocity.x + C.J2a.y * C.Body2->AngularVelocity.y +
                     C.J2a.z * C.Body2->AngularVelocity.z + C.J2l.x * C.Body2->LinearVelocity.x +
                     C.Body2->LinearVelocity.y * C.J2l.y + C.Body2->LinearVelocity.z * C.J2l.z +
                     RelVel;
            if (!C.Body2->WorldInertia) {
                C.Body2 = 0;
            } else {
                float InvMass = C.Body2->InverseMass;
                C.B2l = C.J2l * InvMass;
                float *W = (float *)C.Body2->WorldInertia;
                C.B2a.z = W[6] * C.J2a.y + W[10] * C.J2a.z + W[2] * C.J2a.x;
                C.B2a.x = W[0] * C.J2a.x + W[4] * C.J2a.y + W[8] * C.J2a.z;
                C.B2a.y = W[5] * C.J2a.y + W[9] * C.J2a.z + W[1] * C.J2a.x;
                Denom = C.J2a.x * C.B2a.x + C.J2a.y * C.B2a.y + C.J2a.z * C.B2a.z +
                        C.J2l.x * C.B2l.x + C.B2l.y * C.J2l.y + C.B2l.z * C.J2l.z + Denom;
                float L = C.Lamda;
                C.Body2->NetForce.x = L * C.B2l.x + C.Body2->NetForce.x;
                C.Body2->NetForce.y = L * C.B2l.y + C.Body2->NetForce.y;
                C.Body2->NetForce.z = L * C.B2l.z + C.Body2->NetForce.z;
                L = C.Lamda;
                C.Body2->NetTorque.x = L * C.B2a.x + C.Body2->NetTorque.x;
                C.Body2->NetTorque.y = L * C.B2a.y + C.Body2->NetTorque.y;
                C.Body2->NetTorque.z = L * C.B2a.z + C.Body2->NetTorque.z;
            }
        }
        float Inv = 1.0f;
        if (Denom != 0.0f) {
            Inv = 1.0f / Denom;
        }
        C.invd() = Inv;
        C.n = (C.c * invdt - RelVel) * invdt;
    }
    int iter;
    for (iter = 0; iter < NumIterations; iter++) {
        for (i = 0; i < NumConstraints; i++) {
            Constraint &C = Constraints[i];
            float RelVel = 0.0f;
            if (C.Body1) {
                RelVel = C.J1a.x * C.Body1->NetTorque.x + C.J1a.y * C.Body1->NetTorque.y +
                         C.J1a.z * C.Body1->NetTorque.z + C.J1l.x * C.Body1->NetForce.x +
                         C.Body1->NetForce.y * C.J1l.y + C.Body1->NetForce.z * C.J1l.z;
            }
            if (C.Body2) {
                RelVel = C.J2a.x * C.Body2->NetTorque.x + C.J2a.y * C.Body2->NetTorque.y +
                         C.J2a.z * C.Body2->NetTorque.z + C.Body2->NetForce.x * C.J2l.x +
                         C.J2l.y * C.Body2->NetForce.y + C.J2l.z * C.Body2->NetForce.z + RelVel;
            }
            if (C.Dependency) {
                float f = (float)fabs(C.Dependency->Lamda * C.friction());
                C.hi() = f;
                C.lo() = -f;
            }
            float NewLamda = (C.n - RelVel) * C.invd() + C.Lamda;
            float t = NewLamda;
            if (C.hi() < NewLamda) {
                t = C.hi();
            }
            if (C.lo() <= t) {
                if (C.hi() < NewLamda) {
                    NewLamda = C.hi();
                }
            } else {
                NewLamda = C.lo();
            }
            float dLamda = NewLamda - C.Lamda;
            C.Lamda = NewLamda;
            if (C.Body1) {
                C.Body1->NetForce.x = dLamda * C.B1l.x + C.Body1->NetForce.x;
                C.Body1->NetForce.y = dLamda * C.B1l.y + C.Body1->NetForce.y;
                C.Body1->NetForce.z = dLamda * C.B1l.z + C.Body1->NetForce.z;
                C.Body1->NetTorque.x = dLamda * C.B1a.x + C.Body1->NetTorque.x;
                C.Body1->NetTorque.y = dLamda * C.B1a.y + C.Body1->NetTorque.y;
                C.Body1->NetTorque.z = dLamda * C.B1a.z + C.Body1->NetTorque.z;
            }
            if (C.Body2) {
                C.Body2->NetForce.x = dLamda * C.B2l.x + C.Body2->NetForce.x;
                C.Body2->NetForce.y = dLamda * C.B2l.y + C.Body2->NetForce.y;
                C.Body2->NetForce.z = dLamda * C.B2l.z + C.Body2->NetForce.z;
                C.Body2->NetTorque.x = dLamda * C.B2a.x + C.Body2->NetTorque.x;
                C.Body2->NetTorque.y = dLamda * C.B2a.y + C.Body2->NetTorque.y;
                C.Body2->NetTorque.z = dLamda * C.B2a.z + C.Body2->NetTorque.z;
            }
        }
    }
}

/* Builds the shape of body RigidIndex from the level's physics data: every geom and mesh
 * that names the body's special, as a compound if there are several. */
// FUNCTION: BIONICLE 0x599e50
Geom *CreateShape(int RigidIndex, DynoSetData *Set) {
    Geom *CompoundBuffer[20];
    int TransformIndex[20];
    int SpecialIndex = Set->Bodies[RigidIndex].specialIndex;
    int NumShapes = 0;
    int i;
    for (i = 0; i < Set->NumGeoms; i++) {
        dynoGeom &G = Set->Geoms[i];
        if (G.specialIndex == SpecialIndex) {
            VuVec Extents;
            Extents.Set(G.Extents[0], G.Extents[1], G.Extents[2]);
            TransformIndex[NumShapes] = G.TransformIndex;
            Geom *Shape;
            switch (G.Type) {
            case 1:
                Shape = new SphereGeom(Extents.x);
                break;
            case 2: {
                float Radius = Extents.z;
                if (Extents.z < Extents.x) {
                    Radius = Extents.x;
                }
                Shape = (Geom *)new CapsuleGeom(Radius, (Extents.y - Radius) + (Extents.y - Radius));
                break;
            }
            case 3:
                Shape = new BoxGeom(Extents);
                break;
            default:
                continue;
            }
            CompoundBuffer[NumShapes] = Shape;
            NumShapes++;
        }
    }
    for (i = 0; i < Set->NumMeshes; i++) {
        dynoConvexMesh &M = Set->MeshGeoms[i];
        if (M.specialIndex == SpecialIndex) {
            TransformIndex[NumShapes] = M.TransformIndex;
            CompoundBuffer[NumShapes] = (Geom *)new ConvexMesh(M);
            NumShapes++;
        }
    }
    if (NumShapes == 1) {
        return CompoundBuffer[0];
    }
    CompoundGeom *Compound = new CompoundGeom(NumShapes);
    for (i = 0; i < NumShapes; i++) {
        if (TransformIndex[i] == -1) {
            Compound->AddChild(CompoundBuffer[i]);
        } else {
            Compound->AddChild(CompoundBuffer[i], Set->Transforms[TransformIndex[i]]);
        }
    }
    return (Geom *)Compound;
}

// FUNCTION: BIONICLE 0x59a1f0
void DynoScene::LoadFromDynoBlock2(NUGSCN *Gscene) {
    RigidBody *Rigids[1000];
    if (Gscene) {
        DynoSetData *Set = Gscene->DynoBlock2;
        if (Set && Set->Version >= 9) {
            int i;
            for (i = 0; i < Set->NumBodies; i++) {
                RigidBody *Body = new RigidBody();
                Rigids[i] = Body;
                Geom *Shape = CreateShape(i, Set);
                if (Shape) {
                    Body->SetShape(Shape);
                }
                float BodyMass = Set->Bodies[i].mass;
                VuMtx InertiaTensor;
                Shape->GetInertiaTensor(BodyMass, InertiaTensor);
                VuVec LocalCom;
                Shape->GetCentreOfMass(LocalCom);
                VuVec v;
                v.x = -LocalCom.x;
                v.y = -LocalCom.y;
                v.z = -LocalCom.z;
                InertiaParallelAxis(InertiaTensor, BodyMass, v);
                RigidMass *RMass = new RigidMass(BodyMass, InertiaTensor);
                if (RMass) {
                    RMass->SetCentreOfMass(LocalCom);
                    Body->SetRigidMass(RMass);
                }
                if (Set->Bodies[i].specialIndex != -1) {
                    NUHSPECIAL SpecialObj;
                    NuGScnGetSpecial(&SpecialObj, Gscene, Set->Bodies[i].specialIndex);
                    Body->SetSpecial(SpecialObj, false);
                    NuSpecialGetName(&Body->MySpecial->Handle);
                }
                if (Body) {
                    AddBody(Body);
                }
            }
            for (i = 0; i < Set->NumConstraints; i++) {
                dynoConstraint &C = Set->Constraints[i];
                VuVec JointPoint;
                JointPoint.Set(C.pos[0], C.pos[1], -C.pos[2]);
                VuVec JointAxis;
                JointAxis.Set(C.axis[0], C.axis[1], -C.axis[2]);
                RigidBody *BodyA = C.rigidBodyIdx[0] < 0 ? 0 : Rigids[C.rigidBodyIdx[0]];
                RigidBody *BodyB = C.rigidBodyIdx[1] < 0 ? 0 : Rigids[C.rigidBodyIdx[1]];
                Joint *MyJoint = 0;
                if (C.type == 1) {
                    if (BodyA && BodyB) {
                        MyJoint = (Joint *)new BallJoint(BodyA, BodyB, JointPoint);
                    }
                } else if (C.type == 2) {
                    if (BodyA) {
                        MyJoint = (Joint *)new BallJoint(BodyA, 0, JointPoint);
                    }
                } else if (C.type == 3) {
                    if (BodyA && BodyB) {
                        MyJoint = (Joint *)new HingeJoint(BodyA, BodyB, JointPoint, JointAxis);
                    }
                }
                AddJoint(MyJoint);
            }
        }
    }
}
