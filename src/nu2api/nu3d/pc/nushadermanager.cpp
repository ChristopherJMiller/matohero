#include <stdlib.h>

#include "d3dCalls.h"
#include "shadercompiler.h"

extern "C" {
#include "numtl.h"
#include "numtx.h"
}

extern "C" int pc_intel_extreme_graphics;
void PCShaderCreateD3DShaders(PCSHADEROBJECT *obj, const int *key, int index, const char *source, int length, int profile, int has_pixel);
extern char nu_shader_source[]; /* the embedded shader source (0x61a958, src/stubs) */

/* The shader cache's manager objects and the base of the shader builder (names after
 * opensagadev/saga-pc's nushadermanager.cpp, written from our own assembly). */

/* The base class's virtual functions live here: the original's linker kept the copies
 * this object had, since the base was defined in a header. */

// FUNCTION: BIONICLE 0x58d640
ShaderCompilerBase::~ShaderCompilerBase(void) {
    unknown_20c = 0;
}

// SYNTHETIC: BIONICLE 0x58d6d0
// ShaderCompilerBase::`scalar deleting destructor'

// FUNCTION: BIONICLE 0x58d6f0
void ShaderCompilerBase::SetIncludeDirectories(const char *dirs) {
    strcpy(include_dirs, dirs);
}

// FUNCTION: BIONICLE 0x58d710
void ShaderCompilerBase::SetSaveDirectory(const char *dir) {
    strcpy(save_dir, dir);
}

// FUNCTION: BIONICLE 0x58d730
void ShaderCompilerBase::SetProfile(int a, int b, int c) {
    dict.SetProfile(a, b, c);
}

// FUNCTION: BIONICLE 0x58d740
void ShaderCompilerBase::SetForceMode(int mode) {
    dict.SetForceMode(mode);
}

/* The shader objects' constructor and destructor (the cache's vector constructor and
 * destructor call them). */
// FUNCTION: BIONICLE 0x58d750
PCSHADEROBJECT::PCSHADEROBJECT(void) {
    NuShaderObjectCreate(this);
}

// FUNCTION: BIONICLE 0x58d760
PCSHADEROBJECT::~PCSHADEROBJECT(void) {
    NuShaderObjectDestroy(this);
}

/* Clears the description's flags the shader model can't do. */
// FUNCTION: BIONICLE 0x58d770
void ShaderManagerHLSLPc::AdaptDescriptor(NUSHADER_INTPTR desc) {
    NUSHADERDESCFLAGS *d = &((NUSHADERMTLDESC *)desc)->fb;

    d->b4 = 0;
    d->b11 = 0;
    switch (hlsl->dict.profile_a) {
    case 3:
        d->b13 = 0;
        break;
    case 2:
        d->b16 = 0;
        if (d->b5) {
            d->b3 = 0;
        }
        if (d->b1) {
            d->b1 = 0;
            d->blend = 1;
        }
        d->b13 = 0;
        break;
    case 1:
        if (d->b1) {
            d->b1 = 0;
            d->blend = 1;
        }
        if (d->b5) {
            d->blend = 0;
            d->b1 = 0;
        }
        d->b13 = 0;
        d->b14 = 0;
        if (!d->b16) {
            if (d->b5) {
                d->b3 = 0;
            }
        } else {
            d->b5 = 0;
        }
        if (d->blend || d->b1) {
            d->b3 = 0;
        }
        if (!d->b9 && !d->b18) {
            d->b10 = 0;
        }
        d->b16 = 0;
        d->b2 = 0;
        break;
    }
    if (hlsl->dict.force_mode) {
        d->b3 = 0;
        d->b5 = 0;
        d->b10 = 0;
    }
}

// GLOBAL: BIONICLE 0x636f5c
int pc_shader_create_count = -1;

/* Builds the shader for a description into a slot: the key and the HLSL source (compiled
 * by the builder), then the Direct3D shaders. */
