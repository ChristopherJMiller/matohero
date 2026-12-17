#ifndef D3DX9_API_H
#define D3DX9_API_H

/* The D3DX 9 math the PC code calls (d3dx9_30.dll, imported through tools/lib/d3dx9_30.def).
 * Our own declarations of the public API. C++ only. */

#include "d3d9_api.h"

typedef D3DMATRIX D3DXMATRIX;

/* d3dx9math.h's 4D vector. Its constructors are inline (d3dx9math.inl), so each object that
 * uses one compiles a copy and the linker keeps the first: the exe's 4-float one is from an
 * optimized file.
 * The constructors are SDK header code, so they are library entries, left out of the count, named
 * here by symbol (a library marker takes a name, not a body). */

// LIBRARY: BIONICLE 0x585960 SYMBOL
// ??0D3DXVECTOR4@@QAE@XZ

// LIBRARY: BIONICLE 0x558e40 SYMBOL
// ??0D3DXVECTOR4@@QAE@MMMM@Z

struct D3DXVECTOR4 {
    D3DXVECTOR4() {
    }
    D3DXVECTOR4(float fx, float fy, float fz, float fw);

    float x, y, z, w;
};

inline D3DXVECTOR4::D3DXVECTOR4(float fx, float fy, float fz, float fw) {
    x = fx;
    y = fy;
    z = fz;
    w = fw;
}

extern "C" {
D3DXMATRIX *__stdcall D3DXMatrixOrthoLH(D3DXMATRIX *out, float w, float h, float zn, float zf);
HRESULT __stdcall D3DXCreateTextureFromFileInMemory(IDirect3DDevice9 *device, const void *data, UINT size, void **tex);
HRESULT __stdcall D3DXCreateFontA(IDirect3DDevice9 *device, int height, UINT width, UINT weight, UINT mip_levels, BOOL italic,
                                  DWORD charset, DWORD output_precision, DWORD quality, DWORD pitch_and_family,
                                  const char *face_name, void **font);
HRESULT __stdcall D3DXCreateCubeTextureFromFileInMemory(IDirect3DDevice9 *device, const void *data, UINT size, void **tex);
HRESULT __stdcall D3DXCreateEffectPool(void **ppPool);
HRESULT __stdcall D3DXCreateEffect(IDirect3DDevice9 *device, const void *src_data, UINT src_data_len, const void *defines,
                                   void *include, DWORD flags, void *pool, void **effect, void **errors);
}


/* d3dx9core.h's ID3DXBuffer: a blob (compiled code or error text). */
struct ID3DXBuffer {
    virtual HRESULT __stdcall QueryInterface(const void *riid, void **ppvObj) = 0;
    virtual ULONG __stdcall AddRef(void) = 0;
    virtual ULONG __stdcall Release(void) = 0;
    virtual void *__stdcall GetBufferPointer(void) = 0;
    virtual DWORD __stdcall GetBufferSize(void) = 0;
};

/* ID3DXEffectCompiler (d3dx9effect.h): ID3DXBaseEffect's methods (slots 3 to 56), SetLiteral,
 * GetLiteral, then CompileEffect. Only the one the PC code calls is declared. */
