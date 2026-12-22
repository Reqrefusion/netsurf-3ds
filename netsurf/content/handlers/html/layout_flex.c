/*
 * Copyright 2022 Michael Drake <tlsa@netsurf-browser.org>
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
 * HTML layout implementation: display: flex.
 *
 * Layout is carried out in two stages:
 *
 * 1. + calculation of minimum / maximum box widths, and
 *    + determination of whether block level boxes will have >zero height
 *
 * 2. + layout (position and dimensions)
 *
 * In most cases the functions for the two stages are a corresponding pair
 * layout_minmax_X() and layout_X().
 */

#include <stdlib.h>
#include <math.h>
#include <limits.h>
#include <string.h>

#include "utils/log.h"
#include "utils/utils.h"

#include "html/box.h"
#include "html/html.h"
#include "html/private.h"
#include "html/box_inspect.h"
#include "html/layout_internal.h"

/**
 * Flex item data
 */
struct flex_item_data {
	enum css_flex_basis_e basis;
	css_fixed basis_length;
	css_unit basis_unit;
	struct box *box;

	css_fixed shrink;
	css_fixed grow;

	int min_main;
	int max_main;
	int min_cross;
	int max_cross;

	int32_t order;
	size_t source_index;
	int target_main_size;
	int base_size;
	int main_size;
	size_t line;
	int grid_span;

	bool freeze;
	bool min_violation;
	bool max_violation;
};

/**
 * Flex line data
 */
struct flex_line_data {
	int main_size;
	int cross_size;

	int used_main_size;
	int gaps;
	int in_flow;
	int main_auto_margin_count;

	int pos;

	size_t first;
	size_t count;
	size_t frozen;
};

/**
 * Flex layout context
 */
struct flex_ctx {
	html_content *content;
	const struct box *flex;
	const css_unit_ctx *unit_len_ctx;

	int main_size;
	int cross_size;

	int available_main;
	int available_cross;
	int main_gap;
	int cross_gap;

	bool horizontal;
	bool main_reversed;
	enum css_flex_wrap_e wrap;

	struct flex_items {
		size_t count;
		struct flex_item_data *data;
	} item;

	struct flex_lines {
		size_t count;
		size_t alloc;
		struct flex_line_data *data;
	} line;
};

/**
 * Destroy a flex layout context
 *
 * \param[in] ctx  Flex layout context
 */
static void layout_flex_ctx__destroy(struct flex_ctx *ctx)
{
	if (ctx != NULL) {
		free(ctx->item.data);
		free(ctx->line.data);
		free(ctx);
	}
}

/**
 * Create a flex layout context
 *
 * \param[in] content  HTML content containing flex box
 * \param[in] flex     Box to create layout context for
 * \return flex layout context or NULL on error
 */
static struct flex_ctx *layout_flex_ctx__create(
		html_content *content,
		const struct box *flex)
{
	struct flex_ctx *ctx;

	ctx = calloc(1, sizeof(*ctx));
	if (ctx == NULL) {
		return NULL;
	}
	ctx->line.alloc = 1;

	ctx->item.count = box_count_children(flex);
	ctx->item.data = calloc(ctx->item.count, sizeof(*ctx->item.data));
	if (ctx->item.data == NULL) {
		layout_flex_ctx__destroy(ctx);
		return NULL;
	}

	ctx->line.alloc = 1;
	ctx->line.data = calloc(ctx->line.alloc, sizeof(*ctx->line.data));
	if (ctx->line.data == NULL) {
		layout_flex_ctx__destroy(ctx);
		return NULL;
	}

	ctx->flex = flex;
	ctx->content = content;
	ctx->unit_len_ctx = &content->unit_len_ctx;

	ctx->wrap = css_computed_flex_wrap(flex->style);
	ctx->horizontal = lh__flex_main_is_horizontal(flex);
	ctx->main_reversed = lh__flex_direction_reversed(flex);

	return ctx;
}

/**
 * Find box side representing the start of flex container in main direction.
 *
 * \param[in] ctx   Flex layout context.
 * \return the start side.
 */
static enum box_side layout_flex__main_start_side(
		const struct flex_ctx *ctx)
{
	if (ctx->horizontal) {
		return (ctx->main_reversed) ? RIGHT : LEFT;
	} else {
		return (ctx->main_reversed) ? BOTTOM : TOP;
	}
}

/**
 * Find box side representing the end of flex container in main direction.
 *
 * \param[in] ctx   Flex layout context.
 * \return the end side.
 */
static enum box_side layout_flex__main_end_side(
		const struct flex_ctx *ctx)
{
	if (ctx->horizontal) {
		return (ctx->main_reversed) ? LEFT : RIGHT;
	} else {
		return (ctx->main_reversed) ? TOP : BOTTOM;
	}
}

/**
 * Perform layout on a flex item
 *
 * \param[in] ctx              Flex layout context
 * \param[in] item             Item to lay out
 * \param[in] available_width  Available width for item in pixels
 * \return true on success false on failure
 */
static bool layout_flex_item(
		const struct flex_ctx *ctx,
		const struct flex_item_data *item,
		int available_width)
{
	bool success;
	struct box *b = item->box;

	switch (b->type) {
	case BOX_BLOCK:
		success = layout_block_context(b, -1, ctx->content);
		break;
	case BOX_TABLE:
		b->float_container = b->parent;
		success = layout_table(b, available_width, ctx->content);
		b->float_container = NULL;
		break;
	case BOX_FLEX:
		b->float_container = b->parent;
		success = layout_flex(b, available_width, ctx->content);
		b->float_container = NULL;
		break;
	default:
		assert(0 && "Bad flex item back type");
		success = false;
		break;
	}

	if (!success) {
		NSLOG(flex, ERROR, "box %p: layout failed", b);
	}

	return success;
}

/**
 * Calculate an item's base and target main sizes.
 *
 * \param[in] ctx              Flex layout context
 * \param[in] item             Item to get sizes of
 * \param[in] available_width  Available width in pixels
 * \return true on success false on failure
 */
