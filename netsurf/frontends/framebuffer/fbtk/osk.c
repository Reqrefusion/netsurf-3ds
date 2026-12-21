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
#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#ifdef WITH_UTF8PROC
#include <utf8proc.h>
#endif

#include <libnsfb.h>
#include <libnsfb_plot.h>
#include <libnsfb_event.h>

#include "utils/log.h"
#include "utils/utf8.h"
#include "netsurf/clipboard.h"
#include "netsurf/plotters.h"

#include "framebuffer/clipboard.h"
#include "framebuffer/gui.h"
#include "framebuffer/fbtk.h"
#include "framebuffer/font.h"
#include "framebuffer/framebuffer.h"
#include "framebuffer/schedule.h"

#include "widget.h"

/* Keys are positioned on a 320x240 grid. Colours are libnsfb ABGR. */
#define OSK_COL_PANEL      0xFFCDCFCA
#define OSK_COL_EDIT_BAR   0xFF29271C
#define OSK_COL_EDIT_HI    0xFF4F5148
#define OSK_COL_KEY_INK    0xFF292929
#define OSK_COL_TEXT_BG    0xFFE0E4E4
#define OSK_COL_TEXT_INK   0xFF292929
#define OSK_COL_COMPOSING  0xFF554D19
#define OSK_COL_GUIDE      0xFF878783
#define OSK_COL_PAPER_RULE 0xFFC1C1BC
#define OSK_COL_STRIP_INK  0xFFECF2EA

struct osk_face {
	colour edge;
	colour top;
	colour bottom;
	colour ink;
};

static const struct osk_face osk_normal = {
	0xFFA2A3A0, 0xFFF0F2F2, 0xFFD4D6D6, OSK_COL_KEY_INK
};
static const struct osk_face osk_modifier = {
	0xFF95A39B, 0xFFE1F0DA, 0xFFBBC9AE, OSK_COL_KEY_INK
};
static const struct osk_face osk_active = {
	0xFF759A23, 0xFFB6DB42, 0xFF859E14, 0xFFFFFFFF
};
static const struct osk_face osk_pressed_face = {
	0xFF7E998A, 0xFFCCDDBA, 0xFF9CBD9B, OSK_COL_KEY_INK
};
static const struct osk_face osk_disabled = {
	0xFFA5ABA8, 0xFFBBBFBB, 0xFFB6BBB6, 0xFF9CA39D
};
static const struct osk_face osk_cancel_face = {
	0xFF939694, 0xFFE7EEEE, 0xFFC5C9C9, OSK_COL_KEY_INK
};
static const struct osk_face osk_submit_face = {
	0xFF474747, 0xFF818181, 0xFF3D3D3D, 0xFFF9F9F5
};
static const struct osk_face osk_strip_face = {
	0xFF313631, 0xFF666A65, 0xFF424642, OSK_COL_STRIP_INK
};
static const struct osk_face osk_strip_disabled = {
	0xFF313631, 0xFF454843, 0xFF3B3D38, 0xFF666A63
};
static const struct osk_face osk_language_option = {
	0xFFAAAAAA, 0xFFFCFCFC, 0xFFD1D1D1, OSK_COL_KEY_INK
};
static const struct osk_face osk_language_selected = {
	0xFF85A90A, 0xFFC0E314, 0xFF9EBB03, 0xFFFFFFFF
};
static const struct osk_face osk_language_cancel = {
	0xFF777777, 0xFF848484, 0xFF686868, 0xFFFFFFFF
};

#define OSK_WIDTH          320
#define OSK_HEIGHT         240

#define OSK_EDIT_BAR_Y     84
#define OSK_GRID_Y         104
#define OSK_ROW_HEIGHT     22
#define OSK_KEY_H          OSK_ROW_HEIGHT
#define OSK_ACTION_Y       217
#define OSK_ACTION_H       23
enum osk_page {
	OSK_PAGE_LETTERS,
	OSK_PAGE_GRID,
	OSK_PAGE_PHONE,
	OSK_PAGE_NUMBERS
};

#define OSK_GRID_KEYS      36
#define OSK_MULTITAP_DELAY 700
#define OSK_SUGGESTIONS_PER_PAGE 3
#define OSK_SUGGESTIONS    12
#define OSK_WORD_BYTES     97

/* BFLAN frame durations of the original Keytop animations could not be
 * extracted (see work/agents/arc-kbd.md); use measured defaults. */
#define OSK_REPEAT_DELAY   500 /* ms a key is held before it repeats */
#define OSK_REPEAT_RATE    80  /* ms between repeats */
#define OSK_PRESS_FLASH    100 /* ms a key stays highlighted after release */

enum osk_key_kind {
	OSK_KEY_CHAR,
	OSK_KEY_TEXT,
	OSK_KEY_SHIFT,
	OSK_KEY_CAPS,
	OSK_KEY_LAYER,
	OSK_KEY_GRID_CHAR,
	OSK_KEY_GRID_STEP,
	OSK_KEY_GRID_COUNT,
	OSK_KEY_MULTITAP,
	OSK_KEY_LANGUAGE,
	OSK_KEY_NEXT_LAYOUT,
	OSK_KEY_OK,
	OSK_KEY_CANCEL
};

struct osk_key {
	const char *label;
	enum nsfb_key_code_e code; /* base keycode for OSK_KEY_CHAR */
	bool shifted; /* char is produced with a synthetic shift */
	enum osk_key_kind kind;
	int x;
	int y;
	int w;
	int h;
	fbtk_widget_t *widget;
	int page; /* target page of an OSK_KEY_LAYER key */
};

#define OSK_CHAR(l, c, x, y, w) \
	{ l, c, false, OSK_KEY_CHAR, x, y, w, OSK_KEY_H, NULL, 0 }
#define OSK_TEXT(l, x, y, w) \
	{ l, 0, false, OSK_KEY_TEXT, x, y, w, OSK_KEY_H, NULL, 0 }
#define OSK_TEXT_TALL(l, x, y, w, h) \
	{ l, 0, false, OSK_KEY_TEXT, x, y, w, h, NULL, 0 }
#define OSK_LAYER(l, p, x, y, w) \
	{ l, 0, false, OSK_KEY_LAYER, x, y, w, OSK_KEY_H, NULL, p }
#define OSK_LAYER_TALL(l, p, x, y, w, h) \
	{ l, 0, false, OSK_KEY_LAYER, x, y, w, h, NULL, p }
#define OSK_CAPS(x, y, w) \
	{ "a ↔ A", 0, false, OSK_KEY_CAPS, x, y, w, OSK_KEY_H, NULL, 0 }
#define OSK_LANGUAGE(x, y, w, h) \
	{ "", 0, false, OSK_KEY_LANGUAGE, x, y, w, h, NULL, 0 }

#define OSK_ACTIONS \
	{ "Cancel", 0, false, OSK_KEY_CANCEL, 0, OSK_ACTION_Y, 132, OSK_ACTION_H, NULL, 0 }, \
	{ "Layout", 0, false, OSK_KEY_NEXT_LAYOUT, 132, OSK_ACTION_Y, 55, OSK_ACTION_H, NULL, 0 }, \
	{ "OK", NSFB_KEY_RETURN, false, OSK_KEY_OK, 187, OSK_ACTION_Y, 133, OSK_ACTION_H, NULL, 0 }

/* Letters page. Rects are in the 320x240 design grid. */
static struct osk_key osk_letters[] = {
	/* Numbers and delete use the same key pitch as the letter rows. */
	OSK_TEXT("1", 4, OSK_GRID_Y, 25),
	OSK_TEXT("2", 29, OSK_GRID_Y, 25),
	OSK_TEXT("3", 54, OSK_GRID_Y, 25),
	OSK_TEXT("4", 79, OSK_GRID_Y, 25),
	OSK_TEXT("5", 104, OSK_GRID_Y, 25),
	OSK_TEXT("6", 129, OSK_GRID_Y, 25),
	OSK_TEXT("7", 154, OSK_GRID_Y, 25),
	OSK_TEXT("8", 179, OSK_GRID_Y, 25),
	OSK_TEXT("9", 204, OSK_GRID_Y, 25),
	OSK_TEXT("0", 229, OSK_GRID_Y, 25),
	OSK_TEXT("-", 254, OSK_GRID_Y, 25),
	OSK_CHAR("Del", NSFB_KEY_BACKSPACE, 279, OSK_GRID_Y, 37),

	/* Leave the whole right-hand cell available for Enter. */
	OSK_CHAR("q", NSFB_KEY_q, 4, OSK_GRID_Y + OSK_ROW_HEIGHT, 25),
	OSK_CHAR("w", NSFB_KEY_w, 29, OSK_GRID_Y + OSK_ROW_HEIGHT, 25),
	OSK_CHAR("e", NSFB_KEY_e, 54, OSK_GRID_Y + OSK_ROW_HEIGHT, 25),
	OSK_CHAR("r", NSFB_KEY_r, 79, OSK_GRID_Y + OSK_ROW_HEIGHT, 25),
	OSK_CHAR("t", NSFB_KEY_t, 104, OSK_GRID_Y + OSK_ROW_HEIGHT, 25),
	OSK_CHAR("y", NSFB_KEY_y, 129, OSK_GRID_Y + OSK_ROW_HEIGHT, 25),
	OSK_CHAR("u", NSFB_KEY_u, 154, OSK_GRID_Y + OSK_ROW_HEIGHT, 25),
	OSK_CHAR("i", NSFB_KEY_i, 179, OSK_GRID_Y + OSK_ROW_HEIGHT, 25),
	OSK_CHAR("o", NSFB_KEY_o, 204, OSK_GRID_Y + OSK_ROW_HEIGHT, 25),
	OSK_CHAR("p", NSFB_KEY_p, 229, OSK_GRID_Y + OSK_ROW_HEIGHT, 25),
	OSK_CHAR("Enter", NSFB_KEY_RETURN, 254, OSK_GRID_Y + OSK_ROW_HEIGHT, 62),

