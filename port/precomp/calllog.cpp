/* The D3D9 call log (calllog.h). Our own code. */
#include "calllog.h"

#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

namespace bhprecomp {
namespace calllog {

FILE *out;

namespace {

const char *g_dir;
unsigned int g_every = 100;
double g_from;
bool g_data;
unsigned int g_frame;
double g_t0;

double now_s() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

uint64_t fnv(const void *p, size_t n, uint64_t h = 0xcbf29ce484222325ull) {
    const unsigned char *b = (const unsigned char *)p;
    for (size_t i = 0; i < n; i++) {
        h = (h ^ b[i]) * 0x100000001b3ull;
    }
    return h;
}

void open_frame() {
    char path[1024];
    double t = now_s() - g_t0;
    out = nullptr;
    if (g_dir == nullptr || g_frame % g_every != 0 || t < g_from) {
        return;
    }
    snprintf(path, sizeof(path), "%s/frame-%06u.txt", g_dir, g_frame);
    out = fopen(path, "w");
    if (out != nullptr) {
        fprintf(out, "frame %u t=%.1f\n", g_frame, t);
    }
}

/* A vertex buffer's or index buffer's bytes from off, n of them, hashed (0 if it can't be read). */
template <typename Buffer> uint64_t buffer_hash(Buffer *b, UINT off, UINT n) {
    void *p = nullptr;
    uint64_t h = 0;
    if (b == nullptr || n == 0 || FAILED(b->Lock(off, n, &p, D3DLOCK_READONLY)) || p == nullptr) {
        return 0;
    }
    h = fnv(p, n);
    b->Unlock();
    return h;
}

} // namespace

void init() {
    const char *e;
    g_dir = getenv("BH_D3D_LOG");
    if (g_dir != nullptr && g_dir[0] == 0) {
        g_dir = nullptr;
    }
    if (g_dir == nullptr) {
        return;
    }
    mkdir(g_dir, 0777);
    if ((e = getenv("BH_D3D_LOG_EVERY")) != nullptr && atoi(e) > 0) {
        g_every = (unsigned int)atoi(e);
    }
    if ((e = getenv("BH_D3D_LOG_FROM")) != nullptr) {
        g_from = atof(e);
    }
    g_data = (e = getenv("BH_D3D_LOG_DATA")) != nullptr && strcmp(e, "0") != 0;
    g_t0 = now_s();
    g_frame = 0;
    open_frame();
}

void present() {
    if (g_dir == nullptr) {
        return;
    }
    if (out != nullptr) {
        fprintf(out, "Present\n");
        fclose(out);
        out = nullptr;
    }
    g_frame++;
    open_frame();
}

void line(const char *format, ...) {
    va_list ap;
    if (out == nullptr) {
        return;
    }
    va_start(ap, format);
    vfprintf(out, format, ap);
    va_end(ap);
    fputc('\n', out);
}

const char *tex(IDirect3DBaseTexture9 *t, char *buf, size_t size) {
    if (t == nullptr) {
        snprintf(buf, size, "null");
        return buf;
    }
    D3DRESOURCETYPE type = t->GetType();
    DWORD levels = t->GetLevelCount();
    if (type == D3DRTYPE_TEXTURE) {
        D3DSURFACE_DESC d;
        if (SUCCEEDED(static_cast<IDirect3DTexture9 *>(t)->GetLevelDesc(0, &d))) {
            snprintf(buf, size, "tex(fmt=%u %ux%u lv=%lu use=%lx pool=%u)", (unsigned)d.Format, d.Width, d.Height,
                     (unsigned long)levels, (unsigned long)d.Usage, (unsigned)d.Pool);
            return buf;
        }
    } else if (type == D3DRTYPE_CUBETEXTURE) {
        D3DSURFACE_DESC d;
        if (SUCCEEDED(static_cast<IDirect3DCubeTexture9 *>(t)->GetLevelDesc(0, &d))) {
            snprintf(buf, size, "cube(fmt=%u %u lv=%lu use=%lx)", (unsigned)d.Format, d.Width, (unsigned long)levels,
                     (unsigned long)d.Usage);
            return buf;
        }
    }
    snprintf(buf, size, "res(type=%u lv=%lu)", (unsigned)type, (unsigned long)levels);
    return buf;
}

const char *surf(IDirect3DSurface9 *s, char *buf, size_t size) {
    D3DSURFACE_DESC d;
    if (s == nullptr) {
        snprintf(buf, size, "null");
    } else if (SUCCEEDED(s->GetDesc(&d))) {
        snprintf(buf, size, "surf(fmt=%u %ux%u ms=%u use=%lx)", (unsigned)d.Format, d.Width, d.Height,
                 (unsigned)d.MultiSampleType, (unsigned long)d.Usage);
    } else {
        snprintf(buf, size, "surf(?)");
    }
    return buf;
}

void consts(const char *what, UINT reg, const float *data, UINT count) {
    if (out == nullptr) {
        return;
    }
    for (UINT i = 0; i < count; i++) {
        if (data == nullptr) {
            fprintf(out, "%s c%u null\n", what, reg + i);
            continue;
        }
        fprintf(out, "%s c%u %.5g %.5g %.5g %.5g\n", what, reg + i, data[i * 4], data[i * 4 + 1], data[i * 4 + 2],
                data[i * 4 + 3]);
    }
}

void iconsts(const char *what, UINT reg, const int *data, UINT count) {
    if (out == nullptr) {
        return;
    }
    for (UINT i = 0; i < count && data != nullptr; i++) {
        fprintf(out, "%s i%u %d %d %d %d\n", what, reg + i, data[i * 4], data[i * 4 + 1], data[i * 4 + 2],
                data[i * 4 + 3]);
    }
}

void matrix(const char *what, unsigned int which, const D3DMATRIX *m) {
    if (out == nullptr) {
        return;
    }
    if (m == nullptr) {
        fprintf(out, "%s %u null\n", what, which);
        return;
    }
    const float *f = &m->_11;
    fprintf(out, "%s %u", what, which);
    for (int i = 0; i < 16; i++) {
        fprintf(out, " %.5g", f[i]);
    }
    fputc('\n', out);
}

void decl(const D3DVERTEXELEMENT9 *e) {
    if (out == nullptr) {
        return;
    }
    fprintf(out, "SetVertexDeclaration");
    for (int i = 0; e != nullptr && i < 64 && e[i].Stream != 0xff; i++) {
        fprintf(out, " [s%u +%u t%u m%u u%u.%u]", e[i].Stream, e[i].Offset, e[i].Type, e[i].Method, e[i].Usage,
                e[i].UsageIndex);
    }
    fputc('\n', out);
}

void draw(IDirect3DDevice9 *real, const char *what, D3DPRIMITIVETYPE type, INT base, UINT min, UINT vertices,
          UINT start, UINT count) {
    if (out == nullptr) {
        return;
    }
    if (!g_data) {
        fprintf(out, "%s type=%u base=%d min=%u n=%u start=%u count=%u\n", what, (unsigned)type, base, min, vertices,
                start, count);
        return;
    }
    IDirect3DVertexBuffer9 *vb = nullptr;
    IDirect3DIndexBuffer9 *ib = nullptr;
    UINT off = 0, stride = 0;
    uint64_t vh = 0, ih = 0;
    real->GetStreamSource(0, &vb, &off, &stride);
    if (vb != nullptr) {
        vh = buffer_hash(vb, off + (UINT)(base + (INT)min) * stride, vertices * stride);
        vb->Release();
    }
    if (strcmp(what, "DrawIndexedPrimitive") == 0 && SUCCEEDED(real->GetIndices(&ib)) && ib != nullptr) {
        D3DINDEXBUFFER_DESC d;
        UINT isz = SUCCEEDED(ib->GetDesc(&d)) && d.Format == D3DFMT_INDEX32 ? 4 : 2;
        UINT n = type == D3DPT_TRIANGLELIST ? count * 3 : type == D3DPT_TRIANGLESTRIP ? count + 2 : count * 2;
        ih = buffer_hash(ib, start * isz, n * isz);
        ib->Release();
    }
    fprintf(out, "%s type=%u base=%d min=%u n=%u start=%u count=%u vh=%016llx ih=%016llx\n", what, (unsigned)type,
            base, min, vertices, start, count, (unsigned long long)vh, (unsigned long long)ih);
}

void draw_up(const char *what, D3DPRIMITIVETYPE type, UINT count, UINT vertices, const void *indices,
             D3DFORMAT format, const void *data, UINT stride) {
    if (out == nullptr) {
        return;
    }
    UINT n = type == D3DPT_TRIANGLELIST ? count * 3 : type == D3DPT_TRIANGLESTRIP || type == D3DPT_TRIANGLEFAN
                                                          ? count + 2 : count * 2;
    UINT nv = indices != nullptr ? vertices : n;
    uint64_t h = data != nullptr ? fnv(data, (size_t)nv * stride) : 0;
    fprintf(out, "%s type=%u count=%u stride=%u vh=%016llx", what, (unsigned)type, count, stride,
            (unsigned long long)h);
    if (indices != nullptr) {
        fprintf(out, " ih=%016llx", (unsigned long long)fnv(indices, (size_t)n * (format == D3DFMT_INDEX32 ? 4 : 2)));
    }
    if (data != nullptr) {
        const float *f = (const float *)data;
        fprintf(out, " v0=");
        for (UINT i = 0; i < stride / 4 && i < 8; i++) {
            fprintf(out, "%s%.5g", i ? "," : "", f[i]);
        }
    }
    fputc('\n', out);
}

} // namespace calllog
} // namespace bhprecomp
