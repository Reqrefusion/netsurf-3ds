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
#include "netsurf/browser.h"
#include "netsurf/browser_window.h"
#include "netsurf/bitmap.h"
#include "netsurf/content.h"
#include "netsurf/keypress.h"
#include "desktop/browser_history.h"
#include "desktop/version.h"
#include "netsurf/plotters.h"
#include "netsurf/window.h"
#include "netsurf/misc.h"
#include "netsurf/netsurf.h"
#include "netsurf/search.h"
#include "netsurf/clipboard.h"
#include "netsurf/download.h"
#include "netsurf/cookie_db.h"
#include "desktop/search.h"
#include "desktop/download.h"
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
#include "content/handlers/html/html.h"
#include "content/handlers/html/html_save.h"
#include "desktop/textarea.h"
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
#define FB_3DS_STATUS_RULE_HEIGHT  6
#define FB_3DS_URLBAR_HEIGHT      38
#define FB_3DS_URLBAR_RELOAD_WIDTH 46
#define FB_3DS_URLBAR_INSET_X      3
#define FB_3DS_URLBAR_INSET_Y      3
#define FB_3DS_URLBAR_RADIUS       4
#define FB_3DS_URLBAR_HINT         "Enter a URL or search term"
#define FB_3DS_URLBAR_Y          FB_3DS_SCREEN_HEIGHT
#define FB_3DS_TOOLBAR_HEIGHT     28
#define FB_3DS_TOOLBAR_Y          (2 * FB_3DS_SCREEN_HEIGHT - FB_3DS_TOOLBAR_HEIGHT)
#define FB_3DS_START_Y           (FB_3DS_URLBAR_Y + FB_3DS_URLBAR_HEIGHT)
#define FB_3DS_START_HEIGHT      (FB_3DS_TOOLBAR_Y - FB_3DS_START_Y)
#define FB_SETTINGS_SELECT_MS     83
#define FB_3DS_PAGE_HEIGHT        (2 * FB_3DS_SCREEN_HEIGHT - FB_3DS_STATUS_HEIGHT)
/* Chrome colours in libnsfb ABGR order. */
#define FB_3DS_CHROME_BG          0xFF362D26
#define FB_3DS_CHROME_EDGE        0xFFB4ACA5
#define FB_3DS_TOOLBAR_BG         0xFFF4F3F2
#define FB_3DS_TOOLBAR_SHADE      0xFFD9D6D2
#define FB_3DS_CONTROL_EDGE       0xFFABA49D
#define FB_3DS_CONTROL_LIGHT      0xFFFAF9F8
#define FB_3DS_CONTROL_SHADE      0xFFE2DED9
#define FB_3DS_TOOLBAR_RULE       0xFFC4BBB4
#define FB_3DS_TOOLBAR_SEAM       0xFFDCD5D1
#define FB_3DS_START_BG           0xFFFCFBFA
#define FB_3DS_ADDRESS_BG         0xFFFFFFFF
#define FB_3DS_BUTTON_BG          0xFFFFFFFF
#define FB_3DS_BUTTON_BORDER      0xFFD0C6BF
#define FB_3DS_KEY_SHADOW         0xFFE8E8E8
#define FB_3DS_MENU_BG            0xFFFFFFFF
#define FB_3DS_MENU_HEADER        0xFFEEE9E5
#define FB_3DS_MENU_TEXT          0xFF322821
#define FB_3DS_MENU_ROW           0xFFFFFFFF
#define FB_3DS_PANEL_BG           0xFFF8F5F3
#define FB_3DS_PANEL_RULE         0xFFD3CCC8
#define FB_3DS_MENU_BUTTON        0xFFF7F2ED
#define FB_3DS_STATUS_BG          0xFFFCFBFA
#define FB_3DS_STATUS_PRIMARY     0xFF30251E
#define FB_3DS_STATUS_MUTED       0xFF73665A
#define FB_3DS_ACCENT            0xFFAB7527
#define FB_3DS_ACCENT_LIGHT      0xFFFBECDD
#define FB_3DS_NEW_TAB           0xFFA37541
#define FB_3DS_STATUS_BLUE       0xFFAC7C3B
#define FB_3DS_STATUS_DIVIDER    0xFFD0D0D0
#define FB_3DS_ICON_INK           0xFF3F3328
#define FB_3DS_ICON_MUTED         0xFF9A8E83
#define FB_3DS_TOOL_FACE         0xFFF7F2ED
#define FB_3DS_TOOL_TILE         0xFFF7ECDF
#define FB_3DS_TOOL_EDGE         0xFFD7CCC2
#define FB_3DS_DIALOG_BG          0xFFF9F7F6
#define FB_3DS_DIALOG_FRAME       0xFF5E4E44
#define FB_3DS_DIALOG_ACCENT      0xFFF3D9BC
#define FB_3DS_DIALOG_TEXT        0xFF322821
#define FB_3DS_CONFIG_BG          0xFFE8E8E8
#define FB_3DS_CONFIG_CARD        0xFFC3C3C3
#define FB_3DS_CONFIG_FACE        0xFFE5E5E5
#define FB_3DS_CONFIG_TEXT        0xFF202020
#define FB_3DS_CONFIG_LINE        0xFFA8A8A8
#define FB_3DS_CONFIG_ACCENT      0xFFFFF37E
#define FB_3DS_CONFIG_ACCENT_EDGE 0xFFFFB400
#define FB_3DS_CONFIG_HELP_INK    0xFFE6A528
#define FB_3DS_CONFIG_DARK        0xFF74665D
#define FB_3DS_TAB_TOP         0xFFA66F29
#define FB_3DS_TAB_BOTTOM      0xFF7A501C
#define FB_3DS_STYLUS_HOLD_MS     480
#define FB_3DS_GLOBE_PERIOD_MS   13200
#define FB_3DS_GLOBE_FRAME_MS       33
#define FB_3DS_HOME_BG           0xFFFCFBFA
#define FB_3DS_GLOBE_FACE        0xFFFFFFFF
#define FB_3DS_GLOBE_LINES       0xFFFBE5C9
#define FB_3DS_GLOBE_FAR_LINES   0xFFFFFAEC
#define FB_3DS_ACTION_BG         0xFFF7F6F4
#define FB_3DS_ACTION_BORDER     0xFFACA49C
#define FB_3DS_ACTION_SURFACE    0xFFF5F5F5
#define FB_3DS_ACTION_RIM        0xFF929292
#define FB_3DS_ACTION_RULE       0xFFACACAC
#define FB_3DS_ACTION_INACTIVE   0xFF9C9C9C
#define FB_3DS_ACTION_ICON_INK   0xFFBEAA3C
#define FB_3DS_ACTION_ICON_MUTED 0xFFE6E0C2
#define FB_3DS_ACTION_CHECKED    0xFF907B25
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
#define FB_ACTION_WIDTH            256
#define FB_ACTION_RIGHT_GAP          4
#define FB_ACTION_ADDRESS_HEIGHT    36
#define FB_3DS_MENU_KEYS_HEIGHT     24
#define FB_ACTION_TOP_PADDING        8
#define FB_ACTION_ROW_HEIGHT        30
#define FB_ACTION_FOOTER_HEIGHT     18
#define FB_ACTION_LABEL_X           39
#define FB_ACTION_TOGGLE_X          (FB_ACTION_WIDTH - 42)
#define FB_ACTION_TOGGLE_SIZE       18
#define FB_ACTION_AREA_HEIGHT      (6 + FB_ACTION_TOP_PADDING + \
				    4 * FB_ACTION_ROW_HEIGHT + FB_ACTION_FOOTER_HEIGHT)
#define FB_PANEL_FOOTER_Y         203
#define FB_TAB_HEADER_HEIGHT 10
#define FB_TAB_LIST_WIDTH 296
#define FB_TAB_COLUMNS(n) ((n) <= 5 ? 1 : 2)
#define FB_TAB_ROW(n) ((n) <= 5 ? 31 : 26)
#define FB_TAB_POPUP_WIDTH        (FB_TAB_LIST_WIDTH + 20)
#define FB_TAB_FOOTER_HEIGHT      43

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
enum fb_cue { CUE_TAP, CUE_KEY, CUE_OPEN, CUE_BACK, CUE_ERROR, CUE_COUNT };
#define FB_UI_SOUND_SAMPLES 4096
static const unsigned cue_length[CUE_COUNT] = {880, 530, 1900, 1600, 3960};

static int16_t *fb_ui_sound_pcm;
static ndspWaveBuf fb_ui_sound_buffer[CUE_COUNT];
static bool fb_ui_sound_attempted;
static bool fb_ui_csnd;
static struct {
	struct nsurl *url;
	time_t last_visit;
	int row_top;
	bool starts_day;
} fb_recent_history[FB_HISTORY_LIMIT];
static int fb_recent_history_count;
static int fb_recent_history_height;
static int fb_edit_index = -1;
static struct gui_window *fb_active_window;

/* Positions are persisted on the SD card. Append new engines at the end. */
static int fb_search_engine;
static const struct {
	const char *name, *url;
} fb_providers[] = {
	{ "Google", "https://www.google.com/search?q=%s" },
	{ "Yahoo", "https://search.yahoo.com/search?p=%s" },
	{ "Naver", "https://search.naver.com/search.naver?query=%s" },
	{ "DuckDuckGo", "https://html.duckduckgo.com/html/?q=%s" }
};
#define FB_PROVIDER_COUNT (sizeof(fb_providers) / sizeof(fb_providers[0]))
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
static bool fb_video_banner_visible(const struct gui_window *gw);
static void fb_video_banner_draw(struct gui_window *gw,
		fbtk_widget_t *widget);
static bool fb_video_banner_at(struct gui_window *gw, int x, int y);
static void fb_3ds_update_scroll_arrows(struct gui_window *gw);
static void fb_start_top_draw(struct gui_window *gw, fbtk_widget_t *widget);
static void fb_page_top_update(struct gui_window *gw);
static void fb_start_globe_tick(void *pw);
static void fb_start_globe_update(struct gui_window *gw);
static void fb_motion_draw(bool redrawn);
static void fb_menu_show(struct gui_window *gw, bool show);
static struct nsurl *fb_bookmarkable_url(struct gui_window *gw);
static void fb_settings_show(struct gui_window *gw, bool show);
static bool fb_settings_control(struct gui_window *gw, const nsfb_event_t *event);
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
static void fb_preview_background(nsfb_t *, const nsfb_bbox_t *, int);
static void fb_3ds_zoom(struct gui_window *gw, int direction);
static float fb_3ds_fit_scale(struct gui_window *gw);
static void fb_3ds_update_zoom_buttons(struct gui_window *gw);
static bool fb_3ds_double_tap(struct gui_window *gw, int x, int y, int doc_x,
		int doc_y, uint64_t time, bool *on_link);
static void fb_minimap_show(struct gui_window *gw);
static void fb_context_close(struct gui_window *gw);
static void fb_stylus_hold(void *pw);
static void fb_stylus_release(struct gui_window *gw, int x, int y);
static void fb_stylus_cancel(struct gui_window *gw);
static void fb_find_show(struct gui_window *gw, bool show);
static int fb_find_button_click(fbtk_widget_t *widget, fbtk_callback_info *cbi);
static void fb_start_shortcuts_refresh(struct gui_window *gw);
static void fb_start_page_update(struct gui_window *gw);
static void fb_3ds_error_dialog(const char *warning, const char *detail);
static void fb_start_favicon(nsfb_t *surface, int x, int y, const char *label,
		const nsfb_bbox_t *clip);
static void fb_tabs_show(struct gui_window *gw, bool show);
static void fb_tabs_activate(struct gui_window *gw);
static void fb_3ds_page_keyboard_open(struct gui_window *gw);
static void fb_3ds_page_keyboard_close(struct gui_window *gw);
static nserror fb_tabs_open(struct gui_window *gw, struct nsurl *url, bool foreground);
static struct gui_window *fb_tab_at(int index, int count);
static struct fbtk_bitmap *fb_3ds_mono_icon(struct fbtk_bitmap *source);
static void fb_preview_badge(nsfb_t *surface, int x, int y);
static int fb_tabs_toggle_click(fbtk_widget_t *widget, fbtk_callback_info *cbi);
static void fb_controls_text(const struct rect *clip, int x, int y,
		int pixels, colour foreground, const char *label);
static void fb_fill_round_rect(nsfb_t *surface, int x, int y, int width,
		int height, int radius, colour fill);
static void fb_spaced_label(nsfb_t *surface, nsfb_bbox_t *visible, int x0,
		int y0, int x1, int y1, int size, colour ink, const char *label, bool centered);
static plot_font_style_t fb_config_font(int size, colour ink);
static void fb_draw_confirmation(nsfb_t *surface, nsfb_bbox_t *area,
		const char *const *lines, size_t count, const char *accept);

