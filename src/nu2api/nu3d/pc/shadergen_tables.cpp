#include "shadergen.h"

/* The shader generator's text (the PS2-style HLSL source it writes, one line per string; the
 * loops in shadergen.cpp append a table and a newline for each string). */

// GLOBAL: BIONICLE 0x619e00
const char *shadergen_strings_619e00[32] = {
    // STRING: BIONICLE 0x5ee5d8
    "float4x4 mtxWorld                 : SEMANTIC_MTXWORLD;",
    // STRING: BIONICLE 0x5ee59c
    "float4 MaterialColor              : SEMANTIC_MATERIALCOLOR;",
    // STRING: BIONICLE 0x5ee560
    "float4 AlphaAnimUV                : SEMANTIC_ALPHAANIMUV;",
    // STRING: BIONICLE 0x5ee524
    "float4 BumpAnimUV                 : SEMANTIC_BUMPANIMUV;",
    // STRING: BIONICLE 0x5ee4e8
    "float  fFloorLevelY               : SEMANTIC_FLOORLEVELY;",
    // STRING: BIONICLE 0x5ee4b0
    "float3 hdrLight1                  : SEMANTIC_HDRLIGHT1;",
    // STRING: BIONICLE 0x5ee470
    "float1 hdrLight1Falloff           : SEMANTRIC_HDRLIGHTFALLOFF1;",
    // STRING: BIONICLE 0x5ee42c
    "float4 CameraPosition             : SEMANTIC_CAMERAPOSITION;",
    "",
    // STRING: BIONICLE 0x5ee3f4
    "shared matrix mtxView             : SEMANTIC_MTXVIEW;",
    // STRING: BIONICLE 0x5ee3b8
    "shared matrix mtxProjection       : SEMANTIC_MTXPROJECTION;",
    // STRING: BIONICLE 0x5ee378
    "shared float4x4 mtxViewProjection : SEMANTIC_MTXVIEWPROJECTION;",
    // STRING: BIONICLE 0x5ee33c
    "shared float4 AmbientColor        : SEMANTIC_AMBIENTCOLOR;",
    // STRING: BIONICLE 0x5ee300
    "shared float3 colorLight0         : SEMANTIC_COLORLIGHT0;",
    // STRING: BIONICLE 0x5ee2c4
    "shared float3 colorLight1         : SEMANTIC_COLORLIGHT1;",
    // STRING: BIONICLE 0x5ee288
    "shared float3 colorLight2         : SEMANTIC_COLORLIGHT2;",
    // STRING: BIONICLE 0x5ee250
    "shared float3 dirLight0           : SEMANTIC_DIRLIGHT0;",
    // STRING: BIONICLE 0x5ee218
    "shared float3 dirLight1           : SEMANTIC_DIRLIGHT1;",
    // STRING: BIONICLE 0x5ee1e0
    "shared float3 dirLight2           : SEMANTIC_DIRLIGHT2;",
    "",
    // STRING: BIONICLE 0x5ee1a0
    "texture textureDiffuse            : SEMANTIC_TEXTUREDIFFUSE;",
    "",
    // STRING: BIONICLE 0x5ee178
    "sampler samplerDiffuse =  sampler_state",
    // STRING: BIONICLE 0x5ee174
    "{",
    // STRING: BIONICLE 0x5ee154
    "\tTexture = <textureDiffuse>;",
    // STRING: BIONICLE 0x5ee13c
    "\tMinFilter = Linear;",
    // STRING: BIONICLE 0x5ee124
    "\tMagFilter = Linear;",
    // STRING: BIONICLE 0x5ee10c
    "\tMipFilter = Linear;",
    // STRING: BIONICLE 0x5ee0f8
    "\tAddressU  = WRAP;",
    // STRING: BIONICLE 0x5ee0e4
    "\tAddressV  = WRAP;",
    // STRING: BIONICLE 0x5ee0e0
    "};",
    "",
};

// GLOBAL: BIONICLE 0x619e80
const char *shadergen_strings_619e80[9] = {
    // STRING: BIONICLE 0x5ee0b4
    "texture textureBump : SEMANTIC_TEXTUREBUMP;",
    // STRING: BIONICLE 0x5ee08c
    "sampler samplerBump =  sampler_state",
    "{",
    // STRING: BIONICLE 0x5ee070
    "\tTexture = <textureBump>;",
    "\tMinFilter = Linear;",
    "\tMagFilter = Linear;",
    "\tMipFilter = Linear;",
    "};",
    "",
};

// GLOBAL: BIONICLE 0x619ea4
const char *shadergen_strings_619ea4[1] = {
    // STRING: BIONICLE 0x5ee038
    "float4x3 mtxSkinMatrix[16] : SEMANTIC_MTXSKINMATRIX;",
};

// GLOBAL: BIONICLE 0x619ea8
const char *shadergen_strings_619ea8[23] = {
    "texture textureBump : SEMANTIC_TEXTUREBUMP;",
    // STRING: BIONICLE 0x5ee014
    "sampler samplerBump = sampler_state",
    "{",
    "\tTexture = <textureBump>;",
    "\tMinFilter = Linear;",
    "\tMagFilter = Linear;",
    "\tMipFilter = Linear;",
    "\tAddressU  = WRAP;",
    "\tAddressV  = WRAP;",
    "};",
    "",
    // STRING: BIONICLE 0x5edfe4
    "texture textureEnv : SEMANTIC_TEXTUREENVCUBE;",
    // STRING: BIONICLE 0x5edfbc
    "samplerCUBE samplerEnv = sampler_state",
    "{",
    // STRING: BIONICLE 0x5edfa0
    "\tTexture = <textureEnv>;",
    "\tMinFilter = Linear;",
    "\tMagFilter = Linear;",
    "\tMipFilter = Linear;",
    // STRING: BIONICLE 0x5edf8c
    "\tAddressU = CLAMP;",
    // STRING: BIONICLE 0x5edf78
    "\tAddressV = CLAMP;",
    // STRING: BIONICLE 0x5edf64
    "\tAddressW = CLAMP;",
    "};",
    "",
};

