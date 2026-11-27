#include "shadercompiler.h"

/* The Direct3D 9 shader builder (names after opensagadev/saga-pc's shader_compiler.cpp,
 * written from our own assembly). */

/* Makes a filter view of the description and has Configure fill the dictionary for it. */
// FUNCTION: BIONICLE 0x5914a0
void ShaderCompilerBase::Prepare(struct nushadermtldesc_s *desc, ShaderCompilerDictionary *definitions) {
    PC_SHADER_MATERIAL_FILTER_VIEW view;

    view.Initialize(desc, 0, 0, 0);
    Configure(&view, definitions);
}

// FUNCTION: BIONICLE 0x5914e0
void ShaderCompilerHLSLPc::Configure(PC_SHADER_MATERIAL_FILTER_VIEW *filter, ShaderCompilerDictionary *definitions) {
    ShaderCompilerBase::Configure(filter, definitions);
    // STRING: BIONICLE 0x5f09dc
    definitions->AddDefinition("BUILD_VERTEX_SHADER", NULL, 0);
    // STRING: BIONICLE 0x5f09c8
    definitions->AddDefinition("BUILD_PIXEL_SHADER", NULL, 0);
    // STRING: BIONICLE 0x5f09b8
    definitions->AddDefinition("HLSL_LANGUAGE", NULL, 0);
    // STRING: BIONICLE 0x5efefc
    definitions->AddDefinition("COLOR_FACTOR", "2.0", 1);
}

// FUNCTION: BIONICLE 0x591540
void ShaderCompilerHLSLPc::Build(PC_SHADER_MATERIAL_FILTER_VIEW *filter, int a, int *result, int c, int d) {
    int length = 0;
    const char *source = CompileEffect(filter, &length);

    if (result != NULL) {
        *result = 0;
    }
    if (a != 0 && result != NULL) {
        *result = CompileToBuffer(source, length, a, c);
    }
}