static bool
fb_3ds_full_panel_visible(const struct gui_window *gw)
{
	return gw->bookmarks_window->mapped || gw->bookmark_edit_window->mapped ||
	       gw->settings_window->mapped || gw->info_window->mapped ||
	       gw->context_panel->mapped ||
	       (gw->download_panel != NULL && gw->download_panel->mapped);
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
fb_3ds_page_paint_width(struct gui_window *gw)
{
	int content_width, content_height;
	int layout_width = gw->layout_width > 0 ? gw->layout_width : FB_3DS_TOP_WIDTH;
	float scale = browser_window_get_scale(gw->bw);
	int width = (int)ceilf(layout_width * (scale > 0.0f ? scale : 1.0f));

	if (browser_window_get_extents(gw->bw, true, &content_width, &content_height) == NSERROR_OK)
		width = max(width, content_width);
	return width;
}

static int
fb_3ds_visible_page_bottom(const struct gui_window *gw)
{
	if (gw->start_page_shown || fb_3ds_full_panel_visible(gw) ||
	    fbtk_osk_visible())
		return FB_3DS_SCREEN_HEIGHT;
	if (gw->toolbar != NULL && !gw->toolbar->mapped)
		return 2 * FB_3DS_SCREEN_HEIGHT;
	return FB_3DS_TOOLBAR_Y;
}

static void
fb_3ds_update_toolbar(struct gui_window *gw)
{
	bool visible = (gw->find_bar == NULL || !gw->find_bar->mapped) &&
			(gw->menu->mapped || gw->tabs_panel->mapped ||
			(!fb_3ds_full_panel_visible(gw) &&
			 (gw->start_page_shown || gw->network_error || !gw->toolbar_hidden)));

	if (gw->toolbar->mapped != visible) {
		fbtk_set_mapping(gw->toolbar, visible);
		fb_browser_force_redraw(gw);
	}
	fb_3ds_update_scroll_arrows(gw);
	fb_minimap_show(gw);
	fb_page_top_update(gw);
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
	int origin_y; /**< Page origin relative to the browser widget. */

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

#ifdef __3DS__
static void
fb_3ds_update_scroll_arrows(struct gui_window *gw)
{
	struct browser_widget_s *bwidget;
	bool show;
	int bottom;
	int y;

	if (gw == NULL || gw->browser == NULL)
		return;
	bwidget = fbtk_get_userpw(gw->browser);
	show = bwidget != NULL && bwidget->origin_y == 0 &&
			!gw->start_page_shown && !gw->network_error &&
			!fb_3ds_overlay_visible(gw) && !fbtk_osk_visible() &&
			!fb_video_active();
	if (gw->scroll_up != NULL && gw->scroll_up->mapped != show)
		fbtk_set_mapping(gw->scroll_up, show);
	if (gw->scroll_down != NULL && gw->scroll_down->mapped != show)
		fbtk_set_mapping(gw->scroll_down, show);
	if (!show || gw->scroll_down == NULL)
		return;
	bottom = fb_3ds_visible_page_bottom(gw);
	if (fb_video_banner_visible(gw))
		bottom -= 29;
	y = max(FB_3DS_SCREEN_HEIGHT + 20, bottom - 15);
	if (fbtk_get_absy(gw->scroll_down) != y) {
		fbtk_set_pos_and_size(gw->scroll_down,
				FB_3DS_TOUCH_X + FB_3DS_TOUCH_WIDTH - 24,
				y, 22, 11);
		fb_browser_force_redraw(gw);
	}
}
#endif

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
	int axis; /* 0 undecided, 1 horizontal pan, 2 vertical pan */
	float vel_x;
	float vel_y;
	bool moved;
	bool form_target;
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
#ifdef __3DS__
	fb_3ds_error_dialog(warning, detail);
#endif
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

	int min_scroll = 0;
#ifdef __3DS__
	if (gw->network_error) {
		bwidget->pany = 0;
		return;
	}
#endif
#ifdef __3DS__
	/* Allow the first row of a top-first document to reach the touch
	 * screen, even when the whole document fits in the two displays. */
	if (content_height > 0 && !gw->start_page_shown)
		min_scroll = min(0, bwidget->origin_y + fbtk_get_absy(gw->browser)
				- FB_3DS_SCREEN_HEIGHT);
	/* The toolbar overlays the page without changing its layout. */
	if (gw->toolbar != NULL && gw->toolbar->mapped)
		height -= FB_3DS_TOOLBAR_HEIGHT;
#endif
	bwidget->pany = max(min_scroll, min(bwidget->scrolly + bwidget->pany,
			max(0, content_height + bwidget->origin_y - height))) -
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
	/* The page blit covers the chrome column; repaint the fixed arrows
	 * so they do not disappear until the next full redraw. */
	if (gw->scroll_up != NULL)
		fbtk_request_redraw(gw->scroll_up);
	if (gw->scroll_down != NULL)
		fbtk_request_redraw(gw->scroll_down);
}

/* Gesture constants measured from the original browser: an 11 px
 * cumulative drag starts panning, sub-4 px per frame motion is swallowed,
 * the axis lock ratio is 1.73 and a 128 px cross-axis drag releases it. */
#define FB_3DS_TAP_SLOP    11
#define FB_3DS_DRAG_JITTER  4
#define FB_3DS_AXIS_LOCK    1.73f
#define FB_3DS_AXIS_RELEASE 128

static bool
fb_stylus_pan(struct gui_window *gw, int x, int y)
{
	int adx = abs(x - gui_drag.x);
	int ady = abs(y - gui_drag.y);

	if (gui_drag.state == GUI_DRAG_PRESSED &&
	    (adx > FB_3DS_TAP_SLOP || ady > FB_3DS_TAP_SLOP)) {
		framebuffer_schedule(-1, fb_stylus_hold, gw);
		gui_drag.state = GUI_DRAG_SCROLL;
		gui_drag.last_x = gui_drag.x;
		gui_drag.last_y = gui_drag.y;
		gui_drag.axis = 0;
	}
	if (gui_drag.state != GUI_DRAG_SCROLL)
		return false;
	/* Stylus jitter: ignore per-frame motion under 4 px. */
	if (abs(x - gui_drag.last_x) < FB_3DS_DRAG_JITTER &&
	    abs(y - gui_drag.last_y) < FB_3DS_DRAG_JITTER)
		return true;
	/* Axis lock: pick the dominant axis at a 1.73 ratio and release it
	 * once the other axis has accumulated 128 px. */
	if (gui_drag.axis == 0) {
		if (adx > ady * FB_3DS_AXIS_LOCK)
			gui_drag.axis = 1;
		else if (ady > adx * FB_3DS_AXIS_LOCK)
			gui_drag.axis = 2;
	} else if ((gui_drag.axis == 1 && ady > FB_3DS_AXIS_RELEASE) ||
		   (gui_drag.axis == 2 && adx > FB_3DS_AXIS_RELEASE)) {
		gui_drag.axis = 0;
	}
	/* Let an overflow container under the stylus consume horizontal
	 * movement first. Never transfer its velocity to the outer page. */
	if (gui_drag.axis == 1) {
		struct browser_widget_s *bw = fbtk_get_userpw(gw->browser);
		float scale = browser_window_get_scale(gw->bw);
		int dx = gui_drag.last_x - x;
		if (scale > 0) dx = (int)roundf(dx / scale);
		if (dx && browser_window_scroll_at_point(gw->bw,
				gui_drag.x + bw->scrollx + bw->panx - fb_3ds_page_offset_x(gw),
				gui_drag.y + bw->scrolly + bw->pany - bw->origin_y,
				dx, 0)) {
			gui_drag.vel_x = gui_drag.vel_y = 0;
			gui_drag.last_x = x;
			gui_drag.last_y = y;
			fbtk_request_redraw(gw->browser);
			return true;
		}
	}
	fb_3ds_pan_page(gw,
			gui_drag.axis == 2 ? 0 : gui_drag.last_x - x,
			gui_drag.axis == 1 ? 0 : gui_drag.last_y - y);
	/* Track velocity for the inertial scroll (EMA 0.4 / 0.6). */
	gui_drag.vel_x = gui_drag.vel_x * 0.6f +
			(gui_drag.last_x - x) * 0.4f;
	gui_drag.vel_y = gui_drag.vel_y * 0.6f +
			(gui_drag.last_y - y) * 0.4f;
	gui_drag.last_x = x;
	gui_drag.last_y = y;
	return true;
}

/* Inertial scrolling using the original scroll core constants:
 * friction 0.06, start threshold 0.4, stop epsilon 1e-4, integration 0.5
 * and a -0.5 rubber band when the page hits its edge. */
#define FB_SCROLL_FRICTION     0.06f
#define FB_SCROLL_THRESHOLD    0.4f
#define FB_SCROLL_EPSILON      1e-4f
#define FB_SCROLL_INTEGRATION  0.5f
#define FB_SCROLL_RUBBER      (-0.5f)
#define FB_SCROLL_FRAME_MS     16

static void
fb_inertia_tick(void *pw)
{
	struct gui_window *gw = pw;
	struct browser_widget_s *bwidget = fbtk_get_userpw(gw->browser);
	int before_x = bwidget != NULL ? bwidget->scrollx : 0;
	int before_y = bwidget != NULL ? bwidget->scrolly : 0;
	int dx = (int)(gui_drag.vel_x * FB_SCROLL_INTEGRATION);
	int dy = (int)(gui_drag.vel_y * FB_SCROLL_INTEGRATION);

	if (gui_drag.state != GUI_DRAG_NONE ||
	    (fabsf(gui_drag.vel_x) < FB_SCROLL_EPSILON &&
	     fabsf(gui_drag.vel_y) < FB_SCROLL_EPSILON)) {
		gui_drag.vel_x = 0;
		gui_drag.vel_y = 0;
		return;
	}
	if (dx != 0 || dy != 0)
		fb_3ds_pan_page(gw, dx, dy);
	if (bwidget != NULL) {
		if (bwidget->scrollx == before_x && dx != 0)
			gui_drag.vel_x *= FB_SCROLL_RUBBER;
		if (bwidget->scrolly == before_y && dy != 0)
			gui_drag.vel_y *= FB_SCROLL_RUBBER;
	}
	gui_drag.vel_x *= (1.0f - FB_SCROLL_FRICTION);
	gui_drag.vel_y *= (1.0f - FB_SCROLL_FRICTION);
	framebuffer_schedule(FB_SCROLL_FRAME_MS, fb_inertia_tick, gw);
}

static void
fb_inertia_start(struct gui_window *gw)
{
	if (fabsf(gui_drag.vel_x) < FB_SCROLL_THRESHOLD &&
	    fabsf(gui_drag.vel_y) < FB_SCROLL_THRESHOLD)
		return;
	framebuffer_schedule(FB_SCROLL_FRAME_MS, fb_inertia_tick, gw);
}

/* Find the deepest box containing a point. Box coordinates are relative
 * to the parent, so the offsets accumulate while descending. */
static struct box *
fb_box_at_point(struct box *box, int x, int y, int offset_x, int offset_y)
{
	struct box *found;

	for (; box != NULL; box = box->next) {
		int box_x = offset_x + box->x;
		int box_y = offset_y + box->y;

		if (x < box_x || x >= box_x + box->width ||
		    y < box_y || y >= box_y + box->height) {
			continue;
		}

		found = fb_box_at_point(box->children, x, y, box_x, box_y);
		return found != NULL ? found : box;
	}
	return NULL;
}

static bool
fb_box_is_canvas(struct box *box)
{
	dom_string *name = NULL;
	bool canvas = false;

	if (box == NULL || box->node == NULL)
		return false;
	if (dom_node_get_node_name(box->node, &name) == DOM_NO_ERR &&
	    name != NULL) {
		canvas = dom_string_length(name) == 6 &&
			 strncasecmp(dom_string_data(name), "canvas",
					sizeof("canvas") - 1) == 0;
		dom_string_unref(name);
	}
	return canvas;
}

/* Should a stylus press at this point drive the content (press, drag,
 * release) instead of panning the page? Canvas drawing and form gadgets
 * need the continuous press to reach them. */
static bool
fb_stylus_drag_target(struct gui_window *gw, int x, int y, bool *form)
{
	struct browser_window_features features;
	struct hlcache_handle *content;
	float scale;

	*form = false;
	if (browser_window_get_features(gw->bw, x, y, &features) == NSERROR_OK &&
	    features.form_features != CTX_FORM_NONE) {
		*form = true;
		return true;
	}

	content = browser_window_get_content(gw->bw);
	if (content == NULL || content_get_type(content) != CONTENT_HTML)
		return false;

	scale = browser_window_get_scale(gw->bw);
	if (scale <= 0.0f)
		scale = 1.0f;
	struct box *hit = fb_box_at_point(html_get_box_tree(content),
			(int)(x / scale), (int)(y / scale), 0, 0);
	for (struct box *b = hit; b; b = b->parent) {
		const char *action = css_computed_tokens(b->style, CSS_PROP_TOUCH_ACTION);
		if ((action && !strcasecmp(action, "none")) || fb_box_is_canvas(b))
			return true;
	}
	return false;
}
#endif

#ifdef __3DS__
/* One circular buffer for the foreground tab only. Index by document
 * row so a scroll never requires moving data within the cache. */
static struct {
	struct gui_window *owner;
	uint8_t *data;
	int y, bottom, pitch;
	bool moving;
} page_rows;

static void page_rows_copy(uint8_t *pixels, int first, int end,
		int scroll, int pitch, bool save)
{
	for (int y = first; y < end; y++) {
		int row = ((unsigned)y + (unsigned)scroll) % FB_3DS_PAGE_HEIGHT;
		uint8_t *cache = page_rows.data + row * pitch;
		uint8_t *screen = pixels + y * pitch;
		if (save)
			memcpy(cache, screen, pitch);
		else
			memcpy(screen, cache, pitch);
	}
}
#endif

static void
fb_pan(fbtk_widget_t *widget,
       struct browser_widget_s *bwidget,
       struct browser_window *bw,
       struct gui_window *gw)
{
#ifdef __3DS__
	/* Reuse clean document rows in fb_redraw. The visible framebuffer
	 * here already contains the arrows, minimap and other overlays. */
	if (bwidget->redraw_required || bwidget->panx)
		page_rows.owner = NULL;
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

#ifdef __3DS__
	if (gw->network_error) {
		/* The recovery actions belong to the address row and toolbar. */
		const char *lines[] = { "Error Code:  032-1007", "Unable to display page." };
		nsfb_bbox_t saved, area = bwidget->redraw_box;
		nsfb_plot_get_clip(nsfb, &saved);
		area.y0 = max(area.y0, FB_3DS_SCREEN_HEIGHT);
		if (area.y0 < area.y1) {
			int cx = FB_3DS_TOUCH_X + FB_3DS_TOUCH_WIDTH / 2;
			int cy = FB_3DS_SCREEN_HEIGHT + 124;
			struct rect r = {area.x0, area.y0, area.x1, area.y1};
			nsfb_plot_set_clip(nsfb, &area);
			nsfb_plot_rectangle_fill(nsfb, &area, FB_COLOUR_WHITE);
			for (int i = -102; i <= 102; i++) {
				int level = 172 + max(0, abs(i) - 68) * 83 / 34;
				nsfb_bbox_t pixel = {cx+i, cy, cx+i+1, cy+1};
				nsfb_plot_rectangle_fill(nsfb, &pixel, 0xff000000u | (level * 0x010101));
			}
			for (int i = 0; i < 2; i++) {
				int w = 0;
				plot_font_style_t font = fb_config_font(14, 0xff363636);
				struct redraw_context text_ctx = { .interactive = true, .plot = &fb_plotters };
				fb_font_width(&font, lines[i], strlen(lines[i]), &w);
				text_ctx.plot->clip(&text_ctx, &r);
				text_ctx.plot->text(&text_ctx, &font, cx - w/2, cy - 9 + i * 29,
						lines[i], strlen(lines[i]));
			}
		}
		nsfb_plot_set_clip(nsfb, &saved);
		nsfb_update(nsfb, &bwidget->redraw_box);
		goto done;
	}
	if (gw->pending_page && !browser_window_get_content(gw->bw)) {
		nsfb_bbox_t area = {FB_3DS_TOUCH_X, FB_3DS_SCREEN_HEIGHT,
				FB_3DS_TOUCH_X + FB_3DS_TOUCH_WIDTH, 2 * FB_3DS_SCREEN_HEIGHT};
		nsfb_bbox_t saved;
		nsfb_plot_get_clip(nsfb, &saved);
		nsfb_plot_set_clip(nsfb, &bwidget->redraw_box);
		nsfb_plot_bitmap(nsfb, &area, gw->pending_page, FB_3DS_TOUCH_WIDTH,
				FB_3DS_SCREEN_HEIGHT, FB_3DS_TOUCH_WIDTH, false);
		nsfb_plot_set_clip(nsfb, &saved);
		nsfb_update(nsfb, &bwidget->redraw_box);
		goto done;
	}
#endif
#ifdef __3DS__
	uint8_t *pixels = NULL;
	int pitch = 0;
	int bottom = fb_3ds_visible_page_bottom(gw);
	bool reuse = page_rows.moving && page_rows.owner == gw &&
			(page_rows.bottom >= bottom || bwidget->scrolly > page_rows.y);
	page_rows.owner = NULL;
	if (gw == fb_active_window &&
			bwidget->scrolly >= 0 && !gw->start_page_shown &&
			!gw->pending_page && !fb_video_active() &&
			!fb_3ds_overlay_visible(gw) && !fbtk_osk_visible() &&
			clip.x0 == 0 && clip.x1 == FB_3DS_TOP_WIDTH &&
			clip.y0 == FB_3DS_STATUS_HEIGHT && clip.y1 == bottom &&
			browser_window_get_content(gw->bw) != NULL) {
		nsfb_get_buffer(nsfb, &pixels, &pitch);
		if (pitch <= 0 || pitch > FB_3DS_TOP_WIDTH * 4)
			pixels = NULL;
		if (pixels && !page_rows.data)
			page_rows.data = linearAlloc(FB_3DS_PAGE_HEIGHT * FB_3DS_TOP_WIDTH * 4);
		if (!page_rows.data)
			pixels = NULL;
	}
	if (pixels && reuse && page_rows.pitch == pitch) {
		int dy = bwidget->scrolly - page_rows.y;
		int h = clip.y1 - clip.y0;
		if (dy > 0 && dy < h && page_rows.bottom - dy > clip.y0) {
			/* Hiding the toolbar exposes additional rows at the bottom. */
			int end = min(clip.y1, page_rows.bottom - dy);
			page_rows_copy(pixels, clip.y0, end, bwidget->scrolly, pitch, false);
			clip.y0 = end;
		} else if (dy < 0 && dy > -h) {
			page_rows_copy(pixels, clip.y0 - dy, clip.y1, bwidget->scrolly, pitch, false);
			clip.y1 = clip.y0 - dy;
		}
	}
#endif
	browser_window_redraw(gw->bw,
			content_x,
			y - bwidget->scrolly + bwidget->origin_y,
			&clip, &ctx);
#ifdef __3DS__
	if (pixels) {
		page_rows_copy(pixels, clip.y0, clip.y1, bwidget->scrolly, pitch, true);
		page_rows.owner = gw;
		page_rows.y = bwidget->scrolly;
		page_rows.bottom = bottom;
		page_rows.pitch = pitch;
	}
#endif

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

#ifdef __3DS__
	/* Repaint only the exposed gutters, outside the scaled document.
	 * The upper screen draws its margins in fb_page_top_redraw. */
	if (content_x > FB_3DS_TOUCH_X && !gw->start_page_shown) {
		int right = content_x + fb_3ds_page_paint_width(gw);
		nsfb_bbox_t dirty = bwidget->redraw_box;
		dirty.y0 = max(dirty.y0, FB_3DS_SCREEN_HEIGHT);
		if (dirty.y1 > dirty.y0) {
			nsfb_bbox_t left_gap = {FB_3DS_TOUCH_X, dirty.y0, content_x, dirty.y1};
			nsfb_bbox_t right_gap = {right, dirty.y0,
					FB_3DS_TOUCH_X + FB_3DS_TOUCH_WIDTH, dirty.y1};
			nsfb_plot_set_clip(nsfb, &dirty);
			fb_preview_background(nsfb, &left_gap, FB_3DS_SCREEN_HEIGHT - 80);
			fb_preview_background(nsfb, &right_gap, FB_3DS_SCREEN_HEIGHT - 80);
			for (int i = 0; i < 4; i++) {
				nsfb_colour_t shade = (uint32_t)(68 - i * 17) << 24;
				nsfb_bbox_t edge = {content_x - i - 1, dirty.y0, content_x - i, dirty.y1};
				nsfb_plot_bitmap(nsfb, &edge, &shade, 1, 1, 1, true);
				edge.x0 = right + i;
				edge.x1 = right + i + 1;
				nsfb_plot_bitmap(nsfb, &edge, &shade, 1, 1, 1, true);
			}
			nsfb_plot_set_clip(nsfb, NULL);
		}
	}
#endif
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


#ifdef __3DS__
	/* Settings covers both screens below the status bar; skip painting the
	 * obscured page so background updates cannot wipe the top help panel. */
	if (gw->settings_help != NULL && gw->settings_help->mapped &&
	    gw->settings_window != NULL && gw->settings_window->mapped) {
		if (bwidget->pan_required) {
			bwidget->scrolly += bwidget->pany;
			bwidget->scrollx += bwidget->panx;
			bwidget->pany = 0;
			bwidget->panx = 0;
			bwidget->pan_required = false;
		}
		bwidget->redraw_box.y0 = bwidget->redraw_box.x0 = INT_MAX;
		bwidget->redraw_box.y1 = bwidget->redraw_box.x1 = INT_MIN;
		bwidget->redraw_required = false;
		fbtk_request_redraw(gw->settings_help);
		fbtk_request_redraw(gw->settings_window);
		return 0;
	}
	page_rows.moving = bwidget->pan_required && bwidget->pany != 0;
	if (!page_rows.moving)
		page_rows.owner = NULL;
#endif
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
	if (gw->url_bar != NULL && gw->url_bar->mapped)
		fbtk_request_redraw(gw->url_bar);
	if (gw->start_panel != NULL && gw->start_panel->mapped)
		fbtk_request_redraw(gw->start_panel);
	if (gw->menu->mapped)
		fbtk_request_redraw(gw->menu);
	if (gw->tabs_panel->mapped)
		fbtk_request_redraw(gw->tabs_panel);
	if (gw->bookmarks_window != NULL && gw->bookmarks_window->mapped)
		fbtk_request_redraw(gw->bookmarks_window);
	if (gw->bookmark_edit_window != NULL && gw->bookmark_edit_window->mapped)
		fbtk_request_redraw(gw->bookmark_edit_window);
	if (gw->settings_help != NULL && gw->settings_help->mapped)
		fbtk_request_redraw(gw->settings_help);
	if (gw->settings_window != NULL && gw->settings_window->mapped)
		fbtk_request_redraw(gw->settings_window);
	if (gw->info_window != NULL && gw->info_window->mapped)
		fbtk_request_redraw(gw->info_window);
	if (gw->context_panel != NULL && gw->context_panel->mapped)
		fbtk_request_redraw(gw->context_panel);
	if (gw->download_panel != NULL && gw->download_panel->mapped)
		fbtk_request_redraw(gw->download_panel);
	if (gw->bookmark_fade_layer->mapped)
		fbtk_request_redraw(gw->bookmark_fade_layer);
	if (gw->history_strip != NULL && gw->history_strip->mapped)
		fbtk_request_redraw(gw->history_strip);
	fb_minimap_show(gw);
	if (gw->image_preview != NULL && gw->image_preview->mapped)
		fbtk_request_redraw(gw->image_preview);
	/* Keep bottom chrome crisp after browser/banner redraws. */
	if (gw->toolbar != NULL && gw->toolbar->mapped)
		fbtk_request_redraw(gw->toolbar);
	if (gw->find_bar != NULL && gw->find_bar->mapped)
		fbtk_request_redraw(gw->find_bar);
	/* The page blit can cover the fixed scroll arrows. */
	if (!gw->start_page_shown && !fb_3ds_overlay_visible(gw) &&
	    !fbtk_osk_visible()) {
		if (gw->scroll_up != NULL && gw->scroll_up->mapped)
			fbtk_request_redraw(gw->scroll_up);
		if (gw->scroll_down != NULL && gw->scroll_down->mapped)
			fbtk_request_redraw(gw->scroll_down);
	}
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
		/* The Choices file may have been written on Windows: the
		 * option parser only strips '\n', so a CRLF file leaves a
		 * trailing '\r' that makes the URL fail to load. Trim it. */
		static char homepage[1024];
		const char *home = nsoption_charp(homepage_url);
		size_t len;

		while (*home == ' ' || *home == '\t')
			home++;
		len = strlen(home);
		while (len > 0 && (home[len - 1] == '\r' ||
				home[len - 1] == '\n' ||
				home[len - 1] == ' ' ||
				home[len - 1] == '\t'))
			len--;
		if (len > 0 && len < sizeof(homepage)) {
			memcpy(homepage, home, len);
			homepage[len] = '\0';
			feurl = homepage;
		}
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

	/* Tune cache, connection pool, and incremental reflow budgets for 3DS. */
	if (R_FAILED(APT_CheckNew3DS(&is_new_3ds)) || !is_new_3ds) {
		nsoption_set_uint(disc_cache_size, 16 * 1024 * 1024);
		nsoption_set_uint(memory_cache_size, 6 * 1024 * 1024);
		nsoption_set_int(fb_font_cachesize, 512);
		nsoption_set_uint(max_fetchers, 4);
		nsoption_set_uint(max_fetchers_per_host, 2);
		nsoption_set_int(max_cached_fetch_handles, 1);
		nsoption_set_uint(min_reflow_period, 75);
	} else {
		/* New 3DS has 124 MB app RAM: keep multiple heavy pages and
		 * persistent TLS handles warm for fast back/forward hopping. */
		nsoption_set_uint(disc_cache_size, 32 * 1024 * 1024);
		nsoption_set_uint(memory_cache_size, 24 * 1024 * 1024);
		nsoption_set_int(fb_font_cachesize, 2048);
		nsoption_set_uint(max_fetchers, 16);
		nsoption_set_uint(max_fetchers_per_host, 4);
		nsoption_set_int(max_cached_fetch_handles, 12);
		nsoption_set_uint(min_reflow_period, 60);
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

#ifdef __3DS__
/* Touch feedback is composited last. Save only the small patch under the
 * burst and restore it before the next paint, never over newly drawn text. */
#define FB_TAP_RADIUS 18
static struct {
	struct gui_window *owner;
	int x, y;
	bool link, painted;
	uint64_t start, next;
	nsfb_bbox_t box;
	nsfb_colour_t saved[4 * FB_TAP_RADIUS * FB_TAP_RADIUS];
} tap_fx;

static void
fb_tap_restore(void)
{
	if (!tap_fx.painted)
		return;
	nsfb_t *surface = fbtk_get_nsfb(fbtk);
	nsfb_bbox_t b = tap_fx.box, clip;
	nsfb_plot_get_clip(surface, &clip);
	nsfb_plot_set_clip(surface, &b);
	nsfb_claim(surface, &b);
	nsfb_plot_bitmap(surface, &b, tap_fx.saved, b.x1-b.x0, b.y1-b.y0, b.x1-b.x0, false);
	nsfb_update(surface, &b);
	nsfb_plot_set_clip(surface, &clip);
	tap_fx.painted = false;
}

static void
fb_tap_start(struct gui_window *gw, bool link)
{
	int x = fbtk->u.root.touch_x, y = fbtk->u.root.touch_y;
	if (gw != fb_active_window || x < FB_3DS_TOUCH_X ||
	    x >= FB_3DS_TOUCH_X + FB_3DS_TOUCH_WIDTH || y < FB_3DS_SCREEN_HEIGHT ||
	    fbtk_osk_visible() || fb_video_active())
		return;
	fb_tap_restore();
	tap_fx.owner = gw;
	tap_fx.x = x;
	tap_fx.y = y;
	tap_fx.link = link;
	/* Navigation can block before the first paint. Start the animation
	 * when it actually becomes visible, not when the tap is dispatched. */
	tap_fx.start = 0;
	tap_fx.next = 0;
	tap_fx.box = (nsfb_bbox_t){
		max(x-FB_TAP_RADIUS, FB_3DS_TOUCH_X), max(y-FB_TAP_RADIUS, FB_3DS_SCREEN_HEIGHT),
		min(x+FB_TAP_RADIUS, FB_3DS_TOUCH_X+FB_3DS_TOUCH_WIDTH),
		min(y+FB_TAP_RADIUS, 2*FB_3DS_SCREEN_HEIGHT) };
}

static void
fb_tap_draw(void)
{
	uint64_t now = osGetTime();
	if (tap_fx.start == 0)
		tap_fx.start = now;
	float t = (now - tap_fx.start) / (tap_fx.link ? 285.0f : 220.0f);
	if (tap_fx.owner != fb_active_window || t >= 1 || fbtk_osk_visible() ||
	    fb_video_active() || fb_3ds_overlay_visible(tap_fx.owner)) {
		tap_fx.owner = NULL;
		return;
	}
	nsfb_t *surface = fbtk_get_nsfb(fbtk);
	nsfb_bbox_t b = tap_fx.box, clip;
	nsfb_plot_get_clip(surface, &clip);
	nsfb_plot_set_clip(surface, &b);
	nsfb_claim(surface, &b);
	nsfb_plot_readrect(surface, &b, tap_fx.saved);
	float radius = tap_fx.link ? 5 + 8*t*(2-t) : 4 + 3*t*(2-t);
	float half = tap_fx.link ? 1.55f : 0.88f;
	for (int i = 0; i < 8; i++) {
		float angle = i * 0.78539816f + t * 0.65f;
		float u = cosf(angle), v = sinf(angle);
		int cx = (int)roundf(tap_fx.x + radius*u);
		int cy = (int)roundf(tap_fx.y + radius*v);
		nsfb_colour_t pixels[9*9];
		for (int j = 0; j < 81; j++) {
			float dx = cx + j%9 - 4 - tap_fx.x;
			float dy = cy + j/9 - 4 - tap_fx.y;
			float along = max(0.0f, fabsf(dx*u + dy*v - radius) - half*0.65f);
			float cross = dx*v - dy*u;
			float d = sqrtf(along*along + cross*cross);
			float a = min(1.0f, max(0.0f, half + 0.65f - d)) *
					min(1.0f, (1-t)*2.4f);
			pixels[j] = ((uint32_t)(255*a) << 24) |
					(d > half*0.74f ? 0x00ff9500 : 0x00ffea10);
		}
		nsfb_bbox_t dot = {cx-4,cy-4,cx+5,cy+5};
		nsfb_plot_bitmap(surface, &dot, pixels, 9, 9, 9, true);
	}
	nsfb_update(surface, &b);
	nsfb_plot_set_clip(surface, &clip);
	tap_fx.painted = true;
	tap_fx.next = now + 16;
}
#endif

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

		bool redrawn = fbtk_get_redraw_pending(fbtk);
#ifdef __3DS__
		bool pulse = tap_fx.owner && (redrawn || osGetTime() >= tap_fx.next);
		if (pulse)
			fb_tap_restore();
#endif
		if (redrawn) {
#ifdef __3DS__
			/* A status-only invalidation can follow a surface clear during
			 * navigation. Composite the retained page and all chrome in
			 * the same frame until the new document takes over. */
			if (fb_active_window && fb_active_window->pending_page) {
				struct browser_widget_s *b = fbtk_get_userpw(fb_active_window->browser);
				if (b) b->redraw_required = false;
				fbtk_request_redraw(fb_active_window->window);
			}
#endif
			/* Keep the osk on top: without a backing store any
			 * later repaint of the widgets below would erase it. */
			fbtk_osk_raise();
			fbtk_redraw(fbtk);
		}
#ifdef __3DS__
		fb_motion_draw(redrawn);
		if (pulse)
			fb_tap_draw();
		if (redrawn) {
			/* Widgets queue their own dirty rectangles. A full-surface
			 * flush after every redraw defeats that, and during video it
			 * copies both screens for every frame. Keep the old behaviour
			 * outside the player; the player updates its own top box. */
			if (!fb_video_active()) {
				nsfb_bbox_t frame = { 0, 0, fewidth, feheight };
				nsfb_update(fbtk_get_nsfb(fbtk), &frame);
			}
		}
#endif
	}
}

#ifdef __3DS__
static void
fb_ui_cue(enum fb_cue cue, float rate)
{
	if (!fb_ui_sound_attempted) {
		float mix[12] = { 0.65f, 0.65f };
		unsigned int i;

		fb_ui_sound_attempted = true;
		fb_ui_sound_pcm = linearAlloc(CUE_COUNT * FB_UI_SOUND_SAMPLES * sizeof(*fb_ui_sound_pcm));
		if (fb_ui_sound_pcm == NULL)
			return;
		/* Systems without a DSP firmware dump may still offer CSND. */
		fb_ui_csnd = R_FAILED(ndspInit());
		if (fb_ui_csnd && R_FAILED(csndInit())) {
			linearFree(fb_ui_sound_pcm);
			fb_ui_sound_pcm = NULL;
			return;
		}

		/* Two softly attacked partials, with a second note for panel
		 * transitions and errors. Keep the samples immutable for CSND. */
		static const float notes[CUE_COUNT][2] = {
			{830, 0}, {1250, 0}, {740, 1109}, {932, 622}, {523, 392}
		};
		for (int n = 0; n < CUE_COUNT; n++) {
			int16_t *pcm = fb_ui_sound_pcm + n * FB_UI_SOUND_SAMPLES;
			for (i = 0; i < cue_length[n]; i++) {
				unsigned split = cue_length[n] * 2 / 5;
				bool second = notes[n][1] && i >= split;
				unsigned pos = second ? i - split : i;
				unsigned len = !notes[n][1] ? cue_length[n] :
						(second ? cue_length[n] - split : split);
				float t = (float)pos / len;
				float env = min(t * 14.0f, 1.0f) * (1.0f - t) * (1.0f - t);
				float phase = 6.2831853f * notes[n][second] * pos / FB_UI_SOUND_RATE;
				pcm[i] = (int16_t)(4300 * env * (sinf(phase) + 0.19f * sinf(phase * 2)));
			}
			fb_ui_sound_buffer[n].data_pcm16 = pcm;
			fb_ui_sound_buffer[n].nsamples = cue_length[n];
		}
		DSP_FlushDataCache(fb_ui_sound_pcm,
				CUE_COUNT * FB_UI_SOUND_SAMPLES * sizeof(*fb_ui_sound_pcm));
		if (!fb_ui_csnd) {
			ndspChnReset(FB_UI_SOUND_CHANNEL);
			ndspChnSetInterp(FB_UI_SOUND_CHANNEL, NDSP_INTERP_LINEAR);
			ndspChnSetFormat(FB_UI_SOUND_CHANNEL, NDSP_FORMAT_MONO_PCM16);
			ndspChnSetMix(FB_UI_SOUND_CHANNEL, mix);
		}
	}
	if (!fb_ui_sound_pcm)
		return;
	if (fb_ui_csnd) {
		int16_t *pcm = fb_ui_sound_pcm + cue * FB_UI_SOUND_SAMPLES;
		Result played = csndPlaySound(8, SOUND_FORMAT_16BIT | SOUND_ONE_SHOT,
				(u32)(FB_UI_SOUND_RATE * rate), 0.65f, 0.0f,
				pcm, pcm, cue_length[cue] * sizeof(*pcm));
		if (R_FAILED(played))
			NSLOG(netsurf, WARNING, "CSND playback failed: %08lx", (unsigned long)played);
	} else {
		ndspChnWaveBufClear(FB_UI_SOUND_CHANNEL);
		ndspChnSetRate(FB_UI_SOUND_CHANNEL, FB_UI_SOUND_RATE * rate);
		ndspChnWaveBufAdd(FB_UI_SOUND_CHANNEL, &fb_ui_sound_buffer[cue]);
	}
	NSLOG(netsurf, DEBUG, "UI sound %d", cue);
}

static void fb_ui_tone(float rate)
{
	fb_ui_cue(CUE_TAP, rate);
}

void gui_3ds_key_sound(bool cancel)
{
	fb_ui_cue(cancel ? CUE_BACK : CUE_KEY, 1.0f);
}

static void fb_ui_sound_play(void)
{
	fb_ui_tone(1.0f);
}
#endif

static void gui_quit(void)
{
	NSLOG(netsurf, INFO, "gui_quit");

#ifdef __3DS__
	fb_video_close();
	if (fb_ui_sound_pcm != NULL) {
		if (fb_ui_csnd) {
			CSND_SetPlayState(8, 0);
			csndExecCmds(true);
			csndExit();
		} else {
			ndspChnWaveBufClear(FB_UI_SOUND_CHANNEL);
			ndspExit();
		}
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
	/* Include any pending pan delta: the content is drawn at
	 * scroll + pan until the pan is folded into the scroll position. */
	int x = cbi->x + bwidget->scrollx + bwidget->panx -
			fb_3ds_page_offset_x(gw);
	int y = cbi->y + bwidget->scrolly + bwidget->pany - bwidget->origin_y;
	uint64_t time_now;
	bool suppress_multiclick = false;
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

#ifdef __3DS__
	if (gw->network_error)
		return 1;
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
			gui_drag.moved = false;
			gui_drag.axis = 0;
			gui_drag.vel_x = 0;
			gui_drag.vel_y = 0;
			framebuffer_schedule(-1, fb_inertia_tick, gw);
			fb_link_clear(gw);
			fb_history_hide(gw);
			gw->stylus_down = true;
			gw->touch_start = osGetTime();
			if (fb_stylus_drag_target(gw, x, y,
					&gui_drag.form_target)) {
				/* The content owns this press (canvas drawing,
				 * form editing): deliver the press now so the
				 * following moves arrive as a drag. */
				browser_window_mouse_click(gw->bw,
						BROWSER_MOUSE_PRESS_1, x, y);
				gui_drag.state = GUI_DRAG_DRAG;
			} else {
				gui_drag.state = GUI_DRAG_PRESSED;
				framebuffer_schedule(FB_3DS_STYLUS_HOLD_MS,
						fb_stylus_hold, gw);
			}
#else
			gui_drag.x = x;
			gui_drag.y = y;
			browser_window_mouse_click(gw->bw,
					BROWSER_MOUSE_PRESS_1, x, y);
			gui_drag.state = GUI_DRAG_PRESSED;
#endif
			gui_drag.button = 1;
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
			if (gui_drag.state == GUI_DRAG_SCROLL)
				fb_inertia_start(gw);
			if (gui_drag.state == GUI_DRAG_PRESSED &&
			    osGetTime() - gw->touch_start < FB_3DS_STYLUS_HOLD_MS) {
				struct browser_window_features hit;
				bool link = browser_window_get_features(gw->bw, x, y, &hit) ==
						NSERROR_OK && hit.link != NULL;
				if (link) fb_ui_cue(CUE_TAP, 1.1f);
				fb_tap_start(gw, link);
			}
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

				if (gui_drag.moved) {
					/* Finish the drag at the release point. */
					browser_window_mouse_track(gw->bw,
						BROWSER_MOUSE_DRAG_ON |
						BROWSER_MOUSE_HOLDING_1, x, y);
					browser_window_mouse_track(gw->bw, 0, x, y);
				} else {
					/* A press that never moved is a tap. */
					browser_window_mouse_click(gw->bw,
						BROWSER_MOUSE_CLICK_1, x, y);
#ifdef __3DS__
					if (gui_drag.form_target)
						fb_3ds_page_keyboard_open(gw);
#endif
				}
				break;
			}
			/* This is a click;
			 * clear PRESSED state and pass to core */
			gui_drag.state = GUI_DRAG_NONE;
#ifdef __3DS__
			fb_3ds_show_toolbar(gw, true);
			if (fb_video_link_at(gw, x, y))
				return 1;
			if (fb_3ds_double_tap(gw, cbi->x, cbi->y, x, y, time_now,
					&suppress_multiclick))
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
		 * 0.5 seconds (500ms) between clicks. Taps on links are always
		 * single clicks so a quick second tap still follows the link.
		 */
		if (!suppress_multiclick &&
		    (time_now < (last_click.time + 500)) &&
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
	int x = cbi->x + bwidget->scrollx + bwidget->panx -
			fb_3ds_page_offset_x(gw);
	int y = cbi->y + bwidget->scrolly + bwidget->pany - bwidget->origin_y;

#ifdef __3DS__
	if (gw->stylus_down && fb_stylus_pan(gw, cbi->x, cbi->y))
		return 0;
	if (gui_drag.state == GUI_DRAG_IMAGE ||
	    gui_drag.state == GUI_DRAG_LINK)
		return 0;
	if (gui_drag.state == GUI_DRAG_PRESSED)
		return 0;
	if (gw->stylus_down && gui_drag.state == GUI_DRAG_DRAG) {
		gui_drag.last_x = cbi->x;
		gui_drag.last_y = cbi->y;
		if (!gui_drag.moved) {
			/* Start the drag once the stylus has moved, as a
			 * desktop mouse press does. Canvas drawing only
			 * needs the holding stream; form widgets need the
			 * drag start to begin a selection. */
			if (gui_drag.form_target) {
				browser_window_mouse_click(gw->bw,
					BROWSER_MOUSE_DRAG_1,
					gui_drag.x + bwidget->scrollx +
						bwidget->panx -
						fb_3ds_page_offset_x(gw),
					gui_drag.y + bwidget->scrolly +
						bwidget->pany -
						bwidget->origin_y);
			}
			gui_drag.moved = true;
		}
	}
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

#ifdef __3DS__
static uint32_t fb_3ds_page_key(enum nsfb_key_code_e key)
{
	switch (key) {
	case NSFB_KEY_LEFT: return NS_KEY_LEFT;
	case NSFB_KEY_RIGHT: return NS_KEY_RIGHT;
	case NSFB_KEY_UP: return NS_KEY_UP;
	case NSFB_KEY_DOWN: return NS_KEY_DOWN;
	case NSFB_KEY_PAD_A: return NS_KEY_CR;
	default: return 0;
	}
}
#endif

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
	if (cbi->event->type == NSFB_EVENT_KEY_DOWN ||
	    cbi->event->type == NSFB_EVENT_KEY_UP) {
		enum nsfb_key_code_e key = cbi->event->value.keycode;
		uint32_t page_key = fb_3ds_page_key(key);

		if (gw->network_error && key != NSFB_KEY_DISMISS && key != NSFB_KEY_BROWSER_BACK)
			return 1;
		if (page_key != 0) {
			bool pressed = cbi->event->type == NSFB_EVENT_KEY_DOWN;
			unsigned int arrow = key == NSFB_KEY_PAD_A ? 0 :
					1u << (page_key - NS_KEY_LEFT);
			bool canceled;

			/* The page owns held directions until keyup. Hardware
			 * repeats are for browser navigation when unhandled. */
			if (pressed && (gw->page_arrows & arrow))
				return 1;
			gw->page_arrows &= ~arrow;
			canceled = browser_window_dispatch_key(gw->bw, page_key, pressed);
			if (pressed && canceled && arrow != 0) {
				gw->page_arrows |= arrow;
				fb_link_clear(gw);
				fb_3ds_show_toolbar(gw, false);
			}

			if (key == NSFB_KEY_PAD_A) {
				if (pressed)
					gw->pad_a_canceled = canceled;
				return 1;
			}
			if (canceled)
				return 1;
		}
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
#ifdef __3DS__
			if (gw->pad_a_canceled)
				break;
#endif
			if (gw->link_selected) {
				fb_link_activate(gw);
			}
			else {
#ifdef __3DS__
				/* The physical A events have already reached the page.
				 * Only forward the release action to a focused editor.
				 * A reformat alone can set BW_EDITOR_CAN_PASTE. */
				struct dom_node *node;
				bool password;
				if (html_focused_textarea(browser_window_get_content(gw->bw),
						&node, &password) == NULL)
					break;
#endif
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
fb_url_is_audio(const char *address)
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
	return (strncasecmp(dot, "mp3", (size_t)(end - dot)) == 0 && end - dot == 3) ||
	       (strncasecmp(dot, "ogg", (size_t)(end - dot)) == 0 && end - dot == 3) ||
	       (strncasecmp(dot, "oga", (size_t)(end - dot)) == 0 && end - dot == 3) ||
	       (strncasecmp(dot, "opus", (size_t)(end - dot)) == 0 && end - dot == 4) ||
	       (strncasecmp(dot, "m4a", (size_t)(end - dot)) == 0 && end - dot == 3) ||
	       (strncasecmp(dot, "aac", (size_t)(end - dot)) == 0 && end - dot == 3) ||
	       (strncasecmp(dot, "wav", (size_t)(end - dot)) == 0 && end - dot == 3) ||
	       (strncasecmp(dot, "flac", (size_t)(end - dot)) == 0 && end - dot == 4);
}

static bool
fb_url_is_video(const char *address)
{
	const char *end;
	const char *dot;

	if (address == NULL)
		return false;
	if (fb_url_is_audio(address))
		return true;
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
	       (strncasecmp(dot, "ogv", (size_t)(end - dot)) == 0 && end - dot == 3) ||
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

	if (fb_url_is_video(address))
		return fb_video_open(gw, address);

	err = nsurl_create(address, &url);
	if (err == NSERROR_OK) {
		err = browser_window_navigate(gw->bw, url, NULL, BW_NAVIGATE_HISTORY,
				NULL, NULL, NULL);
		nsurl_unref(url);
	}
	if (err != NSERROR_OK && err != NSERROR_STOPPED) {
		const char *detail = err == NSERROR_BAD_URL ? "Please check the address." :
				err == NSERROR_NO_FETCH_HANDLER ? "This address type is not supported." :
				err == NSERROR_NOMEM ? "Please close other tabs and try again." :
				messages_get_errorcode(err);
		fb_warn_user("Unable to display page.", detail);
	}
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
		"video/ogg",
		"video/quicktime",
		"video/x-m4v",
		"video/x-matroska",
		"video/avi",
		"video/x-msvideo",
		"video/mp2t",
		"video/mpegts",
		"audio/mpeg",
		"audio/mp3",
		"audio/ogg",
		"audio/opus",
		"audio/mp4",
		"audio/aac",
		"audio/wav",
		"audio/x-wav",
		"audio/webm",
		"audio/flac"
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
fb_video_scan_media_tag(dom_document *document, const nsurl *base,
		const char *tag, char **first)
{
	dom_nodelist *nodes = fb_video_dom_list(document, tag);
	int count = 0;
	uint32_t length = 0, i;

	if (nodes == NULL)
		return 0;
	dom_nodelist_get_length(nodes, &length);
	for (i = 0; i < length && i < FB_MAX_PAGE_VIDEOS; i++) {
		dom_node *media = NULL;
		dom_node *child = NULL;
		char *src;
		char *type;
		char *chosen;
		bool usable;

		if (dom_nodelist_item(nodes, i, &media) != DOM_NO_ERR ||
		    media == NULL)
			continue;

		src = fb_video_dom_attr(media, corestring_dom_src);
		type = fb_video_dom_attr(media, corestring_dom_type);
		chosen = fb_video_resolve_candidate(base, src, type);
		free(src);
		free(type);
		usable = chosen != NULL;

		if (!usable &&
		    dom_node_get_first_child(media, &child) == DOM_NO_ERR) {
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
		dom_node_unref(media);
	}
	dom_nodelist_unref(nodes);
	return count;
}

static int
fb_video_scan_document(dom_document *document, const nsurl *base,
		char **first)
{
	int count = 0;

	*first = NULL;
	count += fb_video_scan_media_tag(document, base, "video", first);
	count += fb_video_scan_media_tag(document, base, "audio", first);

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
	if (gw->start_page_shown || gw->network_error || fb_video_active() ||
	    fbtk_osk_visible() || fb_3ds_overlay_visible(gw))
		return false;
	return fb_3ds_visible_page_bottom(gw) > FB_3DS_SCREEN_HEIGHT + 29;
}

static int
fb_video_banner_x(const struct gui_window *gw)
{
	(void)gw;
	return FB_3DS_TOUCH_X;
}

static bool
fb_video_banner_at(struct gui_window *gw, int x, int y)
{
	int left;
	int abs_y;
	int bottom;

	if (!fb_video_banner_visible(gw))
		return false;
	bottom = fb_3ds_visible_page_bottom(gw);
	abs_y = fbtk_get_absy(gw->browser) + y;
	left = fb_video_banner_x(gw);
	return x >= left && x < left + FB_3DS_TOUCH_WIDTH &&
	       abs_y >= bottom - 29 && abs_y < bottom;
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
	y = fb_3ds_visible_page_bottom(gw) - height - 1;
	bar = (nsfb_bbox_t) { x, y, x + width, y + height };
	inner = (nsfb_bbox_t) { x + 1, y + 1, x + width - 1, y + height - 1 };
	accent = (nsfb_bbox_t) { x + 1, y + 1, x + 5, y + height - 1 };

	{
		const char *kind = fb_url_is_audio(gw->page_video_url) ?
				"audio" : "video";
		if (gw->page_video_count > 1) {
			snprintf(label, sizeof(label), "Play %s (%d)",
					kind, gw->page_video_count);
		} else {
			snprintf(label, sizeof(label), "Play %s", kind);
		}
	}

	nsfb_plot_set_clip(surface, &bar);
	nsfb_plot_rectangle_fill(surface, &bar, FB_3DS_CONTROL_EDGE);
	fbtk_plot_vertical_gradient(surface, &inner,
			FB_3DS_CONTROL_LIGHT, FB_3DS_CONTROL_SHADE);
	nsfb_plot_rectangle_fill(surface, &accent, FB_3DS_ACCENT);

	triangle[0] = x + 14;
	triangle[1] = y + 7;
	triangle[2] = x + 14;
	triangle[3] = y + 21;
	triangle[4] = x + 27;
	triangle[5] = y + 14;
	nsfb_plot_polygon(surface, triangle, 3, FB_3DS_ACCENT);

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
	fb_3ds_update_scroll_arrows(gw);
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
	fb_3ds_update_scroll_arrows(gw);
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
	fbtk_set_text(gw->search_engine_button, fb_providers[fb_search_engine].name);
}

static void
fb_menu_update_page_items(struct gui_window *gw)
{
	bool available = fb_bookmarkable_url(gw) != NULL;
	fbtk_widget_t *labels[] = {
		gw->menu_add_label, gw->menu_wrap_label, gw->menu_mobile_label
	};

	for (size_t i = 0; i < sizeof(labels) / sizeof(labels[0]); i++) {
		labels[i]->fg = available ? FB_3DS_MENU_TEXT : FB_3DS_ACTION_INACTIVE;
		fbtk_request_redraw(labels[i]);
	}
	fbtk_set_bitmap(gw->menu_add_icon,
			fb_3ds_action_icon(FB_ACTION_ICON_BOOKMARK, available));
	fbtk_set_bitmap(gw->menu_wrap_icon,
			fb_3ds_action_icon(FB_ACTION_ICON_WRAP, available));
	fbtk_set_bitmap(gw->menu_mobile_icon,
			fb_3ds_action_icon(FB_ACTION_ICON_MOBILE, available));
	fbtk_request_redraw(gw->menu_wrap_toggle);
	fbtk_request_redraw(gw->menu_mobile_toggle);
	if (gw->menu_find->mapped != available)
		fbtk_set_mapping(gw->menu_find, available);
}

#define FB_CONFIG_VIEW_HEIGHT 212
/* Compose after the widget tree, including the root-level keyboard.
 * Only the visible window needs frame storage. No overlay intercepts taps. */
enum fb_motion_kind { MOTION_TABS, MOTION_MENU, MOTION_SETTINGS,
		MOTION_KEYS, MOTION_LANGUAGE, MOTION_SAVED };
static struct {
	struct gui_window *owner;
	nsfb_colour_t *frames;
	enum fb_motion_kind kind;
	bool opening, ready;
	uint64_t start, next;
	unsigned duration;
	int top;
} motion;

static void fb_saved_switch_draw(nsfb_t *, const nsfb_bbox_t *, nsfb_colour_t *, nsfb_colour_t *, float);

static void fb_capture_region(fbtk_widget_t *, nsfb_colour_t *);

static void
fb_motion_end(void)
{
	free(motion.frames);
	motion.frames = NULL;
	motion.owner = NULL;
	fbtk_request_redraw(fbtk);
}

static void
fb_motion_begin(struct gui_window *gw, enum fb_motion_kind kind, bool opening)
{
	if (!gw || gw != fb_active_window || !gw->bookmark_fade_layer ||
	    fb_video_active() || gw->bookmark_fade_pixels)
		return;
	if (!motion.frames)
		motion.frames = malloc(2 * FB_BOOKMARK_FRAME_PIXELS * sizeof(*motion.frames));
	if (!motion.frames)
		return;
	fb_capture_region(gw->bookmark_fade_layer, motion.frames);
	motion.owner = gw;
	motion.kind = kind;
	motion.opening = opening;
	motion.ready = false;
	motion.duration = kind == MOTION_SETTINGS ? 330 :
			kind == MOTION_KEYS ? 200 : opening ? 167 : 133;
	motion.top = 0;
	motion.next = 0;
	fbtk_request_redraw(fbtk);
}

void
gui_3ds_keyboard_motion(bool language, bool opening)
{
	fb_motion_begin(fb_active_window, language ? MOTION_LANGUAGE : MOTION_KEYS, opening);
}

static void
fb_motion_draw(bool redrawn)
{
	const int w = FB_3DS_TOUCH_WIDTH, h = FB_3DS_SCREEN_HEIGHT;
	if (!motion.frames)
		return;
	uint64_t now = osGetTime();
	if (motion.owner != fb_active_window || fb_video_active() ||
	    (motion.ready && now - motion.start >= motion.duration)) {
		fb_motion_end();
		return;
	}
	if (!redrawn && now < motion.next)
		return;
	motion.next = now + 16;
	nsfb_t *surface = fbtk_get_nsfb(fbtk);
	nsfb_colour_t *old = motion.frames, *new_frame = old + w * h;
	nsfb_colour_t *front = motion.opening ? new_frame : old;
	nsfb_colour_t *back = motion.opening ? old : new_frame;
	nsfb_bbox_t area = { FB_3DS_TOUCH_X, h, FB_3DS_TOUCH_X + w, 2 * h };
	nsfb_bbox_t clip, dst = area;
	if (!motion.ready) {
		fb_capture_region(motion.owner->bookmark_fade_layer, new_frame);
		motion.ready = true;
		motion.start = now;
	}
	float t = (now - motion.start) / (float)motion.duration;
	float p = motion.opening ? t : 1 - t;
	nsfb_plot_get_clip(surface, &clip);
	nsfb_plot_set_clip(surface, &area);
	nsfb_claim(surface, &area);
	if (motion.kind == MOTION_SAVED) {
		fb_saved_switch_draw(surface, &area, old, new_frame, t);
	} else if (motion.kind == MOTION_KEYS) {
		/* The key deck rises first. The editor appears above it. */
		int offset = (int)((1 - p) * 156);
		int start = (int)(84 * (1 - p * p));
		nsfb_plot_bitmap(surface, &area, back, w, h, w, false);
		dst.y0 += start + offset;
		if (dst.y0 < dst.y1)
			nsfb_plot_bitmap(surface, &dst, front + start * w, w,
					dst.y1 - dst.y0, w, false);
	} else if (motion.kind == MOTION_SETTINGS) {
		/* Keep a complete screen behind the incoming sheet. Fading both
		 * halves to zero exposed the blank background at mid-transition. */
		float a = p * p * (3.0f - 2.0f * p);
		nsfb_plot_bitmap(surface, &area, back, w, h, w, false);
		uint32_t alpha = (uint32_t)(255 * a + 0.5f) << 24;
		for (int i = 0; i < w * h; i++)
			front[i] = (front[i] & 0xffffff) | alpha;
		dst.y1 = area.y0 + FB_CONFIG_VIEW_HEIGHT;
		nsfb_plot_bitmap(surface, &dst, front, w, FB_CONFIG_VIEW_HEIGHT, w, true);
		nsfb_bbox_t foot = area;
		foot.y0 = dst.y1 + (int)((1 - a) * (area.y1 - dst.y1));
		if (foot.y0 < foot.y1)
			nsfb_plot_bitmap(surface, &foot, front + FB_CONFIG_VIEW_HEIGHT * w,
					w, foot.y1 - foot.y0, w, true);
	} else {
		bool lang = motion.kind == MOTION_LANGUAGE;
		int anchor = lang ? w / 2 : motion.kind == MOTION_MENU ? 297 : 250;
		int y = motion.top;
		int bottom = lang ? h : FB_3DS_TOOLBAR_Y - h;
		int left = motion.kind == MOTION_MENU ? w - FB_ACTION_WIDTH - FB_ACTION_RIGHT_GAP : 0;
		nsfb_bbox_t frame = {area.x0 + left, area.y0 + y, area.x1, area.y0 + bottom};
		float k = (1 - p) * (1 - p);
		float sx = lang ? 0.06f : 0.83f;
		float sy = lang ? 0.06f : 0.20f;
		uint32_t alpha = (uint32_t)(255 * p) << 24;
		nsfb_plot_bitmap(surface, &frame, back + y*w + left, w-left, bottom-y, w, false);
		for (int i = y*w; i < bottom*w; i++)
			front[i] = (front[i] & 0xffffff) | alpha;
		/* Keep the toolbar and the dimmed perimeter stationary. */
		if (lang) {
			nsfb_colour_t shade = ((uint32_t)(114 * p) << 24) | 0x090d10;
			nsfb_plot_bitmap(surface, &area, &shade, 1, 1, 1, true);
		} else {
			nsfb_bbox_t edge = { frame.x0, frame.y1, frame.x1, frame.y1 + 7 };
			for (int i = bottom*w; i < (bottom+7)*w; i++)
				front[i] = (front[i] & 0xffffff) | alpha;
			nsfb_plot_bitmap(surface, &edge, back + bottom*w + left, w-left, 7, w, false);
			nsfb_plot_bitmap(surface, &edge, front + bottom*w + left, w-left, 7, w, true);
		}
		dst = frame;
		dst.x0 += (int)((anchor - left) * sx * k);
		dst.x1 -= (int)((w - anchor) * sx * k);
		dst.y0 += (int)((bottom - y) * sy * k * (lang ? 0.5f : 1));
		if (lang) {
			dst.y1 -= dst.y0 - frame.y0;
			nsfb_bbox_t card = {dst.x0 + 11, dst.y0 + 11, dst.x1 - 11, dst.y1 - 8};
			nsfb_plot_set_clip(surface, &card);
		}
		nsfb_plot_bitmap(surface, &dst, front + y*w + left, w-left, bottom-y, w, true);
	}
	nsfb_plot_set_clip(surface, &clip);
	nsfb_update(surface, &area);
}


#define FB_URL_SLIDE_MS 200
#define FB_URL_PIXELS (FB_3DS_TOUCH_WIDTH * FB_3DS_URLBAR_HEIGHT)

static void fb_capture_region(fbtk_widget_t *layer, nsfb_colour_t *pixels);

static void fb_url_slide_tick(void *pw);

static void
fb_url_slide_stop(struct gui_window *gw)
{
	if (gw == NULL)
		return;
	framebuffer_schedule(-1, fb_url_slide_tick, gw);
	if (gw->url_slide != NULL && gw->url_slide->mapped)
		fbtk_set_mapping(gw->url_slide, false);
	free(gw->url_frames);
	gw->url_frames = NULL;
	gw->url_ready = false;
}

static void
fb_url_slide_tick(void *pw)
{
	struct gui_window *gw = pw;
	if (gw != fb_active_window ||
	    fb_3ds_full_panel_visible(gw) ||
	    (gw->tabs_panel != NULL && gw->tabs_panel->mapped) ||
	    osGetTime() - gw->url_started >= FB_URL_SLIDE_MS) {
		fb_url_slide_stop(gw);
		fbtk_request_redraw(gw->window);
		return;
	}
	fbtk_request_redraw(gw->url_slide);
	framebuffer_schedule(16, fb_url_slide_tick, gw);
}

static int
fb_url_slide_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t box;
	int w = FB_3DS_TOUCH_WIDTH, h = FB_3DS_URLBAR_HEIGHT;
	bool show = gw->url_bar->mapped;
	nsfb_colour_t *before = gw->url_frames;
	if (!before)
		return 0;
	nsfb_colour_t *after = before + FB_URL_PIXELS;
	if (!gw->url_ready) {
		fb_capture_region(widget, after);
		gw->url_ready = true;
	}
	float t = fminf(1.0f, (osGetTime() - gw->url_started) / (float)FB_URL_SLIDE_MS);
	int offset = (int)(h * (show ? 1 - t : t) + 0.5f);
	fbtk_get_bbox(widget, &box);
	nsfb_claim(surface, &box);
	nsfb_plot_set_clip(surface, &box);
	nsfb_plot_bitmap(surface, &box, show ? before : after, w, h, w, false);
	if (offset < h) {
		nsfb_bbox_t slice = box;
		slice.y1 -= offset;
		nsfb_plot_bitmap(surface, &slice, (show ? after : before) + offset * w,
				w, h - offset, w, false);
	}
	nsfb_update(surface, &box);
	return 0;
}

static void
fb_3ds_url_bar_update_mapping(struct gui_window *gw, bool start_page)
{
	bool visible = (start_page || gw->menu_visible || gw->network_error) &&
			(!gw->tabs_panel || !gw->tabs_panel->mapped);
	if (!gw->url_bar || gw->url_bar->mapped == visible)
		return;
	if (motion.frames != NULL || fb_3ds_full_panel_visible(gw) ||
	    (gw->tabs_panel && gw->tabs_panel->mapped)) {
		fb_url_slide_stop(gw);
	} else if (gw->url_slide && gw == fb_active_window && gw->window->mapped) {
		if (!gw->url_frames)
			gw->url_frames = malloc(2 * FB_URL_PIXELS * sizeof(*gw->url_frames));
		if (gw->url_frames) {
			fb_capture_region(gw->url_bar, gw->url_frames);
			gw->url_started = osGetTime();
			gw->url_ready = false;
			fbtk_set_mapping(gw->url_slide, true);
			framebuffer_schedule(16, fb_url_slide_tick, gw);
		}
	}
	fbtk_set_mapping(gw->url_bar, visible);
	fbtk_request_redraw(gw->window);
}

static void
fb_popup_motion(struct gui_window *gw, bool tabs, bool opening)
{
	fb_motion_begin(gw, tabs ? MOTION_TABS : MOTION_MENU, opening);
	if (motion.owner == gw) {
		fbtk_widget_t *panel = tabs ? gw->tabs_popup : gw->menu;
		motion.top = max(0, FB_3DS_TOOLBAR_Y - FB_3DS_SCREEN_HEIGHT - panel->height);
	}
}

static void
fb_menu_show(struct gui_window *gw, bool show)
{
	if (gw->menu == NULL)
		return;

	if (show) {
		/* The address panel adds a row of large Open/Cancel keys
		 * below the URL field, so it grows by that row. */
		int address_height = gw->menu_address_mode ?
				FB_ACTION_ADDRESS_HEIGHT +
				FB_3DS_MENU_KEYS_HEIGHT : 0;
		int actions_height = FB_ACTION_AREA_HEIGHT;
		int height = address_height + actions_height;
		int width = FB_ACTION_WIDTH;
		int x = FB_3DS_TOUCH_X + FB_3DS_TOUCH_WIDTH - width - FB_ACTION_RIGHT_GAP;
		int y = FB_3DS_TOOLBAR_Y - height;
		int actions_y = max(2, address_height);

		fb_stylus_cancel(gw);
		if (gw->tabs_panel->mapped)
			fb_tabs_show(gw, false);
		fbtk_set_pos_and_size(gw->menu, x, y, width, height);
		fbtk_set_pos_and_size(gw->menu_address_bar, 2, 2, width - 4,
				(address_height > 0 ? address_height :
				 FB_ACTION_ADDRESS_HEIGHT) - 2);
		fbtk_set_pos_and_size(gw->menu_actions, 2, actions_y,
				width - 4, height - actions_y - 2);
		fbtk_set_mapping(gw->menu_address_bar, address_height > 0);
		fbtk_set_zorder(gw->menu, INT_MIN);
		fbtk_request_redraw(gw->menu);
	} else {
		gw->menu_address_mode = false;
	}
	fbtk_set_focus(gw->browser);
	gw->menu_visible = show;
	fbtk_request_redraw(gw->toolbar);
	fb_3ds_url_bar_update_mapping(gw, gw->start_page_shown);
	fb_3ds_show_panel(gw, gw->menu, show);
	if (show && !gw->menu_address_mode)
		fb_popup_motion(gw, false, true);
	if (show)
		fb_menu_update_page_items(gw);
	if (show && !gw->menu_address_mode)
		fb_menu_search_mode(gw);
}

static void
fb_3ds_page_keyboard_close(struct gui_window *gw)
{
	if (gw->page_edit_node == NULL)
		return;
	dom_node_unref(gw->page_edit_node);
	gw->page_edit_node = NULL;
	unmap_osk();
	fbtk_set_focus(gw->browser);
	fbtk_set_text(gw->page_editor, "");
	fbtk_set_mapping(gw->page_editor, false);
	fb_browser_force_redraw(gw);
}

static int
fb_3ds_page_keyboard_submit(void *pw, char *text)
{
	struct gui_window *gw = pw;
	struct dom_node *node = NULL;
	bool password;
	struct textarea *textarea = html_focused_textarea(
			browser_window_get_content(gw->bw), &node, &password);

	if (textarea != NULL && node == gw->page_edit_node) {
		textarea_keypress(textarea, NS_KEY_SELECT_ALL);
		if (text[0] != '\0')
			textarea_drop_text(textarea, text, strlen(text));
		else
			textarea_keypress(textarea, NS_KEY_DELETE_LEFT);
	}
	fb_3ds_page_keyboard_close(gw);
	return 1;
}

static void
fb_3ds_page_keyboard_open(struct gui_window *gw)
{
	struct dom_node *node = NULL;
	bool password;
	struct textarea *textarea = html_focused_textarea(
			browser_window_get_content(gw->bw), &node, &password);
	const char *text;

	if (textarea == NULL || node == NULL || gw->page_edit_node != NULL ||
	    !fbtk_osk_available())
		return;
	text = textarea_data(textarea, NULL);
	if (text == NULL)
		return;
	if (gw->page_editor == NULL) {
		gw->page_editor = fbtk_create_writable_text(gw->window, 0, 0, 1, 1,
				0, 0, false, fb_3ds_page_keyboard_submit, gw);
		if (gw->page_editor == NULL)
			return;
		/* The editor must be mapped to receive key input. Keep its
		 * single-pixel widget behind the window backing and chrome.
		 */
		fbtk_set_zorder(gw->page_editor, INT_MAX);
	}
	fbtk_set_mapping(gw->page_editor, true);
	gw->page_edit_node = dom_node_ref(node);
	fbtk_set_text_hint(gw->page_editor, password ? "Page password" : "Page text");
	fbtk_set_text(gw->page_editor, text);
	fbtk_text_move_caret(gw->page_editor, strlen(text));
	fbtk_set_focus(gw->page_editor);
	map_osk();
}

void
gui_3ds_cancel_address_input(void)
{
	struct gui_window *gw = fb_active_window;

	if (gw != NULL && gw->page_edit_node != NULL)
		fb_3ds_page_keyboard_close(gw);
	else if (gw != NULL && gw->menu_visible && gw->menu_address_mode)
		fb_menu_show(gw, false);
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
		fb_3ds_page_keyboard_close(previous);
		fb_stylus_cancel(previous);
		fb_bookmark_fade_stop(previous);
		fbtk_set_mapping(previous->window, false);
		fb_start_globe_update(previous);
	}
	fbtk_set_mapping(gw->window, true);
	if (gw->start_page_shown)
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
		int list_height = ((count + FB_TAB_COLUMNS(count) - 1) / FB_TAB_COLUMNS(count)) * FB_TAB_ROW(count);
		int footer = FB_TAB_HEADER_HEIGHT + list_height;
		int height = footer + FB_TAB_FOOTER_HEIGHT;

		fb_stylus_cancel(gw);
		if (gw->menu_visible)
			fb_menu_show(gw, false);
		fbtk_set_pos_and_size(gw->tabs_popup,
				(FB_3DS_TOUCH_WIDTH - FB_TAB_POPUP_WIDTH) / 2,
				FB_3DS_TOOLBAR_Y - FB_3DS_SCREEN_HEIGHT - height,
				FB_TAB_POPUP_WIDTH, height);
		fbtk_set_pos_and_size(gw->tabs_list, 10, FB_TAB_HEADER_HEIGHT,
				FB_TAB_LIST_WIDTH, list_height);
		fbtk_set_pos_and_size(gw->tabs_add, (FB_TAB_POPUP_WIDTH - 124) / 2,
				footer + 6, 124, 30);
		gw->tabs_focus = count - 1;
		for (tab = window_list; tab != gw; tab = tab->next)
			gw->tabs_focus--;
		fbtk_set_text(gw->tabs_add, count < FB_3DS_MAX_TABS ? "+" : "Limit reached");
	}
	if (show && !gw->tabs_panel->mapped)
		fb_popup_motion(gw, true, true);
	fb_url_slide_stop(gw);
	gw->tabs_pressed = -1;
	fb_3ds_show_panel(gw, gw->tabs_panel, show);
	fbtk_request_redraw(gw->toolbar);
	/* Closing a background tab shrinks an already mapped popup. */
	if (show)
		fbtk_request_redraw(gw->window);
	fb_3ds_url_bar_update_mapping(gw, gw->start_page_shown);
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
		movement = -FB_TAB_COLUMNS(count);
		break;
	case NSFB_KEY_DOWN:
		movement = FB_TAB_COLUMNS(count);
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
	if (event->type == NSFB_EVENT_KEY_DOWN && event->value.keycode == NSFB_KEY_PAD_A)
		gw->pad_a_canceled = false;
	if (gw->bookmark_fade_pixels != NULL)
		return true;
	if (gw->settings_window->mapped && fb_settings_control(gw, event))
		return true;
	if (event->type == NSFB_EVENT_SCROLL && gw->bookmarks_window->mapped) {
		if (!gw->bookmark_edit_window->mapped && !gw->history_confirmation->mapped)
			fb_bookmarks_scroll(gw, event->value.vector.y);
		return true;
	}
	if (event->type != NSFB_EVENT_KEY_DOWN)
		return false;
	if (gw->page_edit_node != NULL && event->value.keycode == NSFB_KEY_DISMISS) {
		fb_3ds_page_keyboard_close(gw);
		return true;
	}
	if (event->value.keycode == NSFB_KEY_OPEN_LINK_TAB) {
		if (!gw->pad_a_canceled && !fb_3ds_overlay_visible(gw) && gw->link_selected) {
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
		fb_popup_motion(gw, true, false);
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
		if (gw->menu_visible)
			fb_popup_motion(gw, false, false);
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
	fb_ui_cue(gw->menu_visible ? CUE_BACK : CUE_OPEN, 1.0f);
	if (gw->menu_visible)
		fb_popup_motion(gw, false, false);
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

/* isHttpUrl of the original browser (code.bin 0x2656B0): the only two
 * accepted prefixes are http:// and https:// (a plain strncmp in the
 * original; the port keeps the check case-insensitive). */
static bool
fb_text_is_http_url(const char *text)
{
	return text != NULL &&
	       (strncasecmp(text, "http://", 7) == 0 ||
		strncasecmp(text, "https://", 8) == 0);
}

static bool
fb_text_is_address(const char *text)
{
	if (text == NULL)
		return false;
	return fb_text_is_http_url(text) ||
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

/* Original address resolution: try a chain of URL forms and fall back to
 * the search engine when none resolves. The first form that parses with a
 * host wins (as-typed, https, http, www variants, .com variants). */
static bool
fb_open_url_chain(struct gui_window *gw, const char *text)
{
	static const char *const forms[] = {
		"%s", "https://%s", "http://%s", "https://www.%s",
		"http://www.%s", "https://www.%s.com", "http://www.%s.com"
	};
	char address[1200];
	struct nsurl *url;
	char *host;
	size_t hostlen;
	size_t i;

	for (i = 0; i < sizeof(forms) / sizeof(forms[0]); i++) {
		snprintf(address, sizeof(address), forms[i], text);
		if (nsurl_create(address, &url) != NSERROR_OK)
			continue;
		host = NULL;
		hostlen = 0;
		(void) nsurl_get(url, NSURL_HOST, &host, &hostlen);
		nsurl_unref(url);
		if (host != NULL && hostlen > 0)
			return fb_open_url(gw, address);
	}
	return false;
}

static int
fb_menu_submit(struct gui_window *gw, const char *text)
{
	char input[1017];
	char *escaped;
	char *address;
	const char *provider;
	size_t length;
	size_t inlen;
	bool opened = false;

	if (text == NULL)
		return 0;
	while (isspace((unsigned char)*text))
		text++;
	/* The original address field is limited to 1016 characters. */
	inlen = strlen(text);
	if (inlen > sizeof(input) - 1) {
		inlen = sizeof(input) - 1;
		while (inlen && ((unsigned char)text[inlen] & 0xc0) == 0x80)
			inlen--;
	}
	while (inlen && isspace((unsigned char)text[inlen - 1]))
		inlen--;
	memcpy(input, text, inlen);
	input[inlen] = '\0';
	if (input[0] == '\0')
		return 0;

	/* Original omnibox chain (0x21A764): http(s) URLs and host names are
	 * opened, everything else - including text typed into the address
	 * panel - falls back to the search engine. */
	if (!gw->menu_search_selection && fb_text_is_address(input)) {
		opened = fb_open_url(gw, input);
	} else if (!gw->menu_search_selection && fb_text_has_hostname(input)) {
		opened = fb_open_url_chain(gw, input);
	} else if (url_escape(input, true, NULL, &escaped) == NSERROR_OK) {
		provider = fb_providers[fb_search_engine].url;
		length = strlen(provider) + strlen(escaped) + 1;
		address = malloc(length);
		if (address != NULL) {
			snprintf(address, length, provider, escaped);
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
	else if (gui_drag.state == GUI_DRAG_DRAG) {
		struct browser_widget_s *bwidget = fbtk_get_userpw(gw->browser);

		/* End the content drag where the stylus was last seen. */
		browser_window_mouse_track(gw->bw, 0,
			gui_drag.last_x + bwidget->scrollx + bwidget->panx -
				fb_3ds_page_offset_x(gw),
			gui_drag.last_y + bwidget->scrolly + bwidget->pany -
				bwidget->origin_y);
	} else {
		browser_window_mouse_track(gw->bw, 0, 0, 0);
	}
	gui_drag.state = GUI_DRAG_NONE;
}

static void
fb_stylus_hold(void *pw)
{
	struct gui_window *gw = pw;
	struct browser_widget_s *bwidget = fbtk_get_userpw(gw->browser);
	int x = gui_drag.x + bwidget->scrollx + bwidget->panx -
			fb_3ds_page_offset_x(gw);
	int y = gui_drag.y + bwidget->scrolly + bwidget->pany - bwidget->origin_y;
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
		address = gw->network_error ? fbtk_get_text(gw->url) :
				(url == NULL ? "" : nsurl_access(url));
		fbtk_set_text(gw->menu_url,
				strcmp(address, "about:blank") == 0 ? "" : address);
	}
	fb_menu_edit_input(gw, cbi->event);
	return 1;
}

/* Open button of the address panel: same as pressing enter in the URL
 * field. */
static int
fb_menu_open_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	(void)widget;
	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;
	fb_menu_submit(gw, fbtk_get_text(gw->menu_url));
	return 1;
}

/* Cancel button of the address panel: close it without navigating. */
static int
fb_menu_cancel_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	(void)widget;
	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;
	fb_menu_show(gw, false);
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
	if (gw->start_page_shown)
		return fb_menu_url_click(widget, cbi);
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
		if (value >= 0 && (size_t)value < FB_PROVIDER_COUNT) {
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

/* Trim whitespace from a bookmarks.tsv field in place. */
static char *
fb_bookmark_trim(char *text)
{
	char *end;

	while (*text == ' ' || *text == '\t' ||
	       *text == '\r' || *text == '\n')
		text++;
	end = text + strlen(text);
	while (end > text && (end[-1] == ' ' || end[-1] == '\t' ||
			end[-1] == '\r' || end[-1] == '\n'))
		*--end = '\0';
	return text;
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
		/* The original browser ships four default bookmarks. */
		static const char *const defaults[][2] = {
			{ "Nintendo 3DS Bookmarks",
				"https://microsite.nintendo-europe.com/nintend03dsbookmarks/index.php?lang=en" },
			{ "Yahoo!", "https://www.yahoo.com/" },
			{ "Google", "https://www.google.com/" },
			{ "YouTube", "https://www.youtube.com/" },
		};
		unsigned int i;

		for (i = 0; i < sizeof(defaults) / sizeof(defaults[0]); i++) {
			snprintf(fb_bookmarks[i].url, sizeof(fb_bookmarks[0].url),
					"%s", defaults[i][1]);
			snprintf(fb_bookmarks[i].title,
					sizeof(fb_bookmarks[0].title), "%s",
					defaults[i][0]);
		}
		fb_bookmark_count = i;
		return;
	}

	while ((fb_bookmark_count < FB_MAX_BOOKMARKS) &&
	       (fgets(line, sizeof(line), f) != NULL)) {
		char *tab;
		char *url;
		char *title;

		/* Tolerate files written on Windows: UTF-8 BOM, CRLF and
		 * stray spaces around the tab-separated fields. */
		if ((unsigned char)line[0] == 0xEF &&
		    (unsigned char)line[1] == 0xBB &&
		    (unsigned char)line[2] == 0xBF) {
			memmove(line, line + 3, strlen(line + 3) + 1);
		}
		tab = strchr(line, '\t');
		if (tab != NULL) {
			*tab++ = '\0';
		}
		url = fb_bookmark_trim(line);
		title = tab != NULL ? fb_bookmark_trim(tab) :
				url + strlen(url);
		if (url[0] == '\0') {
			continue;
		}
		if (strlen(url) >= sizeof(fb_bookmarks[0].url) ||
		    strlen(title) >= sizeof(fb_bookmarks[0].title)) {
			/* Do not store silently truncated (broken) entries. */
			NSLOG(netsurf, WARNING,
			      "bookmark entry too long, skipped");
			continue;
		}
		snprintf(fb_bookmarks[fb_bookmark_count].url,
				sizeof(fb_bookmarks[0].url), "%s", url);
		snprintf(fb_bookmarks[fb_bookmark_count].title,
				sizeof(fb_bookmarks[0].title), "%s", title);
		fb_bookmark_count++;
	}
	fclose(f);
}

#define FB_BOOKMARK_LIST_HEIGHT (4 * FB_BOOKMARK_ROW_HEIGHT)
#define FB_BOOKMARK_LIST_WIDTH  296
#define FB_BOOKMARK_EDIT_X      (FB_BOOKMARK_LIST_WIDTH - 35)
#define FB_BOOKMARK_LIST_BG     0xFFF4F4F4
#define FB_BOOKMARK_LIST_RULE   0xFFB9B9B9
#define FB_BOOKMARK_CHROME_BG   0xFFFCFCFC
#define FB_BOOKMARK_TAB_WIDTH   114
#define FB_BOOKMARK_TAB_HEIGHT   35
#define FB_BOOKMARK_FRAME_X       3
#define FB_BOOKMARK_FRAME_Y      36
#define FB_BOOKMARK_FOOT_Y       (FB_3DS_TOOLBAR_Y - FB_3DS_SCREEN_HEIGHT)
#define FB_BOOKMARK_STAR_X       22
#define FB_BOOKMARK_TAIL_WIDTH   18
#define FB_BOOKMARK_TAIL_HEIGHT  13
#define FB_BOOKMARK_LIST_Y      29
#define FB_HISTORY_LIST_Y       11
#define FB_HISTORY_DAY_HEIGHT   18
#define FB_HISTORY_ROW_HEIGHT   38
#define FB_CONFIRM_LEFT         12
#define FB_CONFIRM_RIGHT       308
#define FB_CONFIRM_SPLIT       160
#define FB_CONFIRM_TOP          12
#define FB_CONFIRM_Y           187
#define FB_CONFIRM_BOTTOM      227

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
fb_history_same_day(const struct tm *a, const struct tm *b)
{
	return a->tm_year == b->tm_year && a->tm_yday == b->tm_yday;
}

static void
fb_history_arrange(void)
{
	struct tm previous = { 0 };
	bool previous_valid = false;
	int y = 0;

	for (int i = 0; i < fb_recent_history_count; i++) {
		const time_t visit = fb_recent_history[i].last_visit;
		struct tm local;
		const bool valid = visit > 0 && localtime_r(&visit, &local) != NULL;
		const bool starts_day = i == 0 || valid != previous_valid ||
				(valid && !fb_history_same_day(&local, &previous));

		if (starts_day)
			y += FB_HISTORY_DAY_HEIGHT;
		fb_recent_history[i].starts_day = starts_day;
		fb_recent_history[i].row_top = y;
		y += FB_HISTORY_ROW_HEIGHT;
		if (valid)
			previous = local;
		previous_valid = valid;
	}
	fb_recent_history_height = y;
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

static int
fb_saved_pages_view_height(const struct gui_window *gw)
{
	return FB_BOOKMARK_LIST_HEIGHT +
			(gw->bookmark_history ? FB_BOOKMARK_LIST_Y - FB_HISTORY_LIST_Y : 0);
}

static int
fb_saved_pages_row_top(const struct gui_window *gw, int row)
{
	return gw->bookmark_history ? fb_recent_history[row].row_top :
			row * FB_BOOKMARK_ROW_HEIGHT;
}

/* Return the first row whose bottom extends below y. A day header
 * immediately before that row is visible but has no activation target. */
static int
fb_saved_pages_first_row(const struct gui_window *gw, int y)
{
	if (!gw->bookmark_history)
		return y / FB_BOOKMARK_ROW_HEIGHT;
	for (int row = 0; row < fb_recent_history_count; row++) {
		if (y < fb_recent_history[row].row_top + FB_HISTORY_ROW_HEIGHT)
			return row;
	}
	return fb_recent_history_count;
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
fb_capture_region(fbtk_widget_t *layer, nsfb_colour_t *pixels)
{
	nsfb_t *surface = fbtk_get_nsfb(layer);
	nsfb_bbox_t bounds, previous_clip;

	fbtk_get_bbox(layer, &bounds);
	nsfb_plot_get_clip(surface, &previous_clip);
	nsfb_plot_set_clip(surface, &bounds);
	nsfb_claim(surface, &bounds);
	nsfb_plot_readrect(surface, &bounds, pixels);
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
	fb_capture_region(gw->bookmark_fade_layer, pixels);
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
		fb_capture_region(widget, target);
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
	const int content_height = gw->bookmark_history ? fb_recent_history_height :
			fb_bookmark_count * FB_BOOKMARK_ROW_HEIGHT;

	return max(0, content_height - fb_saved_pages_view_height(gw));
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

static void
fb_history_draw_day(nsfb_t *surface, nsfb_bbox_t *view, int x, int right,
		int y, time_t visit, time_t now)
{
	nsfb_bbox_t header = { x + 2, y - FB_HISTORY_DAY_HEIGHT,
			right - 1, y - 1 };
	struct tm day, reference;
	char date[20];
	const char *label = "Unknown date";

	if (header.y1 <= view->y0 || header.y0 >= view->y1)
		return;
	if (visit > 0 && localtime_r(&visit, &day) != NULL &&
	    strftime(date, sizeof(date), "%Y-%m-%d", &day) != 0) {
		label = date;
		if (localtime_r(&now, &reference) != NULL) {
			if (fb_history_same_day(&day, &reference)) {
				label = "Today";
			} else {
				reference.tm_mday--;
				reference.tm_hour = 12;
				reference.tm_isdst = -1;
				if (mktime(&reference) != (time_t)-1 &&
				    fb_history_same_day(&day, &reference))
					label = "Yesterday";
			}
		}
	}
	nsfb_plot_set_clip(surface, view);
	nsfb_plot_rectangle_fill(surface, &header, 0xFFE3E3E3);
	fb_spaced_label(surface, view, header.x0, header.y0, header.x1,
			header.y1, 13, 0xFF656565, label, true);
}

static int
fb_bookmarks_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t bounds, item, glyph;
	struct fbtk_bitmap *wrench = fb_3ds_mono_icon(&settings);
	int row, x, top, y;
	int right;
	int height = fbtk_get_height(widget);
	int max_scroll = fb_bookmarks_max_scroll(gw);
	int count = fb_saved_page_count(gw);
	const bool history = gw->bookmark_history;
	const int row_height = history ? FB_HISTORY_ROW_HEIGHT : FB_BOOKMARK_ROW_HEIGHT;
	const time_t now = history ? time(NULL) : 0;

	fbtk_get_bbox(widget, &bounds);
	nsfb_claim(surface, &bounds);
	nsfb_plot_set_clip(surface, &bounds);
	nsfb_plot_rectangle_fill(surface, &bounds, FB_BOOKMARK_LIST_BG);
	x = bounds.x0;
	top = bounds.y0;
	right = bounds.x1 - 8;
	for (row = fb_saved_pages_first_row(gw, gw->bookmark_scroll);
	     row < count; row++) {
		const char *title;

		y = top + fb_saved_pages_row_top(gw, row) - gw->bookmark_scroll;
		if (history && fb_recent_history[row].starts_day)
			fb_history_draw_day(surface, &bounds, x, right, y,
					fb_recent_history[row].last_visit, now);
		if (y >= bounds.y1)
			break;
		if (history) {
			struct nsurl *url = fb_recent_history[row].url;
			const struct url_data *data = urldb_get_url_data(url);

			title = data != NULL && data->title != NULL && data->title[0] != '\0' ?
					data->title : nsurl_access(url);
		} else {
			title = fb_bookmarks[row].title[0] != '\0' ?
					fb_bookmarks[row].title : fb_bookmarks[row].url;
		}
		item = (nsfb_bbox_t) { x, y, right, y + row_height };
		nsfb_plot_set_clip(surface, &bounds);
		bool pressed = gw->bookmark_tracking && !gw->bookmark_moved &&
				gw->bookmark_grabbed == row;
		bool lifted = gw->bookmark_reorder && gw->bookmark_grabbed == row;
		bool row_pressed = pressed && !gw->bookmark_edit_tap;

		if (lifted || row_pressed || row == gw->saved_focus) {
			const int w = right - x - 4;
			const int h = row_height - 4;
			const int shade_y = y + (row_pressed ? 3 : 2);

			if (lifted)
				fbtk_plot_rounded_gradient(surface, x + 2, shade_y + 2, w, h,
						5, 0x10000000, 0x46000000);
			fbtk_plot_rounded_gradient(surface, x + 2, shade_y, w, h,
					5, lifted ? 0xFFCFBC98 : 0xFFDC9C55, 0xFFDBB88A);
			fbtk_plot_rounded_gradient(surface, x + 3, shade_y + 2, w - 2, h - 3,
					4, row_pressed ? 0xFFFFDFC1 : 0xFFFFEEDB, 0xFFFFF4E5);
		}
		if (row + 1 < count) {
			item.x0 += 3;
			if (!history)
				item.x1 = x + FB_BOOKMARK_EDIT_X - 5;
			item.y0 = item.y1 - 1;
			nsfb_plot_rectangle_fill(surface, &item, FB_BOOKMARK_LIST_RULE);
		}
		fb_start_favicon(surface, x + 4, y + (history ? 10 : 6), title, &bounds);
		fb_spaced_label(surface, &bounds, x + 34, y + (history ? 10 : 0),
				history ? right - 5 : x + FB_BOOKMARK_EDIT_X - 6,
				y + row_height, 14, FB_3DS_MENU_TEXT, title, false);
		if (history) {
			const time_t visit = fb_recent_history[row].last_visit;
			struct tm local;
			char clock[12];

			if (visit > 0 && localtime_r(&visit, &local) != NULL &&
			    strftime(clock, sizeof(clock), "%H:%M", &local) != 0)
				fb_spaced_label(surface, &bounds, right - 54, y + 1,
						right - 4, y + 14, 11,
						0xFF737373, clock, true);
			continue;
		}
		nsfb_plot_set_clip(surface, &bounds);
		const bool edit_pressed = pressed && gw->bookmark_edit_tap;
		const int edit_x = x + FB_BOOKMARK_EDIT_X + 1;

		fbtk_plot_rounded_gradient(surface, edit_x, y + 7, 25, 24, 11,
				0x08000000, edit_pressed ? 0x0D000000 : 0x38000000);
		fbtk_plot_rounded_gradient(surface, edit_x, y + 6, 25, 24, 11,
				edit_pressed ? 0xFFD09A57 : 0xFFB6B6B6, 0xFFB6B6B6);
		fbtk_plot_rounded_gradient(surface, edit_x + 1, y + (edit_pressed ? 8 : 7),
				23, edit_pressed ? 21 : 22, 10,
				edit_pressed ? 0xFFFFDFC1 : FB_COLOUR_WHITE, 0xFFE9E9E9);
		glyph = (nsfb_bbox_t) { edit_x + 4, y + 9, edit_x + 21, y + 26 };
		nsfb_plot_bitmap(surface, &glyph,
				(const void *)wrench->pixdata,
				wrench->width, wrench->height, wrench->width,
				!wrench->opaque);
	}
	if (count == 0) {
		fb_spaced_label(surface, &bounds, x, top + height / 5, bounds.x1,
				bounds.y1 - 2 * height / 5, 14, FB_3DS_STATUS_MUTED,
				gw->bookmark_history ? "Browsing history is empty." :
				"No bookmarks", true);
	}
	if (max_scroll > 0) {
		int thumb = max(24, height * height / (height + max_scroll));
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
		const int document_y = cbi->y + gw->bookmark_scroll;
		const int row = fb_saved_pages_first_row(gw, document_y);

		gw->bookmark_tracking = fbtk_tgrab_pointer(widget);
		if (!gw->bookmark_tracking)
			return 0;
		gw->bookmark_moved = false;
		gw->bookmark_reorder = false;
		gw->bookmark_edit_tap = !gw->bookmark_history && cbi->x >= FB_BOOKMARK_EDIT_X;
		gw->bookmark_start_x = cbi->x;
		gw->bookmark_start_y = gw->bookmark_last_y = cbi->y;
		gw->bookmark_grabbed = cbi->x < FB_BOOKMARK_LIST_WIDTH - 8 &&
				row >= 0 && row < fb_saved_page_count(gw) &&
				document_y >= fb_saved_pages_row_top(gw, row) ? row : -1;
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
		fb_ui_cue(CUE_OPEN, 1.1f);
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

static int
fb_bookmark_find(const char *address)
{
	for (int i = 0; i < fb_bookmark_count; i++) {
		if (strcmp(fb_bookmarks[i].url, address) == 0)
			return i;
	}
	return -1;
}

static void
fb_saved_pages_update_action(struct gui_window *gw)
{
	struct nsurl *url = gw->bookmark_history ? NULL : fb_bookmarkable_url(gw);
	bool available = gw->bookmark_history ? fb_saved_page_count(gw) != 0 : url != NULL;
	fbtk_widget_t *action = gw->bookmark_action;

	action->bg = available ? FB_3DS_ACCENT_LIGHT : FB_3DS_PANEL_BG;
	action->fg = available ? FB_3DS_MENU_TEXT : 0xFF9B9B9B;
	action->u.text.button = available;
	if (gw->bookmark_history)
		fbtk_set_text(action, "Delete History");
	else if (url == NULL)
		fbtk_set_text(action, "Page cannot be bookmarked.");
	else if (fb_bookmark_find(nsurl_access(url)) >= 0)
		fbtk_set_text(action, "Page is already bookmarked.");
	else
		fbtk_set_text(action, "Bookmark This page");
	fbtk_request_redraw(action);
}

static void
fb_history_confirmation_resolve(struct gui_window *gw, bool accept)
{
	fbtk_set_mapping(gw->history_confirmation, false);
	if (accept) {
		urldb_iterate_entries(fb_history_clear_entry);
		urldb_save(FB_HISTORY_FILE);
		fb_start_shortcuts_refresh(gw);
		fb_saved_pages_select(gw, true);
	}
}

static void
fb_bookmarks_show(struct gui_window *gw, bool show)
{
	if (gw->bookmarks_window == NULL) {
		return;
	}
	if (!show && gw->history_confirmation->mapped)
		fbtk_set_mapping(gw->history_confirmation, false);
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
		fb_motion_begin(gw, MOTION_SAVED, true);
	gw->bookmark_history = history;
	gw->bookmark_scroll = 0;
	gw->saved_focus = -1;
	if (gw->history_confirmation->mapped)
		fbtk_set_mapping(gw->history_confirmation, false);
	if (history) {
		fb_recent_history_count = 0;
		urldb_iterate_entries(fb_history_collect);
		fb_history_arrange();
	}
	fbtk_set_mapping(gw->bookmark_status, !history);
	fbtk_set_pos_and_size(gw->bookmark_list, 9,
			history ? FB_HISTORY_LIST_Y : FB_BOOKMARK_LIST_Y,
			FB_BOOKMARK_LIST_WIDTH, fb_saved_pages_view_height(gw));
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

	if (gw->history_confirmation->mapped) {
		if (key == NSFB_KEY_RETURN)
			fb_history_confirmation_resolve(gw, true);
		else if (key == NSFB_KEY_DISMISS || key == NSFB_KEY_BROWSER_BACK)
			fb_history_confirmation_resolve(gw, false);
		return key != NSFB_KEY_MOUSE_1;
	}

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
			row = fb_saved_pages_first_row(gw, gw->bookmark_scroll);
		else
			row += key == NSFB_KEY_UP ? -1 : 1;
		gw->saved_focus = max(0, min(count - 1, row));
		row_top = fb_saved_pages_row_top(gw, gw->saved_focus);
		row_bottom = row_top + (gw->bookmark_history ?
				FB_HISTORY_ROW_HEIGHT : FB_BOOKMARK_ROW_HEIGHT);
		gw->bookmark_scroll = max(row_bottom - fb_saved_pages_view_height(gw),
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
		gw->settings_notice = NULL;
		gw->settings_confirmation = 0;
		gw->settings_help_topic = 0;
		gw->settings_scroll = 0;
		gw->settings_touch_y = -1;
		fb_url_slide_stop(gw);
		fb_motion_begin(gw, MOTION_SETTINGS, true);
		fb_menu_show(gw, false);
		fbtk_set_mapping(gw->settings_help, true);
		fb_3ds_show_panel(gw, gw->settings_window, true);
	} else {
		if (!gw->settings_window->mapped) {
			fbtk_set_mapping(gw->settings_help, false);
			return;
		}
		fb_url_slide_stop(gw);
		fb_motion_begin(gw, MOTION_SETTINGS, false);
		fbtk_set_mapping(gw->settings_help, false);
		fb_3ds_show_panel(gw, gw->settings_window, false);
	}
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
	fb_search_engine = (fb_search_engine + 1) % FB_PROVIDER_COUNT;
	fb_search_engine_save();
	if (gw->search_engine_button != NULL) {
		fbtk_set_text(gw->search_engine_button,
				fb_providers[fb_search_engine].name);
	}
	if (gw->menu != NULL) {
		fbtk_request_redraw(gw->menu);

	}
	return 1;
}

static void
fb_settings_toggle_javascript(struct gui_window *gw)
{
	bool enabled = !nsoption_bool(enable_javascript);
	FILE *options = fopen(FB_JAVASCRIPT_FILE, "w");
	bool saved = false;

	if (options != NULL) {
		saved = fputs(enabled ? "1\n" : "0\n", options) >= 0;
		if (fclose(options) != 0)
			saved = false;
	}
	nsoption_set_bool(enable_javascript, enabled);
	gw->settings_notice = saved ? "Applies on reload" : "Could not save";
}

static int
fb_settings_wrap_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	FILE *options;

	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;
	if (gw->menu_visible && fb_bookmarkable_url(gw) == NULL)
		return 1;
	fb_ui_cue(CUE_KEY, 0.9f);
	gw->text_wrap = !gw->text_wrap;
	if (gw->settings_wrap != NULL)
		fbtk_set_text(gw->settings_wrap, gw->text_wrap ?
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
	if (gw->menu_visible && fb_bookmarkable_url(gw) == NULL)
		return 1;
	fb_ui_cue(CUE_KEY, 0.9f);
	user_agent_set_mobile(!user_agent_is_mobile());
	for (struct gui_window *tab = window_list; tab != NULL; tab = tab->next) {
		if (tab->menu_mobile_toggle != NULL)
			fbtk_request_redraw(tab->menu_mobile_toggle);
	}
	browser_window_reload(gw->bw, true);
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
		if (!gw->menu_visible)
			fbtk_set_text(status, "Open a page first");
		return 1;
	}
	address = nsurl_access(url);
	title = browser_window_get_title(gw->bw);
	if ((title == NULL) || (title[0] == '\0')) {
		title = address;
	}

	i = fb_bookmark_find(address);
	if (i >= 0) {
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
	else {
		fb_saved_pages_update_action(gw);
		fb_bookmarks_refresh(gw);
	}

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
	if (fb_recent_history_count != 0)
		fbtk_set_mapping(gw->history_confirmation, true);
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
	if (widget->parent != gw->toolbar)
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
#ifndef __3DS__
	framebuffer_set_cursor(&caret_image);
#endif
	return 0;
}

static int
set_ptr_default_move(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
#ifndef __3DS__
	framebuffer_set_cursor(&pointer_image);
#endif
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
fb_3ds_clock_tick(void *pw)
{
	struct gui_window *gw = pw;
	char label[32] = "";
	static const char *const days[] = {
		"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"
	};
	time_t now = time(NULL);
	struct tm *local = localtime(&now);
	if (local != NULL) {
		snprintf(label, sizeof(label), "%02d/%02d (%s) %02d:%02d",
				local->tm_mday, local->tm_mon + 1,
				days[local->tm_wday], local->tm_hour,
				local->tm_min);
	}
	fbtk_set_text(gw->clock, label);

	/* Repaint the separator even when the minute has not changed. */
	fbtk_request_redraw(gw->clock);
	framebuffer_schedule(500 - (int)(osGetTime() % 500), fb_3ds_clock_tick, gw);
}

static void
fb_3ds_status_update(void *pw)
{
	struct gui_window *gw = pw;
	int wifi = min(osGetWifiStrength(), 3);
	bool connected = wifi > 0;
	u32 status;
	u8 level, charge_state;
	int battery = -1;
	bool charging = false;

	if (R_SUCCEEDED(acInit())) {
		if (R_SUCCEEDED(ACU_GetStatus(&status)))
			connected = status == 3;
		acExit();
	}
	if (connected != gw->network_connected) {
		gw->network_connected = connected;
		fbtk_request_redraw(gw->connection_label);
		if (gw->settings_window->mapped)
			fbtk_request_redraw(gw->settings_list);
	}
	if (!connected)
		wifi = 0;

	if (R_SUCCEEDED(ptmuInit())) {
		if (R_SUCCEEDED(PTMU_GetBatteryLevel(&level)))
			battery = min(level, 5);
		if (R_SUCCEEDED(PTMU_GetBatteryChargeState(&charge_state)))
			charging = charge_state != 0;
		ptmuExit();
	}
	if (wifi != gw->wifi_level) {
		gw->wifi_level = wifi;
		fbtk_request_redraw(gw->signal_bars);
	}
	if (battery != gw->battery_level || charging != gw->battery_charging) {
		gw->battery_level = battery;
		gw->battery_charging = charging;
		fbtk_request_redraw(gw->status_indicators);
	}
	framebuffer_schedule(5000, fb_3ds_status_update, gw);
}

static int
fb_3ds_signal_bars_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	nsfb_t *nsfb = fbtk_get_nsfb(widget);
	nsfb_bbox_t area, dot, stem;
	const colour active = 0xFFDBA52E;
	const colour idle = FB_3DS_STATUS_DIVIDER;
	const colour antenna = gw->wifi_level > 0 ? active : idle;

	fbtk_get_bbox(widget, &area);
	nsfb_claim(nsfb, &area);
	nsfb_plot_set_clip(nsfb, &area);
	nsfb_plot_rectangle_fill(nsfb, &area, FB_3DS_STATUS_BG);
	dot = (nsfb_bbox_t) { area.x0 + 1, area.y0, area.x0 + 6, area.y0 + 5 };
	stem = (nsfb_bbox_t) { area.x0 + 3, area.y0 + 5, area.x0 + 5, area.y1 - 1 };
	nsfb_plot_ellipse_fill(nsfb, &dot, antenna);
	nsfb_plot_rectangle_fill(nsfb, &stem, antenna);
	for (int i = 0; i < 3; i++) {
		const int height = 6 + i * 4;
		const int x = area.x0 + 7 + i * 5;
		const bool on = i < gw->wifi_level;

		fbtk_plot_rounded_gradient(nsfb, x, area.y1 - 1 - height, 4, height, 1,
				on ? 0xFFE5B34C : idle, on ? active : idle);
	}
	nsfb_plot_set_clip(nsfb, NULL);
	nsfb_update(nsfb, &area);
	return 0;
}

static int
fb_3ds_connection_label_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t area;
	const bool online = gw->network_connected;
	const char *label = gw->network_connected ? "Internet" : "Offline";

	fbtk_get_bbox(widget, &area);
	nsfb_claim(surface, &area);
	nsfb_plot_set_clip(surface, &area);
	nsfb_plot_rectangle_fill(surface, &area, FB_3DS_STATUS_BG);
	fbtk_plot_rounded_gradient(surface, area.x0, area.y0,
			area.x1 - area.x0, area.y1 - area.y0, 4,
			online ? 0xFFE6B44D : FB_3DS_TOOLBAR_BG,
			online ? 0xFFC99A28 : FB_3DS_TOOLBAR_SHADE);
	fb_spaced_label(surface, &area, area.x0 + 5, area.y0, area.x1 - 5, area.y1,
			11, online ? FB_COLOUR_WHITE : FB_3DS_STATUS_PRIMARY, label, true);
	nsfb_plot_set_clip(surface, NULL);
	nsfb_update(surface, &area);
	return 0;
}

static int
fb_3ds_loading_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t area, rule;

	fbtk_get_bbox(widget, &area);
	nsfb_claim(surface, &area);
	nsfb_plot_set_clip(surface, &area);
	fbtk_plot_vertical_gradient(surface, &area, 0xFFF4F4F4, 0xFFEAEAEA);
	rule = (nsfb_bbox_t) { area.x0, area.y1 - 1, area.x1, area.y1 };
	nsfb_plot_rectangle_fill(surface, &rule, FB_3DS_STATUS_DIVIDER);
	if (gw->throbber_index >= 0) {
		const int segment = 92;
		int offset = (area.x1 - area.x0 - segment) * gw->throbber_index / 7;
		nsfb_bbox_t light = { area.x0 + offset, area.y1 - 2,
				area.x0 + offset + segment, area.y1 };

		nsfb_plot_rectangle_fill(surface, &light, FB_3DS_STATUS_BLUE);
	}
	nsfb_plot_set_clip(surface, NULL);
	nsfb_update(surface, &area);
	return 0;
}

static void
fb_draw_spaced_label(nsfb_t *surface, nsfb_bbox_t *visible,
		int x0, int y0, int x1, int y1, int size,
		colour ink, const char *label, bool centered, bool hide_colon);

static int
fb_3ds_clock_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t area;
	const char *text = fbtk_get_text(widget);

	(void)cbi;
	fbtk_get_bbox(widget, &area);
	nsfb_claim(surface, &area);
	nsfb_plot_set_clip(surface, &area);
	nsfb_plot_rectangle_fill(surface, &area, FB_3DS_STATUS_BG);
	if (text != NULL)
		fb_draw_spaced_label(surface, &area, area.x0, area.y0, area.x1, area.y1,
				14, 0xFF393939, text, true, osGetTime() % 1000 >= 500);
	nsfb_plot_set_clip(surface, NULL);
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

	shape = (nsfb_bbox_t) { x, y + 6, x + 3, y + 12 };
	nsfb_plot_rectangle_fill(nsfb, &shape, FB_3DS_STATUS_PRIMARY);
	nsfb_plot_set_clip(nsfb, &area);
	fbtk_plot_rounded_gradient(nsfb, x + 2, y + 1, 25, 16, 3,
			FB_3DS_STATUS_PRIMARY, FB_3DS_STATUS_PRIMARY);
	fbtk_plot_rounded_gradient(nsfb, x + 3, y + 2, 23, 14, 2,
			0xFFF4F0EC, 0xFFF4F0EC);
	if (gw->battery_level > 0)
		fbtk_plot_rounded_gradient(nsfb, x + 4, y + 3, gw->battery_level * 4, 12, 1,
				0xFF73BDF0, 0xFF2877D9);
	if (gw->battery_charging) {
		const int bolt[] = { x + 16, y + 4, x + 10, y + 10, x + 14, y + 10,
				x + 13, y + 14, x + 20, y + 8, x + 16, y + 8 };

		nsfb_plot_polygon(nsfb, bolt, 6, FB_3DS_STATUS_PRIMARY);
	}
	nsfb_plot_set_clip(nsfb, NULL);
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
		colour face = i == 2 ? FB_3DS_TOOL_TILE : FB_3DS_TOOL_FACE;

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

/* Project the two physical viewports into a common document map.
 * A touch-first page starts below the top screen until it is scrolled. */
static void
fb_minimap_show(struct gui_window *gw)
{
	int width, height;
	if (gw->minimap == NULL)
		return;
	bool visible = !gw->network_error && !gw->start_page_shown && !fb_3ds_overlay_visible(gw) &&
			!fbtk_osk_visible() && browser_window_get_content(gw->bw) != NULL &&
			browser_window_get_extents(gw->bw, true, &width, &height) == NSERROR_OK &&
			width > 0 && height > 0;
	if (gw->minimap->mapped != visible)
		fbtk_set_mapping(gw->minimap, visible);
	else if (visible)
		fbtk_request_redraw(gw->minimap);
}

static void
fb_minimap_screen(nsfb_t *surface, nsfb_bbox_t map, float scale,
		int left, int top, int width, int height, bool touch)
{
	nsfb_bbox_t area = {
		max(map.x0, map.x0 + (int)roundf(left * scale)),
		max(map.y0, map.y0 + (int)roundf(top * scale)),
		min(map.x1, map.x0 + (int)roundf((left + width) * scale)),
		min(map.y1, map.y0 + (int)roundf((top + height) * scale))
	};
	if (area.x1 <= area.x0 || area.y1 <= area.y0)
		return;
	nsfb_colour_t tint = touch ? 0x32c4b635 : 0x30cab72b;
	nsfb_plot_bitmap(surface, &area, &tint, 1, 1, 1, true);
	/* The outline API includes its final point, unlike the bitmap. */
	area.x1--;
	area.y1--;
	nsfb_plot_rectangle(surface, &area, 1, touch ? 0xffefe75a : 0xffedd948,
			false, false);
}

static int
fb_minimap_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	struct browser_widget_s *browser = fbtk_get_userpw(gw->browser);
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t bounds;
	int cw, ch;

	if (browser_window_get_extents(gw->bw, true, &cw, &ch) != NSERROR_OK ||
	    cw <= 0 || ch <= 0 || fb_3ds_overlay_visible(gw))
		return 0;
	fbtk_get_bbox(widget, &bounds);
	float scale = min((float)(bounds.x1 - bounds.x0) / cw,
			(float)(bounds.y1 - bounds.y0) / ch);
	nsfb_bbox_t map = { bounds.x1 - max(3, (int)roundf(cw * scale)),
			bounds.y1 - max(3, (int)roundf(ch * scale)), bounds.x1, bounds.y1 };
	int x = browser->scrollx - fb_3ds_page_offset_x(gw);
	int y = browser->scrolly - browser->origin_y - FB_3DS_STATUS_HEIGHT;
	nsfb_colour_t shade = 0x50403b36;
	nsfb_claim(surface, &bounds);
	/* Animation invalidations can miss the map entirely. Restore the
	 * covered page pixels before compositing another translucent frame. */
	int page_right = fb_3ds_page_paint_width(gw) - x;
	int page_top = -y;
	struct rect clip = { max(map.x0, -x), max(map.y0, page_top),
			min(map.x1, page_right), min(map.y1, page_top + ch) };
	if (clip.x1 > clip.x0 && clip.y1 > clip.y0) {
		struct redraw_context ctx = {
			.interactive = true, .background_images = true, .plot = &fb_plotters
		};
		uint8_t *pixels;
		int pitch;
		nsfb_get_buffer(surface, &pixels, &pitch);
		if (page_rows.owner == gw && page_rows.y == browser->scrolly &&
				pixels && page_rows.pitch == pitch &&
				pitch % FB_3DS_TOP_WIDTH == 0 &&
				clip.y0 >= FB_3DS_STATUS_HEIGHT && clip.y1 <= page_rows.bottom) {
			int stride = pitch / FB_3DS_TOP_WIDTH;
			for (int line = clip.y0; line < clip.y1; line++) {
				int row = (line + page_rows.y) % FB_3DS_PAGE_HEIGHT;
				memcpy(pixels + line * pitch + clip.x0 * stride,
						page_rows.data + row * pitch + clip.x0 * stride,
						(clip.x1 - clip.x0) * stride);
			}
		} else {
			browser_window_redraw(gw->bw, -x, page_top, &clip, &ctx);
		}
	}
	nsfb_plot_set_clip(surface, &bounds);
	nsfb_plot_bitmap(surface, &map, &shade, 1, 1, 1, true);
	fb_minimap_screen(surface, map, scale, x, y, FB_3DS_TOP_WIDTH,
			FB_3DS_SCREEN_HEIGHT, false);
	fb_minimap_screen(surface, map, scale, x + FB_3DS_TOUCH_X,
			y + FB_3DS_SCREEN_HEIGHT, FB_3DS_TOUCH_WIDTH,
			FB_3DS_SCREEN_HEIGHT, true);
	nsfb_plot_set_clip(surface, NULL);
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
	gw->loading_strip = fbtk_create_user(strip, 0, FB_3DS_STATUS_HEIGHT - FB_3DS_STATUS_RULE_HEIGHT,
			FB_3DS_TOP_WIDTH, FB_3DS_STATUS_RULE_HEIGHT, NULL);
	fbtk_set_handler(gw->loading_strip, FBTK_CBT_REDRAW,
			fb_3ds_loading_redraw, gw);

	gw->signal_bars = fbtk_create_user(strip, 1, 2, 22, 17, NULL);
	fbtk_set_handler(gw->signal_bars, FBTK_CBT_REDRAW,
			fb_3ds_signal_bars_redraw, gw);

	gw->connection_label = fbtk_create_user(strip, 27, 2, 106, 16, NULL);
	fbtk_set_handler(gw->connection_label, FBTK_CBT_REDRAW,
			fb_3ds_connection_label_redraw, gw);
	gw->network_connected = false;

	/* Reload lives in the bottom URL bar, matching the official layout. */
	gw->security_badge = fbtk_create_user(strip, 0, 0, 1, 1, NULL);
	fbtk_set_handler(gw->security_badge, FBTK_CBT_REDRAW,
			fb_3ds_security_redraw, gw);
	fbtk_set_mapping(gw->security_badge, false);

	gw->clock = fbtk_create_text(strip, 221, 0, 147, 19,
			FB_3DS_STATUS_BG, FB_3DS_STATUS_PRIMARY, false);
	fbtk_set_handler(gw->clock, FBTK_CBT_REDRAW, fb_3ds_clock_redraw, NULL);
	gw->status_indicators = fbtk_create_user(strip, 370, 1, 28, 18, NULL);
	fbtk_set_handler(gw->status_indicators, FBTK_CBT_REDRAW,
			fb_3ds_status_indicators, gw);
}

static void
fb_fill_round_rect(nsfb_t *surface, int x, int y, int width, int height,
		int radius, colour fill)
{
	/* Use identical pixel coverage for solid borders and gradient faces.
	 * Separate corner ellipses can extend beyond the last scanline. */
	fbtk_plot_rounded_gradient(surface, x, y, width, height, radius, fill, fill);
}

static void
fb_3ds_lock(nsfb_t *surface, int x, int y, colour ink)
{
	nsfb_bbox_t shackle = { x + 4, y, x + 12, y + 9 };
	nsfb_bbox_t body = { x + 2, y + 6, x + 14, y + 16 };
	nsfb_bbox_t hole = { x + 7, y + 9, x + 9, y + 13 };

	nsfb_plot_ellipse(surface, &shackle, ink);
	nsfb_plot_rectangle_fill(surface, &body, ink);
	nsfb_plot_rectangle_fill(surface, &hole, 0xFFFFFFFF);
}

/* Real favicon tiles.  The core hands the frontend an hlcache handle
 * through gui_window_table::set_icon(); its bitmap is an nsfb surface
 * (ABGR8888 with alpha or XBGR8888 when opaque).  It is resampled to the
 * 16x16 tile used by the original Favicon0 texture.  The slot table lives
 * here so gui.h keeps its shape. */
#define FB_FAVICON_SIZE 16

struct fb_favicon {
	struct gui_window *gw;
	bool valid;
	struct fbtk_bitmap bitmap;
	nsfb_colour_t pixels[FB_FAVICON_SIZE * FB_FAVICON_SIZE];
};

static struct fb_favicon fb_favicons[FB_3DS_MAX_TABS];

static struct fb_favicon *
fb_favicon_slot(struct gui_window *gw, bool create)
{
	struct fb_favicon *free_slot = NULL;
	size_t i;

	if (gw == NULL)
		return NULL;
	for (i = 0; i < sizeof(fb_favicons) / sizeof(fb_favicons[0]); i++) {
		if (fb_favicons[i].gw == gw)
			return &fb_favicons[i];
		if (fb_favicons[i].gw == NULL && free_slot == NULL)
			free_slot = &fb_favicons[i];
	}
	if (!create || free_slot == NULL)
		return NULL;
	memset(free_slot, 0, sizeof(*free_slot));
	free_slot->gw = gw;
	free_slot->bitmap.width = FB_FAVICON_SIZE;
	free_slot->bitmap.height = FB_FAVICON_SIZE;
	free_slot->bitmap.pixdata = (uint8_t *)free_slot->pixels;
	free_slot->bitmap.opaque = false;
	return free_slot;
}

static struct fbtk_bitmap *
fb_favicon_bitmap(struct gui_window *gw)
{
	struct fb_favicon *slot = fb_favicon_slot(gw, false);

	return (slot != NULL && slot->valid) ? &slot->bitmap : NULL;
}

static void
fb_favicon_release(struct gui_window *gw)
{
	struct fb_favicon *slot = fb_favicon_slot(gw, false);

	if (slot != NULL) {
		slot->gw = NULL;
		slot->valid = false;
	}
}

static void
fb_favicon_set(struct gui_window *gw, struct bitmap *source)
{
	struct fb_favicon *slot = fb_favicon_slot(gw, true);
	struct gui_bitmap_table *table = framebuffer_bitmap_table;
	unsigned char *buffer;
	size_t stride;
	bool opaque;
	int width, height;
	int x, y;

	if (slot == NULL)
		return;
	slot->valid = false;
	if (source == NULL || table == NULL)
		return;
	buffer = table->get_buffer(source);
	width = table->get_width(source);
	height = table->get_height(source);
	stride = table->get_rowstride(source);
	opaque = table->get_opaque(source);
	if (buffer == NULL || width < 1 || height < 1)
		return;

	/* Nearest-neighbour resample of any source size (the 16x16 rule:
	 * square tiles with a 16 pixel pitch are the common case, but
	 * favicons also arrive as 32x32 or 48x48). */
	for (y = 0; y < FB_FAVICON_SIZE; y++) {
		int sy = y * height / FB_FAVICON_SIZE;

		for (x = 0; x < FB_FAVICON_SIZE; x++) {
			int sx = x * width / FB_FAVICON_SIZE;
			uint32_t pixel;

			memcpy(&pixel, buffer + sy * stride + sx * 4, 4);
			if (opaque)
				pixel |= 0xFF000000;
			slot->pixels[y * FB_FAVICON_SIZE + x] = pixel;
		}
	}
	slot->valid = true;
}

static void
fb_favicon_paint(nsfb_t *surface, struct gui_window *gw, int x, int y)
{
	struct fb_favicon *slot = fb_favicon_slot(gw, false);
	nsfb_bbox_t box = { x, y, x + FB_FAVICON_SIZE, y + FB_FAVICON_SIZE };

	if (slot == NULL || !slot->valid)
		return;
	nsfb_plot_bitmap(surface, &box, slot->pixels, FB_FAVICON_SIZE,
			FB_FAVICON_SIZE, FB_FAVICON_SIZE, true);
}

/* The address field and its editor share the same hint typography. */
void
gui_3ds_url_guide(fbtk_widget_t *widget)
{
	nsfb_bbox_t b;
	fbtk_get_bbox(widget, &b);
	fb_spaced_label(fbtk_get_nsfb(widget), &b, b.x0 + 21, b.y0 + 1,
			b.x1 - 20, b.y0 + 26, 13, 0xffababab, FB_3DS_URLBAR_HINT, false);
}

static int
fb_url_label_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t b;
	fbtk_get_bbox(widget, &b);
	nsfb_claim(surface, &b);
	fb_spaced_label(surface, &b, b.x0, b.y0, b.x1, b.y1 - 4, 13,
			0xff141414, fbtk_get_text(widget), false);
	nsfb_update(surface, &b);
	return 0;
}

static int
fb_3ds_url_bar_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t bounds, frame, interior, cell;
	int right, favicon_y;

	fbtk_get_bbox(widget, &bounds);
	right = bounds.x1 - FB_3DS_URLBAR_RELOAD_WIDTH;
	nsfb_claim(surface, &bounds);
	nsfb_plot_set_clip(surface, &bounds);
	fbtk_plot_vertical_gradient(surface, &bounds, 0xffededed, 0xfffafafa);
	nsfb_bbox_t rule = {bounds.x0, bounds.y1 - 1, bounds.x1, bounds.y1};
	nsfb_plot_rectangle_fill(surface, &rule, 0xff838383);
	frame = (nsfb_bbox_t) { bounds.x0 + FB_3DS_URLBAR_INSET_X,
			bounds.y0 + FB_3DS_URLBAR_INSET_Y,
			bounds.x1 - FB_3DS_URLBAR_INSET_X, bounds.y1 - FB_3DS_URLBAR_INSET_Y - 1 };
	interior = (nsfb_bbox_t) { frame.x0 + 1, frame.y0 + 1, frame.x1 - 1, frame.y1 - 1 };
	fbtk_plot_rounded_gradient(surface, frame.x0, frame.y0,
			frame.x1 - frame.x0, frame.y1 - frame.y0,
			FB_3DS_URLBAR_RADIUS, 0xff909090, 0xffcecece);

	/* Draw both halves without overpainting the antialiased inner edge. */
	cell = (nsfb_bbox_t) { interior.x0, interior.y0, right, interior.y1 };
	nsfb_plot_set_clip(surface, &cell);
	fbtk_plot_rounded_gradient(surface, interior.x0, interior.y0,
			interior.x1 - interior.x0, interior.y1 - interior.y0,
			FB_3DS_URLBAR_RADIUS - 1,
			gw->url_pressed ? 0xfff6c516 : FB_3DS_ADDRESS_BG,
			gw->url_pressed ? 0xfff4d758 : FB_3DS_ADDRESS_BG);
	cell.x0 = right;
	cell.x1 = interior.x1;
	nsfb_plot_set_clip(surface, &cell);
	fbtk_plot_rounded_gradient(surface, interior.x0, interior.y0,
			interior.x1 - interior.x0, interior.y1 - interior.y0,
			FB_3DS_URLBAR_RADIUS - 1, 0xfff1f1f1, 0xffdfdfdf);
	cell.x1 = right + 1;
	nsfb_plot_rectangle_fill(surface, &cell, FB_3DS_CONTROL_EDGE);
	nsfb_plot_set_clip(surface, &bounds);
	favicon_y = bounds.y0 + (FB_3DS_URLBAR_HEIGHT - 16) / 2;

	struct nsurl *page = gw != NULL && gw->bw != NULL ?
			browser_window_access_url(gw->bw) : NULL;
	bool blank = page == NULL ||
			nsurl_compare(page, corestring_nsurl_about_blank,
				NSURL_COMPLETE);

	if (gw && gw->network_error) {
		fb_preview_badge(surface, bounds.x0 + 19, favicon_y + 8);
	} else if (!blank && fb_favicon_bitmap(gw) != NULL) {
		fb_favicon_paint(surface, gw, bounds.x0 + 8, favicon_y);
	} else if (!blank) {
		browser_window_page_info_state state =
				browser_window_get_page_info_state(gw->bw);
		colour ink = 0xFFB9B9B9;

		if (state == PAGE_STATE_SECURE)
			ink = 0xFF47B043;      /* display #43B047 */
		else if (state == PAGE_STATE_INSECURE ||
			 state == PAGE_STATE_SECURE_OVERRIDE ||
			 state == PAGE_STATE_SECURE_ISSUES)
			ink = 0xFF00A0F0;      /* display #F0A000 */
		fb_3ds_lock(surface, bounds.x0 + 8, favicon_y, ink);
	}
	nsfb_plot_set_clip(surface, NULL);
	nsfb_update(surface, &bounds);
	return 0;
}

static void
fb_3ds_url_display(struct gui_window *gw, const char *address)
{
	const char *text = address;
	bool blank = text == NULL || text[0] == '\0' ||
			strcmp(text, "about:blank") == 0;

	if (gw == NULL || gw->url_bar_text == NULL)
		return;
	if (blank) {
		fbtk_set_text(gw->url_bar_text, FB_3DS_URLBAR_HINT);
		if (gw->url_bar_favicon != NULL)
			fbtk_set_mapping(gw->url_bar_favicon, false);
	} else {
		if (strncasecmp(text, "http://", 7) == 0)
			text += 7;
		else if (strncasecmp(text, "https://", 8) == 0)
			text += 8;
		size_t len = strlen(text);
		if (gw->network_error && len && text[len - 1] == '/' &&
		    strchr(text, '/') == text + len - 1) {
			char *short_url = strndup(text, len - 1);
			fbtk_set_text(gw->url_bar_text, short_url ? short_url : text);
			free(short_url);
		} else {
			fbtk_set_text(gw->url_bar_text, text);
		}
	}
	fb_3ds_url_bar_update_mapping(gw, blank);
	if (gw->url_bar != NULL && gw->url_bar->mapped)
		fbtk_request_redraw(gw->url_bar);
}


/* Backfill the gradient when an icon redraws on its own (e.g. history changes). */
/* The tab popup and toolbar have separate clips. Keep the tip aligned
 * with the centre of the front sheet, including on icon-only redraws. */
#define FB_TAB_BUTTON_X 229
#define FB_TAB_BUTTON_WIDTH 46
#define FB_TAB_TIP_X (FB_3DS_TOUCH_X + FB_TAB_BUTTON_X + FB_TAB_BUTTON_WIDTH / 2 - 2)

static void
fb_popup_pointer(nsfb_t *surface, int center)
{
	for (int row = 0; row < 11; row++) {
		int width = (12 - row) / 2;
		int y = FB_3DS_TOOLBAR_Y - 4 + row;
		nsfb_bbox_t span = { center - width, y, center + width, y + 1 };
		colour face = fbtk_mix_colour(0xfff5f5f5, 0xffeeeeee, row, 10);
		nsfb_plot_rectangle_fill(surface, &span, face);
		if (row & 1) {
			nsfb_plot_point(surface, span.x0 - 1, y, 0xffc9c9c9);
			nsfb_plot_point(surface, span.x1, y, 0xffc9c9c9);
		}
	}
}

/* The front sheet has a 12 by 11 pixel interior. Use fixed pixel
 * digits so even the two-digit tab limit fits without font clipping. */
static int
fb_tab_counter_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	static const unsigned char digits[10][7] = {
		{14,17,17,17,17,17,14}, {4,12,4,4,4,4,14},
		{14,17,1,2,4,8,31}, {30,1,1,14,1,1,30},
		{2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
		{14,16,16,30,17,17,14}, {31,1,2,4,8,8,8},
		{14,17,17,14,17,17,14}, {14,17,17,15,1,1,14}
	};
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t box, face;
	int count = fb_tabs_count();
	colour ink = 0xff161616;
	fbtk_get_bbox(widget, &box);
	fbtk_get_bbox(widget->parent, &face);
	int x = box.x0, y = box.y0;
	nsfb_claim(surface, &box);
	nsfb_plot_set_clip(surface, &box);
	fbtk_plot_vertical_gradient(surface, &face, FB_3DS_TOOLBAR_BG, FB_3DS_TOOLBAR_SHADE);
	fb_fill_round_rect(surface, x + 4, y + 5, 16, 15, 3, ink);
	fb_fill_round_rect(surface, x + 6, y + 7, 12, 11, 2, 0xffeeeeee);
	fb_fill_round_rect(surface, x, y + 1, 16, 15, 3, ink);
	fb_fill_round_rect(surface, x + 2, y + 3, 12, 11, 2, 0xfffafafa);
	if (count > 1) {
		for (int n = count >= 10 ? 1 : 0; n >= 0; n--) {
			int d = n ? count / 10 : count % 10;
			int left = x + (count >= 10 ? 8 - 6 * n : 5);
			for (int r = 0; r < 7; r++)
				for (int c = 0; c < 5; c++)
					if (digits[d][r] & (16 >> c))
						nsfb_plot_point(surface, left + c, y + 5 + r, ink);
		}
	}
	struct gui_window *gw = cbi->context;
	if (gw->tabs_panel && gw->tabs_panel->mapped)
		fb_popup_pointer(surface, FB_TAB_TIP_X);
	nsfb_plot_set_clip(surface, NULL);
	nsfb_update(surface, &box);
	return 0;
}

static int
fb_3ds_chrome_icon_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	bool address = cbi->context != NULL;
	nsfb_t *surface = fbtk_get_nsfb(widget);
	struct fbtk_bitmap *bitmap = widget->u.bitmap.bitmap;
	nsfb_bbox_t box, face;

	fbtk_get_bbox(widget, &box);
	fbtk_get_bbox(widget->parent, &face);
	nsfb_claim(surface, &box);
	nsfb_plot_set_clip(surface, &box);
	if (address) {
		face.y0 += FB_3DS_URLBAR_INSET_Y + 1;
		face.y1 -= FB_3DS_URLBAR_INSET_Y + 2;
	}
	fbtk_plot_vertical_gradient(surface, &face,
			address ? 0xfff1f1f1 : FB_3DS_TOOLBAR_BG,
			address ? 0xffdfdfdf : FB_3DS_TOOLBAR_SHADE);
	/* Keep both Reload and Stop centred at their native sizes. */
	nsfb_bbox_t icon = box;
	icon.x0 += (box.x1 - box.x0 - bitmap->width) / 2;
	icon.x1 = icon.x0 + bitmap->width;
	nsfb_plot_bitmap(surface, &icon, (nsfb_colour_t *)bitmap->pixdata,
			bitmap->width, bitmap->height, bitmap->width, !bitmap->opaque);
	if (!address && fb_active_window != NULL &&
	    widget->parent == fb_active_window->toolbar &&
	    fb_active_window->menu_visible &&
	    box.x0 <= FB_3DS_TOUCH_X + 297 && box.x1 > FB_3DS_TOUCH_X + 297) {
		fb_popup_pointer(surface, FB_3DS_TOUCH_X + 297);
	}
	nsfb_plot_set_clip(surface, NULL);
	nsfb_update(surface, &box);
	return 0;
}

static void
create_3ds_url_bar(struct gui_window *gw)
{
	fbtk_widget_t *bar, *target;
	const int cell = FB_3DS_URLBAR_RELOAD_WIDTH;
	const int reload_x = FB_3DS_TOUCH_WIDTH - cell;
	const int address_y = 0;

	/* 38 px address row (TopBar B_Whole 320x38) below the tab row. */
	bar = fbtk_create_window(gw->window, FB_3DS_TOUCH_X,
			FB_3DS_URLBAR_Y,
			FB_3DS_TOUCH_WIDTH,
			FB_3DS_URLBAR_HEIGHT,
			FB_COLOUR_WHITE);
	gw->url_bar = bar;

	target = fbtk_create_user(bar, 0, 0, FB_3DS_TOUCH_WIDTH,
			FB_3DS_URLBAR_HEIGHT, NULL);
	fbtk_set_handler(target, FBTK_CBT_REDRAW, fb_3ds_url_bar_redraw, gw);
	fbtk_set_handler(target, FBTK_CBT_CLICK, fb_menu_url_click, gw);
	fbtk_set_handler(target, FBTK_CBT_POINTERENTER, fb_url_move, gw);


	/* The leading cell opens Page Info on a loaded page or edits the empty address. */
	target = fbtk_create_fill(bar, 0, address_y, 31,
			FB_3DS_URLBAR_HEIGHT, 0);
	fbtk_set_handler(target, FBTK_CBT_CLICK, fb_menu_info_click, gw);
	gw->url_bar_favicon = fbtk_create_bitmap(bar, 8,
			address_y + (FB_3DS_URLBAR_HEIGHT - 16) / 2, 16, 16,
			FB_3DS_ADDRESS_BG, &internet);
	fbtk_set_mapping(gw->url_bar_favicon, false);

	gw->url_bar_text = fbtk_create_text(bar, 35, address_y + 8,
			reload_x - 39,
			FB_3DS_URLBAR_HEIGHT - 16,
			FB_3DS_ADDRESS_BG, FB_3DS_MENU_TEXT, false);
	fbtk_set_handler(gw->url_bar_text, FBTK_CBT_REDRAW, fb_url_label_redraw, gw);
	fbtk_set_handler(gw->url_bar_text, FBTK_CBT_CLICK,
			fb_menu_url_click, gw);
	fbtk_set_handler(gw->url_bar_text, FBTK_CBT_POINTERENTER,
			fb_url_move, gw);
	fbtk_set_text(gw->url_bar_text, FB_3DS_URLBAR_HINT);

	/* Keep the whole reload cell clickable. */
	target = fbtk_create_fill(bar, reload_x, address_y, cell,
			FB_3DS_URLBAR_HEIGHT, 0);
	fbtk_set_handler(target, FBTK_CBT_CLICK, fb_reload_stop_click, gw);
	gw->reload = fbtk_create_bitmap(bar,
			reload_x + (cell - FB_3DS_URLBAR_INSET_X - FB_3DS_RELOAD_WIDTH + 1) / 2,
			address_y + (FB_3DS_URLBAR_HEIGHT - 20) / 2, FB_3DS_RELOAD_WIDTH, 20,
			FB_3DS_ADDRESS_BG, fb_3ds_chrome_icon(FB_ICON_RELOAD, false));
	fbtk_set_handler(gw->reload, FBTK_CBT_CLICK, fb_reload_stop_click, gw);
	fbtk_set_handler(gw->reload, FBTK_CBT_REDRAW, fb_3ds_chrome_icon_redraw, gw);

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

/* A toolbar icon and its wider hit area use the same click handler.
 * Release on a neighbouring tool cancels instead of activating that tool. */
bool
gui_3ds_toolbar_touch(fbtk_widget_t *target, bool down)
{
	static fbtk_callback started;
	struct gui_window *gw = fb_active_window;
	fbtk_callback tool = NULL;
	if (gw && target && (target->parent == gw->toolbar || target->parent == gw->url_bar)) {
		tool = fbtk_get_handler(target, FBTK_CBT_CLICK);
		if (tool == fb_menu_info_click && gw->start_page_shown)
			tool = fb_menu_url_click;
	}
	if (gw && gw->url_pressed != (down && tool == fb_menu_url_click)) {
		gw->url_pressed = down && tool == fb_menu_url_click;
		fbtk_request_redraw(gw->url_bar);
	}
	if (down) {
		started = tool;
		return true;
	}
	bool accept = tool == started;
	if (accept && gw && target && target != gw->browser &&
	    fbtk_get_handler(target, FBTK_CBT_CLICK) != NULL &&
	    tool != fb_menu_click && tool != fb_tabs_toggle_click && target->parent != gw->tabs_panel) {
		if (target->parent == gw->toolbar || target->parent == gw->url_bar)
			fb_ui_tone(tool == fb_leftarrow_click ? 0.75f : 1.2f);
		else if (target->type == FB_WIDGET_TYPE_TEXT && target->u.text.button)
			fb_ui_tone(1.45f);
	}
	started = NULL;
	return accept;
}

static fbtk_widget_t *
fb_3ds_icon_button(fbtk_widget_t *toolbar, int x, int width,
		struct fbtk_bitmap *bitmap, fbtk_callback click, void *pw)
{
	const int icon_width = bitmap->width;
	const int icon_height = bitmap->height;
	fbtk_widget_t *hit = fbtk_create_fill(toolbar, x, 1, width,
			FB_3DS_TOOLBAR_HEIGHT - 1, 0);

	fbtk_set_handler(hit, FBTK_CBT_CLICK, click, pw);
	fbtk_widget_t *button = fbtk_create_button(toolbar,
			x + (width - icon_width) / 2,
			(FB_3DS_TOOLBAR_HEIGHT - icon_height) / 2,
			icon_width, icon_height, 0, bitmap, click, pw);

	fbtk_set_handler(button, FBTK_CBT_REDRAW, fb_3ds_chrome_icon_redraw, NULL);
	return button;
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
	fb_ui_cue(gw->tabs_panel->mapped ? CUE_BACK : CUE_OPEN, 1.0f);
	if (gw->tabs_panel->mapped)
		fb_popup_motion(gw, true, false);
	fb_tabs_show(gw, !gw->tabs_panel->mapped);
	return 1;
}

static int
fb_scroll_up_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	(void)widget;
	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;
	widget_scroll_y(gw, -100, false);
	return 1;
}

static int
fb_scroll_down_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	(void)widget;
	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;
	widget_scroll_y(gw, 100, false);
	return 1;
}

static int
fb_scroll_arrow_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	bool down = cbi->context != NULL;
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t bounds, face;
	int triangle[6];
	int cx;

	fbtk_get_bbox(widget, &bounds);
	nsfb_claim(surface, &bounds);
	nsfb_plot_set_clip(surface, &bounds);
	nsfb_plot_rectangle_fill(surface, &bounds, FB_3DS_CHROME_EDGE);
	face = (nsfb_bbox_t) { bounds.x0 + 1, bounds.y0 + 1,
			bounds.x1 - 1, bounds.y1 - 1 };
	nsfb_plot_rectangle_fill(surface, &face, 0xFF8C8A8A);
	cx = (bounds.x0 + bounds.x1) / 2;
	if (down) {
		triangle[0] = cx;
		triangle[1] = bounds.y1 - 2;
		triangle[2] = cx - 4;
		triangle[3] = bounds.y0 + 3;
		triangle[4] = cx + 4;
		triangle[5] = bounds.y0 + 3;
	} else {
		triangle[0] = cx;
		triangle[1] = bounds.y0 + 2;
		triangle[2] = cx - 4;
		triangle[3] = bounds.y1 - 3;
		triangle[4] = cx + 4;
		triangle[5] = bounds.y1 - 3;
	}
	nsfb_plot_polygon(surface, triangle, 3, 0xFFFFFFFF);
	nsfb_plot_set_clip(surface, NULL);
	nsfb_update(surface, &bounds);
	return 0;
}

static fbtk_widget_t *
fb_scroll_arrow(fbtk_widget_t *parent, int y, bool down,
		fbtk_callback click, struct gui_window *gw)
{
	/* 22x11 chip, matching the original vertical ScrollBar arrows
	 * (22x11 after the -90 degree rail rotation). */
	fbtk_widget_t *arrow = fbtk_create_user(parent,
			FB_3DS_TOUCH_X + FB_3DS_TOUCH_WIDTH - 24,
			y, 22, 11, NULL);

	fbtk_set_handler(arrow, FBTK_CBT_REDRAW, fb_scroll_arrow_redraw,
			down ? (void *)1 : NULL);
	fbtk_set_handler(arrow, FBTK_CBT_CLICK, click, gw);
	return arrow;
}

static int
fb_3ds_toolbar_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t bounds, rim;

	(void)cbi;
	fbtk_get_bbox(widget, &bounds);
	nsfb_claim(surface, &bounds);
	nsfb_plot_set_clip(surface, &bounds);
	fbtk_plot_vertical_gradient(surface, &bounds, FB_3DS_TOOLBAR_BG,
			FB_3DS_TOOLBAR_SHADE);
	rim = bounds;
	rim.y1 = rim.y0 + 1;
	nsfb_plot_rectangle_fill(surface, &rim, FB_3DS_CONTROL_EDGE);
	rim.y0++;
	rim.y1++;
	nsfb_plot_rectangle_fill(surface, &rim, FB_COLOUR_WHITE);
	struct gui_window *gw = cbi->context;
	if (gw->tabs_panel && gw->tabs_panel->mapped) {
		static const colour shadow[] = {
			0xff646464, 0xff949494, 0xffbebebe, 0xffd9d9d9
		};
		for (int i = 0; i < 4; i++) {
			rim.y0 = bounds.y0 + i;
			rim.y1 = rim.y0 + 1;
			nsfb_plot_rectangle_fill(surface, &rim, shadow[i]);
		}
		fb_popup_pointer(surface, FB_TAB_TIP_X);
	} else if (gw->menu_visible) {
		fb_popup_pointer(surface, FB_3DS_TOUCH_X + 297);
	}
	nsfb_plot_set_clip(surface, NULL);
	nsfb_update(surface, &bounds);
	return 0;
}

static void
create_3ds_toolbar(struct gui_window *gw)
{
	fbtk_widget_t *toolbar;

	/* Fixed scroll shortcuts for pages that use the general viewport. */
	gw->scroll_up = fb_scroll_arrow(gw->window, FB_3DS_START_Y + 4, false,
			fb_scroll_up_click, gw);
	gw->scroll_down = fb_scroll_arrow(gw->window,
			FB_3DS_TOOLBAR_Y - 24, true, fb_scroll_down_click, gw);

	toolbar = fbtk_create_window(gw->window, FB_3DS_TOUCH_X,
			FB_3DS_TOOLBAR_Y, FB_3DS_TOUCH_WIDTH, FB_3DS_TOOLBAR_HEIGHT,
			FB_3DS_TOOLBAR_BG);
	gw->toolbar = toolbar;
	fbtk_set_mapping(toolbar, true);
	fbtk_set_handler(toolbar, FBTK_CBT_REDRAW, fb_3ds_toolbar_redraw, gw);
	for (int i = 1; i < 7; i++) {
		int divider = i * FB_3DS_TOUCH_WIDTH / 7;

		fbtk_create_fill(toolbar, divider - 1, 4, 1, 20,
				FB_3DS_TOOLBAR_RULE);
		fbtk_create_fill(toolbar, divider, 4, 1, 20, FB_COLOUR_WHITE);
	}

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
	fbtk_widget_t *counter = fb_3ds_icon_button(toolbar, FB_TAB_BUTTON_X, FB_TAB_BUTTON_WIDTH,
			fb_3ds_chrome_icon(FB_ICON_TABS, true), fb_tabs_toggle_click, gw);
	fbtk_set_handler(counter, FBTK_CBT_REDRAW, fb_tab_counter_redraw, gw);
	fb_3ds_icon_button(toolbar, 275, 45,
			fb_3ds_chrome_icon(FB_ICON_MENU, true), fb_menu_click, gw);
}

static fbtk_widget_t *
fb_3ds_action_row(fbtk_widget_t *menu, int y, const char *label,
		enum fb_3ds_action_icon icon, fbtk_callback click,
		struct gui_window *gw, fbtk_widget_t **icon_widget)
{
	const int height = FB_ACTION_ROW_HEIGHT - 1;
	fbtk_widget_t *target = fbtk_create_fill(menu, 6, y,
			FB_ACTION_WIDTH - 16, height, 0);
	fbtk_widget_t *picture = fbtk_create_bitmap(menu, 15,
			y + (height - 20) / 2, 20, 20, FB_3DS_ACTION_SURFACE,
			fb_3ds_action_icon(icon, icon_widget == NULL));
	fbtk_widget_t *text = fbtk_create_text(menu, FB_ACTION_LABEL_X,
			y + (height - 18) / 2,
			FB_ACTION_TOGGLE_X - FB_ACTION_LABEL_X - 4, 18,
			FB_3DS_ACTION_SURFACE, FB_3DS_MENU_TEXT, false);

	fbtk_set_handler(target, FBTK_CBT_CLICK, click, gw);
	fbtk_set_handler(picture, FBTK_CBT_CLICK, click, gw);
	fbtk_set_text(text, label);
	fbtk_set_handler(text, FBTK_CBT_CLICK, click, gw);
	if (icon_widget != NULL)
		*icon_widget = picture;
	return text;
}

static int
fb_3ds_menu_checkbox_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t bounds;
	bool available = fb_bookmarkable_url(gw) != NULL;
	bool checked = available && (widget == gw->menu_wrap_toggle ?
			gw->text_wrap : user_agent_is_mobile());
	colour border = available ? 0xFFB6B6B6 : 0xFFDDDDDD;

	fbtk_get_bbox(widget, &bounds);
	nsfb_claim(surface, &bounds);
	nsfb_plot_set_clip(surface, &bounds);
	nsfb_plot_rectangle_fill(surface, &bounds, FB_3DS_ACTION_SURFACE);
	fb_fill_round_rect(surface, bounds.x0, bounds.y0,
			bounds.x1 - bounds.x0, bounds.y1 - bounds.y0, 3,
			checked ? FB_3DS_ACTION_CHECKED : border);
	if (checked) {
		nsfb_point_t tick[] = {
			{ bounds.x0 + 4, bounds.y0 + 9 },
			{ bounds.x0 + 8, bounds.y0 + 13 },
			{ bounds.x0 + 14, bounds.y0 + 5 },
		};
		nsfb_plot_pen_t pen = {
			.stroke_type = NFSB_PLOT_OPTYPE_SOLID,
			.stroke_width = 2,
			.stroke_colour = FB_COLOUR_WHITE,
		};

		nsfb_plot_polylines(surface, 3, tick, &pen);
	} else {
		fb_fill_round_rect(surface, bounds.x0 + 1, bounds.y0 + 1,
				bounds.x1 - bounds.x0 - 2, bounds.y1 - bounds.y0 - 2,
				2, available ? 0xFFF9F9F9 : 0xFFF3F3F3);
	}
	nsfb_plot_set_clip(surface, NULL);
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
	nsfb_plot_set_clip(surface, &bounds);
	int x = bounds.x0, y = bounds.y0;
	int w = bounds.x1 - x, h = bounds.y1 - y;
	fb_fill_round_rect(surface, x, y + 3, w, h - 3, 10, 0xffbababa);
	fb_fill_round_rect(surface, x, y + 2, w, h - 2, 11, 0xff727272);
	fb_fill_round_rect(surface, x, y, w, h - 2, 11, 0xff939393);
	fb_fill_round_rect(surface, x + 1, y + 1, w - 2, h - 4, 10, 0xfff5f5f5);
	fb_popup_pointer(surface, FB_TAB_TIP_X);
	nsfb_plot_set_clip(surface, NULL);
	nsfb_update(surface, &bounds);
	return 0;
}

static int
fb_3ds_action_menu_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t bounds;
	int x, y, w, h;

	(void)cbi;
	fbtk_get_bbox(widget, &bounds);
	x = bounds.x0;
	y = bounds.y0;
	w = bounds.x1 - x;
	h = bounds.y1 - y;
	nsfb_claim(surface, &bounds);
	nsfb_plot_set_clip(surface, &bounds);

	/* Draw the feathered drop edge into the widget so redraws are idempotent. */
	fb_fill_round_rect(surface, x, y + 2, w, h - 2, 12, 0xFFD4D4D4);
	fb_fill_round_rect(surface, x + 1, y + 2, w - 2, h - 3, 11, 0xFFAEAEAE);
	fb_fill_round_rect(surface, x + 2, y + 1, w - 4, h - 3, 10, 0xFF7C7C7C);
	fb_fill_round_rect(surface, x + 2, y, w - 4, h - 3, 10, FB_3DS_ACTION_RIM);
	fb_fill_round_rect(surface, x + 3, y + 1, w - 6, h - 5, 9, FB_COLOUR_WHITE);
	fb_fill_round_rect(surface, x + 4, y + 2, w - 8, h - 7, 8, FB_3DS_ACTION_SURFACE);
	fb_popup_pointer(surface, FB_3DS_TOUCH_X + 297);

	nsfb_plot_set_clip(surface, NULL);
	nsfb_update(surface, &bounds);
	return 0;
}