static inline bool layout_flex__base_and_main_sizes(
		const struct flex_ctx *ctx,
		struct flex_item_data *item,
		int available_width)
{
	struct box *b = item->box;
	int content_min_width = b->min_width;
	int content_max_width = b->max_width;
	int delta_outer_main = lh__delta_outer_main(ctx->flex, b);

	NSLOG(flex, DEEPDEBUG, "box %p: delta_outer_main: %i",
			b, delta_outer_main);

	if (item->basis == CSS_FLEX_BASIS_SET) {
		if (item->basis_unit == CSS_UNIT_PCT) {
			item->base_size = FPCT_OF_INT_TOINT(
					item->basis_length,
					available_width);
		} else {
			item->base_size = FIXTOINT(css_unit_len2device_px(
					b->style, ctx->unit_len_ctx,
					item->basis_length,
					item->basis_unit));
		}

	} else if (item->basis == CSS_FLEX_BASIS_AUTO) {
		item->base_size = ctx->horizontal ? b->width : b->height;
	} else {
		item->base_size = AUTO;
	}

	if (ctx->horizontal == false) {
		if (b->width == AUTO) {
			/* A single-line column has a definite cross axis. Size a
			 * stretched child before measuring its wrapped content. */
			if (ctx->wrap == CSS_FLEX_WRAP_NOWRAP &&
			    lh__box_align_self(ctx->flex, b) == CSS_ALIGN_SELF_STRETCH &&
			    available_width >= 0 && available_width != UNKNOWN_WIDTH) {
				b->width = max(0, available_width - lh__delta_outer_width(b));
				if (item->max_cross >= 0) b->width = min(b->width, item->max_cross);
				b->width = max(b->width, item->min_cross);
			} else {
				b->width = min(max(content_min_width, available_width),
						content_max_width) - lh__delta_outer_width(b);
			}
		}

		if (!layout_flex_item(ctx, item, b->width)) {
			return false;
		}
	}

	if (item->base_size == AUTO) {
		if (ctx->horizontal == false) {
			item->base_size = b->height;
		} else {
			item->base_size = content_max_width - delta_outer_main;
		}
	}

	item->base_size += delta_outer_main;

	if (ctx->horizontal) {
		item->base_size = min(item->base_size, available_width);
		item->base_size = max(item->base_size, content_min_width);
	}

	item->target_main_size = item->base_size;
	item->main_size = item->base_size;

	if (item->max_main > 0 &&
	    item->main_size > item->max_main + delta_outer_main) {
		item->main_size = item->max_main + delta_outer_main;
	}

	if (item->main_size < item->min_main + delta_outer_main) {
		item->main_size = item->min_main + delta_outer_main;
	}

	NSLOG(flex, DEEPDEBUG, "flex-item box: %p: base_size: %i, main_size %i",
			b, item->base_size, item->main_size);

	return true;
}

/* Keep the DOM and box sibling chain intact for event dispatch. */
static int flex_compare_items(const void *a, const void *b)
{
	const struct flex_item_data *x = a, *y = b;
	if (x->order != y->order)
		return x->order < y->order ? -1 : 1;
	return (x->source_index > y->source_index) -
			(x->source_index < y->source_index);
}

static int flex_gap(const struct flex_ctx *ctx, bool column, int extent)
{
	css_fixed length = 0;
	css_unit unit = CSS_UNIT_PX;
	const css_computed_style *style = ctx->flex->style;
	uint8_t type = column ? css_computed_column_gap(style, &length, &unit) :
			css_computed_row_gap(style, &length, &unit);
	if (type != CSS_COLUMN_GAP_SET || length <= 0)
		return 0;
	if (unit == CSS_UNIT_PCT) {
		if (extent <= 0 || extent == AUTO || extent == UNKNOWN_WIDTH)
			return 0;
		return (int)((int64_t)extent * length / (100 * F_1));
	}
	return FIXTOINT(css_unit_len2device_px(style, ctx->unit_len_ctx,
			length, unit));
}

/**
 * Fill out all item's data in a flex container.
 *
 * \param[in] ctx              Flex layout context
 * \param[in] flex             Flex box
 * \param[in] available_width  Available width in pixels
 */
static void layout_flex_ctx__populate_item_data(
		const struct flex_ctx *ctx,
		const struct box *flex,
		int available_width)
{
	size_t i = 0;
	bool horizontal = ctx->horizontal;

	for (struct box *b = flex->children; b != NULL; b = b->next) {
		struct flex_item_data *item = &ctx->item.data[i++];

		b->float_container = b->parent;
		layout_find_dimensions(ctx->unit_len_ctx, available_width, -1,
				b, b->style, &b->width, &b->height,
				horizontal ? &item->max_main : &item->max_cross,
				horizontal ? &item->min_main : &item->min_cross,
				horizontal ? &item->max_cross : &item->max_main,
				horizontal ? &item->min_cross : &item->min_main,
				b->margin, b->padding, b->border);
		b->float_container = NULL;

		NSLOG(flex, DEEPDEBUG, "flex-item box: %p: width: %i",
				b, b->width);

		item->box = b;
		item->source_index = i - 1;
		css_computed_order(b->style, &item->order);
		item->basis = css_computed_flex_basis(b->style,
				&item->basis_length, &item->basis_unit);

		css_computed_flex_shrink(b->style, &item->shrink);
		css_computed_flex_grow(b->style, &item->grow);

		layout_flex__base_and_main_sizes(ctx, item, available_width);
	}
	if (i > 1)
		qsort(ctx->item.data, i, sizeof(*ctx->item.data), flex_compare_items);
}

/**
 * Ensure context's lines array has a free space
 *
 * \param[in] ctx  Flex layout context
 * \return true on success false on out of memory
 */
static bool layout_flex_ctx__ensure_line(struct flex_ctx *ctx)
{
	struct flex_line_data *temp;
	size_t line_alloc = ctx->line.alloc * 2;

	if (ctx->line.alloc > ctx->line.count) {
		return true;
	}

	temp = realloc(ctx->line.data, sizeof(*ctx->line.data) * line_alloc);
	if (temp == NULL) {
		return false;
	}
	ctx->line.data = temp;

	memset(ctx->line.data + ctx->line.alloc, 0,
	       sizeof(*ctx->line.data) * (line_alloc - ctx->line.alloc));
	ctx->line.alloc = line_alloc;

	return true;
}

/**
 * Assigns flex items to the line and returns the line
 *
 * \param[in] ctx         Flex layout context
 * \param[in] item_index  Index to first item to assign to this line
 * \return Pointer to the new line, or NULL on error.
 */
