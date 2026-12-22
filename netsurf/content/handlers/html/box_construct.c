/*
 * Copyright 2005 James Bursa <bursa@users.sourceforge.net>
 * Copyright 2003 Phil Mellor <monkeyson@users.sourceforge.net>
 * Copyright 2005 John M Bell <jmb202@ecs.soton.ac.uk>
 * Copyright 2006 Richard Wilson <info@tinct.net>
 * Copyright 2008 Michael Drake <tlsa@netsurf-browser.org>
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

/**
 * \file
 * Implementation of conversion from DOM tree to box tree.
 */

#include <string.h>
#include <stdlib.h>
#include <math.h>
#ifdef __3DS__
#include <malloc.h>
#include "utils/log.h"
extern unsigned int __ctru_heap_size;
extern unsigned long long svcGetSystemTick(void);
#endif
#include <ctype.h>
#include "netsurf/content.h"
#include "html/html.h"
#include <nsutils/time.h>
#include <dom/dom.h>

#include "utils/errors.h"
#include "utils/nsoption.h"
#include "utils/corestrings.h"
#include "utils/talloc.h"
#include "utils/string.h"
#include "utils/ascii.h"
#include "utils/nsurl.h"
#include "utils/utils.h"
#include "netsurf/misc.h"
#include "content/content_protected.h"
#include "css/select.h"
#include "desktop/gui_internal.h"

#include "html/private.h"
#include "html/object.h"
#include "html/box.h"
#include "html/box_inspect.h"
#include "html/box_manipulate.h"
#include "html/box_construct.h"
#include "html/box_special.h"
#include "html/box_normalise.h"
#include "html/form_internal.h"

/**
 * Context for box tree construction
 */
struct box_construct_ctx {
	html_content *content;		/**< Content we're constructing for */

	dom_node *n;			/**< Current node to process */

	struct box *root_box;		/**< Root box in the tree */

	box_construct_complete_cb cb;	/**< Callback to invoke on completion */

	int *bctx;			/**< talloc context */
	bool synchronous;
#ifdef __3DS__
	unsigned elements;
#endif
};

/**
 * Transient properties for construction of current node
 */
struct box_construct_props {
	/** Style from which to inherit, or NULL if none */
	const css_computed_style *parent_style;
	/** Current link target, or NULL if none */
	struct nsurl *href;
	/** Current frame target, or NULL if none */
	const char *target;
	/** Current title attribute, or NULL if none */
	const char *title;
	/** Identity of the current block-level container */
	struct box *containing_block;
	/** Current container for inlines, or NULL if none
	 * \note If non-NULL, will be the last child of containing_block */
	struct box *inline_container;
	/** Whether the current node is the root of the DOM tree */
	bool node_is_root;
};

static const content_type image_types = CONTENT_IMAGE;

/* mapping from CSS display to box type
 * this table must be in sync with libcss' css_display enum */
static const box_type box_map[] = {
	BOX_BLOCK,           /* CSS_DISPLAY_INHERIT */
	BOX_INLINE,          /* CSS_DISPLAY_INLINE */
	BOX_BLOCK,           /* CSS_DISPLAY_BLOCK */
	BOX_BLOCK,           /* CSS_DISPLAY_LIST_ITEM */
	BOX_INLINE,          /* CSS_DISPLAY_RUN_IN */
	BOX_INLINE_BLOCK,    /* CSS_DISPLAY_INLINE_BLOCK */
	BOX_TABLE,           /* CSS_DISPLAY_TABLE */
	/* Make the outer box participate in the line. box_normalise_block
	 * wraps its row groups in the anonymous inner table grid. */
	BOX_INLINE_BLOCK,    /* CSS_DISPLAY_INLINE_TABLE */
	BOX_TABLE_ROW_GROUP, /* CSS_DISPLAY_TABLE_ROW_GROUP */
	BOX_TABLE_ROW_GROUP, /* CSS_DISPLAY_TABLE_HEADER_GROUP */
	BOX_TABLE_ROW_GROUP, /* CSS_DISPLAY_TABLE_FOOTER_GROUP */
	BOX_TABLE_ROW,       /* CSS_DISPLAY_TABLE_ROW */
	BOX_NONE,            /* CSS_DISPLAY_TABLE_COLUMN_GROUP */
	BOX_NONE,            /* CSS_DISPLAY_TABLE_COLUMN */
	BOX_TABLE_CELL,      /* CSS_DISPLAY_TABLE_CELL */
	BOX_INLINE,          /* CSS_DISPLAY_TABLE_CAPTION */
	BOX_NONE,            /* CSS_DISPLAY_NONE */
	BOX_FLEX,            /* CSS_DISPLAY_FLEX */
	BOX_INLINE_FLEX,     /* CSS_DISPLAY_INLINE_FLEX */
	BOX_BLOCK,           /* CSS_DISPLAY_GRID */
	BOX_INLINE_BLOCK,    /* CSS_DISPLAY_INLINE_GRID */
	BOX_BLOCK,           /* CSS_DISPLAY_CONTENTS: removed during normalisation */
};


/**
 * determine if a box is the root node
 *
 * \param n node to check
 * \return true if node is root else false.
 */
static inline bool box_is_root(dom_node *n)
{
	dom_node *parent;
	dom_node_type type;
	dom_exception err;

	err = dom_node_get_parent_node(n, &parent);
	if (err != DOM_NO_ERR)
		return false;

	if (parent != NULL) {
		err = dom_node_get_node_type(parent, &type);

		dom_node_unref(parent);

		if (err != DOM_NO_ERR)
			return false;

		if (type != DOM_DOCUMENT_NODE)
			return false;
	}

	return true;
}

/**
 * Extract transient construction properties
 *
 * \param n      Current DOM node to convert
 * \param props  Property object to populate
 */
static void
box_extract_properties(dom_node *n, struct box_construct_props *props)
{
	memset(props, 0, sizeof(*props));

	props->node_is_root = box_is_root(n);

	/* Extract properties from containing DOM node */
	if (props->node_is_root == false) {
		dom_node *current_node = n;
		dom_node *parent_node = NULL;
		struct box *parent_box;
		dom_exception err;

		/* Find ancestor node containing parent box */
		while (true) {
			err = dom_node_get_parent_node(current_node,
					&parent_node);
			if (err != DOM_NO_ERR || parent_node == NULL)
				break;

			parent_box = box_for_node(parent_node);

			if (parent_box != NULL) {
				props->parent_style = parent_box->style;
				props->href = parent_box->href;
				props->target = parent_box->target;
				props->title = parent_box->title;

				dom_node_unref(parent_node);
				break;
			} else {
				if (current_node != n)
					dom_node_unref(current_node);
				current_node = parent_node;
				parent_node = NULL;
			}
		}

		/* Find containing block (may be parent) */
		while (true) {
			struct box *b;

			err = dom_node_get_parent_node(current_node,
					&parent_node);
			if (err != DOM_NO_ERR || parent_node == NULL) {
				if (current_node != n)
					dom_node_unref(current_node);
				break;
			}

			if (current_node != n)
				dom_node_unref(current_node);

			b = box_for_node(parent_node);

			/* Children of nodes that created an inline box
			 * will generate boxes which are attached as
			 * _siblings_ of the box generated for their
			 * parent node. Note, however, that we'll still
			 * use the parent node's styling as the parent
			 * style, above. */
			if (b != NULL && b->type != BOX_INLINE &&
					b->type != BOX_BR) {
				props->containing_block = b;

				dom_node_unref(parent_node);
				break;
			} else {
				current_node = parent_node;
				parent_node = NULL;
			}
		}
	}

	/* Compute current inline container, if any */
	if (props->containing_block != NULL &&
			props->containing_block->last != NULL &&
			props->containing_block->last->type ==
				BOX_INLINE_CONTAINER)
		props->inline_container = props->containing_block->last;
}


/**
 * Get the style for an element.
 *
 * \param  c               content of type CONTENT_HTML that is being processed
 * \param  parent_style    style at this point in xml tree, or NULL for root
 * \param  root_style      root node's style, or NULL for root
 * \param  n               node in xml tree
 * \param  s               inline declaration text, if any
 * \return  the new style, or NULL on memory exhaustion
 */
