/* aisys.h typedefs AIMESSAGE from AIMESSAGE_s: it goes before the game headers (see
 * gameaiscript.cpp). */
extern "C" {
#include "ai/aisys/aisys.h"
#include <stdio.h>
#include <string.h>
#include "nustring.h"
#include "numtx.h"
#include "nuvec.h"
#include "vfx/vfx_sys.h"
#include "effects/objects/part.h"
}
#define AIMESSAGE AIMESSAGE_s
#define AIAREA AIAREA_s
#include <new>
#include "editor.h"
#include "gamesys.h"

/* game/editor.cpp (PS2: Bionicle.ps2/editor.cpp). PC 0x42b990-0x42daf6: effectsmgr's functions
 * follow at 0x42db00. */

/* Placeholder global of another game file. */
extern char *DAT_0064dc80;
extern VARIPTR *DAT_0064ecd0;
extern bh_uintptr_t DAT_0064eccc;
void DynoEditorInitialise(VARIPTR &ptr, VARIPTR &end);
#define AIMESSAGES (*(AIMESSAGESYS **)GAI_AT(DAT_0064dc80, 0x1564))

/* The editor's controls (PS2: static EdXControl *edXControl). */
// GLOBAL: BIONICLE 0x64d3ec
static EdMessageControl *edMessageControl;
// GLOBAL: BIONICLE 0x64d3f4
static EdPartControl *edPartControl;
// GLOBAL: BIONICLE 0x64d3f8
static EdEffectControl *edEffectControl;
// GLOBAL: BIONICLE 0x64d3fc
static EdCutSceneControl *edCutSceneControl;

// GLOBAL: BIONICLE 0x64d400
EdShootableHelper edShootableHelper;

/* The big buffer (the GUI's placeholder, typed there). */
struct GuiMemBuf;
extern GuiMemBuf BigBuffer;

/* The global pool of the editor's allocations (PS2: GlobalMemory, MemoryManager.cpp), over
 * the big buffer. */
// GLOBAL: BIONICLE 0x61a740
MemoryManager GlobalMemory = {(MemoryBuffer *)&BigBuffer};
#define EdMem (GlobalMemory.Memory)

/* The pool allocator used by the editor's objects. */
// FUNCTION: BIONICLE 0x42b990
void *MemoryManager::PoolAlloc(unsigned int Size, int Flag) {
    int idx = ((int)Size - 1) / 32;
    void *p = Pools[idx];

    if (p == 0) {
        return Memory->MemAllocClear((idx + 1) * 32, 16);
    }
    Pools[idx] = *(void **)p;
    return p;
}

/* EdClassInterface's destructor and defaults (the base's vtable at 0x5c9b30). */
// SYNTHETIC: BIONICLE 0x42ba30
// EdClassInterface::`scalar deleting destructor'

/* The defaults do nothing: shared exe-wide empty functions (0x49ef90 `ret 8`, 0x5292e0
 * `ret 4`, 0x5af030), so no addresses of their own. */
void EdClassInterface::CopyConstruct(void *To, void *From) {
}

void EdClassInterface::Process(void *Object) {
}

void EdClassInterface::Render(void *Object, int Selected) {
}

void EdClassInterface::EnterEditor() {
}

void EdClassInterface::ExitEditor() {
}

/* StaticPoolAllocator's scalar deleting destructor. */
// SYNTHETIC: BIONICLE 0x42ba10
// StaticPoolAllocator::`scalar deleting destructor'

/* EditorObject's destructor and defaults (the vtable at 0x5c9b58). The defaults are mostly the
 * linker's shared copies of `return 0` (0x4b44a0, 0x4b4a00 with an argument), `return 1`
 * (0x55baa0) and the empty functions (0x5292e0, 0x5af030). */
// SYNTHETIC: BIONICLE 0x42ba80
// EditorObject::`scalar deleting destructor'

// FUNCTION: BIONICLE 0x42ba50
__inline EditorObject::~EditorObject() {
}

NUHSPECIAL *EditorObject::GetNuHSpecial() {
    return 0;
}