struct ID3DXEffectCompiler {
    virtual HRESULT __stdcall QueryInterface(const void *riid, void **ppvObj) = 0;
    virtual ULONG __stdcall AddRef(void) = 0;
    virtual ULONG __stdcall Release(void) = 0;
    virtual void __stdcall Slot3(void) = 0;
    virtual void __stdcall Slot4(void) = 0;
    virtual void __stdcall Slot5(void) = 0;
    virtual void __stdcall Slot6(void) = 0;
    virtual void __stdcall Slot7(void) = 0;
    virtual void __stdcall Slot8(void) = 0;
    virtual void __stdcall Slot9(void) = 0;
    virtual void __stdcall Slot10(void) = 0;
    virtual void __stdcall Slot11(void) = 0;
    virtual void __stdcall Slot12(void) = 0;
    virtual void __stdcall Slot13(void) = 0;
    virtual void __stdcall Slot14(void) = 0;
    virtual void __stdcall Slot15(void) = 0;
    virtual void __stdcall Slot16(void) = 0;
    virtual void __stdcall Slot17(void) = 0;
    virtual void __stdcall Slot18(void) = 0;
    virtual void __stdcall Slot19(void) = 0;
    virtual void __stdcall Slot20(void) = 0;
    virtual void __stdcall Slot21(void) = 0;
    virtual void __stdcall Slot22(void) = 0;
    virtual void __stdcall Slot23(void) = 0;
    virtual void __stdcall Slot24(void) = 0;
    virtual void __stdcall Slot25(void) = 0;
    virtual void __stdcall Slot26(void) = 0;
    virtual void __stdcall Slot27(void) = 0;
    virtual void __stdcall Slot28(void) = 0;
    virtual void __stdcall Slot29(void) = 0;
    virtual void __stdcall Slot30(void) = 0;
    virtual void __stdcall Slot31(void) = 0;
    virtual void __stdcall Slot32(void) = 0;
    virtual void __stdcall Slot33(void) = 0;
    virtual void __stdcall Slot34(void) = 0;
    virtual void __stdcall Slot35(void) = 0;
    virtual void __stdcall Slot36(void) = 0;
    virtual void __stdcall Slot37(void) = 0;
    virtual void __stdcall Slot38(void) = 0;
    virtual void __stdcall Slot39(void) = 0;
    virtual void __stdcall Slot40(void) = 0;
    virtual void __stdcall Slot41(void) = 0;
    virtual void __stdcall Slot42(void) = 0;
    virtual void __stdcall Slot43(void) = 0;
    virtual void __stdcall Slot44(void) = 0;
    virtual void __stdcall Slot45(void) = 0;
    virtual void __stdcall Slot46(void) = 0;
    virtual void __stdcall Slot47(void) = 0;
    virtual void __stdcall Slot48(void) = 0;
    virtual void __stdcall Slot49(void) = 0;
    virtual void __stdcall Slot50(void) = 0;
    virtual void __stdcall Slot51(void) = 0;
    virtual void __stdcall Slot52(void) = 0;
    virtual void __stdcall Slot53(void) = 0;
    virtual void __stdcall Slot54(void) = 0;
    virtual void __stdcall Slot55(void) = 0;
    virtual void __stdcall Slot56(void) = 0;
    virtual void __stdcall Slot57(void) = 0;
    virtual void __stdcall Slot58(void) = 0;
    virtual HRESULT __stdcall CompileEffect(DWORD flags, ID3DXBuffer **ppEffect, ID3DXBuffer **ppErrorMsgs) = 0;
};

extern "C" {
HRESULT __stdcall D3DXCreateBuffer(DWORD num_bytes, ID3DXBuffer **ppBuffer);
HRESULT __stdcall D3DXCreateEffectCompiler(const char *pSrcData, UINT SrcDataLen, const void *pDefines, void *pInclude,
                                           DWORD Flags, ID3DXEffectCompiler **ppCompiler, ID3DXBuffer **ppParseErrors);
}

/* d3dx9shader.h's D3DXCONSTANT_DESC: where a shader constant lives. */
struct D3DXCONSTANT_DESC {
    const char *Name;
    int RegisterSet;
    UINT RegisterIndex;
    UINT RegisterCount;
    int Class; /* D3DXPC_SCALAR 0, VECTOR 1, MATRIX_ROWS 2, MATRIX_COLUMNS 3 */
    int Type;  /* D3DXPT_FLOAT 3, SAMPLER 10 to SAMPLERCUBE 14 */
    UINT Rows;
    UINT Columns;
    UINT Elements;
    UINT StructMembers;
    UINT Bytes;
    const void *DefaultValue;
};

/* ID3DXConstantTable (the compiled shader's constants). Only what the PC code calls. */
struct ID3DXConstantTable {
    virtual HRESULT __stdcall QueryInterface(const void *riid, void **ppvObj) = 0;
    virtual ULONG __stdcall AddRef(void) = 0;
    virtual ULONG __stdcall Release(void) = 0;
    virtual void *__stdcall GetBufferPointer(void) = 0;
    virtual DWORD __stdcall GetBufferSize(void) = 0;
    virtual HRESULT __stdcall GetDesc(void *pDesc) = 0;
    virtual HRESULT __stdcall GetConstantDesc(const char *hConstant, D3DXCONSTANT_DESC *pDesc, UINT *pCount) = 0;
    virtual UINT __stdcall GetSamplerIndex(const char *hConstant) = 0;
    virtual const char *__stdcall GetConstant(const char *hConstant, UINT index) = 0;
    virtual const char *__stdcall GetConstantByName(const char *hConstant, const char *name) = 0;
};

extern "C" HRESULT __stdcall D3DXCompileShader(const char *pSrcData, UINT SrcDataLen, const void *pDefines, void *pInclude,
                                               const char *pFunctionName, const char *pProfile, DWORD Flags,
                                               ID3DXBuffer **ppShader, ID3DXBuffer **ppErrorMsgs,
                                               ID3DXConstantTable **ppConstantTable);

/* ID3DXEffect (d3dx9effect.h: ID3DXBaseEffect's methods, then ID3DXEffect's). Only the
 * methods the PC code calls are declared; the others are placeholders to keep the vtable. */
