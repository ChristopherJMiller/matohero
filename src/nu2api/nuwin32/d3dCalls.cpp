#pragma optimize("", off)

#include "d3dCalls.h"
#include "d3dx9_api.h"
#include "pcdisplay.h"

extern "C" {
#include "numem.h"

/* nufile (not its header: that declares the folded functions without prototypes). */
int NuFileSize(char *fname);
void *NuFileLoad(char *fname);
}

/* The PC platform layer's Direct3D wrappers: thin calls through the device's vtable that
 * pass each result, with the wrapper's own name, to an error check that is empty in the
 * shipped build. Built without optimisation (frame pointers, every call through the
 * globals). Names are the exe's own error strings; the structure follows the PC
 * decompilation of LEGO Star Wars: The Complete Saga (opensagadev/saga-pc,
 * src/nu2api/nuwin32/d3dApiCalls.cpp, GPL-3.0), written from our own assembly.
 * Part 1: 0x580a60-0x5818ff. */

/* pcapi: the frame critical section around the file loaders. */
extern "C" {
void PCFrameLock(void);
void PCFrameUnlock(void);
}

// GLOBAL: BIONICLE 0x3517f18
int d3d_result;

// GLOBAL: BIONICLE 0x3517f1c
IDirect3DDevice9 *d3d_device;

/* Creates the Direct3D device into d3d_device. */
// FUNCTION: BIONICLE 0x580a60
void d3dCreateDevice(IDirect3D9 *d3d, UINT adapter, DWORD device_type, HWND window, DWORD flags, void *params) {
    d3d_result = d3d->CreateDevice(adapter, device_type, window, flags, params, &d3d_device);
    // STRING: BIONICLE 0x5e3060
    NuPCEmptyFolded(d3d_result, "d3dCreateDevice");
}

/* True when there is no device. */
// FUNCTION: BIONICLE 0x580ab0
int PCDeviceIsAbsent(void) {
    if (d3d_device == NULL) {
        return 1;
    }
    return 0;
}

/* Releases the device. */
// FUNCTION: BIONICLE 0x580ad0
void d3dReleaseDevice(void) {
    if (d3d_device != NULL) {
        d3d_device->Release();
        d3d_device = NULL;
    }
}

/* The device. */
// FUNCTION: BIONICLE 0x580b00
IDirect3DDevice9 * d3dGetDevice(void) {
    return d3d_device;
}

/* Wraps BeginScene. */
// FUNCTION: BIONICLE 0x580b10
void d3dBeginScene(void) {
    d3d_result = d3d_device->BeginScene();
    // STRING: BIONICLE 0x5e3070
    NuPCEmptyFolded(d3d_result, "d3dBeginScene");
}

/* Wraps Clear. */
// FUNCTION: BIONICLE 0x580b50
void d3dClear(DWORD count, const void *rects, DWORD flags, DWORD colour, float z, DWORD stencil) {
    d3d_result = d3d_device->Clear(count, rects, flags, colour, z, stencil);
    // STRING: BIONICLE 0x5e3080
    NuPCEmptyFolded(d3d_result, "d3dClear");
}

/* Buffers are created for software vertex processing when there are no shaders. */
// FUNCTION: BIONICLE 0x580ba0
void d3dCreateIndexBuffer(UINT length, DWORD usage, DWORD format, DWORD pool, void **ib, HANDLE *shared) {
    if (shader_model == 0) {
        usage |= D3DUSAGE_SOFTWAREPROCESSING;
    }
    d3d_result = d3d_device->CreateIndexBuffer(length, usage, format, pool, ib, shared);
    // STRING: BIONICLE 0x5e308c
    NuPCEmptyFolded(d3d_result, "d3dCreateIndexBuffer");
}

/* Wraps CreatePixelShader. */
// FUNCTION: BIONICLE 0x580c00
void d3dCreatePixelShader(const DWORD *function, void **shader) {
    d3d_result = d3d_device->CreatePixelShader(function, shader);
    // STRING: BIONICLE 0x5e30a4
    NuPCEmptyFolded(d3d_result, "d3dCreatePixelShader");
}

/* Wraps CreateTexture. */
// FUNCTION: BIONICLE 0x580c40
void d3dCreateTexture(UINT width, UINT height, UINT levels, DWORD usage, DWORD format, DWORD pool, void **tex) {
    d3d_result = d3d_device->CreateTexture(width, height, levels, usage, format, pool, (IDirect3DTexture9 **)tex, NULL);
    // STRING: BIONICLE 0x5e30bc
    NuPCEmptyFolded(d3d_result, "d3dCreateTexture");
}

