#include <string.h>

#include "d3dCalls.h"
#include "nushader.h"

extern "C" {
#include "numtl.h"
#include "numtx.h"
}

void BuildWaterTable(PCSHADEROBJECT *obj, NUMTL *mtl);
extern IDirect3DTexture9 *pc_target_half_texture;
extern "C" {
extern void *nutex_cubemap;
extern void *nutex_phongmap;
}

/* The PC's shader object: the parameter registers and the shader pair (names after
 * opensagadev/saga-pc's nushaderobject_pc.cpp, written from our own assembly). */

// FUNCTION: BIONICLE 0x58bd80
void PC_SHADER_PARAMETER_LOCAL::SetVector(float v) {
    if (vs == 1) {
        d3dSetVertexShaderConstantF(reg, &v, 1);
    } else {
        d3dSetPixelShaderConstantF(reg, &v, 1);
    }
}

// FUNCTION: BIONICLE 0x58bdb0
void PC_SHADER_PARAMETER_LOCAL::SetMatrix(const float *m) {
    float t[16];

    memcpy(t, m, sizeof(t));
    NuMtxTranspose((NUMTX *)t, (NUMTX *)t);
    if (vs == 1) {
        d3dSetVertexShaderConstantF(reg, t, 4);
    } else {
        d3dSetPixelShaderConstantF(reg, t, 4);
    }
}

// FUNCTION: BIONICLE 0x58be20
void PC_SHADER_PARAMETER_LOCAL::SetMatrixElement(int offset, const float *m) {
    float t[16];

    memcpy(t, m, sizeof(t));
    NuMtxTranspose((NUMTX *)t, (NUMTX *)t);
    if (vs == 1) {
        d3dSetVertexShaderConstantF(reg + offset, t, 4);
    } else {
        d3dSetPixelShaderConstantF(reg + offset, t, 4);
    }
}

// FUNCTION: BIONICLE 0x58c370
void PC_SHADER_PARAMETER_LOCAL::SetValues(const void *data) {
    switch (type) {
    case 1: {
        float v = *(const float *)data;

        if (vs == 1) {
            d3dSetVertexShaderConstantF(reg, &v, 1);
        } else {
            d3dSetPixelShaderConstantF(reg, &v, 1);
        }
        break;
    }
    case 2:
        if (vs == 1) {
            d3dSetVertexShaderConstantF(reg, (const float *)data, 1);
        } else {
            d3dSetPixelShaderConstantF(reg, (const float *)data, 1);
        }
        break;
    case 3:
        SetMatrix((const float *)data);
        break;
    }
}

// FUNCTION: BIONICLE 0x58c3d0
void PC_SHADER_PARAMETER_LOCAL::SetValuesElement(int offset, const void *data) {
    switch (type) {
    case 1: {
        float v = *(const float *)data;

        if (vs == 1) {
            d3dSetVertexShaderConstantF(reg + offset, &v, 1);
        } else {
            d3dSetPixelShaderConstantF(reg + offset, &v, 1);
        }
        break;
    }
    case 2:
        if (vs == 1) {
            d3dSetVertexShaderConstantF(reg + offset, (const float *)data, 1);
        } else {
            d3dSetPixelShaderConstantF(reg + offset, (const float *)data, 1);
        }
        break;
    case 3:
        SetMatrixElement(offset, (const float *)data);
        break;
    }
}

// FUNCTION: BIONICLE 0x58c440
void PC_SHADER_PARAMETER_LOCAL::SetScalarArray(const float *data) {
    if (vs == 1) {
        d3dSetVertexShaderConstantF(reg, data, 1);
    } else {
        d3dSetPixelShaderConstantF(reg, data, 1);
    }
}

/* Finds each of the engine's known shader parameters (the semantic table) in the shaders'
 * constant tables (the pixel shader's is in ebx, which makes this a static): records where
 * it lives, whether it is a float, vector, matrix or sampler, and chains the ones the shader
 * uses. Marks the semantic as found in the vertex or the pixel shader. */
