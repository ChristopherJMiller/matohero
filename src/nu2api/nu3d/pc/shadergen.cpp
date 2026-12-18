#include <string.h>

extern "C" {
#include "nufile.h"
#include "numem.h"
#include "nustring.h"
}
#include "d3dx9_api.h"
#include "shadergen.h"

/* The PC build's shader generator (the PS2-style HLSL source of an effect, from a PCEFFECTINFO's
 * flags; PCEFFECT::Create asks for it when it has no compiled shader). Names ours. The text is
 * in shadergen_tables.cpp. */

/* The text of the vertex input and output structs (built before the header is written) and
 * what the generation passes note about the effect. */
// GLOBAL: BIONICLE 0x351f7b0
char shadergen_vertex_input[0x200];
// GLOBAL: BIONICLE 0x351f9b0
char shadergen_vertex_output[0x200];
// GLOBAL: BIONICLE 0x351fbb0
int shadergen_flags_b0;
// GLOBAL: BIONICLE 0x351fbb4
int shadergen_flags_b4;
// GLOBAL: BIONICLE 0x351fbb8
int shadergen_flags_b8;
// GLOBAL: BIONICLE 0x351fbbc
int shadergen_flags_bc;
// GLOBAL: BIONICLE 0x351fbc0
char shadergen_line[0x80];

/* Appends each of the strings and a newline (size is in bytes). */
// FUNCTION: BIONICLE 0x5898c0
void ShaderGenAppendStrings(char *buf, const char **strings, unsigned int size) {
    int i;
    int count = size >> 2;

    for (i = 0; i < count; i++) {
        NuStrCat(buf, (char *)strings[i]);
        // STRING: BIONICLE 0x5e0808
        NuStrCat(buf, "\n");
    }
}

/* The comment block at the top, with the flags that are set. */
// FUNCTION: BIONICLE 0x589910
void ShaderGenWriteHeader(char *buf, PCEFFECTINFO *info) {
    int i;

    // STRING: BIONICLE 0x5ee770
    NuStrCat(buf, "//   generated shader\n");
    if (info) {
        // STRING: BIONICLE 0x5ee764
        NuStrCat(buf, "//     \n");
        // STRING: BIONICLE 0x5ee754
        NuStrCat(buf, "//  Title:   ");
        NuStrCat(buf, info->name);
        // STRING: BIONICLE 0x5ee748
        NuStrCat(buf, "\n//       \n");
    }
    // STRING: BIONICLE 0x5ee730
    NuStrCat(buf, "\n\n//  Parameters..\n\n");
    if ((info->flags & 0x10)) {
        // STRING: BIONICLE 0x5ee720
        NuStrCat(buf, "// alpha fade\n");
    }
    if ((info->flags & 0x200)) {
        // STRING: BIONICLE 0x5ee70c
        NuStrCat(buf, "// anim blending\n");
    }
    if ((info->flags & 0x80)) {
        // STRING: BIONICLE 0x5ee700
        NuStrCat(buf, "// bumpmap\n");
    }
    if ((info->flags & 0x20000)) {
        // STRING: BIONICLE 0x5ee6f4
        NuStrCat(buf, "// embm\n");
    }
    if ((info->flags & 0x800)) {
        // STRING: BIONICLE 0x5ee6e8
        NuStrCat(buf, "// lego\n");
    }
    if ((info->flags & 0x40)) {
        // STRING: BIONICLE 0x5ee6d4
        NuStrCat(buf, "// environment map\n");
    }
    if ((info->flags >> 16) & 1) {
        // STRING: BIONICLE 0x5ee6b8
        NuStrCat(buf, "// environment map layer\n");
    }
    if ((info->flags & 0x8)) {
        // STRING: BIONICLE 0x5ee6b0
        NuStrCat(buf, "// hdr\n");
    }
    if ((info->flags & 0x1)) {
        // STRING: BIONICLE 0x5ee6a0
        NuStrCat(buf, "// lighting\n");
    }
    if ((info->flags & 0x4)) {
        // STRING: BIONICLE 0x5ee698
        NuStrCat(buf, "// mrt\n");
    }
    if ((info->flags & 0x400)) {
        // STRING: BIONICLE 0x5ee68c
        NuStrCat(buf, "// shadows\n");
    }
    if ((info->flags & 0x100)) {
        // STRING: BIONICLE 0x5ee67c
        NuStrCat(buf, "// skinning\n");
    }
    if ((info->flags & 0x2)) {
        // STRING: BIONICLE 0x5ee66c
        NuStrCat(buf, "// textures\n");
    }
    if ((info->flags & 0x1000)) {
        // STRING: BIONICLE 0x5ee65c
        NuStrCat(buf, "// specular\n");
    }
    if ((info->flags & 0x2000)) {
        // STRING: BIONICLE 0x5ee64c
        NuStrCat(buf, "// pixel light\n");
    }
    if ((info->flags & 0x4000)) {
        // STRING: BIONICLE 0x5ee63c
        NuStrCat(buf, "// refraction\n");
    }
    if ((info->flags & 0x100000)) {
        // STRING: BIONICLE 0x5ee62c
        NuStrCat(buf, "// refraction2\n");
    }
    if ((info->flags & 0x20)) {
        // STRING: BIONICLE 0x5ee620
        NuStrCat(buf, "// uv anim\n");
    }
    if ((info->flags & 0x8000)) {
        // STRING: BIONICLE 0x5ee614
        NuStrCat(buf, "// water\n");
    }
    // STRING: BIONICLE 0x5ee610
    NuStrCat(buf, "\n\n");
    for (i = 0; i < 32; i++) {
        NuStrCat(buf, (char *)shadergen_strings_619e00[i]);
        NuStrCat(buf, "\n");
    }
    if ((info->flags & 0x80)) {
        for (i = 0; i < 9; i++) {
            NuStrCat(buf, (char *)shadergen_strings_619e80[i]);
            NuStrCat(buf, "\n");
        }
    }
    if ((info->flags & 0x40) || (info->flags & 0x10000)) {
        for (i = 0; i < 12; i++) {
            NuStrCat(buf, (char *)shadergen_strings_619f04[i]);
            NuStrCat(buf, "\n");
        }
    }
    if ((info->flags & 0x20000)) {
        for (i = 0; i < 23; i++) {
            NuStrCat(buf, (char *)shadergen_strings_619ea8[i]);
            NuStrCat(buf, "\n");
        }
    }
    if ((info->flags & 0x1000)) {
        for (i = 0; i < 9; i++) {
            NuStrCat(buf, (char *)shadergen_strings_61a090[i]);
            NuStrCat(buf, "\n");
        }
    }
    if ((info->flags & 0x300)) {
        NuStrCat(buf, (char *)shadergen_strings_619ea4[0]);
        NuStrCat(buf, "\n");
    }
    if ((info->flags & 0x800)) {
        for (i = 0; i < 8; i++) {
            NuStrCat(buf, (char *)shadergen_strings_61a0c8[i]);
            NuStrCat(buf, "\n");
        }
        shadergen_flags_bc = 1;
    }
    if ((info->flags & 0x400)) {
        for (i = 0; i < 26; i++) {
            NuStrCat(buf, (char *)shadergen_strings_61a310[i]);
            NuStrCat(buf, "\n");
        }
        shadergen_flags_bc = 1;
    }
    if ((info->flags & 0x4000)) {
        for (i = 0; i < 8; i++) {
            NuStrCat(buf, (char *)shadergen_strings_61a4a4[i]);
            NuStrCat(buf, "\n");
        }
    }
    if ((info->flags & 0x100000)) {
        for (i = 0; i < 10; i++) {
            NuStrCat(buf, (char *)shadergen_strings_61a4c4[i]);
            NuStrCat(buf, "\n");
        }
    }
    if ((info->flags & 0x8000)) {
        for (i = 0; i < 14; i++) {
            NuStrCat(buf, (char *)shadergen_strings_61a4ec[i]);
            NuStrCat(buf, "\n");
        }
    }
    if ((info->flags & 0x41) || (info->flags & 0x12000)) {
        if ((info->flags & 0x800) || (!(info->flags & 0x80) && !(info->flags & 0x20000))) {
            for (i = 0; i < 13; i++) {
                NuStrCat(buf, (char *)shadergen_strings_619f54[i]);
                NuStrCat(buf, "\n");
            }
        }
        NuStrCat(buf, "\n\n");
    }
    if (((info->flags >> 10) | info->flags) & 0x40) {
        for (i = 0; i < 8; i++) {
            NuStrCat(buf, (char *)shadergen_strings_61a16c[i]);
            NuStrCat(buf, "\n");
        }
        NuStrCat(buf, "\n\n");
    }
    if (info->flags & SHADERGEN_MRT) {
        for (i = 0; i < 4; i++) {
            NuStrCat(buf, (char *)shadergen_strings_619f44[i]);
            NuStrCat(buf, "\n");
        }
    } else {
        for (i = 0; i < 4; i++) {
            NuStrCat(buf, (char *)shadergen_strings_619f34[i]);
            NuStrCat(buf, "\n");
        }
    }
    NuStrCat(buf, shadergen_vertex_input);
    NuStrCat(buf, "\n");
    NuStrCat(buf, shadergen_vertex_output);
    NuStrCat(buf, "\n");
}

