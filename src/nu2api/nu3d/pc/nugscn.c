#include "nugscn.h"

#include "nufile.h"
#include "numtl.h"
#include "nustring.h"
#include "nutex.h"

#include <string.h>

/* PC scene loading and removal (PS2: nu3d/ps2/nugscn.c). The PC loads a ".nup" file
 * into the caller's buffer and fixes it up in place; the Direct3D buffers it creates are
 * held in the scene's PC fields and released with it. */

/* The load context (PS2 layout). */
typedef struct gsc_load_context_s {
    int memsize;
    VARIPTR memfile;
    VARIPTR *buffer;
    VARIPTR buffend;
    char *gscfile;
} GSC_LOAD_CONTEXT;

/* pcapi and the Direct3D wrappers (not decompiled yet). */
void PCFrameLock(void);
void PCFrameUnlock(void);
void d3dRelease(void **obj);

/* Not decompiled yet. */
void NuTexAnimRemoveList(struct nutexanim_s *nta);
void NuGobjDestroy(NUGOBJ *gobj);

// GLOBAL: BIONICLE 0x616c54
int disable_crossfade = 1;

/* Set by NuInitHardware (to 1.0f, 0.5f and 0) and never read (names ours). */
// GLOBAL: BIONICLE 0x616c58
float nugscn_unknown_616c58 = 1.5f;

// GLOBAL: BIONICLE 0x616c5c
float nugscn_unknown_616c5c = 0.5f;

// GLOBAL: BIONICLE 0x348cad4
int nugscn_unknown_348cad4;

// GLOBAL: BIONICLE 0x348cac8
static VARIPTR buffer_start;

// GLOBAL: BIONICLE 0x348caac
static VARIPTR *buffer_freeptr;

// GLOBAL: BIONICLE 0x348cacc
static VARIPTR buffer_tmpptr;

// GLOBAL: BIONICLE 0x348c998
static VARIPTR buffer_endptr;

// GLOBAL: BIONICLE 0x348c9a0
static VARIPTR buffer_tmpstart;

// GLOBAL: BIONICLE 0x348caa8
static VARIPTR buffer_tmpend;

// GLOBAL: BIONICLE 0x348c994
static VARIPTR readfile_base;

// GLOBAL: BIONICLE 0x348cab0
static GSC_LOAD_CONTEXT gsc_load_context;

/* The PC never draws the cross-fade, so this only steps the gobj counter on. */
// FUNCTION: BIONICLE 0x548520
void NuGSceneProcessCrossFade(NUGSCN *sc) {
    int count;

    if (disable_crossfade != 0) {
        return;
    }
    if (sc->gobjs[0]->colourref == NULL && sc->gobjs[0]->focolourref == NULL) {
        return;
    }
    if (sc->do_crossfade == 0) {
        return;
    }
    count = sc->crossfaderate;
    do {
        if (count > 0) {
            sc->crossfadegobj = sc->crossfadegobj + 1;
            if (sc->crossfadegobj >= sc->numgobj) {
                sc->crossfadegobj = 0;
            }
        } else {
            if (sc->crossfadecref->count == 0) {
                sc->crossfadegobj++;
            }
            if (sc->crossfadegobj >= sc->numgobj) {
                sc->crossfadegobj = 0;
            }
            break;
        }
    } while (sc->crossfadegobj != sc->crossfadefirst);
    if (sc->crossfadegobj == sc->crossfadefirst) {
        sc->do_crossfade = 0;
    }
}

/* PC-only, in the place of the PS2's NuGScnSetTmpWkspc and NuGScnSetCfg (name ours). */
// FUNCTION: BIONICLE 0x5487e0
void NuGScnSetPCParams(float a, float b, int c) {
    nugscn_unknown_616c58 = a;
    nugscn_unknown_616c5c = b;
    nugscn_unknown_348cad4 = c;
}

