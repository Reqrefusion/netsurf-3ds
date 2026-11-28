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
#include <limits.h>
#include <getopt.h>
#include <assert.h>
#include <string.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdio.h>
#include <sys/stat.h>
#include <time.h>
#include <nsutils/time.h>

#include <libnsfb.h>
#include <libnsfb_plot.h>
#include <libnsfb_event.h>

#include "utils/utils.h"
#include "utils/nsoption.h"
#include "utils/filepath.h"
#include "utils/log.h"
#include "utils/messages.h"
#include "utils/url.h"
#include "netsurf/browser_window.h"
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
#include "3ds.h"
#ifdef __3DS__
#include "fbtk/widget.h"
#endif


#define NSFB_TOOLBAR_DEFAULT_LAYOUT "blfsrutc"

#ifdef __3DS__
/* The real Internet Browser uses light grey panels with dark text,
 * dark slate icon tiles for Settings/Page Info/URL and a pale
 * toolbar across the bottom of the lower screen.
 */
#define FB_3DS_TOOLBAR_BG	0xFFEFEFEF
#define FB_3DS_BUTTON_BG	0xFFF7F7F7
#define FB_3DS_BUTTON_BORDER	0xFFB4B4B4
#define FB_3DS_MENU_BG		0xFFF7F7F7
#define FB_3DS_MENU_HEADER	0xFFE2E2E2
#define FB_3DS_MENU_TEXT	0xFF1C1C1C
#define FB_3DS_MENU_ROW		0xFFEDEDED
#define FB_3DS_MENU_BORDER	0xFF909090
#define FB_3DS_MENU_BUTTON	0xFFE5E5E5
#define FB_3DS_MENU_DARK	0xFF5D5D5D
#define FB_3DS_SHADOW		0xFFC8C8C8
#endif

fbtk_widget_t *fbtk;

static bool fb_complete = false;

#ifdef __3DS__
/* Some overlay widgets can miss the regular redraw when the lower
 * screen is refreshed in several partial passes. Force one complete
 * widget-tree redraw shortly after showing a panel.
 */
static void
fb_force_redraw(void *pw)
{
	nsfb_t *fb;
	nsfb_bbox_t clip;

	(void)pw;

	fb = framebuffer_get_surface();
	if (fb != NULL) {
		clip.x0 = 0;
		clip.y0 = 0;
		clip.x1 = fbtk_get_width(fbtk);
		clip.y1 = fbtk_get_height(fbtk);
		nsfb_plot_set_clip(fb, &clip);
	}
	fbtk_request_redraw(fbtk);
	fbtk_redraw(fbtk);
}

/* Draw one widget (and nothing else) using its absolute position. */
static void
fb_redraw_widget(fbtk_widget_t *widget)
{
	nsfb_t *fb;
	nsfb_bbox_t box;

	if ((widget == NULL) || (!widget->mapped)) {
		return;
	}
	fb = framebuffer_get_surface();
	if (fb == NULL) {
		return;
	}
	if (fbtk_get_bbox(widget, &box)) {
		nsfb_plot_set_clip(fb, &box);
		fbtk_post_callback(widget, FBTK_CBT_REDRAW);
	}
}

/* Draw an overlay window and all of its direct children in z order.
 * This bypasses the widget-tree redraw pass, which can drop the last
 * few children of a panel on the 3DS after a partial update.
 */
static void
fb_redraw_overlay(fbtk_widget_t *window)
{
	fbtk_widget_t *widget;
	fbtk_widget_t *list[256];
	int count = 0;
	int i;

	if (window == NULL) {
		return;
	}
	fb_redraw_widget(window);

	/* Collect children through the next chain; the prev chain can
	 * stop early at the end of a panel. Reverse the list to keep the
	 * original z order.
	 */
	for (widget = window->first_child;
	     (widget != NULL) && (count < 256);
	     widget = widget->next) {
		list[count++] = widget;
	}
	for (i = count - 1; i >= 0; i--) {
		fb_redraw_widget(list[i]);
	}

	/* fbtk only paints into the software surface. Push the whole
	 * panel to the SDL display so the last widgets are not lost.
	 */
	if (framebuffer_get_surface() != NULL) {
		nsfb_bbox_t box;
		box.x0 = 0;
		box.y0 = 0;
		box.x1 = fbtk_get_width(fbtk);
		box.y1 = fbtk_get_height(fbtk);
		nsfb_update(framebuffer_get_surface(), &box);
	}
}

static void
fb_redraw_overlay_later(void *pw)
{
	fb_redraw_overlay((fbtk_widget_t *)pw);
}
#endif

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
static int fb_bookmark_page;
static int fb_edit_index = -1;

static int fb_search_engine = 0; /* 0 Google, 1 Yahoo, 2 DuckDuckGo */
static const char *fb_search_names[] = { "Google", "Yahoo", "DuckDuckGo" };
static const char *fb_search_urls[] = {
	"https://www.google.com/search?q=",
	"https://search.yahoo.com/search?p=",
	"https://duckduckgo.com/?q="
};
#endif

static void fb_update_back_forward(struct gui_window *gw);
#ifdef __3DS__
static void fb_menu_show(struct gui_window *gw, bool show);
static void fb_settings_show(struct gui_window *gw, bool show);
static void fb_info_show(struct gui_window *gw, bool show);
static int fb_bookmark_click(fbtk_widget_t *widget, fbtk_callback_info *cbi);
static int fb_bookmark_delete_click(fbtk_widget_t *widget,
		fbtk_callback_info *cbi);
static int fb_bookmark_edit_click(fbtk_widget_t *widget,
		fbtk_callback_info *cbi);
static void fb_bookmarks_show(struct gui_window *gw, bool show);
static void fb_bookmark_edit_show(struct gui_window *gw, bool show);
#endif

/* private data for browser user widget */
struct browser_widget_s {
	struct browser_window *bw; /**< The browser window connected to this gui window */
	int scrollx, scrolly; /**< scroll offsets. */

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
		GUI_DRAG_SCROLL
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

	/* dont pan off the top */
	if ((bwidget->scrolly + bwidget->pany) < 0)
		bwidget->pany = -bwidget->scrolly;

	/* do not pan off the bottom of the content */
	if ((bwidget->scrolly + bwidget->pany) > (content_height - height))
		bwidget->pany = (content_height - height) - bwidget->scrolly;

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

	/* dont pan off the left */
	if ((bwidget->scrollx + bwidget->panx) < 0)
		bwidget->panx = - bwidget->scrollx;

	/* do not pan off the right of the content */
	if ((bwidget->scrollx + bwidget->panx) > (content_width - width))
		bwidget->panx = (content_width - width) - bwidget->scrollx;

	if (bwidget->panx == 0)
		return;

	bwidget->pan_required = true;

	fbtk_request_redraw(gw->browser);

	fbtk_set_scroll_position(gw->hscroll, bwidget->scrollx + bwidget->panx);
}

static void
fb_pan(fbtk_widget_t *widget,
       struct browser_widget_s *bwidget,
       struct browser_window *bw)
{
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
}

static void
fb_redraw(fbtk_widget_t *widget,
	  struct browser_widget_s *bwidget,
	  struct browser_window *bw)
{
	int x;
	int y;
	int caret_x, caret_y, caret_h;
	struct rect clip;
	struct redraw_context ctx = {
		.interactive = true,
		.background_images = true,
		.plot = &fb_plotters
	};
	nsfb_t *nsfb = fbtk_get_nsfb(widget);

	x = fbtk_get_absx(widget);
	y = fbtk_get_absy(widget);