static css_select_results *
box_select_style(html_content *c,
	      const css_computed_style *parent_style,
	      const css_computed_style *root_style,
	      dom_node *n, dom_string *s)
{
	css_stylesheet *inline_style = NULL;
	css_select_results *styles;
	nscss_select_ctx ctx;

	if (s != NULL && dom_string_byte_length(s) != 0) {
		inline_style = nscss_create_inline_style(
				(const uint8_t *) dom_string_data(s),
				dom_string_byte_length(s),
				c->encoding,
				nsurl_access(c->base_url),
				c->quirks != DOM_DOCUMENT_QUIRKS_MODE_NONE);

		if (inline_style == NULL)
			return NULL;
	}

	/* Populate selection context */
	ctx.ctx = c->select_ctx;
	ctx.quirks = (c->quirks == DOM_DOCUMENT_QUIRKS_MODE_FULL);
	ctx.base_url = c->base_url;
	ctx.universal = c->universal;
	ctx.root_style = root_style;
	ctx.parent_style = parent_style;

	/* Select style for element */
	/* Selection precedes reflow. Resolve rem against this tree's root,
	 * not the preceding layout or the default font. */
	css_unit_ctx units = c->unit_len_ctx;
	units.root_style = root_style;
	styles = nscss_get_style(&ctx, n, &c->media, &units,
			inline_style);

	/* No longer need inline style */
	if (inline_style != NULL)
		css_stylesheet_destroy(inline_style);

	return styles;
}


static css_select_results *
box_get_style(html_content *c, const css_computed_style *parent_style,
		const css_computed_style *root_style, dom_node *n)
{
	dom_string *inline_style = NULL;
	css_select_results *styles;

	if (nsoption_bool(author_level_css) &&
	    dom_element_get_attribute(n, corestring_dom_style, &inline_style) != DOM_NO_ERR)
		return NULL;

	styles = box_select_style(c, parent_style, root_style, n, inline_style);
	dom_string_unref(inline_style);
	return styles;
}

/* Text and anonymous boxes inherit visibility from the element that
 * generated them, while element children can select their own value.
 */
static void box_update_anonymous_visibility(struct box *box, uint8_t visibility)
{
	for (struct box *child = box->children; child != NULL; child = child->next) {
		if (child->node != NULL)
			continue;
		child->paint_visibility = visibility;
		child->paint_background = box_background_colour(child);
		child->flags |= PAINT_STYLE_OVERRIDE;
		box_update_anonymous_visibility(child, visibility);
	}
}

/* Keep animation-only changes on the paint path. Rebuild for layout
 * changes, including flex properties that affect siblings. */
static bool box_style_needs_layout(const css_computed_style *a,
		const css_computed_style *b)
{
	typedef uint8_t (*length_fn)(const css_computed_style *, css_fixed *, css_unit *);
	static const length_fn lengths[] = {
		css_computed_width, css_computed_height,
		css_computed_min_width, css_computed_max_width,
		css_computed_min_height, css_computed_max_height,
		css_computed_margin_top, css_computed_margin_right,
		css_computed_margin_bottom, css_computed_margin_left,
		css_computed_padding_top, css_computed_padding_right,
		css_computed_padding_bottom, css_computed_padding_left,
		css_computed_border_top_width, css_computed_border_right_width,
		css_computed_border_bottom_width, css_computed_border_left_width,
		css_computed_row_gap, css_computed_column_gap, css_computed_flex_basis,
		css_computed_font_size, css_computed_line_height, css_computed_text_indent
	};
	css_fixed x = 0, y = 0;
	int32_t i = 0, j = 0;
	css_color ca = 0, cb = 0;
	if (a == b)
		return false;
	for (int k = CSS_PROP_TRANSFORM; k < CSS_N_PROPERTIES; k++) {
		if (css_computed_tokens(a, k) != css_computed_tokens(b, k))
			return true;
	}
	if (css_computed_position(a) != css_computed_position(b) ||
	    css_computed_box_sizing(a) != css_computed_box_sizing(b) ||
	    css_computed_flex_direction(a) != css_computed_flex_direction(b) ||
	    css_computed_flex_wrap(a) != css_computed_flex_wrap(b) ||
	    css_computed_align_content(a) != css_computed_align_content(b) ||
	    css_computed_align_items(a) != css_computed_align_items(b) ||
	    css_computed_align_self(a) != css_computed_align_self(b) ||
	    css_computed_justify_content(a) != css_computed_justify_content(b) ||
	    css_computed_font_weight(a) != css_computed_font_weight(b) ||
	    css_computed_font_style(a) != css_computed_font_style(b) ||
	    css_computed_text_align(a) != css_computed_text_align(b) ||
	    css_computed_white_space(a) != css_computed_white_space(b))
		return true;
	for (size_t k = 0; k < sizeof(lengths) / sizeof(*lengths); k++) {
		css_unit u = CSS_UNIT_PX, v = CSS_UNIT_PX;
		x = y = 0;
		if (lengths[k](a, &x, &u) != lengths[k](b, &y, &v) || x != y || u != v)
			return true;
	}
	css_computed_color(a, &ca);
	css_computed_color(b, &cb);
	if (ca != cb)
		return true;
	css_computed_order(a, &i);
	css_computed_order(b, &j);
	if (i != j)
		return true;
	css_computed_flex_grow(a, &x);
	css_computed_flex_grow(b, &y);
	if (x != y)
		return true;
	css_computed_flex_shrink(a, &x);
	css_computed_flex_shrink(b, &y);
	if (x != y)
		return true;
	return false;
}

/* Animation state lives with its box. Only the document owns a scheduled
 * callback, so a replacement layout never leaves a callback on a dead box. */
void html_transition_tick(void *pw)
{
	html_content *html = pw;
	uint64_t now = 0;
	html->transition_pending = false;
	if (html->aborted || !html->layout) return;
	nsu_getmonotonic_ms(&now);
	if (now < html->transition_until)
		html->transition_pending = guit->misc->schedule(16, html_transition_tick,
				html) == NSERROR_OK;
	content__request_redraw(&html->base, 0, 0, html->base.width, html->base.height);
}

static unsigned transition_time(const char *value, unsigned index)
{
	if (!value) return 0;
	while (*value && *value != ',') {
		char *end;
		double n = strtod(value, &end);
		if (end != value && isfinite(n) && (*end == 's' ||
				(end[0] == 'm' && end[1] == 's'))) {
			if (index == 0) {
				if (*end == 's') n *= 1000;
				return n > 0 && n <= 60000 ? (unsigned)n : 0;
			}
			index--;
		}
		while (*value && *value != ' ' && *value != ',') value++;
		while (*value == ' ') value++;
	}
	return 0;
}

/* Resolve simple opacity keyframes from this document's sheets only.
 * No stylesheet or DOM references survive the initial lookup. */
struct opacity_animation {
	uint64_t start;
	unsigned duration, delay, iterations;
	bool reverse, alternate, forwards, backwards, linear;
	int count;
	struct { double position, opacity; } points[16];
};

static const char *frame_space(const char *s, const char *end)
{
	while (s < end && isspace((unsigned char)*s)) s++;
	return s;
}

static bool frame_word(const char *words, const char *name, size_t n)
{
	while (words && *words && *words != ',') {
		if (!strncmp(words, name, n) &&
		    (!words[n] || words[n] == ' ' || words[n] == ',')) return true;
		while (*words && *words != ' ' && *words != ',') words++;
		while (*words == ' ') words++;
	}
	return false;
}

