/*
 * Video backend dispatcher.
 *
 * Keeps the public video_module API stable while allowing two independent
 * implementations to coexist in one binary:
 *   - MVD hardware H.264 (New 3DS only)
 *   - FFmpeg software H.264 (Azahar / Old 3DS)
 *
 * Auto mode prefers MVD when the console reports New 3DS and falls back to
 * the software backend if MVD refuses the stream. Create
 * sdmc:/3ds/video/backend containing "sw" or "mvd" to force one.
 */
#include "video_module.h"

#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

extern void fb_video_log(const char *fmt, ...);

extern void *mvd_video_module_open(const char *path);
extern void mvd_video_module_close(void *vm);
extern bool mvd_video_module_update(void *vm);
extern const uint8_t *mvd_video_module_frame(void *vm, int *w, int *h,
        int *stride);
extern uint32_t mvd_video_module_frame_id(const void *vm);
extern int mvd_video_module_frame_format(void);
extern void mvd_video_module_play(void *vm);
extern void mvd_video_module_pause(void *vm);
extern void mvd_video_module_toggle(void *vm);
extern bool mvd_video_module_is_playing(const void *vm);
extern bool mvd_video_module_is_ended(const void *vm);
extern void mvd_video_module_seek(void *vm, double seconds);
extern double mvd_video_module_position(const void *vm);
extern double mvd_video_module_duration(const void *vm);
extern void mvd_video_module_set_volume(void *vm, float volume);
extern float mvd_video_module_volume(const void *vm);
extern const char *mvd_video_module_error(const void *vm);

extern void *sw_video_module_open(const char *path);
extern void sw_video_module_close(void *vm);
extern bool sw_video_module_update(void *vm);
extern const uint8_t *sw_video_module_frame(void *vm, int *w, int *h,
        int *stride);
extern uint32_t sw_video_module_frame_id(const void *vm);
extern int sw_video_module_frame_format(void);
extern void sw_video_module_play(void *vm);
extern void sw_video_module_pause(void *vm);
extern void sw_video_module_toggle(void *vm);
extern bool sw_video_module_is_playing(const void *vm);
extern bool sw_video_module_is_ended(const void *vm);
extern void sw_video_module_seek(void *vm, double seconds);
extern double sw_video_module_position(const void *vm);
extern double sw_video_module_duration(const void *vm);
extern void sw_video_module_set_volume(void *vm, float volume);
extern float sw_video_module_volume(const void *vm);
extern const char *sw_video_module_error(const void *vm);

struct VideoModule {
    int backend;        /* 1 = MVD, 2 = software */
    void *impl;
};

static int g_format;
static char g_open_error[192];

static int
backend_choice(void)
{
    FILE *f;
    char buf[24];

    f = fopen("sdmc:/3ds/video/backend", "rb");
    if (f == NULL)
        return 0;
    memset(buf, 0, sizeof(buf));
    fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);

    if (strstr(buf, "sw") != NULL)
        return 2;
    if (strstr(buf, "mvd") != NULL)
        return 1;
    return 0;
}

/* The MVD backend demuxes MP4/M4V/MOV itself and feeds H.264 NAL units to
 * mvd:STD.  Other containers (AVI, MPEG-TS, WebM/MKV) must use FFmpeg even
 * on a New 3DS. */
static bool
path_is_mp4(const char *path)
{
    const char *end;
    const char *dot;

    if (path == NULL)
        return false;
    end = strpbrk(path, "?#");
    if (end == NULL)
        end = path + strlen(path);
    dot = end;
    while (dot > path && dot[-1] != '/' && dot[-1] != '.')
        dot--;
    if (dot <= path || dot[-1] != '.')
        return false;
    return (end - dot == 3 && strncasecmp(dot, "mp4", 3) == 0) ||
           (end - dot == 3 && strncasecmp(dot, "m4v", 3) == 0) ||
           (end - dot == 3 && strncasecmp(dot, "mov", 3) == 0);
}

