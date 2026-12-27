#include <windows.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "d3d9_api.h"
#include "d3dx9_api.h"

extern "C" {
#include "nufile.h"
#include "numem.h"
#include "nustring.h"
#include "nutex.h"
#include "folded.h"
}

#include "nufmv.h"
#include "pcdisplay.h"
#include "pc/Bink/bink.h"
/* The replay harness's seams (docs/replay.md): empty unless the port build has BH_REPLAY. */
#include "../../../../../port/replay/bh_replay.h"

/* The PC movie player: Bink movies copied into Direct3D textures and drawn over the
 * screen, or into a material (NuFmvMtl). The texture code follows RAD's Direct3D 9
 * texture sample (tiles of power-of-two textures, or one texture when the size allows).
 * All names are ours except NuFmvPlayV and NuFmvMtlRewind (the PS2's). */

// STRING: BIONICLE 0x5e0758
// __FILE__, passed to NuMemAlloc: ".\\pc\\Bink\\dsplay_bink.cpp"

struct binktextures_s;

/* A movie and the textures it's copied into (layout ours). */
typedef struct binkplayer_s {
    HBINK bink;
    int unknown_04;
    struct binktextures_s *textures;
    int unknown_0c;
    int playing;
    NUTEX tex; /* a material's render target */
    int unknown_30;
    int unknown_34;
    int tid;
    IDirect3DSurface9 *surface; /* tex's, drawn into instead of the screen */
    int width;
    int height;
    int lost; /* 1: the textures, 2: the surface were released for a lost device */
    int aspect;
} BINKPLAYER;

/* The textures one movie is copied into: one texture, or tiles (layout ours). */
typedef struct binktextures_s {
    IDirect3DDevice9 *device;
    D3DFORMAT format;
    int surfacetype;
    int alpha;
    int bpp;
    unsigned int width;
    unsigned int height;
    unsigned int next; /* the tile to lock next, or the single texture's locked flag */
    int single;
    int pitch; /* tiles: a row of the whole movie, 16-byte aligned (unused) */
    unsigned int ntiles;
    unsigned int tilesx; /* whole tiles across and down */
    unsigned int tilesy;
    unsigned int edgew; /* the right and bottom edge tiles' texture sizes, or 0 */
    unsigned int edgeh;
    unsigned int remx; /* the pixels left over at the right and bottom */
    unsigned int remy;
    unsigned int tilesize;
    IDirect3DTexture9 **tiles; /* ntiles of them, after this struct */
    IDirect3DTexture9 *texture; /* single */
} BINKTEXTURES;

/* A pre-transformed, textured vertex (D3DFVF_XYZRHW | DIFFUSE | SPECULAR | TEX1). */
typedef struct binkvertex_s {
    float x;
    float y;
    float z;
    float rhw;
    D3DCOLOR diffuse;
    D3DCOLOR specular;
    float u;
    float v;
} BINKVERTEX;

/* The Direct3D state the player shares between movies (layout ours). */
typedef struct binkd3d_s {
    IDirect3D9 *d3d;
    IDirect3DDevice9 *device;
    HWND hwnd;
    int format_alpha;
    int format;
    int bpp_alpha;
    int bpp;
    int surfacetype_alpha;
    int surfacetype;
    int nonpow2; /* the device takes textures of any size */
} BINKD3D;

extern "C" {
/* The PC platform layer (names ours). */
extern int pc_app_active;
int PCProcessMessages(void);
void PCCheckDevice(void);
void NuFmvStopSound(int stopstreams);
void PcInput_ClearPolledFlags(void);
int NuRndrBeginScene(int hRT);
void NuRndrEndScene(void);

/* The PC platform layer and renderer (names ours). */
void *NuFmvGetSoundFactory(void);
IDirect3DDevice9 *d3dGetDevice(void);
void d3dSetRenderTarget(int index, IDirect3DSurface9 *surface);
void d3dRelease(void **obj);
}

void NuFmvClose(void);
int NuFmvOpen(char *filename, float volume, int aspect, int audiochannel);
int NuFmvUpdate(void);
void BinkSleep(int us);
int BinkD3DInit(HWND hwnd, IDirect3D9 *d3d, IDirect3DDevice9 *device, void *dsound);
int BinkPlayerOpen(BINKPLAYER *player, char *filename, int material, float volume, int aspect, unsigned int audiochannel);
void BinkPlayerRender(BINKPLAYER *player);
void BinkPlayerUpdate(BINKPLAYER *player);
void BinkPlayerClose(BINKPLAYER *player);
void BinkPlayerLostDevice(BINKPLAYER *player);
void BinkPlayerResetDevice(BINKPLAYER *player);
int BinkFindFormats(IDirect3D9 *d3d, D3DFORMAT adapterformat, BINKD3D *bink);
BINKTEXTURES *BinkTexturesCreate(BINKD3D *d3d, unsigned int width, unsigned int height, int alpha, unsigned int tilesize);
void BinkTexturesFree(BINKTEXTURES *tex);
int BinkTexturesLock(BINKTEXTURES *tex, void **dest, int *pitch, int *type, int *x, int *y, int *w, int *h);
void BinkTexturesUnlock(BINKTEXTURES *tex);
void BinkTexturesDraw(BINKTEXTURES *tex, float x, float y, float xscale, float yscale, float alpha);
void BinkD3DBeginFrame(BINKD3D *d3d);
void BinkD3DEndFrame(BINKD3D *d3d);

