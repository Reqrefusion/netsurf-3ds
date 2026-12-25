/*
 * Software video backend for the 3DS video module.
 *
 * Used on Azahar and on the original 3DS, where MVD hardware H.264 decode
 * is either unavailable or not emulated. FFmpeg decodes H.264 and AAC,
 * swscale converts video to RGBA, libswresample produces stereo PCM16 and
 * NDSP plays it.
 */
#define video_module_open        sw_video_module_open
#define video_module_close       sw_video_module_close
#define video_module_update      sw_video_module_update
#define video_module_frame       sw_video_module_frame
#define video_module_frame_id    sw_video_module_frame_id
#define video_module_frame_format sw_video_module_frame_format
#define video_module_play        sw_video_module_play
#define video_module_pause       sw_video_module_pause
#define video_module_toggle      sw_video_module_toggle
#define video_module_is_playing  sw_video_module_is_playing
#define video_module_is_ended    sw_video_module_is_ended
#define video_module_seek        sw_video_module_seek
#define video_module_position    sw_video_module_position
#define video_module_duration    sw_video_module_duration
#define video_module_set_volume  sw_video_module_set_volume
#define video_module_volume      sw_video_module_volume
#define video_module_error       sw_video_module_error

#include "video_module.h"

/* Implemented by video_player.c; kept as a local prototype so this backend
 * does not need the fbtk/libnsfb headers. */
extern void fb_video_log(const char *fmt, ...);

#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/imgutils.h>
#include <libavutil/error.h>
#include <libavutil/opt.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

#define SW_NWB                 16
#define SW_AUDIO_BUF_FRAMES    1024
#define SW_PCM_FRAMES          4096
#define SW_RING_FRAMES         32768   /* power of two, stereo frames */
#define SW_FQ                  6       /* decoded frames waiting to present */

struct VideoModule {
    AVFormatContext *fmt;
    AVIOContext *avio;
    FILE *file;
    AVCodecContext *dec;
    AVPacket *pkt;
    AVFrame *frm;
    struct SwsContext *sws;
    int src_w;
    int src_h;
    enum AVPixelFormat src_fmt;
    int *x_map;
    int *y_map;
    int vstream;
    int out_w;
    int out_h;
    int out_stride;
    uint8_t *out;
    uint8_t *fbuf[SW_FQ];
    double slot_pts[SW_FQ];
    int dq_head, dq_tail, dq_count;
    Thread thread;
    LightLock lock;
    bool thread_ok;
    volatile bool quit;
    bool dec_paused;
    volatile bool seek_req;
    volatile bool seek_done;
    double seek_target;
    volatile double clock_now;
    volatile bool clock_valid;
    double out_pts;
    double last_present_pts;
    double last_late;
    int dropped;
    uint32_t frame_id;
    bool have_frame;
    bool eof;
    bool pkt_pending;
    bool flush_sent;
    bool playing;
    bool ended;
    double frame_pts;
    double frame_interval;
    double duration;
    double clock_base;
    u64 clock_t0;
    bool clock_running;
    int last_log_sec;

    /* Audio. */
    bool audio_only;
    bool has_audio;
    bool ndsp_ok;
    bool a_started;
    bool a_gate;
    bool a_eof;
    bool a_seeking;
    double a_skip_until;
    int astream;
    AVFormatContext *afmt;
    AVIOContext *aavio;
    FILE *afile;
    AVPacket *apkt;
    AVCodecContext *adec;
    AVFrame *afrm;
    SwrContext *aswr;
    int16_t *apcm;
    int a_rate;
    int16_t *ring;
    unsigned ring_r;
    unsigned ring_w;
    int16_t *abuf[SW_NWB];
    ndspWaveBuf awb[SW_NWB];
    int aslot_ns[SW_NWB];
    long long a_played;
    double a_base;
    u64 a_t0;
    double apos;
    u64 apos_tick;
    long long apos_played;
    u64 apos_played_tick;
    float volume;

    char error[192];
};

static void sw_decoder_thread(void *arg);
static void sw_decoder_do_seek(VideoModule *vm, double seconds);

/* Phase-locked presentation clock, the same idea as the moflex ring
 * engine: run on smooth real time and gently pull toward the DSP position
 * instead of stepping a_played buffer by buffer. */
static void
sw_clock_poll(VideoModule *vm)
{
    u64 now;
    double dt;
    double audio;

    if (vm == NULL || !vm->has_audio || !vm->ndsp_ok)
        return;

    now = svcGetSystemTick();
    if (vm->apos_tick == 0)
        vm->apos_tick = now;
    dt = (double)(now - vm->apos_tick) / (double)SYSCLOCK_ARM11;
    vm->apos_tick = now;

    if (vm->playing && !vm->a_gate) {
        /* Do not let the picture run away if the DSP stopped consuming
         * (an underrun or a suspended audio channel). */
        if (vm->a_played != vm->apos_played) {
            vm->apos_played = vm->a_played;
            vm->apos_played_tick = now;
        } else if (!vm->a_eof && vm->apos_played_tick != 0 &&
                (double)(now - vm->apos_played_tick) /
                (double)SYSCLOCK_ARM11 > 0.250) {
            dt = 0.0;
        }
        vm->apos += dt;
    }

    if (!vm->a_eof) {
        audio = vm->a_base + (double)vm->a_played / (double)vm->a_rate;
        if (vm->apos < audio)
            vm->apos += (audio - vm->apos) / 8.0;
        else if (vm->apos > audio + 0.100)
            vm->apos -= (vm->apos - audio - 0.100) / 8.0;
    }
}

static double
sw_now(VideoModule *vm)
{
    if (vm->has_audio && vm->ndsp_ok)
        return vm->apos;
    return vm->clock_base +
        (vm->clock_running ?
         (double)(osGetTime() - vm->clock_t0) / 1000.0 : 0.0);
}

/* Preserved across video_module_close() so the UI can show why opening
 * failed even though the failed instance has already been freed. */
static char sw_last_error[192];

static void
sw_set_error(VideoModule *vm, const char *msg)
{
    snprintf(sw_last_error, sizeof(sw_last_error), "%.*s",
            (int)sizeof(sw_last_error) - 1, msg);
    if (vm != NULL)
        snprintf(vm->error, sizeof(vm->error), "%.*s",
                (int)sizeof(vm->error) - 1, msg);
}

static void
sw_set_av_error(VideoModule *vm, const char *what, int err)
{
    char detail[AV_ERROR_MAX_STRING_SIZE];
    char msg[192];

    if (av_strerror(err, detail, sizeof(detail)) < 0)
        snprintf(detail, sizeof(detail), "error %d", err);
    snprintf(msg, sizeof(msg), "%s: %s", what, detail);
    sw_set_error(vm, msg);
}

