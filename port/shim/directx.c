/* Direct3D 9, D3DX 9, DirectSound 8, DirectInput 8 and XInput for the Linux build, stage L0
 * (docs/linux.md 7): every entry point the game imports, logged, failing. Their declarations are
 * the game's own (d3d9_api.h, d3dx9_api.h, pcapi.cpp) and port/include/dsound.h; the interfaces
 * come later: DXVK native (L1), bhdx9 (L1, L2), the mixer (L3), SDL3 input (L2, L4). */
#include <windows.h>
#include <dsound.h>

#include <string.h>

#include "shim.h"

#define D3DERR_NOTAVAILABLE ((HRESULT)0x8876086aL)
#define ERROR_DEVICE_NOT_CONNECTED 1167L

/* d3d9 */

void *WINAPI Direct3DCreate9(UINT sdk_version) {
    BH_STUB("(%u) = NULL (L0: no Direct3D)", sdk_version);
    return NULL;
}

/* d3dx9_30: the matrices are D3DXMATRIX (16 floats). */

typedef struct {
    float m[16];
} bh_matrix;

static bh_matrix *identity(bh_matrix *out) {
    memset(out, 0, sizeof(*out));
    out->m[0] = out->m[5] = out->m[10] = out->m[15] = 1.0f;
    return out;
}

bh_matrix *WINAPI D3DXMatrixOrthoLH(bh_matrix *out, float w, float h, float zn, float zf) {
    BH_STUB("(%g, %g, %g, %g) = identity (L0)", w, h, zn, zf);
    return identity(out);
}

bh_matrix *WINAPI D3DXMatrixRotationX(bh_matrix *out, float angle) {
    BH_STUB("(%g) = identity (L0)", angle);
    return identity(out);
}

bh_matrix *WINAPI D3DXMatrixScaling(bh_matrix *out, float sx, float sy, float sz) {
    BH_STUB("(%g, %g, %g) = identity (L0)", sx, sy, sz);
    return identity(out);
}

HRESULT WINAPI D3DXCreateTextureFromFileInMemory(void *device, const void *data, UINT size, void **texture) {
    BH_STUB("(%p, %u bytes) = D3DERR_NOTAVAILABLE", device, size);
    *texture = NULL;
    return D3DERR_NOTAVAILABLE;
}

HRESULT WINAPI D3DXCreateCubeTextureFromFileInMemory(void *device, const void *data, UINT size, void **texture) {
    BH_STUB("(%p, %u bytes) = D3DERR_NOTAVAILABLE", device, size);
    *texture = NULL;
    return D3DERR_NOTAVAILABLE;
}

HRESULT WINAPI D3DXCreateFontA(void *device, int height, UINT width, UINT weight, UINT mip_levels, BOOL italic,
                               DWORD charset, DWORD output_precision, DWORD quality, DWORD pitch_and_family,
                               const char *face_name, void **font) {
    BH_STUB("(%p, %d, \"%s\") = D3DERR_NOTAVAILABLE", device, height, face_name != NULL ? face_name : "");
    *font = NULL;
    return D3DERR_NOTAVAILABLE;
}

HRESULT WINAPI D3DXCreateEffectPool(void **pool) {
    BH_STUB("() = D3DERR_NOTAVAILABLE");
    *pool = NULL;
    return D3DERR_NOTAVAILABLE;
}

HRESULT WINAPI D3DXCreateEffect(void *device, const void *src_data, UINT src_data_len, const void *defines,
                                void *include, DWORD flags, void *pool, void **effect, void **errors) {
    BH_STUB("(%p, %u bytes, %#lx) = D3DERR_NOTAVAILABLE", device, src_data_len, flags);
    *effect = NULL;
    if (errors != NULL) {
        *errors = NULL;
    }
    return D3DERR_NOTAVAILABLE;
}

HRESULT WINAPI D3DXCreateBuffer(DWORD num_bytes, void **buffer) {
    BH_STUB("(%lu) = D3DERR_NOTAVAILABLE", num_bytes);
    *buffer = NULL;
    return D3DERR_NOTAVAILABLE;
}

HRESULT WINAPI D3DXCreateEffectCompiler(const char *src, UINT src_len, const void *defines, void *include, DWORD flags,
                                        void **compiler, void **errors) {
    BH_STUB("(%u bytes, %#lx) = D3DERR_NOTAVAILABLE", src_len, flags);
    *compiler = NULL;
    if (errors != NULL) {
        *errors = NULL;
    }
    return D3DERR_NOTAVAILABLE;
}

HRESULT WINAPI D3DXCompileShader(const char *src, UINT src_len, const void *defines, void *include,
                                 const char *function, const char *profile, DWORD flags, void **shader, void **errors,
                                 void **constants) {
    BH_STUB("(%u bytes, \"%s\", \"%s\", %#lx) = D3DERR_NOTAVAILABLE", src_len, function, profile, flags);
    *shader = NULL;
    if (errors != NULL) {
        *errors = NULL;
    }
    if (constants != NULL) {
        *constants = NULL;
    }
    return D3DERR_NOTAVAILABLE;
}

/* dsound */

HRESULT WINAPI DirectSoundCreate8(LPCGUID device, IDirectSound8 **ds, LPUNKNOWN outer) {
    BH_STUB("() = DSERR_NODRIVER");
    *ds = NULL;
    return DSERR_NODRIVER;
}

/* dinput8 */

HRESULT WINAPI DirectInput8Create(HINSTANCE instance, DWORD version, const GUID *iid, void **out, void *outer) {
    BH_STUB("(%p, %#lx) = E_FAIL", (void *)instance, version);
    *out = NULL;
    return E_FAIL;
}

/* xinput1_1: no pads. */

DWORD WINAPI XInputGetState(DWORD user, void *state) {
    BH_STUB("(%lu) = ERROR_DEVICE_NOT_CONNECTED", user);
    return ERROR_DEVICE_NOT_CONNECTED;
}

DWORD WINAPI XInputGetCapabilities(DWORD user, DWORD flags, void *capabilities) {
    BH_STUB("(%lu, %#lx) = ERROR_DEVICE_NOT_CONNECTED", user, flags);
    return ERROR_DEVICE_NOT_CONNECTED;
}