/* A movie material (NUFMVMTL) and its player (layout ours). */
typedef struct nufmvmtl_pc_s {
    NUFMVMTL fmv;
    BINKPLAYER player;
} NUFMVMTL_PC;

/* Set by the NuFmvPlayV callback's NUFMV_CMD_QUITFADE. */
// GLOBAL: BIONICLE 0x34b6bd4
int nufmv_quitfade;

typedef void nufmvrenderfn(void);

/* Called to draw over the movie each frame (NUFMV_PLAYTOK_RENDER_CALLBACK). */
// GLOBAL: BIONICLE 0x34b6c08
static nufmvrenderfn *nufmv_renderfn;

// GLOBAL: BIONICLE 0x34b6c30
int nufmvmtl_active;

// GLOBAL: BIONICLE 0x34b6c38
static BINKPLAYER nufmv_player;

// GLOBAL: BIONICLE 0x34b6c88
static int nufmv_d3d_ready;

// GLOBAL: BIONICLE 0x34b6c8c
static IDirect3DSurface9 *nufmv_depth;

// GLOBAL: BIONICLE 0x34b6c90
static IDirect3DSurface9 *nufmv_rt;

/* Not static: the original reloads it after every store through it. */
// GLOBAL: BIONICLE 0x34b6c94
BINKD3D *bink_d3d;

/* The DirectSound object Bink plays through. */
// GLOBAL: BIONICLE 0x34b6c98
void *bink_dsound;

/* BinkCopyToBufferRect's surface type for each of our surface types. */
// GLOBAL: BIONICLE 0x34b6c9c
static unsigned int bink_surface_type[10];

// GLOBAL: BIONICLE 0x34b6cc4
static HWND bink_hwnd;

// GLOBAL: BIONICLE 0x34b6cc8
static unsigned int bink_soundtrack;

// GLOBAL: BIONICLE 0x34b6ccc
static int bink_muted;

// GLOBAL: BIONICLE 0x34b6cd0
static int bink_sleep_over;

// GLOBAL: BIONICLE 0x34b6cd4
static int bink_sleep_owed;

// GLOBAL: BIONICLE 0x34b6cd8
static int bink_timer_ready;

/* The game window. The PC platform layer (not decompiled yet) creates it; defined
 * here for now (name ours). */
// GLOBAL: BIONICLE 0x34b6ce8
HWND pc_hwnd;

// GLOBAL: BIONICLE 0x6170f4
static int bink_copyall = 1;

// GLOBAL: BIONICLE 0x6170f8
float bink_volume = 1.0f;

// GLOBAL: BIONICLE 0x617100
static LARGE_INTEGER bink_timer_freq = {1000};

// GLOBAL: BIONICLE 0x3607600
NUFMVMTL_PC nufmvmtl;

/* Draws the render callback's frame over the movie, if there is one. */
// FUNCTION: BIONICLE 0x55ba70
void NuFmvRenderCallback(void) {
    if (nufmv_renderfn != NULL && NuRndrBeginScene(1)) {
        /* An empty PC function taking 0, folded (folded.h). */
        ((void (*)(int))NuEmptyFolded)(0);
        nufmv_renderfn();
        NuRndrEndScene();
    }
}

/* Plays a movie to the end, or until the callback quits: NUFMV_PLAYTOK_FILENAME names
 * it (".bik" is added in the current directory). Returns 0. */
// FUNCTION: BIONICLE 0x55bab0
int NuFmvPlayV(NUFMV_PLAYTOK tokid, ...) {
    va_list args;
    char *fname;
    int aspect;
    fmvcbfn *callback;
    int audiochannel;
    int stopstreams;
    float volume;
    char path[256];
    char *ext;
    NUFMV_CMD cmd;

    stopstreams = 1;
    fname = NULL;
    callback = NULL;
    aspect = 0;
    audiochannel = 0;
    volume = 1.0f;
    va_start(args, tokid);
    for (; tokid != NUFMV_PLAYTOK_END; tokid = va_arg(args, NUFMV_PLAYTOK)) {
        switch (tokid) {
        case NUFMV_PLAYTOK_NULL:
            continue;
        case NUFMV_PLAYTOK_FILENAME:
            fname = va_arg(args, char *);
            break;
        case NUFMV_PLAYTOK_ASPECT:
            aspect = va_arg(args, int) == 3;
            break;
        case NUFMV_PLAYTOK_SUBFILE:
        case NUFMV_PLAYTOK_SUBFONT:
        case NUFMV_PLAYTOK_DOUBLEBUFFER:
        case NUFMV_PLAYTOK_DATFILE:
            va_arg(args, int);
            break;
        case NUFMV_PLAYTOK_SETVOLUME:
            volume = *va_arg(args, float *);
            break;
        case NUFMV_PLAYTOK_CALLBACK:
            callback = va_arg(args, fmvcbfn *);
            break;
        case NUFMV_PLAYTOK_RENDER_CALLBACK:
            nufmv_renderfn = va_arg(args, nufmvrenderfn *);
            break;
        case NUFMV_PLAYTOK_BUFFER:
            va_arg(args, int);
            va_arg(args, int);
            break;
        case NUFMV_PLAYTOK_AUDIOCHANNEL:
            audiochannel = va_arg(args, int);
            break;
        case NUFMV_PLAYTOK_KEEPSTREAMS:
            stopstreams = 0;
            break;
        }
    }
    BH_REPLAY_MOVIE(fname);
    if (fname != NULL) {
        NuFmvStopSound(stopstreams);
        NuFileGetCurrentDirectory(path);
        NuStrCat(path, fname);
        ext = NuStrIStr(path + 1, ".");
        if (ext != NULL) {
            *ext = '\0';
        }
        // STRING: BIONICLE 0x5d4b08
        NuStrCat(path, ".bik");
        if (NuFmvOpen(path, volume, aspect, audiochannel)) {
            for (;;) {
                while (!pc_app_active) {
                    Sleep(1);
                    if (!PCProcessMessages()) {
                        break;
                    }
                }
                if (!PCProcessMessages()) {
                    PCCheckDevice();
                }
                if (!NuFmvUpdate()) {
                    break;
                }
                if (callback != NULL) {
                    cmd = callback();
                    if (cmd == NUFMV_CMD_QUIT) {
                        break;
                    }
                    if (cmd == NUFMV_CMD_QUITFADE) {
                        nufmv_quitfade = 1;
                    }
                }
            }
        }
        NuFmvClose();
    }
    PcInput_ClearPolledFlags();
    return 0;
}