/* Wraps CreateVertexBuffer. */
// FUNCTION: BIONICLE 0x580c90
void d3dCreateVertexBuffer(UINT length, DWORD usage, DWORD fvf, DWORD pool, void **vb) {
    if (shader_model == 0) {
        usage |= D3DUSAGE_SOFTWAREPROCESSING;
    }
    d3d_result = d3d_device->CreateVertexBuffer(length, usage, fvf, pool, vb, NULL);
    // STRING: BIONICLE 0x5e30d0
    NuPCEmptyFolded(d3d_result, "d3dCreateVertexBuffer");
}

/* Wraps CreateVertexDeclaration. */
// FUNCTION: BIONICLE 0x580cf0
void d3dCreateVertexDeclaration(const void *elements, void **decl) {
    d3d_result = d3d_device->CreateVertexDeclaration(elements, decl);
    // STRING: BIONICLE 0x5e30e8
    NuPCEmptyFolded(d3d_result, "d3dCreateVertexDeclaration");
}

/* Wraps CreateVertexShader. */
// FUNCTION: BIONICLE 0x580d30
void d3dCreateVertexShader(const DWORD *function, void **shader) {
    d3d_result = d3d_device->CreateVertexShader(function, shader);
    // STRING: BIONICLE 0x5e3104
    NuPCEmptyFolded(d3d_result, "d3dCreateVertexShader");
}

/* Counts the draw calls. */
// FUNCTION: BIONICLE 0x580d70
void d3dDrawIndexedPrimitive(DWORD type, int base_vertex, UINT min_vertex, UINT num_vertices, UINT start_index, UINT prim_count) {
    draw_indexed_primitive_count++;
    d3d_result = d3d_device->DrawIndexedPrimitive(type, base_vertex, min_vertex, num_vertices, start_index, prim_count);
    // STRING: BIONICLE 0x5e311c
    NuPCEmptyFolded(d3d_result, "d3dDrawIndexedPrimitive");
}

/* Wraps DrawPrimitive. */
// FUNCTION: BIONICLE 0x580dd0
void d3dDrawPrimitive(DWORD type, UINT start_vertex, UINT prim_count) {
    draw_primitive_count++;
    d3d_result = d3d_device->DrawPrimitive(type, start_vertex, prim_count);
    // STRING: BIONICLE 0x5e3134
    NuPCEmptyFolded(d3d_result, "d3dDrawPrimitive");
}

/* Wraps DrawPrimitiveUP. */
// FUNCTION: BIONICLE 0x580e20
void d3dDrawPrimitiveUP(DWORD type, UINT prim_count, const void *vertices, UINT stride) {
    draw_primitive_up_count++;
    d3d_result = d3d_device->DrawPrimitiveUP(type, prim_count, vertices, stride);
    // STRING: BIONICLE 0x5e3148
    NuPCEmptyFolded(d3d_result, "d3dDrawPrimitiveUP");
}

/* Wraps EndScene. */
// FUNCTION: BIONICLE 0x580e70
void d3dEndScene(void) {
    d3d_result = d3d_device->EndScene();
    // STRING: BIONICLE 0x5e315c
    NuPCEmptyFolded(d3d_result, "d3dEndScene");
}

/* Wraps GetBackBuffer. */
// FUNCTION: BIONICLE 0x580eb0
void d3dGetBackBuffer(UINT swap_chain, UINT back_buffer, DWORD type, IDirect3DSurface9 **surface) {
    d3d_result = d3d_device->GetBackBuffer(swap_chain, back_buffer, type, surface);
    // STRING: BIONICLE 0x5e3168
    NuPCEmptyFolded(d3d_result, "d3dGetBackBuffer");
}

/* Wraps GetDepthStencilSurface. */
// FUNCTION: BIONICLE 0x580ef0
void d3dGetDepthStencilSurface(IDirect3DSurface9 **surface) {
    d3d_result = d3d_device->GetDepthStencilSurface(surface);
    // STRING: BIONICLE 0x5e317c
    NuPCEmptyFolded(d3d_result, "d3dGetDepthStencilSurface");
}

/* Wraps GetDeviceCaps. */
// FUNCTION: BIONICLE 0x580f30
void d3dGetDeviceCaps(D3DCAPS9 *caps) {
    d3d_result = d3d_device->GetDeviceCaps(caps);
    // STRING: BIONICLE 0x5e3198
    NuPCEmptyFolded(d3d_result, "d3dGetDeviceCaps");
}