// GLOBAL: BIONICLE 0x619f04
const char *shadergen_strings_619f04[12] = {
    // STRING: BIONICLE 0x5edf28
    "texture textureBackBuffer : SEMANTIC_TEXTURE_ENVBACKBUFFER;",
    "",
    // STRING: BIONICLE 0x5edef8
    "float4x4 mtxEnvMtx : SEMANTIC_MTXENVIRONMENT;",
    // STRING: BIONICLE 0x5edeb8
    "float EnviromentMapStrenth : SEMANTIC_ENVIROMENTMAPSTRENGTH;",
    "",
    // STRING: BIONICLE 0x5ede8c
    "sampler samplerBackBuffer =  sampler_state",
    "{",
    // STRING: BIONICLE 0x5ede6c
    "\tTexture = <textureBackBuffer>;",
    "\tAddressU  = WRAP;",
    "\tAddressV  = WRAP;",
    "};",
    "",
};

// GLOBAL: BIONICLE 0x619f34
const char *shadergen_strings_619f34[4] = {
    // STRING: BIONICLE 0x5ede5c
    "struct PSOUT",
    "{",
    // STRING: BIONICLE 0x5ede28
    "\tfloat4 Color[1]\t: COLOR0; // Backbuffer colour.",
    "};",
};

// GLOBAL: BIONICLE 0x619f44
const char *shadergen_strings_619f44[4] = {
    "struct PSOUT",
    "{",
    // STRING: BIONICLE 0x5eddec
    "\tfloat4 Color[2]\t: COLOR; // Backbuffer colour, MRT colour.",
    "};",
};

// GLOBAL: BIONICLE 0x619f54
const char *shadergen_strings_619f54[13] = {
    // STRING: BIONICLE 0x5eddc0
    "float3 Compute3DiffuseLights(float3 Normal)",
    "{",
    // STRING: BIONICLE 0x5edd80
    "\t// diffuse term for: 3 directional lights + 3 colors + ambient",
    "\t",
    // STRING: BIONICLE 0x5edd68
    "\tfloat3 Lighting;",
    "\t",
    // STRING: BIONICLE 0x5edd20
    "\tLighting.xyz  = max(0, dot(dirLight0.xyz, Normal)) * colorLight0.xyz;",
    // STRING: BIONICLE 0x5edcd8
    "\tLighting.xyz += max(0, dot(dirLight1.xyz, Normal)) * colorLight1.xyz;",
    // STRING: BIONICLE 0x5edc90
    "\tLighting.xyz += max(0, dot(dirLight2.xyz, Normal)) * colorLight2.xyz;",
    // STRING: BIONICLE 0x5edc6c
    "\tLighting.xyz += AmbientColor.xyz;",
    "\t",
    // STRING: BIONICLE 0x5edc58
    "\treturn Lighting;",
    "}",
};

// GLOBAL: BIONICLE 0x619f88
const char *shadergen_strings_619f88[13] = {
    // STRING: BIONICLE 0x5edc2c
    "\t// Apply per pixel lighting from 1 light",
    "\tfloat3 Lighting;",
    // STRING: BIONICLE 0x5edbe0
    "\tLighting  = max(0, dot(pinput.Light0, BumpPixel.xyz)) * colorLight0.xyz;",
    // STRING: BIONICLE 0x5edbbc
    "\tLighting += AmbientColor.xyz;",
    // STRING: BIONICLE 0x5edb98
    "\tpoutput.Color[0].xyz *= Lighting;",
    "\t",
    // STRING: BIONICLE 0x5edb6c
    "\t// Apply per pixel lighting from 2 lights",
    "\tfloat3 Lighting;",
    "\tLighting  = max(0, dot(pinput.Light0, BumpPixel.xyz)) * colorLight0.xyz;",
    // STRING: BIONICLE 0x5edb20
    "\tLighting += max(0, dot(pinput.Light1, BumpPixel.xyz)) * colorLight1.xyz;",
    "\tLighting += AmbientColor.xyz;",
    "\tpoutput.Color[0].xyz *= Lighting;",
    "\t",
};

// GLOBAL: BIONICLE 0x619fbc
const char *shadergen_strings_619fbc[8] = {
    // STRING: BIONICLE 0x5edaf0
    "\t// Apply per pixel lighting from 3 lights",
    "\tfloat3 Lighting;",
    // STRING: BIONICLE 0x5eda98
    "\tLighting  = max(0, dot(normalize(pinput.Light0), BumpPixel.xyz)) * colorLight0.xyz;",
    // STRING: BIONICLE 0x5eda40
    "\tLighting += max(0, dot(normalize(pinput.Light1), BumpPixel.xyz)) * colorLight1.xyz;",
    // STRING: BIONICLE 0x5ed9e8
    "\tLighting += max(0, dot(normalize(pinput.Light2), BumpPixel.xyz)) * colorLight2.xyz;",
    "\tLighting += AmbientColor.xyz;",
    "\tpoutput.Color[0].xyz *= Lighting;",
    "\t",
};

// GLOBAL: BIONICLE 0x619fdc
const char *shadergen_strings_619fdc[4] = {
    // STRING: BIONICLE 0x5ed9c8
    "\t// Modulate surface normal",
    // STRING: BIONICLE 0x5ed988
    "\tfloat3 Binormal = cross(pinput.Tangent, pinput.Normal.xyz);",
    // STRING: BIONICLE 0x5ed920
    "\tfloat3 N = pinput.Normal.xyz * BumpPixel.z + pinput.Tangent * BumpPixel.x + Binormal * BumpPixel.y;",
    "",
};

// GLOBAL: BIONICLE 0x619fec
const char *shadergen_strings_619fec[3] = {
    "\t// Modulate surface normal",
    // STRING: BIONICLE 0x5ed8b0
    "\tfloat3 N = pinput.Normal.xyz * BumpPixel.z + pinput.Tangent * BumpPixel.x + pinput.Binormal * BumpPixel.y;",
    "",
};

// GLOBAL: BIONICLE 0x619ff8
const char *shadergen_strings_619ff8[4] = {
    // STRING: BIONICLE 0x5ed880
    "\t// Calculate environment map contribution",
    // STRING: BIONICLE 0x5ed84c
    "\tfloat3 Reflection = -reflect(pinput.Incident, N);",
    // STRING: BIONICLE 0x5ed81c
    "\tfloat4 embm = texCUBE(samplerEnv, Reflection);",
    "\t",
};