int EditorObject::Exists() {
    return 1;
}

// FUNCTION: BIONICLE 0x42ba60
char *EditorObject::GetName() {
    // STRING: BIONICLE 0x5c9bac
    return "No Name";
}

int EditorObject::GetNumMtls() {
    return 0;
}

NUMTL *EditorObject::GetMtl(int i) {
    return 0;
}

int EditorObject::GetVisibility() {
    return 1;
}

void EditorObject::SetVisibility(int Visible) {
}

int EditorObject::GetCollision() {
    return 1;
}

void EditorObject::SetCollision(int Collision) {
}

/* Shared with every other `return 1.0f` (0x42ba70). */
float EditorObject::GetRadius() {
    return 1.0f;
}

NUMTX *EditorObject::GetMatrix() {
    return 0;
}

void EditorObject::SetMatrix(NUMTX *Mtx) {
}

NUMTX *EditorObject::GetDrawMatrix() {
    return 0;
}

void EditorObject::SetDrawMatrix(NUMTX *Mtx) {
}

NUVEC *EditorObject::GetPosition() {
    return 0;
}

void EditorObject::SetPosition(NUVEC *Pos) {
}

NUVEC *EditorObject::GetDrawPosition() {
    return 0;
}

void EditorObject::SetDrawPosition(NUVEC *Pos) {
}

void EditorObject::Render() {
}

void EditorObject::RenderAt(NUMTX *Mtx) {
}

// SYNTHETIC: BIONICLE 0x502590
// SpecialInstance::`scalar deleting destructor'

// SYNTHETIC: BIONICLE 0x42bab0
// SpecialInstance::~SpecialInstance

/* The message control: picks an AI message's name. */
// FUNCTION: BIONICLE 0x42bae0
static void cbSelectMessageItem(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    AIMESSAGE *message;

    if (edMessageControl) {
        message = (AIMESSAGE *)item->uval;
        edMessageControl->SetVal(message->name);
        cbEdLevelDestroyOnSelect(menu, item, buttons);
    }
}

// FUNCTION: BIONICLE 0x42bb10
static void cbCreateMessageList(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *submenu;
    AIMESSAGE *message;

    edMessageControl = (EdMessageControl *)item->uval;
    // STRING: BIONICLE 0x5c9bc0
    submenu = eduiMenuCreate(menu->x + 10, menu->y + 10, 180, 250, EdLevelFnt, cbEdLevelDestroy, "Message Control");
    if (submenu) {
        for (message = (AIMESSAGE *)NuListGetHead(&AIMESSAGES->used_messages); message != NULL;
             message = (AIMESSAGE *)NuListGetNext(&AIMESSAGES->used_messages, &message->lnk)) {
            eduiMenuAddItem(submenu, eduiItemSelCreate((bh_uintptr_t)message, &EdLevelAttr, 0, 0, cbSelectMessageItem, message->name));
        }
        submenu->locked = 1;
        eduiMenuAttach(menu, submenu);
        eduiMenuFitWidth(submenu, 5);
    }
}

// FUNCTION: BIONICLE 0x42bbe0
static int cbRenderMessageControl(EDUIMENU *menu, EDUIITEM *item, int x, int y, int w, int sel) {
    EdMessageControl *control;
    char text[128];
    char name[128];

    control = (EdMessageControl *)item->uval;
    control->GetVal(name, 0);
    sprintf(text, "%s %s", item->txt, name);
    return EdRenderControlText(menu, item, x, y, w, sel, text);
}

// FUNCTION: BIONICLE 0x42bc80
void EdMessageControl::AddMenuItem(EDUIMENU *menu, EdRef *Ref, void *Object) {
    pRef = Ref;
    pObject = Object;
    eduiMenuAddItem(menu, eduiItemSelCreate((bh_uintptr_t)this, &EdLevelAttr, 0, 0, cbCreateMessageList, Ref->Name));
    edui_last_item->text_alignment = 0;
    edui_last_item->Render = cbRenderMessageControl;
}

