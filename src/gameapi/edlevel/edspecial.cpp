#include "edlevel/edcontrol.h"
#include "edlevel/edclass.h"

#include <stdio.h>

extern "C" {
#include "nufloat.h"
#include "nustring.h"
#include "edtools/edcam.h"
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

/* The one SceneObjectHelper (its constructor is above) and the special object manager, whose
 * subsystem half starts 0x10 before the class interface the object helper's callers see. */
// GLOBAL: BIONICLE 0x6c7e90
SceneObjectHelper theSceneObjectHelper;

// GLOBAL: BIONICLE 0x6c7eac
SpecialObjectManager theSpecialObjectManager;

// FUNCTION: BIONICLE 0x502910
SpecialObjectManager::SpecialObjectManager() {
    MaxInstances = 100;
}

// SYNTHETIC: BIONICLE 0x502950
// SpecialObjectManager::`scalar deleting destructor'

// SYNTHETIC: BIONICLE 0x502190
// SpecialObjectManager::~SpecialObjectManager

/* The instance's destructor as the header defines it: inline here, so Initialise's scratch
 * instance needs no call (game/editor.cpp has the out-of-line copy). */
__inline SpecialInstance::~SpecialInstance() {
}

// FUNCTION: BIONICLE 0x5025b0
void SpecialObjectManager::Initialise(VARIPTR &mem, VARIPTR &end, int editmode) {
    SpecialInstance Template;
    EdClass *c;

    c = theRegistary.RegisterClass("SpecialObject", this, 0);
    c->AddType(new (mem) EdRef("VuMtx", "Pos", 0x20, 0, 1, new (mem) EdMatrixControl));
    c->AddType(new (mem) EdRef("NuHSpecial", "Object", 0x60, 0, 0, new (mem) EdSpecialObjectControl));
    c->AddType(new (mem) EdRef("String", "Name", 0x6c, 0x20, 4, new (mem) EdStringControl));
    // STRING: BIONICLE 0x5dbf94
    theEditorObjectHelper.AddObjectType("Editor Special", this);
    // STRING: BIONICLE 0x5dbf84
    theEditorObjectHelper.AddObjectType("Scene Special", &theSceneObjectHelper);
}

// FUNCTION: BIONICLE 0x5027e0
void SpecialObjectManager::Reset(VARIPTR &mem, VARIPTR &end) {
    Instances.tail = 0;
    Instances.head = 0;
    Instances.count = 0;
}

// FUNCTION: BIONICLE 0x5027f0
void SpecialObjectManager::Render() {
    SpecialInstance *obj;

    for (obj = Instances.head; obj != NULL; obj = obj->next) {
        obj->Render();
    }
}

// FUNCTION: BIONICLE 0x502810
int SpecialObjectManager::GetNumObjects() {
    return Instances.count;
}

// FUNCTION: BIONICLE 0x502820
void *SpecialObjectManager::GetNextObject(void *ptr) {
    if (ptr == NULL) {
        return Instances.head;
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
        obj->prev = Instances.tail;
        if (Instances.tail != NULL) {
            Instances.tail->next = obj;
        }
        Instances.tail = obj;
        if (Instances.head == NULL) {
            Instances.head = obj;
        }
        Instances.count++;
        // STRING: BIONICLE 0x5dbfc8
        sprintf(obj->name, "object%d", NextObjId++);
    }
    return obj;
}

// FUNCTION: BIONICLE 0x5028c0
void SpecialObjectManager::DestroyObject(void *Object) {
    SpecialInstance *obj;

    obj = (SpecialInstance *)Object;
    if (obj->next != NULL) {
        obj->next->prev = obj->prev;
    } else {
        Instances.tail = obj->prev;
    }
    if (obj->prev != NULL) {
        obj->prev->next = obj->next;
    } else {
        Instances.head = obj->next;
    }
    obj->next = NULL;
    obj->prev = NULL;
    Instances.count--;
    delete obj;
}

// FUNCTION: BIONICLE 0x503250
EdObjectNameControl::EdObjectNameControl() {
    nearest = NULL;
}

/* The object picker's menus: the types, the objects of one, and the item that sets the name. */
// GLOBAL: BIONICLE 0x6c7ed8
static EdObjectNameControl *edObjectNameControl;

// FUNCTION: BIONICLE 0x503270
static void cbSelectObjectName(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edObjectNameControl) {
        if (item->uval == -1) {
            edObjectNameControl->SetVal("");
        } else {
            edObjectNameControl->SetVal(item->txt);
        }
    }
}

// FUNCTION: BIONICLE 0x5032a0
static void cbCreateObjectList(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EdClassInterface *helper;
    EDUIMENU *submenu;
    EditorObject *obj;

    helper = (EdClassInterface *)item->uval;
    submenu = eduiMenuCreate(menu->x + 10, menu->y + 10, 180, 250, EdLevelFnt, cbEdLevelDestroy, item->txt);
    if (submenu) {
        eduiMenuAddItem(submenu, eduiItemSelCreate(-1, &EdLevelAttr, 0, 0, cbSelectObjectName, "None"));
        for (obj = (EditorObject *)helper->GetNextObject(NULL); obj != NULL; obj = (EditorObject *)helper->GetNextObject(obj)) {
            eduiMenuAddItem(submenu, eduiItemSelCreate((unsigned int)obj, &EdLevelAttr, 0, 0, cbSelectObjectName, obj->GetName()));
        }
        submenu->locked |= 1;
        eduiMenuAttach(menu, submenu);
        eduiMenuFitWidth(submenu, 5);
    }
}

