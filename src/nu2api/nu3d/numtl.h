#ifndef NUMTL_H
#define NUMTL_H

#include "nugscn.h"

/* PS2: nu3d/ps2/numtl.c. Materials: render state plus a texture. */

typedef struct rndrstream_s RNDRSTREAM;

/* PS2 layout; the PC's masks on NUMTL+0x40 use the same bits. */
typedef struct numtlattrib_s {
    unsigned int alpha : 4;
    unsigned int filter : 2;
    unsigned int fx : 2;
    unsigned int utc : 2;
    unsigned int vtc : 2;
    unsigned int cull : 2;
    unsigned int zmode : 2;
    unsigned int lighting : 2;
    unsigned int colour : 1;
    unsigned int fill : 1;
    unsigned int atst : 3;
    unsigned int aref : 8;
    unsigned int afail : 2;
    unsigned int uvmode : 1;
    unsigned int ot : 1;
    unsigned int shade : 1;
    unsigned int date : 1;
    unsigned int datm : 1;
    unsigned int trackskin : 1;
    unsigned int only2d : 1;
    unsigned int fastblend : 1;
    unsigned int sortpri : 1;
    unsigned int stencil_shadows : 2;
    unsigned int sticky : 1;
    unsigned int mtl_layers : 8;
    unsigned int pad : 10;
} NUMTLATTRIB;

/* Something a PC material holds geometry through (layout ours; only next and the handle
 * that is released are known). */
typedef struct numtlgeomref_s {
    struct numtlgeomref_s *next;
    int unknown_04[7];
    void *geom;
} NUMTLGEOMREF;

/* What a render item's fields at 0x20 and 0x34 point to, as far as numtl.c sees them
 * (PC; names and layout ours). */
typedef struct nurndritemmtlref_s {
    int unknown_00;
    struct numtl_s *mtl;
} NURNDRITEMMTLREF;

/* A colour with 1.0 after it, as the shader takes them. */
typedef struct nurndritemcol_s {
    NUCOLOUR3 col;
    float one;
} NURNDRITEMCOL;

typedef struct nurndritemgeom_s {
    NUMTX view;            /* 0x000 */
    NUMTX projection;      /* 0x040 */
    NUMTX viewproj;        /* 0x080 */
    NUMTX world;           /* 0x0c0 (the item's matrix, copied in by its draw handler) */
    float alpha;           /* 0x100 */
    NUVEC light_dir[3];    /* 0x104 the directional lights as the shader takes them */
    NURNDRITEMCOL light_col[3]; /* 0x128 their colours */
    NURNDRITEMCOL ambient; /* 0x158 */
    NUMTX specular;        /* 0x168 */
    int unknown_1a8;       /* NuRndIsReflectionGobj at queue time */
    struct numtl_s *mtl;   /* the material it's drawn with, if not its own */
} NURNDRITEMGEOM;

/* Something to draw with a material (PC; drawn by pc/nurndr's item renderer, which
 * isn't decompiled yet; name and layout ours past next). */
typedef struct nurndritem_s {
    struct nurndritem_s *next;
    int type;
    int flags;
    int unknown_0c;
    int unknown_10;
    short unknown_14; /* 1 */
    short unknown_16;
    short unknown_18; /* set from the material's bytes at 0x24 and 0x25 */
    short unknown_1a;
    void *unknown_1c; /* the matrix, or the array of them */
    NUGEOM *unknown_20; /* the geometry (its mtl is the item's unless unknown_24 says otherwise) */
    NURNDRITEMMTLREF *unknown_24; /* the material, when unknown_20 is NULL */
    void *unknown_28;
    int effect; /* the PCEFFECT slot to draw with (0: none) */
    short unknown_30; /* the number of matrices of an item of type 9 */
    short unknown_32;
    NURNDRITEMGEOM *unknown_34;
} NURNDRITEM;

/* A shader layer's UV animation, as the PS2's per-material fields (PC; mode 1 holds the
 * offset at du/dv, 2 scrolls it by su/sv per second, 3 and 4 swing it by sine and
 * cosine). */
typedef struct nushaderlayeranim_s {
    unsigned char uanmmode;
    unsigned char vanmmode;
    short pad;
    float du;
    float dv;
    float su;
    float sv;
} NUSHADERLAYERANIM;

/* The bit fields of a shader description's first word (names ours: they are what the shader
 * cache's filter view tests; layers 1 to 3 have a flag each, layer 0 has the inverse). */
