#ifndef EDCLASS_H
#define EDCLASS_H

#include "edcontrol.h"
#include "edclassiface.h"

/* The class registry (gameapi/edlevel/edregistary.cpp) and the class editor
 * (gameapi/edlevel/edclass.cpp). C++; the types and names are the PS2's. None of these has
 * a constructor or an own virtual here (EdClassInterface's destructor and defaults are in game/editor.cpp): the globals are zeroed BSS (the exe's own
 * initialisers fill them), and the editor's virtuals are defined where the vtable is. */

/* What a class registers for its objects: how to walk, create, copy and draw them. The
 * slots after the destructor are the PS2's, one less (no type_info slot). */
/* EdClass::Attributes. */
enum {
    EDCLASS_POSITION = 0x1,
    EDCLASS_RADIUS = 0x2,
    EDCLASS_SPHERE = 0x8,
    EDCLASS_RENDER = 0x8000000,
    EDCLASS_HIDDEN = 0x20000000
};

/* A member found in an object: the data and the EdRef that describes it. */
struct EdMember {
    void *Object;
    EdRef *Ref;

    __inline int GetAttributeData(int Attr, int TypeId, void *Data, int DataSize) {
        return Ref->GetAttributeData(Object, Attr, TypeId, Data, DataSize);
    }
    __inline int SetAttributeData(int Attr, int TypeId, void *Data, int DataSize) {
        return Ref->SetAttributeData(Object, Attr, TypeId, Data, DataSize);
    }
};

struct EdRefList {
    EdRef *head;
    EdRef *tail;
    int m_count;

    __inline void Append(EdRef *link) {
        link->next = 0;
        link->prev = tail;
        if (tail) {
            tail->next = link;
        }
        tail = link;
        if (!head) {
            head = link;
        }
        m_count++;
    }
};

/* Serialises one value of a registered type (SerialiseChar... in edregistary.cpp). */
typedef void (*SerialiseTypeFn)(EdStream &Stream, void *Data, int Size);

struct EdType {
    char *Name;
    int Size;
    SerialiseTypeFn SerialiseObject;

    void Serialise(EdStream &Stream);
};

struct EdMapping {
    char *FromName;
    char *ToName;
};

class EdRegistary;

class EdClass {
public:
    char *Name;
    int Attributes;
    EdRefList Types;
    EdClassInterface *Iface;

    void Serialise(EdStream &Stream);
    void SerialiseObject(EdStream &Stream, void *Object);
    void SerialiseObject(EdStream &Stream, void *Object, EdClass *FileClass, EdRegistary *FileRegistary);
    void CopyObject(void *ToObject, void *FromObject);
    void AddType(EdRef *Type);
    EdRef *FindTypeRef(char *Name, int SearchClassRefs);
    EdRef *FindTypeRef(int Flags, int SearchClassRefs);
    int FindMember(EdMember *Member, void *Object, int Flags, int SearchClassRefs);

    __inline int GetAttributeData(void *Object, int Attr, int TypeId, void *Data, int DataSize) {
        EdMember Member;

        if (FindMember(&Member, Object, Attr, 1)) {
            return Member.GetAttributeData(Attr, TypeId, Data, DataSize);
        }
        return 0;
    }
};

class EdRegistary {
public:
    int Initialised;
    EdType *Types;
    EdClass *Classes;
    EdMapping *Mappings;
    int MaxTypes;
    int NumTypes;
    int MaxClasses;
    int NumClasses;
    int MaxMappings;
    int NumMappings;

    void Initialise(VARIPTR &ptr, VARIPTR &end, int nClasses, int nTypes, int nMappings);
    void RegisterBaseTypes();
    int RegisterType(char *Name, int Size, SerialiseTypeFn Serialise);
    EdClass *RegisterClass(char *Name, EdClassInterface *Interface, int attrib);
    int AddMapping(char *FromName, char *ToName);
    char *MapName(char *Name);
    int GetTypeId(char *Name);
    EdType *GetType(int Id);
    int GetClassId(char *Name);
    EdClass *GetClass(char *Name);
    void Serialise(EdStream &Stream);
    void SerialiseObjects(EdStream &Stream, EdRegistary *FileRegistary);
    EdClass *GetClass(int Id);
    void ClassIFaceProcess(EdClass *Class, void *Object);
    void ClassIFaceRender(EdClass *Class, void *Object, int Selected);
};

extern EdRegistary theRegistary;

/* An object and its class. */
struct ClassObject {
    EdClass *Class;
    void *Object;

    __inline void Set(EdClass *C, void *O) {
        Object = O;
        Class = C;
    }
    __inline void Clear() {
        Class = 0;
        Object = 0;
    }
    int GetAttributeData(int Attr, int TypeId, void *Data, int DataSize);
};

/* A tool the class editor runs (the cursor tool, the property tool): a list link and a
 * vtable (gameapi/edlevel/edpropertytool.cpp on the PS2, where the base class is defined). */
