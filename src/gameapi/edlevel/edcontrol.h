#ifndef EDCONTROL_H
#define EDCONTROL_H

extern "C" {
#include "nupad.h"
#include "nugscn.h"
#include "nuspecial.h"
#include "edtools/edui.h"
}

/* gameapi/edlevel/edcontrol.cpp: the level editor's property controls. Each control edits
 * one member of an object through its EdRef (the registry's description of the member)
 * and puts itself in a menu as an item. C++ (MSVC vtables, `this` in ecx); the types and
 * names are the PS2's. */

/* PS2's VuVec/VuMtx: the VU's 128-bit registers, so 16-byte aligned. */
struct __declspec(align(16)) VuVec {
    float x;
    float y;
    float z;
    float w;
};

struct __declspec(align(16)) VuMtx {
    float m[4][4];
};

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

/* One registered member of a class. Only the parts the controls use. */
class EdRef {
public:
    virtual void *GetMemberObject(void *Object);
    virtual void GetMemberData(void *Object, int TypeId, void *Data, int DataSize);
    virtual void SetMemberData(void *Object, int TypeId, void *Data, int DataSize);

    EdRef *next;
    EdRef *prev;
    int Id;
    char *Name;
    int Offset;
    int Size;
    int Flags;
    EdControl *Control;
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

/* gameapi/edlevel/edlevel.cpp: the editor itself (the one instance, theLevelEditor). Only
 * what the controls touch. */
class LevelEditor {
public:
    VuVec edCursorPos;
    int pad10[8];
    EdInputContext Input;
    NUGSCN *Scene;

    void AddButtonText(int priority, int bits, char *text);
    void AddInfoText(char *text);
};

extern LevelEditor theLevelEditor;

/* gameapi/edlevel/edspecial.cpp: the editor's placed special objects (only the name is used
 * here; SpecialInstance's PS2 layout has it at 0x6c). */
struct SpecialInstance {
    char pad[0x6c];
    char name[32];
};

class SpecialObjectManager {
public:
    int GetNumObjects();
    void *GetNextObject(void *ptr);
};

extern SpecialObjectManager theSpecialObjectManager;

/* gameapi/edlevel/edbase.cpp (name PS2's): draws the sphere that marks a special. */
void EdDrawSphere(VuVec &pos, float radius, float f, int colour);
extern NUFNT *EdLevelFnt;
extern EDUIATTR EdLevelAttr;

void cbEdLevelDestroy(EDUIMENU *menu, EDUIMENU *parent);

int EdRenderControlText(EDUIMENU *menu, EDUIITEM *item, int x, int y, int w, int sel, char *text);
void cbEdLevelSetBit(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons);

#endif