static bool
sw_setup_sws(VideoModule *vm, int w, int h, enum AVPixelFormat fmt)
{
    float scale;
    int ow, oh;

    if (w <= 0 || h <= 0)
        return false;

    scale = 400.0f / (float)w;
    if (scale > 240.0f / (float)h)
        scale = 240.0f / (float)h;
    if (scale > 1.0f)
        scale = 1.0f;

    ow = (int)((float)w * scale);
    oh = (int)((float)h * scale);
    if (ow < 2) ow = 2;
    if (oh < 2) oh = 2;
    if (ow > 400) ow = 400;
    if (oh > 240) oh = 240;

    vm->out = malloc((size_t)ow * (size_t)oh * 4);
    if (vm->out == NULL)
        return false;

    {
        int i;
        for (i = 0; i < SW_FQ; i++) {
            vm->fbuf[i] = malloc((size_t)ow * (size_t)oh * 4);
            if (vm->fbuf[i] == NULL) {
                while (i-- > 0)
                    free(vm->fbuf[i]);
                free(vm->out);
                vm->out = NULL;
                return false;
            }
        }
    }

    vm->src_w = w;
    vm->src_h = h;
    vm->src_fmt = fmt;
    vm->x_map = malloc((size_t)ow * sizeof(int));
    vm->y_map = malloc((size_t)oh * sizeof(int));
    if (vm->x_map != NULL && vm->y_map != NULL) {
        int i;
        for (i = 0; i < ow; i++)
            vm->x_map[i] = (i * w) / ow;
        for (i = 0; i < oh; i++)
            vm->y_map[i] = (i * h) / oh;
    }

    vm->sws = sws_getContext(w, h, fmt, ow, oh, AV_PIX_FMT_RGBA,
            SWS_POINT, NULL, NULL, NULL);
    if (vm->sws == NULL) {
        int i;
        for (i = 0; i < SW_FQ; i++) {
            free(vm->fbuf[i]);
            vm->fbuf[i] = NULL;
        }
        free(vm->x_map); vm->x_map = NULL;
        free(vm->y_map); vm->y_map = NULL;
        free(vm->out);
        vm->out = NULL;
        return false;
    }
    vm->out_w = ow;
    vm->out_h = oh;
    vm->out_stride = ow * 4;
    vm->dq_head = vm->dq_tail = vm->dq_count = 0;
    return true;
}

static inline uint32_t
sw_pack_yuv_rgba(int y, int r_uv, int g_uv, int b_uv)
{
    int r = (y + r_uv) >> 8;
    int g = (y + g_uv) >> 8;
    int b = (y + b_uv) >> 8;
    if ((unsigned)r > 255u) r = r < 0 ? 0 : 255;
    if ((unsigned)g > 255u) g = g < 0 ? 0 : 255;
    if ((unsigned)b > 255u) b = b < 0 ? 0 : 255;
    return 0xFF000000u | ((uint32_t)b << 16) | ((uint32_t)g << 8) | (uint32_t)r;
}

/* Fast fixed-point BT.601 YUV420P -> RGBA8888 converter/scaler for ARM11.
 * Avoids FFmpeg's slow generic C sws_scale path on 3DS (no NEON). */
static void
sw_convert_frame(VideoModule *vm, const AVFrame *frm, uint8_t *dst_bytes)
{
    enum AVPixelFormat fmt = (enum AVPixelFormat)frm->format;

    if ((fmt == AV_PIX_FMT_YUV420P || fmt == AV_PIX_FMT_YUVJ420P) &&
            frm->width == vm->src_w && frm->height == vm->src_h &&
            vm->x_map != NULL && vm->y_map != NULL) {
        const uint8_t *y_plane = frm->data[0];
        const uint8_t *u_plane = frm->data[1];
        const uint8_t *v_plane = frm->data[2];
        int ys = frm->linesize[0];
        int us = frm->linesize[1];
        int vs = frm->linesize[2];
        uint32_t *dst = (uint32_t *)(void *)dst_bytes;
        int ow = vm->out_w;
        int oh = vm->out_h;

        if (ow == vm->src_w && oh == vm->src_h) {
            /* 1:1 fast path: 2x2 pixels share one chroma sample. */
            int y, x;
            for (y = 0; y + 1 < oh; y += 2) {
                const uint8_t *y0 = y_plane + y * ys;
                const uint8_t *y1 = y0 + ys;
                const uint8_t *u_row = u_plane + (y >> 1) * us;
                const uint8_t *v_row = v_plane + (y >> 1) * vs;
                uint32_t *d0 = dst + y * ow;
                uint32_t *d1 = d0 + ow;

                for (x = 0; x + 1 < ow; x += 2) {
                    int u = (int)u_row[x >> 1] - 128;
                    int v = (int)v_row[x >> 1] - 128;
                    int r_uv = 359 * v;
                    int g_uv = -88 * u - 183 * v;
                    int b_uv = 454 * u;
                    int c00 = ((int)y0[x]) << 8;
                    int c01 = ((int)y0[x + 1]) << 8;
                    int c10 = ((int)y1[x]) << 8;
                    int c11 = ((int)y1[x + 1]) << 8;

                    d0[x]     = sw_pack_yuv_rgba(c00, r_uv, g_uv, b_uv);
                    d0[x + 1] = sw_pack_yuv_rgba(c01, r_uv, g_uv, b_uv);
                    d1[x]     = sw_pack_yuv_rgba(c10, r_uv, g_uv, b_uv);
                    d1[x + 1] = sw_pack_yuv_rgba(c11, r_uv, g_uv, b_uv);
                }
            }
            return;
        } else {
            /* Scaled fast path using precomputed x_map/y_map. */
            const int *xm = vm->x_map;
            const int *ym = vm->y_map;
            int y, x;

            for (y = 0; y < oh; y++) {
                int sy = ym[y];
                const uint8_t *yr = y_plane + sy * ys;
                const uint8_t *ur = u_plane + (sy >> 1) * us;
                const uint8_t *vr = v_plane + (sy >> 1) * vs;
                uint32_t *d = dst + y * ow;

                for (x = 0; x < ow; x++) {
                    int sx = xm[x];
                    int c = ((int)yr[sx]) << 8;
                    int u = (int)ur[sx >> 1] - 128;
                    int v = (int)vr[sx >> 1] - 128;
                    d[x] = sw_pack_yuv_rgba(c, 359 * v,
                            -88 * u - 183 * v, 454 * u);
                }
            }
            return;
        }
    }

    {
        uint8_t *dst = dst_bytes;
        int stride = vm->out_stride;
        sws_scale(vm->sws, (const uint8_t * const *)frm->data,
                frm->linesize, 0, frm->height, &dst, &stride);
    }
}

static int sw_io_read(void *opaque, uint8_t *buf, int size);
static int64_t sw_io_seek(void *opaque, int64_t offset, int whence);