static struct flex_line_data *layout_flex__build_line(struct flex_ctx *ctx,
		size_t item_index)
{
	enum box_side start_side = layout_flex__main_start_side(ctx);
	enum box_side end_side = layout_flex__main_end_side(ctx);
	struct flex_line_data *line;
	int used_main = 0;

	if (!layout_flex_ctx__ensure_line(ctx)) {
		return NULL;
	}

	line = &ctx->line.data[ctx->line.count];
	line->first = item_index;

	NSLOG(flex, DEEPDEBUG, "flex container %p: available main: %i",
			ctx->flex, ctx->available_main);

	while (item_index < ctx->item.count) {
		struct flex_item_data *item = &ctx->item.data[item_index];
		struct box *b = item->box;
		int pos_main;
		int gap = line->in_flow ? ctx->main_gap : 0;

		pos_main = ctx->horizontal ?
				item->main_size :
				b->height + lh__delta_outer_main(ctx->flex, b);

		if (ctx->wrap == CSS_FLEX_WRAP_NOWRAP ||
		    pos_main + used_main + gap <= ctx->available_main ||
		    lh__box_is_absolute(item->box) ||
		    ctx->available_main == AUTO ||
		    line->in_flow == 0) {
			if (lh__box_is_absolute(item->box) == false) {
				line->main_size += item->main_size;
				used_main += pos_main + gap;
				line->gaps += gap;
				line->in_flow++;

				if (b->margin[start_side] == AUTO) {
					line->main_auto_margin_count++;
				}
				if (b->margin[end_side] == AUTO) {
					line->main_auto_margin_count++;
				}
			}
			item->line = ctx->line.count;
			line->count++;
			item_index++;
		} else {
			break;
		}
	}

	if (line->count > 0) {
		ctx->line.count++;
	} else {
		NSLOG(layout, ERROR, "Failed to fit any flex items");
	}

	return line;
}

/**
 * Freeze an item on a line
 *
 * \param[in] line  Line to containing item
 * \param[in] item  Item to freeze
 */
static inline void layout_flex__item_freeze(
		struct flex_line_data *line,
		struct flex_item_data *item)
{
	item->freeze = true;
	line->frozen++;

	if (!lh__box_is_absolute(item->box)){
		line->used_main_size += item->target_main_size;
	}

	NSLOG(flex, DEEPDEBUG, "flex-item box: %p: "
			"Frozen at target_main_size: %i",
			item->box, item->target_main_size);
}

/**
 * Calculate remaining free space and unfrozen item factor sum
 *
 * \param[in]  ctx                  Flex layout context
 * \param[in]  line                 Line to calculate free space on
 * \param[out] unfrozen_factor_sum  Returns sum of unfrozen item's flex factors
 * \param[in]  initial_free_main    Initial free space in main direction
 * \param[in]  available_main       Available space in main direction
 * \param[in]  grow                 Whether to grow or shrink
 * return remaining free space on line
 */
static inline int layout_flex__remaining_free_main(
		struct flex_ctx *ctx,
		struct flex_line_data *line,
		css_fixed *unfrozen_factor_sum,
		int initial_free_main,
		int available_main,
		bool grow)
{
	int remaining_free_main = available_main;
	size_t item_count = line->first + line->count;

	*unfrozen_factor_sum = 0;

	for (size_t i = line->first; i < item_count; i++) {
		struct flex_item_data *item = &ctx->item.data[i];

		if (lh__box_is_absolute(item->box))
			continue;
		if (item->freeze) {
			remaining_free_main -= item->target_main_size;
		} else {
			remaining_free_main -= item->base_size;

			*unfrozen_factor_sum += grow ?
					item->grow : item->shrink;
		}
	}

	if (*unfrozen_factor_sum < F_1) {
		int free_space = FIXTOINT(FMUL(INTTOFIX(initial_free_main),
				*unfrozen_factor_sum));

		if (free_space < remaining_free_main) {
			remaining_free_main = free_space;
		}
	}

	NSLOG(flex, DEEPDEBUG, "Remaining free space: %i",
			remaining_free_main);

	return remaining_free_main;
}

/**
 * Clamp flex item target main size and get min/max violations
 *
 * \param[in] ctx   Flex layout context
 * \param[in] line  Line to align items on
 * return total violation in pixels
 */
static inline int layout_flex__get_min_max_violations(
		struct flex_ctx *ctx,
		struct flex_line_data *line)
{

	int total_violation = 0;
	size_t item_count = line->first + line->count;

	for (size_t i = line->first; i < item_count; i++) {
		struct flex_item_data *item = &ctx->item.data[i];
		int target_main_size = item->target_main_size;

		NSLOG(flex, DEEPDEBUG, "item %p: target_main_size: %i",
					item->box, target_main_size);

		if (item->freeze) {
			continue;
		}

		if (item->max_main > 0 &&
		    target_main_size > item->max_main) {
			target_main_size = item->max_main;
			item->max_violation = true;
			NSLOG(flex, DEEPDEBUG, "Violation: max_main: %i",
					item->max_main);
		}

		if (target_main_size < item->min_main) {
			target_main_size = item->min_main;
			item->min_violation = true;
			NSLOG(flex, DEEPDEBUG, "Violation: min_main: %i",
					item->min_main);
		}

		/* The automatic minimum is content-based on the horizontal
		 * main axis only. An explicit min-width:0 permits shrinking. */
		css_fixed min_value;
		css_unit min_unit;
		if (ctx->horizontal && item->box->style &&
		    css_computed_min_width(item->box->style, &min_value, &min_unit) ==
				CSS_MIN_WIDTH_AUTO &&
		    target_main_size < item->box->min_width) {
			target_main_size = item->box->min_width;
			item->min_violation = true;
			NSLOG(flex, DEEPDEBUG, "Violation: box min_width: %i",
					item->box->min_width);
		}

		if (target_main_size < 0) {
			target_main_size = 0;
			item->min_violation = true;
			NSLOG(flex, DEEPDEBUG, "Violation: less than 0");
		}

		total_violation += target_main_size - item->target_main_size;
		item->target_main_size = target_main_size;
	}

	NSLOG(flex, DEEPDEBUG, "Total violation: %i", total_violation);

	return total_violation;
}

/**
 * Distribute remaining free space proportional to the flex factors.
 *
 * Remaining free space may be negative.
 *
 * \param[in] ctx                  Flex layout context
 * \param[in] line                 Line to distribute free space on
 * \param[in] unfrozen_factor_sum  Sum of unfrozen item's flex factors
 * \param[in] remaining_free_main  Remaining free space in main direction
 * \param[in] grow                 Whether to grow or shrink
 */