static bool read_opacity_frames(const char *src, size_t len, const char *name,
		struct opacity_animation *a)
{
	const char *end = src + len, *s = src;
	while (s < end && (s = memchr(s, '@', end - s)) != NULL) {
		s++;
		if (end - s < 10 || strncasecmp(s, "keyframes", 9)) continue;
		s = frame_space(s + 9, end);
		const char *start = s;
		while (s < end && (isalnum((unsigned char)*s) || *s == '-' || *s == '_')) s++;
		if (s == start || !frame_word(name, start, s - start)) continue;
		s = frame_space(s, end);
		if (s == end || *s != '{') continue;
		s++;
		a->count = 0;
		while (a->count < 16) {
			s = frame_space(s, end);
			if (s == end || *s == '}') break;
			const char *open = memchr(s, '{', end - s);
			if (!open || open - s > 32) break;
			const char *close = memchr(open, '}', end - open);
			if (!close || close - open > 2048) break;
			double position;
			if (open - s >= 4 && !strncasecmp(s, "from", 4)) position = 0;
			else if (open - s >= 2 && !strncasecmp(s, "to", 2)) position = 1;
			else {
				char number[33] = {0}, *tail;
				memcpy(number, s, open - s);
				position = strtod(number, &tail) / 100;
				if (*tail != '%' || !(position >= 0 && position <= 1)) break;
			}
			s = close + 1;
			const char *p = open + 1;
			while (p < close) {
				p = frame_space(p, close);
				if (close - p >= 8 && !strncasecmp(p, "opacity", 7)) {
					p = frame_space(p + 7, close);
					if (p == close || *p != ':') break;
					p = frame_space(p + 1, close);
					char number[32] = {0}, *tail;
					size_t n = (size_t)(close - p);
					if (n >= sizeof(number)) n = sizeof(number) - 1;
					memcpy(number, p, n);
					double opacity = strtod(number, &tail);
					if (tail == number || !isfinite(opacity)) break;
					if (*tail == '%') opacity /= 100;
					if (a->count && position <= a->points[a->count - 1].position) break;
					a->points[a->count].position = position;
					a->points[a->count++].opacity = fmax(0, fmin(1, opacity));
					break;
				}
				p = memchr(p, ';', close - p);
				if (!p) break;
				p++;
			}
		}
		if (a->count) return true;
	}
	return false;
}

static void animation_attach(html_content *html, struct box *box)
{
	const css_computed_style *style = box->style;
	const char *sh = css_computed_tokens(style, CSS_PROP_ANIMATION);
	const char *name = css_computed_tokens(style, CSS_PROP_ANIMATION_NAME);
	const char *time = css_computed_tokens(style, CSS_PROP_ANIMATION_DURATION);
	const char *delay = css_computed_tokens(style, CSS_PROP_ANIMATION_DELAY);
	const char *count = css_computed_tokens(style, CSS_PROP_ANIMATION_ITERATION_COUNT);
	const char *direction = css_computed_tokens(style, CSS_PROP_ANIMATION_DIRECTION);
	const char *fill = css_computed_tokens(style, CSS_PROP_ANIMATION_FILL_MODE);
	const char *timing = css_computed_tokens(style, CSS_PROP_ANIMATION_TIMING_FUNCTION);
	const char *play = css_computed_tokens(style, CSS_PROP_ANIMATION_PLAY_STATE);
	struct opacity_animation temp = {0};
	if (!name) name = sh;
	temp.duration = transition_time(time ? time : sh, 0);
	if (!name || !temp.duration || !strcmp(name, "none") ||
	    frame_word(play ? play : sh, "paused", 6)) return;
	temp.delay = delay ? transition_time(delay, 0) : transition_time(sh, 1);
	if (!direction) direction = sh;
	if (!fill) fill = sh;
	temp.reverse = direction && strstr(direction, "reverse");
	temp.alternate = direction && strstr(direction, "alternate");
	temp.forwards = frame_word(fill, "forwards", 8) || frame_word(fill, "both", 4);
	temp.backwards = frame_word(fill, "backwards", 9) || frame_word(fill, "both", 4);
	temp.linear = frame_word(timing ? timing : sh, "linear", 6);
	temp.iterations = frame_word(count ? count : sh, "infinite", 8) ? 0 : 1;
	if (count && *count >= '0' && *count <= '9') {
		long n = strtol(count, NULL, 10);
		if (n <= 0) return;
		temp.iterations = min(n, 100000);
	}
	for (unsigned i = html->stylesheet_count; i > 0; i--) {
		struct html_stylesheet *sheet = &html->stylesheets[i - 1];
		if (sheet->unused || !sheet->sheet) continue;
		size_t size = 0;
		const uint8_t *data = content_get_source_data(sheet->sheet, &size);
		if (!data || !read_opacity_frames((const char *)data, size, name, &temp)) continue;
		box->animation = talloc(box, struct opacity_animation);
		if (box->animation) {
			nsu_getmonotonic_ms(&temp.start);
			*box->animation = temp;
		}
		break;
	}
}

css_fixed html_animated_opacity(html_content *html, struct box *box, css_fixed base)
{
	if (!box->animation_checked) {
		box->animation_checked = true;
		if (css_computed_tokens(box->style, CSS_PROP_ANIMATION) ||
		    css_computed_tokens(box->style, CSS_PROP_ANIMATION_NAME))
			animation_attach(html, box);
	}
	const struct opacity_animation *a = box->animation;
	if (!a) return base;
	uint64_t now = 0;
	nsu_getmonotonic_ms(&now);
	bool waiting = now < a->start + a->delay;
	uint64_t elapsed = waiting ? 0 : now - a->start - a->delay;
	uint64_t cycle = elapsed / a->duration;
	bool done = a->iterations && cycle >= a->iterations;
	if (!done && !html->transition_pending && !html->aborted)
		html->transition_pending = guit->misc->schedule(16,
				html_transition_tick, html) == NSERROR_OK;
	if ((waiting && !a->backwards) || (done && !a->forwards)) return base;
	if (done) cycle = a->iterations - 1;
	double t = done ? 1 : (elapsed % a->duration) / (double)a->duration;
	if (a->reverse != (a->alternate && (cycle & 1))) t = 1 - t;
	double from = FIXTOFLT(base), to = from, begin = 0, finish = 1;
	for (int i = 0; i < a->count; i++) {
		if (a->points[i].position > t) {
			finish = a->points[i].position;
			to = a->points[i].opacity;
			break;
		}
		begin = a->points[i].position;
		from = a->points[i].opacity;
	}
	double f = finish > begin ? (t - begin) / (finish - begin) : 0;
	if (!a->linear) f = f * f * (3 - 2 * f);
	return (css_fixed)round((from + (to - from) * f) * F_1);
}

static void transition_begin(html_content *html, struct box *box,
		const css_computed_style *style, css_color bg, css_fixed alpha)
{
	const char *sh = css_computed_tokens(style, CSS_PROP_TRANSITION);
	const char *prop = css_computed_tokens(style, CSS_PROP_TRANSITION_PROPERTY);
	const char *time = css_computed_tokens(style, CSS_PROP_TRANSITION_DURATION);
	const char *delay = css_computed_tokens(style, CSS_PROP_TRANSITION_DELAY);
	const char *timing = css_computed_tokens(style, CSS_PROP_TRANSITION_TIMING_FUNCTION);
	unsigned duration = transition_time(time ? time : sh, 0);
	unsigned wait = delay ? transition_time(delay, 0) : transition_time(sh, 1);
	css_color old_bg = box_background_colour(box);
	css_fixed old_alpha = box_paint_opacity(box);
	if (box->transition) box->transition->duration = 0;
	if (!duration) return;
	if (!prop) prop = sh;
	if (prop && !strstr(prop, "all") && !(prop[0] >= '0' && prop[0] <= '9') && prop[0] != '.') {
		if (!strstr(prop, "background")) old_bg = bg;
		if (!strstr(prop, "opacity")) old_alpha = alpha;
	}
	if (old_bg == bg && old_alpha == alpha) return;
	if (!box->transition)
		box->transition = talloc_zero(box, struct box_transition);
	struct box_transition *t = box->transition;
	if (!t) return;
	uint64_t now = 0;
	nsu_getmonotonic_ms(&now);
	t->start = now + wait;
	t->duration = duration;
	t->linear = timing ? strstr(timing, "linear") != NULL : sh && strstr(sh, "linear");
	t->background = old_bg;
	t->opacity = old_alpha;
	if (html->transition_until < t->start + duration)
		html->transition_until = t->start + duration;
	if (!html->transition_pending)
		html->transition_pending = guit->misc->schedule(16,
				html_transition_tick, html) == NSERROR_OK;
	if (!html->transition_pending) t->duration = 0;
}

