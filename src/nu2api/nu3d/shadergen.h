#ifndef SHADERGEN_H
#define SHADERGEN_H

#include "pcdisplay.h"

/* The PC build's built-in shader generator (nu3d/pc/shadergen.cpp; names ours, from the strings
 * and the assembly): writes the HLSL source of an effect for a PCEFFECTINFO's flags. The text
 * is in the string tables of shadergen_tables.cpp (one array per run of lines). */

/* PCEFFECTINFO::flags. */
enum {
    SHADERGEN_LIGHTING = 0x1,
    SHADERGEN_TEXTURES = 0x2,
    SHADERGEN_MRT = 0x4,
    SHADERGEN_HDR = 0x8,
    SHADERGEN_ALPHAFADE = 0x10,
    SHADERGEN_UVANIM = 0x20,
    SHADERGEN_ENVMAP = 0x40,
    SHADERGEN_BUMPMAP = 0x80,
    SHADERGEN_SKINNING = 0x100,
    SHADERGEN_ANIMBLEND = 0x200,
    SHADERGEN_SHADOWS = 0x400,
    SHADERGEN_LEGO = 0x800,
    SHADERGEN_SPECULAR = 0x1000,
    SHADERGEN_PIXELLIGHT = 0x2000,
    SHADERGEN_REFRACTION = 0x4000,
    SHADERGEN_WATER = 0x8000,
    SHADERGEN_ENVMAPLAYER = 0x10000,
    SHADERGEN_EMBM = 0x20000,
    SHADERGEN_REFRACTION2 = 0x100000
};

void ShaderGenAppendStrings(char *buf, const char **strings, unsigned int size);
void ShaderGenWriteHeader(char *buf, PCEFFECTINFO *info);
void ShaderGenAdaptDescriptor(PCEFFECTINFO *dst, PCEFFECTINFO *src);
char *ShaderGenAppendSemantic(const char *decl, int index, const char *comment);
void ShaderGenWriteVertexInput(PCEFFECTINFO *info, char *buf);
void ShaderGenWriteVertexOutput(PCEFFECTINFO *info, char *buf);
void ShaderGenWriteVertexShader(char *buf, PCEFFECTINFO *info);
void ShaderGenWritePixelShader(char *buf, PCEFFECTINFO *info);
void ShaderGenGenerate(char *buf, PCEFFECTINFO *info);
extern "C" int ShaderGenCompile(void *unused, const void *info, char *buffer, int size);
extern "C" int shader_model;

/* The text a generation pass builds in: the vertex input and output structs, and the line the
 * semantic helper makes. */
extern char shadergen_vertex_input[0x200];
extern char shadergen_vertex_output[0x200];
extern int shadergen_flags_b0;
extern int shadergen_flags_b4;
extern int shadergen_flags_b8;
extern int shadergen_flags_bc;
extern char shadergen_line[0x80];

extern const char *shadergen_strings_619e00[32];
extern const char *shadergen_strings_619e80[9];
extern const char *shadergen_strings_619ea4[1];
extern const char *shadergen_strings_619ea8[23];
extern const char *shadergen_strings_619f04[12];
extern const char *shadergen_strings_619f34[4];
extern const char *shadergen_strings_619f44[4];
extern const char *shadergen_strings_619f54[13];
extern const char *shadergen_strings_619f88[13];
extern const char *shadergen_strings_619fbc[8];
extern const char *shadergen_strings_619fdc[4];
extern const char *shadergen_strings_619fec[3];
extern const char *shadergen_strings_619ff8[4];
extern const char *shadergen_strings_61a008[4];
extern const char *shadergen_strings_61a018[5];
extern const char *shadergen_strings_61a02c[4];
extern const char *shadergen_strings_61a03c[5];
extern const char *shadergen_strings_61a050[4];
extern const char *shadergen_strings_61a060[3];
extern const char *shadergen_strings_61a06c[1];
extern const char *shadergen_strings_61a070[4];
extern const char *shadergen_strings_61a080[4];
extern const char *shadergen_strings_61a090[9];
extern const char *shadergen_strings_61a0b4[5];
extern const char *shadergen_strings_61a0c8[8];
extern const char *shadergen_strings_61a0e8[8];
extern const char *shadergen_strings_61a108[22];
extern const char *shadergen_strings_61a160[3];
extern const char *shadergen_strings_61a16c[9];
extern const char *shadergen_strings_61a190[17];
extern const char *shadergen_strings_61a1d4[11];
extern const char *shadergen_strings_61a200[11];
extern const char *shadergen_strings_61a22c[3];
extern const char *shadergen_strings_61a238[12];
extern const char *shadergen_strings_61a268[19];
extern const char *shadergen_strings_61a2b4[10];
extern const char *shadergen_strings_61a2dc[7];
extern const char *shadergen_strings_61a2f8[6];
extern const char *shadergen_strings_61a310[26];
extern const char *shadergen_strings_61a378[4];
extern const char *shadergen_strings_61a388[2];
extern const char *shadergen_strings_61a390[10];
extern const char *shadergen_strings_61a3b8[8];
extern const char *shadergen_strings_61a3d8[6];
extern const char *shadergen_strings_61a3f0[5];
extern const char *shadergen_strings_61a404[4];
extern const char *shadergen_strings_61a414[4];
extern const char *shadergen_strings_61a424[7];
extern const char *shadergen_strings_61a440[7];
extern const char *shadergen_strings_61a45c[7];
extern const char *shadergen_strings_61a478[7];
extern const char *shadergen_strings_61a494[4];
extern const char *shadergen_strings_61a4a4[8];
extern const char *shadergen_strings_61a4c4[10];
extern const char *shadergen_strings_61a4ec[14];
extern const char *shadergen_strings_61a524[1];
extern const char *shadergen_strings_61a528[1];
extern const char *shadergen_strings_61a52c[1];
extern const char *shadergen_strings_61a530[1];
extern const char *shadergen_strings_61a534[1];
#endif
