#include "Engine/DynoScene.h"

/* Sweep and prune over the colliders' boxes (PS2: gameapi/DynoSDK/Engine/BroadPhase.cpp). */

// FUNCTION: BIONICLE 0x5a29b0
BroadPhase::BroadPhase(int _MaxColliders, int _MaxEncounters) {
    NumColliders = 0;
    MaxColliders = _MaxColliders;
    PointList[0].Alloc(0, (short)MaxColliders << 1);
    PointList[1].Alloc(1, (short)MaxColliders << 1);
    PointList[2].Alloc(2, (short)MaxColliders << 1);
    NumEncounters = 0;
    MaxEncounters = 400;
    EncounterList =
        (Encounter *)Memory::AllocLarge(400 * sizeof(Encounter) DYNO_SIZE32_OF(400 * DynoSize32<Encounter>::value));
}

// FUNCTION: BIONICLE 0x5a2a40
void BroadPhase::RenderColliders() {
    for (int i = 0; i < PointList[0].NumPoints; i++) {
        if (PointList[0].Points[(short)i].Type == 0) {
            PointList[0].Points[(short)i].Owner->Render();
        }
    }
}

// FUNCTION: BIONICLE 0x5a2a80
bool BroadPhase::AddCollider(Collider *C, VuVec &Min, VuVec &Max) {
    if (!C) {
        return false;
    }
    if (NumColliders >= MaxColliders) {
        return false;
    }
    if (C->Scene) {
        return false;
    }
    {
        NumEncounters = 0;
        C->Scene = this;
        EndPoint Min0;
        EndPoint Min1;
        EndPoint Min2;
        EndPoint Max0;
        EndPoint Max1;
        EndPoint Max2;
        Min0.Pos = Min.x;
        Min1.Pos = Min.y;
        Min2.Pos = Min.z;
        Max0.Pos = Max.x;
        Max1.Pos = Max.y;
        Max2.Pos = Max.z;
        Min0.Owner = C;
        Min0.Type = 0;
        Min0.StabCounter = 0;
        Min1.Owner = C;
        Min1.Type = 0;
        Min1.StabCounter = 0;
        Min2.Owner = C;
        Min2.Type = 0;
        Min2.StabCounter = 0;
        Max0.Owner = C;
        Max0.Type = 1;
        Max0.StabCounter = 0;
        Max1.Owner = C;
        Max1.Type = 1;
        Max1.StabCounter = 0;
        Max2.Owner = C;
        Max2.Type = 1;
        Max2.StabCounter = 0;
        ColliderList List(NUSET_NOINIT);
        List.NumItems = 0;
        List.MaxItems = 0x200;
        List.Data = (Collider **)((Memory_MemPool->addr + 0xf) & ~0xf);
        PointList[0].AddInterval(Min0, Max0, List);
        PointList[1].AddInterval(Min1, Max1, List);
        PointList[2].AddInterval(Min2, Max2, List);
        for (int i = 0; i < List.NumItems; i++) {
            Collider *C1 = List.Data[i];
            if (C1->Counter == 3) {
                Encounter *E = &EncounterList[NumEncounters++];
                E->C0 = C1;
                E->C1 = C;
                E->Type = 0;
            }
            List.Data[i]->Counter = 0;
        }
        NumColliders++;
        return true;
    }
}

// FUNCTION: BIONICLE 0x5a2c10
void BroadPhase::RemoveCollider(Collider *C) {
    if (C && C->Scene) {
        C->Scene = 0;
        NumEncounters = 0;
        NumColliders--;
        ColliderList List(NUSET_NOINIT);
        List.NumItems = 0;
        List.MaxItems = 0x200;
        List.Data = (Collider **)((Memory_MemPool->addr + 0xf) & ~0xf);
        PointList[0].RemoveInterval(C->PointIndex[0][0], C->PointIndex[0][1], List);
        PointList[1].RemoveInterval(C->PointIndex[1][0], C->PointIndex[1][1], List);
        PointList[2].RemoveInterval(C->PointIndex[2][0], C->PointIndex[2][1], List);
        for (int i = 0; i < List.NumItems; i++) {
            Collider *C1 = List.Data[i];
            if (C1->Counter == 3) {
                Encounter *E = &EncounterList[NumEncounters++];
                E->C0 = C1;
                E->C1 = C;
                E->Type = 1;
            }
            List.Data[i]->Counter = 0;
        }
        C->PointIndex[0][0] = -1;
    }
}

