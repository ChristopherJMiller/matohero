#ifndef EDSUBSYS_H
#define EDSUBSYS_H

#include "nutypes.h"

/* A link for an intrusive list (the PS2's CSListLink<T>); the owner derives from it. */
template <class T> class CSListLink {
public:
    T *next;
    T *prev;

    __inline CSListLink() {
        if (this != 0) {
            next = 0;
            prev = 0;
        }
    }
};

/* gameapi/edlevel/edsubsys.cpp: the editor's subsystems, one instance (theEdSystem). A
 * subsystem (the PS2's EdSubSystem: a list link after its vtable) is initialised, reset and
 * rendered by the system. */
// VTABLE: BIONICLE 0x5dbe9c
class EdSubSystem : public CSListLink<EdSubSystem> {
public:
    int EditMode;

    virtual ~EdSubSystem() {
    }
    virtual void Initialise(VARIPTR &mem, VARIPTR &end, int editmode) {
    }
    virtual void Reset(VARIPTR &mem, VARIPTR &end) {
    }
    virtual void Process(float frametime) {
    }
    virtual void Render() {
    }
};

class EdSystem {
public:
    EdSubSystem *head;
    EdSubSystem *tail;
    int count;

    void Reset(VARIPTR &mem, VARIPTR &end);
    void Initalise(VARIPTR &mem, VARIPTR &end, int editmode);
    void Render();
};

extern EdSystem theEdSystem;

#endif