// GLOBAL: BIONICLE 0x61a008
const char *shadergen_strings_61a008[4] = {
    // STRING: BIONICLE 0x5ed7f4
    "\t//\tOutput tangent and incident vector",
    // STRING: BIONICLE 0x5ed7dc
    "\toutput.Tangent = Tan;",
    // STRING: BIONICLE 0x5ed798
    "\toutput.Incident = normalize(CameraPosition.xyz - worldPos.xyz);",
    "\t",
};

// GLOBAL: BIONICLE 0x61a018
const char *shadergen_strings_61a018[5] = {
    // STRING: BIONICLE 0x5ed768
    "\t//\tOutput tangent binormal and incident vector",
    "\toutput.Tangent = Tan;",
    // STRING: BIONICLE 0x5ed750
    "\toutput.Binormal = Bin;",
    "\toutput.Incident = normalize(CameraPosition.xyz - worldPos.xyz);",
    "\t",
};

// GLOBAL: BIONICLE 0x61a02c
const char *shadergen_strings_61a02c[4] = {
    // STRING: BIONICLE 0x5ed734
    "\t//\tTangent space matrix",
    // STRING: BIONICLE 0x5ed704
    "\tfloat3x3 matT = float3x3(Tan, Bin, Normal);",
    // STRING: BIONICLE 0x5ed6e8
    "\tmatT = transpose(matT);",
    "\t",
};

// GLOBAL: BIONICLE 0x61a03c
const char *shadergen_strings_61a03c[5] = {
    // STRING: BIONICLE 0x5ed6c0
    "\toutput.Light0 = mul(dirLight0, matT);",
    "\t",
    "\toutput.Light0 = mul(dirLight0, matT);",
    // STRING: BIONICLE 0x5ed698
    "\toutput.Light1 = mul(dirLight1, matT);",
    "\t",
};

// GLOBAL: BIONICLE 0x61a050
const char *shadergen_strings_61a050[4] = {
    "\toutput.Light0 = mul(dirLight0, matT);",
    "\toutput.Light1 = mul(dirLight1, matT);",
    // STRING: BIONICLE 0x5ed670
    "\toutput.Light2 = mul(dirLight2, matT);",
    "\t",
};

// GLOBAL: BIONICLE 0x61a060
const char *shadergen_strings_61a060[3] = {
    // STRING: BIONICLE 0x5ed610
    "\tfloat4 spec = saturate((tex2D(samplerSpecular, pinput.UVspec.xy) * SpecularStrength) * 2.0f);",
    // STRING: BIONICLE 0x5ed5e8
    "\tpoutput.Color[0].xyz += spec.xyz;",
    "\t",
};

// GLOBAL: BIONICLE 0x61a06c
const char *shadergen_strings_61a06c[1] = {
    // STRING: BIONICLE 0x5ed598
    "\toutput.UVspec.xy = mul( Normal, mtxSpecularMatrix);\toutput.UVspec.xy += 0.5f;\t",
};

// GLOBAL: BIONICLE 0x61a070
const char *shadergen_strings_61a070[4] = {
    // STRING: BIONICLE 0x5ed584
    "\t// vertex lighting",
    // STRING: BIONICLE 0x5ed54c
    "\toutput.Color[0].xyz *= Compute3DiffuseLights(Normal);",
    // STRING: BIONICLE 0x5ed524
    "\toutput.Color[0].w = input.Diffuse.w;",
    "\t",
};

// GLOBAL: BIONICLE 0x61a080
const char *shadergen_strings_61a080[4] = {
    // STRING: BIONICLE 0x5ed518
    "\t// fresnel",
    // STRING: BIONICLE 0x5ed4e4
    "\tfloat3 I = normalize(worldPos - CameraPosition);",
    // STRING: BIONICLE 0x5ed478
    "\toutput.ReflectionFactor = min(fresnelBias + fresnelScale * pow(1 + dot(I, Normal), fresnelPower), 0.5f);",
    "\t",
};

// GLOBAL: BIONICLE 0x61a090
const char *shadergen_strings_61a090[9] = {
    // STRING: BIONICLE 0x5ed438
    "float4x4 mtxSpecularMatrix : SEMANTIC_MTXSPECULARMATRIX;",
    // STRING: BIONICLE 0x5ed404
    "float SpecularStrength : SEMANTIC_SPECULARSTRENGTH;",
    // STRING: BIONICLE 0x5ed3d0
    "texture textureSpecular : SEMANTIC_TEXTURESPECULAR;",
    // STRING: BIONICLE 0x5ed3a4
    "sampler samplerSpecular =  sampler_state",
    "{",
    // STRING: BIONICLE 0x5ed380
    "    Texture = <textureSpecular>;",
    // STRING: BIONICLE 0x5ed368
    "    AddressU  = CLAMP;",
    // STRING: BIONICLE 0x5ed350
    "    AddressV  = CLAMP;",
    "};",
};

// GLOBAL: BIONICLE 0x61a0b4
const char *shadergen_strings_61a0b4[5] = {
    // STRING: BIONICLE 0x5ed338
    "\t// HDR overbrighten.",
    // STRING: BIONICLE 0x5ed2d8
    "\tfloat bright = clamp((hdrLight1Falloff - pinput.LightDist) / hdrLight1Falloff, 0, 1) * 5.0f;",
    // STRING: BIONICLE 0x5ed2b0
    "\tpoutput.Color[0].x *= (1.0f + bright);",
    // STRING: BIONICLE 0x5ed288
    "\tpoutput.Color[0].y *= (1.0f + bright);",
    // STRING: BIONICLE 0x5ed260
    "\tpoutput.Color[0].z *= (1.0f + bright);",
};