	/* Common URL punctuation stays on the letters page. */
	OSK_CHAR("a", NSFB_KEY_a, 4, OSK_GRID_Y + 2 * OSK_ROW_HEIGHT, 26),
	OSK_CHAR("s", NSFB_KEY_s, 30, OSK_GRID_Y + 2 * OSK_ROW_HEIGHT, 26),
	OSK_CHAR("d", NSFB_KEY_d, 56, OSK_GRID_Y + 2 * OSK_ROW_HEIGHT, 26),
	OSK_CHAR("f", NSFB_KEY_f, 82, OSK_GRID_Y + 2 * OSK_ROW_HEIGHT, 26),
	OSK_CHAR("g", NSFB_KEY_g, 108, OSK_GRID_Y + 2 * OSK_ROW_HEIGHT, 26),
	OSK_CHAR("h", NSFB_KEY_h, 134, OSK_GRID_Y + 2 * OSK_ROW_HEIGHT, 26),
	OSK_CHAR("j", NSFB_KEY_j, 160, OSK_GRID_Y + 2 * OSK_ROW_HEIGHT, 26),
	OSK_CHAR("k", NSFB_KEY_k, 186, OSK_GRID_Y + 2 * OSK_ROW_HEIGHT, 26),
	OSK_CHAR("l", NSFB_KEY_l, 212, OSK_GRID_Y + 2 * OSK_ROW_HEIGHT, 26),
	OSK_TEXT("'", 238, OSK_GRID_Y + 2 * OSK_ROW_HEIGHT, 26),
	OSK_TEXT("=", 264, OSK_GRID_Y + 2 * OSK_ROW_HEIGHT, 26),
	OSK_TEXT("/", 290, OSK_GRID_Y + 2 * OSK_ROW_HEIGHT, 26),

	OSK_CHAR("z", NSFB_KEY_z, 8, OSK_GRID_Y + 3 * OSK_ROW_HEIGHT, 25),
	OSK_CHAR("x", NSFB_KEY_x, 33, OSK_GRID_Y + 3 * OSK_ROW_HEIGHT, 25),
	OSK_CHAR("c", NSFB_KEY_c, 58, OSK_GRID_Y + 3 * OSK_ROW_HEIGHT, 25),
	OSK_CHAR("v", NSFB_KEY_v, 83, OSK_GRID_Y + 3 * OSK_ROW_HEIGHT, 25),
	OSK_CHAR("b", NSFB_KEY_b, 108, OSK_GRID_Y + 3 * OSK_ROW_HEIGHT, 25),
	OSK_CHAR("n", NSFB_KEY_n, 133, OSK_GRID_Y + 3 * OSK_ROW_HEIGHT, 25),
	OSK_CHAR("m", NSFB_KEY_m, 158, OSK_GRID_Y + 3 * OSK_ROW_HEIGHT, 25),
	OSK_TEXT(",", 183, OSK_GRID_Y + 3 * OSK_ROW_HEIGHT, 26),
	OSK_TEXT(".", 209, OSK_GRID_Y + 3 * OSK_ROW_HEIGHT, 26),
	OSK_TEXT("?", 235, OSK_GRID_Y + 3 * OSK_ROW_HEIGHT, 26),
	OSK_TEXT("!", 261, OSK_GRID_Y + 3 * OSK_ROW_HEIGHT, 26),
	OSK_TEXT("@", 287, OSK_GRID_Y + 3 * OSK_ROW_HEIGHT, 29),

	OSK_CAPS(4, OSK_GRID_Y + 4 * OSK_ROW_HEIGHT, 54),
	{ "Shift", NSFB_KEY_LSHIFT, false, OSK_KEY_SHIFT, 58,
		OSK_GRID_Y + 4 * OSK_ROW_HEIGHT, 55, OSK_KEY_H, NULL, 0 },
	OSK_CHAR("", NSFB_KEY_SPACE, 113, OSK_GRID_Y + 4 * OSK_ROW_HEIGHT, 101),
	OSK_LANGUAGE(214, OSK_GRID_Y + 4 * OSK_ROW_HEIGHT, 102, OSK_KEY_H),

	OSK_ACTIONS,

	{ NULL, 0, false, OSK_KEY_CHAR, 0, 0, 0, 0, NULL, 0 }
};

/* Several letters share each key in the compact layout. */
#define OSK_MULTITAP(group, x, y) \
	{ group, 0, false, OSK_KEY_MULTITAP, x, y, 70, 28, NULL, 0 }

static struct osk_key osk_phone[] = {
	OSK_LAYER_TALL("Abc", OSK_PAGE_PHONE, 3, 104, 49, 55),
	OSK_LAYER_TALL("123", OSK_PAGE_NUMBERS, 3, 160, 49, 55),
	OSK_MULTITAP(".,?@", 53, 104),
	OSK_MULTITAP("abc", 123, 104),
	OSK_MULTITAP("def", 193, 104),
	OSK_MULTITAP("ghi", 53, 132),
	OSK_MULTITAP("jkl", 123, 132),
	OSK_MULTITAP("mno", 193, 132),
	OSK_MULTITAP("pqrs", 53, 160),
	OSK_MULTITAP("tuv", 123, 160),
	OSK_MULTITAP("wxyz", 193, 160),
	OSK_CAPS(53, 188, 70),
	OSK_CHAR("", NSFB_KEY_SPACE, 123, 188, 70),
	OSK_LANGUAGE(193, 188, 70, 27),
	{ "Del", NSFB_KEY_BACKSPACE, false, OSK_KEY_CHAR, 264, 104, 53, 28, NULL, 0 },
	{ "Enter", NSFB_KEY_RETURN, false, OSK_KEY_CHAR, 264, 132, 53, 56, NULL, 0 },
	{ "→", NSFB_KEY_SPACE, false, OSK_KEY_CHAR, 264, 188, 53, 27, NULL, 0 },
	OSK_ACTIONS,
	{ NULL, 0, false, OSK_KEY_CHAR, 0, 0, 0, 0, NULL, 0 }
};

static struct osk_key osk_numbers[] = {
	OSK_LAYER_TALL("Abc", OSK_PAGE_PHONE, 3, 104, 49, 55),
	OSK_LAYER_TALL("123", OSK_PAGE_NUMBERS, 3, 160, 49, 55),
	OSK_TEXT_TALL("1", 53, 104, 70, 28),
	OSK_TEXT_TALL("2", 123, 104, 70, 28),
	OSK_TEXT_TALL("3", 193, 104, 70, 28),
	OSK_TEXT_TALL("4", 53, 132, 70, 28),
	OSK_TEXT_TALL("5", 123, 132, 70, 28),
	OSK_TEXT_TALL("6", 193, 132, 70, 28),
	OSK_TEXT_TALL("7", 53, 160, 70, 28),
	OSK_TEXT_TALL("8", 123, 160, 70, 28),
	OSK_TEXT_TALL("9", 193, 160, 70, 28),
	OSK_TEXT_TALL("0", 123, 188, 70, 27),
	OSK_LANGUAGE(193, 188, 70, 27),
	{ "Del", NSFB_KEY_BACKSPACE, false, OSK_KEY_CHAR, 264, 104, 53, 28, NULL, 0 },
	{ "Enter", NSFB_KEY_RETURN, false, OSK_KEY_CHAR, 264, 132, 53, 56, NULL, 0 },
	{ "→", NSFB_KEY_SPACE, false, OSK_KEY_CHAR, 264, 188, 53, 27, NULL, 0 },
	OSK_ACTIONS,
	{ NULL, 0, false, OSK_KEY_CHAR, 0, 0, 0, 0, NULL, 0 }
};

struct osk_language {
	const char *name;
	const char *code;
};

static const struct osk_language osk_languages[] = {
	{ "English", "EN" }, { "French", "FR" },
	{ "German", "DE" }, { "Spanish", "ES" },
	{ "Italian", "IT" }, { "Dutch", "NL" },
	{ "Portuguese", "PT" }, { "Russian", "RU" }
};

/* The character grid stays independent of the prediction language. */
static const char *const osk_grid_chars[][OSK_GRID_KEYS] = {
	{
		"à", "á", "â", "ã", "ä", "å", "æ", "ç", "è",
		"é", "ê", "ë", "ì", "í", "î", "ï", "ð", "ñ",
		"ò", "ó", "ô", "õ", "ö", "ø", "œ", "ù", "ú",
		"û", "ü", "ý", "ÿ", "þ", "ß"
	}, {
		"š", "ž", "ā", "ă", "ą", "ć", "č", "ď", "đ",
		"ē", "ě", "ė", "ę", "ğ", "ģ", "ǵ", "ħ", "ī",
		"į", "ı", "ĳ", "ǰ", "ķ", "ĺ", "ļ", "ľ", "ł",
		"ń", "ņ", "ň", "ő", "ŕ", "ř", "ś", "ş", "ť"
	}, {
		"й", "ц", "у", "к", "е", "н", "г", "ш", "щ",
		"з", "х", "ф", "ы", "в", "а", "п", "р", "о",
		"л", "д", "ж", "э", "я", "ч", "с", "м", "и",
		"т", "ь", "б", "ю", "ё", "ъ"
	}, {
		"`", "~", "-", "_", "=", "+", "[", "]", "{",
		"}", ":", ";", "\x22", "'", ",", ".", "<", ">",
		"/", "?", "\x5c", "|", "!", "@", "#", "$", "%",
		"^", "&", "*", "(", ")", "¿", "¡", "«", "»"
	}, {
		"あ", "い", "う", "え", "お", "か", "き", "く", "け",
		"こ", "さ", "し", "す", "せ", "そ", "た", "ち", "つ",
		"て", "と", "な", "に", "ぬ", "ね", "の", "は", "ひ",
		"ふ", "へ", "ほ", "ま", "み", "む", "め", "も", "ー"
	}, {
		"や", "ゆ", "よ", "ら", "り", "る", "れ", "ろ", "わ",
		"を", "ん", "ぁ", "ぃ", "ぅ", "ぇ", "ぉ", "っ", "ゃ",
		"ゅ", "ょ", "゛", "゜", "、", "。", "！", "？"
	}
};