/* A large labelled key for the address panel. */
static void
fb_3ds_action_button(fbtk_widget_t *parent, int x, int y, int width,
		int height, const char *label, fbtk_callback click,
		struct gui_window *gw)
{
	fbtk_widget_t *widget;

	fb_3ds_key_face(parent, x, y, width, height, FB_3DS_BUTTON_BG,
			FB_3DS_BUTTON_BORDER, FB_COLOUR_WHITE, click, gw);
	widget = fbtk_create_text(parent, x + 10, y + (height - 18) / 2,
			width - 20, 18, FB_3DS_BUTTON_BG, FB_3DS_MENU_TEXT,
			false);
	fbtk_set_text(widget, label);
	fbtk_set_handler(widget, FBTK_CBT_CLICK, click, gw);
}

static void
create_3ds_menu(struct gui_window *gw)
{
	fbtk_widget_t *menu, *address, *actions;
	int y;

	menu = fbtk_create_window(gw->window, FB_3DS_TOUCH_X,
			FB_3DS_TOOLBAR_Y - FB_ACTION_AREA_HEIGHT,
			FB_ACTION_WIDTH, FB_ACTION_AREA_HEIGHT,
			FB_3DS_DIALOG_BG);
	gw->menu = menu;
	fbtk_set_handler(menu, FBTK_CBT_REDRAW, fb_3ds_action_menu_redraw, NULL);

	address = fbtk_create_window(menu, 2, 2, FB_ACTION_WIDTH - 4,
			FB_ACTION_ADDRESS_HEIGHT + FB_3DS_MENU_KEYS_HEIGHT - 2,
			FB_3DS_DIALOG_BG);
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
	fbtk_set_text(gw->search_engine_button, fb_providers[fb_search_engine].name);
	gw->menu_url = fbtk_create_writable_text(address, 72, 7,
			FB_ACTION_WIDTH - 78, 28,
			FB_COLOUR_WHITE, FB_3DS_MENU_TEXT, true, fb_menu_url_enter, gw);
	fbtk_set_text_hint(gw->menu_url, "Enter a URL or search term");
	fbtk_set_handler(gw->menu_url, FBTK_CBT_POINTERENTER, fb_url_move, gw);

	fb_3ds_action_button(address, 4, FB_ACTION_ADDRESS_HEIGHT,
			(FB_ACTION_WIDTH - 12) / 2, 22, "Cancel",
			fb_menu_cancel_click, gw);
	fb_3ds_action_button(address,
			8 + (FB_ACTION_WIDTH - 12) / 2,
			FB_ACTION_ADDRESS_HEIGHT,
			(FB_ACTION_WIDTH - 12) / 2, 22, "Open",
			fb_menu_open_click, gw);

	actions = fbtk_create_window(menu, 2, 2, FB_ACTION_WIDTH - 4,
			FB_ACTION_AREA_HEIGHT - 4, 0);
	gw->menu_actions = actions;
	fbtk_set_mapping(actions, true);

	y = FB_ACTION_TOP_PADDING;
	for (int row = 0; row <= 4; row++) {
		fbtk_create_fill(actions, 10, y + row * FB_ACTION_ROW_HEIGHT - 1,
				FB_ACTION_WIDTH - 26, 1, FB_3DS_ACTION_RULE);
	}
	gw->menu_add_label = fb_3ds_action_row(actions, y, "Add to bookmarks",
			FB_ACTION_ICON_BOOKMARK, fb_menu_add_click, gw, &gw->menu_add_icon);
	y += FB_ACTION_ROW_HEIGHT;
	gw->menu_wrap_label = fb_3ds_action_row(actions, y, "Text wrap",
			FB_ACTION_ICON_WRAP, fb_settings_wrap_click, gw, &gw->menu_wrap_icon);
	gw->menu_wrap_toggle = fbtk_create_user(actions, FB_ACTION_TOGGLE_X,
			y + (FB_ACTION_ROW_HEIGHT - FB_ACTION_TOGGLE_SIZE) / 2,
			FB_ACTION_TOGGLE_SIZE, FB_ACTION_TOGGLE_SIZE, NULL);
	fbtk_set_handler(gw->menu_wrap_toggle, FBTK_CBT_REDRAW,
			fb_3ds_menu_checkbox_redraw, gw);
	fbtk_set_handler(gw->menu_wrap_toggle, FBTK_CBT_CLICK,
			fb_settings_wrap_click, gw);
	y += FB_ACTION_ROW_HEIGHT;
	gw->menu_mobile_label = fb_3ds_action_row(actions, y, "Use mobile versions",
			FB_ACTION_ICON_MOBILE, fb_settings_mobile_click, gw, &gw->menu_mobile_icon);
	gw->menu_mobile_toggle = fbtk_create_user(actions, FB_ACTION_TOGGLE_X,
			y + (FB_ACTION_ROW_HEIGHT - FB_ACTION_TOGGLE_SIZE) / 2,
			FB_ACTION_TOGGLE_SIZE, FB_ACTION_TOGGLE_SIZE, NULL);
	fbtk_set_handler(gw->menu_mobile_toggle, FBTK_CBT_REDRAW,
			fb_3ds_menu_checkbox_redraw, gw);
	fbtk_set_handler(gw->menu_mobile_toggle, FBTK_CBT_CLICK,
			fb_settings_mobile_click, gw);
	y += FB_ACTION_ROW_HEIGHT;
	fb_3ds_action_row(actions, y, "Settings", FB_ACTION_ICON_SETTINGS,
			fb_menu_settings_click, gw, NULL);
	y += FB_ACTION_ROW_HEIGHT;

	/* Address and page info are available from the address bar. */
	gw->menu_find = fbtk_create_text(actions, 10, y, 56, FB_ACTION_FOOTER_HEIGHT,
			FB_3DS_ACTION_SURFACE, FB_3DS_STATUS_PRIMARY, false);
	fbtk_set_handler(gw->menu_find, FBTK_CBT_CLICK, fb_find_button_click, gw);
	fbtk_set_text(gw->menu_find, "Find");
	fbtk_set_mapping(gw->menu_find, false);
	gw->menu_status = fbtk_create_text(actions, 68, y + 2,
			FB_ACTION_WIDTH - 82, FB_ACTION_FOOTER_HEIGHT - 3,
			FB_3DS_ACTION_SURFACE, FB_3DS_STATUS_MUTED, false);
	fbtk_set_mapping(menu, false);
}

