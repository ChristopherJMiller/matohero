#include "d3dCalls.h"
#include "pcdisplay.h"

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
