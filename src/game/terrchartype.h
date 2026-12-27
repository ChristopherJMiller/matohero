#ifndef TERRCHARTYPE_H
#define TERRCHARTYPE_H

/* The TerrainCharacter struct alone (game/terrchar.h has the rest). terrchar.h includes it where the
 * struct was, after the declarations it needs; in the port builds creature.h includes it as well,
 * since their Creature holds the type itself rather than a char array of cl's size (docs/64bit.md 3.2),
 * and creature.h can't include terrchar.h, which includes creature.h through gamesys.h. */

#ifdef __clang__
extern "C" {
#include "nutypes.h"
}
#include "DynoSDK/VuVec.h"
struct RigidBody;
struct FPSPlayer;
struct Creature;
#endif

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

#ifdef __clang__
/* cl's layout, which the char array of the MSVC build stands for (they hold on i686). */
typedef char TerrainCharacterCheck_Body[BH_LAYOUT32(__builtin_offsetof(TerrainCharacter, Body) == 0x24) ? 1 : -1];
typedef char TerrainCharacterCheck_OnGround[BH_LAYOUT32(__builtin_offsetof(TerrainCharacter, OnGround) == 0x80) ? 1 : -1];
typedef char TerrainCharacterCheck_Mtx[BH_LAYOUT32(__builtin_offsetof(TerrainCharacter, Mtx) == 0xc0) ? 1 : -1];
typedef char TerrainCharacterCheck_RadiusVec[BH_LAYOUT32(__builtin_offsetof(TerrainCharacter, RadiusVec) == 0x140) ? 1 : -1];
typedef char TerrainCharacterCheck_ParentCreature[BH_LAYOUT32(__builtin_offsetof(TerrainCharacter, ParentCreature) == 0x20c) ? 1 : -1];
typedef char TerrainCharacterCheck_Size[BH_LAYOUT32(sizeof(TerrainCharacter) == 0x210) ? 1 : -1];
#endif

#endif
