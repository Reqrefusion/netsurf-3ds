/*
 * 3DS video module: MP4/H.264 (MVD hardware) + AAC-LC (Helix) + NDSP.
 *
 * This is a standalone reusable module; it deliberately knows nothing about
 * NetSurf, citro2d or any particular UI.
 */
#define video_module_open        mvd_video_module_open
#define video_module_close       mvd_video_module_close
#define video_module_update      mvd_video_module_update
#define video_module_frame       mvd_video_module_frame
#define video_module_frame_id    mvd_video_module_frame_id
#define video_module_frame_format mvd_video_module_frame_format
#define video_module_play        mvd_video_module_play
#define video_module_pause       mvd_video_module_pause
#define video_module_toggle      mvd_video_module_toggle
#define video_module_is_playing  mvd_video_module_is_playing
#define video_module_is_ended    mvd_video_module_is_ended
#define video_module_seek        mvd_video_module_seek
#define video_module_position    mvd_video_module_position
#define video_module_duration    mvd_video_module_duration
#define video_module_set_volume  mvd_video_module_set_volume
#define video_module_volume      mvd_video_module_volume
#define video_module_error       mvd_video_module_error

#include "video_module.h"
#include "mp4_demux.h"
#include "mp4_mvd.h"
#include "mp4_aac.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NWB          8
#define AAC_MAXSAMP  2048
#define FT_MAX       32
#define PQ_MAX       8
#define MAX_FEED     8

struct VideoModule {
    Mp4      m;
    Mp4Aac   aac;
    bool     opened;
    bool     has_audio;
    bool     ndsp_ok;
    bool     playing;
    bool     ended;
    bool     a_started;
    bool     seek_discard;

    char     error[192];

    int      v_next;
    int      a_next;

    uint8_t *vbuf;
    int      vbuf_cap;
    uint8_t *atmp;
    int      atmp_cap;

    int16_t     *abuf[NWB];
    int          slot_ns[NWB];
    ndspWaveBuf  wb[NWB];
    long long    a_played;
    int64_t      a_base_us;

    int64_t  clk_base_us;
    u64      clk_t0;
    bool     clk_running;

    /* display-time pool: one value per frame fed to MVD */
    int64_t  ft[FT_MAX];
    int      ft_n;

    /* decoded frames waiting for their display time */
    struct {
        int64_t cts;
        int     slot;
    } pq[PQ_MAX];
    int      pq_n;
    int      pq_depth;

    int      cur_slot;
    int64_t  cur_cts;
    bool     has_frame;
    uint32_t frame_id;

    float    volume;
};

static int64_t v_time_us(const Mp4 *m, int i)
{
    if (m->v_timescale <= 0)
        return 0;
    return (int64_t)(mp4_v_dts(m, i) * 1000000LL /
            (int64_t)m->v_timescale);
}

static int64_t v_cts_us(const Mp4 *m, int i)
{
    if (m->v_timescale <= 0)
        return 0;
    return (int64_t)(mp4_v_cts(m, i) * 1000000LL /
            (int64_t)m->v_timescale);
}

static int64_t a_time_us(const Mp4 *m, int i)
{
    if (m->a_timescale <= 0)
        return 0;
    return (int64_t)(mp4_a_dts(m, i) * 1000000LL /
            (int64_t)m->a_timescale);
}

static int64_t clk_now(const VideoModule *vm)
{
    if (vm->has_audio && vm->a_started) {
        return vm->a_base_us +
            (int64_t)(vm->a_played * 1000000LL /
                      (long long)vm->aac.rate);
    }
    return vm->clk_base_us +
        (vm->clk_running ?
         (int64_t)(osGetTime() - vm->clk_t0) * 1000 : 0);
}

static void clk_pause(VideoModule *vm)
{
    if (!vm->clk_running)
        return;
    vm->clk_base_us += (int64_t)(osGetTime() - vm->clk_t0) * 1000;
    vm->clk_running = false;
}

static char mvd_last_error[192];

