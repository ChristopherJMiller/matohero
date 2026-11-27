#ifndef EDCONTROL_H
#define EDCONTROL_H

extern "C" {
#include "nupad.h"
#include "nugscn.h"
#include "nuspecial.h"
#include "edtools/edui.h"
}
#include "DynoSDK/VuVec.h"
#include "edbase.h"
#include "edobject.h"
#include "edclassiface.h"

/* gameapi/edlevel/edcontrol.cpp: the level editor's property controls. Each control edits
 * one member of an object through its EdRef (the registry's description of the member)
 * and puts itself in a menu as an item. C++ (MSVC vtables, `this` in ecx); the types and
 * names are the PS2's. */


/* Type ids for EdRef::GetMemberData/SetMemberData (gameapi/edlevel/edregistary.cpp). */
extern int EdType_Int;
extern int EdType_Float;
extern int EdType_VuVec;
extern int EdType_VuMtx;
extern int EdType_Enumeration;
extern int EdType_String;
extern int EdType_NuHSpecial;

// VTABLE: BIONICLE 0x5dbbdc
class EdControl;

/* One registered member of a class. */
// VTABLE: BIONICLE 0x5dc03c
class EdRef : public CSListLink<EdRef> {
public:
    int Id;
    char *Name;
    int Offset;
    int Size;
    int Flags;
    EdControl *Control;

    /* The PS2's MemBufferAllocator base: placement into a MemoryBuffer, 16-byte aligned. */
    static void *operator new(unsigned int size, MemoryBuffer *Buffer) {
        void *Mem = (void *)((Buffer->MemPtr->intaddr + 0xf) & ~0xf);

        Buffer->MemPtr->intaddr = ((Buffer->MemPtr->intaddr + 0xf) & ~0xf) + size;
        return Mem;
    }
    static void operator delete(void *, MemoryBuffer *) {
    }
    static void *operator new(unsigned int size, VARIPTR &Ptr) {
        void *Mem = (void *)((Ptr.intaddr + 0xf) & ~0xf);

        Ptr.intaddr = ((Ptr.intaddr + 0xf) & ~0xf) + size;
        return Mem;
    }
    static void operator delete(void *, VARIPTR &) {
    }

    EdRef() {
    }
    EdRef(char *TYPE, char *NAME, int OFFSET, int SIZE, int FLAGS, EdControl *CONTROL);
    void Serialise(EdStream &Stream);
    virtual void *GetMemberObject(void *Object);
    virtual void GetMemberData(void *Object, int TypeId, void *Data, int DataSize);
    virtual void SetMemberData(void *Object, int TypeId, void *Data, int DataSize);
    int GetAttributeData(void *Object, int Attr, int TypeId, void *Data, int DataSize);
    int SetAttributeData(void *Object, int Attr, int TypeId, void *Data, int DataSize);
};

/* The editor's input for one frame: the pad's buttons, newly pressed/released ones and
 * auto-repeat. Controls Remove() the buttons they have used. */
class EdInputContext {
public:
    VuVec CursorPos;
    int CursorOverPropertyObject;
    NUPAD *Pad;
    float Frametime;
    float RepeatTime;
    int pressed;
    int released;
    int buttons;
    int repeat;

    EdInputContext();
    void Update(VuVec &CURSORPOS, NUPAD *PAD, float FRAMETIME);
    void Remove(int bits);
};

struct bitflag_s {
    int flagId;
    char *flagDesc;
};
typedef struct bitflag_s BITFLAG;

class EdControl {
public:
    EdRef *pRef;
    void *pObject;

    /* The PS2's MemBufferAllocator base: placement into the editor's memory, 16-byte aligned. */
    static void *operator new(unsigned int size, VARIPTR &Ptr) {
        void *Mem = (void *)((Ptr.intaddr + 0xf) & ~0xf);

        Ptr.intaddr = ((Ptr.intaddr + 0xf) & ~0xf) + size;
        return Mem;
    }
    static void operator delete(void *, VARIPTR &) {
    }

    EdControl();
    virtual void AddMenuItem(EDUIMENU *menu, EdRef *Ref, void *Object);
    virtual void Process(EdInputContext &Input);
    virtual void Render();
};

// VTABLE: BIONICLE 0x5dbbe8
class EdBitToggleControl : public EdControl {
public:
    int bit;
    BITFLAG *BitFlags;

    EdBitToggleControl(BITFLAG *bitFlags);
    virtual void AddMenuItem(EDUIMENU *menu, EdRef *Ref, void *Object);
};

// VTABLE: BIONICLE 0x5dbc0c
class EdIntControl : public EdControl {
public:
    int Start;
    int Range;

    EdIntControl(int Min, int Max);
    virtual void AddMenuItem(EDUIMENU *menu, EdRef *Ref, void *Object);
};

// VTABLE: BIONICLE 0x5dbc28
class EdFloatControl : public EdControl {
public:
    float Start;
    float Range;

    EdFloatControl(int Min, int Max);
    virtual void AddMenuItem(EDUIMENU *menu, EdRef *Ref, void *Object);
};

