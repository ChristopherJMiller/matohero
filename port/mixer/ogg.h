/* The music path (docs/linux.md 2.6): a stream's .wgt that isn't there is read from its .ogg, decoded as it is
 * read (port/mixer/ogg.c, on stb_vorbis). file.c's CreateFileA, ReadFile, SetFilePointer and CloseHandle hand
 * such a handle here. */
#ifndef BH_PORT_OGG_H
#define BH_PORT_OGG_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BH_OGG_MAGIC 0x4f474757u

/* For a read of `name` (a Windows path) that found nothing: when it ends in .wgt and the .ogg beside it exists
 * and decodes, a handle (its first member a struct bh_handle of kind BH_OGG_MAGIC) to a WAVE file of the
 * decoded audio, 16-bit PCM in the .ogg's channels and rate, as the installer's Ogg2Wav (oggdec) writes it.
 * NULL otherwise. */
void *bh_ogg_open(const char *name);
/* ReadFile: up to size bytes at the position (fewer at the end); 0 on a decoding error. */
int bh_ogg_read(void *handle, void *buffer, unsigned size, unsigned *got);
/* SetFilePointer: method 0 begin, 1 current, 2 end; the new position, or -1 before the start. */
long long bh_ogg_seek(void *handle, long long offset, int method);
void bh_ogg_close(void *handle);

#ifdef __cplusplus
}
#endif

#endif
