#ifndef NUHGOBJ_H
#define NUHGOBJ_H

#include "nuanim.h"

/* A point of interest: a locator attached to a joint (PS2 layout). */
typedef struct nupointofinterest_s {
    NUMTX offset;
    char *name;
    unsigned char parent_joint_ix;
    unsigned char pad[11];
} NUPOINTOFINTEREST;

/* A geometry object's parts as the PC's .ghp files hold them (layouts ours, only the
 * fields the fixups touch are placed). Their pointers are file offsets until fixed up.
 * They are the renderer's NUGOBJ, NUGEOM, NUGEOMPRIM, NUGEOMVBSET and NUFACEONGEOM seen
 * by the object loader, so in the port builds each field is as wide as the renderer's
 * (bh_intptr_t where an int holds a pointer: int under cl; port/loaders/ghg.c checks
 * the offsets on every port target). */
typedef struct nuprimpc_s {
    struct nuprimpc_s *next;
    int unknown_04[2];
    int flag; /* set to 1 on fixup */
    int unknown_10[(0x50 - 0x10) / 4];
} NUPRIMPC;

typedef struct nublendgeompc_s {
    int count;
    bh_intptr_t *offsets; /* count self-relative offsets, then each shape's address (0 for none) */
    int *unknown_08;
    int *unknown_0c;
    bh_intptr_t vbuf; /* index of its vertex buffer, -1 for none; then the buffer */
} NUBLENDGEOMPC;

typedef struct nugeompc_s {
    struct nugeompc_s *next;
    struct numtl_s *mtl;
    int mtl_id;
#ifdef __clang__
    int unknown_0c[(0x20 - 0xc) / 4];
    bh_intptr_t unknown_20; /* NUGEOM's: an allocation NuPCGeomRelease frees */
    int unknown_24[(0x2c - 0x24) / 4];
#else
    int unknown_0c[(0x2c - 0xc) / 4];
#endif
    NUPRIMPC *prim;
    int unknown_30[2];
    NUBLENDGEOMPC *blend;
    void *index_buffer;
    int unknown_40;
    unsigned int num_vbufs;
#ifdef __clang__
    bh_intptr_t vbufs[8]; /* indices of vertex buffers, then the buffers (NUGEOM's vb) */
    int vbtype[8];        /* NUGEOM's vbtype, stride and the rest of its 0x98 bytes */
    int stride;
    int unknown_8c[3];
#else
    int vbufs[(0x98 - 0x48) / 4]; /* indices of vertex buffers, then the buffers */
#endif
} NUGEOMPC;

typedef struct nufaceongeompc_s {
    struct nufaceongeompc_s *next;
    struct numtl_s *mtl;
    int mtl_id;
    int unknown_0c;
    bh_intptr_t data; /* an offset until fixed up */
} NUFACEONGEOMPC;

typedef struct nugobjpc_s {
#ifdef __clang__
    bh_intptr_t unknown_00[2]; /* NUGOBJ's sysnext, syslast */
    int unknown_08;
#else
    int unknown_00[3];
#endif
    NUGEOMPC *geoms;
    NUFACEONGEOMPC *faceongeoms;
    int unknown_14[(0x4c - 0x14) / 4];
    struct nugobjpc_s *next;
} NUGOBJPC;

typedef struct nulayerdata_s {
    char *name;
    NUGOBJPC **gobjs;
    NUGOBJPC *skin_gobj;
    NUGOBJPC **blend_gobjs;
    NUGOBJPC *blend_skin_gobj;
} NULAYERDATA;

/* A hierarchical (jointed) object, PS2 layout up to ps; the PC's 0xb8 bytes go on with
 * the Direct3D objects its geometry and textures live in (names ours). Pointer fields
 * whose types aren't decompiled yet are void *. */
struct nuhgobj_s {
    short *tids;
    int numtid;
    struct numtl_s **mtls;
    int nummtl;
    int loadtype;
    NUJOINTDATA *joints;
    NUMTX *T;
    NUMTX *INV_WT;
    unsigned char *joint_ixs;
    NULAYERDATA *layers;
    NUPOINTOFINTEREST *points_of_interest;
    unsigned char *poi_ixs;
    char *string_table;
    int string_table_size;
    float tbrdist;
    void *shadow_data;
    float sphere_radius;
    float sphere_yoff;
    NUVEC min;
    NUVEC max;
    float cylinder_yoff;
    float cylinder_height;
    float cylinder_radius;
    void *collision_data;
    int numtexanims;
    struct nutexanim_s *texanims;
    short *texanim_tids;
    unsigned char num_joints;
    unsigned char num_joint_ixs;
    unsigned char num_layers;
    unsigned char num_points_of_interest;
    unsigned char num_poi_ixs;
    unsigned char shadowoff;
    void *display_scene;
    void *specials;
    VARIPTR data_start;
    VARIPTR data_end;
    int nshadow_data;
    void *ps;
    void **d3d_textures; /* 0x9c: released with the object */
    void **vertex_buffers; /* 0xa0 */
    void *index_buffer; /* 0xa4 */
    int num_vertex_buffers; /* 0xa8 */
    int num_d3d_textures; /* 0xac */
    int nshadow_data_pc; /* 0xb0: the shadow records read (PS2: nshadow_data at 0x94) */
    void *display_scene_pc; /* 0xb4 */
};

void NuHGobjDestroy(NUHGOBJ *hgobj);
void NuHGobjPOILocalMtxFromIX(NUHGOBJ *hgobj, unsigned char poi_ix, NUMTX *mtx_array, NUMTX *mtx);
void NuGHGFixupGobj(VARIPTR start, NUGOBJPC *gobj, NUHGOBJ *hgo);
NUHGOBJ *NuGHGFixup(VARIPTR start, VARIPTR *ptr, VARIPTR end);
NUHGOBJ *NuGHGRead(char *fname, VARIPTR *opbuff, VARIPTR end);

void NuHGobjEvalAnim2(NUHGOBJ *hgobj, NUANIMDATA2 *animdata, float time, int njanims, NUJOINTANIM *janim, NUMTX *mtx_array);

#endif
