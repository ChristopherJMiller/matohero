#ifndef NUGSCN_H
#define NUGSCN_H

#include "numath.h"
#include "nufile.h"
#include "nutypes.h"

/* Scene types (PS2 prototype layouts). Only what the decompiled code uses so far; the
 * scene itself (NUGSCN, 0x1e8 bytes) is still opaque. */

typedef struct numtl_s NUMTL;
typedef struct nugscn_s NUGSCN;
typedef struct nudisplayscene_s NUDISPLAYSCENE;
typedef struct nuglobalrndrstate_s NUGLOBALRNDRSTATE;

typedef struct nucolour3_s {
    float r;
    float g;
    float b;
} NUCOLOUR3;

/* The render state a material list was last drawn with (PS2 layout). */
typedef struct nurndrstate_s {
    int gs_bot;
    int gs_top;
    NUMTL *mtl;
    unsigned short unused;
    unsigned char *mpg;
    int tid;
    int gs_ptr;
    unsigned short texture_slots;
    short konst_id;
    int global_id;
    short lights_id;
    short lights_type;
    short lights_specular_id;
    short lights_fx_id;
    short camera_id;
    short fog_id;
    short vertexgroups_id;
    short reflection_id;
} NURNDRSTATE;

/* The render state shared by the display lists: the PS2 layout without the padding that
 * aligns view to 16 bytes there (0x1a0 bytes on PS2, 0x198 here). Each part's state
 * pointer caches what was built from it; the setters clear it and bump the part's id in
 * state and state.global_id. */
struct nuglobalrndrstate_s {
    NURNDRSTATE state;
    void *light_state;
    NUCOLOUR3 ambient_intensity;
    NUVEC light_direction[3];
    NUCOLOUR3 light_intensity[3];
    float global_specular;
    NUMTX specular_mtx;
    NUVEC specular_intensity;
    void *lights_state_diffuse;
    void *lights_state_specular;
    void *lights_state_fx;
    unsigned int const_alpha_enabled;
    float const_alpha;
    NUMTL *const_alpha_mtl;
    unsigned int const_tint_enabled;
    NUCOLOUR3 const_tint;
    void *camera_state;
    NUMTX view; /* 0x108 (PS2: 0x110) */
    float proj_00;
    float proj_11;
    float proj_22;
    float proj_23;
    float proj_32;
    void *fog_state;
    int fog_enabled;
    float fog_near;
    float fog_far;
    unsigned int fog_rgba;
    float fog_density;
    void *konst_state;
    float vpx;
    float vpy;
    float vpw;
    float vph;
    int reflection;
    void *reflection_state;
    int pad[2];
};

/* A display list command (PC layout: the PS2 has a size first and type/id at 2/3). type
 * picks the handler (0x80 + index), id what NuDisplayListExecute does with it. */
typedef struct nudisplaylistitem_s {
    unsigned char type;
    unsigned char id;
    unsigned short size;
    void *next;
    unsigned int p[2];
} NUDISPLAYLISTITEM;

typedef void (*NUDISPLAYLISTITEMFN)(void *data);

/* Per-material display list (PS2 layout). */
typedef struct nudisplaylist_s {
    NUDISPLAYSCENE *dlist;
    int mtl_id;
    NURNDRSTATE *state;
    NUDISPLAYLISTITEM *mtl_item;
    NUDISPLAYLISTITEM *first;
    NUDISPLAYLISTITEM *mtl_last;
    NUDISPLAYLISTITEM *dyn_geom;
    unsigned int texture_slots;
    int can_be_updated : 1;
    int pad : 31;
    NUDISPLAYLISTITEM *add_item;
    NUDISPLAYLISTITEM *scene_first[2];
    NUDISPLAYLISTITEM *scene_next;
    int scene_buffer;
    int nscene_items;
    int expansion_5;
    int expansion_6;
} NUDISPLAYLIST;

/* A sort priority's run of materials; the global list is ordered by sort_pri. */
typedef struct nusortpri_s {
    int sort_pri;
    NUDISPLAYLISTITEM *items;
    struct nusortpri_s *sys_next;
    struct nusortpri_s *sys_last;
    struct nusortpri_s *dlist_next;
    int used : 1;
    int rendered_this_frame : 1;
    int pad : 30;
    NUMTL *mtl;
    NUDISPLAYSCENE *display_scene;
    unsigned short nmtls;
    unsigned short mtl_first;
} NUSORTPRI;

