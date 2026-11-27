#include "edlevel/edcontrol.h"

#include <stdio.h>

extern "C" {
#include "numtx.h"
}

/* The editor's placed special objects (PS2: edlevel/edspecial.cpp). */

/* The bases' destructors as the original's headers define them: inline here, so the helper's
 * destructor inlines them (game/editor.cpp has the out-of-line copies). */
__inline EditorObject::~EditorObject() {
}

__inline EdClassInterface::~EdClassInterface() {
}

// SYNTHETIC: BIONICLE 0x5021d0
// SpecialObject::`scalar deleting destructor'

// FUNCTION: BIONICLE 0x5021c0
NUHSPECIAL *SpecialObject::GetNuHSpecial() {
    return &obj;
}

// FUNCTION: BIONICLE 0x5021e0
SpecialObject::SpecialObject(NUHSPECIAL &sph) throw() {
    Type = 1;
    obj = sph;
}

// FUNCTION: BIONICLE 0x502210
SpecialObject::SpecialObject(SpecialObject *Other) throw() {
    Type = 1;
    obj = Other->obj;
}

// FUNCTION: BIONICLE 0x502240
int SpecialObject::Exists() {
    return NuSpecialExistsFn(&obj);
}

// FUNCTION: BIONICLE 0x502250
char *SpecialObject::GetName() {
    return NuSpecialGetName(&obj);
}

// FUNCTION: BIONICLE 0x502260
int SpecialObject::GetNumMtls() {
    return NuSpecialNumMtls(&obj);
}

// FUNCTION: BIONICLE 0x502270
NUMTL *SpecialObject::GetMtl(int Indx) {
    return NuSpecialGetMtl(&obj, Indx);
}

// FUNCTION: BIONICLE 0x502290
int SpecialObject::GetVisibility() {
    return NuSpecialGetVisibilityFn(&obj);
}

// FUNCTION: BIONICLE 0x5022a0
void SpecialObject::SetVisibility(int visible) {
    NuSpecialSetVisibility(&obj, visible);
}

// FUNCTION: BIONICLE 0x5022c0
int SpecialObject::GetCollision() {
    return NuSpecialGetCollision(&obj);
}

// FUNCTION: BIONICLE 0x5022d0
void SpecialObject::SetCollision(int collide) {
    NuSpecialSetCollision(&obj, collide);
}

// FUNCTION: BIONICLE 0x5022f0
float SpecialObject::GetRadius() {
    NUVEC cntr;
    float radius;

    radius = 1.0f;
    NuSpecialGetRadius(&obj, &cntr, &radius);
    return radius;
}

// FUNCTION: BIONICLE 0x502320
NUMTX *SpecialObject::GetMatrix() {
    return NuSpecialGetMtx(&obj);
}

// FUNCTION: BIONICLE 0x502330
void SpecialObject::SetMatrix(NUMTX *mtx) {
    NuSpecialSetMtx(&obj, mtx);
}

// FUNCTION: BIONICLE 0x502350
NUMTX *SpecialObject::GetDrawMatrix() {
    return NuSpecialGetDrawMtx(&obj);
}

// FUNCTION: BIONICLE 0x502360
void SpecialObject::SetDrawMatrix(NUMTX *mtx) {
    NuSpecialSetDrawMtx(&obj, mtx);
}

// FUNCTION: BIONICLE 0x502380
NUVEC *SpecialObject::GetPosition() {
    return NuSpecialGetPos(&obj);
}

/* Does nothing (shared with the other empty `ret 4` functions, 0x5292e0). */
void SpecialObject::SetPosition(NUVEC *pos) {
}

// FUNCTION: BIONICLE 0x502390
NUVEC *SpecialObject::GetDrawPosition() {
    return NuSpecialGetDrawPos(&obj);
}

// FUNCTION: BIONICLE 0x5023a0
void SpecialObject::SetDrawPosition(NUVEC *pos) {
    NuSpecialSetDrawPos(&obj, pos);
}

// FUNCTION: BIONICLE 0x5023c0
void SpecialObject::Render() {
    NuSpecialDrawAt(&obj, NuSpecialGetDrawMtx(&obj));
}

// FUNCTION: BIONICLE 0x5023e0
void SpecialObject::RenderAt(NUMTX *Draw) {
    NuSpecialDrawAt(&obj, Draw);
}

// FUNCTION: BIONICLE 0x5024b0
SceneObjectHelper::SceneObjectHelper() throw() {
}

// FUNCTION: BIONICLE 0x5024e0
SceneObjectHelper::~SceneObjectHelper() throw() {
}

// SYNTHETIC: BIONICLE 0x5024f0
// SceneObjectHelper::`scalar deleting destructor'

// FUNCTION: BIONICLE 0x502400
int SceneObjectHelper::GetNumObjects() {
    return NuGScnNumSpecials(theLevelEditor.Scene);
}

// FUNCTION: BIONICLE 0x502410
void *SceneObjectHelper::GetNextObject(void *Object) {
    NUGSCN *scene;
    int count;

    scene = theLevelEditor.Scene;
    if (Object == NULL) {
        NextId = 0;
    }
    count = NuGScnNumSpecials(scene);
    if (NextId < count) {
        NuGScnGetSpecial(&obj.obj, scene, NextId++);
        return &obj;
    }
    return NULL;
}

/* Nothing is created or destroyed here: folded into the shared `return 0` (0x4b44a0) and
 * empty (0x5292e0) functions. */
void *SceneObjectHelper::CreateObject() {
    return 0;
}

void SceneObjectHelper::DestroyObject(void *Object) {
}

// FUNCTION: BIONICLE 0x502510
SpecialInstance::SpecialInstance() throw() {
    Type = 2;
    NuMtxCopy((NUMTX *)&mtx, &numtx_identity);
    visible = 1;
    NuSpecialClear(&obj);
    name[0] = 0;
}

// FUNCTION: BIONICLE 0x502810
int SpecialObjectManager::GetNumObjects() {
    return count;
}

// FUNCTION: BIONICLE 0x502820
void *SpecialObjectManager::GetNextObject(void *ptr) {
    if (ptr == NULL) {
        return head;
    }
    return ((SpecialInstance *)ptr)->next;
}

// FUNCTION: BIONICLE 0x502840
void *SpecialObjectManager::CreateObject() {
    SpecialInstance *obj;

    if (NextObjId >= MaxInstances) {
        return NULL;
    }
    obj = new SpecialInstance();
    if (obj != NULL) {
        obj->next = NULL;
        obj->prev = tail;
        if (tail != NULL) {
            tail->next = obj;
        }
        tail = obj;
        if (head == NULL) {
            head = obj;
        }
        count++;
        // STRING: BIONICLE 0x5dbfc8
        sprintf(obj->name, "object%d", NextObjId++);
    }
    return obj;
}

// FUNCTION: BIONICLE 0x503250
EdObjectNameControl::EdObjectNameControl() {
    nearest = NULL;
}
