/*
 * Copyright 2007-2008 James Bursa <bursa@users.sourceforge.net>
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
 * implementation of content for image/svg using libsvgtiny.
 */

#include <assert.h>
#include <limits.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>

#include <svgtiny.h>

#include "utils/messages.h"
#include "utils/utils.h"
#include "utils/nsurl.h"
#include "netsurf/plotters.h"
#include "netsurf/content.h"
#include "content/content_protected.h"
#include "content/content_factory.h"

#include "content/hlcache.h"
#include "image/svg.h"

typedef struct svg_content {
	struct content base;

	struct svgtiny_diagram *diagram;

	int current_width;
	int current_height;
} svg_content;



static nserror svg_create_svg_data(svg_content *c)
{
	c->diagram = svgtiny_create();
	if (c->diagram == NULL)
		goto no_memory;

	c->current_width = INT_MAX;
	c->current_height = INT_MAX;

	return NSERROR_OK;

no_memory:
	content_broadcast_error(&c->base, NSERROR_NOMEM, NULL);
	return NSERROR_NOMEM;
}


/**
 * Create a CONTENT_SVG.
 */

static nserror svg_create(const content_handler *handler,
		lwc_string *imime_type, const struct http_parameter *params,
		struct llcache_handle *llcache, const char *fallback_charset,
		bool quirks, struct content **c)
{
	svg_content *svg;
	nserror error;

	svg = calloc(1, sizeof(svg_content));
	if (svg == NULL)
		return NSERROR_NOMEM;

	error = content__init(&svg->base, handler, imime_type, params,
			llcache, fallback_charset, quirks);
	if (error != NSERROR_OK) {
		free(svg);
		return error;
	}

	error = svg_create_svg_data(svg);
	if (error != NSERROR_OK) {
		free(svg);
		return error;
	}

	*c = (struct content *) svg;

	return NSERROR_OK;
}



/**
 * Convert a CONTENT_SVG for display.
 */

static bool svg_convert(struct content *c)
{
	svg_content *svg = (svg_content *) c;
	const uint8_t *source_data;
	size_t source_size;
	struct svgtiny_diagram *diagram;
	svgtiny_code code;

	/* Parse once while the source data is definitely available.  The
	 * diagram is re-parsed later at the layout size.
	 */
	source_data = content__get_source_data(c, &source_size);
	if ((source_data != NULL) && (source_size > 0)) {
		diagram = svgtiny_create();
		if (diagram != NULL) {
			code = svgtiny_parse(diagram,
				      (const char *)source_data,
				      source_size,
				      nsurl_access(content_get_url(c)),
				      0,
				      0);
			if (code == svgtiny_OK) {
				svgtiny_free(svg->diagram);
				svg->diagram = diagram;
				c->width = diagram->width;
				c->height = diagram->height;
			} else {
				svgtiny_free(diagram);
			}
		}
	}

	/*c->title = malloc(100);
	if (c->title)
		snprintf(c->title, 100, messages_get("svgTitle"),
				width, height, c->source_size);*/
	//c->size += ?;
	content_set_ready(c);
	content_set_done(c);
	/* Done: update status bar */
	content_set_status(c, "");

	return true;
}

/**
 * Reformat a CONTENT_SVG.
 */

static void svg_reformat(struct content *c, int width, int height)
{
	svg_content *svg = (svg_content *) c;
	const uint8_t *source_data;
	size_t source_size;
	svgtiny_code code;

	assert(svg->diagram);

	/* svg_redraw_internal already scales vector paths to any target
	 * width/height via an affine transform matrix. Only re-parse when the
	 * diagram lacked intrinsic dimensions (width/height <= 0). */
	if ((svg->diagram->width <= 0 || svg->diagram->height <= 0) &&
	    (width != svg->current_width || height != svg->current_height)) {
		struct svgtiny_diagram *diagram;

		source_data = content__get_source_data(c, &source_size);
		if ((source_data == NULL) || (source_size == 0)) {
			/* Source data is not available yet.  Leave the
			 * cached dimensions alone so a later reformat
			 * retries once the data has arrived.
			 */
			return;
		}

		diagram = svgtiny_create();
		if (diagram != NULL) {
			code = svgtiny_parse(diagram,
				      (const char *)source_data,
				      source_size,
				      nsurl_access(content_get_url(c)),
				      width,
				      height);

			if (code == svgtiny_OK) {
				svgtiny_free(svg->diagram);
				svg->diagram = diagram;
				svg->current_width = width;
				svg->current_height = height;
			} else {
				svgtiny_free(diagram);
			}
		}
	}

	c->width = svg->diagram->width;
	c->height = svg->diagram->height;
}