	/* adjust clipping co-ordinates according to window location */
	bwidget->redraw_box.y0 += y;
	bwidget->redraw_box.y1 += y;
	bwidget->redraw_box.x0 += x;
	bwidget->redraw_box.x1 += x;

	nsfb_claim(nsfb, &bwidget->redraw_box);

	/* redraw bounding box is relative to window */
	clip.x0 = bwidget->redraw_box.x0;
	clip.y0 = bwidget->redraw_box.y0;
	clip.x1 = bwidget->redraw_box.x1;
	clip.y1 = bwidget->redraw_box.y1;

	browser_window_redraw(bw,
			x - bwidget->scrollx,
			y - bwidget->scrolly,
			&clip, &ctx);

	if (fbtk_get_caret(widget, &caret_x, &caret_y, &caret_h)) {
		/* This widget has caret, so render it */
		nsfb_bbox_t line;
		nsfb_plot_pen_t pen;

		line.x0 = x - bwidget->scrollx + caret_x;
		line.y0 = y - bwidget->scrolly + caret_y;
		line.x1 = x - bwidget->scrollx + caret_x;
		line.y1 = y - bwidget->scrolly + caret_y + caret_h;

		pen.stroke_type = NFSB_PLOT_OPTYPE_SOLID;
		pen.stroke_width = 1;
		pen.stroke_colour = 0xFF0000FF;

		nsfb_plot_line(nsfb, &line, &pen);
	}

	nsfb_update(fbtk_get_nsfb(widget), &bwidget->redraw_box);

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
	nsfb_bbox_t rect;


	if ((!gw->link_selected) || (bwidget == NULL) || (nsfb == NULL)) {
		return;
	}

	rect.x0 = gw->link_x - bwidget->scrollx - 2;
	rect.y0 = gw->link_y - bwidget->scrolly - 2;
	rect.x1 = gw->link_x + gw->link_w - bwidget->scrollx + 2;
	rect.y1 = gw->link_y + gw->link_h - bwidget->scrolly + 2;

	if ((rect.x1 < 0) || (rect.y1 < 0) ||
	    (rect.x0 > fbtk_get_width(widget)) ||
	    (rect.y0 > fbtk_get_height(widget))) {
		return;
	}

	{
		/* The page redraw may have left a bottom-screen clip.
		 * Reset it so the focus ring can be drawn on either screen.
		 */
		nsfb_plot_set_clip(nsfb, NULL);
	}

	{
		/* White halo around the blue 3DS-style focus ring. */
		nsfb_bbox_t outer = rect;

		outer.x0 -= 3;
		outer.y0 -= 3;
		outer.x1 += 3;
		outer.y1 += 3;
		fb_plot_round_rect(nsfb, &outer, 0xFFFFFFFF, 3);
		fb_plot_round_rect(nsfb, &rect, 0xFFFF6600, 2);
	}
	{
		nsfb_bbox_t full;

		full.x0 = 0;
		full.y0 = 0;
		full.x1 = fbtk_get_width(fbtk);
		full.y1 = fbtk_get_height(fbtk);
		nsfb_update(nsfb, &full);
	}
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
		fb_pan(widget, bwidget, gw->bw);
	}

	if (bwidget->redraw_required) {
		fb_redraw(widget, bwidget, gw->bw);
	} else {
		bwidget->redraw_box.x0 = 0;
		bwidget->redraw_box.y0 = 0;
		bwidget->redraw_box.x1 = fbtk_get_width(widget);
		bwidget->redraw_box.y1 = fbtk_get_height(widget);
		fb_redraw(widget, bwidget, gw->bw);
	}
	fb_link_draw(gw, widget);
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
	if (fewidth <= 0) {
#ifdef __3DS__
		/* The top screen is 400 pixels wide; render the page at
		 * its native width and centre the 320-pixel lower UI.
		 */
		fewidth = 400;
#else
		fewidth = 320;
#endif
	}
	feheight = nsoption_int(window_height);
	if (feheight <= 0) {
#ifdef __3DS__
		feheight = 480;
#else
		feheight = 240;
#endif
	}

	if ((nsoption_charp(homepage_url) != NULL) && 
	    (nsoption_charp(homepage_url)[0] != '\0')) {
		feurl = nsoption_charp(homepage_url);
	} else {
		feurl = NETSURF_HOMEPAGE;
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
	/* Set defaults for absent option strings */
	nsoption_setnull_charp(cookie_file, strdup("~/.netsurf/Cookies"));
	nsoption_setnull_charp(cookie_jar, strdup("~/.netsurf/Cookies"));

	if (nsoption_charp(cookie_file) == NULL ||
	    nsoption_charp(cookie_jar) == NULL) {
		NSLOG(netsurf, INFO, "Failed initialising cookie options");
		return NSERROR_BAD_PARAMETER;
	}

	/* set system colours for framebuffer ui */
	nsoption_set_colour(sys_colour_ActiveBorder, 0x00000000);
	nsoption_set_colour(sys_colour_ActiveCaption, 0x00ddddcc);
	nsoption_set_colour(sys_colour_AppWorkspace, 0x00eeeeee);
	nsoption_set_colour(sys_colour_Background, 0x00aa0000);
	nsoption_set_colour(sys_colour_ButtonFace, 0x00dddddd);
	nsoption_set_colour(sys_colour_ButtonHighlight, 0x00cccccc);
	nsoption_set_colour(sys_colour_ButtonShadow, 0x00bbbbbb);
	nsoption_set_colour(sys_colour_ButtonText, 0x00000000);
	nsoption_set_colour(sys_colour_CaptionText, 0x00000000);
	nsoption_set_colour(sys_colour_GrayText, 0x00777777);
	nsoption_set_colour(sys_colour_Highlight, 0x00ee0000);
	nsoption_set_colour(sys_colour_HighlightText, 0x00000000);
	nsoption_set_colour(sys_colour_InactiveBorder, 0x00000000);
	nsoption_set_colour(sys_colour_InactiveCaption, 0x00ffffff);
	nsoption_set_colour(sys_colour_InactiveCaptionText, 0x00cccccc);
	nsoption_set_colour(sys_colour_InfoBackground, 0x00aaaaaa);
	nsoption_set_colour(sys_colour_InfoText, 0x00000000);
	nsoption_set_colour(sys_colour_Menu, 0x00aaaaaa);
	nsoption_set_colour(sys_colour_MenuText, 0x00000000);
	nsoption_set_colour(sys_colour_Scrollbar, 0x00aaaaaa);
	nsoption_set_colour(sys_colour_ThreeDDarkShadow, 0x00555555);
	nsoption_set_colour(sys_colour_ThreeDFace, 0x00dddddd);
	nsoption_set_colour(sys_colour_ThreeDHighlight, 0x00aaaaaa);
	nsoption_set_colour(sys_colour_ThreeDLightShadow, 0x00999999);
	nsoption_set_colour(sys_colour_ThreeDShadow, 0x00777777);
	nsoption_set_colour(sys_colour_Window, 0x00aaaaaa);
	nsoption_set_colour(sys_colour_WindowFrame, 0x00000000);
	nsoption_set_colour(sys_colour_WindowText, 0x00000000);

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

		/* if redraws are pending do not wait for event,
		 * return immediately
		 */
		if (fbtk_get_redraw_pending(fbtk))
			timeout = 0;
	
		// timeout = min(timeout,20);
		timeout = 0;

		// printf("TIMEOUT: %d\n",timeout);

		if (fbtk_event(fbtk, &event, timeout)) {
			if ((event.type == NSFB_EVENT_CONTROL) &&
			    (event.value.controlcode ==  NSFB_CONTROL_QUIT))
				fb_complete = true;
		}

		fbtk_redraw(fbtk);
	}
}