#define OSK_GRID_PAGES (sizeof(osk_grid_chars) / sizeof(osk_grid_chars[0]))

static const struct osk_key osk_grid_controls[] = {
	OSK_CHAR("Del", NSFB_KEY_BACKSPACE, 251, 104, 36),
	{ "Enter", NSFB_KEY_RETURN, false, OSK_KEY_CHAR, 251, 126, 36, 66, NULL, 0 },
	{ "◀", 0, false, OSK_KEY_GRID_STEP, 0, 132, 29, 60, NULL, -1 },
	{ "▶", 0, false, OSK_KEY_GRID_STEP, 291, 132, 29, 60, NULL, 1 },
	OSK_CAPS(35, 192, 55),
	OSK_CHAR("", NSFB_KEY_SPACE, 90, 192, 140),
	{ "", 0, false, OSK_KEY_GRID_COUNT, 230, 192, 57, OSK_KEY_H, NULL, 0 },
	OSK_ACTIONS,
	{ NULL, 0, false, OSK_KEY_CHAR, 0, 0, 0, 0, NULL, 0 }
};

static struct osk_key osk_grid[OSK_GRID_KEYS +
		sizeof(osk_grid_controls) / sizeof(osk_grid_controls[0])];
static struct osk_key *osk_pages[] = {
	osk_letters, osk_grid, osk_phone, osk_numbers
};

static fbtk_widget_t *osk;
static fbtk_widget_t *osk_text; /* displays the text being edited */
static fbtk_widget_t *osk_strip_text;
static fbtk_widget_t *osk_suggestion_arrows[2];
static fbtk_widget_t *osk_language_menu;
static const struct osk_language *osk_language = &osk_languages[0];
static const struct osk_language *osk_dictionary_language;
static char *osk_dictionary;
static char osk_suggestions[OSK_SUGGESTIONS][OSK_WORD_BYTES];
static size_t osk_prefix_length;
static size_t osk_suggestion_count;
static size_t osk_suggestion_first;
static bool osk_composing;
static size_t osk_composition_start;
static fbtk_widget_t *osk_pressed;
static struct osk_key *osk_repeat_key; /* key held down for auto-repeat */
static struct osk_key *osk_flash_key; /* key highlighted after release */
static bool osk_address_selected;
static int osk_text_scroll; /* horizontal scroll of the text area */
static int osk_page;
static int osk_grid_page;
static bool osk_shift;
static bool osk_caps;
static struct osk_key *osk_multitap_key;
static fbtk_widget_t *osk_multitap_input;
static size_t osk_multitap_caret;
static size_t osk_multitap_index;

static int osk_key_click(fbtk_widget_t *widget, fbtk_callback_info *cbi);

/* scale a design coordinate to the osk window */
static int
osk_scale_x(int value)
{
	return value * fbtk_get_width(osk) / OSK_WIDTH;
}

static int
osk_scale_y(int value)
{
	return value * fbtk_get_height(osk) / OSK_HEIGHT;
}

static void
osk_draw_label(nsfb_t *nsfb, nsfb_bbox_t *box, const char *label, colour ink)
{
	struct redraw_context ctx = {
		.interactive = true,
		.plot = &fb_plotters
	};
	plot_font_style_t style = {
		.family = PLOT_FONT_FAMILY_SANS_SERIF,
		.weight = 400,
		.flags = FB_FONT_FLAG_ANTIALIAS,
		.foreground = ink
	};
	int px = (box->y1 - box->y0) * 2 / 3;
	int maxw = (box->x1 - box->x0) - 6;
	int width = 0;
	int len = strlen(label);
	int x, y;

	(void)nsfb;

	if (len == 0)
		return;
	if (len == 1 && isalnum((unsigned char)label[0]) && px > 13)
		px = 13;
	if (px > 15)
		px = 15;

	while (px > 8) {
		style.size = px * PLOT_STYLE_SCALE * 72 / FBTK_DPI;
		if (fb_font_width(&style, label, len, &width) != NSERROR_OK)
			return;
		if (width <= maxw)
			break;
		px--;
	}

	x = box->x0 + (box->x1 - box->x0 - width) / 2;
	y = box->y0 + (box->y1 - box->y0 + px) / 2 - 2;
	ctx.plot->text(&ctx, &style, x, y, label, len);
}

static void
osk_draw_key_face(nsfb_t *nsfb, nsfb_bbox_t *box,
		const struct osk_face *face, bool pressed, bool joined)
{
	/* Neighboring key faces share a single seam. */
	const int inset = joined ? 0 : 1;
	nsfb_bbox_t center = { box->x0 + inset, box->y0 + inset,
			box->x1 - 1, box->y1 - 1 };

	nsfb_plot_rectangle_fill(nsfb, box, face->edge);
	if (center.x0 < center.x1 && center.y0 < center.y1)
		fbtk_plot_vertical_gradient(nsfb, &center,
				pressed ? face->bottom : face->top,
				pressed ? face->top : face->bottom);
}

static bool
osk_draw_key_icon(nsfb_t *surface, const nsfb_bbox_t *box,
		const struct osk_key *key, colour ink)
{
	const int x = (box->x0 + box->x1) / 2;
	const int y = (box->y0 + box->y1) / 2;

	if (key->kind == OSK_KEY_NEXT_LAYOUT) {
		nsfb_bbox_t outline = { x - 10, y - 6, x + 10, y + 6 };
		nsfb_bbox_t space = { x - 5, y + 2, x + 5, y + 3 };
		const colour caps = 0xFFF5F5F2;

		fbtk_plot_rounded_gradient(surface, outline.x0, outline.y0,
				outline.x1 - outline.x0, outline.y1 - outline.y0, 2, ink, ink);
		for (int row = 0; row < 2; row++) {
			for (int col = 0; col < 5; col++) {
				const int kx = x - 7 + 3 * col;
				const int ky = y - 3 + 2 * row;
				nsfb_bbox_t dot = { kx, ky, kx + 2, ky + 1 };

				nsfb_plot_rectangle_fill(surface, &dot, caps);
			}
		}
		nsfb_plot_rectangle_fill(surface, &space, caps);
	} else if (key->kind == OSK_KEY_SHIFT) {
		const int up[] = { x, y - 7, x + 7, y + 1, x + 3, y + 1,
				x + 3, y + 7, x - 3, y + 7, x - 3, y + 1, x - 7, y + 1 };
		nsfb_plot_polygon(surface, up, 7, ink);
	} else if (key->kind == OSK_KEY_CHAR && key->code == NSFB_KEY_BACKSPACE) {
		const int back[] = { x - 10, y, x - 3, y - 6, x - 3, y - 2,
				x + 9, y - 2, x + 9, y + 2, x - 3, y + 2, x - 3, y + 6 };
		nsfb_plot_polygon(surface, back, 7, ink);
	} else if (key->kind == OSK_KEY_CHAR && key->code == NSFB_KEY_RETURN) {
		const int enter[] = { x - 9, y + 2, x - 3, y - 4, x - 3, y,
				x + 5, y, x + 5, y - 5, x + 9, y - 5,
				x + 9, y + 4, x - 3, y + 4, x - 3, y + 8 };
		nsfb_plot_polygon(surface, enter, 9, ink);
	} else {
		return false;
	}
	return true;
}

static bool
osk_key_is_letter(const struct osk_key *key)
{
	return key->kind == OSK_KEY_CHAR &&
			key->code >= NSFB_KEY_a && key->code <= NSFB_KEY_z;
}

static bool
osk_key_disabled(const struct osk_key *key)
{
	if (key->kind == OSK_KEY_GRID_CHAR)
		return osk_grid_chars[osk_grid_page][key->page] == NULL;
	if (key->kind == OSK_KEY_CHAR && key->code == NSFB_KEY_RETURN)
		return !osk_composing;
	if (key->kind == OSK_KEY_CHAR && key->code == NSFB_KEY_SPACE && key->label[0]) {
		fbtk_widget_t *input = fbtk_get_root_widget(osk)->u.root.input;

		return input == NULL || input->type != FB_WIDGET_TYPE_TEXT || input->u.text.len == 0;
	}
	return false;
}

static const char *
osk_key_text(const struct osk_key *key)
{
	static const char *const shifted_number[] = {
		")", "!", "£", "€", "$", "%", "^", "&", "*", "("
	};
	const char c = key->label[0];

	if (!osk_shift || osk_page != OSK_PAGE_LETTERS || key->kind != OSK_KEY_TEXT)
		return key->label;
	if (c >= '0' && c <= '9')
		return shifted_number[c - '0'];
	switch (c) {
	case '\'': return "\"";
	case '=': return "+";
	case '/': return "|";
	case ',': return "<";
	case '.': return ">";
	case '?': return ";";
	case '!': return ":";
	case '@': return "#";
	default: return key->label;
	}
}

static void
osk_grid_label(const struct osk_key *key, char label[5])
{
	const char *letter = osk_grid_chars[osk_grid_page][key->page];

	label[0] = '\0';
	if (letter == NULL)
		return;
#ifdef WITH_UTF8PROC
	if (osk_shift != osk_caps) {
		uint32_t cp = utf8_to_ucs4(letter, strlen(letter));
		size_t length = utf8proc_encode_char(utf8proc_toupper(cp),
				(utf8proc_uint8_t *)label);

		label[length] = '\0';
		return;
	}
#endif
	memcpy(label, letter, strlen(letter) + 1);
}

static void
osk_draw_language_key(nsfb_t *surface, nsfb_bbox_t *box, colour ink)
{
	const int x = box->x0 + 7;
	const int y = (box->y0 + box->y1) / 2;
	nsfb_bbox_t book = { x, y - 6, x + 12, y + 6 };
	nsfb_bbox_t spine = { x + 3, y - 5, x + 4, y + 5 };
	nsfb_bbox_t label = { x + 13, box->y0, box->x1, box->y1 };
	const char *name = osk_page == OSK_PAGE_LETTERS ? osk_language->name : osk_language->code;

	nsfb_plot_rectangle(surface, &book, 1, ink, false, false);
	nsfb_plot_rectangle_fill(surface, &spine, ink);
	osk_draw_label(surface, &label, name, ink);
}

