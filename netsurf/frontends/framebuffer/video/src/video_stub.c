/*
 * Lite-build stubs for the video player.
 *
 * The browser UI is identical to the full build; only the video/FFmpeg
 * module is omitted so the 3DSX code segment stays inside the loader's
 * limits.  Video links simply do nothing in this build.
 */
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#include <libnsfb.h>
#include <libnsfb_event.h>

#include "video_player.h"

bool
fb_video_open(struct gui_window *gw, const char *path)
{
	(void)gw;
	(void)path;
	return false;
}

bool
fb_video_active(void)
{
	return false;
}

bool
fb_video_handle_control(const nsfb_event_t *event)
{
	(void)event;
	return false;
}

void
fb_video_close(void)
{
}

void
fb_video_log(const char *fmt, ...)
{
	FILE *fp;
	va_list ap;

	if (fmt == NULL)
		return;
	fp = fopen("sdmc:/3ds/video/video.log", "a");
	if (fp == NULL)
		return;
	va_start(ap, fmt);
	vfprintf(fp, fmt, ap);
	va_end(ap);
	fputc('\n', fp);
	fclose(fp);
}