/* Makes the flags an effect has fit the shader model. */
// FUNCTION: BIONICLE 0x589e60
void ShaderGenAdaptDescriptor(PCEFFECTINFO *dst, PCEFFECTINFO *src) {
    *dst = *src;
    if (src->flags & 0x200) {
        dst->flags |= 0x100;
    }
    if (src->flags & 0x20) {
        dst->flags |= 2;
    }
    if (src->flags & 0x40) {
        dst->flags &= ~2;
    }
    if (shader_model == 1) {
        dst->flags &= 0xffe9df73;
        return;
    }
    if (src->flags & 0x4000) {
        dst->flags = (dst->flags & 0xffffbfff) | 0x100000;
    }
    if (shader_model == 2) {
        dst->flags &= ~8;
    }
}

/* The declaration with its register number after it (the line is built in a shared buffer). */
// FUNCTION: BIONICLE 0x589ee0
char *ShaderGenAppendSemantic(const char *decl, int index, const char *comment) {
    int len;
    int extra;

    extra = 0;
    if (comment) {
        extra = NuStrLen((char *)comment);
    }
    len = NuStrLen((char *)decl);
    if (len < 0x7e - extra) {
        NuStrCpy(shadergen_line, (char *)decl);
        shadergen_line[len] = (char)(index + '0');
        shadergen_line[len + 1] = 0;
        // STRING: BIONICLE 0x5ee8c4
        NuStrCat(shadergen_line, ";  //");
        if (comment) {
            NuStrCat(shadergen_line, (char *)comment);
        }
        NuStrCat(shadergen_line, "\n");
    }
    return shadergen_line;
}