/*
 * Audio: AAC packets are decoded as the demuxer hands them to us, resampled
 * to stereo PCM16 and stored in a ring buffer. NDSP wave buffers are filled
 * from that ring. This keeps decoding on the main thread and only the final
 * playback in the DSP.
 */
static void
sw_audio_append(VideoModule *vm, const int16_t *pcm, int frames)
{
    int space;
    int i;

    if (vm->ring == NULL)
        return;
    space = SW_RING_FRAMES - (int)(vm->ring_w - vm->ring_r);
    if (frames > space)
        frames = space;
    for (i = 0; i < frames; i++) {
        unsigned idx = (vm->ring_w + (unsigned)i) & (SW_RING_FRAMES - 1);
        vm->ring[idx * 2] = pcm[i * 2];
        vm->ring[idx * 2 + 1] = pcm[i * 2 + 1];
    }
    vm->ring_w += (unsigned)frames;
}

static void
sw_audio_feed(VideoModule *vm, const AVPacket *pkt)
{
    AVRational tb;
    int ret;

    if (!vm->has_audio || vm->adec == NULL)
        return;

    tb = vm->afmt->streams[vm->astream]->time_base;

    ret = avcodec_send_packet(vm->adec, pkt);
    if (ret < 0 && ret != AVERROR(EAGAIN))
        return;

    for (;;) {
        double t = 0.0;
        int64_t ts;

        ret = avcodec_receive_frame(vm->adec, vm->afrm);
        if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF)
            break;
        if (ret < 0)
            break;

        ts = vm->afrm->best_effort_timestamp;
        if (ts == AV_NOPTS_VALUE)
            ts = vm->afrm->pts;
        if (ts != AV_NOPTS_VALUE)
            t = (double)ts * av_q2d(tb);

        /* After a seek, drop decoded frames that end before the target so
         * audio does not restart ahead of the picture. */
        if (vm->a_seeking &&
                t + (double)vm->afrm->nb_samples /
                    (double)vm->a_rate < vm->a_skip_until) {
            av_frame_unref(vm->afrm);
            continue;
        }
        if (vm->a_seeking) {
            vm->a_seeking = false;
            vm->a_base = t;
        }

        if (vm->aswr != NULL) {
            int out = swr_convert(vm->aswr,
                    (uint8_t * const *)&vm->apcm, SW_PCM_FRAMES,
                    (const uint8_t **)vm->afrm->data,
                    vm->afrm->nb_samples);
            if (out > 0)
                sw_audio_append(vm, vm->apcm, out);
        }
        av_frame_unref(vm->afrm);

        if ((int)(vm->ring_w - vm->ring_r) >= SW_RING_FRAMES)
            break;
    }
}

/* Keep the PCM ring fed from the audio file. This uses its own demuxer so
 * audio keeps flowing even while the video waits for its next frame (with an
 * audio-master clock the two would otherwise deadlock). */
static void
sw_audio_fill(VideoModule *vm)
{
    int guard = 0;

    if (!vm->has_audio || vm->afmt == NULL || vm->a_eof)
        return;

    while (guard++ < 8) {
        int free_frames = SW_RING_FRAMES -
            (int)(vm->ring_w - vm->ring_r);
        int ret;

        if (free_frames < SW_AUDIO_BUF_FRAMES * 2)
            break;

        ret = av_read_frame(vm->afmt, vm->apkt);
        if (ret < 0) {
            vm->a_eof = true;
            break;
        }
        if (vm->apkt->stream_index == vm->astream)
            sw_audio_feed(vm, vm->apkt);
        av_packet_unref(vm->apkt);
    }
}

static void
sw_audio_pump(VideoModule *vm)
{
    int i, j;
    bool advanced = false;

    if (!vm->has_audio || !vm->ndsp_ok)
        return;

    sw_audio_fill(vm);

    for (i = 0; i < SW_NWB; i++) {
        ndspWaveBuf *wb = &vm->awb[i];
        unsigned avail;
        int n;

        if (wb->status == NDSP_WBUF_DONE) {
            vm->a_played += vm->aslot_ns[i];
            vm->aslot_ns[i] = 0;
            advanced = true;
        }
        if (wb->status != NDSP_WBUF_FREE && wb->status != NDSP_WBUF_DONE)
            continue;

        avail = vm->ring_w - vm->ring_r;
        if (avail == 0)
            continue;
        n = avail < SW_AUDIO_BUF_FRAMES ? (int)avail : SW_AUDIO_BUF_FRAMES;

        if (vm->volume > 1.0f) {
            float g = vm->volume;
            for (j = 0; j < n; j++) {
                unsigned idx = (vm->ring_r + (unsigned)j) & (SW_RING_FRAMES - 1);
                int l = (int)(vm->ring[idx * 2] * g);
                int r = (int)(vm->ring[idx * 2 + 1] * g);
                if (l > 32767) l = 32767; else if (l < -32768) l = -32768;
                if (r > 32767) r = 32767; else if (r < -32768) r = -32768;
                vm->abuf[i][j * 2] = (int16_t)l;
                vm->abuf[i][j * 2 + 1] = (int16_t)r;
            }
        } else {
            for (j = 0; j < n; j++) {
                unsigned idx = (vm->ring_r + (unsigned)j) & (SW_RING_FRAMES - 1);
                vm->abuf[i][j * 2] = vm->ring[idx * 2];
                vm->abuf[i][j * 2 + 1] = vm->ring[idx * 2 + 1];
            }
        }
        vm->ring_r += (unsigned)n;

        DSP_FlushDataCache(vm->abuf[i],
                (u32)(n * 2 * (int)sizeof(int16_t)));
        memset(wb, 0, sizeof(*wb));
        wb->data_pcm16 = vm->abuf[i];
        wb->nsamples = n;
        wb->looping = false;
        ndspChnWaveBufAdd(0, wb);
        vm->aslot_ns[i] = n;
        if (!vm->a_started) {
            fb_video_log("sw: audio started (%d frames)", n);
            vm->a_t0 = osGetTime();
        }
        vm->a_started = true;
    }

    if (advanced)
        vm->a_t0 = osGetTime();
}

static void
sw_audio_stop(VideoModule *vm)
{
    int i;

    if (!vm->ndsp_ok)
        return;
    ndspChnWaveBufClear(0);
    for (i = 0; i < SW_NWB; i++) {
        vm->awb[i].status = NDSP_WBUF_FREE;
        vm->aslot_ns[i] = 0;
    }
    vm->ring_r = vm->ring_w = 0;
    vm->a_played = 0;
    vm->a_started = false;
}