static inline void layout_flex__distribute_free_main(
		struct flex_ctx *ctx,
		struct flex_line_data *line,
		css_fixed unfrozen_factor_sum,
		int remaining_free_main,
		bool grow)
{
	size_t item_count = line->first + line->count;

	if (grow) {
		css_fixed remainder = 0;
		for (size_t i = line->first; i < item_count; i++) {
			struct flex_item_data *item = &ctx->item.data[i];
			css_fixed result;
			css_fixed ratio;

			if (item->freeze) {
				continue;
			}

			ratio = FDIV(item->grow, unfrozen_factor_sum);
			result = FMUL(INTTOFIX(remaining_free_main), ratio) +
					remainder;

			item->target_main_size = item->base_size +
					FIXTOINT(result);
			remainder = FIXFRAC(result);
		}
	} else {
		css_fixed scaled_shrink_factor_sum = 0;
		css_fixed remainder = 0;

		for (size_t i = line->first; i < item_count; i++) {
			struct flex_item_data *item = &ctx->item.data[i];
			css_fixed scaled_shrink_factor;

			if (item->freeze) {
				continue;
			}

			scaled_shrink_factor = FMUL(
					item->shrink,
					INTTOFIX(item->base_size));
			scaled_shrink_factor_sum += scaled_shrink_factor;
		}

		for (size_t i = line->first; i < item_count; i++) {
			struct flex_item_data *item = &ctx->item.data[i];
			css_fixed scaled_shrink_factor;
			css_fixed result;
			css_fixed ratio;

			if (item->freeze) {
				continue;
			} else if (scaled_shrink_factor_sum == 0) {
				item->target_main_size = item->main_size;
				layout_flex__item_freeze(line, item);
				continue;
			}

			scaled_shrink_factor = FMUL(
					item->shrink,
					INTTOFIX(item->base_size));
			ratio = FDIV(scaled_shrink_factor,
			             scaled_shrink_factor_sum);
			result = FMUL(INTTOFIX(abs(remaining_free_main)),
			              ratio) + remainder;

			item->target_main_size = item->base_size -
					FIXTOINT(result);
			remainder = FIXFRAC(result);
		}
	}
}

/**
 * Resolve flexible item lengths along a line.
 *
 * See 9.7 of Tests CSS Flexible Box Layout Module Level 1.
 *
 * \param[in] ctx   Flex layout context
 * \param[in] line  Line to resolve
 * \return true on success, false on failure.
 */
static bool layout_flex__resolve_line(
		struct flex_ctx *ctx,
		struct flex_line_data *line)
{
	size_t item_count = line->first + line->count;
	int available_main = ctx->available_main;
	int initial_free_main;
	bool grow;

	if (available_main == AUTO) {
		available_main = INT_MAX;
	}

	available_main -= line->gaps;
	grow = (line->main_size < available_main);
	initial_free_main = available_main;

	NSLOG(flex, DEEPDEBUG, "box %p: line %zu: first: %zu, count: %zu",
			ctx->flex, line - ctx->line.data,
			line->first, line->count);
	NSLOG(flex, DEEPDEBUG, "Line main_size: %i, available_main: %i",
			line->main_size, available_main);

	for (size_t i = line->first; i < item_count; i++) {
		struct flex_item_data *item = &ctx->item.data[i];

		/* Out-of-flow children retain a static position but consume
		 * neither free space nor a share of the flex factors. */
		if (lh__box_is_absolute(item->box)) {
			item->target_main_size = item->main_size;
			layout_flex__item_freeze(line, item);
			continue;
		}

		/* 3. Size inflexible items */
		if (grow) {
			if (item->grow == 0 ||
			    item->base_size > item->main_size) {
				item->target_main_size = item->main_size;
				layout_flex__item_freeze(line, item);
			}
		} else {
			if (item->shrink == 0 ||
			    item->base_size < item->main_size) {
				item->target_main_size = item->main_size;
				layout_flex__item_freeze(line, item);
			}
		}

		/* 4. Calculate initial free space */
		if (item->freeze) {
			initial_free_main -= item->target_main_size;
		} else {
			initial_free_main -= item->base_size;
		}
	}

	/* 5. Loop */
	while (line->frozen < line->count) {
		css_fixed unfrozen_factor_sum;
		int remaining_free_main;
		int total_violation;

		NSLOG(flex, DEEPDEBUG, "flex-container: %p: Resolver pass",
				ctx->flex);

		/* b */
		remaining_free_main = layout_flex__remaining_free_main(ctx,
				line, &unfrozen_factor_sum, initial_free_main,
				available_main, grow);

		/* c */
		if (remaining_free_main != 0) {
			layout_flex__distribute_free_main(ctx,
					line, unfrozen_factor_sum,
					remaining_free_main, grow);
		}

		/* d */
		total_violation = layout_flex__get_min_max_violations(
				ctx, line);

		/* e */
		for (size_t i = line->first; i < item_count; i++) {
			struct flex_item_data *item = &ctx->item.data[i];

			if (item->freeze) {
				continue;
			}

			if (total_violation == 0 ||
			    (total_violation > 0 && item->min_violation) ||
			    (total_violation < 0 && item->max_violation)) {
				layout_flex__item_freeze(line, item);
			}
		}
	}

	return true;
}

/**
 * Position items along a line
 *
 * \param[in] ctx   Flex layout context
 * \param[in] line  Line to resolve
 * \return true on success, false on failure.
 */
static bool layout_flex__place_line_items_main(
		struct flex_ctx *ctx,
		struct flex_line_data *line)
{
	int main_pos = ctx->flex->padding[layout_flex__main_start_side(ctx)];
	int post_multiplier = ctx->main_reversed ? 0 : 1;
	int pre_multiplier = ctx->main_reversed ? -1 : 0;
	size_t item_count = line->first + line->count;
	int extra_remainder = 0;
	int extra = 0;

	int placed = 0, previous_offset = 0;
	int free_space = 0;
	int justify = css_computed_justify_content(ctx->flex->style);
	line->used_main_size += line->gaps;
	if (ctx->main_reversed) {
		main_pos = lh__box_size_main(ctx->horizontal, ctx->flex) -
				main_pos;
	}

	if (ctx->available_main != AUTO &&
	    ctx->available_main != UNKNOWN_WIDTH &&
	    ctx->available_main > line->used_main_size) {
		if (line->main_auto_margin_count > 0) {
			extra = ctx->available_main - line->used_main_size;

			extra_remainder = extra % line->main_auto_margin_count;
			extra /= line->main_auto_margin_count;
		} else {
			free_space = ctx->available_main - line->used_main_size;
		}
	}

