/*
 * Copyright 2008, 2014 Vincent Sanders <vince@netsurf-browser.org>
 *
 * This file is part of NetSurf, http://www.netsurf-browser.org/
 *
 * NetSurf is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; version 2 of the License.
 *
 * NetSurf is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include <stdint.h>
#include <ctype.h>
#include <strings.h>
#include <limits.h>
#include <math.h>
#include <getopt.h>
#include <assert.h>
#include <string.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdio.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <nsutils/time.h>

#include <libnsfb.h>
#include <libnsfb_plot.h>
#include <libnsfb_plot_util.h>
#include <libnsfb_event.h>

#include "utils/utils.h"
#include "utils/nsoption.h"
#include "utils/filepath.h"
#include "utils/log.h"
#include "utils/messages.h"
#include "utils/url.h"
#include "utils/useragent.h"
#include "netsurf/browser_window.h"
#include "netsurf/content.h"
#include "netsurf/keypress.h"
#include "desktop/browser_history.h"
#include "netsurf/plotters.h"
#include "netsurf/window.h"
#include "netsurf/misc.h"
#include "netsurf/netsurf.h"
#include "netsurf/cookie_db.h"
#include "content/fetch.h"

#include "framebuffer/gui.h"
#include "framebuffer/fbtk.h"
#include "framebuffer/framebuffer.h"
#include "framebuffer/schedule.h"
#include "framebuffer/findfile.h"
#include "framebuffer/image_data.h"
#include "framebuffer/font.h"
#include "framebuffer/clipboard.h"
#include "framebuffer/fetch.h"
#include "framebuffer/bitmap.h"
#include <dom/dom.h>
#include "content/handlers/html/box.h"
#include "content/handlers/html/html_save.h"
#include "framebuffer/local_history.h"
#include "framebuffer/corewindow.h"
#include "3ds.h"
#ifdef __3DS__
#include "content/hlcache.h"
#ifdef WITH_FS_BACKING_STORE
#include "content/backing_store.h"
#endif
#include "content/urldb.h"
#include "utils/corestrings.h"
#include "utils/utf8.h"
#include "fbtk/widget.h"
#include "video_player.h"
#endif


#define NSFB_TOOLBAR_DEFAULT_LAYOUT "blfsrutc"

#ifdef __3DS__
/* libnsfb colours use ABGR byte order. */
#define FB_3DS_TOP_WIDTH          400
#define FB_3DS_SCREEN_HEIGHT      240
#define FB_3DS_TOUCH_WIDTH        320
#define FB_3DS_DESKTOP_WIDTH      980
#define FB_3DS_TOUCH_X            ((FB_3DS_TOP_WIDTH - FB_3DS_TOUCH_WIDTH) / 2)
#define FB_3DS_STATUS_HEIGHT      25
#define FB_3DS_URLBAR_HEIGHT      38
#define FB_3DS_URLBAR_Y           (FB_3DS_SCREEN_HEIGHT)
#define FB_3DS_TOOLBAR_HEIGHT     28
#define FB_3DS_TOOLBAR_Y          (2 * FB_3DS_SCREEN_HEIGHT - FB_3DS_TOOLBAR_HEIGHT)
#define FB_3DS_PAGE_HEIGHT        480
#define FB_3DS_TOOLBAR_BG         0xFFF4F2EF
#define FB_3DS_BUTTON_BG          0xFFFFFFFF
#define FB_3DS_BUTTON_BORDER      0xFFE0D8D0
#define FB_3DS_KEY_SHADOW         0xFFE8E8E8
#define FB_3DS_MENU_BG            0xFFFFFFFF
#define FB_3DS_MENU_HEADER        0xFFF3EEE9
#define FB_3DS_MENU_TEXT          0xFF333333
#define FB_3DS_MENU_ROW           0xFFFFFFFF
#define FB_3DS_PANEL_BG           0xFFF8F4EF
#define FB_3DS_PANEL_RULE         0xFFE4DAD0
#define FB_3DS_MENU_BUTTON        0xFFF5F5F5
#define FB_3DS_STATUS_BG          0xFFFFFFFF
#define FB_3DS_STATUS_PRIMARY     0xFF333333
#define FB_3DS_STATUS_MUTED       0xFF707070
#define FB_3DS_ACCENT             0xFF89633C
#define FB_3DS_ACCENT_LIGHT       0xFFF0E6D9
#define FB_3DS_STATUS_BLUE        0xFF906943
#define FB_3DS_STATUS_DIVIDER     0xFFE0D8D3
#define FB_3DS_ICON_INK           0xFF625044
#define FB_3DS_ICON_MUTED         0xFFC0B5AC
#define FB_3DS_TOOL_FACE          0xFFF0F0F0
#define FB_3DS_TOOL_EDGE          0xFFE0D8D0
#define FB_3DS_STYLUS_HOLD_MS     480
#define FB_3DS_GLOBE_PERIOD_MS    6800
#define FB_3DS_GLOBE_FRAME_MS      50
#define FB_3DS_IMAGE_DIR          "sdmc:/.netsurf/images"
#define FB_BOOKMARK_ROW_HEIGHT   35
#define FB_BOOKMARK_FADE_MS       220
#define FB_BOOKMARK_CLOSE_MS      140
#define FB_BOOKMARK_FRAME_MS      20
#define FB_BOOKMARK_FRAME_PIXELS  (FB_3DS_TOUCH_WIDTH * FB_3DS_SCREEN_HEIGHT)
#define FB_HISTORY_LIMIT          128
#define FB_HISTORY_FILE           "sdmc:/.netsurf/URLs"
#define FB_JAVASCRIPT_FILE        "sdmc:/.netsurf/javascript"
#define FB_HTTP_CACHE_DIR         "sdmc:/.netsurf/http-cache"
#define FB_3DS_MAX_TABS          12
#define FB_ACTION_HEIGHT          174
#define FB_ACTION_ADDRESS_HEIGHT   42
#define FB_ACTION_WIDTH           212
#define FB_ACTION_ADDRESS_WIDTH   300
#define FB_PANEL_FOOTER_Y         203
#define FB_TAB_HEADER_HEIGHT      23
#define FB_TAB_TILE_PITCH_Y       26
#define FB_TAB_LIST_WIDTH         280
#define FB_TAB_POPUP_WIDTH        (FB_TAB_LIST_WIDTH + 20)
#define FB_TAB_FOOTER_HEIGHT      31

#include "framebuffer/chrome_3ds_icons.h"
#endif

fbtk_widget_t *fbtk;

static bool fb_complete = false;

struct gui_window *input_window = NULL;
struct gui_window *search_current_window;
struct gui_window *window_list = NULL;

#ifdef __3DS__
struct fb_bookmark {
	char url[512];
	char title[160];
};

static struct fb_bookmark fb_bookmarks[FB_MAX_BOOKMARKS];
static int fb_bookmark_count;

#define FB_UI_SOUND_CHANNEL 23
#define FB_UI_SOUND_RATE 22050
#define FB_UI_SOUND_SAMPLES 880

static int16_t *fb_ui_sound_pcm;
static ndspWaveBuf fb_ui_sound_buffer;
static bool fb_ui_sound_attempted;
static struct {
	struct nsurl *url;
	time_t last_visit;
} fb_recent_history[FB_HISTORY_LIMIT];
static int fb_recent_history_count;
static int fb_edit_index = -1;
static struct gui_window *fb_active_window;

static int fb_search_engine = 0; /* 0 Google, 1 Yahoo, 2 DuckDuckGo */
static const char *fb_search_names[] = { "Google", "Yahoo", "DuckDuckGo" };
static const char *fb_search_urls[] = {
	"https://www.google.com/search?q=",
	"https://search.yahoo.com/search?p=",
	"https://duckduckgo.com/?q="
};
#endif

static void fb_update_back_forward(struct gui_window *gw);
static void throbber_advance(void *pw);
static bool fb_open_url(struct gui_window *gw, const char *address);
static bool fb_url_is_video(const char *address);
static bool fb_video_link_at(struct gui_window *gw, int x, int y);
static void fb_browser_force_redraw(struct gui_window *gw);
#ifdef __3DS__
static void fb_video_page_check(struct gui_window *gw);
static void fb_video_page_clear(struct gui_window *gw);
static void fb_video_banner_draw(struct gui_window *gw,
		fbtk_widget_t *widget);
static bool fb_video_banner_at(struct gui_window *gw, int x, int y);
static void fb_start_top_draw(struct gui_window *gw, fbtk_widget_t *widget);
static void fb_page_top_update(struct gui_window *gw);
static void fb_start_globe_tick(void *pw);
static void fb_start_globe_update(struct gui_window *gw);
static void fb_menu_show(struct gui_window *gw, bool show);
static void fb_settings_show(struct gui_window *gw, bool show);
static void fb_info_show(struct gui_window *gw, bool show);
static void fb_bookmarks_show(struct gui_window *gw, bool show);
static void fb_bookmark_fade_stop(struct gui_window *gw);
static void fb_saved_pages_select(struct gui_window *gw, bool history);
static bool fb_saved_pages_input(struct gui_window *gw, enum nsfb_key_code_e key);
static void fb_bookmarks_scroll(struct gui_window *gw, int amount);
static void fb_bookmark_edit_show(struct gui_window *gw, bool show);
static void fb_history_show(struct gui_window *gw);
static void fb_history_hide(void *pw);
static void fb_3ds_apply_text_wrap(struct gui_window *gw);
static void fb_3ds_zoom(struct gui_window *gw, int direction);
static float fb_3ds_fit_scale(struct gui_window *gw);
static void fb_3ds_update_zoom_buttons(struct gui_window *gw);
static bool fb_3ds_double_tap(struct gui_window *gw, int x, int y, int doc_x,
		int doc_y, uint64_t time);
static void fb_minimap_show(struct gui_window *gw);
static void fb_minimap_hide(void *pw);
static void fb_context_close(struct gui_window *gw);
static void fb_stylus_hold(void *pw);
static void fb_stylus_release(struct gui_window *gw, int x, int y);
static void fb_stylus_cancel(struct gui_window *gw);
static void fb_start_shortcuts_refresh(struct gui_window *gw);
static void fb_start_page_update(struct gui_window *gw);
static void fb_start_favicon(nsfb_t *surface, int x, int y, const char *label,
		const nsfb_bbox_t *clip);
static void fb_tabs_show(struct gui_window *gw, bool show);
static void fb_tabs_activate(struct gui_window *gw);
static nserror fb_tabs_open(struct gui_window *gw, struct nsurl *url, bool foreground);
static struct gui_window *fb_tab_at(int index, int count);
static struct fbtk_bitmap *fb_3ds_mono_icon(struct fbtk_bitmap *source);
static struct fbtk_bitmap *fb_3ds_dark_icon(struct fbtk_bitmap *source);
static void fb_controls_text(const struct rect *clip, int x, int y,
		int pixels, colour foreground, const char *label);
static void fb_fill_round_rect(nsfb_t *surface, int x, int y, int width,
		int height, int radius, colour fill);

static bool
fb_3ds_full_panel_visible(const struct gui_window *gw)
{
	return gw->bookmarks_window->mapped || gw->bookmark_edit_window->mapped ||
	       gw->settings_window->mapped || gw->info_window->mapped ||
	       gw->context_panel->mapped;
}

static bool
fb_3ds_overlay_visible(const struct gui_window *gw)
{
	return gw->menu->mapped || gw->tabs_panel->mapped ||
			fb_3ds_full_panel_visible(gw);
}

/* Fit narrow pages to the centre of both screens. For a wider page,
 * start at the left edge of the touch screen so both ends are reachable. */
static int
fb_3ds_page_offset_for_width(int width)
{
	return max(FB_3DS_TOUCH_X, (FB_3DS_TOP_WIDTH - width) / 2);
}

static int
fb_3ds_page_offset_x(struct gui_window *gw)
{
	float scale = browser_window_get_scale(gw->bw);
	int layout_width = gw->layout_width > 0 ? gw->layout_width :
			FB_3DS_TOP_WIDTH;
	if (scale <= 0.0f)
		scale = 1.0f;
	return fb_3ds_page_offset_for_width((int)ceilf(layout_width * scale));
}

static int
fb_3ds_visible_page_bottom(const struct gui_window *gw)
{
	if (gw->start_panel->mapped || fb_3ds_full_panel_visible(gw))
		return FB_3DS_SCREEN_HEIGHT;
	/* Floating panels cover a portion of the page without resizing it. */
	return gw->toolbar->mapped ? FB_3DS_TOOLBAR_Y : FB_3DS_PAGE_HEIGHT;
}

static void
fb_3ds_update_toolbar(struct gui_window *gw)
{
	bool visible = gw->menu->mapped || gw->tabs_panel->mapped ||
			(!fb_3ds_full_panel_visible(gw) &&
			 (gw->start_panel->mapped || !gw->toolbar_hidden));

	if (gw->toolbar->mapped != visible) {
		fbtk_set_mapping(gw->toolbar, visible);
		fb_browser_force_redraw(gw);
	}
	fb_start_globe_update(gw);
}

static void
fb_3ds_show_panel(struct gui_window *gw, fbtk_widget_t *panel, bool show)
{
	bool changed = panel->mapped != show;

	fbtk_set_mapping(panel, show);
	fb_3ds_update_toolbar(gw);
	if (changed)
		fb_browser_force_redraw(gw);
}

static void
fb_3ds_show_toolbar(struct gui_window *gw, bool show)
{
	if (gw->toolbar_hidden == !show)
		return;
	gw->toolbar_hidden = !show;
	fb_3ds_update_toolbar(gw);
}
#endif

/* private data for browser user widget */
struct browser_widget_s {
	struct browser_window *bw; /**< The browser window connected to this gui window */
	int scrollx, scrolly; /**< scroll offsets. */
	int origin_y; /**< page origin; 240 = bottom-screen-first mode. */

	/* Pending window redraw state. */
	bool redraw_required; /**< flag indicating the foreground loop
			       * needs to redraw the browser widget.
			       */
	bbox_t redraw_box; /**< Area requiring redraw. */
	bool pan_required; /**< flag indicating the foreground loop
			    * needs to pan the window.
			    */
	int panx, pany; /**< Panning required. */
};

static struct gui_drag {
	enum state {
		GUI_DRAG_NONE,
		GUI_DRAG_PRESSED,
		GUI_DRAG_DRAG,
		GUI_DRAG_SCROLL,
		GUI_DRAG_TEXT,
		GUI_DRAG_IMAGE,
		GUI_DRAG_LINK
	} state;
	int button;
	int x;
	int y;
	int last_x;
	int last_y;
	bool grabbed_pointer;
} gui_drag;


/**
 * Cause an abnormal program termination.
 *
 * \note This never returns and is intended to terminate without any cleanup.
 *
 * \param error The message to display to the user.
 */
static void die(const char *error)
{
	fprintf(stderr, "%s\n", error);
	exit(1);
}


/**
 * Warn the user of an event.
 *
 * \param[in] warning A warning looked up in the message translation table
 * \param[in] detail Additional text to be displayed or NULL.
 * \return NSERROR_OK on success or error code if there was a
 *           faliure displaying the message to the user.
 */
static nserror fb_warn_user(const char *warning, const char *detail)
{
	NSLOG(netsurf, INFO, "%s %s", warning, detail);
	return NSERROR_OK;
}

/* queue a redraw operation, co-ordinates are relative to the window */
static void
fb_queue_redraw(struct fbtk_widget_s *widget, int x0, int y0, int x1, int y1)
{
	struct browser_widget_s *bwidget = fbtk_get_userpw(widget);

	bwidget->redraw_box.x0 = min(bwidget->redraw_box.x0, x0);
	bwidget->redraw_box.y0 = min(bwidget->redraw_box.y0, y0);
	bwidget->redraw_box.x1 = max(bwidget->redraw_box.x1, x1);
	bwidget->redraw_box.y1 = max(bwidget->redraw_box.y1, y1);

	if (fbtk_clip_to_widget(widget, &bwidget->redraw_box)) {
		bwidget->redraw_required = true;
		fbtk_request_redraw(widget);
	} else {
		bwidget->redraw_box.y0 = bwidget->redraw_box.x0 = INT_MAX;
		bwidget->redraw_box.y1 = bwidget->redraw_box.x1 = -(INT_MAX);
		bwidget->redraw_required = false;
	}
}

/* queue a window scroll */
static void
widget_scroll_y(struct gui_window *gw, int y, bool abs)
{
	struct browser_widget_s *bwidget = fbtk_get_userpw(gw->browser);
	int content_width, content_height;
	int height;

	NSLOG(netsurf, DEEPDEBUG, "window scroll");
	if (abs) {
		bwidget->pany = y - bwidget->scrolly;
	} else {
		bwidget->pany += y;
	}

	browser_window_get_extents(gw->bw, true,
			&content_width, &content_height);

	height = fbtk_get_height(gw->browser);

	/* Short pages have a zero scroll range. */
#ifdef __3DS__
	/* The toolbar overlays the page without changing its layout. */
	if (!gw->toolbar_hidden)
		height -= FB_3DS_TOOLBAR_HEIGHT;
#endif
	bwidget->pany = max(0, min(bwidget->scrolly + bwidget->pany,
			content_height + bwidget->origin_y - height)) -
			bwidget->scrolly;

	if (bwidget->pany == 0)
		return;

	bwidget->pan_required = true;

	fbtk_request_redraw(gw->browser);

	fbtk_set_scroll_position(gw->vscroll, bwidget->scrolly + bwidget->pany);
}

/* queue a window scroll */
static void
widget_scroll_x(struct gui_window *gw, int x, bool abs)
{
	struct browser_widget_s *bwidget = fbtk_get_userpw(gw->browser);
	int content_width, content_height;
	int width;

	if (abs) {
		bwidget->panx = x - bwidget->scrollx;
	} else {
		bwidget->panx += x;
	}

	browser_window_get_extents(gw->bw, true,
			&content_width, &content_height);

	width = fbtk_get_width(gw->browser);
	(void)width;

#ifdef __3DS__
	/* The touch screen must be able to reach the whole page. */
	bwidget->panx = max(0, min(bwidget->scrollx + bwidget->panx,
			max(0, content_width - FB_3DS_TOUCH_WIDTH))) -
			bwidget->scrollx;
#else
	bwidget->panx = max(0, min(bwidget->scrollx + bwidget->panx,
			content_width - width)) - bwidget->scrollx;
#endif

	if (bwidget->panx == 0)
		return;

	bwidget->pan_required = true;

	fbtk_request_redraw(gw->browser);

	fbtk_set_scroll_position(gw->hscroll, max(0, bwidget->scrollx + bwidget->panx));
}

static void
fb_link_clear(struct gui_window *gw)
{
	if (gw->link_selected)
		fbtk_request_redraw(gw->browser);
	gw->link_selected = false;
	gw->link_index = -1;
}

#ifdef __3DS__
static void
fb_3ds_pan_page(struct gui_window *gw, int dx, int dy)
{
	if (dx == 0 && dy == 0)
		return;
	fb_link_clear(gw);
	fb_history_hide(gw);
	gw->last_tap_time = 0;
	widget_scroll_x(gw, dx, false);
	widget_scroll_y(gw, dy, false);
	fb_minimap_show(gw);
}

static bool
fb_stylus_pan(struct gui_window *gw, int x, int y)
{
	if (gui_drag.state == GUI_DRAG_PRESSED &&
	    (abs(x - gui_drag.x) > 4 || abs(y - gui_drag.y) > 4)) {
		framebuffer_schedule(-1, fb_stylus_hold, gw);
		gui_drag.state = GUI_DRAG_SCROLL;
		gui_drag.last_x = gui_drag.x;
		gui_drag.last_y = gui_drag.y;
	}
	if (gui_drag.state != GUI_DRAG_SCROLL)
		return false;
	fb_3ds_pan_page(gw, gui_drag.last_x - x, gui_drag.last_y - y);
	gui_drag.last_x = x;
	gui_drag.last_y = y;
	return true;
}
#endif

static void
fb_pan(fbtk_widget_t *widget,
       struct browser_widget_s *bwidget,
       struct browser_window *bw,
       struct gui_window *gw)
{
#ifdef __3DS__
	/* Bottom-first pages only move vertically inside the rendered page
	 * column. Blit that column and repaint just the newly exposed strip
	 * instead of rerendering the whole page. The grey top-screen chrome
	 * is outside the column, so it stays perfectly still. */
	if (!bwidget->redraw_required && !fb_3ds_overlay_visible(gw) &&
	    bwidget->origin_y == FB_3DS_SCREEN_HEIGHT && bwidget->panx == 0 &&
	    gw->page_top != NULL && gw->page_top->mapped) {
		nsfb_t *nsfb = fbtk_get_nsfb(widget);
		float scale = browser_window_get_scale(gw->bw);
		int x = fbtk_get_absx(widget);
		int y = fbtk_get_absy(widget);
		int height = fbtk_get_height(widget);
		int content_w;
		int x0, x1;
		int y_top = max(y, FB_3DS_STATUS_HEIGHT);
		int y_bot = min(y + height, fb_3ds_visible_page_bottom(gw));
		int page_y = y + bwidget->origin_y - bwidget->scrolly;
		int src_top = max(y_top, page_y);
		int dst_top;
		int copy_h;
		nsfb_bbox_t srcbox, dstbox;
		bool blitted = false;

		if (scale <= 0.0f)
			scale = 1.0f;
		content_w = (int)ceilf((float)(gw->layout_width > 0 ?
				gw->layout_width : FB_3DS_TOP_WIDTH) * scale);
		x0 = x + fb_3ds_page_offset_x(gw) - bwidget->scrollx;
		x1 = x0 + content_w;
		if (x0 < x)
			x0 = x;
		if (x1 > x + fbtk_get_width(widget))
			x1 = x + fbtk_get_width(widget);
		if (x0 >= x1)
			goto pan_fallback;

		if (bwidget->pany > 0) {
			dst_top = src_top - bwidget->pany;
			if (dst_top < y_top) {
				src_top += y_top - dst_top;
				dst_top = y_top;
			}
			copy_h = y_bot - src_top;
			if (copy_h > 0) {
				srcbox = (nsfb_bbox_t) { x0, src_top,
						x1, y_bot };
				dstbox = (nsfb_bbox_t) { x0, dst_top,
						x1, dst_top + copy_h };
				nsfb_plot_copy(nsfb, &srcbox, nsfb, &dstbox);
				nsfb_update(nsfb, &dstbox);
				fb_queue_redraw(widget, x0 - x,
						dst_top + copy_h - y,
						x1 - x, y_bot - y);
				blitted = true;
			}
		} else if (bwidget->pany < 0) {
			dst_top = src_top - bwidget->pany;
			copy_h = y_bot + bwidget->pany - src_top;
			if (copy_h > 0) {
				srcbox = (nsfb_bbox_t) { x0, src_top,
						x1, src_top + copy_h };
				dstbox = (nsfb_bbox_t) { x0, dst_top,
						x1, dst_top + copy_h };
				nsfb_plot_copy(nsfb, &srcbox, nsfb, &dstbox);
				nsfb_update(nsfb, &dstbox);
				if (page_y <= y_top) {
					/* The page reaches the status bar; the
					 * exposed top strip is page content. */
					fb_queue_redraw(widget, x0 - x,
							y_top - y, x1 - x,
							dst_top - y);
				} else {
					/* Newly uncovered area is chrome. */
					fbtk_request_redraw(gw->page_top);
				}
				blitted = true;
			}
		}

		if (blitted) {
			bwidget->scrolly += bwidget->pany;
			bwidget->panx = 0;
			bwidget->pany = 0;
			bwidget->pan_required = false;
			return;
		}
	}

pan_fallback:
	/* Fallback: full page redraw. */
	bwidget->scrollx += bwidget->panx;
	bwidget->scrolly += bwidget->pany;
	bwidget->panx = 0;
	bwidget->pany = 0;
	bwidget->pan_required = false;
	fb_queue_redraw(widget, 0, 0, fbtk_get_width(widget),
			fbtk_get_height(widget));
#else
	int x;
	int y;
	int width;
	int height;
	nsfb_bbox_t srcbox;
	nsfb_bbox_t dstbox;

	nsfb_t *nsfb = fbtk_get_nsfb(widget);

	height = fbtk_get_height(widget);
	width = fbtk_get_width(widget);

	NSLOG(netsurf, DEEPDEBUG, "panning %d, %d",
			bwidget->panx, bwidget->pany);

	x = fbtk_get_absx(widget);
	y = fbtk_get_absy(widget);

	/* if the pan exceeds the viewport size just redraw the whole area */
	if (bwidget->pany >= height || bwidget->pany <= -height ||
	    bwidget->panx >= width || bwidget->panx <= -width) {

		bwidget->scrolly += bwidget->pany;
		bwidget->scrollx += bwidget->panx;
		fb_queue_redraw(widget, 0, 0, width, height);

		/* ensure we don't try to scroll again */
		bwidget->panx = 0;
		bwidget->pany = 0;
		bwidget->pan_required = false;
		return;
	}

	if (bwidget->pany < 0) {
		/* pan up by less then viewport height */
		srcbox.x0 = x;
		srcbox.y0 = y;
		srcbox.x1 = srcbox.x0 + width;
		srcbox.y1 = srcbox.y0 + height + bwidget->pany;

		dstbox.x0 = x;
		dstbox.y0 = y - bwidget->pany;
		dstbox.x1 = dstbox.x0 + width;
		dstbox.y1 = dstbox.y0 + height + bwidget->pany;

		/* move part that remains visible up */
		nsfb_plot_copy(nsfb, &srcbox, nsfb, &dstbox);

		/* redraw newly exposed area */
		bwidget->scrolly += bwidget->pany;
		fb_queue_redraw(widget, 0, 0, width, - bwidget->pany);

	} else if (bwidget->pany > 0) {
		/* pan down by less then viewport height */
		srcbox.x0 = x;
		srcbox.y0 = y + bwidget->pany;
		srcbox.x1 = srcbox.x0 + width;
		srcbox.y1 = srcbox.y0 + height - bwidget->pany;

		dstbox.x0 = x;
		dstbox.y0 = y;
		dstbox.x1 = dstbox.x0 + width;
		dstbox.y1 = dstbox.y0 + height - bwidget->pany;

		/* move part that remains visible down */
		nsfb_plot_copy(nsfb, &srcbox, nsfb, &dstbox);

		/* redraw newly exposed area */
		bwidget->scrolly += bwidget->pany;
		fb_queue_redraw(widget, 0, height - bwidget->pany,
				width, height);
	}

	if (bwidget->panx < 0) {
		/* pan left by less then viewport width */
		srcbox.x0 = x;
		srcbox.y0 = y;
		srcbox.x1 = srcbox.x0 + width + bwidget->panx;
		srcbox.y1 = srcbox.y0 + height;

		dstbox.x0 = x - bwidget->panx;
		dstbox.y0 = y;
		dstbox.x1 = dstbox.x0 + width + bwidget->panx;
		dstbox.y1 = dstbox.y0 + height;

		/* move part that remains visible left */
		nsfb_plot_copy(nsfb, &srcbox, nsfb, &dstbox);

		/* redraw newly exposed area */
		bwidget->scrollx += bwidget->panx;
		fb_queue_redraw(widget, 0, 0, -bwidget->panx, height);

	} else if (bwidget->panx > 0) {
		/* pan right by less then viewport width */
		srcbox.x0 = x + bwidget->panx;
		srcbox.y0 = y;
		srcbox.x1 = srcbox.x0 + width - bwidget->panx;
		srcbox.y1 = srcbox.y0 + height;

		dstbox.x0 = x;
		dstbox.y0 = y;
		dstbox.x1 = dstbox.x0 + width - bwidget->panx;
		dstbox.y1 = dstbox.y0 + height;

		/* move part that remains visible right */
		nsfb_plot_copy(nsfb, &srcbox, nsfb, &dstbox);

		/* redraw newly exposed area */
		bwidget->scrollx += bwidget->panx;
		fb_queue_redraw(widget, width - bwidget->panx, 0,
				width, height);
	}

	bwidget->pan_required = false;
	bwidget->panx = 0;
	bwidget->pany = 0;
#endif
}

static void
fb_redraw(fbtk_widget_t *widget,
	  struct browser_widget_s *bwidget,
	  struct gui_window *gw)
{
	int x;
	int y;
	int caret_x, caret_y, caret_h;
	int content_x;
	struct rect clip;
	struct redraw_context ctx = {
		.interactive = true,
		.background_images = true,
		.plot = &fb_plotters
	};
	nsfb_t *nsfb = fbtk_get_nsfb(widget);

	x = fbtk_get_absx(widget);
	y = fbtk_get_absy(widget);
	content_x = x + fb_3ds_page_offset_x(gw) - bwidget->scrollx;

	/* Invalidated rectangles already include the page offset. */
	bwidget->redraw_box.y0 += y;
	bwidget->redraw_box.y1 += y;
	bwidget->redraw_box.x0 += x;
	bwidget->redraw_box.x1 += x;

#ifdef __3DS__
	bwidget->redraw_box.y0 = max(bwidget->redraw_box.y0,
			FB_3DS_STATUS_HEIGHT);
	bwidget->redraw_box.y1 = min(bwidget->redraw_box.y1,
			fb_3ds_visible_page_bottom(gw));
#endif
	if (bwidget->redraw_box.y0 >= bwidget->redraw_box.y1)
		goto done;

	nsfb_claim(nsfb, &bwidget->redraw_box);

	/* redraw bounding box is relative to window */
	clip.x0 = bwidget->redraw_box.x0;
	clip.y0 = bwidget->redraw_box.y0;
	clip.x1 = bwidget->redraw_box.x1;
	clip.y1 = bwidget->redraw_box.y1;

	browser_window_redraw(gw->bw,
			content_x,
			y - bwidget->scrolly + bwidget->origin_y,
			&clip, &ctx);

	if (fbtk_get_caret(widget, &caret_x, &caret_y, &caret_h)) {
		/* This widget has caret, so render it */
		nsfb_bbox_t line;
		nsfb_plot_pen_t pen;

		line.x0 = content_x + caret_x;
		line.y0 = y - bwidget->scrolly + bwidget->origin_y + caret_y;
		line.x1 = line.x0;
		line.y1 = line.y0 + caret_h;

		pen.stroke_type = NFSB_PLOT_OPTYPE_SOLID;
		pen.stroke_width = 1;
		pen.stroke_colour = 0xFF0000FF;

		nsfb_plot_line(nsfb, &line, &pen);
	}

	nsfb_update(nsfb, &bwidget->redraw_box);

done:
	bwidget->redraw_box.y0 = bwidget->redraw_box.x0 = INT_MAX;
	bwidget->redraw_box.y1 = bwidget->redraw_box.x1 = INT_MIN;
	bwidget->redraw_required = false;
}

/* Draw a rounded rectangle outline using a connected polyline. */
static void
fb_plot_round_rect(nsfb_t *nsfb, nsfb_bbox_t *rect,
		nsfb_colour_t colour, int line_width)
{
	nsfb_point_t points[40];
	nsfb_plot_pen_t pen;
	int n = 0;
	const int r = 6;
	int cx, cy;

#define FB_POINT(px, py) \
	do { points[n].x = (px); points[n].y = (py); n++; } while (0)

	FB_POINT(rect->x0 + r, rect->y0);
	FB_POINT(rect->x1 - r, rect->y0);

	cx = rect->x1 - r;
	cy = rect->y0 + r;
	FB_POINT(cx + 3, cy - 5);
	FB_POINT(cx + 5, cy - 3);
	FB_POINT(cx + 6, cy);

	FB_POINT(rect->x1, rect->y1 - r);

	cx = rect->x1 - r;
	cy = rect->y1 - r;
	FB_POINT(cx + 5, cy + 3);
	FB_POINT(cx + 3, cy + 5);
	FB_POINT(cx, cy + 6);

	FB_POINT(rect->x0 + r, rect->y1);

	cx = rect->x0 + r;
	cy = rect->y1 - r;
	FB_POINT(cx - 3, cy + 5);
	FB_POINT(cx - 5, cy + 3);
	FB_POINT(cx - 6, cy);

	FB_POINT(rect->x0, rect->y0 + r);

	cx = rect->x0 + r;
	cy = rect->y0 + r;
	FB_POINT(cx - 5, cy - 3);
	FB_POINT(cx - 3, cy - 5);
	FB_POINT(cx, cy - 6);

	FB_POINT(rect->x0 + r, rect->y0);

#undef FB_POINT

	pen.stroke_type = NFSB_PLOT_OPTYPE_SOLID;
	pen.stroke_width = line_width;
	pen.stroke_colour = colour;
	nsfb_plot_polylines(nsfb, n, points, &pen);
}

/* Draw the blue selection rectangle around the D-pad selected link. */
static void
fb_link_draw(struct gui_window *gw, fbtk_widget_t *widget)
{
	struct browser_widget_s *bwidget = fbtk_get_userpw(widget);
	nsfb_t *nsfb = fbtk_get_nsfb(widget);
	nsfb_bbox_t clip, rect, halo;
	float scale;
	int x, y;

	if (!gw->link_selected)
		return;

	scale = browser_window_get_scale(gw->bw);
	x = fbtk_get_absx(widget) + fb_3ds_page_offset_x(gw) -
			bwidget->scrollx;
	y = fbtk_get_absy(widget) - bwidget->scrolly + bwidget->origin_y;
	rect = (nsfb_bbox_t) {
		x + (int)(gw->link_x * scale) - 2,
		y + (int)(gw->link_y * scale) - 2,
		x + (int)((gw->link_x + gw->link_w) * scale) + 2,
		y + (int)((gw->link_y + gw->link_h) * scale) + 2
	};
	halo = (nsfb_bbox_t) { rect.x0 - 2, rect.y0 - 2,
			rect.x1 + 2, rect.y1 + 2 };
	fbtk_get_bbox(widget, &clip);
#ifdef __3DS__
	clip.y0 = max(clip.y0, FB_3DS_STATUS_HEIGHT);
	clip.y1 = min(clip.y1, fb_3ds_visible_page_bottom(gw));
#endif
	if (!nsfb_plot_bbox_intersect(&clip, &halo))
		return;

	nsfb_claim(nsfb, &clip);
	nsfb_plot_set_clip(nsfb, &clip);
	fb_plot_round_rect(nsfb, &halo, 0xFFFFFFFF, 3);
	fb_plot_round_rect(nsfb, &rect, 0xFFB06D24, 2);
	nsfb_update(nsfb, &clip);
}

static int
fb_browser_window_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	struct browser_widget_s *bwidget;

	bwidget = fbtk_get_userpw(widget);
	if (bwidget == NULL) {
		NSLOG(netsurf, INFO,
		      "browser widget from widget %p was null", widget);
		return -1;
	}


	if (bwidget->pan_required) {
		fb_pan(widget, bwidget, gw->bw, gw);
	}

	if (bwidget->redraw_required) {
		fb_redraw(widget, bwidget, gw);
	} else {
		bwidget->redraw_box.x0 = 0;
		bwidget->redraw_box.y0 = 0;
		bwidget->redraw_box.x1 = fbtk_get_width(widget);
		bwidget->redraw_box.y1 = fbtk_get_height(widget);
		fb_redraw(widget, bwidget, gw);
	}
	fb_link_draw(gw, widget);
#ifdef __3DS__
	fb_video_banner_draw(gw, widget);
	fb_start_top_draw(gw, widget);
	fb_page_top_update(gw);
	/* Incremental page redraws may extend underneath these panels. */
	if (gw->menu->mapped)
		fbtk_request_redraw(gw->menu);
	if (gw->tabs_panel->mapped)
		fbtk_request_redraw(gw->tabs_panel);
	if (gw->bookmark_fade_layer->mapped)
		fbtk_request_redraw(gw->bookmark_fade_layer);
	if (gw->history_strip != NULL && gw->history_strip->mapped)
		fbtk_request_redraw(gw->history_strip);
	if (gw->minimap != NULL && gw->minimap->mapped)
		fbtk_request_redraw(gw->minimap);
	if (gw->image_preview != NULL && gw->image_preview->mapped)
		fbtk_request_redraw(gw->image_preview);
#endif
	return 0;
}

static int fb_browser_window_destroy(fbtk_widget_t *widget,
		fbtk_callback_info *cbi)
{
	struct browser_widget_s *browser_widget;

	if (widget == NULL) {
		return 0;
	}

	/* Free private data */
	browser_widget = fbtk_get_userpw(widget);
	free(browser_widget);

	return 0;
}

static void
framebuffer_surface_iterator(void *ctx, const char *name, enum nsfb_type_e type)
{
	const char *arg0 = ctx;

	fprintf(stderr, "%s: %s\n", arg0, name);
}

static enum nsfb_type_e fetype = NSFB_SURFACE_COUNT;
static const char *fename;
static int febpp;
static int fewidth;
static int feheight;
static const char *feurl;

static void
framebuffer_pick_default_fename(void *ctx, const char *name, enum nsfb_type_e type)
{
	if (type < fetype) {
		fename = name;
	}
}

