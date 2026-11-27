#ifndef PCDISPLAY_H
#define PCDISPLAY_H

/* The PC display: a C++ object in the PC platform layer (d3dCalls.cpp) holding the
 * Direct3D objects, the device caps and the screen size. Layout from the assembly,
 * field names ours; the exe's one instance is pc_display (0x270 bytes: the warning box,
 * PCNativeWarningDebugState, follows it). C++ only. */

#include "d3d9_api.h"

/* D3DPRESENT_PARAMETERS (0x38 bytes, as in d3d9types.h). */
struct PCPRESENT {
    UINT BackBufferWidth;
    UINT BackBufferHeight;
    D3DFORMAT BackBufferFormat;
    UINT BackBufferCount;
    DWORD MultiSampleType;
    DWORD MultiSampleQuality;
    DWORD SwapEffect;
    HWND hDeviceWindow;
    BOOL Windowed;
    BOOL EnableAutoDepthStencil;
    D3DFORMAT AutoDepthStencilFormat;
    DWORD Flags;
    UINT FullScreen_RefreshRate;
    UINT PresentationInterval;
};

struct PCDISPLAY {
    int created;                 /* +0x000 */
    int unknown_004;             /* multisample types tested */
    int multisample_index;       /* +0x008 index into the multisample type table */
    int multisample_types[4];    /* +0x00c the multisample types the device supports (0 where not) */
    int multithreaded;           /* +0x01c */
    IDirect3D9 *d3d;             /* +0x020 */
    D3DCAPS9 caps;               /* +0x024 */
    IUnknown *font;              /* +0x154 the debug font (Arial 14) */
    PCPRESENT pp;                /* +0x158 */
    D3DDISPLAYMODE desktop_mode; /* +0x190 */
    int unknown_1a0[6];          /* +0x1a0 */
    int unknown_1b8[2];          /* +0x1b8 */
    IDirect3DSurface9 *back_buffer; /* +0x1c0 the back buffer; also what the movie player draws into */
    D3DDISPLAYMODE *modes16;     /* +0x1c4 the display modes in format 0x16 (X8R8G8B8) */
    D3DDISPLAYMODE *modes17;     /* +0x1c8 the modes in format 0x17 */
    UINT mode_count16;           /* +0x1cc */
    UINT mode_count17;           /* +0x1d0 */
    IDirect3DSurface9 *depth_surface; /* +0x1d4 */
    unsigned char force_software; /* +0x1d8 */
    unsigned char force_ref;      /* +0x1d9 */
    int requested_windowed;      /* +0x1dc */
    int requested_width;         /* +0x1e0 */
    int requested_height;        /* +0x1e4 */
    int requested_refresh;       /* +0x1e8 */
    int multisample_type;        /* +0x1ec */
    int multisample_quality;     /* +0x1f0 */
    int requested_multisample;   /* +0x1f4 index into multisample_types */
    int fill_mode;               /* +0x1f8 */
    IDirect3DSurface9 *unknown_1fc; /* +0x1fc */
    IDirect3DSurface9 *unknown_200; /* +0x200 */
    char unknown_204[0x228 - 0x204];
    LARGE_INTEGER timer_frequency; /* +0x228 */
    float timer_230;             /* +0x230 */
    float timer_234;             /* +0x234 */
    float timer_238;             /* +0x238 */
    int timer_23c;               /* +0x23c */
    float timer_240;             /* +0x240 */
    float timer_244;             /* +0x244 */
    float frame_time;            /* +0x248 seconds the last frame took */
    float frame_rate;            /* +0x24c frames per second, averaged over about a second */
    float timer_now;             /* +0x250 */
    float timer_delta;           /* +0x254 */
    float timer_fps;             /* +0x258 */
    char unknown_25c[4];
    LARGE_INTEGER timer_last;    /* +0x260 */
    IDirect3DSurface9 *render_surface; /* +0x268 the surface of render_texture */
    IDirect3DTexture9 *render_texture; /* +0x26c a back-buffer sized render target */

    PCDISPLAY(void);
    ~PCDISPLAY(void);
    void Shutdown(void);
    void SetRequestedWindowed(int windowed);
    void SetRequestedMode(int width, int height, int refresh);
    void SetMultisample(int index);
    void CreateOrResetDevice(void);
    void DetectFeatureSupport(void);
    void InitializeFactory(void);
    void InitializeAdapter(void);
    void ReleaseDefaultPoolResources(void);
    int IsCreated(void);
    void SetCreated(int created);
    int SetMultisampleChecked(int index);
    int SupportsMultisample(int index);
    void GetDeviceCaps(void);
    void CreateDefaultTargets(void);
    void ReleaseDefaultTargets(void);
    IDirect3DTexture9 *GetRenderTexture(void);
    void ResetFrameTimer(void);
    void UpdateFrameTimer(void);
    D3DDISPLAYMODE *FindRefreshRate(int width, int height);
    int GetRefreshRates(int width, int height, int *rates);
    int GetField188(void);

    /* The back buffer surface (name ours). */
    IDirect3DSurface9 *GetBackBuffer(void);
};

extern PCDISPLAY pc_display;

/* One compiled effect slot (the exe has ten, pc_effects, 0x2f0 bytes each); see
 * PCCreateEffects. Only the fields found so far. */
struct ID3DXEffect;
struct nurndritem_s;
struct PCEFFECTPARAM {
    const char *handle; /* the effect parameter's D3DXHANDLE, or NULL */
    int unknown_04;
};