static bool
sw_audio_open(VideoModule *vm, const char *path)
{
    const AVCodec *acodec = NULL;
    AVChannelLayout out_layout = AV_CHANNEL_LAYOUT_STEREO;
    int ret;
    int i;
    int rate;

    vm->afile = fopen(path, "rb");
    if (vm->afile == NULL)
        return false;
    {
        unsigned char *iobuf = av_malloc(64 * 1024);
        if (iobuf == NULL)
            return false;
        vm->aavio = avio_alloc_context(iobuf, 64 * 1024, 0, vm->afile,
                sw_io_read, NULL, sw_io_seek);
        if (vm->aavio == NULL) {
            av_free(iobuf);
            return false;
        }
    }
    vm->afmt = avformat_alloc_context();
    if (vm->afmt == NULL)
        return false;
    vm->afmt->pb = vm->aavio;
    vm->afmt->flags |= AVFMT_FLAG_CUSTOM_IO;

    ret = avformat_open_input(&vm->afmt, path, NULL, NULL);
    if (ret < 0) {
        sw_set_av_error(vm, "audio: cannot open", ret);
        return false;
    }
    ret = avformat_find_stream_info(vm->afmt, NULL);
    if (ret < 0)
        return false;

    ret = av_find_best_stream(vm->afmt, AVMEDIA_TYPE_AUDIO, -1, -1,
            &acodec, 0);
    if (ret < 0 || acodec == NULL) {
        fb_video_log("sw: no audio stream");
        return false;
    }
    vm->astream = ret;
    fb_video_log("sw: audio stream %d, codec %s, %d Hz, %d ch",
            ret, acodec->name != NULL ? acodec->name : "?",
            vm->afmt->streams[ret]->codecpar->sample_rate,
            vm->afmt->streams[ret]->codecpar->ch_layout.nb_channels);

    vm->adec = avcodec_alloc_context3(acodec);
    if (vm->adec == NULL)
        return false;
    ret = avcodec_parameters_to_context(vm->adec,
            vm->afmt->streams[vm->astream]->codecpar);
    if (ret < 0) {
        sw_set_av_error(vm, "audio: bad codec parameters", ret);
        return false;
    }
    vm->adec->thread_count = 1;
    vm->adec->thread_type = 0;
    ret = avcodec_open2(vm->adec, acodec, NULL);
    if (ret < 0) {
        sw_set_av_error(vm, "audio: decoder unavailable", ret);
        return false;
    }

    vm->apkt = av_packet_alloc();
    vm->afrm = av_frame_alloc();
    vm->apcm = malloc(SW_PCM_FRAMES * 2 * sizeof(int16_t));
    vm->ring = calloc(SW_RING_FRAMES * 2, sizeof(int16_t));
    if (vm->apkt == NULL || vm->afrm == NULL ||
            vm->apcm == NULL || vm->ring == NULL)
        return false;

    rate = vm->adec->sample_rate;
    if (rate < 8000 || rate > 48000)
        rate = 44100;
    vm->a_rate = rate;

    if (vm->adec->ch_layout.nb_channels == 0)
        av_channel_layout_default(&vm->adec->ch_layout, 2);

    ret = swr_alloc_set_opts2(&vm->aswr, &out_layout,
            AV_SAMPLE_FMT_S16, rate,
            &vm->adec->ch_layout, vm->adec->sample_fmt,
            vm->adec->sample_rate, 0, NULL);
    if (ret < 0 || vm->aswr == NULL ||
        swr_init(vm->aswr) < 0) {
        fb_video_log("sw: swresample init failed");
        return false;
    }

    vm->ndsp_ok = R_SUCCEEDED(ndspInit());
    if (vm->ndsp_ok) {
        ndspSetOutputMode(NDSP_OUTPUT_STEREO);

        for (i = 0; i < SW_NWB; i++) {
            vm->abuf[i] = linearAlloc(SW_AUDIO_BUF_FRAMES * 2 *
                    sizeof(int16_t));
            if (vm->abuf[i] == NULL)
                break;
        }
        if (i != SW_NWB) {
            fb_video_log("sw: linearAlloc failed");
            while (i-- > 0) {
                linearFree(vm->abuf[i]);
                vm->abuf[i] = NULL;
            }
            ndspExit();
            vm->ndsp_ok = false;
        } else {
            memset(vm->awb, 0, sizeof(vm->awb));
            ndspChnReset(0);
            ndspChnSetInterp(0, NDSP_INTERP_LINEAR);
            ndspChnSetRate(0, (float)rate);
            ndspChnSetFormat(0, NDSP_FORMAT_STEREO_PCM16);
            {
                float mix[12];
                memset(mix, 0, sizeof(mix));
                mix[0] = vm->volume;
                mix[1] = vm->volume;
                ndspChnSetMix(0, mix);
            }
            /* Keep the channel paused until the first video frame is on screen. */
            ndspChnSetPaused(0, true);
            vm->a_gate = true;
            fb_video_log("sw: ndsp audio ready (%d Hz)", rate);
        }
    } else {
        fb_video_log("sw: ndspInit failed (no DSP firmware); continuing with silent clock");
    }

    vm->has_audio = true;
    return true;
}

static bool
sw_decode_next(VideoModule *vm, int slot, double *pts_out, bool skip_late)
{
    int ret;

    for (;;) {
        double pts = 0.0;

        if (!vm->pkt_pending && !vm->flush_sent && !vm->eof) {
            ret = av_read_frame(vm->fmt, vm->pkt);
            if (ret < 0) {
                vm->eof = true;
            } else if (vm->pkt->stream_index != vm->vstream) {
                av_packet_unref(vm->pkt);
                continue;
            } else {
                vm->pkt_pending = true;
            }
        }

        if (vm->pkt_pending) {
            ret = avcodec_send_packet(vm->dec, vm->pkt);
            if (ret == 0) {
                av_packet_unref(vm->pkt);
                vm->pkt_pending = false;
            } else if (ret != AVERROR(EAGAIN)) {
                av_packet_unref(vm->pkt);
                vm->pkt_pending = false;
            }
            /* EAGAIN: keep the packet and drain output first. */
        } else if (vm->eof && !vm->flush_sent) {
            ret = avcodec_send_packet(vm->dec, NULL);
            if (ret == 0 || ret == AVERROR_EOF)
                vm->flush_sent = true;
        }

        ret = avcodec_receive_frame(vm->dec, vm->frm);
        if (ret == AVERROR(EAGAIN)) {
            if (vm->pkt_pending || (vm->eof && !vm->flush_sent))
                continue;
            if (!vm->eof)
                continue;
            return false;
        }
        if (ret == AVERROR_EOF || ret < 0)
            return false;

        {
            int64_t ts = vm->frm->best_effort_timestamp;
            if (ts == AV_NOPTS_VALUE)
                ts = vm->frm->pts;
            if (ts != AV_NOPTS_VALUE) {
                pts = (double)ts *
                    av_q2d(vm->fmt->streams[vm->vstream]->time_base);
            }
            vm->frame_pts = pts;
        }

        if (skip_late && vm->clock_valid && vm->have_frame) {
            double late = vm->clock_now - pts;

            if (late > 0.75) {
                vm->dec->skip_loop_filter = AVDISCARD_ALL;
                vm->dec->skip_frame = AVDISCARD_NONKEY;
            } else if (late > 0.30) {
                vm->dec->skip_loop_filter = AVDISCARD_ALL;
                vm->dec->skip_frame = AVDISCARD_NONREF;
            } else if (late > 0.08) {
                vm->dec->skip_loop_filter = AVDISCARD_NONREF;
                vm->dec->skip_frame = AVDISCARD_DEFAULT;
            } else if (late < 0.03) {
                vm->dec->skip_loop_filter = AVDISCARD_DEFAULT;
                vm->dec->skip_frame = AVDISCARD_DEFAULT;
            }

            /* Already behind the presentation clock: skip color conversion
             * and immediately decode the next frame to stay in real time. */
            if (late > 0.035) {
                vm->dropped++;
                av_frame_unref(vm->frm);
                continue;
            }
        }

        if (vm->sws == NULL &&
            !sw_setup_sws(vm, vm->frm->width, vm->frm->height,
                    (enum AVPixelFormat)vm->frm->format)) {
            sw_set_error(vm, "video: out of memory");
            return false;
        }

        if (slot >= 0 && slot < SW_FQ)
            sw_convert_frame(vm, vm->frm, vm->fbuf[slot]);

        if (pts_out != NULL)
            *pts_out = pts;
        return true;
    }
}