// GLOBAL: BIONICLE 0x61a0c8
const char *shadergen_strings_61a0c8[8] = {
    // STRING: BIONICLE 0x5ed220
    "texture textureEnviromentCUBE : SEMANTIC_TEXTUREENVIROMENTCUBE;",
    // STRING: BIONICLE 0x5ed1e8
    "samplerCUBE samplerEnviromentCUBE = sampler_state ",
    // STRING: BIONICLE 0x5ed1e4
    "{ ",
    // STRING: BIONICLE 0x5ed1bc
    "\tTexture = (textureEnviromentCUBE); ",
    "};",
    // STRING: BIONICLE 0x5ed188
    "float3 PlayerPosition : SEMANTIC_PLAYERPOSITION;",
    // STRING: BIONICLE 0x5ed154
    "float4 LegoParameters : SEMANTIC_LEGOPARAMETERS;",
    "",
};

// GLOBAL: BIONICLE 0x61a0e8
const char *shadergen_strings_61a0e8[8] = {
    // STRING: BIONICLE 0x5ed140
    "\t// Lego plastic...",
    // STRING: BIONICLE 0x5ed108
    "\toutput.View = normalize(worldPos - CameraPosition);",
    // STRING: BIONICLE 0x5ed0ec
    "\tCameraPosition.y -= 0.5f;",
    // STRING: BIONICLE 0x5ed0b8
    "\tfloat3 camnew = PlayerPosition - CameraPosition;",
    // STRING: BIONICLE 0x5ed094
    "\tcamnew = normalize(camnew) * 0.5f;",
    // STRING: BIONICLE 0x5ed070
    "\tcamnew = PlayerPosition - camnew;",
    // STRING: BIONICLE 0x5ed03c
    "\toutput.LocalView = normalize(camnew - worldPos);",
    "\t",
};

// GLOBAL: BIONICLE 0x61a108
const char *shadergen_strings_61a108[22] = {
    // STRING: BIONICLE 0x5ed010
    "\t// Lego plastic pixel shader from here...",
    // STRING: BIONICLE 0x5ecffc
    "\tfloat3 reflColor;",
    // STRING: BIONICLE 0x5ecfd8
    "\tfloat KrMax = LegoParameters.y;",
    // STRING: BIONICLE 0x5ecfb4
    "\tfloat KrMin = LegoParameters.x;",
    // STRING: BIONICLE 0x5ecfa4
    "\tfloat fres;",
    "\t",
    // STRING: BIONICLE 0x5ecf78
    "\tfloat3 Vu = normalize(pinput.LocalView);",
    // STRING: BIONICLE 0x5ecf4c
    "\tfloat3 Nu = normalize(pinput.Normal.xyz);",
    // STRING: BIONICLE 0x5ecf24
    "\tfloat3 V = normalize(pinput.View); ",
    "\t",
    // STRING: BIONICLE 0x5eceec
    "\t// Compute strength of fresnel effect for given angle.",
    // STRING: BIONICLE 0x5ecec8
    "\tfloat vdn = 1.0 - abs(dot(V,Nu));",
    // STRING: BIONICLE 0x5ece70
    "\tfres = KrMin + (KrMax - KrMin) * smoothstep(LegoParameters.z, LegoParameters.w, vdn);",
    // STRING: BIONICLE 0x5ece4c
    "\t// Compute reflected eye vector.",
    // STRING: BIONICLE 0x5ece28
    "\tfloat3 reflVect = -reflect(Vu,Nu);",
    // STRING: BIONICLE 0x5ecdc0
    "\t// Look up reflected vector in cube map and return sampled reflected colour scaled by fresnel term.",
    // STRING: BIONICLE 0x5ecd78
    "\treflColor = fres * texCUBE(samplerEnviromentCUBE,reflVect).xyz;",
    // STRING: BIONICLE 0x5ecd54
    "\t// Add in reflection colour.",
    // STRING: BIONICLE 0x5ecd2c
    "\tpoutput.Color[0].xyz += reflColor.xyz;",
    // STRING: BIONICLE 0x5ecd0c
    "\tpoutput.Color[0].xyz *= 0.5f;",
    // STRING: BIONICLE 0x5eccfc
    "\t// ...to here",
    "\t",
};

// GLOBAL: BIONICLE 0x61a160
const char *shadergen_strings_61a160[3] = {
    // STRING: BIONICLE 0x5ecce4
    "\t// Pixel lighting...",
    // STRING: BIONICLE 0x5ecca0
    "\tpoutput.Color[0].xyz *= Compute3DiffuseLights(pinput.Normal.xyz);",
    "\t",
};

// GLOBAL: BIONICLE 0x61a16c
const char *shadergen_strings_61a16c[9] = {
    // STRING: BIONICLE 0x5ecc68
    "// ---------------------------------------------",
    // STRING: BIONICLE 0x5ecc40
    "// sphere enviroment mapping function",
    "// ---------------------------------------------",
    // STRING: BIONICLE 0x5ecbf8
    "float2 ComputeEnvMapVector(float4 wpos, float3 normal, float4 campos)",
    "{",
    // STRING: BIONICLE 0x5ecbc4
    "\tfloat3 Temp = mul( normal, (float3x3)mtxEnvMtx);",
    // STRING: BIONICLE 0x5ecbb0
    "\treturn ( Temp );",
    "}",
};

// GLOBAL: BIONICLE 0x61a190
const char *shadergen_strings_61a190[17] = {
    // STRING: BIONICLE 0x5ecba0
    "\t// Skinning",
    // STRING: BIONICLE 0x5ecb88
    "\tfloat4 worldPos, Temp;",
    // STRING: BIONICLE 0x5ecb78
    "\tfloat3 Normal;",
    // STRING: BIONICLE 0x5ecb44
    "\tfloat4 Temp2 = input.Weights.x + input.Weights.y;",
    // STRING: BIONICLE 0x5ecb2c
    "\tTemp2 = 1.0f - Temp2;",
    "\t",
    // STRING: BIONICLE 0x5ecb18
    "\t// Skin position",
    // STRING: BIONICLE 0x5ecad0
    "\tTemp.xyz = mul(input.Position, mtxSkinMatrix[input.BlendIndices.x]);",
    // STRING: BIONICLE 0x5ecaa0
    "\tworldPos.xyz = (Temp.xyz * input.Weights.x);",
    "\t",
    // STRING: BIONICLE 0x5eca58
    "\tTemp.xyz = mul(input.Position, mtxSkinMatrix[input.BlendIndices.y]);",
    // STRING: BIONICLE 0x5eca28
    "\tworldPos.xyz += (Temp.xyz * input.Weights.y);",
    "\t",
    // STRING: BIONICLE 0x5ec9e0
    "\tTemp.xyz = mul(input.Position, mtxSkinMatrix[input.BlendIndices.z]);",
    // STRING: BIONICLE 0x5ec9b4
    "\tworldPos.xyz += (Temp.xyz * Temp2.xyz);",
    // STRING: BIONICLE 0x5ec9a0
    "\tworldPos.w = 1.0f;",
    "\t",
};

