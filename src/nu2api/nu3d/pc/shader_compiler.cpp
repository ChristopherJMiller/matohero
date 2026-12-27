#include <stdio.h>
#include <string.h>

#include "numtl.h"
#include "shadercompiler.h"

/* The shader compiler (names after opensagadev/saga-pc's shader_compiler.cpp, written from
 * our own assembly). */

// FUNCTION: BIONICLE 0x58e260
ShaderCompilerBase::ShaderCompilerBase(VirtualStackAllocator &arena, bool owns, int mode) : unknown_04(owns), unknown_208(0), unknown_20c(0), dict(arena, mode), out(arena, 0x25000), stack(arena, BH_ARENA(owns ? 0x25800 : 0x14000)), text(arena, owns ? 0x20000 : 0x5000) {
    save_dir[0] = 0;
}

// FUNCTION: BIONICLE 0x58e330
ShaderNode *ShaderCompilerBase::ParseFile(const char *data, int length, ShaderCompilerBufferAllocator *buffer, int offset, VirtualStackAllocator *arena) {
    ShaderNode *nodes;
    int i;
    int len;

    if (length < 0) {
        len = (int)strlen(data);
    } else {
        len = length;
    }
    buffer->length = 0;
    if (buffer->capacity < len + offset) {
        buffer->Resize(len + offset);
    }
    buffer->length = len + offset;
    strncpy(buffer->GetBuffer() + offset, data, len);
    memset(buffer->buffer, ' ', offset);
    for (i = 0; i < offset; i += 100) {
        buffer->GetBuffer()[i] = '\n';
    }
    {
        ShaderCompilerParser parser;

        parser.SetIncludeDirectories(include_dirs);
        nodes = parser.Parse(buffer, offset, unknown_04, arena);
    }
    return nodes;
}

/* Parses the shader source once, at start-up. */
// FUNCTION: BIONICLE 0x58e9b0
bool ShaderCompilerBase::LoadFile(const char *data, int length) {
    ShaderNode *nodes = ParseFile(data, length, &out, 0x5000, &stack);

    unknown_20c = (NUSHADER_INTPTR)nodes;
    return nodes != NULL;
}

/* Expands the parsed source for a filter view into the text of a shader; the source and its
 * length (NULL and 0 if it can't). */
// FUNCTION: BIONICLE 0x58e480
const char *ShaderCompilerBase::CompileEffect(PC_SHADER_MATERIAL_FILTER_VIEW *filter, int *length) {
    ShaderCompilerBufferAllocator *buf;
    const char *result;
    int count;
    int start;
    ShaderCompilerDictionary *d = &dict;

    d->ResetExpansionState();
    d->arena_a.top = d->arena_a.base;
    d->program_count = 0;
    Configure(filter, d);
    d->Expand((ShaderNode *)unknown_20c, NULL);
    if (!unknown_04) {
        text.length = 0;
        d->EmitDeclarations(&text);
        start = 0x5000 - text.length;
        out.WriteBytes(start, text.buffer, text.length);
        buf = &out;
        if (buf->length > 0 && buf->buffer[buf->length - 1] != 0) {
            if (buf->length + 1 > buf->capacity) {
                buf->Resize((buf->length * 3 + 3) / 2);
            }
            buf->buffer[buf->length] = 0;
            buf->length++;
        }
        result = out.buffer + start;
        count = out.length - start;
    } else {
        text.length = 0;
        // STRING: BIONICLE 0x5efe70
        d->AddDefinition("_SHADERBUILDER_DEBUG", NULL, 0);
        d->BindOutputBuffer(&text);
        d->Expand((ShaderNode *)unknown_20c, &text);
        buf = &text;
        if (buf->length > 0 && buf->buffer[buf->length - 1] != 0) {
            if (buf->length + 1 > buf->capacity) {
                buf->Resize((buf->length * 3 + 3) / 2);
            }
            buf->buffer[buf->length] = 0;
            buf->length++;
        }
        result = text.buffer;
        count = text.length;
    }
    if (length != NULL) {
        *length = count;
    }
    return result;
}

/* The default value of a shader parameter, as HLSL text (the original's statics: MSVC gives them
 * the register argument). */
// FUNCTION: BIONICLE 0x58e0d0
static void ShaderFormatFloat(char *dst, float v) {
    // STRING: BIONICLE 0x5efe30
    sprintf(dst, "%f", v);
}