/* The effect parameters, by index into PCEFFECT::params (from the semantic names). */
enum {
    PCFX_TEXTUREDIFFUSE = 0,
    PCFX_MTXWORLD = 1,
    PCFX_MTXVIEW = 2,
    PCFX_MTXPROJECTION = 3,
    PCFX_MTXVIEWPROJECTION = 4,
    PCFX_AMBIENTCOLOR = 5,
    PCFX_DIRLIGHT0 = 6,
    PCFX_COLORLIGHT0 = 7,
    PCFX_DIRLIGHT1 = 8,
    PCFX_COLORLIGHT1 = 9,
    PCFX_DIRLIGHT2 = 10,
    PCFX_COLORLIGHT2 = 11,
    PCFX_MATERIALCOLOR = 12,
    PCFX_ALPHAANIMUV = 13,
    PCFX_BUMPANIMUV = 14,
    PCFX_TEXTUREENVCUBE = 15,
    PCFX_TEXTUREENVIROMENTCUBE = 16,
    PCFX_TEXTUREBUMP = 17,
    PCFX_PLAYERPOSITION = 18,
    PCFX_LEGOPARAMETERS = 19,
    PCFX_MTXSKINMATRIX = 20,
    PCFX_CAMERAPOSITION = 21,
    PCFX_MTXSPECULARMATRIX = 22,
    PCFX_SPECULARSTRENGTH = 23,
    PCFX_TEXTURESPECULAR = 24,
    PCFX_SPECULARPOWER = 25,
    PCFX_TEXTURE_ENVBACKBUFFER = 26,
    PCFX_TEXTURE_GLASSWATERBACKBUFFER = 27,
    PCFX_TEXTURE_FLOORBACKBUFFER = 28,
    PCFX_TEXTUREWATER = 29,
    PCFX_ENVIROMENTMAPSTRENGTH = 30,
    PCFX_FRESNELBIAS = 31,
    PCFX_FRESNELSCALE = 32,
    PCFX_FRESNELPOWER = 33,
    PCFX_MTXWATERTABLE = 34,
    PCFX_REFRACTSTRENGTH = 35,
    PCFX_TEXTUREGLASSFALLOFF = 36,
    PCFX_MTXSHADOWMAPTRANSFORM1 = 37,
    PCFX_MTXSHADOWLIGHTWORLD1 = 38,
    PCFX_SHADOWMAP = 39,
    PCFX_SHADOWATTENMAP = 40,
    PCFX_GLASSSTRENGTH = 41,
    PCFX_TEXTURERTY = 42,
    PCFX_BLOOMINTENSITY = 43,
    PCFX_FLOORLEVELY = 44,
    PCFX_HDRLIGHT1 = 45,
    PCFX_HDRLIGHTFALLOFF1 = 46,
    PCFX_MTXENVIRONMENT = 47,
    PCFX_MORPHBLENDFACTOR = 48,
    PCFX_MORPHCOLOR = 49,
    PCFX_WATERATTRIBUTES = 50,
    PCFX_TEXTUREDIFFUSEA = 51,
    PCFX_TEXTUREDIFFUSEB = 52,
    PCFX_TEXTUREDIFFUSEC = 53,
    PCFX_TEXTUREDIFFUSED = 54,
    PCFX_SHADOWBLENDFACTORS = 55,
    PCFX_MORPHINSTANCEWORLDMTX = 56,
    PCFX_TEXTUREHEIGHT = 58,
    PCFX_TEXTURENORMAL = 59,
    PCFX_TIME = 60,
    PCFX_WAVEAMPLITUDE = 61,
    PCFX_WAVEFREQUENCY = 62,
    PCFX_LIGHTFALLOFFDISTTABLE = 63,
    PCFX_LIGHTFALLOFFSLOPETABLE = 64,
    PCFX_LIGHTATTENUATIONTABLE = 65,
    PCFX_LIGHTCOLOURTABLE = 66,
    PCFX_LIGHTPOSITIONTABLE = 67,
    PCFX_KDIFFUSE = 68,
    PCFX_KOPACITY = 69,
    PCFX_KNORMAL = 70,
    PCFX_KPARALLAX = 71,
    PCFX_KSPECULAR = 72,
    PCFX_KCOSPOWER = 73,
    PCFX_AMBIENTCOLOUR = 74,
    PCFX_GAUSSIAN0 = 76,
    PCFX_GAUSSIAN1 = 77,
    PCFX_HIPASS = 78,
};

/* What an effect was created for: a name and flags (bit 2: casts shadows). */
struct PCEFFECTINFO {
    char name[32];
    unsigned int flags;
};

struct PCEFFECT {
    ID3DXEffect *effect;           /* +0x000 */
    int type;                      /* +0x004 */
    unsigned int description[4];   /* +0x008 the D3DXEFFECT_DESC */
    PCEFFECTPARAM params[79];      /* +0x018 */
    const char *technique_a;       /* +0x290 */
    const char *technique_c;       /* +0x294 */
    const char *technique_d;       /* +0x298 */
    char unknown_29c[4];
    const char *technique_b;       /* +0x2a0 */
    char unknown_2a4[4];
    PCEFFECTINFO info;             /* +0x2a8 */
    PCEFFECTINFO default_info;     /* +0x2cc */

    PCEFFECT(void);
    void Release(void);
    void SetVector(int index, const void *vector);
    int Create(const void *data, UINT size, int type, void *pool, const PCEFFECTINFO *info);
    int ReturnOne(struct nurndritem_s *item, void *arg);
    int Begin(struct nurndritem_s *item, void *arg);
    int End(struct nurndritem_s *item, void *arg);
    void OnLostDevice(void);
    void OnResetDevice(void);
};

extern PCEFFECT pc_effects[10];

extern "C" int pc_intel_extreme_graphics; /* pcapi.cpp: Intel chips get a simpler bloom */
extern IDirect3DTexture9 *pc_white_texture; /* d3dCalls.cpp: PC\\white.bmp */

#endif