// GLOBAL: BIONICLE 0x61a1d4
const char *shadergen_strings_61a1d4[11] = {
    // STRING: BIONICLE 0x5ec990
    "\t// Skin normal",
    // STRING: BIONICLE 0x5ec940
    "\tTemp.xyz = mul(input.Normal, (float3x3)mtxSkinMatrix[input.BlendIndices.x]);",
    // STRING: BIONICLE 0x5ec910
    "\tNormal.xyz = (Temp.xyz * input.Weights.x);",
    "\t",
    // STRING: BIONICLE 0x5ec8c0
    "\tTemp.xyz = mul(input.Normal, (float3x3)mtxSkinMatrix[input.BlendIndices.y]);",
    // STRING: BIONICLE 0x5ec890
    "\tNormal.xyz += (Temp.xyz * input.Weights.y);",
    "\t",
    // STRING: BIONICLE 0x5ec840
    "\tTemp.xyz = mul(input.Normal, (float3x3)mtxSkinMatrix[input.BlendIndices.z]);",
    // STRING: BIONICLE 0x5ec81c
    "\tNormal.xyz += (Temp.xyz * Temp2);",
    // STRING: BIONICLE 0x5ec7fc
    "\tNormal = normalize(Normal);",
    "\t",
};

// GLOBAL: BIONICLE 0x61a200
const char *shadergen_strings_61a200[11] = {
    // STRING: BIONICLE 0x5ec7e8
    "\t// Skin tangent",
    // STRING: BIONICLE 0x5ec798
    "\tTemp.xyz = mul(input.Tangent, (float3x3)mtxSkinMatrix[input.BlendIndices.x]);",
    // STRING: BIONICLE 0x5ec768
    "\tfloat3 Tan = (Temp.xyz * input.Weights.x);",
    "\t",
    // STRING: BIONICLE 0x5ec718
    "\tTemp.xyz = mul(input.Tangent, (float3x3)mtxSkinMatrix[input.BlendIndices.y]);",
    // STRING: BIONICLE 0x5ec6f0
    "\tTan += (Temp.xyz * input.Weights.y);",
    "\t",
    // STRING: BIONICLE 0x5ec6a0
    "\tTemp.xyz = mul(input.Tangent, (float3x3)mtxSkinMatrix[input.BlendIndices.z]);",
    // STRING: BIONICLE 0x5ec680
    "\tTan += (Temp.xyz * Temp2);",
    // STRING: BIONICLE 0x5ec668
    "\tTan = normalize(Tan);",
    "\t",
};

// GLOBAL: BIONICLE 0x61a22c
const char *shadergen_strings_61a22c[3] = {
    // STRING: BIONICLE 0x5ec654
    "\t// Skin binormal",
    // STRING: BIONICLE 0x5ec630
    "\tfloat3 Bin = cross(Tan, Normal);",
    "\t",
};

// GLOBAL: BIONICLE 0x61a238
const char *shadergen_strings_61a238[12] = {
    "\t// Skin binormal",
    // STRING: BIONICLE 0x5ec5e0
    "\tTemp.xyz = mul(input.Binormal, (float3x3)mtxSkinMatrix[input.BlendIndices.x]);",
    // STRING: BIONICLE 0x5ec5b0
    "\tfloat3 Bin = (Temp.xyz * input.Weights.x);",
    "\t",
    // STRING: BIONICLE 0x5ec560
    "\tTemp.xyz = mul(input.Binormal, (float3x3)mtxSkinMatrix[input.BlendIndices.y]);",
    // STRING: BIONICLE 0x5ec538
    "\tBin += (Temp.xyz * input.Weights.y);",
    "\t",
    // STRING: BIONICLE 0x5ec4e8
    "\tTemp.xyz = mul(input.Binormal, (float3x3)mtxSkinMatrix[input.BlendIndices.z]);",
    // STRING: BIONICLE 0x5ec4c8
    "\tBin += (Temp.xyz * Temp2);",
    // STRING: BIONICLE 0x5ec4b0
    "\tBin = normalize(Bin);",
    "\t",
};

// GLOBAL: BIONICLE 0x61a268
const char *shadergen_strings_61a268[19] = {
    // STRING: BIONICLE 0x5ec4a0
    "\t//  Blending",
    "\tfloat4 worldPos, Temp;",
    "\tfloat3 Normal;",
    "\tfloat4 Temp2 = input.Weights.x + input.Weights.y;",
    "\tTemp2 = 1.0f - Temp2;",
    // STRING: BIONICLE 0x5ec47c
    "\tfloat4 blending = input.Position;",
    // STRING: BIONICLE 0x5ec450
    "\tblending.xyz += input.BlendOffsets0.xyz;",
    "\t",
    // STRING: BIONICLE 0x5ec440
    "\t// position",
    // STRING: BIONICLE 0x5ec400
    "\tTemp.xyz = mul(blending, mtxSkinMatrix[input.BlendIndices.x]);",
    "\tworldPos.xyz = (Temp.xyz * input.Weights.x);",
    "\t",
    // STRING: BIONICLE 0x5ec3c0
    "\tTemp.xyz = mul(blending, mtxSkinMatrix[input.BlendIndices.y]);",
    "\tworldPos.xyz += (Temp.xyz * input.Weights.y);",
    "\t",
    // STRING: BIONICLE 0x5ec380
    "\tTemp.xyz = mul(blending, mtxSkinMatrix[input.BlendIndices.z]);",
    "\tworldPos.xyz += (Temp.xyz * Temp2.xyz);",
    "\tworldPos.w = 1.0f;",
    "\t",
};

