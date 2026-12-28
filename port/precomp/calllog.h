/* The D3D9 call log (docs/64bit.md step 10): a debug switch of the proxy device (device.h) that writes the calls the
 * game makes, one frame to a file, with no pointers in them (a resource is written as its description, a shader as
 * its bytecode's hash), so that two builds' logs of the same scene can be diffed: BH_D3D_LOG=DIR writes
 * DIR/frame-NNNNNN.txt for every BH_D3D_LOG_EVERY-th frame (default 100) from BH_D3D_LOG_FROM seconds on (default
 * 0); BH_D3D_LOG_DATA=1 adds a hash of the vertices and indices each draw reads. Off (one branch a call) unless
 * BH_D3D_LOG is set. Our own code. */
#ifndef BH_PRECOMP_CALLLOG_H
#define BH_PRECOMP_CALLLOG_H

#include <d3d9.h>
#include <stdio.h>

namespace bhprecomp {
namespace calllog {

extern FILE *out; /* non-null while the current frame is logged */

void init(void);    /* at the device's creation: reads the switches */
void present(void); /* the frame's end */
void line(const char *format, ...) __attribute__((format(printf, 1, 2)));
const char *tex(IDirect3DBaseTexture9 *texture, char *buf, size_t size);
const char *surf(IDirect3DSurface9 *surface, char *buf, size_t size);
void consts(const char *what, UINT reg, const float *data, UINT count);
void iconsts(const char *what, UINT reg, const int *data, UINT count);
void matrix(const char *what, unsigned int which, const D3DMATRIX *m);
void decl(const D3DVERTEXELEMENT9 *e);
void draw(IDirect3DDevice9 *real, const char *what, D3DPRIMITIVETYPE type, INT base, UINT min, UINT vertices,
          UINT start, UINT count);
void draw_up(const char *what, D3DPRIMITIVETYPE type, UINT count, UINT vertices, const void *indices,
             D3DFORMAT format, const void *data, UINT stride);

} // namespace calllog
} // namespace bhprecomp

#define BH_CL(...)                                    \
    do {                                              \
        if (bhprecomp::calllog::out != nullptr) {     \
            bhprecomp::calllog::line(__VA_ARGS__);    \
        }                                             \
    } while (0)

#endif
