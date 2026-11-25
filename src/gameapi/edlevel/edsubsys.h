#ifndef EDSUBSYS_H
#define EDSUBSYS_H

#include "nutypes.h"

/* gameapi/edlevel/edsubsys.cpp: the editor's subsystems, one instance (theEdSystem). */
class EdSystem {
public:
    int SubSystems[3];

    void Reset(VARIPTR &mem, VARIPTR &end);
    void Initalise(VARIPTR &mem, VARIPTR &end, int editmode);
    void Render();
};

extern EdSystem theEdSystem;

#endif
