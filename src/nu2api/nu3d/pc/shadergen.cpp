#include <string.h>

extern "C" {
#include "nustring.h"
}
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
    if ((info->flags & 0x10000)) {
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
    if (!(info->flags & 0x40)) {
        if (((unsigned char *)&info->flags)[2] & 1) {
            for (i = 0; i < 12; i++) {
                NuStrCat(buf, (char *)shadergen_strings_619f04[i]);
                NuStrCat(buf, "\n");
            }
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
        NuStrCat(buf, (info->flags & 0x40000)
                          // STRING: BIONICLE 0x5ee960
                          ? "\tfloat  Index\t\t: TEXCOORD2;"
                          // STRING: BIONICLE 0x5ee944
                          : "\tfloat  Index\t\t: TEXCOORD1;");
        NuStrCat(buf, "\n");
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
        } else {
            // STRING: BIONICLE 0x5ef5a0
            NuStrCat(buf, "\t//\tApply plain diffuse colour\n");
            // STRING: BIONICLE 0x5ef578
            NuStrCat(buf, "\tpoutput.Color[0] = pinput.Color[0];");
        }
        NuStrCat(buf, "\n\n");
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
            ShaderGenAppendStrings(buf, (info->flags & SHADERGEN_EMBM) ? shadergen_strings_61a45c : shadergen_strings_61a424, 0x1c);
        } else {
            ShaderGenAppendStrings(buf, shadergen_strings_61a404, 0x10);
        }
    }
    if (info->flags & SHADERGEN_REFRACTION2) {
        if (info->flags & SHADERGEN_WATER) {
            ShaderGenAppendStrings(buf, (info->flags & SHADERGEN_EMBM) ? shadergen_strings_61a478 : shadergen_strings_61a440, 0x1c);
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