/* Restarts a movie material. */
// FUNCTION: BIONICLE 0x55bc90
void NuFmvMtlRewind(NUFMVMTL *fmv) {
    BinkGoto(((NUFMVMTL_PC *)fmv)->player.bink, 0, 0);
    ((NUFMVMTL_PC *)fmv)->player.playing = 1;
}

/* Lets the movie material's textures go before the Direct3D device is reset. */
// FUNCTION: BIONICLE 0x55bcb0
void NuFmvMtlLostDevice(void) {
    if (nufmvmtl_active) {
        BinkPlayerLostDevice(&nufmvmtl.player);
    }
}

/* Remakes them after the reset. */
// FUNCTION: BIONICLE 0x55bcd0
void NuFmvMtlResetDevice(void) {
    if (nufmvmtl_active) {
        BinkPlayerResetDevice(&nufmvmtl.player);
    }
}

/* Closes NuFmvPlayV's movie, putting back the render target and depth buffer it drew
 * without and clearing the screen. */
// FUNCTION: BIONICLE 0x55bcf0
void NuFmvClose(void) {
    BinkPlayerClose(&nufmv_player);
    if (nufmv_depth != NULL) {
        nufmv_depth->Release();
        d3dGetDevice()->SetDepthStencilSurface(nufmv_depth);
        nufmv_depth = NULL;
    }
    if (nufmv_rt != NULL) {
        nufmv_rt->Release();
        d3dGetDevice()->SetRenderTarget(0, nufmv_rt);
        d3dGetDevice()->Clear(0, NULL, D3DCLEAR_TARGET, 0xff000000, 1.0f, 0);
        d3dGetDevice()->Present(NULL, NULL, NULL, NULL);
        nufmv_rt = NULL;
    }
}

/* Opens a movie for NuFmvPlayV, setting up Bink's Direct3D state the first time. */
// FUNCTION: BIONICLE 0x55bd90
int NuFmvOpen(char *filename, float volume, int aspect, int audiochannel) {
    nufmv_rt = NULL;
    nufmv_depth = NULL;
    if (!nufmv_d3d_ready) {
        if (!BinkD3DInit(pc_hwnd, pc_display.d3d, d3dGetDevice(), NuFmvGetSoundFactory())) {
            NuFmvClose();
            return 0;
        }
        nufmv_d3d_ready = 1;
    }
    if (BinkPlayerOpen(&nufmv_player, filename, 0, volume, aspect, audiochannel) == 1) {
        nufmv_player.playing = 1;
        return 1;
    }
    nufmv_player.playing = 0;
    NuFmvClose();
    return 0;
}

/* Plays one frame when it's due. Returns whether the movie is still playing. */
// FUNCTION: BIONICLE 0x55be20
int NuFmvUpdate(void) {
    Sleep(1);
    BinkPlayerUpdate(&nufmv_player);
    return nufmv_player.playing;
}

// FUNCTION: BIONICLE 0x55be40
void NuFmvLostDevice(void) {
    if (nufmv_d3d_ready) {
        BinkPlayerLostDevice(&nufmv_player);
    }
}

// FUNCTION: BIONICLE 0x55be60
void NuFmvResetDevice(void) {
    if (nufmv_d3d_ready) {
        BinkPlayerResetDevice(&nufmv_player);
    }
}

/* Fills bink_surface_type (Bink's BINKSURFACE* numbers). */
// FUNCTION: BIONICLE 0x55be80
void BinkSetupSurfaceTypes(void) {
    bink_surface_type[8] = 1;
    bink_surface_type[9] = 2;
    bink_surface_type[0] = 3;
    bink_surface_type[6] = 4;
    bink_surface_type[1] = 5;
    bink_surface_type[7] = 6;
    bink_surface_type[2] = 9;
    bink_surface_type[3] = 10;
    bink_surface_type[4] = 8;
    bink_surface_type[5] = 7;
}

/* Sleeps us microseconds, in whole milliseconds once over 1000 are owed, carrying what
 * Sleep overshoots into the next call. */
// FUNCTION: BIONICLE 0x55bef0
void BinkSleep(int us) {
    LARGE_INTEGER start;
    LARGE_INTEGER end;

    if (!bink_timer_ready) {
        bink_timer_ready = 1;
        QueryPerformanceFrequency(&bink_timer_freq);
    }
    bink_sleep_owed += us;
    if (bink_sleep_owed - bink_sleep_over > 1000) {
        bink_sleep_owed -= bink_sleep_over;
        QueryPerformanceCounter(&start);
        Sleep(bink_sleep_owed / 1000);
        QueryPerformanceCounter(&end);
        end.QuadPart = (ULONGLONG)((end.QuadPart - start.QuadPart) * 1000000) / (ULONGLONG)bink_timer_freq.QuadPart;
        bink_sleep_over = end.LowPart - bink_sleep_owed;
        bink_sleep_owed %= 1000;
    }
}

