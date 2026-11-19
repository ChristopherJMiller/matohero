#ifndef D3D9_API_H
#define D3D9_API_H

/* The Direct3D 9 interfaces the PC code calls, declared here (our own declarations of
 * the public API, method order as in d3d9.h). C++ only; the C files use small local
 * vtables instead. Parameters the code doesn't use are left loosely typed. */

#include <windows.h>

typedef DWORD D3DFORMAT;
typedef DWORD D3DPOOL;
typedef DWORD D3DRENDERSTATETYPE;
typedef DWORD D3DTEXTURESTAGESTATETYPE;
typedef DWORD D3DSAMPLERSTATETYPE;
typedef DWORD D3DTRANSFORMSTATETYPE;
typedef DWORD D3DPRIMITIVETYPE;
typedef DWORD D3DCOLOR;

typedef struct _D3DLOCKED_RECT {
    INT Pitch;
    void *pBits;
} D3DLOCKED_RECT;

typedef struct _D3DMATRIX {
    float m[4][4];
} D3DMATRIX;

typedef struct _D3DDISPLAYMODE {
    UINT Width;
    UINT Height;
    UINT RefreshRate;
    D3DFORMAT Format;
} D3DDISPLAYMODE;

struct IDirect3DSurface9;
struct IDirect3DBaseTexture9;
struct IDirect3DDevice9;

/* IUnknown, IDirect3DResource9 and IDirect3DBaseTexture9 come first. */
/* A surface's description (d3d9types.h's D3DSURFACE_DESC; the enums as DWORDs). */
typedef struct _D3DSURFACE_DESC {
    DWORD Format;
    DWORD Type;
    DWORD Usage;
    DWORD Pool;
    DWORD MultiSampleType;
    DWORD MultiSampleQuality;
    UINT Width;
    UINT Height;
} D3DSURFACE_DESC;

struct IDirect3DTexture9 {
    virtual HRESULT __stdcall QueryInterface(const void *riid, void **ppvObj) = 0;
    virtual ULONG __stdcall AddRef(void) = 0;
    virtual ULONG __stdcall Release(void) = 0;
    virtual HRESULT __stdcall GetDevice(void **ppDevice) = 0;
    virtual HRESULT __stdcall SetPrivateData(const void *refguid, const void *pData, DWORD SizeOfData, DWORD Flags) = 0;
    virtual HRESULT __stdcall GetPrivateData(const void *refguid, void *pData, DWORD *pSizeOfData) = 0;
    virtual HRESULT __stdcall FreePrivateData(const void *refguid) = 0;
    virtual DWORD __stdcall SetPriority(DWORD PriorityNew) = 0;
    virtual DWORD __stdcall GetPriority(void) = 0;
    virtual void __stdcall PreLoad(void) = 0;
    virtual DWORD __stdcall GetType(void) = 0;
    virtual DWORD __stdcall SetLOD(DWORD LODNew) = 0;
    virtual DWORD __stdcall GetLOD(void) = 0;
    virtual DWORD __stdcall GetLevelCount(void) = 0;
    virtual HRESULT __stdcall SetAutoGenFilterType(DWORD FilterType) = 0;
    virtual DWORD __stdcall GetAutoGenFilterType(void) = 0;
    virtual void __stdcall GenerateMipSubLevels(void) = 0;
    virtual HRESULT __stdcall GetLevelDesc(UINT Level, void *pDesc) = 0;
    virtual HRESULT __stdcall GetSurfaceLevel(UINT Level, IDirect3DSurface9 **ppSurfaceLevel) = 0;
    virtual HRESULT __stdcall LockRect(UINT Level, D3DLOCKED_RECT *pLockedRect, const RECT *pRect, DWORD Flags) = 0;
    virtual HRESULT __stdcall UnlockRect(UINT Level) = 0;
    virtual HRESULT __stdcall AddDirtyRect(const RECT *pDirtyRect) = 0;
};

