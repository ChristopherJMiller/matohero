#include <stdio.h>
#include <string.h>

#include "nushader.h"

/* The shader builder's allocators (names after opensagadev/saga-pc's
 * shader_buffer_allocator.cpp, written from our own assembly). */

// FUNCTION: BIONICLE 0x58d550
VirtualStackAllocator::VirtualStackAllocator(void) {
    owned = false;
    top = NULL;
    base = NULL;
    end = NULL;
}

// FUNCTION: BIONICLE 0x58d560
VirtualStackAllocator::~VirtualStackAllocator(void) {
    if (owned && base) {
        delete base;
    }
}

// FUNCTION: BIONICLE 0x58d580
void VirtualStackAllocator::Reset(char *block, int size) {
    if (owned && base) {
        delete base;
    }
    top = block;
    base = block;
    owned = false;
    end = block + size;
}

// FUNCTION: BIONICLE 0x58d5c0
VirtualStackAllocator *VirtualStackAllocator::Init(char *block, int size) {
    top = block;
    base = block;
    owned = false;
    end = block + size;
    return this;
}

// FUNCTION: BIONICLE 0x58d5e0
VirtualStackAllocator::VirtualStackAllocator(VirtualStackAllocator &parent, int size) {
    char *start;
    char *stop;

    owned = false;
    top = NULL;
    base = NULL;
    end = NULL;
    start = parent.top;
    stop = start + size;
    parent.top = stop;
    if (owned && base) {
        delete base;
    }
    top = start;
    base = start;
    end = stop;
    owned = false;
}

// FUNCTION: BIONICLE 0x5911f0
ShaderCompilerBufferAllocator::ShaderCompilerBufferAllocator(int size, bool owns) {
    buffer = new char[size];
    capacity = size;
    owned = owns;
    length = 0;
}

// FUNCTION: BIONICLE 0x591220
ShaderCompilerBufferAllocator::ShaderCompilerBufferAllocator(VirtualStackAllocator &parent, int size) {
    char *start = parent.top;

    parent.top = start + size;
    buffer = start;
    capacity = size;
    length = 0;
    owned = false;
}

// FUNCTION: BIONICLE 0x591250
ShaderCompilerBufferAllocator::~ShaderCompilerBufferAllocator(void) {
    if (buffer && owned) {
        delete buffer;
        buffer = NULL;
    }
}

// FUNCTION: BIONICLE 0x591280
void ShaderCompilerBufferAllocator::Resize(int size) {
    char *fresh = new char[size];
    int n = length < size ? length : size;

    memcpy(fresh, buffer, n);
    delete buffer;
    buffer = fresh;
    capacity = size;
    if (length > size) {
        length = size;
    }
}

// FUNCTION: BIONICLE 0x5912e0
void ShaderCompilerBufferAllocator::AppendBytes(const char *data, int n) {
    int total = length + n;

    if (total > capacity) {
        Resize(total * 3 / 2);
    }
    strncpy(buffer + length, data, n);
    length += n;
}

// FUNCTION: BIONICLE 0x591330
void ShaderCompilerBufferAllocator::WriteBytes(int offset, const char *data, int n) {
    memcpy(buffer + offset, data, n);
}

// FUNCTION: BIONICLE 0x591360
void ShaderCompilerBufferAllocator::AppendText(const char *text) {
    int n = (int)strlen(text);
    int total = length + n;

    if (total > capacity) {
        Resize(total * 3 / 2);
    }
    strncpy(buffer + length, text, n);
    length += n;
}

// FUNCTION: BIONICLE 0x5913c0
void ShaderCompilerBufferAllocator::AppendInt(int value) {
    char text[64];

    sprintf(text, "%d", value);
    AppendText(text);
}
