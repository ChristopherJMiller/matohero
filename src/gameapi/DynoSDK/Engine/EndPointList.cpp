#include <string.h>
#include "Engine/DynoScene.h"

/* One axis of the broad phase's sweep and prune (PS2: gameapi/DynoSDK/Engine/
 * EndPointList.cpp): the colliders' interval ends in order, each with a count of the
 * intervals stabbed at it. The members the PS2 inlines (UpperBound, Stab, Range,
 * DistanceToInterval, and the collider set's Insert) are out of line in the PC build. */

// FUNCTION: BIONICLE 0x5af830
EndPointList::EndPointList() {
    MaxPoints = 0;
    Points = 0;
}

// FUNCTION: BIONICLE 0x5af8d0
void EndPointList::Alloc(short axis, short numPoints) {
    Axis = axis;
    MaxPoints = numPoints;
    NumPoints = 0;
    Points = (EndPoint *)Memory::AllocLarge(numPoints * sizeof(EndPoint)
                                                DYNO_SIZE32_OF(numPoints * DynoSize32<EndPoint>::value));
}

// FUNCTION: BIONICLE 0x5af840
void EndPointList::RemovePoints(int MinIndex, int MaxIndex) {
    memmove(&Points[MinIndex], &Points[MinIndex + 1], (MaxIndex - MinIndex - 1) * sizeof(EndPoint));
    memmove(&Points[MaxIndex - 1], &Points[MaxIndex + 1], (NumPoints - MaxIndex - 1) * sizeof(EndPoint));
    NumPoints -= 2;
    for (short i = 0; i < NumPoints; i++) {
        Points[i].SetIndex(Axis, i);
    }
}

// FUNCTION: BIONICLE 0x5a26e0
int EndPointList::UpperBound(EndPoint &Point) {
    int Left = 0;
    int Right = NumPoints;
    while (Left < Right) {
        int Mid = (Left + Right) / 2;
        if (Points[Mid] <= Point) {
            Left = Mid + 1;
        } else {
            Right = Mid;
        }
    }
    return Right;
}

// FUNCTION: BIONICLE 0x5a27c0
template <> Collider **NuSet<Collider *>::Insert(Collider *&Item) {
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
        memmove(&Data[Left + 1], &Data[Left], (NumItems - Left) * sizeof(Collider *));
    }
    Data[Left] = Item;
    NumItems++;
    return &Data[Left];
}

// FUNCTION: BIONICLE 0x5a2870
int EndPointList::Stab(EndPoint &Point, ColliderList &List) {
    int Index = UpperBound(Point);
    if (Index != 0 && Index != NumPoints) {
        int Count = Points[Index].StabCounter;
        int i = Index - 1;
        while (Count > 0) {
            EndPoint &P = Points[i];
            i--;
            if (P.Type == 0) {
                Collider *C = P.Owner;
                if (Point < Points[C->PointIndex[Axis][1]]) {
                    C->Counter++;
                    List.Insert(C);
                    Count--;
                }
            }
        }
    }
    return Index;
}

// FUNCTION: BIONICLE 0x5a2930
void EndPointList::Range(EndPoint &Min, EndPoint &Max, int &MinIndex, int &MaxIndex, ColliderList &List) {
    MinIndex = Stab(Min, List);
    MaxIndex = UpperBound(Max);
    for (int i = MinIndex; i < MaxIndex; i++) {
        EndPoint &P = Points[i];
        if (P.Type == 0) {
            Collider *C = P.Owner;
            List.Insert(C);
            C->Counter++;
        }
    }
}

// FUNCTION: BIONICLE 0x5a2740
float EndPointList::DistanceToInterval(int &Index, float Origin, float Extent, float Dir) {
    if (Dir != 0.0f) {
        if (Dir < 0.0f) {
            if (Index > 0) {
                return (Points[--Index].Pos - (Origin - Extent)) / Dir;
            }
        } else if (Index < NumPoints) {
            EndPoint &P = Points[Index];
            Index++;
            return (P.Pos - (Origin + Extent)) / Dir;
        }
    }
    return 3.4028235e+38f;
}