/* Maintain dash phase across connected path segments. Odd length
 * patterns alternate through two repetitions before returning to on. */
/* Reject paths wholly beyond one clip edge. A Bezier curve stays
 * inside the convex hull of its control points. */
static bool svg_outside(const struct svgtiny_shape *s, const float *m,
		const struct rect *clip)
{
	unsigned sides = 15;
	float pad = 1 + (s->stroke == svgtiny_TRANSPARENT ? 0 :
			4 * s->stroke_width * fmaxf(1, fmaxf(m[0], m[3])));
	for (unsigned j = 0; j < s->path_length && sides;) {
		float op = s->path[j++];
		if (op == svgtiny_PATH_CLOSE) continue;
		unsigned n = op == svgtiny_PATH_BEZIER ? 6 : 2;
		if (n > s->path_length - j) return false;
		for (; n; n -= 2) {
			float x = s->path[j++] * m[0] + m[4];
			float y = s->path[j++] * m[3] + m[5];
			sides &= (x < clip->x0 - pad) | ((x > clip->x1 + pad) << 1) |
					((y < clip->y0 - pad) << 2) | ((y > clip->y1 + pad) << 3);
		}
	}
	return sides != 0;
}

static bool svg_dashes(const struct redraw_context *ctx, const struct svgtiny_shape *s,
		const float *matrix, const plot_style_t *stroke)
{
	const struct svgtiny_dash *dash = &s->dash;
	unsigned n = dash->count, period = (n & 1) ? n * 2 : n;
	double length = 0;
	for (unsigned i = 0; i < period; i++) length += dash->segments[i % n];
	if (!(length > 0) || !isfinite(length) || !isfinite(dash->offset)) return false;
	double phase = fmod(dash->offset, length);
	if (phase < 0) phase += length;
	unsigned segment = 0, budget = 16384;
	double left = 0, x = 0, y = 0, start_x = 0, start_y = 0;
	plot_style_t pen = *stroke;
	pen.stroke_width = plot_style_int_to_fixed((int)fmin(4096,
			fmax(1, round(s->stroke_width * fabs(matrix[0])))));
	const float *p = s->path;
	for (unsigned i = 0; i < s->path_length;) {
		float op = p[i++];
		if (op == svgtiny_PATH_MOVE) {
			if (s->path_length - i < 2) return false;
			x = start_x = p[i++]; y = start_y = p[i++];
			segment = 0;
			left = dash->segments[0] - phase;
			continue;
		}
		int steps = op == svgtiny_PATH_BEZIER ? 16 : 1;
		unsigned args = op == svgtiny_PATH_CLOSE ? 0 : (steps == 16 ? 6 : 2);
		if (args > s->path_length - i) return false;
		double x0 = x, y0 = y;
		for (int step = 1; step <= steps; step++) {
			double u = (double)step / steps, v = 1 - u;
			double x1 = args ? p[i + args - 2] : start_x;
			double y1 = args ? p[i + args - 1] : start_y;
			if (args == 6) {
				x1 = v*v*v*x0 + 3*v*v*u*p[i] + 3*v*u*u*p[i+2] + u*u*u*x1;
				y1 = v*v*v*y0 + 3*v*v*u*p[i+1] + 3*v*u*u*p[i+3] + u*u*u*y1;
			}
			double dx = x1 - x, dy = y1 - y, len = hypot(dx, dy);
			if (!isfinite(len)) return false;
			for (double pos = 0; pos < len;) {
				if (!budget--) return false;
				if (left <= 0) {
					segment = (segment + 1) % period;
					left += dash->segments[segment % n];
					continue;
				}
				double part = fmin(left, len - pos);
				if (!(segment & 1)) {
					double ax = matrix[4] + (x + dx * pos / len) * matrix[0];
					double ay = matrix[5] + (y + dy * pos / len) * matrix[3];
					double bx = matrix[4] + (x + dx * (pos + part) / len) * matrix[0];
					double by = matrix[5] + (y + dy * (pos + part) / len) * matrix[3];
					if (!(fabs(ax)+fabs(ay)+fabs(bx)+fabs(by) < INT_MAX)) return false;
					struct rect line = { (int)round(ax), (int)round(ay),
							(int)round(bx), (int)round(by) };
					if (ctx->plot->line(ctx, &pen, &line) != NSERROR_OK) return false;
				}
				pos += part;
				left -= part;
			}
			x = x1; y = y1;
		}
		i += args;
	}
	return true;
}