VideoModule *
video_module_open(const char *path)
{
    VideoModule *vm;
    bool isnew = false;
    int mode;

    vm = calloc(1, sizeof(*vm));
    if (vm == NULL)
        return NULL;

    g_open_error[0] = '\0';
    mode = backend_choice();
    APT_CheckNew3DS(&isnew);

    if (mode == 2 || (!isnew && mode != 1) ||
        (mode == 0 && !path_is_mp4(path))) {
        vm->backend = 2;
        vm->impl = sw_video_module_open(path);
    } else {
        vm->backend = 1;
        vm->impl = mvd_video_module_open(path);
        if (vm->impl == NULL) {
            fb_video_log("dispatch: MVD unavailable, using software");
            vm->backend = 2;
            vm->impl = sw_video_module_open(path);
        }
    }

    if (vm->impl == NULL) {
        const char *err = vm->backend == 1 ?
                mvd_video_module_error(NULL) :
                sw_video_module_error(NULL);
        snprintf(g_open_error, sizeof(g_open_error), "%s", err);
        free(vm);
        return NULL;
    }

    g_format = (vm->backend == 1) ?
            mvd_video_module_frame_format() :
            sw_video_module_frame_format();
    fb_video_log("dispatch: backend=%s format=%d",
            vm->backend == 1 ? "MVD" : "software", g_format);
    return vm;
}

void
video_module_close(VideoModule *vm)
{
    if (vm == NULL)
        return;
    if (vm->backend == 1)
        mvd_video_module_close(vm->impl);
    else
        sw_video_module_close(vm->impl);
    free(vm);
}

bool
video_module_update(VideoModule *vm)
{
    if (vm == NULL)
        return false;
    return vm->backend == 1 ?
            mvd_video_module_update(vm->impl) :
            sw_video_module_update(vm->impl);
}

const uint8_t *
video_module_frame(VideoModule *vm, int *w, int *h, int *stride)
{
    if (vm == NULL)
        return NULL;
    return vm->backend == 1 ?
            mvd_video_module_frame(vm->impl, w, h, stride) :
            sw_video_module_frame(vm->impl, w, h, stride);
}

uint32_t
video_module_frame_id(const VideoModule *vm)
{
    if (vm == NULL)
        return 0;
    return vm->backend == 1 ?
            mvd_video_module_frame_id(vm->impl) :
            sw_video_module_frame_id(vm->impl);
}

int
video_module_frame_format(void)
{
    return g_format;
}

void
video_module_play(VideoModule *vm)
{
    if (vm == NULL)
        return;
    if (vm->backend == 1)
        mvd_video_module_play(vm->impl);
    else
        sw_video_module_play(vm->impl);
}

void
video_module_pause(VideoModule *vm)
{
    if (vm == NULL)
        return;
    if (vm->backend == 1)
        mvd_video_module_pause(vm->impl);
    else
        sw_video_module_pause(vm->impl);
}

void
video_module_toggle(VideoModule *vm)
{
    if (vm == NULL)
        return;
    if (vm->backend == 1)
        mvd_video_module_toggle(vm->impl);
    else
        sw_video_module_toggle(vm->impl);
}

bool
video_module_is_playing(const VideoModule *vm)
{
    if (vm == NULL)
        return false;
    return vm->backend == 1 ?
            mvd_video_module_is_playing(vm->impl) :
            sw_video_module_is_playing(vm->impl);
}

bool
video_module_is_ended(const VideoModule *vm)
{
    if (vm == NULL)
        return true;
    return vm->backend == 1 ?
            mvd_video_module_is_ended(vm->impl) :
            sw_video_module_is_ended(vm->impl);
}

void
video_module_seek(VideoModule *vm, double seconds)
{
    if (vm == NULL)
        return;
    if (vm->backend == 1)
        mvd_video_module_seek(vm->impl, seconds);
    else
        sw_video_module_seek(vm->impl, seconds);
}

double
video_module_position(const VideoModule *vm)
{
    if (vm == NULL)
        return 0.0;
    return vm->backend == 1 ?
            mvd_video_module_position(vm->impl) :
            sw_video_module_position(vm->impl);
}

double
video_module_duration(const VideoModule *vm)
{
    if (vm == NULL)
        return 0.0;
    return vm->backend == 1 ?
            mvd_video_module_duration(vm->impl) :
            sw_video_module_duration(vm->impl);
}

void
video_module_set_volume(VideoModule *vm, float volume)
{
    if (vm == NULL)
        return;
    if (vm->backend == 1)
        mvd_video_module_set_volume(vm->impl, volume);
    else
        sw_video_module_set_volume(vm->impl, volume);
}

float
video_module_volume(const VideoModule *vm)
{
    if (vm == NULL)
        return 0.0f;
    return vm->backend == 1 ?
            mvd_video_module_volume(vm->impl) :
            sw_video_module_volume(vm->impl);
}

const char *
video_module_error(const VideoModule *vm)
{
    if (vm == NULL)
        return g_open_error[0] != '\0' ? g_open_error :
                "video: no backend";
    return vm->backend == 1 ?
            mvd_video_module_error(vm->impl) :
            sw_video_module_error(vm->impl);
}