// FUNCTION: BIONICLE 0x58bf00
static void PCShaderProbeHLSLConstants(PCSHADEROBJECT *obj, ID3DXConstantTable *vs_table, ID3DXConstantTable *ps_table) {
    const char *handle;
    ID3DXConstantTable *table;
    D3DXCONSTANT_DESC desc;
    UINT count;
    PC_SHADER_PARAMETER_ENTRY *entry;
    int i;

    obj->active = NULL;
    for (i = 0; i < 98; i++) {
        entry = &obj->params[i];
        handle = vs_table->GetConstantByName(NULL, pc_shader_semantics[i].name);
        if (handle != NULL) {
            if (pc_shader_semantics[i].unknown_10 >= 0) {
                pc_shader_semantics[i].flags |= 1;
            }
            entry->param.vs = 1;
            table = vs_table;
        } else if (ps_table != NULL && (handle = ps_table->GetConstantByName(NULL, pc_shader_semantics[i].name)) != NULL) {
            if (pc_shader_semantics[i].unknown_10 >= 0) {
                pc_shader_semantics[i].flags |= 2;
            }
            entry->param.vs = 2;
            table = ps_table;
        } else {
            continue;
        }
        count = 1;
        table->GetConstantDesc(handle, &desc, &count);
        if (desc.Type == 3) {
            if (desc.Class == 0) {
                entry->param.type = 1;
            } else if (desc.Class == 1) {
                entry->param.type = 2;
            } else if (desc.Class == 3 || desc.Class == 2) {
                entry->param.type = 3;
            }
        } else if (desc.Type == 10 || desc.Type == 11 || desc.Type == 12 || desc.Type == 13 || desc.Type == 14) {
            entry->param.type = 4;
        }
        entry->param.reg = desc.RegisterIndex;
        if (shader_model != 4 || pc_shader_semantics[i].unknown_10 < 0) {
            entry->next = obj->active;
            obj->active = entry;
        }
    }
}

/* Compiles a shader description's HLSL (the vertex shader, and the pixel shader if
 * has_pixel is set) for the shader model profile (1: vs_1_1/ps_1_1, 2: 2_0, 3: 2_a, else
 * 3_0) and creates the Direct3D shaders, then finds the parameters in the constant tables. */