// VTABLE: BIONICLE 0x5dbc4c
class EdVectorControl : public EdControl {
public:
    EdVectorControl();
    virtual void AddMenuItem(EDUIMENU *menu, EdRef *Ref, void *Object);
    virtual void Process(EdInputContext &Input);
};

// VTABLE: BIONICLE 0x5dbc80
class EdMatrixControl : public EdControl {
public:
    EdMatrixControl();
    virtual void AddMenuItem(EDUIMENU *menu, EdRef *Ref, void *Object);
    virtual void Process(EdInputContext &Input);
};

// VTABLE: BIONICLE 0x5dbc8c
class EdStringControl : public EdControl {
public:
    EdStringControl();
    void GetVal(char *buf, int len);
    void SetVal(char *buf);
    virtual void AddMenuItem(EDUIMENU *menu, EdRef *Ref, void *Object);
};

// VTABLE: BIONICLE 0x5dbc98
class EdSpecialObjectControl : public EdControl {
public:
    NUHSPECIAL nearestsph;

    EdSpecialObjectControl();
    virtual void AddMenuItem(EDUIMENU *menu, EdRef *Ref, void *Object);
    virtual void Process(EdInputContext &Input);
    virtual void Render();
};

// VTABLE: BIONICLE 0x5dbcf8
class EdSpecialObjectNameControl : public EdStringControl {
public:
    NUHSPECIAL nearestsph;

    EdSpecialObjectNameControl();
    virtual void AddMenuItem(EDUIMENU *menu, EdRef *Ref, void *Object);
    virtual void Process(EdInputContext &Input);
    virtual void Render();
};

/* Picks an editor object (PS2: EdObjectNameControl; its list of the editor's objects). */
// VTABLE: BIONICLE 0x5dc010
class EdObjectNameControl : public EdStringControl {
public:
    EditorObject *nearest;

    EdObjectNameControl();
    virtual void AddMenuItem(EDUIMENU *menu, EdRef *Ref, void *Object);
    virtual void Process(EdInputContext &Input);
    virtual void Render();
};

/* gameapi/edlevel/edlevel.cpp: the editor itself (the one instance, theLevelEditor). */
class LevelEditor {
public:
    VuVec edCursorPos;
    int edCursorAx;
    int edCursorAy;
    int edCursorAyPrev;
    int edCursorActive;
    int MenuEnabled;
    int EditMode;
    int pad28[2];
    EdInputContext Input;
    NUGSCN *Scene;
    BaseEditorList Editors;
    BaseEditor *CurrentEditor;
    char Filename[128];
    char Streamname[128];
    int FileRevision;
    VARIPTR FileBufferPtr;
    VARIPTR FileBufferStart;
    VARIPTR FileBufferEnd;
    char TextBuffer[1024];
    int TextBufferPos;
    char *InfoText[32];
    int info_x;
    int info_y;
    int info_w;
    int info_h;
    int info_fntcol;
    int info_bkgcol;
    char *ButtonText[32];
    int ButtonPriority[32];
    int button_x;
    int button_y;
    int button_w;
    int button_h;
    int button_fntcol;
    int button_bkgcol;
    char *PadText[32];
    EditorSettings Settings;

    LevelEditor();
    ~LevelEditor();
    void SetCursorPos(VuVec &pos);
    void SetPadText(int bits, char *text);
    void DrawInfoText(char **text, int lines, int sx, int sy, int sw, int sh, int fntcol, int bkgcol);
    void DrawButtonText(char **text, int lines, int sx, int sy, int sw, int sh, int fntcol, int bkgcol);
    void ReadData(DATAPTR *ptr);
    void Initalise(VARIPTR &mem, VARIPTR &end, int EDITMODE);
    int Load(char *filename, VARIPTR *mem, VARIPTR *end);
    int ReadStream(char *Filename, MemoryBuffer *EdMem, MemoryBuffer *TempMem);
    int WriteStream(char *Filename, MemoryBuffer *TempMem);
    void Render();
    void CreateMenu();
    int Process(float frametime, NUPAD *ctlpad);
    void CreateEditorList(EDUIMENU *menu);
    void CloseMenu();
    void AddButtonText(int priority, int bits, char *text);
    void AddInfoText(char *text);
};

extern LevelEditor theLevelEditor;

/* gameapi/edlevel/edspecial.cpp: the editor's placed special objects (PS2: SpecialInstance,
 * 0x90 bytes: an EditorObject, a StaticPoolAllocator and a list link, then the matrix, the
 * NuSpecial it stands for and its name). Only the destructor (game/editor.cpp, which also
 * has the bases' defaults) and the name are used so far. */
// VTABLE: BIONICLE 0x5c9b2c
class StaticPoolAllocator {
public:
    virtual ~StaticPoolAllocator() {
    }
};

/* A special the editor wraps (PS2: SpecialObject, an EditorObject with the NuSpecial handle
 * after it; its operator delete does nothing, so the scalar deleting destructor doesn't
 * delete). The slots forward to the NuSpecial functions on the handle. */
