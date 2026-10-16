#ifndef PCDISPLAY_H
#define PCDISPLAY_H

/* The PC display: a C++ object in the PC platform layer (d3dCalls.cpp / pcapi.cpp, not
 * decompiled yet) holding the Direct3D objects, the device caps and the screen size.
 * Layout ours, only the fields used so far. C++ only. */

#include "d3d9_api.h"

struct PCDISPLAY {
    char unknown_000[0x20];
    IDirect3D9 *d3d;
    char unknown_024[0x60 - 0x24];
    unsigned int caps; /* bit 8: textures of any size */
    char unknown_064[0x158 - 0x64];
    int width;
    int height;
    char unknown_160[0x1c0 - 0x160];
    IDirect3DSurface9 *unknown_1c0; /* a render target the movie player draws into */
    char unknown_1c4[4];

    /* The back buffer surface (name ours). */
    IDirect3DSurface9 *GetBackBuffer(void);
};

extern PCDISPLAY pc_display;

#endif