static bool
process_cmdline(int argc, char** argv)
{
	int opt;
	int option_index;
	static struct option long_options[] = {
		{0, 0, 0,  0 }
	}; /* no long options */

	NSLOG(netsurf, INFO, "argc %d, argv %p", argc, argv);

	nsfb_enumerate_surface_types(framebuffer_pick_default_fename, NULL);

	febpp = 16;

	fewidth = nsoption_int(window_width);
	if (fewidth <= 0)
		fewidth = 320;
	feheight = nsoption_int(window_height);
	if (feheight <= 0)
		feheight = 240;

	if ((nsoption_charp(homepage_url) != NULL) && 
	    (nsoption_charp(homepage_url)[0] != '\0')) {
		feurl = nsoption_charp(homepage_url);
	} else {
#ifdef __3DS__
		feurl = "about:blank";
#else
		feurl = NETSURF_HOMEPAGE;
#endif
	}

	while((opt = getopt_long(argc, argv, "f:b:w:h:",
				 long_options, &option_index)) != -1) {
		switch (opt) {
		case 'f':
			fename = optarg;
			break;

		case 'b':
			febpp = atoi(optarg);
			break;

		case 'w':
			fewidth = atoi(optarg);
			break;

		case 'h':
			feheight = atoi(optarg);
			break;

		default:
			fprintf(stderr,
				"Usage: %s [-f frontend] [-b bpp] [-w width] [-h height] <url>\n",
				argv[0]);
			return false;
		}
	}

#ifdef __3DS__
	fewidth = FB_3DS_TOP_WIDTH;
	feheight = 2 * FB_3DS_SCREEN_HEIGHT;
#endif
	if (optind < argc) {
		feurl = argv[optind];
	}

	if (nsfb_type_from_name(fename) == NSFB_SURFACE_NONE) {
		if (strcmp(fename, "?") != 0) {
			fprintf(stderr,
				"%s: Unknown surface `%s`\n", argv[0], fename);
		}
		fprintf(stderr, "%s: Valid surface names are:\n", argv[0]);
		nsfb_enumerate_surface_types(framebuffer_surface_iterator, argv[0]);
		return false;
	}

	return true;
}

/**
 * Set option defaults for framebuffer frontend
 *
 * @param defaults The option table to update.
 * @return error status.
 */
static nserror set_defaults(struct nsoption_s *defaults)
{
#ifdef __3DS__
	bool is_new_3ds = false;

	/* Use the standard 16 CSS px default for 320 px mobile pages. */
	nsoption_set_int(font_size, 120);

	/* Keep disk cache entries within the same budget as on Wii. */
	nsoption_set_uint(disc_cache_size, 16 * 1024 * 1024);

	/* Use the Wii port's cache and fetch budgets on the older hardware. */
	if (R_FAILED(APT_CheckNew3DS(&is_new_3ds)) || !is_new_3ds) {
		nsoption_set_uint(memory_cache_size, 6 * 1024 * 1024);
		nsoption_set_int(fb_font_cachesize, 512);
		nsoption_set_uint(max_fetchers, 4);
		nsoption_set_uint(max_fetchers_per_host, 2);
		nsoption_set_int(max_cached_fetch_handles, 1);
	}
#endif

	int idx;
	static const struct {
		enum nsoption_e nsc;
		colour c;
	} sys_colour_defaults[]= {
		{ NSOPTION_sys_colour_AccentColor, 0x00666666},
		{ NSOPTION_sys_colour_AccentColorText, 0x00ffffff},
		{ NSOPTION_sys_colour_ActiveText, 0x000000ee},
		{ NSOPTION_sys_colour_ButtonBorder, 0x00aaaaaa},
		{ NSOPTION_sys_colour_ButtonFace, 0x00dddddd},
		{ NSOPTION_sys_colour_ButtonText, 0x00000000},
		{ NSOPTION_sys_colour_Canvas, 0x00aaaaaa},
		{ NSOPTION_sys_colour_CanvasText, 0x00000000},
		{ NSOPTION_sys_colour_Field, 0x00f1f1f1},
		{ NSOPTION_sys_colour_FieldText, 0x00000000},
		{ NSOPTION_sys_colour_GrayText, 0x00777777},
		{ NSOPTION_sys_colour_Highlight, 0x00ee0000},
		{ NSOPTION_sys_colour_HighlightText, 0x00000000},
		{ NSOPTION_sys_colour_LinkText, 0x00ee0000},
		{ NSOPTION_sys_colour_Mark, 0x0000ffff},
		{ NSOPTION_sys_colour_MarkText, 0x00000000},
		{ NSOPTION_sys_colour_SelectedItem, 0x00e48435},
		{ NSOPTION_sys_colour_SelectedItemText, 0x00ffffff},
		{ NSOPTION_sys_colour_VisitedText, 0x008b1a55},
		{ NSOPTION_LISTEND, 0},
	};

	/* Set defaults for absent option strings */
	nsoption_setnull_charp(cookie_file, strdup("~/.netsurf/Cookies"));
	nsoption_setnull_charp(cookie_jar, strdup("~/.netsurf/Cookies"));

	if (nsoption_charp(cookie_file) == NULL ||
	    nsoption_charp(cookie_jar) == NULL) {
		NSLOG(netsurf, INFO, "Failed initialising cookie options");
		return NSERROR_BAD_PARAMETER;
	}

	/* set system colours for framebuffer ui */
	for (idx=0; sys_colour_defaults[idx].nsc != NSOPTION_LISTEND; idx++) {
		defaults[sys_colour_defaults[idx].nsc].value.c = sys_colour_defaults[idx].c;
	}
	return NSERROR_OK;
}


/**
 * Ensures output logging stream is correctly configured
 */
static bool nslog_stream_configure(FILE *fptr)
{
        /* set log stream to be non-buffering */
	setbuf(fptr, NULL);

	return true;
}

static void framebuffer_run(void)
{
	nsfb_event_t event;
	int timeout; /* timeout in miliseconds */

	while (fb_complete != true) {
		/* run the scheduler and discover how long to wait for
		 * the next event.
		 */
		timeout = schedule_run();

		/* Check HID while idle so held buttons can scroll. */
#ifdef __3DS__
		timeout = 0;
#else
		if (fbtk_get_redraw_pending(fbtk))
			timeout = 0;
#endif

		if (fbtk_event(fbtk, &event, timeout)) {
			if ((event.type == NSFB_EVENT_CONTROL) &&
			    (event.value.controlcode ==  NSFB_CONTROL_QUIT))
				fb_complete = true;
		}

		if (fbtk_get_redraw_pending(fbtk)) {
			fbtk_redraw(fbtk);
#ifdef __3DS__
			/* Widgets queue their own dirty rectangles. A full-surface
			 * flush after every redraw defeats that, and during video it
			 * copies both screens for every frame. Keep the old behaviour
			 * outside the player; the player updates its own top box. */
			if (!fb_video_active()) {
				nsfb_bbox_t frame = { 0, 0, fewidth, feheight };
				nsfb_update(fbtk_get_nsfb(fbtk), &frame);
			}
#endif
		}
	}
}

#ifdef __3DS__
static void
fb_ui_sound_play(void)
{
	if (!fb_ui_sound_attempted) {
		float mix[12] = { 0.65f, 0.65f };
		unsigned int i;

		fb_ui_sound_attempted = true;
		fb_ui_sound_pcm = linearAlloc(FB_UI_SOUND_SAMPLES * sizeof(*fb_ui_sound_pcm));
		if (fb_ui_sound_pcm == NULL)
			return;
		if (R_FAILED(ndspInit())) {
			linearFree(fb_ui_sound_pcm);
			fb_ui_sound_pcm = NULL;
			return;
		}

		for (i = 0; i < FB_UI_SOUND_SAMPLES; i++) {
			float t = (float)i / FB_UI_SOUND_SAMPLES;
			float envelope = min(t * 10.0f, 1.0f) * (1.0f - t) * (1.0f - t);

			fb_ui_sound_pcm[i] = (int16_t)(3400.0f * envelope *
					sinf(150.0f * t + 44.0f * t * t));
		}
		DSP_FlushDataCache(fb_ui_sound_pcm, FB_UI_SOUND_SAMPLES * sizeof(*fb_ui_sound_pcm));
		ndspChnReset(FB_UI_SOUND_CHANNEL);
		ndspChnSetInterp(FB_UI_SOUND_CHANNEL, NDSP_INTERP_LINEAR);
		ndspChnSetRate(FB_UI_SOUND_CHANNEL, FB_UI_SOUND_RATE);
		ndspChnSetFormat(FB_UI_SOUND_CHANNEL, NDSP_FORMAT_MONO_PCM16);
		ndspChnSetMix(FB_UI_SOUND_CHANNEL, mix);
		fb_ui_sound_buffer.data_pcm16 = fb_ui_sound_pcm;
		fb_ui_sound_buffer.nsamples = FB_UI_SOUND_SAMPLES;
	}

	if (fb_ui_sound_pcm != NULL &&
	    (fb_ui_sound_buffer.status == NDSP_WBUF_FREE ||
	     fb_ui_sound_buffer.status == NDSP_WBUF_DONE))
		ndspChnWaveBufAdd(FB_UI_SOUND_CHANNEL, &fb_ui_sound_buffer);
}
#endif

static void gui_quit(void)
{
	NSLOG(netsurf, INFO, "gui_quit");

#ifdef __3DS__
	fb_video_close();
	if (fb_ui_sound_pcm != NULL) {
		ndspChnWaveBufClear(FB_UI_SOUND_CHANNEL);
		ndspExit();
		linearFree(fb_ui_sound_pcm);
	}
	urldb_save(FB_HISTORY_FILE);
#endif

	urldb_save_cookies(nsoption_charp(cookie_jar));

	framebuffer_finalise();
}

/* called back when click in browser window */
static int
fb_browser_window_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	struct browser_widget_s *bwidget = fbtk_get_userpw(widget);
	browser_mouse_state mouse;
	int x = cbi->x + bwidget->scrollx - fb_3ds_page_offset_x(gw);
	int y = cbi->y + bwidget->scrolly - bwidget->origin_y;
	uint64_t time_now;
	static struct {
		enum { CLICK_SINGLE, CLICK_DOUBLE, CLICK_TRIPLE } type;
		uint64_t time;
	} last_click;

	if (cbi->event->type != NSFB_EVENT_KEY_DOWN &&
	    cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;

#ifdef __3DS__
	if (gw->menu_visible && cbi->event->value.keycode == NSFB_KEY_MOUSE_1) {
		if (cbi->event->type == NSFB_EVENT_KEY_UP)
			fb_menu_show(gw, false);
		return 1;
	}
#endif

	NSLOG(netsurf, DEEPDEBUG, "browser window clicked at %d,%d",
			cbi->x, cbi->y);

#ifndef __3DS__
	if (cbi->event->type == NSFB_EVENT_KEY_DOWN &&
	    cbi->event->value.keycode == NSFB_KEY_MOUSE_1 &&
	    fb_video_link_at(gw, x, y)) {
		gui_drag.state = GUI_DRAG_NONE;
		return 1;
	}
#endif

	switch (cbi->event->type) {
	case NSFB_EVENT_KEY_DOWN:
		switch (cbi->event->value.keycode) {
		case NSFB_KEY_MOUSE_1:
#ifdef __3DS__
			gui_drag.grabbed_pointer = fbtk_tgrab_pointer(widget);
			gui_drag.x = cbi->x;
			gui_drag.y = cbi->y;
			fb_link_clear(gw);
			fb_history_hide(gw);
#else
			gui_drag.x = x;
			gui_drag.y = y;
			browser_window_mouse_click(gw->bw,
					BROWSER_MOUSE_PRESS_1, x, y);
#endif
			gui_drag.state = GUI_DRAG_PRESSED;
			gui_drag.button = 1;
#ifdef __3DS__
			gw->stylus_down = true;
			framebuffer_schedule(FB_3DS_STYLUS_HOLD_MS, fb_stylus_hold, gw);
#endif
			break;

		case NSFB_KEY_MOUSE_3:
			browser_window_mouse_click(gw->bw,
					BROWSER_MOUSE_PRESS_2, x, y);
			gui_drag.state = GUI_DRAG_PRESSED;
			gui_drag.button = 2;
			gui_drag.x = x;
			gui_drag.y = y;
			break;

		case NSFB_KEY_MOUSE_4:
			/* scroll up */
			if (browser_window_scroll_at_point(gw->bw,
							   x, y,
							   0, -100) == false)
				widget_scroll_y(gw, -100, false);
			break;

		case NSFB_KEY_MOUSE_5:
			/* scroll down */
			if (browser_window_scroll_at_point(gw->bw,
							   x, y,
							   0, 100) == false)
				widget_scroll_y(gw, 100, false);
			break;

		default:
			break;

		}

		break;
	case NSFB_EVENT_KEY_UP:

		mouse = 0;
		nsu_getmonotonic_ms(&time_now);

		switch (cbi->event->value.keycode) {
		case NSFB_KEY_MOUSE_1:
#ifdef __3DS__
			gw->stylus_down = false;
			framebuffer_schedule(-1, fb_stylus_hold, gw);
			if (gui_drag.grabbed_pointer) {
				fbtk_tgrab_pointer(widget);
				gui_drag.grabbed_pointer = false;
			}
			if (gui_drag.state == GUI_DRAG_NONE)
				return 1;
			fb_stylus_pan(gw, cbi->x, cbi->y);
			if (gui_drag.state == GUI_DRAG_PRESSED &&
			    fb_video_banner_at(gw, cbi->x, cbi->y)) {
				gui_drag.state = GUI_DRAG_NONE;
				fb_video_open(gw, gw->page_video_url);
				return 1;
			}
			if (gui_drag.state == GUI_DRAG_TEXT ||
			    gui_drag.state == GUI_DRAG_IMAGE ||
			    gui_drag.state == GUI_DRAG_LINK) {
				fb_stylus_release(gw, x, y);
				gui_drag.state = GUI_DRAG_NONE;
				return 1;
			}
#endif
			if (gui_drag.state == GUI_DRAG_SCROLL) {
				gui_drag.state = GUI_DRAG_NONE;
				browser_window_mouse_track(gw->bw, 0, x, y);
				return 1;
			}
			if (gui_drag.state == GUI_DRAG_DRAG) {
				/* End of a drag, rather than click */

				if (gui_drag.grabbed_pointer) {
					/* need to ungrab pointer */
					fbtk_tgrab_pointer(widget);
					gui_drag.grabbed_pointer = false;
				}

				gui_drag.state = GUI_DRAG_NONE;

				/* Tell core */
				browser_window_mouse_track(gw->bw, 0, x, y);
				break;
			}
			/* This is a click;
			 * clear PRESSED state and pass to core */
			gui_drag.state = GUI_DRAG_NONE;
#ifdef __3DS__
			fb_3ds_show_toolbar(gw, true);
			if (fb_video_link_at(gw, x, y))
				return 1;
			if (fb_3ds_double_tap(gw, cbi->x, cbi->y, x, y, time_now))
				return 1;
			browser_window_mouse_click(gw->bw,
					BROWSER_MOUSE_PRESS_1, x, y);
#endif
			mouse = BROWSER_MOUSE_CLICK_1;
			break;

		case NSFB_KEY_MOUSE_3:
			if (gui_drag.state == GUI_DRAG_SCROLL) {
				gui_drag.state = GUI_DRAG_NONE;
				break;
			}
			if (gui_drag.state == GUI_DRAG_DRAG) {
				/* End of a drag, rather than click */
				gui_drag.state = GUI_DRAG_NONE;

				if (gui_drag.grabbed_pointer) {
					/* need to ungrab pointer */
					fbtk_tgrab_pointer(widget);
					gui_drag.grabbed_pointer = false;
				}

				/* Tell core */
				browser_window_mouse_track(gw->bw, 0, x, y);
				break;
			}
			/* This is a click;
			 * clear PRESSED state and pass to core */
			gui_drag.state = GUI_DRAG_NONE;
			mouse = BROWSER_MOUSE_CLICK_2;
			break;

		default:
			break;

		}

		/* Determine if it's a double or triple click, allowing
		 * 0.5 seconds (500ms) between clicks
		 */
		if ((time_now < (last_click.time + 500)) &&
		    (cbi->event->value.keycode != NSFB_KEY_MOUSE_4) &&
		    (cbi->event->value.keycode != NSFB_KEY_MOUSE_5)) {
			if (last_click.type == CLICK_SINGLE) {
				/* Set double click */
				mouse |= BROWSER_MOUSE_DOUBLE_CLICK;
				last_click.type = CLICK_DOUBLE;

			} else if (last_click.type == CLICK_DOUBLE) {
				/* Set triple click */
				mouse |= BROWSER_MOUSE_TRIPLE_CLICK;
				last_click.type = CLICK_TRIPLE;
			} else {
				/* Set normal click */
				last_click.type = CLICK_SINGLE;
			}
		} else {
			last_click.type = CLICK_SINGLE;
		}

		if (mouse) {
			browser_window_mouse_click(gw->bw, mouse, x, y);
		}

		last_click.time = time_now;

		break;
	default:
		break;

	}
	return 1;
}

/* called back when movement in browser window */
static int
fb_browser_window_move(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	browser_mouse_state mouse = 0;
	struct gui_window *gw = cbi->context;
	struct browser_widget_s *bwidget = fbtk_get_userpw(widget);
	int x = cbi->x + bwidget->scrollx - fb_3ds_page_offset_x(gw);
	int y = cbi->y + bwidget->scrolly - bwidget->origin_y;

#ifdef __3DS__
	if (gw->stylus_down && fb_stylus_pan(gw, cbi->x, cbi->y))
		return 0;
	if (gui_drag.state == GUI_DRAG_IMAGE ||
	    gui_drag.state == GUI_DRAG_LINK)
		return 0;
	if (gui_drag.state == GUI_DRAG_PRESSED)
		return 0;
#endif

	if (gui_drag.state == GUI_DRAG_DRAG ||
	    gui_drag.state == GUI_DRAG_TEXT) {
		/* set up mouse state */
		mouse |= BROWSER_MOUSE_DRAG_ON;

		if (gui_drag.button == 1)
			mouse |= BROWSER_MOUSE_HOLDING_1;
		else
			mouse |= BROWSER_MOUSE_HOLDING_2;
	}

	browser_window_mouse_track(gw->bw, mouse, x, y);

	return 0;
}


#define FB_MAX_LINKS 256

struct fb_link {
	int x;
	int y;
	int w;
	int h;
	struct nsurl *href;
};

static bool
fb_box_has_visible(struct box *box)
{
	struct box *child;
	size_t i;

	if (box == NULL) {
		return false;
	}
	if (box->style != NULL &&
	    css_computed_visibility(box->style) == CSS_VISIBILITY_HIDDEN)
		return false;
	if (box->object != NULL) {
		return true;
	}
	if (box->text != NULL) {
		for (i = 0; i < box->length; i++) {
			if ((unsigned char)box->text[i] > ' ') {
				return true;
			}
		}
	}
	for (child = box->children; child != NULL; child = child->next) {
		if (fb_box_has_visible(child)) {
			return true;
		}
	}
	return false;
}

static int
fb_collect_links(struct box *box, int ox, int oy,
		struct fb_link *links, int max)
{
	struct box *child;
	int count = 0;

	if ((box == NULL) || (max <= 0)) {
		return 0;
	}

	if ((box->href != NULL) && (box->width > 0) && (box->height > 0) &&
	    ((box->parent == NULL) || (box->parent->href != box->href)) &&
	    fb_box_has_visible(box)) {
		links[count].x = ox + box->x;
		links[count].y = oy + box->y;
		links[count].w = box->width;
		links[count].h = box->height;
		links[count].href = box->href;
		count++;
	}

	for (child = box->children; child != NULL; child = child->next) {
		count += fb_collect_links(child, ox + box->x, oy + box->y,
				links + count, max - count);
		if (count >= max) {
			break;
		}
	}

	return count;
}

static void
fb_browser_force_redraw(struct gui_window *gw)
{
	struct browser_widget_s *bwidget = fbtk_get_userpw(gw->browser);
	if (bwidget == NULL) {
		return;
	}

	/* Commit any queued pan and repaint the whole viewport. Panning
	 * with a blit can leave stale rows on the dual-screen surface.
	 */
	if (bwidget->pan_required) {
		bwidget->scrolly += bwidget->pany;
		bwidget->scrollx += bwidget->panx;
		bwidget->pany = 0;
		bwidget->panx = 0;
		bwidget->pan_required = false;
	}

	bwidget->redraw_required = true;
	bwidget->redraw_box.x0 = 0;
	bwidget->redraw_box.y0 = 0;
	bwidget->redraw_box.x1 = fbtk_get_width(gw->browser);
	bwidget->redraw_box.y1 = fbtk_get_height(gw->browser);
	fbtk_request_redraw(gw->browser);
}

static int
fb_page_links(struct gui_window *gw, struct fb_link *links)
{
	struct hlcache_handle *content = browser_window_get_content(gw->bw);

	if (content == NULL || content_get_type(content) != CONTENT_HTML)
		return 0;
	return fb_collect_links(html_get_box_tree(content), 0, 0, links,
			FB_MAX_LINKS);
}

static int
fb_link_in_direction(const struct fb_link *links, int count, int current,
		const bool *visible, int dx, int dy)
{
	const struct fb_link *origin = &links[current];
	int x = origin->x + origin->w / 2;
	int y = origin->y + origin->h / 2;
	int best = current;
	int64_t best_score = INT64_MAX;
	int i;

	for (i = 0; i < count; i++) {
		int offset_x = links[i].x + links[i].w / 2 - x;
		int offset_y = links[i].y + links[i].h / 2 - y;
		int forward = offset_x * dx + offset_y * dy;
		int across = dx != 0 ? abs(offset_y) : abs(offset_x);
		int64_t score;

		if (forward <= 0 || !visible[i])
			continue;
		score = forward + 3LL * across;
		if (score < best_score) {
			best = i;
			best_score = score;
		}
	}
	return best;
}

static bool
fb_link_visible(struct gui_window *gw, const struct fb_link *link, float scale)
{
	struct browser_widget_s *browser = fbtk_get_userpw(gw->browser);
	int sx = browser->scrollx + browser->panx;
	int sy = browser->scrolly + browser->pany;
	int right = sx + fbtk_get_width(gw->browser);
	int bottom = sy + fbtk_get_height(gw->browser);
	int x0 = (int)(link->x * scale);
	int x1 = (int)((link->x + link->w) * scale);
	int y0 = (int)(link->y * scale);
	int y1 = (int)((link->y + link->h) * scale);

	if (y1 <= sy || y0 >= bottom || x1 <= sx || x0 >= right)
		return false;
#ifdef __3DS__
	if (y0 >= sy + FB_3DS_SCREEN_HEIGHT - FB_3DS_STATUS_HEIGHT) {
		int inset = max(0, (fbtk_get_width(gw->browser) - FB_3DS_TOUCH_WIDTH) / 2);

		return x1 > sx + inset && x0 < right - inset;
	}
#endif
	return true;
}

static void
fb_link_move(struct gui_window *gw, int dx, int dy)
{
	struct fb_link links[FB_MAX_LINKS];
	struct browser_widget_s *bwidget = fbtk_get_userpw(gw->browser);
	int count = fb_page_links(gw, links);
	struct fb_link *link;
	float scale = browser_window_get_scale(gw->bw);
	int width = fbtk_get_width(gw->browser);
	int height = fbtk_get_height(gw->browser);
	int left, top, right, bottom;
	int i, next = -1;
	bool visible[FB_MAX_LINKS];

	for (i = 0; i < count; i++)
		visible[i] = fb_link_visible(gw, &links[i], scale);

	if (gw->link_index >= 0 && gw->link_index < count &&
	    visible[gw->link_index]) {
		next = fb_link_in_direction(links, count, gw->link_index,
				visible, dx, dy);
		if (next == gw->link_index)
			next = -1;
	} else {
		int step = dx < 0 || dy < 0 ? -1 : 1;
		int first = step > 0 ? 0 : count - 1;

		for (i = first; i >= 0 && i < count; i += step) {
			if (visible[i]) {
				next = i;
				break;
			}
		}
	}

	if (next < 0) {
#ifdef __3DS__
		fb_history_hide(gw);
		widget_scroll_x(gw, dx * 64, false);
		widget_scroll_y(gw, dy * 64, false);
#else
		fb_link_clear(gw);
#endif
		return;
	}

	gw->link_index = next;
	link = &links[next];
	gw->link_x = link->x;
	gw->link_y = link->y;
	gw->link_w = link->w;
	gw->link_h = link->h;
	gw->link_selected = true;

	left = (int)(link->x * scale) - 6;
	top = (int)(link->y * scale) - 6;
	right = (int)((link->x + link->w) * scale) + 6;
	bottom = (int)((link->y + link->h) * scale) + 6;
#ifdef __3DS__
	/* Links in the side gutters are only visible on the upper screen. */
	if (width == FB_3DS_TOP_WIDTH &&
	    (right <= bwidget->scrollx + FB_3DS_TOUCH_X ||
	     left >= bwidget->scrollx + width - FB_3DS_TOUCH_X))
		height = FB_3DS_SCREEN_HEIGHT - FB_3DS_STATUS_HEIGHT;
#endif
	if (top < bwidget->scrolly || bottom - top >= height)
		widget_scroll_y(gw, top, true);
	else if (bottom > bwidget->scrolly + height)
		widget_scroll_y(gw, bottom - height, true);

	if (left < bwidget->scrollx || right - left >= width)
		widget_scroll_x(gw, left, true);
	else if (right > bwidget->scrollx + width)
		widget_scroll_x(gw, right - width, true);

	fb_browser_force_redraw(gw);
}

static void
fb_link_activate(struct gui_window *gw)
{
	struct fb_link links[FB_MAX_LINKS];
	int count = fb_page_links(gw, links);
	int selected = gw->link_index;

	fb_link_clear(gw);
	if (selected >= 0 && selected < count) {
		const char *url = links[selected].href != NULL ?
			nsurl_access(links[selected].href) : NULL;
		if (url != NULL && fb_url_is_video(url)) {
			fb_video_open(gw, url);
			return;
		}
#ifdef __3DS__
		float scale = browser_window_get_scale(gw->bw);
		int x = (int)((links[selected].x + links[selected].w / 2) * scale);
		int y = (int)((links[selected].y + links[selected].h / 2) * scale);
		struct browser_window_features hit;

		if (browser_window_get_features(gw->bw, x, y, &hit) == NSERROR_OK &&
		    hit.link != NULL && nsurl_compare(hit.link, links[selected].href,
			    NSURL_COMPLETE)) {
			browser_window_mouse_click(gw->bw, BROWSER_MOUSE_PRESS_1, x, y);
			browser_window_mouse_click(gw->bw, BROWSER_MOUSE_CLICK_1, x, y);
			return;
		}
#endif
		browser_window_navigate(gw->bw, links[selected].href, NULL,
				BW_NAVIGATE_HISTORY, NULL, NULL, NULL);
		return;
	}
#ifdef __3DS__
	if (gw->page_video_url != NULL) {
		fb_video_open(gw, gw->page_video_url);
		return;
	}
#endif
}

static int
fb_browser_window_input(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	static fbtk_modifier_type modifier = FBTK_MOD_CLEAR;
	int ucs4 = -1;


#ifdef __3DS__
	if (fb_3ds_overlay_visible(gw))
		return 0;
	if (cbi->event->type == NSFB_EVENT_SCROLL) {
		fb_3ds_show_toolbar(gw, false);
		fb_3ds_pan_page(gw, cbi->event->value.vector.x,
				cbi->event->value.vector.y);
		return 1;
	}
	if (cbi->event->type == NSFB_EVENT_KEY_DOWN) {
		switch (cbi->event->value.keycode) {
		case NSFB_KEY_LEFT:
		case NSFB_KEY_RIGHT:
		case NSFB_KEY_UP:
		case NSFB_KEY_DOWN:
		case NSFB_KEY_ZOOM_IN:
		case NSFB_KEY_ZOOM_OUT:
			fb_3ds_show_toolbar(gw, false);
			break;
		default:
			break;
		}
	}
#endif
	NSLOG(netsurf, INFO, "got value %d", cbi->event->value.keycode);

	switch (cbi->event->type) {
	case NSFB_EVENT_KEY_DOWN:
		switch (cbi->event->value.keycode) {

		case NSFB_KEY_DELETE:
			browser_window_key_press(gw->bw, NS_KEY_DELETE_RIGHT);
			break;

		case NSFB_KEY_PAGEUP:
			if (browser_window_key_press(gw->bw,
					NS_KEY_PAGE_UP) == false)
				widget_scroll_y(gw, -fbtk_get_height(
						gw->browser), false);
			break;

		case NSFB_KEY_PAGEDOWN:
			if (browser_window_key_press(gw->bw,
					NS_KEY_PAGE_DOWN) == false)
				widget_scroll_y(gw, fbtk_get_height(
						gw->browser), false);
			break;

		case NSFB_KEY_RIGHT:
			fb_link_move(gw, 1, 0);
			break;

		case NSFB_KEY_DOWN:
			fb_link_move(gw, 0, 1);
			break;

		case NSFB_KEY_LEFT:
			fb_link_move(gw, -1, 0);
			break;

		case NSFB_KEY_UP:
			fb_link_move(gw, 0, -1);
			break;

		case NSFB_KEY_MINUS:
			if (modifier & FBTK_MOD_RCTRL ||
					modifier & FBTK_MOD_LCTRL) {
				browser_window_set_scale(gw->bw, -0.1, false);
			}
			break;

		case NSFB_KEY_EQUALS: /* PLUS */
			if (modifier & FBTK_MOD_RCTRL ||
					modifier & FBTK_MOD_LCTRL) {
				browser_window_set_scale(gw->bw, 0.1, false);
			}
			break;

		case NSFB_KEY_0:
			if (modifier & FBTK_MOD_RCTRL ||
					modifier & FBTK_MOD_LCTRL) {
				browser_window_set_scale(gw->bw, 1.0, true);
			}
			break;

		case NSFB_KEY_ZOOM_IN:
#ifdef __3DS__
			fb_3ds_zoom(gw, 1);
#else
			browser_window_set_scale(gw->bw, 0.1, false);
#endif
			break;

		case NSFB_KEY_ZOOM_OUT:
#ifdef __3DS__
			fb_3ds_zoom(gw, -1);
#else
			browser_window_set_scale(gw->bw, -0.1, false);
#endif
			break;

		case NSFB_KEY_ZOOM_RESET:
#ifdef __3DS__
			fb_3ds_zoom(gw, 0);
#else
			browser_window_set_scale(gw->bw, 1.0, true);
#endif
			break;

		case NSFB_KEY_SCROLL_UP:
			widget_scroll_y(gw, -48, false);
			fb_browser_force_redraw(gw);
			break;

		case NSFB_KEY_SCROLL_DOWN:
			widget_scroll_y(gw, 48, false);
			fb_browser_force_redraw(gw);
			break;

		case NSFB_KEY_SCROLL_LEFT:
			widget_scroll_x(gw, -48, false);
			fb_browser_force_redraw(gw);
			break;

		case NSFB_KEY_SCROLL_RIGHT:
			widget_scroll_x(gw, 48, false);
			fb_browser_force_redraw(gw);
			break;

#ifdef __3DS__
		case NSFB_KEY_DISMISS:
#endif
		case NSFB_KEY_BROWSER_BACK:
			if (browser_window_back_available(gw->bw)) {
				browser_window_history_back(gw->bw, false);
				fb_update_back_forward(gw);
#ifdef __3DS__
				fb_history_show(gw);
#endif
			}
			break;

		case NSFB_KEY_BROWSER_FORWARD:
			if (browser_window_forward_available(gw->bw)) {
				browser_window_history_forward(gw->bw, false);
				fb_update_back_forward(gw);
#ifdef __3DS__
				fb_history_show(gw);
#endif
			}
			break;

		case NSFB_KEY_RETURN:
			if (gw->link_selected) {
				fb_link_activate(gw);
			} else {
				browser_window_key_press(gw->bw, NS_KEY_CR);
			}
			break;

		case NSFB_KEY_RSHIFT:
			modifier |= FBTK_MOD_RSHIFT;
			break;

		case NSFB_KEY_LSHIFT:
			modifier |= FBTK_MOD_LSHIFT;
			break;

		case NSFB_KEY_RCTRL:
			modifier |= FBTK_MOD_RCTRL;
			break;

		case NSFB_KEY_LCTRL:
			modifier |= FBTK_MOD_LCTRL;
			break;

		case NSFB_KEY_y:
		case NSFB_KEY_z:
			if (cbi->event->value.keycode == NSFB_KEY_z &&
					(modifier & FBTK_MOD_RCTRL ||
					 modifier & FBTK_MOD_LCTRL) &&
					(modifier & FBTK_MOD_RSHIFT ||
					 modifier & FBTK_MOD_LSHIFT)) {
				/* Z pressed with CTRL and SHIFT held */
				browser_window_key_press(gw->bw, NS_KEY_REDO);
				break;

			} else if (cbi->event->value.keycode == NSFB_KEY_z &&
					(modifier & FBTK_MOD_RCTRL ||
					 modifier & FBTK_MOD_LCTRL)) {
				/* Z pressed with CTRL held */
				browser_window_key_press(gw->bw, NS_KEY_UNDO);
				break;

			} else if (cbi->event->value.keycode == NSFB_KEY_y &&
					(modifier & FBTK_MOD_RCTRL ||
					 modifier & FBTK_MOD_LCTRL)) {
				/* Y pressed with CTRL held */
				browser_window_key_press(gw->bw, NS_KEY_REDO);
				break;
			}
			/* Z or Y pressed but not undo or redo; */
			fallthrough;

		default:
			ucs4 = fbtk_keycode_to_ucs4(cbi->event->value.keycode,
						    modifier);
			if (ucs4 != -1)
				browser_window_key_press(gw->bw, ucs4);
			break;
		}
		break;

	case NSFB_EVENT_KEY_UP:
		switch (cbi->event->value.keycode) {
		case NSFB_KEY_RSHIFT:
			modifier &= ~FBTK_MOD_RSHIFT;
			break;

		case NSFB_KEY_LSHIFT:
			modifier &= ~FBTK_MOD_LSHIFT;
			break;

		case NSFB_KEY_RCTRL:
			modifier &= ~FBTK_MOD_RCTRL;
			break;

		case NSFB_KEY_LCTRL:
			modifier &= ~FBTK_MOD_LCTRL;
			break;

		default:
			break;
		}
		break;

	default:
		break;
	}

	return 0;
}

static void
fb_update_back_forward(struct gui_window *gw)
{
	struct browser_window *bw = gw->bw;

#ifdef __3DS__
	fbtk_set_bitmap(gw->back, fb_3ds_chrome_icon(FB_ICON_BACK,
			browser_window_back_available(bw)));
	fbtk_set_bitmap(gw->forward, fb_3ds_chrome_icon(FB_ICON_FORWARD,
			browser_window_forward_available(bw)));
	fb_3ds_update_zoom_buttons(gw);
#else
	fbtk_set_bitmap(gw->back, browser_window_back_available(bw) ?
			&left_arrow : &left_arrow_g);
	fbtk_set_bitmap(gw->forward, browser_window_forward_available(bw) ?
			&right_arrow : &right_arrow_g);
#endif
}

/* left icon click routine */
static int
fb_leftarrow_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	struct browser_window *bw = gw->bw;

	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;

	if (browser_window_back_available(bw)) {
		browser_window_history_back(bw, false);
#ifdef __3DS__
		fb_history_show(gw);
#endif
	}

	fb_update_back_forward(gw);

	return 1;
}

/* right arrow icon click routine */
static int
fb_rightarrow_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	struct browser_window *bw = gw->bw;

	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;

	if (browser_window_forward_available(bw)) {
		browser_window_history_forward(bw, false);
#ifdef __3DS__
		fb_history_show(gw);
#endif
	}

	fb_update_back_forward(gw);
	return 1;

}

/* reload icon click routine */
static int
fb_reload_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct browser_window *bw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;

	browser_window_reload(bw, true);
	return 1;
}

/* stop icon click routine */
static int
fb_stop_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct browser_window *bw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;

	browser_window_stop(bw);
	return 0;
}

static int
fb_osk_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{

	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;

	map_osk();

	return 0;
}

/* close browser window icon click routine */
static int
fb_close_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;

	fb_complete = true;

	return 0;
}

static int
fb_scroll_callback(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	switch (cbi->type) {
	case FBTK_CBT_SCROLLY:
		widget_scroll_y(gw, cbi->y, true);
		break;

	case FBTK_CBT_SCROLLX:
		widget_scroll_x(gw, cbi->x, true);
		break;

	default:
		break;
	}
	return 0;
}

static int
fb_url_enter(void *pw, char *text)
{
	struct browser_window *bw = pw;
	struct gui_window *gw = window_list;
	nsurl *url;
	nserror error;

	while (gw != NULL && gw->bw != bw)
		gw = gw->next;

	if (gw != NULL) {
		fb_video_log("address bar: %s", text != NULL ? text : "");
		fb_open_url(gw, text);
		return 0;
	}

	error = nsurl_create(text, &url);
	if (error != NSERROR_OK) {
		fb_warn_user("Errorcode:", messages_get_errorcode(error));
	} else {
		browser_window_navigate(bw, url, NULL, BW_NAVIGATE_HISTORY,
				NULL, NULL, NULL);
		nsurl_unref(url);
	}

	return 0;
}

