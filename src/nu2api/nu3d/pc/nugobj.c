#include "nugscn.h"
#include "numem.h"
#include "numtl.h"

/* The PC's graphics objects (PS2: nu3d/ps2/nugobj.c): the Direct3D side of their geometry,
 * and the list every one is on. Names ours unless the PS2 has them. */

/* The graphics object list: whether it is kept, its head and its length. */
// GLOBAL: BIONICLE 0x3493710
int nugobj_list_enabled;

// GLOBAL: BIONICLE 0x3493714
NUGOBJ *nugobj_list;

// GLOBAL: BIONICLE 0x349371c
int nugobj_count;

int PCReleaseComObject(void *object);

/* Size of a vertex of the given type (0 for a type this doesn't know). */
// FUNCTION: BIONICLE 0x558570
int NuPCVertexSize(int vtxtype) {
    switch (vtxtype) {
    case -1:
        return 0;
    case 0x51:
        return 0x18;
    case 1:
        return 0xc;
    case 3:
        return 0xa0;
    case 0x11:
        return 0x10;
    case 0x40:
        return 8;
    case 0x4b:
    case 0x59:
        return 0x24;
    case 0x53:
        return 0x1c;
    case 0x5d:
        return 0x38;
    case 0xd9:
        return 0x2c;
    case 0xdd:
        return 0x40;
    case 0x1000:
        return 4;
    }
    return 0;
}

/* Frees a geometry's per-stream buffer, detaches its primitives' data and releases the
 * Direct3D object of its vertex buffer set. */
// FUNCTION: BIONICLE 0x558670
void NuPCGeomRelease(void *geom_) {
    NUGEOM *geom = (NUGEOM *)geom_;
    NUGEOMPRIM *prim;
    NUGEOMPRIM *next;

    prim = geom->prim;
    if (geom->unknown_20 != 0) {
        // STRING: BIONICLE 0x5e0648
        NuMemFreeFn((void *)geom->unknown_20, ".\\pc\\nugobj.c", 0x285);
        geom->unknown_20 = 0;
    }
    while (prim != NULL) {
        next = prim->next;
        if (prim->unknown_0c != 0) {
            prim->unknown_0c = 0;
        }
        prim = next;
    }
    if (geom->vbset != NULL && geom->vbset->vb[3] != 0) {
        PCReleaseComObject((void *)geom->vbset->vb[3]);
    }
}

/* Releases a graphics object's geometry and takes it off the list. */
// FUNCTION: BIONICLE 0x5586d0
__forceinline void NuGobjDestroy(NUGOBJ *gobj) {
    NUGEOM *geom;
    NUGEOM *next;
    NUFACEONGEOM *faceon;

    faceon = (NUFACEONGEOM *)gobj->faceon_geom;
    geom = gobj->geom;
    while (geom != NULL) {
        next = geom->next;
        NuPCGeomRelease(geom);
        geom = next;
    }
    for (; faceon != NULL; faceon = faceon->next) {
    }
    if (gobj->syslast != NULL) {
        gobj->syslast->sysnext = gobj->sysnext;
    }
    if (gobj->sysnext != NULL) {
        gobj->sysnext->syslast = gobj->syslast;
    }
    nugobj_count--;
}

/* Releases every graphics object on the list. */
// FUNCTION: BIONICLE 0x558730
void NuGobjDestroyAll(void) {
    NUGOBJ *gobj;
    NUGOBJ *next;

    if (nugobj_list_enabled != 0 && nugobj_list != NULL) {
        do {
            gobj = nugobj_list;
            next = gobj->sysnext;
            NuGobjDestroy(gobj);
            nugobj_list = next;
        } while (next != NULL);
        nugobj_list = NULL;
    }
}

/* Starts the graphics object list (releasing the old one's objects first; name ours). */
// FUNCTION: BIONICLE 0x5587b0
void NuInitUnknown5587b0(void) {
    if (nugobj_list_enabled) {
        NuGobjDestroyAll();
    }
    nugobj_list = NULL;
    nugobj_list_enabled = 1;
}