/**
 * Redraw a CONTENT_SVG.
 */

static bool
svg_redraw_internal(svg_content *svg,
		    int x,
		    int y,
		    int width,
		    int height,
		    const struct rect *clip,
		    const struct redraw_context *ctx,
		    float scale,
		    colour background_colour, const colour *mask)
{
	float transform[6];
	struct svgtiny_diagram *diagram = svg->diagram;
	int px, py;
	unsigned int i;
	plot_font_style_t fstyle = *plot_style_font;
	plot_style_t pstyle = { 0 };
	nserror res;

	assert(diagram);

	if (svg->base.width <= 0 || svg->base.height <= 0) return true;
	transform[0] = (float) width / (float) svg->base.width;
	transform[1] = 0;
	transform[2] = 0;
	transform[3] = (float) height / (float) svg->base.height;
	transform[4] = x;
	transform[5] = y;

#define BGR(c) (((svgtiny_RED((c))) |					\
		 (svgtiny_GREEN((c)) << 8) |				\
		 (svgtiny_BLUE((c)) << 16)))

	for (i = 0; i != diagram->shape_count; i++) {
		if (diagram->shape[i].path) {
			if (clip && svg_outside(&diagram->shape[i], transform, clip)) continue;
			/* stroke style */
			if (diagram->shape[i].stroke == svgtiny_TRANSPARENT) {
				pstyle.stroke_type = PLOT_OP_TYPE_NONE;
				pstyle.stroke_colour = NS_TRANSPARENT;
			} else {
				pstyle.stroke_type = PLOT_OP_TYPE_SOLID;
				pstyle.stroke_colour = mask ? *mask : BGR(diagram->shape[i].stroke);
			}
			pstyle.stroke_width = plot_style_int_to_fixed(
					diagram->shape[i].stroke_width);

			/* fill style */
			if (diagram->shape[i].fill == svgtiny_TRANSPARENT) {
				pstyle.fill_type = PLOT_OP_TYPE_NONE;
				pstyle.fill_colour = NS_TRANSPARENT;
			} else {
				pstyle.fill_type = PLOT_OP_TYPE_SOLID;
				pstyle.fill_colour = mask ? *mask : BGR(diagram->shape[i].fill);
			}

			if (diagram->shape[i].dash.count && pstyle.stroke_type != PLOT_OP_TYPE_NONE) {
				plot_style_t fill = pstyle;
				fill.stroke_colour = NS_TRANSPARENT;
				fill.stroke_type = PLOT_OP_TYPE_NONE;
				if (fill.fill_type != PLOT_OP_TYPE_NONE &&
				    ctx->plot->path(ctx, &fill, diagram->shape[i].path,
						diagram->shape[i].path_length, transform) != NSERROR_OK)
					return false;
				if (svg_dashes(ctx, &diagram->shape[i], transform, &pstyle)) continue;
			}
			/* draw the path */
			res = ctx->plot->path(ctx,
					&pstyle,
					diagram->shape[i].path,
					diagram->shape[i].path_length,
					transform);
			if (res != NSERROR_OK) {
				return false;
			}

		} else if (diagram->shape[i].text) {
			px = transform[0] * diagram->shape[i].text_x +
				transform[2] * diagram->shape[i].text_y +
				transform[4];
			py = transform[1] * diagram->shape[i].text_x +
				transform[3] * diagram->shape[i].text_y +
				transform[5];

			fstyle.background = 0xffffff;
			fstyle.foreground = 0x000000;
			fstyle.size = (8 * PLOT_STYLE_SCALE) * scale;

			res = ctx->plot->text(ctx,
					      &fstyle,
					      px, py,
					      diagram->shape[i].text,
					      strlen(diagram->shape[i].text));
			if (res != NSERROR_OK) {
				return false;
			}
		}
	}

#undef BGR

	return true;
}


