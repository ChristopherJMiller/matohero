#include "edclass.h"

#include <stdio.h>

extern "C" {
#include "folded.h"
#include "nufloat.h"
#include "nustring.h"
#include "edtools/edcam.h"
}

/* The class editor (gameapi/edlevel/edclass.cpp on the PS2): the editor for the objects of
 * the classes registered in theRegistary. */

// GLOBAL: BIONICLE 0x968a04
ClassEditor theClassEditor;

// FUNCTION: BIONICLE 0x535290
int ClassObject::GetAttributeData(int Attr, int TypeId, void *Data, int DataSize) {
    return Class->GetAttributeData(Object, Attr, TypeId, Data, DataSize);
}

// FUNCTION: BIONICLE 0x535c80
void ClassEditor::Initialise(VARIPTR &mem, VARIPTR &end, int editmode) {
    theRegistary.Initialise(mem, end, 32, 32, 10);
    theRegistary.RegisterBaseTypes();
    Tools.Append(&theCursorTool);
    Tools.Append(&theSplineTool);
    CurrentTool = &theCursorTool;
}

// FUNCTION: BIONICLE 0x5352f0
void ClassEditor::Enter() {
    int i;

    for (i = 0; i < theRegistary.NumClasses; i++) {
        theRegistary.Classes[i].Iface->EnterEditor();
    }
}

// FUNCTION: BIONICLE 0x535320
void ClassEditor::Process(EdInputContext &Input) {
    if (Menu) {
        theLevelEditor.edCursorActive = 0;
        theLevelEditor.MenuEnabled = 0;
        ((void (*)(NUFNT *))NuEmptyFolded)(EdLevelFnt);
        ((void (*)(int, int))NuEmptyFolded)(EdLevelFntScale, EdLevelFntScale);
        eduiMenuProcess(Menu, Input.Frametime, Input.Pad);
        Input.Remove(0x5050);
    }
    if (!Menu) {
        theLevelEditor.MenuEnabled = theLevelEditor.edCursorActive = 1;
        if (CurrentTool) {
            CurrentTool->Process(Input);
        }
        if (SelectedObject.Object) {
            theRegistary.ClassIFaceProcess(SelectedObject.Class, SelectedObject.Object);
        }
    }
}

// FUNCTION: BIONICLE 0x5353c0
int ClassEditor::FindNearestObject(VuVec &Origin, ClassObject &ObjectHndl, int RadiusCheck) {
    EdClass *Class;
    EdClass *NearestClass;
    EdMember Member;
    VuVec Pos;
    VuVec dv;
    void *Object;
    void *NearestObject;
    int ClassId;
    float NearestDist2;
    float Dist;
    float Radius;
    float fMagSqr;

    NearestClass = 0;
    NearestObject = 0;
    NearestDist2 = 3.4028235e38f;
    for (ClassId = 0; ClassId < theRegistary.NumClasses; ClassId++) {
        Class = &theRegistary.Classes[ClassId];
        if (Class->Attributes & EDCLASS_POSITION) {
            Object = Class->Iface->GetNextObject(0);
            while (Object) {
                if (Class->FindMember(&Member, Object, 1, 1)) {
                    Member.Ref->GetAttributeData(Member.Object, 1, EdType_VuVec, &Pos, 0);
                    dv.x = Pos.x - Origin.x;
                    dv.y = Pos.y - Origin.y;
                    dv.z = Pos.z - Origin.z;
                    fMagSqr = dv.y * dv.y + (dv.z * dv.z + dv.x * dv.x);
                    if (fMagSqr < NearestDist2) {
                        NearestDist2 = fMagSqr;
                        NearestObject = Object;
                        NearestClass = Class;
                    }
                }
                Object = Class->Iface->GetNextObject(Object);
            }
        }
    }
    if (NearestObject) {
        if (RadiusCheck) {
            Dist = NuFsqrt(NearestDist2);
            Radius = 1.0f;
            if (NearestClass->Attributes & EDCLASS_RADIUS) {
                if (NearestClass->FindMember(&Member, NearestObject, 2, 1)) {
                    Member.Ref->GetAttributeData(Member.Object, 2, EdType_Float, &Radius, 0);
                }
            }
            if (Dist > Radius) {
                goto fail;
            }
        }
        ObjectHndl.Set(NearestClass, NearestObject);
        return 1;
    }
fail:
    ObjectHndl.Clear();
    return 0;
}