/* Modal error dialog styled after lyt/Dialog (DBase): a #1E1E1E frame
 * around a #F6F6F6 panel, 16 px #141414 text and a single OK button. */
static fbtk_widget_t *fb_error_panel;
static fbtk_widget_t *fb_error_title;
static fbtk_widget_t *fb_error_detail[6];
static struct gui_window *fb_error_owner;

static int
fb_error_close_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	(void)widget;
	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;
	if (cbi->event->value.keycode != NSFB_KEY_MOUSE_1 &&
			cbi->event->value.keycode != NSFB_KEY_PAD_A &&
			cbi->event->value.keycode != NSFB_KEY_DISMISS &&
			cbi->event->value.keycode != NSFB_KEY_BROWSER_BACK)
		return 1;
	if (fb_error_panel != NULL && fb_error_panel->mapped) {
		fb_ui_cue(CUE_BACK, 1.0f);
		fbtk_set_mapping(fb_error_panel, false);
		fbtk_set_focus(fb_error_owner->browser);
	}
	return 1;
}

static void
fb_3ds_error_dialog(const char *warning, const char *detail)
{
	fbtk_widget_t *panel;
	fbtk_widget_t *widget;

	if (fbtk == NULL || fb_active_window == NULL)
		return;
	if (fb_error_owner != fb_active_window) {
		fb_error_panel = NULL;
		fb_error_title = NULL;
		memset(fb_error_detail, 0, sizeof(fb_error_detail));
		fb_error_owner = fb_active_window;
	}
	if (fb_error_panel == NULL) {
		fb_error_panel = fbtk_create_window(fb_active_window->window,
				FB_3DS_TOUCH_X, FB_3DS_SCREEN_HEIGHT,
				FB_3DS_TOUCH_WIDTH, FB_3DS_SCREEN_HEIGHT,
				FB_3DS_DIALOG_FRAME);
		fbtk_set_handler(fb_error_panel, FBTK_CBT_CLICK,
				fb_error_close_click, NULL);
		panel = fbtk_create_window(fb_error_panel, 8, 8,
				FB_3DS_TOUCH_WIDTH - 16,
				FB_3DS_SCREEN_HEIGHT - 16, FB_3DS_DIALOG_BG);
		fb_error_title = fbtk_create_text(panel, 8, 4,
				FB_3DS_TOUCH_WIDTH - 32, 22,
				FB_3DS_DIALOG_BG, FB_3DS_DIALOG_TEXT, false);
		fbtk_create_fill(panel, 8, 30, FB_3DS_TOUCH_WIDTH - 32, 1,
				FB_3DS_PANEL_RULE);
		for (int i = 0; i < 6; i++)
			fb_error_detail[i] = fbtk_create_text(panel, 8, 36 + i * 22,
					FB_3DS_TOUCH_WIDTH - 32, 22,
					FB_3DS_DIALOG_BG, FB_3DS_DIALOG_TEXT, false);
		fb_3ds_key_face(panel, 90, 180, 140, 30,
				FB_3DS_BUTTON_BG, FB_3DS_DIALOG_ACCENT,
				FB_COLOUR_WHITE, fb_error_close_click, NULL);
		widget = fbtk_create_text(panel, 100, 186, 120, 18,
				FB_3DS_BUTTON_BG, FB_3DS_DIALOG_TEXT, false);
		fbtk_set_text(widget, "OK");
		fbtk_set_handler(widget, FBTK_CBT_CLICK,
				fb_error_close_click, NULL);
	}
	fbtk_set_text(fb_error_title, warning != NULL ? warning : "");
	/* Keep long messages within the touch screen and split only at
	 * UTF-8 boundaries. Clear unused lines when reusing the panel. */
	const char *text = detail ? detail : "";
	plot_font_style_t font = fb_config_font(16, FB_3DS_DIALOG_TEXT);
	for (int i = 0; i < 6; i++) {
		size_t len = strlen(text), end = 0, space = 0;
		char line[160];
		while (end < len && text[end] != '\n') {
			size_t next = utf8_next(text, len, end);
			int width = 0;
			if (next <= end || next >= sizeof(line) - 3 ||
					fb_font_width(&font, text, next, &width) != NSERROR_OK ||
					width > FB_3DS_TOUCH_WIDTH - 54) {
				if (space) end = space;
				break;
			}
			if (text[end] == ' ') space = end;
			end = next;
		}
		memcpy(line, text, end);
		line[end] = 0;
		if (i == 5 && end < len)
			memcpy(line + end, "...", 4);
		fbtk_set_text(fb_error_detail[i], line);
		text += end;
		if (*text == '\n') text++;
		while (*text == ' ') text++;
	}
	fbtk_set_zorder(fb_error_panel, INT_MAX);
	fb_ui_cue(CUE_ERROR, 1.0f);
	fbtk_set_mapping(fb_error_panel, true);
	fbtk_set_handler(fb_error_panel, FBTK_CBT_INPUT, fb_error_close_click, NULL);
	fbtk_set_focus(fb_error_panel);
}