/* A style attribute can change paint without rebuilding the layout tree. */
void html_box_update_paint_style(html_content *html, dom_node *node,
		dom_string *inline_style)
{
	struct box_construct_props props;
	struct box *box;
	css_select_results *styles;
	const css_computed_style *style;
	css_color background;
	uint8_t visibility;

	if (!html->had_initial_layout || html->aborted ||
	    !nsoption_bool(author_level_css))
		return;

	box = box_for_node(node);
	if (box == NULL) {
		dom_node *parent = NULL;
		struct box *parent_box;

		if (dom_node_get_parent_node(node, &parent) != DOM_NO_ERR || parent == NULL)
			return;
		parent_box = box_for_node(parent);
		dom_node_unref(parent);
		if (parent_box == NULL || parent_box->style == NULL)
			return;
	} else if (box->style == NULL) {
		return;
	}

	nscss_invalidate_node_style(node);
	box_extract_properties(node, &props);
	styles = box_select_style(html, props.parent_style,
			props.node_is_root ? NULL : html->layout->style,
			node, inline_style);
	if (styles == NULL)
		return;

	style = styles->styles[CSS_PSEUDO_ELEMENT_NONE];
	if (ns_computed_display(style, props.node_is_root) !=
	    (box == NULL ? CSS_DISPLAY_NONE :
	     ns_computed_display(box->style, props.node_is_root)) ||
	    (box != NULL && box_style_needs_layout(box->style, style))) {
		css_select_results_destroy(styles);
		html_update_display_change(html, node, true);
		return;
	}
	html_update_display_change(html, node, false);
	if (box == NULL) {
		css_select_results_destroy(styles);
		return;
	}
	css_fixed target_alpha = F_1;
	css_computed_opacity(style, &target_alpha);
	css_computed_background_color(style, &background);
	css_color last_bg = box_background_colour(box);
	css_fixed last_alpha = box_paint_opacity(box);
	bool changed = background != ((box->flags & PAINT_STYLE_OVERRIDE) ?
			box->paint_background : last_bg) ||
			target_alpha != (box->has_paint_opacity ? box->paint_opacity : last_alpha);
	if (changed) {
		transition_begin(html, box, style, background, target_alpha);
		box->paint_opacity = target_alpha;
		box->has_paint_opacity = true;
	}
	visibility = css_computed_visibility(style);
	css_fixed bx = 0, by = 0;
	css_unit ux = CSS_UNIT_PX, uy = CSS_UNIT_PX;
	css_computed_background_position(style, &bx, &ux, &by, &uy);
	if (!(box->flags & PAINT_STYLE_OVERRIDE))
		css_computed_background_position(box->style, &box->paint_bg_x,
				&box->paint_bg_x_unit, &box->paint_bg_y, &box->paint_bg_y_unit);

	/* A positioned child can move without a document-wide reflow. */
	if (css_computed_position(style) == CSS_POSITION_ABSOLUTE) {
		/* Inline wrappers and static ancestors do not establish the
		 * containing block. Account for their local offsets. */
		int cx = 0, cy = 0;
		for (struct box *parent = box->parent;
		     parent != NULL && parent->parent != NULL; parent = parent->parent) {
			if (parent->style != NULL &&
			    css_computed_position(parent->style) != CSS_POSITION_STATIC)
				break;
			cx += parent->x;
			cy += parent->y;
		}
		css_fixed value = 0;
		css_unit unit = CSS_UNIT_PX;
		int x = box->x, y = box->y;
		if (css_computed_left(style, &value, &unit) == CSS_LEFT_SET && unit == CSS_UNIT_PX)
			x = FIXTOINT(css_unit_len2device_px(style, &html->unit_len_ctx, value, unit))
					+ box->margin[LEFT] + box->border[LEFT].width - cx + box->css_dx;
		if (css_computed_top(style, &value, &unit) == CSS_TOP_SET && unit == CSS_UNIT_PX)
			y = FIXTOINT(css_unit_len2device_px(style, &html->unit_len_ctx, value, unit))
					+ box->margin[TOP] + box->border[TOP].width - cy + box->css_dy;
		if (x != box->x || y != box->y) {
			html__redraw_a_box(html, box);
			box->x = x;
			box->y = y;
			html__redraw_a_box(html, box);
		}
	}
	css_select_results_destroy(styles);

	if (!changed && background == box_background_colour(box) &&
	    visibility == box_visibility(box) &&
	    bx == box->paint_bg_x && by == box->paint_bg_y &&
	    ux == box->paint_bg_x_unit && uy == box->paint_bg_y_unit)
		return;

	if (visibility != box_visibility(box))
		box_update_anonymous_visibility(box, visibility);
	box->paint_bg_x = bx;
	box->paint_bg_y = by;
	box->paint_bg_x_unit = ux;
	box->paint_bg_y_unit = uy;
	box->paint_background = background;
	box->paint_visibility = visibility;
	box->flags |= PAINT_STYLE_OVERRIDE;
	if (box == html->layout || box->parent == html->layout)
		content__request_redraw(&html->base, 0, 0,
				html->base.width, html->base.height);
	else
		html__redraw_a_box(html, box);
}


/**
 * Construct the box required for a generated element.
 *
 * \param n        XML node of type XML_ELEMENT_NODE
 * \param content  Content of type CONTENT_HTML that is being processed
 * \param box      Box which may have generated content
 * \param style    Complete computed style for pseudo element, or NULL
 *
 * \todo This is currently incomplete. It just does enough to support
 * the clearfix hack. (http://www.positioniseverything.net/easyclearing.html )
 */
static void
box_construct_generate(dom_node *n,
		       html_content *content,
		       struct box *box,
		       const css_computed_style *style)
{
	struct box *gen = NULL;
	enum css_display_e computed_display;
	const css_computed_content_item *c_item;

	if (box->type != BOX_BLOCK && box->type != BOX_INLINE_BLOCK)
		return;

	/* To determine if an element has a pseudo element, we select
	 * for it and test to see if the returned style's content
	 * property is set to normal. */
	if (style == NULL ||
			css_computed_content(style, &c_item) !=
			CSS_CONTENT_SET) {
		/* No pseudo element */
		return;
	}

	/* create box for this element */
	computed_display = ns_computed_display(style, box_is_root(n));
	if (computed_display == CSS_DISPLAY_BLOCK ||
			computed_display == CSS_DISPLAY_TABLE) {
		/* Block pseudo-elements can also establish an empty spacer. */

		/** \todo Not wise to drop const from the computed style */
		gen = box_create(NULL, (css_computed_style *) style,
				false, NULL, NULL, NULL, NULL, content->bctx);
		if (gen == NULL) {
			return;
		}

		/* set box type from computed display */
		gen->type = box_map[ns_computed_display(
				style, box_is_root(n))];

		box_add_child(box, gen);
	} else if (computed_display == CSS_DISPLAY_INLINE) {
		gen = box;
	} else {
		return;
	}

	/* Literal generated content participates in normal line layout.
	 * The originating element owns the computed pseudo style. */
	struct box *line = gen->last;
	for (; c_item != NULL && c_item->type != CSS_COMPUTED_CONTENT_NONE; c_item++) {
		if (c_item->type != CSS_COMPUTED_CONTENT_STRING ||
		    lwc_string_length(c_item->data.string) == 0)
			continue;
		if (line == NULL || line->type != BOX_INLINE_CONTAINER) {
			line = box_create(NULL, NULL, false, NULL, NULL, NULL,
					NULL, content->bctx);
			if (line == NULL)
				return;
			line->type = BOX_INLINE_CONTAINER;
			box_add_child(gen, line);
		}
		struct box *text = box_create(NULL, (css_computed_style *)style,
				false, NULL, NULL, NULL, NULL, content->bctx);
		if (text == NULL)
			return;
		text->type = BOX_TEXT;
		text->length = lwc_string_length(c_item->data.string);
		text->text = talloc_strndup(content->bctx,
				lwc_string_data(c_item->data.string), text->length);
		if (text->text == NULL)
			return;
		box_add_child(line, text);
	}
}


/**
 * Construct a list marker box
 *
 * \param box      Box to attach marker to
 * \param title    Current title attribute
 * \param ctx      Box construction context
 * \param parent   Current block-level container
 * \return true on success, false on memory exhaustion
 */
