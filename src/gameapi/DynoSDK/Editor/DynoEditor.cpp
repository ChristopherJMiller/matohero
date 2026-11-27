#include "DynoEditor.h"
#include "Engine/DynoScene.h"
#include "edlevel/edcontrol.h"
#include "edlevel/edclass.h"

extern "C" {
#include "nustring.h"
#include "numtx.h"
}

/* guimaker.h can't be included with the editor's headers (both define CStack): only the
 * empty function the linker folded the PC's empty `ret 4` calls into (src/stubs/0x5292e0.cpp). */
struct GUIMaker {
    void DataSetLoaded(int set);
};

/* The base's destructor as the original's header defines it: inline here, so ~Rigid inlines it
 * (game/editor.cpp has the out-of-line copy). */
__inline EditorObject::~EditorObject() {
}

/* The rigid bodies' editor class (PS2: gameapi/DynoSDK/Editor/DynoEditor.cpp). */

/* RigidBody's flag byte as the original reads it (a byte load, not RigidBody.h's short). */
struct BodyFlags {
    unsigned char Pinned : 1;
    unsigned char InScene : 1;
    unsigned char Sleeping : 1;
    unsigned char KeyFramed : 1;
    unsigned char Hibernating : 1;
};

/* The editor's description of a Rigid's members: Offset is not an offset but which member
 * (0 Pos, 1 Mass, 2 Object, 3 Hibenate, 4 Radius, 5 Name). PS2 names. */
// VTABLE: BIONICLE 0x5f0db0
struct EdRefRigid : EdRef {
    __inline EdRefRigid(char *TYPE, char *NAME, int OFFSET, int SIZE, int FLAGS, EdControl *CONTROL)
        : EdRef(TYPE, NAME, OFFSET, SIZE, FLAGS, CONTROL) {
    }
    virtual void GetMemberData(void *Object, int TypeId, void *Data, int DataSize);
    virtual void SetMemberData(void *Object, int TypeId, void *Data, int DataSize);
};

/* Reads one member of a Rigid. */
// FUNCTION: BIONICLE 0x59e370
void EdRefRigid::GetMemberData(void *Object, int TypeId, void *Data, int DataSize) {
    RigidBody *body;
    char *name;

    /* An empty function folded into 0x5292e0 (see src/stubs/0x5292e0.cpp). */
    ((GUIMaker *)this)->DataSetLoaded(TypeId);
    switch (Offset) {
    case 0:
        *(VuMtx *)Data = ((Rigid *)Object)->Mtx;
        break;
    case 1:
        *(float *)Data = ((Rigid *)Object)->Body->MyRigidMass->GetMass();
        break;
    case 2:
        if (((Rigid *)Object)->Body->MySpecial) {
            *(NUHSPECIAL *)Data = ((Rigid *)Object)->Body->MySpecial->Handle;
        } else {
            NuSpecialClear((NUHSPECIAL *)Data);
        }
        break;
    case 3:
        *(int *)Data = ((BodyFlags *)((char *)((Rigid *)Object)->Body + 0x1e))->Hibernating;
        break;
    case 4:
        *(float *)Data = ((Rigid *)Object)->GetRadius();
        break;
    case 5:
        name = ((Rigid *)Object)->GetName();
        if (name) {
            NuStrNCpy((char *)Data, name, DataSize);
        } else {
            /* The string at 0x5c9bac (game/editor.cpp). */
            NuStrNCpy((char *)Data, "No Name", DataSize);
        }
        break;
    }
}