static void
fb_start_shortcuts_refresh(struct gui_window *gw)
{
	int slot;

	for (slot = 0; slot < FB_START_SHORTCUTS; slot++)
		gw->start_bookmarks[slot] =
				slot < fb_bookmark_count ? slot : -1;
	fbtk_request_redraw(gw->new_tab_shortcuts);
	if (gw->tabs_panel->mapped)
		fbtk_request_redraw(gw->tabs_panel);
	if (gw->menu_visible)
		fbtk_request_redraw(gw->menu);
}

/* Bookmark grid on the lower screen: five columns of 64 px, 32 px rows,
 * like the original start page's dense favicon grid. */
#define FB_BOOKMARK_COLS      5
#define FB_BOOKMARK_CELL_W   (FB_3DS_TOUCH_WIDTH / FB_BOOKMARK_COLS)
#define FB_BOOKMARK_CELL_H    32
#define FB_BOOKMARK_ROWS     (FB_3DS_START_HEIGHT / FB_BOOKMARK_CELL_H)
#define FB_SHORTCUT_HEIGHT    FB_BOOKMARK_CELL_H

/* Shorten a bookmark URL to the host shown under its title. */
static void
fb_bookmark_host(const char *url, char *host, size_t hostlen)
{
	const char *start = url;
	const char *end;
	size_t len;

	if (url == NULL)
		url = "";
	start = url;
	if (strncasecmp(start, "http://", 7) == 0)
		start += 7;
	else if (strncasecmp(start, "https://", 8) == 0)
		start += 8;
	else if (strncasecmp(start, "file://", 7) == 0)
		start += 7;
	while (*start == '/')
		start++;
	end = start + strcspn(start, "/:?#");
	len = (size_t)(end - start);
	if (len == 0) {
		start = url;
		len = strlen(url);
	}
	if (len >= hostlen)
		len = hostlen - 1;
	memcpy(host, start, len);
	host[len] = '\0';
}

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
		fb_controls_text(&text, x + 6, y + 16, 13, FB_3DS_MENU_TEXT, initial);
}

struct fb_globe_projection {
	int x, y, radius;
	float roll_sin, roll_cos;
};

#define FB_GLOBE_STROKE_WIDTH 14
#define FB_GLOBE_RIM_WIDTH 23

/* Draw the projection of a latitude or a meridian at a fixed screen width.
 * A curve is expanded along its screen-space normals and clipped to the rim. */
static void
fb_globe_curve(nsfb_t *surface, const struct fb_globe_projection *sphere,
		bool meridian, float center, float span, float bow, colour ink)
{
	enum { STEPS = 28, POINTS = STEPS + 1 };
	static float sine[POINTS], cosine[POINTS];
	static bool ready;
	float points[POINTS][2];
	int path[4 * POINTS];
	const float radius = sphere->radius;
	const float clip_radius = radius + (ink == FB_3DS_GLOBE_LINES ? 1.0f : 0.0f);
	const float half_stroke = FB_GLOBE_STROKE_WIDTH / 2.0f;

	if (!ready) {
		for (int i = 0; i < POINTS; i++) {
			const float angle = (i / (float)STEPS - 0.5f) * 3.14159265f;

			sine[i] = sinf(angle);
			cosine[i] = cosf(angle);
		}
		ready = true;
	}

	for (int i = 0; i < POINTS; i++) {
		const float crown = cosine[i];
		/* At wrap the whole stroke should be hidden by the rim,
		 * including the shoulders above and below the equator. */
		float edge = max(0.0f, (fabsf(center) - 0.86f) / 0.14f);
		edge = edge * edge * (3.0f - 2.0f * edge);
		const float taper = crown * (1.0f - 0.73f * (1 - crown) * (1 - edge));
		const float u = meridian ? (radius + 8.0f) * center * taper : radius * span * sine[i];
		const float v = meridian ? (radius + 8.0f) * sine[i] : radius * (center + bow * crown);

		points[i][0] = u * sphere->roll_cos - v * sphere->roll_sin;
		points[i][1] = u * sphere->roll_sin + v * sphere->roll_cos;
	}

	for (int i = 0; i < POINTS; i++) {
		const float dx = points[min(i + 1, STEPS)][0] - points[max(i - 1, 0)][0];
		const float dy = points[min(i + 1, STEPS)][1] - points[max(i - 1, 0)][1];
		const float normal = half_stroke / max(0.01f, sqrtf(dx * dx + dy * dy));

		for (int side = -1; side <= 1; side += 2) {
			const int index = side < 0 ? i : 2 * POINTS - 1 - i;
			const float x = points[i][0] - side * normal * dy;
			const float y = points[i][1] + side * normal * dx;
			const float distance2 = x * x + y * y;
			/* Let the blue strokes overlap the blue rim by one pixel
			 * so independent raster edges don't leave a dotted seam. */
			const float limit = distance2 > clip_radius * clip_radius ?
					clip_radius / sqrtf(distance2) : 1.0f;

			path[2 * index] = sphere->x + (int)roundf(x * limit);
			path[2 * index + 1] = sphere->y + (int)roundf(y * limit);
		}
	}
	nsfb_plot_polygon(surface, path, 2 * POINTS, ink);
}

static float
fb_globe_sweep(float phase)
{
	const float p = fmodf(phase, 1.0f);
	const float shoulders = p * (1.0f - p);

	/* The midsection is quicker, with a gentler entrance and exit
	 * at the rim. The motion is close to linear through most of a lap. */
	return 2.0f * (p + shoulders * (2.0f * p - 1.0f) *
			(0.36f + 0.56f * shoulders)) - 1.0f;
}

static void
fb_globe_paint(nsfb_t *surface, int x, int y, int radius, float phase,
		float roll)
{
	static const struct {
		float height, span, bow;
	} parallels[] = {
		{ -0.50f, 0.93f, 0.21f },
		{ -0.055f, 1.02f, 0.23f },
		{ 0.40f, 0.95f, 0.24f }
	};
	const int longitude_count = 3;
	struct fb_globe_projection sphere = {
		.x = x, .y = y, .radius = radius - FB_GLOBE_RIM_WIDTH,
		.roll_sin = sinf(roll), .roll_cos = cosf(roll)
	};
	nsfb_bbox_t disc = { x - radius, y - radius, x + radius, y + radius };

	nsfb_plot_ellipse_fill(surface, &disc, FB_3DS_GLOBE_LINES);
	disc = (nsfb_bbox_t) { x - sphere.radius, y - sphere.radius,
			x + sphere.radius, y + sphere.radius };
	nsfb_plot_ellipse_fill(surface, &disc, FB_3DS_GLOBE_FACE);

	/* Three meridians on each side. The rear arcs sweep in the opposite
	 * direction and meet the rim before wrapping to the other side. */
	for (int i = 0; i < longitude_count; i++) {
		const float offset = fb_globe_sweep(phase + (float)i / longitude_count);

		fb_globe_curve(surface, &sphere, true, -offset, 0, 0, FB_3DS_GLOBE_FAR_LINES);
	}
	for (size_t i = 0; i < sizeof(parallels) / sizeof(parallels[0]); i++) {
		fb_globe_curve(surface, &sphere, false, parallels[i].height,
				parallels[i].span, -parallels[i].bow, FB_3DS_GLOBE_FAR_LINES);
	}
	for (size_t i = 0; i < sizeof(parallels) / sizeof(parallels[0]); i++) {
		fb_globe_curve(surface, &sphere, false, parallels[i].height,
				parallels[i].span, parallels[i].bow, FB_3DS_GLOBE_LINES);
	}
	for (int i = 0; i < longitude_count; i++) {
		const float offset = fb_globe_sweep(phase + (float)i / longitude_count);

		fb_globe_curve(surface, &sphere, true, offset, 0, 0, FB_3DS_GLOBE_LINES);
	}
}

#define FB_START_ROWS          4
#define FB_START_ROW_HEIGHT   28
#define FB_START_ROW_PITCH    32
#define FB_START_LIST_TOP     36
#define FB_START_LIST_X        8
#define FB_START_LIST_WIDTH  186
#define FB_START_GROUP_WIDTH  90
#define FB_START_GROUP_PITCH  94
/* The globe is inset in a 240px square measured from the touch screen. */
#define FB_START_GLOBE_X      131
#define FB_START_GLOBE_Y       42
#define FB_START_GLOBE_SIZE   240
#define FB_START_GLOBE_RADIUS 107

static void
fb_start_paint_globe(struct gui_window *gw, nsfb_t *surface,
		const nsfb_bbox_t *panel)
{
	/* Advance only on visible paints. A delayed frame must not replay
	 * time spent behind the keyboard or a captured transition. */
	uint64_t now = osGetTime();
	if (gw->start_globe_animating && !fbtk_osk_visible() &&
	    !motion.frames && !gw->bookmark_fade_pixels &&
	    now > gw->start_globe_last && gw->start_globe_last != 0) {
		uint64_t delta = now - gw->start_globe_last;
		gw->start_globe_phase = (gw->start_globe_phase + min(delta, 50u)) %
				FB_3DS_GLOBE_PERIOD_MS;
	}
	gw->start_globe_last = now;
	float phase = (float)gw->start_globe_phase / FB_3DS_GLOBE_PERIOD_MS;
	int x = panel->x0 + FB_START_GLOBE_X + FB_START_GLOBE_SIZE / 2;
	int y = panel->y0 - FB_3DS_URLBAR_HEIGHT +
			FB_START_GLOBE_Y + FB_START_GLOBE_SIZE / 2;

	fb_globe_paint(surface, x, y, FB_START_GLOBE_RADIUS, phase, -0.407f);
}

static int
fb_home_hit(struct gui_window *gw, int x, int y)
{
	int count = gw->home_list_history ? fb_recent_history_count : fb_bookmark_count;
	x -= FB_START_LIST_X;
	y -= FB_START_LIST_TOP;
	if (x < 0 || x >= FB_START_LIST_WIDTH || y < 0 ||
	    y % FB_START_ROW_PITCH >= FB_START_ROW_HEIGHT ||
	    y / FB_START_ROW_PITCH >= min(count, FB_START_ROWS))
		return -1;
	return y / FB_START_ROW_PITCH;
}

static int
fb_home_move(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	if (gw->home_pressed && (cbi->type == FBTK_CBT_POINTERLEAVE ||
	    abs(cbi->x - gw->home_x) > FB_3DS_TAP_SLOP ||
	    abs(cbi->y - gw->home_y) > FB_3DS_TAP_SLOP)) {
		gw->home_pressed = false;
		fbtk_request_redraw(widget);
	}
	return 0;
}

static void
fb_start_shortcuts_paint(struct gui_window *gw, nsfb_t *surface,
		nsfb_bbox_t *bounds)
{
	const char *const groups[] = { "Bookmarks", "Recent pages" };
	int count = gw->home_list_history ? fb_recent_history_count : fb_bookmark_count;
	int row;

	nsfb_claim(surface, bounds);
	nsfb_plot_set_clip(surface, bounds);
	nsfb_plot_rectangle_fill(surface, bounds, FB_3DS_HOME_BG);
	fb_start_paint_globe(gw, surface, bounds);

	for (int i = 0; i < 2; i++) {
		int x = bounds->x0 + FB_START_LIST_X + i * FB_START_GROUP_PITCH;
		int y = bounds->y0 + 6;
		bool selected = (i == 1) == gw->home_list_history;
		struct rect label = { x, y, x + FB_START_GROUP_WIDTH, y + 24 };

		nsfb_plot_set_clip(surface, bounds);
		fb_fill_round_rect(surface, x, y, FB_START_GROUP_WIDTH, 24, 5,
				selected ? FB_3DS_ACCENT_LIGHT : FB_3DS_ADDRESS_BG);
		fb_controls_label(&label, y + 17, 12,
				selected ? FB_3DS_ACCENT : FB_3DS_MENU_TEXT,
				groups[i], true);
	}

	for (row = 0; row < min(count, FB_START_ROWS); row++) {
		int x = bounds->x0 + FB_START_LIST_X;
		int y = bounds->y0 + FB_START_LIST_TOP + row * FB_START_ROW_PITCH;
		struct rect label = { x + 12, y, x + FB_START_LIST_WIDTH - 8,
				y + FB_START_ROW_HEIGHT };
		const char *title;

		if (gw->home_pressed && fb_home_hit(gw, gw->home_x, gw->home_y) == row) {
			nsfb_plot_set_clip(surface, bounds);
			fb_fill_round_rect(surface, x, y, FB_START_LIST_WIDTH,
					FB_START_ROW_HEIGHT, 5, 0xfff1e4ca);
		}
		if (gw->home_list_history)
			title = nsurl_access(fb_recent_history[row].url);
		else
			title = fb_bookmarks[row].title[0] != '\0' ?
					fb_bookmarks[row].title : fb_bookmarks[row].url;
		fb_controls_label(&label, y + 19, 13, FB_3DS_MENU_TEXT, title, false);
	}
	if (count == 0) {
		struct rect label = { bounds->x0 + 12, bounds->y0 + 64,
				bounds->x0 + FB_START_LIST_X + FB_START_LIST_WIDTH,
				bounds->y0 + 100 };

		fb_controls_label(&label, bounds->y0 + 86, 13, FB_3DS_STATUS_MUTED,
				gw->home_list_history ? "No recent pages" : "No bookmarks yet", true);
	}

	nsfb_plot_set_clip(surface, NULL);
	nsfb_update(surface, bounds);
}

static int
fb_start_shortcuts_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	nsfb_bbox_t bounds;

	fbtk_get_bbox(widget, &bounds);
	fb_start_shortcuts_paint(gw, fbtk_get_nsfb(widget), &bounds);
	return 0;
}


static void
fb_start_globe_tick(void *pw)
{
	struct gui_window *gw = pw;

	if (!gw->start_globe_animating)
		return;

	if (fbtk_osk_visible() || motion.frames || gw->bookmark_fade_pixels) {
		gw->start_globe_last = 0;
		framebuffer_schedule(FB_3DS_GLOBE_FRAME_MS, fb_start_globe_tick, gw);
		return;
	}

	/* Paint the shortcuts after the part of the globe underneath them. */
	if (gw->start_panel != NULL && gw->start_panel->mapped)
		fbtk_request_redraw(gw->new_tab_shortcuts);

	framebuffer_schedule(FB_3DS_GLOBE_FRAME_MS, fb_start_globe_tick, gw);
}

static void
fb_start_globe_update(struct gui_window *gw)
{
	bool visible = gw == fb_active_window && gw->start_page_shown &&
			!fb_3ds_overlay_visible(gw);

	if (visible == gw->start_globe_animating)
		return;

	gw->start_globe_animating = visible;
	gw->start_globe_last = 0;
	if (visible) {
		fb_start_globe_tick(gw);
	} else {
		framebuffer_schedule(-1, fb_start_globe_tick, gw);
	}
}

static int
fb_start_shortcuts_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	int row;

	if (cbi->event->type != NSFB_EVENT_KEY_DOWN &&
	    cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;
	if (cbi->event->value.keycode != NSFB_KEY_MOUSE_1)
		return 0;
	if (fb_3ds_overlay_visible(gw)) {
		if (cbi->event->type == NSFB_EVENT_KEY_UP) {
			fb_tabs_show(gw, false);
			fb_menu_show(gw, false);
		}
		return 1;
	}
	if (cbi->event->type == NSFB_EVENT_KEY_DOWN) {
		gw->home_pressed = true;
		gw->home_x = cbi->x;
		gw->home_y = cbi->y;
		gw->touch_start = osGetTime();
		fbtk_request_redraw(widget);
		return 1;
	}
	fb_home_move(widget, cbi);
	if (!gw->home_pressed)
		return 1;
	gw->home_pressed = false;
	fbtk_request_redraw(widget);
	row = fb_home_hit(gw, cbi->x, cbi->y);
	if (row != fb_home_hit(gw, gw->home_x, gw->home_y))
		return 1;
	if (osGetTime() - gw->touch_start < FB_3DS_STYLUS_HOLD_MS)
		fb_tap_start(gw, row >= 0);
	if (cbi->y >= 6 && cbi->y < 30) {
		int x = cbi->x - FB_START_LIST_X;

		if (x < 0 || x >= 2 * FB_START_GROUP_PITCH ||
		    x % FB_START_GROUP_PITCH >= FB_START_GROUP_WIDTH)
			return 0;
		gw->home_list_history = x >= FB_START_GROUP_PITCH;
		fbtk_request_redraw(widget);
		return 1;
	}
	if (row < 0)
		return 1;
	if (gw->home_list_history)
		return fb_open_url(gw, nsurl_access(fb_recent_history[row].url)) ? 1 : 0;
	return fb_open_url(gw, fb_bookmarks[row].url) ? 1 : 0;
}


static colour
fb_preview_dither_rgb565(colour tone, unsigned int threshold)
{
	const unsigned int red = min(255, (tone & 0xff) + threshold / 2);
	const unsigned int green = min(255, ((tone >> 8) & 0xff) + threshold / 4);
	const unsigned int blue = min(255, ((tone >> 16) & 0xff) + threshold / 2);

	return 0xff000000 | (blue << 16) | (green << 8) | red;
}

static void
fb_preview_background(nsfb_t *surface, const nsfb_bbox_t *area, int first_row)
{
	static const uint8_t dither[4][4] = {
		{ 0, 8, 2, 10 }, { 12, 4, 14, 6 },
		{ 3, 11, 1, 9 }, { 15, 7, 13, 5 }
	};
	const int feather = 36;
	const int edge_tone = 6;
	const int width = area->x1 - area->x0;
	enum nsfb_format_e format;
	nsfb_colour_t pixels[FB_3DS_TOP_WIDTH];
	nsfb_bbox_t stripe;
	colour paper, rule;
	bool rgb565;

	if (width <= 0 || width > FB_3DS_TOP_WIDTH || area->y0 >= area->y1)
		return;
	nsfb_get_geometry(surface, NULL, NULL, &format);
	rgb565 = format == NSFB_FMT_RGB565;
	/* Start at a representable RGB565 colour so the unstriped paper is
	 * even and light rules can use a fraction of one display step. */
	paper = rgb565 ? 0xFFE0DCD8 : 0xFFE5DFDF;
	rule = rgb565 ? 0xFFD0D0D0 : 0xFFD6D7D7;
	nsfb_plot_rectangle_fill(surface, area, paper);
	stripe = *area;
	for (int y = area->y0; y < area->y1; y++) {
		const int row = max(0, y - first_row);
		const int phase = row % 4;
		const int envelope = max(0, min(row - 3, 172 - 2 * max(0, row - 175)));
		colour shade;

		if (phase > 1 || envelope == 0)
			continue;
		shade = fbtk_mix_colour(paper, rule, phase == 0 ? envelope : envelope / 2, 172);
		/* Fade each rule into the edges of the whole preview so
		 * painting the side margins separately leaves no seam. */
		for (int i = 0; i < width; i++) {
			const int x = area->x0 + i;
			const int edge = max(0, min(x, FB_3DS_TOP_WIDTH - 1 - x));
			const unsigned int amount = min(feather, edge + edge_tone);
			const colour tone = amount == feather ? shade :
					fbtk_mix_colour(paper, shade, amount, feather);

			pixels[i] = rgb565 ?
					fb_preview_dither_rgb565(tone, dither[(row / 4 + phase) & 3][x & 3]) : tone;
		}
		stripe.y0 = y;
		stripe.y1 = y + 1;
		nsfb_plot_bitmap(surface, &stripe, pixels, width, 1, width, false);
	}
}

#define FB_PREVIEW_GLOBE_SIZE 16

static bool
fb_preview_globe_ink(float x, float y)
{
	const float radius = 7.25f;
	const float inner_radius = radius - 0.95f;
	const float x2 = x * x;
	const float y2 = y * y;
	const float distance = x2 + y2;
	float meridian;
	float parallel;

	if (distance > radius * radius)
		return false;
	if (distance >= inner_radius * inner_radius)
		return true;

	meridian = 0.43f * sqrtf(radius * radius - y2);
	parallel = 2.75f + 0.013f * x2;
	return fabsf(fabsf(x) - meridian) <= 0.46f || fabsf(y) <= 0.42f ||
			fabsf(fabsf(y) - parallel) <= 0.44f;
}

static void
fb_preview_globe(nsfb_t *surface, int x, int y)
{
	static nsfb_colour_t pixels[FB_PREVIEW_GLOBE_SIZE * FB_PREVIEW_GLOBE_SIZE];
	static bool ready;
	const int half = FB_PREVIEW_GLOBE_SIZE / 2;
	nsfb_bbox_t box = { x - half, y - half, x + half, y + half };

	/* Sample the stroke geometry once at subpixel resolution. */
	if (!ready) {
		for (int row = 0; row < FB_PREVIEW_GLOBE_SIZE; row++) {
			for (int col = 0; col < FB_PREVIEW_GLOBE_SIZE; col++) {
				unsigned int coverage = 0;

				for (int sy = 0; sy < 4; sy++) {
					for (int sx = 0; sx < 4; sx++) {
						const float px = col - half + (sx + 0.5f) / 4.0f;
						const float py = row - half + (sy + 0.5f) / 4.0f;

						coverage += fb_preview_globe_ink(px, py);
					}
				}
				pixels[row * FB_PREVIEW_GLOBE_SIZE + col] =
						0x00474747 | ((coverage * 224 / 16) << 24);
			}
		}
		ready = true;
	}
	nsfb_plot_bitmap(surface, &box, pixels, FB_PREVIEW_GLOBE_SIZE,
			FB_PREVIEW_GLOBE_SIZE, FB_PREVIEW_GLOBE_SIZE, true);
}

static void
fb_preview_badge(nsfb_t *surface, int x, int y)
{
	fbtk_plot_rounded_gradient(surface, x - 12, y - 12, 24, 24, 5,
			0xFFB9B9B9, 0xFF9D9D9D);
	fbtk_plot_rounded_gradient(surface, x - 11, y - 11, 22, 22, 4,
			0xFFFFFFFF, 0xFFF7F7F7);
	fb_preview_globe(surface, x, y);
}

static void
fb_start_top_draw(struct gui_window *gw, fbtk_widget_t *widget)
{
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t bounds;

	if (gw->start_panel == NULL || !gw->start_page_shown || surface == NULL ||
	    (gw->settings_help != NULL && gw->settings_help->mapped))
		return;
	bounds = (nsfb_bbox_t) { 0, FB_3DS_STATUS_HEIGHT,
			FB_3DS_TOP_WIDTH, FB_3DS_SCREEN_HEIGHT };
	nsfb_claim(surface, &bounds);
	nsfb_plot_set_clip(surface, &bounds);
	fb_preview_background(surface, &bounds, bounds.y0);
	fb_preview_badge(surface, FB_3DS_TOP_WIDTH / 2, bounds.y1 - 37);
	fb_spaced_label(surface, &bounds, bounds.x0, bounds.y1 - 22, bounds.x1, bounds.y1 - 7,
			14, 0xFF303030, "New page", true);
	nsfb_plot_set_clip(surface, NULL);
	nsfb_update(surface, &bounds);
}

