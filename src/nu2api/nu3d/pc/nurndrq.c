#include "nurndr.h"
#include "nuvport.h"

/* The PC's immediate-mode renderer (PC only; the file name and every name in it are ours).
 * The PS2's 2D and debug drawing (nu3d/ps2/nurndr2d.c) builds GS packets; on PC those
 * functions queue commands instead: a world matrix, or a primitive whose vertices the
 * caller writes straight into one of two vertex buffers, screen-space or 3D. The queues
 * are drawn after the frame's materials (NuMtlRender), from a command arena that is reset
 * every frame. The Direct3D vertex buffers are double-buffered by frame. */

/* One of the two vertex streams: the vertices are built in memory and copied into a
 * dynamic Direct3D vertex buffer when drawn. */
typedef struct nurndrqvb_s {
    int count;
    int format; /* passed to the PC layer's vertex format setter */
    int stride;
    int start; /* where this frame's vertices begin in the Direct3D buffer */
    void *vb[2]; /* IDirect3DVertexBuffer9, one per frame */
    unsigned char *ptr;
    unsigned char *base;
    unsigned char *end;
} NURNDRQVB;

/* A queued command; the queues are linked lists from a head node. */
typedef struct nurndrqcmd_s {
    int type; /* 2: world matrix, 3: identity world matrix, 4: primitive */
    struct nurndrqcmd_s *next;
} NURNDRQCMD;

typedef struct nurndrqcmdmtx_s {
    NURNDRQCMD hdr;
    NUMTX mtx;
} NURNDRQCMDMTX;

typedef struct nurndrqcmdprim_s {
    NURNDRQCMD hdr;
    int primtype; /* 0 triangles, 1 strip, 2 lines, 3 line strip, 4 rectangles (two corners each) */
    int nverts;
    int first;
    NUMTL *mtl;
} NURNDRQCMDPRIM;

/* The vertex buffer IDirect3DVertexBuffer9 methods used here. */
typedef struct nurndrqvbvtbl_s {
    void *QueryInterface;
    void *AddRef;
    unsigned long(__stdcall *Release)(void *self);
} NURNDRQVBVTBL;

typedef struct nurndrqvbobj_s {
    NURNDRQVBVTBL *lpVtbl;
} NURNDRQVBOBJ;

/* The PC layer (names from their error-check strings). */
void d3dCreateVertexBuffer(int length, int usage, int fvf, int pool, void **vb);

/* Whether a 3D primitive queued without a matrix needs an identity matrix first. */
// GLOBAL: BIONICLE 0x616e50
int nurndrq_need_identity = 1;

/* Sizes, set before NuRndrQueueInit: screen-space and 3D vertices, command bytes. */
// GLOBAL: BIONICLE 0x616e54
int nurndrq_max_vtx2d = 15000;

// GLOBAL: BIONICLE 0x616e58
int nurndrq_max_vtx3d = 150000;

// GLOBAL: BIONICLE 0x616e5c
int nurndrq_cmd_size = 0x80000;

// GLOBAL: BIONICLE 0x616e60
NURNDRQVB nurndrq_vb[2] = {
    {15000, 0x13, sizeof(NUVTX_TLTC1)},
    {150000, 0x14, sizeof(NUVTX_TLCTC1)},
};

/* The command queues: 3D and screen-space. */
// GLOBAL: BIONICLE 0x348f7e8
NURNDRQCMD nurndrq_head3d;

// GLOBAL: BIONICLE 0x348f83c
NURNDRQCMD *nurndrq_tail3d;

// GLOBAL: BIONICLE 0x348f858
NURNDRQCMD nurndrq_head2d;

// GLOBAL: BIONICLE 0x348f844
NURNDRQCMD *nurndrq_tail2d;

/* The command arena. */
// GLOBAL: BIONICLE 0x348f7f0
VARIPTR nurndrq_cmd_ptr;

// GLOBAL: BIONICLE 0x348f84c
VARIPTR *nurndrq_cmd_buff;

// GLOBAL: BIONICLE 0x348f840
unsigned int nurndrq_cmd_mem;

// GLOBAL: BIONICLE 0x348f854
unsigned int nurndrq_cmd_first;

// GLOBAL: BIONICLE 0x348f7e0
unsigned int nurndrq_cmd_end;

/* Which of each pair of Direct3D vertex buffers this frame uses. */
// GLOBAL: BIONICLE 0x348f864
int nurndrq_frame;

