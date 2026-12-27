#ifndef EDSHOOTABLE_H
#define EDSHOOTABLE_H

#include "edlevel/edclassiface.h"

/* The editor's list of shootable descriptions, for the files that only walk it (levelmgr.cpp).
 * game/editor.h has EdShootable and the rest. */

class EdShootable;

/* The list of the editor's shootables (PS2: EdShootableList : CSListHeader<EdShootable>). */
struct EdShootableList {
    EdShootable *head;
    EdShootable *tail;
    int m_count;

    __inline EdShootableList() {
        if (this != 0) {
            head = 0;
            tail = 0;
            m_count = 0;
        }
    }
    __inline void Append(EdShootable *link);
    void Remove(EdShootable *link);
};

// VTABLE: BIONICLE 0x5c9c44
class EdShootableHelper : public EdClassInterface {
public:
    EdShootableList Shootables;

    EdShootableHelper();
    virtual int GetNumObjects();
    virtual void *GetNextObject(void *ptr);
    virtual void *CreateObject();
    virtual void DestroyObject(void *ptr);
    virtual void CopyConstruct(void *Object, void *origObject);
    virtual void Process(void *Object);
    virtual void Render(void *Object, int Selected);
};

typedef char SizeCheck_EdShootableHelper[BH_LAYOUT32(sizeof(EdShootableHelper) == 0x10) ? 1 : -1];

extern EdShootableHelper edShootableHelper;
/* An EdShootable's EditorPos from its SHOOTABLEINIT (levelmgr.cpp's FindShootable): cl's offset 0x1a0 where pointers
 * are 4 bytes, the member where they are 8 (editor.cpp; docs/64bit.md 5, step 8). */
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ != 4
struct VuVec *bh_edshootable_pos(void *init);
#define EDSHOOTABLE_POS(init) bh_edshootable_pos(init)
#else
#define EDSHOOTABLE_POS(init) ((VuVec *)((char *)(init) + 0x1a0))
#endif

#endif