	for (size_t i = line->first; i < item_count; i++) {
		enum box_side main_end = ctx->horizontal ? RIGHT : BOTTOM;
		enum box_side main_start = ctx->horizontal ? LEFT : TOP;
		struct flex_item_data *item = &ctx->item.data[i];
		struct box *b = item->box;
		int extra_total = 0;
		int extra_post = 0;
		int extra_pre = 0;
		int box_size_main;
		int *box_pos_main;

		if (ctx->horizontal) {
			b->width = item->target_main_size -
					lh__delta_outer_width(b);

			if (!layout_flex_item(ctx, item, b->width)) {
				return false;
			}
		}

		box_size_main = lh__box_size_main(ctx->horizontal, b);
		box_pos_main = ctx->horizontal ? &b->x : &b->y;

		if (!lh__box_is_absolute(b)) {
			/* Use cumulative offsets to avoid losing fractional pixels. */
			int offset = 0;
			int n = line->in_flow;
			switch (justify) {
			case CSS_JUSTIFY_CONTENT_CENTER:
				offset = free_space / 2;
				break;
			case CSS_JUSTIFY_CONTENT_FLEX_END:
				offset = free_space;
				break;
			case CSS_JUSTIFY_CONTENT_SPACE_BETWEEN:
				if (n > 1)
					offset = (int64_t)free_space * placed / (n - 1);
				break;
			case CSS_JUSTIFY_CONTENT_SPACE_AROUND:
				offset = (int64_t)free_space * (2 * placed + 1) / (2 * n);
				break;
			case CSS_JUSTIFY_CONTENT_SPACE_EVENLY:
				offset = (int64_t)free_space * (placed + 1) / (n + 1);
				break;
			}
			main_pos += (ctx->main_reversed ? -1 : 1) *
					(offset - previous_offset + (placed ? ctx->main_gap : 0));
			previous_offset = offset;
			placed++;
			if (b->margin[main_start] == AUTO) {
				extra_pre = extra + (extra_remainder > 0);
				if (extra_remainder > 0) extra_remainder--;
			}
			if (b->margin[main_end] == AUTO) {
				extra_post = extra + (extra_remainder > 0);
				if (extra_remainder > 0) extra_remainder--;
			}
			extra_total = extra_pre + extra_post;

			main_pos += pre_multiplier *
					(extra_total + box_size_main +
					 lh__delta_outer_main(ctx->flex, b));
		}

		*box_pos_main = main_pos + lh__non_auto_margin(b, main_start) +
				extra_pre + b->border[main_start].width;

		if (!lh__box_is_absolute(b)) {
			int cross_size;
			int box_size_cross = lh__box_size_cross(
					ctx->horizontal, b);

			main_pos += post_multiplier *
					(extra_total + box_size_main +
					 lh__delta_outer_main(ctx->flex, b));

			cross_size = box_size_cross + lh__delta_outer_cross(
					ctx->flex, b);
			if (line->cross_size < cross_size) {
				line->cross_size = cross_size;
			}
		}
	}

	return true;
}

/**
 * Collect items onto lines and place items along the lines
 *
 * \param[in] ctx   Flex layout context
 * \return true on success, false on failure.
 */
static bool layout_flex__collect_items_into_lines(
		struct flex_ctx *ctx)
{
	size_t pos = 0;

	while (pos < ctx->item.count) {
		struct flex_line_data *line;

		line = layout_flex__build_line(ctx, pos);
		if (line == NULL) {
			return false;
		}

		pos += line->count;

		NSLOG(flex, DEEPDEBUG, "flex-container: %p: "
				"fitted: %zu (total: %zu/%zu)",
				ctx->flex, line->count,
				pos, ctx->item.count);

		if (!layout_flex__resolve_line(ctx, line)) {
			return false;
		}

		if (!layout_flex__place_line_items_main(ctx, line)) {
			return false;
		}

		if (!ctx->horizontal && ctx->wrap == CSS_FLEX_WRAP_NOWRAP &&
		    ctx->available_cross >= 0 && ctx->available_cross != UNKNOWN_WIDTH)
			line->cross_size = ctx->available_cross;
		if (ctx->line.count > 1)
			ctx->cross_size += ctx->cross_gap;
		line->main_size += line->gaps;
		ctx->cross_size += line->cross_size;
		if (ctx->main_size < line->main_size) {
			ctx->main_size = line->main_size;
		}
	}

	return true;
}

/**
 * Align items on a line.
 *
 * \param[in] ctx    Flex layout context
 * \param[in] line   Line to align items on
 * \param[in] extra  Extra line width in pixels
 */
static void layout_flex__place_line_items_cross(struct flex_ctx *ctx,
		struct flex_line_data *line, int extra)
{
	enum box_side cross_start = ctx->horizontal ? TOP : LEFT;
	size_t item_count = line->first + line->count;

	for (size_t i = line->first; i < item_count; i++) {
		struct flex_item_data *item = &ctx->item.data[i];
		struct box *b = item->box;
		int cross_free_space;
		int *box_size_cross;
		int *box_pos_cross;

		box_pos_cross = ctx->horizontal ? &b->y : &b->x;
		box_size_cross = lh__box_size_cross_ptr(ctx->horizontal, b);

		cross_free_space = line->cross_size + extra - *box_size_cross -
				lh__delta_outer_cross(ctx->flex, b);

		switch (lh__box_align_self(ctx->flex, b)) {
		default:
		case CSS_ALIGN_SELF_STRETCH:
			if (cross_free_space != 0 && lh__box_size_cross_is_auto(ctx->horizontal, b)) {
				*box_size_cross += cross_free_space;

				/* Relayout children for stretch. */
				if (!layout_flex_item(ctx, item, b->width)) {
					return;
				}
			}
			fallthrough;
		case CSS_ALIGN_SELF_FLEX_START:
			*box_pos_cross = ctx->flex->padding[cross_start] +
					line->pos +
					lh__non_auto_margin(b, cross_start) +
					b->border[cross_start].width;
			break;

		case CSS_ALIGN_SELF_FLEX_END:
			*box_pos_cross = ctx->flex->padding[cross_start] +
					line->pos + cross_free_space +
					lh__non_auto_margin(b, cross_start) +
					b->border[cross_start].width;
			break;

		case CSS_ALIGN_SELF_BASELINE:
		case CSS_ALIGN_SELF_CENTER:
			*box_pos_cross = ctx->flex->padding[cross_start] +
					line->pos + cross_free_space / 2 +
					lh__non_auto_margin(b, cross_start) +
					b->border[cross_start].width;
			break;
		}
	}
}

/**
 * Place the lines and align the items on the line.
 *
 * \param[in] ctx  Flex layout context
 */