static int
osk_key_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct osk_key *key = fbtk_get_userpw(widget);
	nsfb_t *nsfb = fbtk_get_nsfb(widget);
	nsfb_bbox_t box;
	const struct osk_face *face;
	bool selected;
	bool pressed;

	(void)cbi;

	if (key == NULL)
		return 0;

	pressed = osk_pressed == widget;
	selected = (key->kind == OSK_KEY_SHIFT && osk_shift) ||
			(key->kind == OSK_KEY_CAPS && osk_caps) ||
			(key->kind == OSK_KEY_LAYER && key->page == osk_page) ||
			key->kind == OSK_KEY_GRID_COUNT;

	if (osk_key_disabled(key)) {
		face = &osk_disabled;
		pressed = false;
	} else if (key->kind == OSK_KEY_OK) {
		face = &osk_submit_face;
	} else if (key->kind == OSK_KEY_CANCEL) {
		face = &osk_cancel_face;
	} else if (key->kind == OSK_KEY_NEXT_LAYOUT) {
		face = &osk_cancel_face;
	} else if (selected) {
		face = &osk_active;
	} else if (pressed) {
		face = &osk_pressed_face;
	} else {
		bool modifier = key->kind == OSK_KEY_SHIFT ||
				key->kind == OSK_KEY_CAPS ||
				key->kind == OSK_KEY_LAYER ||
				key->kind == OSK_KEY_GRID_STEP ||
				key->kind == OSK_KEY_LANGUAGE ||
				key->code == NSFB_KEY_BACKSPACE ||
				key->code == NSFB_KEY_RETURN ||
				key->code == NSFB_KEY_SPACE;

		face = modifier ? &osk_modifier : &osk_normal;
	}

	fbtk_get_bbox(widget, &box);
	nsfb_claim(nsfb, &box);
	nsfb_plot_set_clip(nsfb, &box);
	osk_draw_key_face(nsfb, &box, face, pressed, true);
	if (osk_shift != osk_caps && osk_key_is_letter(key)) {
		char label[] = { 'A' + key->code - NSFB_KEY_a, '\0' };

		osk_draw_label(nsfb, &box, label, face->ink);
	} else if (key->kind == OSK_KEY_GRID_CHAR) {
		char label[5];

		osk_grid_label(key, label);
		osk_draw_label(nsfb, &box, label, face->ink);
	} else if (key->kind == OSK_KEY_GRID_COUNT) {
		char label[16];

		snprintf(label, sizeof(label), "%d/%zu", osk_grid_page + 1, OSK_GRID_PAGES);
		osk_draw_label(nsfb, &box, label, face->ink);
	} else if (key->kind == OSK_KEY_LANGUAGE) {
		osk_draw_language_key(nsfb, &box, face->ink);
	} else if (!osk_draw_key_icon(nsfb, &box, key, face->ink)) {
		osk_draw_label(nsfb, &box, osk_key_text(key), face->ink);
	}
	nsfb_update(nsfb, &box);

	return 0;
}

/* Guide text of the original TextArea_01 (the Keyboard_Guide_* message
 * keys; texts taken from the 3DS browser message files). */
static const char *
osk_guide_text(fbtk_widget_t *input)
{
	const char *hint = NULL;

	if (input != NULL && input->type == FB_WIDGET_TYPE_TEXT)
		hint = input->u.text.hint;

	if (hint == NULL)
		return "Please enter text.";

	if (strstr(hint, "URL") != NULL || strstr(hint, "url") != NULL ||
			strstr(hint, "address") != NULL ||
			strstr(hint, "web") != NULL)
		return "Enter a URL or search term";
	if (strcmp(hint, "Title") == 0 || strcmp(hint, "Address") == 0)
		return hint;
	if (strstr(hint, "assword") != NULL)
		return "Please enter your password.";
	if (strstr(hint, "ser") != NULL)
		return "Please enter your user name.";
	return "Please enter text.";
}

/*
 * URL / search decision of the omnibox, mirroring the predicates gui.c
 * uses for submission (fb_text_is_address, fb_text_has_hostname).  The
 * osk only needs the decision, so the checks are kept local.
 */