static bool
fb_url_is_video(const char *address)
{
	const char *end;
	const char *dot;

	if (address == NULL)
		return false;
	end = strpbrk(address, "?#");
	if (end == NULL)
		end = address + strlen(address);
	while (end > address && isspace((unsigned char)end[-1]))
		end--;
	dot = end;
	while (dot > address && dot[-1] != '/' && dot[-1] != '.')
		dot--;
	if (dot <= address || dot[-1] != '.')
		return false;
	return (strncasecmp(dot, "mp4", (size_t)(end - dot)) == 0 && end - dot == 3) ||
	       (strncasecmp(dot, "m4v", (size_t)(end - dot)) == 0 && end - dot == 3) ||
	       (strncasecmp(dot, "mov", (size_t)(end - dot)) == 0 && end - dot == 3) ||
	       (strncasecmp(dot, "webm", (size_t)(end - dot)) == 0 && end - dot == 4) ||
	       (strncasecmp(dot, "mkv", (size_t)(end - dot)) == 0 && end - dot == 3) ||
	       (strncasecmp(dot, "avi", (size_t)(end - dot)) == 0 && end - dot == 3) ||
	       (strncasecmp(dot, "ts", (size_t)(end - dot)) == 0 && end - dot == 2) ||
	       (strncasecmp(dot, "m2ts", (size_t)(end - dot)) == 0 && end - dot == 4) ||
	       (strncasecmp(dot, "mts", (size_t)(end - dot)) == 0 && end - dot == 3);
}

static bool
fb_open_url(struct gui_window *gw, const char *address)
{
	nsurl *url;
	nserror err;

	fb_video_log("open_url: '%s' video=%d",
			address != NULL ? address : "",
			fb_url_is_video(address) ? 1 : 0);

	if (fb_url_is_video(address))
		return fb_video_open(gw, address);

	err = nsurl_create(address, &url);
	if (err != NSERROR_OK)
		return false;

	err = browser_window_navigate(gw->bw, url, NULL, BW_NAVIGATE_HISTORY,
			NULL, NULL, NULL);
	nsurl_unref(url);
	return err == NSERROR_OK;
}

static bool
fb_video_link_at(struct gui_window *gw, int x, int y)
{
#ifdef __3DS__
	struct browser_window_features hit;
	const char *url;

	if (browser_window_get_features(gw->bw, x, y, &hit) != NSERROR_OK ||
	    hit.link == NULL)
		return false;
	url = nsurl_access(hit.link);
	if (!fb_url_is_video(url))
		return false;
	fb_video_open(gw, url);
	return true;
#else
	struct fb_link links[FB_MAX_LINKS];
	float scale = browser_window_get_scale(gw->bw);
	int count = fb_page_links(gw, links);
	int i;

	for (i = 0; i < count; i++) {
		int left = (int)(links[i].x * scale);
		int top = (int)(links[i].y * scale);
		int right = (int)((links[i].x + links[i].w) * scale);
		int bottom = (int)((links[i].y + links[i].h) * scale);

		if (x >= left && x < right && y >= top && y < bottom &&
		    links[i].href != NULL &&
		    fb_url_is_video(nsurl_access(links[i].href))) {
			fb_video_open(gw, nsurl_access(links[i].href));
			return true;
		}
	}
	return false;
#endif
}

#ifdef __3DS__
#define FB_MAX_PAGE_VIDEOS 32

static char *
fb_video_dom_dup(dom_string *str)
{
	size_t len;
	char *copy;

	if (str == NULL)
		return NULL;
	len = dom_string_length(str);
	copy = malloc(len + 1);
	if (copy == NULL)
		return NULL;
	memcpy(copy, dom_string_data(str), len);
	copy[len] = '\0';
	return copy;
}

static bool
fb_video_dom_is(dom_node *node, const char *name)
{
	dom_string *node_name = NULL;
	size_t len = strlen(name);
	bool match = false;

	if (node == NULL)
		return false;
	if (dom_node_get_node_name(node, &node_name) == DOM_NO_ERR &&
	    node_name != NULL) {
		match = dom_string_length(node_name) == len &&
			strncasecmp((const char *)dom_string_data(node_name),
				name, len) == 0;
		dom_string_unref(node_name);
	}
	return match;
}

static dom_nodelist *
fb_video_dom_list(dom_document *document, const char *tag)
{
	dom_string *name = NULL;
	dom_nodelist *list = NULL;

	if (dom_string_create((const uint8_t *)tag, strlen(tag), &name) !=
	    DOM_NO_ERR)
		return NULL;
	if (dom_document_get_elements_by_tag_name(document, name, &list) !=
	    DOM_NO_ERR)
		list = NULL;
	dom_string_unref(name);
	return list;
}

static char *
fb_video_dom_attr(dom_node *node, dom_string *name)
{
	dom_string *value = NULL;
	char *copy = NULL;

	if (node == NULL || name == NULL)
		return NULL;
	if (dom_element_get_attribute((dom_element *)node, name, &value) !=
	    DOM_NO_ERR)
		return NULL;
	if (value != NULL) {
		copy = fb_video_dom_dup(value);
		dom_string_unref(value);
	}
	return copy;
}

static bool
fb_video_mime_supported(const char *type)
{
	static const char *const mimes[] = {
		"video/mp4",
		"video/webm",
		"video/quicktime",
		"video/x-m4v",
		"video/x-matroska",
		"video/avi",
		"video/x-msvideo",
		"video/mp2t",
		"video/mpegts"
	};
	size_t i;

	if (type == NULL)
		return false;
	while (*type != '\0' && isspace((unsigned char)*type))
		type++;
	for (i = 0; i < sizeof(mimes) / sizeof(mimes[0]); i++) {
		size_t len = strlen(mimes[i]);

		if (strncasecmp(type, mimes[i], len) == 0 &&
		    (type[len] == '\0' || type[len] == ';' ||
		     isspace((unsigned char)type[len])))
			return true;
	}
	return false;
}

static char *
fb_video_resolve_candidate(const nsurl *base, const char *src,
		const char *type)
{
	nsurl *joined = NULL;
	char *trimmed;
	char *copy;
	size_t len;

	if (src == NULL)
		return NULL;
	while (*src != '\0' && isspace((unsigned char)*src))
		src++;
	len = strlen(src);
	while (len > 0 && isspace((unsigned char)src[len - 1]))
		len--;
	if (len == 0)
		return NULL;

	trimmed = malloc(len + 1);
	if (trimmed == NULL)
		return NULL;
	memcpy(trimmed, src, len);
	trimmed[len] = '\0';

	if (!fb_url_is_video(trimmed) && !fb_video_mime_supported(type)) {
		free(trimmed);
		return NULL;
	}
	if (base == NULL || nsurl_join(base, trimmed, &joined) != NSERROR_OK) {
		free(trimmed);
		return NULL;
	}
	free(trimmed);

	copy = strdup(nsurl_access(joined));
	nsurl_unref(joined);
	if (copy != NULL &&
	    strncasecmp(copy, "http://", 7) != 0 &&
	    strncasecmp(copy, "https://", 8) != 0 &&
	    strncasecmp(copy, "file:", 5) != 0) {
		free(copy);
		copy = NULL;
	}
	return copy;
}

static int
fb_video_scan_embedded(dom_document *document, const nsurl *base,
		char **first)
{
	struct {
		const char *tag;
		dom_string *attr;
	} tags[2];
	int count = 0;
	size_t t;

	tags[0].tag = "embed";
	tags[0].attr = corestring_dom_src;
	tags[1].tag = "object";
	tags[1].attr = corestring_dom_data;

	for (t = 0; t < sizeof(tags) / sizeof(tags[0]); t++) {
		dom_nodelist *list = fb_video_dom_list(document, tags[t].tag);
		uint32_t length = 0, i;

		if (list == NULL)
			continue;
		dom_nodelist_get_length(list, &length);
		for (i = 0; i < length && i < FB_MAX_PAGE_VIDEOS; i++) {
			dom_node *node = NULL;
			char *src;
			char *type;
			char *candidate;

			if (dom_nodelist_item(list, i, &node) != DOM_NO_ERR ||
			    node == NULL)
				continue;
			src = fb_video_dom_attr(node, tags[t].attr);
			type = fb_video_dom_attr(node, corestring_dom_type);
			candidate = fb_video_resolve_candidate(base, src, type);
			free(src);
			free(type);
			if (candidate != NULL) {
				count++;
				if (*first == NULL)
					*first = candidate;
				else
					free(candidate);
			}
			dom_node_unref(node);
		}
		dom_nodelist_unref(list);
	}
	return count;
}

static bool
fb_video_meta_name(const char *value)
{
	static const char *const names[] = {
		"og:video",
		"og:video:url",
		"og:video:secure_url",
		"twitter:player:stream"
	};
	size_t i;

	if (value == NULL)
		return false;
	while (*value != '\0' && isspace((unsigned char)*value))
		value++;
	for (i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
		if (strncasecmp(value, names[i], strlen(names[i])) == 0 &&
		    value[strlen(names[i])] == '\0')
			return true;
	}
	return false;
}

static int
fb_video_scan_meta(dom_document *document, const nsurl *base, char **first)
{
	dom_nodelist *list = fb_video_dom_list(document, "meta");
	dom_string *property = NULL;
	int count = 0;
	uint32_t length = 0, i;

	if (list == NULL)
		return 0;
	if (dom_string_create((const uint8_t *)"property", 8, &property) !=
	    DOM_NO_ERR) {
		dom_nodelist_unref(list);
		return 0;
	}

	dom_nodelist_get_length(list, &length);
	for (i = 0; i < length && i < FB_MAX_PAGE_VIDEOS; i++) {
		dom_node *node = NULL;
		char *name;
		char *content;
		char *candidate;

		if (dom_nodelist_item(list, i, &node) != DOM_NO_ERR ||
		    node == NULL)
			continue;
		name = fb_video_dom_attr(node, property);
		if (!fb_video_meta_name(name)) {
			free(name);
			name = fb_video_dom_attr(node, corestring_dom_name);
		}
		if (!fb_video_meta_name(name)) {
			free(name);
			dom_node_unref(node);
			continue;
		}
		free(name);
		content = fb_video_dom_attr(node, corestring_dom_content);
		candidate = fb_video_resolve_candidate(base, content, NULL);
		free(content);
		if (candidate != NULL) {
			count++;
			if (*first == NULL)
				*first = candidate;
			else
				free(candidate);
		}
		dom_node_unref(node);
	}
	dom_string_unref(property);
	dom_nodelist_unref(list);
	return count;
}

static int
fb_video_scan_document(dom_document *document, const nsurl *base,
		char **first)
{
	dom_nodelist *videos = fb_video_dom_list(document, "video");
	int count = 0;
	uint32_t length = 0, i;

	*first = NULL;
	if (videos != NULL) {
		dom_nodelist_get_length(videos, &length);
		for (i = 0; i < length && i < FB_MAX_PAGE_VIDEOS; i++) {
			dom_node *video = NULL;
			dom_node *child = NULL;
			char *src;
			char *type;
			char *chosen;
			bool usable;

			if (dom_nodelist_item(videos, i, &video) != DOM_NO_ERR ||
			    video == NULL)
				continue;

			src = fb_video_dom_attr(video, corestring_dom_src);
			type = fb_video_dom_attr(video, corestring_dom_type);
			chosen = fb_video_resolve_candidate(base, src, type);
			free(src);
			free(type);
			usable = chosen != NULL;

			if (!usable &&
			    dom_node_get_first_child(video, &child) == DOM_NO_ERR) {
				while (child != NULL) {
					dom_node *next = NULL;

					if (fb_video_dom_is(child, "source")) {
						char *child_src =
							fb_video_dom_attr(child,
							corestring_dom_src);
						char *child_type =
							fb_video_dom_attr(child,
							corestring_dom_type);
						char *candidate =
							fb_video_resolve_candidate(
							base, child_src,
							child_type);

						free(child_src);
						free(child_type);
						if (candidate != NULL) {
							usable = true;
							if (chosen == NULL)
								chosen = candidate;
							else
								free(candidate);
						}
					}
					if (dom_node_get_next_sibling(child,
							&next) != DOM_NO_ERR)
						next = NULL;
					dom_node_unref(child);
					child = next;
				}
			}

			if (usable) {
				count++;
				if (*first == NULL && chosen != NULL)
					*first = chosen;
				else
					free(chosen);
			} else {
				free(chosen);
			}
			dom_node_unref(video);
		}
		dom_nodelist_unref(videos);
	}

	if (count == 0)
		count = fb_video_scan_embedded(document, base, first);
	if (count == 0)
		count = fb_video_scan_meta(document, base, first);
	return count;
}

static bool
fb_video_banner_visible(const struct gui_window *gw)
{
	if (gw == NULL || gw->page_video_url == NULL || gw->browser == NULL)
		return false;
	return !fb_3ds_overlay_visible(gw);
}

static int
fb_video_banner_x(const struct gui_window *gw)
{
	return gw->text_wrap ? 0 : FB_3DS_TOUCH_X;
}

static bool
fb_video_banner_at(struct gui_window *gw, int x, int y)
{
	int height;
	int left;

	if (!fb_video_banner_visible(gw))
		return false;
	height = fbtk_get_height(gw->browser);
	left = fb_video_banner_x(gw);
	return x >= left && x < left + FB_3DS_TOUCH_WIDTH &&
	       y >= height - 29 && y < height;
}

static void
fb_video_banner_draw(struct gui_window *gw, fbtk_widget_t *widget)
{
	nsfb_t *surface;
	nsfb_bbox_t bar;
	nsfb_bbox_t inner;
	nsfb_bbox_t accent;
	struct rect clip;
	int triangle[6];
	char label[48];
	int x, y, width = FB_3DS_TOUCH_WIDTH, height = 28;

	if (!fb_video_banner_visible(gw))
		return;
	surface = fbtk_get_nsfb(widget);
	if (surface == NULL)
		return;

	x = fbtk_get_absx(widget) + fb_video_banner_x(gw);
	y = fbtk_get_absy(widget) + fbtk_get_height(widget) - height - 1;
	bar = (nsfb_bbox_t) { x, y, x + width, y + height };
	inner = (nsfb_bbox_t) { x + 1, y + 1, x + width - 1, y + height - 1 };
	accent = (nsfb_bbox_t) { x + 1, y + 1, x + 5, y + height - 1 };

	if (gw->page_video_count > 1) {
		snprintf(label, sizeof(label), "Play video (%d)",
				gw->page_video_count);
	} else {
		snprintf(label, sizeof(label), "Play video");
	}

	nsfb_plot_set_clip(surface, &bar);
	nsfb_plot_rectangle_fill(surface, &bar, FB_3DS_BUTTON_BORDER);
	nsfb_plot_rectangle_fill(surface, &inner, FB_3DS_MENU_BG);
	nsfb_plot_rectangle_fill(surface, &accent, FB_3DS_ACCENT);

	triangle[0] = x + 14;
	triangle[1] = y + 7;
	triangle[2] = x + 14;
	triangle[3] = y + 21;
	triangle[4] = x + 27;
	triangle[5] = y + 14;
	nsfb_plot_polygon(surface, triangle, 3, FB_3DS_STATUS_BG);

	clip = (struct rect) { x + 40, y, x + width - 8, y + height };
	fb_controls_text(&clip, x + 40, y + 19, 15, FB_3DS_MENU_TEXT, label);

	nsfb_plot_set_clip(surface, &bar);
	nsfb_update(surface, &bar);
}

static void
fb_video_page_clear(struct gui_window *gw)
{
	if (gw == NULL)
		return;
	free(gw->page_video_url);
	gw->page_video_url = NULL;
	gw->page_video_count = 0;
	if (gw->browser != NULL)
		fbtk_request_redraw(gw->browser);
}

static void
fb_video_page_check(struct gui_window *gw)
{
	struct hlcache_handle *content;
	dom_document *document;
	const nsurl *base;
	char *url = NULL;
	int count;

	if (gw == NULL)
		return;

	fb_video_page_clear(gw);
	content = browser_window_get_content(gw->bw);
	if (content == NULL || content_get_type(content) != CONTENT_HTML)
		return;
	document = html_get_document(content);
	if (document == NULL)
		return;
	base = hlcache_handle_get_url(content);
	if (base == NULL)
		return;

	count = fb_video_scan_document(document, base, &url);
	if (count <= 0 || url == NULL) {
		free(url);
		return;
	}

	gw->page_video_url = url;
	gw->page_video_count = count;
	if (gw->browser != NULL)
		fbtk_request_redraw(gw->browser);
	fb_video_log("page video: %d found, first=%s", count, url);
}
#endif

static void
fb_menu_search_mode(struct gui_window *gw)
{
	gw->menu_address_mode = false;
	gw->menu_search_selection = false;
	fbtk_set_text_hint(gw->menu_url, "Search or URL");
	fbtk_set_text(gw->menu_url, "");
	fbtk_set_text(gw->menu_status, "");
	fbtk_set_text(gw->search_engine_button, fb_search_names[fb_search_engine]);
}

static void
fb_menu_show(struct gui_window *gw, bool show)
{
	if (gw->menu == NULL)
		return;

	if (show) {
		int address_height = gw->menu_address_mode ?
				FB_ACTION_ADDRESS_HEIGHT : 0;
		int actions_height = FB_ACTION_HEIGHT - FB_ACTION_ADDRESS_HEIGHT;
		int height = address_height + actions_height;
		int width = gw->menu_address_mode ? FB_ACTION_ADDRESS_WIDTH :
				FB_ACTION_WIDTH;
		int x = FB_3DS_TOUCH_X + FB_3DS_TOUCH_WIDTH - width - 6;
		int y = FB_3DS_TOOLBAR_Y - height;
		int actions_y = max(2, address_height);

		fb_stylus_cancel(gw);
		if (gw->tabs_panel->mapped)
			fb_tabs_show(gw, false);
		fbtk_set_pos_and_size(gw->menu, x, y, width, height);
		fbtk_set_pos_and_size(gw->menu_actions, 2, actions_y,
				width - 4, height - actions_y - 2);
		if (gw->menu_wrap_label != NULL)
			fbtk_set_pos_and_size(gw->menu_wrap_label, 12, 35,
					width - 72, 18);
		if (gw->menu_wrap_toggle != NULL)
			fbtk_set_pos_and_size(gw->menu_wrap_toggle,
					width - 50, 37, 38, 16);
		if (gw->menu_mobile_label != NULL)
			fbtk_set_pos_and_size(gw->menu_mobile_label, 12, 63,
					width - 72, 18);
		if (gw->menu_mobile_toggle != NULL)
			fbtk_set_pos_and_size(gw->menu_mobile_toggle,
					width - 50, 65, 38, 16);
		fbtk_set_mapping(gw->menu_address_bar, address_height > 0);
		fbtk_set_zorder(gw->menu, INT_MIN);
		fbtk_request_redraw(gw->menu);
	} else {
		gw->menu_address_mode = false;
	}
	fbtk_set_focus(gw->browser);
	gw->menu_visible = show;
	fb_3ds_show_panel(gw, gw->menu, show);
	if (show && !gw->menu_address_mode)
		fb_menu_search_mode(gw);
}

static int
fb_tabs_count(void)
{
	struct gui_window *gw;
	int count = 0;

	for (gw = window_list; gw != NULL; gw = gw->next)
		count++;
	return count;
}

static void
fb_tabs_activate(struct gui_window *gw)
{
	struct gui_window *previous = fb_active_window;

	fb_active_window = gw;
	if (previous != NULL && previous != gw) {
		fb_stylus_cancel(previous);
		fb_bookmark_fade_stop(previous);
		fbtk_set_mapping(previous->window, false);
		fb_start_globe_update(previous);
	}
	fbtk_set_mapping(gw->window, true);
	if (gw->start_panel->mapped)
		fb_start_shortcuts_refresh(gw);
	fb_start_globe_update(gw);
	fbtk_set_focus(gw->browser);
}

static void
fb_tabs_show(struct gui_window *gw, bool show)
{
	if (show) {
		struct gui_window *tab;
		int count = fb_tabs_count();
		int list_height = ((count + 1) / 2) * FB_TAB_TILE_PITCH_Y;
		int footer = FB_TAB_HEADER_HEIGHT + list_height;
		int height = footer + FB_TAB_FOOTER_HEIGHT;
		char label[26];

		fb_stylus_cancel(gw);
		if (gw->menu_visible)
			fb_menu_show(gw, false);
		fbtk_set_pos_and_size(gw->tabs_popup,
				(FB_3DS_TOUCH_WIDTH - FB_TAB_POPUP_WIDTH) / 2,
				FB_3DS_TOOLBAR_Y - FB_3DS_SCREEN_HEIGHT - height,
				FB_TAB_POPUP_WIDTH, height);
		fbtk_set_pos_and_size(gw->tabs_list, 10, FB_TAB_HEADER_HEIGHT,
				FB_TAB_LIST_WIDTH, list_height);
		fbtk_set_pos_and_size(gw->tabs_add, FB_TAB_POPUP_WIDTH - 128, footer + 2,
				118, 25);
		gw->tabs_focus = count - 1;
		for (tab = window_list; tab != gw; tab = tab->next)
			gw->tabs_focus--;
		snprintf(label, sizeof(label), count == 1 ? "%d tab" : "%d tabs", count);
		fbtk_set_text(gw->tabs_status, label);
		fbtk_set_text(gw->tabs_add, count < FB_3DS_MAX_TABS ?
				"New tab" : "Limit reached");
	}
	gw->tabs_pressed = -1;
	fb_3ds_show_panel(gw, gw->tabs_panel, show);
	fbtk_set_focus(gw->browser);
}

static nserror
fb_tabs_open(struct gui_window *gw, struct nsurl *url, bool foreground)
{
	enum browser_window_create_flags flags = BW_CREATE_TAB | BW_CREATE_HISTORY;
	nsurl *referrer = NULL;

	if (foreground)
		flags |= BW_CREATE_FOREGROUND;
	if (url != NULL)
		referrer = browser_window_access_url(gw->bw);
	else
		url = corestring_nsurl_about_blank;
	return browser_window_create(flags, url, referrer, gw->bw, NULL);
}

static bool
fb_tabs_input(struct gui_window *gw, enum nsfb_key_code_e key)
{
	int count = fb_tabs_count();
	int movement;

	switch (key) {
	case NSFB_KEY_LEFT:
		movement = -1;
		break;
	case NSFB_KEY_RIGHT:
		movement = 1;
		break;
	case NSFB_KEY_UP:
		movement = -2;
		break;
	case NSFB_KEY_DOWN:
		movement = 2;
		break;
	case NSFB_KEY_RETURN:
		fb_tabs_show(gw, false);
		fb_tabs_activate(fb_tab_at(gw->tabs_focus, count));
		return true;
	default:
		return false;
	}
	gw->tabs_focus = max(0, min(count - 1, gw->tabs_focus + movement));
	fbtk_request_redraw(gw->tabs_list);
	return true;
}

bool
gui_3ds_handle_control(const nsfb_event_t *event)
{
	struct gui_window *gw = fb_active_window;
	nsfb_event_t short_event;
	bool menu;

	if (fb_video_active()) {
		if (event->type == NSFB_EVENT_KEY_DOWN) {
			short_event = *event;
			if (event->value.keycode == NSFB_KEY_DISMISS ||
			    event->value.keycode == NSFB_KEY_CLOSE_TAB)
				short_event.value.keycode = NSFB_KEY_BROWSER_BACK;
			else if (event->value.keycode == NSFB_KEY_OPEN_LINK_TAB)
				short_event.value.keycode = NSFB_KEY_RETURN;
			event = &short_event;
		}
		return event->type == NSFB_EVENT_SCROLL ||
				fb_video_handle_control(event);
	}

	if (gw == NULL)
		return false;
	if (gw->bookmark_fade_pixels != NULL)
		return true;
	if (event->type == NSFB_EVENT_SCROLL && gw->bookmarks_window->mapped) {
		if (!gw->bookmark_edit_window->mapped)
			fb_bookmarks_scroll(gw, event->value.vector.y);
		return true;
	}
	if (event->type != NSFB_EVENT_KEY_DOWN)
		return false;
	if (event->value.keycode == NSFB_KEY_OPEN_LINK_TAB) {
		if (!fb_3ds_overlay_visible(gw) && gw->link_selected) {
			struct fb_link links[FB_MAX_LINKS];
			int count = fb_page_links(gw, links);

			if (gw->link_index >= 0 && gw->link_index < count &&
			    links[gw->link_index].href != NULL)
				fb_tabs_open(gw, links[gw->link_index].href, false);
		}
		return true;
	}
	if (event->value.keycode == NSFB_KEY_CLOSE_TAB) {
		if (!fb_3ds_overlay_visible(gw) && fb_tabs_count() > 1)
			browser_window_destroy(gw->bw);
		return true;
	}
	if (gw->tabs_panel->mapped && fb_tabs_input(gw, event->value.keycode))
		return true;

	if (event->value.keycode == NSFB_KEY_TAB_PREVIOUS ||
	    event->value.keycode == NSFB_KEY_TAB_NEXT) {
		struct gui_window *target = event->value.keycode == NSFB_KEY_TAB_PREVIOUS ?
				gw->next : gw->prev;

		if (target != NULL &&
		    (!fb_3ds_overlay_visible(gw) || gw->menu_visible ||
		     gw->tabs_panel->mapped)) {
			if (gw->tabs_panel->mapped)
				fb_tabs_show(gw, false);
			if (gw->menu_visible)
				fb_menu_show(gw, false);
			fb_tabs_activate(target);
		}
		return true;
	}

	if (gw->bookmarks_window->mapped && !gw->bookmark_edit_window->mapped &&
	    fb_saved_pages_input(gw, event->value.keycode))
		return true;

	menu = event->value.keycode == NSFB_KEY_BROWSER_MENU;
	if (!menu && event->value.keycode != NSFB_KEY_DISMISS &&
	    event->value.keycode != NSFB_KEY_BROWSER_BACK)
		return false;

	if (gw->tabs_panel->mapped) {
		fb_tabs_show(gw, false);
	} else if (gw->context_panel->mapped) {
		fb_context_close(gw);
	} else if (gw->bookmark_edit_window->mapped) {
		fb_bookmark_edit_show(gw, false);
		fb_bookmarks_show(gw, true);
	} else if (gw->bookmarks_window->mapped) {
		fb_bookmarks_show(gw, false);
	} else if (gw->settings_window->mapped) {
		fb_settings_show(gw, false);
	} else if (gw->info_window->mapped) {
		fb_info_show(gw, false);
		fb_menu_show(gw, true);
	} else if (gw->menu_visible || menu) {
		fb_3ds_show_toolbar(gw, true);
		fb_menu_show(gw, !gw->menu_visible);
	} else {
		return false;
	}

	return true;
}

static int
fb_menu_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}
	fb_ui_sound_play();
	fb_menu_show(gw, !gw->menu_visible);
	return 1;
}

static int
fb_menu_hide_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}
	fb_menu_show(gw, false);
	return 1;
}

static bool
fb_text_is_address(const char *text)
{
	if (text == NULL)
		return false;
	return strncasecmp(text, "http://", 7) == 0 ||
	       strncasecmp(text, "https://", 8) == 0 ||
	       strncasecmp(text, "file://", 7) == 0 ||
	       strncasecmp(text, "ftp://", 6) == 0 ||
	       strncasecmp(text, "ftps://", 7) == 0 ||
	       strncasecmp(text, "about:", 6) == 0 ||
	       strncasecmp(text, "data:", 5) == 0 ||
	       strncasecmp(text, "sdmc:", 5) == 0 ||
	       strncasecmp(text, "romfs:", 6) == 0;
}

static bool
fb_text_has_hostname(const char *text)
{
	const char *end = text + strcspn(text, "/:?#");
	const char *suffix = NULL;
	const char *p;

	if (*text == '.')
		return false;
	for (p = text; p < end; p++) {
		if (*p == '.') {
			if (p[-1] == '.' || p[-1] == '-')
				return false;
			suffix = p + 1;
		} else if (!isalnum((unsigned char)*p) &&
			   (*p != '-' || p == text || p[-1] == '.')) {
			return false;
		}
	}
	if (suffix == NULL || end - suffix < 2)
		return false;
	for (p = suffix; p < end; p++) {
		if (!isalpha((unsigned char)*p))
			return false;
	}
	return strpbrk(end, " \t\r\n") == NULL;
}

static int
fb_menu_submit(struct gui_window *gw, const char *text)
{
	char *escaped;
	char *address;
	const char *provider;
	size_t length;
	bool opened = false;

	if (text == NULL)
		return 0;
	while (isspace((unsigned char)*text))
		text++;
	if (*text == '\0')
		return 0;

	fb_video_log("menu submit: mode=%s text='%s'",
			gw->menu_address_mode ? "address" : "search", text);

	if (!gw->menu_search_selection && fb_text_is_address(text)) {
		opened = fb_open_url(gw, text);
	} else if (!gw->menu_search_selection && fb_text_has_hostname(text)) {
		length = sizeof("https://") + strlen(text);
		address = malloc(length);
		if (address != NULL) {
			snprintf(address, length, "https://%s", text);
			opened = fb_open_url(gw, address);
			free(address);
		}
	} else if (gw->menu_address_mode) {
		opened = fb_open_url(gw, text);
	} else if (url_escape(text, true, NULL, &escaped) == NSERROR_OK) {
		provider = fb_search_urls[fb_search_engine];
		length = strlen(provider) + strlen(escaped) + 1;
		address = malloc(length);
		if (address != NULL) {
			snprintf(address, length, "%s%s", provider, escaped);
			opened = fb_open_url(gw, address);
			free(address);
		}
		free(escaped);
	}

	if (opened)
		fb_menu_show(gw, false);
	else
		fbtk_set_text(gw->menu_status, "Could not open");
	return 0;
}

static int
fb_menu_url_enter(void *pw, char *text)
{
	return fb_menu_submit(pw, text);
}

static void
fb_menu_edit_input(struct gui_window *gw, nsfb_event_t *event)
{
	fbtk_set_focus(gw->menu_url);
	fbtk_post_callback(gw->menu_url, FBTK_CBT_CLICK, event,
			fbtk_get_width(gw->menu_url), 0);
}

static struct hlcache_handle *
fb_jpeg_at(struct gui_window *gw, int x, int y)
{
	struct browser_window_features features;
	struct hlcache_handle *image;
	const uint8_t *data;
	size_t length;

	if (browser_window_get_features(gw->bw, x, y, &features) != NSERROR_OK)
		return NULL;
	image = features.object != NULL ? features.object : features.main;
	if (image == NULL || content_get_type(image) != CONTENT_IMAGE ||
	    content_get_bitmap(image) == NULL)
		return NULL;

	data = content_get_source_data(image, &length);
	if (data == NULL || length < 3 || data[0] != 0xff ||
	    data[1] != 0xd8 || data[2] != 0xff)
		return NULL;
	return image;
}

static struct hlcache_handle *
fb_context_jpeg(struct gui_window *gw)
{
	struct hlcache_handle *image;
	struct nsurl *url;

	if (gw->context_image_url == NULL)
		return NULL;
	image = fb_jpeg_at(gw, gw->context_image_x, gw->context_image_y);
	url = image == NULL ? NULL : hlcache_handle_get_url(image);
	return url != NULL && nsurl_compare(url, gw->context_image_url, NSURL_COMPLETE)
			? image : NULL;
}

static void
fb_context_clear_image(struct gui_window *gw)
{
	if (gw->context_image_url != NULL) {
		nsurl_unref(gw->context_image_url);
		gw->context_image_url = NULL;
	}
}

static void
fb_context_clear_link(struct gui_window *gw)
{
	if (gw->context_link != NULL) {
		nsurl_unref(gw->context_link);
		gw->context_link = NULL;
	}
}

static void
fb_context_close(struct gui_window *gw)
{
	fb_context_clear_image(gw);
	fb_context_clear_link(gw);
	if (gw->context_selection != NULL) {
		free(gw->context_selection);
		gw->context_selection = NULL;
		browser_window_key_press(gw->bw, NS_KEY_CLEAR_SELECTION);
	}
	fbtk_set_mapping(gw->image_preview, false);
	fb_3ds_show_panel(gw, gw->context_panel, false);
	fbtk_set_focus(gw->browser);
}

static void
fb_stylus_cancel(struct gui_window *gw)
{
	if (!gw->stylus_down)
		return;
	gw->stylus_down = false;
	framebuffer_schedule(-1, fb_stylus_hold, gw);
	if (gui_drag.grabbed_pointer) {
		fbtk_tgrab_pointer(gw->browser);
		gui_drag.grabbed_pointer = false;
	}
	if (gui_drag.state == GUI_DRAG_IMAGE)
		fb_context_clear_image(gw);
	else if (gui_drag.state == GUI_DRAG_LINK)
		fb_context_clear_link(gw);
	else
		browser_window_mouse_track(gw->bw, 0, 0, 0);
	gui_drag.state = GUI_DRAG_NONE;
}

static void
fb_stylus_hold(void *pw)
{
	struct gui_window *gw = pw;
	struct browser_widget_s *bwidget = fbtk_get_userpw(gw->browser);
	int x = gui_drag.x + bwidget->scrollx - fb_3ds_page_offset_x(gw);
	int y = gui_drag.y + bwidget->scrolly - bwidget->origin_y;
	struct browser_window_features features;
	struct hlcache_handle *image;
	struct nsurl *url;

	if (!gw->stylus_down || gui_drag.state != GUI_DRAG_PRESSED)
		return;
	if (browser_window_get_features(gw->bw, x, y, &features) != NSERROR_OK)
		return;
	image = fb_jpeg_at(gw, x, y);
	url = image == NULL ? NULL : hlcache_handle_get_url(image);
	if (url != NULL) {
		gw->context_image_url = nsurl_ref(url);
		gw->context_image_x = x;
		gw->context_image_y = y;
		gui_drag.state = GUI_DRAG_IMAGE;
	} else if (features.link != NULL) {
		gw->context_link = nsurl_ref(features.link);
		gui_drag.state = GUI_DRAG_LINK;
	} else if (browser_window_can_select(gw->bw) &&
		   features.form_features == CTX_FORM_NONE &&
		   (features.object == NULL ||
		    (features.object == features.main &&
		     content_get_type(features.object) == CONTENT_TEXTPLAIN))) {
		browser_window_mouse_click(gw->bw, BROWSER_MOUSE_PRESS_1, x, y);
		browser_window_mouse_click(gw->bw, BROWSER_MOUSE_DRAG_1, x, y);
		gui_drag.state = GUI_DRAG_TEXT;
	}
}

static void
fb_stylus_release(struct gui_window *gw, int x, int y)
{
	bool image = gui_drag.state == GUI_DRAG_IMAGE;

	if (gui_drag.state == GUI_DRAG_LINK) {
		fbtk_set_text(gw->context_action, "Open in new tab");
		fbtk_set_text(gw->context_status, "Link");
		fb_3ds_show_panel(gw, gw->context_panel, true);
		return;
	}

	if (!image)
		browser_window_mouse_track(gw->bw,
				BROWSER_MOUSE_DRAG_ON | BROWSER_MOUSE_HOLDING_1, x, y);
	browser_window_mouse_track(gw->bw, 0, x, y);
	if (image) {
		if (fb_context_jpeg(gw) == NULL) {
			fb_context_clear_image(gw);
			return;
		}
		fb_history_hide(gw);
		fbtk_set_mapping(gw->image_preview, true);
		fbtk_set_text(gw->context_action, "Save JPEG");
		fbtk_set_text(gw->context_status, "JPEG image preview");
	} else {
		struct hlcache_handle *page = browser_window_get_content(gw->bw);

		gw->context_selection = browser_window_get_selection(gw->bw);
		if (gw->context_selection == NULL && page != NULL &&
		    content_get_type(page) == CONTENT_TEXTPLAIN)
			gw->context_selection = content_get_selection(page);
		if (gw->context_selection == NULL)
			return;
		fbtk_set_text(gw->context_action, "Search selection");
		fbtk_set_text(gw->context_status, "Text selected");
	}
	fb_3ds_show_panel(gw, gw->context_panel, true);
}

static int
fb_image_preview_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	struct hlcache_handle *image = fb_context_jpeg(gw);
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t bounds;
	struct rect clip;
	const struct redraw_context ctx = {
		.interactive = true,
		.background_images = true,
		.plot = &fb_plotters,
	};

	fbtk_get_bbox(widget, &bounds);
	nsfb_claim(surface, &bounds);
	nsfb_plot_rectangle_fill(surface, &bounds, FB_3DS_STATUS_BG);
	clip = (struct rect) { bounds.x0, bounds.y0, bounds.x1, bounds.y1 };
	if (image != NULL) {
		int area_width = bounds.x1 - bounds.x0 - 16;
		int area_height = bounds.y1 - bounds.y0 - 16;
		int width = content_get_width(image);
		int height = content_get_height(image);
		double scale = min(1.0, min((double)area_width / max(width, 1),
				(double)area_height / max(height, 1)));

		width = max(1, (int)(width * scale));
		height = max(1, (int)(height * scale));
		ctx.plot->clip(&ctx, &clip);
		ctx.plot->bitmap(&ctx, content_get_bitmap(image),
				bounds.x0 + (bounds.x1 - bounds.x0 - width) / 2,
				bounds.y0 + (bounds.y1 - bounds.y0 - height) / 2,
				width, height, FB_3DS_STATUS_BG, BITMAPF_NONE);
	}
	nsfb_update(surface, &bounds);
	return 0;
}