static void
fb_saved_pages_backdrop(struct gui_window *gw, nsfb_t *surface, nsfb_bbox_t *bounds)
{
	struct browser_widget_s *bwidget = fbtk_get_userpw(gw->browser);
	const struct redraw_context ctx = {
		.interactive = true,
		.background_images = true,
		.plot = &fb_plotters
	};
	const struct rect clip = { bounds->x0, bounds->y0, bounds->x1, bounds->y1 };
	int x, y;

	nsfb_plot_set_clip(surface, bounds);
	nsfb_plot_rectangle_fill(surface, bounds, FB_BOOKMARK_CHROME_BG);
	if (bwidget == NULL || gw->start_page_shown ||
	    browser_window_get_content(gw->bw) == NULL)
		return;

	x = fbtk_get_absx(gw->browser) + fb_3ds_page_offset_x(gw) - bwidget->scrollx;
	/* Lift touch-first content past its preview gap for this overlay.
	 * Retain the document position used by browsing and touch input. */
	y = fbtk_get_absy(gw->browser) + min(0, bwidget->origin_y - bwidget->scrolly);
	browser_window_redraw(gw->bw, x, y, &clip, &ctx);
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

	fbtk_get_bbox(widget, &bounds);
	if ((gw->bookmarks_window != NULL && gw->bookmarks_window->mapped) ||
	    (gw->bookmark_edit_window != NULL && gw->bookmark_edit_window->mapped)) {
		nsfb_claim(surface, &bounds);
		fb_saved_pages_backdrop(gw, surface, &bounds);
		nsfb_plot_set_clip(surface, NULL);
		nsfb_update(surface, &bounds);
		return 0;
	}
	page_y = bounds.y1;
	page_x0 = bounds.x0;
	page_x1 = bounds.x1;
	if (bwidget != NULL) {
		content_w = fb_3ds_page_paint_width(gw);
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
		cy = bounds.y1 - (gw->network_error ? 37 : 56);
		clip = (struct rect) { bounds.x0, bounds.y0,
				bounds.x1, page_y };
		nsfb_plot_set_clip(surface, &top);

		if (cy + 14 <= page_y)
			fb_preview_badge(surface, cx, cy);

		title = gw->network_error ? fbtk_get_text(gw->url) : browser_window_get_title(gw->bw);
		if (gw->network_error && title && strncasecmp(title, "http://", 7) == 0)
			title += 7;
		if (title == NULL || title[0] == '\0' || strcmp(title, "about:blank") == 0)
			title = gw->throbber_index >= 0 ? "Loading page" : "New page";
		if (gw->network_error)
			fb_spaced_label(surface, &top, top.x0 + 12, cy + 11, top.x1 - 12,
					cy + 35, 15, 0xff141414, title, true);
		else
			fb_controls_title(&clip, cx, cy + 29, title);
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
	if (gw->settings_help != NULL && gw->settings_help->mapped)
		return;
	if (!gw->start_page_shown && (bwidget->origin_y > 0 ||
	    (gw->bookmarks_window != NULL && gw->bookmarks_window->mapped) ||
	    (gw->bookmark_edit_window != NULL && gw->bookmark_edit_window->mapped))) {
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
	fbtk_widget_t *panel;

	panel = fbtk_create_window(gw->window, FB_3DS_TOUCH_X,
			FB_3DS_START_Y, FB_3DS_TOUCH_WIDTH,
			FB_3DS_START_HEIGHT, FB_3DS_START_BG);
	gw->start_panel = panel;

	gw->new_tab_shortcuts = fbtk_create_user(panel, 0, 0,
			FB_3DS_TOUCH_WIDTH, FB_3DS_START_HEIGHT, NULL);
	fbtk_set_handler(gw->new_tab_shortcuts, FBTK_CBT_REDRAW,
			fb_start_shortcuts_redraw, gw);
	fbtk_set_handler(gw->new_tab_shortcuts, FBTK_CBT_CLICK,
			fb_start_shortcuts_click, gw);
	fbtk_set_handler(gw->new_tab_shortcuts, FBTK_CBT_POINTERMOVE, fb_home_move, gw);
	fbtk_set_handler(gw->new_tab_shortcuts, FBTK_CBT_POINTERLEAVE, fb_home_move, gw);
	fbtk_set_mapping(panel, false);

}

static void
fb_start_page_update(struct gui_window *gw)
{
	struct nsurl *url = browser_window_access_url(gw->bw);
	bool visible = url == NULL ||
			nsurl_compare(url, corestring_nsurl_about_blank, NSURL_COMPLETE);

	/* The touch screen owns the home shortcuts and animated globe. */
	if (gw->menu_visible && gw->start_page_shown != visible)
		fb_menu_update_page_items(gw);
	gw->start_page_shown = visible;
	if (gw->start_panel->mapped != visible)
		fbtk_set_mapping(gw->start_panel, visible);
	fb_3ds_url_bar_update_mapping(gw, visible);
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

static void
fb_saved_pages_tab_shadow(nsfb_t *surface, int x, int y, int w, int h,
		int radius, bool active)
{
	const int depth = active ? 5 : 6;
	const colour tint = active ? 0x003B2D1B : 0;

	/* Each offset leaves a softer band beyond the layer above it. */
	for (int offset = depth; offset > 0; offset--) {
		const unsigned int alpha = 4 + (depth - offset) * 5;
		const colour shade = tint | (alpha << 24);
		const int spread = offset == depth ? 1 : 0;

		fbtk_plot_rounded_gradient(surface, x - spread, y + offset,
				w + 2 * spread, h, radius + spread, shade, shade);
	}
}

/* The frame and footer each paint their portion of the same tail. */
static void
fb_saved_pages_tail(nsfb_t *surface, int center_x, int top)
{
	nsfb_colour_t pixels[FB_BOOKMARK_TAIL_WIDTH * FB_BOOKMARK_TAIL_HEIGHT];
	const int width = FB_BOOKMARK_TAIL_WIDTH;
	const int height = FB_BOOKMARK_TAIL_HEIGHT;
	nsfb_bbox_t b = { center_x - width / 2, top, center_x + width / 2, top + height };

	for (int row = 0; row < height; row++) {
		const int half_span = (height * 16 - row * 16 - 8) * width / (height * 2);

		for (int col = 0; col < width; col++) {
			const int edge = half_span - abs(col * 16 + 8 - width * 8);
			const unsigned alpha = max(0, min(255, (edge + 8) * 16));
			const unsigned gray = 172 + max(0, min(72, edge * 6));

			pixels[row * width + col] = (alpha << 24) | gray * 0x010101u;
		}
	}
	nsfb_plot_bitmap(surface, &b, pixels, width, height, width, true);
}

static int
fb_saved_pages_window_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t bounds, backdrop;

	fbtk_get_bbox(widget, &bounds);
	nsfb_claim(surface, &bounds);
	nsfb_plot_set_clip(surface, &bounds);
	nsfb_plot_rectangle_fill(surface, &bounds, FB_BOOKMARK_CHROME_BG);
	backdrop = bounds;
	backdrop.x0 += FB_BOOKMARK_TAB_WIDTH;
	backdrop.x1 -= FB_BOOKMARK_TAB_WIDTH;
	backdrop.y1 = backdrop.y0 + FB_BOOKMARK_TAB_HEIGHT + 1;
	fb_saved_pages_backdrop(gw, surface, &backdrop);
	nsfb_plot_set_clip(surface, NULL);
	nsfb_update(surface, &bounds);
	return 0;
}

static int
fb_saved_pages_tab_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	nsfb_t *surface = fbtk_get_nsfb(widget);
	bool history = widget == gw->history_tab;
	bool selected = history == gw->bookmark_history;
	bool pressed = fbtk->u.root.pressed == widget;
	bool active = selected || pressed;
	nsfb_bbox_t bounds;
	const int radius = 14;
	int x, y, w, h, badge_x, label_x0, label_x1, text_y;
	colour text = active ? FB_COLOUR_WHITE : FB_3DS_MENU_TEXT;

	fbtk_get_bbox(widget, &bounds);
	/* Clip the top and the side at the display edge, exposing only
	 * the inner vertical edge and its rounded lower corner. */
	x = history ? bounds.x0 + 2 : bounds.x0 - radius;
	y = bounds.y0 - radius;
	w = bounds.x1 - bounds.x0 + radius - 2;
	h = bounds.y1 - y - (pressed ? 5 : 6);
	text_y = bounds.y0 + (pressed ? 1 : 0);
	badge_x = history ? bounds.x1 - 23 : bounds.x0 + 9;
	label_x0 = history ? bounds.x0 + 8 : badge_x + 18;
	label_x1 = history ? badge_x - 4 : bounds.x1 - 9;

	nsfb_claim(surface, &bounds);
	nsfb_plot_set_clip(surface, &bounds);
	nsfb_plot_rectangle_fill(surface, &bounds, FB_BOOKMARK_CHROME_BG);
	fb_saved_pages_tab_shadow(surface, x, y, w, h, radius, active);
	fbtk_plot_rounded_gradient(surface, x, y, w, h, radius,
			active ? 0xFFE3AC00 : 0xFFB6B6B6, active ? 0xFFB87D00 : 0xFF7A7A7A);
	fbtk_plot_rounded_gradient(surface, x + 1, y + 1, w - 2, h - 2, radius - 1,
			active ? 0xFFECAD00 : FB_COLOUR_WHITE, active ? 0xFFCF9600 : 0xFFA5A5A5);
	fbtk_plot_rounded_gradient(surface, x + 2, y + 2, w - 4, h - 4, radius - 2,
			active ? 0xFFF0B800 : 0xFFE9E9E9, active ? 0xFFE1A900 : 0xFFC8C8C8);
	fbtk_plot_rounded_gradient(surface, x + 2, y + 2, w - 4, h - 5, radius - 2,
			active ? 0xFFF0B800 : 0xFFE9E9E9, active ? 0xFFF0B800 : 0xFFE3E3E3);

	fb_fill_round_rect(surface, badge_x, text_y + 5, 14, 13, 2,
			active ? FB_COLOUR_WHITE : 0xFF565656);
	fb_spaced_label(surface, &bounds, badge_x, text_y + 5, badge_x + 14, text_y + 18, 10,
			active ? FB_3DS_MENU_TEXT : FB_COLOUR_WHITE, history ? "R" : "L", true);
	if (active)
		fb_spaced_label(surface, &bounds, label_x0, text_y + 4, label_x1,
				text_y + 21, 12, 0xFF8D4E00, fbtk_get_text(widget), true);
	fb_spaced_label(surface, &bounds, label_x0, text_y + 3, label_x1,
			text_y + 20, 12, text, fbtk_get_text(widget), true);
	nsfb_update(surface, &bounds);
	return 0;
}

/* Keep the tabs fixed while the list folds towards the star. */
static void
fb_saved_switch_draw(nsfb_t *surface, const nsfb_bbox_t *area,
		nsfb_colour_t *old, nsfb_colour_t *next, float t)
{
	int w = FB_3DS_TOUCH_WIDTH, top = FB_BOOKMARK_FRAME_Y, bottom = FB_BOOKMARK_FOOT_Y;
	nsfb_bbox_t box = {area->x0, area->y0 + top, area->x1, area->y0 + bottom};
	nsfb_bbox_t dst = box;
	float fade = fabsf(2 * t - 1);
	float fold = 1 - fade;
	nsfb_colour_t *src = t < 0.5f ? old : next;
	nsfb_plot_bitmap(surface, area, next, w, FB_3DS_SCREEN_HEIGHT, w, false);
	nsfb_plot_set_clip(surface, &box);
	nsfb_plot_rectangle_fill(surface, &box, FB_COLOUR_WHITE);
	if (motion.owner->start_page_shown) {
		nsfb_bbox_t home = *area;
		home.y0 += FB_3DS_URLBAR_HEIGHT;
		fb_start_paint_globe(motion.owner, surface, &home);
	}
	dst.x0 += (int)(2 * fold);
	dst.x1 -= (int)(30 * fold);
	dst.y0 += (int)(15 * fold);
	nsfb_plot_bitmap(surface, &dst, src + top*w, w, bottom-top, w, false);
	dst.x0 += 3;
	dst.x1 -= 3;
	dst.y0 += 3;
	dst.y1 -= 4;
	nsfb_colour_t veil = ((uint32_t)(fold * 255) << 24) | (FB_BOOKMARK_LIST_BG & 0xffffff);
	nsfb_plot_bitmap(surface, &dst, &veil, 1, 1, 1, true);
	nsfb_plot_set_clip(surface, area);
}

static int
fb_saved_pages_frame_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t bounds;
	int x, y, w, h;

	(void)cbi;
	fbtk_get_bbox(widget, &bounds);
	x = bounds.x0;
	y = bounds.y0;
	w = bounds.x1 - x;
	h = bounds.y1 - y - 2;
	nsfb_claim(surface, &bounds);
	nsfb_plot_set_clip(surface, &bounds);
	nsfb_plot_rectangle_fill(surface, &bounds, FB_BOOKMARK_CHROME_BG);
	fbtk_plot_rounded_gradient(surface, x, y + 2, w, h, 10,
			0xFFB0B0B0, 0xFF828282);
	fbtk_plot_rounded_gradient(surface, x, y, w, h, 10, 0xFF9C9C9C, 0xFF888888);
	fbtk_plot_rounded_gradient(surface, x + 1, y + 1, w - 2, h - 2, 9,
			FB_COLOUR_WHITE, 0xFFCECECE);
	fbtk_plot_rounded_gradient(surface, x + 2, y + 2, w - 4, h - 4, 8,
			FB_BOOKMARK_LIST_BG, FB_BOOKMARK_LIST_BG);
	fb_saved_pages_tail(surface, x - FB_BOOKMARK_FRAME_X + FB_BOOKMARK_STAR_X,
			bounds.y1 - 4);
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

	snprintf(count, sizeof(count), "%d/%d", fb_bookmark_count, FB_MAX_BOOKMARKS);

	fbtk_get_bbox(widget, &bounds);
	nsfb_claim(surface, &bounds);
	nsfb_plot_set_clip(surface, &bounds);
	nsfb_plot_rectangle_fill(surface, &bounds, FB_BOOKMARK_LIST_BG);
	fb_spaced_label(surface, &bounds, bounds.x0, bounds.y0, bounds.x1,
			bounds.y1 - 1, 12, FB_3DS_STATUS_MUTED,
			status != NULL && status[0] != '\0' ? status : count, true);
	nsfb_bbox_t rule = { bounds.x0 + 3, bounds.y1 - 1, bounds.x1 - 8, bounds.y1 };
	nsfb_plot_rectangle_fill(surface, &rule, FB_BOOKMARK_LIST_RULE);
	nsfb_update(surface, &bounds);
	return 0;
}

static int
fb_saved_pages_footer_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	static const nsfb_colour_t shadow[] = {
		0x88000000, 0x65000000, 0x43000000, 0x27000000, 0x13000000, 0x06000000
	};
	nsfb_t *surface = fbtk_get_nsfb(widget);
	struct fbtk_bitmap *icon = fb_3ds_chrome_icon(FB_ICON_BOOKMARK, true);
	nsfb_bbox_t bounds, star, line;
	int center;

	(void)cbi;
	fbtk_get_bbox(widget, &bounds);
	center = bounds.x0 + FB_BOOKMARK_STAR_X;
	nsfb_claim(surface, &bounds);
	nsfb_plot_set_clip(surface, &bounds);
	fbtk_plot_vertical_gradient(surface, &bounds, 0xFFF4F4F4, 0xFFE8E8E8);
	for (size_t row = 0; row < sizeof(shadow) / sizeof(shadow[0]); row++) {
		const int y = bounds.y0 + (int)row;
		nsfb_bbox_t band = { bounds.x0, y, bounds.x1, y + 1 };

		nsfb_plot_bitmap(surface, &band, &shadow[row], 1, 1, 1, true);
	}
	line = (nsfb_bbox_t) { bounds.x0 + 45, bounds.y0 + 7,
			bounds.x0 + 46, bounds.y1 - 2 };
	nsfb_plot_rectangle_fill(surface, &line, FB_BOOKMARK_LIST_RULE);
	star = (nsfb_bbox_t) { center - 11, bounds.y0 + 6, center + 11, bounds.y0 + 28 };
	nsfb_plot_bitmap(surface, &star, (const nsfb_colour_t *)icon->pixdata,
			icon->width, icon->height, icon->width, !icon->opaque);
	fb_saved_pages_tail(surface, center, bounds.y0 - 4);
	nsfb_update(surface, &bounds);
	return 0;
}

static int
fb_history_confirmation_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	static const char *const prompt[] = {
		"All browsing history will be",
		"deleted. Are you sure you",
		"want to continue?"
	};
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t bounds;

	(void)cbi;
	fbtk_get_bbox(widget, &bounds);
	nsfb_claim(surface, &bounds);
	fb_draw_confirmation(surface, &bounds, prompt, sizeof(prompt) / sizeof(prompt[0]), "OK");
	nsfb_plot_set_clip(surface, NULL);
	nsfb_update(surface, &bounds);
	return 0;
}

static int
fb_history_confirmation_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;
	fb_history_confirmation_resolve(gw, widget->x == FB_CONFIRM_SPLIT);
	return 1;
}

static int
fb_saved_pages_action_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t bounds;
	const bool pressed = fbtk->u.root.pressed == widget;
	const bool enabled = widget->u.text.button;
	const char *label = fbtk_get_text(widget);
	int text_left;

	fbtk_get_bbox(widget, &bounds);
	text_left = bounds.x0 + 5;
	nsfb_claim(surface, &bounds);
	nsfb_plot_set_clip(surface, &bounds);
	if (gw->bookmark_history) {
		nsfb_bbox_t bar;
		const size_t length = label == NULL ? 0 : strlen(label);
		const plot_font_style_t style = fb_config_font(14, widget->fg);
		int width;

		fbtk_get_bbox(widget->parent, &bar);
		fbtk_plot_vertical_gradient(surface, &bar,
				pressed ? 0xFFE6E6E6 : 0xFFF4F4F4, 0xFFE8E8E8);
		if (length != 0 && fb_font_width(&style, label, length, &width) == NSERROR_OK) {
			const int size = 19;
			const int gap = 6;
			const int group_width = size + gap + width + (int)length - 1;
			const int x = (bounds.x0 + bounds.x1 - group_width) / 2;
			const int y = (bounds.y0 + bounds.y1 - size) / 2;

			fbtk_plot_rounded_gradient(surface, x, y, size, size, 9,
					enabled ? 0xFFBBA334 : 0xFFE1D7B9,
					enabled ? 0xFFB18D29 : 0xFFDBCFAE);
			fb_fill_round_rect(surface, x + 8, y + 4, 2, 7, 1,
					enabled ? FB_COLOUR_WHITE : 0xFFF3F3F3);
			fb_fill_round_rect(surface, x + 8, y + 9, 7, 2, 1,
					enabled ? FB_COLOUR_WHITE : 0xFFF3F3F3);
			text_left = x + size + gap;
		}
	} else {
		nsfb_plot_rectangle_fill(surface, &bounds, FB_3DS_TOOLBAR_BG);
		fb_fill_round_rect(surface, bounds.x0, bounds.y0,
				bounds.x1 - bounds.x0, bounds.y1 - bounds.y0, 4,
				pressed ? FB_3DS_BUTTON_BORDER : widget->bg);
	}
	fb_spaced_label(surface, &bounds, text_left, bounds.y0 - 2,
			bounds.x1 - 5, bounds.y1 - 2, 14, widget->fg, label,
			text_left == bounds.x0 + 5);
	nsfb_update(surface, &bounds);
	return 0;
}

static void
create_3ds_bookmarks(struct gui_window *gw)
{
	fbtk_widget_t *window, *frame, *footer, *star;
	fbtk_widget_t *dialog, *button;

	window = fbtk_create_window(gw->window, FB_3DS_TOUCH_X, FB_3DS_SCREEN_HEIGHT,
			FB_3DS_TOUCH_WIDTH, FB_3DS_SCREEN_HEIGHT, FB_BOOKMARK_CHROME_BG);
	gw->bookmarks_window = window;
	fbtk_set_handler(window, FBTK_CBT_REDRAW, fb_saved_pages_window_redraw, gw);
	gw->bookmark_tab = fbtk_create_text_button(window, 0, 0,
			FB_BOOKMARK_TAB_WIDTH, FB_BOOKMARK_TAB_HEIGHT,
			FB_3DS_BUTTON_BG, FB_3DS_MENU_TEXT, fb_saved_pages_tab_click, gw);
	fbtk_set_text(gw->bookmark_tab, "Bookmarks");
	fbtk_set_handler(gw->bookmark_tab, FBTK_CBT_REDRAW, fb_saved_pages_tab_redraw, gw);
	gw->history_tab = fbtk_create_text_button(window,
			FB_3DS_TOUCH_WIDTH - FB_BOOKMARK_TAB_WIDTH, 0,
			FB_BOOKMARK_TAB_WIDTH, FB_BOOKMARK_TAB_HEIGHT,
			FB_3DS_BUTTON_BG, FB_3DS_MENU_TEXT, fb_saved_pages_tab_click, gw);
	fbtk_set_text(gw->history_tab, "History");
	fbtk_set_handler(gw->history_tab, FBTK_CBT_REDRAW, fb_saved_pages_tab_redraw, gw);

	frame = fbtk_create_window(window, FB_BOOKMARK_FRAME_X, FB_BOOKMARK_FRAME_Y,
			FB_3DS_TOUCH_WIDTH - 2 * FB_BOOKMARK_FRAME_X,
			FB_BOOKMARK_FOOT_Y - FB_BOOKMARK_FRAME_Y, FB_BOOKMARK_LIST_BG);
	fbtk_set_handler(frame, FBTK_CBT_REDRAW, fb_saved_pages_frame_redraw, NULL);
	fbtk_set_mapping(frame, true);
	gw->bookmark_status = fbtk_create_text(frame, 9, 4, FB_BOOKMARK_LIST_WIDTH, 25,
			FB_BOOKMARK_LIST_BG, FB_3DS_STATUS_MUTED, false);
	fbtk_set_handler(gw->bookmark_status, FBTK_CBT_REDRAW, fb_saved_pages_caption_redraw, gw);
	gw->bookmark_list = fbtk_create_user(frame, 9, FB_BOOKMARK_LIST_Y, FB_BOOKMARK_LIST_WIDTH,
			FB_BOOKMARK_LIST_HEIGHT, NULL);
	fbtk_set_handler(gw->bookmark_list, FBTK_CBT_REDRAW, fb_bookmarks_redraw, gw);
	fbtk_set_handler(gw->bookmark_list, FBTK_CBT_CLICK, fb_bookmarks_click, gw);
	fbtk_set_handler(gw->bookmark_list, FBTK_CBT_POINTERMOVE, fb_bookmarks_move, gw);

	footer = fbtk_create_window(window, 0, FB_BOOKMARK_FOOT_Y,
			FB_3DS_TOUCH_WIDTH, FB_3DS_TOOLBAR_HEIGHT, FB_3DS_TOOLBAR_BG);
	fbtk_set_handler(footer, FBTK_CBT_REDRAW, fb_saved_pages_footer_redraw, NULL);
	fbtk_set_mapping(footer, true);
	star = fbtk_create_fill(footer, 0, 1, 45, FB_3DS_TOOLBAR_HEIGHT - 1, 0);
	fbtk_set_handler(star, FBTK_CBT_CLICK, fb_bookmarks_hide_click, gw);
	gw->bookmark_action = fbtk_create_text_button(footer, 53, 6, 259, 20,
			FB_3DS_ACCENT_LIGHT, FB_3DS_MENU_TEXT, fb_saved_pages_action_click, gw);
	fbtk_set_text(gw->bookmark_action, "Bookmark This page");
	fbtk_set_handler(gw->bookmark_action, FBTK_CBT_REDRAW, fb_saved_pages_action_redraw, gw);

	dialog = fbtk_create_user(window, 0, 0, FB_3DS_TOUCH_WIDTH, FB_3DS_SCREEN_HEIGHT, NULL);
	gw->history_confirmation = dialog;
	fbtk_set_handler(dialog, FBTK_CBT_REDRAW, fb_history_confirmation_redraw, gw);
	button = fbtk_create_text_button(dialog, FB_CONFIRM_LEFT, FB_CONFIRM_Y,
			FB_CONFIRM_SPLIT - FB_CONFIRM_LEFT, FB_CONFIRM_BOTTOM - FB_CONFIRM_Y,
			0, 0, fb_history_confirmation_click, gw);
	fbtk_set_handler(button, FBTK_CBT_REDRAW, NULL, NULL);
	button = fbtk_create_text_button(dialog, FB_CONFIRM_SPLIT, FB_CONFIRM_Y,
			FB_CONFIRM_RIGHT - FB_CONFIRM_SPLIT, FB_CONFIRM_BOTTOM - FB_CONFIRM_Y,
			0, 0, fb_history_confirmation_click, gw);
	fbtk_set_handler(button, FBTK_CBT_REDRAW, NULL, NULL);
	fbtk_set_mapping(dialog, false);
	fbtk_set_mapping(window, false);
}

static int
fb_bookmark_edit_enter(void *pw, char *text)
{
	(void)pw;
	(void)text;
	return 0;
}

#define FB_EDIT_CARD_WIDTH  292
#define FB_EDIT_CARD_HEIGHT 216
#define FB_EDIT_CARD_TOP     12
#define FB_EDIT_FOOTER_Y    175

static int
fb_bookmark_edit_shade(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	static const nsfb_colour_t shade = 0x38000000;
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t bounds;

	fbtk_get_bbox(widget, &bounds);
	nsfb_claim(surface, &bounds);
	nsfb_plot_set_clip(surface, &bounds);
	nsfb_plot_bitmap(surface, &bounds, &shade, 1, 1, 1, true);
	int x = (bounds.x0 + bounds.x1 - FB_EDIT_CARD_WIDTH) / 2;
	int y = bounds.y0 + FB_EDIT_CARD_TOP;

	fbtk_plot_rounded_gradient(surface, x - 3, y + 3, FB_EDIT_CARD_WIDTH + 6,
			FB_EDIT_CARD_HEIGHT + 3, 16, 0x18000000, 0x52000000);
	nsfb_update(surface, &bounds);
	return 0;
}

static int
fb_bookmark_edit_card_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t b, rule;
	int x, y, w, h;

	(void)cbi;
	fbtk_get_bbox(widget, &b);
	x = b.x0;
	y = b.y0;
	w = b.x1 - x;
	h = b.y1 - y;
	nsfb_claim(surface, &b);
	nsfb_plot_set_clip(surface, &b);
	fbtk_plot_rounded_gradient(surface, x, y, w, h, 14, 0xFFBABABA, 0xFF939393);
	fbtk_plot_rounded_gradient(surface, x + 1, y + 1, w - 2, h - 2, 13,
			0xFFF4F4F4, 0xFFE9E9E9);
	rule = (nsfb_bbox_t) { x + 10, y + 28, b.x1 - 10, y + 29 };
	nsfb_plot_rectangle_fill(surface, &rule, 0xFFB5B5B5);
	fb_spaced_label(surface, &b, x + 12, y + 1, b.x1 - 12, y + 24,
			14, FB_3DS_MENU_TEXT, "Edit Bookmark", true);

	fbtk_plot_rounded_gradient(surface, x + 19, y + 39, w - 38, 42, 4,
			0xFF969696, 0xFFBDBDBD);
	fbtk_plot_rounded_gradient(surface, x + 20, y + 40, w - 40, 40, 3,
			FB_COLOUR_WHITE, FB_COLOUR_WHITE);
	fbtk_plot_rounded_gradient(surface, x + 19, y + 92, w - 38, 26, 4,
			0xFF969696, 0xFFBDBDBD);
	fbtk_plot_rounded_gradient(surface, x + 20, y + 93, w - 40, 24, 3,
			FB_COLOUR_WHITE, FB_COLOUR_WHITE);
	rule = (nsfb_bbox_t) { x + 1, y + FB_EDIT_FOOTER_Y - 1,
			b.x1 - 1, y + FB_EDIT_FOOTER_Y };
	nsfb_plot_rectangle_fill(surface, &rule, 0xFF999999);
	nsfb_update(surface, &b);
	return 0;
}

static int
fb_bookmark_edit_footer_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t b, card;
	bool pressed = fbtk->u.root.pressed == widget;

	(void)cbi;
	fbtk_get_bbox(widget, &b);
	fbtk_get_bbox(widget->parent, &card);
	nsfb_claim(surface, &b);
	nsfb_plot_set_clip(surface, &b);
	fbtk_plot_rounded_gradient(surface, card.x0 + 1, card.y0 + 1,
			card.x1 - card.x0 - 2, card.y1 - card.y0 - 2, 13,
			pressed ? 0xFFE2E2E2 : 0xFFF5F5F5,
			pressed ? 0xFFD6D6D6 : 0xFFE3E3E3);
	if (b.x0 > card.x0 + 1) {
		nsfb_bbox_t line = { b.x0, b.y0, b.x0 + 1, b.y1 - 1 };

		nsfb_plot_rectangle_fill(surface, &line, 0xFFAAAAAA);
	}
	fb_spaced_label(surface, &b, b.x0 + 7, b.y0, b.x1 - 7, b.y1 - 2,
			15, FB_3DS_MENU_TEXT, fbtk_get_text(widget), true);
	nsfb_update(surface, &b);
	return 0;
}

static int
fb_bookmark_edit_delete_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t b, bin, lid, knob;
	const bool pressed = fbtk->u.root.pressed == widget;
	int x, y, w, h;

	(void)cbi;
	fbtk_get_bbox(widget, &b);
	x = b.x0;
	y = b.y0;
	w = b.x1 - x;
	h = b.y1 - y;
	nsfb_claim(surface, &b);
	nsfb_plot_set_clip(surface, &b);
	nsfb_plot_rectangle_fill(surface, &b, 0xFFEDEDED);
	fbtk_plot_rounded_gradient(surface, x + 1, y + 3, w - 2, h - 3, 10,
			0x10000000, pressed ? 0x18000000 : 0x49000000);
	fbtk_plot_rounded_gradient(surface, x, y, w, h - 2, 10,
			pressed ? 0xFF8A8A8A : 0xFFB2B2B2, 0xFF858585);
	fbtk_plot_rounded_gradient(surface, x + 1, y + 1, w - 2, h - 4, 9,
			pressed ? 0xFFE3E3E3 : FB_COLOUR_WHITE, 0xFFDFDFDF);
	bin = (nsfb_bbox_t) { x + 23, y + 17, x + 33, y + 29 };
	lid = (nsfb_bbox_t) { x + 21, y + 15, x + 35, y + 17 };
	knob = (nsfb_bbox_t) { x + 26, y + 12, x + 30, y + 14 };
	nsfb_plot_rectangle(surface, &bin, 1, FB_3DS_MENU_TEXT, false, false);
	nsfb_plot_rectangle_fill(surface, &lid, FB_3DS_MENU_TEXT);
	nsfb_plot_rectangle_fill(surface, &knob, FB_3DS_MENU_TEXT);
	fb_spaced_label(surface, &b, x + 42, y + 2, b.x1 - 9, b.y1 - 4,
			13, FB_3DS_MENU_TEXT, fbtk_get_text(widget), true);
	nsfb_update(surface, &b);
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
	card = fbtk_create_window(overlay, (FB_3DS_TOUCH_WIDTH - FB_EDIT_CARD_WIDTH) / 2,
			FB_EDIT_CARD_TOP, FB_EDIT_CARD_WIDTH, FB_EDIT_CARD_HEIGHT, FB_3DS_MENU_BG);
	fbtk_set_handler(card, FBTK_CBT_REDRAW, fb_bookmark_edit_card_redraw, NULL);
	fbtk_set_mapping(card, true);
	gw->bookmark_edit_title = fbtk_create_writable_text(card, 22, 42,
			FB_EDIT_CARD_WIDTH - 44, 21, FB_3DS_BUTTON_BG,
			FB_3DS_MENU_TEXT, false, fb_bookmark_edit_enter, gw);
	fbtk_set_text_hint(gw->bookmark_edit_title, "Title");
	gw->bookmark_edit_url = fbtk_create_writable_text(card, 22, 94,
			FB_EDIT_CARD_WIDTH - 44, 20, FB_3DS_BUTTON_BG,
			FB_3DS_MENU_TEXT, false, fb_bookmark_edit_enter, gw);
	fbtk_set_text_hint(gw->bookmark_edit_url, "Address");

	widget = fbtk_create_text_button(card, 49, 126, FB_EDIT_CARD_WIDTH - 98, 42,
			FB_3DS_PANEL_BG, FB_3DS_MENU_TEXT, fb_bookmark_edit_delete_click, gw);
	fbtk_set_text(widget, "Delete Bookmark");
	fbtk_set_handler(widget, FBTK_CBT_REDRAW, fb_bookmark_edit_delete_redraw, NULL);
	widget = fbtk_create_text_button(card, 1, FB_EDIT_FOOTER_Y,
			FB_EDIT_CARD_WIDTH / 2 - 1, FB_EDIT_CARD_HEIGHT - FB_EDIT_FOOTER_Y - 1, FB_3DS_PANEL_BG,
			FB_3DS_MENU_TEXT, fb_bookmark_edit_back_click, gw);
	fbtk_set_text(widget, "Cancel");
	fbtk_set_handler(widget, FBTK_CBT_REDRAW, fb_bookmark_edit_footer_redraw, NULL);
	widget = fbtk_create_text_button(card, FB_EDIT_CARD_WIDTH / 2, FB_EDIT_FOOTER_Y,
			FB_EDIT_CARD_WIDTH / 2 - 1, FB_EDIT_CARD_HEIGHT - FB_EDIT_FOOTER_Y - 1, FB_3DS_PANEL_BG,
			FB_3DS_MENU_TEXT, fb_bookmark_edit_save_click, gw);
	fbtk_set_text(widget, "Done");
	fbtk_set_handler(widget, FBTK_CBT_REDRAW, fb_bookmark_edit_footer_redraw, NULL);
	fbtk_set_mapping(overlay, false);
}

/* CandidateOff/On from lyt/Config/item/2Button.arc: 5 frames at 60 fps.
 * Ease the change in finish between the two halves of the selector. */
static struct {
	float from[FB_PROVIDER_COUNT];
	float current[FB_PROVIDER_COUNT];
	uint64_t start;
	bool ticking;
} fb_engine_slide;

static void fb_engine_slide_tick(void *pw);

static void
fb_engine_slide_run(void)
{
	memcpy(fb_engine_slide.from, fb_engine_slide.current, sizeof(fb_engine_slide.from));
	fb_engine_slide.start = osGetTime();
	if (fb_engine_slide.ticking)
		return;
	fb_engine_slide.ticking = true;
	framebuffer_schedule(16, fb_engine_slide_tick, NULL);
}

static void
fb_engine_slide_tick(void *pw)
{
	float t;

	(void)pw;
	fb_engine_slide.ticking = false;
	t = (float)(osGetTime() - fb_engine_slide.start) / FB_SETTINGS_SELECT_MS;
	t = min(1.0f, t);
	float eased = t * t * (3.0f - 2.0f * t);
	for (size_t i = 0; i < FB_PROVIDER_COUNT; i++) {
		float target = i == (size_t)fb_search_engine ? 1.0f : 0.0f;
		float start = fb_engine_slide.from[i];
		fb_engine_slide.current[i] = start + (target - start) * eased;
	}
	if (t < 1.0f) {
		fb_engine_slide.ticking = true;
		framebuffer_schedule(16, fb_engine_slide_tick, NULL);
	}
	if (fb_active_window != NULL && fb_active_window->settings_window->mapped)
		fbtk_request_redraw(fb_active_window->settings_list);
}


#define FB_CONFIG_CONTENT_HEIGHT   590
#define FB_CONFIG_TRACK_Y           10
#define FB_CONFIG_TRACK_HEIGHT     190
#define FB_CONFIG_TRACK_X          295
#define FB_CONFIG_THUMB_WIDTH       20
#define FB_CONFIG_THUMB_HEIGHT      85
#define FB_CONFIG_CARD_LEFT         22
#define FB_CONFIG_CARD_RIGHT       279
#define FB_CONFIG_BUTTON_LEFT       34
#define FB_CONFIG_BUTTON_RIGHT     241
#define FB_CONFIG_HELP_LEFT        248
#define FB_CONFIG_PROVIDER_LEFT     30
#define FB_CONFIG_PROVIDER_RIGHT   271
#define FB_CONFIG_PROVIDER_MIDDLE  ((FB_CONFIG_PROVIDER_LEFT + FB_CONFIG_PROVIDER_RIGHT) / 2)

/* Touch bounds in the search section's coordinate system. */
static const nsfb_bbox_t fb_config_provider_bounds[] = {
	{ FB_CONFIG_PROVIDER_LEFT, 36, FB_CONFIG_PROVIDER_MIDDLE, 78 },
	{ FB_CONFIG_PROVIDER_MIDDLE, 36, FB_CONFIG_PROVIDER_RIGHT, 78 },
	{ FB_CONFIG_PROVIDER_LEFT, 85, FB_CONFIG_PROVIDER_MIDDLE, 127 },
	{ FB_CONFIG_PROVIDER_MIDDLE, 85, FB_CONFIG_PROVIDER_RIGHT, 127 }
};

enum fb_config_topic {
	FB_CONFIG_NONE,
	FB_CONFIG_SEARCH,
	FB_CONFIG_COOKIES,
	FB_CONFIG_HISTORY,
	FB_CONFIG_JS,
	FB_CONFIG_NETWORK,
	FB_CONFIG_VERSION
};

static const struct {
	enum fb_config_topic topic;
	int top;
	int height;
	const char *label;
} fb_config_sections[] = {
	{ FB_CONFIG_SEARCH,   14, 136, "Search Engine" },
	{ FB_CONFIG_COOKIES, 172,  61, "Delete Cookies" },
	{ FB_CONFIG_HISTORY, 250,  61, "Clear History" },
	{ FB_CONFIG_JS,      328,  61, "JavaScript" },
	{ FB_CONFIG_NETWORK, 406,  88, "Network Information" },
	{ FB_CONFIG_VERSION, 512,  66, "Version Info" }
};

static const char *const fb_config_help[][4] = {
	[FB_CONFIG_SEARCH] = { "Search Engine", "Choose the search engine",
			"used for address bar searches", "and searches from selected text." },
	[FB_CONFIG_COOKIES] = { "Cookies", "Delete cookies to clear saved sessions.",
			"Websites may ask you to sign in again." },
	[FB_CONFIG_HISTORY] = { "Browsing history", "Remove pages from Recent pages.",
			"Bookmarks remain available." },
	[FB_CONFIG_JS] = { "JavaScript", "Allow sites to run scripts.",
			"Reload the page to apply this choice." },
	[FB_CONFIG_NETWORK] = { "Network Information",
			"Shows the current connection status.",
			"To change Wi-Fi, open System Settings." },
	[FB_CONFIG_VERSION] = { "Version Info", "Shows the version of NetSurf",
			"running on this system." }
};

static void
fb_config_label(nsfb_t *surface, nsfb_bbox_t *visible,
		int x0, int y0, int x1, int y1, int size,
		colour ink, const char *label, bool centered)
{
	struct rect clip = { max(x0, visible->x0), max(y0, visible->y0),
			min(x1, visible->x1), min(y1, visible->y1) };

	if (clip.y0 < clip.y1 && clip.x0 < clip.x1)
		fb_controls_label(&clip, (y0 + y1 + size) / 2 - 1,
				size, ink, label, centered);
	nsfb_plot_set_clip(surface, visible);
}

static plot_font_style_t
fb_config_font(int size, colour ink)
{
	return (plot_font_style_t) {
		.family = PLOT_FONT_FAMILY_SANS_SERIF,
		.size = size * PLOT_STYLE_SCALE * 72 / FBTK_DPI,
		.weight = 400,
		.flags = FB_FONT_FLAG_ANTIALIAS,
		.foreground = ink
	};
}

