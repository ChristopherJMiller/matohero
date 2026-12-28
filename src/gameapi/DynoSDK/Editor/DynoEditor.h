#ifndef DYNO_EDITOR_H
#define DYNO_EDITOR_H

#include "edlevel/edobject.h"
#include "edlevel/edclassiface.h"
#include "VuVec.h"
#include "Toolkit/Memory.h"
#include "Toolkit/ListNode.h"

struct RigidBody;
struct DynoScene;

/* gameapi/DynoSDK/Editor/DynoEditor.cpp: the level editor's rigid bodies. A Rigid wraps one
 * RigidBody (a box) with the transform the editor keeps for it. PS2 names and layout (the PS2
 * pads the body pointer to 0x14). */
// VTABLE: BIONICLE 0x5f0df8
struct Rigid : EditorObject, ListNode<Rigid>, DynoMem<Rigid> {
    RigidBody *Body;
    VuMtx Mtx;

    Rigid();
    ~Rigid();
    virtual char *GetName();
    virtual float GetRadius();
    virtual NUMTX *GetMatrix();
    virtual void SetMatrix(NUMTX *mtx);
    virtual NUMTX *GetDrawMatrix();
    virtual void SetDrawMatrix(NUMTX *mtx);
    virtual NUVEC *GetPosition();
    virtual void SetPosition(NUVEC *pos);
    virtual NUVEC *GetDrawPosition();
    virtual void SetDrawPosition(NUVEC *pos);
};
DYNO_SIZE32(Rigid, 0x60);

/* The editor's class interface for Rigids (one global, theRigidHelper: the scene manager's
 * TheBodyPool before this was known): +4 is the Dyno scene, +8 the list of Rigids. */
// VTABLE: BIONICLE 0x5f0e4c
struct RigidHelper : EdClassInterface {
    DynoScene *Scene;
    LinkedList<Rigid> Rigids; /* PS2 name and type */
    int Count;

    // FUNCTION: BIONICLE 0x59eaa0
    RigidHelper() {
        Scene = 0;
        Count = 0;
    }
    void SetDynoScene(DynoScene *d);
    __inline void RemoveAll();
    __inline void ResetAll();
    void AddAll();
    void Reset(); /* 0x59e310 */
    void ClearAll();
    virtual int GetNumObjects();
    virtual void *GetNextObject(void *Object);
    virtual void *CreateObject();
    virtual void DestroyObject(void *Object);
    virtual void Render(void *Object, int Selected);
    virtual void EnterEditor();
    virtual void ExitEditor();
};
extern RigidHelper theRigidHelper;

#endif