// FUNCTION: BIONICLE 0x5a2d10
int BroadPhase::AABBCastColliders2D(DynoRay &R, VuVec &Extents, Collider **CList, int MaxColliders) {
    int NumTouched;
    int NumColliders;
    Collider *TouchList[512];
    ColliderList List(NUSET_NOINIT);
    float Time[3];
    float *Ext;
    Ext = &Extents.x;

    List.Data = (Collider **)((Memory_MemPool->addr + 0xf) & ~0xf);
    VuVec DeltaVec = R.Normal * R.Length;
    NumColliders = 0;
    List.NumItems = 0;
    List.MaxItems = 0x200;
    NumTouched = 0;
    int Index[3];
    if (Extents.z * Extents.z + Extents.y * Extents.y + Extents.x * Extents.x == 0.0f) {
        EndPoint PointZ;
        EndPoint PointX;
        PointX.Pos = R.Origin.x;
        PointX.Owner = 0;
        PointX.Type = 0;
        PointX.StabCounter = 0;
        PointZ.Pos = R.Origin.z;
        PointZ.Owner = 0;
        PointZ.Type = 0;
        PointZ.StabCounter = 0;
        Index[0] = PointList[0].Stab(PointX, List);
        Index[2] = PointList[2].Stab(PointZ, List);
    } else {
        int MaxIndex[3];
        EndPoint MaxPointZ;
        EndPoint MaxPointX;
        int MinIndex[3];
        EndPoint MinPointZ;
        MaxPointX.Type = 1;
        MaxPointZ.Type = 1;
        EndPoint MinPointX;
        MinPointX.Pos = R.Origin.x - Extents.x;
        MinPointZ.Pos = R.Origin.z - Extents.z;
        MaxPointX.Pos = R.Origin.x + Extents.x;
        MinPointX.Owner = 0;
        MaxPointZ.Pos = R.Origin.z + Extents.z;
        MinPointX.Type = 0;
        MinPointX.StabCounter = 0;
        MaxPointX.Owner = 0;
        MaxPointX.StabCounter = 0;
        MinPointZ.Owner = 0;
        MinPointZ.Type = 0;
        MinPointZ.StabCounter = 0;
        MaxPointZ.Owner = 0;
        MaxPointZ.StabCounter = 0;
        PointList[0].Range(MinPointX, MaxPointX, MinIndex[0], MaxIndex[0], List);
        PointList[2].Range(MinPointZ, MaxPointZ, MinIndex[2], MaxIndex[2], List);
        Index[0] = DeltaVec.x > 0.0f ? MaxIndex[0] : MinIndex[0];
        Index[2] = MinIndex[2];
        if (DeltaVec.z > 0.0f) {
            Index[2] = MaxIndex[2];
        }
    }
    for (int j = 0; j < List.NumItems; j++) {
        Collider *C = List.Data[j];
        if (C->Counter == 2) {
            CList[NumColliders++] = C;
        }
    }
    Time[0] = PointList[0].DistanceToInterval(Index[0], R.Origin.x, Extents.x, DeltaVec.x);
    Time[2] = PointList[2].DistanceToInterval(Index[2], R.Origin.z, Extents.z, DeltaVec.z);
    int Axis;
    if (Time[2] < Time[0]) {
        Axis = 2;
    } else {
        Axis = 0;
    }
    float *TP = &Time[Axis];
    if (*TP < 1.0f) {
        do {
            int *IP = &Index[Axis];
            int PointIndex = *IP;
            int Negative;
            if (DeltaVec[Axis] < 0.0f) {
                Negative = 1;
            } else {
                Negative = 0;
                PointIndex--;
            }
            EndPoint &P = PointList[Axis].Points[PointIndex];
            Collider *C;
            C = P.Owner;
            if (P.Type == Negative) {
                C->Counter++;
                if (C->Counter == 2) {
                    C->Counter = 0;
                    CList[NumColliders++] = C;
                } else {
                    TouchList[NumTouched++] = C;
                }
            } else {
                C->Counter = 0;
            }
            *TP = PointList[Axis].DistanceToInterval(*IP, R.Origin[Axis], Ext[Axis], DeltaVec[Axis]);
            if (Time[2] < Time[0]) {
                Axis = 2;
            } else {
                Axis = 0;
            }
            TP = &Time[Axis];
        } while (*TP < 1.0f);
    }
    int NumItems = List.NumItems;
    for (int k = 0; k < NumItems; k++) {
        List.Data[k]->Counter = 0;
    }
    for (int m = 0; m < NumTouched; m++) {
        TouchList[m]->Counter = 0;
    }
    return NumColliders;
}
