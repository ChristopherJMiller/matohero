/* Direct3D 9, D3DX 9, DirectSound 8, DirectInput 8 and XInput for the Linux build, stage L0
 * (docs/linux.md 7): every entry point the game imports, logged, failing. Their declarations are
 * the game's own (d3d9_api.h, d3dx9_api.h, pcapi.cpp) and port/include/dsound.h; the interfaces
 * come later: bhdx9 (L1, L2), the mixer (L3), SDL3 input (L2, L4). Direct3DCreate9 is DXVK
 * native's (libdxvk_d3d9.so), DirectInput8Create dinput.c's, DirectSoundCreate8 dsound.c's. */
#include <windows.h>
#include <dsound.h>

#include <string.h>

#include "shim.h"

#define D3DERR_NOTAVAILABLE ((HRESULT)0x8876086aL)
#define ERROR_DEVICE_NOT_CONNECTED 1167L

/* d3dx9_30: bhdx9 (port/bhdx9) has the matrices, the buffer, the font and the compilers; the
 * textures and effects fail until L2. */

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

/* xinput1_1: no pads. */

DWORD WINAPI XInputGetState(DWORD user, void *state) {
    BH_STUB("(%lu) = ERROR_DEVICE_NOT_CONNECTED", user);
    return ERROR_DEVICE_NOT_CONNECTED;
}

DWORD WINAPI XInputGetCapabilities(DWORD user, DWORD flags, void *capabilities) {
    BH_STUB("(%lu, %#lx) = ERROR_DEVICE_NOT_CONNECTED", user, flags);
    return ERROR_DEVICE_NOT_CONNECTED;
}