// FUNCTION: BIONICLE 0x5355a0
int ClassEditor::FindNearbyObject(VuVec &Origin, ClassObject &ObjectHndl, ClassObject &CurrentHndl, int RadiusCheck) {
    EdClass *Class;
    EdClass *NearestClass[5];
    EdMember Member;
    VuVec Pos;
    VuVec dv;
    void *Object;
    int ClassId;
    int i;
    int objNum;
    float Radius;
    float fMagSqr;
    void *nearObjects[5];

    for (i = 0; 5 > i; i++) {
        nearObjects[i] = 0;
        NearestClass[i] = 0;
    }
    objNum = 0;
    for (ClassId = 0; ClassId < theRegistary.NumClasses; ClassId++) {
        Class = &theRegistary.Classes[ClassId];
        if (Class->Attributes & EDCLASS_POSITION) {
            Object = Class->Iface->GetNextObject(0);
            while (Object) {
                if (Class->FindMember(&Member, Object, 1, 1)) {
                    Member.Ref->GetAttributeData(Member.Object, 1, EdType_VuVec, &Pos, 0);
                    dv.x = Pos.x - Origin.x;
                    dv.y = Pos.y - Origin.y;
                    dv.z = Pos.z - Origin.z;
                    Radius = 1.0f;
                    fMagSqr = dv.z * dv.z + dv.x * dv.x + dv.y * dv.y;
                    if (Class->FindMember(&Member, Object, 2, 1)) {
                        Member.Ref->GetAttributeData(Member.Object, 2, EdType_Float, &Radius, 0);
                    }
                    if (fMagSqr < Radius * Radius && objNum < 5) {
                        nearObjects[objNum] = Object;
                        NearestClass[objNum] = Class;
                        objNum++;
                    }
                }
                Object = Class->Iface->GetNextObject(Object);
            }
        }
    }
    if (!nearObjects[0]) {
        return 0;
    }
    for (i = 0; i <= objNum; i++) {
        if (nearObjects[i] == CurrentHndl.Object) {
            if (i < objNum - 1) {
                ObjectHndl.Class = NearestClass[i + 1];
                ObjectHndl.Object = nearObjects[i + 1];
                return 1;
            }
            break;
        }
    }
    ObjectHndl.Object = nearObjects[0];
    ObjectHndl.Class = NearestClass[0];
    return 1;
}

