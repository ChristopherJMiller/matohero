/* The music path (ogg.h; docs/linux.md 2.6). Ours, on stb_vorbis (stb_vorbis.c, public domain or MIT).
 *
 * The game streams music and cut-scene speech from RIFF/WAVE files with the extension .wgt
 * (nusound.cpp's WavReader: a 12-byte header, the fmt and data chunks found by seeking, then reads of
 * whole frames at data_start + frame * block). The Windows installer makes them from the shipped .ogg
 * files with oggdec (Ogg2Wav.exe), so a copy of the game from the disc has only the .ogg. Here a .wgt
 * that isn't there is the .ogg beside it, served as the WAVE file oggdec would have written: the canonical
 * 44-byte header and 16-bit PCM in the .ogg's channels and rate, decoded as it is read. A read where the
 * last one ended decodes on; anywhere else (the game's loops back to the start, a start time) seeks
 * the decoder to that frame. */
#include "ogg.h"

#include <ctype.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "../shim/shim.h"

#define STB_VORBIS_HEADER_ONLY
#include "stb_vorbis.c"

/* Frames decoded at a time, and kept for reads that come back over them. */
#define CHUNK 4096

typedef struct {
    struct bh_handle h;
    stb_vorbis *v;
    unsigned channels, rate, block;
    unsigned long long frames, size; /* PCM frames; the file's bytes */
    unsigned char header[44];
    unsigned long long pos;
    /* Decoded frames [chunk_start, chunk_start + chunk_count), and the decoder's next frame. */
    short *chunk;
    unsigned long long chunk_start, next;
    unsigned chunk_count;
} bh_ogg;

static void put32(unsigned char *p, unsigned v) {
    p[0] = (unsigned char)v;
    p[1] = (unsigned char)(v >> 8);
    p[2] = (unsigned char)(v >> 16);
    p[3] = (unsigned char)(v >> 24);
}

static void put16(unsigned char *p, unsigned v) {
    p[0] = (unsigned char)v;
    p[1] = (unsigned char)(v >> 8);
}

void *bh_ogg_open(const char *name) {
    char ogg_name[PATH_MAX], native[PATH_MAX];
    size_t n = strlen(name);
    stb_vorbis_info info;
    stb_vorbis *v;
    bh_ogg *o;
    int error = 0;

    if (n < 4 || n >= sizeof(ogg_name) || name[n - 4] != '.' || tolower((unsigned char)name[n - 3]) != 'w' ||
        tolower((unsigned char)name[n - 2]) != 'g' || tolower((unsigned char)name[n - 1]) != 't') {
        return NULL;
    }
    memcpy(ogg_name, name, n - 3);
    memcpy(ogg_name + n - 3, "ogg", 4);
    if (bh_path_native(ogg_name, 0, native, sizeof(native)) == NULL) {
        return NULL;
    }
    v = stb_vorbis_open_filename(native, &error, NULL);
    if (v == NULL) {
        if (error != VORBIS_file_open_failure) {
            bh_port_log("music: \"%s\": stb_vorbis can't decode it (error %d)", native, error);
        }
        return NULL;
    }
    info = stb_vorbis_get_info(v);
    o = calloc(1, sizeof(*o));
    if (o == NULL || info.channels < 1 || info.channels > 2 ||
        (o->chunk = malloc((size_t)CHUNK * info.channels * sizeof(short))) == NULL) {
        bh_port_log("music: \"%s\": %d channels, not opened", native, info.channels);
        free(o);
        stb_vorbis_close(v);
        return NULL;
    }
    o->h.kind = BH_OGG_MAGIC;
    o->v = v;
    o->channels = (unsigned)info.channels;
    o->rate = info.sample_rate;
    o->block = o->channels * 2;
    o->frames = (unsigned long long)stb_vorbis_stream_length_in_samples64(v);
    if (o->frames * o->block > 0xffffffffull - 44) {
        o->frames = (0xffffffffull - 44) / o->block;
    }
    o->size = 44 + o->frames * o->block;
    memcpy(o->header, "RIFF", 4);
    put32(o->header + 4, (unsigned)(o->size - 8));
    memcpy(o->header + 8, "WAVEfmt ", 8);
    put32(o->header + 16, 16);
    put16(o->header + 20, 1);
    put16(o->header + 22, o->channels);
    put32(o->header + 24, o->rate);
    put32(o->header + 28, o->rate * o->block);
    put16(o->header + 32, o->block);
    put16(o->header + 34, 16);
    memcpy(o->header + 36, "data", 4);
    put32(o->header + 40, (unsigned)(o->frames * o->block));
    bh_port_log("music: \"%s\" for \"%s\": %u channels, %u Hz, %llu frames (%.1f s)", native, name, o->channels,
                o->rate, o->frames, (double)o->frames / o->rate);
    return o;
}

