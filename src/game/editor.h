#ifndef EDITOR_H
#define EDITOR_H

#include "shootable.h"
#include "edshootable.h"
#include "edlevel/edclass.h"
#include "edlevel/edcontrol.h"

/* game/editor.cpp (PS2: Bionicle.ps2/editor.cpp, PC 0x42b990-0x42daf6): the game's classes
 * for the level editor. The shootable descriptions the level config defines can be placed and
 * edited in the editor (EdShootable, EdShootableHelper), and the message, part, effect and
 * cut-scene members get controls that pick from the game's lists. InitEditorClasses registers
 * all of it with the registry (gameapi/edlevel/edregistary.cpp). */

/* A table of free-list pools of 32-byte steps over a MemoryBuffer (PS2: MemoryManager, 0x204).
 * Only the allocation is here. */
class MemoryManager {
public:
    MemoryBuffer *Memory;
    void *Pools[128];

    void *PoolAlloc(unsigned int Size, int Flag);
};

class EdShootable;

/* A shootable description the editor places (PS2: EdShootable, 0x630). Its names are
 * 32-byte strings in the editor's memory. */
class EdShootable : public SHOOTABLEINIT, public CSListLink<EdShootable> {
public:
    VuVec EditorPos;
    SpecialInstance EdSpecInst[8];

    EdShootable();
    ~EdShootable();

    static void *operator new(size_t size, MemoryManager *Memory) {
        return Memory->PoolAlloc(size, 1);
    }
    static void operator delete(void *, MemoryManager *) {
    }
#ifdef __clang__
    /* With only the placement form in the class, cl 7.1 sends `delete obj`
     * (EdShootableHelper::DestroyObject) to the global operator delete; clang rejects it. */
    static void operator delete(void *p) {
        ::operator delete(p);
    }
#endif
};

typedef char SizeCheck_EdShootable[BH_LAYOUT32(sizeof(EdShootable) == 0x630) ? 1 : -1];
#if defined(__clang__) && !defined(_MSC_VER)
/* The Itanium C++ ABI (Linux) puts the CSListLink base in SHOOTABLEINIT's 4 bytes of tail
 * padding (cl: after it). EdShootable is the editor's, made at run time: neither file data nor
 * saved (docs/linux.md 1.11). Size and the other members' offsets are the same. */
typedef char OffsetCheck_EdShootable_next[BH_LAYOUT32(__builtin_offsetof(EdShootable, next) == 0x18c) ? 1 : -1];
#elif defined(__clang__)
/* next is in the CSListLink base: see FPSPlayer's checks (player.h). */
typedef char OffsetCheck_EdShootable_next[__builtin_offsetof(EdShootable, next) == 0x190 ? 1 : -1];
#else
typedef char OffsetCheck_EdShootable_next[(int)&((EdShootable *)0)->next == 0x190 ? 1 : -1];
#endif
typedef char OffsetCheck_EdShootable_pos[BH_LAYOUT32((int)&((EdShootable *)0)->EditorPos == 0x1a0) ? 1 : -1];
typedef char OffsetCheck_EdShootable_special[BH_LAYOUT32((int)&((EdShootable *)0)->EdSpecInst == 0x1b0) ? 1 : -1];

__inline void EdShootableList::Append(EdShootable *link) {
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

/* Picks an AI message's name for a string member. */
// VTABLE: BIONICLE 0x5c9bb4
class EdMessageControl : public EdStringControl {
public:
    EdMessageControl() {
    }
    virtual void AddMenuItem(EDUIMENU *menu, EdRef *Ref, void *Object);
};

/* Picks a part of the debris system. */
// VTABLE: BIONICLE 0x5c9bd8
class EdPartControl : public EdStringControl {
public:
    EdPartControl() {
    }
    virtual void AddMenuItem(EDUIMENU *menu, EdRef *Ref, void *Object);
};

/* Picks a VFX effect. */
// VTABLE: BIONICLE 0x5c9bf4
class EdEffectControl : public EdStringControl {
public:
    EdEffectControl() {
    }
    virtual void AddMenuItem(EDUIMENU *menu, EdRef *Ref, void *Object);
};

/* Picks a cut-scene (the list is empty on PC). */
// VTABLE: BIONICLE 0x5c9c14
class EdCutSceneControl : public EdStringControl {
public:
    EdCutSceneControl() {
    }
    virtual void AddMenuItem(EDUIMENU *menu, EdRef *Ref, void *Object);
};

void InitEditorClasses();

#endif