/*
 * FFmpeg's built-in file protocol does not understand 3DS paths such as
 * "sdmc:/3ds/video/a.mp4" (it reads "sdmc:" as a protocol name), so feed the
 * demuxer through a custom AVIOContext backed by plain stdio.
 */
static int
sw_io_read(void *opaque, uint8_t *buf, int size)
{
    FILE *f = opaque;
    size_t n;

    n = fread(buf, 1, (size_t)size, f);
    if (n == 0) {
        if (ferror(f))
            return AVERROR(errno != 0 ? errno : EIO);
        return AVERROR_EOF;
    }
    return (int)n;
}

static int64_t
sw_io_seek(void *opaque, int64_t offset, int whence)
{
    FILE *f = opaque;
    long cur;
    long size;

    if (whence == AVSEEK_SIZE) {
        cur = ftell(f);
        if (cur < 0)
            return AVERROR(errno != 0 ? errno : EIO);
        if (fseek(f, 0, SEEK_END) < 0)
            return AVERROR(errno != 0 ? errno : EIO);
        size = ftell(f);
        if (fseek(f, cur, SEEK_SET) < 0)
            return AVERROR(errno != 0 ? errno : EIO);
        return size;
    }

    if (fseek(f, (long)offset, whence) < 0)
        return AVERROR(errno != 0 ? errno : EIO);
    return ftell(f);
}

VideoModule *
video_module_open(const char *path)
{
    VideoModule *vm;
    const AVCodec *codec;
    int ret;

    vm = calloc(1, sizeof(*vm));
    if (vm == NULL)
        return NULL;

    vm->vstream = -1;
    vm->astream = -1;
    vm->volume = 1.0f;
    vm->clock_running = true;
    vm->clock_t0 = osGetTime();
    vm->playing = true;
    vm->frame_interval = 1.0 / 30.0;
    vm->last_log_sec = -1;
    sw_last_error[0] = '\0';

    vm->file = fopen(path, "rb");
    if (vm->file == NULL) {
        char msg[224];
        snprintf(msg, sizeof(msg), "video: cannot open %s", path);
        sw_set_error(vm, msg);
        video_module_close(vm);
        return NULL;
    }
    fb_video_log("sw: file opened");

    {
        unsigned char *iobuf = av_malloc(64 * 1024);
        if (iobuf == NULL) {
            sw_set_error(vm, "video: out of memory");
            video_module_close(vm);
            return NULL;
        }
        vm->avio = avio_alloc_context(iobuf, 64 * 1024, 0, vm->file,
                sw_io_read, NULL, sw_io_seek);
        if (vm->avio == NULL) {
            av_free(iobuf);
            sw_set_error(vm, "video: out of memory");
            video_module_close(vm);
            return NULL;
        }
    }

    vm->fmt = avformat_alloc_context();
    if (vm->fmt == NULL) {
        sw_set_error(vm, "video: out of memory");
        video_module_close(vm);
        return NULL;
    }
    vm->fmt->pb = vm->avio;
    vm->fmt->flags |= AVFMT_FLAG_CUSTOM_IO;

    ret = avformat_open_input(&vm->fmt, path, NULL, NULL);
    if (ret < 0) {
        sw_set_av_error(vm, "video: cannot open", ret);
        video_module_close(vm);
        return NULL;
    }
    fb_video_log("sw: demuxer opened");
    ret = avformat_find_stream_info(vm->fmt, NULL);
    if (ret < 0) {
        sw_set_av_error(vm, "video: no stream information", ret);
        video_module_close(vm);
        return NULL;
    }
    fb_video_log("sw: stream info ok");

    ret = av_find_best_stream(vm->fmt, AVMEDIA_TYPE_VIDEO, -1, -1,
            &codec, 0);
    if (ret < 0 || codec == NULL) {
        /* No video track: attempt audio-only playback via FFmpeg + NDSP. */
        avformat_close_input(&vm->fmt);
        vm->fmt = NULL;
        if (vm->avio != NULL) {
            av_freep(&vm->avio->buffer);
            avio_context_free(&vm->avio);
            vm->avio = NULL;
        }
        if (vm->file != NULL) {
            fclose(vm->file);
            vm->file = NULL;
        }
        vm->vstream = -1;
        if (!sw_audio_open(vm, path)) {
            sw_set_error(vm, "media: no playable video or audio stream");
            video_module_close(vm);
            return NULL;
        }
        vm->audio_only = true;
        vm->a_gate = false;
        if (vm->afmt->duration > 0)
            vm->duration = (double)vm->afmt->duration / AV_TIME_BASE;
        else {
            AVRational atb = vm->afmt->streams[vm->astream]->time_base;
            int64_t ad = vm->afmt->streams[vm->astream]->duration;
            if (ad > 0)
                vm->duration = (double)ad * av_q2d(atb);
        }
        LightLock_Init(&vm->lock);
        vm->clock_base = 0.0;
        vm->clock_t0 = osGetTime();
        vm->clock_running = true;
        vm->apos = 0.0;
        vm->apos_tick = svcGetSystemTick();
        vm->apos_played = 0;
        vm->apos_played_tick = vm->apos_tick;
        if (vm->ndsp_ok)
            ndspChnSetPaused(0, false);
        sw_audio_pump(vm);
        fb_video_log("sw: audio-only opened (%.1f s)", vm->duration);
        return vm;
    }
    vm->vstream = ret;
    fb_video_log("sw: video stream %d, %dx%d, codec %s", ret,
            vm->fmt->streams[ret]->codecpar->width,
            vm->fmt->streams[ret]->codecpar->height,
            codec->name != NULL ? codec->name : "?");

    vm->dec = avcodec_alloc_context3(codec);
    if (vm->dec == NULL) {
        sw_set_error(vm, "video: out of memory");
        video_module_close(vm);
        return NULL;
    }
    ret = avcodec_parameters_to_context(vm->dec,
            vm->fmt->streams[vm->vstream]->codecpar);
    if (ret < 0) {
        sw_set_av_error(vm, "video: bad codec parameters", ret);
        video_module_close(vm);
        return NULL;
    }
    /* Frame threading is fragile and memory hungry on the 3DS. */
    vm->dec->thread_count = 1;
    vm->dec->thread_type = 0;
    vm->dec->flags2 |= AV_CODEC_FLAG2_FAST;
    ret = avcodec_open2(vm->dec, codec, NULL);
    if (ret < 0) {
        sw_set_av_error(vm, "video: decoder unavailable", ret);
        video_module_close(vm);
        return NULL;
    }
    fb_video_log("sw: decoder opened");

    vm->pkt = av_packet_alloc();
    vm->frm = av_frame_alloc();
    if (vm->pkt == NULL || vm->frm == NULL) {
        sw_set_error(vm, "video: out of memory");
        video_module_close(vm);
        return NULL;
    }

    /* Audio is optional: if anything fails the video still plays. */
    if (!sw_audio_open(vm, path))
        fb_video_log("sw: playing without audio");

    if (vm->fmt->duration > 0)
        vm->duration = (double)vm->fmt->duration / AV_TIME_BASE;
    else {
        AVRational tb = vm->fmt->streams[vm->vstream]->time_base;
        int64_t d = vm->fmt->streams[vm->vstream]->duration;
        if (d > 0)
            vm->duration = (double)d * av_q2d(tb);
    }

    LightLock_Init(&vm->lock);
    vm->dec_paused = false;
    {
        s32 prio = 0;
        bool isnew = false;
        int core;
        s32 tprio;

        APT_CheckNew3DS(&isnew);
        svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
        core = isnew ? 2 : 0;
        tprio = isnew ? prio - 1 : prio + 1;

        vm->thread = threadCreate(sw_decoder_thread, vm,
                256 * 1024, tprio, core, true);
        if (vm->thread == NULL && core != 0) {
            core = 0;
            vm->thread = threadCreate(sw_decoder_thread, vm,
                    256 * 1024, tprio, core, true);
        }
        vm->thread_ok = (vm->thread != NULL);
    }
    fb_video_log("sw: decoder thread %s",
            vm->thread_ok ? "started" : "unavailable");

    return vm;
}