/* The vertex shader's input struct. */
// FUNCTION: BIONICLE 0x589f80
void ShaderGenWriteVertexInput(PCEFFECTINFO *info, char *buf) {
    // STRING: BIONICLE 0x5eea4c
    NuStrCpy(buf, "\nstruct VSIN_TC1\n");
    // STRING: BIONICLE 0x5eea48
    NuStrCat(buf, "{\n");
    // STRING: BIONICLE 0x5eea28
    NuStrCat(buf, "\tfloat4 Position\t\t: POSITION;");
    NuStrCat(buf, "\n");
    // STRING: BIONICLE 0x5eea0c
    NuStrCat(buf, "\tfloat4 Normal\t\t: NORMAL;");
    NuStrCat(buf, "\n");
    // STRING: BIONICLE 0x5ee9f0
    NuStrCat(buf, "\tfloat4 Diffuse\t\t: COLOR0;");
    NuStrCat(buf, "\n");
    // STRING: BIONICLE 0x5ee9d4
    NuStrCat(buf, "\tfloat2 UV0\t\t\t: TEXCOORD0;");
    NuStrCat(buf, "\n");
    if ((info->flags & 0x80) || (info->flags & 0x20000)) {
        if (info->flags & 0x40000) {
            // STRING: BIONICLE 0x5ee9b8
            NuStrCat(buf, "\tfloat2 UV1\t\t\t: TEXCOORD1;");
            NuStrCat(buf, "\n");
        }
        // STRING: BIONICLE 0x5ee99c
        NuStrCat(buf, "\tfloat3 Tangent\t\t: TANGENT;");
        NuStrCat(buf, "\n");
        if (info->flags & 0x80000) {
            // STRING: BIONICLE 0x5ee97c
            NuStrCat(buf, "\tfloat3 Binormal\t\t: BINORMAL;");
            NuStrCat(buf, "\n");
        }
    }
    if (info->flags & 0x8000) {
        if (info->flags & 0x40000) {
            // STRING: BIONICLE 0x5ee960
            NuStrCat(buf, "\tfloat  Index\t\t: TEXCOORD2;");
            NuStrCat(buf, "\n");
        } else {
            // STRING: BIONICLE 0x5ee944
            NuStrCat(buf, "\tfloat  Index\t\t: TEXCOORD1;");
            NuStrCat(buf, "\n");
        }
    }
    if ((info->flags & 0x100)) {
        // STRING: BIONICLE 0x5ee920
        NuStrCat(buf, "\tfloat2 Weights\t\t: BLENDWEIGHT0;");
        NuStrCat(buf, "\n");
        // STRING: BIONICLE 0x5ee8f8
        NuStrCat(buf, "\tfloat3 BlendIndices\t: BLENDINDICES0;");
        NuStrCat(buf, "\n");
    }
    if ((info->flags & 0x200)) {
        // STRING: BIONICLE 0x5ee8d0
        NuStrCat(buf, "\tfloat3 BlendOffsets0 : BLENDINDICES1;");
        NuStrCat(buf, "\n");
    }
    // STRING: BIONICLE 0x5ee8cc
    NuStrCat(buf, "};\n");
}

/* The same without a comment (the vertex output asks for it inline). */
static __forceinline char *ShaderGenAppendPlain(const char *decl, int index) {
    int len = NuStrLen((char *)decl);

    if (len < 0x7e) {
        NuStrCpy(shadergen_line, (char *)decl);
        shadergen_line[len] = (char)(index + '0');
        shadergen_line[len + 1] = 0;
        NuStrCat(shadergen_line, ";  //");
        NuStrCat(shadergen_line, "\n");
    }
    return shadergen_line;
}

/* The vertex output struct (and, with no buffer, what the effect's flags need of it: how many
 * interpolators there will be). Notes in the shared flags what the shaders after it must write. */
