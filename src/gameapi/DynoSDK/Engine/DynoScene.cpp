extern "C" {
#include "nucamera.h"
#include "nuvec.h"
#include "nuspecial.h"
}
#include <string.h>
/* CreateBox and CreateSphere call the geoms' constructors out of line. */
#define DYNO_CTOR_ATTR __declspec(noinline)
#include "Engine/DynoScene.h"
#include "Contact/Manifold.h"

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
            TerrainGeom = new KdTerrain(Block);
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
            return new RigidBody(M, G);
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
            return new RigidBody(M, G);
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
            return new RigidBody(M, (Geom *)G);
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
