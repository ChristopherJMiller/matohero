/* binkw32 for the Linux build (docs/linux.md 2.5), stage L1: the movies' video through FFmpeg's
 * Bink 1 demuxer and decoder (libavformat, libavcodec), behind the 11 functions the movie player
 * imports (bink.h). No sound yet: the audio tracks are skipped and the movie runs on its own frame
 * clock (L3 puts Bink audio into the mixer and times the frames by it).
 *
 * The game reads Width, Height, Frames and FrameNum (1 for the first frame) and drives it as Bink
 * is driven: BinkWait until the frame is due, BinkDoFrame to decode it, BinkCopyToBufferRect into
 * each locked texture tile, BinkNextFrame; BinkGoto rewinds the in-game material movies.
 *
 * Colour: Bink's frames are YUV 4:2:0; they are converted with BT.601's studio-range matrix, which
 * is a guess at binkw32's own (to be compared with binkw32.dll's output under Wine, linux.md 5.4). */
#include <windows.h>

#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>

#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "../shim/shim.h"

/* BinkCopyToBufferRect's surface types (the low bits of its flags). */
#define BINKSURFACE24 1
#define BINKSURFACE24R 2
#define BINKSURFACE32 3
#define BINKSURFACE32R 4
#define BINKSURFACE32A 5
#define BINKSURFACE32RA 6
#define BINKSURFACE565 10

typedef struct {
    /* What the game reads (bink.h's BINK). */
    unsigned int Width;
    unsigned int Height;
    unsigned int Frames;
    unsigned int FrameNum;
    /* The decoder. */
    AVFormatContext *format;
    AVCodecContext *codec;
    AVPacket *packet;
    AVFrame *frame;
    int stream;
    /* The frame in `frame` (1-based; 0 for none), and the frame clock. */
    unsigned int decoded;
    double fps;
    unsigned long long clock_start;
    unsigned int clock_frame;
} bh_bink;

static unsigned long long now_us(void) {
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (unsigned long long)ts.tv_sec * 1000000ull + (unsigned long long)(ts.tv_nsec / 1000);
}

/* The next video frame into b->frame; 0 at the end or on an error. */
static int decode_next(bh_bink *b) {
    for (;;) {
        int r = avcodec_receive_frame(b->codec, b->frame);

        if (r == 0) {
            b->decoded++;
            return 1;
        }
        if (r != AVERROR(EAGAIN)) {
            return 0;
        }
        r = av_read_frame(b->format, b->packet);
        if (r < 0) {
            /* The end: drain the decoder. */
            avcodec_send_packet(b->codec, NULL);
            if (avcodec_receive_frame(b->codec, b->frame) == 0) {
                b->decoded++;
                return 1;
            }
            return 0;
        }
        if (b->packet->stream_index == b->stream) {
            avcodec_send_packet(b->codec, b->packet);
        }
        av_packet_unref(b->packet);
    }
}

void *WINAPI BinkOpen(const char *name, unsigned int flags) {
    char native[PATH_MAX];
    const AVCodec *decoder;
    AVStream *st;
    bh_bink *b;

    if (bh_path_native(name, 0, native, sizeof(native)) == NULL) {
        return NULL;
    }
    b = calloc(1, sizeof(*b));
    if (b == NULL) {
        return NULL;
    }
    if (avformat_open_input(&b->format, native, NULL, NULL) < 0 || avformat_find_stream_info(b->format, NULL) < 0) {
        bh_port_log("BinkOpen(\"%s\") -> \"%s\": not opened", name, native);
        if (b->format != NULL) {
            avformat_close_input(&b->format);
        }
        free(b);
        return NULL;
    }
    b->stream = av_find_best_stream(b->format, AVMEDIA_TYPE_VIDEO, -1, -1, &decoder, 0);
    if (b->stream < 0 || (b->codec = avcodec_alloc_context3(decoder)) == NULL ||
        avcodec_parameters_to_context(b->codec, b->format->streams[b->stream]->codecpar) < 0 ||
        avcodec_open2(b->codec, decoder, NULL) < 0) {
        bh_port_log("BinkOpen(\"%s\"): no video decoder", name);
        avcodec_free_context(&b->codec);
        avformat_close_input(&b->format);
        free(b);
        return NULL;
    }
    st = b->format->streams[b->stream];
    b->packet = av_packet_alloc();
    b->frame = av_frame_alloc();
    b->Width = (unsigned int)b->codec->width;
    b->Height = (unsigned int)b->codec->height;
    /* FFmpeg's Bink demuxer gives the header's frame count as the stream's duration. */
    b->Frames = st->nb_frames > 0 ? (unsigned int)st->nb_frames : st->duration > 0 ? (unsigned int)st->duration : 1;
    b->FrameNum = 1;
    b->fps = st->avg_frame_rate.num > 0 && st->avg_frame_rate.den > 0 ? av_q2d(st->avg_frame_rate)
             : st->time_base.num > 0                                   ? 1.0 / av_q2d(st->time_base)
                                                                       : 30.0;
    b->clock_start = now_us();
    b->clock_frame = 1;
    bh_port_log("BinkOpen(\"%s\", %#x) -> \"%s\": %ux%u, %u frames at %.3f fps (video only)", name, flags, native,
                b->Width, b->Height, b->Frames, b->fps);
    return b;
}

void WINAPI BinkClose(void *bink) {
    bh_bink *b = bink;

    if (b == NULL) {
        return;
    }
    bh_port_log("BinkClose: at frame %u of %u", b->FrameNum, b->Frames);
    av_frame_free(&b->frame);
    av_packet_free(&b->packet);
    avcodec_free_context(&b->codec);
    avformat_close_input(&b->format);
    free(b);
}