static void layout_flex__place_lines(struct flex_ctx *ctx)
{
	bool reversed = ctx->wrap == CSS_FLEX_WRAP_WRAP_REVERSE;
	int n = (int)ctx->line.count;
	int space = 0, pos = 0;
	int align = css_computed_align_content(ctx->flex->style);
	if (ctx->available_cross != AUTO && ctx->available_cross != UNKNOWN_WIDTH &&
	    ctx->available_cross > ctx->cross_size)
		space = ctx->available_cross - ctx->cross_size;
	if (ctx->wrap == CSS_FLEX_WRAP_NOWRAP)
		align = CSS_ALIGN_CONTENT_STRETCH;

	for (int i = 0; i < n; i++) {
		struct flex_line_data *line = &ctx->line.data[i];
		int offset = 0, extra = 0;
		switch (align) {
		case CSS_ALIGN_CONTENT_STRETCH:
			extra = space / n + (i < space % n);
			break;
		case CSS_ALIGN_CONTENT_FLEX_END:
			offset = space;
			break;
		case CSS_ALIGN_CONTENT_CENTER:
			offset = space / 2;
			break;
		case CSS_ALIGN_CONTENT_SPACE_BETWEEN:
			if (n > 1)
				offset = (int64_t)space * i / (n - 1);
			break;
		case CSS_ALIGN_CONTENT_SPACE_AROUND:
			offset = (int64_t)space * (2 * i + 1) / (2 * n);
			break;
		case CSS_ALIGN_CONTENT_SPACE_EVENLY:
			offset = (int64_t)space * (i + 1) / (n + 1);
			break;
		}
		line->pos = pos + offset;
		if (reversed)
			line->pos = ctx->cross_size + space - line->pos -
					line->cross_size - extra;
		layout_flex__place_line_items_cross(ctx, line, extra);
		pos += line->cross_size + extra + ctx->cross_gap;
	}
}

/* Bounded track list for small screens. Templates are resolved against
 * the available content width each time the viewport changes. */
#define GRID_TRACKS 32
struct grid_track { int size; double weight; };

static const char *grid_space(const char *s)
{
	while (*s == ' ') s++;
	return s;
}

static const char *grid_track_read(const char *s, int extent, struct grid_track *t)
{
	s = grid_space(s);
	if (!strncmp(s, "auto", 4)) {
		t->weight = 1;
		return s + 4;
	}
	char *end;
	double value = strtod(s, &end);
	if (end == s || !isfinite(value) || value < 0 || value > 65536) return NULL;
	if (!strncmp(end, "fr", 2)) {
		t->weight = value;
		return end + 2;
	}
	if (*end == '%') {
		if (extent < 0 || extent > 1048576) return NULL;
		value *= extent / 100.0;
		end++;
	} else if (!strncmp(end, "px", 2)) end += 2;
	else if (value != 0) return NULL;
	if (value > 1048576) return NULL;
	t->size = (int)round(value);
	return end;
}

static int grid_template(const char *s, struct grid_track *tracks, int extent,
		int gap, size_t items)
{
	int n = 0;
	if (!s || !strcmp(s, "none")) return 0;
	while (*(s = grid_space(s)) && n < GRID_TRACKS) {
		struct grid_track track = {0};
		int count = 1;
		bool repeat = !strncmp(s, "repeat(", 7);
		bool automatic = false, fit = false;
		if (repeat) {
			s = grid_space(s + 7);
			fit = !strncmp(s, "auto-fit", 8);
			automatic = fit || !strncmp(s, "auto-fill", 9);
			if (automatic) s += fit ? 8 : 9;
			else {
				char *end;
				long v = strtol(s, &end, 10);
				if (v < 1 || v > GRID_TRACKS) return 0;
				count = (int)v;
				s = end;
			}
			s = grid_space(s);
			if (*s != ',') return 0;
			s = grid_space(s + 1);
		}
		if (!strncmp(s, "minmax(", 7)) {
			s = grid_track_read(s + 7, extent, &track);
			if (!s || *(s = grid_space(s)) != ',') return 0;
			struct grid_track upper = {0};
			s = grid_track_read(s + 1, extent, &upper);
			if (!s || *(s = grid_space(s)) != ')') return 0;
			s++;
			track.weight = upper.weight;
			if (!upper.weight) track.size = max(track.size, upper.size);
		} else {
			s = grid_track_read(s, extent, &track);
			if (!s) return 0;
		}
		if (repeat) {
			s = grid_space(s);
			if (*s != ')') return 0;
			s++;
			if (automatic) {
				if (track.size <= 0 || extent < 0 || extent > 1048576) return 0;
				count = max(1, (extent + gap) / (track.size + gap));
				count = min(count, GRID_TRACKS);
				if (fit && items && items < (size_t)count) count = (int)items;
			}
		}
		if (count > GRID_TRACKS - n) return 0;
		while (count-- > 0) tracks[n++] = track;
	}
	return n;
}

static void grid_distribute(struct grid_track *tracks, int n, int available, int gap)
{
	double weight = 0;
	int space = available - gap * (n - 1);
	for (int i = 0; i < n; i++) {
		space -= tracks[i].size;
		weight += tracks[i].weight;
	}
	for (int i = 0; i < n && weight > 0 && space > 0; i++) {
		int extra = (int)round(space * tracks[i].weight / weight);
		tracks[i].size += extra;
		space -= extra;
		weight -= tracks[i].weight;
	}
}

struct grid_axis { int start, span; };

static struct grid_axis grid_axis_value(const char *a, const char *b, int count)
{
	struct grid_axis axis = {-1, 1};
	if (a) {
		a = grid_space(a);
		long first = strtol(a, NULL, 10);
		if (first > 0 && first <= count) axis.start = (int)first - 1;
		if (first < -1 && first >= -count - 1) axis.start = count + (int)first + 1;
		if (!strncmp(a, "span ", 5)) b = a;
	}
	if (b) {
		b = grid_space(b);
		if (!strncmp(b, "span ", 5)) {
			long span = strtol(b + 5, NULL, 10);
			if (span > 0 && span <= count) axis.span = (int)span;
		} else if (axis.start >= 0) {
			long end = strtol(b, NULL, 10);
			if (end < 0 && end >= -count - 1) end += count + 2;
			if (end > axis.start + 1 && end <= count + 1)
				axis.span = (int)end - 1 - axis.start;
		}
	}
	if (axis.start >= 0) axis.span = min(axis.span, count - axis.start);
	return axis;
}

static const char *next_line_number(const char *text)
{
	const char *p = text ? strchr(text, '/') : NULL;
	return p ? p + 1 : NULL;
}

/* Names borrow their bytes from the computed value only during layout. */
struct grid_region {
	const char *name;
	size_t len;
	int x, y, last_x, last_y, cells;
};