typedef struct NUSHADERDESCFLAGS {
    unsigned int blend : 1;
    unsigned int b1 : 1;
    unsigned int b2 : 1;
    unsigned int b3 : 1;
    unsigned int b4 : 1;
    unsigned int b5 : 1;
    unsigned int layer1 : 1;
    unsigned int layer2 : 1;
    unsigned int layer3 : 1;
    unsigned int b9 : 1;
    unsigned int b10 : 1;
    unsigned int b11 : 1;
    unsigned int b12 : 1;
    unsigned int b13 : 1;
    unsigned int b14 : 1;
    unsigned int no_layer0 : 1;
    unsigned int b16 : 1;
    unsigned int b17 : 1;
    unsigned int b18 : 1;
    unsigned int extra_pass : 1;
    unsigned int f20 : 12;
} NUSHADERDESCFLAGS;

/* The bit fields of unknown_100 (names ours): the vertex format features the shader needs. */
typedef struct NUSHADERDESCBITS {
    unsigned int f0 : 2;
    unsigned int group_a : 2;
    unsigned int f4 : 2;
    unsigned int flag6 : 1; /* the two tested together are `flag6 || flag7` in the original */
    unsigned int flag7 : 1;
    unsigned int f8 : 1;
    unsigned int uvsets : 2;
    unsigned int f11 : 5;
    unsigned int skin0 : 1;
    unsigned int skin1 : 1;
    unsigned int plain : 1;
    unsigned int f19 : 1;
    unsigned int f20 : 2;
    unsigned int skin_alt : 1;
    unsigned int f23 : 1;
    unsigned int f24 : 1;
    unsigned int f25 : 7;
} NUSHADERDESCBITS;

/* The fields of the PC's shader description up to unknown_100 (0x100 bytes of ints, floats and bytes: the same on
 * both pointer sizes). NUSHADERMTLDESC begins with them, and a material's copy of its description is them
 * (NUMTL.desc, NUSHADERMTLDESCHEAD). Names ours, from the shader parameters each feeds (pc_shader_semantics, as
 * PCShaderSetMaterialParameters uploads them) and the shader compiler's definitions. A texture field is an index + 1
 * into the material's anim_textures; a colour is packed, red in the low byte. */
#define NUSHADERMTLDESC_HEAD                                                                                           \
    union {                                                                                                            \
        unsigned int flags;                                                                                            \
        NUSHADERDESCFLAGS fb;                                                                                          \
    };                                                                                                                 \
    int layer_tex[4];                 /* 0x04 LAYERn_SAMPLER */                                                        \
    unsigned int layer_diffuse[4];    /* 0x14 LAYERn_DIFFUSE */                                                        \
    float layer_alpha[4];             /* 0x24 LAYERn_K_DIFFUSE's w */                                                  \
    float layer_k_diffuse[4];         /* 0x34 LAYERn_K_DIFFUSE's x, y and z */                                         \
    unsigned char layer1_combine;     /* 0x44 COMBINE_OP_1 (0xff: none); bytes, not an array: /GS guards one */      \
    unsigned char layer2_combine;     /* COMBINE_OP_2 */                                                               \
    unsigned char layer3_combine;     /* COMBINE_OP_3 */                                                               \
    unsigned char bitangent_flip;     /* 0x47 BITANGENT_FLIP: 0 for 1.0, else -1.0 */                                  \
    int specular_tex;                 /* 0x48 SPECULAR_SAMPLER */                                                      \
    int surface_tex;                  /* 0x4c SURFACE_SAMPLER */                                                       \
    int envmap_tex;                   /* 0x50 ENVMAP_SAMPLER_CUBE (if the flags take no phong or cube map) */          \
    int shinemap_tex;                 /* 0x54 PS2_SHINEMAP_SAMPLER */                                                  \
    int vtf_tex;                      /* 0x58 VERTEX_FETCH_SAMPLER (the vertex shader's) */                            \
    int vtf_normal_tex;               /* 0x5c VTF_NORMAL_SAMPLER */                                                    \
    float vtf_k_height;               /* 0x60 VTF_K_HEIGHT */                                                          \
    float vtf_k_normal;               /* 0x64 VTF_K_NORMAL */                                                          \
    union {                                                                                                            \
        struct {                                                                                                       \
            unsigned int ambient_colour;      /* 0x68 AMBIENT_COLOR */                                                 \
            unsigned int incandescent_colour; /* 0x6c INCANDESCENT_COLOR */                                            \
            unsigned int refraction_colour;   /* 0x70 REFRACTION_COLOR (its alpha refraction_alpha) */                 \
            unsigned int specular_colour;     /* 0x74 SPECULAR_SPECULAR */                                             \
        };                                                                                                             \
        unsigned int colour_words[4]; /* the four as the shader key takes them */                                      \
    };                                                                                                                 \
    union {                                                                                                            \
        struct {                                                                                                       \
            float specular_k_specular;  /* 0x78 SPECULAR_K_SPECULAR */                                                 \
            float specular_k_cos_power; /* 0x7c SPECULAR_K_COS_POWER */                                                \
            float surface_k_normal;     /* 0x80 SURFACE_K_NORMAL */                                                    \
            float parallax_scale;       /* 0x84 SURFACE_PARALLAX_SCALE */                                              \
            float envmap_factor;        /* 0x88 ENVMAP_FACTOR */                                                       \
            float envmap_lighting;      /* 0x8c ENVMAP_LIGHTING */                                                     \
            float fresnel_k_fresnel;    /* 0x90 FRESNEL_K_FRESNEL */                                                   \
            float fresnel_k_power;      /* 0x94 FRESNEL_K_FRESNEL_POWER */                                             \
            float parallax_bias;        /* 0x98 SURFACE_PARALLAX_BIAS */                                               \
            float refraction_k_index;   /* 0x9c REFRACTION_K_INDEX */                                                  \
            int unknown_0a0;                                                                                           \
            float refraction_alpha;     /* 0xa4 */                                                                     \
        };                                                                                                             \
        unsigned int factor_words[12]; /* 0x78 to 0xa7 as the shader key takes them: the bits */                       \
    };                                                                                                                 \
    unsigned char unknown_0a8;                                                                                         \
    unsigned char surface_uvset;    /* 0xa9 SURFACE_UVSET: a UV set, from 1 */                                         \
    unsigned char specular_uvset;   /* 0xaa SPECULAR_UVSET */                                                          \
    unsigned char layer1_uvset;     /* 0xab LAYER1_UVSET */                                                            \
    unsigned char layer2_uvset;     /* 0xac LAYER2_UVSET */                                                            \
    unsigned char layer3_uvset;     /* 0xad LAYER3_UVSET */                                                            \
    unsigned char vtf_normal_uvset; /* 0xae VTF_NORMAL_UVSET */                                                        \
    unsigned char unknown_0af;                                                                                         \
    int unknown_0b0[(0xd0 - 0xb0) / 4];                                                                                \
    int layer_tid[4];        /* -1 for an unused layer (names ours) */                                                 \
    float layer_uv[4][2];    /* each layer's UV offset (UV_OFFSETn), animated by NuMtlAnimate */

