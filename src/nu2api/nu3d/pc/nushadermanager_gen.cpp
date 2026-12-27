#include "shadercompiler.h"

extern "C" {
#include "numtl.h"
}

/* The shader cache's front end (names after opensagadev/saga-pc's nushadermanager_gen.cpp,
 * written from our own assembly). */

// GLOBAL: BIONICLE 0x3532c10
PC_SHADER_MANAGER_VIEW *pc_shader_manager;

/* Builds the shader manager (and its compiler) in the block, which it takes from the front. */
// FUNCTION: BIONICLE 0x58b830
extern "C" void NuShaderManagerInit(VARIPTR *buff, VARIPTR buffend) {
    VirtualStackAllocator arena;
    ShaderManagerHLSLPc *manager;

    arena.Reset(buff->s8, (int)(buffend.s8 - buff->s8));
    manager = new (arena) ShaderManagerHLSLPc(&arena);
    pc_shader_manager = manager;
    buff->s8 += arena.top - arena.base;
}

/* Sets a shader parameter on the manager's shaders. */
// FUNCTION: BIONICLE 0x58b8a0
extern "C" void NuShaderManagerSetfv(int semantic, const float *values) {
    ((ShaderManagerHLSLPc *)pc_shader_manager)->SetUniformValues(semantic, values);
}

// FUNCTION: BIONICLE 0x58b8c0
void PC_SHADER_MANAGER_VIEW::DestroyShaders(void) throw() {
    int i;

    for (i = 0; i < 400; i++) {
        if (slots[i].vertex_shader != NULL && slots[i].pixel_shader != NULL) {
            NuShaderObjectUnInit(&slots[i]);
        }
    }
}

// FUNCTION: BIONICLE 0x58b900
PCSHADEROBJECT *PC_SHADER_MANAGER_VIEW::AllocateSlot(void) {
    int i;

    for (i = last_alloc + 1; i < 400; i++) {
        if (slots[i].header.refcount <= 0) {
            goto found;
        }
    }
    for (i = 0; i < last_alloc; i++) {
        if (slots[i].header.refcount <= 0) {
            goto found;
        }
    }
    return NULL;
found:
    last_alloc = i;
    NuShaderObjectUnInit(&slots[i]);
    return &slots[i];
}

// FUNCTION: BIONICLE 0x58b980
extern "C" void NuPCShaderRelease(bh_intptr_t shader) {
    ((PCSHADEROBJECT *)shader)->header.refcount--;
}

// FUNCTION: BIONICLE 0x58b990
void NuShaderManagerSetCurrent(PCSHADEROBJECT *shader) {
    PCSHADEROBJECT **cur = &pc_shader_manager->current;
    PCSHADEROBJECT *old = *cur;

    if (old != shader) {
        if (old != NULL) {
            ((void (*)(PCSHADEROBJECT *))NuEmptyFolded)(old);
        }
        *cur = shader;
        if (shader != NULL) {
            PCShaderBind(shader);
        }
    }
}

// FUNCTION: BIONICLE 0x58b9d0
PCSHADEROBJECT *PC_SHADER_MANAGER_VIEW::FindOrCreateShader(NUSHADER_INTPTR a, NUSHADER_INTPTR b, int c) {
    unsigned int key;
    PCSHADEROBJECT *slot;
    int i;

    AdaptDescriptor(a);
    key = 0;
    NuShaderObjectKeyGenerate4(&key, (NUSHADERMTLDESC *)a, b, c, 0);
    for (i = 0; i < 400; i++) {
        if (key == slots[i].header.key) {
            slot = &slots[i];
            if (slot != NULL) {
                slot->header.refcount++;
                return slot;
            }
            break;
        }
    }
    slot = AllocateSlot();
    if (CreateShader(a, b, c, slot)) {
        slot->header.refcount++;
        return slot;
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x58ba70
extern "C" bh_intptr_t NuPCShaderCreate(NUSHADERMTLDESC *desc, NUMTL *mtl) {
    return (bh_intptr_t)pc_shader_manager->FindOrCreateShader((bh_intptr_t)desc, (bh_intptr_t)mtl, 0);
}
