#include "Geoms/BoxGeom.h"
#include "Toolkit/DynoDraw.h"

/* A box shape (PS2: gameapi/DynoSDK/Geoms/BoxGeom.cpp). */

// SYNTHETIC: BIONICLE 0x59fde0
// BoxGeom::`scalar deleting destructor'

// SYNTHETIC: BIONICLE 0x59fe10
// BoxGeom::~BoxGeom

// FUNCTION: BIONICLE 0x59f240
void BoxGeom::InitBox(const VuVec &e) {
    Extents.x = e.x;
    Extents.y = e.y;
    Extents.z = e.z;
}

// FUNCTION: BIONICLE 0x59f260
void BoxGeom::GetMinMax(VuVec &min, VuVec &max) {
    min = Position() - Radius;
    max = Position() + Radius;
}

// FUNCTION: BIONICLE 0x59f7d0
void BoxGeom::Render() {
    Transform->m[0][3] = 0.0f;
    Transform->m[1][3] = 0.0f;
    Transform->m[2][3] = 0.0f;
    Transform->m[3][3] = 1.0f;
    VuVec e(Extents.x, Extents.y, Extents.z);
    RenderBox(*Transform, e, 0xff00ffff);
}

// FUNCTION: BIONICLE 0x59fd40
float BoxGeom::Volume() {
    return Extents.z * Extents.y * Extents.x * 8.0f;
}

// FUNCTION: BIONICLE 0x59fd50
void BoxGeom::GetInertiaTensor(float Mass, VuMtx &I) {
    float a = Extents.x + Extents.x;
    float b = Extents.y + Extents.y;
    float c = Extents.z + Extents.z;
    /* The zeroing stores stay even though the diagonal is stored after them. */
    volatile float *z = &I.m[0][0];
    z[0] = 0.0f;
    z[1] = 0.0f;
    z[2] = 0.0f;
    z[3] = 0.0f;
    z[4] = 0.0f;
    z[5] = 0.0f;
    z[6] = 0.0f;
    z[7] = 0.0f;
    z[8] = 0.0f;
    z[9] = 0.0f;
    z[10] = 0.0f;
    z[11] = 0.0f;
    z[12] = 0.0f;
    z[13] = 0.0f;
    z[14] = 0.0f;
    z[15] = 0.0f;
    float c2 = c * c;
    float b2 = b * b;
    float k = Mass * (1.0f / 12.0f);
    I.m[0][0] = (b2 + c2) * k;
    float a2 = a * a;
    I.m[1][1] = (c2 + a2) * k;
    I.m[2][2] = (a2 + b2) * k;
}

// FUNCTION: BIONICLE 0x5a0630
Geom *BoxGeom::Clone() {
    VuVec e;
    GetExtents(e);
    return new BoxGeom(e);
}