void
video_module_close(VideoModule *vm)
{
    int i;

    if (vm == NULL)
        return;

    if (vm->thread_ok) {
        LightLock_Lock(&vm->lock);
        vm->quit = true;
        LightLock_Unlock(&vm->lock);
        threadJoin(vm->thread, U64_MAX);
        threadFree(vm->thread);
        vm->thread = NULL;
        vm->thread_ok = false;
    }

    if (vm->ndsp_ok) {
        ndspChnWaveBufClear(0);
        for (i = 0; i < SW_NWB; i++) {
            if (vm->abuf[i] != NULL) {
                linearFree(vm->abuf[i]);
                vm->abuf[i] = NULL;
            }
        }
        ndspExit();
        vm->ndsp_ok = false;
    }
    if (vm->aswr != NULL)
        swr_free(&vm->aswr);
    if (vm->afrm != NULL)
        av_frame_free(&vm->afrm);
    if (vm->adec != NULL)
        avcodec_free_context(&vm->adec);
    if (vm->apkt != NULL)
        av_packet_free(&vm->apkt);
    if (vm->afmt != NULL)
        avformat_close_input(&vm->afmt);
    if (vm->aavio != NULL) {
        av_freep(&vm->aavio->buffer);
        avio_context_free(&vm->aavio);
    }
    if (vm->afile != NULL)
        fclose(vm->afile);
    free(vm->apcm);
    free(vm->ring);

    if (vm->frm != NULL)
        av_frame_free(&vm->frm);
    if (vm->pkt != NULL)
        av_packet_free(&vm->pkt);
    if (vm->dec != NULL)
        avcodec_free_context(&vm->dec);
    if (vm->fmt != NULL)
        avformat_close_input(&vm->fmt);
    if (vm->avio != NULL) {
        av_freep(&vm->avio->buffer);
        avio_context_free(&vm->avio);
    }
    if (vm->file != NULL)
        fclose(vm->file);
    if (vm->sws != NULL)
        sws_freeContext(vm->sws);
    free(vm->x_map);
    free(vm->y_map);
    for (i = 0; i < SW_FQ; i++)
        free(vm->fbuf[i]);
    free(vm->out);
    free(vm);
}

static void
sw_decoder_do_seek(VideoModule *vm, double seconds)
{
    AVRational tb;
    int64_t target;
    double pts = seconds;
    int got = 0;
    int i;

    tb = vm->fmt->streams[vm->vstream]->time_base;
    target = (int64_t)(seconds / av_q2d(tb));

    if (av_seek_frame(vm->fmt, vm->vstream, target,
                AVSEEK_FLAG_BACKWARD) < 0) {
        avformat_seek_file(vm->fmt, vm->vstream, INT64_MIN,
                target, INT64_MAX, AVSEEK_FLAG_BACKWARD);
    }
    avcodec_flush_buffers(vm->dec);
    vm->dec->skip_loop_filter = AVDISCARD_DEFAULT;
    vm->dec->skip_frame = AVDISCARD_DEFAULT;
    vm->pkt_pending = false;
    vm->flush_sent = false;
    av_packet_unref(vm->pkt);

    LightLock_Lock(&vm->lock);
    vm->dq_head = vm->dq_tail = vm->dq_count = 0;
    vm->eof = false;
    LightLock_Unlock(&vm->lock);

    for (i = 0; i < 300; i++) {
        if (!sw_decode_next(vm, -1, &pts, false))
            break;
        got = 1;
        if (pts + 0.05 >= seconds)
            break;
    }
    if (got && vm->fbuf[0] != NULL)
        sw_convert_frame(vm, vm->frm, vm->fbuf[0]);

    LightLock_Lock(&vm->lock);
    if (got) {
        vm->slot_pts[0] = pts;
        vm->dq_tail = 0;
        vm->dq_head = 1;
        vm->dq_count = 1;
    } else {
        vm->eof = true;
    }
    LightLock_Unlock(&vm->lock);
}

