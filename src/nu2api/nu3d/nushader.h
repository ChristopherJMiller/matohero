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

/* The indices of the shader parameters the engine knows (pc_shader_semantics; the names are the
 * parameters' names in the shaders). */
enum {
    PCSEM_AMBIENT_COLOR = 0,
    PCSEM_SCENE_AMBIENT_COLOR = 1,
    PCSEM_INCANDESCENT_COLOR = 2,
    PCSEM_LIGHT_COLOR0 = 3,
    PCSEM_LIGHT_COLOR1 = 4,
    PCSEM_LIGHT_COLOR2 = 5,
    PCSEM_LIGHT_POSITION0 = 6,
    PCSEM_LIGHT_POSITION1 = 7,
    PCSEM_LIGHT_POSITION2 = 8,
    PCSEM_BITANGENT_FLIP = 9,
    PCSEM_SURFACE_K_NORMAL = 10,
    PCSEM_DETAIL_SURFACE_K_NORMAL = 11,
    PCSEM_SPECULAR_K_COS_POWER = 12,
    PCSEM_SPECULAR_K_SPECULAR = 13,
    PCSEM_FRESNEL_K_FRESNEL = 14,
    PCSEM_FRESNEL_K_FRESNEL_POWER = 15,
    PCSEM_SURFACE_PARALLAX_SCALE = 16,
    PCSEM_SURFACE_PARALLAX_BIAS = 17,
    PCSEM_ENVMAP_FACTOR = 18,
    PCSEM_ENVMAP_LIGHTING = 19,
    PCSEM_VTF_K_HEIGHT = 20,
    PCSEM_VTF_K_NORMAL = 21,
    PCSEM_CAMERA_POSITION = 22,
    PCSEM_WORLD = 23,
    PCSEM_VIEW = 24,
    PCSEM_PROJECTION = 25,
    PCSEM_VIEW_PROJ = 26,
    PCSEM_VIEW_PROJ_INVERSE = 27,
    PCSEM_WORLD_VIEW_PROJ = 28,
    PCSEM_WORLD_VIEW = 29,
    PCSEM_MOTION = 30,
    PCSEM_WATER_TABLE = 31,
    PCSEM_SKIN_MATRIX = 32,
    PCSEM_SKIN_MATRIX_0 = 33, /* first of the array: skinMatrix[0] */
    PCSEM_BLEND_SHAPES_COUNT = 41,
    PCSEM_BLEND_SHAPES = 42,
    PCSEM_BLEND_SHAPES_0 = 43, /* first of the array: blendShapes[0] */
    PCSEM_SHADOW_TRANSFORM = 51,
    PCSEM_LAYER0_SAMPLER = 52,
    PCSEM_LAYER1_SAMPLER = 53,
    PCSEM_LAYER2_SAMPLER = 54,
    PCSEM_LAYER3_SAMPLER = 55,
    PCSEM_SPECULAR_SAMPLER = 56,
    PCSEM_SURFACE_SAMPLER = 57,
    PCSEM_DETAIL_SURFACE_SAMPLER = 58,
    PCSEM_VERTEX_FETCH_SAMPLER = 59,
    PCSEM_ENVMAP_SAMPLER_CUBE = 60,
    PCSEM_ENVMAP_SAMPLER_SPHERE = 61,
    PCSEM_PS2_SHINEMAP_SAMPLER = 62,
    PCSEM_VTF_NORMAL_SAMPLER = 63,
    PCSEM_FRAGMENT_UNIFORMS_SAMPLER = 64,
    PCSEM_LAYER0_DIFFUSE = 65,
    PCSEM_LAYER1_DIFFUSE = 66,
    PCSEM_LAYER2_DIFFUSE = 67,
    PCSEM_LAYER3_DIFFUSE = 68,
    PCSEM_LAYER0_K_DIFFUSE = 69,
    PCSEM_LAYER1_K_DIFFUSE = 70,
    PCSEM_LAYER2_K_DIFFUSE = 71,
    PCSEM_LAYER3_K_DIFFUSE = 72,
    PCSEM_K_TINT = 73,
    PCSEM_SPECULAR_SPECULAR = 74,
    PCSEM_REFRACTION_COLOR = 75,
    PCSEM_REFRACTION_K_INDEX = 76,
    PCSEM_BACK_BUFFER_SAMPLER = 77,
    PCSEM_SCREEN_SIZE = 78,
    PCSEM_TIME = 79,
    PCSEM_UV_OFFSET0 = 80,
    PCSEM_UV_OFFSET1 = 81,
    PCSEM_UV_OFFSET2 = 82,
    PCSEM_UV_OFFSET3 = 83,
    PCSEM_FOG_COLOR = 84,
    PCSEM_FOG_PARAMS = 85,
    PCSEM_PROJECTION_PARAMS = 86,
    PCSEM_FRUSTUM_PARAMS = 87,
    PCSEM_LEGO_PARAMS = 88,
    PCSEM_PS2_SHINE_MTX = 89,
    PCSEM_NOISE_TEX_SIZE = 90,
    PCSEM_AVERAGE_LIGHT_COLOR = 91,
    PCSEM_AVERAGE_LIGHT_DIR = 92,
    PCSEM_LIGHT_ROTATION_MTX = 93,
    PCSEM_OFFSET_TABLE = 94,
    PCSEM_VERTEX_GROUP_STATES = 95,
    PCSEM_FX_ATTRIBUTES = 96,
    PCSEM_LOD_LIMIT = 97,
};

