#include "edclass.h"

#include <stdio.h>

extern "C" {
#include "folded.h"
#include "edtools/edui.h"
}

/* The editor's tools (gameapi/edlevel/edpropertytool.cpp on the PS2): the base class and
 * the property tool, which shows the selected object's properties as a menu of controls. */

extern EDUIMENU *edLevelActiveMenu;
extern NUFNT *EdLevelFnt;
extern int EdLevelFntScale;

/* The base tool does nothing: the defaults are the linker's shared copies of the empty
 * functions (0x48a030, 0x5292e0, 0x5af030) and of `return ""` (0x5292d0), so no addresses of
 * their own. */
void EdTool::Initialise(VARIPTR &mem, VARIPTR &end, int editmode) {
}

char *EdTool::GetName() {
    return "";
}

void EdTool::Process(EdInputContext &Input) {
}

void EdTool::Render() {
}

/* EdTool's scalar deleting destructor. */
// SYNTHETIC: BIONICLE 0x536640
// EdTool::`scalar deleting destructor'

/* The destructors of the tools derived from it (the cursor and spline tools'
 * destructors are the same code, folded). */
// SYNTHETIC: BIONICLE 0x536a30
// PropertyTool::`scalar deleting destructor'

void PropertyTool::Initialise(VARIPTR &mem, VARIPTR &end, int editmode) {
}

