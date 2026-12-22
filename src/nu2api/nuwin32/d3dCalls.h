#ifndef D3DCALLS_H
#define D3DCALLS_H

/* The PC platform layer's Direct3D wrappers (d3dCalls.cpp): each calls the device through
 * its vtable, stores the result in d3d_result and passes it with the wrapper's name to the
 * (empty in this build) error check. C++ only; C callers declare the ones they use. */

#include "d3d9_api.h"
#include "nudebug_pc.h"

extern "C" {
/* The last Direct3D result, the device, and the statistics and flags the wrappers use
 * (names ours). */
extern int d3d_result;
extern IDirect3DDevice9 *d3d_device;
extern int draw_primitive_count;
extern int draw_indexed_primitive_count;
extern int draw_primitive_up_count;
extern int shader_model;

extern unsigned char rendertarget_cache_enabled;
extern unsigned char rendertarget_cache_active;
extern IDirect3DSurface9 *rendertarget_cache_surface;

/* The empty function every wrapper reports its result to (folded; defined in d3dCalls.cpp since 2026-12-22, was pc/folded_pc.c). */
void NuPCEmptyFolded(...);
}

extern "C" {
void d3dCreateDevice(IDirect3D9 *d3d, UINT adapter, DWORD device_type, HWND window, DWORD flags, void *params);
int PCDeviceIsAbsent(void);
void d3dReleaseDevice(void);
IDirect3DDevice9 *d3dGetDevice(void);
void d3dBeginScene(void);
void d3dClear(DWORD count, const void *rects, DWORD flags, DWORD colour, float z, DWORD stencil);
void d3dCreateIndexBuffer(UINT length, DWORD usage, DWORD format, DWORD pool, void **ib, HANDLE *shared);
void d3dCreatePixelShader(const DWORD *function, void **shader);
void d3dCreateTexture(UINT width, UINT height, UINT levels, DWORD usage, DWORD format, DWORD pool, void **tex);
void d3dCreateVertexBuffer(UINT length, DWORD usage, DWORD fvf, DWORD pool, void **vb);
void d3dCreateVertexDeclaration(const void *elements, void **decl);
void d3dCreateVertexShader(const DWORD *function, void **shader);
void d3dDrawIndexedPrimitive(DWORD type, int base_vertex, UINT min_vertex, UINT num_vertices, UINT start_index, UINT prim_count);
void d3dDrawPrimitive(DWORD type, UINT start_vertex, UINT prim_count);
void d3dDrawPrimitiveUP(DWORD type, UINT prim_count, const void *vertices, UINT stride);
void d3dEndScene(void);
void d3dGetBackBuffer(UINT swap_chain, UINT back_buffer, DWORD type, IDirect3DSurface9 **surface);
void d3dGetDepthStencilSurface(IDirect3DSurface9 **surface);
void d3dGetDeviceCaps(D3DCAPS9 *caps);
int PCDeviceCheckFormat(DWORD format, DWORD resource_type, DWORD usage);
void d3dGetRenderState(DWORD state, DWORD *value);
void d3dGetViewport(void *viewport);
void d3dPresent(const RECT *src, const RECT *dest, HWND window, const void *dirty);
int d3dReset(void *params);
void d3dSetDepthStencilSurface(IDirect3DSurface9 *surface);
void d3dSetIndices(void *ib);
void d3dSetPixelShader(void *shader);
void d3dSetPixelShaderConstantF(UINT reg, const float *data, UINT count);
void d3dSetRenderState(DWORD state, DWORD value);
void d3dSetRenderTarget(DWORD index, IDirect3DSurface9 *surface);
void d3dSetSamplerState(DWORD sampler, DWORD type, DWORD value);
void d3dSetSoftwareVertexProcessing(BOOL software);
void d3dSetStreamSource(UINT stream, void *vb, UINT offset, UINT stride);
void d3dSetTexture(DWORD stage, IDirect3DBaseTexture9 *tex);
void d3dSetTextureStageState(DWORD stage, DWORD type, DWORD value);
void d3dSetTransform(DWORD state, const D3DMATRIX *m);
void d3dSetVertexDeclaration(void *decl);
void d3dSetVertexShader(void *shader);
void d3dSetVertexShaderConstantF(UINT reg, const float *data, UINT count);
void d3dSetViewport(const void *viewport);
int d3dShowCursor(BOOL show);
void d3dStretchRect(IDirect3DSurface9 *src, const RECT *src_rect, IDirect3DSurface9 *dest, const RECT *dest_rect, DWORD filter);
int PCDeviceTestCooperativeLevel(void);
void d3dCreateTextureFromFile(char *fname, void **tex);
void d3dxCreateFont(int height, UINT width, UINT weight, UINT mip_levels, BOOL italic, DWORD charset, DWORD precision,
                    DWORD quality, DWORD pitch_and_family, const char *face_name, void **font);
void d3dCreateTextureFromMemory(const void *data, UINT size, void **tex);
void d3dCreateCubeTextureFromMemory(const void *data, UINT size, void **tex);
void d3dCreateCubeTextureFromFile(char *fname, void **tex);
void d3dxCreateEffect(const void *src_data, UINT src_data_len, const void *defines, void *include, DWORD flags, void *pool,
                      void **effect, void **errors);
void d3dRelease(IUnknown **obj);
void d3dVBLock(UINT offset, UINT size, void **data, DWORD flags, IDirect3DVertexBuffer9 *vb);
void d3dVBUnlock(IDirect3DVertexBuffer9 *vb);

/* Part 2: the display's free functions (the PCDISPLAY and PCEFFECT methods are in pcdisplay.h). */
struct nurndritem_s;
void PCDeviceSetGammaRamp(const void *ramp);
int PCFindDisplayMode(D3DDISPLAYMODE *modes, int count, int width, int height, int exact_width, int exact_height);
void PCBuildResolutionList(D3DDISPLAYMODE *modes, int count, D3DDISPLAYMODE *modes2, int count2);
void PCGetResolution(int i, int *width, int *height, int *mode_format, int *format, int *refresh);
void PCGetResolutionEx(int i, int *width, int *height, int *mode_format, int *format, int *refresh);
void PCSetQualityLevel(int level);
int PCGetQualityLevel(void);
void PCSetQualityLevelWrapper(int level);
int PCGetQualityLevelWrapper(void);
void PCCreateShadowMap(void);
void PCSetShadowTarget(unsigned char shadow, unsigned char force);
void PCReleaseShadowMap(void);
int PCCreateOffscreenTargets(void);
int PCReleaseOffscreenTargets(void);
int PCReleaseEffectPool(void);
void PCEffectsOnLostDevice(void);
void PCEffectsOnResetDevice(void);
int PCCreateEffects(void);
/* Their callers (the item draw handlers) pass a third argument, which these ignore. */
int PCEffectEnd(struct nurndritem_s *item, void *arg, void *unused);
int PCEffectBegin(struct nurndritem_s *item, void *arg, void *unused);
int PCSelectEffect(struct nurndritem_s *item);
int PCDetectGpuVendor(void);
UINT PCGetAdapterVendorId(void);
UINT PCGetAdapterDeviceId(void);
int PCCreateExtraTargets(void);
int PCCreateExtraTargetChain(void);
int PCReleaseExtraTargets(void);
void PCRestoreBackBufferTarget(unsigned char enable);
void PCGraphicsFatalDiagnostic(PC_NATIVE_DEBUG_STATE *state, const char *format, ...);
}

/* A record of the GPU table (16 bytes; the pointers are names). unknown_04 holds feature
 * bits PCDetectHardwareFeatures reads (1, 2, 0x40). */
struct PCGPURECORD {
    UINT device_id;
    int unknown_04;
    const char *name;
    const char *name2;
};

extern "C" PCGPURECORD *PCGetGpuRecord(void);

/* A vertex buffer the renderer fills from the CPU (the morph item's blended positions). */
extern IDirect3DVertexBuffer9 *pc_offscreen_vb;

#endif