typedef struct nushadermtldeschead_s {
    NUSHADERMTLDESC_HEAD
} NUSHADERMTLDESCHEAD;

/* The PC's shader description (0x158 bytes where pointers are 4; differs from saga's). */
typedef struct nushadermtldesc_s {
    NUSHADERMTLDESC_HEAD
    union {
        unsigned int unknown_100; /* bits */
        NUSHADERDESCBITS bits;
    };
    bh_intptr_t unknown_104; /* the shader built from it in a material's copy (NUMTL.shader) */
    union {
        NUSHADERLAYERANIM layer[4];
        double align; /* something 8-byte aligned: users align their frames */
    } anim;
} NUSHADERMTLDESC;

/* NUMTL.desc's alignment: the description's, 8 where pointers are 8 bytes (its unknown_104 is the shader), none more
 * than its fields' where they are 4. */
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 8
#define NUMTL_DESC_ALIGN __attribute__((aligned(8)))
#else
#define NUMTL_DESC_ALIGN
#endif

/* PC layout, only the fields placed so far. The PS2 has a RNDRSTREAM rs at 0x124; on PC
 * the font code passes the address 4 bytes in where it passes rs, and the field there
 * holds the material's list of render items. */
struct numtl_s {
    short used : 1; /* the PS2 also has sbexists before renderplane */
    short fromblock : 1;
    short intalloc : 1;
    short zupd : 1;
    short renderplane : 8;
    short pad : 4;
    short unknown_02;
    NURNDRITEM *rs; /* items drawn with the material (the font code passes this address
                     * as a RNDRSTREAM *; PS2: rs at 0x124) */
    NUMTLGEOMREF *unknown_08; /* PC geometry the material owns, released with it */
    NUMTLGEOMREF *unknown_0c;
    NUMTLGEOMREF *unknown_10; /* a list of them */
    int unknown_14[(0x24 - 0x14) / 4];
    unsigned char unknown_24; /* copied to render items (NuMtlAddRndrItemEx) */
    unsigned char unknown_25;
    short unknown_26;
    struct numtl_s *snext; /* the list of materials (as on PS2) */
    struct numtl_s *slast;
    struct numtl_s *next; /* the next pass of a multi-pass material */
    int unknown_34[2];
    NUDISPLAYLIST *dlist_mtl; /* the material's list in a dynamic scene */
    NUMTLATTRIB attrib;
    unsigned char unknown_48[0x54 - 0x48];
    NUCOLOUR3 diffuse;
    float power; /* specular power (PS2: after the fx fields; FX_ATTRIBUTES' x) */
    float unknown_64; /* FX_ATTRIBUTES' y */
    float unknown_68; /* scaled for "misc/things.nup" (NuGScnLoadFix) */
    float unknown_6c;
    void **anim_textures; /* Direct3D textures for an animated tid (bit 15 set; name ours) */
    float alpha;
    short tid; /* int on PS2 */
    short sort_pri;
    short K; /* PS2 names */
    unsigned char L;
    unsigned char uanmmode; /* PS2 names; 4-bit fields there */
    unsigned char vanmmode;
    unsigned char unknown_81[3];
    float du;
    float dv;
    float su;
    float sv;
    int unknown_94[(0x9c - 0x94) / 4];
    char context;
    unsigned char fxid; /* the shader effect: 0x81 and 0x85 are specular */
    unsigned char special_id; /* index into nurndr_forced_mtl_table */
    unsigned char unknown_9f;
    unsigned int fb_mask; /* PS2 name: 0xff000000, or 0 for attrib.fill */
    int unknown_a4[(0xac - 0xa4) / 4];
    float uoffset; /* the animated UV offset (names ours) */
    float voffset;
    int unknown_b4; /* set when the material has a shader description */
    /* 0xb8: the material's shader description, a NUSHADERMTLDESC laid out as its four parts: its head (desc), then
     * shader_flags, shader and anim (checked below), as NuMtlShaderDescInit, NuMtlSetShaderDescPS and the shader
     * manager take it whole (MTLDESC). The head alone, since the description's double would pad NUMTL past its 0x214
     * bytes; where pointers are 8 bytes it is 8-aligned, as the description is, so the shader lies where the
     * description has it. */
    NUMTL_DESC_ALIGN NUSHADERMTLDESCHEAD desc;
    unsigned int shader_flags; /* the description's unknown_100; a forced material stands
                                * in directly only if these agree */
    bh_intptr_t shader; /* the description's unknown_104: the shader built from it (a PCSHADEROBJECT) */
    NUSHADERLAYERANIM anim[4]; /* 0x1c0: the description's anim.layer, each layer's UV animation */
    void *unknown_210; /* looked up from shader_flags (0x214 bytes in all: NuQFntCreate
                        * copies whole ones) */
};

