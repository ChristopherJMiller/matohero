#include <string.h>

#include "numtl.h"
#include "nurndr.h"

/* The PC's own stream file (PS2: nu3d/ps2/nustream.c, the VU streams, which the PC
 * doesn't have): triangle strips through the render queue and the shader material
 * description's defaults. The file name is the PS2 object this code stands in for. */

/* Draws a triangle strip through the render queue (name ours: its arguments are in a
 * different order from NuRndrTriStrip3dClip's). */
// FUNCTION: BIONICLE 0x544260
int NuRndrTriStrip3dQueue(NUVTX_TC1 *vtx, NUMTL *mtl, NUMTX *wm, int cnt) {
    int i;

    if (cnt != 0) {
        NuRndrBegin3d(1, 7, mtl, wm);
        for (i = 0; i < cnt; i++) {
            NuRndrVtxCol3d(vtx[i].diffuse);
            NuRndrVtxUV3d(vtx[i].tc[0], vtx[i].tc[1]);
            NuRndrAddVtx3dInline(vtx[i].pnt.x, vtx[i].pnt.y, vtx[i].pnt.z);
        }
        NuRndrEnd3d();
    }
    return 1;
}

// FUNCTION: BIONICLE 0x544740
int NuRndrTriStrip3dClip(NUVTX_TC1 *vtx, int cnt, NUMTX *wm, NUMTL *mtl) {
    return NuRndrTriStrip3dQueue(vtx, mtl, wm, cnt);
}

/* Clears a shader material description to its defaults: no layer textures, white UV
 * scales, the default colour and flags. */
// FUNCTION: BIONICLE 0x544760
void NuShaderMtlDescInit(NUSHADERMTLDESC *desc) {
    if (desc != NULL) {
        memset(desc, 0, sizeof(NUSHADERMTLDESC));
        desc->layer_alpha[0] = 1.0f;
        desc->layer_k_diffuse[0] = 1.0f;
        desc->layer_tid[0] = -1;
        desc->layer_tid[1] = -1;
        desc->layer_tid[2] = -1;
        desc->layer_tid[3] = -1;
        desc->flags = 0x1000;
        desc->layer_diffuse[0] = 0xff8080ff;
        desc->unknown_100 |= 0x101;
    }
}
