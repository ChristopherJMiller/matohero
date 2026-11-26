#ifndef EDSUBSYS_H
#define EDSUBSYS_H

#include "nutypes.h"

/* gameapi/edlevel/edsubsys.cpp: the editor's subsystems, one instance (theEdSystem). A
 * subsystem (the PS2's EdSubSystem: a list link after its vtable) is initialised, reset and
 * rendered by the system. */
class EdSubSystem {
public:
    EdSubSystem *next;
    EdSubSystem *prev;

    virtual ~EdSubSystem();
    virtual void Initialise(VARIPTR &mem, VARIPTR &end, int editmode);
    virtual void Reset(VARIPTR &mem, VARIPTR &end);
    virtual void Process(float frametime);
    virtual void Render();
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
