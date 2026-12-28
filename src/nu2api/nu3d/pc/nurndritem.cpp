#include "d3dCalls.h"
#include "d3dx9_api.h"
extern "C" {
#include "nucamera.h"
#include "numtl.h"
#include "nutex.h"
#include "nuvec.h"
}
#include "nushader.h"
#include "pcdisplay.h"

#include <math.h>
#include <string.h>

/* The PC's draw handlers for render items (names ours): each sets the geometry's streams
 * and indices, begins the item's effect and draws the geometry with each of its passes. */

extern "C" {
int NuPCVertexSize(int vtxtype);
void PCSetVertexDeclaration(int type);
NUGLOBALRNDRSTATE *RndrStateGetSharedGlobalState(void);
extern NUMTX nurndr_envrot;
extern NUMTX nurndr_unk_36071e0;
void NudxTx_GetTextureSurface(void *texture, int level, void **surface);
IDirect3DSurface9 *PCGetBackBuffer(void);
int NuRndrBeginScene(int hRT);
void NuRndrEndScene(void);
}

/* The vertex type and the vertex size of a geometry (fields of the PC's NUGEOM past its buffers; named in the port
 * builds, nugscn.h). */
#ifdef __clang__
#define GEOM_VTXTYPE(g) ((g)->vbtype[0])
#define GEOM_STRIDE(g) ((g)->stride)
#else
#define GEOM_VTXTYPE(g) (((int *)(g))[0x1a])
#define GEOM_STRIDE(g) (((int *)(g))[0x22])
#endif

/* The morph item's data as the skin handler sees it (names ours): two words, then the weight of
 * each blend shape. */
typedef struct nurndrblend_s {
    int unknown_00;
    int unknown_04;
    float weight[1];
} NURNDRBLEND;

/* Adds a blend shape's offset for the vertex at byte offset off, scaled by its weight, to the
 * vertex's sum (a blend shape with no data or no weight adds nothing). */
#define BLEND_ADD(sum, items, idx, t, weights, off)                                                      \
    if ((items)[t] != 0) {                                                                               \
        w = (weights)->weight[(idx)[t]];                                                                 \
        if (w != 0.0f) {                                                                                 \
            v = *(NUVEC *)((char *)(items)[t] + (off));                                                  \
            (sum).x = v.x * w + (sum).x;                                                                 \
            (sum).y = v.y * w + (sum).y;                                                                 \
            (sum).z = v.z * w + (sum).z;                                                                 \
        }                                                                                                \
    }

#ifdef __clang__
/* Whether a geometry's draw would read a buffer that isn't there (docs/linux.md 1.32): one that failed to create is
 * NULL (the loaders skip it), and the draws bind only the buffers that aren't, so the original draws such a
 * geometry with the last item's buffers in their place (the morph's streams 1 to 3, bound as they are, unbound).
 * The port builds draw nothing of it. indexed: 0 the draw takes no index buffer, 1 as its first primitive says (the
 * branches of the draws below), 2 it always does. */
static int bh_geom_unbuffered(NUGEOM *g, bh_uintptr_t vb0, int indexed) {
    NUGEOMPRIM *prim = g->prim;

    if (vb0 == 0) {
        return 1;
    }
    if (indexed == 1) {
        indexed = !(prim->type == 3 && prim->unknown_08 == 0) && !(prim->type == 2 && prim->unknown_08 == 0) &&
                  (prim->primtype == 4 || prim->primtype == 5);
    }
    return indexed && g->ib == 0;
}
#endif

/* Draws a skinned or morphing item (effect 9): the blend shapes are summed on the CPU into a
 * vertex buffer for stream 1, the lights, camera and matrices go to the material's shader as
 * its parameters, and the geometry is drawn once. */
