/* bhdx9 (docs/linux.md 2.2): D3DXCompileShader on vkd3d-shader (libvkd3d-shader 2.1, LGPL-2.1+, built into
 * build/deps by port/deps/build.sh), HLSL to D3D9 bytecode, and its constant table read back from the bytecode's
 * CTAB comment by D3DXGetShaderConstantTable (port/bhdx9/wine/shader.c, Wine's).
 *
 * Our own code. The compile options are the ones Wine 11.0 uses for d3dx9_30 (dlls/d3dx9_36/shader.c calls
 * vkd3d-utils' D3DCompile2VKD3D with D3DCOMPILE_ENABLE_BACKWARDS_COMPATIBILITY and compiler version 30), so the
 * game's shaders compile here as they do under Wine, where the smoke references were made: semantic names
 * mapped and half globals allowed (backward compatibility), debug information stripped, no implicit
 * truncation warnings, the matrix packing only when the flags ask. */
#include <stdio.h>

#include <d3dx9.h>
#include <vkd3d_shader.h>

#include "wine/debug.h"

#define D3DXSHADER_DEBUG_ 0x1
#define D3DXSHADER_PACKMATRIX_ROWMAJOR_ 0x8
#define D3DXSHADER_PACKMATRIX_COLUMNMAJOR_ 0x10

HRESULT WINAPI D3DXCreateBuffer(DWORD size, ID3DXBuffer **buffer);

static ID3DXBuffer *make_buffer(const void *data, size_t size)
{
    ID3DXBuffer *b = NULL;

    if (FAILED(D3DXCreateBuffer((DWORD)size, &b)))
        return NULL;
    memcpy(ID3DXBuffer_GetBufferPointer(b), data, size);
    return b;
}

/* Every source the game compiles, and the result, to BHDX9_SHADER_LOG (a folder) when it is set: the material
 * shaders' oracle of docs/linux.md 5.4. */
static void log_source(const char *src, UINT len, const char *function, const char *profile, int ret,
                       const char *messages)
{
    static unsigned int count;
    const char *dir = getenv("BHDX9_SHADER_LOG");
    char name[512];
    FILE *f;

    if (!dir)
        return;
    snprintf(name, sizeof(name), "%s/%04u-%s-%s.hlsl", dir, count++, profile ? profile : "", function ? function : "");
    if (!(f = fopen(name, "w")))
        return;
    fwrite(src, 1, len, f);
    fprintf(f, "\n// vkd3d_shader_compile: %d\n", ret);
    if (messages)
        fprintf(f, "/*\n%s*/\n", messages);
    fclose(f);
}

