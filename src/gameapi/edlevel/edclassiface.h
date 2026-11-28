#ifndef EDCLASSIFACE_H
#define EDCLASSIFACE_H

/* What a class registers for its objects: how to walk, create, copy and draw them (PS2:
 * EdClassInterface; the registry, edclass.h, takes it by pointer). Split from edclass.h so that
 * the game's classes can derive from it without the editor's other headers. The slots after the
 * destructor are the PS2's, one less (no type_info slot). The destructor and the defaults are
 * in game/editor.cpp. */
// VTABLE: BIONICLE 0x5c9b30
class EdClassInterface {
public:
    virtual ~EdClassInterface();
    virtual int GetNumObjects() = 0;
    virtual void *GetNextObject(void *Object) = 0;
    virtual void *CreateObject() = 0;
    virtual void DestroyObject(void *Object) = 0;
    virtual void CopyConstruct(void *To, void *From);
    virtual void Process(void *Object);
    virtual void Render(void *Object, int Selected);
    virtual void EnterEditor();
    virtual void ExitEditor();
};

// FUNCTION: BIONICLE 0x42baa0
__inline EdClassInterface::~EdClassInterface() {
}

#endif
