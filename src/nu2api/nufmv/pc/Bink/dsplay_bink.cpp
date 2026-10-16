#include <windows.h>
#include <stdarg.h>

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
    void *device;
    int format;
    int surfacetype;
    int alpha;
    int bpp;
    unsigned int width;
    unsigned int height;
    unsigned int next; /* the tile to lock next, or the single texture's locked flag */
    int single;
} BINKTEXTURES;

/* The Direct3D state the player shares between movies (layout ours). */
typedef struct binkd3d_s {
    void *d3d;
    void *device;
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
BINKTEXTURES *BinkTexturesCreateTiled(BINKD3D *d3d, unsigned int width, unsigned int height, int alpha, unsigned int tilesize);
int BinkTexturesLockTiled(BINKTEXTURES *tex, void **dest, int *pitch, int *type, int *x, int *y, int *w, int *h);
void BinkTexturesDrawTiled(BINKTEXTURES *tex, float x, float y, float xscale, float yscale, float alpha);
void BinkTexturesDrawSingle(BINKTEXTURES *tex, float x, float y, float xscale, float yscale, float alpha);
int BinkTexturesLockSingle(BINKTEXTURES *tex, void **dest, int *pitch, int *type, int *x, int *y, int *w, int *h);
BINKTEXTURES *BinkTexturesCreateSingle(BINKD3D *d3d, unsigned int width, unsigned int height, int alpha, unsigned int tilesize);
void BinkTexturesUnlock(BINKTEXTURES *tex);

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

/* One texture when the movie's size is a power of two (or the device allows any size),
 * else tiles. */
// FUNCTION: BIONICLE 0x55d590
BINKTEXTURES *BinkTexturesCreate(BINKD3D *d3d, unsigned int width, unsigned int height, int alpha, unsigned int tilesize) {
    if ((BinkRoundSize(width) == width && BinkRoundSize(height) == height) || d3d->nonpow2) {
        return BinkTexturesCreateSingle(d3d, width, height, alpha, tilesize);
    }
    return BinkTexturesCreateTiled(d3d, width, height, alpha, tilesize);
}
