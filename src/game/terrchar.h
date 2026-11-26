#ifndef TERRCHAR_H
#define TERRCHAR_H

extern "C" {
#include "nutypes.h"
}
#include "DynoSDK/VuVec.h"

/* game/terrchar.cpp (PS2: Bionicle.ps2/terrchar.cpp): the terrain character, a creature's
 * body for walking on the level's terrain (a Dyno ellipsoid plus a stack of terrain
 * casts). Names are the PS2's; the PC layout is the same (offsets from types.h), with only
 * the fields terrchar.cpp touches spelled out. */

struct RigidBody;
/* FPSPlayer: partial, in gamesys.h. */
#include "gamesys.h"
struct Creature;
struct COLLSPLINE;

struct TerrainCharacter {
    /* 0x000 */ int Active;
    char pad_004[0xc];
    /* 0x010 */ VuVec Upwards;
    /* 0x020 */ float UpSeekSpeed;
    /* 0x024 */ RigidBody *Body;
    char pad_028[0x70 - 0x28];
    /* 0x070 */ float MaxStepUp;
    /* 0x074 */ float ExtraStepDown;
    /* 0x078 */ int SomeContact;
    /* 0x07c */ int OkToUnembedBigStyle;
    /* 0x080 */ int OnGround;
    /* 0x084 */ int WasOnGround;
    /* 0x088 */ int ShouldBeOnGround;
    /* 0x08c */ int EdgeCollision;
    /* 0x090 */ float EdgeCollisionTime;
    /* 0x094 */ int TerrainType;
    /* 0x098 */ float Height;
    /* 0x09c */ float SimulateStepHeight;
    /* 0x0a0 */ unsigned int RequiresHeight : 1;
    unsigned int CanWalkOnWalls : 1;
    unsigned int ClimbWallMode : 1;
    unsigned int WalkWaterMode : 1;
    unsigned int WalkFireMode : 1;
    unsigned int CreatureCollision : 1;
    unsigned int GoldCollision : 1;
    /* 0x0a4 */ int HitFlags;
    /* 0x0a8 */ int TerrainMode;
    /* 0x0ac */ float Mass;
    /* 0x0b0 */ float Radius2D;
    /* 0x0b4 */ float Radius;
    /* 0x0b8 */ float ScaleY;
    char pad_0bc[0x4];
    /* 0x0c0 */ VuMtx Mtx;
    /* 0x100 */ VuVec OldPos;
    /* 0x110 */ VuVec TargetMove;
    /* 0x120 */ VuVec InputVelocity;
    /* 0x130 */ VuVec Velocity;
    /* 0x140 */ VuVec RadiusVec;
    /* 0x150 */ VuVec RadiusOffset;
    /* 0x160 */ VuVec FloorOffset;
    /* 0x170 */ VuVec FloorNormal;
    /* 0x180 */ VuVec HitNormal;
    /* 0x190 */ VuVec MinRange;
    /* 0x1a0 */ VuVec MaxRange;
    /* 0x1b0 */ VuVec WallNorm[4];
    /* 0x1f0 */ float WallNormTimer[4];
    /* 0x200 */ int WallNormActive;
    /* 0x204 */ float JumpClearanceTimer;
    /* 0x208 */ FPSPlayer *ParentPlayer;
    /* 0x20c */ Creature *ParentCreature;

    TerrainCharacter();
    void Render();
    void SetRadius(float _Radius, float _ScaleY, float _Radius2D);
    void Initialise(Creature *Parent, float _Mass, float _Radius, float _ScaleY, int _TerrMode);
    void Activate();
    void Deactivate();
    void SetPos(VuVec &pos);
    void SetPos(VuVec &pos, int rot);
    void SetMtx(VuMtx &mtx, int SmallMove);
    void Reset(int FullReset);
    void UpdateWallNorms();
    int SimpleTerrCast(VuVec *Pos, VuVec *FinalMove, VuVec *MoveDir, float MoveMag, int SlideFlags);
    int DebugSimpleTerrCast(VuVec *Pos, VuVec *FinalMove, VuVec *MoveDir, float MoveMag, int SlideFlags);
    void Destroy();
    void ProcessBegin();
    void Move(VuVec *EdgeNormals, float *EdgeHitTimers);
    void ProcessEnd();
};

void ClearTerrColliders();
void AddTerrSegmentsFromSpline(COLLSPLINE *Spline, VuVec *Min, VuVec *Max);
int CollideTerrSegmentCache(VuVec *Pos, VuVec *Move, VuVec *EdgeNormals, float *EdgeHitTimers, FPSPlayer *Player);

#endif
