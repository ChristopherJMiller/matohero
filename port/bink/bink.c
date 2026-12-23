/* binkw32 for the Linux build (docs/linux.md 2.5): the movies through FFmpeg's Bink 1 demuxer and
 * decoders (libavformat, libavcodec), behind the 11 functions the movie player imports (bink.h).
 *
 * The game reads Width, Height, Frames and FrameNum (1 for the first frame) and drives it as Bink
 * is driven: BinkWait until the frame is due, BinkDoFrame to decode it, BinkCopyToBufferRect into
 * each locked texture tile, BinkNextFrame; BinkGoto rewinds the in-game material movies.
 *
 * Sound (L3): the audio track BinkSetSoundTrack named for the next BinkOpen with BINKSNDTRACK (a track ID,
 * the demuxer's stream id; track 0 otherwise) is decoded by FFmpeg's binkaudio decoders as its packets come
 * in the file, between the video frames, and played by the port's mixer (port/mixer) as a queue, at
 * BinkSetVolume's level (linear, 32768 the file's own). Nothing plays unless BinkSetSoundSystem was called
 * (dsplay_bink.cpp does, with the game's DirectSound). The audio starts with the first frame and the frames
 * follow it (BinkWait); BinkClose logs where the wall clock and the audio ended.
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

#include "../mixer/mixer.h"
#include "../shim/shim.h"

#define BINKSNDTRACK 0x00004000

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
    /* Sound: the track's stream (-1 for none), its decoder and the mixer's queue. */
    int audio;
    AVCodecContext *audio_codec;
    AVFrame *audio_frame;
    bh_mix_queue *queue;
    float *samples;
    unsigned samples_size;
    unsigned long long audio_decoded;
    unsigned long long waits; /* BinkWait calls (the movie loop's iterations) */
    unsigned long long audio_over; /* decoded samples beyond full scale (the mix clips them) */
    /* The audio clock's last reading (media seconds since the frame clock_frame) and when it was read. */
    double anchor_media;
    unsigned long long anchor_wall;
} bh_bink;

/* BinkSetSoundSystem was called; the track BinkSetSoundTrack asked for. */
static int sound_on;
static unsigned int sound_track;

static unsigned long long now_us(void) {
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (unsigned long long)ts.tv_sec * 1000000ull + (unsigned long long)(ts.tv_nsec / 1000);
}

/* An audio packet of the track into the mixer's queue, as interleaved floats. */
static void decode_audio(bh_bink *b, AVPacket *packet) {
    if (avcodec_send_packet(b->audio_codec, packet) < 0) {
        return;
    }
    while (avcodec_receive_frame(b->audio_codec, b->audio_frame) == 0) {
        AVFrame *f = b->audio_frame;
        unsigned channels = (unsigned)f->ch_layout.nb_channels, n = (unsigned)f->nb_samples, i, c;

        if (channels < 1 || channels > 2 || n == 0) {
            continue;
        }
        if (b->samples_size < n * channels) {
            free(b->samples);
            b->samples_size = n * channels;
            b->samples = malloc(b->samples_size * sizeof(float));
            if (b->samples == NULL) {
                b->samples_size = 0;
                return;
            }
        }
        for (i = 0; i < n; i++) {
            for (c = 0; c < channels; c++) {
                float v;

                switch (f->format) {
                case AV_SAMPLE_FMT_FLTP:
                    v = ((const float *)f->extended_data[c])[i];
                    break;
                case AV_SAMPLE_FMT_FLT:
                    v = ((const float *)f->extended_data[0])[i * channels + c];
                    break;
                case AV_SAMPLE_FMT_S16P:
                    v = ((const short *)f->extended_data[c])[i] / 32768.0f;
                    break;
                case AV_SAMPLE_FMT_S16:
                    v = ((const short *)f->extended_data[0])[i * channels + c] / 32768.0f;
                    break;
                default:
                    v = 0.0f;
                    break;
                }
                b->samples[i * channels + c] = v;
                if (v > 1.0f || v < -1.0f) {
                    b->audio_over++;
                }
            }
        }
        bh_mix_queue_push(b->queue, b->samples, n);
        b->audio_decoded += n;
    }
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
        } else if (b->packet->stream_index == b->audio && b->queue != NULL) {
            decode_audio(b, b->packet);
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
    b->audio = -1;
    if (sound_on) {
        unsigned int track = flags & BINKSNDTRACK ? sound_track : 0, i, tracks = 0;
        const AVCodec *audio_decoder;

        for (i = 0; i < b->format->nb_streams; i++) {
            AVStream *as = b->format->streams[i];

            if (as->codecpar->codec_type == AVMEDIA_TYPE_AUDIO) {
                tracks++;
                if ((unsigned int)as->id == track && b->audio < 0) {
                    b->audio = (int)i;
                }
            }
        }
        if (b->audio >= 0) {
            AVStream *as = b->format->streams[b->audio];

            audio_decoder = avcodec_find_decoder(as->codecpar->codec_id);
            if (audio_decoder == NULL || (b->audio_codec = avcodec_alloc_context3(audio_decoder)) == NULL ||
                avcodec_parameters_to_context(b->audio_codec, as->codecpar) < 0 ||
                avcodec_open2(b->audio_codec, audio_decoder, NULL) < 0 || (b->audio_frame = av_frame_alloc()) == NULL ||
                (b->queue = bh_mix_queue_new((unsigned)as->codecpar->sample_rate,
                                             (unsigned)as->codecpar->ch_layout.nb_channels)) == NULL) {
                bh_port_log("BinkOpen(\"%s\"): audio track %u not decoded", name, track);
                avcodec_free_context(&b->audio_codec);
                av_frame_free(&b->audio_frame);
                b->audio = -1;
            } else {
                bh_port_log("BinkOpen(\"%s\"): audio track %u of %u (stream %d, %s), %d Hz, %d channels", name, track,
                            tracks, b->audio, audio_decoder->name, as->codecpar->sample_rate,
                            as->codecpar->ch_layout.nb_channels);
            }
        } else if (tracks != 0) {
            bh_port_log("BinkOpen(\"%s\"): no audio track %u (%u tracks): silent", name, track, tracks);
        }
    }
    b->clock_start = b->anchor_wall = now_us();
    b->clock_frame = 1;
    bh_port_log("BinkOpen(\"%s\", %#x) -> \"%s\": %ux%u, %u frames at %.3f fps", name, flags, native, b->Width,
                b->Height, b->Frames, b->fps);
    return b;
}