static int grid_regions(const char *p, struct grid_region *areas, int *cols, int *rows)
{
	int count = 0, width = 0, y = 0;
	if (!p) return 0;
	while (*(p = grid_space(p))) {
		if (*p++ != '"' || y == GRID_TRACKS) return 0;
		int x = 0;
		while (*p && *p != '"') {
			if (*p == ' ' || *p == '\n' || *p == '\t' || *p == '\r') { p++; continue; }
			if (x == GRID_TRACKS) return 0;
			if (*p == '.') {
				while (*p == '.') p++;
			} else {
				size_t len = strcspn(p, ".\" \n\t\r");
				int k = 0;
				for (; k < count; k++)
					if (areas[k].len == len && !memcmp(areas[k].name, p, len)) break;
				if (k == count) {
					if (count == 64) return 0;
					areas[count++] = (struct grid_region){p, len, x, y, x, y, 0};
				}
				areas[k].x = min(areas[k].x, x);
				areas[k].last_x = max(areas[k].last_x, x);
				areas[k].last_y = y;
				areas[k].cells++;
				p += len;
			}
			x++;
		}
		if (!x || (width && width != x) || *p != '"') return 0;
		p++;
		width = x;
		y++;
	}
	for (int k = 0; k < count; k++) {
		const struct grid_region *a = &areas[k];
		if ((a->last_x - a->x + 1) * (a->last_y - a->y + 1) != a->cells) return 0;
	}
	*cols = width;
	*rows = y;
	return count;
}

static bool layout_grid_tracks(struct flex_ctx *ctx, struct box *grid, int width)
{
	struct grid_track tracks[GRID_TRACKS] = {{0}}, rows[GRID_TRACKS] = {{0}};
	int gx = flex_gap(ctx, true, width), gy = flex_gap(ctx, false, grid->height);
	int n = grid_template(css_computed_tokens(grid->style, CSS_PROP_GRID_TEMPLATE_COLUMNS),
			tracks, width, gx, ctx->item.count);
	int nr = grid_template(css_computed_tokens(grid->style, CSS_PROP_GRID_TEMPLATE_ROWS),
			rows, grid->height, gy, ctx->item.count);
	struct grid_region *areas = NULL;
	const char *template = css_computed_tokens(grid->style, CSS_PROP_GRID_TEMPLATE_AREAS);
	int cols = 0, lines = 0, regions = 0;
	if (template) {
		areas = malloc(64 * sizeof(*areas));
		if (!areas) return false;
		regions = grid_regions(template, areas, &cols, &lines);
	}
	while (n < cols) tracks[n++].weight = 1;
	while (nr < lines) rows[nr++].weight = 1;
	if (!n) { n = 1; tracks[0].size = width; }
	grid_distribute(tracks, n, width, gx);
	if (nr && grid->height != AUTO) grid_distribute(rows, nr, grid->height, gy);
	int offsets[GRID_TRACKS + 1] = {0};
	for (int j = 0; j < n; j++) offsets[j + 1] = offsets[j] + tracks[j].size + gx;
	const char *flow = css_computed_tokens(grid->style, CSS_PROP_GRID_AUTO_FLOW);
	bool down = flow && strstr(flow, "column") && nr > 0;
	bool dense = flow && strstr(flow, "dense");
	struct grid_track implicit = {0};
	const char *auto_rows = css_computed_tokens(grid->style, CSS_PROP_GRID_AUTO_ROWS);
	if (auto_rows) grid_track_read(auto_rows, grid->height, &implicit);
	/* A row occupancy bitmap allows spanning items to reserve cells without
	 * changing source order. Always leave enough implicit rows for auto flow. */
	if (ctx->item.count > (INT_MAX - GRID_TRACKS) / 2) { free(areas); return false; }
	int count = (int)ctx->item.count, capacity = GRID_TRACKS + count * 2;
	struct grid_row { uint32_t used; int size; int y; };
	struct grid_row *layout = calloc(capacity, sizeof(*layout));
	if (!layout) { free(areas); return false; }
	for (int i = 0; i < capacity; i++)
		layout[i].size = i < nr ? rows[i].size : implicit.size;
	int cursor = 0, used = nr;
	/* Reserve definite grid areas before auto-placement. Otherwise
	 * an earlier auto item can occupy a later explicit item's cells.
	 * Keep the original item order for painting. */
	for (int pass = 0; pass < 3; pass++) {
		for (int i = 0; i < count; i++) {
			struct flex_item_data *item = &ctx->item.data[i];
			struct box *b = item->box;
			if (lh__box_is_absolute(b)) continue;
			const char *column = css_computed_tokens(b->style, CSS_PROP_GRID_COLUMN);
			const char *row = css_computed_tokens(b->style, CSS_PROP_GRID_ROW);
			const char *area = css_computed_tokens(b->style, CSS_PROP_GRID_AREA);
			const char *second = next_line_number(area);
			const char *third = next_line_number(second);
			const char *fourth = next_line_number(third);
			struct grid_axis cx = grid_axis_value(column ? column : second,
					column ? next_line_number(column) : fourth, n);
			struct grid_axis cy = grid_axis_value(row ? row : area,
					row ? next_line_number(row) : third, max(nr, 1 + count));
			if (area && !second) {
				for (int k = 0; k < regions; k++) {
					const struct grid_region *a = &areas[k];
					if (strlen(area) != a->len || memcmp(area, a->name, a->len)) continue;
					if (!column) cx = (struct grid_axis){a->x, a->last_x - a->x + 1};
					if (!row) cy = (struct grid_axis){a->y, a->last_y - a->y + 1};
					break;
				}
			}
			int phase = cy.start >= 0 && cx.start >= 0 ? 0 :
					((down ? cx.start : cy.start) >= 0 ? 1 : 2);
			if (phase != pass) continue;
			if (cy.span > GRID_TRACKS) cy.span = GRID_TRACKS;
			int pos = dense || cy.start >= 0 ? 0 : cursor;
			int col, line;
			uint32_t mask;
			for (;;) {
				bool vertical = down && pos < n * nr;
				col = cx.start >= 0 ? cx.start : (vertical ? pos / nr : pos % n);
				line = cy.start >= 0 ? cy.start : (vertical ? pos % nr : pos / n);
				if (line > capacity - cy.span) {
					/* Grow for unusually tall automatic spans. */
					if (capacity > INT_MAX / 2 || (size_t)capacity > SIZE_MAX / sizeof(*layout) / 2)
						goto fail;
					struct grid_row *larger = realloc(layout, sizeof(*layout) * capacity * 2);
					if (!larger) goto fail;
					layout = larger;
					for (int r = capacity; r < capacity * 2; r++)
						layout[r] = (struct grid_row){ .size = implicit.size };
					capacity *= 2;
				}
				bool fits = col + cx.span <= n;
				mask = fits ? (uint32_t)(((UINT64_C(1) << cx.span) - 1) << col) : 0;
				if (cx.start >= 0 && cy.start >= 0) break;
				for (int r = line; fits && r < line + cy.span; r++)
					if (layout[r].used & mask) fits = false;
				if (fits) break;
				if (cy.start >= 0 && pos >= n * max(nr, 1)) {
					/* Explicit row with no remaining free tracks. */
					col = 0;
					mask = (uint32_t)((UINT64_C(1) << cx.span) - 1);
					break;
				}
				pos++;
			}
			for (int r = line; r < line + cy.span; r++) layout[r].used |= mask;
			used = max(used, line + cy.span);
			item->line = line;
			item->grid_span = cy.span;
			if (pass == 2) cursor = pos + 1;
			int span = cx.span;
			int cell = offsets[col + span] - offsets[col] - gx;
			int w, h, lo, hi, hmin, hmax;
			b->float_container = grid;
			layout_find_dimensions(ctx->unit_len_ctx, cell, -1, b, b->style,
					&w, &h, &hi, &lo, &hmax, &hmin, b->margin, b->padding, b->border);
			b->float_container = NULL;
			const char *justify = css_computed_tokens(b->style, CSS_PROP_JUSTIFY_SELF);
			if (!justify || !strcmp(justify, "auto"))
				justify = css_computed_tokens(grid->style, CSS_PROP_JUSTIFY_ITEMS);
			if (w == AUTO && justify && (!strcmp(justify, "center") ||
			    !strcmp(justify, "start") || !strcmp(justify, "end")) &&
			    b->max_width != UNKNOWN_MAX_WIDTH)
				w = max(0, min(cell, b->max_width) - lh__delta_outer_width(b));
			if (w == AUTO) w = max(0, cell - lh__delta_outer_width(b));
			if (hi >= 0 && w > hi) w = hi;
			if (lo > w && lo != AUTO) w = lo;
			b->width = w;
			b->height = h;
			if (!layout_flex_item(ctx, item, w)) goto fail;
			b->x = grid->padding[LEFT] + offsets[col] + lh__non_auto_margin(b, LEFT) +
					b->border[LEFT].width;
			if (justify) {
				int spare = cell - b->width - lh__delta_outer_width(b);
				if (!strcmp(justify, "center")) b->x += spare / 2;
				else if (!strcmp(justify, "end")) b->x += spare;
			}
			int need = b->height + lh__delta_outer_height(b);
			for (int r = line; r < line + cy.span - 1; r++) need -= layout[r].size + gy;
			int last = line + cy.span - 1;
			layout[last].size = max(layout[last].size, need);
		}
	}
	int y = 0;
	for (int i = 0; i < used; i++) {
		layout[i].y = y;
		int64_t next = (int64_t)y + layout[i].size + (i + 1 < used ? gy : 0);
		if (next > INT_MAX) goto fail;
		y = (int)next;
	}
	for (int i = 0; i < count; i++) {
		struct flex_item_data *item = &ctx->item.data[i];
		struct box *b = item->box;
		if (lh__box_is_absolute(b)) continue;
		b->y = grid->padding[TOP] + layout[item->line].y + lh__non_auto_margin(b, TOP) +
				b->border[TOP].width;
		int last = (int)item->line + item->grid_span - 1;
		int spare = layout[last].y + layout[last].size - layout[item->line].y -
				b->height - lh__delta_outer_height(b);
		switch (lh__box_align_self(grid, b)) {
		case CSS_ALIGN_SELF_CENTER: b->y += spare / 2; break;
		case CSS_ALIGN_SELF_FLEX_END: b->y += spare; break;
		default: break;
		}
	}
	if (grid->height == AUTO) grid->height = y;
	free(areas);
	free(layout);
	return true;
fail:
	free(areas);
	free(layout);
	return false;
}

