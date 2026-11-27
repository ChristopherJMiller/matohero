#include <stdio.h>
#include <string.h>

#include "numtl.h"
#include "shadercompiler.h"

/* The shader compiler (names after opensagadev/saga-pc's shader_compiler.cpp, written from
 * our own assembly). */

// FUNCTION: BIONICLE 0x58e260
ShaderCompilerBase::ShaderCompilerBase(VirtualStackAllocator &arena, bool owns, int mode) : unknown_04(owns), unknown_208(0), unknown_20c(0), dict(arena, mode), out(arena, 0x25000), stack(arena, owns ? 0x25800 : 0x14000), text(arena, owns ? 0x20000 : 0x5000) {
    save_dir[0] = 0;
}

// FUNCTION: BIONICLE 0x58e330
ShaderNode *ShaderCompilerBase::ParseFile(const char *data, int length, int offset, ShaderCompilerBufferAllocator *buffer, VirtualStackAllocator *arena) {
    ShaderNode *nodes;
    int i;

    if (length < 0) {
        length = (int)strlen(data);
    }
    buffer->length = 0;
    if (buffer->capacity < length + offset) {
        buffer->Resize(length + offset);
    }
    strncpy(buffer->buffer + offset, data, length);
    buffer->length = length + offset;
    memset(buffer->buffer, ' ', offset);
    for (i = 0; i < offset; i += 100) {
        buffer->buffer[i] = '\n';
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
    ShaderNode *nodes = ParseFile(data, length, 0x5000, &out, &stack);

    unknown_20c = (int)nodes;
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

    dict.ResetExpansionState();
    dict.arena_a.top = dict.arena_a.base;
    dict.program_count = 0;
    Configure(filter, &dict);
    dict.Expand((ShaderNode *)unknown_20c, NULL);
    text.length = 0;
    if (!unknown_04) {
        dict.EmitDeclarations(&text);
        start = 0x5000 - text.length;
        out.WriteBytes(start, text.buffer, text.length);
        buf = &out;
        if (buf->length > 0 && buf->buffer[buf->length - 1] != 0) {
            if (buf->capacity < buf->length + 1) {
                buf->Resize((buf->length * 3 + 3) / 2);
            }
            buf->buffer[buf->length] = 0;
            buf->length++;
        }
        result = out.buffer + start;
        count = out.length - start;
    } else {
        // STRING: BIONICLE 0x5efe70
        dict.AddDefinition("_SHADERBUILDER_DEBUG", NULL, 0);
        dict.BindOutputBuffer(&text);
        dict.Expand((ShaderNode *)unknown_20c, &text);
        buf = &text;
        if (buf->length > 0 && buf->buffer[buf->length - 1] != 0) {
            if (buf->capacity < buf->length + 1) {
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

/* The default value of a shader parameter, as HLSL text (these are the original's register
 * argument statics: written here as ordinary functions since Configure, their only caller, isn't
 * written yet, so they only match in what they do). */
// FUNCTION: BIONICLE 0x58e0d0
void ShaderFormatFloat(char *dst, float v) {
    // STRING: BIONICLE 0x5efe30
    sprintf(dst, "%f", v);
}

// FUNCTION: BIONICLE 0x58e0f0
void ShaderFormatFloat2(const float *v, char *dst) {
    // STRING: BIONICLE 0x5efe34
    sprintf(dst, "float2(%f, %f)", v[0], v[1]);
}

// FUNCTION: BIONICLE 0x58e120
void ShaderFormatColour3(int c, char *dst) {
    // STRING: BIONICLE 0x5efe44
    sprintf(dst, "float3(%f, %f, %f)", (float)(c & 0xff) * (1.0f / 255.0f), (float)((c >> 8) & 0xff) * (1.0f / 255.0f), (float)((c >> 16) & 0xff) * (1.0f / 255.0f));
}

// FUNCTION: BIONICLE 0x58e190
void ShaderFormatFloat4(char *dst, float a, float b, float c, float d) {
    // STRING: BIONICLE 0x5efe58
    sprintf(dst, "float4(%f, %f, %f, %f)", a, b, c, d);
}

// FUNCTION: BIONICLE 0x58e1d0
void ShaderFormatColour4(int c, char *dst) {
    sprintf(dst, "float4(%f, %f, %f, %f)", (float)(c & 0xff) * (1.0f / 255.0f), (float)((c >> 8) & 0xff) * (1.0f / 255.0f), (float)((c >> 16) & 0xff) * (1.0f / 255.0f), (float)((c >> 24) & 0xff) * (1.0f / 255.0f));
}

#define DESC_FLOAT(d, off) (*(float *)((unsigned char *)(d) + (off)))
#define DESC_INT(d, off) (*(int *)((unsigned char *)(d) + (off)))

/* Writes the default value of one of a description's shader parameters (by number). */
// FUNCTION: BIONICLE 0x58e5d0
void ShaderParameterDefault(NUSHADERMTLDESC *desc, int id, char *out, int unused) {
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
        ShaderFormatFloat2((const float *)((unsigned char *)desc + 0xe0), out);
        break;
    case 0x51:
        ShaderFormatFloat2((const float *)((unsigned char *)desc + 0xe8), out);
        break;
    case 0x52:
        ShaderFormatFloat2((const float *)((unsigned char *)desc + 0xf0), out);
        break;
    case 0x53:
        ShaderFormatFloat2((const float *)((unsigned char *)desc + 0xf8), out);
        break;
    }
}
