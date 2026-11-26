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

    __inline void Append(EdShootable *link);
    void Remove(EdShootable *link);
};

// VTABLE: BIONICLE 0x5c9c44
class EdShootableHelper : public EdClassInterface {
public:
    EdShootableList Shootables;

    virtual int GetNumObjects();
    virtual void *GetNextObject(void *ptr);
    virtual void *CreateObject();
    virtual void DestroyObject(void *ptr);
    virtual void CopyConstruct(void *Object, void *origObject);
    virtual void Process(void *Object);
    virtual void Render(void *Object, int Selected);
};

typedef char SizeCheck_EdShootableHelper[sizeof(EdShootableHelper) == 0x10 ? 1 : -1];

extern EdShootableHelper edShootableHelper;

#endif