struct IDirect3DSurface9 {
    virtual HRESULT __stdcall QueryInterface(const void *riid, void **ppvObj) = 0;
    virtual ULONG __stdcall AddRef(void) = 0;
    virtual ULONG __stdcall Release(void) = 0;
    virtual HRESULT __stdcall GetDevice(void **ppDevice) = 0;
    virtual HRESULT __stdcall SetPrivateData(const void *refguid, const void *pData, DWORD SizeOfData, DWORD Flags) = 0;
    virtual HRESULT __stdcall GetPrivateData(const void *refguid, void *pData, DWORD *pSizeOfData) = 0;
    virtual HRESULT __stdcall FreePrivateData(const void *refguid) = 0;
    virtual DWORD __stdcall SetPriority(DWORD PriorityNew) = 0;
    virtual DWORD __stdcall GetPriority(void) = 0;
    virtual void __stdcall PreLoad(void) = 0;
    virtual DWORD __stdcall GetType(void) = 0;
    virtual HRESULT __stdcall GetContainer(const void *riid, void **ppContainer) = 0;
    virtual HRESULT __stdcall GetDesc(D3DSURFACE_DESC *pDesc) = 0;
};

/* d3d9types.h's D3DVIEWPORT9. */
typedef struct _D3DVIEWPORT9 {
    DWORD X;
    DWORD Y;
    DWORD Width;
    DWORD Height;
    float MinZ;
    float MaxZ;
} D3DVIEWPORT9;

/* The vertex buffer: IUnknown, IDirect3DResource9, then Lock and Unlock. */
struct IDirect3DVertexBuffer9 {
    virtual HRESULT __stdcall QueryInterface(const void *riid, void **ppvObj) = 0;
    virtual ULONG __stdcall AddRef(void) = 0;
    virtual ULONG __stdcall Release(void) = 0;
    virtual HRESULT __stdcall GetDevice(void **ppDevice) = 0;
    virtual HRESULT __stdcall SetPrivateData(const void *refguid, const void *pData, DWORD SizeOfData, DWORD Flags) = 0;
    virtual HRESULT __stdcall GetPrivateData(const void *refguid, void *pData, DWORD *pSizeOfData) = 0;
    virtual HRESULT __stdcall FreePrivateData(const void *refguid) = 0;
    virtual DWORD __stdcall SetPriority(DWORD PriorityNew) = 0;
    virtual DWORD __stdcall GetPriority(void) = 0;
    virtual void __stdcall PreLoad(void) = 0;
    virtual DWORD __stdcall GetType(void) = 0;
    virtual HRESULT __stdcall Lock(UINT OffsetToLock, UINT SizeToLock, void **ppbData, DWORD Flags) = 0;
    virtual HRESULT __stdcall Unlock(void) = 0;
};

/* D3DCAPS9 (0x130 bytes; a plain struct of scalars, as in d3d9caps.h). */
struct D3DCAPS9 {
    DWORD DeviceType;
    UINT AdapterOrdinal;
    DWORD Caps, Caps2, Caps3, PresentationIntervals, CursorCaps, DevCaps, PrimitiveMiscCaps, RasterCaps, ZCmpCaps;
    DWORD SrcBlendCaps, DestBlendCaps, AlphaCmpCaps, ShadeCaps, TextureCaps, TextureFilterCaps, CubeTextureFilterCaps;
    DWORD VolumeTextureFilterCaps, TextureAddressCaps, VolumeTextureAddressCaps, LineCaps;
    DWORD MaxTextureWidth, MaxTextureHeight, MaxVolumeExtent, MaxTextureRepeat, MaxTextureAspectRatio, MaxAnisotropy;
    float MaxVertexW, GuardBandLeft, GuardBandTop, GuardBandRight, GuardBandBottom, ExtentsAdjust;
    DWORD StencilCaps, FVFCaps, TextureOpCaps, MaxTextureBlendStages, MaxSimultaneousTextures, VertexProcessingCaps;
    DWORD MaxActiveLights, MaxUserClipPlanes, MaxVertexBlendMatrices, MaxVertexBlendMatrixIndex;
    float MaxPointSize;
    DWORD MaxPrimitiveCount, MaxVertexIndex, MaxStreams, MaxStreamStride, VertexShaderVersion, MaxVertexShaderConst;
    DWORD PixelShaderVersion;
    float PixelShader1xMaxValue;
    DWORD DevCaps2;
    float MaxNpatchTessellationLevel;
    DWORD Reserved5, MasterAdapterOrdinal, AdapterOrdinalInGroup, NumberOfAdaptersInGroup, DeclTypes, NumSimultaneousRTs;
    DWORD StretchRectFilterCaps;
    DWORD VS20Caps, VS20DynamicFlowControlDepth, VS20NumTemps, VS20StaticFlowControlDepth;
    DWORD PS20Caps, PS20DynamicFlowControlDepth, PS20NumTemps, PS20StaticFlowControlDepth, PS20NumInstructionSlots;
    DWORD VertexTextureFilterCaps, MaxVShaderInstructionsExecuted, MaxPShaderInstructionsExecuted;
    DWORD MaxVertexShader30InstructionSlots, MaxPixelShader30InstructionSlots;
};