// VTABLE: BIONICLE 0x5dff88
class EdTool : public CSListLink<EdTool> {
public:
    virtual ~EdTool();
    virtual void Initialise(VARIPTR &mem, VARIPTR &end, int editmode);
    virtual char *GetName();
    virtual void Process(EdInputContext &Input);
    virtual void Render();
};

// FUNCTION: BIONICLE 0x5366b0
__inline EdTool::~EdTool() {
}

struct EdToolList {
    EdTool *head;
    EdTool *tail;
    int m_count;

    __inline EdToolList() {
        if (this != NULL) {
            head = 0;
            tail = 0;
            m_count = 0;
        }
    }

    __inline void Append(EdTool *link) {
        link->next = 0;
        link->prev = tail;
        if (tail) {
            tail->next = link;
        }
        tail = link;
        if (!head) {
            head = link;
        }
        m_count++;
    }
};

/* The tool that shows the selected object's properties as a menu (the cursor and spline tools
 * derive from it; they are still char arrays below). */
// VTABLE: BIONICLE 0x5e0068
class PropertyTool : public EdTool {
public:
    EDUIATTR PropertyAttr[2];
    EDUIMENU *PropertyMenu;
    ClassObject PropertyObject;
    int QualifiedNames;

    PropertyTool();
    virtual void Initialise(VARIPTR &mem, VARIPTR &end, int editmode);
    virtual char *GetName();
    virtual void Process(EdInputContext &Input);
    virtual void Render();
    void AddPropertyMenuItems(EDUIMENU *submenu, EdClass *Class, void *Object);
    void CreatePropertyMenu(ClassObject &ObjectHndl);
    void ProcessControls(EdInputContext &Input);
    void ProcessMenu(EdInputContext &Input);
};

/* The tools the class editor runs (PS2: edcursortool.cpp, edsplinetool.cpp), both a property tool
 * underneath. The spline tool does nothing here; the cursor tool picks, places and deletes
 * objects. */
// VTABLE: BIONICLE 0x5dff9c
class SplineTool : public PropertyTool {
public:
    SplineTool();
    virtual void Initialise(VARIPTR &mem, VARIPTR &end, int editmode);
    virtual char *GetName();
    virtual void Process(EdInputContext &Input);
    virtual void Render();
};

// VTABLE: BIONICLE 0x5dffbc
class CursorTool : public PropertyTool {
public:
    CursorTool();
    virtual void Initialise(VARIPTR &mem, VARIPTR &end, int editmode);
    virtual char *GetName();
    virtual void Process(EdInputContext &Input);
    virtual void Render();
};

extern CursorTool theCursorTool;
extern SplineTool theSplineTool;

/* The editor for the registered classes' objects: places, selects, copies and destroys
 * them. Laid out as a BaseEditor (vtable, list links, EditMode) with no virtuals of its
 * own here; the vtable is the exe's. */
// VTABLE: BIONICLE 0x5dff2c
class ClassEditor : public BaseEditor {
public:
    EdToolList Tools;
    EdTool *CurrentTool;
    ClassObject SelectedObject;
    ClassObject NearestObject;
    ClassObject MenuObject;
    EDUIMENU *Menu;

    static void cbDestroyMenu(EDUIMENU *menu, EDUIMENU *parent);
    static void cbDestroyObject(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons);
    static void cbEdClassNewInstance(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons);
    static void cbEdClassSelectInstance(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons);
    static void cbEdClassSelectTool(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons);
    static void cbCreateClassInstanceList(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons);
    static void cbCreateClassList(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons);
    static void cbCreateToolList(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons);

    ClassEditor();
    virtual void Initialise(VARIPTR &mem, VARIPTR &end, int editmode);
    virtual char *GetName();
    virtual int ReadBlock(DATAPTR *ptr) {
        return 0;
    }
    virtual void WriteBlock(NUFILE fh) {
    }
    virtual void Serialise(EdStream &Stream);
    virtual void Enter();
    virtual void Exit() {
    }
    virtual void Process(EdInputContext &Input);
    virtual void Render();
    virtual void AddMenuItems(EDUIMENU *menu);
    void DrawObjectSphere(ClassObject &ObjectHndl, int col);
    int CreateObject(EdClass *Class);
    int CreateObject(ClassObject &Source);
    int CreateObject();
    void InitialiseObject(ClassObject &ObjectHndl);
    void DestroyObject(ClassObject &ObjectHndl);
    int FindNearestObject(VuVec &Origin, ClassObject &ObjectHndl, int RadiusCheck);
    int FindNearbyObject(VuVec &Origin, ClassObject &ObjectHndl, ClassObject &CurrentHndl, int RadiusCheck);
    void CreateClassInstanceList(EDUIMENU *menu, int ClassId);
    void CreateClassList(EDUIMENU *menu);
    void CreateToolList(EDUIMENU *menu);
};

extern ClassEditor theClassEditor;

#endif
