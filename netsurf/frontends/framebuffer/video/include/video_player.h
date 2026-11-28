#ifndef FB_VIDEO_PLAYER_H
#define FB_VIDEO_PLAYER_H

#include <stdbool.h>
#include <libnsfb_event.h>

struct gui_window;

/* Open the full-screen player. Returns false only if the overlay itself
 * cannot be created; a video that fails to open is shown with the error and
 * a Close button. */
bool fb_video_open(struct gui_window *gw, const char *path);

/* True while the player owns the screens/input. */
bool fb_video_active(void);

/* Route 3DS buttons to the player. Returns true when the event was consumed. */
bool fb_video_handle_control(const nsfb_event_t *event);

/* Close and destroy the player (safe to call when inactive). */
void fb_video_close(void);

/* Append a diagnostic line to sdmc:/3ds/video/video.log and stderr. */
void fb_video_log(const char *fmt, ...);

#endif
