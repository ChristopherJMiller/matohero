/* binkw32 for the Linux build, stage L0 (docs/linux.md 7): the 11 functions the movie player
 * imports (bink.h), logged; no movie opens. L1 plays them through FFmpeg (port/bink). */
#include <windows.h>

#include "shim.h"

void *WINAPI BinkOpen(const char *name, unsigned int flags) {
    BH_STUB("(\"%s\", %#x) = NULL (L0: no movies)", name, flags);
    return NULL;
}

void WINAPI BinkClose(void *bink) {
    BH_STUB("(%p)", bink);
}

int WINAPI BinkDoFrame(void *bink) {
    BH_STUB("(%p) = 0", bink);
    return 0;
}

void WINAPI BinkNextFrame(void *bink) {
    BH_STUB("(%p)", bink);
}

int WINAPI BinkWait(void *bink) {
    BH_STUB("(%p) = 0", bink);
    return 0;
}

void WINAPI BinkGoto(void *bink, unsigned int frame, int flags) {
    BH_STUB("(%p, %u, %#x)", bink, frame, flags);
}

int WINAPI BinkCopyToBufferRect(void *bink, void *dest, int dest_pitch, unsigned int dest_height, unsigned int dest_x,
                                unsigned int dest_y, unsigned int src_x, unsigned int src_y, unsigned int src_w,
                                unsigned int src_h, unsigned int flags) {
    BH_STUB("(%p) = 0", bink);
    return 0;
}

int WINAPI BinkSetSoundSystem(void *open, unsigned int param) {
    BH_STUB("(%p, %#x) = 0", open, param);
    return 0;
}

void *WINAPI BinkOpenDirectSound(unsigned int param) {
    BH_STUB("(%#x) = NULL", param);
    return NULL;
}

void WINAPI BinkSetVolume(void *bink, unsigned int track, int volume) {
    BH_STUB("(%p, %u, %d)", bink, track, volume);
}

void WINAPI BinkSetSoundTrack(unsigned int total_tracks, unsigned int *tracks) {
    BH_STUB("(%u)", total_tracks);
}