/* Whether the device's adapter supports a format for a resource type and usage (name from saga-pc). */
// FUNCTION: BIONICLE 0x580f70
int PCDeviceCheckFormat(DWORD format, DWORD resource_type, DWORD usage) {
    IDirect3D9 *d3d;
    D3DCAPS9 caps;
    D3DDISPLAYMODE mode;
    int result;

    result = 0;
    d3d = NULL;
    d3d_device->GetDirect3D(&d3d);
    d3d_device->GetDeviceCaps(&caps);
    d3d->GetAdapterDisplayMode(caps.AdapterOrdinal, &mode);
    result = d3d->CheckDeviceFormat(caps.AdapterOrdinal, caps.DeviceType, mode.Format, usage, resource_type, format);
    d3d->Release();
    d3d = NULL;
    return result;
}

/* Wraps GetRenderState. */
// FUNCTION: BIONICLE 0x581030
void d3dGetRenderState(DWORD state, DWORD *value) {
    d3d_result = d3d_device->GetRenderState(state, value);
    // STRING: BIONICLE 0x5e31ac
    NuPCEmptyFolded(d3d_result, "d3dGetRenderState");
}

/* Wraps GetViewport. */
// FUNCTION: BIONICLE 0x581070
void d3dGetViewport(void *viewport) {
    d3d_result = d3d_device->GetViewport(viewport);
    // STRING: BIONICLE 0x5e31c0
    NuPCEmptyFolded(d3d_result, "d3dGetViewport");
}

/* Wraps Present. */
// FUNCTION: BIONICLE 0x5810b0
void d3dPresent(const RECT *src, const RECT *dest, HWND window, const void *dirty) {
    d3d_result = d3d_device->Present(src, dest, window, dirty);
    // STRING: BIONICLE 0x5e31d0
    NuPCEmptyFolded(d3d_result, "d3dPresent");
}

/* Wraps Reset. */
// FUNCTION: BIONICLE 0x5810f0
int d3dReset(void *params) {
    d3d_result = d3d_device->Reset(params);
    // STRING: BIONICLE 0x5e31dc
    NuPCEmptyFolded(d3d_result, "d3dReset");
    return d3d_result;
}

/* Wraps SetDepthStencilSurface. */
// FUNCTION: BIONICLE 0x581130
void d3dSetDepthStencilSurface(IDirect3DSurface9 *surface) {
    d3d_result = d3d_device->SetDepthStencilSurface(surface);
    // STRING: BIONICLE 0x5e31e8
    NuPCEmptyFolded(d3d_result, "d3dSetDepthStencilSurface");
}

/* Wraps SetIndices. */
// FUNCTION: BIONICLE 0x581170
void d3dSetIndices(void *ib) {
    d3d_result = d3d_device->SetIndices(ib);
    // STRING: BIONICLE 0x5e3204
    NuPCEmptyFolded(d3d_result, "d3dSetIndices");
}

/* Wraps SetPixelShader. */
// FUNCTION: BIONICLE 0x5811b0
void d3dSetPixelShader(void *shader) {
    d3d_result = d3d_device->SetPixelShader(shader);
    // STRING: BIONICLE 0x5e3214
    NuPCEmptyFolded(d3d_result, "d3dSetPixelShader");
}

/* Wraps SetPixelShaderConstantF. */
// FUNCTION: BIONICLE 0x5811f0
void d3dSetPixelShaderConstantF(UINT reg, const float *data, UINT count) {
    d3d_result = d3d_device->SetPixelShaderConstantF(reg, data, count);
    // STRING: BIONICLE 0x5e3228
    NuPCEmptyFolded(d3d_result, "d3dSetPixelShaderConstantF");
}

/* Wraps SetRenderState. */
// FUNCTION: BIONICLE 0x581230
void d3dSetRenderState(DWORD state, DWORD value) {
    d3d_result = d3d_device->SetRenderState(state, value);
    // STRING: BIONICLE 0x5e3244
    NuPCEmptyFolded(d3d_result, "d3dSetRenderState");
}

/* Sets a render target; while the extra targets are in use, the back buffer is replaced by their surface. */
// FUNCTION: BIONICLE 0x581270
void d3dSetRenderTarget(DWORD index, IDirect3DSurface9 *surface) {
    IDirect3DSurface9 *target;

    if (rendertarget_cache_enabled && rendertarget_cache_active) {
        if (surface == pc_display.GetBackBuffer()) {
            target = rendertarget_cache_surface;
        } else {
            target = surface;
        }
    } else {
        target = surface;
    }
    d3d_result = d3d_device->SetRenderTarget(index, target);
    // STRING: BIONICLE 0x5e3258
    NuPCEmptyFolded(d3d_result, "d3dSetRenderTarget");
}