// FUNCTION: BIONICLE 0x5af910
void EndPointList::AddInterval(EndPoint &Min, EndPoint &Max, ColliderList &List) {
    int MinIndex;
    int MaxIndex;
    Range(Min, Max, MinIndex, MaxIndex, List);
    int MinStab = MinIndex < NumPoints ? Points[MinIndex].StabCounter : 0;
    int MaxStab = MaxIndex < NumPoints ? Points[MaxIndex].StabCounter : 0;
    memmove(&Points[MaxIndex + 1], &Points[MaxIndex], (NumPoints - MaxIndex) * sizeof(EndPoint));
    Points[MaxIndex] = Max;
    NumPoints++;
    memmove(&Points[MinIndex + 1], &Points[MinIndex], (NumPoints - MinIndex) * sizeof(EndPoint));
    Points[MinIndex] = Min;
    NumPoints++;
    Points[MinIndex].StabCounter = MinStab;
    MaxIndex++;
    Points[MaxIndex].StabCounter = MaxStab;
    Points[MinIndex].SetIndex(Axis, MinIndex);
    for (int i = MinIndex + 1; i <= MaxIndex; i++) {
        Points[i].StabCounter++;
        Points[i].SetIndex(Axis, i);
    }
    for (int j = MaxIndex + 1; j < NumPoints; j++) {
        Points[j].SetIndex(Axis, j);
    }
}

// FUNCTION: BIONICLE 0x5afab0
void EndPointList::RemoveInterval(int MinIndex, int MaxIndex, ColliderList &List) {
    EndPoint Min = Points[MinIndex];
    EndPoint Max = Points[MaxIndex];
    RemovePoints(MinIndex, MaxIndex);
    MaxIndex--;
    int Last = MaxIndex;
    for (int i = MinIndex; i != Last; i++) {
        Points[i].StabCounter--;
        Points[i].SetIndex(Axis, i);
    }
    for (int j = Last; j < NumPoints; j++) {
        Points[j].SetIndex(Axis, j);
    }
    Range(Min, Max, MinIndex, MaxIndex, List);
}

// FUNCTION: BIONICLE 0x5afba0
void EndPointList::Encounter(EndPoint &A, EndPoint &B) {
    if (A.Type != B.Type) {
        Collider *C0 = A.Owner;
        Collider *C1 = B.Owner;
        BroadPhase *Scene = C0->Scene;
        if (A.Type == 1) {
            if ((Axis == 0 || Scene->Overlap(0, C0, C1)) && (Axis == 1 || Scene->Overlap(1, C0, C1)) &&
                (Axis == 2 || Scene->Overlap(2, C0, C1))) {
                ::Encounter *E = &Scene->EncounterList[Scene->NumEncounters++];
                E->C0 = C0;
                E->C1 = C1;
                E->Type = 0;
            }
            A.StabCounter++;
            B.StabCounter++;
        } else {
            if ((Axis == 0 || Scene->Overlap(0, C0, C1)) && (Axis == 1 || Scene->Overlap(1, C0, C1)) &&
                (Axis == 2 || Scene->Overlap(2, C0, C1))) {
                ::Encounter *E = &Scene->EncounterList[Scene->NumEncounters++];
                E->C0 = C0;
                E->C1 = C1;
                E->Type = 1;
            }
            A.StabCounter--;
            B.StabCounter--;
        }
        return;
    }
    if (A.Type == 1) {
        A.StabCounter--;
        B.StabCounter++;
    } else {
        A.StabCounter++;
        B.StabCounter--;
    }
}

// FUNCTION: BIONICLE 0x5afd10
void EndPointList::MovePoint(int Index, float NewPos, short PointType) {
    EndPoint Point = Points[Index];
    float Delta = NewPos - Point.Pos;
    if (Delta == 0.0f) {
        return;
    }
    Point.Pos = NewPos;
    Point.Type = PointType;
    if (Delta < 0.0f) {
        while (Index != 0 && Point < Points[Index - 1]) {
            Points[Index] = Points[Index - 1];
            Points[Index].SetIndex(Axis, Index);
            Encounter(Points[Index], Point);
            Index--;
        }
    } else {
        short N = NumPoints;
        while (Index < N - 1 && Points[Index + 1] < Point) {
            Points[Index] = Points[Index + 1];
            Points[Index].SetIndex(Axis, Index);
            Encounter(Point, Points[Index]);
            Index++;
        }
    }
    Points[Index] = Point;
    Points[Index].SetIndex(Axis, Index);
}

/* Whether the two colliders' boxes overlap along one axis (BroadPhase's, inline on the PS2). */
// FUNCTION: BIONICLE 0x5af7c0
bool BroadPhase::Overlap(int Axis, Collider *A, Collider *B) {
    if (PointList[Axis].Points[B->PointIndex[Axis][1]].Pos < PointList[Axis].Points[A->PointIndex[Axis][0]].Pos) {
        return false;
    }
    if (PointList[Axis].Points[B->PointIndex[Axis][0]].Pos > PointList[Axis].Points[A->PointIndex[Axis][1]].Pos) {
        return false;
    }
    return true;
}