/* Set when a queue runs out of command space (full) or a primitive is to be dropped
 * (skip): screen-space, then 3D. */
// GLOBAL: BIONICLE 0x348f868
unsigned char nurndrq_full2d;

// GLOBAL: BIONICLE 0x348f869
unsigned char nurndrq_skip2d;

// GLOBAL: BIONICLE 0x348f86a
unsigned char nurndrq_full3d;

// GLOBAL: BIONICLE 0x348f86b
unsigned char nurndrq_skip3d;

/* The coordinate mode stack for screen-space vertices: the scale and offset from PS2
 * screen coordinates (12.4 fixed point) to pixels of the current viewport. */
// GLOBAL: BIONICLE 0x348f7f8
int nurndr_coord_mode[16];

// GLOBAL: BIONICLE 0x348f860
int nurndr_coord_sp;

// GLOBAL: BIONICLE 0x348f848
float nurndr_coord_scale_x;

// GLOBAL: BIONICLE 0x348f850
float nurndr_coord_scale_y;

// GLOBAL: BIONICLE 0x348f7e4
float nurndr_coord_offset_x;

// GLOBAL: BIONICLE 0x348f838
float nurndr_coord_offset_y;

/* Queues a world matrix for the following 3D primitives. */
// FUNCTION: BIONICLE 0x550870
void NuRndrQueueMtx(NUMTX *mtx) {
    NURNDRQCMDMTX *cmd;

    if (nurndrq_cmd_end - nurndrq_cmd_buff->intaddr < sizeof(NURNDRQCMDMTX)) {
        nurndrq_full3d = 1;
        nurndrq_skip3d = 1;
        return;
    }
    cmd = (NURNDRQCMDMTX *)((nurndrq_cmd_buff->intaddr + 3) & ~3);
    nurndrq_tail3d->next = &cmd->hdr;
    nurndrq_cmd_buff->intaddr = (nurndrq_cmd_buff->intaddr + 3) & ~3;
    nurndrq_cmd_buff->intaddr += sizeof(NURNDRQCMDMTX);
    nurndrq_tail3d = nurndrq_tail3d->next;
    cmd->hdr.type = 2;
    cmd->mtx = *mtx;
}

/* Queues an identity world matrix. */
// FUNCTION: BIONICLE 0x5508f0
void NuRndrQueueMtxIdentity(void) {
    NURNDRQCMD *cmd;

    if (nurndrq_cmd_end - nurndrq_cmd_buff->intaddr < sizeof(NURNDRQCMD)) {
        nurndrq_full3d = 1;
        nurndrq_skip3d = 1;
        return;
    }
    cmd = (NURNDRQCMD *)((nurndrq_cmd_buff->intaddr + 3) & ~3);
    nurndrq_tail3d->next = cmd;
    nurndrq_cmd_buff->intaddr = (nurndrq_cmd_buff->intaddr + 3) & ~3;
    nurndrq_cmd_buff->intaddr += sizeof(NURNDRQCMD);
    nurndrq_tail3d = nurndrq_tail3d->next;
    cmd->type = 3;
}

/* Starts a screen-space primitive; its vertices follow in nurndrq_vb[0] (format unused;
 * NULL takes the default 2D material). */
// FUNCTION: BIONICLE 0x550950
void NuRndrBegin2d(int primtype, int format, NUMTL *mtl) {
    NURNDRQCMDPRIM *cmd;

    if (nurndrq_cmd_end - nurndrq_cmd_buff->intaddr < sizeof(NURNDRQCMDPRIM)) {
        nurndrq_full2d = 1;
        nurndrq_skip2d = 1;
        return;
    }
    cmd = (NURNDRQCMDPRIM *)((nurndrq_cmd_buff->intaddr + 3) & ~3);
    nurndrq_tail2d->next = &cmd->hdr;
    nurndrq_cmd_buff->intaddr = (nurndrq_cmd_buff->intaddr + 3) & ~3;
    nurndrq_cmd_buff->intaddr += sizeof(NURNDRQCMDPRIM);
    nurndrq_tail2d = nurndrq_tail2d->next;
    cmd->primtype = primtype;
    cmd->hdr.type = 4;
    cmd->nverts = 0;
    cmd->first = (nurndrq_vb[0].ptr - nurndrq_vb[0].base) / nurndrq_vb[0].stride;
    if (mtl != NULL) {
        cmd->mtl = mtl;
    } else {
        cmd->mtl = numtl_defaultmtl2d;
    }
}