/* Draws the movie's frame scaled to fill its target: the screen (shown at the end) or
 * the material's texture. Widescreen movies (aspect) are stretched 1.25 times taller and
 * moved up an eighth. */
// FUNCTION: BIONICLE 0x55bfd0
void BinkPlayerRender(BINKPLAYER *player) {
    IDirect3DDevice9 *device;
    D3DXMATRIX world;
    D3DXMATRIX proj;
    D3DXMATRIX view;
    float xscale;
    float y;
    float yscale;

    if (pc_app_active) {
        device = bink_d3d->device;
        if (player->surface != NULL) {
            device->SetRenderTarget(0, player->surface);
        } else {
            device->SetRenderTarget(0, pc_display.back_buffer);
        }
        BinkD3DBeginFrame(bink_d3d);
        device->SetVertexShader(NULL);
        device->SetPixelShader(NULL);
        device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
        device->SetRenderState(D3DRS_ZENABLE, FALSE);
        device->SetRenderState(D3DRS_LIGHTING, FALSE);
        device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        device->SetRenderState(D3DRS_ALPHAREF, 0x10);
        device->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
        device->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        device->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        device->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
        device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
        device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        device->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
        device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE2X);
        device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        device->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
        device->SetTransform(D3DTS_WORLD, D3DXMatrixIdentity(&world));
        D3DXMatrixOrthoLH(&proj, 2.0f, 2.0f, 1.0f, 10.0f);
        device->SetTransform(D3DTS_PROJECTION, &proj);
        device->SetTransform(D3DTS_VIEW, D3DXMatrixIdentity(&view));
        y = 0.5f;
        xscale = (float)player->width / (float)player->bink->Width;
        yscale = (float)player->height / (float)player->bink->Height;
        if (player->aspect) {
            y = -player->height * 0.125f;
            yscale *= 1.25f;
        }
        BinkTexturesDraw(player->textures, 0.5f, y, xscale, yscale, 1.0f);
        if (player->surface == NULL) {
            BinkD3DEndFrame(bink_d3d);
        } else {
            device->EndScene();
        }
    }
}

/* Decodes the current frame and copies it into the movie's textures. */
// FUNCTION: BIONICLE 0x55c3a0
int BinkPlayerBlit(BINKPLAYER *player, BINKTEXTURES *tex, int unknown) {
    void *dest;
    int pitch;
    int type;
    int x;
    int y;
    int w;
    int h;

    BinkDoFrame(player->bink);
    while (BinkTexturesLock(tex, &dest, &pitch, &type, &x, &y, &w, &h)) {
        BinkCopyToBufferRect(player->bink, dest, pitch, player->bink->Height, 0, 0, x, y, w, h, bink_surface_type[type] | (bink_copyall ? BINKCOPYALL : 0));
        BinkTexturesUnlock(tex);
    }
    return 0;
}

/* Sets up the Direct3D state movies share and Bink's sound output. */
// FUNCTION: BIONICLE 0x55c480
int BinkD3DInit(HWND hwnd, IDirect3D9 *d3d, IDirect3DDevice9 *device, void *dsound) {
    D3DDISPLAYMODE mode;

    BinkSetupSurfaceTypes();
    d3d->GetAdapterDisplayMode(D3DADAPTER_DEFAULT, &mode);
    bink_d3d = (BINKD3D *)NuMemAllocAt(sizeof(BINKD3D), 330);
    if (bink_d3d == NULL) {
        return 0;
    }
    BinkFindFormats(d3d, mode.Format, bink_d3d);
    bink_d3d->nonpow2 = (pc_display.caps.TextureCaps >> 8) & 1;
    bink_d3d->d3d = d3d;
    bink_d3d->device = device;
    bink_d3d->hwnd = hwnd;
    bink_dsound = dsound;
    BinkSetSoundSystem(BinkOpenDirectSound, (unsigned int)(bh_uintptr_t)dsound);
    bink_hwnd = hwnd;
    return 1;
}

/* Opens a movie and its textures, drawn to the screen or (material) into a render
 * target texture of the movie's size. */
// FUNCTION: BIONICLE 0x55c530
int BinkPlayerOpen(BINKPLAYER *player, char *filename, int material, float volume, int aspect, unsigned int audiochannel) {
    IDirect3DTexture9 *texture;

    bink_soundtrack = audiochannel;
    memset(player, 0, sizeof(BINKPLAYER));
    player->aspect = aspect;
    BinkSetSoundTrack(1, &bink_soundtrack);
    player->bink = BinkOpen(filename, BINKSNDTRACK);
    if (player->bink == NULL) {
        return 0;
    }
    bink_volume = volume;
    BinkSetVolume(player->bink, bink_soundtrack, (int)(volume * 32768.0f));
    player->textures = BinkTexturesCreate(bink_d3d, player->bink->Width, player->bink->Height, 0, 0x100);
    if (material) {
        player->width = player->bink->Width;
        player->height = player->bink->Height;
        player->tex.type = NUTEX_RTT32;
        player->tex.width = player->width;
        player->tex.height = player->height;
        player->tid = NuTexCreate(&player->tex);
        texture = (IDirect3DTexture9 *)NuTexGetD3DTexture(player->tid);
        if (texture != NULL) {
            texture->GetSurfaceLevel(0, &player->surface);
        }
    } else {
        player->width = pc_display.pp.BackBufferWidth;
        player->height = pc_display.pp.BackBufferHeight;
        player->surface = NULL;
    }
    return 1;
}