/* Decodes the chunk that starts at frame (seeking if the decoder is elsewhere); 0 on an error or at the end. */
static int decode_chunk(bh_ogg *o, unsigned long long frame) {
    int got;

    if (frame != o->next) {
        if (!stb_vorbis_seek64(o->v, (stb_vorbis_int64)frame)) {
            bh_port_log("music: seek to frame %llu failed (error %d)", frame, stb_vorbis_get_error(o->v));
            return 0;
        }
        o->next = frame;
    }
    got = stb_vorbis_get_samples_short_interleaved(o->v, (int)o->channels, o->chunk, (int)(CHUNK * o->channels));
    o->chunk_start = frame;
    o->chunk_count = got > 0 ? (unsigned)got : 0;
    o->next = frame + o->chunk_count;
    return o->chunk_count != 0;
}

int bh_ogg_read(void *handle, void *buffer, unsigned size, unsigned *got) {
    bh_ogg *o = handle;
    unsigned char *out = buffer;
    unsigned done = 0;

    while (done < size && o->pos < o->size) {
        unsigned long long left = o->size - o->pos;
        unsigned n = size - done < left ? size - done : (unsigned)left;

        if (o->pos < 44) {
            if (n > 44 - o->pos) {
                n = (unsigned)(44 - o->pos);
            }
            memcpy(out + done, o->header + o->pos, n);
        } else {
            unsigned long long byte = o->pos - 44, frame = byte / o->block, offset;

            if (frame < o->chunk_start || frame >= o->chunk_start + o->chunk_count) {
                /* Decode on from the chunk before, or seek. */
                unsigned long long from = frame >= o->chunk_start + o->chunk_count &&
                                                  frame < o->chunk_start + o->chunk_count + CHUNK &&
                                                  o->next == o->chunk_start + o->chunk_count
                                              ? o->next
                                              : frame;

                while (decode_chunk(o, from) && frame >= o->chunk_start + o->chunk_count) {
                    from = o->next;
                }
                if (frame < o->chunk_start || frame >= o->chunk_start + o->chunk_count) {
                    /* The stream ended early: silence to the length its last page gave. */
                    memset(out + done, 0, n);
                    o->pos += n;
                    done += n;
                    continue;
                }
            }
            offset = byte - o->chunk_start * o->block;
            if (n > o->chunk_count * o->block - offset) {
                n = (unsigned)(o->chunk_count * o->block - offset);
            }
            memcpy(out + done, (unsigned char *)o->chunk + offset, n);
        }
        o->pos += n;
        done += n;
    }
    *got = done;
    return 1;
}

long long bh_ogg_seek(void *handle, long long offset, int method) {
    bh_ogg *o = handle;
    long long base = method == 1 ? (long long)o->pos : method == 2 ? (long long)o->size : 0;

    if (base + offset < 0) {
        return -1;
    }
    o->pos = (unsigned long long)(base + offset);
    return (long long)o->pos;
}

void bh_ogg_close(void *handle) {
    bh_ogg *o = handle;

    stb_vorbis_close(o->v);
    free(o->chunk);
    o->h.kind = 0;
    free(o);
}