static bool
osk_text_looks_like_url(const char *text)
{
	const char *end;
	const char *suffix = NULL;
	const char *p;

	if (text == NULL || text[0] == '\0')
		return false;

	if (strncasecmp(text, "http://", 7) == 0 ||
			strncasecmp(text, "https://", 8) == 0 ||
			strncasecmp(text, "file://", 7) == 0 ||
			strncasecmp(text, "ftp://", 6) == 0 ||
			strncasecmp(text, "ftps://", 7) == 0 ||
			strncasecmp(text, "about:", 6) == 0 ||
			strncasecmp(text, "data:", 5) == 0 ||
			strncasecmp(text, "sdmc:", 5) == 0 ||
			strncasecmp(text, "romfs:", 6) == 0)
		return true;

	/* anything with whitespace is a search phrase, not a host */
	if (strpbrk(text, " \t\r\n") != NULL)
		return false;

	/* a dotted host name with an alphabetic top level domain */
	end = text + strcspn(text, "/:?#");
	if (*text == '.')
		return false;
	for (p = text; p < end; p++) {
		if (*p == '.') {
			if (p == text || p[-1] == '.' || p[-1] == '-')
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
	return true;
}

/* True while the focused field is a search context: a search box, or a
 * URL field whose contents are not a URL (the original Omnibox logic). */
static bool
osk_search_context(fbtk_widget_t *input)
{
	const char *hint;
	const char *text;

	if (input == NULL || input->type != FB_WIDGET_TYPE_TEXT)
		return false;

	hint = input->u.text.hint;
	if (hint != NULL && (strstr(hint, "assword") != NULL ||
			strstr(hint, "ser") != NULL))
		return false;

	text = input->u.text.text;
	if (text == NULL || text[0] == '\0')
		return hint != NULL && strncmp(hint, "Search", 6) == 0;

	return !osk_text_looks_like_url(text);
}

/* Label of the submit key: the original omnibox button switches between
 * Keyboard_Omnibox_OpenUrl ("Open") and Keyboard_Omnibox_Search
 * ("Search") depending on whether the text resolves as a URL. */
static const char *
osk_submit_label(fbtk_widget_t *input)
{
	const char *hint;

	if (input != NULL && input->type == FB_WIDGET_TYPE_TEXT) {
		hint = input->u.text.hint;
		if (hint != NULL && strncmp(hint, "Page ", 5) == 0)
			return "Submit";
		if (hint != NULL && (strcmp(hint, "Title") == 0 || strcmp(hint, "Address") == 0))
			return "OK";
		if (hint != NULL && (strstr(hint, "URL") != NULL ||
				strstr(hint, "address") != NULL ||
				strstr(hint, "web") != NULL))
			return osk_text_looks_like_url(input->u.text.text) ?
					"Open" : "Search";
	}

	return osk_search_context(input) ? "Search" : "OK";
}

static bool
osk_url_input(fbtk_widget_t *input)
{
#ifdef __3DS__
	return input && input->type == FB_WIDGET_TYPE_TEXT && input->u.text.hint &&
			!strcmp(input->u.text.hint, "Enter web address");
#else
	return false;
#endif
}

/* Redraw the text being edited (mirrors the focused input widget) and
 * draw its caret, since the input widget itself is hidden by the osk. */
static int
osk_text_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	nsfb_t *nsfb = fbtk_get_nsfb(widget);
	nsfb_bbox_t box;
	nsfb_bbox_t caret;
	struct redraw_context ctx = {
		.interactive = true,
		.plot = &fb_plotters
	};
	plot_font_style_t style = {
		.family = PLOT_FONT_FAMILY_SANS_SERIF,
		.weight = 400,
		.flags = FB_FONT_FLAG_ANTIALIAS,
		.foreground = OSK_COL_TEXT_INK
	};
	fbtk_widget_t *input;
	const char *text = "";
	char *mask = NULL;
	size_t length = 0;
	size_t idx = 0;
	int px;
	int padding;
	int caret_x = 0;
	int view_w;
	int scroll;
	int baseline;
	const int margin = 6;

	(void)cbi;

	fbtk_get_bbox(widget, &box);
	nsfb_claim(nsfb, &box);
	nsfb_plot_set_clip(nsfb, &box);
	input = fbtk_get_root_widget(widget)->u.root.input;
	bool url = osk_url_input(input);
	nsfb_plot_rectangle_fill(nsfb, &box, url ? 0xffe0e6e7 : OSK_COL_TEXT_BG);
	for (int line = url ? 23 : 22; line < OSK_EDIT_BAR_Y; line += 18) {
		const int y = box.y0 + osk_scale_y(line);

		for (int x = box.x0; x < box.x1; x += 4) {
			nsfb_bbox_t dash = { x, y, x + 2, y + 1 };

			nsfb_plot_rectangle_fill(nsfb, &dash, url ? 0xffb9b9b9 : OSK_COL_PAPER_RULE);
		}
	}

	px = osk_scale_y(url ? 14 : 15);
	if (px < 9)
		px = 9;
	style.size = px * PLOT_STYLE_SCALE * 72 / FBTK_DPI;
	padding = osk_scale_x(url ? 20 : 10);
	if (input != NULL && input->type == FB_WIDGET_TYPE_TEXT &&
			input->u.text.text != NULL) {
		text = input->u.text.text;
		length = input->u.text.len;
		idx = input->u.text.idx;
		if (idx > length)
			idx = length;
		if (input->u.text.hint != NULL && strcmp(input->u.text.hint, "Page password") == 0) {
			mask = malloc(length + 1);
			if (mask == NULL) {
				length = idx = 0;
				text = "";
			} else {
				memset(mask, '*', length);
				mask[length] = '\0';
				text = mask;
			}
		}
	}

	fb_font_width(&style, text, idx, &caret_x);

	/* Minimal horizontal scroll: keep the caret visible with a small
	 * margin instead of always pinning it to the right edge, so the
	 * view never scrolls further than it has to. */
	view_w = (box.x1 - box.x0) - 2 * padding;
	if (caret_x - osk_text_scroll > view_w - margin) {
		osk_text_scroll = caret_x - view_w + margin;
	} else if (caret_x - osk_text_scroll < margin) {
		osk_text_scroll = caret_x - margin;
	}
	if (osk_text_scroll < 0)
		osk_text_scroll = 0;
	if (osk_address_selected)
		osk_text_scroll = 0;
	scroll = osk_text_scroll;

	baseline = box.y0 + osk_scale_y(url ? 19 : 18);
	#ifdef __3DS__
	if (url && length == 0) {
		gui_3ds_url_guide(widget);
		nsfb_update(nsfb, &box);
		return 0;
	}
#endif
	if (length == 0) {
		/* empty field: show the original guide text */
		const char *guide = osk_guide_text(input);

		style.foreground = OSK_COL_GUIDE;
		ctx.plot->text(&ctx, &style, box.x0 + padding, baseline,
			       guide, strlen(guide));
	} else if (osk_address_selected) {
		int width = 0;
		fb_font_width(&style, text, length, &width);
		nsfb_bbox_t selected = { box.x0 + padding, baseline - px,
				box.x0 + padding + width, baseline + 3 };
		nsfb_plot_rectangle_fill(nsfb, &selected, 0xffa4dc62);
		ctx.plot->text(&ctx, &style, box.x0 + padding, baseline, text, length);
	} else if (osk_composing && osk_composition_start < idx) {
		int prefix_width = 0;
		int x = box.x0 + padding - scroll;

		fb_font_width(&style, text, osk_composition_start, &prefix_width);
		ctx.plot->text(&ctx, &style, x, baseline, text, osk_composition_start);
		style.foreground = url ? 0xff0000ff : OSK_COL_COMPOSING;
		ctx.plot->text(&ctx, &style, x + prefix_width, baseline,
				text + osk_composition_start, idx - osk_composition_start);
		style.foreground = OSK_COL_TEXT_INK;
		if (idx < length)
			ctx.plot->text(&ctx, &style, x + caret_x, baseline, text + idx, length - idx);
	} else {
		ctx.plot->text(&ctx, &style,
			       box.x0 + padding - scroll, baseline, text, length);
	}

	caret.x0 = box.x0 + padding + caret_x - scroll;
	caret.x1 = caret.x0 + (url ? 1 : 2);
	caret.y0 = baseline - px;
	caret.y1 = baseline + 3;
	if (length != 0 && !osk_address_selected)
		nsfb_plot_rectangle_fill(nsfb, &caret, url ? 0xff0000ff : OSK_COL_TEXT_INK);

	free(mask);
	nsfb_update(nsfb, &box);

	return 0;
}

static fbtk_widget_t *
osk_readable_input(fbtk_widget_t *widget)
{
	fbtk_widget_t *input = fbtk_get_root_widget(widget)->u.root.input;

	if (input == NULL || input->type != FB_WIDGET_TYPE_TEXT ||
	    (input->u.text.hint != NULL && strstr(input->u.text.hint, "assword") != NULL))
		return NULL;
	return input;
}

static void
osk_load_dictionary(void)
{
	FILE *file;
	char path[40];
	long length;

	if (osk_dictionary_language == osk_language)
		return;
	free(osk_dictionary);
	osk_dictionary = NULL;
	osk_dictionary_language = osk_language;
	snprintf(path, sizeof(path), "romfs:/keyboard/%c%c.txt",
			tolower((unsigned char)osk_language->code[0]),
			tolower((unsigned char)osk_language->code[1]));
	file = fopen(path, "rb");
	if (file == NULL)
		return;
	if (fseek(file, 0, SEEK_END) == 0 && (length = ftell(file)) > 0 &&
	    length <= 512 * 1024 && fseek(file, 0, SEEK_SET) == 0) {
		char *words = malloc((size_t)length + 1);

		if (words != NULL && fread(words, 1, length, file) == (size_t)length) {
			words[length] = '\0';
			osk_dictionary = words;
		} else {
			free(words);
		}
	}
	fclose(file);
}

/* A prediction completes a space-delimited word at the caret. URL components,
 * punctuation, and words with a suffix after the caret are left untouched. */
static size_t
osk_word_prefix(const fbtk_widget_t *input, char prefix[OSK_WORD_BYTES])
{
	const char *text = input->u.text.text;
	size_t start = input->u.text.idx;
	size_t end = start;
	size_t length = 0;

	if (end < input->u.text.len && text[end] != ' ')
		return 0;
	while (start > 0 && text[start - 1] != ' ')
		start--;
	if (end - start < 2 || end - start >= OSK_WORD_BYTES)
		return 0;

	while (start < end) {
#ifdef WITH_UTF8PROC
		uint32_t cp = utf8_to_ucs4(text + start, end - start);
		utf8proc_category_t category = utf8proc_category(cp);

		if (category < UTF8PROC_CATEGORY_LU || category > UTF8PROC_CATEGORY_LO)
			return 0;
		if (length >= OSK_WORD_BYTES - 4)
			return 0;
		length += utf8proc_encode_char(utf8proc_tolower(cp),
				(utf8proc_uint8_t *)prefix + length);
		start = utf8_next(text, end, start);
#else
		unsigned char cp = text[start++];

		if (cp >= 128 || !isalpha(cp))
			return 0;
		prefix[length++] = tolower(cp);
#endif
	}
	return length;
}

static void
osk_update_suggestions(void)
{
	fbtk_widget_t *input = osk_readable_input(osk);
	char prefix[OSK_WORD_BYTES];
	const char *word;

	osk_suggestion_count = 0;
	osk_suggestion_first = 0;
	if (!osk_composing || input == NULL || input->u.text.len == 0)
		return;
	osk_prefix_length = osk_word_prefix(input, prefix);
	if (osk_prefix_length == 0)
		return;
	osk_load_dictionary();
	if (osk_dictionary == NULL)
		return;

	for (word = osk_dictionary; *word != '\0'; ) {
		const char *end = strchr(word, '\n');
		size_t length;

		if (end == NULL)
			break;
		length = end - word;
		if (length > osk_prefix_length && length < OSK_WORD_BYTES &&
		    memcmp(word, prefix, osk_prefix_length) == 0) {
			char *suggestion = osk_suggestions[osk_suggestion_count++];

			memcpy(suggestion, word, length);
			suggestion[length] = '\0';
			if (osk_suggestion_count == OSK_SUGGESTIONS)
				break;
		}
		word = end + 1;
	}
}

static int
osk_strip_text_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t box;
	int width;

	(void)cbi;
	fbtk_get_bbox(widget, &box);
	nsfb_claim(surface, &box);
	nsfb_plot_set_clip(surface, &box);
	nsfb_plot_rectangle_fill(surface, &box, OSK_COL_EDIT_BAR);
	if (osk_suggestion_count == 0) {
		fbtk_widget_t *input = osk_readable_input(widget);
		nsfb_bbox_t copy = { box.x0, box.y0, box.x0 + osk_scale_x(57), box.y1 };
		nsfb_bbox_t paste = { copy.x1, box.y0, copy.x1 + osk_scale_x(57), box.y1 };
		const bool can_copy = !osk_composing && input != NULL && input->u.text.len != 0;
		const bool can_paste = !osk_composing && framebuffer_clipboard_has_text();
		const struct osk_face *copy_face = can_copy ? &osk_strip_face : &osk_strip_disabled;
		const struct osk_face *paste_face = can_paste ? &osk_strip_face : &osk_strip_disabled;

		osk_draw_key_face(surface, &copy, copy_face, false, false);
		osk_draw_key_face(surface, &paste, paste_face, false, false);
		osk_draw_label(surface, &copy, "Copy", copy_face->ink);
		osk_draw_label(surface, &paste, "Paste", paste_face->ink);
	}

	width = (box.x1 - box.x0) / OSK_SUGGESTIONS_PER_PAGE;
	for (size_t i = 0; i < OSK_SUGGESTIONS_PER_PAGE &&
			osk_suggestion_first + i < osk_suggestion_count; i++) {
		nsfb_bbox_t cell = { box.x0 + (int)i * width, box.y0,
				box.x0 + (int)(i + 1) * width, box.y1 };

		nsfb_plot_set_clip(surface, &cell);
		osk_draw_label(surface, &cell, osk_suggestions[osk_suggestion_first + i],
				OSK_COL_STRIP_INK);
	}
	nsfb_plot_set_clip(surface, NULL);
	nsfb_update(surface, &box);
	return 0;
}

/* Update the submit key label for the current field contents. */
static void
osk_update_submit_label(void)
{
	struct osk_key *keys = osk_pages[osk_page];
	fbtk_widget_t *input;
	const char *label;
	int i;

	if (osk == NULL)
		return;

	input = fbtk_get_root_widget(osk)->u.root.input;
	label = osk_submit_label(input);

	for (i = 0; keys[i].label != NULL; i++) {
		if (keys[i].kind != OSK_KEY_OK)
			continue;
		if (keys[i].label != label) {
			keys[i].label = label;
			if (keys[i].widget != NULL)
				fbtk_request_redraw(keys[i].widget);
		}
		break;
	}
}

/* ask the text area to repaint from the focused widget */
static void
osk_redraw_strip(void)
{
	fbtk_request_redraw(osk_strip_text);
	fbtk_request_redraw(osk_suggestion_arrows[0]);
	fbtk_request_redraw(osk_suggestion_arrows[1]);
}

