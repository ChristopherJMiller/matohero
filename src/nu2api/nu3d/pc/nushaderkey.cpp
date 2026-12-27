#include <string.h>
extern "C" {
#include "numtl.h"
}
#include "nushader.h"

/* The key a shader is cached under (names after opensagadev/saga-pc's nushaderkey.cpp,
 * written from our own assembly). */


/* The key is the bytes of what the description has that selects a shader, written out one
 * byte at a time (the original serialises each word so the key doesn't depend on the
 * platform's byte order). */
static __inline void PutInt(unsigned char *p, int v) {
    p[0] = (unsigned char)v;
    p[1] = (unsigned char)(v >> 8);
    p[2] = (unsigned char)(v >> 16);
    p[3] = (unsigned char)(v >> 24);
}

static __inline void PutFloat(unsigned char *p, unsigned int v) {
    p[0] = (unsigned char)v;
    p[1] = (unsigned char)(v >> 8);
    p[2] = (unsigned char)(v >> 16);
    p[3] = (unsigned char)(v >> 24);
}

static __inline int LayerUsed(NUSHADERMTLDESC *d) {
    if (d->layer_tid[0] == -1 && d->layer_tid[1] == -1 && d->layer_tid[2] == -1 && d->layer_tid[3] == -1) {
        return 0;
    }
    return 1;
}

static __inline bool FlagsBit6(unsigned int f) {
    return f >> 6 & 1;
}

static __inline int Stage0Bit(PC_SHADER_MATERIAL_FILTER_VIEW *f, int n) {
    if (f->stage == 0) {
        return f->desc->flags >> n & 1;
    }
    return 0;
}

static __inline int Greater(int a, int b) {
    int r;

    r = a > b;
    return r;
}

static __inline bool Stage0Greater(PC_SHADER_MATERIAL_FILTER_VIEW *f) {
    return f->stage != 0 ? false : (f->desc->specular_tex > f->parameter);
}

/* A float's bits, as the key takes them (the original reads the words as ints). */
#define DESC_BITS(f) (*(const unsigned int *)&(f))

/* The key for a filter view: the high 16 bits are the CRC of the key bytes backwards, the
 * low 16 the CRC forwards. */
// FUNCTION: BIONICLE 0x58cd40
void NuShaderObjectKeyGenerate3(unsigned int *key, PC_SHADER_MATERIAL_FILTER_VIEW *filter) {
    unsigned char k[0x91];
    NUSHADERMTLDESC *desc;
    int i;

    desc = filter->desc;
    memset(k, 0, sizeof(k));
    k[0xc] = 1;
    if (filter->stage == 0 && (desc->bits.flag6 || desc->bits.flag7)) {
        k[0x18] = (desc->bitangent_flip != 0) + 1;
    } else {
        k[0x18] = 0;
    }
    PutInt(&k[0], filter->flags);
    PutInt(&k[8], filter->stage ? 0x1000 : (int)(desc->flags & 0xfffffe3f));
    PutInt(&k[4], filter->GetVertexFlags());
    if ((char)Stage0Bit(filter, 0) || (char)Stage0Bit(filter, 1)) {
        k[0xd] = desc->surface_uvset;
    } else {
        k[0xd] = 0;
    }
    if (Stage0Greater(filter)) {
        k[0xe] = desc->specular_uvset;
    } else {
        k[0xe] = 0;
    }
    k[0xf] = filter->HasDiffuse(0) != 0;
    k[0x10] = filter->HasDiffuse(1) ? desc->layer1_uvset : 0;
    k[0x11] = filter->HasDiffuse(2) ? desc->layer2_uvset : 0;
    k[0x12] = filter->HasDiffuse(3) ? desc->layer3_uvset : 0;
    if ((char)Stage0Bit(filter, 13) || (char)Stage0Bit(filter, 14)) {
        k[0x13] = desc->vtf_normal_uvset;
    } else {
        k[0x13] = 0;
    }
    k[0x14] = filter->HasLayer(1) ? desc->layer1_combine : 0;
    k[0x15] = filter->HasLayer(2) ? desc->layer2_combine : 0;
    k[0x16] = filter->HasLayer(3) ? desc->layer3_combine : 0;
    k[0x17] = (char)LayerUsed(filter->desc) != 0;
    if (FlagsBit6(filter->flags)) {
        for (i = 0; 4 > i; i++) {
            PutInt(&k[0x19], desc->layer_diffuse[i]);
            PutFloat(&k[0x29 + i * 4], DESC_BITS(desc->layer_alpha[i]));
            PutFloat(&k[0x39 + i * 4], DESC_BITS(desc->layer_k_diffuse[i]));
        }
        PutFloat(&k[0x49], DESC_BITS(desc->vtf_k_height));
        PutFloat(&k[0x4d], DESC_BITS(desc->vtf_k_normal));
        for (i = 0; 4 > i; i++) {
            PutInt(&k[0x51 + i * 4], desc->colour_words[i]);
        }
        for (i = 0; 12 > i; i++) {
            PutFloat(&k[0x61 + i * 4], desc->factor_words[i]);
        }
    }
    *key = (Crc16Reverse(k, 0x91) << 16);
    *key |= Crc16(k, 0x91) & 0xffff;
}

/* The key for a description as the shader cache asks for it. */
// FUNCTION: BIONICLE 0x58d510
void NuShaderObjectKeyGenerate4(unsigned int *key, NUSHADERMTLDESC *desc, NUSHADER_INTPTR material, unsigned int flags, int parameter) {
    PC_SHADER_MATERIAL_FILTER_VIEW filter;

    filter.Initialize(desc, material, flags, parameter);
    NuShaderObjectKeyGenerate3(key, &filter);
}

/* The CRC-16 table (poly 0x1021), filled at startup by crc16_table_init's constructor. */
// GLOBAL: BIONICLE 0x3532e28
unsigned int crc16_table[256];

/* A static object whose constructor fills crc16_table (name ours). The original keeps the
 * first unrolled step's `and edx, 0xffff`, which ours folds away (96%). */
struct Crc16TableInit {
    Crc16TableInit();
};

// FUNCTION: BIONICLE 0x58df10
Crc16TableInit::Crc16TableInit() {
    int i;
    int j;
    int c;
    int crc;

    for (i = 0; i < 256; i++) {
        crc = 0;
        c = i << 8;
        for (j = 0; j < 8; j++) {
            if ((c ^ crc) & 0x8000) {
                crc = (crc << 1) ^ 0x1021;
            } else {
                crc <<= 1;
            }
            crc &= 0xffff;
            c <<= 1;
        }
        crc16_table[i] = crc;
    }
}

// GLOBAL: BIONICLE 0x3533228
static Crc16TableInit crc16_table_init;

// FUNCTION: BIONICLE 0x58e010
unsigned short Crc16(const unsigned char *data, int length) {
    int crc;

    crc = 0xffff;
    while (length > 0) {
        crc = (crc << 8 ^ crc16_table[(crc >> 8 ^ *data) & 0xff]) & 0xffff;
        data++;
        length--;
    }
    return crc;
}

// FUNCTION: BIONICLE 0x58e050
short Crc16Reverse(const unsigned char *data, int length) {
    int crc;

    data += length;
    crc = 0xffff;
    while (length > 0) {
        data--;
        crc = (crc << 8 ^ crc16_table[(crc >> 8 ^ *data) & 0xff]) & 0xffff;
        length--;
    }
    return crc;
}
