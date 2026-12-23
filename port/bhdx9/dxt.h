/* bhdx9: a DXTn (BC1-BC5) block decoder and encoder, our own code from the format's description (the D3D9 and
 * D3D10 documentation of DXT1-DXT5, BC4 and BC5), with the names and signatures of the two libraries Wine's
 * d3dx_helpers.c calls (bcdec.h and stb_dxt.h, which are MIT/public domain code and not copied here). */
#ifndef BHDX9_DXT_H
#define BHDX9_DXT_H

/* A 4x4 block to RGBA8 pixels (bc1-bc3), R8 (bc4) or R8G8 (bc5), dst_row_pitch bytes apart. */
void bcdec_bc1(const void *src, void *dst, int dst_row_pitch);
void bcdec_bc2(const void *src, void *dst, int dst_row_pitch);
void bcdec_bc3(const void *src, void *dst, int dst_row_pitch);
void bcdec_bc4(const void *src, void *dst, int dst_row_pitch);
void bcdec_bc5(const void *src, void *dst, int dst_row_pitch);

/* 16 RGBA8 pixels (row by row) to a DXT1 block (8 bytes), or with alpha to a DXT5 block (16 bytes). mode is
 * ignored (stb_dxt's quality flags). */
void stb_compress_dxt_block(unsigned char *dst, const unsigned char *src, int alpha, int mode);
/* 16 R8 pixels to a BC4 block, 16 R8G8 pixels to a BC5 block. */
void stb_compress_bc4_block(unsigned char *dst, const unsigned char *src);
void stb_compress_bc5_block(unsigned char *dst, const unsigned char *src);

#endif
