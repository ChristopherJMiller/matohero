/* The shader precompile (docs/linux.md 1.28; port/precomp/precomp.cpp): what the decompiled source's seams call in
 * the Linux builds (d3dCalls.cpp's d3dCreateDevice, main.cpp's LoadLevelFn) and port/shim/dxvk.c. C linkage; the
 * device is DXVK's IDirect3DDevice9 (the game's d3d9_api.h declares it its own way, so `void *` here). */
#ifndef BH_PRECOMP_H
#define BH_PRECOMP_H

#ifdef __cplusplus
extern "C" {
#endif

/* The device d3dCreateDevice got from DXVK: the proxy that records the draws' states, which the game uses from
 * then on; the device itself with BH_SHADER_PRECOMPILE=0 (or NULL). */
void *bh_precomp_wrap_device(void *device);
/* DXVK's own device behind the proxy (for DXVK's exports, which take it); the device itself if not ours. */
void *bh_precomp_real_device(void *device);
/* The end of a level's load (LoadLevelFn, on the loader thread or, without it, the main thread): draws the level's
 * recorded states once off-screen on the main thread, then records the level's draws from here on. */
void bh_precomp_level_loaded(const char *level);

#ifdef __cplusplus
}
#endif

#endif