static void
osk_update_text(void)
{
	fbtk_widget_t *input;
	struct osk_key *keys;

	if (osk == NULL || osk_text == NULL || !osk->mapped)
		return;

	input = fbtk_get_root_widget(osk)->u.root.input;
	if (input == NULL || input->type != FB_WIDGET_TYPE_TEXT ||
	    input->u.text.idx <= osk_composition_start)
		osk_composing = false;
	osk_update_submit_label();
	fbtk_request_redraw(osk_text);
	osk_update_suggestions();
	osk_redraw_strip();
	keys = osk_pages[osk_page];
	for (int i = 0; keys[i].label != NULL; i++) {
		if (keys[i].widget != NULL && keys[i].kind == OSK_KEY_CHAR &&
		    (keys[i].code == NSFB_KEY_RETURN ||
		     (keys[i].code == NSFB_KEY_SPACE && keys[i].label[0])))
			fbtk_request_redraw(keys[i].widget);
	}
}

static void
osk_redraw_case(void)
{
	struct osk_key *keys = osk_pages[osk_page];
	int i;

	for (i = 0; keys[i].label != NULL; i++) {
		if ((keys[i].kind == OSK_KEY_SHIFT || keys[i].kind == OSK_KEY_CAPS ||
		    keys[i].kind == OSK_KEY_GRID_CHAR || keys[i].kind == OSK_KEY_TEXT ||
		    osk_key_is_letter(&keys[i])) &&
				keys[i].widget != NULL)
			fbtk_request_redraw(keys[i].widget);
	}
}

static void
osk_set_shift(bool shift)
{
	nsfb_event_t event;

	if (osk_shift == shift)
		return;

	osk_shift = shift;
	event.value.keycode = NSFB_KEY_LSHIFT;
	if (shift) {
		event.type = NSFB_EVENT_KEY_DOWN;
	} else {
		event.type = NSFB_EVENT_KEY_UP;
	}
	fbtk_input(osk, &event);
	osk_redraw_case();
}

static void
osk_send_key(fbtk_widget_t *widget, int code, bool shifted)
{
	nsfb_event_t event;
	bool press_shift = shifted && !osk_shift;

	if (press_shift) {
		event.type = NSFB_EVENT_KEY_DOWN;
		event.value.keycode = NSFB_KEY_LSHIFT;
		fbtk_input(widget, &event);
	}

	event.type = NSFB_EVENT_KEY_DOWN;
	event.value.keycode = code;
	fbtk_input(widget, &event);

	if (press_shift) {
		event.type = NSFB_EVENT_KEY_UP;
		event.value.keycode = NSFB_KEY_LSHIFT;
		fbtk_input(widget, &event);
	}
}

/* auto-repeat for a held key (backspace deletes continuously) */
static void
osk_repeat_cb(void *pw)
{
	struct osk_key *key = pw;

	if (key == NULL || key->widget == NULL ||
			osk_pressed != key->widget)
		return;

	osk_send_key(key->widget, key->code, false);
	osk_update_text();
	framebuffer_schedule(OSK_REPEAT_RATE, osk_repeat_cb, key);
}

static void
osk_cancel_repeat(void)
{
	if (osk_repeat_key != NULL) {
		framebuffer_schedule(-1, osk_repeat_cb, osk_repeat_key);
		osk_repeat_key = NULL;
	}
}

/* end of the short highlight kept after a key is released */
static void
osk_press_flash_end(void *pw)
{
	struct osk_key *key = pw;

	if (osk_flash_key == key)
		osk_flash_key = NULL;
	if (key != NULL && osk_pressed == key->widget) {
		osk_pressed = NULL;
		fbtk_request_redraw(key->widget);
	}
}

static void
osk_cancel_flash(void)
{
	if (osk_flash_key == NULL)
		return;

	framebuffer_schedule(-1, osk_press_flash_end, osk_flash_key);
	if (osk_pressed == osk_flash_key->widget) {
		osk_pressed = NULL;
		fbtk_request_redraw(osk_flash_key->widget);
	}
	osk_flash_key = NULL;
}

static void
osk_multitap_end(void *unused)
{
	(void)unused;
	osk_multitap_key = NULL;
	osk_multitap_input = NULL;
}

static void
osk_cancel_multitap(void)
{
	if (osk_multitap_key != NULL) {
		framebuffer_schedule(-1, osk_multitap_end, NULL);
		osk_multitap_end(NULL);
	}
}

static void
osk_multitap(struct osk_key *key, fbtk_widget_t *input)
{
	bool repeat = osk_multitap_key == key && osk_multitap_input == input &&
			osk_multitap_caret == input->u.text.idx && osk_multitap_caret != 0;
	char letter[2] = { '\0', '\0' };

	osk_multitap_index = repeat ? (osk_multitap_index + 1) % strlen(key->label) : 0;
	letter[0] = key->label[osk_multitap_index];
	if (osk_caps)
		letter[0] = toupper((unsigned char)letter[0]);
	fbtk_text_replace_before_caret(input, repeat ? 1 : 0, letter);
	osk_multitap_key = key;
	osk_multitap_input = input;
	osk_multitap_caret = input->u.text.idx;
	framebuffer_schedule(OSK_MULTITAP_DELAY, osk_multitap_end, NULL);
}

static void
osk_destroy_page(void)
{
	struct osk_key *keys = osk_pages[osk_page];
	int i;

	osk_pressed = NULL;
	osk_cancel_repeat();
	osk_cancel_flash();
	osk_cancel_multitap();
	for (i = 0; keys[i].label != NULL; i++) {
		if (keys[i].widget != NULL) {
			fbtk_destroy_widget(keys[i].widget);
			keys[i].widget = NULL;
		}
	}
}

static void
osk_build_page(void)
{
	struct osk_key *keys = osk_pages[osk_page];
	int i;

	for (i = 0; keys[i].label != NULL; i++) {
		fbtk_widget_t *widget;
		int x = osk_scale_x(keys[i].x);
		int y = osk_scale_y(keys[i].y);
		int w = osk_scale_x(keys[i].w);
		int h = osk_scale_y(keys[i].h);

		if (w < 1)
			w = 1;
		if (h < 1)
			h = 1;

		widget = fbtk_create_user(osk, x, y, w, h, &keys[i]);
		if (widget == NULL)
			continue;
		keys[i].widget = widget;
		fbtk_set_handler(widget, FBTK_CBT_REDRAW, osk_key_redraw, NULL);
		fbtk_set_handler(widget, FBTK_CBT_CLICK, osk_key_click, NULL);
	}

	osk_update_submit_label();
}

static void
osk_set_page(int page)
{
	if (page == osk_page)
		return;

	osk_destroy_page();
	osk_page = page;
	osk_build_page();
	fbtk_request_redraw(osk);
}

static void
osk_language_show(void)
{
	osk_pressed = NULL;
#ifdef __3DS__
	gui_3ds_keyboard_motion(true, true);
#endif
	fbtk_set_zorder(osk_language_menu, INT_MIN);
	fbtk_set_mapping(osk_language_menu, true);
	fbtk_request_redraw(osk);
}

static int
osk_key_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	struct osk_key *key = fbtk_get_userpw(widget);
	fbtk_widget_t *input = fbtk_get_root_widget(widget)->u.root.input;
	const bool text_input = input != NULL && input->type == FB_WIDGET_TYPE_TEXT;
	int old_caret = text_input ? input->u.text.idx : 0;
	nsfb_event_t event;

	if (key == NULL || cbi->event == NULL || key->kind == OSK_KEY_GRID_COUNT)
		return 0;
	if (cbi->event->type != NSFB_EVENT_KEY_DOWN) {
		osk_cancel_repeat();
		if (osk_pressed == widget) {
			/* Finish on release so this touch cannot reopen the
			 * keyboard through the field underneath it. */
			if (key->kind == OSK_KEY_OK) {
				event.type = NSFB_EVENT_KEY_DOWN;
				event.value.keycode = NSFB_KEY_RETURN;
				fbtk_input(widget, &event);
				return 1;
			}
			if (key->kind == OSK_KEY_CANCEL) {
				unmap_osk();
#ifdef __3DS__
				gui_3ds_cancel_address_input();
#endif
				return 1;
			}
			if (key->kind == OSK_KEY_NEXT_LAYOUT) {
				const int next = osk_page == OSK_PAGE_LETTERS ? OSK_PAGE_GRID :
						osk_page == OSK_PAGE_GRID ? OSK_PAGE_PHONE : OSK_PAGE_LETTERS;

				osk_set_page(next);
				return 1;
			}
			if (key->kind == OSK_KEY_LANGUAGE) {
				osk_language_show();
				return 1;
			}
			/* keep the highlight briefly so a quick tap is
			 * still visible */
			osk_flash_key = key;
			framebuffer_schedule(OSK_PRESS_FLASH,
					osk_press_flash_end, key);
		}
		return 0;
	}

	if (osk_key_disabled(key))
		return 0;
#ifdef __3DS__
	gui_3ds_key_sound(key->kind == OSK_KEY_CANCEL);
