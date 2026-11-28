#ifndef VIDEO_MODULE_H
#define VIDEO_MODULE_H

#include <3ds.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Reusable MP4/H.264 + AAC video module for the Nintendo 3DS.
 *
 * Backends (selected by the dispatcher at runtime):
 *   - MVD hardware H.264 (New 3DS) + Helix AAC + NDSP
 *   - FFmpeg software H.264/AAC (Azahar / Old 3DS) + NDSP
 *
 * The caller owns the UI; this module only decodes, plays audio and keeps
 * A/V sync. One instance at a time.
 *
 * Supported: MP4/ISO-BMFF with one H.264 (avc1) video track and one AAC-LC
 * audio track. 2D only.
 */

typedef struct VideoModule VideoModule;

/* Open a local file. Returns NULL on failure; video_module_error() then
 * describes why. The path is a normal 3DS path, e.g. "sdmc:/3ds/video/a.mp4". */
VideoModule *video_module_open(const char *path);
void video_module_close(VideoModule *vm);

/* Drive decoding / audio refill / A-V sync. Call once per display frame.
 * Returns false when playback has ended or a fatal error occurred. */
bool video_module_update(VideoModule *vm);

/* Latest presented video frame, RGBA8888 (byte order R,G,B,A), or NULL.
 * w/h are the display size, stride is in pixels. The pointer is valid until
 * the next video_module_update(). */
const uint8_t *video_module_frame(VideoModule *vm, int *w, int *h, int *stride);

/* Increments whenever a new frame becomes the presented one. The UI can use
 * this to redraw only when the picture actually changed. */
uint32_t video_module_frame_id(const VideoModule *vm);

/* Pixel format of video_module_frame(): 0 = RGBA8888, 1 = RGB565. */
int video_module_frame_format(void);

void video_module_play(VideoModule *vm);
void video_module_pause(VideoModule *vm);
void video_module_toggle(VideoModule *vm);
bool video_module_is_playing(const VideoModule *vm);
bool video_module_is_ended(const VideoModule *vm);

/* Seek to an absolute position in seconds. Decoding restarts at the previous
 * keyframe; the landing frame is presented as soon as it is ready. */
void video_module_seek(VideoModule *vm, double seconds);

double video_module_position(const VideoModule *vm);
double video_module_duration(const VideoModule *vm);

void video_module_set_volume(VideoModule *vm, float volume); /* 0.0 .. 1.0 */
float video_module_volume(const VideoModule *vm);

const char *video_module_error(const VideoModule *vm);

#ifdef __cplusplus
}
#endif

#endif
