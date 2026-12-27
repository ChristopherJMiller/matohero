extern "C" {
#include "numtl.h"
}
#include "nushader.h"

/* The shader cache's view of a material's shader description (names after saga-pc's
 * PC_SHADER_MATERIAL_FILTER_VIEW; written from our own assembly). */

/* The description's bit fields read through inline accessors (the original's shift-and-test
 * code for them; a bit read directly in a condition is a plain test of the mask). */
static __inline bool IsPlain(const NUSHADERDESCBITS &b) {
    return b.plain;
}
static __inline bool IsExtraPass(const NUSHADERDESCFLAGS &b) {
    return b.extra_pass;
}
static __inline bool IsF19(const NUSHADERDESCBITS &b) {
    return b.f19;
}
static __inline bool IsF24(const NUSHADERDESCBITS &b) {
    return b.f24;
}
static __inline bool IsSkin0(const NUSHADERDESCBITS &b) {
    return b.skin0;
}
/* Whether a plain pass's description has n UV sets: the same `stage != 0 ? false : (...)` as
 * HasNoVariantAndFlag, which gives the original's 32-bit result tested as a byte (xor ebx, ebx;
 * setge bl; test bl, bl at 0x58de57). */
static __inline bool HasUVSets(PC_SHADER_MATERIAL_FILTER_VIEW *v, int n) {
    return v->stage != 0 ? false : ((int)v->desc->bits.uvsets >= n);
}

/* The extra-pass bit of a plain pass's description, as an int (the original's `and eax, 1` at
 * 0x58dce6 where a bool gives `test al, 1`; it reads the view's own stage and desc, as
 * shader_compiler.cpp's Stage0Flag16 does). */
static __inline int Stage0ExtraPass(PC_SHADER_MATERIAL_FILTER_VIEW *v) {
    return v->stage == 0 ? v->desc->fb.extra_pass : 0;
}

/* True for the plain pass of a description with one of the flags in bits 6 and 7. */
// FUNCTION: BIONICLE 0x58cd20
bool PC_SHADER_MATERIAL_FILTER_VIEW::HasNoVariantAndFlag(void) {
    return stage != 0 ? false : (desc->bits.flag6 || desc->bits.flag7);
}

/* True if the vertex format has skin weights (bits 16 and 17) and the alternative skin
 * (bit 22). */
// FUNCTION: BIONICLE 0x58dc30
bool PC_SHADER_MATERIAL_FILTER_VIEW::HasVertexSkinAlt(void) {
    NUSHADERDESCBITS f;

    f = desc->bits;
    return (f.skin0 || f.skin1) && f.skin_alt;
}

/* Takes a description, its material, flags (bits 0-1: the stage; 4 and 5: which of the
 * description's passes use the extra blend) and the diffuse parameter, and works out what
 * the shader needs from them. */
// FUNCTION: BIONICLE 0x58dc50
void PC_SHADER_MATERIAL_FILTER_VIEW::Initialize(struct nushadermtldesc_s *d, NUSHADER_INTPTR material, unsigned int f, int param) {
    unsigned int extra;

    unknown_04 = material;
    desc = d;
    flags = f;
    parameter = param;
    stage = f & 3;
    extra = f & 0x10;
    unknown_10 = extra && (d->bits.group_a || d->fb.blend) && !IsPlain(d->bits);
    unknown_14 = (f & 0x20) && !IsPlain(d->bits);
    unknown_18 = stage == 0;
    unknown_18 = (extra || unknown_10) ? 2 : unknown_18;
    unknown_18 = Stage0ExtraPass(this) ? 2 : unknown_18;
    unknown_18 = unknown_14 ? 3 : unknown_18;
}

/* True if layer 0 to 3 of the description is in use (layer 0 unless its bit 15 is set; the
 * others by their flag bit and a texture other than -1). Only for the plain pass. */
// FUNCTION: BIONICLE 0x58dd10
bool PC_SHADER_MATERIAL_FILTER_VIEW::HasLayer(int which) {
    if (stage == 0) {
        switch (which) {
        case 0:
            return !desc->fb.no_layer0;
        case 1:
            if (desc->fb.layer1 && *((unsigned char *)desc + 0x44) != 0xff) {
                return 1;
            }
            return 0;
        case 2:
            return (desc->fb.layer2 && *((unsigned char *)desc + 0x45) != 0xff) ? 1 : 0;
        case 3:
            return (desc->fb.layer3 && *((unsigned char *)desc + 0x46) != 0xff) ? 1 : 0;
        }
    }
    return false;
}

/* True if the description has more diffuse values for layer 0 to 3 than the parameter. */
// FUNCTION: BIONICLE 0x58dd90
bool PC_SHADER_MATERIAL_FILTER_VIEW::HasDiffuse(int which) {
    if (stage != 0) {
        return false;
    }
    switch (which) {
    case 0:
        return desc->unknown_004 > parameter;
    case 1:
        return desc->unknown_008[0] > parameter;
    case 2:
        return desc->unknown_008[1] > parameter;
    case 3:
        return desc->unknown_008[2] > parameter;
    }
    return false;
}

/* The vertex format flags the shader needs: one bit for each of the description's vertex
 * features, depending on the stage. */
// FUNCTION: BIONICLE 0x58de10
int PC_SHADER_MATERIAL_FILTER_VIEW::GetVertexFlags(void) {
    NUSHADERDESCBITS f;
    int r;
    int skin;

    f = desc->bits;
    r = 0;
    if (IsPlain(f)) {
        r = 1;
    }
    skin = IsSkin0(f);
    if ((skin || f.skin1) && !f.skin_alt) {
        r |= 2;
    }
    if (HasUVSets(this, 1)) {
        r |= 4;
    }
    if (HasUVSets(this, 2)) {
        r |= 8;
    }
    if (HasUVSets(this, 3)) {
        r |= 0x10;
    }
    if (stage == 0 && (f.flag6 || f.flag7)) {
        r |= 0x20;
    }
    if ((skin || f.skin1) && f.skin_alt) {
        r |= 0x40;
    }
    if (IsF19(f)) {
        r |= 0x80;
    }
    if (unknown_10) {
        r |= 0x100;
    }
    if (stage == 0) {
        r |= 0x200;
    }
    if (IsF24(f)) {
        r |= 0x400;
    }
    if (stage == 0 && f.f4) {
        r |= 0x800;
    }
    return r;
}