static int cbRenderPartControl(EDUIMENU *menu, EDUIITEM *item, int x, int y, int w, int sel);

/* The part control: picks a debris part. */
// FUNCTION: BIONICLE 0x42bcd0
static void cbSelectPartItem(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edPartControl) {
        edPartControl->SetVal(GetPartName((int)item->uval));
        cbEdLevelDestroyOnSelect(menu, item, buttons);
    }
}

// FUNCTION: BIONICLE 0x42bd10
static void cbCreatePartList(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *submenu;
    int NumParts;
    char *name;
    int i;

    edPartControl = (EdPartControl *)item->uval;
    // STRING: BIONICLE 0x5c9be4
    submenu = eduiMenuCreate(menu->x + 10, menu->y + 10, 180, 250, EdLevelFnt, cbEdLevelDestroy, "Part Control");
    if (submenu) {
        NumParts = GetMaxPartTypes();
        for (i = 0; i < NumParts; i++) {
            name = GetPartName(i);
            if (name == NULL) {
                break;
            }
            eduiMenuAddItem(submenu, eduiItemSelCreate(i, &EdLevelAttr, 0, 0, cbSelectPartItem, name));
        }
        submenu->locked = 1;
        eduiMenuAttach(menu, submenu);
        eduiMenuFitWidth(submenu, 5);
    }
}

// FUNCTION: BIONICLE 0x42bdd0
void EdPartControl::AddMenuItem(EDUIMENU *menu, EdRef *Ref, void *Object) {
    pRef = Ref;
    pObject = Object;
    eduiMenuAddItem(menu, eduiItemSelCreate((bh_uintptr_t)this, &EdLevelAttr, 0, 0, cbCreatePartList, Ref->Name));
    edui_last_item->text_alignment = 0;
    edui_last_item->Render = cbRenderPartControl;
}

/* The effect control: picks a VFX effect. */
// FUNCTION: BIONICLE 0x42be20
static void cbSelectEffectItem(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    VFX_DESC *effect;

    if (edEffectControl) {
        effect = (VFX_DESC *)item->uval;
        edEffectControl->SetVal(effect->name);
        cbEdLevelDestroyOnSelect(menu, item, buttons);
    }
}

// FUNCTION: BIONICLE 0x42be50
static void cbCreateEffectList(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *submenu;
    VFX_DESC *effect;
    int i;

    edEffectControl = (EdEffectControl *)item->uval;
    // STRING: BIONICLE 0x5c9c00
    submenu = eduiMenuCreate(menu->x + 10, menu->y + 10, 180, 250, EdLevelFnt, cbEdLevelDestroy, "VFX Effect Control");
    if (submenu) {
        effect = vfx_data->VFXList;
        for (i = 0; i < 150; i++) {
            if (strlen(effect->name) == 0) {
                break;
            }
            eduiMenuAddItem(submenu, eduiItemSelCreate((bh_uintptr_t)effect, &EdLevelAttr, 0, 0, cbSelectEffectItem, effect->name));
            effect++;
        }
        submenu->locked = 1;
        eduiMenuAttach(menu, submenu);
        eduiMenuFitWidth(submenu, 5);
    }
}

/* The part, effect and cut-scene controls draw alike (PS2: cbRenderPartControl,
 * cbRenderEffectControl and cbRenderCutSceneControl): the linker folded the three renderers
 * into this one, and the three controls use it. */
// FUNCTION: BIONICLE 0x42bf20
static int cbRenderPartControl(EDUIMENU *menu, EDUIITEM *item, int x, int y, int w, int sel) {
    EdPartControl *control;
    char text[128];
    char name[128];

    control = (EdPartControl *)item->uval;
    control->GetVal(name, 128);
    sprintf(text, "%s %s", item->txt, name);
    return EdRenderControlText(menu, item, x, y, w, sel, text);
}

// FUNCTION: BIONICLE 0x42bfc0
void EdEffectControl::AddMenuItem(EDUIMENU *menu, EdRef *Ref, void *Object) {
    pRef = Ref;
    pObject = Object;
    eduiMenuAddItem(menu, eduiItemSelCreate((bh_uintptr_t)this, &EdLevelAttr, 0, 0, cbCreateEffectList, Ref->Name));
    edui_last_item->text_alignment = 0;
    edui_last_item->Render = cbRenderPartControl;
}