/* Shows the next frame when it's due (muted while the app is in the background). */
// FUNCTION: BIONICLE 0x55c630
void BinkPlayerUpdate(BINKPLAYER *player) {
    if (pc_app_active) {
        if (bink_muted) {
            BinkSetVolume(player->bink, bink_soundtrack, (int)(bink_volume * 32768.0f));
            bink_muted = 0;
        }
        if (!BinkWait(player->bink)) {
            /* Both arms are the same call: MSVC merges them and drops the test, but the
             * branch makes it pop the blit's three arguments before the render's push, as
             * the original does (0x55c68f `add esp, 0xc`, 0x55c6a0 `add esp, 4`). */
            if (!BinkPlayerBlit(player, player->textures, 3)) {
                BinkPlayerRender(player);
            } else {
                BinkPlayerRender(player);
            }
            if (player->bink->FrameNum == player->bink->Frames) {
                player->playing = 0;
                return;
            }
            BinkNextFrame(player->bink);
            return;
        }
        BinkSleep(500);
        return;
    }
    BinkSetVolume(player->bink, bink_soundtrack, 0);
    bink_muted = 1;
}

// FUNCTION: BIONICLE 0x55c6f0
void BinkPlayerClose(BINKPLAYER *player) {
    IDirect3DDevice9 *device;

    if (bink_d3d != NULL) {
        device = bink_d3d->device;
        if (device != NULL) {
            device->SetTexture(0, NULL);
        }
        d3dSetRenderTarget(0, pc_display.GetBackBuffer());
    }
    if (player->textures != NULL) {
        BinkTexturesFree(player->textures);
        player->textures = NULL;
    }
    if (player->bink != NULL) {
        BinkClose(player->bink);
        player->bink = NULL;
    }
    if (player->surface != NULL) {
        d3dRelease((void **)&player->surface);
    }
}

/* Lets the textures and surface go before the Direct3D device is reset, noting which
 * to remake. */
// FUNCTION: BIONICLE 0x55c770
void BinkPlayerLostDevice(BINKPLAYER *player) {
    IDirect3DDevice9 *device;

    player->lost = 0;
    if (player->bink != NULL) {
        if (player->textures != NULL) {
            if (bink_d3d != NULL) {
                device = bink_d3d->device;
                if (device != NULL) {
                    device->SetTexture(0, NULL);
                }
            }
            BinkTexturesFree(player->textures);
            player->textures = NULL;
            player->lost = 1;
        }
        if (player->surface != NULL) {
            d3dRelease((void **)&player->surface);
            player->lost |= 2;
        }
    }
}

/* Remakes them after the reset. */
// FUNCTION: BIONICLE 0x55c7e0
void BinkPlayerResetDevice(BINKPLAYER *player) {
    IDirect3DTexture9 *texture;

    if (player->bink != NULL && bink_d3d != NULL && player->lost) {
        if (player->lost & 1) {
            player->textures = BinkTexturesCreate(bink_d3d, player->bink->Width, player->bink->Height, 0, 0x100);
        }
        if (player->lost & 2) {
            texture = (IDirect3DTexture9 *)NuTexGetD3DTexture(player->tid);
            if (texture != NULL) {
                texture->GetSurfaceLevel(0, &player->surface);
            }
        }
        player->lost = 0;
    }
}

/* A texture format, and its BinkCopyToBufferRect surface type (layout ours). */
typedef struct binkformat_s {
    D3DFORMAT format;
    int surfacetype;
    int bpp;
    int alpha;
} BINKFORMAT;

/* Picks the first texture format the device takes, best first, and the first with
 * alpha. Returns whether both were found. */
// FUNCTION: BIONICLE 0x55c850
int BinkFindFormats(IDirect3D9 *d3d, D3DFORMAT adapterformat, BINKD3D *bink) {
    BINKFORMAT formats[7] = {
        {D3DFMT_X8R8G8B8, 0, 4, 0},
        {D3DFMT_R8G8B8, 8, 3, 0},
        {D3DFMT_R5G6B5, 3, 2, 0},
        {D3DFMT_X1R5G5B5, 2, 2, 0},
        {D3DFMT_A8R8G8B8, 1, 4, 1},
        {D3DFMT_A4R4G4B4, 5, 2, 1},
        {D3DFMT_A1R5G5B5, 4, 2, 1},
    };
    unsigned int i;

    for (i = 0; i < 7; i++) {
        if (d3d->CheckDeviceFormat(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, adapterformat, 0, D3DRTYPE_TEXTURE, formats[i].format) >= 0) {
            bink->format = formats[i].format;
            bink->surfacetype = formats[i].surfacetype;
            bink->bpp = formats[i].bpp;
            break;
        }
    }
    if (i == 7) {
        return 0;
    }
    for (i = 0; i < 7; i++) {
        if (formats[i].alpha && d3d->CheckDeviceFormat(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, adapterformat, 0, D3DRTYPE_TEXTURE, formats[i].format) >= 0) {
            bink->format_alpha = formats[i].format;
            bink->surfacetype_alpha = formats[i].surfacetype;
            bink->bpp_alpha = formats[i].bpp;
            break;
        }
    }
    return i != 7;
}