/* Releases the scene's Direct3D objects (PC only; name ours). */
// FUNCTION: BIONICLE 0x548800
void NuGScnReleasePC(NUGSCN *scn) {
    int i;

    PCFrameLock();
    if (scn->pcobjs_1d0 != NULL && scn->npcobjs_1cc != 0) {
        for (i = 0; i < scn->npcobjs_1cc; i++) {
            d3dRelease(&scn->pcobjs_1d0[i]);
        }
        scn->pcobjs_1d0 = NULL;
        scn->npcobjs_1cc = 0;
    }
    if (scn->pcobjs_1d8 != NULL && scn->npcobjs_1d4 != 0) {
        for (i = 0; i < scn->npcobjs_1d4; i++) {
            d3dRelease(&scn->pcobjs_1d8[i]);
        }
        scn->pcobjs_1d8 = NULL;
        scn->npcobjs_1d4 = 0;
    }
    for (i = 0; i < scn->npcobjs_1c4; i++) {
        d3dRelease(&scn->pcobjs_1c8[i]);
    }
    PCFrameUnlock();
}

// FUNCTION: BIONICLE 0x5488d0
void NuGScnRemove(NUGSCN *scn) {
    int n;

    if (scn->texanims != NULL) {
        NuTexAnimRemoveList(scn->texanims);
    }
    for (n = 0; n < scn->nummtl; n++) {
        while (scn->mtls[n]->next != NULL) {
            NuMtlDetachMtl(scn->mtls[n]);
        }
        NuMtlDestroy(scn->mtls[n]);
    }
    for (n = 0; n < scn->numtid; n++) {
        NuTexDestroy(scn->tids[n]);
    }
    NuGScnReleasePC(scn);
    switch (scn->owns_gobjs) {
    case 1:
        for (n = 0; n < scn->numgobj; n++) {
            NuGobjDestroy(scn->gobjs[n]);
        }
        break;
    }
}

// FUNCTION: BIONICLE 0x548d70
__inline void *NuGScnBufferAllocAligned(int size, int alignment) {
    void *rv;
    unsigned char *freeptr;

    rv = (void *)((buffer_freeptr->intaddr + alignment - 1) & ~(alignment - 1));
    freeptr = (unsigned char *)rv + size;
    if (freeptr < buffer_tmpptr.u8) {
        buffer_freeptr->u8 = freeptr;
        return rv;
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x548da0
int NuGScnLoad(VARIPTR *buffer, VARIPTR buffend, char *gscfile) {
    int memsize;
    void *rv;

    buffer->intaddr = (buffer->intaddr + 0xf) & ~0xf;
    buffer_start = *buffer;
    buffer_freeptr = buffer;
    buffer_endptr = buffend;
    if (buffer_tmpstart.voidptr != NULL) {
        buffer_tmpptr = buffer_tmpend;
    } else {
        buffer_tmpptr = buffend;
    }
    rv = NuGScnBufferAllocAligned(0, 0x80);
    readfile_base.voidptr = rv;
    memsize = NuFileLoadBuffer(gscfile, rv, buffend.intaddr - buffer->intaddr);
    gsc_load_context.memsize = memsize;
    gsc_load_context.gscfile = gscfile;
    gsc_load_context.memfile.voidptr = rv;
    gsc_load_context.buffer = buffer;
    gsc_load_context.buffend = buffend;
    return memsize;
}

/* Loads the ".nup" file of the given name, if it is a "NU20" file. */
// FUNCTION: BIONICLE 0x54b3f0
NUGSCN *NuGScnRead(VARIPTR *buffer, VARIPTR buffend, char *gscfile) {
    char name[500];
    char *ext;
    NUFILE fh;
    int ok;

    strcpy(name, gscfile);
    ext = NuStrRChr(name, '.');
    if (ext != NULL) {
        ext++;
        *ext++ = 'n';
        *ext++ = 'u';
        *ext = 'p';
    }
    ok = 0;
    fh = NuFileOpen(name, NUFILE_READ);
    if (fh == 0) {
        return NULL;
    }
    if (NuFileOpenSize(fh) >= 4 && NuFileReadInt(fh) == 0x3032554e) { /* "NU20" */
        ok = 1;
    }
    NuFileClose(fh);
    if (ok == 0 || NuGScnLoad(buffer, buffend, name) == 0) {
        return NULL;
    }
    return NuGScnLoadFix();
}
