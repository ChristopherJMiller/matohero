#ifndef NUDEBUG_PC_H
#define NUDEBUG_PC_H

/* The PC's on-screen debug and warning box (nudebug_pc.cpp, not decompiled yet): the exe
 * has one, PCNativeWarningDebugState, whose address PCGraphicsFatalDiagnostic takes.
 * Names and layout follow opensagadev/saga-pc (src/nu2api/nuerror_gen.h, GPL-3.0); the
 * box's corners match what Initialize (0x5859d0) stores, and the size the gap to
 * nu_keyboard_owner (0x508 bytes). */

typedef struct PC_NATIVE_DEBUG_HEADER {
    int first;                   /* +0x00 */
    int second;                  /* +0x04 */
    int third;                   /* +0x08 */
    int font_size;               /* +0x0c */
    char label[128];             /* +0x10 */
    unsigned int unknown_colour; /* +0x90 */
    unsigned int face_colour;    /* +0x94 */
    unsigned int high_colour;    /* +0x98 */
    unsigned int low_colour;     /* +0x9c */
    unsigned int inner_colour;   /* +0xa0 */
} PC_NATIVE_DEBUG_HEADER;

typedef struct PC_NATIVE_DEBUG_VERTEX {
    float x, y, z, w;
    unsigned int colour;
} PC_NATIVE_DEBUG_VERTEX;

typedef struct PC_NATIVE_DEBUG_STATE {
    unsigned char initialised;               /* +0x000 */
    unsigned char enabled;                   /* +0x001 */
    unsigned char unknown_002[2];
    int unknown_004;                         /* +0x004 */
    int unknown_008;                         /* +0x008 */
    int unknown_00c;                         /* +0x00c */
    PC_NATIVE_DEBUG_HEADER header;           /* +0x010 */
    PC_NATIVE_DEBUG_HEADER *current_header;  /* +0x0b4 */
    float top;                               /* +0x0b8 */
    float left;                              /* +0x0bc */
    float right;                             /* +0x0c0 */
    float bottom;                            /* +0x0c4 */
    PC_NATIVE_DEBUG_VERTEX vertices[54];     /* +0x0c8 */
    int log_file;                            /* +0x500 */
    unsigned char write_log;                 /* +0x504 */
    unsigned char unknown_505[3];
#ifdef __cplusplus
    void Initialize(void);
#endif
} PC_NATIVE_DEBUG_STATE;

#ifdef __cplusplus
extern "C" {
#endif
extern PC_NATIVE_DEBUG_STATE PCNativeWarningDebugState;
#ifdef __cplusplus
}
#endif

#endif