// FUNCTION: BIONICLE 0x58a100
int ShaderGenWriteVertexOutput(PCEFFECTINFO *info, char *buf) {
    int index;
    int uvs = 0;
    int lights = 0;
    int count = 0;
    int hdr = 0;
    int envmap = 0;
    int shadows = 0;
    int refraction = 0;
    int lego = 0;
    int specular = 0;
    int mrt = 0;
    int tangent = 0;
    int binormal = 0;
    int incident = 0;

    if (info->flags & SHADERGEN_LIGHTING) {
        shadergen_flags_b4 |= 1;
    }
    if (info->flags & SHADERGEN_TEXTURES) {
        uvs = 1;
        shadergen_flags_b8 = 1;
        count = 1;
    }
    if (info->flags & SHADERGEN_WATER) {
        uvs = 1;
        count = 1;
    }
    if ((info->flags & SHADERGEN_BUMPMAP) || (info->flags & SHADERGEN_EMBM)) {
        uvs = (info->flags & 0x40000) ? 2 : 1;
        shadergen_flags_b8 = 1;
        count = 1;
        lights = 0;
        shadergen_flags_b4 |= 3;
        if (info->flags & 0x81) {
            lights = 3;
        }
        if (info->flags & SHADERGEN_EMBM) {
            tangent = 1;
            binormal = (info->flags >> 19) & 1;
            incident = 1;
        }
    }
    if (info->flags & SHADERGEN_LEGO) {
        count += 2;
        lego = 1;
        shadergen_flags_b4 |= 3;
    }
    if (info->flags & SHADERGEN_SHADOWS) {
        shadows = 2;
        count += 2;
    }
    if (info->flags & (SHADERGEN_REFRACTION | SHADERGEN_REFRACTION2)) {
        refraction = 1;
        shadergen_flags_b4 |= 1;
        count++;
    }
    if (info->flags & SHADERGEN_SPECULAR) {
        shadergen_flags_b4 |= 3;
        specular = 1;
        count++;
    }
    if (info->flags & SHADERGEN_PIXELLIGHT) {
        shadergen_flags_b4 |= 3;
    }
    if (info->flags & SHADERGEN_MRT) {
        mrt = 1;
    }
    if (info->flags & SHADERGEN_HDR) {
        hdr = 1;
    }
    if (info->flags & SHADERGEN_ENVMAP) {
        uvs = 1;
        shadergen_flags_b8 = 1;
        envmap = 1;
        shadergen_flags_b4 |= 1;
    }
    if ((info->flags >> 16) & 1) {
        envmap = 1;
        shadergen_flags_b4 |= 1;
    }
    if (!buf) {
        return count + lights;
    }
    index = 0;

    // STRING: BIONICLE 0x5eed6c
    NuStrCpy(buf, "struct VSOUT\n");
    NuStrCat(buf, "{\n");
    // STRING: BIONICLE 0x5eed3c
    NuStrCat(buf, "\tfloat4 Position\t\t: POSITION;   // Proj vertex");
    NuStrCat(buf, "\n");
    if (!(info->flags & 0x50400) && (!(info->flags & 0x104000) || (info->flags & SHADERGEN_WATER))) {
        NuStrCat(buf, ShaderGenAppendSemantic(
                // STRING: BIONICLE 0x5eed18
                "\tfloat2 UV01\t\t\t: TEXCOORD", 0,
                // STRING: BIONICLE 0x5eed34
                " UV0"));
        index = 1;
    } else if (uvs) {
        NuStrCat(buf, ShaderGenAppendSemantic(
                // STRING: BIONICLE 0x5eecec
                "\tfloat4 UV01\t\t\t: TEXCOORD", 0,
                // STRING: BIONICLE 0x5eed08
                " UV0 and UV1"));
        index = 1;
    }
    if (envmap) {
        // STRING: BIONICLE 0x5eecd0
        NuStrCat(buf, ShaderGenAppendPlain("\tfloat2 UVemap\t\t: TEXCOORD", index));
        index++;
    }
    if (shadows >= 1) {
        // STRING: BIONICLE 0x5eecb0
        NuStrCat(buf, ShaderGenAppendPlain("\tfloat4 UVshadow1\t: TEXCOORD", index));
        index++;
    }
    if (shadows >= 2) {
        // STRING: BIONICLE 0x5eec90
        NuStrCat(buf, ShaderGenAppendPlain("\tfloat  UVshadow2\t: TEXCOORD", index));
        index++;
    }
    if (specular) {
        // STRING: BIONICLE 0x5eec74
        NuStrCat(buf, ShaderGenAppendPlain("\tfloat2 UVspec\t\t: TEXCOORD", index));
        index++;
    }
    if (refraction) {
        if (shader_model == 1) {
            // STRING: BIONICLE 0x5eec58
            NuStrCat(buf, ShaderGenAppendPlain("\tfloat2 UVglass\t\t: TEXCOORD", index));
        } else {
            // STRING: BIONICLE 0x5eec38
            NuStrCat(buf, ShaderGenAppendPlain("\tfloat3 UVglass2\t\t: TEXCOORD", index));
        }
        index++;
    }
    if (lego) {
        // STRING: BIONICLE 0x5eec1c
        NuStrCat(buf, ShaderGenAppendPlain("\tfloat3 View\t\t\t: TEXCOORD", index));
        index++;
        // STRING: BIONICLE 0x5eebfc
        NuStrCat(buf, ShaderGenAppendPlain("\tfloat3 LocalView\t: TEXCOORD", index));
        index++;
    }
    if (tangent) {
        NuStrCat(buf, ShaderGenAppendSemantic(
                // STRING: BIONICLE 0x5eebd4
                "\tfloat3 Tangent\t\t: TEXCOORD", index,
                // STRING: BIONICLE 0x5eebf0
                " Tangent"));
        index++;
    }
    if (binormal) {
        NuStrCat(buf, ShaderGenAppendSemantic(
                // STRING: BIONICLE 0x5eeba8
                "\tfloat3 Binormal\t\t: TEXCOORD", index,
                // STRING: BIONICLE 0x5eebc8
                " Binormal"));
        index++;
    }
    if (incident) {
        NuStrCat(buf, ShaderGenAppendSemantic(
                // STRING: BIONICLE 0x5eeb74
                "\tfloat3 Incident\t\t: TEXCOORD", index,
                // STRING: BIONICLE 0x5eeb94
                " EMBM view vector"));
        index++;
    }
    // STRING: BIONICLE 0x5eeb3c
    NuStrCat(buf, "\tfloat4 Color[1]\t\t: COLOR0;     // Backbuffer colour");
    NuStrCat(buf, "\n");
    if (lights >= 1) {
        NuStrCat(buf, ShaderGenAppendSemantic(
                // STRING: BIONICLE 0x5eeb18
                "\tfloat3 Light0\t\t: TEXCOORD", index,
                // STRING: BIONICLE 0x5eeb34
                " Light"));
        index++;
    }
    if (lights >= 2) {
        NuStrCat(buf, ShaderGenAppendSemantic(
                // STRING: BIONICLE 0x5eeafc
                "\tfloat3 Light1\t\t: TEXCOORD", index,
                " Light"));
        index++;
    }
    if (lights >= 3) {
        NuStrCat(buf, ShaderGenAppendSemantic(
                // STRING: BIONICLE 0x5eeae0
                "\tfloat3 Light2\t\t: TEXCOORD", index,
                " Light"));
        index++;
    }
    if (hdr) {
        NuStrCat(buf, ShaderGenAppendSemantic(
                // STRING: BIONICLE 0x5eeab8
                "\tfloat1 LightDist\t: TEXCOORD", index,
                // STRING: BIONICLE 0x5eead8
                " HDR"));
        index++;
    }
    if (shadergen_flags_b4 > 1 || mrt) {
        NuStrCat(buf, ShaderGenAppendSemantic(
                // STRING: BIONICLE 0x5eea8c
                "\tfloat4 Normal\t\t: TEXCOORD", index,
                // STRING: BIONICLE 0x5eeaa8
                " Normal | mrt"));
        index++;
    }
    // STRING: BIONICLE 0x5eea60
    NuStrCat(buf, "\tfloat1 Fog\t\t\t: FOG;   // Fog distance \n");
    NuStrCat(buf, "};\n");
    return index;
}

