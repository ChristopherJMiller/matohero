/* bhdx9 (docs/linux.md 2.2): force-included into the d3dx9 files ported from Wine (port/bhdx9/wine), which are
 * compiled against DXVK native's Windows and DirectX headers (build/deps/dxvk/include/dxvk: mingw-w64's d3d9 and
 * d3dx9 headers) instead of Wine's. What those files need from Wine's headers that DXVK's lack. Our own code. */
#ifndef BHDX9_WINE_H
#define BHDX9_WINE_H

#define BHDX9 1
/* The game's d3dx9_30.dll: Wine builds its d3dx9_30 from these files with this version. */
#define D3DX_SDK_VERSION 30
#define COBJMACROS
#define CONST_VTABLE

#include <ctype.h>
#include <limits.h>
#include <malloc.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include <windows_base.h>

/* DXVK's windows_base.h defines THIS_ and THIS empty, which only suits C++. In C a COM method takes the
 * interface pointer first (mingw-w64's and Wine's headers expect these definitions). */
#undef THIS_
#undef THIS
#define THIS_ INTERFACE *This,
#define THIS INTERFACE *This

typedef unsigned char BOOLEAN;
typedef uint64_t ULONG64;
typedef HANDLE HRSRC;
typedef double DOUBLE;
#define STDAPI HRESULT WINAPI

/* GDI and OLE types that d3dx9.h's font, mesh, animation and X file headers name; nothing here uses them. */
#define LF_FACESIZE 32
typedef struct IStream IStream;
typedef struct TEXTMETRICA { LONG tmHeight; } TEXTMETRICA;
typedef struct TEXTMETRICW { LONG tmHeight; } TEXTMETRICW;
typedef struct GLYPHMETRICSFLOAT { FLOAT gmfBlackBoxX; } GLYPHMETRICSFLOAT;

typedef GUID *LPGUID;

#define CONTAINING_RECORD(address, type, field) ((type *)((char *)(address) - offsetof(type, field)))
#define FIELD_OFFSET(type, field) offsetof(type, field)
#define stricmp strcasecmp

static inline int IsEqualGUID(const GUID *a, const GUID *b)
{
    return !memcmp(a, b, sizeof(*a));
}

/* The CRT's _recalloc: realloc, the new bytes zeroed. glibc's calloc clears a block's whole usable size, and so
 * does this past the old usable size, so everything past the requested size stays zero. */
static inline void *_recalloc(void *p, size_t count, size_t size)
{
    size_t old = p ? malloc_usable_size(p) : 0, now;

    if (size && count > SIZE_MAX / size)
        return NULL;
    if (!(p = realloc(p, count * size)))
        return NULL;
    now = malloc_usable_size(p);
    if (now > old)
        memset((char *)p + old, 0, now - old);
    return p;
}
#ifndef ARRAY_SIZE
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#endif
#ifndef min
#define min(a, b) (((a) < (b)) ? (a) : (b))
#endif
#ifndef max
#define max(a, b) (((a) > (b)) ? (a) : (b))
#endif

static inline LONG InterlockedIncrement(LONG volatile *x)
{
    return __atomic_add_fetch(x, 1, __ATOMIC_SEQ_CST);
}

static inline LONG InterlockedDecrement(LONG volatile *x)
{
    return __atomic_sub_fetch(x, 1, __ATOMIC_SEQ_CST);
}

static inline BOOLEAN BitScanReverse(DWORD *index, DWORD mask)
{
    if (!mask)
        return 0;
    *index = 31 - __builtin_clz(mask);
    return 1;
}

/* user32's rectangle helpers and Wine's debug strings for them. */
static inline BOOL SetRect(RECT *r, int left, int top, int right, int bottom)
{
    r->left = left;
    r->top = top;
    r->right = right;
    r->bottom = bottom;
    return TRUE;
}

static inline BOOL OffsetRect(RECT *r, int dx, int dy)
{
    r->left += dx;
    r->right += dx;
    r->top += dy;
    r->bottom += dy;
    return TRUE;
}

static inline BOOL EqualRect(const RECT *a, const RECT *b)
{
    return a->left == b->left && a->top == b->top && a->right == b->right && a->bottom == b->bottom;
}

static inline BOOL IntersectRect(RECT *out, const RECT *a, const RECT *b)
{
    out->left = max(a->left, b->left);
    out->top = max(a->top, b->top);
    out->right = min(a->right, b->right);
    out->bottom = min(a->bottom, b->bottom);
    if (out->left >= out->right || out->top >= out->bottom)
    {
        SetRect(out, 0, 0, 0, 0);
        return FALSE;
    }
    return TRUE;
}

const char *wine_dbg_sprintf(const char *format, ...);

static inline const char *wine_dbgstr_rect(const RECT *r)
{
    return r ? wine_dbg_sprintf("(%d,%d)-(%d,%d)", (int)r->left, (int)r->top, (int)r->right, (int)r->bottom) : "(null)";
}

static inline const char *debugstr_fourcc(uint32_t c)
{
    return wine_dbg_sprintf("%c%c%c%c", (char)c, (char)(c >> 8), (char)(c >> 16), (char)(c >> 24));
}

#endif