/* Wraps SetSamplerState. */
// FUNCTION: BIONICLE 0x5812f0
void d3dSetSamplerState(DWORD sampler, DWORD type, DWORD value) {
    d3d_result = d3d_device->SetSamplerState(sampler, type, value);
    // STRING: BIONICLE 0x5e326c
    NuPCEmptyFolded(d3d_result, "d3dSetSamplerState");
}

/* Wraps SetSoftwareVertexProcessing. */
// FUNCTION: BIONICLE 0x581330
void d3dSetSoftwareVertexProcessing(BOOL software) {
    d3d_result = d3d_device->SetSoftwareVertexProcessing(software);
    // STRING: BIONICLE 0x5e3280
    NuPCEmptyFolded(d3d_result, "d3dSetSoftwareVertexProcessing");
}

/* Wraps SetStreamSource. */
// FUNCTION: BIONICLE 0x581370
void d3dSetStreamSource(UINT stream, void *vb, UINT offset, UINT stride) {
    d3d_result = d3d_device->SetStreamSource(stream, vb, offset, stride);
    // STRING: BIONICLE 0x5e32a0
    NuPCEmptyFolded(d3d_result, "d3dSetStreamSource");
}

/* Wraps SetTexture. */
// FUNCTION: BIONICLE 0x5813c0
void d3dSetTexture(DWORD stage, IDirect3DBaseTexture9 *tex) {
    d3d_result = d3d_device->SetTexture(stage, tex);
    // STRING: BIONICLE 0x5e32b4
    NuPCEmptyFolded(d3d_result, "d3dSetTexture");
}

/* Wraps SetTextureStageState. */
// FUNCTION: BIONICLE 0x581400
void d3dSetTextureStageState(DWORD stage, DWORD type, DWORD value) {
    d3d_result = d3d_device->SetTextureStageState(stage, type, value);
    // STRING: BIONICLE 0x5e32c4
    NuPCEmptyFolded(d3d_result, "d3dSetTextureStageState");
}

/* Wraps SetTransform. */
// FUNCTION: BIONICLE 0x581440
void d3dSetTransform(DWORD state, const D3DMATRIX *m) {
    d3d_result = d3d_device->SetTransform(state, m);
    // STRING: BIONICLE 0x5e32dc
    NuPCEmptyFolded(d3d_result, "d3dSetTransform");
}

/* Wraps SetVertexDeclaration. */
// FUNCTION: BIONICLE 0x581480
void d3dSetVertexDeclaration(void *decl) {
    d3d_result = d3d_device->SetVertexDeclaration(decl);
    // STRING: BIONICLE 0x5e32ec
    NuPCEmptyFolded(d3d_result, "d3dSetVertexDeclaration");
}

/* Wraps SetVertexShader. */
// FUNCTION: BIONICLE 0x5814c0
void d3dSetVertexShader(void *shader) {
    d3d_result = d3d_device->SetVertexShader(shader);
    // STRING: BIONICLE 0x5e3304
    NuPCEmptyFolded(d3d_result, "d3dSetVertexShader");
}

/* Wraps SetVertexShaderConstantF. */
// FUNCTION: BIONICLE 0x581500
void d3dSetVertexShaderConstantF(UINT reg, const float *data, UINT count) {
    d3d_result = d3d_device->SetVertexShaderConstantF(reg, data, count);
    // STRING: BIONICLE 0x5e3318
    NuPCEmptyFolded(d3d_result, "d3dSetVertexShaderConstantF");
}

/* Wraps SetViewport. */
// FUNCTION: BIONICLE 0x581540
void d3dSetViewport(const void *viewport) {
    d3d_result = d3d_device->SetViewport(viewport);
    // STRING: BIONICLE 0x5e3334
    NuPCEmptyFolded(d3d_result, "d3dSetViewport");
}

/* Wraps ShowCursor. */
// FUNCTION: BIONICLE 0x581580
int d3dShowCursor(BOOL show) {
    d3d_result = d3d_device->ShowCursor(show);
    // STRING: BIONICLE 0x5e3344
    NuPCEmptyFolded(d3d_result, "d3dShowCursor");
    return 0;
}

/* Wraps StretchRect. */
// FUNCTION: BIONICLE 0x5815c0
void d3dStretchRect(IDirect3DSurface9 *src, const RECT *src_rect, IDirect3DSurface9 *dest, const RECT *dest_rect, DWORD filter) {
    d3d_result = d3d_device->StretchRect(src, src_rect, dest, dest_rect, filter);
    // STRING: BIONICLE 0x5e3354
    NuPCEmptyFolded(d3d_result, "d3dStretchRect");
}