static bool
box_construct_marker(struct box *box,
		     const char *title,
		     struct box_construct_ctx *ctx,
		     struct box *parent)
{
	lwc_string *image_uri;
	struct box *marker;
	enum css_list_style_type_e list_style_type;

	marker = box_create(NULL, box->style, false, NULL, NULL, title,
			NULL, ctx->bctx);
	if (marker == false)
		return false;

	marker->type = BOX_BLOCK;

	list_style_type = css_computed_list_style_type(box->style);

	/** \todo marker content (list-style-type) */
	switch (list_style_type) {
	case CSS_LIST_STYLE_TYPE_DISC:
		/* 2022 BULLET */
		marker->text = (char *) "\342\200\242";
		marker->length = 3;
		break;

	case CSS_LIST_STYLE_TYPE_CIRCLE:
		/* 25CB WHITE CIRCLE */
		marker->text = (char *) "\342\227\213";
		marker->length = 3;
		break;

	case CSS_LIST_STYLE_TYPE_SQUARE:
		/* 25AA BLACK SMALL SQUARE */
		marker->text = (char *) "\342\226\252";
		marker->length = 3;
		break;

	default:
		/* Numerical list counters get handled in layout. */
		/* Fall through. */
	case CSS_LIST_STYLE_TYPE_NONE:
		marker->text = NULL;
		marker->length = 0;
		break;
	}

	if (css_computed_list_style_image(box->style, &image_uri) == CSS_LIST_STYLE_IMAGE_URI &&
	    (image_uri != NULL) &&
	    (nsoption_bool(foreground_images) == true)) {
		nsurl *url;
		nserror error;

		/* TODO: we get a url out of libcss as a lwc string, but
		 *       earlier we already had it as a nsurl after we
		 *       nsurl_joined it.  Can this be improved?
		 *       For now, just making another nsurl. */
		error = nsurl_create(lwc_string_data(image_uri), &url);
		if (error != NSERROR_OK)
			return false;

		if (html_fetch_object(ctx->content,
				      url,
				      marker,
				      image_types,
				      false) ==	false) {
			nsurl_unref(url);
			return false;
		}
		nsurl_unref(url);
	}

	box->list_marker = marker;
	marker->parent = box;

	return true;
}

static inline bool box__style_is_float(const struct box *box)
{
	return css_computed_float(box->style) == CSS_FLOAT_LEFT ||
	       css_computed_float(box->style) == CSS_FLOAT_RIGHT;
}

static inline bool box__is_flex(const struct box *box)
{
	return box->type == BOX_FLEX || box->type == BOX_INLINE_FLEX;
}

static inline bool box__containing_block_is_flex(
		const struct box_construct_props *props)
{
	return props->containing_block != NULL &&
	       box__is_flex(props->containing_block);
}

/**
 * Construct the box tree for an XML element.
 *
 * \param ctx               Tree construction context
 * \param convert_children  Whether to convert children
 * \return  true on success, false on memory exhaustion
 */
static bool
box_construct_element(struct box_construct_ctx *ctx, bool *convert_children)
{
	dom_string *title0, *s;
	lwc_string *id = NULL;
	enum css_display_e css_display;
	struct box *box = NULL, *old_box;
	css_select_results *styles = NULL;
	lwc_string *bgimage_uri;
	dom_exception err;
	struct box_construct_props props;
	const css_computed_style *root_style = NULL;

	assert(ctx->n != NULL);

	box_extract_properties(ctx->n, &props);

	if (props.containing_block != NULL) {
		/* In case the containing block is a pre block, we clear
		 * the PRE_STRIP flag since it is not used if we follow
		 * the pre with a tag */
		props.containing_block->flags &= ~PRE_STRIP;
	}

	if (props.node_is_root == false) {
		root_style = ctx->root_box->style;
	}

	/* Rebuilding may select styles for nodes already seen by libcss. */
	if (ctx->synchronous) {
		nscss_invalidate_node_style(ctx->n);
	}
	styles = box_get_style(ctx->content, props.parent_style, root_style,
			ctx->n);
	if (styles == NULL)
		return false;

	/* Extract title attribute, if present */
	err = dom_element_get_attribute(ctx->n, corestring_dom_title, &title0);
	if (err != DOM_NO_ERR)
		return false;

	if (title0 != NULL) {
		char *t = squash_whitespace(dom_string_data(title0));

		dom_string_unref(title0);

		if (t == NULL)
			return false;

		props.title = talloc_strdup(ctx->bctx, t);

		free(t);

		if (props.title == NULL)
			return false;
	}

	/* Extract id attribute, if present */
	err = dom_element_get_attribute(ctx->n, corestring_dom_id, &s);
	if (err != DOM_NO_ERR)
		return false;

	if (s != NULL) {
		err = dom_string_intern(s, &id);
		if (err != DOM_NO_ERR)
			id = NULL;

		dom_string_unref(s);
	}

	box = box_create(styles, styles->styles[CSS_PSEUDO_ELEMENT_NONE], false,
			props.href, props.target, props.title, id,
			ctx->bctx);
	if (box == NULL)
		return false;

	/* If this is the root box, add it to the context */
	if (props.node_is_root)
		ctx->root_box = box;

	/* Deal with colspan/rowspan */
	err = dom_element_get_attribute(ctx->n, corestring_dom_colspan, &s);
	if (err != DOM_NO_ERR)
		return false;

	if (s != NULL) {
		const char *val = dom_string_data(s);

		/* Convert to a number, clamping to [1,1000] according to 4.9.11 */
		if ('0' <= val[0] && val[0] <= '9')
			box->columns = clamp(strtol(val, NULL, 10), 1, 1000);

		dom_string_unref(s);
	}

	err = dom_element_get_attribute(ctx->n, corestring_dom_rowspan, &s);
	if (err != DOM_NO_ERR)
		return false;

	if (s != NULL) {
		const char *val = dom_string_data(s);

		/* Convert to a number, clamping to [0,65534] according to 4.9.11 */
		if ('0' <= val[0] && val[0] <= '9')
			box->rows = clamp(strtol(val, NULL, 10), 0, 65534);

		dom_string_unref(s);
	}

	css_display = ns_computed_display_static(box->style);

	/* Set box type from computed display */
	if ((css_computed_position(box->style) == CSS_POSITION_ABSOLUTE ||
	     css_computed_position(box->style) == CSS_POSITION_FIXED) &&
			(css_display == CSS_DISPLAY_INLINE ||
			 css_display == CSS_DISPLAY_INLINE_BLOCK ||
			 css_display == CSS_DISPLAY_INLINE_TABLE ||
			 css_display == CSS_DISPLAY_INLINE_FLEX)) {
		/* Special case for absolute positioning: make absolute inlines
		 * into inline block so that the boxes are constructed in an
		 * inline container as if they were not absolutely positioned.
		 * Layout expects and handles this. */
		box->type = box_map[CSS_DISPLAY_INLINE_BLOCK];
	} else if (props.node_is_root) {
		/* Special case for root element: force it to BLOCK, or the
		 * rest of the layout will break. */
		box->type = BOX_BLOCK;
	} else {
		/* Normal mapping */
		box->type = box_map[ns_computed_display(box->style,
				props.node_is_root)];

		if (props.containing_block->type == BOX_FLEX ||
		    props.containing_block->type == BOX_INLINE_FLEX) {
			/* Propagate item blockification through boxless ancestors.
			 * Their children will become direct items at normalisation. */
			if (css_display == CSS_DISPLAY_CONTENTS)
				box->type = BOX_FLEX;
			/* Blockification */
			switch (box->type) {
			case BOX_INLINE_FLEX:
				box->type = BOX_FLEX;
				break;
			case BOX_INLINE:
			case BOX_INLINE_BLOCK:
			case BOX_TABLE_CELL:
			case BOX_TABLE_ROW:
			case BOX_TABLE_ROW_GROUP:
				/* Internal table boxes also blockify as direct flex items.
				 * Otherwise anonymous tables break the item's flex sizing.
				 * A direct inline child is itself the grid/flex item.
				 * Wrapping it in an anonymous block loses placement,
				 * sizing and ordering from the child's computed style. */
				box->type = BOX_BLOCK;
				break;
			default:
				break;
			}
		}
	}

	if (convert_special_elements(ctx->n,
				     ctx->content,
				     box,
				     convert_children) == false) {
		return false;
	}

	/* Handle the :before pseudo element */
	if (!(box->flags & IS_REPLACED)) {
		box_construct_generate(ctx->n, ctx->content, box,
				box->styles->styles[CSS_PSEUDO_ELEMENT_BEFORE]);
	}

	if (box->type == BOX_NONE || (ns_computed_display(box->style,
			props.node_is_root) == CSS_DISPLAY_NONE &&
			props.node_is_root == false)) {
		css_select_results_destroy(styles);
		box->styles = NULL;
		box->style = NULL;

		/* Invalidate associated gadget, if any */
		if (box->gadget != NULL) {
			box->gadget->box = NULL;
			box->gadget = NULL;
		}

		/* Can't do this, because the lifetimes of boxes and gadgets
		 * are inextricably linked. Fortunately, talloc will save us
		 * (for now) */
		/* box_free_box(box); */

		*convert_children = false;

		return true;
	}

	/* Attach DOM node to box */
	err = dom_node_set_user_data(ctx->n,
			corestring_dom___ns_key_box_node_data, box, NULL,
			(void *) &old_box);
	if (err != DOM_NO_ERR)
		return false;

	/* Attach box to DOM node */
	box->node = dom_node_ref(ctx->n);

	if (props.inline_container == NULL &&
			(box->type == BOX_INLINE ||
			 box->type == BOX_BR ||
			 box->type == BOX_INLINE_BLOCK ||
			 box->type == BOX_INLINE_FLEX ||
			 (box__style_is_float(box) &&
			  !box__containing_block_is_flex(&props))) &&
			props.node_is_root == false) {
		/* Found an inline child of a block without a current container
		 * (i.e. this box is the first child of its parent, or was
		 * preceded by block-level siblings) */
		assert(props.containing_block != NULL &&
				"Box must have containing block.");

		props.inline_container = box_create(NULL, NULL, false, NULL,
				NULL, NULL, NULL, ctx->bctx);
		if (props.inline_container == NULL)
			return false;

		props.inline_container->type = BOX_INLINE_CONTAINER;

		box_add_child(props.containing_block, props.inline_container);
	}

	/* Kick off fetch for any background image */
	const char *image_url = css_computed_tokens(box->style, CSS_PROP_MASK_IMAGE);
	if (!image_url && css_computed_background_image(box->style, &bgimage_uri) ==
			CSS_BACKGROUND_IMAGE_IMAGE && bgimage_uri)
		image_url = lwc_string_data(bgimage_uri);
	if (image_url && nsoption_bool(background_images)) {
		nsurl *url;
		nserror error;

		/* TODO: we get a url out of libcss as a lwc string, but
		 *       earlier we already had it as a nsurl after we
		 *       nsurl_joined it.  Can this be improved?
		 *       For now, just making another nsurl. */
		error = nsurl_create(image_url, &url);
		if (error == NSERROR_OK) {
			/* Fetch image if we got a valid URL */
			if (html_fetch_object(ctx->content,
					      url,
					      box,
					      image_types,
					      true) == false) {
				nsurl_unref(url);
				return false;
			}
			nsurl_unref(url);
		}
	}

	if (*convert_children)
		box->flags |= CONVERT_CHILDREN;

	if (box->type == BOX_INLINE || box->type == BOX_BR ||
			box->type == BOX_INLINE_FLEX ||
			box->type == BOX_INLINE_BLOCK) {
		/* Inline container must exist, as we'll have
		 * created it above if it didn't */
		assert(props.inline_container != NULL);

		box_add_child(props.inline_container, box);
	} else {
		if (ns_computed_display(box->style, props.node_is_root) ==
				CSS_DISPLAY_LIST_ITEM) {
			/* List item: compute marker */
			if (box_construct_marker(box, props.title, ctx,
					props.containing_block) == false)
				return false;
		}

		if (props.node_is_root == false &&
				box__containing_block_is_flex(&props) == false &&
				(css_computed_float(box->style) ==
				CSS_FLOAT_LEFT ||
				css_computed_float(box->style) ==
				CSS_FLOAT_RIGHT)) {
			/* Float: insert a float between the parent and box. */
			struct box *flt = box_create(NULL, NULL, false,
					props.href, props.target, props.title,
					NULL, ctx->bctx);
			if (flt == NULL)
				return false;

			if (css_computed_float(box->style) == CSS_FLOAT_LEFT)
				flt->type = BOX_FLOAT_LEFT;
			else
				flt->type = BOX_FLOAT_RIGHT;

			box_add_child(props.inline_container, flt);
			box_add_child(flt, box);
		} else {
			/* Non-floated block-level box: add to containing block
			 * if there is one. If we're the root box, then there
			 * won't be. */
			if (props.containing_block != NULL)
				box_add_child(props.containing_block, box);
		}
	}

	return true;
}