static bool
fb_context_save_jpeg(struct hlcache_handle *image)
{
	const uint8_t *data;
	size_t length;
	char path[sizeof(FB_3DS_IMAGE_DIR) + 40];
	time_t now = time(NULL);
	int fd = -1;
	int serial;
	FILE *file;
	bool saved;

	if (image == NULL)
		return false;
	data = content_get_source_data(image, &length);
	if (data == NULL || length == 0)
		return false;
	if (mkdir("sdmc:/.netsurf", 0777) != 0 && errno != EEXIST)
		return false;
	if (mkdir(FB_3DS_IMAGE_DIR, 0777) != 0 && errno != EEXIST)
		return false;
	for (serial = 0; serial < 100; serial++) {
		snprintf(path, sizeof(path), FB_3DS_IMAGE_DIR "/%lld-%02d.jpg",
				(long long)now, serial);
		fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0666);
		if (fd >= 0 || errno != EEXIST)
			break;
	}
	if (fd < 0)
		return false;
	file = fdopen(fd, "wb");
	if (file == NULL) {
		close(fd);
		unlink(path);
		return false;
	}
	saved = fwrite(data, 1, length, file) == length;
	if (fclose(file) != 0)
		saved = false;
	if (!saved)
		unlink(path);
	return saved;
}

static int
fb_context_action_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	char *selection;

	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;
	if (gw->context_link != NULL) {
		if (fb_tabs_open(gw, gw->context_link, false) == NSERROR_OK)
			fb_context_close(gw);
		else
			fbtk_set_text(gw->context_status, fb_tabs_count() >= FB_3DS_MAX_TABS ?
					"All 12 tabs are open" : "Could not open tab");
		return 1;
	}
	if (gw->context_image_url != NULL) {
		bool saved = fb_context_save_jpeg(fb_context_jpeg(gw));

		fbtk_set_text(gw->context_status, saved ?
				"Saved to /.netsurf/images" : "Could not save image");
		return 1;
	}
	selection = gw->context_selection;
	if (selection == NULL)
		return 0;
	gw->context_selection = NULL;
	browser_window_key_press(gw->bw, NS_KEY_CLEAR_SELECTION);
	fb_context_close(gw);
	fb_menu_show(gw, true);
	fbtk_set_text(gw->menu_url, selection);
	gw->menu_search_selection = true;
	free(selection);
	fb_menu_edit_input(gw, cbi->event);
	return 1;
}

static int
fb_context_back_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;
	fb_context_close(cbi->context);
	return 1;
}

static int
fb_menu_url_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	nsurl *url;
	const char *address;

	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;

	if (!gw->menu_address_mode) {
		gw->menu_address_mode = true;
		fb_menu_show(gw, true);
		fbtk_set_text_hint(gw->menu_url, "Enter web address");
		fbtk_set_text(gw->search_engine_button, "Search");
		url = browser_window_access_url(gw->bw);
		address = url == NULL ? "" : nsurl_access(url);
		fbtk_set_text(gw->menu_url,
				strcmp(address, "about:blank") == 0 ? "" : address);
	}
	fb_menu_edit_input(gw, cbi->event);
	return 1;
}

static int
fb_menu_settings_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}
	fb_settings_show(gw, true);
	return 1;
}

static int
fb_menu_info_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}
	fb_info_show(gw, true);
	return 1;
}

static int
fb_menu_close_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}
	fb_complete = true;
	return 1;
}

static int
fb_zoom_in_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}
	fb_3ds_zoom(gw, 1);
	return 1;
}

static int
fb_zoom_out_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}
	fb_3ds_zoom(gw, -1);
	return 1;
}

static int
fb_reload_stop_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}
	if (browser_window_stop_available(gw->bw)) {
		browser_window_stop(gw->bw);
	} else {
		browser_window_reload(gw->bw, true);
	}
	return 1;
}

static void
fb_search_engine_load(void)
{
	FILE *f;
	int value;

	f = fopen("sdmc:/.netsurf/search_engine", "r");
	if (f == NULL) {
		return;
	}
	if (fscanf(f, "%d", &value) == 1) {
		if ((value >= 0) && (value < 3)) {
			fb_search_engine = value;
		}
	}
	fclose(f);
}

static void
fb_search_engine_save(void)
{
	FILE *f;

	mkdir("sdmc:/.netsurf", 0777);
	f = fopen("sdmc:/.netsurf/search_engine", "w");
	if (f != NULL) {
		fprintf(f, "%d\n", fb_search_engine);
		fclose(f);
	}
}

static void
fb_bookmarks_save_all(void)
{
	FILE *f;
	int i;

	mkdir("sdmc:/.netsurf", 0777);
	f = fopen(FB_BOOKMARK_FILE, "w");
	if (f == NULL) {
		return;
	}
	for (i = 0; i < fb_bookmark_count; i++) {
		fprintf(f, "%s\t%s\n", fb_bookmarks[i].url,
				fb_bookmarks[i].title);
	}
	fclose(f);
}

static void
fb_bookmarks_load(void)
{
	FILE *f;
	char line[1024];

	fb_bookmark_count = 0;
	mkdir("sdmc:/.netsurf", 0777);
	f = fopen(FB_BOOKMARK_FILE, "r");
	if (f == NULL) {
		return;
	}

	while ((fb_bookmark_count < FB_MAX_BOOKMARKS) &&
	       (fgets(line, sizeof(line), f) != NULL)) {
		char *tab = strchr(line, '\t');
		char *nl;
		if (tab == NULL) {
			continue;
		}
		*tab++ = '\0';
		nl = strchr(tab, '\n');
		if (nl != NULL) {
			*nl = '\0';
		}
		nl = strchr(tab, '\r');
		if (nl != NULL) {
			*nl = '\0';
		}
		if (line[0] == '\0') {
			continue;
		}
		snprintf(fb_bookmarks[fb_bookmark_count].url,
				sizeof(fb_bookmarks[0].url), "%s", line);
		snprintf(fb_bookmarks[fb_bookmark_count].title,
				sizeof(fb_bookmarks[0].title), "%s", tab);
		fb_bookmark_count++;
	}
	fclose(f);
}

#define FB_BOOKMARK_LIST_HEIGHT (4 * FB_BOOKMARK_ROW_HEIGHT)
#define FB_BOOKMARK_LIST_WIDTH  284
#define FB_BOOKMARK_EDIT_X      (FB_BOOKMARK_LIST_WIDTH - 41)

static bool
fb_history_collect(struct nsurl *url, const struct url_data *data)
{
	int index = fb_recent_history_count;

	if (data->visits == 0)
		return true;
	while (index > 0 && data->last_visit > fb_recent_history[index - 1].last_visit)
		index--;
	if (index == FB_HISTORY_LIMIT)
		return true;
	if (fb_recent_history_count < FB_HISTORY_LIMIT)
		fb_recent_history_count++;
	memmove(fb_recent_history + index + 1, fb_recent_history + index,
			(fb_recent_history_count - index - 1) * sizeof(*fb_recent_history));
	fb_recent_history[index].url = url;
	fb_recent_history[index].last_visit = data->last_visit;
	return true;
}

static bool
fb_history_clear_entry(struct nsurl *url, const struct url_data *data)
{
	if (data->visits != 0)
		urldb_reset_url_visit_data(url);
	return true;
}

static int
fb_saved_page_count(const struct gui_window *gw)
{
	return gw->bookmark_history ? fb_recent_history_count : fb_bookmark_count;
}

static void
fb_controls_text(const struct rect *clip, int x, int y, int pixels,
		colour foreground, const char *label)
{
	struct redraw_context ctx = {
		.interactive = true,
		.plot = &fb_plotters
	};
	plot_font_style_t style = {
		.family = PLOT_FONT_FAMILY_SANS_SERIF,
		.size = pixels * PLOT_STYLE_SCALE * 72 / FBTK_DPI,
		.weight = 400,
		.foreground = foreground
	};
	ctx.plot->clip(&ctx, clip);
	ctx.plot->text(&ctx, &style, x, y, label, strlen(label));
}

/* Draw a single-line label with an ellipsis at the last complete glyph. */
static void
fb_controls_label(const struct rect *clip, int baseline, int size,
		colour ink, const char *label, bool centered)
{
	static const char ellipsis[] = "…";
	struct redraw_context ctx = { .interactive = true, .plot = &fb_plotters };
	plot_font_style_t style = {
		.family = PLOT_FONT_FAMILY_SANS_SERIF,
		.size = size * PLOT_STYLE_SCALE * 72 / FBTK_DPI,
		.weight = 400,
		.foreground = ink
	};
	size_t length = strlen(label);
	int available = clip->x1 - clip->x0;
	int width, dots = 0, x;

	if (fb_font_width(&style, label, length, &width) != NSERROR_OK)
		return;
	if (width > available) {
		if (fb_font_width(&style, ellipsis, sizeof(ellipsis) - 1, &dots) != NSERROR_OK ||
		    dots > available ||
		    fb_font_position(&style, label, length, available - dots,
				    &length, &width) != NSERROR_OK ||
		    fb_font_width(&style, label, length, &width) != NSERROR_OK)
			return;
	}
	x = clip->x0 + (centered ? (available - width - dots) / 2 : 0);
	ctx.plot->clip(&ctx, clip);
	ctx.plot->text(&ctx, &style, x, baseline, label, length);
	if (dots != 0)
		ctx.plot->text(&ctx, &style, x + width, baseline, ellipsis, sizeof(ellipsis) - 1);
}

/* Centre the preview title using rendered glyph widths and keep it to two lines. */
static void
fb_controls_title(const struct rect *clip, int x, int y, const char *title)
{
	struct redraw_context ctx = { .interactive = true, .plot = &fb_plotters };
	plot_font_style_t style = {
		.family = PLOT_FONT_FAMILY_SANS_SERIF,
		.size = 15 * PLOT_STYLE_SCALE * 72 / FBTK_DPI,
		.weight = 400,
		.foreground = FB_3DS_MENU_TEXT
	};
	int limit = clip->x1 - clip->x0 - 32;
	size_t length = strlen(title);
	int line;

	ctx.plot->clip(&ctx, clip);
	for (line = 0; line < 2 && length != 0; line++) {
		size_t cut = length;
		int pixels = 0;

		if (fb_font_width(&style, title, length, &pixels) != NSERROR_OK)
			return;
		if (pixels > limit) {
			size_t space;

			if (fb_font_position(&style, title, length, limit,
					&cut, &pixels) != NSERROR_OK || cut == 0)
				return;
			for (space = cut; space > 0 && title[space - 1] != ' '; space--)
				;
			if (line == 0 && space > cut / 2) {
				cut = space - 1;
				if (fb_font_width(&style, title, cut, &pixels) != NSERROR_OK)
					return;
			}
		}
		if (y + line * 16 + 3 > clip->y1)
			break;
		ctx.plot->text(&ctx, &style, x - pixels / 2, y + line * 16, title, cut);
		title += cut;
		length -= cut;
		while (length > 0 && *title == ' ') {
			title++;
			length--;
		}
	}
}

static void fb_bookmark_fade_tick(void *pw);

static void
fb_bookmark_fade_stop(struct gui_window *gw)
{
	if (gw->bookmark_fade_pixels == NULL)
		return;
	framebuffer_schedule(-1, fb_bookmark_fade_tick, gw);
	fbtk_set_mapping(gw->bookmark_fade_layer, false);
	free(gw->bookmark_fade_pixels);
	gw->bookmark_fade_pixels = NULL;
}

static void
fb_bookmark_fade_tick(void *pw)
{
	struct gui_window *gw = pw;

	if (gw != fb_active_window ||
	    osGetTime() - gw->bookmark_fade_started >= gw->bookmark_fade_ms) {
		fb_bookmark_fade_stop(gw);
		return;
	}
	fbtk_request_redraw(gw->bookmark_fade_layer);
	if (framebuffer_schedule(FB_BOOKMARK_FRAME_MS, fb_bookmark_fade_tick, gw) != NSERROR_OK)
		fb_bookmark_fade_stop(gw);
}

static void
fb_bookmark_fade_capture(fbtk_widget_t *layer, nsfb_colour_t *pixels)
{
	nsfb_t *surface = fbtk_get_nsfb(layer);
	nsfb_bbox_t bounds, previous_clip;

	fbtk_get_bbox(layer, &bounds);
	nsfb_plot_get_clip(surface, &previous_clip);
	nsfb_plot_set_clip(surface, &bounds);
	nsfb_claim(surface, &bounds);
	nsfb_plot_readrect(surface, &bounds, pixels);
	nsfb_update(surface, &bounds);
	nsfb_plot_set_clip(surface, &previous_clip);
}

static void
fb_bookmark_fade_begin(struct gui_window *gw, unsigned int duration)
{
	nsfb_colour_t *pixels;

	if (gw != fb_active_window || gw->bookmark_fade_pixels != NULL ||
	    fb_video_active())
		return;
	pixels = malloc(2 * FB_BOOKMARK_FRAME_PIXELS * sizeof(*pixels));
	if (pixels == NULL)
		return;
	fb_bookmark_fade_capture(gw->bookmark_fade_layer, pixels);
	gw->bookmark_fade_pixels = pixels;
	gw->bookmark_fade_target_ready = false;
	gw->bookmark_fade_started = osGetTime();
	gw->bookmark_fade_ms = duration;
	fbtk_set_mapping(gw->bookmark_fade_layer, true);
	if (framebuffer_schedule(FB_BOOKMARK_FRAME_MS, fb_bookmark_fade_tick, gw) != NSERROR_OK)
		fb_bookmark_fade_stop(gw);
}

static int
fb_bookmark_fade_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	nsfb_colour_t *previous = gw->bookmark_fade_pixels;
	nsfb_colour_t *target = previous + FB_BOOKMARK_FRAME_PIXELS;
	nsfb_t *surface = fbtk_get_nsfb(widget);
	const uint64_t elapsed = osGetTime() - gw->bookmark_fade_started;
	const unsigned int duration = gw->bookmark_fade_ms;
	const unsigned int remaining = duration - min(elapsed, duration);
	const uint32_t alpha = (remaining * 255u / duration) << 24;
	nsfb_bbox_t bounds;

	/* Use two snapshots of the touch screen so each frame is blended
	 * against the original colours, without laying paint over a prior fade. */
	if (!gw->bookmark_fade_target_ready) {
		fb_bookmark_fade_capture(widget, target);
		gw->bookmark_fade_target_ready = true;
	}
	fbtk_get_bbox(widget, &bounds);
	nsfb_claim(surface, &bounds);
	nsfb_plot_bitmap(surface, &bounds, target, FB_3DS_TOUCH_WIDTH,
			FB_3DS_SCREEN_HEIGHT, FB_3DS_TOUCH_WIDTH, false);
	for (size_t i = 0; i < FB_BOOKMARK_FRAME_PIXELS; i++)
		previous[i] = (previous[i] & 0x00ffffffu) | alpha;
	nsfb_plot_bitmap(surface, &bounds, previous, FB_3DS_TOUCH_WIDTH,
			FB_3DS_SCREEN_HEIGHT, FB_3DS_TOUCH_WIDTH, true);
	nsfb_update(surface, &bounds);
	return 0;
}

static int
fb_bookmark_fade_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	fbtk_widget_t *grabbed = fbtk->u.root.grabbed;

	if (cbi->event->value.keycode != NSFB_KEY_MOUSE_1)
		return 0;
	if ((cbi->event->type == NSFB_EVENT_KEY_DOWN && grabbed == NULL) ||
	    (cbi->event->type == NSFB_EVENT_KEY_UP && grabbed == widget))
		fbtk_tgrab_pointer(widget);
	return 1;
}

static int
fb_bookmarks_max_scroll(const struct gui_window *gw)
{
	return max(0, fb_saved_page_count(gw) * FB_BOOKMARK_ROW_HEIGHT
			- FB_BOOKMARK_LIST_HEIGHT);
}

static void
fb_bookmarks_refresh(struct gui_window *gw)
{
	gw->bookmark_scroll = min(gw->bookmark_scroll, fb_bookmarks_max_scroll(gw));
	fbtk_request_redraw(gw->bookmark_status);
	fbtk_request_redraw(gw->bookmark_list);
}

static void
fb_bookmarks_scroll(struct gui_window *gw, int amount)
{
	if (gw->bookmark_tracking)
		return;
	gw->bookmark_scroll = max(0, min(fb_bookmarks_max_scroll(gw),
			gw->bookmark_scroll + amount));
	fb_bookmarks_refresh(gw);
}

static int
fb_bookmarks_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t bounds, item, glyph;
	struct fbtk_bitmap *wrench = fb_3ds_mono_icon(&settings);
	struct rect text_clip;
	int row, x, top, y;
	int right;
	int height = fbtk_get_height(widget);
	int max_scroll = fb_bookmarks_max_scroll(gw);
	int count = fb_saved_page_count(gw);

	fbtk_get_bbox(widget, &bounds);
	nsfb_claim(surface, &bounds);
	nsfb_plot_set_clip(surface, &bounds);
	nsfb_plot_rectangle_fill(surface, &bounds, FB_3DS_MENU_BG);
	x = bounds.x0;
	top = bounds.y0;
	right = bounds.x1 - 8;
	for (row = gw->bookmark_scroll / FB_BOOKMARK_ROW_HEIGHT;
	     row < count; row++) {
		const char *title;

		if (gw->bookmark_history) {
			struct nsurl *url = fb_recent_history[row].url;
			const struct url_data *data = urldb_get_url_data(url);

			title = data != NULL && data->title != NULL && data->title[0] != '\0' ?
					data->title : nsurl_access(url);
		} else {
			title = fb_bookmarks[row].title[0] != '\0' ?
					fb_bookmarks[row].title : fb_bookmarks[row].url;
		}
		y = top + row * FB_BOOKMARK_ROW_HEIGHT - gw->bookmark_scroll;
		if (y >= bounds.y1)
			break;
		item = (nsfb_bbox_t) { x, y, right, y + FB_BOOKMARK_ROW_HEIGHT };
		nsfb_plot_set_clip(surface, &bounds);
		bool pressed = gw->bookmark_tracking && !gw->bookmark_moved &&
				gw->bookmark_grabbed == row;
		if ((gw->bookmark_reorder && gw->bookmark_grabbed == row) ||
		    (pressed && !gw->bookmark_edit_tap) || row == gw->saved_focus)
			nsfb_plot_rectangle_fill(surface, &item, FB_3DS_ACCENT_LIGHT);
		if (row + 1 < count) {
			item.x0 += 3;
			item.y0 = item.y1 - 1;
			nsfb_plot_rectangle_fill(surface, &item, FB_3DS_PANEL_RULE);
		}
		fb_start_favicon(surface, x + 4, y + 6, title, &bounds);
		text_clip = (struct rect) { x + 34, max(top, y),
				gw->bookmark_history ? right - 5 : x + FB_BOOKMARK_EDIT_X - 6,
				min(bounds.y1, y + FB_BOOKMARK_ROW_HEIGHT) };
		fb_controls_label(&text_clip, y + 23, 15, FB_3DS_MENU_TEXT, title, false);
		if (gw->bookmark_history)
			continue;
		nsfb_plot_set_clip(surface, &bounds);
		fb_fill_round_rect(surface, x + FB_BOOKMARK_EDIT_X + 2, y + 4, 29, 27, 5,
				pressed && gw->bookmark_edit_tap ?
				FB_3DS_ACCENT_LIGHT : FB_3DS_PANEL_BG);
		glyph = (nsfb_bbox_t) { x + FB_BOOKMARK_EDIT_X + 8, y + 9,
				x + FB_BOOKMARK_EDIT_X + 25, y + 26 };
		nsfb_plot_bitmap(surface, &glyph,
				(const void *)wrench->pixdata,
				wrench->width, wrench->height, wrench->width,
				!wrench->opaque);
	}
	if (count == 0) {
		text_clip = (struct rect) { x, top, bounds.x1, bounds.y1 };
		fb_controls_label(&text_clip, top + height / 2 + 5, 15,
				FB_3DS_STATUS_MUTED, gw->bookmark_history ?
				"No browsing history" : "No bookmarks", true);
	}
	if (max_scroll > 0) {
		int thumb = max(24, height * height /
				(count * FB_BOOKMARK_ROW_HEIGHT));
		int offset = (height - thumb) * gw->bookmark_scroll / max_scroll;
		nsfb_plot_set_clip(surface, &bounds);
		item = (nsfb_bbox_t) { bounds.x1 - 4, top, bounds.x1 - 1, bounds.y1 };
		nsfb_plot_rectangle_fill(surface, &item, FB_3DS_PANEL_RULE);
		item.y0 = top + offset;
		item.y1 = item.y0 + thumb;
		nsfb_plot_rectangle_fill(surface, &item, FB_3DS_ACCENT);
	}
	nsfb_update(surface, &bounds);
	return 0;
}

static void
fb_bookmarks_hold(void *pw)
{
	struct gui_window *gw = pw;

	if (gw->bookmark_tracking && !gw->bookmark_moved &&
	    !gw->bookmark_edit_tap && gw->bookmark_grabbed >= 0 &&
	    gw->bookmark_grabbed < fb_bookmark_count) {
		gw->bookmark_reorder = true;
		fb_bookmarks_refresh(gw);
	}
}

static int
fb_bookmarks_move(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	int y = cbi->y;

	if (!gw->bookmark_tracking)
		return 0;
	if (!gw->bookmark_moved && (abs(y - gw->bookmark_start_y) > 5 ||
	    abs(cbi->x - gw->bookmark_start_x) > 5)) {
		gw->bookmark_moved = true;
		framebuffer_schedule(-1, fb_bookmarks_hold, gw);
	}
	if (!gw->bookmark_moved)
		return 0;

	if (gw->bookmark_reorder) {
		int from = gw->bookmark_grabbed;
		int to = max(0, min(fb_bookmark_count - 1,
				(y + gw->bookmark_scroll) / FB_BOOKMARK_ROW_HEIGHT));

		if (to != from) {
			struct fb_bookmark moved = fb_bookmarks[from];

			if (from < to)
				memmove(&fb_bookmarks[from], &fb_bookmarks[from + 1],
						(to - from) * sizeof(moved));
			else
				memmove(&fb_bookmarks[to + 1], &fb_bookmarks[to],
						(from - to) * sizeof(moved));
			fb_bookmarks[to] = moved;
			gw->bookmark_grabbed = to;
		}
		if (y <= 8 || y >= FB_BOOKMARK_LIST_HEIGHT - 8)
			gw->bookmark_scroll = max(0, min(fb_bookmarks_max_scroll(gw),
					gw->bookmark_scroll + (y <= 8 ? -8 : 8)));
	} else {
		gw->bookmark_scroll = max(0, min(fb_bookmarks_max_scroll(gw),
				gw->bookmark_scroll + gw->bookmark_last_y - y));
	}
	gw->bookmark_last_y = y;
	fb_bookmarks_refresh(gw);
	return 1;
}

static int
fb_bookmarks_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	int index;

	if (cbi->event->value.keycode != NSFB_KEY_MOUSE_1)
		return 0;
	if (cbi->event->type == NSFB_EVENT_KEY_DOWN) {
		gw->bookmark_tracking = fbtk_tgrab_pointer(widget);
		if (!gw->bookmark_tracking)
			return 0;
		gw->bookmark_moved = false;
		gw->bookmark_reorder = false;
		gw->bookmark_edit_tap = !gw->bookmark_history && cbi->x >= FB_BOOKMARK_EDIT_X;
		gw->bookmark_start_x = cbi->x;
		gw->bookmark_start_y = gw->bookmark_last_y = cbi->y;
		gw->bookmark_grabbed = cbi->x < FB_BOOKMARK_LIST_WIDTH - 8 ?
				(cbi->y + gw->bookmark_scroll) / FB_BOOKMARK_ROW_HEIGHT : -1;
		if (!gw->bookmark_history)
			framebuffer_schedule(FB_3DS_STYLUS_HOLD_MS, fb_bookmarks_hold, gw);
		fbtk_request_redraw(widget);
		return 1;
	}
	if (cbi->event->type != NSFB_EVENT_KEY_UP || !gw->bookmark_tracking)
		return 0;
	framebuffer_schedule(-1, fb_bookmarks_hold, gw);
	if (cbi->y != gw->bookmark_last_y || cbi->x != gw->bookmark_start_x)
		fb_bookmarks_move(widget, cbi);
	fbtk_tgrab_pointer(widget);
	gw->bookmark_tracking = false;
	fbtk_request_redraw(widget);
	index = gw->bookmark_grabbed;
	if (gw->bookmark_reorder) {
		if (gw->bookmark_moved)
			fb_bookmarks_save_all();
		gw->bookmark_reorder = false;
		fb_bookmarks_refresh(gw);
	} else if (!gw->bookmark_moved && index >= 0 &&
		   index < fb_saved_page_count(gw)) {
		if (gw->bookmark_history) {
			if (fb_open_url(gw, nsurl_access(fb_recent_history[index].url)))
				fb_bookmarks_show(gw, false);
		} else if (gw->bookmark_edit_tap) {
			fb_edit_index = index;
			fb_bookmark_edit_show(gw, true);
		} else if (fb_open_url(gw, fb_bookmarks[index].url)) {
			fb_bookmarks_show(gw, false);
		}
	}
	return 1;
}

static void
fb_bookmark_remove(int index)
{
	int i;

	if ((index < 0) || (index >= fb_bookmark_count)) {
		return;
	}
	for (i = index; i < (fb_bookmark_count - 1); i++) {
		fb_bookmarks[i] = fb_bookmarks[i + 1];
	}
	fb_bookmark_count--;
	fb_bookmarks_save_all();
}

static void
fb_bookmark_edit_show(struct gui_window *gw, bool show)
{
	if (gw->bookmark_edit_window == NULL) {
		return;
	}
	if (show && (fb_edit_index < 0 || fb_edit_index >= fb_bookmark_count))
		return;
	if (gw->bookmark_edit_window->mapped != show)
		fb_bookmark_fade_begin(gw, FB_BOOKMARK_FADE_MS);
	if (show) {
		fbtk_set_text(gw->bookmark_edit_title, fb_bookmarks[fb_edit_index].title);
		fbtk_set_text(gw->bookmark_edit_url, fb_bookmarks[fb_edit_index].url);
		fbtk_request_redraw(gw->bookmarks_window);
	}
	fbtk_set_focus(gw->browser);
	fb_3ds_show_panel(gw, gw->bookmark_edit_window, show);
}

static int
fb_bookmark_edit_save_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	const char *title;
	const char *url;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}
	if ((fb_edit_index < 0) || (fb_edit_index >= fb_bookmark_count)) {
		return 0;
	}
	title = fbtk_get_text(gw->bookmark_edit_title);
	url = fbtk_get_text(gw->bookmark_edit_url);
	if ((title == NULL) || (title[0] == '\0')) {
		title = (url != NULL) ? url : "";
	}
	snprintf(fb_bookmarks[fb_edit_index].title,
			sizeof(fb_bookmarks[0].title), "%s", title);
	if (url != NULL) {
		snprintf(fb_bookmarks[fb_edit_index].url,
				sizeof(fb_bookmarks[0].url), "%s", url);
	}
	fb_bookmarks_save_all();
	fb_bookmark_edit_show(gw, false);
	fb_bookmarks_show(gw, true);
	return 1;
}

static int
fb_bookmark_edit_delete_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}
	fb_bookmark_remove(fb_edit_index);
	fb_bookmark_edit_show(gw, false);
	fb_bookmarks_show(gw, true);
	return 1;
}

static int
fb_bookmark_edit_back_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}
	fb_bookmark_edit_show(gw, false);
	fb_bookmarks_show(gw, true);
	return 1;
}

static struct nsurl *
fb_bookmarkable_url(struct gui_window *gw)
{
	struct nsurl *url = browser_window_access_url(gw->bw);

	if (url != NULL && nsurl_compare(url, corestring_nsurl_about_blank, NSURL_COMPLETE))
		return NULL;
	return url;
}

static void
fb_saved_pages_update_action(struct gui_window *gw)
{
	bool available = gw->bookmark_history ? fb_saved_page_count(gw) != 0 :
			fb_bookmarkable_url(gw) != NULL;
	fbtk_widget_t *action = gw->bookmark_action;

	action->bg = available ? FB_3DS_ACCENT_LIGHT : FB_3DS_PANEL_BG;
	action->fg = available ? FB_3DS_MENU_TEXT : FB_3DS_STATUS_MUTED;
	action->u.text.button = available;
	if (gw->bookmark_history)
		fbtk_set_text(action, available ? "Clear history" : "No history to clear");
	else
		fbtk_set_text(action, available ? "Save page" : "Open a page to save");
	fbtk_request_redraw(action);
}

static void
fb_bookmarks_show(struct gui_window *gw, bool show)
{
	if (gw->bookmarks_window == NULL) {
		return;
	}
	if (gw->bookmarks_window->mapped != show)
		fb_bookmark_fade_begin(gw, show ? FB_BOOKMARK_FADE_MS : FB_BOOKMARK_CLOSE_MS);
	if (show) {
		fb_saved_pages_update_action(gw);
		fb_bookmarks_refresh(gw);
		fb_menu_show(gw, false);
	} else if (gw->bookmark_tracking) {
		framebuffer_schedule(-1, fb_bookmarks_hold, gw);
		fbtk_tgrab_pointer(gw->bookmark_list);
		gw->bookmark_tracking = false;
		if (gw->bookmark_reorder && gw->bookmark_moved)
			fb_bookmarks_save_all();
		gw->bookmark_reorder = false;
	}
	fb_3ds_show_panel(gw, gw->bookmarks_window, show);
}

static void
fb_saved_pages_select(struct gui_window *gw, bool history)
{
	if (gw->bookmarks_window->mapped && gw->bookmark_history != history)
		fb_bookmark_fade_begin(gw, FB_BOOKMARK_FADE_MS);
	gw->bookmark_history = history;
	gw->bookmark_scroll = 0;
	gw->saved_focus = -1;
	gw->history_clear_pending = false;
	if (history) {
		fb_recent_history_count = 0;
		urldb_iterate_entries(fb_history_collect);
	}
	fb_saved_pages_update_action(gw);
	fbtk_set_text(gw->bookmark_status, "");
	fbtk_request_redraw(gw->bookmark_tab);
	fbtk_request_redraw(gw->history_tab);
	fb_bookmarks_refresh(gw);
}

static bool
fb_saved_pages_input(struct gui_window *gw, enum nsfb_key_code_e key)
{
	int count = fb_saved_page_count(gw);
	int row = gw->saved_focus;
	int row_top, row_bottom;

	switch (key) {
	case NSFB_KEY_BROWSER_BACK:
	case NSFB_KEY_BROWSER_FORWARD:
		fb_saved_pages_select(gw, key == NSFB_KEY_BROWSER_FORWARD);
		return true;
	case NSFB_KEY_RETURN:
		if (row >= 0 && row < count && fb_open_url(gw, gw->bookmark_history ?
				nsurl_access(fb_recent_history[row].url) : fb_bookmarks[row].url))
			fb_bookmarks_show(gw, false);
		return true;
	case NSFB_KEY_UP:
	case NSFB_KEY_DOWN:
		if (count == 0 || gw->bookmark_tracking)
			return true;
		if (row < 0)
			row = gw->bookmark_scroll / FB_BOOKMARK_ROW_HEIGHT;
		else
			row += key == NSFB_KEY_UP ? -1 : 1;
		gw->saved_focus = max(0, min(count - 1, row));
		row_top = gw->saved_focus * FB_BOOKMARK_ROW_HEIGHT;
		row_bottom = row_top + FB_BOOKMARK_ROW_HEIGHT;
		gw->bookmark_scroll = max(row_bottom - FB_BOOKMARK_LIST_HEIGHT,
				min(row_top, gw->bookmark_scroll));
		fb_bookmarks_refresh(gw);
		return true;
	default:
		return false;
	}
}

static int
fb_saved_pages_tab_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;
	fb_saved_pages_select(gw, widget == gw->history_tab);
	return 1;
}

static void
fb_settings_show(struct gui_window *gw, bool show)
{
	if (gw->settings_window == NULL) {
		return;
	}
	if (show) {
		if (gw->settings_search != NULL)
			fbtk_set_text(gw->settings_search,
					fb_search_names[fb_search_engine]);
		if (gw->settings_js != NULL)
			fbtk_set_text(gw->settings_js,
					nsoption_bool(enable_javascript) ?
					"JavaScript: On" : "JavaScript: Off");
		if (gw->settings_images != NULL)
			fbtk_set_text(gw->settings_images,
					nsoption_bool(suppress_images) ?
					"Images: Off" : "Images: On");
		fbtk_set_text(gw->settings_status, "");
		fbtk_set_text(gw->settings_clear_cookies, "Delete cookies");
		gw->settings_clear_pending = false;
		gw->settings_help_topic = 0;
		fb_menu_show(gw, false);
	}
	fbtk_set_mapping(gw->settings_help, show);
	fb_3ds_show_panel(gw, gw->settings_window, show);
}

static void
fb_info_show(struct gui_window *gw, bool show)
{
	struct nsurl *url;
	const char *title;
	const char *address;
	const char *security;

	if (gw->info_window == NULL) {
		return;
	}
	if (show) {
		title = browser_window_get_title(gw->bw);
		url = browser_window_access_url(gw->bw);
		address = (url != NULL) ? nsurl_access(url) : "(none)";
		switch (browser_window_get_page_info_state(gw->bw)) {
		case PAGE_STATE_SECURE:
			security = "Secure connection";
			break;
		case PAGE_STATE_SECURE_OVERRIDE:
			security = "Certificate exception";
			break;
		case PAGE_STATE_SECURE_ISSUES:
			security = "Mixed content";
			break;
		case PAGE_STATE_INSECURE:
			security = "Unencrypted connection";
			break;
		case PAGE_STATE_LOCAL:
		case PAGE_STATE_INTERNAL:
			security = "Local page";
			break;
		default:
			security = "Unknown";
			break;
		}
		fbtk_set_text(gw->info_title,
				(title != NULL) ? title : "(no title)");
		fbtk_set_text(gw->info_url, address);
		fbtk_set_text(gw->info_security, security);
		fb_menu_show(gw, false);
	}
	fb_3ds_show_panel(gw, gw->info_window, show);
}

static int
fb_search_engine_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}
	if (gw->menu_address_mode) {
		fb_menu_search_mode(gw);
		return 1;
	}
	fb_search_engine = (fb_search_engine + 1) % 3;
	fb_search_engine_save();
	if (gw->search_engine_button != NULL) {
		fbtk_set_text(gw->search_engine_button,
				fb_search_names[fb_search_engine]);
	}
	if (gw->settings_search != NULL) {
		fbtk_set_text(gw->settings_search,
				fb_search_names[fb_search_engine]);
	}
	if (gw->menu != NULL) {
		fbtk_request_redraw(gw->menu);

	}
	return 1;
}

static int
fb_settings_search_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}
	fb_search_engine = (fb_search_engine + 1) % 3;
	fb_search_engine_save();
	fbtk_set_text(gw->settings_search, fb_search_names[fb_search_engine]);
	if (gw->search_engine_button != NULL) {
		fbtk_set_text(gw->search_engine_button,
				fb_search_names[fb_search_engine]);
	}
	return 1;
}

static int
fb_settings_js_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}
	bool enabled = !nsoption_bool(enable_javascript);
	FILE *options = fopen(FB_JAVASCRIPT_FILE, "w");
	bool saved = false;

	if (options != NULL) {
		saved = fputs(enabled ? "1\n" : "0\n", options) >= 0;
		if (fclose(options) != 0)
			saved = false;
	}
	nsoption_set_bool(enable_javascript, enabled);
	fbtk_set_text(gw->settings_js, enabled ? "JavaScript: On" : "JavaScript: Off");
	fbtk_set_text(gw->settings_status, saved ? "Applies when a page is loaded" :
			"Reload to apply. Could not save.");
	gw->settings_help_topic = 3;
	fbtk_request_redraw(gw->settings_help);
	return 1;
}

static int
fb_settings_images_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}
	nsoption_set_bool(suppress_images, !nsoption_bool(suppress_images));
	fbtk_set_text(gw->settings_images,
			nsoption_bool(suppress_images) ? "Images: Off" : "Images: On");
	browser_window_reload(gw->bw, true);
	return 1;
}