/* Wraps the call. */
// FUNCTION: BIONICLE 0x581610
int PCDeviceTestCooperativeLevel(void) {
    return d3d_device->TestCooperativeLevel();
}

// STRING: BIONICLE 0x5e3364
// __FILE__, passed to NuMemFree: ".\\d3dCalls.cpp"

/* Loads a file and creates a texture from it. */
// FUNCTION: BIONICLE 0x581630
void d3dCreateTextureFromFile(char *fname, void **tex) {
    int size;
    void *data;

    PCFrameLock();
    size = NuFileSize(fname);
    if (size > 0) {
        data = NuFileLoad(fname);
        if (data != NULL) {
            d3d_result = D3DXCreateTextureFromFileInMemory(d3d_device, data, size, tex);
            // STRING: BIONICLE 0x5e3374
            NuPCEmptyFolded(d3d_result, "d3dxCreateTextureFromFile");
            NuMemFreeAt(data, 1028);
        }
    }
    PCFrameUnlock();
}

/* Wraps D3DXCreateFontA. */
// FUNCTION: BIONICLE 0x5816c0
void d3dxCreateFont(int height, UINT width, UINT weight, UINT mip_levels, BOOL italic, DWORD charset, DWORD precision, DWORD quality, DWORD pitch_and_family, const char *face_name, void **font) {
    d3d_result = D3DXCreateFontA(d3d_device, height, width, weight, mip_levels, italic, charset, precision, quality, pitch_and_family, face_name, font);
    // STRING: BIONICLE 0x5e3390
    NuPCEmptyFolded(d3d_result, "d3dxCreateFont");
}

/* Wraps D3DXCreateTextureFromFileInMemory. */
// FUNCTION: BIONICLE 0x581720
void d3dCreateTextureFromMemory(const void *data, UINT size, void **tex) {
    d3d_result = D3DXCreateTextureFromFileInMemory(d3d_device, data, size, tex);
    // STRING: BIONICLE 0x5e33a0
    NuPCEmptyFolded(d3d_result, "d3dxCreateTextureFromFileInMemory");
}

/* Wraps D3DXCreateCubeTextureFromFileInMemory. */
// FUNCTION: BIONICLE 0x581760
void d3dCreateCubeTextureFromMemory(const void *data, UINT size, void **tex) {
    d3d_result = D3DXCreateCubeTextureFromFileInMemory(d3d_device, data, size, tex);
    // STRING: BIONICLE 0x5e33c4
    NuPCEmptyFolded(d3d_result, "d3dxCreateCubeTextureFromFileInMemory");
}

/* Loads a file and creates a cube texture from it. */
// FUNCTION: BIONICLE 0x5817a0
void d3dCreateCubeTextureFromFile(char *fname, void **tex) {
    int size;
    void *data;

    size = NuFileSize(fname);
    if (size > 0) {
        data = NuFileLoad(fname);
        if (data != NULL) {
            d3d_result = D3DXCreateCubeTextureFromFileInMemory(d3d_device, data, size, tex);
            // STRING: BIONICLE 0x5e33ec
            NuPCEmptyFolded(d3d_result, "d3dxCreateCubeTextureFromFile");
            NuMemFreeAt(data, 1092);
        }
    }
}

/* Wraps D3DXCreateEffect. */
// FUNCTION: BIONICLE 0x581820
void d3dxCreateEffect(const void *src_data, UINT src_data_len, const void *defines, void *include, DWORD flags, void *pool, void **effect, void **errors) {
    d3d_result = D3DXCreateEffect(d3d_device, src_data, src_data_len, defines, include, flags, pool, effect, errors);
    // STRING: BIONICLE 0x5e340c
    NuPCEmptyFolded(d3d_result, "d3dxCreateEffect");
}

/* Releases a COM object through a pointer to it and clears the pointer. */
// FUNCTION: BIONICLE 0x581870
void d3dRelease(IUnknown **obj) {
    if (*obj != NULL) {
        (*obj)->Release();
        *obj = NULL;
    }
}

/* Wraps Lock. */
// FUNCTION: BIONICLE 0x5818a0
void d3dVBLock(UINT offset, UINT size, void **data, DWORD flags, IDirect3DVertexBuffer9 *vb) {
    d3d_result = vb->Lock(offset, size, data, flags);
    // STRING: BIONICLE 0x5e3420
    NuPCEmptyFolded(d3d_result, "d3dVBLock");
}

/* Unlocks a vertex buffer (no error check). */
// FUNCTION: BIONICLE 0x5818e0
void d3dVBUnlock(IDirect3DVertexBuffer9 *vb) {
    vb->Unlock();
}