HRESULT WINAPI D3DXCompileShader(const char *src, UINT src_len, const D3DXMACRO *defines, ID3DXInclude *include,
                                 const char *function, const char *profile, DWORD flags, ID3DXBuffer **shader,
                                 ID3DXBuffer **errors, ID3DXConstantTable **constants)
{
    struct vkd3d_shader_compile_option options[6];
    struct vkd3d_shader_preprocess_info preprocess_info = {0};
    struct vkd3d_shader_hlsl_source_info hlsl_info = {0};
    struct vkd3d_shader_compile_info info = {0};
    struct vkd3d_shader_macro *macros = NULL;
    struct vkd3d_shader_code code = {0};
    unsigned int n = 0, macro_count = 0;
    char *messages = NULL;
    HRESULT hr;
    int ret;

    TRACE("function %s, profile %s, flags %#x.\n", debugstr_a(function), debugstr_a(profile), (unsigned int)flags);
    if (shader)
        *shader = NULL;
    if (errors)
        *errors = NULL;
    if (constants)
        *constants = NULL;
    if (!src || !profile)
        return D3DERR_INVALIDCALL;
    if (include)
        FIXME("Includes are not supported.\n");

    if (defines)
    {
        while (defines[macro_count].Name)
            macro_count++;
        if (!(macros = calloc(macro_count + 1, sizeof(*macros))))
            return E_OUTOFMEMORY;
        for (n = 0; n < macro_count; n++)
        {
            macros[n].name = defines[n].Name;
            macros[n].value = defines[n].Definition ? defines[n].Definition : "";
        }
        n = 0;
    }

    options[n].name = VKD3D_SHADER_COMPILE_OPTION_API_VERSION;
    options[n++].value = VKD3D_SHADER_API_VERSION_2_1;
    if (!(flags & D3DXSHADER_DEBUG_))
    {
        options[n].name = VKD3D_SHADER_COMPILE_OPTION_STRIP_DEBUG;
        options[n++].value = true;
    }
    if (flags & (D3DXSHADER_PACKMATRIX_ROWMAJOR_ | D3DXSHADER_PACKMATRIX_COLUMNMAJOR_))
    {
        options[n].name = VKD3D_SHADER_COMPILE_OPTION_PACK_MATRIX_ORDER;
        options[n++].value = (flags & D3DXSHADER_PACKMATRIX_ROWMAJOR_) ? VKD3D_SHADER_COMPILE_OPTION_PACK_MATRIX_ROW_MAJOR
                                                                       : VKD3D_SHADER_COMPILE_OPTION_PACK_MATRIX_COLUMN_MAJOR;
    }
    options[n].name = VKD3D_SHADER_COMPILE_OPTION_BACKWARD_COMPATIBILITY;
    options[n++].value = VKD3D_SHADER_COMPILE_OPTION_BACKCOMPAT_MAP_SEMANTIC_NAMES
                       | VKD3D_SHADER_COMPILE_OPTION_BACKCOMPAT_ALLOW_HALF_GLOBALS;
    options[n].name = VKD3D_SHADER_COMPILE_OPTION_INCLUDE_EMPTY_BUFFERS_IN_EFFECTS;
    options[n++].value = true;
    options[n].name = VKD3D_SHADER_COMPILE_OPTION_WARN_IMPLICIT_TRUNCATION;
    options[n++].value = false;

    info.type = VKD3D_SHADER_STRUCTURE_TYPE_COMPILE_INFO;
    info.next = &preprocess_info;
    info.source.code = src;
    info.source.size = src_len;
    info.source_type = VKD3D_SHADER_SOURCE_HLSL;
    info.target_type = VKD3D_SHADER_TARGET_D3D_BYTECODE;
    info.options = options;
    info.option_count = n;
    info.log_level = VKD3D_SHADER_LOG_INFO;
    info.source_name = "<bhdx9>";

    preprocess_info.type = VKD3D_SHADER_STRUCTURE_TYPE_PREPROCESS_INFO;
    preprocess_info.next = &hlsl_info;
    preprocess_info.macros = macros;
    preprocess_info.macro_count = macro_count;

    hlsl_info.type = VKD3D_SHADER_STRUCTURE_TYPE_HLSL_SOURCE_INFO;
    hlsl_info.profile = profile;
    hlsl_info.entry_point = function;

    ret = vkd3d_shader_compile(&info, &code, &messages);
    log_source(src, src_len, function, profile, ret, messages);
    free(macros);
    if (ret < 0)
        WARN("%s %s: vkd3d_shader_compile %d:\n%s", debugstr_a(profile), debugstr_a(function), ret,
             messages ? messages : "");
    if (errors && messages && *messages)
        *errors = make_buffer(messages, strlen(messages) + 1);
    vkd3d_shader_free_messages(messages);
    if (ret < 0)
        return ret == VKD3D_ERROR_OUT_OF_MEMORY ? E_OUTOFMEMORY : E_FAIL;

    hr = D3D_OK;
    if (shader && !(*shader = make_buffer(code.code, code.size)))
        hr = E_OUTOFMEMORY;
    if (SUCCEEDED(hr) && constants)
    {
        hr = D3DXGetShaderConstantTable(code.code, constants);
        if (FAILED(hr) && shader)
        {
            ID3DXBuffer_Release(*shader);
            *shader = NULL;
        }
    }
    vkd3d_shader_free_shader_code(&code);
    return hr;
}

