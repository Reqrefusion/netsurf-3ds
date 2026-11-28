/*
 * Copyright 2010 Vincent Sanders <vince@simtec.co.uk>
 *
 * Framebuffer windowing toolkit on screen keyboard.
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

#include <stdbool.h>
#include <limits.h>

#include <libnsfb.h>
#include <libnsfb_plot.h>
#include <libnsfb_event.h>
#include <libnsfb_cursor.h>

#include "utils/log.h"
#include "netsurf/browser_window.h"

#include "framebuffer/gui.h"
#include "framebuffer/fbtk.h"
#include "framebuffer/image_data.h"

#include "widget.h"

struct kbd_button_s {
	int x;
	int y;
	int w;
	int h;
	const char *t;
	enum nsfb_key_code_e keycode;
};

#define KEYCOUNT 58

static struct kbd_button_s kbdbase[KEYCOUNT] = {
	{   0,   0,  20,  15, "`", NSFB_KEY_BACKQUOTE},
	{  20,   0,  20,  15, "1", NSFB_KEY_1},
	{  40,   0,  20,  15, "2", NSFB_KEY_2},
	{  60,   0,  20,  15, "3", NSFB_KEY_3},
	{  80,   0,  20,  15, "4", NSFB_KEY_4},
	{ 100,   0,  20,  15, "5", NSFB_KEY_5},
	{ 120,   0,  20,  15, "6", NSFB_KEY_6},
	{ 140,   0,  20,  15, "7", NSFB_KEY_7},
	{ 160,   0,  20,  15, "8", NSFB_KEY_8},
	{ 180,   0,  20,  15, "9", NSFB_KEY_9},
	{ 200,   0,  20,  15, "0", NSFB_KEY_0},
	{ 220,   0,  20,  15, "-", NSFB_KEY_MINUS},
	{ 240,   0,  20,  15, "=", NSFB_KEY_EQUALS},
	{ 260,   0,  40,  15, "\xe2\x8c\xab", NSFB_KEY_BACKSPACE},
	{   0,  15,  30,  15, "\xe2\x86\xb9", NSFB_KEY_TAB},
	{  30,  15,  20,  15, "q", NSFB_KEY_q},
	{  50,  15,  20,  15, "w", NSFB_KEY_w},
	{  70,  15,  20,  15, "e", NSFB_KEY_e},
	{  90,  15,  20,  15, "r", NSFB_KEY_r},
	{ 110,  15,  20,  15, "t", NSFB_KEY_t},
	{ 130,  15,  20,  15, "y", NSFB_KEY_y},
	{ 150,  15,  20,  15, "u", NSFB_KEY_u},
	{ 170,  15,  20,  15, "i", NSFB_KEY_i},
	{ 190,  15,  20,  15, "o", NSFB_KEY_o},
	{ 210,  15,  20,  15, "p", NSFB_KEY_p},
	{ 230,  15,  20,  15, "[", NSFB_KEY_LEFTBRACKET},
	{ 250,  15,  20,  15, "]", NSFB_KEY_RIGHTBRACKET},
	{ 275,  15,  25,  30, "\xe2\x8f\x8e", NSFB_KEY_RETURN},
	{  35,  30,  20,  15, "a", NSFB_KEY_a},
	{  55,  30,  20,  15, "s", NSFB_KEY_s},
	{  75,  30,  20,  15, "d", NSFB_KEY_d},
	{  95,  30,  20,  15, "f", NSFB_KEY_f},
	{ 115,  30,  20,  15, "g", NSFB_KEY_g},
	{ 135,  30,  20,  15, "h", NSFB_KEY_h},
	{ 155,  30,  20,  15, "j", NSFB_KEY_j},
	{ 175,  30,  20,  15, "k", NSFB_KEY_k},
	{ 195,  30,  20,  15, "l", NSFB_KEY_l},
	{ 215,  30,  20,  15, ";", NSFB_KEY_SEMICOLON},
	{ 235,  30,  20,  15, "'", NSFB_KEY_l},
	{ 255,  30,  20,  15, "#", NSFB_KEY_HASH},
	{   0,  45,  25,  15, "\xe2\x87\xa7", NSFB_KEY_LSHIFT},
	{  25,  45,  20,  15, "\\", NSFB_KEY_SLASH},
	{  45,  45,  20,  15, "z", NSFB_KEY_z},
	{  65,  45,  20,  15, "x", NSFB_KEY_x},
	{  85,  45,  20,  15, "c", NSFB_KEY_c},
	{ 105,  45,  20,  15, "v", NSFB_KEY_v},
	{ 125,  45,  20,  15, "b", NSFB_KEY_b},
	{ 145,  45,  20,  15, "n", NSFB_KEY_n},
	{ 165,  45,  20,  15, "m", NSFB_KEY_m},
	{ 185,  45,  20,  15, ",", NSFB_KEY_COMMA},
	{ 205,  45,  20,  15, ".", NSFB_KEY_PERIOD},
	{ 225,  45,  20,  15, "/", NSFB_KEY_BACKSLASH},
	{ 245,  45,  55,  15, "\xe2\x87\xa7", NSFB_KEY_RSHIFT},
	{  40,  67, 185,  15, "", NSFB_KEY_SPACE},
	{ 250,  60,  20,  15, "\xe2\x96\xb2", NSFB_KEY_UP},
	{ 230,  67,  20,  15, "\xe2\x97\x80", NSFB_KEY_LEFT},
	{ 270,  67,  20,  15, "\xe2\x96\xb6", NSFB_KEY_RIGHT},
	{ 250,  75,  20,  15, "\xe2\x96\xbc", NSFB_KEY_DOWN},
};

static fbtk_widget_t *osk;

static int
osk_close(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;

	unmap_osk();

	return 0;
}

static int
osk_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	nsfb_event_t event;
	struct kbd_button_s *kbd_button = cbi->context;

	event.type = cbi->event->type;
	event.value.keycode = kbd_button->keycode;
	fbtk_input(widget, &event);

	return 0;
}

/* exported function documented in fbtk.h */
void 
fbtk_enable_oskb(fbtk_widget_t *fbtk)
{
	fbtk_widget_t *widget;
	int kloop;
	int maxx = 0;
	int maxy = 0;
	int ww;
	int wh;
	int screen_x = 0;
	int screen_w;
	int screen_h;
	fbtk_widget_t *root = fbtk_get_root_widget(fbtk);
	int furniture_width = 18;

	for (kloop=0; kloop < KEYCOUNT; kloop++) {
		if ((kbdbase[kloop].x + kbdbase[kloop].w) > maxx)
			maxx=kbdbase[kloop].x + kbdbase[kloop].w;
		if ((kbdbase[kloop].y + kbdbase[kloop].h) > maxy)
			maxy=kbdbase[kloop].y + kbdbase[kloop].h;
	}

#ifdef __3DS__
	/* Leave a margin around the lower screen so the outer keys and
	 * the close button are always visible after the 400->320 scale.
	 */
	screen_x = 10;
	screen_w = 380;
	screen_h = 320;
#else
	screen_w = fbtk_get_width(root);
	screen_h = screen_w;
#endif

	ww = screen_w;

	/* scale window height apropriately */
	wh = (maxy * screen_h) / maxx;

#ifdef __3DS__
	/* Add a title strip so the close key is always visible above
	 * the keyboard body.
	 */
	wh += 18;
	osk = fbtk_create_window(root, screen_x,
			fbtk_get_height(root) - wh - 20, screen_w, wh,
			0xff202020);
#else
	osk = fbtk_create_window(root, screen_x,
			fbtk_get_height(root) - wh, screen_w, wh, 0xff202020);
#endif

	for (kloop=0; kloop < KEYCOUNT; kloop++) {
#ifdef __3DS__
		int key_y = 18 + (kbdbase[kloop].y * screen_h) / maxx;
#else
		int key_y = (kbdbase[kloop].y * screen_h) / maxx;
#endif
		widget = fbtk_create_text_button(osk,
						 (kbdbase[kloop].x * screen_w) / maxx,
						 key_y,
						 (kbdbase[kloop].w * screen_w) / maxx,
						 (kbdbase[kloop].h * screen_h) / maxx,
						 FB_FRAME_COLOUR,
						 FB_COLOUR_BLACK,
						 osk_click,
						 &kbdbase[kloop]);
		fbtk_set_text(widget, kbdbase[kloop].t);
	}

#ifdef __3DS__
	widget = fbtk_create_text_button(osk,
			0,
			0,
			fbtk_get_width(osk),
			furniture_width,
			FB_FRAME_COLOUR,
			FB_COLOUR_BLACK,
			osk_close,
			NULL);
	fbtk_set_text(widget, "Close keyboard");
#else
	widget = fbtk_create_button(osk,
			fbtk_get_width(osk) - 22,
			fbtk_get_height(osk) - furniture_width,
			22,
			furniture_width,
			FB_FRAME_COLOUR,
			&osk_image,
			osk_close,
			NULL);
#endif
}

/* exported function documented in fbtk.h */
void 
map_osk(void)
{
	fbtk_set_zorder(osk, INT_MIN);
	fbtk_set_mapping(osk, true);
}

/* exported function documented in fbtk.h */
void
unmap_osk(void)
{
	fbtk_widget_t *root;

	if (osk == NULL) {
		return;
	}
	fbtk_set_mapping(osk, false);

	/* The keyboard covered a panel; repaint everything under it. */
	root = fbtk_get_root_widget(osk);
	if (root != NULL) {
		nsfb_bbox_t full;

		fbtk_request_redraw(root);
		fbtk_redraw(root);

		full.x0 = 0;
		full.y0 = 0;
		full.x1 = fbtk_get_width(root);
		full.y1 = fbtk_get_height(root);
		nsfb_update(fbtk_get_nsfb(root), &full);
	}
}

/*
 * Local Variables:
 * c-basic-offset:8
 * End:
 */