/* The cut-scene control: an empty list on PC. */
// FUNCTION: BIONICLE 0x42c010
static void cbCreateCutSceneList(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *submenu;

    edCutSceneControl = (EdCutSceneControl *)item->uval;
    // STRING: BIONICLE 0x5c9c20
    submenu = eduiMenuCreate(menu->x + 10, menu->y + 10, 180, 250, EdLevelFnt, cbEdLevelDestroy, "Cut-Scene Control");
    if (submenu) {
        submenu->locked = 1;
        eduiMenuAttach(menu, submenu);
        eduiMenuFitWidth(submenu, 5);
    }
}

// FUNCTION: BIONICLE 0x42c080
void EdCutSceneControl::AddMenuItem(EDUIMENU *menu, EdRef *Ref, void *Object) {
    pRef = Ref;
    pObject = Object;
    eduiMenuAddItem(menu, eduiItemSelCreate((bh_uintptr_t)this, &EdLevelAttr, 0, 0, cbCreateCutSceneList, Ref->Name));
    edui_last_item->text_alignment = 0;
    edui_last_item->Render = cbRenderPartControl;
}

/* Places a copy of a shootable the editor has: the copy's objects are the editor's special
 * objects, copied from the originals and moved by the offset of the copy. */
// FUNCTION: BIONICLE 0x42c0d0
void EdShootableHelper::CopyConstruct(void *Object, void *origObject) {
    EdShootable *shootable = (EdShootable *)Object;
    EdShootable *orig = (EdShootable *)origObject;
    char *specialName;
    SpecialInstance *newSpecial;
    SpecialInstance *specialTemplate;
    VuVec offset;
    VuVec newPos;
    int number;
    int i;

    newPos.x = theLevelEditor.edCursorPos.x;
    newPos.y = theLevelEditor.edCursorPos.y;
    newPos.z = theLevelEditor.edCursorPos.z;
    newPos.w = 1.0f;
    shootable->EditorPos = newPos;
    NuVecSub((NUVEC *)&offset, (NUVEC *)&shootable->EditorPos, (NUVEC *)&orig->EditorPos);
    for (i = 0; i < 8; i++) {
        specialName = shootable->Objs[i].Name;
        specialTemplate = (SpecialInstance *)theSpecialObjectManager.GetNextObject(NULL);
        while (specialTemplate != NULL) {
            if (NuStrICmp(specialName, specialTemplate->name) == 0) {
                newSpecial = (SpecialInstance *)theSpecialObjectManager.CreateObject();
                if (newSpecial == NULL) {
                    return;
                }
                newSpecial->obj = specialTemplate->obj;
                number = theSpecialObjectManager.GetNumObjects();
                NuStrCpy(newSpecial->name, specialTemplate->name);
                // STRING: BIONICLE 0x5c9c34
                sprintf(newSpecial->name, "SpecialObject%d", number);
                NuStrCpy(shootable->Objs[i].Name, newSpecial->name);
                NuMtxCopy((NUMTX *)&newSpecial->mtx, (NUMTX *)&specialTemplate->mtx);
                NuMtxTranslate((NUMTX *)&newSpecial->mtx, (NUVEC *)&offset);
                newSpecial->visible = specialTemplate->visible;
                break;
            }
            specialTemplate = (SpecialInstance *)theSpecialObjectManager.GetNextObject(specialTemplate);
        }
    }
}

/* Finds the scene's special objects for the shootable's object names. */
// FUNCTION: BIONICLE 0x42c230
void EdShootableHelper::Process(void *Object) {
    EdShootable *shootable = (EdShootable *)Object;
    NUGSCN *Scene;
    NUMTX m;
    int j;

    Scene = theLevelEditor.Scene;
    NuMtxSetIdentity(&m);
    for (j = 0; j < 8; j++) {
        if (shootable->Objs[j].Name) {
            NuSpecialFind(Scene, &shootable->EdSpecInst[j].obj, shootable->Objs[j].Name, 0);
        }
    }
}

