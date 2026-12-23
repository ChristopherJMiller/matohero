/* bhdx9: DXTn (BC1-BC5) blocks, decoded and encoded (dxt.h). Our own code, written from the format's description.
 * The encoder fits the colours' principal axis (a few power iterations on their covariance), takes the extreme
 * projections as the end points and picks each pixel's nearest palette entry: about what stb_dxt's default
 * mode does, which is what Wine's d3dx9 uses for the mip levels it makes (D3DX's own encoder is Microsoft's and
 * differs from both; docs/linux.md 5.4). */
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "dxt.h"

static void rgb565_to_888(unsigned int c, int *rgb)
{
    int r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;

    rgb[0] = (r << 3) | (r >> 2);
    rgb[1] = (g << 2) | (g >> 4);
    rgb[2] = (b << 3) | (b >> 2);
}

static unsigned int rgb888_to_565(const float *rgb)
{
    int r = (int)(rgb[0] * 31.0f / 255.0f + 0.5f), g = (int)(rgb[1] * 63.0f / 255.0f + 0.5f),
        b = (int)(rgb[2] * 31.0f / 255.0f + 0.5f);

    r = r < 0 ? 0 : r > 31 ? 31 : r;
    g = g < 0 ? 0 : g > 63 ? 63 : g;
    b = b < 0 ? 0 : b > 31 ? 31 : b;
    return (r << 11) | (g << 5) | b;
}

/* The four colours of a colour block; three and transparent black when c0 <= c1 in a DXT1 block. */
static void color_palette(unsigned int c0, unsigned int c1, int four, int pal[4][4])
{
    int i;

    rgb565_to_888(c0, pal[0]);
    rgb565_to_888(c1, pal[1]);
    pal[0][3] = pal[1][3] = pal[2][3] = pal[3][3] = 255;
    for (i = 0; i < 3; i++)
    {
        if (four || c0 > c1)
        {
            pal[2][i] = (2 * pal[0][i] + pal[1][i]) / 3;
            pal[3][i] = (pal[0][i] + 2 * pal[1][i]) / 3;
        }
        else
        {
            pal[2][i] = (pal[0][i] + pal[1][i]) / 2;
            pal[3][i] = 0;
        }
    }
    if (!four && c0 <= c1)
        pal[3][3] = 0;
}

static void decode_color(const uint8_t *src, uint8_t *dst, int pitch, int four)
{
    unsigned int c0 = src[0] | (src[1] << 8), c1 = src[2] | (src[3] << 8);
    uint32_t bits = src[4] | (src[5] << 8) | (src[6] << 16) | ((uint32_t)src[7] << 24);
    int pal[4][4], x, y, i;

    color_palette(c0, c1, four, pal);
    for (y = 0; y < 4; y++)
        for (x = 0; x < 4; x++)
            for (i = 0; i < 4; i++)
                dst[y * pitch + x * 4 + i] = (uint8_t)pal[(bits >> (2 * (y * 4 + x))) & 3][i];
}

/* An interpolated 8-bit channel block (DXT5 alpha, BC4, BC5) into every stride-th byte. */
static void decode_channel(const uint8_t *src, uint8_t *dst, int pitch, int stride)
{
    int a0 = src[0], a1 = src[1], pal[8], x, y, i;
    uint64_t bits = 0;

    for (i = 0; i < 6; i++)
        bits |= (uint64_t)src[2 + i] << (8 * i);
    pal[0] = a0;
    pal[1] = a1;
    if (a0 > a1)
        for (i = 1; i < 7; i++)
            pal[i + 1] = ((7 - i) * a0 + i * a1) / 7;
    else
    {
        for (i = 1; i < 5; i++)
            pal[i + 1] = ((5 - i) * a0 + i * a1) / 5;
        pal[6] = 0;
        pal[7] = 255;
    }
    for (y = 0; y < 4; y++)
        for (x = 0; x < 4; x++)
            dst[y * pitch + x * stride] = (uint8_t)pal[(bits >> (3 * (y * 4 + x))) & 7];
}

void bcdec_bc1(const void *src, void *dst, int dst_row_pitch)
{
    decode_color(src, dst, dst_row_pitch, 0);
}

void bcdec_bc2(const void *src, void *dst, int dst_row_pitch)
{
    const uint8_t *s = src;
    uint8_t *d = dst;
    int x, y;

    decode_color(s + 8, d, dst_row_pitch, 1);
    for (y = 0; y < 4; y++)
        for (x = 0; x < 4; x++)
            d[y * dst_row_pitch + x * 4 + 3] = (uint8_t)(((s[y * 2 + x / 2] >> (4 * (x & 1))) & 15) * 17);
}

void bcdec_bc3(const void *src, void *dst, int dst_row_pitch)
{
    decode_color((const uint8_t *)src + 8, dst, dst_row_pitch, 1);
    decode_channel(src, (uint8_t *)dst + 3, dst_row_pitch, 4);
}

void bcdec_bc4(const void *src, void *dst, int dst_row_pitch)
{
    decode_channel(src, dst, dst_row_pitch, 1);
}

void bcdec_bc5(const void *src, void *dst, int dst_row_pitch)
{
    decode_channel(src, dst, dst_row_pitch, 2);
    decode_channel((const uint8_t *)src + 8, (uint8_t *)dst + 1, dst_row_pitch, 2);
}