/* Use a single pixel between letters when the full label fits. */
static void
fb_spaced_label(nsfb_t *surface, nsfb_bbox_t *visible,
		int x0, int y0, int x1, int y1, int size,
		colour ink, const char *label, bool centered)
{
	fb_draw_spaced_label(surface, visible, x0, y0, x1, y1, size, ink, label, centered, false);
}

void
fb_3ds_draw_label(nsfb_t *surface, const nsfb_bbox_t *visible,
		int x0, int y0, int x1, int y1, int size,
		uint32_t ink, const char *label, bool centered)
{
	nsfb_bbox_t box;

	if (surface == NULL || visible == NULL || label == NULL || label[0] == '\0')
		return;
	box = *visible;
	fb_spaced_label(surface, &box, x0, y0, x1, y1, size, ink, label, centered);
}

static void
fb_draw_spaced_label(nsfb_t *surface, nsfb_bbox_t *visible,
		int x0, int y0, int x1, int y1, int size,
		colour ink, const char *label, bool centered, bool hide_colon)
{
	struct redraw_context ctx = { .interactive = true, .plot = &fb_plotters };
	struct rect clip = { max(x0, visible->x0), max(y0, visible->y0),
			min(x1, visible->x1), min(y1, visible->y1) };
	plot_font_style_t style = fb_config_font(size, ink);
	int widths[48], width = 0, x;
	const int baseline = (y0 + y1 + size) / 2 - 1;
	const int available = x1 - x0;
	size_t length = strlen(label);

	if (clip.y0 >= clip.y1 || clip.x0 >= clip.x1 || length == 0)
		return;
	if (length <= sizeof(widths) / sizeof(widths[0])) {
		for (size_t i = 0; i < length; i++) {
			if ((unsigned char)label[i] >= 128 ||
			    fb_font_width(&style, label + i, 1, &widths[i]) != NSERROR_OK) {
				width = available + 1;
				break;
			}
			width += widths[i];
		}
		if (width <= available) {
			const int spacing = width + (int)length - 1 <= available ? 1 : 0;

			width += ((int)length - 1) * spacing;
			x = x0 + (centered ? (available - width) / 2 : 0);
			ctx.plot->clip(&ctx, &clip);
			for (size_t i = 0; i < length; i++) {
				if (!hide_colon || label[i] != ':')
					ctx.plot->text(&ctx, &style, x, baseline, label + i, 1);
				x += widths[i] + spacing;
			}
			nsfb_plot_set_clip(surface, visible);
			return;
		}
	}
	fb_config_label(surface, visible, x0, y0, x1, y1, size, ink, label, centered);
}

static void
fb_config_button(nsfb_t *surface, nsfb_bbox_t *visible, int x,
		int y, int w, int h, int radius, colour edge, colour face)
{
	nsfb_plot_set_clip(surface, visible);
	fbtk_plot_rounded_gradient(surface, x + 1, y + 2, w - 2, h, radius,
			0x10000000, 0x50000000);
	fbtk_plot_rounded_gradient(surface, x, y, w, h, radius, edge,
			fbtk_mix_colour(edge, FB_COLOUR_BLACK, 34, 255));
	fbtk_plot_rounded_gradient(surface, x + 1, y + 1, w - 2, h - 2, radius - 1,
			FB_COLOUR_WHITE, fbtk_mix_colour(face, FB_COLOUR_BLACK, 26, 255));
	fbtk_plot_rounded_gradient(surface, x + 2, y + 2, w - 4, h - 4, radius - 2,
			fbtk_mix_colour(face, FB_COLOUR_WHITE, 30, 255),
			fbtk_mix_colour(face, FB_COLOUR_BLACK, 9, 255));
}

static void
fb_config_provider_row(nsfb_t *surface, nsfb_bbox_t *view, int y, size_t first)
{
	const nsfb_bbox_t *left = &fb_config_provider_bounds[first];
	const nsfb_bbox_t *right = &fb_config_provider_bounds[first + 1];
	_Static_assert(sizeof(fb_config_provider_bounds) / sizeof(*left) == FB_PROVIDER_COUNT, "Missing provider button");
	const int x = view->x0;
	const int row_x = x + left->x0;
	const int row_y = y + left->y0;
	const int w = right->x1 - left->x0;
	const int h = left->y1 - left->y0;
	const bool row_selected = (size_t)fb_search_engine / 2 == first / 2;
	nsfb_bbox_t divider = { x + right->x0 - 1, row_y + 1,
			x + right->x0, row_y + h - 1 };

	/* Clip each bevel and its shadow at the join between the two halves. */
	for (size_t i = first; i < first + 2; i++) {
		const nsfb_bbox_t *button = &fb_config_provider_bounds[i];
		nsfb_bbox_t clip = { x + button->x0, view->y0,
				x + button->x1, view->y1 };
		const float amount = fb_engine_slide.ticking ? fb_engine_slide.current[i] :
				(float)(i == (size_t)fb_search_engine);
		const unsigned int selected = (unsigned int)(255 * amount);
		const colour face = fbtk_mix_colour(FB_3DS_CONFIG_FACE, FB_3DS_CONFIG_ACCENT,
				selected, 255);

		nsfb_plot_set_clip(surface, &clip);
		/* Idle buttons cast a drop shadow. A selected button has a
		 * darker upper lip and a shorter, blue-tinted lower edge. */
		fbtk_plot_rounded_gradient(surface, row_x + 1, row_y + 3, w - 2, h - 1, 19,
				0, fbtk_mix_colour(0x14000000, 0, selected, 255));
		fbtk_plot_rounded_gradient(surface, row_x + 1, row_y + 2, w - 2, h - 1, 19,
				0x0C000000, fbtk_mix_colour(0x2B000000, 0x35EDAB10, selected, 255));
		fbtk_plot_rounded_gradient(surface, row_x, row_y, w, h, 19,
				fbtk_mix_colour(0xFF8B8B8B, 0xFFECB654, selected, 255),
				fbtk_mix_colour(0xFF7F7F7F, 0xFFFFCB4D, selected, 255));
		fbtk_plot_rounded_gradient(surface, row_x + 1, row_y + 1, w - 2, h - 2, 18,
				fbtk_mix_colour(FB_COLOUR_WHITE, 0xFFE8B140, selected, 255),
				fbtk_mix_colour(0xFFA5A5A5, FB_3DS_CONFIG_ACCENT, selected, 255));
		fbtk_plot_rounded_gradient(surface, row_x + 2, row_y + 2, w - 4, h - 4, 17,
				fbtk_mix_colour(0xFFF7F7F7, 0xFFEBC253, selected, 255),
				fbtk_mix_colour(0xFFC1C1C1, FB_3DS_CONFIG_ACCENT, selected, 255));
		fbtk_plot_rounded_gradient(surface, row_x + 2, row_y + 4, w - 4, h - 8, 16,
				face, face);
	}
	nsfb_plot_set_clip(surface, view);
	nsfb_plot_rectangle_fill(surface, &divider, row_selected ?
			FB_3DS_CONFIG_ACCENT_EDGE : FB_3DS_CONFIG_LINE);
	for (size_t i = first; i < first + 2; i++) {
		const nsfb_bbox_t *button = &fb_config_provider_bounds[i];
		if (!fb_engine_slide.ticking)
			fb_engine_slide.current[i] = (float)(i == (size_t)fb_search_engine);
		int size = 18, width = 0;
		while (size > 12) {
			plot_font_style_t font = fb_config_font(size, FB_3DS_CONFIG_TEXT);
			const char *label = fb_providers[i].name;
			if (fb_font_width(&font, label, strlen(label), &width) == NSERROR_OK &&
			    width <= button->x1 - button->x0 - 14)
				break;
			size--;
		}
		fb_spaced_label(surface, view, x + button->x0, y + button->y0,
				x + button->x1, y + button->y1, size,
				FB_3DS_CONFIG_TEXT, fb_providers[i].name, true);
	}
}

static void
fb_config_select_provider(struct gui_window *gw, int x, int y)
{
	for (size_t i = 0; i < sizeof(fb_config_provider_bounds) /
			sizeof(fb_config_provider_bounds[0]); i++) {
		const nsfb_bbox_t *button = &fb_config_provider_bounds[i];

		if (x < button->x0 || x >= button->x1 || y < button->y0 || y >= button->y1)
			continue;
		if (fb_search_engine != (int)i) {
			fb_engine_slide_run();
			fb_search_engine = (int)i;
			fb_search_engine_save();
			fbtk_set_text(gw->search_engine_button, fb_providers[fb_search_engine].name);
		}
		fb_ui_sound_play();
		return;
	}
}

static void
fb_config_draw_section(nsfb_t *surface, nsfb_bbox_t *view,
		struct gui_window *gw, size_t index)
{
	const int x = view->x0;
	const int y = view->y0 + fb_config_sections[index].top - gw->settings_scroll;
	const int h = fb_config_sections[index].height;
	const enum fb_config_topic topic = fb_config_sections[index].topic;
	const bool action = topic == FB_CONFIG_COOKIES || topic == FB_CONFIG_HISTORY ||
			topic == FB_CONFIG_JS;
	const int help_y = y + (action ? 17 : 5);
	const char *label = fb_config_sections[index].label;
	char js_label[24];

	if (y + h <= view->y0 || y >= view->y1)
		return;

	fbtk_plot_rounded_gradient(surface, x + FB_CONFIG_CARD_LEFT + 1, y + 2,
			FB_CONFIG_CARD_RIGHT - FB_CONFIG_CARD_LEFT - 2, h, 9,
			0x0c000000, 0x28000000);
	fbtk_plot_rounded_gradient(surface, x + FB_CONFIG_CARD_LEFT, y,
			FB_CONFIG_CARD_RIGHT - FB_CONFIG_CARD_LEFT, h, 9,
			0xFFBDBDBD, FB_3DS_CONFIG_LINE);
	fbtk_plot_rounded_gradient(surface, x + FB_CONFIG_CARD_LEFT + 1, y + 1,
			FB_CONFIG_CARD_RIGHT - FB_CONFIG_CARD_LEFT - 2, h - 2, 8,
			0xFFCBCBCB, FB_3DS_CONFIG_CARD);
	fb_config_button(surface, view, x + FB_CONFIG_HELP_LEFT, help_y, 23, 23,
			11, FB_3DS_CONFIG_LINE, FB_3DS_CONFIG_FACE);
	fb_spaced_label(surface, view, x + FB_CONFIG_HELP_LEFT, help_y,
			x + FB_CONFIG_HELP_LEFT + 23, help_y + 23,
			16, FB_3DS_CONFIG_TEXT, "?", true);

	if (action) {
		if (topic == FB_CONFIG_JS) {
			snprintf(js_label, sizeof(js_label), "JavaScript: %s",
					nsoption_bool(enable_javascript) ? "On" : "Off");
			label = js_label;
		}
		fb_config_button(surface, view, x + FB_CONFIG_BUTTON_LEFT, y + 8,
				FB_CONFIG_BUTTON_RIGHT - FB_CONFIG_BUTTON_LEFT,
				41, 17, FB_3DS_CONFIG_LINE, FB_3DS_CONFIG_FACE);
		fb_spaced_label(surface, view, x + FB_CONFIG_BUTTON_LEFT, y + 8,
				x + FB_CONFIG_BUTTON_RIGHT, y + 49,
				14, FB_3DS_CONFIG_TEXT, label, true);
		return;
	}

	fb_spaced_label(surface, view, x + 28, y + 1, x + 244, y + 28,
			14, FB_3DS_CONFIG_TEXT, label, false);
	switch (topic) {
	case FB_CONFIG_SEARCH:
		for (size_t first = 0; first < FB_PROVIDER_COUNT; first += 2)
			fb_config_provider_row(surface, view, y, first);
		break;
	case FB_CONFIG_NETWORK:
		fb_config_label(surface, view, x + 34, y + 38, x + 241, y + 60,
				13, FB_3DS_CONFIG_DARK, "Connection", false);
		fb_config_label(surface, view, x + 34, y + 59, x + 241, y + 78,
				14, FB_3DS_CONFIG_TEXT,
				gw->network_connected ? "Internet" : "Offline", false);
		break;
	case FB_CONFIG_VERSION:
		fb_config_label(surface, view, x + 34, y + 36, x + 241, y + 60,
				14, FB_3DS_CONFIG_TEXT, netsurf_version, false);
		break;
	default:
		break;
	}
}

static int
fb_config_thumb_range(void)
{
	return FB_CONFIG_TRACK_HEIGHT - FB_CONFIG_THUMB_HEIGHT;
}

static void
fb_config_draw_scrollbar(nsfb_t *surface, nsfb_bbox_t *view, int scroll)
{
	const int x = view->x0 + FB_CONFIG_TRACK_X;
	const int rail_y = view->y0 + FB_CONFIG_TRACK_Y;
	const int offset = scroll * fb_config_thumb_range() /
			(FB_CONFIG_CONTENT_HEIGHT - FB_CONFIG_VIEW_HEIGHT);
	const int thumb_y = rail_y + offset;
	const int w = FB_CONFIG_THUMB_WIDTH;
	const int h = FB_CONFIG_THUMB_HEIGHT;
	nsfb_bbox_t grip = { x + 4, thumb_y + h / 2 - 2,
			x + w - 4, thumb_y + h / 2 - 1 };

	nsfb_plot_set_clip(surface, view);
	fbtk_plot_rounded_gradient(surface, x + (w - 3) / 2, rail_y + 2,
			3, FB_CONFIG_TRACK_HEIGHT - 2, 1, 0xFFAAAAAA, 0xFFBDBDBD);
	fbtk_plot_rounded_gradient(surface, x + 1, thumb_y + 2, w, h, 3,
			0x24000000, 0x40000000);
	fbtk_plot_rounded_gradient(surface, x, thumb_y, w, h, 3, 0xFF9F9F9F, 0xFF8F8F8F);
	fbtk_plot_rounded_gradient(surface, x + 1, thumb_y + 1, w - 2, h - 2, 2,
			0xFFF7F7F7, 0xFFC8C8C8);
	fbtk_plot_rounded_gradient(surface, x + 2, thumb_y + 2, w - 4, h - 4, 1,
			FB_3DS_CONFIG_FACE, FB_3DS_CONFIG_FACE);
	for (int i = 0; i < 2; i++) {
		nsfb_plot_rectangle_fill(surface, &grip, 0xFFADADAD);
		grip.y0++;
		grip.y1++;
		nsfb_plot_rectangle_fill(surface, &grip, 0xFFFAFAFA);
		grip.y0 += 3;
		grip.y1 += 3;
	}
}

static void
fb_config_button_hint(nsfb_t *surface, nsfb_bbox_t *visible,
		int x0, int y0, int x1, int y1, const char *key, const char *label)
{
	const int size = 15;
	const plot_font_style_t style = fb_config_font(size, FB_3DS_CONFIG_TEXT);
	const size_t length = strlen(label);
	int label_width;
	int x, y;

	if (fb_font_width(&style, label, length, &label_width) != NSERROR_OK)
		return;
	label_width += (int)length - 1;
	x = (x0 + x1 - label_width - 24) / 2;
	y = (y0 + y1 - 17) / 2;
	nsfb_plot_set_clip(surface, visible);
	fbtk_plot_rounded_gradient(surface, x, y, 17, 17, 8, 0xFF696969, 0xFF333333);
	fbtk_plot_rounded_gradient(surface, x + 1, y + 1, 15, 15, 7,
			FB_COLOUR_WHITE, FB_3DS_CONFIG_FACE);
	fb_spaced_label(surface, visible, x, y, x + 17, y + 17,
			11, FB_3DS_CONFIG_TEXT, key, true);
	fb_spaced_label(surface, visible, x + 24, y0, x1, y1,
			size, FB_3DS_CONFIG_TEXT, label, false);
}

static void
fb_draw_confirmation(nsfb_t *surface, nsfb_bbox_t *area,
		const char *const *lines, size_t count, const char *accept)
{
	const int x = area->x0;
	const int y = area->y0;
	const int left = x + FB_CONFIRM_LEFT;
	const int right = x + FB_CONFIRM_RIGHT;
	const int split = x + FB_CONFIRM_SPLIT;
	const int top = y + FB_CONFIRM_TOP;
	const int bottom = y + FB_CONFIRM_BOTTOM;
	const int w = right - left;
	const int h = bottom - top;
	const nsfb_colour_t shade = 0x80000000;
	const int line_height = 21;
	const int message_y = y + 103 - (int)count * line_height / 2;
	nsfb_bbox_t footer = { left + 1, y + FB_CONFIRM_Y + 1, right - 1, bottom - 1 };
	nsfb_bbox_t rule = { left + 1, y + FB_CONFIRM_Y,
			right - 1, y + FB_CONFIRM_Y + 1 };
	nsfb_bbox_t divider = { split - 1, footer.y0, split, footer.y1 };

	nsfb_plot_set_clip(surface, area);
	nsfb_plot_bitmap(surface, area, &shade, 1, 1, 1, true);
	fbtk_plot_rounded_gradient(surface, left - 3, top + 2, w + 6, h + 4, 18,
			0x18000000, 0x44000000);
	fbtk_plot_rounded_gradient(surface, left - 1, top + 2, w + 2, h + 1, 16,
			0x1C000000, 0x50000000);
	fbtk_plot_rounded_gradient(surface, left, top, w, h, 15, 0xFFB9B9B9, 0xFF9D9D9D);
	fbtk_plot_rounded_gradient(surface, left + 1, top + 1, w - 2, h - 2, 14,
			0xFFF1F1F1, 0xFFE6E6E6);
	nsfb_plot_set_clip(surface, &footer);
	fbtk_plot_rounded_gradient(surface, left + 1, top + 1, w - 2, h - 2, 14,
			FB_3DS_CONFIG_FACE, FB_3DS_CONFIG_FACE);
	nsfb_plot_set_clip(surface, area);
	nsfb_plot_rectangle_fill(surface, &rule, 0xFF969696);
	rule.y0++;
	rule.y1++;
	nsfb_plot_rectangle_fill(surface, &rule, FB_COLOUR_WHITE);
	nsfb_plot_rectangle_fill(surface, &divider, 0xFF969696);
	divider.x0++;
	divider.x1++;
	nsfb_plot_rectangle_fill(surface, &divider, 0xFFFAFAFA);
	for (size_t i = 0; i < count; i++) {
		const int line_y = message_y + (int)i * line_height;

		fb_spaced_label(surface, area, x + 26, line_y, x + 294,
				line_y + line_height, count == 1 ? 13 : 15,
				FB_3DS_CONFIG_TEXT, lines[i], true);
	}
	fb_config_button_hint(surface, &footer, left, footer.y0, split, footer.y1, "B", "Cancel");
	fb_config_button_hint(surface, &footer, split, footer.y0, right, footer.y1, "A", accept);
}

static int
fb_settings_list_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t area, view, foot;

	fbtk_get_bbox(widget, &area);
	nsfb_claim(surface, &area);
	nsfb_plot_set_clip(surface, &area);
	view = area;
	view.y1 = area.y0 + FB_CONFIG_VIEW_HEIGHT;
	nsfb_plot_set_clip(surface, &view);
	fb_preview_background(surface, &view, view.y0);
	for (size_t i = 0; i < sizeof(fb_config_sections) / sizeof(fb_config_sections[0]); i++)
		fb_config_draw_section(surface, &view, gw, i);
	fb_config_draw_scrollbar(surface, &view, gw->settings_scroll);

	foot = (nsfb_bbox_t) { area.x0, view.y1, area.x1, area.y1 };
	nsfb_plot_set_clip(surface, &foot);
	fbtk_plot_vertical_gradient(surface, &foot, 0xFFFCFCFC, FB_3DS_CONFIG_BG);
	fb_config_button_hint(surface, &foot, foot.x0, foot.y0,
			foot.x1, foot.y1 - 4, "B", "Return");
	if (gw->settings_notice != NULL)
		fb_config_label(surface, &foot, area.x0 + 7, foot.y0,
				area.x0 + 110, foot.y1, 10,
				FB_3DS_CONFIG_DARK, gw->settings_notice, false);
	if (gw->settings_confirmation != FB_CONFIG_NONE) {
		const bool cookies = gw->settings_confirmation == FB_CONFIG_COOKIES;
		const char *const prompt[] = { cookies ? "Delete all cookies?" : "Clear browsing history?" };

		fb_draw_confirmation(surface, &area, prompt, 1, cookies ? "Delete" : "Clear");
	}
	nsfb_plot_set_clip(surface, NULL);
	nsfb_update(surface, &area);
	return 0;
}

static void
fb_settings_scroll_to(struct gui_window *gw, int position)
{
	int clamped = max(0, min(FB_CONFIG_CONTENT_HEIGHT - FB_CONFIG_VIEW_HEIGHT, position));

	if (gw->settings_scroll != clamped) {
		gw->settings_scroll = clamped;
		fbtk_request_redraw(gw->settings_list);
	}
}

static void
fb_settings_resolve_confirmation(struct gui_window *gw, bool confirm)
{
	int action = gw->settings_confirmation;

	gw->settings_confirmation = FB_CONFIG_NONE;
	if (confirm && action == FB_CONFIG_COOKIES) {
		urldb_delete_all_cookies();
		urldb_save_cookies(nsoption_charp(cookie_jar));
		gw->settings_notice = "Cookies deleted";
	} else if (confirm && action == FB_CONFIG_HISTORY) {
		urldb_iterate_entries(fb_history_clear_entry);
		urldb_save(FB_HISTORY_FILE);
		fb_start_shortcuts_refresh(gw);
		gw->settings_notice = "History cleared";
	}
	fbtk_request_redraw(gw->settings_list);
}

static bool
fb_settings_control(struct gui_window *gw, const nsfb_event_t *event)
{
	int key;

	if (event->type == NSFB_EVENT_SCROLL) {
		if (gw->settings_confirmation == FB_CONFIG_NONE)
			fb_settings_scroll_to(gw, gw->settings_scroll + event->value.vector.y);
		return true;
	}
	if (event->type != NSFB_EVENT_KEY_DOWN)
		return false;

	key = event->value.keycode;
	if (gw->settings_confirmation != FB_CONFIG_NONE) {
		if (key == NSFB_KEY_RETURN)
			fb_settings_resolve_confirmation(gw, true);
		else if (key == NSFB_KEY_DISMISS || key == NSFB_KEY_BROWSER_BACK)
			fb_settings_resolve_confirmation(gw, false);
		return key != NSFB_KEY_MOUSE_1;
	}
	if (key == NSFB_KEY_UP || key == NSFB_KEY_DOWN) {
		fb_settings_scroll_to(gw, gw->settings_scroll + (key == NSFB_KEY_UP ? -40 : 40));
		return true;
	}
	return key == NSFB_KEY_RETURN || key == NSFB_KEY_LEFT || key == NSFB_KEY_RIGHT;
}

static int
fb_settings_list_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	int y = cbi->y;
	int x = cbi->x;
	int document_y;

	(void)widget;
	if (cbi->event->value.keycode != NSFB_KEY_MOUSE_1)
		return 0;
	if (cbi->event->type == NSFB_EVENT_KEY_DOWN) {
		gw->settings_touch_x = x;
		gw->settings_touch_y = y;
		gw->settings_scroll_start = gw->settings_scroll;
		gw->settings_drag = false;
		gw->settings_drag_thumb = x >= FB_CONFIG_TRACK_X - 3 &&
				x < FB_CONFIG_TRACK_X + FB_CONFIG_THUMB_WIDTH + 3;
		return 1;
	}
	if (cbi->event->type != NSFB_EVENT_KEY_UP || gw->settings_touch_y < 0)
		return 0;
	bool tap = !gw->settings_drag && abs(x - gw->settings_touch_x) < 12 &&
			abs(y - gw->settings_touch_y) < 12;

	gw->settings_touch_y = -1;
	if (!tap)
		return 1;

	if (gw->settings_confirmation != FB_CONFIG_NONE) {
		if (y >= FB_CONFIRM_Y && y < FB_CONFIRM_BOTTOM &&
		    x >= FB_CONFIRM_LEFT && x < FB_CONFIRM_RIGHT)
			fb_settings_resolve_confirmation(gw, x >= FB_CONFIRM_SPLIT);
		return 1;
	}
	if (y >= FB_CONFIG_VIEW_HEIGHT) {
		fb_settings_show(gw, false);
		return 1;
	}
	if (gw->settings_drag_thumb) {
		fb_settings_scroll_to(gw, (y - FB_CONFIG_TRACK_Y - FB_CONFIG_THUMB_HEIGHT / 2) *
				(FB_CONFIG_CONTENT_HEIGHT - FB_CONFIG_VIEW_HEIGHT) /
				fb_config_thumb_range());
		return 1;
	}
	if (x < FB_CONFIG_CARD_LEFT || x >= FB_CONFIG_CARD_RIGHT)
		return 1;

	document_y = y + gw->settings_scroll;
	for (size_t i = 0; i < sizeof(fb_config_sections) / sizeof(fb_config_sections[0]); i++) {
		int within = document_y - fb_config_sections[i].top;
		enum fb_config_topic topic = fb_config_sections[i].topic;

		if (within < 0 || within >= fb_config_sections[i].height)
			continue;
		if (x >= FB_CONFIG_HELP_LEFT && x < FB_CONFIG_HELP_LEFT + 23 &&
		    within < (topic == FB_CONFIG_COOKIES || topic == FB_CONFIG_HISTORY ||
		    topic == FB_CONFIG_JS ? 44 : 32)) {
			gw->settings_help_topic = topic;
			fbtk_request_redraw(gw->settings_help);
			fb_ui_sound_play();
		} else if (topic == FB_CONFIG_SEARCH) {
			fb_config_select_provider(gw, x, within);
		} else if (x >= FB_CONFIG_BUTTON_LEFT && x < FB_CONFIG_BUTTON_RIGHT &&
			   within >= 8 && within < 49) {
			if (topic == FB_CONFIG_COOKIES || topic == FB_CONFIG_HISTORY)
				gw->settings_confirmation = topic;
			else if (topic == FB_CONFIG_JS)
				fb_settings_toggle_javascript(gw);
		}
		fbtk_request_redraw(gw->settings_list);
		return 1;
	}
	return 1;
}

static int
fb_settings_list_move(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	int delta = cbi->y - gw->settings_touch_y;

	(void)widget;
	if (gw->settings_touch_y < 0 || gw->settings_confirmation != FB_CONFIG_NONE)
		return 0;
	if (!gw->settings_drag && abs(delta) < 6)
		return 0;
	gw->settings_drag = true;
	if (gw->settings_drag_thumb)
		delta = -delta * (FB_CONFIG_CONTENT_HEIGHT - FB_CONFIG_VIEW_HEIGHT) /
				fb_config_thumb_range();
	fb_settings_scroll_to(gw, gw->settings_scroll_start - delta);
	return 1;
}

static int
fb_settings_list_leave(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	(void)widget;
	gw->settings_touch_y = -1;
	return 0;
}

static void
fb_config_draw_help(nsfb_t *surface, nsfb_bbox_t *area,
		enum fb_config_topic topic)
{
	const int x = area->x0 + 52;
	const int y = area->y0 + 15;
	const int w = area->x1 - area->x0 - 104;
	const int h = 182;
	const int center = (area->x0 + area->x1) / 2;
	const colour symbol = FB_3DS_CONFIG_HELP_INK;
	nsfb_bbox_t divider = { x + 15, y + 56, x + w - 15, y + 57 };
	const size_t lines = fb_config_help[topic][3] != NULL ? 3 : 2;

	for (int spread = 8; spread >= 0; spread -= 2) {
		fbtk_plot_rounded_gradient(surface, x - spread, y + 4 - spread / 2,
				w + 2 * spread, h + spread, 13 + spread / 2,
				0x04000000, 0x14000000);
	}
	fbtk_plot_rounded_gradient(surface, x, y, w, h, 14,
			0xFFC6C6C6, 0xFF9D9D9D);
	fbtk_plot_rounded_gradient(surface, x + 1, y + 1, w - 2, h - 2, 13,
			0xFFF0F0F0, 0xFFE7E7E7);
	fbtk_plot_rounded_gradient(surface, center - 17, y + 12, 34, 34, 17,
			symbol, symbol);
	fbtk_plot_rounded_gradient(surface, center - 14, y + 15, 28, 28, 14,
			0xFFF4F4F4, 0xFFEEEEEE);
	fb_spaced_label(surface, area, center - 17, y + 12, center + 17, y + 46,
			22, symbol, "?", true);
	nsfb_plot_rectangle_fill(surface, &divider, 0xFFB4B4B4);
	fb_spaced_label(surface, area, x + 15, y + 67, x + w - 15, y + 89,
			14, FB_3DS_CONFIG_TEXT, fb_config_help[topic][0], true);
	for (size_t i = 0; i < lines; i++) {
		int line_y = y + 99 + (int)i * 21 + (lines == 2 ? 10 : 0);

		fb_spaced_label(surface, area, x + 11, line_y,
				x + w - 11, line_y + 20,
				13, FB_3DS_CONFIG_TEXT, fb_config_help[topic][i + 1], true);
	}
}

static int
fb_settings_help_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t area, header, marker;
	const enum fb_config_topic topic = gw->settings_help_topic;
	int x, y;

	fbtk_get_bbox(widget, &area);
	x = area.x0;
	y = area.y0;
	nsfb_claim(surface, &area);
	nsfb_plot_set_clip(surface, &area);
	fb_preview_background(surface, &area, area.y0);
	header = (nsfb_bbox_t) { x, y, area.x1, y + 27 };
	nsfb_plot_rectangle_fill(surface, &header, FB_3DS_CONFIG_DARK);
	marker = (nsfb_bbox_t) { x + 10, y + 6, x + 14, y + 21 };
	nsfb_plot_rectangle_fill(surface, &marker, FB_3DS_CONFIG_HELP_INK);
	fb_spaced_label(surface, &area, x + 21, y, area.x1 - 12, y + 27,
			14, FB_COLOUR_WHITE, "Settings", false);
	if (topic == FB_CONFIG_NONE) {
		fb_spaced_label(surface, &area, x + 25, y + 88, area.x1 - 25, y + 114,
				14, FB_3DS_CONFIG_DARK, "Tap ? next to an option", true);
		fb_spaced_label(surface, &area, x + 25, y + 113, area.x1 - 25, y + 140,
				14, FB_3DS_CONFIG_DARK, "to see its help on this screen.", true);
	} else {
		fb_config_draw_help(surface, &area, topic);
	}
	nsfb_plot_set_clip(surface, NULL);
	nsfb_update(surface, &area);
	return 0;
}

static void
create_3ds_settings(struct gui_window *gw)
{
	fbtk_widget_t *window;

	gw->settings_help = fbtk_create_user(gw->window, 0, FB_3DS_STATUS_HEIGHT,
			FB_3DS_TOP_WIDTH, FB_3DS_SCREEN_HEIGHT - FB_3DS_STATUS_HEIGHT, NULL);
	fbtk_set_handler(gw->settings_help, FBTK_CBT_REDRAW, fb_settings_help_redraw, gw);
	fbtk_set_mapping(gw->settings_help, false);

	window = fbtk_create_window(gw->window, FB_3DS_TOUCH_X, FB_3DS_SCREEN_HEIGHT,
			FB_3DS_TOUCH_WIDTH, FB_3DS_SCREEN_HEIGHT, FB_3DS_CONFIG_BG);
	gw->settings_window = window;
	gw->settings_list = fbtk_create_user(window, 0, 0, FB_3DS_TOUCH_WIDTH,
			FB_3DS_SCREEN_HEIGHT, NULL);
	fbtk_set_handler(gw->settings_list, FBTK_CBT_REDRAW, fb_settings_list_redraw, gw);
	fbtk_set_handler(gw->settings_list, FBTK_CBT_CLICK, fb_settings_list_click, gw);
	fbtk_set_handler(gw->settings_list, FBTK_CBT_POINTERMOVE, fb_settings_list_move, gw);
	fbtk_set_handler(gw->settings_list, FBTK_CBT_POINTERLEAVE, fb_settings_list_leave, gw);
	fbtk_set_mapping(window, false);
}

static int
fb_info_cert_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	(void)widget;
	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;
	if (browser_window_show_certificates(gw->bw) != NSERROR_OK) {
		fbtk_set_text(gw->info_security,
				"No certificate for this page");
		return 1;
	}
	fb_info_show(gw, false);
	return 1;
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

	/* The original Page Info lists certificate details; the core
	 * renders that page itself, so just open it in a new tab. */
	widget = fbtk_create_text_button(window, 8, 180, 304, 34,
			FB_3DS_MENU_BUTTON, FB_3DS_MENU_TEXT,
			fb_info_cert_click, gw);
	fbtk_set_text(widget, "Certificates");

	fbtk_set_mapping(window, false);
}

/* Two columns leave enough room for a separate close target on every tile. */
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
	int columns = FB_TAB_COLUMNS(count);
	int row = FB_TAB_ROW(count);
	int tile_width = FB_TAB_LIST_WIDTH / columns;
	int i;

	fbtk_get_bbox(widget, &bounds);
	nsfb_claim(surface, &bounds);
	nsfb_plot_set_clip(surface, &bounds);
	nsfb_plot_rectangle_fill(surface, &bounds, FB_3DS_PANEL_BG);
	for (i = 0; i < count; i++) {
		struct gui_window *tab = fb_tab_at(i, count);
		const char *title = browser_window_get_title(tab->bw);
		int x = bounds.x0 + (i % columns) * tile_width;
		int y = bounds.y0 + (i / columns) * row;
		int right = x + tile_width;
		int close_x = right - FB_TAB_CLOSE_WIDTH;
		int cy = y + row / 2;
		nsfb_bbox_t tile = { x, y, close_x, y + row };
		nsfb_bbox_t line = { x, y, close_x, y + 1 };
		struct rect text = { x + 33, y + 1, close_x - 3, tile.y1 - 1 };
		bool pressed = i == gw->tabs_pressed && !gw->tabs_pressed_close;

		if (tab->start_page_shown || !title || !*title || !strcmp(title, "about:blank"))
			title = "New page";
		nsfb_plot_set_clip(surface, &bounds);
		if (tab == gw || pressed)
			fbtk_plot_vertical_gradient(surface, &tile,
					pressed ? 0xffdbad38 : 0xffebb611, 0xffebd25a);
		else if (i == gw->tabs_focus)
			nsfb_plot_rectangle_fill(surface, &tile, 0xffffedcf);
		nsfb_plot_rectangle_fill(surface, &line, 0xffababab);
		if (tab->throbber_index >= 0) {
			/* Eight perimeter cells follow the browser loading timer. */
			static const int phase[9] = {0,1,2,7,-1,3,6,5,4};
			for (int k = 0; k < 9; k++) {
				int age = (tab->throbber_index - phase[k] + 8) % 8;
				int level = phase[k] < 0 ? 148 : 248 - 26 * age;
				nsfb_bbox_t cell = {x + 7 + k % 3 * 6, cy - 8 + k / 3 * 6,
						x + 11 + k % 3 * 6, cy - 4 + k / 3 * 6};
				nsfb_plot_rectangle_fill(surface, &cell,
						0xff000000u | (level << 16) | (level * 4 / 5 << 8) | level / 3);
			}
		} else {
			fb_preview_badge(surface, x + 15, cy);
		}
		fb_spaced_label(surface, &bounds, text.x0, y, text.x1, y + row, 14,
				tab == gw || pressed ? FB_COLOUR_WHITE : FB_3DS_MENU_TEXT,
				title, false);
		{
			struct rect close = { close_x + 1, y + 1, right - 1, tile.y1 - 1 };
			bool close_pressed = i == gw->tabs_pressed && gw->tabs_pressed_close;

			nsfb_plot_set_clip(surface, &bounds);
			if (close_pressed) {
				nsfb_bbox_t pressed = { close.x0, y + 1, right - 1, tile.y1 - 1 };
				nsfb_plot_rectangle_fill(surface, &pressed, FB_3DS_ACCENT_LIGHT);
			}
			fb_controls_text(&close, close_x + 8, cy + 6, 19,
					close_pressed ? FB_3DS_MENU_TEXT :
					(count == 1 ? 0xffcdcdcd : 0xffababab), "\xc3\x97");
		}
	}
	nsfb_plot_set_clip(surface, NULL);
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
	int columns = FB_TAB_COLUMNS(count);
	int row = FB_TAB_ROW(count);
	int tile_width = FB_TAB_LIST_WIDTH / columns;
	int column = cbi->x / tile_width;
	int index = columns * (cbi->y / row) + column;
	bool close = cbi->x % tile_width >= tile_width - FB_TAB_CLOSE_WIDTH;
	bool inside = cbi->x >= 0 && cbi->y >= 0 && column < columns &&
			index < count && (!close || count > 1);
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
fb_tabs_add_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t box;
	bool down = fbtk->u.root.pressed == widget;
	const char *label = fbtk_get_text(widget);
	fbtk_get_bbox(widget, &box);
	int x = box.x0, y = box.y0, w = box.x1 - x, h = box.y1 - y;
	nsfb_claim(surface, &box);
	nsfb_plot_set_clip(surface, &box);
	nsfb_plot_rectangle_fill(surface, &box, 0xfff5f5f5);
	if (!down) {
		fb_fill_round_rect(surface, x, y + 3, w, h - 3, 13, 0xffd1d1d1);
		fb_fill_round_rect(surface, x, y + 2, w, h - 3, 13, 0xffb8b8b8);
	}
	fb_fill_round_rect(surface, x, y + down, w, h - 2, 14, 0xff777777);
	fb_fill_round_rect(surface, x + 1, y + 1 + down, w - 2, h - 4, 13,
			down ? 0xffbcbcbc : 0xffffffff);
	fbtk_plot_rounded_gradient(surface, x + 1, y + 3 + down, w - 2, h - 7, 12,
			down ? 0xffc8c8c8 : 0xffe9e9e9, 0xffe4e4e4);
	if (!strcmp(label, "+")) {
		int cx = x + w / 2, cy = y + h / 2 + down - 2;
		fb_fill_round_rect(surface, cx - 6, cy - 1, 13, 3, 1, FB_3DS_MENU_TEXT);
		fb_fill_round_rect(surface, cx - 1, cy - 6, 3, 13, 1, FB_3DS_MENU_TEXT);
	} else {
		fb_spaced_label(surface, &box, x, y, x + w, y + h, 11,
				FB_3DS_MENU_TEXT, label, true);
	}
	nsfb_plot_set_clip(surface, NULL);
	nsfb_update(surface, &box);
	return 0;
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
		fbtk_set_text(gw->tabs_add, "Could not add tab");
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
	fb_popup_motion(gw, true, false);
	fb_tabs_show(gw, false);
	return 1;
}