/* Clip object of a display list special: materials and items it covers. */
typedef struct nuclipobject_s {
    unsigned int nclip_items;
    unsigned int *mtls;
    int *items;
} NUCLIPOBJECT;

/* PC vertex buffer ids of a geometry's extra streams (layout and names ours). The loader replaces the ids with
 * Direct3D buffers, so the slots are pointer-sized in the port builds (bh_uintptr_t: unsigned int under cl). An
 * object's blend shape is the same slot of its geometry seen another way (NUBLENDGEOMPC, NUGEOMDLSET). */
typedef struct nugeomvbset_s {
    int n;
    bh_uintptr_t vb[8];
    bh_uintptr_t vb_24;
    bh_uintptr_t vb_28;
#ifdef __clang__
    int counts[1]; /* 0x2c on i686: an int per pose after the set (the morph's draw reads one) */
#endif
} NUGEOMVBSET;

/* The int the morph's draw reads past the set (cl: at 0x2c + 4n, as the original reads it). */
#ifdef __clang__
#define NUGEOMVBSET_COUNT(vbset, n) ((vbset)->counts[n])
#else
#define NUGEOMVBSET_COUNT(vbset, n) (*(int *)((char *)(vbset) + 0x2c + (n) * 4))
#endif

/* Geometry of a graphics object (PC layout past mtl, names ours). The loader replaces
 * the buffer ids with the scene's Direct3D buffers. */
typedef struct nugeom_s {
    struct nugeom_s *next;
    NUMTL *mtl;
    int mtl_id;
    int unknown_0c;
    int nverts; /* of the vertex buffer (the count of a draw without an index buffer) */
    int unknown_14[3];
    bh_intptr_t unknown_20; /* an allocation NuPCGeomRelease frees */
    int unknown_24[(0x2c - 0x24) / 4];
    struct nugeomprim_s *prim;
    int unknown_30[2];
    NUGEOMVBSET *vbset; /* a display list's geometry holds a NUGEOMDLSET here */
    bh_uintptr_t ib; /* the index buffer's id, then the buffer */
    unsigned int pcflags; /* bit 0: fixed up by FixDisplayGeomCall */
    unsigned int nvb;
#ifdef __clang__
    /* the rest of the PC's 0x98 bytes, named in the port builds (docs/64bit.md 5, step 6) */
    bh_uintptr_t vb[8]; /* 0x48: nvb buffer ids (-1 for none), then the buffers; the data has at most 2 */
    int vbtype[8];      /* 0x68: each buffer's vertex type (GEOM_VTXTYPE reads the first) */
    int stride;         /* 0x88: the first buffer's vertex size */
    int unknown_8c[3];
#else
    unsigned int vb[1]; /* nvb of them */
#endif
} NUGEOM;

#define NUGEOM_VB_MAX 8 /* the buffers a PC NUGEOM has room for */

/* A geometry's primitive list entry (PC; 0x50 bytes, names ours). */
typedef struct nugeomprim_s {
    struct nugeomprim_s *next;
    int type; /* 2: a list of triangles, 3: a strip (drawn without an index buffer if unknown_08 is 0) */
    short unknown_08;
    short unknown_0a;
    int unknown_0c; /* set to 1 by the loader */
    int unknown_10;
    signed char nbones; /* the matrices of a skinned geometry's part (type 9 items) */
    char unknown_15;
    short bones[17]; /* their indices in the item's array of matrices */
    int primtype; /* the D3DPT: 4 or 5 */
    int vtxcount; /* the vertex buffer's vertices used (the stream's size is this times the vertex size) */
    int minindex; /* the draw call's arguments: */
    int numverts;
    int startindex;
    int primcount;
} NUGEOMPRIM;

#ifdef __clang__
/* A display list's geometry call (PC layout; names ours): here for port/loaders/scene.c, which converts it. cl's
 * build declares it in nugscn.c, as before: one type more in this header changes cl's code in a file that includes
 * it (vfx_ed.c's EffectsEdDrawTimeline: two loads swap) */
typedef struct nugeomcall_pc_s {
    int unknown_00[8];
    NUGEOM *geom;
    int unknown_24[4];
    void *unknown_34;
} NUGEOMCALLPC;
#endif

