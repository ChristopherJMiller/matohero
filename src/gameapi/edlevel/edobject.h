#ifndef EDOBJECT_H
#define EDOBJECT_H

extern "C" {
#include "nugscn.h"
#include "nuspecial.h"
}

/* gameapi/edlevel: the editor's base object (PS2: EditorObject). Moved out of game/shootable.h
 * so that the editor's special objects (edcontrol.h) can derive from it. */

/* What the editor wraps a level object in (PS2: EditorObject, vtable-based; the PC's slots are
 * the PS2's minus the leading one). The defaults are in game/editor.cpp.
 * Slot 0 is the destructor; the slots are NuSpecial wrappers. */
// VTABLE: BIONICLE 0x5c9b58
struct EditorObject {
    virtual ~EditorObject();
    virtual NUHSPECIAL *GetNuHSpecial();
    virtual int Exists();
    virtual char *GetName();
    virtual int GetNumMtls();
    virtual NUMTL *GetMtl(int i);
    virtual int GetVisibility();
    virtual void SetVisibility(int Visible);
    virtual int GetCollision();
    virtual void SetCollision(int Collision);
    virtual float GetRadius();
    virtual NUMTX *GetMatrix();
    virtual void SetMatrix(NUMTX *Mtx);
    virtual NUMTX *GetDrawMatrix();
    virtual void SetDrawMatrix(NUMTX *Mtx);
    virtual NUVEC *GetPosition();
    virtual void SetPosition(NUVEC *Pos);
    virtual NUVEC *GetDrawPosition();
    virtual void SetDrawPosition(NUVEC *Pos);
    virtual void Render();
    virtual void RenderAt(NUMTX *Mtx);
    int Type;

    __inline EditorObject() { Type = 0; }
};

class EdClassInterface;

/* The editor's list of object classes by name (PS2: EditorObjectHelper, edlevel/edobject.cpp):
 * each registered interface walks its own objects. */
class EditorObjectHelper {
public:
    char *Names[16];
    EdClassInterface *Helpers[16];
    int NumHelpers;

    void AddObjectType(char *Name, EdClassInterface *Helper);
    EditorObject *FindObject(char *Name);
};
extern EditorObjectHelper theEditorObjectHelper;

#endif