// FUNCTION: BIONICLE 0x58c070
void PCShaderCreateD3DShaders(PCSHADEROBJECT *obj, const int *key, int index, const char *source, int length, int profile, int has_pixel) {
    ID3DXBuffer *errors;
    ID3DXBuffer *vs_code;
    ID3DXBuffer *ps_code;
    ID3DXConstantTable *vs_table;
    ID3DXConstantTable *ps_table;
    int i;
    HRESULT hr;

    PC_SHADER_HEADER::Set(&obj->header, key, index);
    for (i = 0; i < 98; i++) {
        PC_SHADER_PARAMETER_ENTRY *e = &obj->params[i];
        e->param.reg = -1;
        e->param.type = 0;
        e->next = NULL;
    }
    obj->unknown_638 = profile;
    obj->unknown_63c = NULL;
    vs_code = NULL;
    ps_code = NULL;
    errors = NULL;
    vs_table = NULL;
    ps_table = NULL;
    switch (profile) {
    case 1:
        // STRING: BIONICLE 0x5ef730
        hr = D3DXCompileShader(source, length, NULL, NULL, "vertexProgram",
                              // STRING: BIONICLE 0x5ef740
                              "vs_1_1", 0x400, &vs_code, &errors, &vs_table);
        break;
    case 2:
        hr = D3DXCompileShader(source, length, NULL, NULL, "vertexProgram",
                              // STRING: BIONICLE 0x5ef748
                              "vs_2_0", 0x400, &vs_code, &errors, &vs_table);
        break;
    case 3:
        hr = D3DXCompileShader(source, length, NULL, NULL, "vertexProgram",
                              // STRING: BIONICLE 0x5ef750
                              "vs_2_a", 0x400, &vs_code, &errors, &vs_table);
        break;
    default:
        hr = D3DXCompileShader(source, length, NULL, NULL, "vertexProgram",
                              // STRING: BIONICLE 0x5ef758
                              "vs_3_0", 0x420, &vs_code, &errors, &vs_table);
        break;
    }
    if (hr != 0) {
        errors->GetBufferPointer();
        if (vs_code != NULL) {
            vs_code->Release();
            vs_code = NULL;
        }
        if (errors != NULL) {
            errors->Release();
            errors = NULL;
        }
        if (vs_table != NULL) {
            vs_table->Release();
        }
        return;
    }
    if (has_pixel != 0) {
        switch (profile) {
        case 1:
            // STRING: BIONICLE 0x5ef700
            hr = D3DXCompileShader(source, length, NULL, NULL, "fragmentProgram",
                                  // STRING: BIONICLE 0x5ef710
                                  "ps_1_1", 0x400, &ps_code, &errors, &ps_table);
            break;
        case 2:
            hr = D3DXCompileShader(source, length, NULL, NULL, "fragmentProgram",
                                  // STRING: BIONICLE 0x5ef718
                                  "ps_2_0", 0x400, &ps_code, &errors, &ps_table);
            break;
        case 3:
            hr = D3DXCompileShader(source, length, NULL, NULL, "fragmentProgram",
                                  // STRING: BIONICLE 0x5ef720
                                  "ps_2_a", 0x400, &ps_code, &errors, &ps_table);
            break;
        default:
            hr = D3DXCompileShader(source, length, NULL, NULL, "fragmentProgram",
                                  // STRING: BIONICLE 0x5ef728
                                  "ps_3_0", 0x400, &ps_code, &errors, &ps_table);
            break;
        }
        if (hr != 0) {
            errors->GetBufferPointer();
            if (vs_code != NULL) {
                vs_code->Release();
                vs_code = NULL;
            }
            if (ps_code != NULL) {
                ps_code->Release();
                ps_code = NULL;
            }
            if (errors != NULL) {
                errors->Release();
                errors = NULL;
            }
            if (ps_table != NULL) {
                ps_table->Release();
            }
            return;
        }
    }
    d3dCreateVertexShader((const DWORD *)vs_code->GetBufferPointer(), (void **)&obj->vertex_shader);
    if (has_pixel != 0) {
        d3dCreatePixelShader((const DWORD *)ps_code->GetBufferPointer(), (void **)&obj->pixel_shader);
    }
    PCShaderProbeHLSLConstants(obj, vs_table, ps_table);
    if (vs_code != NULL) {
        vs_code->Release();
        vs_code = NULL;
    }
    if (ps_code != NULL) {
        ps_code->Release();
        ps_code = NULL;
    }
    if (errors != NULL) {
        errors->Release();
        errors = NULL;
    }
    if (vs_table != NULL) {
        vs_table->Release();
        vs_table = NULL;
    }
    if (ps_table != NULL) {
        ps_table->Release();
    }
}

// FUNCTION: BIONICLE 0x58c030
void NuShaderObjectCreate(PCSHADEROBJECT *obj) {
    PC_SHADER_HEADER::Reset(&obj->header);
    obj->vertex_shader = NULL;
    obj->pixel_shader = NULL;
    memset(obj->params, 0, sizeof(obj->params));
    obj->active = NULL;
    obj->unknown_63c = NULL;
}

// FUNCTION: BIONICLE 0x58c2f0
void NuShaderObjectUnInit(PCSHADEROBJECT *obj) {
    if (obj->vertex_shader) {
        obj->vertex_shader->Release();
        obj->vertex_shader = NULL;
    }
    if (obj->pixel_shader) {
        obj->pixel_shader->Release();
        obj->pixel_shader = NULL;
    }
    memset(obj->params, 0, sizeof(obj->params));
    if (obj->unknown_63c) {
        obj->unknown_63c[1]--;
        obj->unknown_63c = NULL;
    }
    PC_SHADER_HEADER::SetRegisterIndexInvalid(&obj->header);
}

// FUNCTION: BIONICLE 0x58c350
void PCShaderBind(PCSHADEROBJECT *obj) {
    d3dSetVertexShader(obj->vertex_shader);
    d3dSetPixelShader(obj->pixel_shader);
}

// FUNCTION: BIONICLE 0x58c470
void NuShaderObjectDestroy(PCSHADEROBJECT *obj) {
    NuShaderObjectUnInit(obj);
    PC_SHADER_HEADER::ClearCount(&obj->header);
}


