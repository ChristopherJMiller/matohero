#ifndef VUVEC_H
#define VUVEC_H

/* The Dyno SDK's vector and matrix (gameapi/DynoSDK on the PS2): the VU's 128-bit
 * registers, so 16-byte aligned. PS2 names and layouts, C++ only; the PS2 has many more
 * inline methods, added here as they're needed. This header's name is ours. */

struct __declspec(align(16)) VuVec {
    float x;
    float y;
    float z;
    float w;

    VuVec() {
    }
    VuVec(float vx, float vy, float vz) {
        x = vx;
        y = vy;
        z = vz;
        w = 1.0f;
    }

    void Set(float vx, float vy, float vz) {
        x = vx;
        y = vy;
        z = vz;
        w = 1.0f;
    }

    VuVec &operator=(const VuVec &v) {
        x = v.x;
        y = v.y;
        z = v.z;
        w = v.w;
        return *this;
    }

    /* The scaled vector; w is left unset. */
    VuVec operator*(float s) {
        VuVec r;
        r.x = x * s;
        r.y = y * s;
        r.z = z * s;
        return r;
    }

    /* The sum and difference; w is left unset. */
    VuVec operator+(const VuVec &v) const {
        VuVec r;
        r.x = v.x + x;
        r.y = v.y + y;
        r.z = v.z + z;
        return r;
    }
    VuVec operator-(const VuVec &v) const {
        VuVec r;
        r.x = x - v.x;
        r.y = y - v.y;
        r.z = z - v.z;
        return r;
    }

    float Dot(const VuVec &v) const {
        return x * v.x + y * v.y + z * v.z;
    }

    float Magnitude();
};

struct __declspec(align(16)) VuMtx {
    float m[4][4];
};

#endif