/* Clears the screen to black and starts a frame. */
// FUNCTION: BIONICLE 0x55c9e0
void BinkD3DBeginFrame(BINKD3D *d3d) {
    if (d3d != NULL) {
        d3d->device->Clear(0, NULL, D3DCLEAR_TARGET, 0xff000000, 1.0f, 0);
        d3d->device->BeginScene();
    }
}

/* Ends the frame, draws the render callback over it and shows it. */
// FUNCTION: BIONICLE 0x55ca20
void BinkD3DEndFrame(BINKD3D *d3d) {
    if (d3d != NULL) {
        d3d->device->EndScene();
        NuFmvRenderCallback();
        d3d->device->Present(NULL, NULL, NULL, NULL);
    }
}

/* The texture size for size texels: the next power of two up to 1024. */
// FUNCTION: BIONICLE 0x55ca50
static unsigned int BinkRoundSize(unsigned int size) {
    if (size > 16) {
        if (size > 64) {
            if (size > 128) {
                if (size > 256) {
                    return size > 512 ? 1024 : 512;
                }
                return 256;
            }
            return 128;
        }
        return size > 32 ? 64 : 32;
    }
    if (size > 4) {
        return size > 8 ? 16 : 8;
    }
    if (size > 2) {
        return 4;
    }
    return size;
}

/* A width x height texture, dynamic if the device allows (else managed), cleared to
 * zero. pitch is unused. */
// FUNCTION: BIONICLE 0x55cab0
IDirect3DTexture9 *BinkCreateTexture(IDirect3DDevice9 *device, D3DFORMAT format, int pitch, int bpp, unsigned int width, unsigned int height) {
    IDirect3DTexture9 *texture;
    D3DLOCKED_RECT lr;
    unsigned char *bits;
    unsigned int y;
    unsigned int rowbytes;

    texture = NULL;
    if (device->CreateTexture(width, height, 1, D3DUSAGE_DYNAMIC, format, D3DPOOL_DEFAULT, &texture, NULL) >= 0 ||
        device->CreateTexture(width, height, 1, 0, format, D3DPOOL_MANAGED, &texture, NULL) >= 0) {
        if (texture->LockRect(0, &lr, NULL, 0) >= 0) {
            rowbytes = bpp * width;
            bits = (unsigned char *)lr.pBits;
            for (y = 0; y < height; y++) {
                memset(bits, 0, rowbytes);
                bits += lr.Pitch;
            }
            texture->UnlockRect(0);
        }
    }
    return texture;
}

/* Draws the current texture as a w x h quad at (x, y), scaled, with alpha in the
 * vertex colours. */
// FUNCTION: BIONICLE 0x55cb70
static void BinkDrawQuad(IDirect3DDevice9 *device, float x, float y, float xscale, float yscale, int w, int h, float alpha) {
    BINKVERTEX v[4];

    v[0].x = x;
    v[0].y = y;
    v[0].z = 0.0f;
    v[0].rhw = 1.0f;
    v[0].diffuse = ((int)(alpha * 255.0f) << 24) | 0xffffff;
    v[0].specular = v[0].diffuse;
    v[0].u = 0.0f;
    v[0].v = 0.0f;
    v[1] = v[0];
    v[1].x = w * xscale + x;
    v[1].u = 1.0f;
    v[2] = v[0];
    v[2].y = h * yscale + y;
    v[2].v = 1.0f;
    v[3] = v[1];
    v[3].y = v[2].y;
    v[3].v = 1.0f;
    device->SetVertexShader(NULL);
    device->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1);
    device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, v, sizeof(BINKVERTEX));
}

/* Opaque movies draw without blending; translucent ones blend by texture and vertex
 * alpha. */
// FUNCTION: BIONICLE 0x55cc90
static void BinkTexturesSetStates(BINKTEXTURES *tex, float alpha) {
    if (alpha >= 0.9999 && !tex->alpha) {
        tex->device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        tex->device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
        tex->device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        tex->device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    } else {
        tex->device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        tex->device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        tex->device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        tex->device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
        tex->device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        tex->device->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
        tex->device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    }
    /* Written once: the original's copy of this call in the opaque arm (0x55cced-0x55ccfe) takes
     * the vtable in edx as the blended arm's does (0x55cd71-0x55cd82), against that arm's own
     * ecx, edx alternation: one statement, which MSVC copied in front of each ret. */
    tex->device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
}

/* Tiles of tilesize textures, with smaller power-of-two textures along the right and
 * bottom edges. NULL if any can't be made. */
