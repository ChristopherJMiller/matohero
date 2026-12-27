#include "d3dCalls.h"
#include "pcdisplay.h"
#include "d3dx9_api.h"
extern "C" {
#include "debris.h"
#include "nucamera.h"
#include "nutex.h"
#include "numtl.h"
#include "numtx.h"
}

#include <string.h>

/* The debris code's Direct3D resources on PC (gamelib/pc/debris_pc.c's neighbour; names
 * ours): a vertex buffer for the particles' quads, and a render target of half the screen's
 * size (with its top-level surface) the distortion effects draw into. */

// GLOBAL: BIONICLE 0x9689f0
IDirect3DTexture9 *debris_rt_texture;

// GLOBAL: BIONICLE 0x9689f4
IDirect3DSurface9 *debris_rt_surface;

// GLOBAL: BIONICLE 0x6cb9a8
IDirect3DVertexBuffer9 *debris_vb;

// FUNCTION: BIONICLE 0x5336d0
extern "C" void DebrisReleaseD3DBuffers(void) {
    if (debris_rt_surface) {
        debris_rt_surface->Release();
        debris_rt_surface = 0;
    }
    if (debris_rt_texture) {
        debris_rt_texture->Release();
        debris_rt_texture = 0;
    }
    if (debris_vb) {
        debris_vb->Release();
        debris_vb = 0;
    }
}

// FUNCTION: BIONICLE 0x534050
extern "C" void DebrisCreateD3DBuffers(void) {
    DebrisReleaseD3DBuffers();
    d3dCreateVertexBuffer(0x258000, 0x208, 0, 0, (void **)&debris_vb);
    d3dCreateTexture(pc_display.pp.BackBufferWidth >> 1, pc_display.pp.BackBufferHeight >> 1, 1, 1, 0x15, 0, (void **)&debris_rt_texture);
    debris_rt_texture->GetSurfaceLevel(0, &debris_rt_surface);
}

extern "C" {
extern float pc_unknown_351a510[16];
extern int pc_app_active;
extern int pc_render_inactive;
void PCSetVertexDeclaration(int type);
void PCCopyBackBuffer(IDirect3DSurface9 *surface);
}
extern IDirect3DTexture9 *pc_debris_glass_texture; /* d3dCalls.cpp */

/* Draws the queued particles (debris_batches, whose vertices are in debris_verts): the
 * ordinary batches with the particle effect's texture technique, then, with shader model 1,
 * the glass ones against the render target the back buffer was copied to; and empties the
 * queue. */
