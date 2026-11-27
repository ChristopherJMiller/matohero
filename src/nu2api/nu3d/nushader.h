#ifndef NUSHADER_H
#define NUSHADER_H

/* The PC's shader object (nushaderobject_pc.cpp, names after opensagadev/saga-pc's, layouts
 * ours): a pair of Direct3D shaders and the registers of their named parameters. */

/* Where a parameter lives: its constant register (-1 for none), its type (1 float, 2
 * vector, 3 matrix) and the shader it is in (1 the vertex shader, else the pixel shader). */
struct PC_SHADER_PARAMETER_LOCAL {
    int reg;
    int type;
    int vs;

    void SetVector(float v);
    void SetMatrix(const float *m);
    void SetMatrixElement(int offset, const float *m);
    void SetValues(const void *data);
    void SetValuesElement(int offset, const void *data);
    void SetScalarArray(const float *data);
};

/* The head of every shader object (its first three words): the cache slot's index (-1 for
 * none), the number of users (a free slot has none) and the key the shader was made for.
 * The static helpers are in nushaderparam_pc.cpp (their saga-pc names are
 * PC_SHADER_PARAMETER_LOCAL's, a guess). */
struct PC_SHADER_HEADER {
    int index;
    int refcount;
    int key;

    static void Reset(PC_SHADER_HEADER *p);
    static void ClearCount(PC_SHADER_HEADER *p);
    static void Set(PC_SHADER_HEADER *p, const int *key, int index);
    static void SetRegisterIndexInvalid(PC_SHADER_HEADER *p);
};

struct PC_SHADER_PARAMETER_ENTRY {
    PC_SHADER_PARAMETER_LOCAL param;
    PC_SHADER_PARAMETER_ENTRY *next; /* the next active parameter (see PCSHADEROBJECT::active) */
};

/* One of the 98 shader parameters the engine knows (table at 0x636f60; layout ours): the
 * name it has in the shader, its flags, and the default value uploaded for it. */
struct PCSHADERSEMANTIC {
    const char *name;
    int unknown_04;
    int unknown_08;
    unsigned int flags; /* bit 0: found in the vertex shader, bit 1: in the pixel shader */
    int unknown_10;
    float value[16];
};

#include <windows.h>

struct PCSHADEROBJECT {
    PC_SHADER_HEADER header;
    IUnknown *vertex_shader;
    IUnknown *pixel_shader;
    PC_SHADER_PARAMETER_ENTRY params[98];
    PC_SHADER_PARAMETER_ENTRY *active; /* the parameters the shader uses, chained by next */
    int unknown_638;
    int *unknown_63c; /* reference counted at +4 */

    /* The shader cache's vector constructor and destructor run these (they call the
     * NuShaderObjectCreate/Destroy below). */
    PCSHADEROBJECT(void);
    ~PCSHADEROBJECT(void);
};

void NuShaderObjectCreate(PCSHADEROBJECT *obj);
void NuShaderObjectDestroy(PCSHADEROBJECT *obj);

/* The shader cache the renderer asks for shaders (ShaderManagerHLSLPc's base; saga-pc calls
 * it a view): 400 shader objects, reference counted. A free slot has no users. */
// VTABLE: BIONICLE 0x5ef7a0
struct PC_SHADER_MANAGER_VIEW {
    PC_SHADER_MANAGER_VIEW(void) {
        current = NULL;
        last_alloc = -1;
    }
    virtual ~PC_SHADER_MANAGER_VIEW(void);
    /* Builds the shader for a description into a slot; false if it can't. */
    virtual bool CreateShader(int a, int b, int c, PCSHADEROBJECT *slot);
    /* Clears the description's flags the shader model can't do (the original's name is not
     * known; it is called with the description before the cache is searched). */
    virtual void AdaptDescriptor(int desc);

    PCSHADEROBJECT slots[400];
    int last_alloc;
    PCSHADEROBJECT *current;

    void DestroyShaders(void) throw();
    PCSHADEROBJECT *AllocateSlot(void);
    PCSHADEROBJECT *FindOrCreateShader(int a, int b, int c);
};

/* What a shader is built for: a view of a material's shader description (saga-pc's names;
 * layout ours) with the render stage it is for (0: the plain pass, 1 to 3: the extra passes
 * a material adds) and which of the description's layers, diffuse values and vertex formats
 * apply. The keys the shader cache looks shaders up by are built from it. */
struct nushadermtldesc_s;
struct PC_SHADER_MATERIAL_FILTER_VIEW {
    struct nushadermtldesc_s *desc;
    int unknown_04; /* the material */
    int flags; /* as passed to Initialize: bits 0-1 stage, 4 and 5 */
    int stage;          /* flags & 3 */
    int unknown_10;
    int unknown_14;
    int unknown_18;
    int parameter; /* the number of diffuse values a layer is compared with */

    int HasNoVariantAndFlag(void);
    int HasVertexSkinAlt(void);
    void Initialize(struct nushadermtldesc_s *d, int material, unsigned int f, int param);
    bool HasLayer(int which);
    bool HasDiffuse(int which);
    int GetVertexFlags(void);
};

extern PCSHADERSEMANTIC pc_shader_semantics[98];

/* nushaderkey.cpp: the 32 bit key a shader is cached under (the CRC-16 of its description's
 * relevant fields, backwards and forwards). */
void NuShaderObjectKeyGenerate3(unsigned int *key, PC_SHADER_MATERIAL_FILTER_VIEW *filter);
void NuShaderObjectKeyGenerate4(unsigned int *key, struct nushadermtldesc_s *desc, int material, unsigned int flags,
                                int parameter);
int Crc16(const unsigned char *data, int length);
int Crc16Reverse(const unsigned char *data, int length);

void NuShaderObjectUnInit(PCSHADEROBJECT *obj);
void PCShaderBind(PCSHADEROBJECT *obj);

/* The shader builder's memory (shader_buffer_allocator.cpp). A bump allocator over a block
 * it owns or was given, and a growing text buffer over either. */
struct VirtualStackAllocator {
    bool owned;
    char *top; /* the next free byte */
    char *end;
    char *base; /* what a destructor frees if it owns it */

    VirtualStackAllocator(void);
    VirtualStackAllocator(VirtualStackAllocator &parent, int size);
    ~VirtualStackAllocator(void);
    void Reset(char *block, int size);
    VirtualStackAllocator(char *block, int size);
};

struct ShaderCompilerBufferAllocator {
    char *buffer;
    int length;
    int capacity;
    bool owned;

    ShaderCompilerBufferAllocator(int size, bool owns);
    ShaderCompilerBufferAllocator(VirtualStackAllocator &parent, int size);
    ~ShaderCompilerBufferAllocator(void);
    void Resize(int size);
    void AppendBytes(const char *data, int n);
    void WriteBytes(int offset, const char *data, int n);
    void AppendText(const char *text);
    void AppendInt(int value);
    /* Frees the buffer whether or not this owns it, then destructs. */
    void Release(void);
};

#endif