/* HLSL to fx_2_0 through vkd3d-shader, logged as the shaders are (fx2.c uses it too). */
int bhdx9_vkd3d_fx(const char *src, size_t size, struct vkd3d_shader_code *code, char **messages)
{
    struct vkd3d_shader_compile_option options[3];
    struct vkd3d_shader_hlsl_source_info hlsl_info = {0};
    struct vkd3d_shader_compile_info info = {0};
    int ret;

    options[0].name = VKD3D_SHADER_COMPILE_OPTION_API_VERSION;
    options[0].value = VKD3D_SHADER_API_VERSION_2_1;
    options[1].name = VKD3D_SHADER_COMPILE_OPTION_BACKWARD_COMPATIBILITY;
    options[1].value = VKD3D_SHADER_COMPILE_OPTION_BACKCOMPAT_MAP_SEMANTIC_NAMES
                     | VKD3D_SHADER_COMPILE_OPTION_BACKCOMPAT_ALLOW_HALF_GLOBALS;
    options[2].name = VKD3D_SHADER_COMPILE_OPTION_INCLUDE_EMPTY_BUFFERS_IN_EFFECTS;
    options[2].value = true;
    info.type = VKD3D_SHADER_STRUCTURE_TYPE_COMPILE_INFO;
    info.next = &hlsl_info;
    info.source.code = src;
    info.source.size = size;
    info.source_type = VKD3D_SHADER_SOURCE_HLSL;
    info.target_type = VKD3D_SHADER_TARGET_FX;
    info.options = options;
    info.option_count = 3;
    info.log_level = VKD3D_SHADER_LOG_INFO;
    info.source_name = "<bhdx9 effect>";
    hlsl_info.type = VKD3D_SHADER_STRUCTURE_TYPE_HLSL_SOURCE_INFO;
    hlsl_info.profile = "fx_2_0";

    ret = vkd3d_shader_compile(&info, code, messages);
    log_source(src, size, "effect", "fx_2_0", ret, *messages);
    return ret;
}

HRESULT bhdx9_fx2_build(const char *src, UINT size, DWORD flags, ID3DXBuffer **effect, ID3DXBuffer **errors);

/* ID3DXEffectCompiler::CompileEffect (port/bhdx9/core.c's compiler object): the effect's text to an fx_2_0
 * binary through vkd3d-shader, or when it refuses the text (vkd3d-shader 2.1 can't write sampler_state
 * initialisers or compile assignments, which the game's faceon effect has), through fx2.c. */
HRESULT bhdx9_compile_effect(const char *src, UINT size, DWORD flags, ID3DXBuffer **effect, ID3DXBuffer **errors)
{
    struct vkd3d_shader_code code = {0};
    ID3DXBuffer *buffer;
    char *messages = NULL;
    HRESULT hr;
    int ret;

    /* *effect is left alone on failure: ShaderGenCompile hands in a buffer of its own and reads it whatever the
     * result (under Wine, whose CompileEffect is a stub, it copies that buffer's 0x80 bytes). */
    if (errors)
        *errors = NULL;
    ret = bhdx9_vkd3d_fx(src, size, &code, &messages);
    if (ret < 0)
    {
        TRACE("fx_2_0: vkd3d_shader_compile %d:\n%s", ret, messages ? messages : "");
        if (SUCCEEDED(hr = bhdx9_fx2_build(src, size, flags, effect, errors)))
        {
            WARN("fx_2_0: built by fx2.c around vkd3d-shader, which said:\n%s", messages ? messages : "\n");
            vkd3d_shader_free_messages(messages);
            return hr;
        }
        WARN("fx_2_0: vkd3d_shader_compile %d:\n%s", ret, messages ? messages : "");
    }
    if (errors && !*errors)
        *errors = messages && *messages ? make_buffer(messages, strlen(messages) + 1) : NULL;
    vkd3d_shader_free_messages(messages);
    if (ret < 0)
        return E_FAIL;
    if (!(buffer = make_buffer(code.code, code.size)))
        hr = E_OUTOFMEMORY;
    else
    {
        *effect = buffer;
        hr = D3D_OK;
    }
    vkd3d_shader_free_shader_code(&code);
    return hr;
}
