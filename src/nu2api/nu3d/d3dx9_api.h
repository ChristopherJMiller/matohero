#ifndef D3DX9_API_H
#define D3DX9_API_H

/* The D3DX 9 math the PC code calls (d3dx9_30.dll, imported through tools/lib/d3dx9_30.def).
 * Our own declarations of the public API. C++ only. */

#include "d3d9_api.h"

typedef D3DMATRIX D3DXMATRIX;

extern "C" {
D3DXMATRIX *__stdcall D3DXMatrixOrthoLH(D3DXMATRIX *out, float w, float h, float zn, float zf);
HRESULT __stdcall D3DXCreateTextureFromFileInMemory(IDirect3DDevice9 *device, const void *data, UINT size, void **tex);
HRESULT __stdcall D3DXCreateFontA(IDirect3DDevice9 *device, int height, UINT width, UINT weight, UINT mip_levels, BOOL italic,
                                  DWORD charset, DWORD output_precision, DWORD quality, DWORD pitch_and_family,
                                  const char *face_name, void **font);
HRESULT __stdcall D3DXCreateCubeTextureFromFileInMemory(IDirect3DDevice9 *device, const void *data, UINT size, void **tex);
HRESULT __stdcall D3DXCreateEffect(IDirect3DDevice9 *device, const void *src_data, UINT src_data_len, const void *defines,
                                   void *include, DWORD flags, void *pool, void **effect, void **errors);
}

/* Inline in the SDK: the zeros are stored last to first, then the diagonal's ones. */
inline D3DXMATRIX *D3DXMatrixIdentity(D3DXMATRIX *out) {
    out->m[0][1] = out->m[0][2] = out->m[0][3] =
    out->m[1][0] = out->m[1][2] = out->m[1][3] =
    out->m[2][0] = out->m[2][1] = out->m[2][3] =
    out->m[3][0] = out->m[3][1] = out->m[3][2] = 0.0f;
    out->m[0][0] = out->m[1][1] = out->m[2][2] = out->m[3][3] = 1.0f;
    return out;
}

#endif