static void gui_quit(void)
{
	NSLOG(netsurf, INFO, "gui_quit");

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
	int x = cbi->x + bwidget->scrollx;
	int y = cbi->y + bwidget->scrolly;
	uint64_t time_now;
	static struct {
		enum { CLICK_SINGLE, CLICK_DOUBLE, CLICK_TRIPLE } type;
		uint64_t time;
	} last_click;

	if (cbi->event->type != NSFB_EVENT_KEY_DOWN &&
	    cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;

	NSLOG(netsurf, DEEPDEBUG, "browser window clicked at %d,%d",
			cbi->x, cbi->y);

	switch (cbi->event->type) {
	case NSFB_EVENT_KEY_DOWN:
		switch (cbi->event->value.keycode) {
		case NSFB_KEY_MOUSE_1:
			browser_window_mouse_click(gw->bw,
					BROWSER_MOUSE_PRESS_1, x, y);
			gui_drag.state = GUI_DRAG_PRESSED;
			gui_drag.button = 1;
			gui_drag.x = x;
			gui_drag.y = y;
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
			if (gui_drag.state == GUI_DRAG_SCROLL) {
				gui_drag.state = GUI_DRAG_NONE;
				break;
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
static void fb_browser_force_redraw(struct gui_window *gw);

static int
fb_browser_window_move(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	browser_mouse_state mouse = 0;
	struct gui_window *gw = cbi->context;
	struct browser_widget_s *bwidget = fbtk_get_userpw(widget);
	int x = cbi->x + bwidget->scrollx;
	int y = cbi->y + bwidget->scrolly;

	if (gui_drag.state == GUI_DRAG_PRESSED &&
			(abs(x - gui_drag.x) > 5 ||
			 abs(y - gui_drag.y) > 5)) {
		/* The 3DS stylus slides the page; it does not select
		 * text. Enter scroll mode and consume the drag.
		 */
		gui_drag.state = GUI_DRAG_SCROLL;
		gui_drag.last_x = x;
		gui_drag.last_y = y;
		return 0;
	}

	if (gui_drag.state == GUI_DRAG_SCROLL) {
		int dx = gui_drag.last_x - x;
		int dy = gui_drag.last_y - y;

		if (dy != 0) {
			widget_scroll_y(gw, dy, false);
		}
		if (dx != 0) {
			widget_scroll_x(gw, dx, false);
		}
		fb_browser_force_redraw(gw);
		gui_drag.last_x = x;
		gui_drag.last_y = y;
		return 0;
	}

	if (gui_drag.state == GUI_DRAG_DRAG) {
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

static void
fb_browser_redraw_later(void *pw)
{
	fb_browser_force_redraw((struct gui_window *)pw);
}

static void
fb_link_next(struct gui_window *gw, int direction)
{
	struct box *tree;
	struct fb_link links[FB_MAX_LINKS];
	struct browser_widget_s *bwidget;
	int count;
	int height;

	tree = html_get_box_tree(browser_window_get_content(gw->bw));
	count = fb_collect_links(tree, 0, 0, links, FB_MAX_LINKS);
	if (count == 0) {
		gw->link_selected = false;
		fbtk_request_redraw(gw->browser);
		return;
	}

	if (gw->link_index < 0) {
		gw->link_index = (direction > 0) ? 0 : (count - 1);
	} else {
		gw->link_index = (gw->link_index + direction + count) % count;
	}

	gw->link_x = links[gw->link_index].x;
	gw->link_y = links[gw->link_index].y;
	gw->link_w = links[gw->link_index].w;
	gw->link_h = links[gw->link_index].h;
	gw->link_selected = true;

	bwidget = fbtk_get_userpw(gw->browser);
	height = fbtk_get_height(gw->browser);
	if (bwidget != NULL) {
		if (gw->link_y < bwidget->scrolly) {
			widget_scroll_y(gw,
					gw->link_y - bwidget->scrolly - 8,
					false);
		} else if ((gw->link_y + gw->link_h) >
			   (bwidget->scrolly + height - 44)) {
			widget_scroll_y(gw,
					(gw->link_y + gw->link_h) -
					(bwidget->scrolly + height - 44),
					false);
		}

		if (gw->link_x < bwidget->scrollx) {
			widget_scroll_x(gw,
					gw->link_x - bwidget->scrollx - 8,
					false);
		} else if ((gw->link_x + gw->link_w) >
			   (bwidget->scrollx +
			    fbtk_get_width(gw->browser) - 8)) {
			widget_scroll_x(gw,
					(gw->link_x + gw->link_w) -
					(bwidget->scrollx +
					 fbtk_get_width(gw->browser) - 8),
					false);
		}
	}

	fb_browser_force_redraw(gw);
}

static void
fb_link_activate(struct gui_window *gw)
{
	struct box *tree;
	struct fb_link links[FB_MAX_LINKS];
	int count;

	tree = html_get_box_tree(browser_window_get_content(gw->bw));
	count = fb_collect_links(tree, 0, 0, links, FB_MAX_LINKS);
	if ((gw->link_index >= 0) && (gw->link_index < count)) {
		browser_window_navigate(gw->bw, links[gw->link_index].href,
				NULL, BW_NAVIGATE_HISTORY,
				NULL, NULL, NULL);
		framebuffer_schedule(150, fb_browser_redraw_later, gw);
		framebuffer_schedule(500, fb_browser_redraw_later, gw);
	}
	gw->link_selected = false;
	gw->link_index = -1;
	fbtk_request_redraw(gw->browser);
}

static int
fb_browser_window_input(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	static fbtk_modifier_type modifier = FBTK_MOD_CLEAR;
	int ucs4 = -1;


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
		case NSFB_KEY_DOWN:
			/* Control Pad moves the 3DS link selection. */
			fb_link_next(gw, 1);
			break;

		case NSFB_KEY_LEFT:
		case NSFB_KEY_UP:
			fb_link_next(gw, -1);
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
			browser_window_set_scale(gw->bw, 0.1, false);
			break;

		case NSFB_KEY_ZOOM_OUT:
			browser_window_set_scale(gw->bw, -0.1, false);
			break;

		case NSFB_KEY_ZOOM_RESET:
			browser_window_set_scale(gw->bw, 1.0, true);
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

		case NSFB_KEY_BROWSER_BACK:
			if (gw->menu_visible) {
				fb_menu_show(gw, false);
			} else if (browser_window_back_available(gw->bw)) {
				browser_window_history_back(gw->bw, false);
				fb_update_back_forward(gw);
			}
			break;

		case NSFB_KEY_BROWSER_FORWARD:
			if (browser_window_forward_available(gw->bw)) {
				browser_window_history_forward(gw->bw, false);
				fb_update_back_forward(gw);
			}
			break;

		case NSFB_KEY_BROWSER_MENU:
			fb_menu_show(gw, !gw->menu_visible);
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
			/* Fall through */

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

	fbtk_set_bitmap(gw->back,
			(browser_window_back_available(bw)) ?
			&left_arrow : &left_arrow_g);
	fbtk_set_bitmap(gw->forward,
			(browser_window_forward_available(bw)) ?
			&right_arrow : &right_arrow_g);
}

/* left icon click routine */
static int
fb_leftarrow_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;
	struct browser_window *bw = gw->bw;

	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;

	if (browser_window_back_available(bw))
		browser_window_history_back(bw, false);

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

	if (browser_window_forward_available(bw))
		browser_window_history_forward(bw, false);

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
	nsurl *url;
	nserror error;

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

static void
fb_navigate_text(struct gui_window *gw, const char *text)
{
	char target[2048];
	nsurl *url;
	nserror error;

	if ((text == NULL) || (text[0] == '\0')) {
		return;
	}

	if (strstr(text, "://") != NULL) {
		snprintf(target, sizeof(target), "%s", text);
	} else if (strchr(text, '.') != NULL) {
		snprintf(target, sizeof(target), "http://%s", text);
	} else {
		char *escaped = NULL;
		if (url_escape(text, true, NULL, &escaped) == NSERROR_OK) {
			snprintf(target, sizeof(target), "%s%s",
				 fb_search_urls[fb_search_engine], escaped);
			free(escaped);
		} else {
			snprintf(target, sizeof(target), "%s%s",
				 fb_search_urls[fb_search_engine], text);
		}
	}

	error = nsurl_create(target, &url);
	if (error != NSERROR_OK) {
		fb_warn_user("Errorcode:", messages_get_errorcode(error));
		return;
	}

	browser_window_navigate(gw->bw, url, NULL, BW_NAVIGATE_HISTORY,
			NULL, NULL, NULL);
	nsurl_unref(url);
}

static void
fb_menu_show(struct gui_window *gw, bool show)
{
	struct nsurl *url;

	if (gw->menu == NULL) {
		return;
	}

	gw->menu_visible = show;
	fbtk_set_mapping(gw->menu, show);
	fbtk_request_redraw(fbtk);

	if (show) {
		url = browser_window_access_url(gw->bw);
		if (url != NULL) {
			fbtk_set_text(gw->menu_url, nsurl_access(url));
		}
		fbtk_set_text(gw->menu_status, "");
		fbtk_request_redraw(gw->menu);
		fb_force_redraw(NULL);
		fb_redraw_overlay(gw->menu);
		framebuffer_schedule(50, fb_redraw_overlay_later, gw->menu);
	} else {
		/* Revealing the page again must repaint the toolbar keys
		 * that were covered by the menu.
		 */
		if (gw->toolbar != NULL) {
			fbtk_request_redraw(gw->toolbar);
		}
		fb_force_redraw(NULL);
		fbtk_set_focus(gw->browser);
	}
}

static int
fb_menu_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}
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

static int
fb_menu_url_enter(void *pw, char *text)
{
	struct gui_window *gw = pw;

	fb_navigate_text(gw, text);
	unmap_osk();
	fb_menu_show(gw, false);
	return 0;
}

static int
fb_menu_url_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}
	if (gw->menu_url != NULL) {
		fbtk_set_focus(gw->menu_url);
		fbtk_request_redraw(gw->menu_url);
	}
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
	browser_window_set_scale(gw->bw, 0.1, false);
	return 1;
}

static int
fb_zoom_out_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}
	browser_window_set_scale(gw->bw, -0.1, false);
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
	fb_bookmark_page = 0;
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

static void
fb_bookmarks_refresh(struct gui_window *gw)
{
	int i;
	int index;
	int pages;

	pages = (fb_bookmark_count + FB_BOOKMARKS_PER_PAGE - 1) /
			FB_BOOKMARKS_PER_PAGE;
	if (pages < 1) {
		pages = 1;
	}
	if (fb_bookmark_page >= pages) {
		fb_bookmark_page = pages - 1;
	}
	if (gw->bookmarks_status != NULL) {
		char text[64];
		snprintf(text, sizeof(text), "Bookmarks %d/%d",
				fb_bookmark_page + 1, pages);
		fbtk_set_text(gw->bookmarks_status, text);
	}

	for (i = 0; i < FB_BOOKMARKS_PER_PAGE; i++) {
		index = (fb_bookmark_page * FB_BOOKMARKS_PER_PAGE) + i;
		if (gw->bookmark_buttons[i] == NULL) {
			continue;
		}
		if (index < fb_bookmark_count) {
			fbtk_set_handler(gw->bookmark_buttons[i],
					FBTK_CBT_CLICK, fb_bookmark_click,
					&fb_bookmarks[index]);
			fbtk_set_text(gw->bookmark_buttons[i],
					fb_bookmarks[index].title);
			fbtk_set_mapping(gw->bookmark_buttons[i], true);
			if (gw->bookmark_delete_buttons[i] != NULL) {
				fbtk_set_handler(gw->bookmark_delete_buttons[i],
						FBTK_CBT_CLICK,
						fb_bookmark_delete_click,
						&fb_bookmarks[index]);
				fbtk_set_mapping(
						gw->bookmark_delete_buttons[i],
						true);
			}
			if (gw->bookmark_edit_buttons[i] != NULL) {
				fbtk_set_handler(gw->bookmark_edit_buttons[i],
						FBTK_CBT_CLICK,
						fb_bookmark_edit_click,
						&fb_bookmarks[index]);
				fbtk_set_mapping(
						gw->bookmark_edit_buttons[i],
						true);
			}
		} else {
			fbtk_set_mapping(gw->bookmark_buttons[i], false);
			if (gw->bookmark_delete_buttons[i] != NULL) {
				fbtk_set_mapping(
						gw->bookmark_delete_buttons[i],
						false);
			}
			if (gw->bookmark_edit_buttons[i] != NULL) {
				fbtk_set_mapping(
						gw->bookmark_edit_buttons[i],
						false);
			}
		}
	}

	if (gw->bookmarks_window != NULL) {
		fbtk_request_redraw(gw->bookmarks_window);
	}
	fb_force_redraw(NULL);
	fb_redraw_overlay(gw->bookmarks_window);
	framebuffer_schedule(50, fb_redraw_overlay_later,
			gw->bookmarks_window);
}

static int
fb_bookmarks_prev_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}
	if (fb_bookmark_page > 0) {
		fb_bookmark_page--;
		fb_bookmarks_refresh(gw);
	}
	return 1;
}

static int
fb_bookmarks_next_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}
	if (((fb_bookmark_page + 1) * FB_BOOKMARKS_PER_PAGE) <
			fb_bookmark_count) {
		fb_bookmark_page++;
		fb_bookmarks_refresh(gw);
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

static int
fb_bookmark_delete_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct fb_bookmark *entry = cbi->context;
	struct gui_window *gw = window_list;
	int index;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}
	if ((gw == NULL) || (entry == NULL)) {
		return 0;
	}
	index = entry - fb_bookmarks;
	fb_bookmark_remove(index);
	fb_bookmarks_refresh(gw);
	return 1;
}