static void
sw_decoder_thread(void *arg)
{
    VideoModule *vm = arg;

    for (;;) {
        bool do_seek = false;
        double target = 0.0;
        int slot = -1;

        LightLock_Lock(&vm->lock);
        if (vm->quit) {
            LightLock_Unlock(&vm->lock);
            break;
        }
        if (vm->seek_req) {
            do_seek = true;
            target = vm->seek_target;
        } else if (!vm->dec_paused && !vm->eof &&
                vm->dq_count < SW_FQ) {
            slot = vm->dq_head;
        }
        LightLock_Unlock(&vm->lock);

        if (do_seek) {
            sw_decoder_do_seek(vm, target);
            LightLock_Lock(&vm->lock);
            vm->seek_req = false;
            vm->seek_done = true;
            LightLock_Unlock(&vm->lock);
            continue;
        }
        if (slot < 0) {
            svcSleepThread(1000000);
            continue;
        }

        {
            double pts = 0.0;
            bool ok = sw_decode_next(vm, slot, &pts, true);

            LightLock_Lock(&vm->lock);
            if (ok) {
                vm->slot_pts[slot] = pts;
                vm->dq_head = (slot + 1) % SW_FQ;
                vm->dq_count++;
            } else {
                vm->eof = true;
            }
            LightLock_Unlock(&vm->lock);
        }
    }
    threadExit(0);
}

/* Present the oldest frame whose display time has arrived. Dropping only
 * starts when the picture is more than ~2.2 frame times late, so ordinary
 * clock jitter does not turn into skipped frames and uneven motion. */
static bool
sw_present_due(VideoModule *vm, double now)
{
    int i, pick = -1;
    double best = 0.0;
    bool presented = false;

    LightLock_Lock(&vm->lock);
    if (vm->dq_count > 0) {
        if (!vm->have_frame) {
            pick = vm->dq_tail;     /* first frame: show it before audio */
        } else {
            double tail_pts = vm->slot_pts[vm->dq_tail];

            if (tail_pts <= now + 0.002) {
                double frame = vm->frame_interval > 0.020 ?
                        vm->frame_interval : 0.020;
                double force = frame * 2.2;

                if (now - tail_pts > force) {
                    int idx = vm->dq_tail;

                    /* Far behind: skip stale pictures, show the newest
                     * already-due one. */
                    for (i = 0; i < vm->dq_count; i++) {
                        double pts = vm->slot_pts[idx];

                        if (pts <= now + 0.002 &&
                                (pick < 0 || pts >= best)) {
                            pick = idx;
                            best = pts;
                        }
                        idx = (idx + 1) % SW_FQ;
                    }
                } else {
                    pick = vm->dq_tail;
                }
            }
        }

        if (pick >= 0) {
            int dropped_here = 0;
            double pts = vm->slot_pts[pick];
            uint8_t *tmp = vm->out;

            vm->out = vm->fbuf[pick];
            vm->fbuf[pick] = tmp;
            vm->out_pts = pts;
            vm->last_late = now - pts;
            if (vm->last_present_pts > 0.0 && pts > vm->last_present_pts) {
                double delta = pts - vm->last_present_pts;

                if (delta > 0.005 && delta < 0.200)
                    vm->frame_interval = delta;
            }
            vm->last_present_pts = pts;
            vm->frame_id++;
            vm->have_frame = true;

            while (vm->dq_count > 0) {
                int tail = vm->dq_tail;

                vm->dq_tail = (tail + 1) % SW_FQ;
                vm->dq_count--;
                if (tail == pick)
                    break;
                dropped_here++;
            }
            vm->dropped += dropped_here;
            presented = true;
        }
    }
    LightLock_Unlock(&vm->lock);
    return presented;
}

bool
video_module_update(VideoModule *vm)
{
    double now;
    int queue;

    if (vm == NULL || vm->ended)
        return false;
    if (!vm->playing)
        return true;

    sw_audio_pump(vm);

    if (vm->audio_only) {
        int i;
        bool busy = false;

        sw_clock_poll(vm);
        now = sw_now(vm);
        if (!vm->ndsp_ok && vm->duration > 0.0 && now >= vm->duration) {
            fb_video_log("sw: audio end (clock) t=%.2f", now);
            vm->ended = true;
            vm->playing = false;
            return false;
        }
        if (vm->ndsp_ok && vm->a_eof && vm->ring_w == vm->ring_r) {
            if (vm->ndsp_ok) {
                for (i = 0; i < SW_NWB; i++) {
                    if (vm->awb[i].status == NDSP_WBUF_QUEUED ||
                        vm->awb[i].status == NDSP_WBUF_PLAYING) {
                        busy = true;
                        break;
                    }
                }
            }
            if (!busy) {
                fb_video_log("sw: audio end t=%.2f", now);
                vm->ended = true;
                vm->playing = false;
                return false;
            }
        }
        {
            int sec = (int)now;
            if (sec != vm->last_log_sec) {
                vm->last_log_sec = sec;
                fb_video_log("sw: audio t=%.2f / %.2f", now, vm->duration);
            }
        }
        return true;
    }

    if (vm->has_audio && vm->ndsp_ok && vm->a_gate && vm->have_frame) {
        u64 tick = svcGetSystemTick();

        vm->a_gate = false;
        vm->a_t0 = osGetTime();
        vm->apos = vm->a_base;
        vm->apos_tick = tick;
        vm->apos_played = 0;
        vm->apos_played_tick = tick;
        vm->clock_base = vm->a_base;
        vm->clock_t0 = osGetTime();
        vm->clock_running = true;
        ndspChnSetPaused(0, false);
        fb_video_log("sw: audio gate open");
    }

    sw_clock_poll(vm);
    now = sw_now(vm);
    vm->clock_now = now;
    vm->clock_valid = true;

    /* The decoder thread owns the video context. If thread creation failed
     * (unusual), decode synchronously on this thread as a fallback. */
    if (!vm->thread_ok) {
        int n = 0;

        while (n < 3 && vm->dq_count < SW_FQ && !vm->eof) {
            int slot = vm->dq_head;
            double pts = 0.0;

            if (!sw_decode_next(vm, slot, &pts, true)) {
                vm->eof = true;
                break;
            }
            vm->slot_pts[slot] = pts;
            vm->dq_head = (slot + 1) % SW_FQ;
            vm->dq_count++;
            n++;
        }
    }

    sw_present_due(vm, now);
    sw_audio_pump(vm);

    LightLock_Lock(&vm->lock);
    queue = vm->dq_count;
    if (queue == 0 && vm->eof) {
        LightLock_Unlock(&vm->lock);
        fb_video_log("sw: end t=%.2f frame=%.2f", now, vm->out_pts);
        vm->ended = true;
        vm->playing = false;
        return false;
    }
    LightLock_Unlock(&vm->lock);

    {
        int sec = (int)now;
        if (sec != vm->last_log_sec) {
            vm->last_log_sec = sec;
            fb_video_log("sw: t=%.2f frame=%.2f queue=%d late=%+.3f drops=%d",
                    now, vm->out_pts, queue,
                    vm->last_late, vm->dropped);
        }
    }
    return true;
}