/* Draws the shootable's objects and a cross at its position. */
// FUNCTION: BIONICLE 0x42c290
void EdShootableHelper::Render(void *Object, int Selected) {
    EdShootable *shootable = (EdShootable *)Object;
    NUMTX m;
    VuVec v;
    int j;

    NuMtxSetIdentity(&m);
    for (j = 0; j < 8; j++) {
        m._30 = shootable->EditorPos.x;
        m._31 = shootable->EditorPos.y;
        m._32 = shootable->EditorPos.z;
        NuSpecialDrawAt(&shootable->EdSpecInst[j].obj, &m);
        v.x = m._30;
        v.y = m._31;
        v.z = m._32;
        v.w = 1.0f;
        EdDrawCross(v, 2.0f, 0xff0000ff);
    }
}

// FUNCTION: BIONICLE 0x42c340
void EdShootableList::Remove(EdShootable *link) {
    if (link->next) {
        link->next->prev = link->prev;
    } else {
        tail = link->prev;
    }
    if (link->prev) {
        link->prev->next = link->next;
    } else {
        head = link->next;
    }
    link->next = 0;
    link->prev = 0;
    m_count--;
}

// FUNCTION: BIONICLE 0x42c3b0
__inline EdShootable::~EdShootable() {
}

// FUNCTION: BIONICLE 0x42c3d0
EdShootable::EdShootable() {
    if (Game.GenFlags[0x2e] || Game.GenFlags[0x30]) {
        int i;

        Name = (char *)EdMem->MemAllocClear(32, 16);
        for (i = 0; i < 8; i++) {
            Objs[i].Name = (char *)EdMem->MemAllocClear(32, 16);
            Objs[i].OtherName = (char *)EdMem->MemAllocClear(32, 16);
        }
        ActionName = (char *)EdMem->MemAllocClear(32, 16);
        DetonatePartName = (char *)EdMem->MemAllocClear(32, 16);
        EffectName = (char *)EdMem->MemAllocClear(32, 16);
        CutsceneName = (char *)EdMem->MemAllocClear(32, 16);
        MessageName = (char *)EdMem->MemAllocClear(32, 16);
        InvMessageName = (char *)EdMem->MemAllocClear(32, 16);
        ForceFieldName = (char *)EdMem->MemAllocClear(32, 16);
        CollRadiusYScale = 1.0f;
        CollRadius = 1.0f;
    }
}

// FUNCTION: BIONICLE 0x42c7f0
void *EdShootableHelper::GetNextObject(void *ptr) {
    if (ptr == NULL) {
        return Shootables.head;
    }
    return ((EdShootable *)ptr)->next;
}

/* Makes an EdShootable in the pool (PS2: CreateObject<EdShootable>(MemoryManager *)). */
// FUNCTION: BIONICLE 0x42c810
template <class T> T *CreateObject(MemoryManager *Memory) {
    T *ptr = NULL;
    void *mem = T::operator new(sizeof(T), Memory);

    if (mem != NULL) {
        ptr = ::new (mem) T;
    }
    return ptr;
}

// FUNCTION: BIONICLE 0x42da80
void *EdShootableHelper::CreateObject() {
    EdShootable *obj = ::CreateObject<EdShootable>(&GlobalMemory);

    if (obj) {
        Shootables.Append(obj);
    }
    return obj;
}

// FUNCTION: BIONICLE 0x42dad0
void EdShootableHelper::DestroyObject(void *ptr) {
    EdShootable *obj = (EdShootable *)ptr;

    Shootables.Remove(obj);
    delete obj;
}

/* The count and the destructor are the linker's shared copies (0x59e280 `return this[3]`,
 * 0x59eac0 which calls EdClassInterface's destructor). */
int EdShootableHelper::GetNumObjects() {
    return Shootables.m_count;
}