static void
fb_bookmark_edit_show(struct gui_window *gw, bool show)
{
	if (gw->bookmark_edit_window == NULL) {
		return;
	}
	if (show && (fb_edit_index >= 0) &&
			(fb_edit_index < fb_bookmark_count)) {
		fbtk_set_text(gw->bookmark_edit_title,
				fb_bookmarks[fb_edit_index].title);
		fbtk_set_text(gw->bookmark_edit_url,
				fb_bookmarks[fb_edit_index].url);
		fb_bookmarks_show(gw, false);
	}
	fbtk_set_mapping(gw->bookmark_edit_window, show);
	fbtk_request_redraw(fbtk);
	if (show) {
		fb_force_redraw(NULL);
		fb_redraw_overlay(gw->bookmark_edit_window);
		framebuffer_schedule(50, fb_redraw_overlay_later,
				gw->bookmark_edit_window);
	}
}

static int
fb_bookmark_edit_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct fb_bookmark *entry = cbi->context;
	struct gui_window *gw = window_list;
	int index;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}
	if ((gw == NULL) || (entry == NULL)) {
		return 0;
	}
	index = entry - fb_bookmarks;
	if ((index < 0) || (index >= fb_bookmark_count)) {
		return 0;
	}
	fb_edit_index = index;
	fb_bookmark_edit_show(gw, true);
	return 1;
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