struct ID3DXEffect {
    virtual HRESULT __stdcall QueryInterface(const void *riid, void **ppvObj) = 0;
    virtual ULONG __stdcall AddRef(void) = 0;
    virtual ULONG __stdcall Release(void) = 0;
    virtual HRESULT __stdcall GetDesc(void *pDesc) = 0;
    virtual void __stdcall Slot4(void) = 0;
    virtual void __stdcall Slot5(void) = 0;
    virtual void __stdcall Slot6(void) = 0;
    virtual void __stdcall Slot7(void) = 0;
    virtual void __stdcall Slot8(void) = 0;
    virtual void __stdcall Slot9(void) = 0;
    virtual const char *__stdcall GetParameterBySemantic(const char *hParent, const char *semantic) = 0;
    virtual void __stdcall Slot11(void) = 0;
    virtual void __stdcall Slot12(void) = 0;
    virtual const char *__stdcall GetTechniqueByName(const char *name) = 0;
    virtual void __stdcall Slot14(void) = 0;
    virtual void __stdcall Slot15(void) = 0;
    virtual void __stdcall Slot16(void) = 0;
    virtual void __stdcall Slot17(void) = 0;
    virtual void __stdcall Slot18(void) = 0;
    virtual void __stdcall Slot19(void) = 0;
    virtual void __stdcall Slot20(void) = 0;
    virtual void __stdcall Slot21(void) = 0;
    virtual void __stdcall Slot22(void) = 0;
    virtual void __stdcall Slot23(void) = 0;
    virtual void __stdcall Slot24(void) = 0;
    virtual void __stdcall Slot25(void) = 0;
    virtual void __stdcall Slot26(void) = 0;
    virtual void __stdcall Slot27(void) = 0;
    virtual void __stdcall Slot28(void) = 0;
    virtual void __stdcall Slot29(void) = 0;
    virtual void __stdcall Slot30(void) = 0;
    virtual void __stdcall Slot31(void) = 0;
    virtual HRESULT __stdcall SetFloatArray(const char *hParameter, const float *pf, UINT count) = 0;
    virtual void __stdcall Slot33(void) = 0;
    virtual HRESULT __stdcall SetVector(const char *hParameter, const void *pVector) = 0;
    virtual void __stdcall Slot35(void) = 0;
    virtual HRESULT __stdcall SetVectorArray(const char *hParameter, const void *pVector, UINT count) = 0;
    virtual void __stdcall Slot37(void) = 0;
    virtual HRESULT __stdcall SetMatrix(const char *hParameter, const D3DMATRIX *pMatrix) = 0;
    virtual void __stdcall Slot39(void) = 0;
    virtual HRESULT __stdcall SetMatrixArray(const char *hParameter, const D3DMATRIX *pMatrix, UINT count) = 0;
    virtual void __stdcall Slot41(void) = 0;
    virtual void __stdcall Slot42(void) = 0;
    virtual void __stdcall Slot43(void) = 0;
    virtual HRESULT __stdcall SetMatrixTranspose(const char *hParameter, const D3DMATRIX *pMatrix) = 0;
    virtual void __stdcall Slot45(void) = 0;
    virtual void __stdcall Slot46(void) = 0;
    virtual void __stdcall Slot47(void) = 0;
    virtual void __stdcall Slot48(void) = 0;
    virtual void __stdcall Slot49(void) = 0;
    virtual void __stdcall Slot50(void) = 0;
    virtual void __stdcall Slot51(void) = 0;
    virtual HRESULT __stdcall SetTexture(const char *hParameter, void *pTexture) = 0;
    virtual void __stdcall Slot53(void) = 0;
    virtual void __stdcall Slot54(void) = 0;
    virtual void __stdcall Slot55(void) = 0;
    virtual void __stdcall Slot56(void) = 0;
    virtual void __stdcall Slot57(void) = 0;
    virtual HRESULT __stdcall SetTechnique(const char *hTechnique) = 0;
    virtual void __stdcall Slot59(void) = 0;
    virtual void __stdcall Slot60(void) = 0;
    virtual void __stdcall Slot61(void) = 0;
    virtual void __stdcall Slot62(void) = 0;
    virtual HRESULT __stdcall Begin(UINT *pPasses, DWORD flags) = 0;
    virtual HRESULT __stdcall BeginPass(UINT pass) = 0;
    virtual HRESULT __stdcall CommitChanges(void) = 0;
    virtual HRESULT __stdcall EndPass(void) = 0;
    virtual HRESULT __stdcall End(void) = 0;
    virtual void __stdcall Slot68(void) = 0;
    virtual HRESULT __stdcall OnLostDevice(void) = 0;
    virtual HRESULT __stdcall OnResetDevice(void) = 0;
};

/* Inline in the SDK: the zeros are stored last to first, then the diagonal's ones. */
inline D3DXMATRIX *D3DXMatrixIdentity(D3DXMATRIX *out) {
    out->m[0][1] = out->m[0][2] = out->m[0][3] =
    out->m[1][0] = out->m[1][2] = out->m[1][3] =
    out->m[2][0] = out->m[2][1] = out->m[2][3] =
    out->m[3][0] = out->m[3][1] = out->m[3][2] = 0.0f;
    out->m[0][0] = out->m[1][1] = out->m[2][2] = out->m[3][3] = 1.0f;
    return out;
}

#endif