#include <windows.h>

/* An int that holds a pointer (a shader description, a material): nutypes.h's bh_intptr_t in the port builds
 * (docs/64bit.md 5, step 6), int under cl, whose files get no new declarations from here. */
#ifdef __clang__
#include "nutypes.h"
#define NUSHADER_INTPTR bh_intptr_t
#else
#define NUSHADER_INTPTR int
#endif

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

/* Setting the parameters of the current shader (nushadermanager_gen.cpp, nushaderobject_pc.cpp):
 * the manager sets one on the shader in use, the object on a given one. */
extern "C" void NuShaderManagerSetfv(int semantic, const float *values);
void NuShaderManagerSetCurrent(PCSHADEROBJECT *shader);
void NuShaderObjectSetfv(PCSHADEROBJECT *obj, int index, const void *data);
void PCShaderSetMaterialParameters(PCSHADEROBJECT *obj, struct numtl_s *mtl);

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
    virtual bool CreateShader(NUSHADER_INTPTR a, NUSHADER_INTPTR b, int c, PCSHADEROBJECT *slot);
    /* Clears the description's flags the shader model can't do (the original's name is not
     * known; it is called with the description before the cache is searched). */
    virtual void AdaptDescriptor(NUSHADER_INTPTR desc);

    PCSHADEROBJECT slots[400];
    int last_alloc;
    PCSHADEROBJECT *current;

    void DestroyShaders(void) throw();
    PCSHADEROBJECT *AllocateSlot(void);
    PCSHADEROBJECT *FindOrCreateShader(NUSHADER_INTPTR a, NUSHADER_INTPTR b, int c);
};

/* What a shader is built for: a view of a material's shader description (saga-pc's names;
 * layout ours) with the render stage it is for (0: the plain pass, 1 to 3: the extra passes
 * a material adds) and which of the description's layers, diffuse values and vertex formats
 * apply. The keys the shader cache looks shaders up by are built from it. */
struct nushadermtldesc_s;
struct PC_SHADER_MATERIAL_FILTER_VIEW {
    struct nushadermtldesc_s *desc;
    NUSHADER_INTPTR unknown_04; /* the material */
    int flags; /* as passed to Initialize: bits 0-1 stage, 4 and 5 */
    int stage;          /* flags & 3 */
    int unknown_10;
    int unknown_14;
    int unknown_18;
    int parameter; /* the number of diffuse values a layer is compared with */

    bool HasNoVariantAndFlag(void);
    bool HasVertexSkinAlt(void);
    void Initialize(struct nushadermtldesc_s *d, NUSHADER_INTPTR material, unsigned int f, int param);
    bool HasLayer(int which);
    bool HasDiffuse(int which);
    int GetVertexFlags(void);
};

extern PCSHADERSEMANTIC pc_shader_semantics[98];

/* nushaderkey.cpp: the 32 bit key a shader is cached under (the CRC-16 of its description's
 * relevant fields, backwards and forwards). */
void NuShaderObjectKeyGenerate3(unsigned int *key, PC_SHADER_MATERIAL_FILTER_VIEW *filter);
void NuShaderObjectKeyGenerate4(unsigned int *key, struct nushadermtldesc_s *desc, NUSHADER_INTPTR material, unsigned int flags,
                                int parameter);
unsigned short Crc16(const unsigned char *data, int length);
short Crc16Reverse(const unsigned char *data, int length);

void NuShaderObjectUnInit(PCSHADEROBJECT *obj);
void PCShaderBind(PCSHADEROBJECT *obj);

/* The shader builder's memory (shader_buffer_allocator.cpp). A bump allocator over a block
 * it owns or was given, and a growing text buffer over either. */
/* A child arena's size (VirtualStackAllocator(parent, size)): cl's where pointers are 4 bytes. Where they are 8, sized
 * by measurement (docs/64bit.md 5, step 8c): what the arenas hold (the parsed shader source on the compiler's stack,
 * the dictionary's variables in arena_b, a compile's expansion in arena_a) takes 1.29 to 1.38 times its i686 bytes,
 * so each is cl's size times its measured ratio, rounded up to 1 KB, which keeps the original's own headroom over
 * its i686 peak. The compiler's stack when it doesn't own its source (0x14000, never built in the runs measured)
 * stays at twice cl's. */
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ != 4
#define BH_ARENA(size) ((size) == 0x3000 ? 0x4400 : (size) == 0x2800 ? 0x3400 : (size) == 0x25800 ? 0x34000 : (size) * 2)
#else
#define BH_ARENA(size) (size)
#endif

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
    /* The text itself. ParseFile (0x58e330) reads the pointer through an inline: the original keeps it in
     * its own register (0x58e3bd mov eax,[esi]; lea ecx,[eax+ebp], and [ecx+eax] at 0x58e3f2). */
    char *GetBuffer(void) {
        return buffer;
    }
    void Resize(int size);
    void AppendBytes(const char *data, int n);
    void WriteBytes(int offset, const char *data, int n);
    void AppendText(const char *text);
    void AppendInt(int value);
};

#endif