/**
 * Complete construction of the box tree for an element.
 *
 * \param n        DOM node to construct for
 * \param content  Containing document
 *
 * This will be called after all children of an element have been processed
 */
static void box_construct_element_after(dom_node *n, html_content *content)
{
	struct box_construct_props props;
	struct box *box = box_for_node(n);

	assert(box != NULL);

	box_extract_properties(n, &props);

	if (box->type == BOX_INLINE || box->type == BOX_BR) {
		/* Insert INLINE_END into containing block */
		struct box *inline_end;
		bool has_children;
		dom_exception err;

		err = dom_node_has_child_nodes(n, &has_children);
		if (err != DOM_NO_ERR)
			return;

		if (has_children == false ||
				(box->flags & CONVERT_CHILDREN) == 0) {
			/* No children, or didn't want children converted */
			return;
		}

		if (props.inline_container == NULL) {
			/* Create inline container if we don't have one */
			props.inline_container = box_create(NULL, NULL, false,
					NULL, NULL, NULL, NULL, content->bctx);
			if (props.inline_container == NULL)
				return;

			props.inline_container->type = BOX_INLINE_CONTAINER;

			box_add_child(props.containing_block,
					props.inline_container);
		}

		inline_end = box_create(NULL, box->style, false,
				box->href, box->target, box->title,
				box->id == NULL ? NULL :
				lwc_string_ref(box->id), content->bctx);
		if (inline_end != NULL) {
			inline_end->type = BOX_INLINE_END;

			assert(props.inline_container != NULL);

			box_add_child(props.inline_container, inline_end);

			box->inline_end = inline_end;
			inline_end->inline_end = box;
		}
	} else if (!(box->flags & IS_REPLACED)) {
		/* Handle the :after pseudo element */
		box_construct_generate(n, content, box,
				box->styles->styles[CSS_PSEUDO_ELEMENT_AFTER]);
	}
}


/**
 * Find the next node in the DOM tree, completing element construction
 * where appropriate.
 *
 * \param n                 Current node
 * \param content           Containing content
 * \param convert_children  Whether to consider children of \a n
 * \return Next node to process, or NULL if complete
 *
 * \note \a n will be unreferenced
 */