/* Starts a 3D primitive with a world matrix, or with the identity after one that had a
 * matrix; its vertices follow in nurndrq_vb[1]. */
// FUNCTION: BIONICLE 0x5509f0
void NuRndrBegin3d(int primtype, int format, NUMTL *mtl, NUMTX *mtx) {
    NURNDRQCMDPRIM *cmd;

    if (mtx != NULL) {
        NuRndrQueueMtx(mtx);
        nurndrq_need_identity = 1;
    } else if (nurndrq_need_identity) {
        nurndrq_need_identity = 0;
        NuRndrQueueMtxIdentity();
    }
    if (nurndrq_cmd_end - nurndrq_cmd_buff->intaddr < sizeof(NURNDRQCMDPRIM)) {
        nurndrq_full3d = 1;
        nurndrq_skip3d = 1;
        return;
    }
    cmd = (NURNDRQCMDPRIM *)((nurndrq_cmd_buff->intaddr + 3) & ~3);
    nurndrq_tail3d->next = &cmd->hdr;
    nurndrq_cmd_buff->intaddr = (nurndrq_cmd_buff->intaddr + 3) & ~3;
    nurndrq_cmd_buff->intaddr += sizeof(NURNDRQCMDPRIM);
    nurndrq_tail3d = nurndrq_tail3d->next;
    cmd->primtype = primtype;
    cmd->hdr.type = 4;
    cmd->nverts = 0;
    cmd->first = (nurndrq_vb[1].ptr - nurndrq_vb[1].base) / nurndrq_vb[1].stride;
    if (mtl != NULL) {
        cmd->mtl = mtl;
    } else {
        cmd->mtl = numtl_defaultmtl3d;
    }
}

/* Creates the Direct3D vertex buffers (dynamic, write-only) and empties the streams. */
// FUNCTION: BIONICLE 0x550be0
void NuRndrQueueCreateBuffers(void) {
    d3dCreateVertexBuffer(nurndrq_vb[0].stride * nurndrq_vb[0].count, 0x208, 0, 0, &nurndrq_vb[0].vb[0]);
    d3dCreateVertexBuffer(nurndrq_vb[0].stride * nurndrq_vb[0].count, 0x208, 0, 0, &nurndrq_vb[0].vb[1]);
    d3dCreateVertexBuffer(nurndrq_vb[1].stride * nurndrq_vb[1].count, 0x208, 0, 0, &nurndrq_vb[1].vb[0]);
    d3dCreateVertexBuffer(nurndrq_vb[1].stride * nurndrq_vb[1].count, 0x208, 0, 0, &nurndrq_vb[1].vb[1]);
    nurndrq_vb[0].ptr = nurndrq_vb[0].base;
    nurndrq_vb[0].end = (unsigned char *)((NUVTX_TLTC1 *)nurndrq_vb[0].base + nurndrq_vb[0].count);
    nurndrq_vb[1].ptr = nurndrq_vb[1].base;
    nurndrq_vb[1].end = (unsigned char *)((NUVTX_TLCTC1 *)nurndrq_vb[1].base + nurndrq_vb[1].count);
}

/* Releases the Direct3D vertex buffers. */
// FUNCTION: BIONICLE 0x550ca0
void NuRndrQueueReleaseBuffers(void) {
    if (nurndrq_vb[0].vb[0] != NULL) {
        ((NURNDRQVBOBJ *)nurndrq_vb[0].vb[0])->lpVtbl->Release(nurndrq_vb[0].vb[0]);
        nurndrq_vb[0].vb[0] = NULL;
    }
    if (nurndrq_vb[0].vb[1] != NULL) {
        ((NURNDRQVBOBJ *)nurndrq_vb[0].vb[1])->lpVtbl->Release(nurndrq_vb[0].vb[1]);
        nurndrq_vb[0].vb[1] = NULL;
    }
    if (nurndrq_vb[1].vb[0] != NULL) {
        ((NURNDRQVBOBJ *)nurndrq_vb[1].vb[0])->lpVtbl->Release(nurndrq_vb[1].vb[0]);
        nurndrq_vb[1].vb[0] = NULL;
    }
    if (nurndrq_vb[1].vb[1] != NULL) {
        ((NURNDRQVBOBJ *)nurndrq_vb[1].vb[1])->lpVtbl->Release(nurndrq_vb[1].vb[1]);
        nurndrq_vb[1].vb[1] = NULL;
    }
}