/* Decodes the current frame (FrameNum), skipping any the game stepped past without decoding. */
int WINAPI BinkDoFrame(void *bink) {
    bh_bink *b = bink;

    while (b->decoded < b->FrameNum) {
        if (!decode_next(b)) {
            return 0;
        }
    }
    return 0;
}

void WINAPI BinkNextFrame(void *bink) {
    bh_bink *b = bink;

    if (b->FrameNum < b->Frames) {
        b->FrameNum++;
    }
}

/* Nonzero while the current frame isn't due yet: frame n is shown (n - 1) / fps after the first,
 * on a clock that restarts at BinkOpen and BinkGoto. */
int WINAPI BinkWait(void *bink) {
    bh_bink *b = bink;
    unsigned long long due = b->clock_start + (unsigned long long)((b->FrameNum - b->clock_frame) * 1000000.0 / b->fps);

    return now_us() < due;
}

/* To a frame: back to the start and forward again (the in-game movies only rewind). */
void WINAPI BinkGoto(void *bink, unsigned int frame, int flags) {
    bh_bink *b = bink;

    if (frame < 1) {
        frame = 1;
    }
    if (frame > b->Frames) {
        frame = b->Frames;
    }
    if (frame <= b->decoded) {
        av_seek_frame(b->format, b->stream, 0, AVSEEK_FLAG_BACKWARD | AVSEEK_FLAG_FRAME);
        avcodec_flush_buffers(b->codec);
        b->decoded = 0;
    }
    b->FrameNum = frame;
    b->clock_start = now_us();
    b->clock_frame = frame;
}

static unsigned char clamp255(int v) {
    return (unsigned char)(v < 0 ? 0 : v > 255 ? 255 : v);
}

/* The rectangle (src_x, src_y, src_w, src_h) of the decoded frame to dest at (dest_x, dest_y), in
 * the surface type the flags give: 32-bit BGRx (BINKSURFACE32, D3DFMT_X8R8G8B8) and the like. */
int WINAPI BinkCopyToBufferRect(void *bink, void *dest, int dest_pitch, unsigned int dest_height, unsigned int dest_x,
                                unsigned int dest_y, unsigned int src_x, unsigned int src_y, unsigned int src_w,
                                unsigned int src_h, unsigned int flags) {
    static int logged;
    bh_bink *b = bink;
    AVFrame *f = b->frame;
    unsigned int type = flags & 0xf, x, y;
    int bpp = type == BINKSURFACE24 || type == BINKSURFACE24R ? 3 : type == BINKSURFACE565 ? 2 : 4;
    int swap = type == BINKSURFACE24R || type == BINKSURFACE32R || type == BINKSURFACE32RA;

    if (!logged) {
        logged = 1;
        bh_port_log("BinkCopyToBufferRect: surface type %u, pitch %d, rect (%u, %u) %ux%u", type, dest_pitch, src_x,
                    src_y, src_w, src_h);
    }
    if (b->decoded == 0 || f->data[0] == NULL) {
        return 0;
    }
    if (src_x + src_w > b->Width) {
        src_w = src_x < b->Width ? b->Width - src_x : 0;
    }
    if (src_y + src_h > b->Height) {
        src_h = src_y < b->Height ? b->Height - src_y : 0;
    }
    for (y = 0; y < src_h; y++) {
        const unsigned char *py = f->data[0] + (size_t)(src_y + y) * f->linesize[0];
        const unsigned char *pu = f->data[1] + (size_t)((src_y + y) >> 1) * f->linesize[1];
        const unsigned char *pv = f->data[2] + (size_t)((src_y + y) >> 1) * f->linesize[2];
        const unsigned char *pa = f->format == AV_PIX_FMT_YUVA420P ? f->data[3] + (size_t)(src_y + y) * f->linesize[3]
                                                                   : NULL;
        unsigned char *out = (unsigned char *)dest + (size_t)(dest_y + y) * dest_pitch + (size_t)dest_x * bpp;

        for (x = 0; x < src_w; x++) {
            unsigned int sx = src_x + x;
            int c = (py[sx] - 16) * 298, d = pu[sx >> 1] - 128, e = pv[sx >> 1] - 128;
            unsigned char r = clamp255((c + 409 * e + 128) >> 8);
            unsigned char g = clamp255((c - 100 * d - 208 * e + 128) >> 8);
            unsigned char bl = clamp255((c + 516 * d + 128) >> 8);

            if (bpp == 2) {
                unsigned short p = (unsigned short)(((r >> 3) << 11) | ((g >> 2) << 5) | (bl >> 3));

                memcpy(out, &p, 2);
            } else {
                out[0] = swap ? r : bl;
                out[1] = g;
                out[2] = swap ? bl : r;
                if (bpp == 4) {
                    out[3] = pa != NULL ? pa[sx] : 0xff;
                }
            }
            out += bpp;
        }
    }
    return 0;
}

/* Sound: none yet (L3). */

int WINAPI BinkSetSoundSystem(void *open, unsigned int param) {
    BH_STUB("(%p, %#x) = 1 (no sound yet)", open, param);
    return 1;
}

void *WINAPI BinkOpenDirectSound(unsigned int param) {
    BH_STUB("(%#x) = NULL", param);
    return NULL;
}

void WINAPI BinkSetVolume(void *bink, unsigned int track, int volume) {
}

void WINAPI BinkSetSoundTrack(unsigned int total_tracks, unsigned int *tracks) {
    BH_STUB("(%u, track %u)", total_tracks, tracks != NULL ? tracks[0] : 0);
}