static void
fb_bookmarks_show(struct gui_window *gw, bool show)
{
	if (gw->bookmarks_window == NULL) {
		return;
	}
	if (show) {
		fb_bookmarks_refresh(gw);
		fb_menu_show(gw, false);
	}
	fbtk_set_mapping(gw->bookmarks_window, show);
	fbtk_request_redraw(fbtk);
	if (show) {
		fbtk_request_redraw(gw->bookmarks_window);
		fb_force_redraw(NULL);
		fb_redraw_overlay(gw->bookmarks_window);
		framebuffer_schedule(50, fb_redraw_overlay_later,
				gw->bookmarks_window);
	}
}

static void
fb_settings_show(struct gui_window *gw, bool show)
{
	if (gw->settings_window == NULL) {
		return;
	}
	if (show) {
		fbtk_set_text(gw->settings_search, fb_search_names[fb_search_engine]);
		fbtk_set_text(gw->settings_js,
				nsoption_bool(enable_javascript) ? "JavaScript: On" : "JavaScript: Off");
		fbtk_set_text(gw->settings_images,
				nsoption_bool(suppress_images) ? "Images: Off" : "Images: On");
		fb_menu_show(gw, false);
	}
	fbtk_set_mapping(gw->settings_window, show);
	fbtk_request_redraw(fbtk);
	if (show) {
		fb_force_redraw(NULL);
		fb_redraw_overlay(gw->settings_window);
		framebuffer_schedule(50, fb_redraw_overlay_later,
				gw->settings_window);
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
		if (strncmp(address, "https:", 6) == 0) {
			security = "Secure connection (HTTPS)";
		} else if (strncmp(address, "file:", 5) == 0) {
			security = "Local resource";
		} else {
			security = "Not secure (HTTP)";
		}
		fbtk_set_text(gw->info_title,
				(title != NULL) ? title : "(no title)");
		fbtk_set_text(gw->info_url, address);
		fbtk_set_text(gw->info_security, security);
		fb_menu_show(gw, false);
	}
	fbtk_set_mapping(gw->info_window, show);
	fbtk_request_redraw(fbtk);
	if (show) {
		fb_force_redraw(NULL);
		fb_redraw_overlay(gw->info_window);
		framebuffer_schedule(50, fb_redraw_overlay_later,
				gw->info_window);
	}
}

static int
fb_search_engine_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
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
		fb_force_redraw(NULL);
		fb_redraw_overlay(gw->menu);
		framebuffer_schedule(50, fb_redraw_overlay_later, gw->menu);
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
	nsoption_set_bool(enable_javascript, !nsoption_bool(enable_javascript));
	fbtk_set_text(gw->settings_js,
			nsoption_bool(enable_javascript) ? "JavaScript: On" : "JavaScript: Off");
	browser_window_reload(gw->bw, true);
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
fb_settings_hide_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}
	fb_settings_show(gw, false);
	fb_menu_show(gw, true);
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
	struct nsurl *url;
	const char *title;
	const char *address;
	int i;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}

	url = browser_window_access_url(gw->bw);
	if (url == NULL) {
		return 0;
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
		fbtk_set_text(gw->menu_status, "Bookmark updated");
	} else if (fb_bookmark_count < FB_MAX_BOOKMARKS) {
		snprintf(fb_bookmarks[fb_bookmark_count].url,
				sizeof(fb_bookmarks[0].url), "%s", address);
		snprintf(fb_bookmarks[fb_bookmark_count].title,
				sizeof(fb_bookmarks[0].title), "%s", title);
		fb_bookmark_count++;
		fbtk_set_text(gw->menu_status, "Bookmark added");
	} else {
		fbtk_set_text(gw->menu_status, "Bookmark list full");
		return 1;
	}

	fb_bookmarks_save_all();
	fb_bookmarks_load();
	fbtk_request_redraw(gw->menu);
	fb_force_redraw(NULL);
	fb_redraw_overlay(gw->menu);
	framebuffer_schedule(50, fb_redraw_overlay_later, gw->menu);
	return 1;
}

static int
fb_menu_bookmarks_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct gui_window *gw = cbi->context;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}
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
	fb_menu_show(gw, true);
	return 1;
}

static int
fb_bookmark_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct fb_bookmark *entry = cbi->context;
	struct gui_window *gw = window_list;

	if (cbi->event->type != NSFB_EVENT_KEY_UP) {
		return 0;
	}
	if ((gw != NULL) && (entry != NULL)) {
		fb_navigate_text(gw, entry->url);
		fb_bookmarks_show(gw, false);
	}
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
	fb_navigate_text(gw, "file:///romfs:/manual.html");
	fb_menu_show(gw, false);
	return 1;
}

#ifdef __3DS__
static fbtk_widget_t *
fb_3ds_icon_button(fbtk_widget_t *toolbar, int x, int width,
		struct fbtk_bitmap *bitmap, fbtk_callback click, void *pw)
{
	int bx;
	int by;

	/* Raised 3DS-style toolbar key: outline, light face and a
	 * one-pixel highlight along the top edge.
	 */
	fbtk_create_fill(toolbar, x + 1, 3, width - 2, 34,
			FB_3DS_BUTTON_BORDER);
	fbtk_create_fill(toolbar, x + 2, 4, width - 4, 32,
			FB_3DS_BUTTON_BG);
	fbtk_create_fill(toolbar, x + 2, 4, width - 4, 1, 0xFFFFFFFF);

	bx = x + ((width - bitmap->width) / 2);
	by = 5 + ((30 - bitmap->height) / 2);
	return fbtk_create_button(toolbar, bx, by,
			bitmap->width, bitmap->height,
			FB_3DS_BUTTON_BG, bitmap, click, pw);
}

static void
create_3ds_hidden_widgets(struct gui_window *gw)
{
	/* The core expects these widgets to exist. The status line and
	 * progress indicator are not drawn: the 3DS system provides the
	 * clock/status strip and the toolbar reload key doubles as the
	 * stop key while a page is loading.
	 */
	gw->status = fbtk_create_text(gw->window, 0, 0, 1, 1,
			FB_3DS_TOOLBAR_BG, FB_COLOUR_BLACK, false);
	fbtk_set_mapping(gw->status, false);

	gw->url = fbtk_create_text(gw->window, 0, 0, 1, 1,
			FB_3DS_TOOLBAR_BG, FB_COLOUR_BLACK, false);
	fbtk_set_mapping(gw->url, false);

	gw->throbber = fbtk_create_bitmap(gw->window, 0, 0, 1, 1,
			FB_3DS_TOOLBAR_BG, &throbber0);
	fbtk_set_mapping(gw->throbber, false);

	gw->clock = NULL;
	gw->security = NULL;
}