// FUNCTION: BIONICLE 0x58e0f0
static void ShaderFormatFloat2(char *dst, const float *v) {
    // STRING: BIONICLE 0x5efe34
    sprintf(dst, "float2(%f, %f)", v[0], v[1]);
}

// FUNCTION: BIONICLE 0x58e120
static void ShaderFormatColour3(int c, char *dst) {
    // STRING: BIONICLE 0x5efe44
    sprintf(dst, "float3(%f, %f, %f)", (float)(c & 0xff) * (1.0f / 255.0f), (float)((c >> 8) & 0xff) * (1.0f / 255.0f), (float)((c >> 16) & 0xff) * (1.0f / 255.0f));
}

// FUNCTION: BIONICLE 0x58e190
static void ShaderFormatFloat4(char *dst, float a, float b, float c, float d) {
    // STRING: BIONICLE 0x5efe58
    sprintf(dst, "float4(%f, %f, %f, %f)", a, b, c, d);
}

// FUNCTION: BIONICLE 0x58e1d0
static void ShaderFormatColour4(int c, char *dst) {
    sprintf(dst, "float4(%f, %f, %f, %f)", (float)(c & 0xff) * (1.0f / 255.0f), (float)((c >> 8) & 0xff) * (1.0f / 255.0f), (float)((c >> 16) & 0xff) * (1.0f / 255.0f), (float)((c >> 24) & 0xff) * (1.0f / 255.0f));
}

#define DESC_FLOAT(d, off) (*(float *)((unsigned char *)(d) + (off)))
#define DESC_INT(d, off) (*(int *)((unsigned char *)(d) + (off)))

/* Writes the default value of one of a description's shader parameters (by number). */
// FUNCTION: BIONICLE 0x58e5d0
void ShaderCompilerBase::ShaderParameterDefault(NUSHADERMTLDESC *desc, int id, char *out, int unused) {
    switch (id) {
    case 0:
        ShaderFormatColour4(DESC_INT(desc, 0x68), out);
        break;
    case 2:
        ShaderFormatColour3(DESC_INT(desc, 0x6c), out);
        break;
    case 9:
        ShaderFormatFloat(out, *((unsigned char *)desc + 0x47) != 0 ? 1.0f : 0.0f);
        break;
    case 10:
        ShaderFormatFloat(out, DESC_FLOAT(desc, 0x80));
        break;
    case 0xc:
        ShaderFormatFloat(out, DESC_FLOAT(desc, 0x7c));
        break;
    case 0xd:
        ShaderFormatFloat(out, DESC_FLOAT(desc, 0x78));
        break;
    case 0xe:
        ShaderFormatFloat(out, DESC_FLOAT(desc, 0x90));
        break;
    case 0xf:
        ShaderFormatFloat(out, DESC_FLOAT(desc, 0x94));
        break;
    case 0x10:
        ShaderFormatFloat(out, DESC_FLOAT(desc, 0x84));
        break;
    case 0x11:
        ShaderFormatFloat(out, DESC_FLOAT(desc, 0x98));
        break;
    case 0x12:
        ShaderFormatFloat(out, DESC_FLOAT(desc, 0x88));
        break;
    case 0x13:
        ShaderFormatFloat(out, DESC_FLOAT(desc, 0x8c));
        break;
    case 0x14:
        ShaderFormatFloat(out, DESC_FLOAT(desc, 0x60));
        break;
    case 0x15:
        ShaderFormatFloat(out, DESC_FLOAT(desc, 0x64));
        break;
    case 0x41:
        ShaderFormatColour4(DESC_INT(desc, 0x14), out);
        break;
    case 0x42:
        ShaderFormatColour4(DESC_INT(desc, 0x18), out);
        break;
    case 0x43:
        ShaderFormatColour4(DESC_INT(desc, 0x1c), out);
        break;
    case 0x44:
        ShaderFormatColour4(DESC_INT(desc, 0x20), out);
        break;
    case 0x45:
        ShaderFormatFloat4(out, DESC_FLOAT(desc, 0x34), DESC_FLOAT(desc, 0x34), DESC_FLOAT(desc, 0x34), DESC_FLOAT(desc, 0x24));
        break;
    case 0x46:
        ShaderFormatFloat4(out, DESC_FLOAT(desc, 0x38), DESC_FLOAT(desc, 0x38), DESC_FLOAT(desc, 0x38), DESC_FLOAT(desc, 0x28));
        break;
    case 0x47:
        ShaderFormatFloat4(out, DESC_FLOAT(desc, 0x3c), DESC_FLOAT(desc, 0x3c), DESC_FLOAT(desc, 0x3c), DESC_FLOAT(desc, 0x2c));
        break;
    case 0x48:
        ShaderFormatFloat4(out, DESC_FLOAT(desc, 0x40), DESC_FLOAT(desc, 0x40), DESC_FLOAT(desc, 0x40), DESC_FLOAT(desc, 0x30));
        break;
    case 0x4a:
        ShaderFormatColour4(DESC_INT(desc, 0x74), out);
        break;
    case 0x4b:
        ShaderFormatColour4(DESC_INT(desc, 0x70), out);
        break;
    case 0x4c:
        ShaderFormatFloat(out, DESC_FLOAT(desc, 0x9c));
        break;
    case 0x50:
        ShaderFormatFloat2(out, desc->layer_uv[0]);
        break;
    case 0x51:
        ShaderFormatFloat2(out, desc->layer_uv[1]);
        break;
    case 0x52:
        ShaderFormatFloat2(out, desc->layer_uv[2]);
        break;
    case 0x53:
        ShaderFormatFloat2(out, desc->layer_uv[3]);
        break;
    }
}