// GLOBAL: BIONICLE 0x61a2b4
const char *shadergen_strings_61a2b4[10] = {
    // STRING: BIONICLE 0x5ec36c
    "\t// Normal blend",
    "\tTemp.xyz = mul(input.Normal, (float3x3)mtxSkinMatrix[input.BlendIndices.x]);",
    "\tNormal.xyz = (Temp.xyz * input.Weights.x);",
    "\t",
    "\tTemp.xyz = mul(input.Normal, (float3x3)mtxSkinMatrix[input.BlendIndices.y]);",
    "\tNormal.xyz += (Temp.xyz * input.Weights.y);",
    "\t",
    "\tTemp.xyz = mul(input.Normal, (float3x3)mtxSkinMatrix[input.BlendIndices.z]);",
    "\tNormal.xyz += (Temp.xyz * Temp2);",
    "\t",
};

// GLOBAL: BIONICLE 0x61a2dc
const char *shadergen_strings_61a2dc[7] = {
    // STRING: BIONICLE 0x5ec35c
    "\t// Shadow map",
    // STRING: BIONICLE 0x5ec320
    "\toutput.UVshadow1 = mul( worldPos, mtxShadowMapTransform1);",
    // STRING: BIONICLE 0x5ec2d8
    "\t// Face Attenuation - performs back face culling of shadow receive!",
    // STRING: BIONICLE 0x5ec2c0
    "\tfloat3 Shadow_Atten;",
    // STRING: BIONICLE 0x5ec278
    "\tShadow_Atten = mul( input.Normal, (float3x3)mtxShadowLightWorld1 );",
    // STRING: BIONICLE 0x5ec23c
    "\toutput.UVshadow2.x = max( 0.0f, -Shadow_Atten.zzzz );",
    "\t",
};

// GLOBAL: BIONICLE 0x61a2f8
const char *shadergen_strings_61a2f8[6] = {
    // STRING: BIONICLE 0x5ec22c
    "\t// Shadow code",
    // STRING: BIONICLE 0x5ec1c0
    "\tfloat4\tShadow_Atten = pinput.UVshadow1.w <= 0.0 ? 1.0 : tex2Dproj( ShadowMapSampler, pinput.UVshadow1 );",
    // STRING: BIONICLE 0x5ec180
    "\tShadow_Atten = ( 1.0f - Shadow_Atten ) * pinput.UVshadow2.x;",
    // STRING: BIONICLE 0x5ec138
    "\tShadow_Atten *= tex2Dproj( ShadowAttenMapSampler, pinput.UVshadow1 );",
    // STRING: BIONICLE 0x5ec0fc
    "\tpoutput.Color[0].xyz *= 1.00f - ( 0.25f * Shadow_Atten );",
    "\t",
};

// GLOBAL: BIONICLE 0x61a310
const char *shadergen_strings_61a310[26] = {
    // STRING: BIONICLE 0x5ec0b8
    "float4x4 mtxShadowMapTransform1 : SEMANTIC_MTXSHADOWMAPTRANSFORM1;",
    // STRING: BIONICLE 0x5ec078
    "float4x4 mtxShadowLightWorld1 : SEMANTIC_MTXSHADOWLIGHTWORLD1;",
    // STRING: BIONICLE 0x5ec050
    "texture ShadowMap : SEMANTIC_SHADOWMAP;",
    // STRING: BIONICLE 0x5ec024
    "sampler ShadowMapSampler = sampler_state",
    "{",
    // STRING: BIONICLE 0x5ec008
    "    Texture = <ShadowMap>;",
    // STRING: BIONICLE 0x5ebff0
    "    MinFilter = Linear;",
    // STRING: BIONICLE 0x5ebfd8
    "    MagFilter = Linear;",
    // STRING: BIONICLE 0x5ebfc0
    "    MipFilter = None;",
    // STRING: BIONICLE 0x5ebfa8
    "    AddressU  = Border;",
    // STRING: BIONICLE 0x5ebf90
    "    AddressV  = Border;",
    // STRING: BIONICLE 0x5ebf74
    "\tBorderColor = 0xffffffff;",
    "};",
    "",
    // STRING: BIONICLE 0x5ebf40
    "texture ShadowAttenMap : SEMANTIC_SHADOWATTENMAP;",
    // STRING: BIONICLE 0x5ebf10
    "sampler ShadowAttenMapSampler = sampler_state",
    "{",
    // STRING: BIONICLE 0x5ebef0
    "\tTexture = <ShadowAttenMap>;",
    "\tMinFilter = Linear;",
    "\tMagFilter = Linear;",
    // STRING: BIONICLE 0x5ebedc
    "\tMipFilter = None;",
    // STRING: BIONICLE 0x5ebec4
    "\tAddressU  = Border;",
    // STRING: BIONICLE 0x5ebeac
    "\tAddressV  = Border;",
    // STRING: BIONICLE 0x5ebe90
    "\tBorderColor = 0x00000000;",
    "};",
    "",
};

// GLOBAL: BIONICLE 0x61a378
const char *shadergen_strings_61a378[4] = {
    // STRING: BIONICLE 0x5ebe70
    "\tfloat2 duv = pinput.UV01.xy;",
    // STRING: BIONICLE 0x5ebe38
    "\tfloat4 DiffuseColor = tex2D( samplerDiffuse, duv );",
    // STRING: BIONICLE 0x5ebdf8
    "\tfloat4 Reflection\t= tex2D( samplerBackBuffer, pinput.UVemap );",
    // STRING: BIONICLE 0x5ebd70
    "\tpoutput.Color[0]= pinput.Color[0] * ( ( Reflection * EnviromentMapStrenth * 2.0f ) + DiffuseColor ) * 2.0f + Reflection * 0.23f;",
};

// GLOBAL: BIONICLE 0x61a388
const char *shadergen_strings_61a388[2] = {
    "\tfloat4 Reflection\t= tex2D( samplerBackBuffer, pinput.UVemap );",
    // STRING: BIONICLE 0x5ebd20
    "\tpoutput.Color[0]= pinput.Color[0] * ( Reflection * EnviromentMapStrenth );",
};