// FUNCTION: BIONICLE 0x42c880
EdShootableHelper::EdShootableHelper() {
}

/* The members' bits, for EdBitToggleControl. */
// GLOBAL: BIONICLE 0x600108
static BITFLAG VulnerabilityBits[] = {
    // STRING: BIONICLE 0x5c9b1c
    {0, "Red Vulnerable"},
    // STRING: BIONICLE 0x5c9b0c
    {1, "Blue Vulnerable"},
    // STRING: BIONICLE 0x5c9af8
    {2, "green Vulnerable"},
    // STRING: BIONICLE 0x5c9ae4
    {3, "White Vulnerable"},
    // STRING: BIONICLE 0x5c9ad0
    {4, "Brown Vulnerable"},
    // STRING: BIONICLE 0x5c9abc
    {5, "Black Vulnerable"},
    // STRING: BIONICLE 0x5c9ab4
    {6, "Generic"},
    {7, "Splash"},
    // STRING: BIONICLE 0x5c9aa4
    {8, "NotAi"},
    // STRING: BIONICLE 0x5c9a98
    {9, "NotPlayer"},
    // STRING: BIONICLE 0x5c9a88
    {10, "NotShootable"},
    // STRING: BIONICLE 0x5c9a80
    {11, "Lego"},
    {-1, 0}};

/* The members' bits, for EdBitToggleControl. */
// GLOBAL: BIONICLE 0x600170
static BITFLAG ShootAttribBits[] = {
    // STRING: BIONICLE 0x5c9a70
    {8, "InitialActive"},
    // STRING: BIONICLE 0x5c9a64
    {9, "Targetable"},
    // STRING: BIONICLE 0x5c9a58
    {10, "NotLockable"},
    // STRING: BIONICLE 0x5c9a50
    {11, "Vortex"},
    // STRING: BIONICLE 0x5c9a44
    {12, "SmartBomb"},
    // STRING: BIONICLE 0x5c9a30
    {13, "UseCollRadiusVec"},
    // STRING: BIONICLE 0x5c9a28
    {14, "Grow"},
    {-1, 0}};

/* Registers the shootable with the editor and describes its members: each member is an EdRef
 * with the control that edits it, allocated from the editor's memory. */