/**
 * Layout a flex container.
 *
 * \param[in] flex             table to layout
 * \param[in] available_width  width of containing block
 * \param[in] content          memory pool for any new boxes
 * \return  true on success, false on memory exhaustion
 */
bool layout_flex(struct box *flex, int available_width,
		html_content *content)
{
	int max_height, min_height;
	struct flex_ctx *ctx;
	bool success = false;

	ctx = layout_flex_ctx__create(content, flex);
	if (ctx == NULL) {
		return false;
	}

	NSLOG(flex, DEEPDEBUG, "box %p: %s, available_width %i, width: %i",
			flex, ctx->horizontal ? "horizontal" : "vertical",
			available_width, flex->width);

	layout_find_dimensions(
			ctx->unit_len_ctx, available_width, -1,
			flex, flex->style, NULL, &flex->height,
			NULL, NULL, &max_height, &min_height,
			flex->margin, flex->padding, flex->border);

	available_width = min(available_width, flex->width);

	if (ctx->horizontal) {
		ctx->available_main = available_width;
		ctx->available_cross = ctx->flex->height;
	} else {
		ctx->available_main = ctx->flex->height;
		ctx->available_cross = available_width;
	}

	NSLOG(flex, DEEPDEBUG, "box %p: available_main: %i",
			flex, ctx->available_main);
	NSLOG(flex, DEEPDEBUG, "box %p: available_cross: %i",
			flex, ctx->available_cross);

	ctx->main_gap = flex_gap(ctx, ctx->horizontal, ctx->available_main);
	ctx->cross_gap = flex_gap(ctx, !ctx->horizontal, ctx->available_cross);
	layout_flex_ctx__populate_item_data(ctx, flex, available_width);

	uint8_t display = css_computed_display_static(flex->style);
	if (display == CSS_DISPLAY_GRID || display == CSS_DISPLAY_INLINE_GRID) {
		success = layout_grid_tracks(ctx, flex, available_width);
		if (!success) goto cleanup;
		goto constrain_height;
	}

	/* Place items onto lines. */
	success = layout_flex__collect_items_into_lines(ctx);
	if (!success) {
		goto cleanup;
	}

	/* Determine the constrained cross size before centering children.
	 * Otherwise min-height adds all free space below a single row. */
	if (ctx->horizontal && flex->height == AUTO) {
		int used = ctx->cross_size;
		if (max_height >= 0) used = min(used, max_height);
		if (min_height > 0) used = max(used, min_height);
		ctx->available_cross = used;
	}
	layout_flex__place_lines(ctx);

	if (flex->height == AUTO) {
		flex->height = ctx->horizontal ?
				ctx->cross_size :
				ctx->main_size;
	}

constrain_height:
	if (flex->height != AUTO) {
		if (max_height >= 0 && flex->height > max_height) {
			flex->height = max_height;
		}
		if (min_height >  0 && flex->height < min_height) {
			flex->height = min_height;
		}
	}

	success = true;

cleanup:
	layout_flex_ctx__destroy(ctx);

	NSLOG(flex, DEEPDEBUG, "box %p: %s: w: %i, h: %i", flex,
			success ? "success" : "failure",
			flex->width, flex->height);
	return success;
}