static void
create_3ds_toolbar(struct gui_window *gw)
{
	fbtk_widget_t *toolbar;
	fbtk_widget_t *widget;

	toolbar = fbtk_create_window(gw->window, 0, 440, 400, 40,
			FB_3DS_TOOLBAR_BG);
	gw->toolbar = toolbar;
	fbtk_set_mapping(toolbar, true);

	fbtk_create_fill(toolbar,0, 0,0, 1, FB_3DS_BUTTON_BORDER);
	fbtk_create_fill(toolbar,0, 1,0, 1, 0xFFFFFFFF);

	gw->back = fb_3ds_icon_button(toolbar,5,54,
			&left_arrow, fb_leftarrow_click, gw);
	gw->forward = fb_3ds_icon_button(toolbar,59,54,
			&right_arrow, fb_rightarrow_click, gw);
	gw->reload = fb_3ds_icon_button(toolbar,112,54,
			&reload, fb_reload_stop_click, gw);
	gw->zoom_out = fb_3ds_icon_button(toolbar,166,54,
			&zoom_out, fb_zoom_out_click, gw);
	gw->zoom_in = fb_3ds_icon_button(toolbar,220,54,
			&zoom_in, fb_zoom_in_click, gw);

	/* The 3DS toolbar ends in a wide "Menu" key with a text label. */
	fbtk_create_fill(toolbar,276, 3,120, 34, FB_3DS_BUTTON_BORDER);
	fbtk_create_fill(toolbar,278, 4,118, 32, FB_3DS_MENU_BUTTON);
	fbtk_create_fill(toolbar,278, 4,118, 1, 0xFFFFFFFF);
	widget = fbtk_create_text_button(toolbar,278, 4,118, 32,
			FB_3DS_MENU_BUTTON, FB_COLOUR_BLACK,
			fb_menu_click, gw);
	fbtk_set_text(widget, "Menu");
	gw->menu_button = widget;
}


static fbtk_widget_t *
fb_3ds_menu_button(fbtk_widget_t *menu, int x, int y, int width, int height,
		struct fbtk_bitmap *icon, const char *label,
		fbtk_callback click, void *pw)
{
	fbtk_widget_t *button;
	fbtk_widget_t *iconw;
	fbtk_widget_t *fill;

	/* Light 3DS key with a one-pixel outline and a top highlight. */
	fbtk_create_fill(menu, x, y, width, height, FB_3DS_MENU_BORDER);
	fbtk_create_fill(menu, x + 1, y + 1, width - 2, height - 2,
			FB_3DS_MENU_ROW);
	fbtk_create_fill(menu, x + 1, y + 1, width - 2, 1, 0xFFFFFFFF);

	fill = fbtk_create_fill(menu, x + 1, y + 1, width - 2, height - 2,
			FB_3DS_MENU_ROW);
	fbtk_set_handler(fill, FBTK_CBT_CLICK, click, pw);

	/* Use a short text widget so the 3DS menu labels stay readable
	 * inside the keys instead of being clipped by the large button
	 * font.
	 */
	button = fbtk_create_text(menu, x + 29,
			y + ((height - 20) / 2), width - 30, 20,
			FB_3DS_MENU_ROW, FB_COLOUR_BLACK, false);
	fbtk_set_text(button, label);
	fbtk_set_handler(button, FBTK_CBT_CLICK, click, pw);

	iconw = fbtk_create_bitmap(menu, x + 5,
			y + ((height - icon->height) / 2),
			icon->width, icon->height,
			FB_3DS_MENU_ROW, icon);
	fbtk_set_handler(iconw, FBTK_CBT_CLICK, click, pw);
	fbtk_set_handler(iconw, FBTK_CBT_POINTERENTER,
			set_ptr_default_move, NULL);

	return button;
}

/* The 3DS surface update drops the last few widgets of a panel.
 * Invisible padding widgets absorb that so every real control draws.
 */
static void
fb_overlay_padding(fbtk_widget_t *window)
{
	int i;

	for (i = 0; i < 6; i++) {
		fbtk_create_fill(window, 0, 230, 1, 1, FB_3DS_MENU_BG);
	}
}

static fbtk_widget_t *
fb_3ds_dark_tile(fbtk_widget_t *menu, int x, int y, int width, int height,
		struct fbtk_bitmap *icon, fbtk_callback click, void *pw)
{	fbtk_widget_t *fill;
	fbtk_widget_t *iconw;

	fbtk_create_fill(menu, x, y, width, height, FB_3DS_MENU_BORDER);
	fbtk_create_fill(menu, x + 1, y + 1, width - 2, height - 2,
			FB_3DS_MENU_DARK);

	fill = fbtk_create_fill(menu, x + 1, y + 1, width - 2, height - 2,
			FB_3DS_MENU_DARK);
	fbtk_set_handler(fill, FBTK_CBT_CLICK, click, pw);

	iconw = fbtk_create_bitmap(menu,
			x + ((width - icon->width) / 2),
			y + ((height - icon->height) / 2),
			icon->width, icon->height,
			FB_3DS_MENU_DARK, icon);
	fbtk_set_handler(iconw, FBTK_CBT_CLICK, click, pw);
	fbtk_set_handler(iconw, FBTK_CBT_POINTERENTER,
			set_ptr_default_move, NULL);

	return fill;
}

static void
create_3ds_menu(struct gui_window *gw)
{
	fbtk_widget_t *menu;
	fbtk_widget_t *widget;

	menu = fbtk_create_window(gw->window, 0, 240, 400, 240,
			0x00000000);
	fbtk_create_fill(menu,0, 0,0, 240, FB_3DS_MENU_BG);
	gw->menu = menu;

	/* Search bar: current search engine on the left, editable
	 * query/address box filling the rest of the row.
	 */
	fbtk_create_fill(menu,8, 6,115, 36, FB_3DS_MENU_BORDER);
	widget = fbtk_create_fill(menu,9, 7,112, 34, FB_3DS_MENU_BUTTON);
	fbtk_set_handler(widget, FBTK_CBT_CLICK, fb_search_engine_click, gw);
	gw->search_engine_button = fbtk_create_text(menu,9, 16,112, 16,
			FB_3DS_MENU_BUTTON, FB_COLOUR_BLACK, false);
	fbtk_set_text(gw->search_engine_button,
			fb_search_names[fb_search_engine]);
	fbtk_set_handler(gw->search_engine_button,
			FBTK_CBT_CLICK, fb_search_engine_click, gw);

	gw->menu_url = fbtk_create_writable_text(menu,128, 6,265, 36,
			FB_COLOUR_WHITE, FB_COLOUR_BLACK, true,
			fb_menu_url_enter, gw);
	fbtk_set_handler(gw->menu_url, FBTK_CBT_POINTERENTER,
			fb_url_move, gw);

	/* Bookmarks and Add, side by side. */
	fb_3ds_menu_button(menu,8, 48,189, 42,
			&bookmark, "Bookmarks",
			fb_menu_bookmarks_click, gw);

	fb_3ds_menu_button(menu,204, 48,189, 42,
			&add, "Add",
			fb_menu_add_click, gw);

	/* Settings / Page Info / URL: dark slate icon tiles, as on
	 * the real browser menu.
	 */
	fb_3ds_dark_tile(menu,8, 96,122, 58,
			&settings_white, fb_menu_settings_click, gw);
	fb_3ds_dark_tile(menu,139, 96,122, 58,
			&info_white, fb_menu_info_click, gw);
	fb_3ds_dark_tile(menu,270, 96,122, 58,
			&url_white, fb_menu_url_click, gw);

	/* Close / Manual / Hide at the bottom of the lower screen. */
	fb_3ds_menu_button(menu,8, 160,122, 34,
			&close_icon, "Close",
			fb_menu_close_click, gw);

	fb_3ds_menu_button(menu,139, 160,122, 34,
			&manual, "Manual",
			fb_menu_manual_click, gw);

	fb_3ds_menu_button(menu,270, 160,122, 34,
			&hide, "Hide",
			fb_menu_hide_click, gw);

	/* Small feedback line used for "Bookmark added" messages. */
	gw->menu_status = fbtk_create_text(menu,8, 204,385, 20,
			FB_3DS_MENU_BG, FB_3DS_MENU_TEXT, false);
	fbtk_set_text(gw->menu_status, "");

	fb_overlay_padding(menu);

	fbtk_set_mapping(menu, false);
}

