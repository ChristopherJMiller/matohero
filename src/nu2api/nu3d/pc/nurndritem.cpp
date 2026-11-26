#include "d3dCalls.h"
#include "d3dx9_api.h"
#include "numtl.h"
#include "pcdisplay.h"

/* The PC's draw handlers for render items (names ours): each sets the geometry's streams
 * and indices, begins the item's effect and draws the geometry with each of its passes. */

extern "C" {
int NuPCVertexSize(int vtxtype);
void PCRndrDrawItemSkin(NURNDRITEM *item);
}

/* The vertex type of a geometry (a field of the PC's NUGEOM past its buffers). */
#define GEOM_VTXTYPE(g) (*(int *)((char *)(g) + 0x68))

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
    i = 0;
    if (item->unknown_20->vb[0] != 0) {
        d3dSetStreamSource(0, (void *)item->unknown_20->vb[0],
                           NuPCVertexSize(GEOM_VTXTYPE(item->unknown_20)) * item->unknown_20->prim->vtxcount,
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

    if (PCEffectBegin(item, NULL, NULL) != 2) {
        if (*((unsigned char *)item->unknown_20->mtl + 0x9e) == 0xff) {
            d3dSetRenderState(0x80, 3);
        }
        if (item->unknown_20->vb[0] != 0) {
            d3dSetStreamSource(0, (void *)item->unknown_20->vb[0],
                               NuPCVertexSize(GEOM_VTXTYPE(item->unknown_20)) * item->unknown_20->prim->vtxcount,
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
        if (*((unsigned char *)item->unknown_20->mtl + 0x9e) == 0xff) {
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
    int offset;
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
    prim = item->unknown_20->prim;
    alphas = (float *)item->unknown_28;
    v[0] = 0.0f;
    v[1] = 0.0f;
    v[2] = 0.0f;
    v[3] = 1.0f;
    if (PCEffectBegin(item, NULL, NULL) != 2) {
        if (item->unknown_20->vb[0] != 0) {
            d3dSetStreamSource(0, (void *)item->unknown_20->vb[0],
                               NuPCVertexSize(GEOM_VTXTYPE(item->unknown_20)) * item->unknown_20->prim->vtxcount,
                               NuPCVertexSize(GEOM_VTXTYPE(item->unknown_20)));
        }
        if (item->unknown_20->ib != 0) {
            d3dSetIndices((void *)item->unknown_20->ib);
        }
        if (item->unknown_20->nverts != 0) {
            effect = pc_effects[item->effect].effect;
            effect->Begin(&passes, 1);
            offset = 0;
            for (n = 0; n < item->unknown_30; n++) {
                pc_effects[item->effect].effect->SetMatrix(pc_effects[item->effect].params[PCFX_MTXWORLD].handle,
                                                           (D3DMATRIX *)((char *)item->unknown_1c + offset));
                if (offset != 0) {
                    v[0] = *(float *)((char *)alphas + n * 4);
                }
                pc_effects[item->effect].effect->SetVector(pc_effects[item->effect].params[PCFX_ALPHAANIMUV].handle, v);
                for (i = 0; i < passes; i++) {
                    effect->BeginPass(i);
                    d3dDrawIndexedPrimitive(prim->primtype, 0, prim->minindex, prim->numverts, prim->startindex,
                                            prim->primcount);
                    effect->EndPass();
                }
                offset += 0x40;
            }
            effect->End();
            PCEffectEnd(item, NULL, NULL);
        }
    }
}
