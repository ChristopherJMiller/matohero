#include <windows.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "d3d9_api.h"

extern "C" {
#include "nufile.h"
#include "nustring.h"
#include "folded.h"
}

#include "nufmv.h"
#include "pc/Bink/bink.h"

/* The PC movie player: Bink movies copied into Direct3D textures and drawn over the
 * screen, or into a material (NuFmvMtl). The texture code follows RAD's Direct3D 9
 * texture sample (tiles of power-of-two textures, or one texture when the size allows).
 * All names are ours except NuFmvPlayV and NuFmvMtlRewind (the PS2's). */

/* A movie and the textures it's copied into (layout ours). */
typedef struct binkplayer_s {
    HBINK bink;
    int unknown_04;
    void *textures; /* BINKTEXTURES, from BinkTexturesCreate */
    int unknown_0c;
    int playing;
    int unknown_14[9]; /* a NUTEX for the material's texture */
    int tid;
    void *surface;
    int width;
    int height;
    int lost; /* 1: the textures, 2: the surface were released for a lost device */
    int unknown_4c;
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
    int unknown_08;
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
void PCFmvBegin(int stopstreams);
void PCFmvEnd(void);
int NuRndrBeginScene(int hRT);
void NuRndrEndScene(void);

/* Not decompiled yet (nufmv_stubs.c). */
void NuFmvClose(void);
void BinkPlayerRender(BINKPLAYER *player);
int BinkD3DInit(void *dsound, void *d3d, void *device);
int BinkPlayerOpen(BINKPLAYER *player, char *filename, int unknown, float volume, int aspect, int audiochannel);
void BinkPlayerClose(BINKPLAYER *player);
void BinkPlayerLostDevice(BINKPLAYER *player);
void BinkPlayerResetDevice(BINKPLAYER *player);

/* The PC platform layer and renderer (names ours). */
extern void *pc_d3d;
int PCGetDeviceIndex(void);
void *d3dGetDevice(int index);
}

int NuFmvOpen(char *filename, float volume, int aspect, int audiochannel);
int NuFmvUpdate(void);
void BinkSleep(int us);
void BinkPlayerUpdate(BINKPLAYER *player);
int BinkTexturesLock(BINKTEXTURES *tex, void **dest, int *pitch, int *type, int *x, int *y, int *w, int *h);
void BinkTexturesUnlock(BINKTEXTURES *tex);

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
static void *nufmv_depth;

// GLOBAL: BIONICLE 0x34b6c90
static void *nufmv_rt;

// GLOBAL: BIONICLE 0x34b6c94
static BINKD3D *bink_d3d;

/* BinkCopyToBufferRect's surface type for each of our surface types. */
// GLOBAL: BIONICLE 0x34b6c9c
static unsigned int bink_surface_type[10];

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

/* The DirectSound object Bink plays through. */
// GLOBAL: BIONICLE 0x34b6ce8
static void *bink_dsound;

// GLOBAL: BIONICLE 0x6170f4
static int bink_copyall = 1;

// GLOBAL: BIONICLE 0x6170f8
static float bink_volume = 1.0f;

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
    if (fname != NULL) {
        PCFmvBegin(stopstreams);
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
    PCFmvEnd();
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

/* Opens a movie for NuFmvPlayV, setting up Bink's Direct3D state the first time. */
// FUNCTION: BIONICLE 0x55bd90
int NuFmvOpen(char *filename, float volume, int aspect, int audiochannel) {
    nufmv_rt = NULL;
    nufmv_depth = NULL;
    if (!nufmv_d3d_ready) {
        if (!BinkD3DInit(bink_dsound, pc_d3d, d3dGetDevice(PCGetDeviceIndex()))) {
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

/* Shows the next frame when it's due (muted while the app is in the background). */
// FUNCTION: BIONICLE 0x55c630
void BinkPlayerUpdate(BINKPLAYER *player) {
    if (pc_app_active) {
        if (bink_muted) {
            BinkSetVolume(player->bink, bink_soundtrack, (int)(bink_volume * 32768.0f));
            bink_muted = 0;
        }
        if (!BinkWait(player->bink)) {
            BinkPlayerBlit(player, (BINKTEXTURES *)player->textures, 3);
            BinkPlayerRender(player);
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
        tex->device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
        return;
    }
    tex->device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    tex->device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    tex->device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    tex->device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    tex->device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    tex->device->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    tex->device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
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
    unsigned int remx;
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
    pitch = (bpp * width + 15) & ~15;
    tilesx = width / tilesize;
    remx = width % tilesize;
    edgew = BinkRoundSize(remx);
    tilesy = height / tilesize;
    remy = height % tilesize;
    edgeh = BinkRoundSize(remy);
    ntiles = ((width - 1 + tilesize) / tilesize) * ((height - 1 + tilesize) / tilesize);
    tex = (BINKTEXTURES *)malloc(sizeof(BINKTEXTURES) + ntiles * sizeof(IDirect3DTexture9 *));
    if (tex == NULL) {
        return NULL;
    }
    memset(tex, 0, sizeof(BINKTEXTURES));
    tiles = (IDirect3DTexture9 **)(tex + 1);
    tex->tiles = tiles;
    tex->device = d3d->device;
    tex->pitch = pitch;
    tex->width = width;
    tex->edgew = edgew;
    tex->ntiles = ntiles;
    tex->bpp = bpp;
    tex->edgeh = edgeh;
    tex->height = height;
    tex->tilesx = tilesx;
    tex->remx = remx;
    tex->alpha = alpha;
    tex->tilesy = tilesy;
    tex->remy = remy;
    tex->tilesize = tilesize;
    tex->surfacetype = alpha ? d3d->surfacetype_alpha : d3d->surfacetype;
    tex->format = alpha ? d3d->format_alpha : d3d->format;
    for (y = 0; y < tex->tilesy; y++) {
        for (x = 0; x < tex->tilesx; x++) {
            *tiles++ = BinkCreateTexture(d3d->device, tex->format, tex->pitch, tex->bpp, tex->tilesize, tex->tilesize);
        }
        if (tex->edgew) {
            *tiles++ = BinkCreateTexture(d3d->device, tex->format, tex->pitch, tex->bpp, tex->edgew, tex->tilesize);
        }
    }
    if (tex->edgeh) {
        for (x = 0; x < tex->tilesx; x++) {
            *tiles++ = BinkCreateTexture(d3d->device, tex->format, tex->pitch, tex->bpp, tex->tilesize, tex->edgeh);
        }
        if (tex->edgew) {
            *tiles = BinkCreateTexture(d3d->device, tex->format, tex->pitch, tex->bpp, tex->edgew, tex->edgeh);
        }
    }
    for (i = 0; i < tex->ntiles; i++) {
        if (tex->tiles[i] == NULL) {
            for (i = 0; i < tex->ntiles; i++) {
                if (tex->tiles[i] != NULL) {
                    tex->tiles[i]->Release();
                    tex->tiles[i] = NULL;
                }
            }
            free(tex);
            return NULL;
        }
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