/* What a display list's geometry holds in place of the NUGEOMVBSET (layout ours). */
typedef struct nugeomdlset_s {
    int n;
    void **items;
    void *unknown_08;
    void *unknown_0c;
} NUGEOMDLSET;

/* One face-on sprite (0x18 bytes): a position, the half sizes and the vertex colour. */
typedef struct nufaceon_s {
    NUVEC pos;
    float width;
    float height;
    unsigned int colour;
} NUFACEON;

/* Face-on geometry (the PS2 layout without its DMA stream). */
typedef struct nufaceongeom_s {
    struct nufaceongeom_s *next;
    NUMTL *mtl;
    int mtl_id;
    int faceon_type;
    NUFACEON *faceons;
    int nfaceons;
    float faceon_radius;
} NUFACEONGEOM;

/* A graphics object; next_gobj chains the levels of detail. */
typedef struct nugobj_s {
    struct nugobj_s *sysnext;
    struct nugobj_s *syslast;
    int type;
    NUGEOM *geom;
    void *faceon_geom;
    float r;
    float r2;
    NUVEC min;
    NUVEC max;
    NUVEC cntr;
    float cntr_r;
    float cntr_r2;
    unsigned int flags;
    struct nugobj_s *next_gobj;
    union {
        NUVEC origin;
        struct {
            float dist;
            float dist2;
            unsigned short centre_at_origin : 1;
            unsigned short pad : 15;
        } lod;
    } exdata;
    struct nucolourref_s *colourref;
    int colourref_size;
    struct nucolourref_s *focolourref;
    int focolourref_size;
    int unknown_6c; /* PC only: the PC's NUGOBJ is 0x70 bytes */
} NUGOBJ;

typedef struct nuinstanim_s {
    NUMTX mtx;
    float tfactor;
    float tfirst;
    float tinterval;
    float ltime;
    unsigned int playing : 1;
    unsigned int backwards : 1;
    unsigned int waiting : 1;
    unsigned int repeating : 1;
    unsigned int oscillate : 1;
    unsigned int unused : 27;
    float fparam1;
    float prev_eval_time;
    unsigned short anim_ix;
    unsigned short instance_ix;
} NUINSTANIM;

typedef struct nuinstflags_s {
    unsigned int visible : 1;
    unsigned int onscreen : 1;
    unsigned int visitest : 1;
    unsigned int novisitest : 1;
    unsigned int nolospan : 1;
    unsigned int isspecial : 1;
    unsigned int polycliptest : 1;
    unsigned int occlusion : 3;
    unsigned int receives_shadows : 1;
    unsigned int floor_object : 1;
    unsigned int does_not_move : 1;
    unsigned int pad : 19;
} NUINSTFLAGS;

typedef struct nuinstance_s {
    NUMTX mtx;
    short objid;
    short drawdist;
    NUINSTFLAGS flags;
    NUINSTANIM *anim;
    short windscale;
    short windspeed;
} NUINSTANCE;

typedef struct nuspecial_s {
    NUMTX mtx;
    NUINSTANCE *instance;
    char *name;
    unsigned int flags;
} NUSPECIAL;

/* Specials outside the instance list (anim is (NUINSTANIM *)-1 when unset). */
typedef struct nuspecialobject_s {
    NUMTX mtx;
    NUMTX draw_mtx;
    NUVEC4 min;
    NUVEC4 max;
    NUVEC4 sphere;
    NUCLIPOBJECT *clip_objects;
    char *name;
    unsigned int flags;
    float *clip_range;
    int instance_ix;
    NUINSTANIM *anim;
    short wind_speed;
    short wind_scale;
    void *RigidBody;
} NUSPECIALOBJECT;

/* Bounding spheres and boxes of a scene's instances (PS2 layout). */
typedef struct nubounds_s {
    int nspheres;
    int nbounds;
    NUVEC4 *spheres;
    NUVEC4 *boxes;
} NUBOUNDS;

