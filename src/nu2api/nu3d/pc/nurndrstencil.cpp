#include <string.h>

#include "d3dCalls.h"
#include "pcdisplay.h"

/* The PC's stencil shadow volumes, drawn after the frame's materials (PC only; the file
 * name and every name in it are ours): the extruded quads are collected in a vertex array
 * (0x357dd40, 4 vertices of 16 bytes a quad), then drawn twice into the stencil buffer (the
 * front and back faces count up and down), and a screen-sized quad darkens what the stencil
 * marks. */

/* A vertex of a shadow volume. */
typedef struct pcstencilvtx_s {
    float x, y, z;
    unsigned int diffuse;
} PCSTENCILVTX;

/* A vertex of the screen quad (the PC's pre-transformed lit vertex plus two floats). */
typedef struct pcquadvtx_s {
    float x, y, z, rhw;
    unsigned int diffuse;
    float u, v;
} PCQUADVTX;

extern "C" {
void PCSetVertexDeclaration(int type);
void PCStencilQuadCreate(void);
void NuDlistReleaseVertexBuffer(void);
void NuDlistCreateVertexBuffer(void);
void PCStencilDrawVolumes(void);
void PCStencilDrawQuad(void);
void PCStencilVolumePasses(void);
}

/* The screen quad's vertex buffer (4 vertices), the volumes' vertex and index buffers, and
 * whether the vertex buffer holds the volumes already (set after the first, small, upload). */
// GLOBAL: BIONICLE 0x3493720
IDirect3DVertexBuffer9 *pc_stencil_quad_vb;

// GLOBAL: BIONICLE 0x3493724
IDirect3DVertexBuffer9 *pc_stencil_vb;

// GLOBAL: BIONICLE 0x3493728
void *pc_stencil_ib;

// GLOBAL: BIONICLE 0x349372c
int pc_stencil_uploaded;

/* The number of vertices collected. */
// GLOBAL: BIONICLE 0x3492e64
int pc_stencil_vertex_count;

// GLOBAL: BIONICLE 0x357dd40
PCSTENCILVTX pc_stencil_vertices[15000]; /* the original's size isn't known; other globals follow */

/* The stencil test the screen quad is drawn with: the function, the pass operation and the
 * reference value. */
// GLOBAL: BIONICLE 0x616f54
int pc_stencil_func = 2;

// GLOBAL: BIONICLE 0x616f58
int pc_stencil_pass = 1;

// GLOBAL: BIONICLE 0x616f5c
int pc_stencil_ref = 0x60;

// FUNCTION: BIONICLE 0x558ce0
extern "C" void NuDlistReleaseVertexBuffer(void) {
    d3dRelease((IUnknown **)&pc_stencil_vb);
}

// FUNCTION: BIONICLE 0x558cf0
extern "C" void NuDlistCreateVertexBuffer(void) {
    d3dRelease((IUnknown **)&pc_stencil_vb);
    d3dCreateVertexBuffer(0x40000, 0x208, 0, 0, (void **)&pc_stencil_vb);
    PCStencilQuadCreate();
}

/* Makes the screen-sized quad (the back buffer's size, in the screen's pre-transformed
 * coordinates, black with alpha 0x4b). */
// FUNCTION: BIONICLE 0x558930
extern "C" void PCStencilQuadCreate(void) {
    PCQUADVTX *v;

    if (pc_stencil_quad_vb != NULL) {
        pc_stencil_quad_vb->Release();
        pc_stencil_quad_vb = NULL;
    }
    d3dCreateVertexBuffer(0x70, 0, 0, 1, (void **)&pc_stencil_quad_vb);
    if (pc_stencil_quad_vb->Lock(0, 0, (void **)&v, 0) >= 0) {
        v[0].x = 0.0f;
        v[0].y = 0.0f;
        v[0].z = 0.5f;
        v[1].x = (float)pc_display.pp.BackBufferWidth;
        v[1].y = 0.0f;
        v[1].z = 0.5f;
        v[2].x = (float)pc_display.pp.BackBufferWidth;
        v[2].y = (float)pc_display.pp.BackBufferHeight;
        v[2].z = 0.5f;
        v[3].x = 0.0f;
        v[3].y = (float)pc_display.pp.BackBufferHeight;
        v[3].z = 0.5f;
        v[3].diffuse = 0x4b000000;
        v[2].diffuse = 0x4b000000;
        v[1].diffuse = 0x4b000000;
        v[0].diffuse = 0x4b000000;
        v[3].rhw = 1.0f;
        v[2].rhw = 1.0f;
        v[1].rhw = 1.0f;
        v[0].rhw = 1.0f;
        pc_stencil_quad_vb->Unlock();
    }
}