// FUNCTION: BIONICLE 0x503380
static void cbCreateObjectTypeList(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *submenu;
    int i;

    edObjectNameControl = (EdObjectNameControl *)item->uval;
    // STRING: BIONICLE 0x5dc01c
    submenu = eduiMenuCreate(menu->x + 10, menu->y + 10, 180, 250, EdLevelFnt, cbEdLevelDestroy, "Object Type List");
    if (submenu) {
        eduiMenuAddItem(submenu, eduiItemSelCreate(-1, &EdLevelAttr, 0, 0, cbSelectObjectName, "None"));
        for (i = 0; i < theEditorObjectHelper.NumHelpers; i++) {
            eduiMenuAddItem(submenu, eduiItemSelCreate((unsigned int)theEditorObjectHelper.Helpers[i], &EdLevelAttr, 0, 0, cbCreateObjectList, theEditorObjectHelper.Names[i]));
        }
        submenu->locked |= 1;
        eduiMenuAttach(menu, submenu);
        eduiMenuFitWidth(submenu, 5);
    }
}

// FUNCTION: BIONICLE 0x503460
static int cbRenderObjectNameControl(EDUIMENU *menu, EDUIITEM *item, int x, int y, int w, int sel) {
    EdStringControl *control;
    char text[128];
    char name[128];

    control = (EdStringControl *)item->uval;
    control->GetVal(name, 128);
    sprintf(text, item->txt, name);
    return EdRenderControlText(menu, item, x, y, w, sel, text);
}

// FUNCTION: BIONICLE 0x503500
void EdObjectNameControl::AddMenuItem(EDUIMENU *menu, EdRef *Ref, void *Object) {
    char text[128];

    pRef = Ref;
    pObject = Object;
    NuStrCpy(text, Ref->Name);
    NuStrCat(text, " \"%s\"");
    eduiMenuAddItem(menu, eduiItemSelCreate((unsigned int)this, &EdLevelAttr, 0, 0, cbCreateObjectTypeList, text));
    edui_last_item->text_alignment = 0;
    edui_last_item->Render = cbRenderObjectNameControl;
}

/* As EdSpecialObjectNameControl::Process, over every editor object of every registered type. */
// FUNCTION: BIONICLE 0x5035b0
void EdObjectNameControl::Process(EdInputContext &Input) {
    EdClassInterface *helper;
    EditorObject *obj;
    EditorObject *min_obj;
    NUVEC *p;
    VuVec dv;
    VuVec v;
    VuVec min_pos;
    float min_dist2;
    float fMagSqr;
    float radius;
    float f;
    int RadiusCheck;
    int i;
    char text[128];

    min_dist2 = 3.4028235e+38f;
    RadiusCheck = ~((unsigned int)Input.pressed >> 8) & 1;
    min_obj = NULL;
    for (i = 0; i < theEditorObjectHelper.NumHelpers; i++) {
        helper = theEditorObjectHelper.Helpers[i];
        for (obj = (EditorObject *)helper->GetNextObject(NULL); obj != NULL; obj = (EditorObject *)helper->GetNextObject(obj)) {
            p = obj->GetPosition();
            v.x = p->x;
            v.y = p->y;
            v.z = p->z;
            dv = Input.CursorPos - v;
            fMagSqr = dv.x * dv.x + dv.y * dv.y + dv.z * dv.z;
            if (fMagSqr < min_dist2) {
                min_dist2 = fMagSqr;
                min_obj = obj;
                min_pos = v;
            }
        }
    }
    if (min_obj != NULL) {
        if (RadiusCheck) {
            radius = min_obj->GetRadius();
            f = NuFsqrt(min_dist2);
            if (f > radius) {
                goto none;
            }
        }
        nearest = min_obj;
        if (Input.pressed & 0x140) {
            Input.Remove(0x40);
            SetVal(min_obj->GetName());
            theLevelEditor.edCursorPos = min_pos;
            edcamSetPos((NUVEC *)&theLevelEditor.edCursorPos);
        }
        // STRING: BIONICLE 0x5dc030
        sprintf(text, "rigid : %s", nearest->GetName());
        theLevelEditor.AddInfoText(text);
        theLevelEditor.AddButtonText(2, 0x40, "Select cursor special");
        Input.Remove(0x100);
    } else {
    none:
        nearest = NULL;
    }
    theLevelEditor.AddButtonText(2, 0x100, "Select nearest special");
}

/* Marks the nearest object with a sphere. */
// FUNCTION: BIONICLE 0x503820
void EdObjectNameControl::Render() {
    VuVec pos;
    NUVEC *p;
    float radius;

    if (nearest != NULL) {
        radius = nearest->GetRadius();
        p = nearest->GetPosition();
        pos.x = p->x;
        pos.y = p->y;
        pos.z = p->z;
        EdDrawSphere(pos, radius, 1.0f, 0x80808080);
    }
}
