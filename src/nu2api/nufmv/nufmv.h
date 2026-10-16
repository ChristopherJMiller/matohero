#ifndef NUFMV_H
#define NUFMV_H

#include "nutypes.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Full-motion video (nu2api/nufmv). The PS2 plays MPEG streams (nufmv/ps2/); the PC
 * plays Bink movies (nufmv/pc/Bink/dsplay_bink.cpp). Types are the PS2's. */

typedef enum {
    NUFMV_CMD_OK = 0,
    NUFMV_CMD_QUIT = 1,
    NUFMV_CMD_QUITFADE = 2,
    NUFMV_CMD_CNT = 3
} NUFMV_CMD;

typedef NUFMV_CMD fmvcbfn(void);

/* NuFmvPlayV's arguments: tokens, each followed by its value, ending with
 * NUFMV_PLAYTOK_END. */
typedef enum {
    NUFMV_PLAYTOK_NULL = 0,
    NUFMV_PLAYTOK_END = 1,
    NUFMV_PLAYTOK_FILENAME = 2,
    NUFMV_PLAYTOK_HASAUDIO = 3,
    NUFMV_PLAYTOK_ASPECT = 4,
    NUFMV_PLAYTOK_SUBFILE = 5,
    NUFMV_PLAYTOK_SUBFONT = 6,
    NUFMV_PLAYTOK_CALLBACK = 7,
    NUFMV_PLAYTOK_BUFFER = 8,
    NUFMV_PLAYTOK_USERNDRSTREAMBUFFER = 9,
    NUFMV_PLAYTOK_DOUBLEBUFFER = 10,
    NUFMV_PLAYTOK_AUDIOCHANNEL = 11,
    NUFMV_PLAYTOK_DATFILE = 12,
    NUFMV_PLAYTOK_KEEPSTREAMS = 13,
    NUFMV_PLAYTOK_SETVOLUME = 14,
    NUFMV_PLAYTOK_RENDER_CALLBACK = 15,
    NUFMV_PLAYTOK_CNT = 16
} NUFMV_PLAYTOK;

typedef struct nufmvmtl_s {
    struct numtl_s *mtl;
    float uv_top;
    float uv_bottom;
    float uv_left;
    float uv_right;
} NUFMVMTL;

typedef enum {
    NUFMVMTLUPDATE_OK = 0,
    NUFMVMTLUPDATE_END = 1,
    NUFMVMTLUPDATE_ERROR = 2,
    NUFMVMTLUPDATE_WAIT = 3,
    NUFMVMTLUPDATE_CNT = 4
} NUFMVMTLUPDATE;

int NuFmvPlayV(NUFMV_PLAYTOK tokid, ...);
void NuFmvMtlRewind(NUFMVMTL *fmv);

#ifdef __cplusplus
}
#endif

#endif