static void set_error(VideoModule *vm, const char *msg)
{
    snprintf(mvd_last_error, sizeof(mvd_last_error), "%.*s",
            (int)sizeof(mvd_last_error) - 1, msg);
    snprintf(vm->error, sizeof(vm->error), "%.*s",
            (int)sizeof(vm->error) - 1, msg);
}

static void ft_push(VideoModule *vm, int64_t cts)
{
    if (vm->ft_n < FT_MAX)
        vm->ft[vm->ft_n++] = cts;
}

static int64_t ft_pop_min(VideoModule *vm)
{
    int i, mi = 0;
    int64_t v;

    if (vm->ft_n <= 0)
        return 0;

    for (i = 1; i < vm->ft_n; i++) {
        if (vm->ft[i] < vm->ft[mi])
            mi = i;
    }
    v = vm->ft[mi];
    vm->ft[mi] = vm->ft[--vm->ft_n];
    return v;
}

static void pq_push(VideoModule *vm, int slot, int64_t cts)
{
    int i;

    if (vm->pq_n >= PQ_MAX)
        return;

    i = vm->pq_n;
    while (i > 0 && vm->pq[i - 1].cts > cts) {
        vm->pq[i] = vm->pq[i - 1];
        i--;
    }
    vm->pq[i].cts = cts;
    vm->pq[i].slot = slot;
    vm->pq_n++;
}

static void pq_take_due(VideoModule *vm, int64_t now_us)
{
    int chosen = -1;
    int64_t chosen_cts = 0;

    while (vm->pq_n > 0 && vm->pq[0].cts <= now_us + 15000) {
        chosen = vm->pq[0].slot;
        chosen_cts = vm->pq[0].cts;
        memmove(&vm->pq[0], &vm->pq[1],
                (size_t)(vm->pq_n - 1) * sizeof(vm->pq[0]));
        vm->pq_n--;
    }

    if (chosen >= 0) {
        vm->cur_slot = chosen;
        vm->cur_cts = chosen_cts;
        vm->has_frame = true;
        vm->frame_id++;
    }
}

static bool audio_busy(VideoModule *vm)
{
    int i;

    if (!vm->has_audio)
        return false;
    for (i = 0; i < NWB; i++) {
        if (vm->wb[i].status == NDSP_WBUF_QUEUED ||
            vm->wb[i].status == NDSP_WBUF_PLAYING)
            return true;
    }
    return false;
}

static void pump_audio(VideoModule *vm)
{
    int i;

    if (!vm->has_audio || !vm->ndsp_ok)
        return;

    for (i = 0; i < NWB; i++) {
        ndspWaveBuf *wb = &vm->wb[i];
        Mp4Sample *as;
        int n, sp;

        if (wb->status != NDSP_WBUF_FREE &&
            wb->status != NDSP_WBUF_DONE)
            continue;

        if (wb->status == NDSP_WBUF_DONE) {
            vm->a_played += vm->slot_ns[i];
            vm->slot_ns[i] = 0;
        }
        if (vm->a_next >= vm->m.a_count)
            continue;

        as = &vm->m.asamples[vm->a_next];
        n = mp4_read_sample_audio(&vm->m, as, vm->atmp);
        sp = (n == (int)mp4_s_size(as)) ?
            mp4_aac_decode(&vm->aac, vm->atmp, n, vm->abuf[i]) : 0;
        vm->a_next++;
        if (sp <= 0)
            continue;

        if (vm->volume > 1.0f) {
            int total = sp * vm->aac.channels;
            float g = vm->volume;
            int k;
            for (k = 0; k < total; k++) {
                int s = (int)(vm->abuf[i][k] * g);
                if (s > 32767) s = 32767; else if (s < -32768) s = -32768;
                vm->abuf[i][k] = (int16_t)s;
            }
        }
        DSP_FlushDataCache(vm->abuf[i],
                (u32)(sp * vm->aac.channels * 2));
        memset(wb, 0, sizeof(*wb));
        wb->data_pcm16 = vm->abuf[i];
        wb->nsamples = sp;
        wb->looping = false;
        ndspChnWaveBufAdd(0, wb);
        vm->slot_ns[i] = sp;
        vm->a_started = true;
    }
}

