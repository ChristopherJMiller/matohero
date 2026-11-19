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
 * fields the fixups touch are placed). Their pointers are file offsets until fixed up. */
typedef struct nuprimpc_s {
    struct nuprimpc_s *next;
    int unknown_04[2];
    int flag; /* set to 1 on fixup */
    int unknown_10[(0x50 - 0x10) / 4];
} NUPRIMPC;

typedef struct nublendgeompc_s {
    int count;
    int *offsets; /* count self-relative offsets */
    int *unknown_08;
    int *unknown_0c;
    int vbuf; /* index of its vertex buffer, -1 for none */
} NUBLENDGEOMPC;

typedef struct nugeompc_s {
    struct nugeompc_s *next;
    struct numtl_s *mtl;
    int mtl_id;
    int unknown_0c[(0x2c - 0xc) / 4];
    NUPRIMPC *prim;
    int unknown_30[2];
    NUBLENDGEOMPC *blend;
    void *index_buffer;
    int unknown_40;
    unsigned int num_vbufs;
    int vbufs[(0x98 - 0x48) / 4]; /* indices of vertex buffers, then the buffers */
} NUGEOMPC;

typedef struct nufaceongeompc_s {
    struct nufaceongeompc_s *next;
    struct numtl_s *mtl;
    int mtl_id;
    int unknown_0c;
    int data; /* an offset until fixed up */
} NUFACEONGEOMPC;

typedef struct nugobjpc_s {
    int unknown_00[3];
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
