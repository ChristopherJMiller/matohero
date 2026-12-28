#ifndef DYNO_ENDPOINTLIST_H
#define DYNO_ENDPOINTLIST_H

#include "Engine/Collider.h"
#include "Toolkit/NuSet.h"

/* gameapi/DynoSDK/Engine/EndPointList.cpp: one axis of the broad phase's sweep and prune.
 * PS2 names and layout. */
typedef NuSet<Collider *> ColliderList;

struct EndPoint {
    float Pos;
    Collider *Owner;
    short Type; /* 0: the minimum of the owner's interval, 1: its maximum */
    short StabCounter;

    /* Tells the owner where this point now sits in the axis's list. */
    void SetIndex(int Axis, short Index) {
        Owner->PointIndex[Axis][Type] = Index;
    }
    bool operator<=(const EndPoint &o) const {
        return Pos < o.Pos || (Pos == o.Pos && Type <= o.Type);
    }
    bool operator<(const EndPoint &o) const {
        return Pos < o.Pos || (Pos == o.Pos && Type < o.Type);
    }
};
DYNO_SIZE32(EndPoint, 0xc);

struct EndPointList {
    short Axis;
    short NumPoints;
    short MaxPoints;
    EndPoint *Points;

    EndPointList();
    void Alloc(short axis, short numPoints);
    void RemovePoints(int MinIndex, int MaxIndex);
    void MovePoint(int Index, float NewPos, short PointType);
    void AddInterval(EndPoint &Min, EndPoint &Max, ColliderList &List);
    void RemoveInterval(int MinIndex, int MaxIndex, ColliderList &List);
    void Encounter(EndPoint &A, EndPoint &B);
    int UpperBound(EndPoint &Point);
    int Stab(EndPoint &Point, ColliderList &List);
    void Range(EndPoint &Min, EndPoint &Max, int &MinIndex, int &MaxIndex, ColliderList &List);
    float DistanceToInterval(int &Index, float Origin, float Extent, float Dir);
};

#endif