/* The vertex shader's body. */
// FUNCTION: BIONICLE 0x58a780
void ShaderGenWriteVertexShader(char *buf, PCEFFECTINFO *info) {
    int i;
    unsigned int flags;

    // STRING: BIONICLE 0x5ef388
    NuStrCat(buf, "void VertexShader(in VSIN_TC1 vinput, out VSOUT output)\n{\n\tVSIN_TC1 input = vinput;\n\n");
    if (info->flags & SHADERGEN_WATER) {
        NuStrCat(buf, (char *)shadergen_strings_61a524[0]);
        NuStrCat(buf, "\n");
    }
    if (info->flags & SHADERGEN_ANIMBLEND) {
        for (i = 0; i < 19; i++) {
            NuStrCat(buf, (char *)shadergen_strings_61a268[i]);
            NuStrCat(buf, "\n");
        }
    } else if (info->flags & SHADERGEN_SKINNING) {
        ShaderGenAppendStrings(buf, shadergen_strings_61a190, 0x44);
    } else {
        // STRING: BIONICLE 0x5ef36c
        NuStrCat(buf, "\t//\tWorld Transformation\n");
        // STRING: BIONICLE 0x5ef338
        NuStrCat(buf, "\tfloat4 worldPos = mul(input.Position, mtxWorld);");
        NuStrCat(buf, "\n\n");
    }
    // STRING: BIONICLE 0x5ef32c
    NuStrCat(buf, "\t//\tFog\n");
    // STRING: BIONICLE 0x5ef2e8
    NuStrCat(buf, "\tfloat4 FogPos = mul(worldPos, mtxView);\n output.Fog.x = FogPos.w;\n");
    NuStrCat(buf, "\n\n");
    if (shadergen_flags_b4 & 1) {
        flags = info->flags;
        if (flags & SHADERGEN_ANIMBLEND) {
            ShaderGenAppendStrings(buf, shadergen_strings_61a2b4, 0x28);
            if (info->flags & SHADERGEN_BUMPMAP) {
                // STRING: BIONICLE 0x5ef2d0
                NuStrCat(buf, "\t//\tCopy tangent\n");
                // STRING: BIONICLE 0x5ef2b0
                NuStrCat(buf, "\tfloat3 Tan = input.Tangent;");
                NuStrCat(buf, "\n\n");
                if (info->flags & 0x80000) {
                    // STRING: BIONICLE 0x5ef29c
                    NuStrCat(buf, "\t//\tCopy binormal\n");
                    // STRING: BIONICLE 0x5ef27c
                    NuStrCat(buf, "\tfloat3 Bin = input.Binormal;");
                    NuStrCat(buf, "\n\n");
                } else {
                    // STRING: BIONICLE 0x5ef264
                    NuStrCat(buf, "\t//\tGenerate binormal\n");
                    // STRING: BIONICLE 0x5ef230
                    NuStrCat(buf, "\tfloat3 Bin = cross(input.Tangent, input.Normal);");
                    NuStrCat(buf, "\n\n");
                }
            }
        } else if (flags & SHADERGEN_SKINNING) {
            ShaderGenAppendStrings(buf, shadergen_strings_61a1d4, 0x2c);
            if ((info->flags & SHADERGEN_BUMPMAP) || (info->flags & SHADERGEN_EMBM)) {
                ShaderGenAppendStrings(buf, shadergen_strings_61a200, 0x2c);
                if (info->flags & 0x80000) {
                    ShaderGenAppendStrings(buf, shadergen_strings_61a238, 0x2c);
                } else {
                    ShaderGenAppendStrings(buf, shadergen_strings_61a22c, 0xc);
                }
            }
        } else {
            if ((flags & SHADERGEN_WATER) && !(flags & 0x21000)) {
                // STRING: BIONICLE 0x5ef218
                NuStrCat(buf, "\t//\tNormal declaration\n");
                NuStrCat(buf, "\tfloat3 Normal;");
            } else {
                // STRING: BIONICLE 0x5ef1fc
                NuStrCat(buf, "\t//\tNormal transformation\n");
                // STRING: BIONICLE 0x5ef1b8
                NuStrCat(buf, "\tfloat3 Normal = normalize(mul(input.Normal, (float3x3)mtxWorld));");
            }
            if ((info->flags & SHADERGEN_BUMPMAP) || (info->flags & SHADERGEN_EMBM)) {
                // STRING: BIONICLE 0x5ef19c
                NuStrCat(buf, "\n\n\t//\tUnskinned tangent\n");
                // STRING: BIONICLE 0x5ef158
                NuStrCat(buf, "\tfloat3 Tan = normalize(mul(input.Tangent, (float3x3)mtxWorld));\n");
                flags = info->flags;
                if (flags & 0x80000) {
                    // STRING: BIONICLE 0x5ef110
                    NuStrCat(buf, "\tfloat3 Bin = normalize(mul(input.Binormal, (float3x3)mtxWorld));\n");
                } else if ((flags & SHADERGEN_LIGHTING) || !(flags & SHADERGEN_EMBM)) {
                    // STRING: BIONICLE 0x5ef0ec
                    NuStrCat(buf, "\tfloat3 Bin = cross(Tan, Normal);\n");
                }
                NuStrCat(buf, "\n");
            }
        }
    }
    if (info->flags & SHADERGEN_EMBM) {
        if (info->flags & 0x80000) {
            ShaderGenAppendStrings(buf, shadergen_strings_61a018, 0x14);
        } else {
            ShaderGenAppendStrings(buf, shadergen_strings_61a008, 0x10);
        }
    }
    flags = info->flags;
    if ((flags & SHADERGEN_BUMPMAP) || ((flags & SHADERGEN_LIGHTING) && (flags & SHADERGEN_EMBM))) {
        for (i = 0; i < 4; i++) {
            NuStrCat(buf, (char *)shadergen_strings_61a02c[i]);
            NuStrCat(buf, "\n");
        }
    }
    flags = info->flags;
    if ((flags & SHADERGEN_BUMPMAP) || ((flags & SHADERGEN_LIGHTING) && (flags & SHADERGEN_EMBM))) {
        for (i = 0; i < 4; i++) {
            NuStrCat(buf, (char *)shadergen_strings_61a050[i]);
            NuStrCat(buf, "\n");
        }
    }
    // STRING: BIONICLE 0x5ef0cc
    NuStrCat(buf, "\t//\tProjection Transformation\n");
    // STRING: BIONICLE 0x5ef094
    NuStrCat(buf, "\toutput.Position = mul(worldPos, mtxViewProjection);");
    NuStrCat(buf, "\n\n");
    if (!(info->flags & 0x41) && !(info->flags & 0x12000)) {
        // STRING: BIONICLE 0x5ef080
        NuStrCat(buf, "\t//\tDiffuse colour\n");
        // STRING: BIONICLE 0x5ef05c
        NuStrCat(buf, "\toutput.Color[0] = input.Diffuse;");
        NuStrCat(buf, "\n\n");
    } else {
        // STRING: BIONICLE 0x5ef044
        NuStrCat(buf, "\t//\tMaterial colour\n");
        // STRING: BIONICLE 0x5ef020
        NuStrCat(buf, "\toutput.Color[0] = MaterialColor;");
        NuStrCat(buf, "\n\n");
    }
    if (info->flags & SHADERGEN_UVANIM) {
        // STRING: BIONICLE 0x5ef00c
        NuStrCat(buf, "\t//\tUV animation\n");
        // STRING: BIONICLE 0x5eefdc
        NuStrCat(buf, "\toutput.UV01.xy = input.UV0 + AlphaAnimUV.xy;");
        NuStrCat(buf, "\n\n");
    } else if (shadergen_flags_b8 && !(info->flags & SHADERGEN_WATER)) {
        // STRING: BIONICLE 0x5eefcc
        NuStrCat(buf, "\t//\tUV output\n");
        // STRING: BIONICLE 0x5eefac
        NuStrCat(buf, "\toutput.UV01.xy = input.UV0;\n");
        NuStrCat(buf, "\n");
        if (info->flags & 0x40000) {
            // STRING: BIONICLE 0x5eef9c
            NuStrCat(buf, "\t//\tUV1 output\n");
            // STRING: BIONICLE 0x5eef7c
            NuStrCat(buf, "\toutput.UV01.zw = input.UV1;\n");
            NuStrCat(buf, "\n");
        }
    }
    if (info->flags & SHADERGEN_ALPHAFADE) {
        // STRING: BIONICLE 0x5eef6c
        NuStrCat(buf, "\t//\tAlpha fade\n");
        // STRING: BIONICLE 0x5eef44
        NuStrCat(buf, "\toutput.Color[0].w *= AlphaAnimUV.w;");
        NuStrCat(buf, "\n\n");
    }
    if (info->flags & SHADERGEN_MRT) {
        NuStrCat(buf, "\t//\tMrt\n");
        // STRING: BIONICLE 0x5eeec0
        NuStrCat(buf, "\tif((worldPos.y + fFloorLevelY) > 0.0f)\n\t\toutput.Normal.w = 0.0f;\n\telse\n\t\toutput.Normal.w = -(worldPos + fFloorLevelY);");
        NuStrCat(buf, "\n\n");
    } else if (shadergen_flags_b4 > 1) {
        // STRING: BIONICLE 0x5eeea8
        NuStrCat(buf, "\t//\tSet Normal.w\n");
        // STRING: BIONICLE 0x5eee8c
        NuStrCat(buf, "\toutput.Normal.w = 0.0f;");
        NuStrCat(buf, "\n\n");
    }
    flags = info->flags;
    if (((flags & SHADERGEN_LIGHTING) && !(flags & SHADERGEN_BUMPMAP) && !(flags & SHADERGEN_EMBM)) ||
        (flags & SHADERGEN_ENVMAP) || (flags & SHADERGEN_ENVMAPLAYER)) {
        for (i = 0; i < 4; i++) {
            NuStrCat(buf, (char *)shadergen_strings_61a070[i]);
            NuStrCat(buf, "\n");
        }
    }
    if (info->flags & SHADERGEN_LEGO) {
        for (i = 0; i < 8; i++) {
            NuStrCat(buf, (char *)shadergen_strings_61a0e8[i]);
            NuStrCat(buf, "\n");
        }
    }
    if ((info->flags & SHADERGEN_ENVMAP) || (info->flags & SHADERGEN_ENVMAPLAYER)) {
        // STRING: BIONICLE 0x5eee70
        NuStrCat(buf, "\t//\tEnvmap reflection uv\n");
        // STRING: BIONICLE 0x5eee28
        NuStrCat(buf, "\toutput.UVemap = ComputeEnvMapVector(worldPos, Normal, CameraPosition);");
        NuStrCat(buf, "\n\n");
    }
    if (info->flags & SHADERGEN_SPECULAR) {
        NuStrCat(buf, (char *)shadergen_strings_61a06c[0]);
        NuStrCat(buf, "\n");
    }
    if (info->flags & SHADERGEN_SHADOWS) {
        for (i = 0; i < 7; i++) {
            NuStrCat(buf, (char *)shadergen_strings_61a2dc[i]);
            NuStrCat(buf, "\n");
        }
    }
    if (info->flags & SHADERGEN_WATER) {
        NuStrCat(buf, (char *)shadergen_strings_61a528[0]);
        NuStrCat(buf, "\n");
        if (info->flags & 0x40000) {
            ShaderGenAppendStrings(buf, shadergen_strings_61a52c, 4);
        }
        if (info->flags & SHADERGEN_REFRACTION) {
            ShaderGenAppendStrings(buf, shadergen_strings_61a3d8, 0x18);
        }
        if (info->flags & SHADERGEN_REFRACTION2) {
            ShaderGenAppendStrings(buf, shadergen_strings_61a3f0, 0x14);
        }
    } else {
        if (info->flags & SHADERGEN_REFRACTION) {
            ShaderGenAppendStrings(buf, shadergen_strings_61a390, 0x28);
        }
        if (info->flags & SHADERGEN_REFRACTION2) {
            ShaderGenAppendStrings(buf, shadergen_strings_61a3b8, 0x20);
        }
    }
    if (info->flags & SHADERGEN_HDR) {
        // STRING: BIONICLE 0x5eee1c
        NuStrCat(buf, "\t//\thdr\n");
        // STRING: BIONICLE 0x5eede0
        NuStrCat(buf, "\toutput.LightDist = length(worldPos.xyz - hdrLight1.xyz);");
        NuStrCat(buf, "\n\n");
    }
    if (shadergen_flags_b4 & 2) {
        // STRING: BIONICLE 0x5eedd4
        NuStrCat(buf, "\t//\tNormal\n");
        // STRING: BIONICLE 0x5eedb4
        NuStrCat(buf, "\toutput.Normal.xyz = Normal;");
        NuStrCat(buf, "\n");
    }
    if (shadergen_flags_b4 < 2 && (info->flags & SHADERGEN_MRT)) {
        // STRING: BIONICLE 0x5eed9c
        NuStrCat(buf, "\t//\tZero Normal.xyz\n");
        // STRING: BIONICLE 0x5eed80
        NuStrCat(buf, "\toutput.Normal.xyz = 0.0f;");
        NuStrCat(buf, "\n");
    }
    // STRING: BIONICLE 0x5eed7c
    NuStrCat(buf, "}\n\n");
}