static void
create_3ds_tabs(struct gui_window *gw)
{
	fbtk_widget_t *panel;

	gw->tabs_panel = fbtk_create_window(gw->window, FB_3DS_TOUCH_X,
			FB_3DS_SCREEN_HEIGHT, FB_3DS_TOUCH_WIDTH,
			FB_3DS_TOOLBAR_Y - FB_3DS_SCREEN_HEIGHT, 0);
	fbtk_set_handler(gw->tabs_panel, FBTK_CBT_CLICK, fb_tabs_dismiss_click, gw);

	panel = fbtk_create_window(gw->tabs_panel, 0, 0, FB_TAB_POPUP_WIDTH,
			FB_3DS_TOOLBAR_Y - FB_3DS_SCREEN_HEIGHT, FB_3DS_PANEL_BG);
	gw->tabs_popup = panel;
	fbtk_set_handler(panel, FBTK_CBT_REDRAW, fb_3ds_menu_redraw, NULL);
	fbtk_set_mapping(panel, true);
	gw->tabs_list = fbtk_create_user(panel, 10, FB_TAB_HEADER_HEIGHT,
			FB_TAB_LIST_WIDTH, 1, NULL);
	fbtk_set_handler(gw->tabs_list, FBTK_CBT_REDRAW, fb_tabs_redraw, gw);
	fbtk_set_handler(gw->tabs_list, FBTK_CBT_CLICK, fb_tabs_list_click, gw);
	fbtk_set_handler(gw->tabs_list, FBTK_CBT_POINTERLEAVE, fb_tabs_list_leave, gw);
	fbtk_set_handler(gw->tabs_list, FBTK_CBT_POINTERMOVE, fb_tabs_list_move, gw);
	gw->tabs_add = fbtk_create_text_button(panel, 96,
			FB_TAB_HEADER_HEIGHT, 124, 28, FB_3DS_CONTROL_SHADE,
			FB_3DS_MENU_TEXT, fb_tabs_add_click, gw);
	fbtk_set_handler(gw->tabs_add, FBTK_CBT_REDRAW, fb_tabs_add_redraw, gw);
	fbtk_set_mapping(gw->tabs_panel, false);
}

/* Find on page ------------------------------------------------------- */

static void
fb_find_status(bool found, void *p)
{
	struct gui_window *gw = p;

	if (gw->find_status != NULL)
		fbtk_set_text(gw->find_status, found ? "Found" : "None");
}

static void
fb_find_hourglass(bool active, void *p)
{
	(void)active;
	(void)p;
}

static void
fb_find_add_recent(const char *string, void *p)
{
	(void)string;
	(void)p;
}

static void
fb_find_forward_state(bool active, void *p)
{
	struct gui_window *gw = p;

	if (gw->find_next != NULL)
		fbtk_set_mapping(gw->find_next, active);
}

static void
fb_find_back_state(bool active, void *p)
{
	struct gui_window *gw = p;

	if (gw->find_prev != NULL)
		fbtk_set_mapping(gw->find_prev, active);
}

static struct gui_search_table fb_search_table = {
	.status = fb_find_status,
	.hourglass = fb_find_hourglass,
	.add_recent = fb_find_add_recent,
	.forward_state = fb_find_forward_state,
	.back_state = fb_find_back_state,
};

static void
fb_find_run(struct gui_window *gw, search_flags_t flags)
{
	const char *text;

	if (gw->find_field == NULL)
		return;
	text = fbtk_get_text(gw->find_field);
	if (text == NULL || text[0] == '\0') {
		browser_window_search_clear(gw->bw);
		return;
	}
	browser_window_search(gw->bw, gw, flags, text);
	/* Search can scroll before the keyboard's former area is repainted. */
	fb_browser_force_redraw(gw);
}

static int
fb_find_enter(void *pw, char *text)
{
	struct gui_window *gw = pw;

	(void)text;
	unmap_osk();
	fb_find_run(gw, SEARCH_FLAG_FORWARDS);
	return 0;
}

static int
fb_find_prev_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	(void)widget;
	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;
	fb_find_run(gw, SEARCH_FLAG_BACKWARDS);
	return 1;
}

static int
fb_find_next_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	(void)widget;
	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;
	fb_find_run(gw, SEARCH_FLAG_FORWARDS);
	return 1;
}

static int
fb_find_close_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	(void)widget;
	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;
	fb_find_show(gw, false);
	return 1;
}

static void
fb_find_show(struct gui_window *gw, bool show)
{
	if (gw->find_bar == NULL)
		return;
	fb_context_close(gw);
	fbtk_set_mapping(gw->find_bar, show);
	fb_3ds_update_toolbar(gw);
	fbtk_request_redraw(gw->find_bar);
	if (show) {
		/* The core hides Prev/Next when a search has no target;
		 * restore both whenever the bar is opened again. */
		if (gw->find_prev != NULL)
			fbtk_set_mapping(gw->find_prev, true);
		if (gw->find_next != NULL)
			fbtk_set_mapping(gw->find_next, true);
		if (gw->find_field != NULL)
			fbtk_set_focus(gw->find_field);
	}
	if (!show)
		browser_window_search_clear(gw->bw);
}

static void
create_3ds_find(struct gui_window *gw)
{
	fbtk_widget_t *bar, *widget;

	/* Find replaces the toolbar while a search is active. */
	bar = fbtk_create_window(gw->window, FB_3DS_TOUCH_X,
			FB_3DS_TOOLBAR_Y, FB_3DS_TOUCH_WIDTH,
			FB_3DS_TOOLBAR_HEIGHT, FB_3DS_TOOLBAR_BG);
	gw->find_bar = bar;
	fbtk_create_fill(bar, 0, 0, FB_3DS_TOUCH_WIDTH, 1, FB_3DS_CHROME_EDGE);
	gw->find_field = fbtk_create_writable_text(bar, 4, 3, 124, 22,
			FB_COLOUR_WHITE, FB_3DS_MENU_TEXT, true,
			fb_find_enter, gw);
	fbtk_set_text_hint(gw->find_field, "Find on page");
	gw->find_status = fbtk_create_text(bar, 132, 6, 46, 16,
			FB_3DS_TOOLBAR_BG, FB_3DS_ICON_INK, false);
	gw->find_prev = fbtk_create_text_button(bar, 180, 3, 40, 22,
			FB_3DS_BUTTON_BG, FB_3DS_MENU_TEXT, fb_find_prev_click, gw);
	fbtk_set_text(gw->find_prev, "Prev");
	gw->find_next = fbtk_create_text_button(bar, 222, 3, 40, 22,
			FB_3DS_BUTTON_BG, FB_3DS_MENU_TEXT, fb_find_next_click, gw);
	fbtk_set_text(gw->find_next, "Next");
	widget = fbtk_create_text_button(bar, 264, 3, 52, 22,
			FB_3DS_BUTTON_BG, FB_3DS_MENU_TEXT, fb_find_close_click, gw);
	fbtk_set_text(widget, "Close");
	fbtk_set_mapping(bar, false);
}

static int
fb_find_button_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	(void)widget;
	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;
	fb_menu_show(gw, false);
	fb_find_show(gw, true);
	return 1;
}

/* Downloads ---------------------------------------------------------- */

#define FB_DOWNLOAD_DIR "sdmc:/.netsurf/downloads"

enum fb_download_state {
	FB_DOWNLOAD_WORKING,
	FB_DOWNLOAD_DONE,
	FB_DOWNLOAD_CANCELLED,
	FB_DOWNLOAD_ERROR
};

struct gui_download_window {
	struct gui_window *gw;
	download_context *ctx;
	FILE *file;
	char path[640];
	char name[256];
	unsigned long long total;
	unsigned long long received;
	unsigned long long shown;
	enum fb_download_state state;
};

static void fb_download_error(struct gui_download_window *dw, const char *error_msg);

static void
fb_download_cancel(struct gui_download_window *dw)
{
	if (dw->state != FB_DOWNLOAD_WORKING)
		return;

	download_context_abort(dw->ctx);
	download_context_destroy(dw->ctx);
	dw->ctx = NULL;
	fclose(dw->file);
	dw->file = NULL;
	remove(dw->path);
	dw->state = FB_DOWNLOAD_CANCELLED;
}

static void
fb_download_dispose(struct gui_window *gw)
{
	if (gw->download == NULL)
		return;
	fb_download_cancel(gw->download);
	free(gw->download);
	gw->download = NULL;
}

static void
fb_download_sanitize(const char *in, char *out, size_t len)
{
	const char *base = strrchr(in, '/');
	size_t i;

	base = (base != NULL) ? base + 1 : in;
	for (i = 0; base[i] != '\0' && i + 1 < len; i++) {
		char c = base[i];

		if ((unsigned char)c < 32 || strchr("\\/:*?\"<>|", c) != NULL)
			c = '_';
		out[i] = c;
	}
	out[i] = '\0';
	if (out[0] == '\0')
		snprintf(out, len, "download.bin");
}

static void
fb_download_update(struct gui_download_window *dw)
{
	char text[72];

	if (dw->gw == NULL || dw->gw->download_status == NULL)
		return;
	if (dw->total > 0) {
		snprintf(text, sizeof(text), "%llu / %llu bytes",
				dw->received, dw->total);
	} else {
		snprintf(text, sizeof(text), "%llu bytes", dw->received);
	}
	fbtk_set_text(dw->gw->download_status, text);
}

static struct gui_download_window *
fb_download_create(download_context *ctx, struct gui_window *parent)
{
	struct gui_download_window *dw;
	const char *filename;
	char safe[240];
	int i;

	if (parent == NULL)
		return NULL;
	if (parent->download != NULL && parent->download->state == FB_DOWNLOAD_WORKING)
		return NULL;
	filename = download_context_get_filename(ctx);
	fb_download_sanitize(filename != NULL ? filename : "download.bin",
			safe, sizeof(safe));
	mkdir("sdmc:/.netsurf", 0777);
	mkdir(FB_DOWNLOAD_DIR, 0777);

	dw = calloc(1, sizeof(*dw));
	if (dw == NULL)
		return NULL;
	dw->gw = parent;
	dw->ctx = ctx;
	dw->total = download_context_get_total_length(ctx);
	for (i = 0; i < 1000; i++) {
		int fd;

		if (i == 0) {
			snprintf(dw->path, sizeof(dw->path), "%s/%s", FB_DOWNLOAD_DIR, safe);
		} else {
			snprintf(dw->path, sizeof(dw->path), "%s/%s.%d", FB_DOWNLOAD_DIR, safe, i);
		}
		/* libctru may report EACCES for an occupied SD path. */
		if (access(dw->path, F_OK) == 0)
			continue;
		fd = open(dw->path, O_WRONLY | O_CREAT | O_EXCL, 0666);
		if (fd >= 0) {
			dw->file = fdopen(fd, "wb");
			if (dw->file == NULL) {
				close(fd);
				remove(dw->path);
			}
			break;
		}
		if (errno != EEXIST)
			break;
	}
	if (dw->file == NULL) {
		free(dw);
		return NULL;
	}
	snprintf(dw->name, sizeof(dw->name), "%s", strrchr(dw->path, '/') + 1);
	fb_download_dispose(parent);
	parent->download = dw;
	if (parent->download_panel != NULL) {
		fb_3ds_show_panel(parent, parent->download_panel, true);
		fbtk_set_text(parent->download_name, dw->name);
		if (parent->download_cancel != NULL)
			fbtk_set_text(parent->download_cancel, "Cancel");
		fbtk_request_redraw(parent->download_panel);
	}
	fb_download_update(dw);
	return dw;
}

static nserror
fb_download_data(struct gui_download_window *dw, const char *data,
		unsigned int size)
{
	if (dw == NULL || dw->file == NULL ||
	    dw->state != FB_DOWNLOAD_WORKING) {
		return NSERROR_OK;
	}
	if (fwrite(data, 1, size, dw->file) != (size_t)size) {
		download_context_abort(dw->ctx);
		fb_download_error(dw, "Could not write to the SD card.");
		return NSERROR_OK;
	}
	dw->received += size;
	if (dw->received - dw->shown >= 8192) {
		dw->shown = dw->received;
		fb_download_update(dw);
	}
	return NSERROR_OK;
}

static void
fb_download_error(struct gui_download_window *dw, const char *error_msg)
{
	if (dw == NULL)
		return;
	if (dw->file != NULL) {
		fclose(dw->file);
		dw->file = NULL;
	}
	if (dw->state == FB_DOWNLOAD_WORKING) {
		remove(dw->path);
		dw->state = FB_DOWNLOAD_ERROR;
		if (dw->gw != NULL && dw->gw->download_status != NULL)
			fbtk_set_text(dw->gw->download_status,
					error_msg != NULL ? error_msg : "Download failed.");
		if (dw->gw != NULL && dw->gw->download_cancel != NULL)
			fbtk_set_text(dw->gw->download_cancel, "Close");
	}
	if (dw->ctx != NULL) {
		download_context_destroy(dw->ctx);
		dw->ctx = NULL;
	}
}

static void
fb_download_done(struct gui_download_window *dw)
{
	char text[96];
	int close_status = 0;

	if (dw == NULL)
		return;
	if (dw->file != NULL) {
		close_status = fclose(dw->file);
		dw->file = NULL;
	}
	if (close_status != 0) {
		fb_download_error(dw, "Could not finish writing to the SD card.");
		return;
	}
	if (dw->state == FB_DOWNLOAD_WORKING) {
		dw->state = FB_DOWNLOAD_DONE;
		snprintf(text, sizeof(text), "Saved %llu bytes", dw->received);
		if (dw->gw != NULL && dw->gw->download_status != NULL)
			fbtk_set_text(dw->gw->download_status, text);
		if (dw->gw != NULL && dw->gw->download_cancel != NULL)
			fbtk_set_text(dw->gw->download_cancel, "Close");
	}
	if (dw->ctx != NULL) {
		download_context_destroy(dw->ctx);
		dw->ctx = NULL;
	}
}

static int
fb_download_cancel_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	struct gui_download_window *dw = gw->download;

	(void)widget;
	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;
	if (dw != NULL && dw->state == FB_DOWNLOAD_WORKING) {
		fb_download_cancel(dw);
		if (gw->download_status != NULL)
			fbtk_set_text(gw->download_status, "Download cancelled.");
		if (gw->download_cancel != NULL)
			fbtk_set_text(gw->download_cancel, "Close");
		return 1;
	}
	fb_download_dispose(gw);
	if (gw->download_panel != NULL)
		fb_3ds_show_panel(gw, gw->download_panel, false);
	return 1;
}

static struct gui_download_table fb_download_table = {
	.create = fb_download_create,
	.data = fb_download_data,
	.error = fb_download_error,
	.done = fb_download_done,
};

static void
create_3ds_download(struct gui_window *gw)
{
	fbtk_widget_t *panel, *widget;

	panel = fbtk_create_window(gw->window, FB_3DS_TOUCH_X,
			FB_3DS_SCREEN_HEIGHT, FB_3DS_TOUCH_WIDTH,
			FB_3DS_SCREEN_HEIGHT, FB_3DS_MENU_BG);
	gw->download_panel = panel;
	fbtk_create_fill(panel, 0, 0, FB_3DS_TOUCH_WIDTH, 36,
			FB_3DS_MENU_HEADER);
	widget = fbtk_create_text(panel, 8, 4, 240, 28,
			FB_3DS_MENU_HEADER, FB_3DS_MENU_TEXT, false);
	fbtk_set_text(widget, "Download");
	gw->download_name = fbtk_create_text(panel, 12, 56, 296, 24,
			FB_3DS_MENU_BG, FB_3DS_MENU_TEXT, false);
	gw->download_status = fbtk_create_text(panel, 12, 85, 296, 22,
			FB_3DS_MENU_BG, FB_3DS_MENU_TEXT, false);
	gw->download_cancel = fbtk_create_text_button(panel, 12, 130, 112, 25,
			FB_3DS_MENU_BUTTON, FB_3DS_MENU_TEXT,
			fb_download_cancel_click, gw);
	fbtk_set_text(gw->download_cancel, "Cancel");
	fbtk_set_mapping(panel, false);
}

static int
fb_context_copy_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	(void)widget;
	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;
	if (gw->context_selection == NULL) {
		fbtk_set_text(gw->context_status, "No selection");
		return 1;
	}
	framebuffer_clipboard_table->set(gw->context_selection,
			strlen(gw->context_selection), NULL, 0);
	fbtk_set_text(gw->context_status, "Copied to clipboard");
	return 1;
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
	gw->context_action = fbtk_create_text_button(panel, 48, 91, 224, 40,
			FB_3DS_MENU_BUTTON, FB_3DS_MENU_TEXT, fb_context_action_click, gw);
	back = fbtk_create_text_button(panel, 48, 137, 224, 40,
			FB_3DS_MENU_BUTTON, FB_3DS_MENU_TEXT, fb_context_copy_click, gw);
	fbtk_set_text(back, "Copy selection");
	back = fbtk_create_text_button(panel, 48, 183, 224, 40,
			FB_3DS_MENU_BUTTON, FB_3DS_MENU_TEXT, fb_find_button_click, gw);
	fbtk_set_text(back, "Find on page");
	fbtk_set_mapping(panel, false);
}

static float
fb_3ds_fit_scale(struct gui_window *gw)
{
	int layout_width = gw->layout_width > 0 ? gw->layout_width :
			FB_3DS_TOP_WIDTH;

	return min(1.0f, (float)FB_3DS_TOUCH_WIDTH / layout_width);
}

/* Use the same stops in both directions. A wide document can also
 * have an intermediate fit-to-width stop, including below 25%. */
static float
fb_3ds_zoom_step(struct gui_window *gw, float current, int direction)
{
	static const float stops[] = { 0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f };
	float fit = max(0.2f, fb_3ds_fit_scale(gw));
	float next = current;
	for (size_t i = 0; i <= sizeof(stops) / sizeof(stops[0]); i++) {
		float step = i == sizeof(stops) / sizeof(stops[0]) ? fit : stops[i];
		if ((step - current) * direction > 0.001f &&
		    (next == current || (next - step) * direction > 0))
			next = step;
	}
	return next;
}

static void
fb_3ds_update_zoom_buttons(struct gui_window *gw)
{
	float scale = browser_window_get_scale(gw->bw);
	bool has_page = !gw->start_page_shown && !gw->viewport_zoom_locked &&
			browser_window_get_content(gw->bw) != NULL;

	fbtk_set_bitmap(gw->zoom_out, fb_3ds_chrome_icon(FB_ICON_ZOOM_OUT,
			has_page && fb_3ds_zoom_step(gw, scale, -1) < scale));
	fbtk_set_bitmap(gw->zoom_in, fb_3ds_chrome_icon(FB_ICON_ZOOM_IN,
			has_page && fb_3ds_zoom_step(gw, scale, 1) > scale));
}

static bool
fb_3ds_zoom_at(struct gui_window *gw, float target, int x, int y)
{
	struct browser_widget_s *browser = fbtk_get_userpw(gw->browser);
	float current = browser_window_get_scale(gw->bw);

	if (gw->start_page_shown || gw->viewport_zoom_locked || fabsf(target - current) < 0.001f ||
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
	float current = browser_window_get_scale(gw->bw);
	float target = gw->page_default_scale > 0 ? gw->page_default_scale : 1.0f;
	/* Toolbar zoom keeps the centre of the visible touch area fixed,
	 * even when a drag has moved part of the document to the upper screen. */
	int centre_y = (FB_3DS_SCREEN_HEIGHT + fb_3ds_visible_page_bottom(gw)) / 2
			- fbtk_get_absy(gw->browser);

	gw->last_tap_time = 0;
	if (direction != 0)
		target = fb_3ds_zoom_step(gw, current, direction);
	fb_3ds_zoom_at(gw, target, fbtk_get_width(gw->browser) / 2,
			centre_y);
}

static bool
fb_3ds_double_tap(struct gui_window *gw, int x, int y, int doc_x, int doc_y,
		uint64_t time, bool *on_link)
{
	struct browser_window_features hit;
	/* Original double tap: 20 frame (~333 ms) window, at least 7 frames
	 * (~117 ms) apart, within 32 px of the first tap. */
	bool repeated = gw->last_tap_time != 0 &&
			time - gw->last_tap_time <= 333 &&
			time - gw->last_tap_time >= 117 &&
			abs(x - gw->last_tap_x) <= 32 &&
			abs(y - gw->last_tap_y) <= 32;
	float fit, detail, current;

	if (on_link != NULL)
		*on_link = false;
	if (browser_window_get_features(gw->bw, doc_x, doc_y, &hit) != NSERROR_OK ||
	    hit.link != NULL || hit.object != NULL || hit.form_features != CTX_FORM_NONE) {
		if (on_link != NULL && hit.link != NULL)
			*on_link = true;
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
fb_3ds_parse_viewport_width(const char *value, bool *locked)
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

		if (locked && name_end - name == 13 &&
		    strncasecmp(name, "user-scalable", 13) == 0) {
			*locked = (value - param == 1 && *param == '0') ||
					(value - param == 2 && strncasecmp(param, "no", 2) == 0);
		} else if (name_end - name == 5 && strncasecmp(name, "width", 5) == 0) {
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
fb_3ds_layout_width(struct gui_window *gw, struct hlcache_handle *content,
		bool *bottom_first)
{
	dom_document *document;
	dom_nodelist *meta = NULL;
	dom_string *tag;
	const char *url;
	uint32_t count = 0, i;
	int width = 0;

	if (bottom_first != NULL) {
		*bottom_first = false;
		gw->viewport_zoom_locked = gw->network_error;
	}
	if (gw->text_wrap && bottom_first == NULL)
		return FB_3DS_TOUCH_WIDTH;
	if (content == NULL || content_get_type(content) != CONTENT_HTML)
		return gw->text_wrap ? FB_3DS_TOUCH_WIDTH : FB_3DS_TOP_WIDTH;
	url = nsurl_access(hlcache_handle_get_url(content));
	/* Internal HTML includes interactive recovery and login forms. */
	if (strncmp(url, "about:", 6) == 0) {
		if (bottom_first != NULL)
			*bottom_first = true;
		return FB_3DS_TOUCH_WIDTH;
	}
	if (strncmp(url, "file:", 5) == 0 ||
	    strncmp(url, "resource:", 9) == 0)
		return gw->text_wrap ? FB_3DS_TOUCH_WIDTH : FB_3DS_TOP_WIDTH;
	if (!user_agent_is_mobile())
		return gw->text_wrap ? FB_3DS_TOUCH_WIDTH : FB_3DS_DESKTOP_WIDTH;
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
				width = fb_3ds_parse_viewport_width(dom_string_data(value),
						bottom_first ? &gw->viewport_zoom_locked : NULL);
		}
		dom_string_unref(value);
		dom_string_unref(name);
		dom_node_unref(node);
	}
	dom_nodelist_unref(meta);
	if (width != 0) {
		if (bottom_first != NULL)
			*bottom_first = width <= FB_3DS_TOUCH_WIDTH;
		return gw->text_wrap ? FB_3DS_TOUCH_WIDTH : width;
	}
	/* Pages without a viewport declaration (Wikipedia's portal is one)
	 * use a desktop width by default. In mobile mode lay them out at the
	 * touch width so their text and links stay readable and tappable. */
	return FB_3DS_TOUCH_WIDTH;
}

static void
fb_3ds_refresh_layout(struct gui_window *gw, bool reset_zoom)
{
	struct hlcache_handle *content = browser_window_get_content(gw->bw);
	struct browser_widget_s *bwidget = fbtk_get_userpw(gw->browser);
	bool bottom_first;
	int layout_width = fb_3ds_layout_width(gw, content, &bottom_first);
	int origin = bottom_first ? FB_3DS_SCREEN_HEIGHT - FB_3DS_STATUS_HEIGHT : 0;
	int width = FB_3DS_TOP_WIDTH;
	float base = min(1.0f, (float)FB_3DS_TOUCH_WIDTH / layout_width);
	float previous = gw->page_default_scale;

	gw->layout_width = layout_width;
	gw->layout_content = content;
	gw->page_default_scale = base;
	/* A page authored for the touch screen starts below the top preview.
	 * Its normal document coordinates still drive scroll and touch input. */
	if (bwidget->origin_y != origin) {
		bwidget->origin_y = origin;
		fbtk_request_redraw(gw->window);
	}
	/* Touch-sized pages can put controls against the right edge. */
	fb_3ds_update_scroll_arrows(gw);
	if (fbtk_get_width(gw->browser) != width) {
		resize_browser_widget(gw, 0, FB_3DS_STATUS_HEIGHT,
				width, FB_3DS_PAGE_HEIGHT);
		fbtk_request_redraw(gw->window);
	}
	if (reset_zoom || fabsf(base - previous) >= 0.001f) {
		gw->zoom_scroll_pending = false;
		browser_window_set_scale(gw->bw, base, true);
	}
	fb_3ds_update_zoom_buttons(gw);
	fb_page_top_update(gw);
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
		*width = fb_3ds_layout_width(gw, content, NULL);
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

static int
fb_3ds_backing_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	nsfb_t *nsfb = fbtk_get_nsfb(widget);
	nsfb_bbox_t bbox;

	fbtk_get_bbox(widget, &bbox);
	nsfb_claim(nsfb, &bbox);
	nsfb_plot_rectangle_fill(nsfb, &bbox, widget->bg);
	nsfb_update(nsfb, &bbox);

	/* The backing fill cleared the screen to white; ensure the upcoming
	 * browser redraw repaints the whole viewport instead of a stale partial
	 * dirty box or a blit copy from the freshly wiped surface. */
	if (gw != NULL && gw->browser != NULL) {
		struct browser_widget_s *bwidget = fbtk_get_userpw(gw->browser);
		if (bwidget != NULL) {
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
		}
		if (gw->browser->mapped) {
			gw->browser->redraw.needed = true;
			gw->browser->redraw.x = 0;
			gw->browser->redraw.y = 0;
			gw->browser->redraw.width = gw->browser->width;
			gw->browser->redraw.height = gw->browser->height;
		}
	}
	return 0;
}

static void
create_3ds_browser_window(struct gui_window *gw, int furniture_width)
{
	fbtk_widget_t *dummy;
	fbtk_widget_t *backing;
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
	backing = fbtk_create_fill(gw->window, 0, FB_3DS_STATUS_HEIGHT,
			FB_3DS_TOP_WIDTH,
			FB_3DS_SCREEN_HEIGHT - FB_3DS_STATUS_HEIGHT,
			FB_COLOUR_WHITE);
	fbtk_set_handler(backing, FBTK_CBT_REDRAW, fb_3ds_backing_redraw, gw);
	backing = fbtk_create_fill(gw->window, 0, FB_3DS_SCREEN_HEIGHT,
			FB_3DS_TOP_WIDTH, FB_3DS_SCREEN_HEIGHT, FB_COLOUR_WHITE);
	fbtk_set_handler(backing, FBTK_CBT_REDRAW, fb_3ds_backing_redraw, gw);
	/* Continue the same page on the touch screen, above the toolbar. */
	create_browser_widget_at(gw, 0, FB_3DS_STATUS_HEIGHT,
			FB_3DS_TOP_WIDTH, FB_3DS_PAGE_HEIGHT);
	create_3ds_status_strip(gw);
	create_3ds_url_bar(gw);
	gw->url_slide = fbtk_create_user(gw->window, FB_3DS_TOUCH_X,
			FB_3DS_URLBAR_Y, FB_3DS_TOUCH_WIDTH, FB_3DS_URLBAR_HEIGHT, NULL);
	fbtk_set_handler(gw->url_slide, FBTK_CBT_REDRAW, fb_url_slide_redraw, gw);
	fbtk_set_mapping(gw->url_slide, false);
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
	gw->minimap = fbtk_create_user(gw->window, FB_3DS_TOP_WIDTH - 33,
			FB_3DS_STATUS_HEIGHT + 3, 30,
			FB_3DS_SCREEN_HEIGHT - FB_3DS_STATUS_HEIGHT - 6, NULL);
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
	create_3ds_find(gw);
	create_3ds_download(gw);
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
	if (gw->find_bar != NULL)
		fbtk_set_pos_and_size(gw->find_bar, FB_3DS_TOUCH_X,
				FB_3DS_TOOLBAR_Y, FB_3DS_TOUCH_WIDTH,
				FB_3DS_TOOLBAR_HEIGHT);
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

#ifdef __3DS__
	/* The framebuffer OSK is not enabled on 3DS (the system keyboard is
	 * used instead), so keep the corner inert rather than letting a dead
	 * button swallow taps meant for the page. */
	widget = fbtk_create_fill(gw->window,
				  fbtk_get_width(gw->window) - furniture_width,
				  fbtk_get_height(gw->window) - furniture_width,
				  furniture_width,
				  furniture_width,
				  FB_FRAME_COLOUR);
	fbtk_set_handler(widget, FBTK_CBT_POINTERENTER, set_ptr_default_move, NULL);
#else
	if (nsoption_bool(fb_osk) == true) {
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
#endif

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
	fb_3ds_clock_tick(gw);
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
	if (fb_error_owner == gw) {
		fb_error_owner = NULL;
		fb_error_panel = fb_error_title = NULL;
		memset(fb_error_detail, 0, sizeof(fb_error_detail));
	}
	if (page_rows.owner == gw)
		page_rows.owner = NULL;
	if (was_active && page_rows.data) {
		linearFree(page_rows.data);
		page_rows.data = NULL;
	}
	struct gui_window *replacement = gw->next != NULL ? gw->next : gw->prev;

	if (was_active)
		fb_active_window = NULL;
#endif
	gui_window_remove_from_window_list(gw);
	framebuffer_schedule(-1, throbber_advance, gw);
#ifdef __3DS__
	framebuffer_schedule(-1, fb_start_globe_tick, gw);
	if (tap_fx.owner == gw) {
		fb_tap_restore();
		tap_fx.owner = NULL;
	}
	if (motion.owner == gw)
		fb_motion_end();
	framebuffer_schedule(-1, fb_url_slide_tick, gw);
	free(gw->url_frames);
	free(gw->pending_page);
	framebuffer_schedule(-1, fb_3ds_clock_tick, gw);
	framebuffer_schedule(-1, fb_3ds_status_update, gw);
	framebuffer_schedule(-1, fb_history_hide, gw);
	framebuffer_schedule(-1, fb_bookmarks_hold, gw);
	fb_bookmark_fade_stop(gw);
	framebuffer_schedule(-1, fb_stylus_hold, gw);
	fb_favicon_release(gw);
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
	fb_download_dispose(gw);
#endif

#ifdef __3DS__
	fb_3ds_page_keyboard_close(gw);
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
#ifdef __3DS__
	if (page_rows.owner == g)
		page_rows.owner = NULL;
#endif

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
#ifdef __3DS__
	(void)g;
	(void)shape;
#else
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
#endif
}

static nserror
gui_window_set_url(struct gui_window *g, nsurl *url)
{
	const char *address = nsurl_access(url);

#ifdef __3DS__
	g->page_arrows = 0;
#endif
	g->link_selected = false;
	g->link_index = -1;
	struct browser_widget_s *bwidget = fbtk_get_userpw(g->browser);
	if (bwidget != NULL) {
		bwidget->scrolly = 0;
		bwidget->pany = 0;
	}
	fbtk_set_text(g->url, address);
	fb_3ds_url_display(g, address);
	fb_page_top_update(g);

	return NSERROR_OK;
}

/* Favicon delivered by the core (browser_window_favicon_callback).  The
 * hlcache handle is turned into the frontend bitmap and resampled to the
 * 16x16 tile used by the address row. */
static void
gui_window_set_icon(struct gui_window *gw, struct hlcache_handle *icon)
{
	struct bitmap *bitmap = NULL;

	if (icon != NULL)
		bitmap = content_get_bitmap(icon);
	fb_favicon_set(gw, bitmap);
	if (gw->url_bar != NULL)
		fbtk_request_redraw(gw->url_bar);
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
		if (fb_active_window && fb_active_window->tabs_panel->mapped)
			fbtk_request_redraw(fb_active_window->tabs_list);
		framebuffer_schedule(200, throbber_advance, g);
#else
		framebuffer_schedule(100, throbber_advance, g);
#endif
	}
}

static void
gui_window_start_throbber(struct gui_window *g)
{
	g->throbber_index = 0;
#ifdef __3DS__
	fb_video_page_clear(g);
	fbtk_request_redraw(g->loading_strip);
	if (fb_active_window && fb_active_window->tabs_panel->mapped)
		fbtk_request_redraw(fb_active_window->tabs_list);
	if (g->reload != NULL) {
		fbtk_set_bitmap(g->reload, fb_3ds_chrome_icon(FB_ICON_STOP, true));
	}
	framebuffer_schedule(200, throbber_advance, g);
#else
	framebuffer_schedule(100, throbber_advance, g);
#endif
}

static void
gui_window_stop_throbber(struct gui_window *gw)
{
#ifdef __3DS__
	if (gw->pending_page) {
		free(gw->pending_page);
		gw->pending_page = NULL;
		fbtk_request_redraw(gw->browser);
	}
#endif
	gw->throbber_index = -1;
	fbtk_set_bitmap(gw->throbber, &throbber0);

#ifdef __3DS__
	fbtk_request_redraw(gw->loading_strip);
	if (gw->reload != NULL) {
		fbtk_set_bitmap(gw->reload,
				fb_3ds_chrome_icon(FB_ICON_RELOAD, !gw->start_page_shown));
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
	case GW_EVENT_SUSPEND_CONTENT: {
		/* Render just the document, excluding menus, keyboard and chrome.
		 * The preview belongs to this tab and contains no live DOM pointers. */
		if (gw != fb_active_window || gw->start_page_shown || !gw->browser ||
		    gw->pending_page || fb_video_active()) break;
		struct browser_widget_s *b = fbtk_get_userpw(gw->browser);
		if (!b) break;
		nsfb_t *surface = fbtk_get_nsfb(gw->browser);
		nsfb_bbox_t saved, area = {FB_3DS_TOUCH_X, FB_3DS_SCREEN_HEIGHT,
				FB_3DS_TOUCH_X + FB_3DS_TOUCH_WIDTH, 2 * FB_3DS_SCREEN_HEIGHT};
		struct rect clip = {area.x0, area.y0, area.x1, area.y1};
		struct redraw_context ctx = {.interactive = true, .background_images = true,
				.plot = &fb_plotters};
		uint32_t *pixels = malloc(FB_3DS_TOUCH_WIDTH * FB_3DS_SCREEN_HEIGHT *
				sizeof(*pixels));
		if (!pixels) break;
		nsfb_plot_get_clip(surface, &saved);
		nsfb_claim(surface, &area);
		nsfb_plot_set_clip(surface, &area);
		nsfb_plot_rectangle_fill(surface, &area, 0xffffffff);
		browser_window_redraw(gw->bw,
				fbtk_get_absx(gw->browser) + fb_3ds_page_offset_x(gw) - b->scrollx,
				fbtk_get_absy(gw->browser) - b->scrolly + b->origin_y, &clip, &ctx);
		nsfb_plot_set_clip(surface, &area);
		if (nsfb_plot_readrect(surface, &area, pixels)) gw->pending_page = pixels;
		else free(pixels);
		nsfb_plot_set_clip(surface, &saved);
		nsfb_update(surface, &area);
		fbtk_request_redraw(gw->window);
		break;
	}
	case GW_EVENT_NEW_CONTENT:
		if (gw->pending_page) {
			free(gw->pending_page);
			gw->pending_page = NULL;
			fbtk_request_redraw(gw->window);
		}
		{
			nsurl *page = browser_window_access_url(gw->bw);
			gw->network_error = nsurl_compare(page, corestring_nsurl_about_query_timeout, NSURL_COMPLETE) ||
					nsurl_compare(page, corestring_nsurl_about_query_fetcherror, NSURL_COMPLETE);
			if (gw->network_error) {
				if (gw == fb_active_window) fb_ui_cue(CUE_ERROR, 1.0f);
				gw->toolbar_hidden = false;
				fb_minimap_show(gw);
				fb_3ds_url_display(gw, fbtk_get_text(gw->url));
			}
			fbtk_request_redraw(gw->window);
		}
		fb_3ds_page_keyboard_close(gw);
		gw->zoom_scroll_pending = false;
		gw->last_tap_time = 0;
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
	.set_icon = gui_window_set_icon,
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
/* Keep DMA buffers in linear memory. Leave the balance to the regular
 * heap for overlapping DOMs during navigation, CSS and decoded images. */
u32 __ctru_linear_heap_size = 10 * 1024 * 1024;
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
		.search = &fb_search_table,
		.download = &fb_download_table,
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

#ifdef __3DS__
	/* Parsing, selector matching and reflow run on the application CPU. */
	bool new3ds = false;
	if (R_SUCCEEDED(APT_CheckNew3DS(&new3ds)) && new3ds)
		osSetSpeedupEnable(true);

	/* The 3DS environment has no HOME variable, so every "~/.netsurf"
	 * path used by the core (cookies, history, options, ...) would fail
	 * to expand. Point HOME at the SD card root. */
	if (getenv("HOME") == NULL) {
		setenv("HOME", "sdmc:", 0);
	}
#endif

	Result rfsRes = romfsInit();

	respaths = fb_init_resource_path(NETSURF_FB_RESPATH":"NETSURF_FB_FONTPATH);


	/* initialise logging. Not fatal if it fails but not much we
	 * can do about it either.
	 */
	nslog_init(nslog_stream_configure, &argc, argv);
	if(rfsRes){
		NSLOG(netsurf,WARN,"ROMFS: %ld",(long)rfsRes);
	}

	/* user options setup */
	ret = nsoption_init(set_defaults, &nsoptions, &nsoptions_default);
	if (ret != NSERROR_OK) {
		die("Options failed to initialise");
	}
#ifdef __3DS__
	/* HOME is not set in the 3DS environment so the "~/.netsurf" entry
	 * of the resource path cannot be expanded. Read the user options
	 * directly from the SD card instead. */
	options = strdup("sdmc:/.netsurf/Choices");
#else
	options = filepath_find(respaths, "Choices");
#endif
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

	/* apply the logging filter from the user configuration so the log
	 * can be tuned at run time (e.g. from sdmc:/.netsurf/Choices) */
	(void) nslog_set_filter_by_options();

	/* message init */
	messages = filepath_find(respaths, "Messages");
        ret = messages_add_from_file(messages);
	free(messages);
	if (ret != NSERROR_OK) {
		fprintf(stderr, "Message translations failed to load\n");
	}

#ifdef __3DS__
	browser_set_dpi(FBTK_DPI);
#endif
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

#ifndef __3DS__
	framebuffer_set_cursor(&pointer_image);
#endif

	if (fb_font_init() == false)
		die("Unable to initialise the font system");

	fbtk = fbtk_init(nsfb);

	fbtk_enable_oskb(fbtk);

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