static int
fb_settings_wrap_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	FILE *options;

	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;
	gw->text_wrap = !gw->text_wrap;
	if (gw->settings_wrap != NULL)
		fbtk_set_text(gw->settings_wrap, gw->text_wrap ?
				"Text wrap: On" : "Text wrap: Off");
	if (gw->menu_wrap_label != NULL)
		fbtk_set_text(gw->menu_wrap_label, gw->text_wrap ?
				"Text wrap: On" : "Text wrap: Off");
	if (gw->menu_wrap_toggle != NULL)
		fbtk_request_redraw(gw->menu_wrap_toggle);
	options = fopen("sdmc:/.netsurf/text_wrap", "w");
	if (options != NULL) {
		fputc(gw->text_wrap ? '1' : '0', options);
		fclose(options);
	}
	fb_3ds_apply_text_wrap(gw);
	return 1;
}

static int
fb_settings_mobile_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	(void)widget;
	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;
	user_agent_set_mobile(!user_agent_is_mobile());
	for (struct gui_window *tab = window_list; tab != NULL; tab = tab->next) {
		if (tab->menu_mobile_label != NULL)
			fbtk_set_text(tab->menu_mobile_label,
					user_agent_is_mobile() ? "Mobile versions: On" :
					"Mobile versions: Off");
		if (tab->menu_mobile_toggle != NULL)
			fbtk_request_redraw(tab->menu_mobile_toggle);
	}
	browser_window_reload(gw->bw, true);
	return 1;
}

static int
fb_settings_hide_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}
	fb_settings_show(gw, false);
	return 1;
}

static int
fb_info_hide_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}
	fb_info_show(gw, false);
	fb_menu_show(gw, true);
	return 1;
}

static int
fb_menu_add_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	fbtk_widget_t *status = gw->menu_visible ? gw->menu_status : gw->bookmark_status;
	struct nsurl *url;
	const char *title;
	const char *address;
	int i;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}

	url = fb_bookmarkable_url(gw);
	if (url == NULL) {
		fbtk_set_text(status, "Open a page first");
		return 1;
	}
	address = nsurl_access(url);
	title = browser_window_get_title(gw->bw);
	if ((title == NULL) || (title[0] == '\0')) {
		title = address;
	}

	for (i = 0; i < fb_bookmark_count; i++) {
		if (strcmp(fb_bookmarks[i].url, address) == 0) {
			break;
		}
	}

	if (i < fb_bookmark_count) {
		snprintf(fb_bookmarks[i].title,
				sizeof(fb_bookmarks[0].title), "%s", title);
		fbtk_set_text(status, "Bookmark updated");
	} else if (fb_bookmark_count < FB_MAX_BOOKMARKS) {
		snprintf(fb_bookmarks[fb_bookmark_count].url,
				sizeof(fb_bookmarks[0].url), "%s", address);
		snprintf(fb_bookmarks[fb_bookmark_count].title,
				sizeof(fb_bookmarks[0].title), "%s", title);
		fb_bookmark_count++;
		fbtk_set_text(status, "Bookmark added");
	} else {
		fbtk_set_text(status, "Bookmark list full");
		return 1;
	}

	fb_bookmarks_save_all();
	fb_bookmarks_load();
	if (gw->menu_visible)
		fb_start_shortcuts_refresh(gw);
	else
		fb_bookmarks_refresh(gw);

	return 1;
}

static int
fb_saved_pages_action_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;
	if (!gw->bookmark_history) {
		if (fb_bookmarkable_url(gw) != NULL)
			return fb_menu_add_click(widget, cbi);
		return 1;
	}
	if (fb_recent_history_count == 0)
		return 1;
	if (!gw->history_clear_pending) {
		gw->history_clear_pending = true;
		fbtk_set_text(gw->bookmark_status, "Tap again to clear");
		fbtk_set_text(widget, "Confirm clear");
	} else {
		urldb_iterate_entries(fb_history_clear_entry);
		urldb_save(FB_HISTORY_FILE);
		fb_saved_pages_select(gw, true);
	}
	return 1;
}

static int
fb_menu_bookmarks_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}
	if (gw->tabs_panel->mapped)
		fb_tabs_show(gw, false);
	fb_ui_sound_play();
	fb_saved_pages_select(gw, false);
	fb_bookmarks_show(gw, true);
	return 1;
}

static int
fb_bookmarks_hide_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}
	fb_bookmarks_show(gw, false);
	return 1;
}

static int
fb_url_move(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	framebuffer_set_cursor(&caret_image);
	return 0;
}

static int
set_ptr_default_move(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	framebuffer_set_cursor(&pointer_image);
	return 0;
}

static int
fb_localhistory_btn_clik(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;

	fb_local_history_present(fbtk, gw->bw);

	return 0;
}


/** Create a toolbar window and populate it with buttons. 
 *
 * The toolbar layout uses a character to define buttons type and position:
 * b - back
 * l - local history
 * f - forward
 * s - stop 
 * r - refresh
 * u - url bar expands to fit remaining space
 * t - throbber/activity indicator
 * c - close the current window
 *
 * The default layout is "blfsrut" there should be no more than a
 * single url bar entry or behaviour will be undefined.
 *
 * @param gw Parent window 
 * @param toolbar_height The height in pixels of the toolbar
 * @param padding The padding in pixels round each element of the toolbar
 * @param frame_col Frame colour.
 * @param toolbar_layout A string defining which buttons and controls
 *                       should be added to the toolbar. May be empty
 *                       string to disable the bar..
 * 
 */
static fbtk_widget_t *
create_toolbar(struct gui_window *gw, 
	       int toolbar_height, 
	       int padding, 
	       colour frame_col,
	       const char *toolbar_layout)
{
	fbtk_widget_t *toolbar;
	fbtk_widget_t *widget;

	int xpos; /* The position of the next widget. */
	int xlhs = 0; /* extent of the left hand side widgets */
	int xdir = 1; /* the direction of movement + or - 1 */
	const char *itmtype; /* type of the next item */

	if (toolbar_layout == NULL) {
		toolbar_layout = NSFB_TOOLBAR_DEFAULT_LAYOUT;
	}

	NSLOG(netsurf, INFO, "Using toolbar layout %s", toolbar_layout);

	itmtype = toolbar_layout;

	/* check for the toolbar being disabled */
	if ((*itmtype == 0) || (*itmtype == 'q')) {
		return NULL;
	}

	toolbar = fbtk_create_window(gw->window, 0, 0, 0, 
				     toolbar_height, 
				     frame_col);

	if (toolbar == NULL) {
		return NULL;
	}

	fbtk_set_handler(toolbar, 
			 FBTK_CBT_POINTERENTER, 
			 set_ptr_default_move, 
			 NULL);


	xpos = padding;

	/* loop proceeds creating widget on the left hand side until
	 * it runs out of layout or encounters a url bar declaration
	 * wherupon it works backwards from the end of the layout
	 * untill the space left is for the url bar
	 */
	while ((itmtype >= toolbar_layout) && 
	       (*itmtype != 0) && 
	       (xdir !=0)) {

		NSLOG(netsurf, INFO, "toolbar adding %c", *itmtype);


		switch (*itmtype) {

		case 'b': /* back */
			widget = fbtk_create_button(toolbar, 
						    (xdir == 1) ? xpos : 
						     xpos - left_arrow.width, 
						    padding, 
						    left_arrow.width, 
						    -padding, 
						    frame_col, 
						    &left_arrow, 
						    fb_leftarrow_click, 
						    gw);
			gw->back = widget; /* keep reference */
			break;

		case 'l': /* local history */
			widget = fbtk_create_button(toolbar,
						    (xdir == 1) ? xpos : 
						     xpos - history_image.width,
						    padding,
						    history_image.width,
						    -padding,
						    frame_col,
						    &history_image,
						    fb_localhistory_btn_clik,
						    gw);
			gw->history = widget;
			break;

		case 'f': /* forward */
			widget = fbtk_create_button(toolbar,
						    (xdir == 1)?xpos : 
						     xpos - right_arrow.width,
						    padding,
						    right_arrow.width,
						    -padding,
						    frame_col,
						    &right_arrow,
						    fb_rightarrow_click,
						    gw);
			gw->forward = widget;
			break;

		case 'c': /* close the current window */
			widget = fbtk_create_button(toolbar,
						    (xdir == 1)?xpos : 
						     xpos - stop_image_g.width,
						    padding,
						    stop_image_g.width,
						    -padding,
						    frame_col,
						    &stop_image_g,
						    fb_close_click,
						    gw->bw);
			gw->close = widget;
			break;

		case 's': /* stop  */
			widget = fbtk_create_button(toolbar,
						    (xdir == 1)?xpos : 
						     xpos - stop_image.width,
						    padding,
						    stop_image.width,
						    -padding,
						    frame_col,
						    &stop_image,
						    fb_stop_click,
						    gw->bw);
			gw->stop = widget;
			break;

		case 'r': /* reload */
			widget = fbtk_create_button(toolbar,
						    (xdir == 1)?xpos : 
						     xpos - reload.width,
						    padding,
						    reload.width,
						    -padding,
						    frame_col,
						    &reload,
						    fb_reload_click,
						    gw->bw);
			gw->reload = widget;
			break;

		case 't': /* throbber/activity indicator */
			widget = fbtk_create_bitmap(toolbar,
						    (xdir == 1)?xpos : 
						     xpos - throbber0.width,
						    padding,
						    throbber0.width,
						    -padding,
						    frame_col, 
						    &throbber0);
			gw->throbber = widget;
			break;


		case 'u': /* url bar*/
			if (xdir == -1) {
				/* met the u going backwards add url
				 * now we know available extent 
				 */ 

				widget = fbtk_create_writable_text(toolbar,
						   xlhs,
						   padding,
						   xpos - xlhs,
						   -padding,
						   FB_COLOUR_WHITE,
						   FB_COLOUR_BLACK,
						   true,
						   fb_url_enter,
						   gw->bw);

				fbtk_set_handler(widget, 
						 FBTK_CBT_POINTERENTER, 
						 fb_url_move, gw->bw);

				gw->url = widget; /* keep reference */

				/* toolbar is complete */
				xdir = 0;
				break;
			}
			/* met url going forwards, note position and
			 * reverse direction 
			 */
			itmtype = toolbar_layout + strlen(toolbar_layout);
			xdir = -1;
			xlhs = xpos;
			xpos = (2 * fbtk_get_width(toolbar));
			widget = toolbar;
			break;

		default:
			widget = NULL;
			xdir = 0;
			NSLOG(netsurf, INFO,
			      "Unknown element %c in toolbar layout",
			      *itmtype);
		        break;

		}

		if (widget != NULL) {
			xpos += (xdir * (fbtk_get_width(widget) + padding));
		}

		NSLOG(netsurf, INFO, "xpos is %d", xpos);

		itmtype += xdir;
	}

	fbtk_set_mapping(toolbar, true);

	return toolbar;
}


/** Resize a toolbar.
 *
 * @param gw Parent window
 * @param toolbar_height The height in pixels of the toolbar
 * @param padding The padding in pixels round each element of the toolbar
 * @param toolbar_layout A string defining which buttons and controls
 *                       should be added to the toolbar. May be empty
 *                       string to disable the bar.
 */
static void
resize_toolbar(struct gui_window *gw,
	       int toolbar_height,
	       int padding,
	       const char *toolbar_layout)
{
	fbtk_widget_t *widget;

	int xpos; /* The position of the next widget. */
	int xlhs = 0; /* extent of the left hand side widgets */
	int xdir = 1; /* the direction of movement + or - 1 */
	const char *itmtype; /* type of the next item */
	int x = 0, y = 0, w = 0, h = 0;

	if (gw->toolbar == NULL) {
		return;
	}

	if (toolbar_layout == NULL) {
		toolbar_layout = NSFB_TOOLBAR_DEFAULT_LAYOUT;
	}

	itmtype = toolbar_layout;

	if (*itmtype == 0) {
		return;
	}

	fbtk_set_pos_and_size(gw->toolbar, 0, 0, 0, toolbar_height);

	xpos = padding;

	/* loop proceeds creating widget on the left hand side until
	 * it runs out of layout or encounters a url bar declaration
	 * wherupon it works backwards from the end of the layout
	 * untill the space left is for the url bar
	 */
	while (itmtype >= toolbar_layout && xdir != 0) {

		switch (*itmtype) {
		case 'b': /* back */
			widget = gw->back;
			x = (xdir == 1) ? xpos : xpos - left_arrow.width;
			y = padding;
			w = left_arrow.width;
			h = -padding;
			break;

		case 'l': /* local history */
			widget = gw->history;
			x = (xdir == 1) ? xpos : xpos - history_image.width;
			y = padding;
			w = history_image.width;
			h = -padding;
			break;

		case 'f': /* forward */
			widget = gw->forward;
			x = (xdir == 1) ? xpos : xpos - right_arrow.width;
			y = padding;
			w = right_arrow.width;
			h = -padding;
			break;

		case 'c': /* close the current window */
			widget = gw->close;
			x = (xdir == 1) ? xpos : xpos - stop_image_g.width;
			y = padding;
			w = stop_image_g.width;
			h = -padding;
			break;

		case 's': /* stop  */
			widget = gw->stop;
			x = (xdir == 1) ? xpos : xpos - stop_image.width;
			y = padding;
			w = stop_image.width;
			h = -padding;
			break;

		case 'r': /* reload */
			widget = gw->reload;
			x = (xdir == 1) ? xpos : xpos - reload.width;
			y = padding;
			w = reload.width;
			h = -padding;
			break;

		case 't': /* throbber/activity indicator */
			widget = gw->throbber;
			x = (xdir == 1) ? xpos : xpos - throbber0.width;
			y = padding;
			w = throbber0.width;
			h = -padding;
			break;


		case 'u': /* url bar*/
			if (xdir == -1) {
				/* met the u going backwards add url
				 * now we know available extent
				 */
				widget = gw->url;
				x = xlhs;
				y = padding;
				w = xpos - xlhs;
				h = -padding;

				/* toolbar is complete */
				xdir = 0;
				break;
			}
			/* met url going forwards, note position and
			 * reverse direction
			 */
			itmtype = toolbar_layout + strlen(toolbar_layout);
			xdir = -1;
			xlhs = xpos;
			w = fbtk_get_width(gw->toolbar);
			xpos = 2 * w;
			widget = gw->toolbar;
			break;

		default:
			widget = NULL;
		        break;

		}

		if (widget != NULL) {
			if (widget != gw->toolbar)
				fbtk_set_pos_and_size(widget, x, y, w, h);
			xpos += xdir * (w + padding);
		}

		itmtype += xdir;
	}
}

/** Routine called when "stripped of focus" event occours for browser widget.
 *
 * @param widget The widget reciving "stripped of focus" event.
 * @param cbi The callback parameters.
 * @return The callback result.
 */
static int
fb_browser_window_strip_focus(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	fbtk_set_caret(widget, false, 0, 0, 0, NULL);

	return 0;
}

static void
create_browser_widget_at(struct gui_window *gw, int x, int y, int width, int height)
{
	struct browser_widget_s *browser_widget;
	browser_widget = calloc(1, sizeof(struct browser_widget_s));

	gw->browser = fbtk_create_user(gw->window, x, y, width, height,
			browser_widget);

	fbtk_set_handler(gw->browser, FBTK_CBT_REDRAW, fb_browser_window_redraw, gw);
	fbtk_set_handler(gw->browser, FBTK_CBT_DESTROY, fb_browser_window_destroy, gw);
	fbtk_set_handler(gw->browser, FBTK_CBT_INPUT, fb_browser_window_input, gw);
	fbtk_set_handler(gw->browser, FBTK_CBT_CLICK, fb_browser_window_click, gw);
	fbtk_set_handler(gw->browser, FBTK_CBT_STRIP_FOCUS, fb_browser_window_strip_focus, gw);
	fbtk_set_handler(gw->browser, FBTK_CBT_POINTERMOVE, fb_browser_window_move, gw);
}

static void
create_browser_widget(struct gui_window *gw, int toolbar_height, int furniture_width)
{
	create_browser_widget_at(gw, 0, toolbar_height,
			-furniture_width, -furniture_width);
}

static void
resize_browser_widget(struct gui_window *gw, int x, int y,
		int width, int height)
{
	fbtk_set_pos_and_size(gw->browser, x, y, width, height);
	browser_window_schedule_reformat(gw->bw);
}

static int
fb_menu_manual_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}
	if (fb_open_url(gw, "file:///romfs:/manual.html"))
		fb_menu_show(gw, false);
	return 1;
}

#ifdef __3DS__
static void
fb_3ds_status_update(void *pw)
{
	struct gui_window *gw = pw;
	char label[32] = "";
	static const char *const days[] = {
		"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"
	};
	time_t now = time(NULL);
	struct tm *local = localtime(&now);
	int wifi = min(osGetWifiStrength(), 3);
	bool connected = wifi > 0;
	u32 status;
	u8 level;
	int battery = -1;

	if (local != NULL) {
		snprintf(label, sizeof(label), "%02d/%02d (%s) %02d:%02d",
				local->tm_mday, local->tm_mon + 1,
				days[local->tm_wday], local->tm_hour,
				local->tm_min);
	}
	fbtk_set_text(gw->clock, label);

	if (R_SUCCEEDED(acInit())) {
		if (R_SUCCEEDED(ACU_GetStatus(&status)))
			connected = status == 3;
		acExit();
	}
	if (connected != gw->network_connected) {
		gw->network_connected = connected;
		fbtk_request_redraw(gw->connection_label);
	}
	if (!connected)
		wifi = 0;

	if (R_SUCCEEDED(ptmuInit())) {
		if (R_SUCCEEDED(PTMU_GetBatteryLevel(&level)))
			battery = min(level, 5);
		ptmuExit();
	}
	if (wifi != gw->wifi_level || battery != gw->battery_level) {
		gw->wifi_level = wifi;
		gw->battery_level = battery;
		fbtk_request_redraw(gw->signal_bars);
		fbtk_request_redraw(gw->status_indicators);
	}
	framebuffer_schedule(5000, fb_3ds_status_update, gw);
}

static int
fb_3ds_signal_bars_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	nsfb_t *nsfb = fbtk_get_nsfb(widget);
	nsfb_bbox_t area, bar;
	int i;

	fbtk_get_bbox(widget, &area);
	nsfb_claim(nsfb, &area);
	nsfb_plot_rectangle_fill(nsfb, &area, FB_3DS_STATUS_BG);
	for (i = 0; i < 3; i++) {
		int height = 7 + i * 4;

		bar = (nsfb_bbox_t) { area.x0 + 2 + i * 6,
				area.y1 - 2 - height,
				area.x0 + 6 + i * 6, area.y1 - 2 };
		nsfb_plot_rectangle_fill(nsfb, &bar,
				i < gw->wifi_level ? FB_3DS_STATUS_BLUE :
				FB_3DS_STATUS_DIVIDER);
	}
	nsfb_update(nsfb, &area);
	return 0;
}

static int
fb_3ds_connection_label_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t area;
	struct rect text;
	colour bg = gw->network_connected ? FB_3DS_ACCENT_LIGHT :
			FB_3DS_TOOLBAR_BG;
	const char *label = gw->network_connected ? "Internet" : "Offline";

	fbtk_get_bbox(widget, &area);
	nsfb_claim(surface, &area);
	nsfb_plot_set_clip(surface, &area);
	nsfb_plot_rectangle_fill(surface, &area, FB_3DS_STATUS_BG);
	fb_fill_round_rect(surface, area.x0, area.y0,
			area.x1 - area.x0, area.y1 - area.y0, 4, bg);
	text = (struct rect) { area.x0 + 5, area.y0, area.x1 - 5, area.y1 };
	fb_controls_label(&text, area.y0 + 13, 12, FB_3DS_MENU_TEXT, label, true);
	nsfb_plot_set_clip(surface, &area);
	nsfb_update(surface, &area);
	return 0;
}

static int
fb_3ds_loading_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t area;

	fbtk_get_bbox(widget, &area);
	nsfb_claim(surface, &area);
	nsfb_plot_rectangle_fill(surface, &area, FB_3DS_STATUS_DIVIDER);
	if (gw->throbber_index >= 0) {
		const int segment = 92;
		int offset = (area.x1 - area.x0 - segment) * gw->throbber_index / 7;
		nsfb_bbox_t light = { area.x0 + offset, area.y0,
				area.x0 + offset + segment, area.y1 };

		nsfb_plot_rectangle_fill(surface, &light, FB_3DS_STATUS_BLUE);
	}
	nsfb_update(surface, &area);
	return 0;
}

static int
fb_3ds_status_indicators(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	nsfb_t *nsfb = fbtk_get_nsfb(widget);
	nsfb_bbox_t area, shape;
	int x, y;

	fbtk_get_bbox(widget, &area);
	nsfb_claim(nsfb, &area);
	nsfb_plot_rectangle_fill(nsfb, &area, FB_3DS_STATUS_BG);
	x = area.x0;
	y = area.y0;

	shape = (nsfb_bbox_t) { x + 22, y + 7, x + 24, y + 12 };
	nsfb_plot_rectangle_fill(nsfb, &shape, FB_3DS_STATUS_PRIMARY);
	fb_fill_round_rect(nsfb, x + 1, y + 3, 21, 13, 3, FB_3DS_STATUS_PRIMARY);
	fb_fill_round_rect(nsfb, x + 2, y + 4, 19, 11, 2, 0xfff4f0ec);
	if (gw->battery_level > 0) {
		shape = (nsfb_bbox_t) { x + 4, y + 6,
				x + 4 + gw->battery_level * 3, y + 13 };
		nsfb_plot_rectangle_fill(nsfb, &shape, 0xff5891cb);
		shape.y1 = shape.y0 + 2;
		nsfb_plot_rectangle_fill(nsfb, &shape, 0xff82b5e5);
	}
	nsfb_update(nsfb, &area);
	return 0;
}

struct fb_history_side {
	const struct history_entry *entries[2];
	int count;
};

static bool
fb_history_capture(const struct browser_window *bw, int x0, int y0,
		int x1, int y1, const struct history_entry *entry, void *pw)
{
	struct fb_history_side *side = pw;

	side->entries[side->count++] = entry;
	return side->count < 2;
}

static int
fb_history_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	struct fb_history_side before = { 0 }, after = { 0 };
	const struct history_entry *entries[5];
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t bounds, tile, mark;
	struct rect label;
	const struct redraw_context ctx = {
		.interactive = true,
		.background_images = true,
		.plot = &fb_plotters,
	};
	int i;

	browser_window_history_enumerate_back(gw->bw, fb_history_capture, &before);
	browser_window_history_enumerate_forward(gw->bw, fb_history_capture, &after);
	entries[0] = before.entries[1];
	entries[1] = before.entries[0];
	entries[2] = browser_window_history_get_current(gw->bw);
	entries[3] = after.entries[0];
	entries[4] = after.entries[1];
	fbtk_get_bbox(widget, &bounds);
	nsfb_claim(surface, &bounds);
	nsfb_plot_rectangle_fill(surface, &bounds, FB_3DS_STATUS_BG);
	for (i = 0; i < 5; i++) {
		int x = bounds.x0 + 5 + i * 79;
		int y = bounds.y0 + 4;
		const char *title;
		struct bitmap *thumb;
		colour face = i == 2 ? FB_3DS_MENU_BUTTON : FB_3DS_TOOL_FACE;

		if (entries[i] == NULL)
			continue;
		nsfb_plot_set_clip(surface, &bounds);
		tile = (nsfb_bbox_t) { x, y, x + 75, y + 32 };
		nsfb_plot_rectangle_fill(surface, &tile, face);
		thumb = browser_window_history_entry_get_thumbnail(entries[i]);
		if (thumb != NULL) {
			ctx.plot->bitmap(&ctx, thumb, x + 5, y + 3, 17, 12,
					face, BITMAPF_NONE);
		} else {
			mark = (nsfb_bbox_t) { x + 5, y + 6, x + 13, y + 14 };
			nsfb_plot_rectangle(surface, &mark, 1,
					i == 2 ? FB_3DS_STATUS_BG : FB_3DS_ACCENT,
					false, false);
		}
		title = browser_window_history_entry_get_title(entries[i]);
		label = (struct rect) { x + 4, y + 17, x + 71, y + 31 };
		if (title == NULL || strcmp(title, "about:blank") == 0)
			title = "New page";
		fb_controls_label(&label, y + 28, 12,
				i == 2 ? FB_3DS_MENU_TEXT : FB_3DS_STATUS_PRIMARY,
				title, false);
	}
	nsfb_update(surface, &bounds);
	return 0;
}

static void
fb_history_hide(void *pw)
{
	struct gui_window *gw = pw;

	if (gw->history_strip->mapped)
		fbtk_set_mapping(gw->history_strip, false);
}

static void
fb_history_show(struct gui_window *gw)
{
	fbtk_set_mapping(gw->history_strip, true);
	framebuffer_schedule(1700, fb_history_hide, gw);
}

static void
fb_minimap_hide(void *pw)
{
	struct gui_window *gw = pw;

	if (gw->minimap != NULL && gw->minimap->mapped)
		fbtk_set_mapping(gw->minimap, false);
}

static void
fb_minimap_show(struct gui_window *gw)
{
	int width, height;

	if (fb_3ds_overlay_visible(gw) ||
	    browser_window_get_extents(gw->bw, true, &width, &height) != NSERROR_OK)
		return;
	if (width <= fbtk_get_width(gw->browser) &&
	    height <= fbtk_get_height(gw->browser)) {
		fb_minimap_hide(gw);
		return;
	}
	if (!gw->minimap->mapped)
		fbtk_set_mapping(gw->minimap, true);
	else
		fbtk_request_redraw(gw->minimap);
	framebuffer_schedule(1050, fb_minimap_hide, gw);
}

static int
fb_minimap_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	struct browser_widget_s *browser = fbtk_get_userpw(gw->browser);
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t bounds, map, visible;
	int cw, ch, mw, mh;
	int vw = fbtk_get_width(gw->browser);
	int vh = fbtk_get_height(gw->browser);
	int sx = browser->scrollx;
	int sy = browser->scrolly;
	float scale;

	if (browser_window_get_extents(gw->bw, true, &cw, &ch) != NSERROR_OK ||
	    cw <= 0 || ch <= 0)
		return 0;
	fbtk_get_bbox(widget, &bounds);
	scale = min((float)(bounds.x1 - bounds.x0 - 8) / cw,
			(float)(bounds.y1 - bounds.y0 - 8) / ch);
	mw = max(5, (int)(cw * scale));
	mh = max(5, (int)(ch * scale));
	map = (nsfb_bbox_t) { bounds.x1 - mw - 4, bounds.y0 + 4,
			bounds.x1 - 4, bounds.y0 + 4 + mh };
	visible = (nsfb_bbox_t) {
		map.x0 + (int)((int64_t)max(sx, 0) * mw / cw),
		map.y0 + (int)((int64_t)max(sy, 0) * mh / ch),
		map.x0 + (int)((int64_t)min(sx + vw, cw) * mw / cw),
		map.y0 + (int)((int64_t)min(sy + vh, ch) * mh / ch)
	};
	visible.x1 = min(map.x1, max(visible.x1, visible.x0 + 2));
	visible.y1 = min(map.y1, max(visible.y1, visible.y0 + 2));
	nsfb_claim(surface, &bounds);
	nsfb_plot_set_clip(surface, &bounds);
	nsfb_plot_rectangle_fill(surface, &bounds, FB_3DS_STATUS_BG);
	nsfb_plot_rectangle_fill(surface, &map, FB_3DS_TOOL_EDGE);
	nsfb_plot_rectangle_fill(surface, &visible, FB_3DS_ACCENT);
	nsfb_update(surface, &bounds);
	return 0;
}

static int
fb_3ds_security_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	browser_window_page_info_state state =
			browser_window_get_page_info_state(gw->bw);
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t box, shape;
	int x, y;

	fbtk_get_bbox(widget, &box);
	nsfb_claim(surface, &box);
	nsfb_plot_rectangle_fill(surface, &box, FB_3DS_STATUS_BG);
	x = box.x0;
	y = box.y0;
	if (state == PAGE_STATE_SECURE || state == PAGE_STATE_SECURE_OVERRIDE ||
	    state == PAGE_STATE_SECURE_ISSUES) {
		colour ink = state == PAGE_STATE_SECURE ?
				FB_3DS_STATUS_PRIMARY : 0xFF70C4FF;
		shape = (nsfb_bbox_t) { x + 4, y + 4, x + 10, y + 12 };
		nsfb_plot_rectangle(surface, &shape, 1, ink, false, false);
		shape = (nsfb_bbox_t) { x + 2, y + 10, x + 12, y + 18 };
		nsfb_plot_rectangle_fill(surface, &shape, ink);
		shape = (nsfb_bbox_t) { x + 6, y + 12, x + 8, y + 16 };
		nsfb_plot_rectangle_fill(surface, &shape, FB_3DS_STATUS_BG);
		if (state != PAGE_STATE_SECURE) {
			shape = (nsfb_bbox_t) { x + 11, y + 15, x + 14, y + 18 };
			nsfb_plot_rectangle_fill(surface, &shape, 0xFF588BFF);
		}
	}
	nsfb_update(surface, &box);
	return 0;
}

static void
create_3ds_status_strip(struct gui_window *gw)
{
	fbtk_widget_t *strip = fbtk_create_window(gw->window, 0, 0,
			FB_3DS_TOP_WIDTH, FB_3DS_STATUS_HEIGHT, FB_3DS_STATUS_BG);

	fbtk_set_mapping(strip, true);
	gw->loading_strip = fbtk_create_user(strip, 0, FB_3DS_STATUS_HEIGHT - 2,
			FB_3DS_TOP_WIDTH, 2, NULL);
	fbtk_set_handler(gw->loading_strip, FBTK_CBT_REDRAW,
			fb_3ds_loading_redraw, gw);

	gw->signal_bars = fbtk_create_user(strip, 4, 2, 20, 20, NULL);
	fbtk_set_handler(gw->signal_bars, FBTK_CBT_REDRAW,
			fb_3ds_signal_bars_redraw, gw);

	gw->connection_label = fbtk_create_user(strip, 28, 3, 77, 17, NULL);
	fbtk_set_handler(gw->connection_label, FBTK_CBT_REDRAW,
			fb_3ds_connection_label_redraw, gw);
	gw->network_connected = false;

	/* Reload lives in the bottom URL bar, matching the official layout. */
	gw->security_badge = fbtk_create_user(strip, 0, 0, 1, 1, NULL);
	fbtk_set_handler(gw->security_badge, FBTK_CBT_REDRAW,
			fb_3ds_security_redraw, gw);
	fbtk_set_mapping(gw->security_badge, false);

	gw->clock = fbtk_create_text(strip, 221, 2, 149, 21,
			FB_3DS_STATUS_BG, FB_3DS_STATUS_PRIMARY, false);
	gw->status_indicators = fbtk_create_user(strip, 373, 2, 24, 20, NULL);
	fbtk_set_handler(gw->status_indicators, FBTK_CBT_REDRAW,
			fb_3ds_status_indicators, gw);
}

static void
fb_fill_round_rect(nsfb_t *surface, int x, int y, int width, int height,
		int radius, colour fill)
{
	nsfb_bbox_t box;

	if (radius < 1)
		radius = 1;
	box = (nsfb_bbox_t) { x + radius, y, x + width - radius, y + height };
	nsfb_plot_rectangle_fill(surface, &box, fill);
	box = (nsfb_bbox_t) { x, y + radius, x + width, y + height - radius };
	nsfb_plot_rectangle_fill(surface, &box, fill);
	box = (nsfb_bbox_t) { x, y, x + 2 * radius, y + 2 * radius };
	nsfb_plot_ellipse_fill(surface, &box, fill);
	box = (nsfb_bbox_t) { x + width - 2 * radius, y,
			x + width, y + 2 * radius };
	nsfb_plot_ellipse_fill(surface, &box, fill);
	box = (nsfb_bbox_t) { x, y + height - 2 * radius,
			x + 2 * radius, y + height };
	nsfb_plot_ellipse_fill(surface, &box, fill);
	box = (nsfb_bbox_t) { x + width - 2 * radius,
			y + height - 2 * radius, x + width, y + height };
	nsfb_plot_ellipse_fill(surface, &box, fill);
}

static int
fb_3ds_url_bar_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t bounds, box;
	const int width = FB_3DS_TOUCH_WIDTH - 8;
	const int height = 28;
	int left, top, reload_x;

	(void)cbi;
	fbtk_get_bbox(widget, &bounds);
	left = bounds.x0 + 4;
	top = bounds.y0 + 4;
	reload_x = left + width - 46;
	nsfb_claim(surface, &bounds);
	nsfb_plot_set_clip(surface, &bounds);
	nsfb_plot_rectangle_fill(surface, &bounds, FB_COLOUR_WHITE);

	/* Rounded address field with a separate grey reload cell. */
	fb_fill_round_rect(surface, left, top, width, height, 5, 0xFFC8C8C8);
	fb_fill_round_rect(surface, left + 1, top + 1, width - 2, height - 2,
			4, FB_COLOUR_WHITE);
	nsfb_plot_rectangle_fill(surface,
			&(nsfb_bbox_t) { reload_x, top + 1,
					left + width - 1, top + height - 1 },
			FB_3DS_TOOLBAR_BG);
	/* round only the right edge of the reload cell */
	fb_fill_round_rect(surface, left + width - 10, top + 1, 9,
			height - 2, 4, FB_3DS_TOOLBAR_BG);
	box = (nsfb_bbox_t) { reload_x, top + 2, reload_x + 1,
			top + height - 2 };
	nsfb_plot_rectangle_fill(surface, &box, 0xFFB0B0B0);

	/* Divider below the bar. */
	nsfb_plot_rectangle_fill(surface,
			&(nsfb_bbox_t) { bounds.x0, bounds.y1 - 2,
					bounds.x1, bounds.y1 - 1 },
			0xFFD0D0D0);
	nsfb_update(surface, &bounds);
	return 0;
}

static void
fb_3ds_url_display(struct gui_window *gw, const char *address)
{
	const char *text = address;

	if (gw == NULL || gw->url_bar_text == NULL)
		return;
	if (text == NULL || text[0] == '\0' ||
	    strcmp(text, "about:blank") == 0) {
		fbtk_set_text(gw->url_bar_text, "Enter a URL or search term");
		if (gw->url_bar_favicon != NULL)
			fbtk_set_mapping(gw->url_bar_favicon, false);
		if (gw->url_bar != NULL)
			fbtk_set_mapping(gw->url_bar, true);
		return;
	}
	/* The official browser hides the URL bar on a loaded page. */
	if (gw->url_bar != NULL)
		fbtk_set_mapping(gw->url_bar, false);
	if (gw->url_bar_favicon != NULL)
		fbtk_set_mapping(gw->url_bar_favicon, true);
	if (strncasecmp(text, "http://", 7) == 0)
		text += 7;
	else if (strncasecmp(text, "https://", 8) == 0)
		text += 8;
	fbtk_set_text(gw->url_bar_text, text);
}

static void
create_3ds_url_bar(struct gui_window *gw)
{
	fbtk_widget_t *bar, *target;
	const int reload_x = FB_3DS_TOUCH_WIDTH - 4 - 46;

	bar = fbtk_create_window(gw->window, FB_3DS_TOUCH_X, FB_3DS_URLBAR_Y,
			FB_3DS_TOUCH_WIDTH, FB_3DS_URLBAR_HEIGHT,
			FB_COLOUR_WHITE);
	gw->url_bar = bar;

	target = fbtk_create_user(bar, 0, 0, FB_3DS_TOUCH_WIDTH,
			FB_3DS_URLBAR_HEIGHT, NULL);
	fbtk_set_handler(target, FBTK_CBT_REDRAW, fb_3ds_url_bar_redraw, gw);
	fbtk_set_handler(target, FBTK_CBT_CLICK, fb_menu_url_click, gw);
	fbtk_set_handler(target, FBTK_CBT_POINTERENTER, fb_url_move, gw);

	gw->url_bar_favicon = fbtk_create_bitmap(bar, 7, 10, 16, 16,
			FB_COLOUR_WHITE, &internet);
	fbtk_set_mapping(gw->url_bar_favicon, false);

	gw->url_bar_text = fbtk_create_text(bar, 12, 8, 254, 22,
			FB_COLOUR_WHITE, FB_3DS_MENU_TEXT, false);
	fbtk_set_handler(gw->url_bar_text, FBTK_CBT_CLICK,
			fb_menu_url_click, gw);
	fbtk_set_handler(gw->url_bar_text, FBTK_CBT_POINTERENTER,
			fb_url_move, gw);
	fbtk_set_text(gw->url_bar_text, "Enter a URL or search term");

	target = fbtk_create_fill(bar, reload_x, 4, 46, 28, 0);
	fbtk_set_handler(target, FBTK_CBT_CLICK, fb_reload_stop_click, gw);
	gw->reload = fbtk_create_bitmap(bar, reload_x + 13, 8, 20, 20,
			FB_3DS_TOOLBAR_BG, fb_3ds_chrome_icon(FB_ICON_RELOAD, false));
	fbtk_set_handler(gw->reload, FBTK_CBT_CLICK, fb_reload_stop_click, gw);
	fbtk_set_mapping(bar, true);
}