const uint8_t *
video_module_frame(VideoModule *vm, int *w, int *h, int *stride)
{
    if (vm == NULL || !vm->have_frame || vm->out == NULL)
        return NULL;
    if (w != NULL) *w = vm->out_w;
    if (h != NULL) *h = vm->out_h;
    if (stride != NULL) *stride = vm->out_w;
    return vm->out;
}

uint32_t
video_module_frame_id(const VideoModule *vm)
{
    return vm != NULL ? vm->frame_id : 0;
}

int
video_module_frame_format(void)
{
    return 0;   /* RGBA8888 */
}

void
video_module_play(VideoModule *vm)
{
    if (vm == NULL || vm->ended || vm->playing)
        return;
    vm->playing = true;
    LightLock_Lock(&vm->lock);
    vm->dec_paused = false;
    LightLock_Unlock(&vm->lock);
    vm->clock_t0 = osGetTime();
    vm->clock_running = true;
    vm->a_t0 = osGetTime();
    vm->apos_tick = svcGetSystemTick();
    vm->apos_played_tick = vm->apos_tick;
    if (vm->has_audio && vm->ndsp_ok)
        ndspChnSetPaused(0, false);
}

void
video_module_pause(VideoModule *vm)
{
    if (vm == NULL || !vm->playing)
        return;
    vm->clock_base = sw_now(vm);
    vm->clock_running = false;
    vm->playing = false;
    LightLock_Lock(&vm->lock);
    vm->dec_paused = true;
    LightLock_Unlock(&vm->lock);
    if (vm->has_audio && vm->ndsp_ok)
        ndspChnSetPaused(0, true);
}

void
video_module_toggle(VideoModule *vm)
{
    if (vm == NULL)
        return;
    if (vm->playing)
        video_module_pause(vm);
    else
        video_module_play(vm);
}

bool
video_module_is_playing(const VideoModule *vm)
{
    return vm != NULL && vm->playing;
}

bool
video_module_is_ended(const VideoModule *vm)
{
    return vm == NULL || vm->ended;
}

void
video_module_seek(VideoModule *vm, double seconds)
{
    if (vm == NULL)
        return;
    if (!vm->audio_only && (vm->fmt == NULL || vm->vstream < 0))
        return;
    if (vm->audio_only && (!vm->has_audio || vm->afmt == NULL))
        return;
    if (seconds < 0) seconds = 0;
    if (vm->duration > 0 && seconds > vm->duration)
        seconds = vm->duration;

    if (vm->has_audio) {
        AVRational atb = vm->afmt->streams[vm->astream]->time_base;
        int64_t atarget = (int64_t)(seconds / av_q2d(atb));

        if (vm->ndsp_ok)
            ndspChnSetPaused(0, true);
        vm->a_gate = !vm->audio_only;
        if (av_seek_frame(vm->afmt, vm->astream, atarget,
                    AVSEEK_FLAG_BACKWARD) < 0) {
            avformat_seek_file(vm->afmt, vm->astream, INT64_MIN,
                    atarget, INT64_MAX, AVSEEK_FLAG_BACKWARD);
        }
        sw_audio_stop(vm);
        vm->a_eof = false;
        vm->a_seeking = true;
        vm->a_skip_until = seconds;
        vm->a_base = seconds;
        if (vm->adec != NULL)
            avcodec_flush_buffers(vm->adec);
        if (vm->aswr != NULL)
            swr_convert(vm->aswr, NULL, 0, NULL, 0);
    }

    if (vm->audio_only) {
        vm->ended = false;
        vm->clock_base = seconds;
        vm->clock_t0 = osGetTime();
        vm->clock_running = vm->playing;
        vm->a_t0 = osGetTime();
        vm->apos = seconds;
        vm->apos_tick = svcGetSystemTick();
        vm->apos_played = 0;
        vm->apos_played_tick = vm->apos_tick;
        if (vm->playing && vm->ndsp_ok)
            ndspChnSetPaused(0, false);
        sw_audio_pump(vm);
        return;
    }

    LightLock_Lock(&vm->lock);
    vm->have_frame = false;
    vm->ended = false;
    vm->seek_req = true;
    vm->seek_target = seconds;
    vm->seek_done = false;
    LightLock_Unlock(&vm->lock);

    vm->frame_pts = seconds;
    vm->out_pts = seconds;
    vm->last_present_pts = 0.0;
    vm->clock_base = seconds;
    vm->clock_t0 = osGetTime();
    vm->clock_running = vm->playing;
    vm->clock_now = seconds;
    vm->clock_valid = false;
    vm->a_t0 = osGetTime();
    vm->apos = seconds;
    vm->apos_tick = 0;
    vm->apos_played = 0;
    vm->apos_played_tick = 0;

    if (!vm->thread_ok) {
        sw_decoder_do_seek(vm, seconds);
        vm->seek_req = false;
        vm->seek_done = true;
    }

    while (!vm->seek_done)
        svcSleepThread(1000000);

    LightLock_Lock(&vm->lock);
    if (vm->dq_count > 0) {
        int tail = vm->dq_tail;
        uint8_t *tmp = vm->out;

        vm->out = vm->fbuf[tail];
        vm->fbuf[tail] = tmp;
        vm->out_pts = vm->slot_pts[tail];
        vm->frame_id++;
        vm->have_frame = true;
        vm->dq_tail = (tail + 1) % SW_FQ;
        vm->dq_count--;
    }
    LightLock_Unlock(&vm->lock);

    if (vm->has_audio)
        sw_audio_pump(vm);
}

double
video_module_position(const VideoModule *vm)
{
    if (vm == NULL)
        return 0.0;
    return sw_now((VideoModule *)vm);
}

double
video_module_duration(const VideoModule *vm)
{
    return vm != NULL ? vm->duration : 0.0;
}

void
video_module_set_volume(VideoModule *vm, float volume)
{
    float mix[12];

    if (vm == NULL)
        return;
    if (volume < 0.0f) volume = 0.0f;
    if (volume > 2.0f) volume = 2.0f;
    vm->volume = volume;
    if (vm->ndsp_ok) {
        float hw = volume > 1.0f ? 1.0f : volume;
        memset(mix, 0, sizeof(mix));
        mix[0] = hw;
        mix[1] = hw;
        ndspChnSetMix(0, mix);
    }
}

float
video_module_volume(const VideoModule *vm)
{
    return vm != NULL ? vm->volume : 0.0f;
}

const char *
video_module_error(const VideoModule *vm)
{
    if (vm == NULL)
        return sw_last_error[0] != '\0' ? sw_last_error :
                "video: unknown error";
    return vm->error;
}
