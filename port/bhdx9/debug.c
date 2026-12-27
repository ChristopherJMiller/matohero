/* bhdx9: the debug output of the d3dx9 files ported from Wine (port/bhdx9/include/wine/debug.h's functions). Our
 * own code. BHDX9_DEBUG sets the level: 0 (default) nothing, 1 ERR and FIXME, 2 and WARN, 3 and TRACE. */
#include <stdarg.h>
#include <stdio.h>

#include "wine/debug.h"

#include <d3dx9.h>

int bhdx9_debug_level(void)
{
    static int level = -1;
    const char *e;

    if (level < 0)
        level = (e = getenv("BHDX9_DEBUG")) ? atoi(e) : 0;
    return level;
}

/* Wine's formats are MSVC's: %I64x, %Iu (size_t). */
static void fix_format(char *out, size_t size, const char *in)
{
    size_t n = 0;

    while (*in && n + 4 < size)
    {
        if (in[0] == '%' && in[1] == 'I')
        {
            out[n++] = '%';
            if (in[2] == '6' && in[3] == '4')
            {
                out[n++] = 'l';
                out[n++] = 'l';
                in += 4;
            }
            else
            {
                out[n++] = 'z';
                in += 2;
            }
            continue;
        }
        out[n++] = *in++;
    }
    out[n] = 0;
}

void bhdx9_debug_printf(const char *cls, const char *func, const char *format, ...)
{
    char fixed[1024];
    va_list args;

    fix_format(fixed, sizeof(fixed), format);
    fprintf(stderr, "bhdx9:%s:%s ", cls, func);
    va_start(args, format);
    vfprintf(stderr, fixed, args);
    va_end(args);
}

/* Results live in a ring of buffers per thread, as Wine's do, long enough for a trace line. */
static char *next_buffer(void)
{
    static __thread char buffers[16][512];
    static __thread unsigned int next;

    return buffers[next++ % 16];
}

const char *wine_dbg_sprintf(const char *format, ...)
{
    char fixed[512], *b = next_buffer();
    va_list args;

    fix_format(fixed, sizeof(fixed), format);
    va_start(args, format);
    vsnprintf(b, 512, fixed, args);
    va_end(args);
    return b;
}

const char *debugstr_an(const char *s, int n)
{
    char *b;
    int i, o = 0;

    if (!s)
        return "(null)";
    b = next_buffer();
    b[o++] = '"';
    for (i = 0; (n < 0 ? s[i] != 0 : i < n) && o < 500; i++)
        b[o++] = (s[i] >= 0x20 && s[i] < 0x7f) ? s[i] : '?';
    b[o++] = '"';
    b[o] = 0;
    return b;
}

const char *debugstr_wn(const WCHAR *s, int n)
{
    char *b;
    int i, o = 0;

    if (!s)
        return "(null)";
    b = next_buffer();
    b[o++] = 'L';
    b[o++] = '"';
    for (i = 0; (n < 0 ? s[i] != 0 : i < n) && o < 500; i++)
        b[o++] = (s[i] >= 0x20 && s[i] < 0x7f) ? (char)s[i] : '?';
    b[o++] = '"';
    b[o] = 0;
    return b;
}

const char *debugstr_guid(const GUID *id)
{
    if (!id)
        return "(null)";
    return wine_dbg_sprintf("{%08x-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x}", (unsigned int)id->Data1, id->Data2,
                            id->Data3, id->Data4[0], id->Data4[1], id->Data4[2], id->Data4[3], id->Data4[4],
                            id->Data4[5], id->Data4[6], id->Data4[7]);
}

/* D3DX's documented transpose (the effect and constant table code call it). */
D3DXMATRIX *WINAPI D3DXMatrixTranspose(D3DXMATRIX *out, const D3DXMATRIX *m)
{
    D3DXMATRIX t;
    int i, j;

    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            t.m[i][j] = m->m[j][i];
    *out = t;
    return out;
}

/* The game calls ID3DXEffect and ID3DXConstantTable through its own declarations (d3dx9_api.h): the slots it
 * uses must be where mingw-w64's headers (and so Wine's vtables) put them. */
#define BHDX9_SLOT(iface, method, n) \
    _Static_assert(offsetof(iface##Vtbl, method) == (n) * sizeof(void *), #iface "::" #method " slot")
BHDX9_SLOT(ID3DXEffect, GetDesc, 3);
BHDX9_SLOT(ID3DXEffect, GetParameterBySemantic, 10);
BHDX9_SLOT(ID3DXEffect, GetTechniqueByName, 13);
BHDX9_SLOT(ID3DXEffect, SetFloatArray, 32);
BHDX9_SLOT(ID3DXEffect, SetVector, 34);
BHDX9_SLOT(ID3DXEffect, SetVectorArray, 36);
BHDX9_SLOT(ID3DXEffect, SetMatrix, 38);
BHDX9_SLOT(ID3DXEffect, SetMatrixArray, 40);
BHDX9_SLOT(ID3DXEffect, SetMatrixTranspose, 44);
BHDX9_SLOT(ID3DXEffect, SetTexture, 52);
BHDX9_SLOT(ID3DXEffect, SetTechnique, 58);
BHDX9_SLOT(ID3DXEffect, Begin, 63);
BHDX9_SLOT(ID3DXEffect, BeginPass, 64);
BHDX9_SLOT(ID3DXEffect, CommitChanges, 65);
BHDX9_SLOT(ID3DXEffect, EndPass, 66);
BHDX9_SLOT(ID3DXEffect, End, 67);
BHDX9_SLOT(ID3DXEffect, OnLostDevice, 69);
BHDX9_SLOT(ID3DXEffect, OnResetDevice, 70);
BHDX9_SLOT(ID3DXConstantTable, GetConstantDesc, 6);
BHDX9_SLOT(ID3DXConstantTable, GetConstantByName, 9);
BHDX9_SLOT(ID3DXEffectCompiler, CompileEffect, 59);
/* (two pointers in it: 48 bytes with 4-byte ones) */
_Static_assert(sizeof(void *) != 4 || sizeof(D3DXCONSTANT_DESC) == 48, "D3DXCONSTANT_DESC");