// GLOBAL: BIONICLE 0x61a390
const char *shadergen_strings_61a390[10] = {
    // STRING: BIONICLE 0x5ebd08
    "\t// Glass refraction",
    // STRING: BIONICLE 0x5ebcdc
    "\toutput.Color[0].xyz = MaterialColor.xyz;",
    // STRING: BIONICLE 0x5ebcb4
    "   output.Color[0].w = input.Diffuse.w;",
    // STRING: BIONICLE 0x5ebc7c
    "\tfloat3 screenNormal = mul(Normal, mtxViewProjection);",
    // STRING: BIONICLE 0x5ebc48
    "\tfloat w2 = max(0.0001, abs(output.Position.w));",
    // STRING: BIONICLE 0x5ebc1c
    "\toutput.UVglass.x = output.Position.x / w2;",
    // STRING: BIONICLE 0x5ebbec
    "\toutput.UVglass.y = -output.Position.y / w2;",
    // STRING: BIONICLE 0x5ebbb8
    "\toutput.UVglass += screenNormal.xy * GlassStrength;",
    // STRING: BIONICLE 0x5ebb7c
    "\toutput.UVglass = saturate((output.UVglass * 0.5f) + 0.5f);",
    "\t",
};

// GLOBAL: BIONICLE 0x61a3b8
const char *shadergen_strings_61a3b8[8] = {
    "\t// Glass refraction",
    "\toutput.Color[0].xyz = MaterialColor.xyz;",
    "   output.Color[0].w = input.Diffuse.w;",
    "\tfloat3 screenNormal = mul(Normal, mtxViewProjection);",
    // STRING: BIONICLE 0x5ebb50
    "\toutput.UVglass2.xyz = output.Position.xyw;",
    // STRING: BIONICLE 0x5ebb00
    "\toutput.UVglass2.xy += screenNormal.xy * GlassStrength * output.UVglass2.zz;",
    // STRING: BIONICLE 0x5ebad0
    "\toutput.UVglass2.y = -output.UVglass2.y;",
    // STRING: BIONICLE 0x5eba88
    "\toutput.UVglass2.xy = 0.5 * (output.UVglass2.xy + output.UVglass2.zz);\t",
};

// GLOBAL: BIONICLE 0x61a3d8
const char *shadergen_strings_61a3d8[6] = {
    // STRING: BIONICLE 0x5eba70
    "\t// Water refraction",
    "\tfloat w2 = max(0.0001, abs(output.Position.w));",
    // STRING: BIONICLE 0x5eb9f8
    "\toutput.UVglass = ( output.Position.xy + RefractStrength * WaterAttributes.z * mtxWaterTable[input.Index].xy ) / w2;",
    // STRING: BIONICLE 0x5eb9d0
    "\toutput.UVglass.y = -output.UVglass.y;",
    "\toutput.UVglass = saturate((output.UVglass * 0.5f) + 0.5f);",
    "\t",
};

// GLOBAL: BIONICLE 0x61a3f0
const char *shadergen_strings_61a3f0[5] = {
    "\t// Water refraction",
    // STRING: BIONICLE 0x5eb960
    "\toutput.UVglass2.xy = output.Position.xy + RefractStrength * WaterAttributes.z * mtxWaterTable[input.Index].xy;",
    "\toutput.UVglass2.y = -output.UVglass2.y;",
    // STRING: BIONICLE 0x5eb934
    "\toutput.UVglass2.z = output.Position.w;",
    "\toutput.UVglass2.xy = 0.5 * (output.UVglass2.xy + output.UVglass2.zz);\t",
};

// GLOBAL: BIONICLE 0x61a404
const char *shadergen_strings_61a404[4] = {
    "\t// Glass refraction",
    // STRING: BIONICLE 0x5eb8f0
    "\tpoutput.Color[0].xyz *= tex2D(samplerBackBuffer, pinput.UVglass);",
    // STRING: BIONICLE 0x5eb8b4
    "\tpoutput.Color[0].w = saturate(poutput.Color[0].w * 2.0f);",
    "\t",
};

// GLOBAL: BIONICLE 0x61a414
const char *shadergen_strings_61a414[4] = {
    "\t// Glass refraction",
    // STRING: BIONICLE 0x5eb838
    "\tfloat2 screenCoord = pinput.UVglass2.xy/pinput.UVglass2.z;\tpoutput.Color[0].xyz *= tex2D(samplerBackBuffer, screenCoord);",
    "\tpoutput.Color[0].w = saturate(poutput.Color[0].w * 2.0f);",
    "\t",
};

// GLOBAL: BIONICLE 0x61a424
const char *shadergen_strings_61a424[7] = {
    "\t// Water refraction",
    // STRING: BIONICLE 0x5eb818
    "\tfloat2 wuv = pinput.UV01.xy;",
    // STRING: BIONICLE 0x5eb7d8
    "\tpoutput.Color[0] = tex2D(samplerBackBuffer, pinput.UVglass);",
    // STRING: BIONICLE 0x5eb7b0
    "\tfloat4 dc = tex2D(samplerWater, wuv);",
    // STRING: BIONICLE 0x5eb750
    "\tpoutput.Color[0].xyz = saturate(lerp(poutput.Color[0].xyz, dc.xyz, saturate(dc.w * 1.5f)));",
    // STRING: BIONICLE 0x5eb710
    "\tpoutput.Color[0].w = saturate(pinput.Color[0].w * 2.0f);",
    "\t",
};

// GLOBAL: BIONICLE 0x61a440
const char *shadergen_strings_61a440[7] = {
    "\t// Water refraction",
    "\tfloat2 wuv = pinput.UV01.xy;",
    // STRING: BIONICLE 0x5eb698
    "\tfloat2 screenCoord = pinput.UVglass2.xy/pinput.UVglass2.z;\tpoutput.Color[0] = tex2D(samplerBackBuffer, screenCoord);",
    "\tfloat4 dc = tex2D(samplerWater, wuv);",
    "\tpoutput.Color[0].xyz = saturate(lerp(poutput.Color[0].xyz, dc.xyz, saturate(dc.w * 1.5f)));",
    "\tpoutput.Color[0].w = saturate(pinput.Color[0].w * 2.0f);",
    "\t",
};

