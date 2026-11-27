extern "C" {
#include "numtl.h"
}
#include "nushader.h"

/* The shader cache's view of a material's shader description (names after saga-pc's
 * PC_SHADER_MATERIAL_FILTER_VIEW; written from our own assembly). */

/* True for the plain pass of a description with one of the flags in bits 6 and 7. */
// FUNCTION: BIONICLE 0x58cd20
int PC_SHADER_MATERIAL_FILTER_VIEW::HasNoVariantAndFlag(void) {
    if (stage != 0) {
        return 0;
    }
    if ((desc->unknown_100 & 0xc0) == 0) {
        return 0;
    }
    return 1;
}

/* True if the vertex format has skin weights (bits 16 and 17) and the alternative skin
 * (bit 22). */
// FUNCTION: BIONICLE 0x58dc30
int PC_SHADER_MATERIAL_FILTER_VIEW::HasVertexSkinAlt(void) {
    unsigned int f;

    f = desc->unknown_100;
    if ((f & 0x30000) && (f & 0x400000)) {
        return 1;
    }
    return 0;
}

/* Takes a description, its material, flags (bits 0-1: the stage; 4 and 5: which of the
 * description's passes use the extra blend) and the diffuse parameter, and works out what
 * the shader needs from them. */
// FUNCTION: BIONICLE 0x58dc50
void PC_SHADER_MATERIAL_FILTER_VIEW::Initialize(struct nushadermtldesc_s *d, int material, unsigned int f, int param) {
    int a;
    int b;
    int c;
    unsigned int extra;

    unknown_04 = material;
    parameter = param;
    desc = d;
    flags = f;
    stage = f & 3;
    extra = f & 0x10;
    a = 0;
    if (stage != 0 && (((d->unknown_100 & 0xc) || (d->flags & 1)) && !((d->unknown_100 >> 18) & 1))) {
        a = 1;
    }
    unknown_10 = a;
    b = 0;
    if ((f & 0x20) && !((d->unknown_100 >> 18) & 1)) {
        b = 1;
    }
    c = stage == 0;
    unknown_14 = b;
    unknown_18 = c;
    if (extra || a) {
        c = 2;
    }
    unknown_18 = c;
    if (stage == 0) {
        c = ((d->flags >> 19) & 1) ? 2 : c;
    }
    unknown_18 = c;
    if (b) {
        c = 3;
    }
    unknown_18 = c;
}

/* True if layer 0 to 3 of the description is in use (layer 0 unless its bit 15 is set; the
 * others by their flag bit and a texture other than -1). Only for the plain pass. */
// FUNCTION: BIONICLE 0x58dd10
bool PC_SHADER_MATERIAL_FILTER_VIEW::HasLayer(int which) {
    if (stage == 0) {
        switch (which) {
        case 0:
            return !((desc->flags >> 15) & 1);
        case 1:
            return (desc->flags & 0x40) && *((unsigned char *)desc + 0x44) != 0xff;
        case 2:
            return (desc->flags & 0x80) && *((unsigned char *)desc + 0x45) != 0xff;
        case 3:
            return (desc->flags & 0x100) && *((unsigned char *)desc + 0x46) != 0xff;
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
unsigned int PC_SHADER_MATERIAL_FILTER_VIEW::GetVertexFlags(void) {
    unsigned int f;
    unsigned int r;
    unsigned int skin;

    f = desc->unknown_100;
    r = 0;
    if ((f >> 18) & 1) {
        r = 1;
    }
    skin = (f >> 16) & 1;
    if ((skin || (f & 0x20000)) && !(f & 0x400000)) {
        r |= 2;
    }
    if (stage == 0 && (int)((f >> 9) & 3) >= 1) {
        r |= 4;
    }
    if (stage == 0 && (int)((f >> 9) & 3) >= 2) {
        r |= 8;
    }
    if (stage == 0 && (int)((f >> 9) & 3) >= 3) {
        r |= 0x10;
    }
    if (stage == 0 && (f & 0xc0)) {
        r |= 0x20;
    }
    if ((skin || (f & 0x20000)) && (f & 0x400000)) {
        r |= 0x40;
    }
    if ((f >> 19) & 1) {
        r |= 0x80;
    }
    if (unknown_10) {
        r |= 0x100;
    }
    if (stage == 0) {
        r |= 0x200;
    }
    if ((f >> 24) & 1) {
        r |= 0x400;
    }
    if (stage == 0 && (f & 0x30)) {
        r |= 0x800;
    }
    return r;
}