/* Sets the coordinate mode for screen-space vertices at the top of the mode stack:
 * 0 scales the PS2's virtual screen to the viewport, 1 centres PS2 coordinates on it,
 * 2 maps them one to one (12.4 fixed point to pixels). */
// FUNCTION: BIONICLE 0x550d00
__inline void NuRndrSetCoordMode(int mode) {
    NUVIEWPORT *vp;

    vp = NuVpGetCurrentViewport();
    nurndr_coord_mode[nurndr_coord_sp] = mode;
    switch (mode) {
    case 0:
        nurndr_coord_scale_x = vp->width / (PS2_VREZ_W * 16.0f);
        nurndr_coord_scale_y = vp->height / (PS2_VREZ_H * 16.0f);
        nurndr_coord_offset_x = vp->x * 0.0625f;
        nurndr_coord_offset_y = vp->y * 0.0625f;
        break;
    case 1:
        nurndr_coord_scale_x = vp->width * 0.03125f;
        nurndr_coord_scale_y = vp->height * 0.03125f;
        nurndr_coord_offset_x = vp->x * 0.0625f + nurndr_coord_scale_x;
        nurndr_coord_offset_y = vp->y * 0.0625f + nurndr_coord_scale_y;
        break;
    case 2:
        nurndr_coord_scale_x = vp->width * 0.0625f;
        nurndr_coord_scale_y = vp->height * 0.0625f;
        nurndr_coord_offset_x = vp->x * 0.0625f;
        nurndr_coord_offset_y = vp->y * 0.0625f;
        break;
    }
}

/* Starts a frame: switches to the other Direct3D buffers and empties the streams and
 * queues. */
// FUNCTION: BIONICLE 0x551290
void NuRndrQueueReset(void) {
    if (nurndrq_tail3d != NULL) {
        nurndrq_frame = 1 - nurndrq_frame;
        nurndrq_vb[0].ptr = nurndrq_vb[0].base;
        nurndrq_vb[0].end = (unsigned char *)((NUVTX_TLTC1 *)nurndrq_vb[0].base + nurndrq_vb[0].count);
        nurndrq_vb[1].ptr = nurndrq_vb[1].base;
        nurndrq_vb[1].end = (unsigned char *)((NUVTX_TLCTC1 *)nurndrq_vb[1].base + nurndrq_vb[1].count);
        nurndrq_cmd_buff->intaddr = nurndrq_cmd_first;
        nurndrq_tail2d = &nurndrq_head2d;
        nurndrq_tail3d = &nurndrq_head3d;
        nurndrq_vb[1].start = 0;
        nurndrq_vb[0].start = 0;
        nurndrq_need_identity = 1;
    }
}

/* Sets up the coordinate mode stack, the vertex streams and the command arena from buff. */
// FUNCTION: BIONICLE 0x551330
void NuRndrQueueInit(VARIPTR *buff) {
    nurndr_coord_sp = 0;
    NuRndrSetCoordMode(1);
    nurndrq_vb[0].count = nurndrq_max_vtx2d;
    nurndrq_vb[1].count = nurndrq_max_vtx3d;
    nurndrq_vb[0].base = (unsigned char *)((buff->intaddr + 3) & ~3);
    buff->intaddr = (buff->intaddr + 3) & ~3;
    buff->intaddr += nurndrq_vb[0].stride * nurndrq_max_vtx2d;
    nurndrq_vb[1].base = (unsigned char *)((buff->intaddr + 3) & ~3);
    buff->intaddr = (buff->intaddr + 3) & ~3;
    buff->intaddr += nurndrq_vb[1].stride * nurndrq_max_vtx3d;
    nurndrq_frame = 0;
    nurndrq_cmd_mem = (buff->intaddr + 3) & ~3;
    buff->intaddr = (buff->intaddr + 3) & ~3;
    buff->intaddr += nurndrq_cmd_size;
    nurndrq_vb[1].start = 0;
    nurndrq_vb[0].start = 0;
    nurndrq_cmd_buff = &nurndrq_cmd_ptr;
    nurndrq_cmd_first = nurndrq_cmd_mem;
    nurndrq_cmd_end = nurndrq_cmd_mem + nurndrq_cmd_size;
    nurndrq_cmd_ptr.intaddr = nurndrq_cmd_mem;
    nurndrq_tail2d = &nurndrq_head2d;
    nurndrq_tail3d = &nurndrq_head3d;
    nurndrq_need_identity = 1;
}