/* Lets the control of the menu's current item see the input. */
// FUNCTION: BIONICLE 0x536950
void PropertyTool::ProcessControls(EdInputContext &Input) {
    EdControl *ctl;

    if (PropertyMenu) {
        Input.CursorOverPropertyObject = PropertyObject.Object == theClassEditor.NearestObject.Object;
        if (PropertyMenu->curr) {
            ctl = (EdControl *)PropertyMenu->curr->uval;
            if (ctl) {
                ctl->Process(Input);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x536990
void PropertyTool::Render() {
    EdControl *ctl;

    if (PropertyMenu) {
        eduiMenuRender(PropertyMenu);
        if (PropertyMenu->curr) {
            ctl = (EdControl *)PropertyMenu->curr->uval;
            if (ctl) {
                ctl->Render();
            }
        }
    }
}

// FUNCTION: BIONICLE 0x5369c0
PropertyTool::PropertyTool() {
    PropertyObject.Clear();
    QualifiedNames = 1;
    PropertyAttr[0].acol[0] = 0x80000000;
    PropertyAttr[0].acol[1] = 0x80ff0000;
    PropertyAttr[0].bcol[0] = 0x80804040;
    PropertyAttr[0].bcol[1] = 0x80404040;
    PropertyAttr[1].acol[0] = 0x80000000;
    PropertyAttr[1].acol[1] = 0x80ff0000;
    PropertyAttr[1].bcol[0] = 0x80406080;
    PropertyAttr[1].bcol[1] = 0x80404040;
}

// FUNCTION: BIONICLE 0x536a20
char *PropertyTool::GetName() {
    // STRING: BIONICLE 0x5e007c
    return "Property Tool";
}

/* Puts every member of Class's object into the menu (the control of each, and a class
 * reference's members in turn). */
// FUNCTION: BIONICLE 0x536a50
void PropertyTool::AddPropertyMenuItems(EDUIMENU *submenu, EdClass *Class, void *Object) {
    EdRef *Ref;
    EdClass *SubClass;

    for (Ref = Class->Types.head; Ref; Ref = Ref->next) {
        if (Ref->Flags & 0x80000000) {
            SubClass = theRegistary.GetClass(Ref->Id);
            AddPropertyMenuItems(submenu, SubClass, Ref->GetMemberObject(Object));
        } else if (Ref->Control) {
            Ref->Control->AddMenuItem(submenu, Ref, Object);
        }
    }
}

/* Makes the menu of an object's properties. */
// FUNCTION: BIONICLE 0x536ac0
void PropertyTool::CreatePropertyMenu(ClassObject &ObjectHndl) {
    EDUIMENU *submenu;

    submenu = eduiMenuCreate(20, 5, 100, 400, EdLevelFnt, 0, ObjectHndl.Class->Name);
    if (submenu) {
        AddPropertyMenuItems(submenu, ObjectHndl.Class, ObjectHndl.Object);
        submenu->locked = 1;
        submenu->curr = submenu->items;
        eduiMenuFitWidth(submenu, 5);
    }
    PropertyMenu = submenu;
    PropertyObject.Class = ObjectHndl.Class;
    PropertyObject.Object = ObjectHndl.Object;
}

/* Keeps the menu in step with the selection and runs it. */
// FUNCTION: BIONICLE 0x536b30
void PropertyTool::ProcessMenu(EdInputContext &Input) {
    NUPAD MenuPad;
    ClassObject ObjectHndl;

    if (PropertyMenu) {
        if (!theClassEditor.SelectedObject.Object || theClassEditor.SelectedObject.Class != PropertyObject.Class ||
            theClassEditor.SelectedObject.Object != PropertyObject.Object) {
            eduiMenuDestroy(edLevelActiveMenu);
            PropertyMenu = 0;
            PropertyObject.Class = 0;
            PropertyObject.Object = 0;
        }
    }
    if (theClassEditor.SelectedObject.Object && !PropertyMenu) {
        CreatePropertyMenu(theClassEditor.SelectedObject);
    }
    if (PropertyMenu) {
        if (PropertyMenu->child) {
            theLevelEditor.edCursorActive = 0;
            theLevelEditor.MenuEnabled = 0;
            MenuPad = *Input.Pad;
        } else {
            memset(&MenuPad, 0, sizeof(MenuPad));
            theLevelEditor.edCursorActive = 1;
            theLevelEditor.MenuEnabled = 1;
            // STRING: BIONICLE 0x5e009c
            theLevelEditor.AddButtonText(1, 0x1000, "Prev Property");
            // STRING: BIONICLE 0x5e008c
            theLevelEditor.AddButtonText(1, 0x4000, "Next Property");
        }
        if (!edLevelActiveMenu) {
            ((void (*)(NUFNT *))NuEmptyFolded)(EdLevelFnt);
            ((void (*)(int, int))NuEmptyFolded)(EdLevelFntScale, EdLevelFntScale);
            eduiMenuProcess(PropertyMenu, Input.Frametime, Input.Pad);
        }
        eduiMenuSetAttr(PropertyMenu, &PropertyAttr[1]);
        ObjectHndl.Clear();
        if (theClassEditor.FindNearestObject(theLevelEditor.edCursorPos, ObjectHndl, 1)) {
            eduiMenuSetDisabled(PropertyMenu, 0);
        } else {
            eduiMenuSetDisabled(PropertyMenu, 1);
        }
    } else {
        theLevelEditor.edCursorActive = 1;
    }
}

// FUNCTION: BIONICLE 0x536cc0
void PropertyTool::Process(EdInputContext &Input) {
    ProcessMenu(Input);
    if (PropertyMenu) {
        Input.CursorOverPropertyObject = PropertyObject.Object == theClassEditor.NearestObject.Object;
        if (PropertyMenu->curr) {
            EdControl *ctl = (EdControl *)PropertyMenu->curr->uval;
            if (ctl) {
                ctl->Process(Input);
            }
        }
    }
}

/* The cursor tool's "new object" with nothing selected calls an empty `return 0` function of
 * the editor (the PS2's stripped one), folded into 0x4b44a0 with the others. */
#pragma comment(linker, "/alternatename:?CreateObject@ClassEditor@@QAEHXZ=_NuZeroFolded")

/* The spline and cursor tools: property tools with their own name; the spline tool does
 * nothing else (its Initialise, Process and Render are the folded empty functions). The
 * constructors are the exe's (0x536660, 0x536690: the property tool's, then the vtable). */
// GLOBAL: BIONICLE 0x968a64
SplineTool theSplineTool;

// GLOBAL: BIONICLE 0x968aa0
CursorTool theCursorTool;

// FUNCTION: BIONICLE 0x536660
SplineTool::SplineTool() {
}

void SplineTool::Initialise(VARIPTR &mem, VARIPTR &end, int editmode) {
}

// FUNCTION: BIONICLE 0x536680
char *SplineTool::GetName() {
    // STRING: BIONICLE 0x5dffb0
    return "Spline Tool";
}

void SplineTool::Process(EdInputContext &Input) {
}

void SplineTool::Render() {
}

// FUNCTION: BIONICLE 0x536690
CursorTool::CursorTool() {
}

// FUNCTION: BIONICLE 0x5366c0
char *CursorTool::GetName() {
    // STRING: BIONICLE 0x5dffd0
    return "Cursor Tool";
}

void CursorTool::Initialise(VARIPTR &mem, VARIPTR &end, int editmode) {
}

// FUNCTION: BIONICLE 0x536940
void CursorTool::Render() {
    PropertyTool::Render();
}

/* Picks, selects, places, copies and deletes objects with the cursor, then runs the property
 * menu of the selection. */
// FUNCTION: BIONICLE 0x5366e0
void CursorTool::Process(EdInputContext &Input) {
    ClassObject ObjectHndl;
    VuVec Pos;
    char name[128];
    char text[128];
    int RadiusCheck;
    EDUIMENU *menu;

    ObjectHndl.Class = 0;
    ObjectHndl.Object = 0;
    ProcessControls(Input);
    if (theLevelEditor.edCursorActive) {
        RadiusCheck = ~((unsigned int)Input.pressed >> 8) & 1;
        if (theClassEditor.FindNearestObject(Input.CursorPos, ObjectHndl, RadiusCheck)) {
            theClassEditor.NearestObject.Class = ObjectHndl.Class;
            theClassEditor.NearestObject.Object = ObjectHndl.Object;
            // STRING: BIONICLE 0x5e0050
            theLevelEditor.AddButtonText(1, 0x40, "Select cursor object");
            if (Input.pressed & 0x140) {
                theClassEditor.FindNearbyObject(Input.CursorPos, ObjectHndl, theClassEditor.SelectedObject, RadiusCheck);
                theClassEditor.SelectedObject.Class = ObjectHndl.Class;
                theClassEditor.SelectedObject.Object = ObjectHndl.Object;
                if (ObjectHndl.GetAttributeData(1, EdType_VuVec, &Pos, 0)) {
                    theLevelEditor.SetCursorPos(Pos);
                }
            }
            if (ObjectHndl.GetAttributeData(4, EdType_String, name, 0x80)) {
                // STRING: BIONICLE 0x5e0044
                sprintf(text, "object : %s", name);
                theLevelEditor.AddInfoText(text);
            } else {
                // STRING: BIONICLE 0x5e0030
                theLevelEditor.AddInfoText("object : no name");
            }
        } else {
            ObjectHndl.Class = 0;
            theClassEditor.NearestObject.Class = 0;
            theClassEditor.NearestObject.Object = 0;
            ObjectHndl.Object = 0;
            if (Input.pressed & 0x40) {
                if (theClassEditor.SelectedObject.Object) {
                    theClassEditor.CreateObject(theClassEditor.SelectedObject);
                } else {
                    theClassEditor.CreateObject();
                }
            }
            // STRING: BIONICLE 0x5e0024
            theLevelEditor.AddButtonText(1, 0x40, "New object");
        }
        menu = PropertyMenu;
        if (!menu || !menu->child) {
            if (ObjectHndl.Object && ObjectHndl.Object == theClassEditor.SelectedObject.Object) {
                // STRING: BIONICLE 0x5e000c
                theLevelEditor.AddButtonText(1, 0x10, "Delete current object");
                if (Input.pressed & 0x10) {
                    theClassEditor.DestroyObject(ObjectHndl);
                }
            } else {
                // STRING: BIONICLE 0x5dfff4
                theLevelEditor.AddButtonText(1, 0x10, "Deselect current object");
                if (Input.pressed & 0x10) {
                    ObjectHndl.Clear();
                    theClassEditor.SelectedObject.Clear();
                }
            }
        }
        // STRING: BIONICLE 0x5dffdc
        theLevelEditor.AddButtonText(1, 0x100, "Select nearest object");
    }
    ProcessMenu(Input);
}
