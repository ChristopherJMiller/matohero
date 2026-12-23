/* bhdx9: the D3DX 9 math the game calls (docs/linux.md 2.2), D3DX's documented formulas. A
 * D3DXMATRIX is 16 floats, row by row (_11 _12 _13 _14, _21, ...). */
#include <windows.h>

#include <math.h>
#include <string.h>

typedef struct {
    float m[16];
} bh_matrix;

static bh_matrix *identity(bh_matrix *out) {
    memset(out, 0, sizeof(*out));
    out->m[0] = out->m[5] = out->m[10] = out->m[15] = 1.0f;
    return out;
}

/* A left-handed orthographic projection: x in [-w/2, w/2] and y in [-h/2, h/2] to [-1, 1], z in
 * [zn, zf] to [0, 1]. */
bh_matrix *WINAPI D3DXMatrixOrthoLH(bh_matrix *out, float w, float h, float zn, float zf) {
    identity(out);
    out->m[0] = 2.0f / w;
    out->m[5] = 2.0f / h;
    out->m[10] = 1.0f / (zf - zn);
    out->m[14] = zn / (zn - zf);
    return out;
}

bh_matrix *WINAPI D3DXMatrixRotationX(bh_matrix *out, float angle) {
    float s = sinf(angle), c = cosf(angle);

    identity(out);
    out->m[5] = c;
    out->m[6] = s;
    out->m[9] = -s;
    out->m[10] = c;
    return out;
}

bh_matrix *WINAPI D3DXMatrixScaling(bh_matrix *out, float sx, float sy, float sz) {
    identity(out);
    out->m[0] = sx;
    out->m[5] = sy;
    out->m[10] = sz;
    return out;
}