static void
create_3ds_bookmarks(struct gui_window *gw)
{
	fbtk_widget_t *window;
	fbtk_widget_t *widget;
	int i;

	window = fbtk_create_window(gw->window, 0, 240, 400, 240,
			FB_3DS_MENU_BG);
	gw->bookmarks_window = window;

	fbtk_create_fill(window,0, 0,0, 28, FB_3DS_MENU_HEADER);
	gw->bookmarks_status = fbtk_create_text(window,10, 2,188, 24,
			FB_3DS_MENU_HEADER, FB_3DS_MENU_TEXT, false);
	fbtk_set_text(gw->bookmarks_status, "Bookmarks");

	widget = fbtk_create_text_button(window,202, 2,55, 24,
			FB_3DS_BUTTON_BG, FB_COLOUR_BLACK,
			fb_bookmarks_prev_click, gw);
	fbtk_set_text(widget, "Prev");

	widget = fbtk_create_text_button(window,262, 2,55, 24,
			FB_3DS_BUTTON_BG, FB_COLOUR_BLACK,
			fb_bookmarks_next_click, gw);
	fbtk_set_text(widget, "Next");

	widget = fbtk_create_text_button(window,328, 2,65, 24,
			FB_3DS_BUTTON_BG, FB_COLOUR_BLACK,
			fb_bookmarks_hide_click, gw);
	fbtk_set_text(widget, "Back");

	for (i = 0; i < FB_BOOKMARKS_PER_PAGE; i++) {
		gw->bookmark_buttons[i] = fbtk_create_text_button(window,10, 36 + (i * 32),238, 30,
				FB_3DS_MENU_ROW, FB_COLOUR_BLACK,
				fb_bookmark_click, &fb_bookmarks[i]);
		fbtk_set_text(gw->bookmark_buttons[i], " ");

		gw->bookmark_edit_buttons[i] = fbtk_create_text_button(window,252, 36 + (i * 32),40, 30,
				FB_3DS_MENU_ROW, FB_COLOUR_BLACK,
				fb_bookmark_edit_click,
				&fb_bookmarks[i]);
		fbtk_set_text(gw->bookmark_edit_buttons[i], "E");

		gw->bookmark_delete_buttons[i] = fbtk_create_text_button(window,295, 36 + (i * 32),40, 30,
				FB_3DS_MENU_ROW, FB_COLOUR_BLACK,
				fb_bookmark_delete_click,
				&fb_bookmarks[i]);
		fbtk_set_text(gw->bookmark_delete_buttons[i], "X");
	}

	/* The 3DS surface update drops the last few widgets of a panel.
	 * Invisible padding widgets absorb that so every real row draws.
	 */
	fb_overlay_padding(window);

	fbtk_set_mapping(window, false);
}

static int
fb_bookmark_edit_enter(void *pw, char *text)
{
	(void)pw;
	(void)text;
	unmap_osk();
	return 0;
}

static void
create_3ds_bookmark_edit(struct gui_window *gw)
{
	fbtk_widget_t *window;
	fbtk_widget_t *widget;

	window = fbtk_create_window(gw->window, 0, 240, 400, 240,
			0x00000000);
	fbtk_create_fill(window,0, 0,0, 240, FB_3DS_MENU_BG);
	gw->bookmark_edit_window = window;

	fbtk_create_fill(window,0, 0,0, 28, FB_3DS_MENU_HEADER);
	widget = fbtk_create_text(window,10, 2,288, 24,
			FB_3DS_MENU_HEADER, FB_3DS_MENU_TEXT, false);
	fbtk_set_text(widget, "Edit bookmark");

	widget = fbtk_create_text_button(window,328, 2,65, 24,
			FB_3DS_BUTTON_BG, FB_COLOUR_BLACK,
			fb_bookmark_edit_back_click, gw);
	fbtk_set_text(widget, "Back");

	widget = fbtk_create_text(window,10, 36,380, 14,
			FB_3DS_MENU_BG, FB_3DS_MENU_TEXT, false);
	fbtk_set_text(widget, "Title");
	gw->bookmark_edit_title = fbtk_create_writable_text(window,10, 50,380, 30, FB_COLOUR_WHITE, FB_COLOUR_BLACK,
			true, fb_bookmark_edit_enter, gw);

	widget = fbtk_create_text(window,10, 88,380, 14,
			FB_3DS_MENU_BG, FB_3DS_MENU_TEXT, false);
	fbtk_set_text(widget, "Address");
	gw->bookmark_edit_url = fbtk_create_writable_text(window,10, 102,380, 30, FB_COLOUR_WHITE, FB_COLOUR_BLACK,
			true, fb_bookmark_edit_enter, gw);

	widget = fbtk_create_text_button(window,10, 150,125, 34,
			FB_3DS_MENU_ROW, FB_COLOUR_BLACK,
			fb_bookmark_edit_save_click, gw);
	fbtk_set_text(widget, "Save");

	widget = fbtk_create_text_button(window,138, 150,125, 34,
			FB_3DS_MENU_ROW, FB_COLOUR_BLACK,
			fb_bookmark_edit_delete_click, gw);
	fbtk_set_text(widget, "Delete");

	widget = fbtk_create_text_button(window,265, 150,125, 34,
			FB_3DS_MENU_ROW, FB_COLOUR_BLACK,
			fb_bookmark_edit_back_click, gw);
	fbtk_set_text(widget, "Cancel");

	fb_overlay_padding(window);

	fbtk_set_mapping(window, false);
}

static void
create_3ds_settings(struct gui_window *gw)
{
	fbtk_widget_t *window;
	fbtk_widget_t *widget;

	window = fbtk_create_window(gw->window, 0, 240, 400, 240,
			0x00000000);
	fbtk_create_fill(window,0, 0,0, 240, FB_3DS_MENU_BG);
	gw->settings_window = window;

	fbtk_create_fill(window,0, 0,0, 28, FB_3DS_MENU_HEADER);
	widget = fbtk_create_text(window,10, 2,288, 24,
			FB_3DS_MENU_HEADER, FB_3DS_MENU_TEXT, false);
	fbtk_set_text(widget, "Settings");

	widget = fbtk_create_text_button(window,328, 2,65, 24,
			FB_3DS_BUTTON_BG, FB_COLOUR_BLACK,
			fb_settings_hide_click, gw);
	fbtk_set_text(widget, "Back");

	gw->settings_search = fbtk_create_text_button(window,10, 40,380, 36,
			FB_3DS_MENU_ROW, FB_COLOUR_BLACK,
			fb_settings_search_click, gw);
	fbtk_set_text(gw->settings_search, fb_search_names[fb_search_engine]);
	fbtk_set_handler(gw->settings_search, FBTK_CBT_POINTERENTER,
			set_ptr_default_move, NULL);

	gw->settings_js = fbtk_create_text_button(window,10, 84,380, 36,
			FB_3DS_MENU_ROW, FB_COLOUR_BLACK,
			fb_settings_js_click, gw);
	fbtk_set_text(gw->settings_js, "JavaScript: On");
	fbtk_set_handler(gw->settings_js, FBTK_CBT_POINTERENTER,
			set_ptr_default_move, NULL);

	gw->settings_images = fbtk_create_text_button(window,10, 128,380, 36,
			FB_3DS_MENU_ROW, FB_COLOUR_BLACK,
			fb_settings_images_click, gw);
	fbtk_set_text(gw->settings_images, "Images: On");
	fbtk_set_handler(gw->settings_images, FBTK_CBT_POINTERENTER,
			set_ptr_default_move, NULL);

	widget = fbtk_create_text(window,10, 176,380, 40,
			FB_3DS_MENU_BG, FB_3DS_MENU_TEXT, false);
	fbtk_set_text(widget,
			"Tap an option to change it. Search engine changes apply to new searches.");

	fb_overlay_padding(window);

	fbtk_set_mapping(window, false);
}