/* D3DGAMMARAMP. */
typedef struct _D3DGAMMARAMP {
    WORD red[256];
    WORD green[256];
    WORD blue[256];
} D3DGAMMARAMP;

/* D3DVERTEXELEMENT9 (d3d9types.h) and the values the game's declarations use. */
typedef struct _D3DVERTEXELEMENT9 {
    WORD Stream;
    WORD Offset;
    BYTE Type;
    BYTE Method;
    BYTE Usage;
    BYTE UsageIndex;
} D3DVERTEXELEMENT9;

#define D3DDECLTYPE_FLOAT1 0
#define D3DDECLTYPE_FLOAT2 1
#define D3DDECLTYPE_FLOAT3 2
#define D3DDECLTYPE_FLOAT4 3
#define D3DDECLTYPE_D3DCOLOR 4
#define D3DDECLTYPE_UNUSED 17
#define D3DDECLMETHOD_DEFAULT 0
#define D3DDECLUSAGE_POSITION 0
#define D3DDECLUSAGE_BLENDWEIGHT 1
#define D3DDECLUSAGE_BLENDINDICES 2
#define D3DDECLUSAGE_NORMAL 3
#define D3DDECLUSAGE_TEXCOORD 5
#define D3DDECLUSAGE_TANGENT 6
#define D3DDECLUSAGE_BINORMAL 7
#define D3DDECLUSAGE_POSITIONT 9
#define D3DDECLUSAGE_COLOR 10
#define D3DDECL_END() {0xff, 0, D3DDECLTYPE_UNUSED, 0, 0, 0}

#define D3DVS_VERSION(major, minor) (0xfffe0000 | ((major) << 8) | (minor))
#define D3DPS_VERSION(major, minor) (0xffff0000 | ((major) << 8) | (minor))

#pragma pack(push, 4)
struct D3DADAPTER_IDENTIFIER9 {
    char Driver[512];
    char Description[512];
    char DeviceName[32];
    LARGE_INTEGER DriverVersion;
    DWORD VendorId;
    DWORD DeviceId;
    DWORD SubSysId;
    DWORD Revision;
    char DeviceIdentifier[16];
    DWORD WHQLLevel;
};
#pragma pack(pop)

struct IDirect3D9;
extern "C" IDirect3D9 *__stdcall Direct3DCreate9(UINT SDKVersion);