static void handle_picture(VideoModule *vm, int slot)
{
    int64_t cts;

    if (vm->seek_discard)
        return;

    cts = ft_pop_min(vm);
    pq_push(vm, slot, cts);
}

/* One feeding / draining step. Returns true if it made progress. */
static bool feed_one(VideoModule *vm)
{
    int consumed = 0;
    int r;

    if (mp4_mvd_pending()) {
        r = mp4_mvd_pump(NULL, 0, &consumed);
        if (r > 0)
            handle_picture(vm, r - 1);
        return r > 0;
    }

    if (vm->v_next >= vm->m.v_count)
        return false;

    {
        Mp4Sample *s = &vm->m.vsamples[vm->v_next];
        int64_t cts = v_cts_us(&vm->m, vm->v_next);
        int n = mp4_read_sample(&vm->m, s, vm->vbuf);

        if (n != (int)mp4_s_size(s)) {
            vm->v_next++;
            return true;
        }

        if (!vm->seek_discard)
            ft_push(vm, cts);

        r = mp4_mvd_pump(vm->vbuf, n, &consumed);
        if (consumed)
            vm->v_next++;
        if (r > 0)
            handle_picture(vm, r - 1);
        return consumed || r > 0;
    }
}

static void reset_audio(VideoModule *vm, int64_t target_us)
{
    int i, ai = 0;

    if (!vm->has_audio || !vm->ndsp_ok)
        return;

    ndspChnWaveBufClear(0);
    for (i = 0; i < NWB; i++) {
        vm->wb[i].status = NDSP_WBUF_DONE;
        vm->slot_ns[i] = 0;
    }
    vm->a_played = 0;
    vm->a_started = false;

    while (ai + 1 < vm->m.a_count &&
           a_time_us(&vm->m, ai + 1) <= target_us)
        ai++;
    vm->a_next = ai;
    vm->a_base_us = (vm->m.a_count > 0) ?
        a_time_us(&vm->m, ai) : target_us;
    pump_audio(vm);
}