// FUNCTION: BIONICLE 0x558f50
extern "C" void PCRndrDrawItemSkin(NURNDRITEM *item) {
    NUMTL *mtl;
    NUMTL *shmtl;
    NUMTL *forced;
    PCSHADEROBJECT *shader;
    NURNDRITEMGEOM *g;
    NUGEOMPRIM *prim;
    NUGEOMDLSET *dlset;
    NUGLOBALRNDRSTATE *rs;
    NUVEC *out;
    NUVEC *ld;
    NURNDRITEMCOL *lc;
    NUVEC dir;
    NUVEC col;
    float campos[4];
    float len;
    int stencil;
    int n;
    int t;
    int vtx;
    int off;
    int i;
    int cull;
    unsigned int flags;

#ifdef __clang__
    if (bh_geom_unbuffered(item->unknown_20, item->unknown_20->vb[0], 1)) {
        return;
    }
#endif
    if (item->unknown_20->vb[0] != 0) {
        d3dSetStreamSource(0, (void *)item->unknown_20->vb[0], 0, GEOM_STRIDE(item->unknown_20));
    }
    mtl = item->unknown_20->mtl;
    g = item->unknown_34;
    if (g->unknown_1a8 != 0) {
        cull = mtl->attrib.cull;
        if (cull == 0) {
            d3dSetRenderState(0x16, 2);
        } else if (cull == 1) {
            d3dSetRenderState(0x16, 3);
        } else {
            d3dSetRenderState(0x16, 1);
        }
    }
    if (mtl->shader_flags & 0x400000) {
        void *data;
        if (item->unknown_28 == NULL || (dlset = (NUGEOMDLSET *)item->unknown_20->vbset) == NULL) {
            d3dVBLock(0, 0, &data, 0x2000, pc_offscreen_vb);
            memset(data, 0, 6000 * 4);
            d3dVBUnlock(pc_offscreen_vb);
        } else {
            d3dVBLock(0, 0, &data, 0x2000, pc_offscreen_vb);
            vtx = 0;
            if (vtx < item->unknown_20->nverts) {
                off = 0;
                do {
                    NUVEC sum;
                    NUVEC v;
                    float w;
                    sum.z = 0.0f;
                    sum.y = 0.0f;
                    sum.x = 0.0f;
                    n = dlset->n;
                    for (t = 0; t < n; t++) {
                        BLEND_ADD(sum, (bh_intptr_t *)dlset->items, (int *)dlset->unknown_08, t, (NURNDRBLEND *)item->unknown_28, off)
                    }
                    *(NUVEC *)data = sum;
                    data = (NUVEC *)data + 1;
                    vtx++;
                    off += 0xc;
                } while (vtx < item->unknown_20->nverts);
            }
            d3dVBUnlock(pc_offscreen_vb);
        }
        d3dSetStreamSource(1, pc_offscreen_vb, 0, 0xc);
    }
    if (item->unknown_20->ib != 0) {
        d3dSetIndices((void *)item->unknown_20->ib);
    }
    if (((item->type == 2 || item->type == 3) && item->unknown_34->unknown_1a8 == 0) ||
        (item->type == 0 && item->unknown_20 != NULL && (mtl->attrib.fill))) {
        stencil = 1;
        d3dSetRenderState(0x34, 1);
        d3dSetRenderState(0x37, 3);
        d3dSetRenderState(0x38, 8);
        d3dSetRenderState(0x36, 1);
        d3dSetRenderState(0x39, 0x60);
    } else {
        stencil = 0;
    }
    forced = item->unknown_34->mtl;
    shmtl = mtl;
    if (forced != NULL) {
        if (mtl->shader_flags != forced->shader_flags) {
            shmtl = NuMtlGetForcedVariant(mtl, forced);
            if (shmtl == mtl) {
                shmtl = item->unknown_34->mtl;
            }
        } else {
            shmtl = forced;
        }
    }
    shader = (PCSHADEROBJECT *)shmtl->shader;
    if (shader == NULL) {
        return;
    }
    dir.x = 0.0f;
    dir.y = 0.0f;
    dir.z = 0.0f;
    col.x = 0.0f;
    col.y = 0.0f;
    col.z = 0.0f;
    if (shader->params[PCSEM_LIGHT_POSITION0].param.reg >= 0 || shader->params[PCSEM_AVERAGE_LIGHT_DIR].param.reg >= 0) {
        g = item->unknown_34;
        ld = &g->light_dir[0];
        len = ld->z * ld->z;
        len += ld->x * ld->x;
        len += ld->y * ld->y;
        float inv = 1.0f / sqrtf(len);
        ld->x = inv * ld->x;
        ld->y = inv * ld->y;
        ld->z = inv * ld->z;
        dir.x = ld->x + dir.x;
        dir.y = dir.y + ld->y;
        dir.z = dir.z + ld->z;
        if (shader->params[PCSEM_LIGHT_POSITION0].param.reg >= 0) {
            NuShaderManagerSetfv(PCSEM_LIGHT_POSITION0, (float *)ld);
        }
    }
    if (shader->params[PCSEM_LIGHT_POSITION1].param.reg >= 0 || shader->params[PCSEM_AVERAGE_LIGHT_DIR].param.reg >= 0) {
        g = item->unknown_34;
        ld = &g->light_dir[1];
        float inv = 1.0f / sqrtf(ld->x * ld->x + ld->y * ld->y +
                           ld->z * ld->z);
        ld->x = inv * ld->x;
        ld->y = inv * ld->y;
        ld->z = inv * ld->z;
        dir.x = ld->x + dir.x;
        dir.y = dir.y + ld->y;
        dir.z = dir.z + ld->z;
        if (shader->params[PCSEM_LIGHT_POSITION1].param.reg >= 0) {
            NuShaderManagerSetfv(PCSEM_LIGHT_POSITION1, (float *)ld);
        }
    }
    if (shader->params[PCSEM_LIGHT_POSITION2].param.reg >= 0 || shader->params[PCSEM_AVERAGE_LIGHT_DIR].param.reg >= 0) {
        g = item->unknown_34;
        ld = &g->light_dir[2];
        float inv = 1.0f / sqrtf(ld->x * ld->x + ld->y * ld->y +
                           ld->z * ld->z);
        ld->x = inv * ld->x;
        ld->y = inv * ld->y;
        ld->z = inv * ld->z;
        dir.x = ld->x + dir.x;
        dir.y = dir.y + ld->y;
        dir.z = dir.z + ld->z;
        if (shader->params[PCSEM_LIGHT_POSITION2].param.reg >= 0) {
            NuShaderManagerSetfv(PCSEM_LIGHT_POSITION2, (float *)ld);
        }
    }
    if (shader->params[PCSEM_LIGHT_COLOR0].param.reg >= 0 || shader->params[PCSEM_AVERAGE_LIGHT_COLOR].param.reg >= 0) {
        g = item->unknown_34;
        lc = &g->light_col[0];
        col.x = lc->col.r;
        col.y = lc->col.g;
        col.z = lc->col.b;
        if (shader->params[PCSEM_LIGHT_COLOR0].param.reg >= 0) {
            NuShaderManagerSetfv(PCSEM_LIGHT_COLOR0, (float *)lc);
        }
    }
    if (shader->params[PCSEM_LIGHT_COLOR1].param.reg >= 0 || shader->params[PCSEM_AVERAGE_LIGHT_COLOR].param.reg >= 0) {
        g = item->unknown_34;
        lc = &g->light_col[1];
        if (lc->col.r > col.x) {
            col.x = lc->col.r;
        }
        if (lc->col.g > col.y) {
            col.y = lc->col.g;
        }
        if (lc->col.b > col.z) {
            col.z = lc->col.b;
        }
        if (shader->params[PCSEM_LIGHT_COLOR1].param.reg >= 0) {
            NuShaderManagerSetfv(PCSEM_LIGHT_COLOR1, (float *)lc);
        }
    }
    if (shader->params[PCSEM_LIGHT_COLOR2].param.reg >= 0 || shader->params[PCSEM_AVERAGE_LIGHT_COLOR].param.reg >= 0) {
        g = item->unknown_34;
        lc = &g->light_col[2];
        if (lc->col.r > col.x) {
            col.x = lc->col.r;
        }
        if (lc->col.g > col.y) {
            col.y = lc->col.g;
        }
        if (lc->col.b > col.z) {
            col.z = lc->col.b;
        }
        if (shader->params[PCSEM_LIGHT_COLOR2].param.reg >= 0) {
            NuShaderManagerSetfv(PCSEM_LIGHT_COLOR2, (float *)lc);
        }
    }
    if (shader->params[PCSEM_SCENE_AMBIENT_COLOR].param.reg >= 0) {
        NuShaderManagerSetfv(PCSEM_SCENE_AMBIENT_COLOR, (float *)&item->unknown_34->ambient);
    }
    if (shader_model == 2 || shader_model == 1) {
        if (shader->params[PCSEM_AVERAGE_LIGHT_DIR].param.reg >= 0) {
            float inv = 1.0f / sqrtf(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
            dir.x = dir.x * inv;
            dir.y = dir.y * inv;
            dir.z = inv * dir.z;
            NuShaderManagerSetfv(PCSEM_AVERAGE_LIGHT_DIR, (float *)&dir);
        }
        if (shader->params[PCSEM_AVERAGE_LIGHT_COLOR].param.reg >= 0) {
            NuShaderManagerSetfv(PCSEM_AVERAGE_LIGHT_COLOR, (float *)&col);
        }
        if (shader_model == 1 && shader->params[PCSEM_LIGHT_ROTATION_MTX].param.reg >= 0) {
            NuShaderManagerSetfv(PCSEM_LIGHT_ROTATION_MTX, (float *)&item->unknown_34->specular);
        }
    }
    if (shader->params[PCSEM_PS2_SHINE_MTX].param.reg >= 0) {
        flags = mtl->desc.flags;
        if (flags & 0x20) {
            if (flags & 0x20000) {
                NuShaderManagerSetfv(PCSEM_PS2_SHINE_MTX, (float *)&nurndr_unk_36071e0);
            }
        } else if (flags & 0x20000) {
            NuShaderManagerSetfv(PCSEM_PS2_SHINE_MTX, (float *)&nurndr_envrot);
        }
    }
    if (shmtl->shader_flags & 0xc000) {
        prim = item->unknown_20->prim;
        for (i = 0; i < prim->nbones; i++, prim = item->unknown_20->prim) {
            if (shader->params[PCSEM_SKIN_MATRIX_0 + i].param.reg >= 0) {
                NuShaderObjectSetfv(shader, PCSEM_SKIN_MATRIX_0 + i,
                                    &((NUMTX *)item->unknown_1c)[prim->bones[i]]);
            }
        }
    }
    campos[3] = 1.0f;
    float inv = 1.0f / global_camera.mtx._33;
    campos[0] = global_camera.mtx._30 * inv;
    campos[1] = global_camera.mtx._31 * inv;
    campos[2] = inv * global_camera.mtx._32;
    if (shader->params[PCSEM_WORLD].param.reg >= 0) {
        if (item->type == 5) {
            NuShaderManagerSetfv(PCSEM_WORLD, (float *)&item->unknown_34->world);
        } else {
            NuShaderManagerSetfv(PCSEM_WORLD, (float *)item->unknown_1c);
        }
    }
    if (shader->params[PCSEM_VIEW_PROJ].param.reg >= 0) {
        NuShaderManagerSetfv(PCSEM_VIEW_PROJ, (float *)&item->unknown_34->viewproj);
    }
    if (shader->params[PCSEM_CAMERA_POSITION].param.reg >= 0) {
        NuShaderManagerSetfv(PCSEM_CAMERA_POSITION, campos);
    }
    if (shader->params[PCSEM_VIEW].param.reg >= 0) {
        NuShaderManagerSetfv(PCSEM_VIEW, (float *)&item->unknown_34->view);
    }
    if (shader->params[PCSEM_PROJECTION].param.reg >= 0) {
        NuShaderManagerSetfv(PCSEM_PROJECTION, (float *)&item->unknown_34->projection);
    }
    if (shader->params[PCSEM_K_TINT].param.reg >= 0) {
        float tint[4];
        tint[0] = 1.0f;
        tint[1] = 1.0f;
        tint[2] = 1.0f;
        tint[3] = 1.0f;
        if (item->unknown_34->alpha >= 0.0f) {
            tint[3] = item->unknown_34->alpha;
        }
        NuShaderManagerSetfv(PCSEM_K_TINT, tint);
    }
    if (shader->params[PCSEM_PROJECTION_PARAMS].param.reg >= 0) {
        float zfar;
        float znear;
        float aspect;
        float fovy;
        float params[4];
        NuMtxGetPerspectiveD3D(&item->unknown_34->projection, &fovy, &aspect, &znear, &zfar);
        params[2] = zfar - znear;
        params[3] = zfar / (zfar - znear);
        params[0] = znear;
        params[1] = zfar;
        NuShaderManagerSetfv(PCSEM_PROJECTION_PARAMS, params);
    }
    if (shader->params[PCSEM_FOG_COLOR].param.reg >= 0) {
        float params[4];
        rs = RndrStateGetSharedGlobalState();
        params[0] = (float)(rs->fog_rgba & 0xff) * (1.0f / 255.0f);
        params[1] = (float)((unsigned char *)&rs->fog_rgba)[1] * (1.0f / 255.0f);
        params[2] = (float)((unsigned char *)&rs->fog_rgba)[2] * (1.0f / 255.0f);
        params[3] = (float)((unsigned char *)&rs->fog_rgba)[3] * (1.0f / 255.0f);
        NuShaderManagerSetfv(PCSEM_FOG_COLOR, params);
        params[0] = rs->fog_near;
        params[1] = rs->fog_far;
        params[2] = rs->fog_far - rs->fog_near;
        params[3] = rs->fog_density;
        NuShaderManagerSetfv(PCSEM_FOG_PARAMS, params);
    }
    PCShaderSetMaterialParameters(shader, shmtl);
    NuShaderManagerSetCurrent(shader);
    d3dSetVertexDeclaration(shmtl->unknown_210);
    prim = item->unknown_20->prim;
    if (prim->type == 3 && prim->unknown_08 == 0) {
        d3dDrawPrimitive(5, item->unknown_20->prim->vtxcount, item->unknown_20->nverts - 2);
    } else if (prim->type == 2 && prim->unknown_08 == 0) {
        d3dDrawPrimitive(4, 0, item->unknown_20->nverts / 3);
    } else if (prim->primtype == 4 || prim->primtype == 5) {
        d3dDrawIndexedPrimitive(prim->primtype, prim->vtxcount, prim->minindex, prim->numverts, prim->startindex,
                                prim->primcount);
    }
    NuShaderManagerSetCurrent(NULL);
    if (stencil) {
        d3dSetRenderState(0x34, 0);
    }
    if (item->unknown_34->unknown_1a8 != 0) {
        cull = mtl->attrib.cull;
        if (cull == 0) {
            d3dSetRenderState(0x16, 3);
            return;
        }
        if (cull == 1) {
            d3dSetRenderState(0x16, 2);
            return;
        }
        d3dSetRenderState(0x16, 1);
    }
}

/* Draws an item (type 0, 2 or 3) with its effect: the geometry's own vertex buffer, in a
 * stencil mode for the types that cast shadows. */
// FUNCTION: BIONICLE 0x559c00
extern "C" void PCRndrDrawItem(NURNDRITEM *item) {
    unsigned int passes;
    unsigned int i;
    int stencil;
    ID3DXEffect *effect;
    NUGEOMPRIM *prim;

    if (item->effect == 9) {
        PCRndrDrawItemSkin(item);
        return;
    }
#ifdef __clang__
    if (bh_geom_unbuffered(item->unknown_20, item->unknown_20->vb[0], 1)) {
        return;
    }
#endif
    i = 0;
    if (item->unknown_20->vb[0] != 0) {
        d3dSetStreamSource(0, (void *)item->unknown_20->vb[0],
                           item->unknown_20->prim->vtxcount * NuPCVertexSize(GEOM_VTXTYPE(item->unknown_20)),
                           NuPCVertexSize(GEOM_VTXTYPE(item->unknown_20)));
    }
    if (item->unknown_20->ib != 0) {
        d3dSetIndices((void *)item->unknown_20->ib);
    }
    if ((item->type == 2 || item->type == 3) && item->unknown_34->unknown_1a8 == 0) {
        stencil = 1;
    } else if (item->type == 0 && item->unknown_20 != NULL && item->unknown_20->mtl->attrib.fill) {
        stencil = 1;
    } else {
        stencil = 0;
    }
    if (PCEffectBegin(item, NULL, NULL) != 2) {
        if (stencil) {
            d3dSetRenderState(0x34, 1);
            d3dSetRenderState(0x37, 3);
            d3dSetRenderState(0x38, 8);
            d3dSetRenderState(0x36, 1);
            d3dSetRenderState(0x39, 0);
        }
        effect = pc_effects[item->effect].effect;
        prim = item->unknown_20->prim;
        effect->Begin(&passes, 1);
        for (i = 0; i < passes; i++) {
            effect->BeginPass(i);
            if (prim->type == 3 && prim->unknown_08 == 0) {
                d3dDrawPrimitive(5, 0, item->unknown_20->nverts - 2);
            } else if (prim->type == 2 && prim->unknown_08 == 0) {
                d3dDrawPrimitive(4, 0, item->unknown_20->nverts / 3);
            } else if (prim->primtype == 4 || prim->primtype == 5) {
                d3dDrawIndexedPrimitive(prim->primtype, 0, prim->minindex, prim->numverts, prim->startindex,
                                        prim->primcount);
            }
            effect->EndPass();
        }
        effect->End();
        PCEffectEnd(item, NULL, effect);
        if (stencil) {
            d3dSetRenderState(0x34, 0);
        }
    }
}

/* Draws an item with an effect that needs no extra passes: in a special mode if its
 * material's byte 0x9e is 0xff, one draw call a pass. */
// FUNCTION: BIONICLE 0x559e00
extern "C" void PCRndrDrawItemSimple(NURNDRITEM *item) {
    unsigned int passes;
    unsigned int i;
    ID3DXEffect *effect;
    NUGEOMPRIM *prim;

#ifdef __clang__
    if (bh_geom_unbuffered(item->unknown_20, item->unknown_20->vb[0], 0)) {
        return;
    }
#endif
    if (PCEffectBegin(item, NULL, NULL) != 2) {
        if (item->unknown_20->mtl->special_id == 0xff) {
            d3dSetRenderState(0x80, 3);
        }
        if (item->unknown_20->vb[0] != 0) {
            d3dSetStreamSource(0, (void *)item->unknown_20->vb[0],
                               item->unknown_20->prim->vtxcount * NuPCVertexSize(GEOM_VTXTYPE(item->unknown_20)),
                               NuPCVertexSize(GEOM_VTXTYPE(item->unknown_20)));
        }
        effect = pc_effects[item->effect].effect;
        prim = item->unknown_20->prim;
        effect->Begin(&passes, 1);
        for (i = 0; i < passes; i++) {
            effect->BeginPass(i);
            d3dDrawPrimitive(prim->primtype, 0, prim->primcount);
            effect->EndPass();
        }
        effect->End();
        PCEffectEnd(item, NULL, NULL);
        if (item->unknown_20->mtl->special_id == 0xff) {
            d3dSetRenderState(0x80, 0);
        }
    }
}

/* Draws an item (effect 9: once for each of its matrices, with the matrix and the alpha
 * set as the effect's parameters; other effects: one draw per matrix of the item). */
// FUNCTION: BIONICLE 0x55a680
extern "C" void PCRndrDrawItemInstanced(NURNDRITEM *item) {
    float v[4];
    float *alphas;
    unsigned int passes;
    int n;
    unsigned int i;
    PCEFFECT *fx;
    ID3DXEffect *effect;
    NUGEOMPRIM *prim;

    if (item->effect == 9) {
        for (n = 0; n < item->unknown_30; n++) {
            item->unknown_34->alpha = ((float *)item->unknown_28)[n];
            item->unknown_34->world = ((NUMTX *)item->unknown_1c)[n];
            PCRndrDrawItemSkin(item);
        }
        return;
    }
#ifdef __clang__
    if (bh_geom_unbuffered(item->unknown_20, item->unknown_20->vb[0], 2)) {
        return;
    }
#endif
    prim = item->unknown_20->prim;
    v[0] = 0.0f;
    v[1] = 0.0f;
    v[2] = 0.0f;
    v[3] = 1.0f;
    alphas = (float *)item->unknown_28;
    if (PCEffectBegin(item, NULL, NULL) != 2) {
        if (item->unknown_20->vb[0] != 0) {
            d3dSetStreamSource(0, (void *)item->unknown_20->vb[0],
                               item->unknown_20->prim->vtxcount * NuPCVertexSize(GEOM_VTXTYPE(item->unknown_20)),
                               NuPCVertexSize(GEOM_VTXTYPE(item->unknown_20)));
        }
        if (item->unknown_20->ib != 0) {
            d3dSetIndices((void *)item->unknown_20->ib);
        }
        if (item->unknown_20->nverts != 0) {
            effect = pc_effects[item->effect].effect;
            effect->Begin(&passes, 1);
            for (n = 0; n < item->unknown_30; n++) {
                fx = &pc_effects[item->effect];
                fx->effect->SetMatrix(fx->params[PCFX_MTXWORLD].handle,
                                      (D3DMATRIX *)&((NUMTX *)item->unknown_1c)[n]);
                if (alphas != NULL) {
                    v[3] = alphas[n];
                }
                fx = &pc_effects[item->effect];
                fx->effect->SetVector(fx->params[PCFX_ALPHAANIMUV].handle, v);
                for (i = 0; i < passes; i++) {
                    effect->BeginPass(i);
                    d3dDrawIndexedPrimitive(prim->primtype, 0, prim->minindex, prim->numverts, prim->startindex,
                                            prim->primcount);
                    effect->EndPass();
                }
            }
            effect->End();
            PCEffectEnd(item, NULL, NULL);
        }
    }
}

/* The morph item's data (item->unknown_28; names and layout ours): the matrix count, the
 * blend factors and colours for the effect, which of the geometry's vertex buffers hold the
 * two blended poses, and the item's matrices. */
typedef struct nurndrmorph_s {
    int n;
    float blend[10];     /* 0x04 */
    int vb_a;            /* 0x2c the index of the first pose's buffer in the geometry's vbset */
    int vb_b;            /* 0x30 the second pose's */
    float unknown_34[18];
    float colour[10][4]; /* 0x7c */
    NUMTX *mtx[10];      /* 0x11c */
} NURNDRMORPH;

#define MORPH(item) ((NURNDRMORPH *)(item)->unknown_28)

/* Draws a morphing item: streams 0 to 3 from the geometry's vertex buffer set (the two
 * poses as streams 1 and 2), the blend factors, colours and matrices as the effect's
 * parameters, and one draw of the geometry for each pass. */
// FUNCTION: BIONICLE 0x55a8b0
extern "C" void PCRndrDrawItemMorph(NURNDRITEM *item) {
    NUMTX mtx[10];
    unsigned int passes;
    unsigned int i;
    int n;
    int m;
    PCEFFECT *fx;
    ID3DXEffect *effect;
    NUGEOMPRIM *prim;
    NUGEOM *g;
    float *blend;
    float *colour;

    n = MORPH(item)->n;
#ifdef __clang__
    g = item->unknown_20;
    if (bh_geom_unbuffered(g, g->vbset->vb_24, 1) || g->vbset->vb[MORPH(item)->vb_a] == 0 ||
        g->vbset->vb[MORPH(item)->vb_b] == 0 || g->vbset->vb_28 == 0) {
        return;
    }
#endif
    if (item->unknown_20->vbset->vb_24 != 0) {
        d3dSetStreamSource(0, (void *)item->unknown_20->vbset->vb_24,
                           item->unknown_20->prim->vtxcount * NuPCVertexSize(GEOM_VTXTYPE(item->unknown_20)),
                           NuPCVertexSize(GEOM_VTXTYPE(item->unknown_20)));
    }
    g = item->unknown_20;
    d3dSetStreamSource(1, (void *)g->vbset->vb[MORPH(item)->vb_a], NuPCVertexSize(1) * g->prim->vtxcount,
                       NuPCVertexSize(1));
    g = item->unknown_20;
    d3dSetStreamSource(2, (void *)g->vbset->vb[MORPH(item)->vb_b], NuPCVertexSize(1) * g->prim->vtxcount,
                       NuPCVertexSize(1));
    g = item->unknown_20;
    d3dSetStreamSource(3, (void *)g->vbset->vb_28, NuPCVertexSize(0x1000) * g->prim->vtxcount,
                       NuPCVertexSize(0x1000));
    if (item->unknown_20->ib != 0) {
        d3dSetIndices((void *)item->unknown_20->ib);
    }
    if (PCEffectBegin(item, NULL, NULL) != 2) {
        effect = pc_effects[item->effect].effect;
        prim = item->unknown_20->prim;
        blend = MORPH(item)->blend;
        fx = &pc_effects[item->effect];
        if (fx->effect->SetFloatArray(fx->params[PCFX_MORPHBLENDFACTOR].handle, blend, n) != 0) {
            fx->effect->SetFloatArray(fx->params[PCFX_MORPHBLENDFACTOR].handle, blend, n);
        }
        fx = &pc_effects[item->effect];
        colour = (float *)MORPH(item)->colour;
        if (fx->effect->SetVectorArray(fx->params[PCFX_MORPHCOLOR].handle, colour, n) != 0) {
            fx->effect->SetVectorArray(fx->params[PCFX_MORPHCOLOR].handle, colour, n);
        }
        for (m = 0; m < n; m++) {
            mtx[m] = *MORPH(item)->mtx[m];
        }
        fx = &pc_effects[item->effect];
        if (fx->effect->SetMatrixArray(fx->params[PCFX_MORPHINSTANCEWORLDMTX].handle, (D3DMATRIX *)mtx, n) != 0) {
            fx->effect->SetMatrixArray(fx->params[PCFX_MORPHINSTANCEWORLDMTX].handle, (D3DMATRIX *)mtx, n);
        }
        effect->Begin(&passes, 1);
        for (i = 0; i < passes; i++) {
            effect->BeginPass(i);
            if (prim->type == 3 && prim->unknown_08 == 0) {
                d3dDrawPrimitive(5, 0, item->unknown_20->nverts - 2);
            } else if (prim->type == 2 && prim->unknown_08 == 0) {
                d3dDrawPrimitive(4, 0, item->unknown_20->nverts / 3);
            } else if (prim->primtype == 4 || prim->primtype == 5) {
                d3dDrawIndexedPrimitive(prim->primtype, 0, prim->minindex, prim->numverts, prim->startindex,
                                        NUGEOMVBSET_COUNT(item->unknown_20->vbset, n) - 2);
            }
            effect->EndPass();
        }
        effect->End();
        PCEffectEnd(item, NULL, effect);
    }
}

/* One vertex of a face-on sprite (0x18 bytes; vertex type 0x51: position, colour, uv). */
typedef struct pcfaceonvert_s {
    NUVEC pos;
    unsigned int colour;
    float u;
    float v;
} PCFACEONVERT;

/* The sprites' vertices: six for each sprite of a geometry, drawn together (a pool; only the
 * first is declared). */
/* The sprites' vertices: the rest of the pool is reserved right after this head (.bhp$08b, tools/pools.py). */
#ifdef __clang__
/* Whole, the original's extent (tools/pools.py --header, force-included by the clang builds):
 * clang can't put a rest after a head (tools/pools.py, docs/clang.md). */
PCFACEONVERT pc_faceon_verts[BH_POOL(pc_faceon_verts, PCFACEONVERT)];
#else
#pragma bss_seg(".bhp$08a")
// GLOBAL: BIONICLE 0x3493730
PCFACEONVERT pc_faceon_verts[1];
#pragma bss_seg()
#endif

/* Sets the effect's diffuse texture from a material's texture id (0: the white texture;
 * bit 15: one of the material's animated textures). */
#define SET_DIFFUSE_TEXTURE(fx, mtl)                                                                     \
    if ((mtl)->tid != 0) {                                                                               \
        if ((mtl)->tid & (short)0x8000) {                                                                \
            (fx)->SetTexture("textureDiffuse", (mtl)->anim_textures[(mtl)->tid & 0x7fff]);               \
        } else {                                                                                         \
            (fx)->SetTexture("textureDiffuse", NuTexGetD3DTexture((mtl)->tid));                          \
        }                                                                                                \
    } else {                                                                                             \
        (fx)->SetTexture("textureDiffuse", pc_white_texture);                                            \
    }

/* Appends a vertex of the sprite being built (its position, colour and uv). */
#define ADD_VERT(pos_, u_, v_)                                                                           \
    pc_faceon_verts[nverts].pos = (pos_);                                                                \
    pc_faceon_verts[nverts].colour = sprite->colour;                                                     \
    pc_faceon_verts[nverts].u = (u_);                                                                    \
    pc_faceon_verts[nverts].v = (v_);                                                                    \
    nverts++;

/* Draws a list of face-on sprite geometries: each sprite is a quad of two triangles facing
 * the camera, sized by the geometry's mean scale. */
// FUNCTION: BIONICLE 0x559f20
extern "C" void PCRndrDrawItemFaceOn(NURNDRITEM *item) {
    NUFACEONGEOM *fgeom;
    ID3DXEffect *effect;
    NUMTL *mtl;
    NUMTX face;
    NUVEC rot;
    NUVEC pos;
    unsigned int passes;
    DWORD state_alpha;
    DWORD state_z;
    float magsqr;
    float magsqr2;
    float scale;
    int nverts;
    int n;
    NUFACEON *sprite;
    NUVEC t;
    float p0x, p0y, p0z;
    float p1x, p1y, p1z;
    float rx, ry, rz;
    float uvx, uy, uz;
    float ux, vx;

    fgeom = (NUFACEONGEOM *)item->unknown_24;
    mtl = fgeom->mtl;
    nverts = 0;
    magsqr = NuVecMagSqr((NUVEC *)&((NUMTX *)item->unknown_1c)->_10);
    magsqr2 = NuVecMagSqr((NUVEC *)item->unknown_1c);
    NUMTX mtx = *(NUMTX *)item->unknown_1c;
    mtx._30 = 0.0f;
    mtx._31 = 0.0f;
    mtx._32 = 0.0f;
    scale = (float)(sqrt((magsqr2 + magsqr) * 0.5f)) * 0.5f;
    unsigned int pass;
    if (pc_effects[item->effect].effect != NULL) {
        PCSetVertexDeclaration(0x14);
        effect = pc_effects[item->effect].effect;
        pc_effects[item->effect].Begin(item, NULL);
        effect->Begin(&passes, 1);
        if (item->effect != 5 && mtl != NULL) {
            SET_DIFFUSE_TEXTURE(effect, mtl);
        }
        for (pass = 0; pass < passes; pass++) {
            effect->BeginPass(pass);
            if (fgeom != NULL) {
                do {
                    if (fgeom->mtl != mtl) {
                        NuTexSetMtl(fgeom->mtl);
                        NuMtlSetRenderStates(fgeom->mtl);
                        if (5 != item->effect) {
                            SET_DIFFUSE_TEXTURE(effect, ((NUFACEONGEOM *)item->unknown_24)->mtl);
                        }
                        effect->CommitChanges();
                        mtl = fgeom->mtl;
                    }
                    sprite = fgeom->faceons;
                    n = fgeom->nfaceons;
                    while (n > 0) {
                        ux = scale * sprite->width;
                        vx = scale * sprite->height;
                        NuVecMtxRotate(&rot, &sprite->pos, &mtx);
                        pos.x = rot.x + ((NUMTX *)item->unknown_1c)->_30;
                        pos.y = rot.y + ((NUMTX *)item->unknown_1c)->_31;
                        pos.z = rot.z + ((NUMTX *)item->unknown_1c)->_32;
                        NuMtxCalcCheapFaceOn(&face, &pos);
                        rx = face._00 * ux;
                        uvx = face._10 * vx;
                        ry = face._01 * ux;
                        uy = face._11 * vx;
                        rz = face._02 * ux;
                        uz = face._12 * vx;
                        // The corners are built about the sprite's world position, face's translation row
                        // (NuMtxCalcCheapFaceOn copies pos there), as the original (0x55a250, 0x55a263,
                        // 0x55a27c, 0x55a2af, 0x55a2ea, 0x55a31a, 0x55a32d, 0x55a35c, 0x55a37e, 0x55a40c,
                        // 0x55a43c, 0x55a456 read [esp+0xac], [esp+0xb0], [esp+0xb4]), not about rot.
                        p0x = t.x = (face._30 - rx) + uvx;
                        p0y = t.y = (face._31 - ry) + uy;
                        p0z = t.z = (face._32 - rz) + uz;
                        ADD_VERT(t, 1.0f, 0.0f);
                        p1x = t.x = (rx - uvx) + face._30;
                        p1z = t.z = (rz - uz) + face._32;
                        p1y = t.y = (ry - uy) + face._31;
                        ADD_VERT(t, 0.0f, 1.0f);
                        t.x = (face._30 + uvx) + rx;
                        t.y = (face._31 + uy) + ry;
                        t.z = (face._32 + uz) + rz;
                        ADD_VERT(t, 0.0f, 0.0f);
                        t.x = p0x;
                        t.y = p0y;
                        t.z = p0z;
                        ADD_VERT(t, 1.0f, 0.0f);
                        t.x = face._30 - (uvx + rx);
                        t.y = face._31 - (uy + ry);
                        t.z = face._32 - (uz + rz);
                        ADD_VERT(t, 1.0f, 1.0f);
                        t.x = p1x;
                        t.y = p1y;
                        t.z = p1z;
                        ADD_VERT(t, 0.0f, 1.0f);
                        sprite++;
                        n--;
                    }
                    NuMtlSetAlphaTest(mtl);
                    if (mtl->attrib.alpha == 10) {
                        if (1 == mtl->attrib.atst) {
                            d3dSetRenderState(15, 1);
                            d3dSetRenderState(25, 7);
                            d3dSetRenderState(24, 0x80);
                        }
                        d3dGetRenderState(14, &state_z);
                        d3dSetRenderState(14, 1);
                        d3dDrawPrimitiveUP(4, nverts / 3, pc_faceon_verts, NuPCVertexSize(0x51));
                        d3dSetRenderState(14, state_z);
                    } else {
                        d3dDrawPrimitiveUP(4, nverts / 3, pc_faceon_verts, NuPCVertexSize(0x51));
                        if (mtl->attrib.alpha != 0 && mtl->attrib.atst != 1) {
                            d3dGetRenderState(168, &state_alpha);
                            d3dGetRenderState(14, &state_z);
                            NuMtlSetAlphaFail(mtl);
                            d3dDrawPrimitiveUP(4, nverts / 3, pc_faceon_verts, NuPCVertexSize(0x51));
                            d3dSetRenderState(168, state_alpha);
                            d3dSetRenderState(14, state_z);
                        }
                    }
                    nverts = 0;
                    fgeom = fgeom->next;
                } while (NULL != fgeom);
            }
            effect->EndPass();
        }
        effect->End();
        PCEffectEnd(item, NULL, NULL);
    }
}

/* The bloom's render targets: the full-size copy of the frame, then each half the size of the
 * last (texture ids; -1 until the targets are made; name ours). */
// GLOBAL: BIONICLE 0x616fa0
extern "C" int pc_bloom_rt[5] = {-1, -1, -1, -1, -1};

/* The blur's texture coordinate offsets and weights (x, y, weight) for the vertical and the
 * horizontal passes (names ours; the horizontal table ends after its last y: the next float is
 * pc_bloom_scale_y). */
// GLOBAL: BIONICLE 0x616fb8
extern "C" float pc_bloom_offsets_v[4][3] = {{0.0f, -1.5f, 1.0f / 3.0f}, {0.0f, -0.5f, 1.0f / 3.0f}, {0.0f, 0.5f, 1.0f / 6.0f}, {0.0f, 1.5f, 1.0f / 6.0f}};

// GLOBAL: BIONICLE 0x616fe8
extern "C" float pc_bloom_offsets_h[11] = {-1.5f, 0.0f, 1.0f / 3.0f, -0.5f, 0.0f, 1.0f / 3.0f, 0.5f, 0.0f, 1.0f / 6.0f, 1.5f, 0.0f};

// GLOBAL: BIONICLE 0x617014
extern "C" float pc_bloom_scale_y = 1.0f;

// GLOBAL: BIONICLE 0x617018
extern "C" float pc_bloom_scale_x = 1.0f;

/* The vertex declaration of the bloom's quad (name ours). */
extern "C" {
// GLOBAL: BIONICLE 0x34b69fc
void *pc_bloom_vertex_declaration;
}

/* Makes the bloom's render targets (512 pixels square, then each half the size of the last; with
 * Intel's extreme graphics the last one is 32 square) and the vertex declaration of its quad
 * (a position, a colour and four texture coordinate pairs). */
// FUNCTION: BIONICLE 0x55ac00
extern "C" void NuInitBloom(VARIPTR *buff, VARIPTR buffend) {
    /* the original's local is 8 bytes larger than a NUTEX (its frame is 8 bytes bigger): two ints of tail */
    struct { NUTEX t; int tail[2]; } bt;
    NUTEX &tex = bt.t;
    int i;

    if (pc_intel_extreme_graphics != 0) {
        for (i = 0; i < 5; i++) {
            tex.type = NUTEX_RTT24;
            tex.width = (int)(512.0f / (float)(1 << i));
            tex.height = tex.width;
            tex.mmcnt = 1;
            pc_bloom_rt[i] = NuTexCreate(&tex);
        }
        tex.type = NUTEX_RTT24;
        tex.width = 32;
        tex.height = 32;
        tex.mmcnt = 1;
        pc_bloom_rt[4] = NuTexCreate(&tex);
    } else {
        for (i = 0; i < 5; i++) {
            tex.type = NUTEX_RTT24;
            tex.width = (int)(512.0f / (float)(1 << i));
            tex.height = tex.width;
            tex.mmcnt = 1;
            pc_bloom_rt[i] = NuTexCreate(&tex);
        }
    }
    D3DVERTEXELEMENT9 decl[] = {
        {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {0, 12, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
        {0, 16, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
        {0, 24, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 1},
        {0, 32, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 2},
        {0, 40, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 3},
        D3DDECL_END(),
    };
    d3dCreateVertexDeclaration(decl, &pc_bloom_vertex_declaration);
}

/* A vertex of the bloom's full-screen quad: a position, a colour and four texture coordinate
 * pairs, one for each tap of the blur. */
typedef struct pcbloomvert_s {
    float x;
    float y;
    float z;
    unsigned int colour;
    float uv[4][2];
} PCBLOOMVERT;

/* Draws the bloom: the frame is copied to the first target and each following one is the
 * last blurred at half the size (effect 8, TECHNIQUE_CHEAP_BLOOM; with Intel's extreme
 * graphics it only copies the frame down through the targets with the stretch filter). The
 * parameter is the high-pass threshold-> */
// FUNCTION: BIONICLE 0x55ade0
extern "C" void PCRndrBloom(float threshold) {
    /* The original's entry stores: passes, source, then surfaces[0..3] (0x55adf1-0x55ae09). It
     * leaves surfaces[4] uninitialised (read only if NudxTx_GetTextureSurface writes nothing);
     * ours zeroes it. */
    unsigned int passes = 1;
    IDirect3DSurface9 *source = 0;
    IDirect3DSurface9 *surfaces[5] = {0, 0, 0, 0, 0};
    ID3DXEffect *effect;
    PCBLOOMVERT verts[4];
    float gaussian0[4];
    float gaussian1[4];
    float hipass[4];
    float weights[4];
    float gaussian0b[4];
    float gaussian1b[4];
    float hipassb[4];
    float ox;
    float oy;
    float fx;
    float fy;
    float f;
    unsigned int pass;
    int n;
    int i;
    int k;

    d3dSetRenderState(0x89, 0);
    d3dSetRenderState(8, 3);
    d3dSetRenderState(15, 0);
    d3dSetRenderState(7, 0);
    d3dSetRenderState(0x34, 0);
    d3dSetRenderState(0x1c, 0);
    d3dSetRenderState(0x1b, 0);
    d3dSetRenderState(0x16, 1);
    d3dSetRenderState(14, 0);
    if (pc_intel_extreme_graphics != 0) {
        NudxTx_GetTextureSurface(NuTexGetD3DTexture(pc_bloom_rt[0]), 0, (void **)&surfaces[0]);
        d3dStretchRect(pc_display.GetBackBuffer(), NULL, surfaces[0], NULL, 2);
        for (i = 0; i < 4; i++) {
            NudxTx_GetTextureSurface(NuTexGetD3DTexture(pc_bloom_rt[i + 1]), 0, (void **)&surfaces[i + 1]);
            d3dStretchRect(surfaces[i], NULL, surfaces[i + 1], NULL, 2);
        }
        surfaces[0]->Release();
        surfaces[1]->Release();
        surfaces[2]->Release();
        surfaces[3]->Release();
        surfaces[4]->Release();
    } else {
        /* effect is read before the call, as the original (0x55af17) */
        effect = pc_effects[8].effect;
        d3dSetVertexDeclaration(pc_bloom_vertex_declaration);
        // STRING: BIONICLE 0x5e0664
        effect->SetTechnique("TECHNIQUE_CHEAP_BLOOM");
        {
            gaussian0b[0] = gaussian0b[1] = gaussian0b[2] = gaussian0b[3] = 1.0f / 6.0f;
            gaussian1b[0] = gaussian1b[1] = gaussian1b[2] = gaussian1b[3] = 1.0f / 3.0f;
            hipassb[0] = hipassb[1] = hipassb[2] = 0.0f;
            hipassb[3] = 1.0f;
            pc_effects[8].SetVector(PCFX_GAUSSIAN0, gaussian0b);
            pc_effects[8].SetVector(PCFX_GAUSSIAN1, gaussian1b);
            pc_effects[8].SetVector(PCFX_HIPASS, hipassb);
        }
        NudxTx_GetTextureSurface(NuTexGetD3DTexture(pc_bloom_rt[0]), 0, (void **)&source);
        d3dStretchRect(pc_display.GetBackBuffer(), NULL, source, NULL, 2);
        weights[0] = 1.0f;
        weights[1] = 1.2f;
        weights[2] = 1.3f;
        weights[3] = 1.4f;
        for (i = 0; i < 4; i++) {
            effect->SetTexture("textureDiffuse", NuTexGetD3DTexture(pc_bloom_rt[i]));
            if (i == 0) {
                hipass[0] = hipass[1] = hipass[2] = threshold;
                hipass[3] = 0.0f;
                f = 1.0f;
            } else if (i == 1) {
                if (threshold > 0.0f && threshold < 1.0f) {
                    f = 1.0f / (1.0f - threshold);
                }
                hipass[0] = hipass[1] = hipass[2] = 0.0f;
            } else {
                f = 1.0f;
            }
            gaussian0[0] = gaussian0[1] = gaussian0[2] = gaussian0[3] = (1.0f / 6.0f) * (f * weights[i]);
            gaussian1[0] = gaussian1[1] = gaussian1[2] = gaussian1[3] = (f * weights[i]) * (1.0f / 3.0f);
            pc_effects[8].SetVector(PCFX_GAUSSIAN0, gaussian0);
            pc_effects[8].SetVector(PCFX_GAUSSIAN1, gaussian1);
            pc_effects[8].SetVector(PCFX_HIPASS, hipass);
            verts[0].x = -1.0f;
            verts[0].z = 1.0f;
            verts[0].y = 1.0f;
            verts[1].x = 1.0f;
            verts[1].y = 1.0f;
            verts[1].z = 1.0f;
            verts[2].x = -1.0f;
            verts[2].y = -1.0f;
            verts[2].z = 1.0f;
            verts[3].x = 1.0f;
            verts[3].y = -1.0f;
            verts[3].z = 1.0f;
            if (i == 0) {
                n = 1;
            } else {
                n = 2 << (i - 1);
            }
            fx = 1.0f / (512.0f / (float)n);
            if (i == 0) {
                n = 1;
            } else {
                n = 2 << (i - 1);
            }
            fx *= pc_bloom_scale_x;
            fx += fx;
            fy = (1.0f / (512.0f / (float)n)) * pc_bloom_scale_y;
            fy += fy;
            k = 0;
            while (k < 4) {
                if (i < 4) {
                    if (i % 2 == 0) {
                        ox = fx * pc_bloom_offsets_h[k * 3];
                        oy = fy * pc_bloom_offsets_h[k * 3 + 1];
                    } else {
                        ox = fx * pc_bloom_offsets_v[k][0];
                        oy = fy * pc_bloom_offsets_v[k][1];
                    }
                }
                verts[0].uv[k][0] = ox;
                verts[0].uv[k][1] = oy;
                /* The original computes ox + 1.0f once and stores it to both (0x55b2c3-0x55b2f3). */
                verts[1].uv[k][0] = verts[3].uv[k][0] = ox + 1.0f;
                verts[1].uv[k][1] = oy;
                verts[2].uv[k][0] = ox;
                verts[2].uv[k][1] = 1.0f + oy;
                verts[3].uv[k][1] = 1.0f + oy;
                verts[k].colour = 0xff000000;
                k++;
            }
            NuRndrBeginScene(pc_bloom_rt[i + 1]);
            d3dClear(0, NULL, 1, 0xff000000, 1.0f, 0);
            if (effect->Begin(&passes, 1) == 0) {
                pass = 0;
                while (pass < passes) {
                    effect->BeginPass(pass);
                    d3dDrawPrimitiveUP(5, 2, verts, 0x30);
                    effect->EndPass();
                    pass++;
                }
                effect->End();
            }
            NuRndrEndScene();
        }
        source->Release();
    }
    d3dSetRenderTarget(0, PCGetBackBuffer());
}