#endif

	osk_cancel_flash();
	if (osk_pressed != NULL && osk_pressed != widget)
		fbtk_request_redraw(osk_pressed);
	osk_pressed = widget;
	fbtk_request_redraw(widget);
	if (key->kind != OSK_KEY_MULTITAP)
		osk_cancel_multitap();
	if (osk_address_selected && osk_url_input(input) &&
	    ((key->kind == OSK_KEY_CHAR && key->code != NSFB_KEY_RETURN) ||
	     key->kind == OSK_KEY_GRID_CHAR || key->kind == OSK_KEY_MULTITAP ||
	     key->kind == OSK_KEY_TEXT)) {
		/* Keep the URL intact until a replacement is actually entered. */
		osk_address_selected = false;
		old_caret = 0;
		fbtk_set_text(input, "");
	}

	switch (key->kind) {
	case OSK_KEY_CHAR:
		if (key->code == NSFB_KEY_RETURN) {
			osk_composing = false;
			break;
		}
		if (osk_caps && osk_key_is_letter(key)) {
			char text[] = { 'A' + key->code - NSFB_KEY_a, '\0' };

			if (text_input)
				fbtk_text_insert(input, text);
		} else {
			osk_send_key(widget, key->code, key->shifted);
		}
		if (osk_shift)
			osk_set_shift(false);
		if (key->code == NSFB_KEY_BACKSPACE) {
			/* deleting repeats while the key is held */
			osk_cancel_repeat();
			osk_repeat_key = key;
			framebuffer_schedule(OSK_REPEAT_DELAY, osk_repeat_cb, key);
		}
		break;
	case OSK_KEY_GRID_CHAR:
		{
			char text[5];

			if (text_input) {
				osk_grid_label(key, text);
				fbtk_text_insert(input, text);
				osk_set_shift(false);
			}
		}
		break;
	case OSK_KEY_GRID_STEP:
		osk_grid_page = (osk_grid_page + (int)OSK_GRID_PAGES + key->page) %
				(int)OSK_GRID_PAGES;
		fbtk_request_redraw(osk);
		break;
	case OSK_KEY_MULTITAP:
		if (text_input)
			osk_multitap(key, input);
		break;

	case OSK_KEY_TEXT:
		if (text_input)
			fbtk_text_insert(input, osk_key_text(key));
		osk_set_shift(false);
		break;

	case OSK_KEY_SHIFT:
		osk_caps = false;
		osk_set_shift(!osk_shift);
		break;
	case OSK_KEY_CAPS:
		osk_caps = !osk_caps;
		osk_set_shift(false);
		osk_redraw_case();
		break;

	case OSK_KEY_LAYER:
		osk_set_page(key->page);
		return 1;
	case OSK_KEY_OK:
	case OSK_KEY_CANCEL:
	case OSK_KEY_LANGUAGE:
	case OSK_KEY_NEXT_LAYOUT:
	case OSK_KEY_GRID_COUNT:
		break;
	}

	if (key->kind == OSK_KEY_CHAR && key->code == NSFB_KEY_SPACE) {
		osk_composing = false;
	} else if (text_input && input->u.text.idx > old_caret && !osk_composing) {
		osk_composition_start = old_caret;
		osk_composing = true;
	}
	osk_update_text();

	return 0;
}

#define OSK_LANGUAGE_CARD_X 15
#define OSK_LANGUAGE_CARD_Y 15
#define OSK_LANGUAGE_CARD_WIDTH 290
#define OSK_LANGUAGE_CARD_HEIGHT 210
#define OSK_LANGUAGE_CARD_RADIUS 13

static int
osk_language_shade_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	static const nsfb_colour_t shade = 0x72090D10;
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t box;

	(void)cbi;
	fbtk_get_bbox(widget, &box);
	nsfb_claim(surface, &box);
	nsfb_plot_set_clip(surface, &box);
	nsfb_plot_bitmap(surface, &box, &shade, 1, 1, 1, true);
	fbtk_plot_rounded_gradient(surface, box.x0 + osk_scale_x(OSK_LANGUAGE_CARD_X - 3),
			box.y0 + osk_scale_y(OSK_LANGUAGE_CARD_Y + 1),
			osk_scale_x(OSK_LANGUAGE_CARD_WIDTH + 6),
			osk_scale_y(OSK_LANGUAGE_CARD_HEIGHT + 4),
			OSK_LANGUAGE_CARD_RADIUS + 2, 0x24000000, 0x43000000);
	nsfb_plot_set_clip(surface, NULL);
	nsfb_update(surface, &box);
	return 0;
}

static int
osk_language_card_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	nsfb_t *surface = fbtk_get_nsfb(widget);
	nsfb_bbox_t box;

	(void)cbi;
	fbtk_get_bbox(widget, &box);
	nsfb_claim(surface, &box);
	nsfb_plot_set_clip(surface, &box);
	fbtk_plot_rounded_gradient(surface, box.x0, box.y0,
			box.x1 - box.x0, box.y1 - box.y0, OSK_LANGUAGE_CARD_RADIUS,
			0xFFDADADA, 0xFFA5A5A5);
	nsfb_plot_set_clip(surface, NULL);
	nsfb_update(surface, &box);
	return 0;
}

static int
osk_language_cell_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	const struct osk_language *language = cbi->context;
	nsfb_t *surface = fbtk_get_nsfb(widget);
	const bool title = !widget->u.text.button;
	const bool footer = !title && language == NULL;
	const bool selected = language == osk_language;
	const bool pressed = fbtk_get_root_widget(widget)->u.root.pressed == widget;
	const struct osk_face *face = language == NULL ? &osk_language_cancel :
			selected ? &osk_language_selected : &osk_language_option;
	const colour top = pressed ? face->bottom : face->top;
	const colour bottom = pressed ? fbtk_mix_colour(face->bottom, 0xFF000000, 1, 7) :
			face->bottom;
	nsfb_bbox_t box;

	fbtk_get_bbox(widget, &box);
	nsfb_claim(surface, &box);
	nsfb_plot_set_clip(surface, &box);
	if (title || footer) {
		const int radius = OSK_LANGUAGE_CARD_RADIUS - 1;
		const int y = footer ? box.y0 - radius : box.y0;

		/* Clip the rounded rectangle so only the outside corners curve. */
		fbtk_plot_rounded_gradient(surface, box.x0, y, box.x1 - box.x0,
				box.y1 - box.y0 + radius, radius,
				title ? 0xFFF3F3F3 : top, title ? 0xFFE5E5E5 : bottom);
	} else {
		fbtk_plot_vertical_gradient(surface, &box, top, bottom);
	}
	if (!footer) {
		nsfb_bbox_t rule = { box.x0, box.y1 - 1, box.x1, box.y1 };

		nsfb_plot_rectangle_fill(surface, &rule, title ? osk_language_option.edge : face->edge);
	}
	if (language != NULL && (language - osk_languages) % 2 == 0) {
		nsfb_bbox_t divider = { box.x1 - 1, box.y0, box.x1, box.y1 };

		nsfb_plot_rectangle_fill(surface, &divider, osk_language_option.edge);
	}
	osk_draw_label(surface, &box, fbtk_get_text(widget), title ? OSK_COL_KEY_INK : face->ink);
	nsfb_plot_set_clip(surface, NULL);
	nsfb_update(surface, &box);
	return 0;
}

static void
osk_close_language_menu(const struct osk_language *language)
{
	if (language != NULL) {
		osk_language = language;
		osk_composing = false;
	}
#ifdef __3DS__
	gui_3ds_keyboard_motion(true, false);
#endif
	fbtk_set_mapping(osk_language_menu, false);
	osk_update_text();
}

bool
fbtk_osk_handle_key(const nsfb_event_t *event)
{
	if (!fbtk_osk_visible() || !osk_language_menu->mapped)
		return false;
	if (event->type == NSFB_EVENT_KEY_DOWN &&
	    (event->value.keycode == NSFB_KEY_DISMISS || event->value.keycode == NSFB_KEY_ESCAPE))
		osk_close_language_menu(NULL);
	return true;
}

static int
osk_language_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	(void)widget;
	if (cbi->event->type != NSFB_EVENT_KEY_UP)
		return 0;
	osk_close_language_menu(cbi->context);
	return 1;
}

static void
osk_create_language_menu(void)
{
	const int width = osk_scale_x(OSK_LANGUAGE_CARD_WIDTH);
	const int height = osk_scale_y(OSK_LANGUAGE_CARD_HEIGHT);
	const int inner_width = width - 2;
	const int columns = 2;
	const int cell_height = 36;
	const int heading = 34;
	const size_t count = sizeof(osk_languages) / sizeof(osk_languages[0]);
	const int footer_y = osk_scale_y(heading + (int)((count + columns - 1) / columns) * cell_height);
	fbtk_widget_t *card, *label;

	osk_language_menu = fbtk_create_window(osk, 0, 0, fbtk_get_width(osk),
			fbtk_get_height(osk), 0);
	fbtk_set_handler(osk_language_menu, FBTK_CBT_REDRAW, osk_language_shade_redraw, NULL);
	card = fbtk_create_window(osk_language_menu, osk_scale_x(OSK_LANGUAGE_CARD_X),
			osk_scale_y(OSK_LANGUAGE_CARD_Y), width, height, 0);
	fbtk_set_handler(card, FBTK_CBT_REDRAW, osk_language_card_redraw, NULL);
	fbtk_set_mapping(card, true);
	label = fbtk_create_text(card, 1, 1, inner_width, osk_scale_y(heading) - 1,
			osk_cancel_face.top, osk_cancel_face.ink, false);
	fbtk_set_text(label, "Select a language.");
	fbtk_set_handler(label, FBTK_CBT_REDRAW, osk_language_cell_redraw, NULL);

	for (size_t i = 0; i < count; i++) {
		const int column = (int)(i % columns);
		const int row = (int)(i / columns);
		const int left = 1 + inner_width * column / columns;
		const int right = 1 + inner_width * (column + 1) / columns;
		const int top = osk_scale_y(heading + row * cell_height);
		const int bottom = osk_scale_y(heading + (row + 1) * cell_height);
		void *choice = (void *)&osk_languages[i];
		fbtk_widget_t *option = fbtk_create_text_button(card,
				left, top, right - left, bottom - top,
				osk_cancel_face.top, osk_cancel_face.ink,
				osk_language_click, choice);

		fbtk_set_text(option, osk_languages[i].name);
		fbtk_set_handler(option, FBTK_CBT_REDRAW, osk_language_cell_redraw, choice);
	}

	label = fbtk_create_text_button(card, 1, footer_y,
			inner_width, height - footer_y - 1, osk_language_cancel.top,
			osk_language_cancel.ink, osk_language_click, NULL);
	fbtk_set_text(label, "Cancel");
	fbtk_set_handler(label, FBTK_CBT_REDRAW, osk_language_cell_redraw, NULL);
	fbtk_set_mapping(osk_language_menu, false);
}

static bool
osk_suggestion_scroll_enabled(int direction)
{
	if (direction < 0)
		return osk_suggestion_first != 0;
	return osk_suggestion_first + OSK_SUGGESTIONS_PER_PAGE < osk_suggestion_count;
}