static void
fb_3ds_key_face(fbtk_widget_t *parent, int x, int y, int width,
		int height, colour face, colour edge, colour highlight,
		fbtk_callback click, void *pw)
{
	fbtk_widget_t *target = fbtk_create_fill(parent, x, y, width, height, edge);

	fbtk_set_handler(target, FBTK_CBT_CLICK, click, pw);
	target = fbtk_create_fill(parent, x + 1, y + 1, width - 2, height - 2, face);
	fbtk_set_handler(target, FBTK_CBT_CLICK, click, pw);
	target = fbtk_create_fill(parent, x + 1, y + 1, width - 2, 1, highlight);
	fbtk_set_handler(target, FBTK_CBT_CLICK, click, pw);
	if (edge == FB_3DS_BUTTON_BORDER) {
		target = fbtk_create_fill(parent, x + 1, y + height - 3,
				width - 2, 2, FB_3DS_KEY_SHADOW);
		fbtk_set_handler(target, FBTK_CBT_CLICK, click, pw);
	}
}

static struct fbtk_bitmap *
fb_3ds_mono_icon(struct fbtk_bitmap *source)
{
	static struct {
		struct fbtk_bitmap *source;
		struct fbtk_bitmap bitmap;
		nsfb_colour_t pixels[32 * 32];
	} icons[5];
	size_t i, p, count = source->width * source->height;

	for (i = 0; i < sizeof(icons) / sizeof(icons[0]); i++) {
		if (icons[i].source == source)
			return &icons[i].bitmap;
		if (icons[i].source != NULL)
			continue;
		if (count > sizeof(icons[i].pixels) / sizeof(icons[i].pixels[0]))
			break;
		icons[i].source = source;
		icons[i].bitmap = *source;
		icons[i].bitmap.pixdata = (uint8_t *)icons[i].pixels;
		for (p = 0; p < count; p++) {
			const uint8_t *rgba = source->pixdata + p * 4;
			unsigned int shade = (rgba[0] * 3 + rgba[1] * 6 +
					rgba[2]) / 22;
			icons[i].pixels[p] = (uint32_t)rgba[3] << 24 |
					(shade + 16) << 16 | (shade + 8) << 8 | shade;
		}
		return &icons[i].bitmap;
	}
	return source;
}

static struct fbtk_bitmap *
fb_3ds_dark_icon(struct fbtk_bitmap *source)
{
	static struct {
		struct fbtk_bitmap *source;
		struct fbtk_bitmap bitmap;
		nsfb_colour_t pixels[32 * 32];
	} icons[10];
	size_t i, p, count = source->width * source->height;

	for (i = 0; i < sizeof(icons) / sizeof(icons[0]); i++) {
		if (icons[i].source == source)
			return &icons[i].bitmap;
		if (icons[i].source != NULL)
			continue;
		if (count > sizeof(icons[i].pixels) / sizeof(icons[i].pixels[0]))
			break;
		icons[i].source = source;
		icons[i].bitmap = *source;
		icons[i].bitmap.pixdata = (uint8_t *)icons[i].pixels;
		for (p = 0; p < count; p++) {
			const uint8_t *rgba = source->pixdata + p * 4;
			unsigned int shade = (rgba[0] * 3 + rgba[1] * 6 +
					rgba[2]) / 22;
			unsigned int grey = 48 + shade / 5;

			icons[i].pixels[p] = (uint32_t)rgba[3] << 24 |
					grey << 16 | grey << 8 | grey;
		}
		return &icons[i].bitmap;
	}
	return source;
}

static fbtk_widget_t *
fb_3ds_icon_button(fbtk_widget_t *toolbar, int x, int width,
		struct fbtk_bitmap *bitmap, fbtk_callback click, void *pw)
{
	const int icon_width = 20;
	const int icon_height = 20;
	fbtk_widget_t *hit = fbtk_create_fill(toolbar, x, 1, width,
			FB_3DS_TOOLBAR_HEIGHT - 1, 0);

	fbtk_set_handler(hit, FBTK_CBT_CLICK, click, pw);
	return fbtk_create_button(toolbar,
			x + (width - icon_width) / 2,
			(FB_3DS_TOOLBAR_HEIGHT - icon_height) / 2,
			icon_width, icon_height,
			FB_3DS_TOOLBAR_BG, bitmap, click, pw);
}

static void
create_3ds_hidden_widgets(struct gui_window *gw)
{
	/* The shared frontend still updates these off-screen widgets. */
	gw->url = fbtk_create_text(gw->window, 0, 0, 1, 1,
			FB_3DS_STATUS_BG, FB_COLOUR_BLACK, false);
	fbtk_set_text(gw->url, "");
	fbtk_set_mapping(gw->url, false);
	gw->throbber = fbtk_create_bitmap(gw->window, 0, 0, 1, 1,
			FB_3DS_STATUS_BG, &throbber0);
	fbtk_set_mapping(gw->throbber, false);
}

static int
fb_tabs_toggle_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;
	fb_ui_sound_play();
	fb_tabs_show(gw, !gw->tabs_panel->mapped);
	return 1;
}

static void
create_3ds_toolbar(struct gui_window *gw)
{
	fbtk_widget_t *toolbar;

	toolbar = fbtk_create_window(gw->window, FB_3DS_TOUCH_X,
			FB_3DS_TOOLBAR_Y, FB_3DS_TOUCH_WIDTH, FB_3DS_TOOLBAR_HEIGHT,
			FB_3DS_TOOLBAR_BG);
	gw->toolbar = toolbar;
	fbtk_set_mapping(toolbar, true);
	fbtk_create_fill(toolbar, 0, 0, FB_3DS_TOUCH_WIDTH, 1,
			FB_3DS_BUTTON_BORDER);
	fbtk_create_fill(toolbar, 0, 1, FB_3DS_TOUCH_WIDTH, 1, FB_COLOUR_WHITE);
	/* Keep the toolbar cells distinct without narrowing their touch areas. */
	fbtk_create_fill(toolbar, 45, 3, 1, 22, 0xFFE0E0E0);
	fbtk_create_fill(toolbar, 91, 3, 1, 22, 0xFFE0E0E0);
	fbtk_create_fill(toolbar, 137, 3, 1, 22, 0xFFE0E0E0);
	fbtk_create_fill(toolbar, 183, 3, 1, 22, 0xFFE0E0E0);
	fbtk_create_fill(toolbar, 229, 3, 1, 22, 0xFFE0E0E0);
	fbtk_create_fill(toolbar, 275, 3, 1, 22, 0xFFE0E0E0);

	fb_3ds_icon_button(toolbar, 0, 45, fb_3ds_chrome_icon(FB_ICON_BOOKMARK, true),
			fb_menu_bookmarks_click, gw);
	gw->back = fb_3ds_icon_button(toolbar, 45, 46,
			fb_3ds_chrome_icon(FB_ICON_BACK, false), fb_leftarrow_click, gw);
	gw->forward = fb_3ds_icon_button(toolbar, 91, 46,
			fb_3ds_chrome_icon(FB_ICON_FORWARD, false), fb_rightarrow_click, gw);
	gw->zoom_out = fb_3ds_icon_button(toolbar, 137, 46,
			fb_3ds_chrome_icon(FB_ICON_ZOOM_OUT, false), fb_zoom_out_click, gw);
	gw->zoom_in = fb_3ds_icon_button(toolbar, 183, 46,
			fb_3ds_chrome_icon(FB_ICON_ZOOM_IN, false), fb_zoom_in_click, gw);
	fb_3ds_icon_button(toolbar, 229, 46,
			fb_3ds_chrome_icon(FB_ICON_TABS, true), fb_tabs_toggle_click, gw);
	fb_3ds_icon_button(toolbar, 275, 45,
			fb_3ds_chrome_icon(FB_ICON_MENU, true), fb_menu_click, gw);
}

static void
fb_3ds_menu_button(fbtk_widget_t *menu, int x, int y, int width, int height,
		struct fbtk_bitmap *icon, const char *label, bool utility,
		fbtk_callback click, struct gui_window *gw)
{
	colour face = utility ? FB_3DS_TOOL_FACE : FB_3DS_MENU_BG;
	colour edge = utility ? FB_3DS_STATUS_BG : FB_3DS_MENU_BG;
	colour ink = utility ? FB_3DS_STATUS_PRIMARY : FB_3DS_MENU_TEXT;
	int text_x = x + (utility && icon == NULL ? 10 : 34);
	fbtk_widget_t *widget;

	fb_3ds_key_face(menu, x, y, width, height, face, edge,
			utility ? FB_3DS_TOOL_EDGE : FB_3DS_MENU_BG, click, gw);
	if (icon != NULL) {
		int source_size = max(icon->width, icon->height);
		int icon_size = min(source_size, min(21, height - 6));
		int icon_width = icon->width * icon_size / source_size;
		int icon_height = icon->height * icon_size / source_size;

		widget = fbtk_create_bitmap(menu, x + 8 + (22 - icon_width) / 2,
				y + (height - icon_height) / 2,
				icon_width, icon_height, face, icon);
		fbtk_set_handler(widget, FBTK_CBT_CLICK, click, gw);
	}

	widget = fbtk_create_text(menu, text_x, y + (height - 18) / 2,
			x + width - text_x - 3, 18, face, ink, false);
	fbtk_set_text(widget, label);
	fbtk_set_handler(widget, FBTK_CBT_CLICK, click, gw);
}

static int
fb_3ds_menu_toggle_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t bounds, pill, knob;
	bool on;

	fbtk_get_bbox(widget, &bounds);
	on = (widget == gw->menu_wrap_toggle) ? gw->text_wrap :
			user_agent_is_mobile();
	nsfb_claim(surface, &bounds);
	nsfb_plot_rectangle_fill(surface, &bounds, FB_3DS_MENU_BG);
	pill = (nsfb_bbox_t) { bounds.x0, bounds.y0 + 3,
			bounds.x1, bounds.y1 - 3 };
	nsfb_plot_ellipse_fill(surface, &pill,
			on ? FB_3DS_ACCENT : 0xFFB8B8B8);
	nsfb_plot_rectangle_fill(surface,
			&(nsfb_bbox_t) { bounds.x0 + 8, bounds.y0 + 3,
					bounds.x1 - 8, bounds.y1 - 3 },
			on ? FB_3DS_ACCENT : 0xFFB8B8B8);
	knob = (nsfb_bbox_t) { on ? bounds.x1 - 14 : bounds.x0 + 2,
			bounds.y0 + 2,
			on ? bounds.x1 - 2 : bounds.x0 + 14,
			bounds.y1 - 2 };
	nsfb_plot_ellipse_fill(surface, &knob, FB_COLOUR_WHITE);
	nsfb_update(surface, &bounds);
	return 0;
}

static int
fb_3ds_menu_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t bounds;

	(void)cbi;
	fbtk_get_bbox(widget, &bounds);
	nsfb_claim(surface, &bounds);
	fb_fill_round_rect(surface, bounds.x0, bounds.y0,
			bounds.x1 - bounds.x0, bounds.y1 - bounds.y0, 6,
			FB_3DS_BUTTON_BORDER);
	fb_fill_round_rect(surface, bounds.x0 + 1, bounds.y0 + 1,
			bounds.x1 - bounds.x0 - 2, bounds.y1 - bounds.y0 - 2, 5,
			FB_3DS_MENU_BG);
	nsfb_update(surface, &bounds);
	return 0;
}

static void
create_3ds_menu(struct gui_window *gw)
{
	fbtk_widget_t *menu, *address, *actions;
	int y;

	menu = fbtk_create_window(gw->window, FB_3DS_TOUCH_X,
			FB_3DS_TOOLBAR_Y - FB_ACTION_HEIGHT,
			FB_ACTION_ADDRESS_WIDTH, FB_ACTION_HEIGHT, FB_3DS_MENU_BG);
	gw->menu = menu;
	fbtk_set_handler(menu, FBTK_CBT_REDRAW, fb_3ds_menu_redraw, NULL);

	address = fbtk_create_window(menu, 2, 2, FB_ACTION_ADDRESS_WIDTH - 4,
			FB_ACTION_ADDRESS_HEIGHT - 2, FB_3DS_MENU_HEADER);
	gw->menu_address_bar = address;
	fbtk_create_fill(address, 0, FB_ACTION_ADDRESS_HEIGHT - 3,
			0, 1, FB_3DS_BUTTON_BORDER);
	fb_3ds_key_face(address, 6, 7, 62, 28, FB_3DS_BUTTON_BG,
			FB_3DS_BUTTON_BORDER, FB_COLOUR_WHITE,
			fb_search_engine_click, gw);
	gw->search_engine_button = fbtk_create_text(address, 9, 12, 56, 18,
			FB_3DS_BUTTON_BG, FB_3DS_MENU_TEXT, false);
	fbtk_set_handler(gw->search_engine_button, FBTK_CBT_CLICK,
			fb_search_engine_click, gw);
	fbtk_set_text(gw->search_engine_button, fb_search_names[fb_search_engine]);
	gw->menu_url = fbtk_create_writable_text(address, 72, 7,
			FB_ACTION_ADDRESS_WIDTH - 78, 28,
			FB_COLOUR_WHITE, FB_3DS_MENU_TEXT, true, fb_menu_url_enter, gw);
	fbtk_set_text_hint(gw->menu_url, "Enter a URL or search term");
	fbtk_set_handler(gw->menu_url, FBTK_CBT_POINTERENTER, fb_url_move, gw);

	actions = fbtk_create_window(menu, 2, FB_ACTION_ADDRESS_HEIGHT,
			FB_ACTION_ADDRESS_WIDTH - 4,
			FB_ACTION_HEIGHT - FB_ACTION_ADDRESS_HEIGHT - 2, 0);
	gw->menu_actions = actions;
	fbtk_set_mapping(actions, true);

	y = 2;
	fb_3ds_menu_button(actions, 4, y, FB_ACTION_ADDRESS_WIDTH - 8, 28,
			fb_3ds_dark_icon(&bookmark), "Add to bookmarks", false,
			fb_menu_add_click, gw);
	y += 28;
	fb_3ds_key_face(actions, 4, y, FB_ACTION_ADDRESS_WIDTH - 8, 28,
			FB_3DS_MENU_BG, FB_3DS_MENU_BG, FB_3DS_MENU_BG,
			fb_settings_wrap_click, gw);
	gw->menu_wrap_label = fbtk_create_text(actions, 12, y + 5,
			FB_ACTION_ADDRESS_WIDTH - 72, 18, FB_3DS_MENU_BG,
			FB_3DS_MENU_TEXT, false);
	fbtk_set_text(gw->menu_wrap_label,
			gw->text_wrap ? "Text wrap: On" : "Text wrap: Off");
	fbtk_set_handler(gw->menu_wrap_label, FBTK_CBT_CLICK,
			fb_settings_wrap_click, gw);
	gw->menu_wrap_toggle = fbtk_create_user(actions,
			FB_ACTION_ADDRESS_WIDTH - 50, y + 7, 38, 16, NULL);
	fbtk_set_handler(gw->menu_wrap_toggle, FBTK_CBT_REDRAW,
			fb_3ds_menu_toggle_redraw, gw);
	fbtk_set_handler(gw->menu_wrap_toggle, FBTK_CBT_CLICK,
			fb_settings_wrap_click, gw);
	y += 28;
	fb_3ds_key_face(actions, 4, y, FB_ACTION_ADDRESS_WIDTH - 8, 28,
			FB_3DS_MENU_BG, FB_3DS_MENU_BG, FB_3DS_MENU_BG,
			fb_settings_mobile_click, gw);
	gw->menu_mobile_label = fbtk_create_text(actions, 12, y + 5,
			FB_ACTION_ADDRESS_WIDTH - 72, 18, FB_3DS_MENU_BG,
			FB_3DS_MENU_TEXT, false);
	fbtk_set_text(gw->menu_mobile_label,
			user_agent_is_mobile() ? "Mobile versions: On" :
			"Mobile versions: Off");
	fbtk_set_handler(gw->menu_mobile_label, FBTK_CBT_CLICK,
			fb_settings_mobile_click, gw);
	gw->menu_mobile_toggle = fbtk_create_user(actions,
			FB_ACTION_ADDRESS_WIDTH - 50, y + 7, 38, 16, NULL);
	fbtk_set_handler(gw->menu_mobile_toggle, FBTK_CBT_REDRAW,
			fb_3ds_menu_toggle_redraw, gw);
	fbtk_set_handler(gw->menu_mobile_toggle, FBTK_CBT_CLICK,
			fb_settings_mobile_click, gw);
	y += 28;
	fb_3ds_menu_button(actions, 4, y, FB_ACTION_ADDRESS_WIDTH - 8, 28,
			fb_3ds_dark_icon(&settings), "Settings", false,
			fb_menu_settings_click, gw);
	y += 28;

	gw->menu_status = fbtk_create_text(actions, 8, y,
			FB_ACTION_ADDRESS_WIDTH - 16, 14, FB_3DS_MENU_BG,
			FB_3DS_STATUS_MUTED, false);
	fbtk_set_mapping(menu, false);
}

static void
fb_start_shortcuts_refresh(struct gui_window *gw)
{
	unsigned int scores[FB_START_SHORTCUTS] = { 0 };
	int i, slot;

	for (slot = 0; slot < FB_START_SHORTCUTS; slot++)
		gw->start_bookmarks[slot] = -1;
	for (i = 0; i < fb_bookmark_count; i++) {
		struct nsurl *url;
		unsigned int visits = 0;

		if (nsurl_create(fb_bookmarks[i].url, &url) == NSERROR_OK) {
			const struct url_data *data = urldb_get_url_data(url);

			if (data != NULL)
				visits = data->visits;
			nsurl_unref(url);
		}
		for (slot = 0; slot < FB_START_SHORTCUTS; slot++) {
			if (gw->start_bookmarks[slot] < 0 || visits > scores[slot]) {
				int end = FB_START_SHORTCUTS - 1;

				for (; end > slot; end--) {
					gw->start_bookmarks[end] = gw->start_bookmarks[end - 1];
					scores[end] = scores[end - 1];
				}
				gw->start_bookmarks[slot] = i;
				scores[slot] = visits;
				break;
			}
		}
	}
	fbtk_request_redraw(gw->new_tab_shortcuts);
	if (gw->tabs_panel->mapped)
		fbtk_request_redraw(gw->tabs_panel);
	if (gw->menu_visible)
		fbtk_request_redraw(gw->menu);
}

#define FB_SHORTCUT_HEIGHT 32

static void
fb_start_favicon(nsfb_t *surface, int x, int y, const char *label,
		const nsfb_bbox_t *clip)
{
	struct rect text = { max(x, clip->x0), max(y, clip->y0),
			min(x + 22, clip->x1), min(y + 22, clip->y1) };
	char initial[5] = "?";

	if (label != NULL && label[0] != '\0') {
		size_t len = utf8_next(label, strlen(label), 0);

		if (len < sizeof(initial)) {
			memcpy(initial, label, len);
			initial[len] = '\0';
		}
	}
	fb_fill_round_rect(surface, x, y, 22, 22, 4, FB_3DS_ACCENT_LIGHT);
	if (text.x0 < text.x1 && text.y0 < text.y1)
		fb_controls_text(&text, x + 6, y + 16, 13, FB_3DS_ICON_INK, initial);
}

struct fb_globe_projection {
	int x, y, radius;
	float pitch_sin, pitch_cos, roll_sin, roll_cos;
};

static bool
fb_globe_project(const struct fb_globe_projection *sphere, float lat,
		float lon, int point[2])
{
	float r = cosf(lat);
	float x = r * sinf(lon);
	float y = sinf(lat);
	float z = r * cosf(lon);
	float tilted_y = y * sphere->pitch_cos - z * sphere->pitch_sin;

	point[0] = sphere->x + (int)roundf(sphere->radius *
			(x * sphere->roll_cos - tilted_y * sphere->roll_sin));
	point[1] = sphere->y + (int)roundf(sphere->radius *
			(x * sphere->roll_sin + tilted_y * sphere->roll_cos));
	return y * sphere->pitch_sin + z * sphere->pitch_cos >= 0;
}

/* Project a narrow band on the front of the sphere. The last two points
 * of one quad become the first two points of its neighbour. */
static void
fb_globe_band(nsfb_t *surface, const struct fb_globe_projection *sphere,
		float angle, bool meridian, float half_width, colour ink)
{
	const float pi = 3.14159265f;
	float limit = meridian ? pi / 2.0f : pi;
	int segments = meridian ? 18 : 36;
	int edge[4], quad[8];
	bool previous_visible = false;
	int step;

	for (step = 0; step <= segments; step++) {
		float t = limit * (2.0f * step / segments - 1.0f);
		float lower = angle - half_width;
		float upper = angle + half_width;
		bool lower_visible = fb_globe_project(sphere, meridian ? t : lower,
				meridian ? lower : t, edge);
		bool upper_visible = fb_globe_project(sphere, meridian ? t : upper,
				meridian ? upper : t, edge + 2);
		bool visible = lower_visible || upper_visible;

		if (previous_visible && visible) {
			quad[4] = edge[2];
			quad[5] = edge[3];
			quad[6] = edge[0];
			quad[7] = edge[1];
			nsfb_plot_polygon(surface, quad, 4, ink);
		}
		memcpy(quad, edge, sizeof(edge));
		previous_visible = visible;
	}
}

static void
fb_globe_paint(nsfb_t *surface, int x, int y, int radius, float yaw,
		float roll, colour fill, colour ink)
{
	const float pi = 3.14159265f;
	int rim = max(1, radius / 18);
	float half_width = max(0.036f, 0.75f / radius);
	struct fb_globe_projection sphere = {
		.x = x, .y = y, .radius = radius - rim,
		.pitch_sin = -0.259f, .pitch_cos = 0.966f,
		.roll_sin = sinf(roll), .roll_cos = cosf(roll)
	};
	nsfb_bbox_t disc = { x - radius, y - radius, x + radius, y + radius };
	int i;

	nsfb_plot_ellipse_fill(surface, &disc, ink);
	disc = (nsfb_bbox_t) { x - sphere.radius, y - sphere.radius,
			x + sphere.radius, y + sphere.radius };
	nsfb_plot_ellipse_fill(surface, &disc, fill);
	for (i = -1; i <= 1; i++)
		fb_globe_band(surface, &sphere, i * 0.60f, false, half_width, ink);
	for (i = 0; i < 8; i++)
		fb_globe_band(surface, &sphere, yaw + i * pi / 4.0f, true,
				i == 0 ? half_width * 1.8f : half_width, ink);
}

static void
fb_start_globe(nsfb_t *surface, int x, int y, unsigned int elapsed)
{
	const float turn = 6.28318531f;
	float yaw = turn * (elapsed % FB_3DS_GLOBE_PERIOD_MS) /
			FB_3DS_GLOBE_PERIOD_MS;

	fb_globe_paint(surface, x, y, 104, yaw, -0.34f,
			0xfffbf6ef, 0xffe1c4a5);
}

static int
fb_start_shortcuts_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t bounds;
	struct rect clip;
	int slot;

	fbtk_get_bbox(widget, &bounds);
	nsfb_claim(surface, &bounds);
	nsfb_plot_set_clip(surface, &bounds);
	nsfb_plot_rectangle_fill(surface, &bounds, FB_3DS_MENU_BG);

	fb_start_globe(surface, bounds.x1 - 67, bounds.y0 + 108,
			gw->start_globe_animating ?
			(unsigned int)((osGetTime() - gw->start_globe_started) %
					FB_3DS_GLOBE_PERIOD_MS) : gw->start_globe_phase);

	clip = (struct rect) { bounds.x0 + 24, bounds.y0, bounds.x1 - 18, bounds.y1 };
	if (gw->start_bookmarks[0] < 0) {
		fb_controls_text(&clip, clip.x0, bounds.y0 + 24, 14,
				FB_3DS_STATUS_MUTED,
				"Save a page to add it here.");
	}
	for (slot = 0; slot < FB_START_SHORTCUTS &&
			gw->start_bookmarks[slot] >= 0; slot++) {
		const struct fb_bookmark *bookmark =
				&fb_bookmarks[gw->start_bookmarks[slot]];
		const char *label = bookmark->title[0] != '\0' ?
				bookmark->title : bookmark->url;
		int y = bounds.y0 + slot * FB_SHORTCUT_HEIGHT;
		struct rect label_clip = clip;

		nsfb_plot_set_clip(surface, &bounds);
		fb_start_favicon(surface, clip.x0, y + 4, label, &bounds);
		label_clip.x0 += 30;
		fb_controls_label(&label_clip, y + 22, 14, FB_3DS_MENU_TEXT,
				label, false);
	}
	nsfb_update(surface, &bounds);
	return 0;
}

static void
fb_start_globe_tick(void *pw)
{
	struct gui_window *gw = pw;

	if (!gw->start_globe_animating)
		return;

	fbtk_request_redraw(gw->new_tab_shortcuts);
	framebuffer_schedule(FB_3DS_GLOBE_FRAME_MS, fb_start_globe_tick, gw);
}

static void
fb_start_globe_update(struct gui_window *gw)
{
	bool visible = gw == fb_active_window && gw->start_panel->mapped &&
			!fb_3ds_overlay_visible(gw);

	if (visible == gw->start_globe_animating)
		return;

	gw->start_globe_animating = visible;
	if (visible) {
		gw->start_globe_started = osGetTime() - gw->start_globe_phase;
		fb_start_globe_tick(gw);
	} else {
		gw->start_globe_phase = (osGetTime() - gw->start_globe_started) %
				FB_3DS_GLOBE_PERIOD_MS;
		framebuffer_schedule(-1, fb_start_globe_tick, gw);
	}
}

static int
fb_start_shortcuts_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	int slot = cbi->y / FB_SHORTCUT_HEIGHT;
	int index;

	if (cbi->event->type != NSFB_EVENT_KEY_UP ||
	    cbi->event->value.keycode != NSFB_KEY_MOUSE_1 ||
	    cbi->x < 24 || cbi->y < 0 || slot < 0 ||
	    slot >= FB_START_SHORTCUTS)
		return 0;
	if (fb_3ds_overlay_visible(gw)) {
		fb_tabs_show(gw, false);
		fb_menu_show(gw, false);
		return 1;
	}
	index = gw->start_bookmarks[slot];
	return index >= 0 && fb_open_url(gw, fb_bookmarks[index].url);
}

static void
fb_preview_background(nsfb_t *surface, const nsfb_bbox_t *area, int first_row)
{
	static colour rows[FB_3DS_SCREEN_HEIGHT - FB_3DS_STATUS_HEIGHT];
	nsfb_bbox_t stripe;
	int y;

	if (area->x0 >= area->x1 || area->y0 >= area->y1)
		return;
	if (rows[0] == 0) {
		static const uint8_t threshold[] = { 0, 4, 2, 6, 1, 5, 3, 7 };
		const int height = sizeof(rows) / sizeof(rows[0]);

		/* Mix adjacent shades on scanlines. Match the green channel to
		 * the red and blue steps of the RGB565 display to keep the grey
		 * neutral instead of introducing coloured bands. */
		for (y = 0; y < height; y++) {
			int step = y * 16 / (height - 1);
			colour shade = (28 - (step + threshold[y % 8]) / 8) << 3;

			rows[y] = 0xff000000 | shade << 16 | (shade + 4) << 8 | shade;
		}
	}
	stripe = *area;
	for (y = area->y0; y < area->y1; y++) {
		stripe.y0 = y;
		stripe.y1 = y + 1;
		nsfb_plot_rectangle_fill(surface, &stripe, rows[y - first_row]);
	}
}

static void
fb_preview_badge(nsfb_t *surface, int x, int y)
{
	nsfb_bbox_t shadow = { x - 13, y - 12, x + 13, y + 14 };
	nsfb_bbox_t badge = { x - 13, y - 13, x + 13, y + 13 };

	nsfb_plot_ellipse_fill(surface, &shadow, FB_3DS_BUTTON_BORDER);
	nsfb_plot_ellipse_fill(surface, &badge, FB_COLOUR_WHITE);
	fb_globe_paint(surface, x, y, 8, 0.21f, -0.27f,
			FB_COLOUR_WHITE, FB_3DS_STATUS_BLUE);
}

static void
fb_start_top_draw(struct gui_window *gw, fbtk_widget_t *widget)
{
	nsfb_t *surface;
	nsfb_bbox_t bounds;
	struct rect clip;
	int cx, cy;

	if (gw->start_panel == NULL || !gw->start_panel->mapped)
		return;
	surface = fbtk_get_nsfb(widget);
	if (surface == NULL)
		return;
	bounds = (nsfb_bbox_t) { fbtk_get_absx(widget),
			fbtk_get_absy(widget) + FB_3DS_STATUS_HEIGHT,
			fbtk_get_absx(widget) + fbtk_get_width(widget),
			fbtk_get_absy(widget) + FB_3DS_SCREEN_HEIGHT };
	nsfb_claim(surface, &bounds);
	nsfb_plot_set_clip(surface, &bounds);
	fb_preview_background(surface, &bounds, bounds.y0);
	cx = (bounds.x0 + bounds.x1) / 2;
	cy = bounds.y1 - 36;
	fb_preview_badge(surface, cx, cy);

	clip = (struct rect) { bounds.x0, bounds.y0, bounds.x1, bounds.y1 };
	fb_controls_title(&clip, cx, bounds.y1 - 8, "New page");
	nsfb_update(surface, &bounds);
}

static int
fb_page_top_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	struct browser_widget_s *bwidget = fbtk_get_userpw(gw->browser);
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t bounds, top, left, right;
	struct rect clip;
	const char *title;
	int page_y, page_x0, page_x1, content_w, cx, cy;
	float scale;

	fbtk_get_bbox(widget, &bounds);
	page_y = bounds.y1;
	page_x0 = bounds.x0;
	page_x1 = bounds.x1;
	if (bwidget != NULL) {
		scale = browser_window_get_scale(gw->bw);
		if (scale <= 0.0f)
			scale = 1.0f;
		content_w = (int)ceilf((float)(gw->layout_width > 0 ?
				gw->layout_width : FB_3DS_TOP_WIDTH) * scale);
		page_x0 = fbtk_get_absx(gw->browser) +
				fb_3ds_page_offset_x(gw) - bwidget->scrollx;
		page_x1 = page_x0 + content_w;
		page_y = fbtk_get_absy(gw->browser) + bwidget->origin_y -
				bwidget->scrolly;
	}
	if (page_y < bounds.y0)
		page_y = bounds.y0;
	if (page_y > bounds.y1)
		page_y = bounds.y1;
	if (page_x0 < bounds.x0)
		page_x0 = bounds.x0;
	if (page_x1 > bounds.x1)
		page_x1 = bounds.x1;

	nsfb_claim(surface, &bounds);
	nsfb_plot_set_clip(surface, &bounds);

	/* The chrome only occupies the part of the top screen that the page
	 * column has not reached, plus the margins beside the 320 px column.
	 * It therefore stays still while the page slides over it. */
	top = (nsfb_bbox_t) { bounds.x0, bounds.y0, bounds.x1, page_y };
	fb_preview_background(surface, &top, bounds.y0);
	if (page_y < bounds.y1) {
		left = (nsfb_bbox_t) { bounds.x0, page_y,
				page_x0, bounds.y1 };
		right = (nsfb_bbox_t) { page_x1, page_y,
				bounds.x1, bounds.y1 };
		fb_preview_background(surface, &left, bounds.y0);
		fb_preview_background(surface, &right, bounds.y0);
	}

	if (page_y > bounds.y0) {
		cx = (bounds.x0 + bounds.x1) / 2;
		cy = bounds.y1 - 56;
		clip = (struct rect) { bounds.x0, bounds.y0,
				bounds.x1, page_y };
		nsfb_plot_set_clip(surface, &top);

		if (cy + 14 <= page_y)
			fb_preview_badge(surface, cx, cy);

		title = browser_window_get_title(gw->bw);
		if (title == NULL || title[0] == '\0' || strcmp(title, "about:blank") == 0)
			title = gw->throbber_index >= 0 ? "Loading page" : "New page";
		fb_controls_title(&clip, cx, cy + 29, title);
	}
	if (bwidget != NULL) {
		int content_height;
		int viewport = gw->toolbar_hidden ? FB_3DS_PAGE_HEIGHT :
				FB_3DS_TOOLBAR_Y;

		if (browser_window_get_extents(gw->bw, true, &content_w,
				&content_height) == NSERROR_OK &&
		    content_height + bwidget->origin_y > viewport) {
			int scroll_extent = content_height + bwidget->origin_y;
			nsfb_bbox_t track = { bounds.x1 - 7, bounds.y0 + 4,
					bounds.x1 - 3, bounds.y1 - 4 };
			int track_height = track.y1 - track.y0;
			int thumb_height = max(12, (int)((int64_t)track_height *
					viewport / scroll_extent));
			int scroll_range = scroll_extent - viewport;
			int position = min(bwidget->scrolly, scroll_range);
			nsfb_bbox_t thumb = track;

			thumb.y0 += (int)((int64_t)(track_height - thumb_height) *
					position / scroll_range);
			thumb.y1 = thumb.y0 + thumb_height;
			nsfb_plot_set_clip(surface, &bounds);
			nsfb_plot_rectangle_fill(surface, &track, FB_3DS_ACCENT_LIGHT);
			nsfb_plot_rectangle_fill(surface, &thumb, FB_3DS_ACCENT);
		}
	}
	nsfb_plot_set_clip(surface, NULL);
	nsfb_update(surface, &bounds);
	return 0;
}

static void
fb_page_top_update(struct gui_window *gw)
{
	struct browser_widget_s *bwidget;

	if (gw == NULL || gw->page_top == NULL)
		return;
	bwidget = fbtk_get_userpw(gw->browser);
	if (bwidget == NULL)
		return;
	if (bwidget->origin_y == 240) {
		if (!gw->page_top->mapped) {
			fbtk_set_mapping(gw->page_top, true);
		} else {
			fbtk_request_redraw(gw->page_top);
		}
	} else if (gw->page_top->mapped) {
		fbtk_set_mapping(gw->page_top, false);
	}
}

static void
create_3ds_start_page(struct gui_window *gw)
{
	fbtk_widget_t *panel, *widget;

	panel = fbtk_create_window(gw->window, FB_3DS_TOUCH_X,
			FB_3DS_URLBAR_Y + FB_3DS_URLBAR_HEIGHT,
			FB_3DS_TOUCH_WIDTH,
			FB_3DS_TOOLBAR_Y - FB_3DS_URLBAR_Y - FB_3DS_URLBAR_HEIGHT,
			FB_3DS_MENU_BG);
	gw->start_panel = panel;

	widget = fbtk_create_text(panel, 24, 13, 250, 22, FB_3DS_MENU_BG,
			FB_3DS_ACCENT, false);
	fbtk_set_text(widget, "Frequently visited");

	gw->new_tab_shortcuts = fbtk_create_user(panel, 0, 41,
			FB_3DS_TOUCH_WIDTH, 132, NULL);
	fbtk_set_handler(gw->new_tab_shortcuts, FBTK_CBT_REDRAW,
			fb_start_shortcuts_redraw, gw);
	fbtk_set_handler(gw->new_tab_shortcuts, FBTK_CBT_CLICK,
			fb_start_shortcuts_click, gw);
	fbtk_set_mapping(panel, false);
}

static void
fb_start_page_update(struct gui_window *gw)
{
	struct nsurl *url = browser_window_access_url(gw->bw);
	bool visible = url == NULL ||
			nsurl_compare(url, corestring_nsurl_about_blank, NSURL_COMPLETE);

	if (gw->start_panel->mapped != visible) {
		fbtk_set_mapping(gw->start_panel, visible);
		if (gw->url_bar != NULL)
			fbtk_set_mapping(gw->url_bar, visible);
		fb_browser_force_redraw(gw);
	}
	if (visible) {
		fb_start_shortcuts_refresh(gw);
		if (gw->page_top != NULL)
			fbtk_set_mapping(gw->page_top, false);
	}
	fb_3ds_update_toolbar(gw);
}

static void
fb_3ds_panel_footer(fbtk_widget_t *panel, fbtk_callback close, struct gui_window *gw)
{
	fbtk_widget_t *back;

	fbtk_create_fill(panel, 0, FB_PANEL_FOOTER_Y, FB_3DS_TOUCH_WIDTH,
			FB_3DS_SCREEN_HEIGHT - FB_PANEL_FOOTER_Y, FB_3DS_MENU_BG);
	fbtk_create_fill(panel, 0, FB_PANEL_FOOTER_Y, FB_3DS_TOUCH_WIDTH,
			1, FB_3DS_PANEL_RULE);
	back = fbtk_create_text_button(panel, 12, FB_PANEL_FOOTER_Y + 5, 78, 26,
			FB_3DS_PANEL_BG, FB_3DS_MENU_TEXT, close, gw);
	fbtk_set_text(back, "Back");
}