// FUNCTION: BIONICLE 0x55cd90
BINKTEXTURES *BinkTexturesCreateTiled(BINKD3D *d3d, unsigned int width, unsigned int height, int alpha, unsigned int tilesize) {
    BINKTEXTURES *tex;
    IDirect3DTexture9 **tiles;
    unsigned int bpp;
    unsigned int pitch;
    unsigned int tilesx;
    unsigned int edgew;
    unsigned int tilesy;
    unsigned int remy;
    unsigned int edgeh;
    unsigned int ntiles;
    unsigned int x;
    unsigned int y;
    unsigned int i;

    if (alpha) {
        bpp = d3d->bpp_alpha;
    } else {
        bpp = d3d->bpp;
    }
    pitch = (width * bpp + 15) & ~15;
    tilesx = width / tilesize;
    unsigned int remx;
    remx = width % tilesize;
    edgew = BinkRoundSize(remx);
    tilesy = height / tilesize;
    remy = height % tilesize;
    edgeh = BinkRoundSize(remy);
    ntiles = ((width - 1 + tilesize) / tilesize) * ((height - 1 + tilesize) / tilesize);
    tex = (BINKTEXTURES *)malloc(sizeof(BINKTEXTURES) + ntiles * sizeof(IDirect3DTexture9 *));
    if (NULL == tex) {
        return NULL;
    }
    memset(tex, 0, sizeof(BINKTEXTURES));
    tex->tiles = tiles = (IDirect3DTexture9 **)(tex + 1);
    tex->device = d3d->device;
    tex->width = width;
    tex->pitch = pitch;
    tex->edgew = edgew;
    tex->ntiles = ntiles;
    tex->edgeh = edgeh;
    tex->bpp = bpp;
    tex->remx = remx;
    tex->height = height;
    tex->alpha = alpha;
    tex->tilesy = tilesy;
    tex->tilesx = tilesx;
    tex->remy = remy;
    tex->tilesize = tilesize;
    tex->surfacetype = alpha ? d3d->surfacetype_alpha : d3d->surfacetype;
    tex->format = alpha ? d3d->format_alpha : d3d->format;
    y = 0;
    while (y < tex->tilesy) {
        for (x = 0; x < tex->tilesx; x++) {
            *tiles++ = BinkCreateTexture(d3d->device, tex->format, tex->pitch, tex->bpp, tex->tilesize, tex->tilesize);
        }
        if (tex->edgew) {
            *tiles++ = BinkCreateTexture(d3d->device, tex->format, tex->pitch, tex->bpp, tex->edgew, tex->tilesize);
        }
        y++;
    }
    if (tex->edgeh) {
        for (x = 0; x < tex->tilesx; x++) {
            *tiles++ = BinkCreateTexture(d3d->device, tex->format, tex->pitch, tex->bpp, tex->tilesize, tex->edgeh);
        }
        if (tex->edgew) {
            *tiles = BinkCreateTexture(d3d->device, tex->format, tex->pitch, tex->bpp, tex->edgew, tex->edgeh);
        }
    }
    i = 0;
    while (i < tex->ntiles) {
        if (tex->tiles[i] == NULL) {
            i = 0;
            while (i < tex->ntiles) {
                if (tex->tiles[i] != NULL) {
                    tex->tiles[i]->Release();
                    tex->tiles[i] = NULL;
                }
                i++;
            }
            free(tex);
            return NULL;
        }
        i++;
    }
    tex->single = 0;
    return tex;
}

// FUNCTION: BIONICLE 0x55d010
void BinkTexturesFreeTiled(BINKTEXTURES *tex) {
    unsigned int i;

    if (tex->tiles != NULL) {
        for (i = 0; i < tex->ntiles; i++) {
            if (tex->tiles[i] != NULL) {
                tex->tiles[i]->Release();
            }
        }
        tex->tiles = NULL;
        free(tex);
    }
}

/* Locks the next tile and says where it goes in the movie; 0 (and back to the first
 * tile) when all are done. */
// FUNCTION: BIONICLE 0x55d060
int BinkTexturesLockTiled(BINKTEXTURES *tex, void **dest, int *pitch, int *type, int *x, int *y, int *w, int *h) {
    D3DLOCKED_RECT lr;
    unsigned int across;
    unsigned int row;
    unsigned int col;

    if (tex->next < tex->ntiles && tex->tiles[tex->next]->LockRect(0, &lr, NULL, 0) >= 0) {
        if (dest != NULL) {
            *dest = lr.pBits;
        }
        if (pitch != NULL) {
            *pitch = lr.Pitch;
        }
        if (type != NULL) {
            *type = tex->surfacetype;
        }
        across = tex->tilesx + (tex->edgew != 0);
        row = tex->next / across;
        col = tex->next - row * across;
        if (x != NULL) {
            *x = tex->tilesize * col;
        }
        if (y != NULL) {
            *y = tex->tilesize * row;
        }
        if (w != NULL) {
            *w = col >= tex->tilesx ? tex->edgew : tex->tilesize;
        }
        if (h != NULL) {
            *h = row >= tex->tilesy ? tex->edgeh : tex->tilesize;
        }
        tex->next++;
        return 1;
    }
    tex->next = 0;
    return 0;
}

// FUNCTION: BIONICLE 0x55d160
void BinkTexturesDrawTiled(BINKTEXTURES *tex, float x, float y, float xscale, float yscale, float alpha) {
    IDirect3DTexture9 **tiles;
    float tw;
    float th;
    unsigned int row;
    unsigned int col;
    float cx;
    float cy;

    BinkTexturesSetStates(tex, alpha);
    tiles = tex->tiles;
    tw = xscale * (float)tex->tilesize;
    th = (float)tex->tilesize * yscale;
    cy = y;
    for (row = 0; row < tex->tilesy; row++) {
        cx = x;
        for (col = 0; col < tex->tilesx; col++) {
            tex->device->SetTexture(0, (IDirect3DBaseTexture9 *)*tiles++);
            BinkDrawQuad(tex->device, cx, cy, xscale, yscale, tex->tilesize, tex->tilesize, alpha);
            cx += tw;
        }
        if (tex->edgew) {
            tex->device->SetTexture(0, (IDirect3DBaseTexture9 *)*tiles++);
            BinkDrawQuad(tex->device, cx, cy, xscale, yscale, tex->edgew, tex->tilesize, alpha);
        }
        cy += th;
    }
    if (tex->edgeh) {
        cx = x;
        for (col = 0; col < tex->tilesx; col++) {
            tex->device->SetTexture(0, (IDirect3DBaseTexture9 *)*tiles++);
            BinkDrawQuad(tex->device, cx, cy, xscale, yscale, tex->tilesize, tex->edgeh, alpha);
            cx += tw;
        }
        if (tex->edgew) {
            tex->device->SetTexture(0, (IDirect3DBaseTexture9 *)*tiles);
            BinkDrawQuad(tex->device, cx, cy, xscale, yscale, tex->edgew, tex->edgeh, alpha);
        }
    }
}