struct IDirect3D9 {
    virtual HRESULT __stdcall QueryInterface(const void *riid, void **ppvObj) = 0;
    virtual ULONG __stdcall AddRef(void) = 0;
    virtual ULONG __stdcall Release(void) = 0;
    virtual HRESULT __stdcall RegisterSoftwareDevice(void *pInitializeFunction) = 0;
    virtual UINT __stdcall GetAdapterCount(void) = 0;
    virtual HRESULT __stdcall GetAdapterIdentifier(UINT Adapter, DWORD Flags, void *pIdentifier) = 0;
    virtual UINT __stdcall GetAdapterModeCount(UINT Adapter, D3DFORMAT Format) = 0;
    virtual HRESULT __stdcall EnumAdapterModes(UINT Adapter, D3DFORMAT Format, UINT Mode, D3DDISPLAYMODE *pMode) = 0;
    virtual HRESULT __stdcall GetAdapterDisplayMode(UINT Adapter, D3DDISPLAYMODE *pMode) = 0;
    virtual HRESULT __stdcall CheckDeviceType(UINT Adapter, DWORD DevType, D3DFORMAT AdapterFormat, D3DFORMAT BackBufferFormat, BOOL bWindowed) = 0;
    virtual HRESULT __stdcall CheckDeviceFormat(UINT Adapter, DWORD DeviceType, D3DFORMAT AdapterFormat, DWORD Usage, DWORD RType, D3DFORMAT CheckFormat) = 0;
    virtual HRESULT __stdcall CheckDeviceMultiSampleType(UINT Adapter, DWORD DeviceType, D3DFORMAT SurfaceFormat, BOOL Windowed, DWORD MultiSampleType, DWORD *pQualityLevels) = 0;
    virtual HRESULT __stdcall CheckDepthStencilMatch(UINT Adapter, DWORD DeviceType, D3DFORMAT AdapterFormat, D3DFORMAT RenderTargetFormat, D3DFORMAT DepthStencilFormat) = 0;
    virtual HRESULT __stdcall CheckDeviceFormatConversion(UINT Adapter, DWORD DeviceType, D3DFORMAT SourceFormat, D3DFORMAT TargetFormat) = 0;
    virtual HRESULT __stdcall GetDeviceCaps(UINT Adapter, DWORD DeviceType, D3DCAPS9 *pCaps) = 0;
    virtual void *__stdcall GetAdapterMonitor(UINT Adapter) = 0;
    virtual HRESULT __stdcall CreateDevice(UINT Adapter, DWORD DeviceType, HWND hFocusWindow, DWORD BehaviorFlags, void *pPresentationParameters, IDirect3DDevice9 **ppReturnedDeviceInterface) = 0;
};