static int
osk_strip_redraw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	nsfb_t *surface = fbtk_get_nsfb(widget);
	const int *direction = cbi->context;
	const bool enabled = osk_suggestion_scroll_enabled(*direction);
	const struct osk_face *face = enabled ? &osk_strip_face : &osk_strip_disabled;
	nsfb_bbox_t box;

	fbtk_get_bbox(widget, &box);
	nsfb_claim(surface, &box);
	nsfb_plot_set_clip(surface, &box);
	osk_draw_key_face(surface, &box, face,
			enabled && fbtk_get_root_widget(widget)->u.root.pressed == widget, false);
	osk_draw_label(surface, &box, fbtk_get_text(widget), face->ink);
	nsfb_plot_set_clip(surface, NULL);
	nsfb_update(surface, &box);
	return 0;
}

static int
osk_suggestion_scroll(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	const int *direction = cbi->context;

	(void)widget;
	if (cbi->event->type != NSFB_EVENT_KEY_UP || !osk_suggestion_scroll_enabled(*direction))
		return 0;
	if (*direction < 0)
		osk_suggestion_first -= OSK_SUGGESTIONS_PER_PAGE;
	else
		osk_suggestion_first += OSK_SUGGESTIONS_PER_PAGE;
	osk_redraw_strip();
	return 1;
}

static void
osk_paste(fbtk_widget_t *input)
{
	char *clipboard;
	char *text;
	size_t length;

	framebuffer_clipboard_table->get(&clipboard, &length);
	if (clipboard == NULL)
		return;
	text = realloc(clipboard, length + 1);
	if (text == NULL) {
		free(clipboard);
		return;
	}
	for (size_t i = 0; i < length; i++) {
		if ((unsigned char)text[i] < ' ')
			text[i] = ' ';
	}
	text[length] = '\0';
	if (length && osk_address_selected && osk_url_input(input)) {
		osk_address_selected = false;
		fbtk_set_text(input, "");
	}
	fbtk_text_insert(input, text);
	free(text);
}

static int
osk_strip_text_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	fbtk_widget_t *input = fbtk_get_root_widget(widget)->u.root.input;

	if (cbi->event->type != NSFB_EVENT_KEY_UP ||
	    input == NULL || input->type != FB_WIDGET_TYPE_TEXT)
		return 0;
	osk_cancel_multitap();
	if (osk_suggestion_count != 0) {
		int width = fbtk_get_width(widget) / OSK_SUGGESTIONS_PER_PAGE;
		size_t slot = width > 0 ? cbi->x / width : OSK_SUGGESTIONS_PER_PAGE;

		if (slot < OSK_SUGGESTIONS_PER_PAGE && osk_suggestion_first + slot < osk_suggestion_count) {
			fbtk_text_insert(input,
					osk_suggestions[osk_suggestion_first + slot] + osk_prefix_length);
			osk_composing = false;
		}
	} else if (!osk_composing && cbi->x < osk_scale_x(57)) {
		if (osk_readable_input(widget) != NULL && input->u.text.len != 0)
			framebuffer_clipboard_table->set(input->u.text.text, input->u.text.len, NULL, 0);
	} else if (!osk_composing && cbi->x < osk_scale_x(114)) {
		osk_paste(input);
	}
	osk_update_text();
	return 1;
}

static int
osk_text_caret_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	fbtk_widget_t *input = fbtk_get_root_widget(widget)->u.root.input;
	bool url = osk_url_input(input);
	int pixels = osk_scale_y(url ? 14 : 15);
	plot_font_style_t style = {
		.family = PLOT_FONT_FAMILY_SANS_SERIF,
		.size = (pixels < 9 ? 9 : pixels) * PLOT_STYLE_SCALE * 72 / FBTK_DPI,
		.weight = 400,
		.flags = FB_FONT_FLAG_ANTIALIAS
	};
	size_t offset;
	int actual_x;
	int x = cbi->x + osk_text_scroll - osk_scale_x(url ? 20 : 10);

	if (cbi->event->type != NSFB_EVENT_KEY_UP || input == NULL ||
	    input->type != FB_WIDGET_TYPE_TEXT || input->u.text.len == 0)
		return 0;
	if (fb_font_position(&style, input->u.text.text, input->u.text.len,
			x < 0 ? 0 : x, &offset, &actual_x) != NSERROR_OK)
		return 0;
	osk_composing = false;
	osk_cancel_multitap();
	osk_address_selected = false;
	fbtk_text_move_caret(input, offset);
	osk_update_text();
	return 1;
}

/* exported function documented in fbtk.h */
void
fbtk_enable_oskb(fbtk_widget_t *fbtk)
{
	static int suggestion_direction[] = { -1, 1 };
	static const char *const suggestion_arrow[] = { "◀", "▶" };
	fbtk_widget_t *root = fbtk_get_root_widget(fbtk);
	int screen_w;
	int screen_h;
	int screen_x;
	int screen_y;

#ifdef __3DS__
	/* The 3DS touch screen is 320x240 in the lower half of the
	 * 400x480 framebuffer. */
	screen_w = OSK_WIDTH;
	screen_h = OSK_HEIGHT;
	screen_x = (fbtk_get_width(root) - screen_w) / 2;
	screen_y = fbtk_get_height(root) - screen_h;
#else
	screen_w = fbtk_get_width(root);
	screen_h = screen_w * 9 / 30;
	screen_x = 0;
	screen_y = fbtk_get_height(root) - screen_h;
#endif

	osk = fbtk_create_window(root, screen_x, screen_y,
			screen_w, screen_h, OSK_COL_PANEL);

	osk_text = fbtk_create_user(osk, 0, 0, fbtk_get_width(osk),
			osk_scale_y(OSK_EDIT_BAR_Y), NULL);
	fbtk_set_handler(osk_text, FBTK_CBT_REDRAW, osk_text_redraw, NULL);
	fbtk_set_handler(osk_text, FBTK_CBT_CLICK, osk_text_caret_click, NULL);
	fbtk_create_fill(osk, 0, osk_scale_y(OSK_EDIT_BAR_Y), fbtk_get_width(osk),
			osk_scale_y(OSK_GRID_Y - OSK_EDIT_BAR_Y), OSK_COL_EDIT_BAR);
	fbtk_create_fill(osk, 0, osk_scale_y(OSK_EDIT_BAR_Y), fbtk_get_width(osk),
			1, OSK_COL_EDIT_HI);
	osk_strip_text = fbtk_create_user(osk, osk_scale_x(3), osk_scale_y(86),
			osk_scale_x(258), osk_scale_y(17), NULL);
	fbtk_set_handler(osk_strip_text, FBTK_CBT_REDRAW, osk_strip_text_redraw, NULL);
	fbtk_set_handler(osk_strip_text, FBTK_CBT_CLICK, osk_strip_text_click, NULL);
	for (int i = 0; i < 2; i++) {
		fbtk_widget_t *arrow = fbtk_create_text_button(osk,
				osk_scale_x(263 + i * 27), osk_scale_y(86),
				osk_scale_x(27), osk_scale_y(17), osk_strip_face.bottom,
				osk_strip_face.ink, osk_suggestion_scroll, &suggestion_direction[i]);
		fbtk_set_text(arrow, suggestion_arrow[i]);
		fbtk_set_handler(arrow, FBTK_CBT_REDRAW, osk_strip_redraw, &suggestion_direction[i]);
		osk_suggestion_arrows[i] = arrow;
	}

	for (int i = 0; i < OSK_GRID_KEYS; i++) {
		osk_grid[i] = (struct osk_key) {
			"", 0, false, OSK_KEY_GRID_CHAR, 35 + (i % 9) * 24,
			OSK_GRID_Y + (i / 9) * OSK_ROW_HEIGHT, 24, OSK_KEY_H, NULL, i
		};
	}
	memcpy(osk_grid + OSK_GRID_KEYS, osk_grid_controls, sizeof(osk_grid_controls));
	osk_page = OSK_PAGE_LETTERS;
	osk_build_page();
	osk_create_language_menu();
}

/* exported function documented in fbtk.h */
bool
fbtk_osk_available(void)
{
	return osk != NULL;
}

/* exported function documented in fbtk.h */
bool
fbtk_osk_visible(void)
{
	return osk != NULL && osk->mapped;
}

/* exported function documented in fbtk.h */
void
map_osk(void)
{
	if (osk == NULL)
		return;
	NSLOG(netsurf, INFO, "mapping on-screen keyboard");
	osk_pressed = NULL;
	osk_text_scroll = 0;
	fbtk_widget_t *input = fbtk_get_root_widget(osk)->u.root.input;
	osk_address_selected = osk_url_input(input) && input->u.text.len > 0;
	osk_composing = false;
	/* Bring the keyboard to the front: in fbtk the first child is drawn
	 * last (on top), so a negative z-order moves the osk forward. */
	fbtk_set_zorder(osk, INT_MIN);
#ifdef __3DS__
	if (!osk->mapped)
		gui_3ds_keyboard_motion(false, true);
#endif
	fbtk_set_mapping(osk, true);
	osk_update_text();
	/* Repaint the whole tree so the keyboard is drawn above the widgets
	 * that were painted into the same area before. */
	fbtk_request_redraw(fbtk_get_root_widget(osk));
}

/* exported function documented in fbtk.h */
void
unmap_osk(void)
{
	if (osk == NULL || !osk->mapped)
		return;

#ifdef __3DS__
	gui_3ds_keyboard_motion(false, false);
#endif
	/* do not leave a shift modifier behind on the input widget */
	osk_set_shift(false);
	osk_caps = false;
	osk_cancel_repeat();
	osk_cancel_flash();
	osk_cancel_multitap();
	osk_pressed = NULL;
	if (osk_language_menu->mapped)
		fbtk_set_mapping(osk_language_menu, false);
	fbtk_set_mapping(osk, false);
	fbtk_request_redraw(fbtk_get_root_widget(osk));
}

/* exported function documented in fbtk.h */
void
fbtk_osk_raise(void)
{
	if (osk != NULL && osk->mapped) {
		/* Widgets created after the osk was mapped are inserted in
		 * front of it, so re-assert the z-order as well. */
		fbtk_set_zorder(osk, INT_MIN);
		fbtk_request_redraw(osk);
	}
}

/*
 * Local Variables:
 * c-basic-offset:8
 * End:
 */