// FUNCTION: BIONICLE 0x55d340
void BinkTexturesDrawSingle(BINKTEXTURES *tex, float x, float y, float xscale, float yscale, float alpha) {
    BinkTexturesSetStates(tex, alpha);
    tex->device->SetTexture(0, (IDirect3DBaseTexture9 *)tex->texture);
    BinkDrawQuad(tex->device, x, y, xscale, yscale, tex->width, tex->height, alpha);
}

/* Locks the texture the first time and returns 0 the second (so the copy loop runs
 * once). */
// FUNCTION: BIONICLE 0x55d3a0
int BinkTexturesLockSingle(BINKTEXTURES *tex, void **dest, int *pitch, int *type, int *x, int *y, int *w, int *h) {
    D3DLOCKED_RECT lr;

    if (!tex->next) {
        if (dest != NULL || pitch != NULL) {
            if (tex->texture->LockRect(0, &lr, NULL, 0) < 0) {
                return 0;
            }
            if (dest != NULL) {
                *dest = lr.pBits;
            }
            if (pitch != NULL) {
                *pitch = lr.Pitch;
            }
            if (x != NULL) {
                *x = 0;
            }
            if (y != NULL) {
                *y = 0;
            }
            if (w != NULL) {
                *w = tex->width;
            }
            if (h != NULL) {
                *h = tex->height;
            }
        }
        if (type != NULL) {
            *type = tex->surfacetype;
        }
        tex->next = 1;
        return 1;
    }
    tex->next = 0;
    return 0;
}

/* One texture of the movie's size. If it can't be made, this writes through NULL (as
 * the original does). */
// FUNCTION: BIONICLE 0x55d460
BINKTEXTURES *BinkTexturesCreateSingle(BINKD3D *d3d, unsigned int width, unsigned int height, int alpha, unsigned int tilesize) {
    BINKTEXTURES *tex;
    int bpp;

    tex = (BINKTEXTURES *)malloc(sizeof(BINKTEXTURES));
    if (tex == NULL) {
        return NULL;
    }
    memset(tex, 0, sizeof(BINKTEXTURES));
    if (alpha) {
        bpp = d3d->bpp_alpha;
    } else {
        bpp = d3d->bpp;
    }
    tex->device = d3d->device;
    tex->width = width;
    tex->height = height;
    tex->alpha = alpha;
    tex->bpp = bpp;
    tex->surfacetype = alpha ? d3d->surfacetype_alpha : d3d->surfacetype;
    tex->format = alpha ? d3d->format_alpha : d3d->format;
    tex->next = 0;
    tex->texture = BinkCreateTexture(d3d->device, tex->format, tex->pitch, bpp, width, height);
    if (tex->texture == NULL) {
        free(tex);
        tex = NULL;
    }
    tex->single = 1;
    return tex;
}

// FUNCTION: BIONICLE 0x55d510
void BinkTexturesDraw(BINKTEXTURES *tex, float x, float y, float xscale, float yscale, float alpha) {
    if (tex == NULL) {
        return;
    }
    if (tex->single) {
        BinkTexturesDrawSingle(tex, x, y, xscale, yscale, alpha);
        return;
    }
    BinkTexturesDrawTiled(tex, x, y, xscale, yscale, alpha);
}

/* Locks the next texture to copy into; returns 0 when all are done. */
// FUNCTION: BIONICLE 0x55d530
int BinkTexturesLock(BINKTEXTURES *tex, void **dest, int *pitch, int *type, int *x, int *y, int *w, int *h) {
    if (tex == NULL) {
        return 0;
    }
    if (tex->single) {
        return BinkTexturesLockSingle(tex, dest, pitch, type, x, y, w, h);
    }
    return BinkTexturesLockTiled(tex, dest, pitch, type, x, y, w, h);
}

// FUNCTION: BIONICLE 0x55d560
void BinkTexturesUnlock(BINKTEXTURES *tex) {
    if (tex != NULL) {
        if (tex->single) {
            tex->texture->UnlockRect(0);
            return;
        }
        tex->tiles[tex->next - 1]->UnlockRect(0);
    }
}

/* One texture when the movie's size is a power of two (or the device allows any size),
 * else tiles. */
// FUNCTION: BIONICLE 0x55d590
BINKTEXTURES *BinkTexturesCreate(BINKD3D *d3d, unsigned int width, unsigned int height, int alpha, unsigned int tilesize) {
    if ((BinkRoundSize(width) == width && BinkRoundSize(height) == height) || d3d->nonpow2) {
        return BinkTexturesCreateSingle(d3d, width, height, alpha, tilesize);
    }
    return BinkTexturesCreateTiled(d3d, width, height, alpha, tilesize);
}

// FUNCTION: BIONICLE 0x55d5f0
void BinkTexturesFree(BINKTEXTURES *tex) {
    if (tex != NULL) {
        if (tex->single) {
            if (tex->texture != NULL) {
                tex->texture->Release();
            }
            free(tex);
            return;
        }
        BinkTexturesFreeTiled(tex);
    }
}
