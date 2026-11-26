#ifndef SCENEMGR_H
#define SCENEMGR_H

#include "DynoSDK/VuVec.h"
#include "things.h"
#include "Engine/Material.h"
extern "C" {
#include "nufpar.h"
#include "numemblk.h"
}

/* game/SceneMgr.cpp (PS2: Bionicle.ps2/SceneMgr.cpp): the scene manager (global SceneMgr,
 * 0x69a838). Only the members other game files call are declared so far. The PS2's static
 * lookups are members on the PC, called through the instance pointer. */
struct TargetInfo;
struct RayResult;
struct Geom;
struct DynoScene;
struct KdTerrain;
struct RigidBody;

/* A kind of shock wave, from the CFG's SHOCKWAVE blocks (PS2: ShockWaveDesc). */
struct ShockWaveDesc {
    /* 0x00 */ char *Name;
    /* 0x04 */ float Time;
    /* 0x08 */ float InnerRadius;
    /* 0x0c */ float OuterRadius;
    /* 0x10 */ float Velocity;
    /* 0x14 */ float Deviation;
    /* 0x18 */ float Restitution;
    /* 0x1c */ float CameraShake;
    /* 0x20 */ float Damage;
    /* 0x24 */ unsigned int DamageFlags;
};
typedef char check_ShockWaveDesc[sizeof(ShockWaveDesc) == 0x28 ? 1 : -1];

/* One shock wave in flight (PS2: ShockWave, a CSListLink first: next/prev). */
struct ShockWave {
    /* 0x00 */ ShockWave *next;
    /* 0x04 */ ShockWave *prev;
    char pad_08[8];
    /* 0x10 */ VuVec Pos;
    /* 0x20 */ float T;
    /* 0x24 */ float R;
    /* 0x28 */ ShockWaveDesc *Desc;
    /* 0x2c */ TargetInfo *Owner;
    /* 0x30 */ unsigned int DamageFlags;
    char pad_34[0x40 - 0x34];

    int Process(int NumBodies, RigidBody **BodyList); /* 0x4a0090 (stub) */

    static NUMEMBLK *memblk; /* the waves' memory block (0x69a828) */
};
typedef char check_ShockWave_size[sizeof(ShockWave) == 0x40 ? 1 : -1];
typedef char check_ShockWave_Owner[(int)&((ShockWave *)0)->Owner == 0x2c ? 1 : -1];

/* PS2: ShockWaveList (a CSListHeader<ShockWave>). */
struct ShockWaveList {
    ShockWave *head;
    ShockWave *tail;
    int m_count;

    ShockWaveList() {
        if (this != NULL) {
            head = NULL;
            tail = NULL;
            m_count = 0;
        }
    }
};

/* The pool of rigid bodies the scene manager hands out (one global at 0x3543174, not decompiled
 * yet; the PS2's GetBox/GetSphere/GetEllipseY use it): +4 is the Dyno scene, +8 the bodies. */
struct RigidBodyPool {
    int unk0;
    DynoScene *Scene;
    void *Head;
    void *Tail;

    void Reset(); /* 0x59e310 (stub): puts every body back */
    void Clear(); /* 0x59ea90 (stub): forgets the list */
};
extern RigidBodyPool TheBodyPool;

// VTABLE: BIONICLE 0x5d56d0
struct SceneManager : Thing {
    /* 0x08 */ DynoScene *Scene;
    /* 0x0c */ ShockWaveList m_ShockWaves;
    /* 0x18 */ Material PlayerMaterial;

    static int MAXPAIRS;
    static int MAXCONTACTS;
    static int MAXCONSTRAINTS;
    static int MAXBODIES;
    static int MAXBOXES;
    static int MAXSPHERES;
    static int MAXELLIPSES;
    static ShockWaveDesc **m_ShockWaveDescs;
    static int m_MaxShockWaveDescs;
    static int m_NumShockWaveDescs;

    SceneManager();
    virtual ~SceneManager();
    virtual void LoadLevelData(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End);
    virtual void ExitLevel(leveldata_s *Lev, int Completed);
    virtual int RemoveDependancies(int DepType, int Id);
    virtual void Process(gamepad_s *GamePad, NUPAD **Pad);
    virtual void Render(int Param);
    virtual void Reset();
    void Initialise();
    void SetCollisioGroups(); /* 0x49fc40 (stub) */
    void AttachRigidBodyData(); /* 0x49fcb0 (stub) */
    void ClearShockWaves();
    void ProcessShockWaves();
    void ProcessBodies();
    static void xMaxPairs(NUFPAR *Fp);
    static void xMaxContacts(NUFPAR *Fp);
    static void xMaxConstraints(NUFPAR *Fp);
    static void xMaxBodies(NUFPAR *Fp);
    static void xMaxBoxes(NUFPAR *Fp);
    static void xMaxSpheres(NUFPAR *Fp);
    static void xMaxEllipses(NUFPAR *Fp);
    static void xMaxShockWaves(NUFPAR *Fp);
    static void xShockWave(NUFPAR *Fp);
    void AddShockWave(char *name, VuVec &Pos, TargetInfo *Owner, int DamageFlags);
    void AddTremor(float strength, float inner, float outer, VuVec &Pos);
    void AddShockWave(int Id, VuVec &Pos, TargetInfo *Owner, int DamageFlags);
    int GetShockWaveId(char *Name);
    KdTerrain *GetTerrain();
    Geom *SphereCast(VuVec &Origin, VuVec &Dir, float Radius, float YScale, float &Tofi, RayResult *Result);
    Geom *SphereCast(VuVec &Origin, VuVec &Dir, float Radius, float &Tofi, int GroupMask, RayResult *Result);
    Geom *RayCast(VuVec &Origin, VuVec &Dir, float &Tofi, int Flags, RayResult *Result);
};

typedef char check_SceneManager_size[sizeof(SceneManager) == 0x28 ? 1 : -1];

extern SceneManager *SceneMgr;

/* The effects manager and its beams are in effectsmgr.h. */
#include "effectsmgr.h"

#endif