// FUNCTION: BIONICLE 0x42c8a0
void InitEditorClasses() {
    VARIPTR &ptr = *((MemoryBuffer *)&BigBuffer)->MemPtr;
    EdClass *c;

    DynoEditorInitialise(*DAT_0064ecd0, *(VARIPTR *)&DAT_0064eccc);
    EdShootable dummy;

    // STRING: BIONICLE 0x5c9e74
    c = theRegistary.RegisterClass("Shootable", &edShootableHelper, 8);

    c->AddType(new (ptr) EdRef(
        "VuVec",
        "Pos",
        (int)offsetof(EdShootable, EditorPos), 0, 1, new (ptr) EdVectorControl));

    c->AddType(new (ptr) EdRef(
        // STRING: BIONICLE 0x5c9e58
        "String*",
        "Name",
        (int)offsetof(EdShootable, Name), 0x20, 4, new (ptr) EdStringControl));

    c->AddType(new (ptr) EdRef(
        "String*",
        // STRING: BIONICLE 0x5c9e4c
        "Detonate",
        (int)offsetof(EdShootable, DetonatePartName), 0x20, 0, new (ptr) EdPartControl));

    c->AddType(new (ptr) EdRef(
        "String*",
        "Action",
        (int)offsetof(EdShootable, ActionName), 0x20, 0, new (ptr) EdControl));

    c->AddType(new (ptr) EdRef(
        "String*",
        // STRING: BIONICLE 0x5c9e3c
        "Effect",
        (int)offsetof(EdShootable, EffectName), 0x20, 0, new (ptr) EdEffectControl));

    c->AddType(new (ptr) EdRef(
        "String*",
        // STRING: BIONICLE 0x5c9e30
        "Cutscene",
        (int)offsetof(EdShootable, CutsceneName), 0x20, 0, new (ptr) EdCutSceneControl));

    c->AddType(new (ptr) EdRef(
        "String*",
        "Message",
        (int)offsetof(EdShootable, MessageName), 0x20, 0, new (ptr) EdMessageControl));

    c->AddType(new (ptr) EdRef(
        "Float",
        // STRING: BIONICLE 0x5c9e1c
        "Message Val",
        (int)offsetof(EdShootable, MessageVal), 0, 0, new (ptr) EdFloatControl(0, 100)));

    c->AddType(new (ptr) EdRef(
        "String*",
        // STRING: BIONICLE 0x5c9e08
        "InvMessage",
        (int)offsetof(EdShootable, InvMessageName), 0x20, 0, new (ptr) EdMessageControl));

    c->AddType(new (ptr) EdRef(
        "Float",
        // STRING: BIONICLE 0x5c9df8
        "Inv Message Val",
        (int)offsetof(EdShootable, InvMessageVal), 0, 0, new (ptr) EdFloatControl(0, 100)));

    c->AddType(new (ptr) EdRef(
        "Float",
        // STRING: BIONICLE 0x5c9de4
        "Max Target Range",
        (int)offsetof(EdShootable, MaxTargetRange), 0, 0, new (ptr) EdFloatControl(0, 300)));

    c->AddType(new (ptr) EdRef(
        "String*",
        // STRING: BIONICLE 0x5c9dd8
        "ForceField",
        (int)offsetof(EdShootable, ForceFieldName), 0x20, 0, new (ptr) EdControl));

    c->AddType(new (ptr) EdRef(
        "Int",
        // STRING: BIONICLE 0x5c9dcc
        "MinPickups",
        (int)offsetof(EdShootable, MinLegoPickups), 0, 0, new (ptr) EdIntControl(0, 100)));

    c->AddType(new (ptr) EdRef(
        "Int",
        // STRING: BIONICLE 0x5c9dbc
        "MaxPickups",
        (int)offsetof(EdShootable, MaxLegoPickups), 0, 0, new (ptr) EdIntControl(0, 100)));

    c->AddType(new (ptr) EdRef(
        "Int",
        // STRING: BIONICLE 0x5c9dac
        "NotVulnerable",
        (int)offsetof(EdShootable, NotVulnerable), 0, 0, new (ptr) EdIntControl(0, 1)));

    c->AddType(new (ptr) EdRef(
        "Int",
        // STRING: BIONICLE 0x5c9da0
        "InitialHits",
        (int)offsetof(EdShootable, InitialHits), 0, 0, new (ptr) EdIntControl(0, 1000)));

    c->AddType(new (ptr) EdRef(
        "Float",
        // STRING: BIONICLE 0x5c9d8c
        "HealthPickupChance",
        (int)offsetof(EdShootable, HealthPickupChance), 0, 0, new (ptr) EdFloatControl(0, 1000)));

    c->AddType(new (ptr) EdRef(
        "String*",
        // STRING: BIONICLE 0x5c9d7c
        "SpecialObject0",
        (int)offsetof(EdShootable, Objs[0].Name), 0x20, 0, new (ptr) EdObjectNameControl));

    c->AddType(new (ptr) EdRef(
        "String*",
        // STRING: BIONICLE 0x5c9d6c
        "SpecialObject1",
        (int)offsetof(EdShootable, Objs[1].Name), 0x20, 0, new (ptr) EdSpecialObjectNameControl));

    c->AddType(new (ptr) EdRef(
        "String*",
        // STRING: BIONICLE 0x5c9d5c
        "SpecialObject2",
        (int)offsetof(EdShootable, Objs[2].Name), 0x20, 0, new (ptr) EdSpecialObjectNameControl));

    c->AddType(new (ptr) EdRef(
        "String*",
        // STRING: BIONICLE 0x5c9d4c
        "SpecialObject3",
        (int)offsetof(EdShootable, Objs[3].Name), 0x20, 0, new (ptr) EdSpecialObjectNameControl));

    c->AddType(new (ptr) EdRef(
        "String*",
        // STRING: BIONICLE 0x5c9d3c
        "SpecialObject4",
        (int)offsetof(EdShootable, Objs[4].Name), 0x20, 0, new (ptr) EdSpecialObjectNameControl));

    c->AddType(new (ptr) EdRef(
        "String*",
        // STRING: BIONICLE 0x5c9d2c
        "SpecialObject5",
        (int)offsetof(EdShootable, Objs[5].Name), 0x20, 0, new (ptr) EdSpecialObjectNameControl));

    c->AddType(new (ptr) EdRef(
        "String*",
        // STRING: BIONICLE 0x5c9d1c
        "SpecialObject6",
        (int)offsetof(EdShootable, Objs[6].Name), 0x20, 0, new (ptr) EdSpecialObjectNameControl));

    c->AddType(new (ptr) EdRef(
        "String*",
        // STRING: BIONICLE 0x5c9d0c
        "SpecialObject7",
        (int)offsetof(EdShootable, Objs[7].Name), 0x20, 0, new (ptr) EdSpecialObjectNameControl));

    c->AddType(new (ptr) EdRef(
        "Int",
        // STRING: BIONICLE 0x5c9d00
        "BlastDamage",
        (int)offsetof(EdShootable, BlastDamage), 0, 0, new (ptr) EdIntControl(0, 1000)));

    c->AddType(new (ptr) EdRef(
        "Float",
        // STRING: BIONICLE 0x5c9cf4
        "BlastRadius",
        (int)offsetof(EdShootable, BlastRadius), 0, 0, new (ptr) EdFloatControl(0, 1000)));

    c->AddType(new (ptr) EdRef(
        "Float",
        // STRING: BIONICLE 0x5c9ce4
        "Wobble Scale",
        (int)offsetof(EdShootable, WobbleScale), 0, 0, new (ptr) EdFloatControl(0, 1000)));

    c->AddType(new (ptr) EdRef(
        "Float",
        // STRING: BIONICLE 0x5c9cd0
        "Collision Radius",
        (int)offsetof(EdShootable, CollRadius), 0, 2, new (ptr) EdFloatControl(0, 50)));

    c->AddType(new (ptr) EdRef(
        "Float",
        // STRING: BIONICLE 0x5c9cbc
        "ColRadius Y Scale",
        (int)offsetof(EdShootable, CollRadiusYScale), 0, 16, new (ptr) EdFloatControl(0, 50)));

    c->AddType(new (ptr) EdRef(
        "Float",
        // STRING: BIONICLE 0x5c9cac
        "Colision Vec X",
        (int)offsetof(EdShootable, CollRadiusVec.x), 0, 0, new (ptr) EdFloatControl(0, 50)));

    c->AddType(new (ptr) EdRef(
        "Float",
        // STRING: BIONICLE 0x5c9c9c
        "Colision Vec Y",
        (int)offsetof(EdShootable, CollRadiusVec.y), 0, 0, new (ptr) EdFloatControl(0, 50)));

    c->AddType(new (ptr) EdRef(
        "Float",
        // STRING: BIONICLE 0x5c9c8c
        "Colision Vec Z",
        (int)offsetof(EdShootable, CollRadiusVec.z), 0, 0, new (ptr) EdFloatControl(0, 50)));

    c->AddType(new (ptr) EdRef(
        "Int",
        // STRING: BIONICLE 0x5c9c7c
        "ShootAttribs",
        (int)offsetof(EdShootable, bits), 0, 0, new (ptr) EdBitToggleControl(ShootAttribBits)));

    c->AddType(new (ptr) EdRef(
        "Int",
        // STRING: BIONICLE 0x5c9c6c
        "Vulnerability",
        (int)offsetof(EdShootable, Vulnerable), 0, 0, new (ptr) EdBitToggleControl(VulnerabilityBits)));

}

#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ != 4
/* edshootable.h's EDSHOOTABLE_POS (SHOOTABLEINIT is EdShootable's first base) */
VuVec *bh_edshootable_pos(void *init) {
    return &((EdShootable *)(SHOOTABLEINIT *)init)->EditorPos;
}
#endif
