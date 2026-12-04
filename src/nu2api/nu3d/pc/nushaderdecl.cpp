#include "d3dCalls.h"
extern "C" {
#include "numtl.h"
}

/* The vertex declarations the shaders use, one per combination of the vertex's parts (its
 * normal, tangent, binormal, colours, UV sets, skinning weights and second position) that a
 * material's shader flags select; made when first asked for. */

#define D3DDECLTYPE_UBYTE4 5
#define D3DDECLTYPE_UBYTE4N 8

// GLOBAL: BIONICLE 0x351fc50
void *pc_vertex_declarations_by_flags[19440];

/* The declaration for a material's shader flags. */
// FUNCTION: BIONICLE 0x58b470
extern "C" void *NuPCShaderLookup(unsigned int flags) {
    int unlit = ~flags & 1;
    int normal;
    int tangent;
    int binormal;
    int colour0;
    int colour1;
    int uvsets;
    int weights;
    int indices;
    int position2;
    int index;
    void **slot;
    int n;
    short offset;
    int i;
    D3DVERTEXELEMENT9 *q;
    D3DVERTEXELEMENT9 *e;
    D3DVERTEXELEMENT9 el[20];

    normal = ((flags & 8) || (flags & 0x880000)) ? 2 : (flags >> 2) & 1;
    binormal = ((flags & 0x80) != 0) ? 2 : (flags >> 6) & 1;
    tangent = ((flags & 0x20) || (flags & 0x1000000)) ? 2 : (flags >> 4) & 1;
    colour0 = (flags >> 8) & 1;
    colour1 = (flags & 0x600) != 0;
    uvsets = (flags >> 11) & 7;
    weights = (flags & 0x8000) ? 2 : (flags >> 14) & 1;
    indices = (flags & 0x20000) ? 2 : (flags >> 16) & 1;
    position2 = (flags >> 22) & 1;
    index = ((((((((normal + unlit * 3) * 3 + tangent) * 3 + binormal) * 2 + colour0) * 2 + colour1) * 5 + uvsets) * 3 + weights) * 3 + indices) * 2 + position2;
    slot = &pc_vertex_declarations_by_flags[index];
    if (*slot == NULL) {
        el[0].Stream = 0;
        el[0].Offset = 0;
        el[0].Type = D3DDECLTYPE_FLOAT3;
        el[0].Method = 0;
        el[0].Usage = D3DDECLUSAGE_POSITION;
        el[0].UsageIndex = 0;
        n = 1;
        offset = 12;
        switch (normal) {
        case 1:
            el[n].Stream = 0;
            el[n].Offset = offset;
            el[n].Type = D3DDECLTYPE_FLOAT3;
            el[n].Method = 0;
            el[n].Usage = D3DDECLUSAGE_NORMAL;
            el[n].UsageIndex = 0;
            n++;
            offset += 12;
            break;
        case 2:
            el[n].Stream = 0;
            el[n].Offset = offset;
            el[n].Type = D3DDECLTYPE_UBYTE4N;
            el[n].Method = 0;
            el[n].Usage = D3DDECLUSAGE_NORMAL;
            el[n].UsageIndex = 0;
            n++;
            offset += 4;
            break;
        }
        switch (tangent) {
        case 1:
            el[n].Offset = offset;
            el[n].Stream = 0;
            el[n].Type = D3DDECLTYPE_FLOAT3;
            el[n].Method = 0;
            el[n].Usage = D3DDECLUSAGE_TANGENT;
            el[n].UsageIndex = 0;
            n++;
            offset += 12;
            break;
        case 2:
            el[n].Offset = offset;
            el[n].Stream = 0;
            el[n].Type = D3DDECLTYPE_UBYTE4N;
            el[n].Method = 0;
            el[n].Usage = D3DDECLUSAGE_TANGENT;
            el[n].UsageIndex = 0;
            n++;
            offset += 4;
            break;
        }
        switch (binormal) {
        case 1:
            el[n].Offset = offset;
            el[n].Stream = 0;
            el[n].Type = D3DDECLTYPE_FLOAT3;
            el[n].Method = 0;
            el[n].Usage = D3DDECLUSAGE_BINORMAL;
            el[n].UsageIndex = 0;
            n++;
            offset += 12;
            break;
        case 2:
            el[n].Offset = offset;
            el[n].Stream = 0;
            el[n].Type = D3DDECLTYPE_UBYTE4N;
            el[n].Method = 0;
            el[n].Usage = D3DDECLUSAGE_BINORMAL;
            el[n].UsageIndex = 0;
            n++;
            offset += 4;
            break;
        }
        if (colour0 != 0) {
            el[n].Offset = offset;
            el[n].Stream = 0;
            el[n].Type = D3DDECLTYPE_D3DCOLOR;
            el[n].Method = 0;
            el[n].Usage = D3DDECLUSAGE_COLOR;
            el[n].UsageIndex = 0;
            n++;
            offset += 4;
        }
        if (colour1 != 0) {
            el[n].Offset = offset;
            el[n].Stream = 0;
            el[n].Type = D3DDECLTYPE_D3DCOLOR;
            el[n].Method = 0;
            el[n].Usage = D3DDECLUSAGE_COLOR;
            el[n].UsageIndex = 1;
            n++;
            offset += 4;
        }
        i = 0;
        if (uvsets > 0) {
            q = &el[n];
            n += uvsets;
            do {
                q->Offset = offset;
                q->Stream = 0;
                q->Type = D3DDECLTYPE_FLOAT2;
                q->Method = 0;
                q->Usage = D3DDECLUSAGE_TEXCOORD;
                q->UsageIndex = i;
                q++;
                offset += 8;
                i++;
            } while (i < uvsets);
        }
        switch (weights) {
        case 1:
            el[n].Offset = offset;
            el[n].Stream = 0;
            el[n].Type = D3DDECLTYPE_FLOAT2;
            el[n].Method = 0;
            el[n].Usage = D3DDECLUSAGE_BLENDWEIGHT;
            el[n].UsageIndex = 0;
            n++;
            offset += 8;
            break;
        case 2:
            el[n].Offset = offset;
            el[n].Stream = 0;
            el[n].Type = D3DDECLTYPE_UBYTE4N;
            el[n].Method = 0;
            el[n].Usage = D3DDECLUSAGE_BLENDWEIGHT;
            el[n].UsageIndex = 0;
            n++;
            offset += 4;
            break;
        }
        switch (indices) {
        case 1:
            el[n].Offset = offset;
            el[n].Stream = 0;
            el[n].Type = D3DDECLTYPE_FLOAT3;
            el[n].Method = 0;
            el[n].Usage = D3DDECLUSAGE_BLENDINDICES;
            el[n].UsageIndex = 0;
            n++;
            break;
        case 2:
            el[n].Offset = offset;
            el[n].Stream = 0;
            el[n].Type = D3DDECLTYPE_UBYTE4;
            el[n].Method = 0;
            el[n].Usage = D3DDECLUSAGE_BLENDINDICES;
            el[n].UsageIndex = 0;
            n++;
            break;
        }
        switch (position2) {
        case 1:
            el[n].Stream = 1;
            el[n].Offset = 0;
            el[n].Type = D3DDECLTYPE_FLOAT3;
            el[n].Method = 0;
            el[n].Usage = D3DDECLUSAGE_POSITION;
            el[n].UsageIndex = 1;
            n++;
            break;
        }
        e = &el[n];
        e->Stream = 0xff;
        e->Offset = 0;
        e->Type = D3DDECLTYPE_UNUSED;
        e->Method = 0;
        e->Usage = 0;
        e->UsageIndex = 0;
        d3dCreateVertexDeclaration(el, slot);
    }
    return *slot;
}