/* 16 RGBA pixels' colours to a 4-colour block (c0 > c1, as DXT3 and DXT5 need, and DXT1 without its
 * transparent mode). */
static void encode_color(uint8_t *dst, const uint8_t *src)
{
    float mean[3] = {0}, cov[6] = {0}, axis[3] = {1.0f, 1.0f, 1.0f}, lo = 1e30f, hi = -1e30f, e0[3], e1[3], len;
    unsigned int c0, c1, t;
    int pal[4][4], i, j, it;
    uint32_t bits = 0;

    for (i = 0; i < 16; i++)
        for (j = 0; j < 3; j++)
            mean[j] += src[i * 4 + j] / 16.0f;
    for (i = 0; i < 16; i++)
    {
        float d[3] = {src[i * 4] - mean[0], src[i * 4 + 1] - mean[1], src[i * 4 + 2] - mean[2]};

        cov[0] += d[0] * d[0];
        cov[1] += d[0] * d[1];
        cov[2] += d[0] * d[2];
        cov[3] += d[1] * d[1];
        cov[4] += d[1] * d[2];
        cov[5] += d[2] * d[2];
    }
    for (it = 0; it < 8; it++)
    {
        float n[3] = {cov[0] * axis[0] + cov[1] * axis[1] + cov[2] * axis[2],
                      cov[1] * axis[0] + cov[3] * axis[1] + cov[4] * axis[2],
                      cov[2] * axis[0] + cov[4] * axis[1] + cov[5] * axis[2]};

        len = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (len < 1e-6f)
            break;
        for (j = 0; j < 3; j++)
            axis[j] = n[j] / len;
    }
    len = sqrtf(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]);
    for (j = 0; j < 3; j++)
        axis[j] /= len;
    for (i = 0; i < 16; i++)
    {
        float p = (src[i * 4] - mean[0]) * axis[0] + (src[i * 4 + 1] - mean[1]) * axis[1]
                + (src[i * 4 + 2] - mean[2]) * axis[2];

        lo = p < lo ? p : lo;
        hi = p > hi ? p : hi;
    }
    for (j = 0; j < 3; j++)
    {
        e0[j] = mean[j] + axis[j] * hi;
        e1[j] = mean[j] + axis[j] * lo;
    }
    c0 = rgb888_to_565(e0);
    c1 = rgb888_to_565(e1);
    if (c0 < c1)
    {
        t = c0;
        c0 = c1;
        c1 = t;
    }
    if (c0 != c1)
    {
        color_palette(c0, c1, 1, pal);
        for (i = 0; i < 16; i++)
        {
            int best = 0, best_d = 1 << 30, k;

            for (k = 0; k < 4; k++)
            {
                int dr = src[i * 4] - pal[k][0], dg = src[i * 4 + 1] - pal[k][1], db = src[i * 4 + 2] - pal[k][2];
                int d = dr * dr + dg * dg + db * db;

                if (d < best_d)
                {
                    best_d = d;
                    best = k;
                }
            }
            bits |= (uint32_t)best << (2 * i);
        }
    }
    dst[0] = c0 & 0xff;
    dst[1] = c0 >> 8;
    dst[2] = c1 & 0xff;
    dst[3] = c1 >> 8;
    for (i = 0; i < 4; i++)
        dst[4 + i] = (bits >> (8 * i)) & 0xff;
}

/* 16 bytes stride apart to an 8-value interpolated block (a0 > a1). */
static void encode_channel(uint8_t *dst, const uint8_t *src, int stride)
{
    int lo = 255, hi = 0, pal[8], i, k;
    uint64_t bits = 0;

    for (i = 0; i < 16; i++)
    {
        lo = src[i * stride] < lo ? src[i * stride] : lo;
        hi = src[i * stride] > hi ? src[i * stride] : hi;
    }
    dst[0] = (uint8_t)hi;
    dst[1] = (uint8_t)lo;
    if (hi != lo)
    {
        pal[0] = hi;
        pal[1] = lo;
        for (k = 1; k < 7; k++)
            pal[k + 1] = ((7 - k) * hi + k * lo) / 7;
        for (i = 0; i < 16; i++)
        {
            int best = 0, best_d = 1 << 30;

            for (k = 0; k < 8; k++)
            {
                int d = src[i * stride] - pal[k];

                d = d < 0 ? -d : d;
                if (d < best_d)
                {
                    best_d = d;
                    best = k;
                }
            }
            bits |= (uint64_t)best << (3 * i);
        }
    }
    for (i = 0; i < 6; i++)
        dst[2 + i] = (bits >> (8 * i)) & 0xff;
}

void stb_compress_dxt_block(unsigned char *dst, const unsigned char *src, int alpha, int mode)
{
    if (alpha)
    {
        encode_channel(dst, src + 3, 4);
        dst += 8;
    }
    encode_color(dst, src);
}

void stb_compress_bc4_block(unsigned char *dst, const unsigned char *src)
{
    encode_channel(dst, src, 1);
}

void stb_compress_bc5_block(unsigned char *dst, const unsigned char *src)
{
    encode_channel(dst, src, 2);
    encode_channel(dst + 8, src + 1, 2);
}