/* The pixel shader's body. */
// FUNCTION: BIONICLE 0x58ae20
void ShaderGenWritePixelShader(char *buf, PCEFFECTINFO *info) {
    int i;
    int water;

    // STRING: BIONICLE 0x5ef6b0
    NuStrCat(buf, "PSOUT PixelShader(in VSOUT pinput)\n{\n\tPSOUT poutput;\n");
    NuStrCat(buf, "\n");
    water = (info->flags >> 15) & 1;
    if (water && !(info->flags & 0x104000)) {
        // STRING: BIONICLE 0x5ef69c
        NuStrCat(buf, "\t//\tTexture pixel\n");
        // STRING: BIONICLE 0x5ef650
        NuStrCat(buf, "\tfloat2 wuv = pinput.UV01.xy;\n\tpoutput.Color[0] = tex2D(samplerWater, wuv);");
        NuStrCat(buf, "\n\n");
    } else if (!((info->flags & 0x104000) && water)) {
        if (info->flags & SHADERGEN_TEXTURES) {
            // STRING: BIONICLE 0x5ef634
            NuStrCat(buf, "\t//\tApply diffuse texture\n");
            // STRING: BIONICLE 0x5ef5c0
            NuStrCat(buf, "\tfloat2 duv = pinput.UV01.xy;\n\tpoutput.Color[0] = saturate((tex2D(samplerDiffuse, duv) * pinput.Color[0]) * 2.0f);");
            NuStrCat(buf, "\n\n");
        } else {
            // STRING: BIONICLE 0x5ef5a0
            NuStrCat(buf, "\t//\tApply plain diffuse colour\n");
            // STRING: BIONICLE 0x5ef578
            NuStrCat(buf, "\tpoutput.Color[0] = pinput.Color[0];");
            NuStrCat(buf, "\n\n");
        }
    }
    if (info->flags & SHADERGEN_MRT) {
        // STRING: BIONICLE 0x5eef38
        NuStrCat(buf, "\t//\tMrt\n");
        // STRING: BIONICLE 0x5ef550
        NuStrCat(buf, "\tpoutput.Color[1] = pinput.Normal.w;");
        NuStrCat(buf, "\n\n");
    }
    if ((info->flags & SHADERGEN_EMBM) || (info->flags & SHADERGEN_BUMPMAP)) {
        // STRING: BIONICLE 0x5ef538
        NuStrCat(buf, "\t//\tSample the bumpmap\n");
        if (info->flags & 0x40000) {
            // STRING: BIONICLE 0x5ef4b8
            NuStrCat(buf, "\tfloat2 buv = pinput.UV01.zw;\n\tfloat4 BumpPixel = tex2D(samplerBump, buv);\n\tBumpPixel.xyz = (BumpPixel.xyz - 0.5f) * 2.0f;\n\n");
        } else {
            // STRING: BIONICLE 0x5ef438
            NuStrCat(buf, "\tfloat2 buv = pinput.UV01.xy;\n\tfloat4 BumpPixel = tex2D(samplerBump, buv);\n\tBumpPixel.xyz = (BumpPixel.xyz - 0.5f) * 2.0f;\n\n");
        }
    }
    if ((info->flags & SHADERGEN_BUMPMAP) || ((info->flags & SHADERGEN_LIGHTING) && (info->flags & SHADERGEN_EMBM))) {
        for (i = 0; i < 8; i++) {
            NuStrCat(buf, (char *)shadergen_strings_619fbc[i]);
            NuStrCat(buf, "\n");
        }
    }
    if (info->flags & SHADERGEN_EMBM) {
        if (info->flags & 0x80000) {
            ShaderGenAppendStrings(buf, shadergen_strings_619fec, 0xc);
        } else {
            ShaderGenAppendStrings(buf, shadergen_strings_619fdc, 0x10);
        }
        for (i = 0; i < 4; i++) {
            NuStrCat(buf, (char *)shadergen_strings_619ff8[i]);
            NuStrCat(buf, "\n");
        }
        if (!(info->flags & SHADERGEN_WATER)) {
            ShaderGenAppendStrings(buf, shadergen_strings_61a494, 0x10);
        }
    }
    if (info->flags & SHADERGEN_SHADOWS) {
        for (i = 0; i < 6; i++) {
            NuStrCat(buf, (char *)shadergen_strings_61a2f8[i]);
            NuStrCat(buf, "\n");
        }
    }
    if (info->flags & SHADERGEN_LEGO) {
        for (i = 0; i < 22; i++) {
            NuStrCat(buf, (char *)shadergen_strings_61a108[i]);
            NuStrCat(buf, "\n");
        }
    }
    if (info->flags & SHADERGEN_PIXELLIGHT) {
        for (i = 0; i < 3; i++) {
            NuStrCat(buf, (char *)shadergen_strings_61a160[i]);
            NuStrCat(buf, "\n");
        }
    }
    if (info->flags & SHADERGEN_REFRACTION) {
        if (info->flags & SHADERGEN_WATER) {
            if (info->flags & SHADERGEN_EMBM) {
                ShaderGenAppendStrings(buf, shadergen_strings_61a45c, 0x1c);
            } else {
                ShaderGenAppendStrings(buf, shadergen_strings_61a424, 0x1c);
            }
        } else {
            ShaderGenAppendStrings(buf, shadergen_strings_61a404, 0x10);
        }
    }
    if (info->flags & SHADERGEN_REFRACTION2) {
        if (info->flags & SHADERGEN_WATER) {
            if (info->flags & SHADERGEN_EMBM) {
                ShaderGenAppendStrings(buf, shadergen_strings_61a478, 0x1c);
            } else {
                ShaderGenAppendStrings(buf, shadergen_strings_61a440, 0x1c);
            }
        } else {
            ShaderGenAppendStrings(buf, shadergen_strings_61a414, 0x10);
        }
    }
    if (info->flags & SHADERGEN_ENVMAP) {
        for (i = 0; i < 4; i++) {
            NuStrCat(buf, (char *)shadergen_strings_61a378[i]);
            NuStrCat(buf, "\n");
        }
    } else if (info->flags & SHADERGEN_ENVMAPLAYER) {
        ShaderGenAppendStrings(buf, shadergen_strings_61a388, 8);
    }
    if (info->flags & SHADERGEN_SPECULAR) {
        for (i = 0; i < 3; i++) {
            NuStrCat(buf, (char *)shadergen_strings_61a060[i]);
            NuStrCat(buf, "\n");
        }
    }
    if (shadergen_flags_bc) {
        NuStrCat(buf, "\n");
        // STRING: BIONICLE 0x5ef3f8
        NuStrCat(buf, "\tpoutput.Color[0].xyz = saturate(poutput.Color[0].xyz * 2);");
        NuStrCat(buf, "\n");
    }
    if (info->flags & SHADERGEN_HDR) {
        for (i = 0; i < 5; i++) {
            NuStrCat(buf, (char *)shadergen_strings_61a0b4[i]);
            NuStrCat(buf, "\n");
        }
    }
    NuStrCat(buf, "\n");
    NuStrCat(buf, "");
    NuStrCat(buf, "\n");
    // STRING: BIONICLE 0x5ef3e0
    NuStrCat(buf, "\treturn(poutput);\n}\n\n");
}