/* Changes one member of a Rigid. */
// FUNCTION: BIONICLE 0x59e480
void EdRefRigid::SetMemberData(void *Object, int TypeId, void *Data, int DataSize) {
    Geom *G;

    /* An empty function folded into 0x5292e0 (see src/stubs/0x5292e0.cpp). */
    ((GUIMaker *)this)->DataSetLoaded(TypeId);
    switch (Offset) {
    case 0:
        ((Rigid *)Object)->Mtx = *(VuMtx *)Data;
        ((Rigid *)Object)->Body->SetTransform(*(VuMtx *)Data);
        break;
    case 1:
        ((Rigid *)Object)->Body->MyRigidMass->SetMass(*(float *)Data);
        break;
    case 2:
        ((Rigid *)Object)->Body->SetSpecial(*(NUHSPECIAL *)Data, true);
        ((Rigid *)Object)->Body->SetTransform(((Rigid *)Object)->Mtx);
        G = ((Rigid *)Object)->Body->Geometry;
        if (G->Type == BOX) {
            VuVec vMin;
            VuVec vMax;

            NuSpecialGetBounds((NUHSPECIAL *)Data, (NUVEC *)&vMin, (NUVEC *)&vMax);
            vMax.w = 1.0f;
            vMin.w = 1.0f;
            ((BoxGeom *)G)->InitBox(vMax);
        }
        if (G->Type == SPHERE) {
            VuVec Cntr;
            float Radius;

            NuSpecialGetRadius((NUHSPECIAL *)Data, (NUVEC *)&Cntr, &Radius);
            ((SphereGeom *)G)->InitSphere(Radius);
        }
        break;
    case 3:
        if (*(int *)Data) {
            ((Rigid *)Object)->Body->Hibernate();
        } else {
            ((Rigid *)Object)->Body->WakeUp();
        }
        break;
    }
}

/* The Rigid's name: its special's. */
// FUNCTION: BIONICLE 0x59e150
char *Rigid::GetName() {
    char *Name = NULL;
    SpecialObj *special = Body->MySpecial;

    if (special) {
        if (NuSpecialExistsFn(&special->Handle)) {
            Name = NuSpecialGetName(&special->Handle);
        }
    }
    return Name;
}

// FUNCTION: BIONICLE 0x59e190
float Rigid::GetRadius() {
    float Radius = 1.0f;
    NUVEC cntr;
    SpecialObj *special = Body->MySpecial;

    if (special) {
        if (NuSpecialExistsFn(&special->Handle)) {
            NuSpecialGetRadius(&special->Handle, &cntr, &Radius);
        }
    }
    return Radius;
}

/* The matrix is the Rigid's own: the body's follows it. (The linker folded GetMatrix into
 * RigidBody::GetTransform, 0x59b2d0.) */
NUMTX *Rigid::GetMatrix() {
    return (NUMTX *)&Mtx;
}

// FUNCTION: BIONICLE 0x59e1e0
void Rigid::SetMatrix(NUMTX *mtx) {
    Mtx = *(VuMtx *)mtx;
}

// FUNCTION: BIONICLE 0x59e200
NUMTX *Rigid::GetDrawMatrix() {
    return (NUMTX *)&Body->GetTransform();
}

// FUNCTION: BIONICLE 0x59e210
void Rigid::SetDrawMatrix(NUMTX *mtx) {
    Body->SetTransform(*(VuMtx *)mtx);
}

// FUNCTION: BIONICLE 0x59e220
NUVEC *Rigid::GetPosition() {
    return (NUVEC *)&Mtx.m[3][0];
}

// FUNCTION: BIONICLE 0x59e230
void Rigid::SetPosition(NUVEC *pos) {
    float *p = (float *)pos;

    Mtx.m[3][0] = p[0];
    Mtx.m[3][1] = p[1];
    Mtx.m[3][2] = p[2];
    *(volatile float *)&Mtx.m[3][3] = p[3];
    Mtx.m[3][3] = 1.0f;
}

// FUNCTION: BIONICLE 0x59e260
NUVEC *Rigid::GetDrawPosition() {
    return (NUVEC *)&Body->GetTransform().m[3][0];
}

// FUNCTION: BIONICLE 0x59e270
void Rigid::SetDrawPosition(NUVEC *pos) {
    Body->GetTransform();
}

// SYNTHETIC: BIONICLE 0x59eae0
// Rigid::`scalar deleting destructor'

// FUNCTION: BIONICLE 0x59e900
Rigid::Rigid() {
    VuVec extents;

    Type = 3;
    extents.Set(0.5f, 0.5f, 0.5f);
    Body = DynoScene::CreateBox(10.0f, extents);
    Mtx = *(VuMtx *)&numtx_identity;
}

// FUNCTION: BIONICLE 0x59e9a0
Rigid::~Rigid() {
    if (Body) {
        delete Body;
    }
}

// TEMPLATE: BIONICLE 0x59e8e0
// DynoMem<Rigid>::operator delete

/* The editor's list of Rigids: the scene manager's pool of rigid bodies. */

// FUNCTION: BIONICLE 0x59e280
int RigidHelper::GetNumObjects() {
    return Count;
}

// FUNCTION: BIONICLE 0x59e290
void *RigidHelper::GetNextObject(void *Object) {
    if (Object == NULL) {
        return Head;
    }
    return ((Rigid *)Object)->Next;
}