// GLOBAL: BIONICLE 0x61a45c
const char *shadergen_strings_61a45c[7] = {
    // STRING: BIONICLE 0x5eb678
    "\t// Water refraction with embm",
    "\tfloat2 wuv = pinput.UV01.xy;",
    "\tpoutput.Color[0] = tex2D(samplerBackBuffer, pinput.UVglass);",
    // STRING: BIONICLE 0x5eb638
    "\tfloat4 dc = 2.0f * pinput.Color[0] * tex2D(samplerWater, wuv);",
    // STRING: BIONICLE 0x5eb5b8
    "\tpoutput.Color[0].xyz = saturate((embm * 0.45f - 0.225f) + lerp(poutput.Color[0].xyz, dc.xyz, pinput.Color[0].w * 1.2f));",
    // STRING: BIONICLE 0x5eb59c
    "\tpoutput.Color[0].w = 1.0f;",
    "\t",
};

// GLOBAL: BIONICLE 0x61a478
const char *shadergen_strings_61a478[7] = {
    "\t// Water refraction with embm",
    "\tfloat2 wuv = pinput.UV01.xy;",
    "\tfloat2 screenCoord = pinput.UVglass2.xy/pinput.UVglass2.z;\tpoutput.Color[0] = tex2D(samplerBackBuffer, screenCoord);",
    "\tfloat4 dc = 2.0f * pinput.Color[0] * tex2D(samplerWater, wuv);",
    "\tpoutput.Color[0].xyz = saturate((embm * 0.45f - 0.225f) + lerp(poutput.Color[0].xyz, dc.xyz, pinput.Color[0].w * 1.2f));",
    "\tpoutput.Color[0].w = 1.0f;",
    "\t",
};

// GLOBAL: BIONICLE 0x61a494
const char *shadergen_strings_61a494[4] = {
    // STRING: BIONICLE 0x5eb558
    "\t// Combine lit material with embm using bumpmap alpha to modulate",
    // STRING: BIONICLE 0x5eb534
    "\tembm = embm * 1.5f + 0.25f;",
    // STRING: BIONICLE 0x5eb4d8
    "\tpoutput.Color[0].xyz = saturate(poutput.Color[0].xyz * lerp(1.0f, embm.xyz, BumpPixel.w));",
    "\t",
};

// GLOBAL: BIONICLE 0x61a4a4
const char *shadergen_strings_61a4a4[8] = {
    // STRING: BIONICLE 0x5eb4a4
    "float GlassStrength : SEMANTIC_GLASSSTRENGTH;",
    // STRING: BIONICLE 0x5eb460
    "texture textureBackBuffer : SEMANTIC_TEXTURE_GLASSWATERBACKBUFFER;",
    "sampler samplerBackBuffer =  sampler_state",
    "{",
    // STRING: BIONICLE 0x5eb43c
    "    Texture = <textureBackBuffer>;",
    "    AddressU  = CLAMP;",
    "    AddressV  = CLAMP;",
    "};",
};

// GLOBAL: BIONICLE 0x61a4c4
const char *shadergen_strings_61a4c4[10] = {
    "float GlassStrength : SEMANTIC_GLASSSTRENGTH;",
    "texture textureBackBuffer : SEMANTIC_TEXTURE_GLASSWATERBACKBUFFER;",
    "sampler samplerBackBuffer =  sampler_state",
    "{",
    "    Texture = <textureBackBuffer>;",
    "    AddressU  = CLAMP;",
    "    AddressV  = CLAMP;",
    "    MinFilter = Linear;",
    "    MagFilter = Linear;",
    "};",
};

// GLOBAL: BIONICLE 0x61a4ec
const char *shadergen_strings_61a4ec[14] = {
    // STRING: BIONICLE 0x5eb408
    "float4 WaterAttributes : SEMANTIC_WATERATTRIBUTES;",
    // STRING: BIONICLE 0x5eb3d4
    "float RefractStrength : SEMANTIC_REFRACTSTRENGTH;",
    // STRING: BIONICLE 0x5eb3a4
    "texture textureWater : SEMANTIC_TEXTUREWATER;",
    // STRING: BIONICLE 0x5eb37c
    "sampler samplerWater =  sampler_state",
    "{",
    // STRING: BIONICLE 0x5eb360
    "\tTexture = <textureWater>;",
    "\tMinFilter = Linear;",
    "\tMagFilter = Linear;",
    "\tMipFilter = Linear;",
    "\tAddressU  = WRAP;",
    "\tAddressV  = WRAP;",
    "};",
    "",
    // STRING: BIONICLE 0x5eb32c
    "float4 mtxWaterTable[32] : SEMANTIC_MTXWATERTABLE;",
};

// GLOBAL: BIONICLE 0x61a524
const char *shadergen_strings_61a524[1] = {
    // STRING: BIONICLE 0x5eb2f0
    "\tinput.Position.y += 0.5f * mtxWaterTable[input.Index].w;",
};

// GLOBAL: BIONICLE 0x61a528
const char *shadergen_strings_61a528[1] = {
    // STRING: BIONICLE 0x5eb280
    "\toutput.UV01.xy = input.UV0.xy + AlphaAnimUV.xy + (0.05f * WaterAttributes.z * mtxWaterTable[input.Index].xy);",
};

// GLOBAL: BIONICLE 0x61a52c
const char *shadergen_strings_61a52c[1] = {
    // STRING: BIONICLE 0x5eb210
    "\toutput.UV01.zw = input.UV1.xy + BumpAnimUV.xy + (0.05f * WaterAttributes.z * mtxWaterTable[input.Index].xy);",
};

// GLOBAL: BIONICLE 0x61a530
const char *shadergen_strings_61a530[1] = {
    // STRING: BIONICLE 0x5ee788
    "technique TECHNIQUE_BUILTSHADER\n{\n    pass P0\n    {\n\t\tVertexShader = compile vs_2_0 VertexShader();\n\t\tPixelShader = compile ps_2_0 PixelShader();\n    }\n}\n",
};

// GLOBAL: BIONICLE 0x61a534
const char *shadergen_strings_61a534[1] = {
    // STRING: BIONICLE 0x5ee828
    "technique TECHNIQUE_BUILTSHADER\n{\n    pass P0\n    {\n\t\tVertexShader = compile vs_1_1 VertexShader();\n\t\tPixelShader = compile ps_1_1 PixelShader();\n    }\n}\n",
};