/* What the filter view asks of the description for the plain pass (stage 0): the original's
 * inline members, each testing the stage first (the description's bit fields read through
 * inline code, so the compiler shifts and masks them). */
#define STAGE0_FLAG(N, FIELD) \
    static __inline int Stage0Flag##N(PC_SHADER_MATERIAL_FILTER_VIEW *f) { \
        if (f->stage == 0) { \
            return f->desc->fb.FIELD; \
        } \
        return 0; \
    }
STAGE0_FLAG(0, blend)
STAGE0_FLAG(1, b1)
STAGE0_FLAG(3, b3)
STAGE0_FLAG(4, b4)
STAGE0_FLAG(5, b5)
STAGE0_FLAG(9, b9)
STAGE0_FLAG(10, b10)
STAGE0_FLAG(14, b14)
STAGE0_FLAG(17, b17)
STAGE0_FLAG(18, b18)
STAGE0_FLAG(19, extra_pass)
/* The same test where the original's chain leaves no result temporary: the bool form of
 * HasNoVariantAndFlag, which shifts and masks the bit (shr ecx, 0x11; and ecx, 1 at
 * 0x58f171) where `stage == 0 && bit` tests the mask in place. */
#define STAGE0_FLAG_AND(N, FIELD) \
    static __inline bool Stage0Flag##N##And(PC_SHADER_MATERIAL_FILTER_VIEW *f) { \
        return f->stage != 0 ? false : f->desc->fb.FIELD; \
    }
STAGE0_FLAG_AND(17, b17)
STAGE0_FLAG_AND(9, b9)
STAGE0_FLAG_AND(18, b18)
static __inline int Stage0Flag16(PC_SHADER_MATERIAL_FILTER_VIEW *f) {
    return f->stage == 0 ? *((unsigned char *)f->desc + 2) & 1 : 0;
}
static __inline int NoVariantAndFlag(PC_SHADER_MATERIAL_FILTER_VIEW *f) {
    if (f->stage != 0) {
        return 0;
    }
    if (f->desc->bits.flag6 || f->desc->bits.flag7) {
        return 1;
    }
    return 0;
}
static __inline int Stage0BitsF8(PC_SHADER_MATERIAL_FILTER_VIEW *f) {
    bool r;

    r = false;
    if (f->stage == 0) {
        r = f->desc->bits.f8;
    }
    return r;
}
static __inline bool Flag2(NUSHADERDESCFLAGS b) {
    return b.b2;
}
static __inline bool BitsPlain(NUSHADERDESCBITS b) {
    return b.plain;
}
static __inline int BitsF8(NUSHADERDESCBITS b) {
    return b.f8;
}
static __inline bool BitsF19(NUSHADERDESCBITS b) {
    return b.f19;
}
static __inline int BitsF24(NUSHADERDESCBITS b) {
    return b.f24;
}
static __inline int BitsUVSets(NUSHADERDESCBITS b, int n) {
    int r;

    r = (int)b.uvsets >= n;
    return r;
}
static __inline int Greater(int a, int b) {
    int r;

    r = a > b;
    return r;
}
static __inline bool Stage0SpecularUV(PC_SHADER_MATERIAL_FILTER_VIEW *f) {
    return f->stage != 0 ? false : (f->desc->unknown_038[4] > f->parameter);
}
/* The filter's pass bit, as an inline on the loaded flags (the original's shr; test al, 1). */
static __inline bool FilterPassBit(int v) {
    return ((unsigned)v >> 6) & 1;
}