static int
fb_saved_pages_tab_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	nsfb_t *surface = fbtk_get_nsfb(widget);
	bool history = widget == gw->history_tab;
	bool selected = history == gw->bookmark_history;
	bool pressed = fbtk->u.root.pressed == widget;
	nsfb_bbox_t bounds, underline;
	struct rect hint, label;

	fbtk_get_bbox(widget, &bounds);
	nsfb_claim(surface, &bounds);
	nsfb_plot_set_clip(surface, &bounds);
	nsfb_plot_rectangle_fill(surface, &bounds, FB_3DS_PANEL_BG);
	fb_fill_round_rect(surface, bounds.x0, bounds.y0,
			bounds.x1 - bounds.x0, bounds.y1 - bounds.y0, 4,
			selected || pressed ? FB_3DS_ACCENT_LIGHT : FB_3DS_BUTTON_BG);
	if (selected) {
		underline = (nsfb_bbox_t) { bounds.x0 + 7, bounds.y1 - 2,
				bounds.x1 - 7, bounds.y1 };
		nsfb_plot_rectangle_fill(surface, &underline, FB_3DS_ACCENT);
	}
	fb_fill_round_rect(surface, bounds.x0 + 8, bounds.y0 + 5,
			16, 15, 3, selected ? FB_3DS_ACCENT : FB_3DS_PANEL_BG);
	hint = (struct rect) { bounds.x0 + 8, bounds.y0 + 5,
			bounds.x0 + 24, bounds.y0 + 20 };
	label = (struct rect) { bounds.x0 + 26, bounds.y0 + 1,
			bounds.x1 - 5, bounds.y1 - 2 };
	fb_controls_label(&hint, bounds.y0 + 17, 11,
			selected ? FB_COLOUR_WHITE : FB_3DS_STATUS_MUTED, history ? "R" : "L", true);
	fb_controls_label(&label, bounds.y0 + 17, 14,
			FB_3DS_MENU_TEXT, fbtk_get_text(widget), true);
	nsfb_update(surface, &bounds);
	return 0;
}

static int
fb_saved_pages_caption_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	nsfb_t *surface = fbtk_get_nsfb(widget);
	const char *status = fbtk_get_text(widget);
	char count[36];
	nsfb_bbox_t bounds;
	struct rect text;

	if (gw->bookmark_history)
		snprintf(count, sizeof(count), "%d in history", fb_saved_page_count(gw));
	else
		snprintf(count, sizeof(count), "%d / %d saved", fb_bookmark_count,
				FB_MAX_BOOKMARKS);

	fbtk_get_bbox(widget, &bounds);
	nsfb_claim(surface, &bounds);
	nsfb_plot_set_clip(surface, &bounds);
	nsfb_plot_rectangle_fill(surface, &bounds, FB_3DS_MENU_BG);
	text = (struct rect) { bounds.x0, bounds.y0, bounds.x1, bounds.y1 };
	fb_controls_label(&text, bounds.y1 - 5, 12, FB_3DS_STATUS_MUTED,
			status != NULL && status[0] != '\0' ? status : count, true);
	nsfb_update(surface, &bounds);
	return 0;
}

static int
fb_saved_pages_action_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t bounds;
	struct rect text;

	fbtk_get_bbox(widget, &bounds);
	nsfb_claim(surface, &bounds);
	nsfb_plot_set_clip(surface, &bounds);
	nsfb_plot_rectangle_fill(surface, &bounds, FB_3DS_TOOLBAR_BG);
	fb_fill_round_rect(surface, bounds.x0, bounds.y0,
			bounds.x1 - bounds.x0, bounds.y1 - bounds.y0, 4,
			fbtk->u.root.pressed == widget ? FB_3DS_BUTTON_BORDER : widget->bg);
	text = (struct rect) { bounds.x0 + 5, bounds.y0, bounds.x1 - 5, bounds.y1 };
	fb_controls_label(&text, bounds.y0 + 16, 14, widget->fg, fbtk_get_text(widget), true);
	nsfb_update(surface, &bounds);
	return 0;
}

static void
create_3ds_bookmarks(struct gui_window *gw)
{
	fbtk_widget_t *window, *frame, *footer;

	window = fbtk_create_window(gw->window, FB_3DS_TOUCH_X, FB_3DS_SCREEN_HEIGHT,
			FB_3DS_TOUCH_WIDTH, FB_3DS_SCREEN_HEIGHT, FB_3DS_PANEL_BG);
	gw->bookmarks_window = window;
	gw->bookmark_tab = fbtk_create_text_button(window, 8, 5, 134, 26,
			FB_3DS_BUTTON_BG, FB_3DS_MENU_TEXT, fb_saved_pages_tab_click, gw);
	fbtk_set_text(gw->bookmark_tab, "Bookmarks");
	fbtk_set_handler(gw->bookmark_tab, FBTK_CBT_REDRAW, fb_saved_pages_tab_redraw, gw);
	gw->history_tab = fbtk_create_text_button(window, 178, 5, 134, 26,
			FB_3DS_BUTTON_BG, FB_3DS_MENU_TEXT, fb_saved_pages_tab_click, gw);
	fbtk_set_text(gw->history_tab, "History");
	fbtk_set_handler(gw->history_tab, FBTK_CBT_REDRAW, fb_saved_pages_tab_redraw, gw);

	frame = fbtk_create_window(window, 8, 37, 304, 169, FB_3DS_MENU_BG);
	fbtk_set_handler(frame, FBTK_CBT_REDRAW, fb_3ds_menu_redraw, NULL);
	fbtk_set_mapping(frame, true);
	gw->bookmark_status = fbtk_create_text(frame, 10, 4, FB_BOOKMARK_LIST_WIDTH, 21,
			FB_3DS_MENU_BG, FB_3DS_STATUS_MUTED, false);
	fbtk_set_handler(gw->bookmark_status, FBTK_CBT_REDRAW, fb_saved_pages_caption_redraw, gw);
	fbtk_create_fill(frame, 10, 26, FB_BOOKMARK_LIST_WIDTH - 8, 1, FB_3DS_PANEL_RULE);
	gw->bookmark_list = fbtk_create_user(frame, 10, 27, FB_BOOKMARK_LIST_WIDTH,
			FB_BOOKMARK_LIST_HEIGHT, NULL);
	fbtk_set_handler(gw->bookmark_list, FBTK_CBT_REDRAW, fb_bookmarks_redraw, gw);
	fbtk_set_handler(gw->bookmark_list, FBTK_CBT_CLICK, fb_bookmarks_click, gw);
	fbtk_set_handler(gw->bookmark_list, FBTK_CBT_POINTERMOVE, fb_bookmarks_move, gw);

	footer = fbtk_create_window(window, 0, FB_3DS_TOOLBAR_Y - FB_3DS_SCREEN_HEIGHT,
			FB_3DS_TOUCH_WIDTH, FB_3DS_TOOLBAR_HEIGHT, FB_3DS_TOOLBAR_BG);
	fbtk_set_mapping(footer, true);
	fbtk_create_fill(footer, 0, 0, FB_3DS_TOUCH_WIDTH, 1, FB_3DS_BUTTON_BORDER);
	fbtk_create_fill(footer, 45, 4, 1, 20, FB_3DS_PANEL_RULE);
	fb_3ds_icon_button(footer, 0, 45, fb_3ds_chrome_icon(FB_ICON_BOOKMARK, true),
			fb_bookmarks_hide_click, gw);
	gw->bookmark_action = fbtk_create_text_button(footer, 53, 2, 259, 24,
			FB_3DS_ACCENT_LIGHT, FB_3DS_MENU_TEXT, fb_saved_pages_action_click, gw);
	fbtk_set_text(gw->bookmark_action, "Save page");
	fbtk_set_handler(gw->bookmark_action, FBTK_CBT_REDRAW, fb_saved_pages_action_redraw, gw);
	fbtk_set_mapping(window, false);
}

static int
fb_bookmark_edit_enter(void *pw, char *text)
{
	(void)pw;
	(void)text;
	return 0;
}

static int
fb_bookmark_edit_shade(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	static const nsfb_colour_t shade = 0x38000000;
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t bounds;

	fbtk_get_bbox(widget, &bounds);
	nsfb_claim(surface, &bounds);
	nsfb_plot_bitmap(surface, &bounds, &shade, 1, 1, 1, true);
	nsfb_update(surface, &bounds);
	return 0;
}

static void
create_3ds_bookmark_edit(struct gui_window *gw)
{
	fbtk_widget_t *overlay, *card, *widget;

	overlay = fbtk_create_window(gw->window, FB_3DS_TOUCH_X, FB_3DS_SCREEN_HEIGHT,
			FB_3DS_TOUCH_WIDTH, FB_3DS_SCREEN_HEIGHT, 0);
	gw->bookmark_edit_window = overlay;
	fbtk_set_handler(overlay, FBTK_CBT_REDRAW, fb_bookmark_edit_shade, NULL);
	card = fbtk_create_window(overlay, 15, 22, 290, 196, FB_3DS_MENU_BG);
	fbtk_set_handler(card, FBTK_CBT_REDRAW, fb_3ds_menu_redraw, NULL);
	fbtk_set_mapping(card, true);
	fbtk_create_fill(card, 10, 33, 270, 1, FB_3DS_PANEL_RULE);
	widget = fbtk_create_text(card, 15, 7, 260, 22,
			FB_3DS_MENU_BG, FB_3DS_MENU_TEXT, false);
	fbtk_set_text(widget, "Edit bookmark");

	widget = fbtk_create_text(card, 15, 41, 260, 18,
			FB_3DS_MENU_BG, FB_3DS_MENU_TEXT, false);
	fbtk_set_text(widget, "Title");
	gw->bookmark_edit_title = fbtk_create_writable_text(card, 15, 60, 260, 28,
			FB_3DS_BUTTON_BG, FB_3DS_MENU_TEXT, true, fb_bookmark_edit_enter, gw);

	widget = fbtk_create_text(card, 15, 100, 260, 18,
			FB_3DS_MENU_BG, FB_3DS_MENU_TEXT, false);
	fbtk_set_text(widget, "Address");
	gw->bookmark_edit_url = fbtk_create_writable_text(card, 15, 119, 260, 28,
			FB_3DS_BUTTON_BG, FB_3DS_MENU_TEXT, true, fb_bookmark_edit_enter, gw);

	fbtk_create_fill(card, 10, 157, 270, 1, FB_3DS_PANEL_RULE);
	widget = fbtk_create_text_button(card, 15, 165, 82, 25, FB_3DS_PANEL_BG,
			FB_3DS_MENU_TEXT, fb_bookmark_edit_back_click, gw);
	fbtk_set_text(widget, "Cancel");
	widget = fbtk_create_text_button(card, 104, 165, 82, 25, FB_3DS_PANEL_BG,
			FB_3DS_MENU_TEXT, fb_bookmark_edit_delete_click, gw);
	fbtk_set_text(widget, "Delete");
	widget = fbtk_create_text_button(card, 193, 165, 82, 25, FB_3DS_ACCENT_LIGHT,
			FB_3DS_MENU_TEXT, fb_bookmark_edit_save_click, gw);
	fbtk_set_text(widget, "Save");
	fbtk_set_mapping(overlay, false);
}

static int
fb_settings_engine_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t bounds;
	const int count = sizeof(fb_search_names) / sizeof(fb_search_names[0]);
	int width, i;

	(void)cbi;
	fbtk_get_bbox(widget, &bounds);
	nsfb_claim(surface, &bounds);
	nsfb_plot_set_clip(surface, &bounds);
	nsfb_plot_rectangle_fill(surface, &bounds, FB_3DS_BUTTON_BG);
	width = bounds.x1 - bounds.x0;
	for (i = 0; i < count; i++) {
		int left = bounds.x0 + width * i / count;
		int right = bounds.x0 + width * (i + 1) / count;
		struct rect text = { left + 1, bounds.y0, right - 1, bounds.y1 };
		bool selected = fb_search_engine == i;

		nsfb_plot_set_clip(surface, &bounds);
		fb_fill_round_rect(surface, left + 1, bounds.y0, right - left - 2,
				bounds.y1 - bounds.y0, 5,
				selected ? FB_3DS_ACCENT : FB_3DS_PANEL_BG);
		fb_controls_label(&text, (bounds.y0 + bounds.y1) / 2 + 5, 13,
				selected ? FB_COLOUR_WHITE : FB_3DS_MENU_TEXT,
				fb_search_names[i], true);
	}
	nsfb_plot_set_clip(surface, &bounds);
	nsfb_update(surface, &bounds);
	return 0;
}

static int
fb_settings_engine_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	const int count = sizeof(fb_search_names) / sizeof(fb_search_names[0]);
	int width = fbtk_get_width(widget);

	if (cbi->event->type != NSFB_EVENT_KEY_UP || cbi->x < 0 || cbi->x >= width)
		return 0;

	fb_search_engine = cbi->x * count / width;
	fb_search_engine_save();
	if (gw->search_engine_button != NULL)
		fbtk_set_text(gw->search_engine_button, fb_search_names[fb_search_engine]);
	fbtk_request_redraw(widget);
	return 1;
}

static int
fb_settings_delete_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;

	if (!gw->settings_clear_pending) {
		gw->settings_clear_pending = true;
		fbtk_set_text(widget, "Confirm deletion");
		fbtk_set_text(gw->settings_status, "This can sign you out of websites.");
		return 1;
	}
	urldb_delete_all_cookies();
	urldb_save_cookies(nsoption_charp(cookie_jar));
	gw->settings_clear_pending = false;
	fbtk_set_text(widget, "Delete cookies");
	fbtk_set_text(gw->settings_status, "Cookies deleted");
	return 1;
}

static int
fb_settings_help_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	static const char *const messages[][3] = {
		{NULL, "Tap a ? beside an option",
				"to read about it here."},
		{"Search engine", "Used for searches from the address field.",
				"You can change it at any time."},
		{"Cookies", "Deleting cookies clears saved site sessions.",
				"Bookmarks and browsing history stay available."},
		{"JavaScript", "Controls whether new pages can run scripts.",
				"Reload the page to apply the change."}
	};
	struct gui_window *gw = cbi->context;
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t area, header;
	struct rect text;
	int topic = gw->settings_help_topic;

	fbtk_get_bbox(widget, &area);
	nsfb_claim(surface, &area);
	nsfb_plot_set_clip(surface, &area);
	nsfb_plot_rectangle_fill(surface, &area, FB_3DS_PANEL_BG);
	header = (nsfb_bbox_t){area.x0, area.y0, area.x1, area.y0 + 36};
	nsfb_plot_rectangle_fill(surface, &header, FB_3DS_ACCENT);
	text = (struct rect){area.x0 + 19, area.y0,
			area.x1 - 19, area.y0 + 35};
	fb_controls_text(&text, text.x0, area.y0 + 24, 17, FB_COLOUR_WHITE, "Settings");
	text = (struct rect){area.x0 + 25, area.y0 + 63, area.x1 - 25, area.y1 - 6};
	if (messages[topic][0] != NULL) {
		nsfb_plot_set_clip(surface, &area);
		fb_fill_round_rect(surface, area.x0 + 27, area.y0 + 58,
				area.x1 - area.x0 - 54, 106, 8, FB_3DS_BUTTON_BG);
		text.x0 += 7;
		text.x1 -= 7;
		fb_controls_label(&text, area.y0 + 90, 18, FB_3DS_MENU_TEXT,
				messages[topic][0], true);
	}
	fb_controls_label(&text, area.y0 + 117, 14, FB_3DS_STATUS_MUTED, messages[topic][1], true);
	fb_controls_label(&text, area.y0 + 139, 14, FB_3DS_STATUS_MUTED, messages[topic][2], true);
	nsfb_plot_set_clip(surface, &area);
	nsfb_update(surface, &area);
	return 0;
}

static int
fb_settings_help_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;

	if (widget == gw->settings_engine_help)
		gw->settings_help_topic = 1;
	else
		gw->settings_help_topic = widget == gw->settings_js_help ? 3 : 2;
	fb_ui_sound_play();
	fbtk_request_redraw(gw->settings_help);
	return 1;
}

static void
create_3ds_settings(struct gui_window *gw)
{
	fbtk_widget_t *window, *widget;

	gw->settings_help = fbtk_create_user(gw->window, 0, FB_3DS_STATUS_HEIGHT,
			FB_3DS_TOP_WIDTH, FB_3DS_SCREEN_HEIGHT - FB_3DS_STATUS_HEIGHT, NULL);
	fbtk_set_handler(gw->settings_help, FBTK_CBT_REDRAW, fb_settings_help_redraw, gw);
	fbtk_set_mapping(gw->settings_help, false);

	window = fbtk_create_window(gw->window, FB_3DS_TOUCH_X, FB_3DS_SCREEN_HEIGHT,
			FB_3DS_TOUCH_WIDTH, FB_3DS_SCREEN_HEIGHT, FB_3DS_PANEL_BG);
	gw->settings_window = window;
	fbtk_create_fill(window, 12, 12, 296, 79, FB_3DS_BUTTON_BG);
	fbtk_create_fill(window, 12, 90, 296, 1, FB_3DS_PANEL_RULE);
	widget = fbtk_create_text(window, 24, 19, 210, 21,
			FB_3DS_BUTTON_BG, FB_3DS_MENU_TEXT, false);
	fbtk_set_text(widget, "Search engine");
	gw->settings_engine_help = fbtk_create_text_button(window, 266, 17, 30, 26,
			FB_3DS_PANEL_BG, FB_3DS_MENU_TEXT, fb_settings_help_click, gw);
	fbtk_set_text(gw->settings_engine_help, "?");
	gw->settings_engine = fbtk_create_user(window, 25, 48, 270, 32, NULL);
	fbtk_set_handler(gw->settings_engine, FBTK_CBT_REDRAW, fb_settings_engine_redraw, gw);
	fbtk_set_handler(gw->settings_engine, FBTK_CBT_CLICK, fb_settings_engine_click, gw);

	fbtk_create_fill(window, 12, 99, 296, 85, FB_3DS_BUTTON_BG);
	fbtk_create_fill(window, 12, 183, 296, 1, FB_3DS_PANEL_RULE);
	gw->settings_js = fbtk_create_text_button(window, 25, 104, 229, 31,
			FB_3DS_PANEL_BG, FB_3DS_MENU_TEXT, fb_settings_js_click, gw);
	gw->settings_js_help = fbtk_create_text_button(window, 266, 104, 30, 31,
			FB_3DS_PANEL_BG, FB_3DS_MENU_TEXT, fb_settings_help_click, gw);
	fbtk_set_text(gw->settings_js_help, "?");
	gw->settings_clear_cookies = fbtk_create_text_button(window, 25, 143, 229, 31,
			FB_3DS_PANEL_BG, FB_3DS_MENU_TEXT, fb_settings_delete_click, gw);
	fbtk_set_text(gw->settings_clear_cookies, "Delete cookies");
	widget = fbtk_create_text_button(window, 266, 143, 30, 31,
			FB_3DS_PANEL_BG, FB_3DS_MENU_TEXT, fb_settings_help_click, gw);
	fbtk_set_text(widget, "?");

	gw->settings_status = fbtk_create_text(window, 12, 185, 296, 18,
			FB_3DS_PANEL_BG, FB_3DS_STATUS_MUTED, false);
	fb_3ds_panel_footer(window, fb_settings_hide_click, gw);
	fbtk_set_mapping(window, false);
}

static void
create_3ds_info(struct gui_window *gw)
{
	fbtk_widget_t *window;
	fbtk_widget_t *widget;

	window = fbtk_create_window(gw->window, FB_3DS_TOUCH_X, FB_3DS_SCREEN_HEIGHT,
			FB_3DS_TOUCH_WIDTH, FB_3DS_SCREEN_HEIGHT,
			0x00000000);
	fbtk_create_fill(window,0, 0,0, 240, FB_3DS_MENU_BG);
	gw->info_window = window;

	fbtk_create_fill(window,0, 0,0, 28, FB_3DS_MENU_HEADER);
	widget = fbtk_create_text(window,8, 2,230, 24,
			FB_3DS_MENU_HEADER, FB_3DS_MENU_TEXT, false);
	fbtk_set_text(widget, "Page info");

	widget = fbtk_create_text_button(window,262, 2,52, 24,
			FB_3DS_BUTTON_BG, FB_COLOUR_BLACK,
			fb_info_hide_click, gw);
	fbtk_set_text(widget, "Back");

	widget = fbtk_create_text(window,8, 36,304, 14,
			FB_3DS_MENU_BG, FB_3DS_MENU_TEXT, false);
	fbtk_set_text(widget, "Title");
	gw->info_title = fbtk_create_text(window,8, 50,304, 24,
			FB_COLOUR_WHITE, FB_COLOUR_BLACK, true);

	widget = fbtk_create_text(window,8, 82,304, 14,
			FB_3DS_MENU_BG, FB_3DS_MENU_TEXT, false);
	fbtk_set_text(widget, "Address");
	gw->info_url = fbtk_create_text(window,8, 96,304, 24,
			FB_COLOUR_WHITE, FB_COLOUR_BLACK, true);

	widget = fbtk_create_text(window,8, 128,304, 14,
			FB_3DS_MENU_BG, FB_3DS_MENU_TEXT, false);
	fbtk_set_text(widget, "Security");
	gw->info_security = fbtk_create_text(window,8, 142,304, 24,
			FB_COLOUR_WHITE, FB_COLOUR_BLACK, true);


	fbtk_set_mapping(window, false);
}

/* Two columns leave enough room for a separate close target on every tile. */
#define FB_TAB_TILE_PITCH_X 144
#define FB_TAB_TILE_WIDTH   136
#define FB_TAB_TILE_HEIGHT   24
#define FB_TAB_CLOSE_WIDTH   30

static struct gui_window *
fb_tab_at(int index, int count)
{
	struct gui_window *tab = window_list;
	int offset = count - 1 - index;

	while (offset-- > 0)
		tab = tab->next;
	return tab;
}

static int
fb_tabs_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t bounds;
	int count = fb_tabs_count();
	int tile_width = count == 1 ? FB_TAB_LIST_WIDTH : FB_TAB_TILE_WIDTH;
	int i;

	fbtk_get_bbox(widget, &bounds);
	nsfb_claim(surface, &bounds);
	nsfb_plot_set_clip(surface, &bounds);
	nsfb_plot_rectangle_fill(surface, &bounds, FB_3DS_PANEL_BG);
	for (i = 0; i < count; i++) {
		struct gui_window *tab = fb_tab_at(i, count);
		const char *title = browser_window_get_title(tab->bw);
		int x = bounds.x0 + (i % 2) * FB_TAB_TILE_PITCH_X;
		int y = bounds.y0 + (i / 2) * FB_TAB_TILE_PITCH_Y;
		int right = x + tile_width;
		int close_x = right - (count > 1 ? FB_TAB_CLOSE_WIDTH : 0);
		nsfb_bbox_t tile = { x, y, right, y + FB_TAB_TILE_HEIGHT };
		nsfb_bbox_t outline = { x, y, right - 1, tile.y1 - 1 };
		struct rect text = { x + 31, y + 2, close_x - 3, tile.y1 - 2 };

		if (title == NULL || title[0] == '\0' || strcmp(title, "about:blank") == 0)
			title = "New tab";
		nsfb_plot_set_clip(surface, &bounds);
		nsfb_plot_rectangle_fill(surface, &tile,
				tab == gw || (i == gw->tabs_pressed && !gw->tabs_pressed_close) ?
				FB_3DS_ACCENT_LIGHT : FB_3DS_BUTTON_BG);
		nsfb_plot_rectangle(surface, &outline, 1,
				i == gw->tabs_focus ? FB_3DS_ACCENT : FB_3DS_BUTTON_BORDER,
				false, false);
		fb_start_favicon(surface, x + 4, y + 1, title, &bounds);
		fb_controls_label(&text, y + 17, 13, FB_3DS_MENU_TEXT, title, false);
		if (count > 1) {
			nsfb_bbox_t divider = { close_x, y + 4, close_x + 1, tile.y1 - 4 };
			struct rect close = { close_x + 1, y + 3, right - 2, tile.y1 - 2 };

			nsfb_plot_set_clip(surface, &bounds);
			if (i == gw->tabs_pressed && gw->tabs_pressed_close) {
				nsfb_bbox_t pressed = { close.x0, y + 1, right - 1, tile.y1 - 1 };
				nsfb_plot_rectangle_fill(surface, &pressed, FB_3DS_ACCENT_LIGHT);
			}
			nsfb_plot_rectangle_fill(surface, &divider, FB_3DS_BUTTON_BORDER);
			fb_controls_text(&close, close_x + 10, y + 18, 15,
					FB_3DS_MENU_TEXT, "×");
		}
	}
	nsfb_update(surface, &bounds);
	return 0;
}

static int
fb_tabs_list_leave(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (gw->tabs_pressed < 0)
		return 0;
	gw->tabs_pressed = -1;
	fbtk_request_redraw(widget);
	return 1;
}

static int
fb_tabs_list_move(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (abs(cbi->x - gw->tabs_press_x) > 5 || abs(cbi->y - gw->tabs_press_y) > 5)
		return fb_tabs_list_leave(widget, cbi);
	return 0;
}

static int
fb_tabs_list_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	int count = fb_tabs_count();
	int column = count == 1 ? 0 : cbi->x / FB_TAB_TILE_PITCH_X;
	int x = cbi->x - column * FB_TAB_TILE_PITCH_X;
	int tile_width = count == 1 ? FB_TAB_LIST_WIDTH : FB_TAB_TILE_WIDTH;
	int index = 2 * (cbi->y / FB_TAB_TILE_PITCH_Y) + column;
	bool close = count > 1 && x >= tile_width - FB_TAB_CLOSE_WIDTH;
	bool inside = cbi->x >= 0 && cbi->y >= 0 && column < 2 &&
			x < tile_width && cbi->y % FB_TAB_TILE_PITCH_Y < FB_TAB_TILE_HEIGHT &&
			index < count;
	struct gui_window *tab;
	bool activate;

	if (cbi->event->value.keycode != NSFB_KEY_MOUSE_1)
		return 0;
	if (cbi->event->type == NSFB_EVENT_KEY_DOWN) {
		gw->tabs_pressed = inside ? index : -1;
		gw->tabs_press_x = cbi->x;
		gw->tabs_press_y = cbi->y;
		gw->tabs_pressed_close = close;
		fbtk_request_redraw(widget);
		return 1;
	}
	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;
	fb_tabs_list_move(widget, cbi);
	activate = inside && gw->tabs_pressed == index && gw->tabs_pressed_close == close;
	fb_tabs_list_leave(widget, cbi);
	if (!activate)
		return 1;

	tab = fb_tab_at(index, count);
	fb_ui_sound_play();
	if (close) {
		browser_window_destroy(tab->bw);
		if (fb_active_window != NULL)
			fb_tabs_show(fb_active_window, true);
	} else {
		fb_tabs_show(gw, false);
		fb_tabs_activate(tab);
	}
	return 1;
}

static int
fb_tabs_add_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;
	if (fb_tabs_count() >= FB_3DS_MAX_TABS)
		return 1;
	if (fb_tabs_open(gw, NULL, true) == NSERROR_OK) {
		fb_ui_sound_play();
		fb_tabs_show(gw, false);
		fbtk_set_focus(fb_active_window->browser);
	} else {
		fbtk_set_text(gw->tabs_status, "Could not add tab");
	}
	return 1;
}

static int
fb_tabs_dismiss_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP ||
	    cbi->event->value.keycode != NSFB_KEY_MOUSE_1)
		return 0;
	fb_tabs_show(gw, false);
	return 1;
}

static void
create_3ds_tabs(struct gui_window *gw)
{
	fbtk_widget_t *panel, *label;

	gw->tabs_panel = fbtk_create_window(gw->window, FB_3DS_TOUCH_X,
			FB_3DS_SCREEN_HEIGHT, FB_3DS_TOUCH_WIDTH,
			FB_3DS_TOOLBAR_Y - FB_3DS_SCREEN_HEIGHT, 0);
	fbtk_set_handler(gw->tabs_panel, FBTK_CBT_CLICK, fb_tabs_dismiss_click, gw);

	panel = fbtk_create_window(gw->tabs_panel, 0, 0, FB_TAB_POPUP_WIDTH,
			FB_3DS_TOOLBAR_Y - FB_3DS_SCREEN_HEIGHT, FB_3DS_PANEL_BG);
	gw->tabs_popup = panel;
	fbtk_set_handler(panel, FBTK_CBT_REDRAW, fb_3ds_menu_redraw, NULL);
	fbtk_set_mapping(panel, true);
	label = fbtk_create_text(panel, 12, 4, 112, 17,
			FB_3DS_MENU_BG, FB_3DS_MENU_TEXT, false);
	fbtk_set_text(label, "Tabs");
	gw->tabs_status = fbtk_create_text(panel, 134, 4, 154, 17,
			FB_3DS_MENU_BG, FB_3DS_STATUS_MUTED, false);
	gw->tabs_list = fbtk_create_user(panel, 10, FB_TAB_HEADER_HEIGHT,
			FB_TAB_LIST_WIDTH, 1, NULL);
	fbtk_set_handler(gw->tabs_list, FBTK_CBT_REDRAW, fb_tabs_redraw, gw);
	fbtk_set_handler(gw->tabs_list, FBTK_CBT_CLICK, fb_tabs_list_click, gw);
	fbtk_set_handler(gw->tabs_list, FBTK_CBT_POINTERLEAVE, fb_tabs_list_leave, gw);
	fbtk_set_handler(gw->tabs_list, FBTK_CBT_POINTERMOVE, fb_tabs_list_move, gw);
	gw->tabs_add = fbtk_create_text_button(panel, FB_TAB_POPUP_WIDTH - 128,
			FB_TAB_HEADER_HEIGHT, 118, 25, FB_3DS_ACCENT_LIGHT,
			FB_3DS_MENU_TEXT, fb_tabs_add_click, gw);
	fbtk_set_mapping(gw->tabs_panel, false);
}

static void
create_3ds_context_panels(struct gui_window *gw)
{
	fbtk_widget_t *panel;
	fbtk_widget_t *back;

	gw->image_preview = fbtk_create_user(gw->window, 0,
			FB_3DS_STATUS_HEIGHT, FB_3DS_TOP_WIDTH,
			FB_3DS_SCREEN_HEIGHT - FB_3DS_STATUS_HEIGHT, NULL);
	fbtk_set_handler(gw->image_preview, FBTK_CBT_REDRAW,
			fb_image_preview_redraw, gw);
	fbtk_set_mapping(gw->image_preview, false);

	panel = fbtk_create_window(gw->window, FB_3DS_TOUCH_X,
			FB_3DS_SCREEN_HEIGHT, FB_3DS_TOUCH_WIDTH,
			FB_3DS_SCREEN_HEIGHT, FB_3DS_MENU_BG);
	gw->context_panel = panel;
	fbtk_create_fill(panel, 0, 0, FB_3DS_TOUCH_WIDTH, 36, FB_3DS_MENU_HEADER);
	gw->context_status = fbtk_create_text(panel, 8, 4, 240, 28,
			FB_3DS_MENU_HEADER, FB_3DS_MENU_TEXT, false);
	back = fbtk_create_text_button(panel, 254, 4, 60, 28,
			FB_3DS_BUTTON_BG, FB_3DS_MENU_TEXT, fb_context_back_click, gw);
	fbtk_set_text(back, "Back");
	gw->context_action = fbtk_create_text_button(panel, 48, 91, 224, 47,
			FB_3DS_MENU_BUTTON, FB_3DS_MENU_TEXT, fb_context_action_click, gw);
	fbtk_set_mapping(panel, false);
}

static float
fb_3ds_fit_scale(struct gui_window *gw)
{
	int layout_width = gw->layout_width > 0 ? gw->layout_width :
			FB_3DS_TOP_WIDTH;

	return min(1.0f, (float)FB_3DS_TOUCH_WIDTH / layout_width);
}

static float
fb_3ds_min_scale(struct gui_window *gw)
{
	return min(0.5f, fb_3ds_fit_scale(gw));
}

static void
fb_3ds_update_zoom_buttons(struct gui_window *gw)
{
	float scale = browser_window_get_scale(gw->bw);
	bool has_page = !gw->start_panel->mapped &&
			browser_window_get_content(gw->bw) != NULL;

	fbtk_set_bitmap(gw->zoom_out, fb_3ds_chrome_icon(FB_ICON_ZOOM_OUT,
			has_page && scale > fb_3ds_min_scale(gw) + 0.001f));
	fbtk_set_bitmap(gw->zoom_in, fb_3ds_chrome_icon(FB_ICON_ZOOM_IN,
			has_page && scale < 2.5f - 0.001f));
}

static bool
fb_3ds_zoom_at(struct gui_window *gw, float target, int x, int y)
{
	struct browser_widget_s *browser = fbtk_get_userpw(gw->browser);
	float current = browser_window_get_scale(gw->bw);

	if (gw->start_panel->mapped || fabsf(target - current) < 0.001f ||
	    browser_window_get_content(gw->bw) == NULL)
		return false;

	fb_history_hide(gw);
	{
		int layout_width = gw->layout_width > 0 ? gw->layout_width :
				FB_3DS_TOP_WIDTH;
		int old_off = fb_3ds_page_offset_x(gw);
		int new_off = fb_3ds_page_offset_for_width(
				(int)ceilf(layout_width * target));
		int cx = x - old_off + browser->scrollx + browser->panx;

		gw->zoom_scroll_x = (int)roundf(new_off + cx * target / current - x);
	}
	y -= browser->origin_y;
	gw->zoom_scroll_y = (int)roundf(
			(browser->scrolly + browser->pany + y) * target / current - y);
	gw->zoom_scroll_pending = true;
	if (browser_window_set_scale(gw->bw, target, true) != NSERROR_OK) {
		gw->zoom_scroll_pending = false;
		return false;
	}
	if (gw->page_top != NULL && gw->page_top->mapped)
		fbtk_request_redraw(gw->page_top);
	fb_3ds_update_zoom_buttons(gw);
	fb_minimap_show(gw);
	return true;
}

static void
fb_3ds_zoom(struct gui_window *gw, int direction)
{
	struct browser_widget_s *browser = fbtk_get_userpw(gw->browser);
	float current = browser_window_get_scale(gw->bw);
	float target = gw->page_default_scale > 0 ? gw->page_default_scale : 1.0f;
	int page_top = max(FB_3DS_STATUS_HEIGHT,
			browser->origin_y - browser->scrolly - browser->pany);

	gw->last_tap_time = 0;
	if (direction < 0) {
		float fit = fb_3ds_fit_scale(gw);
		float minimum = fb_3ds_min_scale(gw);

		if (current > fit + 0.001f) {
			target = max(fit, current / 1.25f);
		} else {
			/* Two steps from a touch-width page to a half-size view. */
			float middle = (fit + minimum) * 0.5f;
			target = current > middle + 0.001f ? middle : minimum;
		}
	} else if (direction > 0) {
		float fit = fb_3ds_fit_scale(gw);
		float middle = (fit + fb_3ds_min_scale(gw)) * 0.5f;

		if (current < fit - 0.001f)
			target = current < middle - 0.001f ? middle : fit;
		else
			target = min(current * 1.25f, 2.5f);
	}
	fb_3ds_zoom_at(gw, target, fbtk_get_width(gw->browser) / 2,
			(page_top + fb_3ds_visible_page_bottom(gw)) / 2);
}

static bool
fb_3ds_double_tap(struct gui_window *gw, int x, int y, int doc_x, int doc_y,
		uint64_t time)
{
	struct browser_window_features hit;
	bool repeated = gw->last_tap_time != 0 &&
			time - gw->last_tap_time <= 320 &&
			abs(x - gw->last_tap_x) <= 8 && abs(y - gw->last_tap_y) <= 8;
	float fit, detail, current;

	if (browser_window_get_features(gw->bw, doc_x, doc_y, &hit) != NSERROR_OK ||
	    hit.link != NULL || hit.object != NULL || hit.form_features != CTX_FORM_NONE) {
		gw->last_tap_time = 0;
		return false;
	}
	gw->last_tap_time = repeated ? 0 : time;
	gw->last_tap_x = x;
	gw->last_tap_y = y;
	if (!repeated)
		return false;
	fit = fb_3ds_fit_scale(gw);
	detail = max(1.0f, fit * 1.6f);
	current = browser_window_get_scale(gw->bw);
	return fb_3ds_zoom_at(gw, current >= detail - 0.01f ? fit : detail, x, y);
}

static int
fb_3ds_parse_viewport_width(const char *value)
{
	const char *separators = ",; \t\r\n\f";
	int width = 0;
	double scale = 0;

	while (*value != '\0') {
		const char *name, *name_end, *param;
		char *number_end;
		double number;

		value += strspn(value, separators);
		name = value;
		value += strcspn(value, ",;= \t\r\n\f");
		name_end = value;
		while (isspace((unsigned char)*value))
			value++;
		if (*value != '=')
			continue;
		value++;
		while (isspace((unsigned char)*value))
			value++;
		param = value;
		value += strcspn(value, separators);

		if (name_end - name == 5 && strncasecmp(name, "width", 5) == 0) {
			if (value - param == 12 &&
			    strncasecmp(param, "device-width", 12) == 0) {
				width = FB_3DS_TOUCH_WIDTH;
			} else {
				number = strtod(param, &number_end);
				if (number_end == value && number_end != param &&
				    number >= 1 && number <= 2000)
					width = (int)number;
			}
		} else if (name_end - name == 13 &&
				strncasecmp(name, "initial-scale", 13) == 0) {
			number = strtod(param, &number_end);
			if (number_end == value && number_end != param &&
			    number >= 0.16 && number <= 1)
				scale = number;
		}
	}
	if (width == 0 && scale > 0)
		width = (int)ceil(FB_3DS_TOUCH_WIDTH / scale);
	return width;
}