/* The whole source of an effect: the adapted flags go through the passes that write the vertex
 * structs, then the header, the vertex shader, the pixel shader and the technique. */
// FUNCTION: BIONICLE 0x58b1c0
void ShaderGenGenerate(char *buf, PCEFFECTINFO *info) {
    PCEFFECTINFO adapted;

    shadergen_flags_b4 = 0;
    shadergen_flags_b8 = 0;
    shadergen_flags_bc = 0;
    buf[0] = 0;
    ShaderGenAdaptDescriptor(&adapted, info);
    ShaderGenWriteVertexOutput(&adapted, NULL);
    ShaderGenWriteVertexOutput(&adapted, NULL);
    ShaderGenWriteVertexInput(&adapted, shadergen_vertex_input);
    ShaderGenWriteVertexOutput(&adapted, shadergen_vertex_output);
    ShaderGenWriteHeader(buf, &adapted);
    ShaderGenWriteVertexShader(buf, &adapted);
    ShaderGenWritePixelShader(buf, &adapted);
    if (shader_model == 1) {
        NuStrCat(buf, (char *)shadergen_strings_61a534[0]);
    } else {
        NuStrCat(buf, (char *)shadergen_strings_61a530[0]);
    }
}


/* The source of an effect (to a file, when one is given), compiled: the code is copied to the
 * buffer and its size returned. */