/* A material's shader description whole: the four parts as one NUSHADERMTLDESC (numtl.c, nutexanm.c, the effects'
 * and creatures' materials). */
#define MTLDESC(mtl) ((NUSHADERMTLDESC *)&(mtl)->desc)
/* The parts' places against the description's, on both pointer sizes (cl has no offsetof here), and cl's. */
#ifdef __clang__
#define NUMTL_DESC_AT(f) (__builtin_offsetof(NUMTL, f) - __builtin_offsetof(NUMTL, desc))
typedef char numtl_chk_desc[sizeof(NUSHADERMTLDESCHEAD) == __builtin_offsetof(NUSHADERMTLDESC, unknown_100) &&
                                    NUMTL_DESC_AT(shader_flags) == __builtin_offsetof(NUSHADERMTLDESC, unknown_100) &&
                                    NUMTL_DESC_AT(shader) == __builtin_offsetof(NUSHADERMTLDESC, unknown_104) &&
                                    NUMTL_DESC_AT(anim) == __builtin_offsetof(NUSHADERMTLDESC, anim) &&
                                    NUMTL_DESC_AT(unknown_210) == sizeof(NUSHADERMTLDESC)
                                ? 1
                                : -1];
#undef NUMTL_DESC_AT
/* The head's fields where the shader compiler and the shader key read them (no pointer before them: the same on
 * both sizes). */
typedef char numtl_chk_head[__builtin_offsetof(NUSHADERMTLDESCHEAD, layer1_combine) == 0x44 &&
                                    __builtin_offsetof(NUSHADERMTLDESCHEAD, bitangent_flip) == 0x47 &&
                                    __builtin_offsetof(NUSHADERMTLDESCHEAD, vtf_k_height) == 0x60 &&
                                    __builtin_offsetof(NUSHADERMTLDESCHEAD, colour_words) == 0x68 &&
                                    __builtin_offsetof(NUSHADERMTLDESCHEAD, specular_colour) == 0x74 &&
                                    __builtin_offsetof(NUSHADERMTLDESCHEAD, factor_words) == 0x78 &&
                                    __builtin_offsetof(NUSHADERMTLDESCHEAD, refraction_alpha) == 0xa4 &&
                                    __builtin_offsetof(NUSHADERMTLDESCHEAD, surface_uvset) == 0xa9 &&
                                    __builtin_offsetof(NUSHADERMTLDESCHEAD, vtf_normal_uvset) == 0xae &&
                                    __builtin_offsetof(NUSHADERMTLDESCHEAD, layer_tid) == 0xd0
                                ? 1
                                : -1];