struct IDirect3DDevice9 {
    virtual HRESULT __stdcall QueryInterface(const void *riid, void **ppvObj) = 0;
    virtual ULONG __stdcall AddRef(void) = 0;
    virtual ULONG __stdcall Release(void) = 0;
    virtual HRESULT __stdcall TestCooperativeLevel(void) = 0;
    virtual UINT __stdcall GetAvailableTextureMem(void) = 0;
    virtual HRESULT __stdcall EvictManagedResources(void) = 0;
    virtual HRESULT __stdcall GetDirect3D(IDirect3D9 **ppD3D9) = 0;
    virtual HRESULT __stdcall GetDeviceCaps(D3DCAPS9 *pCaps) = 0;
    virtual HRESULT __stdcall GetDisplayMode(UINT iSwapChain, D3DDISPLAYMODE *pMode) = 0;
    virtual HRESULT __stdcall GetCreationParameters(void *pParameters) = 0;
    virtual HRESULT __stdcall SetCursorProperties(UINT XHotSpot, UINT YHotSpot, IDirect3DSurface9 *pCursorBitmap) = 0;
    virtual void __stdcall SetCursorPosition(int X, int Y, DWORD Flags) = 0;
    virtual BOOL __stdcall ShowCursor(BOOL bShow) = 0;
    virtual HRESULT __stdcall CreateAdditionalSwapChain(void *pPresentationParameters, void **pSwapChain) = 0;
    virtual HRESULT __stdcall GetSwapChain(UINT iSwapChain, void **pSwapChain) = 0;
    virtual UINT __stdcall GetNumberOfSwapChains(void) = 0;
    virtual HRESULT __stdcall Reset(void *pPresentationParameters) = 0;
    virtual HRESULT __stdcall Present(const RECT *pSourceRect, const RECT *pDestRect, HWND hDestWindowOverride, const void *pDirtyRegion) = 0;
    virtual HRESULT __stdcall GetBackBuffer(UINT iSwapChain, UINT iBackBuffer, DWORD Type, IDirect3DSurface9 **ppBackBuffer) = 0;
    virtual HRESULT __stdcall GetRasterStatus(UINT iSwapChain, void *pRasterStatus) = 0;
    virtual HRESULT __stdcall SetDialogBoxMode(BOOL bEnableDialogs) = 0;
    virtual void __stdcall SetGammaRamp(UINT iSwapChain, DWORD Flags, const void *pRamp) = 0;
    virtual void __stdcall GetGammaRamp(UINT iSwapChain, void *pRamp) = 0;
    virtual HRESULT __stdcall CreateTexture(UINT Width, UINT Height, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DTexture9 **ppTexture, HANDLE *pSharedHandle) = 0;
    virtual HRESULT __stdcall CreateVolumeTexture(UINT Width, UINT Height, UINT Depth, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, void **ppVolumeTexture, HANDLE *pSharedHandle) = 0;
    virtual HRESULT __stdcall CreateCubeTexture(UINT EdgeLength, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, void **ppCubeTexture, HANDLE *pSharedHandle) = 0;
    virtual HRESULT __stdcall CreateVertexBuffer(UINT Length, DWORD Usage, DWORD FVF, D3DPOOL Pool, void **ppVertexBuffer, HANDLE *pSharedHandle) = 0;
    virtual HRESULT __stdcall CreateIndexBuffer(UINT Length, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, void **ppIndexBuffer, HANDLE *pSharedHandle) = 0;
    virtual HRESULT __stdcall CreateRenderTarget(UINT Width, UINT Height, D3DFORMAT Format, DWORD MultiSample, DWORD MultisampleQuality, BOOL Lockable, IDirect3DSurface9 **ppSurface, HANDLE *pSharedHandle) = 0;
    virtual HRESULT __stdcall CreateDepthStencilSurface(UINT Width, UINT Height, D3DFORMAT Format, DWORD MultiSample, DWORD MultisampleQuality, BOOL Discard, IDirect3DSurface9 **ppSurface, HANDLE *pSharedHandle) = 0;
    virtual HRESULT __stdcall UpdateSurface(IDirect3DSurface9 *pSourceSurface, const RECT *pSourceRect, IDirect3DSurface9 *pDestinationSurface, const POINT *pDestPoint) = 0;
    virtual HRESULT __stdcall UpdateTexture(IDirect3DBaseTexture9 *pSourceTexture, IDirect3DBaseTexture9 *pDestinationTexture) = 0;
    virtual HRESULT __stdcall GetRenderTargetData(IDirect3DSurface9 *pRenderTarget, IDirect3DSurface9 *pDestSurface) = 0;
    virtual HRESULT __stdcall GetFrontBufferData(UINT iSwapChain, IDirect3DSurface9 *pDestSurface) = 0;
    virtual HRESULT __stdcall StretchRect(IDirect3DSurface9 *pSourceSurface, const RECT *pSourceRect, IDirect3DSurface9 *pDestSurface, const RECT *pDestRect, DWORD Filter) = 0;
    virtual HRESULT __stdcall ColorFill(IDirect3DSurface9 *pSurface, const RECT *pRect, D3DCOLOR color) = 0;
    virtual HRESULT __stdcall CreateOffscreenPlainSurface(UINT Width, UINT Height, D3DFORMAT Format, D3DPOOL Pool, IDirect3DSurface9 **ppSurface, HANDLE *pSharedHandle) = 0;
    virtual HRESULT __stdcall SetRenderTarget(DWORD RenderTargetIndex, IDirect3DSurface9 *pRenderTarget) = 0;
    virtual HRESULT __stdcall GetRenderTarget(DWORD RenderTargetIndex, IDirect3DSurface9 **ppRenderTarget) = 0;
    virtual HRESULT __stdcall SetDepthStencilSurface(IDirect3DSurface9 *pNewZStencil) = 0;
    virtual HRESULT __stdcall GetDepthStencilSurface(IDirect3DSurface9 **ppZStencilSurface) = 0;
    virtual HRESULT __stdcall BeginScene(void) = 0;
    virtual HRESULT __stdcall EndScene(void) = 0;
    virtual HRESULT __stdcall Clear(DWORD Count, const void *pRects, DWORD Flags, D3DCOLOR Color, float Z, DWORD Stencil) = 0;
    virtual HRESULT __stdcall SetTransform(D3DTRANSFORMSTATETYPE State, const D3DMATRIX *pMatrix) = 0;
    virtual HRESULT __stdcall GetTransform(D3DTRANSFORMSTATETYPE State, D3DMATRIX *pMatrix) = 0;
    virtual HRESULT __stdcall MultiplyTransform(D3DTRANSFORMSTATETYPE State, const D3DMATRIX *pMatrix) = 0;
    virtual HRESULT __stdcall SetViewport(const void *pViewport) = 0;
    virtual HRESULT __stdcall GetViewport(void *pViewport) = 0;
    virtual HRESULT __stdcall SetMaterial(const void *pMaterial) = 0;
    virtual HRESULT __stdcall GetMaterial(void *pMaterial) = 0;
    virtual HRESULT __stdcall SetLight(DWORD Index, const void *pLight) = 0;
    virtual HRESULT __stdcall GetLight(DWORD Index, void *pLight) = 0;
    virtual HRESULT __stdcall LightEnable(DWORD Index, BOOL Enable) = 0;
    virtual HRESULT __stdcall GetLightEnable(DWORD Index, BOOL *pEnable) = 0;
    virtual HRESULT __stdcall SetClipPlane(DWORD Index, const float *pPlane) = 0;
    virtual HRESULT __stdcall GetClipPlane(DWORD Index, float *pPlane) = 0;
    virtual HRESULT __stdcall SetRenderState(D3DRENDERSTATETYPE State, DWORD Value) = 0;
    virtual HRESULT __stdcall GetRenderState(D3DRENDERSTATETYPE State, DWORD *pValue) = 0;
    virtual HRESULT __stdcall CreateStateBlock(DWORD Type, void **ppSB) = 0;
    virtual HRESULT __stdcall BeginStateBlock(void) = 0;
    virtual HRESULT __stdcall EndStateBlock(void **ppSB) = 0;
    virtual HRESULT __stdcall SetClipStatus(const void *pClipStatus) = 0;
    virtual HRESULT __stdcall GetClipStatus(void *pClipStatus) = 0;
    virtual HRESULT __stdcall GetTexture(DWORD Stage, IDirect3DBaseTexture9 **ppTexture) = 0;
    virtual HRESULT __stdcall SetTexture(DWORD Stage, IDirect3DBaseTexture9 *pTexture) = 0;
    virtual HRESULT __stdcall GetTextureStageState(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD *pValue) = 0;
    virtual HRESULT __stdcall SetTextureStageState(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD Value) = 0;
    virtual HRESULT __stdcall GetSamplerState(DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD *pValue) = 0;
    virtual HRESULT __stdcall SetSamplerState(DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD Value) = 0;
    virtual HRESULT __stdcall ValidateDevice(DWORD *pNumPasses) = 0;
    virtual HRESULT __stdcall SetPaletteEntries(UINT PaletteNumber, const void *pEntries) = 0;
    virtual HRESULT __stdcall GetPaletteEntries(UINT PaletteNumber, void *pEntries) = 0;
    virtual HRESULT __stdcall SetCurrentTexturePalette(UINT PaletteNumber) = 0;
    virtual HRESULT __stdcall GetCurrentTexturePalette(UINT *PaletteNumber) = 0;
    virtual HRESULT __stdcall SetScissorRect(const RECT *pRect) = 0;
    virtual HRESULT __stdcall GetScissorRect(RECT *pRect) = 0;
    virtual HRESULT __stdcall SetSoftwareVertexProcessing(BOOL bSoftware) = 0;
    virtual BOOL __stdcall GetSoftwareVertexProcessing(void) = 0;
    virtual HRESULT __stdcall SetNPatchMode(float nSegments) = 0;
    virtual float __stdcall GetNPatchMode(void) = 0;
    virtual HRESULT __stdcall DrawPrimitive(D3DPRIMITIVETYPE PrimitiveType, UINT StartVertex, UINT PrimitiveCount) = 0;
    virtual HRESULT __stdcall DrawIndexedPrimitive(D3DPRIMITIVETYPE PrimitiveType, INT BaseVertexIndex, UINT MinVertexIndex, UINT NumVertices, UINT startIndex, UINT primCount) = 0;
    virtual HRESULT __stdcall DrawPrimitiveUP(D3DPRIMITIVETYPE PrimitiveType, UINT PrimitiveCount, const void *pVertexStreamZeroData, UINT VertexStreamZeroStride) = 0;
    virtual HRESULT __stdcall DrawIndexedPrimitiveUP(D3DPRIMITIVETYPE PrimitiveType, UINT MinVertexIndex, UINT NumVertices, UINT PrimitiveCount, const void *pIndexData, D3DFORMAT IndexDataFormat, const void *pVertexStreamZeroData, UINT VertexStreamZeroStride) = 0;
    virtual HRESULT __stdcall ProcessVertices(UINT SrcStartIndex, UINT DestIndex, UINT VertexCount, void *pDestBuffer, void *pVertexDecl, DWORD Flags) = 0;
    virtual HRESULT __stdcall CreateVertexDeclaration(const void *pVertexElements, void **ppDecl) = 0;
    virtual HRESULT __stdcall SetVertexDeclaration(void *pDecl) = 0;
    virtual HRESULT __stdcall GetVertexDeclaration(void **ppDecl) = 0;
    virtual HRESULT __stdcall SetFVF(DWORD FVF) = 0;
    virtual HRESULT __stdcall GetFVF(DWORD *pFVF) = 0;
    virtual HRESULT __stdcall CreateVertexShader(const DWORD *pFunction, void **ppShader) = 0;
    virtual HRESULT __stdcall SetVertexShader(void *pShader) = 0;
    virtual HRESULT __stdcall GetVertexShader(void **ppShader) = 0;
    virtual HRESULT __stdcall SetVertexShaderConstantF(UINT StartRegister, const float *pConstantData, UINT Vector4fCount) = 0;
    virtual HRESULT __stdcall GetVertexShaderConstantF(UINT StartRegister, float *pConstantData, UINT Vector4fCount) = 0;
    virtual HRESULT __stdcall SetVertexShaderConstantI(UINT StartRegister, const int *pConstantData, UINT Vector4iCount) = 0;
    virtual HRESULT __stdcall GetVertexShaderConstantI(UINT StartRegister, int *pConstantData, UINT Vector4iCount) = 0;
    virtual HRESULT __stdcall SetVertexShaderConstantB(UINT StartRegister, const BOOL *pConstantData, UINT BoolCount) = 0;
    virtual HRESULT __stdcall GetVertexShaderConstantB(UINT StartRegister, BOOL *pConstantData, UINT BoolCount) = 0;
    virtual HRESULT __stdcall SetStreamSource(UINT StreamNumber, void *pStreamData, UINT OffsetInBytes, UINT Stride) = 0;
    virtual HRESULT __stdcall GetStreamSource(UINT StreamNumber, void **ppStreamData, UINT *pOffsetInBytes, UINT *pStride) = 0;
    virtual HRESULT __stdcall SetStreamSourceFreq(UINT StreamNumber, UINT Setting) = 0;
    virtual HRESULT __stdcall GetStreamSourceFreq(UINT StreamNumber, UINT *pSetting) = 0;
    virtual HRESULT __stdcall SetIndices(void *pIndexData) = 0;
    virtual HRESULT __stdcall GetIndices(void **ppIndexData) = 0;
    virtual HRESULT __stdcall CreatePixelShader(const DWORD *pFunction, void **ppShader) = 0;
    virtual HRESULT __stdcall SetPixelShader(void *pShader) = 0;
    virtual HRESULT __stdcall GetPixelShader(void **ppShader) = 0;
    virtual HRESULT __stdcall SetPixelShaderConstantF(UINT StartRegister, const float *pConstantData, UINT Vector4fCount) = 0;
    virtual HRESULT __stdcall GetPixelShaderConstantF(UINT StartRegister, float *pConstantData, UINT Vector4fCount) = 0;
    virtual HRESULT __stdcall SetPixelShaderConstantI(UINT StartRegister, const int *pConstantData, UINT Vector4iCount) = 0;
    virtual HRESULT __stdcall GetPixelShaderConstantI(UINT StartRegister, int *pConstantData, UINT Vector4iCount) = 0;
    virtual HRESULT __stdcall SetPixelShaderConstantB(UINT StartRegister, const BOOL *pConstantData, UINT BoolCount) = 0;
    virtual HRESULT __stdcall GetPixelShaderConstantB(UINT StartRegister, BOOL *pConstantData, UINT BoolCount) = 0;
    virtual HRESULT __stdcall DrawRectPatch(UINT Handle, const float *pNumSegs, const void *pRectPatchInfo) = 0;
    virtual HRESULT __stdcall DrawTriPatch(UINT Handle, const float *pNumSegs, const void *pTriPatchInfo) = 0;
    virtual HRESULT __stdcall DeletePatch(UINT Handle) = 0;
    virtual HRESULT __stdcall CreateQuery(DWORD Type, void **ppQuery) = 0;
};