// FUNCTION: BIONICLE 0x5357a0
void ClassEditor::DrawObjectSphere(ClassObject &ObjectHndl, int col) {
    VuVec Pos;
    float Radius;
    float YScale;
    EdMember Member;
    int TypeId;

    if (ObjectHndl.Object) {
        TypeId = EdType_VuVec;
        if (ObjectHndl.Class->FindMember(&Member, ObjectHndl.Object, 1, 1)) {
            if (Member.GetAttributeData(1, TypeId, &Pos, 0)) {
                if (!ObjectHndl.GetAttributeData(2, EdType_Float, &Radius, 0)) {
                    Radius = 1.0f;
                }
                if (!ObjectHndl.GetAttributeData(0x10, EdType_Float, &YScale, 0)) {
                    YScale = 1.0f;
                }
                EdDrawSphere(Pos, Radius, YScale, col);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x535860
void ClassEditor::InitialiseObject(ClassObject &ObjectHndl) {
    EdMember Member;
    char name[128];

    if (ObjectHndl.Class->FindMember(&Member, ObjectHndl.Object, 4, 1)) {
        // STRING: BIONICLE 0x5ca928
        sprintf(name, "%s%d", ObjectHndl.Class->Name, ObjectHndl.Class->Iface->GetNumObjects());
        Member.Ref->SetAttributeData(Member.Object, 4, EdType_String, name, 0);
    }
    if (ObjectHndl.Class->FindMember(&Member, ObjectHndl.Object, 1, 1)) {
        Member.Ref->SetAttributeData(Member.Object, 1, EdType_VuVec, &theLevelEditor.edCursorPos, 0);
    }
}

// FUNCTION: BIONICLE 0x535920
void ClassEditor::cbDestroyMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDetach(menu);
    eduiMenuDestroy(menu);
    if (menu == theClassEditor.Menu) {
        theClassEditor.Menu = 0;
    }
}

// FUNCTION: BIONICLE 0x535950
void ClassEditor::cbDestroyObject(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (item->uval && theClassEditor.MenuObject.Object) {
        if (theClassEditor.MenuObject.Object == theClassEditor.NearestObject.Object) {
            theClassEditor.NearestObject.Class = 0;
            theClassEditor.NearestObject.Object = 0;
        }
        if (theClassEditor.MenuObject.Object == theClassEditor.SelectedObject.Object) {
            theClassEditor.SelectedObject.Class = 0;
            theClassEditor.SelectedObject.Object = 0;
        }
        theClassEditor.MenuObject.Class->Iface->DestroyObject(theClassEditor.MenuObject.Object);
        theClassEditor.MenuObject.Class = 0;
        theClassEditor.MenuObject.Object = 0;
    }
    eduiMenuDetach(menu);
    eduiMenuDestroy(menu);
    if (menu == theClassEditor.Menu) {
        theClassEditor.Menu = 0;
    }
}

// FUNCTION: BIONICLE 0x5359d0
void ClassEditor::DestroyObject(ClassObject &ObjectHndl) {
    char name[128];
    char text[128];
    EDUIMENU *submenu;
    EdMember Member;

    if (ObjectHndl.Object) {
        MenuObject = ObjectHndl;
        if (ObjectHndl.Class->GetAttributeData(ObjectHndl.Object, 4, EdType_String, name, 0x80)) {
            sprintf(text,
                // STRING: BIONICLE 0x5dfe94
                "Destroy Object : %s", name);
        } else {
            NuStrCat(text,
                // STRING: BIONICLE 0x5dfe78
                "Destroy Object : no name");
        }
        submenu = eduiMenuCreate(0xa0, 0x32, 300, 0x32, EdLevelFnt, cbDestroyMenu, text);
        if (submenu) {
            eduiMenuAddItem(submenu, eduiItemSelCreate(1, &EdLevelAttr, 0, 0, cbDestroyObject, "Yes"));
            eduiMenuAddItem(submenu, eduiItemSelCreate(0, &EdLevelAttr, 0, 0, cbDestroyObject, "No"));
            eduiMenuFitWidth(submenu, 5);
            Menu = submenu;
        }
    }
}

// FUNCTION: BIONICLE 0x535b10
void ClassEditor::cbEdClassSelectInstance(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EdMember Member;
    VuVec Pos;
    int TypeId;

    theClassEditor.MenuObject.Object = (void *)item->uval;
    if (theClassEditor.MenuObject.Object) {
        TypeId = EdType_VuVec;
        theClassEditor.SelectedObject = theClassEditor.MenuObject;
        if (theClassEditor.MenuObject.Class->FindMember(&Member, theClassEditor.MenuObject.Object, 1, 1)) {
            if (Member.GetAttributeData(1, TypeId, &Pos, 0)) {
                theLevelEditor.edCursorPos = Pos;
                edcamSetPos((NUVEC *)&theLevelEditor.edCursorPos);
            }
        }
        theLevelEditor.CloseMenu();
    }
}

// FUNCTION: BIONICLE 0x535bc0
void ClassEditor::cbEdClassSelectTool(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (item->uval) {
        theClassEditor.CurrentTool = (EdTool *)item->uval;
    }
    eduiMenuDetach(menu);
    eduiMenuDestroy(menu);
}

// FUNCTION: BIONICLE 0x535bf0
EdRegistary *CreateObject_EdRegistary(MemoryBuffer *Memory) {
    EdRegistary *obj;
    EdRegistary *Mem;

    obj = 0;
    if (sizeof(EdRegistary) < Memory->MemEnd->intaddr - Memory->MemPtr->intaddr) {
        Memory->MemPtr->intaddr = (Memory->MemPtr->intaddr + 15) & ~15;
        Mem = (EdRegistary *)Memory->MemPtr->voidptr;
        Memory->MemPtr->intaddr += sizeof(EdRegistary);
        memset(Mem, 0, sizeof(EdRegistary));
        Memory->Allocated += sizeof(EdRegistary);
        Memory->Remaining -= sizeof(EdRegistary);
        if (Mem) {
            memset(Mem, 0, sizeof(EdRegistary));
            obj = Mem;
        }
    }
    return obj;
}

// FUNCTION: BIONICLE 0x535d10
void ClassEditor::Serialise(EdStream &Stream) {
    EdRegistary *FileRegistary;

    if (Stream.Direction == 2) {
        theRegistary.Serialise(Stream);
        theRegistary.SerialiseObjects(Stream, 0);
    }
    if (Stream.Direction == 1) {
        FileRegistary = CreateObject_EdRegistary(Stream.TempMem);
        FileRegistary->Initialise(*Stream.TempMem->MemPtr, *Stream.TempMem->MemEnd, 50, 50, 10);
        FileRegistary->Serialise(Stream);
        theRegistary.SerialiseObjects(Stream, FileRegistary);
    }
}

// FUNCTION: BIONICLE 0x535d80
void ClassEditor::Render() {
    ClassObject ObjectHndl;
    EdClass *Class;
    void *Object;
    int i;

    ObjectHndl.Class = 0;
    ObjectHndl.Object = 0;
    if (CurrentTool) {
        CurrentTool->Render();
    }
    if (NearestObject.Object) {
        DrawObjectSphere(NearestObject, 0x80808080);
    }
    if (SelectedObject.Object) {
        DrawObjectSphere(SelectedObject, 0x80800000);
        theRegistary.ClassIFaceRender(SelectedObject.Class, SelectedObject.Object, 1);
    }
    for (i = 0; i < theRegistary.NumClasses; i++) {
        Class = theRegistary.GetClass(i);
        ObjectHndl.Class = Class;
        if (Class->Attributes & EDCLASS_RENDER) {
            for (Object = Class->Iface->GetNextObject(0); Object; Object = Class->Iface->GetNextObject(Object)) {
                if (Object != SelectedObject.Object) {
                    theRegistary.ClassIFaceRender(Class, Object, 0);
                }
            }
        }
        if (Class->Attributes & EDCLASS_SPHERE) {
            for (Object = ObjectHndl.Object = Class->Iface->GetNextObject(0); Object;
                 Object = ObjectHndl.Object = Class->Iface->GetNextObject(Object)) {
                if (Object != SelectedObject.Object && Object != NearestObject.Object) {
                    DrawObjectSphere(ObjectHndl, 0x80000080);
                }
            }
        }
    }
    if (Menu) {
        eduiMenuRender(Menu);
    }
}

// FUNCTION: BIONICLE 0x535ed0
int ClassEditor::CreateObject(EdClass *Class) {
    void *obj;
    ClassObject NewObject;

    if (Class) {
        obj = Class->Iface->CreateObject();
        if (obj) {
            NewObject.Class = Class;
            NewObject.Object = obj;
            InitialiseObject(NewObject);
            SelectedObject = NewObject;
            return 1;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x535f30
int ClassEditor::CreateObject(ClassObject &Source) {
    ClassObject NewObject;

    NewObject.Class = Source.Class;
    NewObject.Object = NewObject.Class->Iface->CreateObject();
    if (NewObject.Object) {
        NewObject.Class->CopyObject(NewObject.Object, Source.Object);
        NewObject.Class->Iface->CopyConstruct(NewObject.Object, Source.Object);
        InitialiseObject(NewObject);
        SelectedObject = NewObject;
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x535fb0
void ClassEditor::cbEdClassNewInstance(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EdClass *Class;
    EDUIMENU *submenu;

    Class = theRegistary.GetClass(item->uval);
    if (Class && theClassEditor.CreateObject(Class)) {
        theLevelEditor.CloseMenu();
        return;
    }
    submenu = eduiMenuCreate(menu->x + 10, menu->y + 10, 180, 250, EdLevelFnt, cbEdLevelDestroy,
        // STRING: BIONICLE 0x5dfec4
        "New Object");
    if (submenu) {
        eduiMenuAddItem(submenu, eduiItemSelCreate(1, &EdLevelAttr, 0, 0, cbEdLevelDestroyOnSelect,
            // STRING: BIONICLE 0x5dfea8
            "Failed to create new object"));
        eduiMenuFitWidth(submenu, 5);
        eduiMenuAttach(menu, submenu);
    }
}

// FUNCTION: BIONICLE 0x536060
void ClassEditor::CreateClassInstanceList(EDUIMENU *menu, int ClassId) {
    EdClass *Class;
    EdRef *Ref;
    char name[128];
    EDUIMENU *submenu;
    void *obj;

    Class = theRegistary.GetClass(ClassId);
    MenuObject.Class = Class;
    submenu = eduiMenuCreate(menu->x + 10, menu->y + 10, 180, 250, EdLevelFnt, cbEdLevelDestroy, Class->Name);
    eduiMenuAddItem(submenu, eduiItemSelCreate(ClassId, &EdLevelAttr, 0, 0, cbEdClassNewInstance,
        // STRING: BIONICLE 0x5ccbbc
        "New"));
    Ref = Class->FindTypeRef(4, 1);
    if (Ref) {
        for (obj = Class->Iface->GetNextObject(0); obj; obj = Class->Iface->GetNextObject(obj)) {
            Ref->GetAttributeData(obj, 4, EdType_String, name, 0x80);
            eduiMenuAddItem(submenu, eduiItemSelCreate((unsigned int)obj, &EdLevelAttr, 0, 0, cbEdClassSelectInstance, name));
        }
    }
    eduiMenuFitWidth(submenu, 5);
    eduiMenuAttach(menu, submenu);
}

// FUNCTION: BIONICLE 0x536190
void ClassEditor::cbCreateClassInstanceList(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    theClassEditor.CreateClassInstanceList(menu, item->uval);
}

// FUNCTION: BIONICLE 0x5361b0
void ClassEditor::CreateClassList(EDUIMENU *menu) {
    EDUIMENU *submenu;
    int i;

    submenu = eduiMenuCreate(menu->x + 10, menu->y + 10, 180, 250, EdLevelFnt, cbEdLevelDestroy,
        // STRING: BIONICLE 0x5dfee8
        "Class List");
    if (theRegistary.NumClasses > 0) {
        for (i = 0; i < theRegistary.NumClasses; i++) {
            if (!(theRegistary.Classes[i].Attributes & EDCLASS_HIDDEN)) {
                eduiMenuAddItem(submenu, eduiItemSelCreate(i, &EdLevelAttr, 0, 0, cbCreateClassInstanceList, theRegistary.Classes[i].Name));
            }
        }
    } else {
        eduiMenuAddItem(submenu, eduiItemSelCreate(0, &EdLevelAttr, 0, 0, cbEdLevelDestroyOnSelect,
            // STRING: BIONICLE 0x5dfed0
            "No Registered Classes"));
    }
    eduiMenuFitWidth(submenu, 5);
    eduiMenuAttach(menu, submenu);
}

// FUNCTION: BIONICLE 0x536280
void ClassEditor::cbCreateClassList(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    theClassEditor.CreateClassList(menu);
}

// FUNCTION: BIONICLE 0x536290
void ClassEditor::CreateToolList(EDUIMENU *menu) {
    EDUIMENU *submenu;
    int count;
    EdTool *tool;

    submenu = eduiMenuCreate(menu->x + 10, menu->y + 10, 180, 250, EdLevelFnt, cbEdLevelDestroy,
        // STRING: BIONICLE 0x5dff08
        "Tool List");
    count = 0;
    for (tool = Tools.head; tool; tool = tool->next) {
        eduiMenuAddItem(submenu, eduiItemSelCreate((unsigned int)tool, &EdLevelAttr, 0, 0, cbEdClassSelectTool, tool->GetName()));
        count++;
    }
    if (!count) {
        eduiMenuAddItem(submenu, eduiItemSelCreate(0, &EdLevelAttr, 0, 0, cbEdLevelDestroyOnSelect,
            // STRING: BIONICLE 0x5dfef4
            "No Registered Tools"));
    }
    eduiMenuFitWidth(submenu, 5);
    eduiMenuAttach(menu, submenu);
}

// FUNCTION: BIONICLE 0x536350
void ClassEditor::cbCreateToolList(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    theClassEditor.CreateToolList(menu);
}

// FUNCTION: BIONICLE 0x536360
void ClassEditor::AddMenuItems(EDUIMENU *menu) {
    eduiMenuAddItem(menu, eduiItemSelCreate(0, &EdLevelAttr, 0, 0, cbCreateToolList,
        // STRING: BIONICLE 0x5dff20
        "Tools..."));
    eduiMenuAddItem(menu, eduiItemSelCreate(0, &EdLevelAttr, 0, 0, cbCreateClassList,
        // STRING: BIONICLE 0x5dff14
        "Objects..."));
}

// FUNCTION: BIONICLE 0x5363b0
ClassEditor::ClassEditor() {
    SelectedObject.Clear();
    NearestObject.Clear();
    MenuObject.Clear();
    Menu = 0;
}

// FUNCTION: BIONICLE 0x5363f0
char *ClassEditor::GetName() {
    // STRING: BIONICLE 0x5dff58
    return "Class Editor";
}