static int
fb_3ds_layout_width(struct gui_window *gw, struct hlcache_handle *content)
{
	dom_document *document;
	dom_nodelist *meta = NULL;
	dom_string *tag;
	const char *url;
	uint32_t count = 0, i;
	int width = 0;

	if (gw->text_wrap)
		return FB_3DS_TOUCH_WIDTH;
	if (content == NULL || content_get_type(content) != CONTENT_HTML)
		return FB_3DS_TOP_WIDTH;
	url = nsurl_access(hlcache_handle_get_url(content));
	if (strncmp(url, "about:", 6) == 0 ||
	    strncmp(url, "file:", 5) == 0 ||
	    strncmp(url, "resource:", 9) == 0)
		return FB_3DS_TOP_WIDTH;

	if (!user_agent_is_mobile())
		return FB_3DS_DESKTOP_WIDTH;
	document = html_get_document(content);
	if (document == NULL ||
	    dom_string_create((const uint8_t *)"meta", 4, &tag) != DOM_NO_ERR)
		return FB_3DS_TOUCH_WIDTH;
	dom_document_get_elements_by_tag_name(document, tag, &meta);
	dom_string_unref(tag);
	if (meta == NULL)
		return FB_3DS_TOUCH_WIDTH;
	dom_nodelist_get_length(meta, &count);
	for (i = 0; i < count && width == 0; i++) {
		dom_node *node = NULL;
		dom_string *name = NULL, *value = NULL;

		if (dom_nodelist_item(meta, i, &node) != DOM_NO_ERR || node == NULL)
			continue;
		dom_element_get_attribute(node, corestring_dom_name, &name);
		if (name != NULL && strcasecmp(dom_string_data(name), "viewport") == 0) {
			dom_element_get_attribute(node, corestring_dom_content, &value);
			if (value != NULL)
				width = fb_3ds_parse_viewport_width(dom_string_data(value));
		}
		dom_string_unref(value);
		dom_string_unref(name);
		dom_node_unref(node);
	}
	dom_nodelist_unref(meta);
	if (width != 0)
		return width;
	/* Pages without a viewport declaration (Wikipedia's portal is one)
	 * use a desktop width by default. In mobile mode lay them out at the
	 * touch width so their text and links stay readable and tappable. */
	return FB_3DS_TOUCH_WIDTH;
}

static void
fb_3ds_refresh_layout(struct gui_window *gw, bool reset_zoom)
{
	struct hlcache_handle *content = browser_window_get_content(gw->bw);
	int layout_width = fb_3ds_layout_width(gw, content);
	int width = FB_3DS_TOP_WIDTH;
	float base = min(1.0f, (float)FB_3DS_TOUCH_WIDTH / layout_width);
	float previous = gw->page_default_scale;

	gw->layout_width = layout_width;
	gw->layout_content = content;
	gw->page_default_scale = base;
	if (fbtk_get_width(gw->browser) != width) {
		resize_browser_widget(gw, 0, 0, width, FB_3DS_PAGE_HEIGHT);
		fbtk_request_redraw(gw->window);
	}
	if (reset_zoom || fabsf(base - previous) >= 0.001f) {
		gw->zoom_scroll_pending = false;
		browser_window_set_scale(gw->bw, base, true);
	}
	fb_3ds_update_zoom_buttons(gw);
	if (gw->page_top != NULL && gw->page_top->mapped)
		fbtk_request_redraw(gw->page_top);
}

/* Use the incoming document for the first CSS style selection. */
static nserror
fb_3ds_get_content_dimensions(struct gui_window *gw,
		struct hlcache_handle *content, int *width, int *height)
{
	float scale;

	if (content == gw->layout_content && gw->layout_width > 0) {
		*width = gw->layout_width;
		scale = gw->page_default_scale;
		if (gw->text_wrap) {
			scale = browser_window_get_scale(gw->bw);
			*width = (int)(FB_3DS_TOUCH_WIDTH / scale);
		}
	} else {
		*width = fb_3ds_layout_width(gw, content);
		scale = min(1.0f, (float)FB_3DS_TOUCH_WIDTH / *width);
	}
	*height = (int)(fbtk_get_height(gw->browser) / scale);
	return NSERROR_OK;
}

static void
fb_3ds_apply_text_wrap(struct gui_window *gw)
{
	fb_link_clear(gw);
	fb_3ds_refresh_layout(gw, true);
	widget_scroll_x(gw, 0, true);
}

static void
create_3ds_browser_window(struct gui_window *gw, int furniture_width)
{
	fbtk_widget_t *dummy;
	FILE *options;

	(void)furniture_width;

	options = fopen("sdmc:/.netsurf/text_wrap", "r");
	if (options != NULL) {
		gw->text_wrap = fgetc(options) == '1';
		fclose(options);
	}
	gw->window = fbtk_create_window(fbtk, 0, 0, 0, 0, 0);
	/* Make sure the window covers the whole 400x480 framebuffer so
	 * that the lower-screen overlays really get 240 pixels of height.
	 */
	fbtk_set_pos_and_size(gw->window, 0, 0,
			fbtk_get_width(fbtk), fbtk_get_height(fbtk));

	create_3ds_hidden_widgets(gw);
	/* Queue the two screen backings with the other widgets. Claiming the
	 * whole framebuffer here would present a blank tab before its chrome. */
	fbtk_create_fill(gw->window, 0, 0, FB_3DS_TOP_WIDTH,
			FB_3DS_SCREEN_HEIGHT, FB_COLOUR_WHITE);
	fbtk_create_fill(gw->window, 0, FB_3DS_SCREEN_HEIGHT,
			FB_3DS_TOP_WIDTH, FB_3DS_SCREEN_HEIGHT, FB_COLOUR_WHITE);
	/* SDL presents the centre 320 pixels of the same page on the
	 * touch screen. Keep the render and stylus coordinates native.
	 */
	create_browser_widget_at(gw, 0, 0, FB_3DS_TOP_WIDTH,
			FB_3DS_PAGE_HEIGHT);
	create_3ds_status_strip(gw);
	create_3ds_url_bar(gw);
	gw->page_top = fbtk_create_user(gw->window, 0, FB_3DS_STATUS_HEIGHT,
			FB_3DS_TOP_WIDTH,
			FB_3DS_SCREEN_HEIGHT - FB_3DS_STATUS_HEIGHT, NULL);
	fbtk_set_handler(gw->page_top, FBTK_CBT_REDRAW,
			fb_page_top_redraw, gw);
	fbtk_set_mapping(gw->page_top, false);
	gw->history_strip = fbtk_create_user(gw->window, 0, 200,
			FB_3DS_TOP_WIDTH, 40, NULL);
	fbtk_set_handler(gw->history_strip, FBTK_CBT_REDRAW, fb_history_redraw, gw);
	fbtk_set_mapping(gw->history_strip, false);
	gw->minimap = fbtk_create_user(gw->window, 346, 28, 46, 48, NULL);
	fbtk_set_handler(gw->minimap, FBTK_CBT_REDRAW, fb_minimap_redraw, gw);
	fbtk_set_mapping(gw->minimap, false);
	create_3ds_toolbar(gw);

	/* Keep the scrollbar API happy while hiding the scrollbars;
	 * the 3DS browser scrolls the page with the stylus instead.
	 */
	gw->hscroll = fbtk_create_hscroll(gw->window, 0, 0, 1, 1,
			FB_SCROLL_COLOUR, FB_FRAME_COLOUR,
			fb_scroll_callback, gw);
	fbtk_set_mapping(gw->hscroll, false);
	gw->vscroll = fbtk_create_vscroll(gw->window, 0, 0, 1, 1,
			FB_SCROLL_COLOUR, FB_FRAME_COLOUR,
			fb_scroll_callback, gw);
	fbtk_set_mapping(gw->vscroll, false);
	dummy = fbtk_create_fill(gw->window, 0, 0, 1, 1,
			FB_FRAME_COLOUR);
	fbtk_set_mapping(dummy, false);
	gw->bottom_right = dummy;

	fb_search_engine_load();
	fb_bookmarks_load();

	create_3ds_start_page(gw);
	create_3ds_menu(gw);
	create_3ds_bookmarks(gw);
	create_3ds_bookmark_edit(gw);
	create_3ds_settings(gw);
	create_3ds_info(gw);
	create_3ds_context_panels(gw);
	create_3ds_tabs(gw);
	gw->bookmark_fade_layer = fbtk_create_user(gw->window, FB_3DS_TOUCH_X,
			FB_3DS_SCREEN_HEIGHT, FB_3DS_TOUCH_WIDTH, FB_3DS_SCREEN_HEIGHT, NULL);
	fbtk_set_handler(gw->bookmark_fade_layer, FBTK_CBT_REDRAW,
			fb_bookmark_fade_redraw, gw);
	fbtk_set_handler(gw->bookmark_fade_layer, FBTK_CBT_CLICK,
			fb_bookmark_fade_click, gw);
	fbtk_set_mapping(gw->bookmark_fade_layer, false);
}

static void
resize_3ds_browser_window(struct gui_window *gw, int furniture_width)
{
	int width;

	(void)furniture_width;

	width = fbtk_get_width(gw->window);
	if (width < 400) {
		width = 400;
	}

	fbtk_set_pos_and_size(gw->url, 0, 0, 1, 1);
	fbtk_set_pos_and_size(gw->throbber, 0, 0, 1, 1);
	fbtk_set_pos_and_size(gw->toolbar, FB_3DS_TOUCH_X, FB_3DS_TOOLBAR_Y,
			FB_3DS_TOUCH_WIDTH, FB_3DS_TOOLBAR_HEIGHT);
	fbtk_set_pos_and_size(gw->menu, FB_3DS_TOUCH_X, FB_3DS_SCREEN_HEIGHT,
			FB_3DS_TOUCH_WIDTH, FB_3DS_SCREEN_HEIGHT);
	fbtk_set_pos_and_size(gw->bookmarks_window, FB_3DS_TOUCH_X, FB_3DS_SCREEN_HEIGHT,
			FB_3DS_TOUCH_WIDTH, FB_3DS_SCREEN_HEIGHT);
	fbtk_set_pos_and_size(gw->bookmark_edit_window, FB_3DS_TOUCH_X, FB_3DS_SCREEN_HEIGHT,
			FB_3DS_TOUCH_WIDTH, FB_3DS_SCREEN_HEIGHT);
	fbtk_set_pos_and_size(gw->settings_window, FB_3DS_TOUCH_X, FB_3DS_SCREEN_HEIGHT,
			FB_3DS_TOUCH_WIDTH, FB_3DS_SCREEN_HEIGHT);
	fbtk_set_pos_and_size(gw->info_window, FB_3DS_TOUCH_X, FB_3DS_SCREEN_HEIGHT,
			FB_3DS_TOUCH_WIDTH, FB_3DS_SCREEN_HEIGHT);
	fb_3ds_apply_text_wrap(gw);
}
#endif

static void
create_normal_browser_window(struct gui_window *gw, int furniture_width)
{
	fbtk_widget_t *widget;
	fbtk_widget_t *toolbar;
	int statusbar_width = 0;
	int toolbar_height = nsoption_int(fb_toolbar_size);

#ifdef __3DS__
	create_3ds_browser_window(gw, furniture_width);
	return;
#endif

	NSLOG(netsurf, INFO, "Normal window");

	gw->window = fbtk_create_window(fbtk, 0, 0, 0, 0, 0);

	statusbar_width = nsoption_int(toolbar_status_size) *
		fbtk_get_width(gw->window) / 10000;

	/* toolbar */
	toolbar = create_toolbar(gw, 
				 toolbar_height, 
				 2, 
				 FB_FRAME_COLOUR, 
				 nsoption_charp(fb_toolbar_layout));
	gw->toolbar = toolbar;

	/* set the actually created toolbar height */
	if (toolbar != NULL) {
		toolbar_height = fbtk_get_height(toolbar);
	} else {
		toolbar_height = 0;
	}

	/* status bar */
	gw->status = fbtk_create_text(gw->window,
				      0,
				      fbtk_get_height(gw->window) - furniture_width,
				      statusbar_width, furniture_width,
				      FB_FRAME_COLOUR, FB_COLOUR_BLACK,
				      false);
	fbtk_set_handler(gw->status, FBTK_CBT_POINTERENTER, set_ptr_default_move, NULL);

	NSLOG(netsurf, INFO, "status bar %p at %d,%d", gw->status,
	      fbtk_get_absx(gw->status), fbtk_get_absy(gw->status));

	/* create horizontal scrollbar */
	gw->hscroll = fbtk_create_hscroll(gw->window,
					  statusbar_width,
					  fbtk_get_height(gw->window) - furniture_width,
					  fbtk_get_width(gw->window) - statusbar_width - furniture_width,
					  furniture_width,
					  FB_SCROLL_COLOUR,
					  FB_FRAME_COLOUR,
					  fb_scroll_callback,
					  gw);

	/* fill bottom right area */

	if (nsoption_bool(fb_osk) == true) {
		widget = fbtk_create_text_button(gw->window,
						 fbtk_get_width(gw->window) - furniture_width,
						 fbtk_get_height(gw->window) - furniture_width,
						 furniture_width,
						 furniture_width,
						 FB_FRAME_COLOUR, FB_COLOUR_BLACK,
						 fb_osk_click,
						 NULL);
		widget = fbtk_create_button(gw->window,
				fbtk_get_width(gw->window) - furniture_width,
				fbtk_get_height(gw->window) - furniture_width,
				furniture_width,
				furniture_width,
				FB_FRAME_COLOUR,
				&osk_image,
				fb_osk_click,
				NULL);
	} else {
		widget = fbtk_create_fill(gw->window,
					  fbtk_get_width(gw->window) - furniture_width,
					  fbtk_get_height(gw->window) - furniture_width,
					  furniture_width,
					  furniture_width,
					  FB_FRAME_COLOUR);

		fbtk_set_handler(widget, FBTK_CBT_POINTERENTER, set_ptr_default_move, NULL);
	}

	gw->bottom_right = widget;

	/* create vertical scrollbar */
	gw->vscroll = fbtk_create_vscroll(gw->window,
					  fbtk_get_width(gw->window) - furniture_width,
					  toolbar_height,
					  furniture_width,
					  fbtk_get_height(gw->window) - toolbar_height - furniture_width,
					  FB_SCROLL_COLOUR,
					  FB_FRAME_COLOUR,
					  fb_scroll_callback,
					  gw);

	/* browser widget */
	create_browser_widget(gw, toolbar_height, nsoption_int(fb_furniture_size));

	/* Give browser_window's user widget input focus */
	fbtk_set_focus(gw->browser);
}

static void
resize_normal_browser_window(struct gui_window *gw, int furniture_width)
{
	bool resized;
	int width, height;
	int statusbar_width;
	int toolbar_height = fbtk_get_height(gw->toolbar);

#ifdef __3DS__
	resize_3ds_browser_window(gw, furniture_width);
	return;
#endif

	/* Resize the main window widget */
	resized = fbtk_set_pos_and_size(gw->window, 0, 0, 0, 0);
	if (!resized)
		return;

	width = fbtk_get_width(gw->window);
	height = fbtk_get_height(gw->window);
	statusbar_width = nsoption_int(toolbar_status_size) * width / 10000;

	resize_toolbar(gw, toolbar_height, 2,
			nsoption_charp(fb_toolbar_layout));
	fbtk_set_pos_and_size(gw->status,
			0, height - furniture_width,
			statusbar_width, furniture_width);
	fbtk_reposition_hscroll(gw->hscroll,
			statusbar_width, height - furniture_width,
			width - statusbar_width - furniture_width,
			furniture_width);
	fbtk_set_pos_and_size(gw->bottom_right,
			width - furniture_width, height - furniture_width,
			furniture_width, furniture_width);
	fbtk_reposition_vscroll(gw->vscroll,
			width - furniture_width,
			toolbar_height, furniture_width,
			height - toolbar_height - furniture_width);
	resize_browser_widget(gw,
			0, toolbar_height,
			width - furniture_width,
			height - furniture_width - toolbar_height);
}

static void gui_window_add_to_window_list(struct gui_window *gw)
{
	gw->next = NULL;
	gw->prev = NULL;

	if (window_list == NULL) {
		window_list = gw;
	} else {
		window_list->prev = gw;
		gw->next = window_list;
		window_list = gw;
	}
}

static void gui_window_remove_from_window_list(struct gui_window *gw)
{
	struct gui_window *list;

	for (list = window_list; list != NULL; list = list->next) {
		if (list != gw)
			continue;

		if (list == window_list) {
			window_list = list->next;
			if (window_list != NULL)
				window_list->prev = NULL;
		} else {
			list->prev->next = list->next;
			if (list->next != NULL) {
				list->next->prev = list->prev;
			}
		}
		break;
	}
}


static struct gui_window *
gui_window_create(struct browser_window *bw,
		struct gui_window *existing,
		gui_window_create_flags flags)
{
	struct gui_window *gw;

#ifdef __3DS__
	if (fb_tabs_count() >= FB_3DS_MAX_TABS)
		return NULL;
#endif
	gw = calloc(1, sizeof(struct gui_window));

	if (gw == NULL)
		return NULL;

	gw->link_index = -1;
	gw->throbber_index = -1;

	/* associate the gui window with the underlying browser window
	 */
	gw->bw = bw;

	create_normal_browser_window(gw, nsoption_int(fb_furniture_size));

	gui_window_add_to_window_list(gw);
#ifdef __3DS__
	fb_3ds_status_update(gw);
	fb_start_page_update(gw);
	if (fb_active_window == NULL || (flags & GW_CREATE_FOREGROUND) != 0) {
		fb_tabs_activate(gw);
	} else {
		fbtk_set_mapping(gw->window, false);
		if (fb_active_window->tabs_panel->mapped)
			fb_tabs_show(fb_active_window, true);
	}
#else
	fbtk_set_mapping(gw->window, true);
#endif

	return gw;
}

static void
gui_window_destroy(struct gui_window *gw)
{
#ifdef __3DS__
	bool was_active = fb_active_window == gw;
	struct gui_window *replacement = gw->next != NULL ? gw->next : gw->prev;

	if (was_active)
		fb_active_window = NULL;
#endif
	gui_window_remove_from_window_list(gw);
	framebuffer_schedule(-1, throbber_advance, gw);
#ifdef __3DS__
	framebuffer_schedule(-1, fb_start_globe_tick, gw);
	framebuffer_schedule(-1, fb_3ds_status_update, gw);
	framebuffer_schedule(-1, fb_history_hide, gw);
	framebuffer_schedule(-1, fb_minimap_hide, gw);
	framebuffer_schedule(-1, fb_bookmarks_hold, gw);
	fb_bookmark_fade_stop(gw);
	framebuffer_schedule(-1, fb_stylus_hold, gw);
	if (gw->stylus_down) {
		if (gui_drag.grabbed_pointer)
			fbtk_tgrab_pointer(gw->browser);
		gui_drag.grabbed_pointer = false;
		gui_drag.state = GUI_DRAG_NONE;
	}
	if (gw->bookmark_tracking)
		fbtk_tgrab_pointer(gw->bookmark_list);
	fb_context_clear_image(gw);
	fb_context_clear_link(gw);
	free(gw->context_selection);
	free(gw->page_video_url);
#endif

	fbtk_destroy_widget(gw->window);

	free(gw);
#ifdef __3DS__
	if (was_active && replacement != NULL && !fb_complete)
		fb_tabs_activate(replacement);
#endif
}


/**
 * Invalidates an area of a framebuffer browser window
 *
 * \param g The netsurf window being invalidated.
 * \param rect area to redraw or NULL for the entire window area
 * \return NSERROR_OK on success or appropriate error code
 */
static nserror
fb_window_invalidate_area(struct gui_window *g, const struct rect *rect)
{
	struct browser_widget_s *bwidget = fbtk_get_userpw(g->browser);

	if (rect != NULL) {
		fb_queue_redraw(g->browser,
				rect->x0 + fb_3ds_page_offset_x(g) -
					bwidget->scrollx,
				rect->y0 - bwidget->scrolly + bwidget->origin_y,
				rect->x1 + fb_3ds_page_offset_x(g) -
					bwidget->scrollx,
				rect->y1 - bwidget->scrolly + bwidget->origin_y);
	} else {
		fb_queue_redraw(g->browser,
				0,
				0,
				fbtk_get_width(g->browser),
				fbtk_get_height(g->browser));
	}
	return NSERROR_OK;
}

static bool
gui_window_get_scroll(struct gui_window *g, int *sx, int *sy)
{
	struct browser_widget_s *bwidget = fbtk_get_userpw(g->browser);

#ifdef __3DS__
	float scale = browser_window_get_scale(g->bw);

	*sx = (int)roundf((bwidget->scrollx + bwidget->panx) / scale);
	*sy = (int)roundf((bwidget->scrolly + bwidget->pany) / scale);
#else
	*sx = bwidget->scrollx;
	*sy = bwidget->scrolly;
#endif

	return true;
}

/**
 * Set the scroll position of a framebuffer browser window.
 *
 * Scrolls the viewport to ensure the specified rectangle of the
 *   content is shown. The framebuffer implementation scrolls the contents so
 *   the specified point in the content is at the top of the viewport.
 *
 * \param gw gui_window to scroll
 * \param rect The rectangle to ensure is shown.
 * \return NSERROR_OK on success or apropriate error code.
 */
static nserror
gui_window_set_scroll(struct gui_window *gw, const struct rect *rect)
{
	struct browser_widget_s *bwidget = fbtk_get_userpw(gw->browser);

	assert(bwidget);

#ifdef __3DS__
	float scale = browser_window_get_scale(gw->bw);

	widget_scroll_x(gw, (int)roundf(rect->x0 * scale), true);
	widget_scroll_y(gw, (int)roundf(rect->y0 * scale), true);
#else
	widget_scroll_x(gw, rect->x0, true);
	widget_scroll_y(gw, rect->y0, true);
#endif

	return NSERROR_OK;
}


/**
 * Find the current dimensions of a framebuffer browser window content area.
 *
 * \param gw The gui window to measure content area of.
 * \param width receives width of window
 * \param height receives height of window
 * \return NSERROR_OK on sucess and width and height updated.
 */
static nserror
gui_window_get_dimensions(struct gui_window *gw, int *width, int *height)
{
#ifdef __3DS__
	/* In the standard mode, keep the layout width independent of zoom. */
	float scale = browser_window_get_scale(gw->bw);

	*width = gw->text_wrap ? FB_3DS_TOUCH_WIDTH :
			(int)ceilf((float)(gw->layout_width > 0 ?
				gw->layout_width : FB_3DS_TOP_WIDTH) * scale);
#else
	*width = fbtk_get_width(gw->browser);
#endif
	*height = fbtk_get_height(gw->browser);

	return NSERROR_OK;
}

static void
gui_window_update_extent(struct gui_window *gw)
{
	int w, h;
	browser_window_get_extents(gw->bw, true, &w, &h);

	fbtk_set_scroll_parameters(gw->hscroll, 0, w,
			fbtk_get_width(gw->browser), 100);

	fbtk_set_scroll_parameters(gw->vscroll, 0, h,
			fbtk_get_height(gw->browser), 100);
#ifdef __3DS__
	struct browser_widget_s *browser = fbtk_get_userpw(gw->browser);
	int x = gw->zoom_scroll_pending ? gw->zoom_scroll_x :
			browser->scrollx + browser->panx;
	int y = gw->zoom_scroll_pending ? gw->zoom_scroll_y :
			browser->scrolly + browser->pany;

	gw->zoom_scroll_pending = false;
	widget_scroll_x(gw, x, true);
	widget_scroll_y(gw, y, true);
#endif
}

static void
gui_window_set_status(struct gui_window *g, const char *text)
{
#ifdef __3DS__
	/* The 3DS toolbar uses throbber events for its Stop/Reload key. */
	(void)g;
	(void)text;
#else
	fbtk_set_text(g->status, text);
#endif
}

static void
gui_window_set_pointer(struct gui_window *g, gui_pointer_shape shape)
{
	switch (shape) {
	case GUI_POINTER_POINT:
		framebuffer_set_cursor(&hand_image);
		break;

	case GUI_POINTER_CARET:
		framebuffer_set_cursor(&caret_image);
		break;

	case GUI_POINTER_MENU:
		framebuffer_set_cursor(&menu_image);
		break;

	case GUI_POINTER_PROGRESS:
		framebuffer_set_cursor(&progress_image);
		break;

	case GUI_POINTER_MOVE:
		framebuffer_set_cursor(&move_image);
		break;

	default:
		framebuffer_set_cursor(&pointer_image);
		break;
	}
}

static nserror
gui_window_set_url(struct gui_window *g, nsurl *url)
{
	const char *address = nsurl_access(url);

	g->link_selected = false;
	g->link_index = -1;
	struct browser_widget_s *bwidget = fbtk_get_userpw(g->browser);
	bool blank = strcmp(address, "about:blank") == 0;
	if (bwidget != NULL) {
		bwidget->origin_y = blank ? 0 : 240;
		bwidget->scrolly = 0;
		bwidget->pany = 0;
	}
	fbtk_set_text(g->url, address);
	fb_3ds_url_display(g, address);
	fb_page_top_update(g);

	return NSERROR_OK;
}

static void
throbber_advance(void *pw)
{
	struct gui_window *g = pw;
	struct fbtk_bitmap *image;

	switch (g->throbber_index) {
	case 0:
		image = &throbber1;
		g->throbber_index = 1;
		break;

	case 1:
		image = &throbber2;
		g->throbber_index = 2;
		break;

	case 2:
		image = &throbber3;
		g->throbber_index = 3;
		break;

	case 3:
		image = &throbber4;
		g->throbber_index = 4;
		break;

	case 4:
		image = &throbber5;
		g->throbber_index = 5;
		break;

	case 5:
		image = &throbber6;
		g->throbber_index = 6;
		break;

	case 6:
		image = &throbber7;
		g->throbber_index = 7;
		break;

	case 7:
		image = &throbber8;
		g->throbber_index = 0;
		break;

	default:
		return;
	}

	if (g->throbber_index >= 0) {
		fbtk_set_bitmap(g->throbber, image);
#ifdef __3DS__
		fbtk_request_redraw(g->loading_strip);
#endif
		framebuffer_schedule(100, throbber_advance, g);
	}
}

static void
gui_window_start_throbber(struct gui_window *g)
{
	g->throbber_index = 0;
#ifdef __3DS__
	fb_video_page_clear(g);
	fbtk_request_redraw(g->loading_strip);
	if (g->reload != NULL) {
		fbtk_set_bitmap(g->reload, fb_3ds_chrome_icon(FB_ICON_STOP, true));
	}
#endif
	framebuffer_schedule(100, throbber_advance, g);
}

static void
gui_window_stop_throbber(struct gui_window *gw)
{
	gw->throbber_index = -1;
	fbtk_set_bitmap(gw->throbber, &throbber0);

#ifdef __3DS__
	fbtk_request_redraw(gw->loading_strip);
	if (gw->reload != NULL) {
		fbtk_set_bitmap(gw->reload, fb_3ds_chrome_icon(FB_ICON_RELOAD,
				!gw->start_panel->mapped));
	}
	fbtk_request_redraw(gw->security_badge);
	if (fb_active_window != NULL && fb_active_window->tabs_panel->mapped)
		fbtk_request_redraw(fb_active_window->tabs_list);
	fb_video_page_check(gw);
#endif

	fb_update_back_forward(gw);

}

static void
gui_window_remove_caret_cb(fbtk_widget_t *widget)
{
	struct browser_widget_s *bwidget = fbtk_get_userpw(widget);
	int c_x, c_y, c_h;

	if (fbtk_get_caret(widget, &c_x, &c_y, &c_h)) {
		/* browser window already had caret:
		 * redraw its area to remove it first */
		fb_queue_redraw(widget,
				c_x - bwidget->scrollx,
				c_y - bwidget->scrolly,
				c_x + 1 - bwidget->scrollx,
				c_y + c_h - bwidget->scrolly);
	}
}

static void
gui_window_place_caret(struct gui_window *g, int x, int y, int height,
		const struct rect *clip)
{
	struct browser_widget_s *bwidget = fbtk_get_userpw(g->browser);

	/* set new pos */
	fbtk_set_caret(g->browser, true, x, y, height,
			gui_window_remove_caret_cb);

	/* redraw new caret pos */
	fb_queue_redraw(g->browser,
			x + fb_3ds_page_offset_x(g) - bwidget->scrollx,
			y - bwidget->scrolly,
			x + 1 + fb_3ds_page_offset_x(g) - bwidget->scrollx,
			y + height - bwidget->scrolly);
}

static void
gui_window_remove_caret(struct gui_window *g)
{
	int c_x, c_y, c_h;

	if (fbtk_get_caret(g->browser, &c_x, &c_y, &c_h)) {
		/* browser window owns the caret, so can remove it */
		fbtk_set_caret(g->browser, false, 0, 0, 0, NULL);
	}
}

/**
 * process miscellaneous window events
 *
 * \param gw The window receiving the event.
 * \param event The event code.
 * \return NSERROR_OK when processed ok
 */
static nserror
gui_window_event(struct gui_window *gw, enum gui_window_event event)
{
	switch (event) {
#ifdef __3DS__
	case GW_EVENT_NEW_CONTENT:
		gw->zoom_scroll_pending = false;
		gw->last_tap_time = 0;
		fb_minimap_hide(gw);
		fb_stylus_cancel(gw);
		fb_link_clear(gw);
		fb_start_page_update(gw);
		fb_3ds_refresh_layout(gw, true);
		fb_video_page_check(gw);
		break;

	case GW_EVENT_PAGE_INFO_CHANGE:
		fbtk_request_redraw(gw->security_badge);
		break;
#endif
	case GW_EVENT_UPDATE_EXTENT:
		gui_window_update_extent(gw);
		break;

	case GW_EVENT_REMOVE_CARET:
		gui_window_remove_caret(gw);
		break;

	case GW_EVENT_START_THROBBER:
		gui_window_start_throbber(gw);
		break;

	case GW_EVENT_STOP_THROBBER:
		gui_window_stop_throbber(gw);
		break;

	default:
		break;
	}
	return NSERROR_OK;
}

static struct gui_window_table framebuffer_window_table = {
	.create = gui_window_create,
	.destroy = gui_window_destroy,
	.invalidate = fb_window_invalidate_area,
	.get_scroll = gui_window_get_scroll,
	.set_scroll = gui_window_set_scroll,
	.get_dimensions = gui_window_get_dimensions,
#ifdef __3DS__
	.get_content_dimensions = fb_3ds_get_content_dimensions,
#endif
	.event = gui_window_event,

	.set_url = gui_window_set_url,
	.set_status = gui_window_set_status,
	.set_pointer = gui_window_set_pointer,
	.place_caret = gui_window_place_caret,
};


static struct gui_misc_table framebuffer_misc_table = {
	.schedule = framebuffer_schedule,

	.quit = gui_quit,
};

/**
 * Entry point from OS.
 *
 * /param argc The number of arguments in the string vector.
 * /param argv The argument string vector.
 * /return The return code to the OS
 */
#ifdef __3DS__
/* The default 32 KB main stack is too small for FFmpeg's H.264 decoder. */
u32 __stacksize__ = 0x40000;
#endif

#if defined(__3DS__) && defined(WITH_FS_BACKING_STORE)
static struct gui_llcache_table framebuffer_cache;

static nserror framebuffer_init_cache(const struct llcache_store_parameters *parameters)
{
	struct llcache_store_parameters local = *parameters;
	nserror error;

	/* Only the browser-owned directory may be rebuilt by the cache. */
	local.path = FB_HTTP_CACHE_DIR;
	error = filesystem_llcache_table->initialise(&local);
	if (error != NSERROR_OK) {
		NSLOG(netsurf, WARNING, "SD cache unavailable, using memory cache");
		framebuffer_cache = *null_llcache_table;
		return framebuffer_cache.initialise(parameters);
	}
	return NSERROR_OK;
}
#endif

int
main(int argc, char** argv)
{
	struct browser_window *bw;
	char *options;
	char *messages;
	nsurl *url;
	nserror ret;
	nsfb_t *nsfb;
	struct netsurf_table framebuffer_table = {
		.misc = &framebuffer_misc_table,
		.window = &framebuffer_window_table,
		.corewindow = framebuffer_core_window_table,
		.clipboard = framebuffer_clipboard_table,
		.fetch = framebuffer_fetch_table,
		.utf8 = framebuffer_utf8_table,
		.bitmap = framebuffer_bitmap_table,
		.layout = framebuffer_layout_table,
	};

#if defined(__3DS__) && defined(WITH_FS_BACKING_STORE)
	framebuffer_cache = *filesystem_llcache_table;
	framebuffer_cache.initialise = framebuffer_init_cache;
	framebuffer_table.llcache = &framebuffer_cache;
#endif
	ret = netsurf_register(&framebuffer_table);
	if (ret != NSERROR_OK) {
		die("NetSurf operation table failed registration");
	}

	Result rfsRes = romfsInit();

	respaths = fb_init_resource_path(NETSURF_FB_RESPATH":"NETSURF_FB_FONTPATH);


	/* initialise logging. Not fatal if it fails but not much we
	 * can do about it either.
	 */
	nslog_init(nslog_stream_configure, &argc, argv);
	if(rfsRes){
		NSLOG(netsurf,WARN,"ROMFS: %d",rfsRes);
	}

	/* user options setup */
	ret = nsoption_init(set_defaults, &nsoptions, &nsoptions_default);
	if (ret != NSERROR_OK) {
		die("Options failed to initialise");
	}
	options = filepath_find(respaths, "Choices");
	nsoption_read(options, nsoptions);
	free(options);
#ifdef __3DS__
	FILE *js_options = fopen(FB_JAVASCRIPT_FILE, "r");
	if (js_options != NULL) {
		int value = fgetc(js_options);
		fclose(js_options);
		if (value == '0' || value == '1')
			nsoption_set_bool(enable_javascript, value == '1');
	}
#endif
	nsoption_commandline(&argc, argv, nsoptions);

	/* message init */
	messages = filepath_find(respaths, "Messages");
        ret = messages_add_from_file(messages);
	free(messages);
	if (ret != NSERROR_OK) {
		fprintf(stderr, "Message translations failed to load\n");
	}

	/* common initialisation */
	ret = netsurf_init(NULL);
	if (ret != NSERROR_OK) {
		die("NetSurf failed to initialise");
	}

	/* Override, since we have no support for non-core SELECT menu */
	nsoption_set_bool(core_select_menu, true);

	if (process_cmdline(argc,argv) != true)
		die("unable to process command line.\n");

	nsfb = framebuffer_initialise(fename, fewidth, feheight, febpp);
	if (nsfb == NULL)
		die("Unable to initialise framebuffer");

	framebuffer_set_cursor(&pointer_image);

	if (fb_font_init() == false)
		die("Unable to initialise the font system");

	fbtk = fbtk_init(nsfb);

#ifndef __3DS__
	fbtk_enable_oskb(fbtk);
#endif

	urldb_load_cookies(nsoption_charp(cookie_file));
#ifdef __3DS__
	urldb_load(FB_HISTORY_FILE);
#endif

	/* create an initial browser window */

	NSLOG(netsurf, INFO, "calling browser_window_create");

	ret = nsurl_create(feurl, &url);
	if (ret == NSERROR_OK) {
		ret = browser_window_create(BW_CREATE_HISTORY,
					      url,
					      NULL,
					      NULL,
					      &bw);
		nsurl_unref(url);
	}
	if (ret != NSERROR_OK) {
		fb_warn_user("Errorcode:", messages_get_errorcode(ret));
	} else {
		framebuffer_run();

#ifdef __3DS__
		fb_video_close();
		while (window_list != NULL)
			browser_window_destroy(window_list->bw);
#else
		browser_window_destroy(bw);
#endif
	}

	netsurf_exit();

	if (fb_font_finalise() == false)
		NSLOG(netsurf, INFO, "Font finalisation failed.");

	romfsExit();

	/* finalise options */
	nsoption_finalise(nsoptions, nsoptions_default);

	/* finalise logging */
	nslog_finalise();

	return 0;
}

void gui_resize(fbtk_widget_t *root, int width, int height)
{
	struct gui_window *gw;
	nsfb_t *nsfb = fbtk_get_nsfb(root);

#ifdef __3DS__
	/* The 3DS screens have fixed dimensions. */
	(void)root;
	(void)width;
	(void)height;
	(void)nsfb;
	(void)gw;
	return;
#endif

	/* Enforce a minimum */
	if (width < 300)
		width = 300;
	if (height < 200)
		height = 200;

	if (framebuffer_resize(nsfb, width, height, febpp) == false) {
		return;
	}

	fbtk_set_pos_and_size(root, 0, 0, width, height);

	fewidth = width;
	feheight = height;

	for (gw = window_list; gw != NULL; gw = gw->next) {
		resize_normal_browser_window(gw,
				nsoption_int(fb_furniture_size));
	}

	fbtk_request_redraw(root);
}


/*
 * Local Variables:
 * c-basic-offset:8
 * End:
 */