void WINAPI BinkClose(void *bink) {
    bh_bink *b = bink;

    if (b == NULL) {
        return;
    }
    if (b->queue != NULL) {
        unsigned rate = (unsigned)b->audio_codec->sample_rate;
        double wall = (now_us() - b->clock_start) / 1e6 + (b->clock_frame - 1) / b->fps;
        double audio = (double)bh_mix_queue_played(b->queue) / rate;

        /* Where the clocks ended: the wall clock's since BinkOpen, and the audio's (what the mixer played). */
        bh_port_log("BinkClose: at frame %u of %u, %.3f s; audio %.3f s played of %.3f s decoded (%u frames queued); "
                    "%llu BinkWait calls; %llu samples decoded beyond full scale",
                    b->FrameNum, b->Frames, wall, audio, (double)b->audio_decoded / rate, bh_mix_queue_queued(b->queue),
                    b->waits, b->audio_over);
        bh_mix_queue_free(b->queue);
    } else {
        bh_port_log("BinkClose: at frame %u of %u; %llu BinkWait calls", b->FrameNum, b->Frames, b->waits);
    }
    avcodec_free_context(&b->audio_codec);
    av_frame_free(&b->audio_frame);
    free(b->samples);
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

/* Nonzero while the current frame isn't due yet: frame n is shown (n - 1) / fps after the first, on a clock that
 * restarts at BinkOpen and BinkGoto. With sound it is the audio's, as binkw32 times frames by its sound: the
 * frames the mixer has played of the track (the files carry about 0.75 s of audio ahead of the frames, so it
 * doesn't run dry while frames are decoded); while nothing is queued it runs on from its last reading by the
 * wall clock. Without sound, the wall clock from BinkOpen. */
int WINAPI BinkWait(void *bink) {
    bh_bink *b = bink;
    double due = (b->FrameNum - b->clock_frame) / b->fps;
    unsigned long long now = now_us();

    b->waits++;
    if (b->queue != NULL) {
        double media;

        if (bh_mix_queue_queued(b->queue) != 0) {
            media = (double)bh_mix_queue_played(b->queue) / b->audio_codec->sample_rate;
            b->anchor_media = media;
            b->anchor_wall = now;
        } else {
            media = b->anchor_media + (now - b->anchor_wall) / 1e6;
        }
        return media < due;
    }
    return now < b->clock_start + (unsigned long long)(due * 1e6);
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
        if (b->queue != NULL) {
            avcodec_flush_buffers(b->audio_codec);
        }
    }
    /* The audio clock starts again with the frame clock (a forward jump plays the skipped frames' audio). */
    if (b->queue != NULL) {
        bh_mix_queue_clear(b->queue);
    }
    b->FrameNum = frame;
    b->clock_start = b->anchor_wall = now_us();
    b->anchor_media = 0;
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

/* Sound: the game's DirectSound is the mixer's anyway, so the sound system only turns sound on and starts the
 * output. */

int WINAPI BinkSetSoundSystem(void *open, unsigned int param) {
    BH_STUB("(%p, %#x) = 1 (the port's mixer)", open, param);
    /* The game calls this before its own sound starts (param is its DirectSound object, NULL then), and binkw32
     * then opens DirectSound itself: the mixer starts here too. */
    bh_mix_start();
    sound_on = 1;
    return 1;
}

/* What BinkSetSoundSystem would call to open the DirectSound output: not needed. */
void *WINAPI BinkOpenDirectSound(unsigned int param) {
    BH_STUB("(%#x) = NULL", param);
    return NULL;
}

/* 0 silent, 32768 the track's own level (65536 twice it): a linear gain. */
void WINAPI BinkSetVolume(void *bink, unsigned int track, int volume) {
    bh_bink *b = bink;

    if (b != NULL && b->queue != NULL && (b->audio < 0 || (unsigned int)b->format->streams[b->audio]->id == track)) {
        bh_mix_queue_set_gain(b->queue, (volume < 0 ? 0 : volume) / 32768.0f);
    }
}

/* The track ID the next BinkOpen with BINKSNDTRACK plays (the game asks for one). */
void WINAPI BinkSetSoundTrack(unsigned int total_tracks, unsigned int *tracks) {
    BH_STUB("(%u, track %u)", total_tracks, tracks != NULL ? tracks[0] : 0);
    sound_track = total_tracks != 0 && tracks != NULL ? tracks[0] : 0;
}