// FUNCTION: BIONICLE 0x59e2b0
void RigidHelper::Render(void *Object, int Selected) {
    Rigid *r = (Rigid *)Object;

    r->Body->RenderGeoms();
    r->Body->RenderSpecial();
}

/* Puts the bodies back in the scene, where the editor's matrices say. */
// FUNCTION: BIONICLE 0x59e2d0
void RigidHelper::AddAll() {
    Rigid *r;

    if (Scene) {
        for (r = Head; r; r = r->Next) {
            if (!r->Body->InScene) {
                r->Body->SetTransform(r->Mtx);
                Scene->AddBody(r->Body);
            }
        }
    }
}

__inline void RigidHelper::RemoveAll() {
    Rigid *r;

    if (Scene) {
        for (r = Head; r; r = r->Next) {
            if (r->Body->InScene) {
                Scene->RemoveBody(r->Body);
            }
        }
    }
}

__inline void RigidHelper::ResetAll() {
    Rigid *r;

    for (r = Head; r; r = r->Next) {
        r->Body->Reset();
        r->Body->SetTransform(r->Mtx);
    }
}

// FUNCTION: BIONICLE 0x59e310
void RigidHelper::Reset() {
    RemoveAll();
    ResetAll();
    AddAll();
}

// FUNCTION: BIONICLE 0x59ea00
void RigidHelper::DestroyObject(void *Object) {
    Rigid *r = (Rigid *)Object;

    if (r) {
        if (r->Next) {
            r->Next->Previous = r->Previous;
        }
        if (r->Previous) {
            r->Previous->Next = r->Next;
        } else {
            Head = r->Next;
        }
        r->Next = NULL;
        r->Previous = NULL;
    }
    Count--;
}

// FUNCTION: BIONICLE 0x59ea40
void RigidHelper::EnterEditor() {
    Reset();
    RemoveAll();
}

// FUNCTION: BIONICLE 0x59ea80
void RigidHelper::ExitEditor() {
    AddAll();
}

/* Forgets the list of bodies (the PS2's ClearAll; pc-names.csv has it as SetDynoScene). */
// FUNCTION: BIONICLE 0x59ea90
void RigidHelper::ClearAll() {
    Head = NULL;
    Count = 0;
}

// SYNTHETIC: BIONICLE 0x59eac0
// RigidHelper::`scalar deleting destructor'

// FUNCTION: BIONICLE 0x59eb10
void *RigidHelper::CreateObject() {
    Rigid *r = new Rigid;

    if (r) {
        r->Next = Head;
        r->Previous = NULL;
        if (Head) {
            Head->Previous = r;
        }
        Head = r;
    }
    Count++;
    return r;
}

/* Registers the Rigid class: its members, the class the PS2 editor's files call EdRigidBody,
 * and the helper that walks the Rigids. */
// FUNCTION: BIONICLE 0x59e5b0
void DynoEditorInitialise(VARIPTR &ptr, VARIPTR &end) {
    EdClass *c;

    // STRING: BIONICLE 0x5f0dec
    c = theRegistary.RegisterClass("Rigid", &theRigidHelper, 0x8000000);
    // STRING: BIONICLE 0x5f0de0
    theRegistary.AddMapping("EdRigidBody", "Rigid");

    c->AddType(new (ptr) EdRefRigid("VuMtx", "Pos", 0, 0, 1, new (ptr) EdMatrixControl));
    c->AddType(new (ptr) EdRefRigid(
        "Float",
        // STRING: BIONICLE 0x5f0dd8
        "Mass", 1, 0, 0, new (ptr) EdFloatControl(0, 100)));
    c->AddType(new (ptr) EdRefRigid("NuHSpecial", "Object", 2, 0, 0, new (ptr) EdSpecialObjectControl));
    c->AddType(new (ptr) EdRefRigid(
        "Int",
        // STRING: BIONICLE 0x5f0dcc
        "Hibenate", 3, 0, 0, new (ptr) EdIntControl(0, 1)));
    c->AddType(new (ptr) EdRefRigid("Float", "Radius", 4, 0, 0x10000002, NULL));
    c->AddType(new (ptr) EdRefRigid("String", "Name", 5, 0x20, 0x10000004, NULL));

    // STRING: BIONICLE 0x5f0dbc
    theEditorObjectHelper.AddObjectType("Editor Rigid", &theRigidHelper);
}