/* Display list of a scene (PS2 layout). */
struct nudisplayscene_s {
    char *name;
    int nitems;
    NUDISPLAYLISTITEM *items;
    int CRC;
    int nclip_objects;
    NUCLIPOBJECT *clip_objects;
    unsigned short *nclip_items;
    unsigned short *cliptags;
    int *tagoffset;
    unsigned int *mtl_clip;
    float *clip_range;
    float *farclip;
    unsigned char *clip_used[2];
    NUBOUNDS bounds; /* boxes: a min/max (or centre/extents) pair per special */
    char *visibility_flags;
    unsigned int nmtls;
    NUMTL **mtls;
    NUDISPLAYLIST **dlist_mtls;
    unsigned char *mtl_used[2];
    int nsort_pris;
    NUSORTPRI *sort_pris;
    unsigned int nstaticinstances;
    int nspecials;
    NUSPECIALOBJECT *specials;
    unsigned int used_this_frame : 1;
    unsigned int dynamic_used_this_frame : 1;
    unsigned int scene_used_this_frame : 1;
    unsigned int sorted_this_frame : 1;
    unsigned int scene_supports_instancing : 1;
    unsigned int mtl_layer_mask : 8;
    unsigned int is_a_clone : 1;
    unsigned int bounds_version : 1;
    unsigned int buffer : 1;
    unsigned int scene_specials : 1;
    unsigned int pad : 15;
    NUGSCN *gscene;
    void *ps;
    NUGLOBALRNDRSTATE *local_state;
    unsigned int NumInstances;
    unsigned char *SpecialFlags;
    void *mtl_anims;
};

/* Portals between rooms (layouts from the PS2 prototype). */
typedef struct nuroom_s {
    short *instances;
    NUVEC4 *plane_eqns;
    short *portals;
    short ninstances;
    unsigned char nplanes;
    unsigned char nportals;
    unsigned int contains_room : 1;
    unsigned int is_nested : 1;
    unsigned int is_visible : 1;
    unsigned int padbits : 29;
    unsigned char depth;
    unsigned char pad[3];
} NUROOM;

typedef struct nuportal_s {
    NUVEC4 plane_eqn;
    NUVEC *points;
    short npoints;
    short left_room;
    short right_room;
    char id;
    char pad;
    unsigned int flags;
} NUPORTAL;

typedef struct nufrustrum_s {
    NUMTX clip_planes[2]; /* the planes transposed, four per matrix */
    NUVEC4 *planes;
    NUVEC min;
    NUVEC max;
    short nplanes;
    short roomid;
} NUFRUSTRUM;

typedef struct nuportalinfo_s {
    int nportals;
    NUPORTAL *portals;
    int nrooms;
    NUROOM *rooms;
    int ninstances;
    short *instances;
    int nplanes;
    NUVEC4 *planes;
    int npoints;
    NUVEC *points;
    int nportal_index;
    short *portal_index;
    NUFRUSTRUM *frustra[16];
    int nfrustra;
    int camera_roomid;
    int max_depth;
    int version;
} NUPORTALINFO;

/* Prelighting data (PS2 layouts). */
typedef struct nuprelight_s {
    NUVEC direction;
    float intensity;
    NUVEC pos;
    int type;
    NUCOLOUR3 colour;
    unsigned char decay_rate;
    unsigned char pad[3];
} NUPRELIGHT;

typedef struct nuprelightinfo_s {
    int ngobjs;
    int nfgeoms;
    int ngeoms;
    int nvtx;
    short *geommtl;
    short *gobjgeom;
    short *fgeommtl;
    short *fgobjgeom;
    unsigned int *gobjvtxindex;
    void *vtx; /* NUVTX_PRELIGHT, 0x20 bytes each */
    int nface;
    short *findex;
    void *face;
    struct nucolourref_s *indices;
    int nlights[4];
    NUPRELIGHT *lights[4];
    int nmtls;
    void *mtls; /* NUPRELIGHTMTL, 0x70 bytes each */
    unsigned int nlight_sets;
    float gamma;
    float brightness;
    float ambient;
    int pad;
} NUPRELIGHTINFO;

/* A scene's visibility state (PS2 layout; the tree types are opaque here). */
typedef struct nuvisibility_s {
    int nobjects;
    void *octree;
    void *boxtree;
    void *occlusion;
    void *shadows;
    void *InstTree;
    NUPORTALINFO *portalsys;
    unsigned char *PortalVisiFlags; /* one bit per instance */
    unsigned char *visibuff;
    unsigned char *visiflags;
    unsigned int clipping_done : 1;
    unsigned int shadows_done : 1;
    unsigned int octree_done : 1;
    unsigned int boxtree_done : 1;
    unsigned int InstTree_done : 1;
    unsigned int portals_done : 1;
    unsigned int pad : 26;
} NUVISIBILITY;

