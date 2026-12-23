/* bhdx9 (docs/linux.md 2.2), stage L1: the trivial parts of D3DX 9 the game needs to start.
 *
 * - D3DXCreateBuffer: a zero-filled heap blob (ID3DXBuffer), as d3dx9's.
 * - D3DXCreateFontA: a font object the game only releases (it draws its own text, NuQFnt).
 * - D3DXCreateEffectCompiler: a compiler that keeps the effect's text for CompileEffect
 *   (bhdx9_compile_effect, compile.c). Its only caller is ShaderGenCompile (shadergen.cpp, the
 *   faceon effect).
 * The effects, D3DXCompileShader and the constant tables are in wine/ and compile.c (L2).
 *
 * Objects are C structs whose first member points at the interface's functions in order (the
 * Itanium C++ layout of d3dx9_api.h's classes; `this` first, cdecl). A cdecl caller removes its own
 * arguments, so one failing function stands for every method the game never calls. */
#include <windows.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../shim/shim.h"

#define D3DERR_INVALIDCALL ((HRESULT)0x8876086cL)
#define E_NOTIMPL_ ((HRESULT)0x80004001L)
#define E_NOINTERFACE_ ((HRESULT)0x80004002L)
#define E_OUTOFMEMORY_ ((HRESULT)0x8007000eL)

typedef struct {
    const void *const *vtbl;
    LONG refs;
} bh_object;

static HRESULT obj_query_interface(bh_object *self, const void *iid, void **out) {
    *out = NULL;
    return E_NOINTERFACE_;
}

static ULONG obj_add_ref(bh_object *self) {
    return (ULONG)++self->refs;
}

static ULONG obj_release(bh_object *self) {
    LONG refs = --self->refs;

    if (refs == 0) {
        free(self);
    }
    return (ULONG)refs;
}

static HRESULT obj_not_implemented(bh_object *self) {
    return E_NOTIMPL_;
}

static void *new_object(size_t size, const void *const *vtbl) {
    bh_object *o = calloc(1, size);

    if (o != NULL) {
        o->vtbl = vtbl;
        o->refs = 1;
    }
    return o;
}

/* ID3DXBuffer */

typedef struct {
    bh_object o;
    DWORD size;
    unsigned char data[];
} bh_buffer;

static void *buffer_pointer(bh_buffer *self) {
    return self->data;
}

static DWORD buffer_size(bh_buffer *self) {
    return self->size;
}

static const void *const buffer_vtbl[] = {
    (void *)obj_query_interface, (void *)obj_add_ref, (void *)obj_release, (void *)buffer_pointer,
    (void *)buffer_size,
};

HRESULT WINAPI D3DXCreateBuffer(DWORD size, void **out) {
    bh_buffer *b = new_object(sizeof(bh_buffer) + size, buffer_vtbl);

    *out = b;
    if (b == NULL) {
        return E_OUTOFMEMORY_;
    }
    b->size = size;
    return S_OK;
}

/* A buffer holding text and its terminator (compiler messages). */
static void *text_buffer(const char *text) {
    void *b = NULL;
    DWORD n = (DWORD)strlen(text) + 1;

    if (D3DXCreateBuffer(n, &b) == S_OK) {
        memcpy(((bh_buffer *)b)->data, text, n);
    }
    return b;
}

/* ID3DXFont: 18 methods (IUnknown, GetDevice, GetDesc A/W, GetTextMetrics A/W, GetDC,
 * GetGlyphData, Preload Characters/Glyphs/Text A/W, DrawText A/W, OnLostDevice, OnResetDevice). */

static HRESULT font_ok(bh_object *self) {
    return S_OK;
}

static const void *const font_vtbl[18] = {
    (void *)obj_query_interface, (void *)obj_add_ref, (void *)obj_release, (void *)obj_not_implemented,
    (void *)obj_not_implemented, (void *)obj_not_implemented, (void *)obj_not_implemented, (void *)obj_not_implemented,
    (void *)obj_not_implemented, (void *)obj_not_implemented, (void *)font_ok, (void *)font_ok,
    (void *)font_ok, (void *)font_ok, (void *)font_ok, (void *)font_ok,
    (void *)font_ok, (void *)font_ok,
};

HRESULT WINAPI D3DXCreateFontA(void *device, int height, UINT width, UINT weight, UINT mip_levels, BOOL italic,
                               DWORD charset, DWORD output_precision, DWORD quality, DWORD pitch_and_family,
                               const char *face_name, void **font) {
    *font = new_object(sizeof(bh_object), font_vtbl);
    BH_STUB("(%p, %d, \"%s\") = S_OK, %p (never drawn with)", device, height, face_name != NULL ? face_name : "",
            *font);
    return *font != NULL ? S_OK : E_OUTOFMEMORY_;
}

/* ID3DXEffectCompiler: IUnknown, ID3DXBaseEffect's 54 methods, SetLiteral, GetLiteral,
 * CompileEffect (slot 59), CompileShader. The compiler keeps the source; compile.c compiles it. */

typedef struct {
    bh_object o;
    UINT size;
    char text[];
} bh_compiler;

HRESULT bhdx9_compile_effect(const char *src, UINT size, DWORD flags, void **effect, void **errors);

static HRESULT compiler_compile_effect(bh_compiler *self, DWORD flags, void **effect, void **errors) {
    HRESULT hr = bhdx9_compile_effect(self->text, self->size, flags, effect, errors);

    BH_STUB("(%#lx) = %#lx", flags, (unsigned long)hr);
    return hr;
}

static const void *compiler_vtbl[61];

HRESULT WINAPI D3DXCreateEffectCompiler(const char *src, UINT src_len, const void *defines, void *include, DWORD flags,
                                        void **compiler, void **errors) {
    int i;

    if (compiler_vtbl[0] == NULL) {
        for (i = 3; i < 61; i++) {
            compiler_vtbl[i] = (void *)obj_not_implemented;
        }
        compiler_vtbl[1] = (void *)obj_add_ref;
        compiler_vtbl[2] = (void *)obj_release;
        compiler_vtbl[59] = (void *)compiler_compile_effect;
        compiler_vtbl[0] = (void *)obj_query_interface;
    }
    bh_compiler *c = new_object(sizeof(bh_compiler) + src_len + 1, compiler_vtbl);

    *compiler = c;
    if (errors != NULL) {
        *errors = NULL;
    }
    BH_STUB("(%u bytes, %#lx) = S_OK, %p", src_len, flags, *compiler);
    if (c == NULL) {
        return E_OUTOFMEMORY_;
    }
    memcpy(c->text, src, src_len);
    c->size = src_len;
    return S_OK;
}