#endif
typedef char numtl_chk_desc_i686[BH_LAYOUT32((int)&((NUMTL *)0)->desc == 0xb8 && (int)&((NUMTL *)0)->shader_flags == 0x1b8 &&
                                             (int)&((NUMTL *)0)->anim == 0x1c0 && sizeof(NUMTL) == 0x214 &&
                                             sizeof(NUSHADERMTLDESCHEAD) == 0x100 && sizeof(NUSHADERMTLDESC) == 0x158)
                                     ? 1
                                     : -1];



extern int numtl_renderplane;
extern NUMTL *numtl_defaultmtl3d;
extern NUMTL *numtl_defaultmtl2d;
extern NUMTL *numtl_defaultmtl2dblend;

/* pc/numtl.c */
void NuMtlInit(void);
void NuMtlRelease(void);
NUMTL *NuMtlCreateBuff(int cnt, VARIPTR *buff, VARIPTR buffend);
void NuMtlCreateDefault(void);
void NuMtlInsert(NUMTL *sm, int renderplane);
void NuMtlRemove(NUMTL *mtl);
void NuMtlCountRelease(void);
void NuMtlAdd(NUMTL *mtl);
void NuMtlAnimate(float timestep);
void NuMtlAnimateSetMask(int mask);
void NuMtlAnimateSetSpeedScale(float scale);
void NuMtlDetachMtl(NUMTL *host);
int NuMtlSetCurrentRenderPlane(int renderplane);
void NuMtlSetAlphaTest(NUMTL *mtl);
void NuMtlSetAlphaFail(NUMTL *mtl);
NUMTL *NuMtlCreateEx(int cnt, int renderplane);
NUMTL *NuMtlCreate(int cnt);
void NuMtlSetShaderDescPS(NUMTL *mtl, NUSHADERMTLDESC *desc);
void NuMtlUpdate(NUMTL *mtl);
void NuMtlAddEx(NUMTL *mtl, int renderplane);
void NuMtlDestroy(NUMTL *mtl);

/* pc/numtl.c: drawing the frame's materials (names ours). */
void NuMtlAddFxItem(NUMTL *mtl, NURNDRITEM *item);
void NuMtlAddRndrItem(NUMTL *mtl, NURNDRITEM *item);
void NuMtlAddRndrItemEx(NUMTL *mtl, NURNDRITEM *item);
void NuMtlSetCullOption(int enable);
void NuMtlRenderSorted(int first, int last);
void NuMtlRenderItems(int renderplane);
void NuMtlRender(void);
extern int numtl_rndr_once_hi;
extern int numtl_rndr_once_lo;

void NuMtlSetRenderStates(NUMTL *mtl);

/* Not decompiled yet (nu3d_stubs.c; names ours). */
void NuRndrFogBlack(void);
void NuRndrFogRestore(void);
int NuRndrFxItemsDisabled(void);
float NuRndrItemDistance(NURNDRITEM *item);

/* pc/numtl.c: PC variants of a material, one per vertex shader it's drawn with (names
 * ours). */
void NuMtlVariantsInit(int count, VARIPTR *buff, VARIPTR *buffend);
NUMTL *NuMtlFindVariant(NUMTL *forced, unsigned int shader);
void NuMtlCreateVariants(NUMTL *forced, unsigned int *shaders, int n, ...);
NUMTL *NuMtlGetForcedVariant(NUMTL *mtl, NUMTL *forced);
NUMTL *NuMtlGetVariant(NUMTL *forced, unsigned int shader);

void NuMtlShaderDescInit(NUMTL *mtl, int flags);
void NuMtlShaderUpdate(NUMTL *mtl);

/* Not decompiled yet (nu3d_stubs.c; names ours unless PS2). */
void NuShaderMtlDescInit(NUSHADERMTLDESC *desc);
void NuPCShaderRelease(bh_intptr_t shader);
bh_intptr_t NuPCShaderCreate(NUSHADERMTLDESC *desc, NUMTL *mtl);
void NuTexSetMtl(NUMTL *mtl);
void NuPCGeomRelease(void *geom);
void *NuPCShaderLookup(unsigned int flags);

#endif