// FUNCTION: BIONICLE 0x58d850
bool ShaderManagerHLSLPc::CreateShader(NUSHADER_INTPTR a, NUSHADER_INTPTR b, int c, PCSHADEROBJECT *slot) {
    PC_SHADER_MATERIAL_FILTER_VIEW filter;
    unsigned int key;
    int length;
    const char *source;

    pc_shader_create_count++;
    filter.Initialize((NUSHADERMTLDESC *)a, b, c, 0);
    key = 0;
    NuShaderObjectKeyGenerate3(&key, &filter);
    length = 0;
    source = hlsl->CompileEffect(&filter, &length);
    if (source == NULL) {
        return false;
    }
    PCShaderCreateD3DShaders(slot, (const int *)&key, pc_shader_create_count, source, length, hlsl->dict.profile_a,
                             (unsigned char)~c & 1);
    return true;
}

/* Uploads a shader parameter's value to the constants of the shaders that have it. */
// FUNCTION: BIONICLE 0x58d900
void ShaderManagerHLSLPc::SetUniformValues(int semantic, const float *values) {
    float transposed[16];
    PCSHADERSEMANTIC *sem = &pc_shader_semantics[semantic];
    const float *data;

    if (hlsl->dict.profile_a != 4) {
        memcpy(sem->value, values, sem->unknown_04 * 16);
        return;
    }
    if (sem->unknown_08 == 4) {
        NuMtxTranspose((NUMTX *)transposed, (NUMTX *)values);
        data = transposed;
    } else {
        data = values;
    }
    switch (sem->flags & 3) {
    case 1:
        d3dSetVertexShaderConstantF(sem->unknown_10, data, sem->unknown_04);
        break;
    case 2:
        d3dSetPixelShaderConstantF(sem->unknown_10, data, sem->unknown_04);
        break;
    case 3:
        d3dSetVertexShaderConstantF(sem->unknown_10, data, sem->unknown_04);
        d3dSetPixelShaderConstantF(sem->unknown_10, data, sem->unknown_04);
        break;
    }
}

// FUNCTION: BIONICLE 0x58d9e0
__inline PC_SHADER_MANAGER_VIEW::~PC_SHADER_MANAGER_VIEW(void) {
}

// FUNCTION: BIONICLE 0x58da00
bool PC_SHADER_MANAGER_VIEW::CreateShader(NUSHADER_INTPTR a, NUSHADER_INTPTR b, int c, PCSHADEROBJECT *slot) {
    return false;
}

// SYNTHETIC: BIONICLE 0x58da10
// PC_SHADER_MANAGER_VIEW::`scalar deleting destructor'

/* The empty default is the linker's shared `ret 4` (0x5292e0), so it has no address of its own. */
void PC_SHADER_MANAGER_VIEW::AdaptDescriptor(NUSHADER_INTPTR desc) {
}

// SYNTHETIC: BIONICLE 0x58da30
// ShaderCompilerHLSLPc::`scalar deleting destructor'

// SYNTHETIC: BIONICLE 0x58da50
// ShaderCompilerHLSLPc::~ShaderCompilerHLSLPc

// FUNCTION: BIONICLE 0x58da60
ShaderManagerHLSLPc::ShaderManagerHLSLPc(VirtualStackAllocator *arena) {
    hlsl = new (*arena) ShaderCompilerHLSLPc(*arena, true, 0);
    // STRING: BIONICLE 0x5ef7f4
    hlsl->SetSaveDirectory("\\genShaders");
    // STRING: BIONICLE 0x5ef7b0
    hlsl->SetIncludeDirectories("./shaders;../nu2api/shaderBuilder;C:\\projects\\nu2api\\shaderBuilder");
    hlsl->LoadFile(nu_shader_source, 0x1c602);
    hlsl->SetProfile(shader_model, 8, 2);
    hlsl->SetForceMode(pc_intel_extreme_graphics);
}

// FUNCTION: BIONICLE 0x58db70
ShaderManagerHLSLPc::~ShaderManagerHLSLPc(void) {
    DestroyShaders();
}

// SYNTHETIC: BIONICLE 0x58dba0
// ShaderManagerHLSLPc::`scalar deleting destructor'

// FUNCTION: BIONICLE 0x58dbc0
PCSHADERSEMANTIC *ShaderManagerFindSemanticByName(const char *name) {
    int i;

    for (i = 0; i < 98; i++) {
        if (strcmp(pc_shader_semantics[i].name, name) == 0) {
            return &pc_shader_semantics[i];
        }
    }
    return NULL;
}