static void
create_3ds_info(struct gui_window *gw)
{
	fbtk_widget_t *window;
	fbtk_widget_t *widget;

	window = fbtk_create_window(gw->window, 0, 240, 400, 240,
			0x00000000);
	fbtk_create_fill(window,0, 0,0, 240, FB_3DS_MENU_BG);
	gw->info_window = window;

	fbtk_create_fill(window,0, 0,0, 28, FB_3DS_MENU_HEADER);
	widget = fbtk_create_text(window,10, 2,288, 24,
			FB_3DS_MENU_HEADER, FB_3DS_MENU_TEXT, false);
	fbtk_set_text(widget, "Page info");

	widget = fbtk_create_text_button(window,328, 2,65, 24,
			FB_3DS_BUTTON_BG, FB_COLOUR_BLACK,
			fb_info_hide_click, gw);
	fbtk_set_text(widget, "Back");

	widget = fbtk_create_text(window,10, 36,380, 14,
			FB_3DS_MENU_BG, FB_3DS_MENU_TEXT, false);
	fbtk_set_text(widget, "Title");
	gw->info_title = fbtk_create_text(window,10, 50,380, 24,
			FB_COLOUR_WHITE, FB_COLOUR_BLACK, true);

	widget = fbtk_create_text(window,10, 82,380, 14,
			FB_3DS_MENU_BG, FB_3DS_MENU_TEXT, false);
	fbtk_set_text(widget, "Address");
	gw->info_url = fbtk_create_text(window,10, 96,380, 24,
			FB_COLOUR_WHITE, FB_COLOUR_BLACK, true);

	widget = fbtk_create_text(window,10, 128,380, 14,
			FB_3DS_MENU_BG, FB_3DS_MENU_TEXT, false);
	fbtk_set_text(widget, "Security");
	gw->info_security = fbtk_create_text(window,10, 142,380, 24,
			FB_COLOUR_WHITE, FB_COLOUR_BLACK, true);

	fb_overlay_padding(window);

	fbtk_set_mapping(window, false);
}

static void
create_3ds_browser_window(struct gui_window *gw, int furniture_width)
{
	fbtk_widget_t *dummy;

	(void)furniture_width;

	gw->window = fbtk_create_window(fbtk, 0, 0, 0, 0, 0);
	/* Make sure the window covers the whole 320x480 framebuffer so
	 * that the lower-screen overlays really get 240 pixels of height.
	 */
	fbtk_set_pos_and_size(gw->window, 0, 0,
			fbtk_get_width(fbtk), fbtk_get_height(fbtk));

	create_3ds_hidden_widgets(gw);
	create_browser_widget_at(gw, 0, 0, 0, 440);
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

	create_3ds_menu(gw);
	create_3ds_bookmarks(gw);
	create_3ds_bookmark_edit(gw);
	create_3ds_settings(gw);
	create_3ds_info(gw);

	fbtk_set_focus(gw->browser);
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

	fbtk_set_pos_and_size(gw->status, 0, 0, 1, 1);
	fbtk_set_pos_and_size(gw->url, 0, 0, 1, 1);
	fbtk_set_pos_and_size(gw->throbber, 0, 0, 1, 1);
	fbtk_set_pos_and_size(gw->toolbar, 0, 440, 400, 40);
	fbtk_set_pos_and_size(gw->menu, 0, 240, 400, 240);
	fbtk_set_pos_and_size(gw->bookmarks_window, 0, 240, 400, 240);
	fbtk_set_pos_and_size(gw->bookmark_edit_window, 0, 240, 400, 240);
	fbtk_set_pos_and_size(gw->settings_window, 0, 240, 400, 240);
	fbtk_set_pos_and_size(gw->info_window, 0, 240, 400, 240);
	resize_browser_widget(gw, 0, 0, width, 440);
	fbtk_request_redraw(gw->window);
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

	gw = calloc(1, sizeof(struct gui_window));

	if (gw == NULL)
		return NULL;

	gw->link_index = -1;

	/* associate the gui window with the underlying browser window
	 */
	gw->bw = bw;

	create_normal_browser_window(gw, nsoption_int(fb_furniture_size));

	/* map and request redraw of gui window */
	fbtk_set_mapping(gw->window, true);

	/* Add it to the window list */
	gui_window_add_to_window_list(gw);

	return gw;
}

static void
gui_window_destroy(struct gui_window *gw)
{
	gui_window_remove_from_window_list(gw);

	fbtk_destroy_widget(gw->window);

	free(gw);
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
				rect->x0 - bwidget->scrollx,
				rect->y0 - bwidget->scrolly,
				rect->x1 - bwidget->scrollx,
				rect->y1 - bwidget->scrolly);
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

	*sx = bwidget->scrollx;
	*sy = bwidget->scrolly;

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

	widget_scroll_x(gw, rect->x0, true);
	widget_scroll_y(gw, rect->y0, true);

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
	*width = fbtk_get_width(gw->browser);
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
}

static void
gui_window_set_status(struct gui_window *g, const char *text)
{
#ifdef __3DS__
	/* The 3DS browser keeps the "Internet" label in the top bar;
	 * loading progress is shown by the throbber.
	 */
	if (g->status != NULL) {
		fbtk_set_text(g->status, "Internet");
	}
	if ((g->reload != NULL) &&
	    ((text == NULL) || (text[0] == '\0') ||
	     (strstr(text, "Done") != NULL))) {
		fbtk_set_bitmap(g->reload, &reload);
	}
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
	fbtk_set_text(g->url, address);
#ifdef __3DS__
	if ((!g->menu_visible) && (g->menu_url != NULL)) {
		fbtk_set_text(g->menu_url, address);
	}
	if (g->security != NULL) {
		fbtk_set_mapping(g->security,
				(strncmp(address, "https:", 6) == 0));
	}
#endif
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
		framebuffer_schedule(100, throbber_advance, g);
	}
}

static void
gui_window_start_throbber(struct gui_window *g)
{
	g->throbber_index = 0;
#ifdef __3DS__
	if (g->reload != NULL) {
		fbtk_set_bitmap(g->reload, &stop_image);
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
	if (gw->reload != NULL) {
		fbtk_set_bitmap(gw->reload, &reload);
	}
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
			x - bwidget->scrollx,
			y - bwidget->scrolly,
			x + 1 - bwidget->scrollx,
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
		.clipboard = framebuffer_clipboard_table,
		.fetch = framebuffer_fetch_table,
		.utf8 = framebuffer_utf8_table,
		.bitmap = framebuffer_bitmap_table,
		.layout = framebuffer_layout_table,
	};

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

	fbtk_enable_oskb(fbtk);

	urldb_load_cookies(nsoption_charp(cookie_file));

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

		browser_window_destroy(bw);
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