VideoModule *video_module_open(const char *path)
{
    VideoModule *vm;
    int max_sample = 0;
    int i;

    vm = calloc(1, sizeof(*vm));
    if (vm == NULL)
        return NULL;

    mvd_last_error[0] = '\0';

    vm->volume = 0.8f;
    vm->cur_slot = -1;
    vm->pq_depth = 1;

    if (!mp4_open(&vm->m, path)) {
        set_error(vm, mp4_open_error == MP4_ERR_NOMEM ?
                "MP4: out of memory" : "MP4: unsupported or damaged file");
        video_module_close(vm);
        return NULL;
    }
    if (!vm->m.has_video ||
        vm->m.vfourcc != MP4_FOURCC('a','v','c','1')) {
        set_error(vm, "MP4: only H.264 (avc1) video is supported");
        video_module_close(vm);
        return NULL;
    }
    if (vm->m.avcc_len <= 0) {
        set_error(vm, "MP4: missing H.264 SPS/PPS (avcC)");
        video_module_close(vm);
        return NULL;
    }

    for (i = 0; i < vm->m.v_count; i++) {
        int sz = (int)mp4_s_size(&vm->m.vsamples[i]);
        if (sz > max_sample)
            max_sample = sz;
    }
    if (max_sample <= 0) {
        set_error(vm, "MP4: empty video track");
        video_module_close(vm);
        return NULL;
    }

    vm->vbuf_cap = max_sample + 4096;
    vm->vbuf = malloc((size_t)vm->vbuf_cap);
    if (vm->vbuf == NULL) {
        set_error(vm, "video buffer: out of memory");
        video_module_close(vm);
        return NULL;
    }

    mp4_mvd_hint_max_sample((u32)max_sample);
    {
        int r = mp4_mvd_init(vm->m.width, vm->m.height,
                vm->m.avcc, vm->m.avcc_len, vm->m.nal_length_size);
        if (r <= 0) {
            set_error(vm, r < 0 ?
                    "MVD: not enough linear memory" :
                    "MVD refused the H.264 stream (New 3DS only)");
            video_module_close(vm);
            return NULL;
        }
    }
    vm->pq_depth = mp4_mvd_slots() - 1;
    if (vm->pq_depth < 1)
        vm->pq_depth = 1;
    if (vm->pq_depth > PQ_MAX - 1)
        vm->pq_depth = PQ_MAX - 1;

    vm->ndsp_ok = R_SUCCEEDED(ndspInit());
    if (vm->ndsp_ok)
        ndspSetOutputMode(NDSP_OUTPUT_STEREO);

    if (vm->m.has_audio && vm->ndsp_ok &&
        mp4_aac_open(&vm->aac, vm->m.asc, vm->m.asc_len,
                     vm->m.a_rate, vm->m.a_channels)) {
        int max_a = 0;

        for (i = 0; i < vm->m.a_count; i++) {
            int sz = (int)mp4_s_size(&vm->m.asamples[i]);
            if (sz > max_a)
                max_a = sz;
        }
        vm->atmp_cap = max_a + 64;
        vm->atmp = malloc((size_t)vm->atmp_cap);
        if (vm->atmp != NULL) {
            for (i = 0; i < NWB; i++) {
                vm->abuf[i] = linearAlloc(AAC_MAXSAMP * 2 *
                        sizeof(int16_t));
                if (vm->abuf[i] == NULL)
                    break;
            }
            if (i == NWB) {
                float mix[12];

                memset(&vm->wb, 0, sizeof(vm->wb));
                ndspChnReset(0);
                ndspChnSetInterp(0, NDSP_INTERP_LINEAR);
                ndspChnSetRate(0, (float)vm->aac.rate);
                ndspChnSetFormat(0, NDSP_FORMAT_STEREO_PCM16);
                memset(mix, 0, sizeof(mix));
                mix[0] = mix[1] = vm->volume;
                ndspChnSetMix(0, mix);
                vm->has_audio = true;
            }
        }
        if (!vm->has_audio) {
            mp4_aac_close(&vm->aac);
            for (i = 0; i < NWB; i++) {
                if (vm->abuf[i] != NULL) {
                    linearFree(vm->abuf[i]);
                    vm->abuf[i] = NULL;
                }
            }
        }
    }

    vm->playing = true;
    vm->ended = false;
    vm->clk_base_us = 0;
    vm->clk_t0 = osGetTime();
    vm->clk_running = true;
    vm->opened = true;

    if (vm->has_audio)
        ndspChnSetPaused(0, false);

    return vm;
}

void video_module_close(VideoModule *vm)
{
    int i;

    if (vm == NULL)
        return;

    vm->opened = false;
    mp4_mvd_exit();

    if (vm->ndsp_ok) {
        ndspChnWaveBufClear(0);
        for (i = 0; i < NWB; i++) {
            if (vm->abuf[i] != NULL) {
                linearFree(vm->abuf[i]);
                vm->abuf[i] = NULL;
            }
        }
        ndspExit();
        vm->ndsp_ok = false;
    }

    mp4_aac_close(&vm->aac);
    mp4_close(&vm->m);
    free(vm->vbuf);
    free(vm->atmp);
    free(vm);
}

bool video_module_update(VideoModule *vm)
{
    int64_t now;
    int fed = 0;

    if (vm == NULL || !vm->opened || vm->ended)
        return false;

    if (!vm->playing)
        return true;

    pump_audio(vm);

    now = clk_now(vm);
    pq_take_due(vm, now);

    while (fed < MAX_FEED && vm->pq_n < vm->pq_depth) {
        if (!feed_one(vm))
            break;
        fed++;
    }

    pq_take_due(vm, now);

    if (vm->v_next >= vm->m.v_count &&
        vm->pq_n == 0 &&
        !mp4_mvd_pending()) {
        if (!vm->has_audio ||
            (vm->a_next >= vm->m.a_count && !audio_busy(vm))) {
            vm->ended = true;
            vm->playing = false;
            if (vm->ndsp_ok)
                ndspChnSetPaused(0, true);
            return false;
        }
    }

    return true;
}

const uint8_t *video_module_frame(VideoModule *vm, int *w, int *h,
        int *stride)
{
    if (vm == NULL || !vm->opened || !vm->has_frame)
        return NULL;
    return (const uint8_t *)mp4_mvd_frame(vm->cur_slot, w, h, stride);
}