/* Constants the PC code uses (values from the D3D9 API). */
#define D3DADAPTER_DEFAULT 0
#define D3DDEVTYPE_HAL 1
#define D3DRTYPE_TEXTURE 3
#define D3DFMT_R8G8B8 20
#define D3DFMT_A8R8G8B8 21
#define D3DFMT_X8R8G8B8 22
#define D3DFMT_R5G6B5 23
#define D3DFMT_X1R5G5B5 24
#define D3DFMT_A1R5G5B5 25
#define D3DFMT_A4R4G4B4 26
#define D3DDEVTYPE_REF 2
#define D3DCREATE_MULTITHREADED 0x4
#define D3DCREATE_SOFTWARE_VERTEXPROCESSING 0x20
#define D3DCREATE_HARDWARE_VERTEXPROCESSING 0x40
#define D3DCREATE_MIXED_VERTEXPROCESSING 0x80
#define D3DDEVCAPS_HWTRANSFORMANDLIGHT 0x10000
#define D3DFMT_D24S8 75
#define D3DFMT_A16B16G16R16F 113
#define D3DFMT_G16R16F 114
#define D3DUSAGE_RENDERTARGET 0x1
#define D3DUSAGE_DEPTHSTENCIL 0x2
#define D3DUSAGE_QUERY_FILTER 0x20000
#define D3DUSAGE_QUERY_POSTPIXELSHADER_BLENDING 0x80000
#define D3DRS_FILLMODE 8
#define D3DUSAGE_SOFTWAREPROCESSING 0x10
#define D3DUSAGE_WRITEONLY 0x8
#define D3DUSAGE_DYNAMIC 0x200
#define D3DPOOL_DEFAULT 0
#define D3DPOOL_MANAGED 1
#define D3DCLEAR_TARGET 1
#define D3DPT_TRIANGLESTRIP 5
#define D3DPT_TRIANGLEFAN 6
#define D3DFVF_XYZRHW 0x004
#define D3DFVF_DIFFUSE 0x040
#define D3DFVF_SPECULAR 0x080
#define D3DFVF_TEX1 0x100
#define D3DRS_ZENABLE 7
#define D3DRS_ZWRITEENABLE 14
#define D3DRS_ALPHATESTENABLE 15
#define D3DRS_CULLMODE 22
#define D3DRS_ALPHAREF 24
#define D3DRS_ALPHAFUNC 25
#define D3DRS_LIGHTING 137
#define D3DCULL_NONE 1
#define D3DCMP_GREATER 5
#define D3DSAMP_ADDRESSU 1
#define D3DSAMP_ADDRESSV 2
#define D3DSAMP_MAGFILTER 5
#define D3DSAMP_MINFILTER 6
#define D3DSAMP_MIPFILTER 7
#define D3DTADDRESS_CLAMP 3
/* d3d9.h's device-state errors (MAKE_D3DHRESULT). */
#define D3DERR_DRIVERINTERNALERROR ((HRESULT)0x88760827L)
#define D3DERR_DEVICELOST ((HRESULT)0x88760868L)
#define D3DERR_DEVICENOTRESET ((HRESULT)0x88760869L)
#define D3DTEXF_NONE 0
#define D3DTEXF_LINEAR 2
#define D3DTS_VIEW 2
#define D3DTS_PROJECTION 3
#define D3DTS_WORLD 256
#define D3DRS_SRCBLEND 19
#define D3DRS_DESTBLEND 20
#define D3DRS_ALPHABLENDENABLE 27
#define D3DBLEND_SRCALPHA 5
#define D3DBLEND_INVSRCALPHA 6
#define D3DTSS_COLOROP 1
#define D3DTSS_COLORARG1 2
#define D3DTSS_COLORARG2 3
#define D3DTSS_ALPHAOP 4
#define D3DTSS_ALPHAARG1 5
#define D3DTSS_ALPHAARG2 6
#define D3DTOP_DISABLE 1
#define D3DTOP_SELECTARG1 2
#define D3DTOP_MODULATE 4
#define D3DTOP_MODULATE2X 5
#define D3DTA_DIFFUSE 0
#define D3DTA_TEXTURE 2

#endif