static dom_node *
next_node(dom_node *n, html_content *content, bool convert_children)
{
	dom_node *next = NULL;
	bool has_children;
	dom_exception err;

	err = dom_node_has_child_nodes(n, &has_children);
	if (err != DOM_NO_ERR) {
		dom_node_unref(n);
		return NULL;
	}

	if (convert_children && has_children) {
		err = dom_node_get_first_child(n, &next);
		if (err != DOM_NO_ERR) {
			dom_node_unref(n);
			return NULL;
		}
		dom_node_unref(n);
	} else {
		err = dom_node_get_next_sibling(n, &next);
		if (err != DOM_NO_ERR) {
			dom_node_unref(n);
			return NULL;
		}

		if (next != NULL) {
			if (box_for_node(n) != NULL)
				box_construct_element_after(n, content);
			dom_node_unref(n);
		} else {
			if (box_for_node(n) != NULL)
				box_construct_element_after(n, content);

			while (box_is_root(n) == false) {
				dom_node *parent = NULL;
				dom_node *parent_next = NULL;

				err = dom_node_get_parent_node(n, &parent);
				if (err != DOM_NO_ERR) {
					dom_node_unref(n);
					return NULL;
				}

				assert(parent != NULL);

				err = dom_node_get_next_sibling(parent,
						&parent_next);
				if (err != DOM_NO_ERR) {
					dom_node_unref(parent);
					dom_node_unref(n);
					return NULL;
				}

				if (parent_next != NULL) {
					dom_node_unref(parent_next);
					dom_node_unref(parent);
					break;
				}

				dom_node_unref(n);
				n = parent;
				parent = NULL;

				if (box_for_node(n) != NULL) {
					box_construct_element_after(
							n, content);
				}
			}

			if (box_is_root(n) == false) {
				dom_node *parent = NULL;

				err = dom_node_get_parent_node(n, &parent);
				if (err != DOM_NO_ERR) {
					dom_node_unref(n);
					return NULL;
				}

				assert(parent != NULL);

				err = dom_node_get_next_sibling(parent, &next);
				if (err != DOM_NO_ERR) {
					dom_node_unref(parent);
					dom_node_unref(n);
					return NULL;
				}

				if (box_for_node(parent) != NULL) {
					box_construct_element_after(parent,
							content);
				}

				dom_node_unref(parent);
			}

			dom_node_unref(n);
		}
	}

	return next;
}


/**
 * Apply the CSS text-transform property to given text for its ASCII chars.
 *
 * \param  s	string to transform
 * \param  len  length of s
 * \param  tt	transform type
 */
static void
box_text_transform(char *s, unsigned int len, enum css_text_transform_e tt)
{
	unsigned int i;
	if (len == 0)
		return;
	switch (tt) {
		case CSS_TEXT_TRANSFORM_UPPERCASE:
			for (i = 0; i < len; ++i)
				if ((unsigned char) s[i] < 0x80)
					s[i] = ascii_to_upper(s[i]);
			break;
		case CSS_TEXT_TRANSFORM_LOWERCASE:
			for (i = 0; i < len; ++i)
				if ((unsigned char) s[i] < 0x80)
					s[i] = ascii_to_lower(s[i]);
			break;
		case CSS_TEXT_TRANSFORM_CAPITALIZE:
			if ((unsigned char) s[0] < 0x80)
				s[0] = ascii_to_upper(s[0]);
			for (i = 1; i < len; ++i)
				if ((unsigned char) s[i] < 0x80 &&
						ascii_is_space(s[i - 1]))
					s[i] = ascii_to_upper(s[i]);
			break;
		default:
			break;
	}
}


/**
 * Construct the box tree for an XML text node.
 *
 * \param  ctx  Tree construction context
 * \return  true on success, false on memory exhaustion
 */
static bool box_construct_text(struct box_construct_ctx *ctx)
{
	struct box_construct_props props;
	struct box *box = NULL;
	dom_string *content;
	dom_exception err;

	assert(ctx->n != NULL);

	box_extract_properties(ctx->n, &props);

	assert(props.containing_block != NULL);

	err = dom_characterdata_get_data(ctx->n, &content);
	if (err != DOM_NO_ERR || content == NULL)
		return false;

	if (css_computed_white_space(props.parent_style) ==
			CSS_WHITE_SPACE_NORMAL ||
			css_computed_white_space(props.parent_style) ==
			CSS_WHITE_SPACE_NOWRAP) {
		char *text;

		text = squash_whitespace(dom_string_data(content));

		dom_string_unref(content);

		if (text == NULL)
			return false;

		/* if the text is just a space, combine it with the preceding
		 * text node, if any */
		if (text[0] == ' ' && text[1] == 0) {
			css_fixed font_size = 0;
			css_unit font_unit;

			/* A collapsed space has no advance at an authored size of zero. */
			css_computed_font_size(props.parent_style, &font_size, &font_unit);
			if (font_size != 0 && props.inline_container != NULL) {
				assert(props.inline_container->last != NULL);

				props.inline_container->last->space =
						UNKNOWN_WIDTH;
			}

			free(text);

			return true;
		}

		if (props.inline_container == NULL) {
			/* Child of a block without a current container
			 * (i.e. this box is the first child of its parent, or
			 * was preceded by block-level siblings) */
			props.inline_container = box_create(NULL, NULL, false,
					NULL, NULL, NULL, NULL, ctx->bctx);
			if (props.inline_container == NULL) {
				free(text);
				return false;
			}

			props.inline_container->type = BOX_INLINE_CONTAINER;

			box_add_child(props.containing_block,
					props.inline_container);
		}

		/** \todo Dropping const here is not clever */
		box = box_create(NULL,
				(css_computed_style *) props.parent_style,
				false, props.href, props.target, props.title,
				NULL, ctx->bctx);
		if (box == NULL) {
			free(text);
			return false;
		}

		box->type = BOX_TEXT;

		box->text = talloc_strdup(ctx->bctx, text);
		free(text);
		if (box->text == NULL)
			return false;

		box->length = strlen(box->text);

		/* strip ending space char off */
		if (box->length > 1 && box->text[box->length - 1] == ' ') {
			box->space = UNKNOWN_WIDTH;
			box->length--;
		}

		if (css_computed_text_transform(props.parent_style) !=
				CSS_TEXT_TRANSFORM_NONE)
			box_text_transform(box->text, box->length,
				css_computed_text_transform(
					props.parent_style));

		box_add_child(props.inline_container, box);

		if (box->text[0] == ' ') {
			box->length--;

			memmove(box->text, &box->text[1], box->length);

			if (box->prev != NULL)
				box->prev->space = UNKNOWN_WIDTH;
		}
	} else {
		/* white-space: pre */
		char *text;
		size_t text_len = dom_string_byte_length(content);
		size_t i;
		char *current;
		enum css_white_space_e white_space =
				css_computed_white_space(props.parent_style);

		/* note: pre-wrap/pre-line are unimplemented */
		assert(white_space == CSS_WHITE_SPACE_PRE ||
				white_space == CSS_WHITE_SPACE_PRE_LINE ||
				white_space == CSS_WHITE_SPACE_PRE_WRAP);

		text = malloc(text_len + 1);
		dom_string_unref(content);

		if (text == NULL)
			return false;

		memcpy(text, dom_string_data(content), text_len);
		text[text_len] = '\0';

		/* TODO: Handle tabs properly */
		for (i = 0; i < text_len; i++)
			if (text[i] == '\t')
				text[i] = ' ';

		if (css_computed_text_transform(props.parent_style) !=
				CSS_TEXT_TRANSFORM_NONE)
			box_text_transform(text, strlen(text),
				css_computed_text_transform(
						props.parent_style));

		current = text;

		/* swallow a single leading new line */
		if (props.containing_block->flags & PRE_STRIP) {
			switch (*current) {
			case '\n':
				current++;
				break;
			case '\r':
				current++;
				if (*current == '\n')
					current++;
				break;
			}
			props.containing_block->flags &= ~PRE_STRIP;
		}

		do {
			size_t len = strcspn(current, "\r\n");

			char old = current[len];

			current[len] = 0;

			if (props.inline_container == NULL) {
				/* Child of a block without a current container
				 * (i.e. this box is the first child of its
				 * parent, or was preceded by block-level
				 * siblings) */
				props.inline_container = box_create(NULL, NULL,
						false, NULL, NULL, NULL, NULL,
						ctx->bctx);
				if (props.inline_container == NULL) {
					free(text);
					return false;
				}

				props.inline_container->type =
						BOX_INLINE_CONTAINER;

				box_add_child(props.containing_block,
						props.inline_container);
			}

			/** \todo Dropping const isn't clever */
			box = box_create(NULL,
				(css_computed_style *) props.parent_style,
				false, props.href, props.target, props.title,
				NULL, ctx->bctx);
			if (box == NULL) {
				free(text);
				return false;
			}

			box->type = BOX_TEXT;

			box->text = talloc_strdup(ctx->bctx, current);
			if (box->text == NULL) {
				free(text);
				return false;
			}

			box->length = strlen(box->text);

			box_add_child(props.inline_container, box);

			current[len] = old;

			current += len;

			if (current[0] != '\0') {
				/* Linebreak: create new inline container */
				props.inline_container = box_create(NULL, NULL,
						false, NULL, NULL, NULL, NULL,
						ctx->bctx);
				if (props.inline_container == NULL) {
					free(text);
					return false;
				}

				props.inline_container->type =
						BOX_INLINE_CONTAINER;

				box_add_child(props.containing_block,
						props.inline_container);

				if (current[0] == '\r' && current[1] == '\n')
					current += 2;
				else
					current++;
			}
		} while (*current);

		free(text);
	}

	return true;
}