uint32_t
video_module_frame_id(const VideoModule *vm)
{
    return vm != NULL ? vm->frame_id : 0;
}

int
video_module_frame_format(void)
{
    return 1;   /* RGB565 (MVD output) */
}

void video_module_play(VideoModule *vm)
{
    if (vm == NULL || !vm->opened || vm->ended)
        return;
    if (vm->playing)
        return;
    vm->playing = true;
    vm->clk_t0 = osGetTime();
    vm->clk_running = true;
    if (vm->has_audio && vm->ndsp_ok)
        ndspChnSetPaused(0, false);
}

void video_module_pause(VideoModule *vm)
{
    if (vm == NULL || !vm->opened || !vm->playing)
        return;
    vm->playing = false;
    clk_pause(vm);
    if (vm->has_audio && vm->ndsp_ok)
        ndspChnSetPaused(0, true);
}

void video_module_toggle(VideoModule *vm)
{
    if (vm == NULL)
        return;
    if (vm->playing)
        video_module_pause(vm);
    else
        video_module_play(vm);
}

bool video_module_is_playing(const VideoModule *vm)
{
    return vm != NULL && vm->playing;
}

bool video_module_is_ended(const VideoModule *vm)
{
    return vm == NULL || vm->ended;
}

void video_module_seek(VideoModule *vm, double seconds)
{
    int64_t target_us;
    int64_t ticks;
    int kf, tvi, j;

    if (vm == NULL || !vm->opened)
        return;

    if (seconds < 0)
        seconds = 0;
    target_us = (int64_t)(seconds * 1000000.0);
    if (vm->m.v_timescale > 0)
        ticks = target_us * (int64_t)vm->m.v_timescale / 1000000LL;
    else
        ticks = 0;

    kf = mp4_keyframe_before(&vm->m, ticks);
    if (kf < 0)
        kf = 0;

    tvi = kf;
    while (tvi + 1 < vm->m.v_count &&
           v_time_us(&vm->m, tvi + 1) <= target_us)
        tvi++;

    mp4_mvd_reset();
    vm->pq_n = 0;
    vm->ft_n = 0;
    vm->has_frame = false;
    vm->cur_slot = -1;
    vm->v_next = kf;
    vm->seek_discard = true;

    for (j = kf; j <= tvi; j++) {
        int guard = 0;
        while (mp4_mvd_pending() && guard++ < 300) {
            int c = 0;
            int r = mp4_mvd_pump(NULL, 0, &c);
            if (r <= 0)
                break;
        }
        if (!feed_one(vm))
            break;
    }
    vm->seek_discard = false;
    vm->v_next = tvi + 1;

    vm->clk_base_us = target_us;
    vm->clk_t0 = osGetTime();
    vm->clk_running = vm->playing;
    reset_audio(vm, target_us);
    vm->ended = false;
}

double video_module_position(const VideoModule *vm)
{
    int64_t now;

    if (vm == NULL)
        return 0.0;
    now = clk_now(vm);
    if (now < 0)
        now = 0;
    return (double)now / 1000000.0;
}

double video_module_duration(const VideoModule *vm)
{
    if (vm == NULL)
        return 0.0;
    return mp4_duration_s(&vm->m);
}

void video_module_set_volume(VideoModule *vm, float volume)
{
    float mix[12];

    if (vm == NULL)
        return;
    if (volume < 0.0f)
        volume = 0.0f;
    if (volume > 2.0f)
        volume = 2.0f;
    vm->volume = volume;

    if (vm->ndsp_ok) {
        float hw = volume > 1.0f ? 1.0f : volume;
        memset(mix, 0, sizeof(mix));
        mix[0] = mix[1] = hw;
        ndspChnSetMix(0, mix);
    }
}

float video_module_volume(const VideoModule *vm)
{
    return vm != NULL ? vm->volume : 0.0f;
}

const char *video_module_error(const VideoModule *vm)
{
    if (vm == NULL)
        return mvd_last_error[0] != '\0' ? mvd_last_error :
                "video module: out of memory";
    return vm->error;
}
