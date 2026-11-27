#ifndef EDSPECIALOBJ_H
#define EDSPECIALOBJ_H

extern "C" {
#include "nuspecial.h"
}
#include "edobject.h"

/* gameapi/edlevel/edcontrol.cpp's SpecialObject, split out so that game code which can't
 * take edcontrol.h (its MemoryBuffer and CStack clash with lev.h's and guimaker.h's) can
 * construct one. */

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
    SpecialObject(NUHSPECIAL &sph);
    SpecialObject(SpecialObject *Other);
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

    /* Placement into the level's buffer (the PS2's MemBufferAllocator base), 16-byte aligned. */
    static void *operator new(unsigned int size, VARIPTR &Ptr) {
        void *Mem = (void *)((Ptr.intaddr + 0xf) & ~0xf);

        Ptr.intaddr = ((Ptr.intaddr + 0xf) & ~0xf) + size;
        return Mem;
    }
    static void operator delete(void *, VARIPTR &) {
    }
    static void operator delete(void *) {
    }
};

#endif