/**
 * Convert an ELEMENT node to a box tree fragment,
 * then schedule conversion of the next ELEMENT node
 */
static void convert_xml_to_box(struct box_construct_ctx *ctx)
{
	dom_node *next;
	bool convert_children;
	uint32_t num_processed = 0;
#ifdef __3DS__
	/* Bound each slice by CPU time instead of yielding after every
	 * 32 elements, even for cheap runs of text and inline elements. */
	const uint64_t start_tick = svcGetSystemTick();
	const uint32_t max_processed_before_yield = 256;
#else
	const uint32_t max_processed_before_yield = 32;
#endif

	do {
		convert_children = true;

		assert(ctx->n != NULL);
#ifdef __3DS__
		if ((ctx->elements++ & 511u) == 0) {
			unsigned used = mallinfo().uordblks;
			/* Reserve room for normalisation, callbacks and error UI. */
			if (used > __ctru_heap_size - 4u * 1024 * 1024) {
				NSLOG(netsurf, WARNING, "Layout memory limit at element %u", ctx->elements);
				ctx->cb(ctx->content, false);
				dom_node_unref(ctx->n);
				free(ctx);
				return;
			}
		}
#endif
		if (box_construct_element(ctx, &convert_children) == false) {
			ctx->cb(ctx->content, false);
			dom_node_unref(ctx->n);
			free(ctx);
			return;
		}

		/* Find next element to process, converting text nodes as we go */
		next = next_node(ctx->n, ctx->content, convert_children);
		while (next != NULL) {
			dom_node_type type;
			dom_exception err;

			err = dom_node_get_node_type(next, &type);
			if (err != DOM_NO_ERR) {
				ctx->cb(ctx->content, false);
				dom_node_unref(next);
				free(ctx);
				return;
			}

			if (type == DOM_ELEMENT_NODE)
				break;

			if (type == DOM_TEXT_NODE) {
				ctx->n = next;
				if (box_construct_text(ctx) == false) {
					ctx->cb(ctx->content, false);
					dom_node_unref(ctx->n);
					free(ctx);
					return;
				}
			}

			next = next_node(next, ctx->content, true);
		}

		ctx->n = next;

		if (next == NULL) {
			/* Conversion complete */
			struct box root;

			memset(&root, 0, sizeof(root));

			root.type = BOX_BLOCK;
			root.children = root.last = ctx->root_box;
			root.children->parent = &root;

			/** \todo Remove box_normalise_block */
			if (box_normalise_block(&root, ctx->root_box,
					ctx->content) == false) {
				ctx->cb(ctx->content, false);
			} else {
				ctx->content->layout = root.children;
				ctx->content->layout->parent = NULL;

				ctx->cb(ctx->content, true);
			}

			assert(ctx->n == NULL);

			free(ctx);
			return;
		}
#ifdef __3DS__
		if (!ctx->synchronous && (num_processed & 7u) == 7u &&
				svcGetSystemTick() - start_tick >= 268123480ULL / 14)
			break;
#endif
	} while (ctx->synchronous || ++num_processed < max_processed_before_yield);

	/* More work to do: schedule a continuation */
	guit->misc->schedule(0, (void *)convert_xml_to_box, ctx);
}


static nserror
dom_to_box_begin(dom_node *n, html_content *c, box_construct_complete_cb cb,
		void **box_conversion_context)
{
	struct box_construct_ctx *ctx;

	assert(box_conversion_context != NULL);

	if (c->bctx == NULL) {
		/* create a context allocation for this box tree */
		c->bctx = talloc_zero(0, int);
		if (c->bctx == NULL) {
			return NSERROR_NOMEM;
		}
	}

	ctx = malloc(sizeof(*ctx));
	if (ctx == NULL) {
		return NSERROR_NOMEM;
	}

	ctx->content = c;
	ctx->n = dom_node_ref(n);
	ctx->root_box = NULL;
	ctx->cb = cb;
	ctx->bctx = c->bctx;
	ctx->synchronous = false;
#ifdef __3DS__
	ctx->elements = 0;
#endif

	*box_conversion_context = ctx;

	return NSERROR_OK;
}

nserror dom_to_box(dom_node *n, html_content *c, box_construct_complete_cb cb,
		void **box_conversion_context)
{
	nserror err = dom_to_box_begin(n, c, cb, box_conversion_context);

	if (err != NSERROR_OK)
		return err;
	err = guit->misc->schedule(0, (void *)convert_xml_to_box, *box_conversion_context);
	if (err != NSERROR_OK) {
		struct box_construct_ctx *ctx = *box_conversion_context;
		dom_node_unref(ctx->n);
		free(ctx);
		*box_conversion_context = NULL;
	}
	return err;
}

nserror dom_to_box_sync(dom_node *n, html_content *c, box_construct_complete_cb cb)
{
	void *context;
	nserror err = dom_to_box_begin(n, c, cb, &context);
	struct box_construct_ctx *ctx;

	if (err != NSERROR_OK)
		return err;
	ctx = context;
	ctx->synchronous = true;
	convert_xml_to_box(ctx);
	return NSERROR_OK;
}


/* exported function documented in html/box_construct.h */
nserror cancel_dom_to_box(void *box_conversion_context)
{
	struct box_construct_ctx *ctx = box_conversion_context;
	nserror err;

	err = guit->misc->schedule(-1, (void *)convert_xml_to_box, ctx);
	if (err != NSERROR_OK) {
		return err;
	}

	dom_node_unref(ctx->n);
	free(ctx);

	return NSERROR_OK;
}


/* exported function documented in html/box_construct.h */
struct box *box_for_node(dom_node *n)
{
	struct box *box = NULL;
	dom_exception err;

	err = dom_node_get_user_data(n, corestring_dom___ns_key_box_node_data,
			(void *) &box);
	if (err != DOM_NO_ERR)
		return NULL;

	return box;
}

/* exported function documented in html/box_construct.h */
bool
box_extract_link(const html_content *content,
		 const dom_string *dsrel,
		 nsurl *base,
		 nsurl **result)
{
	char *s, *s1, *apos0 = 0, *apos1 = 0, *quot0 = 0, *quot1 = 0;
	unsigned int i, j, end;
	nserror error;
	const char *rel;

	rel = dom_string_data(dsrel);

	s1 = s = malloc(3 * strlen(rel) + 1);
	if (!s)
		return false;

	/* copy to s, removing white space and control characters */
	for (i = 0; rel[i] && ascii_is_space(rel[i]); i++)
		;
	for (end = strlen(rel);
	     (end != i) && ascii_is_space(rel[end - 1]);
	     end--)
		;
	for (j = 0; i != end; i++) {
		if ((unsigned char) rel[i] < 0x20) {
			; /* skip control characters */
		} else if (rel[i] == ' ') {
			s[j++] = '%';
			s[j++] = '2';
			s[j++] = '0';
		} else {
			s[j++] = rel[i];
		}
	}
	s[j] = 0;

	if (content->enable_scripting == false) {
		/* extract first quoted string out of "javascript:" link */
		if (strncmp(s, "javascript:", 11) == 0) {
			apos0 = strchr(s, '\'');
			if (apos0)
				apos1 = strchr(apos0 + 1, '\'');
			quot0 = strchr(s, '"');
			if (quot0)
				quot1 = strchr(quot0 + 1, '"');
			if (apos0 && apos1 &&
					(!quot0 || !quot1 || apos0 < quot0)) {
				*apos1 = 0;
				s1 = apos0 + 1;
			} else if (quot0 && quot1) {
				*quot1 = 0;
				s1 = quot0 + 1;
			}
		}
	}

	/* construct absolute URL */
	error = nsurl_join(base, s1, result);
	free(s);
	if (error != NSERROR_OK) {
		*result = NULL;
		return false;
	}

	return true;
}
