#include <string.h>

#include "d3dCalls.h"
#include "nushader.h"

extern "C" {
#include "numtx.h"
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

// FUNCTION: BIONICLE 0x58c030
void NuShaderObjectCreate(PCSHADEROBJECT *obj) {
    PC_SHADER_HEADER::Reset(&obj->header);
    obj->vertex_shader = NULL;
    obj->pixel_shader = NULL;
    memset(obj->params, 0, sizeof(obj->params));
    obj->unknown_634 = 0;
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