/* Draws the collected quads, a chunk of up to 0x1000 at a time (uploading each into the
 * vertex buffer unless it was uploaded already). */
// FUNCTION: BIONICLE 0x5587e0
extern "C" void PCStencilDrawVolumes(void) {
    int quads;
    int chunk;
    int start;
    int multi;
    int size;
    int nverts;
    void *data;

    quads = pc_stencil_vertex_count / 4;
    multi = quads > 0x1000;
    start = 0;
    for (; quads > 0; quads -= chunk, start += chunk) {
        chunk = quads;
        if (chunk >= 0x1000) {
            chunk = 0x1000;
        }
        if (multi != 0 || pc_stencil_uploaded == 0) {
            nverts = chunk * 4;
            data = NULL;
            if (pc_stencil_vb != NULL && nverts != 0) {
                size = nverts * 16;
                d3dVBLock(0, size, &data, 0x2000, pc_stencil_vb);
                if (data != NULL) {
                    memcpy(data, (char *)pc_stencil_vertices + start * 64, size);
                    d3dVBUnlock(pc_stencil_vb);
                }
            }
            if (multi == 0) {
                pc_stencil_uploaded = 1;
            }
        }
        if (pc_stencil_vb != NULL && pc_stencil_ib != NULL) {
            d3dSetStreamSource(0, pc_stencil_vb, 0, 0x10);
            d3dSetIndices(pc_stencil_ib);
            d3dDrawIndexedPrimitive(4, 0, 0, chunk * 6, 0, chunk * 6 / 3);
        }
    }
}

/* Draws the screen quad with the stencil test, to darken the shadowed parts. */
// FUNCTION: BIONICLE 0x558a80
extern "C" void PCStencilDrawQuad(void) {
    d3dSetVertexShader(NULL);
    d3dSetPixelShader(NULL);
    d3dSetRenderState(0x1b, 1);
    d3dSetRenderState(0xe, 0);
    d3dSetRenderState(0x89, 0);
    d3dSetRenderState(0x1d, 0);
    d3dSetTexture(0, NULL);
    d3dSetTextureStageState(0, 1, 2);
    d3dSetTextureStageState(0, 2, 0);
    d3dSetTextureStageState(0, 4, 2);
    d3dSetTextureStageState(0, 5, 0);
    d3dSetTextureStageState(1, 1, 1);
    d3dSetTextureStageState(1, 4, 1);
    d3dSetRenderState(0x38, pc_stencil_func);
    d3dSetRenderState(0x37, pc_stencil_pass);
    d3dSetRenderState(0x39, pc_stencil_ref);
    d3dSetRenderState(7, 0);
    d3dSetRenderState(0x16, 1);
    d3dSetRenderState(0xab, 1);
    d3dSetRenderState(0x13, 5);
    d3dSetRenderState(0x14, 6);
    PCSetVertexDeclaration(0x13);
    d3dSetStreamSource(0, pc_stencil_quad_vb, 0, 0x1c);
    d3dDrawPrimitive(6, 0, 2);
}

/* Draws the volumes into the stencil buffer in two passes: one counting up where a front
 * face is behind the scene's depth, one counting down for the back faces. */
// FUNCTION: BIONICLE 0x558b90
extern "C" void PCStencilVolumePasses(void) {
    PCSetVertexDeclaration(0x15);
    d3dSetRenderState(0xe, 0);
    d3dSetRenderState(0x1b, 1);
    d3dSetRenderState(0x13, 1);
    d3dSetRenderState(0x14, 2);
    d3dSetRenderState(7, 1);
    d3dSetRenderState(0x36, 1);
    d3dSetRenderState(0x34, 1);
    d3dSetRenderState(0x38, 8);
    d3dSetRenderState(0x37, 4);
    d3dSetRenderState(0x39, 1);
    d3dSetRenderState(0x16, 3);
    pc_stencil_uploaded = 0;
    PCStencilDrawVolumes();
    d3dSetRenderState(0x16, 2);
    d3dSetRenderState(0x37, 5);
    PCStencilDrawVolumes();
}