// FUNCTION: BIONICLE 0x58b290
extern "C" int ShaderGenCompile(char *file, const void *info, char *buffer, int size) {
    char text[0x2000];
    char dir[0x100];
    char path[0x100];
    PCEFFECTINFO adapted;
    ID3DXEffectCompiler *compiler;
    ID3DXBuffer *code;
    NUFILE fh;
    int result;

    adapted = *(const PCEFFECTINFO *)info;
    adapted.flags |= shadergen_flags_b0;
    text[0] = 0;
    ShaderGenGenerate(text, &adapted);
    if (file != NULL) {
        NuFileGetCurrentDirectory(dir);
        NuStrLen(dir);
        NuFileSetCurrentDirectory("");
        // STRING: BIONICLE 0x5ef6e8
        if (strstr(file, ".fx") != NULL) {
            fh = NuFileOpen(file, NUFILE_WRITE);
        } else {
            NuStrCpy(path, path);
            NuStrCat(path, adapted.name);
            NuStrCat(path, ".fx");
            fh = NuFileOpen(path, NUFILE_WRITE);
        }
        NuFileSetCurrentDirectory(dir);
        NuFileWrite(fh, text, NuStrLen(text));
        NuFileClose(fh);
    }
    result = 0;
    if (buffer != NULL) {
        D3DXCreateBuffer(0x80, &code);
        D3DXCreateEffectCompiler(text, NuStrLen(text), NULL, NULL, 0, &compiler, NULL);
        compiler->CompileEffect(0x20, &code, NULL);
        compiler->Release();
        result = code->GetBufferSize();
        NuMemMove(buffer, code->GetBufferPointer(), result);
        code->Release();
    }
    return result;
}