/* Vertex colours a cross-fade steps through (PS2 layout). */
typedef struct nucolourref_s {
    unsigned int *addr;
    int count;
    unsigned int cols;
} NUCOLOURREF;

/* A named path of points. */
typedef struct nugspline_s {
    short len;
    short ptsize;
    char *name;
    char *pts;
} NUGSPLINE;

/* A loaded scene. The PC layout differs from the PS2's (display_list is at 0x1b4 on PC,
 * 0x1ac on PS2); only the fields used so far are placed. */
struct nugscn_s {
    int *tids;
    int numtid;
    NUMTL **mtls;
    int nummtl;
    int numgobj;
    NUGOBJ **gobjs;
    int numinstance;
    NUINSTANCE *instances;
    int numspecial;
    NUSPECIAL *specials;
    int numsplines; /* PS2 has splinedata before these */
    NUGSPLINE *splines;
    char *nametable;
    char unknown_034[0x40 - 0x34];
    int multirender_current; /* cleared each frame */
    NUINSTANIM *instanimblock;
    NUMTX *prev_eval_mtx; /* one per instance animation */
    struct nuanimdata_s **instanimdata;
    short ninstanims; /* at 0x44 on PS2 */
    short ninstanimdata;
    int numinstanceixs;
    short *instanceixs;
    char unknown_05c[0x6c - 0x5c];
    short crossfade; /* the cross-fade fields are 0x10 past the PS2's */
    short crossfaderate;
    int crossfadegobj;
    int crossfadefirst;
    NUCOLOURREF *crossfadecref;
    int do_crossfade;
    int use_crossfade_alpha;
    int crossfade_alpha;
    int crossfade_darken;
    int numtexanims;
    struct nutexanim_s *texanims;
    short *texanim_tids;
    int unknown_98;
    NUPORTALINFO portalinfo;
    NUPRELIGHTINFO prelight_info;
    void *appvisi;
    NUBOUNDS bounds;
    char unknown_1a4[0x1b4 - 0x1a4];
    NUDISPLAYSCENE *display_list;
    int nbinary;
    char **binary_names;
    void **binary_blocks;
    /* PC Direct3D objects the scene owns, released with it (names ours) */
    int ntextures;
    void **textures; /* Direct3D textures, laid over the file's texture descriptions */
    int nvbs;
    void **vbs; /* vertex buffers, by the id in a NUGEOM */
    int nibs;
    void **ibs; /* index buffers */
    int owns_gobjs; /* 1: NuGScnRemove destroys the gobjs too (name ours) */
    NUVISIBILITY visibility; /* placed by PortalVisiFlags at 0x1fc */
    void *KdTerrainBlock; /* PS2 names; the PS2 also has SpecialDataBlock */
    void *TerrainKd;
    void *DynoBlock;
    struct DynoSetData *DynoBlock2; /* gameapi/DynoSDK/Engine/DynoSetData.h */
};

/* Handle to a special: one of special/special_obj is set. */
typedef struct nuhspecial_s {
    NUGSCN *scene;
    NUSPECIAL *special;
    NUSPECIALOBJECT *special_obj;
} NUHSPECIAL;

/* nugscn_gen.c */
void ReadInstAnimBlockDlist(NUFILE fh, NUGSCN *gscene);
void ReadInstanceIDs(NUFILE fh, NUGSCN *gscene);
void ReadInstAnimBlock(NUFILE fh, NUGSCN *gscene);
int NuGScnNumSpecials(NUGSCN *gsc);
void NuGScnGetSpecial(NUHSPECIAL *spec, NUGSCN *gsc, int i);

/* pc/nugscn.c */
void NuGSceneProcessCrossFade(NUGSCN *sc);
void NuGScnSetPCParams(float a, float b, int c);
void NuGScnReleasePC(NUGSCN *scn);
void NuGScnRndr3(NUGSCN *scn);
void NuGScnRemove(NUGSCN *scn);
void *NuGScnBufferAllocAligned(int size, int alignment);
int NuGScnLoad(VARIPTR *buffer, VARIPTR buffend, char *gscfile);
NUGSCN *NuGScnRead(VARIPTR *buffer, VARIPTR buffend, char *gscfile);
NUGSCN *NuGScnLoadFix(void);
void FixDisplayScene(NUDISPLAYSCENE *ds, NUMTL **mtls, NUBOUNDS *bounds, NUGSCN *gscene);

#endif
