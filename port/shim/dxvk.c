/* DXVK native's extra (docs/linux.md 1.27): the wait for its background shader compiles at the end of a level's
 * load. DXVK (3.2.1, with graphics pipeline libraries) compiles each shader's pipeline library on its own worker
 * threads when the game creates the shader. A level creates most of its shaders at the end of its load, and the
 * first frame of play then waits for the ones not yet built: seconds on lavapipe with a cold shader cache. The
 * port's DXVK patch (port/deps/dxvk-pipeline-wait.patch) exports DXVK_D3D9WaitForPipelineWorkers, which waits until
 * the workers have no job queued or running, with a time limit. LoadLevelFn (main.cpp) calls bh_dxvk_wait_compiles
 * last: on the loader thread, while the loading screen goes on (on the main thread without the loader thread, as
 * the replays run, with the loading screen's last frame shown). A DXVK without the export (not the port's patch):
 * no wait.
 *
 * BH_SHADER_WAIT_MS: the time limit in milliseconds (default 10000; 0: no wait). game.log gets "shader compiles:
 * waited MS ms at the end of the load" each time, and the jobs left when the limit ended the wait. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdlib.h>
#include <time.h>

#include "shim.h"
#include "../precomp/precomp.h"

extern struct IDirect3DDevice9 *d3d_device; /* d3dCalls.cpp */

typedef unsigned int (*bh_dxvk_wait_fn)(struct IDirect3DDevice9 *device, unsigned int timeout_ms);

void bh_dxvk_wait_compiles(void) {
    static int looked_up;
    static bh_dxvk_wait_fn wait;
    static unsigned int limit = 10000;
    struct timespec t0, t1;
    unsigned int left;
    long ms;

    if (!looked_up) {
        const char *v = getenv("BH_SHADER_WAIT_MS");

        looked_up = 1;
        if (v != NULL) {
            limit = (unsigned int)strtoul(v, NULL, 10);
        }
        wait = (bh_dxvk_wait_fn)dlsym(RTLD_DEFAULT, "DXVK_D3D9WaitForPipelineWorkers");
        if (wait == NULL) {
            bh_port_log("shader compiles: DXVK has no DXVK_D3D9WaitForPipelineWorkers (not the port's patch): "
                        "no wait at the end of a load");
        }
    }
    if (wait == NULL || d3d_device == NULL || limit == 0) {
        return;
    }
    clock_gettime(CLOCK_MONOTONIC, &t0);
    left = wait((struct IDirect3DDevice9 *)bh_precomp_real_device(d3d_device), limit); /* DXVK's, not the proxy */
    clock_gettime(CLOCK_MONOTONIC, &t1);
    ms = (long)(t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_nsec - t0.tv_nsec) / 1000000;
    if (left != 0) {
        bh_port_log("shader compiles: waited %ld ms at the end of the load, the limit (%u jobs left)", ms, left);
    } else {
        bh_port_log("shader compiles: waited %ld ms at the end of the load", ms);
    }
}