static bool
svg_redraw_tiled_internal(svg_content *svg,
			  struct content_redraw_data *data,
			  const struct rect *clip,
			  const struct redraw_context *ctx)
{
	/* Tiled redraw required.  SVG repeats to extents of clip
	 * rectangle, in x, y or both directions */
	int x, y, x0, y0, x1, y1;

	x = x0 = data->x;
	y = y0 = data->y;

	/* Find the redraw boundaries to loop within */
	if (data->repeat_x) {
		for (; x0 > clip->x0; x0 -= data->width);
		x1 = clip->x1;
	} else {
		x1 = x + 1;
	}
	if (data->repeat_y) {
		for (; y0 > clip->y0; y0 -= data->height);
		y1 = clip->y1;
	} else {
		y1 = y + 1;
	}

	/* Repeatedly plot the SVG across the area */
	for (y = y0; y < y1; y += data->height) {
		for (x = x0; x < x1; x += data->width) {
			if (!svg_redraw_internal(svg, x, y,
						 data->width, data->height,
						 clip, ctx, data->scale,
						 data->background_colour, NULL)) {
				return false;
			}
		}
	}

	return true;
}


/**
 * Redraw a CONTENT_SVG.
 */
static bool
svg_redraw(struct content *c,
	   struct content_redraw_data *data,
	   const struct rect *clip,
	   const struct redraw_context *ctx)
{
	svg_content *svg = (svg_content *)c;

	if ((data->width <= 0) && (data->height <= 0)) {
		/* No point trying to plot SVG if it does not occupy a valid
		 * area */
		return true;
	}

	if ((data->repeat_x == false) && (data->repeat_y == false)) {
		/* Simple case: SVG is not tiled */
		return svg_redraw_internal(svg, data->x, data->y,
				data->width, data->height,
				clip, ctx, data->scale,
				data->background_colour, NULL);
	}

	return svg_redraw_tiled_internal(svg, data, clip, ctx);
}


/**
 * Destroy a CONTENT_SVG and free all resources it owns.
 */

static void svg_destroy(struct content *c)
{
	svg_content *svg = (svg_content *) c;

	if (svg->diagram != NULL)
		svgtiny_free(svg->diagram);
}


static nserror svg_clone(const struct content *old, struct content **newc)
{
	svg_content *svg;
	nserror error;

	svg = calloc(1, sizeof(svg_content));
	if (svg == NULL)
		return NSERROR_NOMEM;

	error = content__clone(old, &svg->base);
	if (error != NSERROR_OK) {
		content_destroy(&svg->base);
		return error;
	}

	/* Simply replay create/convert */
	error = svg_create_svg_data(svg);
	if (error != NSERROR_OK) {
		content_destroy(&svg->base);
		return error;
	}

	if (old->status == CONTENT_STATUS_READY ||
			old->status == CONTENT_STATUS_DONE) {
		if (svg_convert(&svg->base) == false) {
			content_destroy(&svg->base);
			return NSERROR_CLONE_FAILED;
		}
	}

	*newc = (struct content *) svg;

	return NSERROR_OK;
}

static content_type svg_content_type(void)
{
	return CONTENT_IMAGE;
}

static const content_handler svg_content_handler = {
	.create = svg_create,
	.data_complete = svg_convert,
	.reformat = svg_reformat,
	.destroy = svg_destroy,
	.redraw = svg_redraw,
	.clone = svg_clone,
	.type = svg_content_type,
	.no_share = false
};

static const char *svg_types[] = {
	"image/svg",
	"image/svg+xml"
};


/* Tint only painted paths, keeping transparent portions of the icon
 * clear. Never mutate a shared diagram when applying a CSS mask. */
bool svg_draw_mask(struct hlcache_handle *handle, int x, int y,
		int w, int h, const struct rect *clip, const struct redraw_context *ctx,
		float scale, colour under, colour ink)
{
	struct content *c = hlcache_handle_get_content(handle);
	if (!c || c->handler != &svg_content_handler) return false;
	svg_content *svg = (svg_content *)c;
	if (!svg->diagram || c->width <= 0 || c->height <= 0 || w <= 0 || h <= 0)
		return true;
	double fit = fmin((double)w / c->width, (double)h / c->height);
	int iw = (int)round(c->width * fit), ih = (int)round(c->height * fit);
	svg_redraw_internal(svg, x + (w-iw)/2, y + (h-ih)/2, iw, ih, clip, ctx,
			scale, under, &ink);
	return true;
}

CONTENT_FACTORY_REGISTER_TYPES(svg, svg_types, svg_content_handler);