// FUNCTION: BIONICLE 0x5340b0
extern "C" void NuRndrFlushPrims(void) {
    ID3DXEffect *fx;
    int i;
    UINT pass;
    void *data;

    if (!pc_app_active && !pc_render_inactive) {
        debris_nverts = 0;
        debris_nbatches = 0;
        return;
    }
    if (NULL == debris_vb) {
        DebrisCreateD3DBuffers();
    }
    if (debris_nverts == 0) {
        return;
    }
    fx = pc_effects[1].effect;
    if (fx == NULL) {
        debris_nverts = 0;
        debris_nbatches = 0;
        return;
    }
#ifdef __clang__
    /* The original copies through `data` whatever the lock returns: where it fails, `data` is the uninitialised
     * local's garbage. The port builds copy only after a lock that succeeded (and unlock only then); the draw below
     * is the same either way (docs/linux.md 1.30) */
    if (SUCCEEDED(debris_vb->Lock(0, debris_nverts * sizeof(DEBRISVTX), &data, 0x2000))) {
        memcpy(data, debris_verts, debris_nverts * sizeof(DEBRISVTX));
        debris_vb->Unlock();
    }
#else
    debris_vb->Lock(0, debris_nverts * sizeof(DEBRISVTX), &data, 0x2000);
    memcpy(data, debris_verts, debris_nverts * sizeof(DEBRISVTX));
    debris_vb->Unlock();
#endif
    d3dSetStreamSource(0, debris_vb, 0, sizeof(DEBRISVTX));
    PCSetVertexDeclaration(0x14);
    if (debris_glass_used) {
        PCCopyBackBuffer(debris_rt_surface);
    }
    if (shader_model == 0) {
        // STRING: BIONICLE 0x5dfe44
        fx->SetMatrixTranspose("mtxView", (D3DMATRIX *)NuCameraGetViewMtx());
        // STRING: BIONICLE 0x5dfe34
        fx->SetMatrixTranspose("mtxProjection", (D3DMATRIX *)NuCameraGetProjectionMtx());
        // STRING: BIONICLE 0x5dfe28
        fx->SetMatrixTranspose("mtxWorld", (D3DMATRIX *)pc_unknown_351a510);
    } else {
        // STRING: BIONICLE 0x5dfe14
        fx->SetMatrix("mtxViewProjection", (D3DMATRIX *)NuCameraGetVPMtx());
        fx->SetMatrix("mtxWorld", (D3DMATRIX *)pc_unknown_351a510);
    }
    d3dSetRenderState(0xa8, 0xf);
    d3dSetTransform(0x100, (D3DMATRIX *)&numtx_identity);
    if (shader_model == 0) {
        fx->SetTechnique("TECHNIQUE_TEXTURE");
    } else {
        // STRING: BIONICLE 0x5dfdf4
        fx->SetTechnique("Textured");
    }
    UINT npasses;
    fx->Begin(&npasses, 1);
    for (pass = 0; pass < npasses; pass++) {
        fx->BeginPass(pass);
        for (i = 0; i < debris_nbatches; i++) {
            if (!debris_batches[i].glass && debris_batches[i].nverts > 0) {
                NuTexSetMtl(&debris_batches[i].mtl);
                NuMtlSetRenderStates(&debris_batches[i].mtl);
                d3dSetRenderState(0xe, 0);
                if (shader_model == 0) {
                    if (debris_batches[i].mtl.tid & (short)0x8000) {
                        d3dSetTexture(0, (IDirect3DBaseTexture9 *)debris_batches[i].mtl.anim_textures[debris_batches[i].mtl.tid & 0x7fff]);
                    } else {
                        d3dSetTexture(0, (IDirect3DBaseTexture9 *)NuTexGetD3DTexture(debris_batches[i].mtl.tid));
                    }
                } else {
                    if (debris_batches[i].mtl.tid & (short)0x8000) {
                        fx->SetTexture("textureDiffuse", debris_batches[i].mtl.anim_textures[debris_batches[i].mtl.tid & 0x7fff]);
                    } else {
                        // STRING: BIONICLE 0x5dfde4
                        fx->SetTexture("textureDiffuse", NuTexGetD3DTexture(debris_batches[i].mtl.tid));
                    }
                }
                fx->CommitChanges();
                d3dDrawPrimitive(4, debris_batches[i].start, debris_batches[i].nverts / 3);
            }
        }
        fx->EndPass();
    }
    fx->End();
    if (shader_model != 0) {
        d3dSetSamplerState(0, 1, 3);
        d3dSetSamplerState(0, 2, 3);
        d3dSetSamplerState(1, 1, 3);
        d3dSetSamplerState(1, 2, 3);
        d3dSetSamplerState(2, 1, 3);
        d3dSetSamplerState(2, 2, 3);
        d3dSetSamplerState(3, 1, 3);
        d3dSetSamplerState(3, 2, 3);
        // STRING: BIONICLE 0x5dfdd0
        fx->SetTexture("textureGlassFallOff", pc_debris_glass_texture);
        fx->SetTexture("textureDiffuse", debris_rt_texture);
        // STRING: BIONICLE 0x5dfdc0
        fx->SetTechnique("Glass_Textured");
        fx->Begin(&npasses, 1);
        for (pass = 0; pass < npasses; pass++) {
            fx->BeginPass(pass);
            for (i = 0; i < debris_nbatches; i++) {
                if (debris_batches[i].glass && debris_batches[i].nverts > 0) {
                    NuMtlSetRenderStates(&debris_batches[i].mtl);
                    NuMtlSetAlphaTest(&debris_batches[i].mtl);
                    d3dSetRenderState(0xe, 0);
                    fx->CommitChanges();
                    d3dDrawPrimitive(4, debris_batches[i].start, debris_batches[i].nverts / 3);
                }
            }
            fx->EndPass();
        }
        fx->End();
    }
    d3dSetVertexShader(0);
    d3dSetPixelShader(0);
    debris_nverts = 0;
    debris_nbatches = 0;
    d3dSetRenderState(0xe, 1);
    debris_glass_used = 0;
}