/* Unpacks a colour's four bytes (first byte first) into floats of 0..1. */
// FUNCTION: BIONICLE 0x58be90
static float *PCShaderUnpackColour(float *out, int colour) {
    out[0] = (float)(colour & 0xff) * 0.003921569f;
    out[1] = (float)(colour >> 8 & 0xff) * 0.003921569f;
    out[2] = (float)(colour >> 16 & 0xff) * 0.003921569f;
    out[3] = (float)(colour >> 24 & 0xff) * 0.003921569f;
    return out;
}

/* The value the water shader reads for parameter 0x61 (name ours). */
// GLOBAL: BIONICLE 0x61a954
float pc_shader_param_61 = 50.0f;

/* Uploads the material's values to the shader: for each active parameter, by its index in
 * the table of known parameters, the material's field it comes from (a float, a colour, a
 * vector or a texture with its sampler state), then, unless the shader model is 4, the
 * parameter's default if it is a constant the material doesn't set. */
// FUNCTION: BIONICLE 0x58c490
void PCShaderSetMaterialParameters(PCSHADEROBJECT *obj, NUMTL *mtl) {
#define MTL_TEX(tex) (((void **)mtl->anim_textures)[(tex) - 1])
    float vec48[4];
    float colour42[4];
    PC_SHADER_PARAMETER_ENTRY *entry;
    int idx;
    float v;
    float colour0[4];
    float colour41[4];
    float colour2[4];
    float colour43[4];
    float colour44[4];
    float colour4a[4];
    float colour4b[4];
    float vec46[4];
    float vec47[4];
    float vec58[4];
    float bias;
    PCSHADERSEMANTIC *sem;
    float vec60[4];

    entry = obj->active;
    void *tex;
    float vec45[4];
    if (entry != NULL) {
        do {
            idx = (int)(entry - obj->params);
            if (idx >= 0x34 && idx <= 0x39) {
                // D3DSAMP_MIPMAPLODBIAS takes the float's bits: the original builds -1.5f in a stack slot (0x58c4dd).
                bias = -1.5f;
                d3dSetSamplerState(entry->param.reg, 8, *(DWORD *)&bias);
            }
            switch (idx) {
            case 0:
                // The unpack's result is not used: the array is passed (the original copies eax, 0x58c51e).
                PCShaderUnpackColour(colour0, mtl->desc.ambient_colour);
                entry->param.SetScalarArray(colour0);
                break;
            case 2:
                PCShaderUnpackColour(colour2, mtl->desc.incandescent_colour);
                entry->param.SetScalarArray(colour2);
                break;
            case 9:
                v = -1.0f;
                if (mtl->desc.bitangent_flip == 0) {
                    v = 1.0f;
                }
                entry->param.SetVector(v);
                break;
            case 10:
                entry->param.SetVector(mtl->desc.surface_k_normal);
                break;
            case 21:
                entry->param.SetVector(mtl->desc.vtf_k_normal);
                break;
            case 20:
                entry->param.SetVector(mtl->desc.vtf_k_height);
                break;
            case 12:
                entry->param.SetVector(mtl->desc.specular_k_cos_power);
                break;
            case 13:
                entry->param.SetVector(mtl->desc.specular_k_specular);
                break;
            case 14:
                entry->param.SetVector(mtl->desc.fresnel_k_fresnel);
                break;
            case 15:
                entry->param.SetVector(mtl->desc.fresnel_k_power);
                break;
            case 16:
                entry->param.SetVector(mtl->desc.parallax_scale);
                break;
            case 17:
                entry->param.SetVector(mtl->desc.parallax_bias);
                break;
            case 18:
                entry->param.SetVector(mtl->desc.envmap_factor);
                break;
            case 19:
                entry->param.SetVector(mtl->desc.envmap_lighting);
                break;
            case 0x60:
                vec60[0] = mtl->power;
                vec60[1] = mtl->unknown_64;
                vec60[2] = mtl->unknown_68;
                vec60[3] = mtl->unknown_64 * mtl->unknown_68 * 0.2f;
                entry->param.SetScalarArray(vec60);
                break;
            case 31:
                BuildWaterTable(obj, mtl);
                break;
            case 0x34:
                d3dSetTexture(entry->param.reg, (IDirect3DBaseTexture9 *)MTL_TEX(mtl->desc.layer_tex[0]));
                d3dSetSamplerState(entry->param.reg, 1, 1);
                d3dSetSamplerState(entry->param.reg, 2, 1);
                break;
            case 0x35:
                d3dSetTexture(entry->param.reg, (IDirect3DBaseTexture9 *)MTL_TEX(mtl->desc.layer_tex[1]));
                d3dSetSamplerState(entry->param.reg, 1, 1);
                d3dSetSamplerState(entry->param.reg, 2, 1);
                break;
            case 0x36:
                d3dSetTexture(entry->param.reg, (IDirect3DBaseTexture9 *)MTL_TEX(mtl->desc.layer_tex[2]));
                d3dSetSamplerState(entry->param.reg, 1, 1);
                d3dSetSamplerState(entry->param.reg, 2, 1);
                break;
            case 0x37:
                d3dSetTexture(entry->param.reg, (IDirect3DBaseTexture9 *)MTL_TEX(mtl->desc.layer_tex[3]));
                d3dSetSamplerState(entry->param.reg, 1, 1);
                d3dSetSamplerState(entry->param.reg, 2, 1);
                break;
            case 0x38:
                d3dSetTexture(entry->param.reg, (IDirect3DBaseTexture9 *)MTL_TEX(mtl->desc.specular_tex));
                d3dSetSamplerState(entry->param.reg, 1, 1);
                d3dSetSamplerState(entry->param.reg, 2, 1);
                break;
            case 0x39:
                d3dSetTexture(entry->param.reg, (IDirect3DBaseTexture9 *)MTL_TEX(mtl->desc.surface_tex));
                d3dSetSamplerState(entry->param.reg, 1, 1);
                d3dSetSamplerState(entry->param.reg, 2, 1);
                break;
            case 0x3b:
                d3dSetTexture(entry->param.reg + 0x10, (IDirect3DBaseTexture9 *)MTL_TEX(mtl->desc.vtf_tex));
                d3dSetSamplerState(entry->param.reg + 0x10, 1, 1);
                d3dSetSamplerState(entry->param.reg + 0x10, 2, 1);
                break;
            case 0x3f:
                d3dSetTexture(entry->param.reg, (IDirect3DBaseTexture9 *)MTL_TEX(mtl->desc.vtf_normal_tex));
                d3dSetSamplerState(entry->param.reg, 1, 1);
                d3dSetSamplerState(entry->param.reg, 2, 1);
                break;
            case 0x3c:
                if (1 == shader_model && ((mtl->desc.flags & 8) != 0 || (mtl->desc.flags & 0x50000) != 0)) {
                    tex = nutex_phongmap;
                } else if (1 != shader_model && (mtl->desc.flags & 0x50000) != 0) {
                    tex = nutex_cubemap;
                } else {
                    tex = MTL_TEX(mtl->desc.envmap_tex);
                }
                d3dSetTexture(entry->param.reg, (IDirect3DBaseTexture9 *)tex);
                d3dSetSamplerState(entry->param.reg, 1, 3);
                d3dSetSamplerState(entry->param.reg, 2, 3);
                d3dSetSamplerState(entry->param.reg, 3, 3);
                break;
            case 0x3e:
                d3dSetTexture(entry->param.reg, (IDirect3DBaseTexture9 *)MTL_TEX(mtl->desc.shinemap_tex));
                d3dSetSamplerState(entry->param.reg, 1, 3);
                d3dSetSamplerState(entry->param.reg, 2, 3);
                break;
            case 0x41:
                PCShaderUnpackColour(colour41, mtl->desc.layer_diffuse[0]);
                entry->param.SetScalarArray(colour41);
                break;
            case 0x42:
                PCShaderUnpackColour(colour42, mtl->desc.layer_diffuse[1]);
                entry->param.SetScalarArray(colour42);
                break;
            case 0x43:
                PCShaderUnpackColour(colour43, mtl->desc.layer_diffuse[2]);
                entry->param.SetScalarArray(colour43);
                break;
            case 0x44:
                PCShaderUnpackColour(colour44, mtl->desc.layer_diffuse[3]);
                entry->param.SetScalarArray(colour44);
                break;
            case 0x45:
                vec45[0] = mtl->desc.layer_k_diffuse[0];
                vec45[1] = mtl->desc.layer_k_diffuse[0];
                vec45[2] = mtl->desc.layer_k_diffuse[0];
                vec45[3] = mtl->desc.layer_alpha[0];
                entry->param.SetScalarArray(vec45);
                break;
            case 0x46:
                vec46[0] = mtl->desc.layer_k_diffuse[1];
                vec46[1] = mtl->desc.layer_k_diffuse[1];
                vec46[2] = mtl->desc.layer_k_diffuse[1];
                vec46[3] = mtl->desc.layer_alpha[1];
                entry->param.SetScalarArray(vec46);
                break;
            case 0x47:
                vec47[0] = mtl->desc.layer_k_diffuse[2];
                vec47[1] = mtl->desc.layer_k_diffuse[2];
                vec47[2] = mtl->desc.layer_k_diffuse[2];
                vec47[3] = mtl->desc.layer_alpha[2];
                entry->param.SetScalarArray(vec47);
                break;
            case 0x48:
                vec48[0] = mtl->desc.layer_k_diffuse[3];
                vec48[1] = mtl->desc.layer_k_diffuse[3];
                vec48[2] = mtl->desc.layer_k_diffuse[3];
                vec48[3] = mtl->desc.layer_alpha[3];
                entry->param.SetScalarArray(vec48);
                break;
            case 0x4a:
                PCShaderUnpackColour(colour4a, mtl->desc.specular_colour);
                entry->param.SetScalarArray(colour4a);
                break;
            case 0x4b:
                PCShaderUnpackColour(colour4b, mtl->desc.refraction_colour);
                colour4b[3] = mtl->desc.refraction_alpha;
                entry->param.SetScalarArray(colour4b);
                break;
            case 0x4c:
                entry->param.SetVector(mtl->desc.refraction_k_index);
                break;
            case 0x4d:
                d3dSetTexture(entry->param.reg, (IDirect3DBaseTexture9 *)pc_target_half_texture);
                d3dSetSamplerState(entry->param.reg, 1, 3);
                d3dSetSamplerState(entry->param.reg, 2, 3);
                break;
            case 0x50:
                entry->param.SetScalarArray(mtl->desc.layer_uv[0]);
                break;
            case 0x51:
                entry->param.SetScalarArray(mtl->desc.layer_uv[1]);
                break;
            case 0x52:
                entry->param.SetScalarArray(mtl->desc.layer_uv[2]);
                break;
            case 0x53:
                entry->param.SetScalarArray(mtl->desc.layer_uv[3]);
                break;
            case 0x58:
                vec58[0] = 0.05f;
                vec58[1] = 0.32f * mtl->power;
                vec58[2] = 0.2f;
                vec58[3] = 0.8f;
                entry->param.SetScalarArray(vec58);
                break;
            case 0x61:
                entry->param.SetVector(pc_shader_param_61);
                break;
            }
            if (obj->unknown_638 != 4) {
                // The original computes &pc_shader_semantics[idx] (imul 0x54, add the base) before the switch (0x58cae5).
                sem = &pc_shader_semantics[idx];
                switch (idx) {
                case 1:
                case 3:
                case 4:
                case 5:
                case 6:
                case 7:
                case 8:
                case 0x16:
                case 0x49:
                case 0x54:
                case 0x55:
                case 0x5b:
                case 0x5c:
                    if (1 == entry->param.vs) {
                        d3dSetVertexShaderConstantF(entry->param.reg, sem->value, 1);
                    } else {
                        d3dSetPixelShaderConstantF(entry->param.reg, sem->value, 1);
                    }
                    break;
                case 0x17:
                case 0x18:
                case 0x1a:
                case 0x59:
                case 0x5d:
                    entry->param.SetMatrix(sem->value);
                    break;
                }
            }
            entry = entry->next;
        } while (entry != NULL);
    }
#undef MTL_TEX
}

// FUNCTION: BIONICLE 0x58ccd0
void NuShaderObjectSetfv(PCSHADEROBJECT *obj, int index, const void *data) {
    if (obj->params[index].param.reg >= 0) {
        obj->params[index].param.SetValues(data);
    }
}

// FUNCTION: BIONICLE 0x58ccf0
void NuShaderObjectSetElementfv(PCSHADEROBJECT *obj, int index, int offset, const void *data) {
    if (obj->params[index].param.reg >= 0) {
        obj->params[index].param.SetValuesElement(offset, data);
    }
}