// VTABLE: BIONICLE 0x5dbeb0
class SpecialObject : public EditorObject {
public:
    NUHSPECIAL obj;

    __inline SpecialObject() throw() {
        Type = 1;
        NuSpecialClear(&obj);
    }
    SpecialObject(NUHSPECIAL &sph) throw();
    SpecialObject(SpecialObject *Other) throw();
    virtual ~SpecialObject() {
    }
    virtual NUHSPECIAL *GetNuHSpecial();
    virtual int Exists();
    virtual char *GetName();
    virtual int GetNumMtls();
    virtual NUMTL *GetMtl(int Indx);
    virtual int GetVisibility();
    virtual void SetVisibility(int visible);
    virtual int GetCollision();
    virtual void SetCollision(int collide);
    virtual float GetRadius();
    virtual NUMTX *GetMatrix();
    virtual void SetMatrix(NUMTX *mtx);
    virtual NUMTX *GetDrawMatrix();
    virtual void SetDrawMatrix(NUMTX *mtx);
    virtual NUVEC *GetPosition();
    virtual void SetPosition(NUVEC *pos);
    virtual NUVEC *GetDrawPosition();
    virtual void SetDrawPosition(NUVEC *pos);
    virtual void Render();
    virtual void RenderAt(NUMTX *Draw);

    static void operator delete(void *) {
    }
};

/* The specials of the loaded level scene as editor objects (PS2: SceneObjectHelper, an
 * EdClassInterface with a SpecialObject it hands out). */
// VTABLE: BIONICLE 0x5dbf04
class SceneObjectHelper : public EdClassInterface {
public:
    SpecialObject obj;
    int NextId;

    SceneObjectHelper() throw();
    virtual ~SceneObjectHelper() throw();
    virtual int GetNumObjects();
    virtual void *GetNextObject(void *Object);
    virtual void *CreateObject();
    virtual void DestroyObject(void *Object);
};

extern SceneObjectHelper theSceneObjectHelper;

// VTABLE: BIONICLE 0x5dbf30 EditorObject
// VTABLE: BIONICLE 0x5dbf2c StaticPoolAllocator
class SpecialInstance : public EditorObject, public StaticPoolAllocator, public CSListLink<SpecialInstance> {
public:
    VuMtx mtx;
    NUHSPECIAL obj;
    char name[32];
    int visible;

    SpecialInstance() throw();
    virtual ~SpecialInstance();
};

/* The list of the special instances (PS2: SpecialInstanceList : CSListHeader<SpecialInstance>). */
struct SpecialInstanceList {
    SpecialInstance *head;
    SpecialInstance *tail;
    int count;

    __inline SpecialInstanceList() {
        if (this != 0) {
            head = 0;
            tail = 0;
            count = 0;
        }
    }
};

/* The editor's special objects: an editor subsystem that is also the class interface of the
 * "SpecialObject" class (PS2 puts the subsystem first, as here). The class interface's
 * slots are compiled with `this` already pointing at that half. */
// VTABLE: BIONICLE 0x5dbffc EdSubSystem
// VTABLE: BIONICLE 0x5dbfd4 EdClassInterface
class SpecialObjectManager : public EdSubSystem, public EdClassInterface {
public:
    int MaxInstances;
    SpecialInstanceList Instances;
    int NextObjId;

    SpecialObjectManager();
    virtual void Initialise(VARIPTR &mem, VARIPTR &end, int editmode);
    virtual void Reset(VARIPTR &mem, VARIPTR &end);
    virtual void Render();
    virtual int GetNumObjects();
    virtual void *GetNextObject(void *ptr);
    virtual void *CreateObject();
    virtual void DestroyObject(void *Object);

    static void operator delete(void *) {
    }
};

extern SpecialObjectManager theSpecialObjectManager;

/* gameapi/edlevel/edbase.cpp (name PS2's): draws the sphere that marks a special. */
void EdDrawSphere(VuVec &pos, float radius, float f, int colour);
void EdDrawCross(VuVec &pos, float radius, int colour);
void EdDrawLine(VuVec &P0, VuVec &P1, int Colour);
void EdDrawCircle(VuVec &Pos, float Radius, int Colour);
void EdDrawCube(VuMtx &Mtx, float Radius, int Colour);
float EdTerrShadow(NUVEC *pos, float size, float ytol, int mask);
void cbEdLevelDestroyOnSelect(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons);
void cbEdLevelSave(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons);
extern NUFNT *EdLevelFnt;
extern EDUIATTR EdLevelAttr;
extern int EdLevelFntScale;

void cbEdLevelDestroy(EDUIMENU *menu, EDUIMENU *parent);
void cbEdLevelSetSliderFloat(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons);
void cbEdLevelSetSliderInt(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons);
void cbEdLevelSetText(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons);
void cbEdLevelToggleInt(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons);

int EdRenderControlText(EDUIMENU *menu, EDUIITEM *item, int x, int y, int w, int sel, char *text);
void cbEdLevelSetBit(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons);

#endif
