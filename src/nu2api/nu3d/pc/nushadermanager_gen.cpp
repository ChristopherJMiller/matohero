#include "nushader.h"

extern "C" {
#include "numtl.h"
}

/* The shader cache's front end (names after opensagadev/saga-pc's nushadermanager_gen.cpp,
 * written from our own assembly). */

/* Builds the key a material description's shader is cached under (nushaderkey.cpp). */
void NuShaderObjectKeyGenerate4(int *key, int a, int b, int c, int d);

// GLOBAL: BIONICLE 0x3532c10
PC_SHADER_MANAGER_VIEW *pc_shader_manager;

// FUNCTION: BIONICLE 0x58b8c0
void PC_SHADER_MANAGER_VIEW::DestroyShaders(void) {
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
extern "C" void NuPCShaderRelease(int shader) {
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
PCSHADEROBJECT *PC_SHADER_MANAGER_VIEW::FindOrCreateShader(int a, int b, int c) {
    int key;
    PCSHADEROBJECT *slot;
    int i;

    Unknown2(a);
    key = 0;
    NuShaderObjectKeyGenerate4(&key, a, b, c, 0);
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
extern "C" int NuPCShaderCreate(NUSHADERMTLDESC *desc, NUMTL *mtl) {
    return (int)pc_shader_manager->FindOrCreateShader((int)desc, (int)mtl, 0);
}