static __inline bool Stage0UVSets(PC_SHADER_MATERIAL_FILTER_VIEW *f, int n) {
    return f->stage != 0 ? false : ((int)f->desc->bits.uvsets >= n);
}

/* Adds the definitions a shader of the filter view needs: the shader model, the vertex
 * transform, which layers and surface kinds the description has and how they combine, the
 * lighting, reflection and refraction, and the outputs. (The UV sets a layer uses are noted as
 * they go, and defined at the end.) */
// FUNCTION: BIONICLE 0x58e9f0
void ShaderCompilerBase::Configure(PC_SHADER_MATERIAL_FILTER_VIEW *filter, ShaderCompilerDictionary *definitions) {
    NUSHADERMTLDESC *desc = filter->desc;
    bool uvused[4] = {false, false, false, false};
    const char *uvfunc[4] = {
        // STRING: BIONICLE 0x5f0528
        "FUNC_UVSET_0",
        // STRING: BIONICLE 0x5f0518
        "FUNC_UVSET_1",
        // STRING: BIONICLE 0x5f0508
        "FUNC_UVSET_2",
        // STRING: BIONICLE 0x5f04f8
        "FUNC_UVSET_3"};
    const char *uvvarying[4] = {
        // STRING: BIONICLE 0x5f04e8
        "varying_uvSet0",
        // STRING: BIONICLE 0x5f04d8
        "varying_uvSet1",
        // STRING: BIONICLE 0x5f04c8
        "varying_uvSet2",
        // STRING: BIONICLE 0x5f04b8
        "varying_uvSet3"};
    const char *combine[5] = {
        // STRING: BIONICLE 0x5f04b0
        "DISABLE",
        // STRING: BIONICLE 0x5f04a0
        "COMBINE_OVER",
        // STRING: BIONICLE 0x5f0494
        "COMBINE_ADD",
        // STRING: BIONICLE 0x5f0480
        "COMBINE_SUBTRACT",
        // STRING: BIONICLE 0x5f046c
        "COMBINE_MULTIPLY"};
    const char *digits[4] = {"0", "1", "2", "3"};
    int model = definitions->profile_a;
    char buf[0x50];
    bool env;

    if (4 == model) {
        definitions->AddDefinition(
            // STRING: BIONICLE 0x5f0450
            "VERTEX_SHADER_VERSION",
            // STRING: BIONICLE 0x5f0468
            "30", 0);
        definitions->AddDefinition(
            // STRING: BIONICLE 0x5f042c
            "PIXEL_SHADER_VERSION", "30", 0);
    } else if (model == 3) {
        definitions->AddDefinition("VERTEX_SHADER_VERSION",
            // STRING: BIONICLE 0x5f044c
            "21", 0);
        definitions->AddDefinition("PIXEL_SHADER_VERSION", "21", 0);
    } else if (model == 2) {
        definitions->AddDefinition("VERTEX_SHADER_VERSION",
            // STRING: BIONICLE 0x5f0448
            "20", 0);
        definitions->AddDefinition("PIXEL_SHADER_VERSION", "20", 0);
    } else if (model == 1) {
        definitions->AddDefinition("VERTEX_SHADER_VERSION",
            // STRING: BIONICLE 0x5f0444
            "11", 0);
        definitions->AddDefinition("PIXEL_SHADER_VERSION", "11", 0);
    } else {
        definitions->AddDefinition("VERTEX_SHADER_VERSION", "0", 0);
        definitions->AddDefinition("PIXEL_SHADER_VERSION", "0", 0);
    }
    definitions->AddDefinition(
        // STRING: BIONICLE 0x5f041c
        "BUILD_EFFECT", NULL, 0);
    if (Stage0Flag16(filter)) {
        definitions->AddDefinition("LEGO", NULL, 0);
    }

    /* The vertex transform. */
    if (Stage0Flag18(filter) && (filter->desc->bits.skin0 || filter->desc->bits.skin1) && !filter->desc->bits.skin_alt) {
        definitions->AddDefinition(
            // STRING: BIONICLE 0x5f03dc
            "FUNC_pipePosition",
            // STRING: BIONICLE 0x5f03f0
            "VERTEX_TRANSFORM_REFRACTED_GLASS_SKINNING", 0);
        definitions->AddDefinition(
            // STRING: BIONICLE 0x5f03ac
            "FUNC_computeNormal",
            // STRING: BIONICLE 0x5f03c0
            "VERTEX_TRANSFORM_SKINNING", 0);
        definitions->AddDefinition(
            // STRING: BIONICLE 0x5f0398
            "FUNC_computeTangent", "VERTEX_TRANSFORM_SKINNING", 0);
        if (NoVariantAndFlag(filter)) {
            definitions->AddDefinition(
                // STRING: BIONICLE 0x5f0310
                "FUNC_computeBitangent", "VERTEX_TRANSFORM_SKINNING", 0);
        }
    } else if (Stage0Flag18(filter)) {
        definitions->AddDefinition("FUNC_pipePosition",
            // STRING: BIONICLE 0x5f0374
            "VERTEX_TRANSFORM_REFRACTED_GLASS", 0);
    } else if (Stage0Flag9(filter)) {
        definitions->AddDefinition("FUNC_pipePosition",
            // STRING: BIONICLE 0x5f035c
            "VERTEX_TRANSFORM_WATER", 0);
    } else if (BitsPlain(filter->desc->bits)) {
        definitions->AddDefinition("FUNC_pipePosition",
            // STRING: BIONICLE 0x5f0350
            "VERTEX_RAW", 0);
    } else if ((filter->desc->bits.skin0 || filter->desc->bits.skin1) && !filter->desc->bits.skin_alt) {
        definitions->AddDefinition("FUNC_pipePosition", "VERTEX_TRANSFORM_SKINNING", 0);
        definitions->AddDefinition("FUNC_computeNormal", "VERTEX_TRANSFORM_SKINNING", 0);
        definitions->AddDefinition("FUNC_computeTangent", "VERTEX_TRANSFORM_SKINNING", 0);
        if (filter->HasNoVariantAndFlag()) {
            definitions->AddDefinition("FUNC_computeBitangent", "VERTEX_TRANSFORM_SKINNING", 0);
        }
    } else if (filter->HasVertexSkinAlt()) {
        definitions->AddDefinition("FUNC_pipePosition",
            // STRING: BIONICLE 0x5f0328
            "VERTEX_TRANSFORM_BLEND_ANIM_SKINNING", 0);
        definitions->AddDefinition("FUNC_computeNormal", "VERTEX_TRANSFORM_SKINNING", 0);
        definitions->AddDefinition("FUNC_computeTangent", "VERTEX_TRANSFORM_SKINNING", 0);
        if (filter->HasNoVariantAndFlag()) {
            definitions->AddDefinition("FUNC_computeBitangent", "VERTEX_TRANSFORM_SKINNING", 0);
        }
    }
    if (BitsF19(filter->desc->bits)) {
        definitions->AddDefinition(
            // STRING: BIONICLE 0x5f0300
            "VERTEX_GROUP", NULL, 0);
    }
    if (BitsF24(filter->desc->bits)) {
        definitions->AddDefinition(
            // STRING: BIONICLE 0x5f02dc
            "FUNC_WATERCOEF",
            // STRING: BIONICLE 0x5f02ec
            "WATERCOEF_AMPLITUDE", 1);
    }

    /* The surface. */
    if (Stage0Flag14(filter)) {
        uvused[*((unsigned char *)desc + 0xae) - 1] = true;
        definitions->AddDefinition(
            // STRING: BIONICLE 0x5f02a8
            "FUNC_fs_computeVTFNormal",
            // STRING: BIONICLE 0x5f02c4
            "VTF_SURFACE_NORMAL_MAP", 0);
        definitions->AddDefinition(
            // STRING: BIONICLE 0x5f0294
            "VTF_NORMAL_UVSET", uvvarying[*((unsigned char *)desc + 0xae) - 1], 1);
    }
    if (Stage0Flag1(filter)) {
        uvused[desc->unknown_0a9 - 1] = true;
        definitions->AddDefinition(
            // STRING: BIONICLE 0x5f026c
            "SURFACE_TYPE",
            // STRING: BIONICLE 0x5f027c
            "SURFACE_PARALLAX_MAP", 0);
        definitions->AddDefinition(
            // STRING: BIONICLE 0x5f025c
            "SURFACE_UVSET", uvvarying[desc->unknown_0a9 - 1], 1);
    } else if (Stage0Flag0(filter)) {
        uvused[desc->unknown_0a9 - 1] = true;
        definitions->AddDefinition("SURFACE_TYPE",
            // STRING: BIONICLE 0x5f0248
            "SURFACE_NORMAL_MAP", 0);
        definitions->AddDefinition("SURFACE_UVSET", uvvarying[desc->unknown_0a9 - 1], 1);
    } else {
        definitions->AddDefinition("SURFACE_TYPE",
            // STRING: BIONICLE 0x5f0238
            "SURFACE_SMOOTH", 0);
    }
    if (Stage0BitsF8(filter)) {
        definitions->AddDefinition(
            // STRING: BIONICLE 0x5f0228
            "LAYER0_COLORSET", "0", 0);
    }

    /* The layers. */
    if (filter->HasLayer(0)) {
        definitions->AddDefinition(
            // STRING: BIONICLE 0x5f0208
            "COMBINE_OP_0",
            // STRING: BIONICLE 0x5f0218
            "COMBINE_BASE", 0);
        if (filter->HasDiffuse(0)) {
            definitions->AddDefinition(
                // STRING: BIONICLE 0x5f01f8
                "LAYER0_UVSET", "varying_uvSet0", 1);
            uvused[0] = true;
        } else {
            definitions->AddDefinition(
                // STRING: BIONICLE 0x5f01e0
                "LAYER0_DIFFUSEENABLE", NULL, 0);
        }
    }
    if (filter->HasLayer(1) && model != 1) {
        definitions->AddDefinition(
            // STRING: BIONICLE 0x5f01d0
            "COMBINE_OP_1", combine[*((unsigned char *)desc + 0x44)], 1);
        if (Stage0UVSets(filter, 1)) {
            definitions->AddDefinition(
                // STRING: BIONICLE 0x5f01c0
                "LAYER1_ALPHA", NULL, 0);
            definitions->AddDefinition(
                // STRING: BIONICLE 0x5f019c
                "LAYER1_COLORSET",
                // STRING: BIONICLE 0x5f01ac
                "varying_colorSet1", 1);
        }
        if (filter->HasDiffuse(1)) {
            definitions->AddDefinition(
                // STRING: BIONICLE 0x5f018c
                "LAYER1_UVSET", uvvarying[*((unsigned char *)desc + 0xab) - 1], 1);
            uvused[*((unsigned char *)desc + 0xab) - 1] = true;
        } else {
            definitions->AddDefinition(
                // STRING: BIONICLE 0x5f0174
                "LAYER1_DIFFUSEENABLE", NULL, 0);
        }
    }
    if (filter->HasLayer(2) && model != 1) {
        definitions->AddDefinition(
            // STRING: BIONICLE 0x5f0164
            "COMBINE_OP_2", combine[*((unsigned char *)desc + 0x45)], 1);
        if (Stage0UVSets(filter, 2)) {
            definitions->AddDefinition(
                // STRING: BIONICLE 0x5f0154
                "LAYER2_ALPHA", NULL, 0);
            definitions->AddDefinition("LAYER1_COLORSET", "varying_colorSet1", 1);
        }
        if (filter->HasDiffuse(2)) {
            definitions->AddDefinition(
                // STRING: BIONICLE 0x5f0144
                "LAYER2_UVSET", uvvarying[*((unsigned char *)desc + 0xac) - 1], 1);
            uvused[*((unsigned char *)desc + 0xac) - 1] = true;
        } else {
            definitions->AddDefinition(
                // STRING: BIONICLE 0x5f012c
                "LAYER2_DIFFUSEENABLE", NULL, 0);
        }
    }
    if (filter->HasLayer(3) && model != 1) {
        definitions->AddDefinition(
            // STRING: BIONICLE 0x5f011c
            "COMBINE_OP_3", combine[*((unsigned char *)desc + 0x46)], 1);
        if (Stage0UVSets(filter, 3)) {
            definitions->AddDefinition(
                // STRING: BIONICLE 0x5f010c
                "LAYER3_ALPHA", NULL, 0);
            definitions->AddDefinition("LAYER1_COLORSET", "varying_colorSet1", 1);
        }
        if (filter->HasDiffuse(3)) {
            definitions->AddDefinition(
                // STRING: BIONICLE 0x5f00fc
                "LAYER3_UVSET", uvvarying[*((unsigned char *)desc + 0xad) - 1], 1);
            uvused[*((unsigned char *)desc + 0xad) - 1] = true;
        } else {
            definitions->AddDefinition(
                // STRING: BIONICLE 0x5f00e4
                "LAYER3_DIFFUSEENABLE", NULL, 0);
        }
    }

    /* The lighting and the specular. */
    if (filter->stage == 0 && !(filter->desc->flags & 0x1000)) {
        definitions->AddDefinition(
            // STRING: BIONICLE 0x5f00c0
            "LIGHTING_STAGE",
            // STRING: BIONICLE 0x5f00d0
            "LIGHTING_LAMBERT", 0);
    } else {
        definitions->AddDefinition("LIGHTING_STAGE", "DISABLE", 0);
    }
    definitions->AddDefinition(
        // STRING: BIONICLE 0x5f00a8
        "LIGHTING_LIGHTS_COUNT", "3", 0);
    if (Stage0Flag4(filter)) {
        uvused[0] = true;
        definitions->AddDefinition(
            // STRING: BIONICLE 0x5f0088
            "SPECULAR_STAGE",
            // STRING: BIONICLE 0x5f0098
            "SPECULAR_ANISO1", 0);
        definitions->AddDefinition(
            // STRING: BIONICLE 0x5f0078
            "SPECULAR_UVSET", "0", 0);
    } else if (Stage0Flag3(filter)) {
        definitions->AddDefinition("SPECULAR_STAGE",
            // STRING: BIONICLE 0x5f0068
            "SPECULAR_PHONG", 0);
    }

    /* The environment map. */
    env = false;
    if (Stage0Flag5(filter) && Stage0Flag17And(filter)) {
        env = true;
        definitions->AddDefinition(
            // STRING: BIONICLE 0x5f0048
            "ENVMAP_STAGE",
            // STRING: BIONICLE 0x5f0058
            "ENVMAP_SPHERE", 0);
    } else {
        if (Stage0Flag5(filter) || ((Stage0Flag16(filter) || Stage0Flag18(filter)) && model != 1)) {
            env = true;
            definitions->AddDefinition("ENVMAP_STAGE",
                // STRING: BIONICLE 0x5f003c
                "ENVMAP_CUBE", 0);
            if (Stage0Flag18(filter) && model != 1) {
                definitions->AddDefinition("SPECULAR_STAGE", "SPECULAR_PHONG", 0);
            }
        }
        if (Stage0Flag17(filter)) {
            env = true;
            definitions->AddDefinition("ENVMAP_STAGE",
                // STRING: BIONICLE 0x5f002c
                "PS2_SHINEMAP", 0);
        }
    }
    if (env || Stage0Flag3(filter)) {
        if (model != 1) {
            // STRING: BIONICLE 0x5f0018
            definitions->AddDefinition("REFLECTIVITY_STAGE", NULL, 0);
        }
        if (Stage0SpecularUV(filter)) {
            definitions->AddDefinition("SPECULAR_UVSET", uvvarying[*((unsigned char *)desc + 0xaa) - 1], 1);
            uvused[0] = true;
        } else {
            // STRING: BIONICLE 0x5f0000
            definitions->AddDefinition("SPECULAR_SPECULARENABLE", NULL, 0);
        }
    }
    if (env || Stage0Flag3(filter) || Stage0Flag10(filter)) {
        if (Flag2(filter->desc->fb)) {
            // STRING: BIONICLE 0x5efff0
            definitions->AddDefinition("FRESNEL_STAGE", NULL, 0);
        }
    }

    /* The refraction. */
    if (Stage0Flag10(filter)) {
        if (Stage0Flag9And(filter)) {
            definitions->AddDefinition(
                // STRING: BIONICLE 0x5effc8
                "REFRACTION_STAGE",
                // STRING: BIONICLE 0x5effdc
                "REFRACTION_WATER", 0);
        } else if (Stage0Flag18And(filter)) {
            definitions->AddDefinition("REFRACTION_STAGE",
                // STRING: BIONICLE 0x5effb4
                "REFRACTION_GLASS", 0);
        } else {
            definitions->AddDefinition("REFRACTION_STAGE",
                // STRING: BIONICLE 0x5effa0
                "REFRACTION_DEFAULT", 0);
        }
    } else if (filter->stage != 0) {
        // STRING: BIONICLE 0x5eff90
        definitions->AddDefinition("RENDER_WHITE", NULL, 0);
    }
    if (filter->desc->flags & 0x400000) {
        definitions->AddDefinition(
            // STRING: BIONICLE 0x5eff84
            "SHIELD_HACK", NULL, 0);
    }

    /* The UV sets the layers use, and what the passes write. */
    int i;
    i = 0;
    while (i < 4) {
        if (uvused[i]) {
            if (filter->desc->layer_tid[i] != -1) {
                definitions->AddDefinition(uvfunc[i],
                    // STRING: BIONICLE 0x5eff74
                    "UVSET_ANIMATION", 0);
            } else {
                definitions->AddDefinition(uvfunc[i],
                    // STRING: BIONICLE 0x5eff64
                    "UVSET_DEFAULT", 0);
            }
        }
        i++;
    }
    if (filter->unknown_10) {
        definitions->AddDefinition(
            // STRING: BIONICLE 0x5eff54
            "NORMAL_OUTPUT", "1", 1);
    }
    if (Stage0Flag19(filter)) {
        definitions->AddDefinition(
            // STRING: BIONICLE 0x5eff48
            "GLOW_OUTPUT", "1", 1);
    }
    if (filter->unknown_14) {
        definitions->AddDefinition(
            // STRING: BIONICLE 0x5eff38
            "MOTION_OUTPUT", "2", 1);
    }
    i = filter->unknown_18;
    if (i < 1) {
        i = 1;
    }
    definitions->AddDefinition(
        // STRING: BIONICLE 0x5eff24
        "RENDER_TARGET_COUNT", digits[i], 1);
    if (filter->unknown_14 && filter->stage == 0 && !(filter->desc->flags & 0x1000)) {
        definitions->AddDefinition(
            // STRING: BIONICLE 0x5eff0c
            "HACK_MOTION_VECTOR_NULL", NULL, 0);
    }
    definitions->AddDefinition("COLOR_FACTOR", "1.0", 1);
    definitions->AddDefinition(
        // STRING: BIONICLE 0x5efee0
        "BIONICLE_WARM_COLOR_HACK", NULL, 0);
    if (!BitsPlain(filter->desc->bits) && filter->stage == 0 && model != 1) {
        definitions->AddDefinition(
            // STRING: BIONICLE 0x5efebc
            "FOG_STAGE",
            // STRING: BIONICLE 0x5efec8
            "FOG_VERTEX_EXPONENTIAL2", 0);
    }
    if ((desc->unknown_100 & 8) || (desc->unknown_100 & 0x800000)) {
        definitions->AddDefinition(
            // STRING: BIONICLE 0x5efeac
            "PACKED_NORMAL", NULL, 0);
    }
    if ((desc->unknown_100 & 0x20) || (desc->unknown_100 & 0x1000000)) {
        definitions->AddDefinition(
            // STRING: BIONICLE 0x5efe9c
            "PACKED_TANGENT", NULL, 0);
    }
    if (desc->bits.flag7) {
        definitions->AddDefinition(
            // STRING: BIONICLE 0x5efe88
            "PACKED_BITANGENT", NULL, 0);
    }
    int pass = FilterPassBit(filter->flags);
    if (!pass) {
        return;
    }
    i = 0;
    if (i < 98) {
        do {
            if (pc_shader_semantics[i].flags & 4) {
                ShaderParameterDefault(desc, i, buf, 0x50);
                definitions->AddDefinition(pc_shader_semantics[i].name, buf, 1);
            }
            i++;
        } while (i < 98);
    }
    
}
