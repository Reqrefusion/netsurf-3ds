/*
 * Copyright 2010 Vincent Sanders <vince@simtec.co.uk>
 *
 * Framebuffer windowing toolkit filled area widget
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
#include <stdlib.h>

#include <libnsfb.h>
#include <libnsfb_plot.h>

#include "netsurf/browser_window.h"
#include "utils/utils.h"

#include "framebuffer/gui.h"
#include "framebuffer/fbtk.h"

#include "widget.h"

void
fbtk_plot_vertical_gradient(nsfb_t *surface, const nsfb_bbox_t *bounds,
		colour top, colour bottom)
{
	int steps = bounds->y1 - bounds->y0 - 1;
	nsfb_bbox_t row = *bounds;

	if (steps <= 0 || top == bottom) {
		nsfb_plot_rectangle_fill(surface, &row, top);
		return;
	}

	for (int y = 0; y <= steps; y++) {
		colour ink = 0xff000000;

		for (int shift = 0; shift < 24; shift += 8) {
			unsigned int first = (top >> shift) & 0xff;
			unsigned int last = (bottom >> shift) & 0xff;

			ink |= ((first * (steps - y) + last * y) / steps) << shift;
		}
		row.y0 = bounds->y0 + y;
		row.y1 = row.y0 + 1;
		nsfb_plot_rectangle_fill(surface, &row, ink);
	}
}

#define FBTK_RADIUS_LIMIT 20

static unsigned int
fbtk_corner_coverage(int radius, int x, int y)
{
	unsigned int covered = 0;
	int r = radius * 8;

	/* Sample the inside of the pixel so both ends of the curve use the
	 * same half-open bounds as the horizontal fill. */
	for (int sy = 1; sy < 8; sy += 2) {
		int dy = y * 8 + sy - r;

		for (int sx = 1; sx < 8; sx += 2) {
			int dx = x * 8 + sx - r;

			if (dx * dx + dy * dy <= r * r)
				covered++;
		}
	}
	return (covered * 255 + 8) / 16;
}

static const uint8_t *
fbtk_corner_row(int radius, int y)
{
	static uint8_t coverage[FBTK_RADIUS_LIMIT + 1][FBTK_RADIUS_LIMIT]
			[FBTK_RADIUS_LIMIT];
	static bool ready[FBTK_RADIUS_LIMIT + 1];

	if (!ready[radius]) {
		for (int row = 0; row < radius; row++) {
			for (int x = 0; x < radius; x++)
				coverage[radius][row][x] =
						fbtk_corner_coverage(radius, x, row);
		}
		ready[radius] = true;
	}
	return coverage[radius][y];
}

colour
fbtk_mix_colour(colour first, colour last, unsigned int step, unsigned int range)
{
	colour result = 0;

	if (first == last || range == 0)
		return first;
	for (int shift = 0; shift < 32; shift += 8) {
		unsigned int start = (first >> shift) & 0xff;
		unsigned int end = (last >> shift) & 0xff;

		result |= ((start * (range - step) + end * step + range / 2) /
				range) << shift;
	}
	return result;
}

void
fbtk_plot_rounded_gradient(nsfb_t *surface, int x, int y, int w, int h,
		int radius, colour top, colour bottom)
{
	nsfb_bbox_t clip;
	nsfb_colour_t left[FBTK_RADIUS_LIMIT], right[FBTK_RADIUS_LIMIT];

	if (w <= 0 || h <= 0 || !nsfb_plot_get_clip(surface, &clip))
		return;
	radius = min(radius, min(FBTK_RADIUS_LIMIT, min(w, h) / 2));

	for (int py = max(y, clip.y0); py < min(y + h, clip.y1); py++) {
		const int row = py - y;
		const int corner = min(row, h - 1 - row);
		colour tone = fbtk_mix_colour(top, bottom, row, h - 1);
		unsigned int opacity = tone >> 24;
		int inset = 0;

		if (corner < radius) {
			const uint8_t *coverage = fbtk_corner_row(radius, corner);

			while (inset < radius && coverage[inset] != 255)
				inset++;
			for (int i = 0; i < inset; i++) {
				colour edge = (tone & 0x00ffffff) |
						((coverage[i] * opacity + 127) / 255) << 24;

				left[i] = edge;
				right[inset - 1 - i] = edge;
			}
		}
		if (w > 2 * inset) {
			nsfb_bbox_t fill = { x + inset, py, x + w - inset, py + 1 };

			if (opacity == 255)
				nsfb_plot_rectangle_fill(surface, &fill, tone);
			else
				nsfb_plot_bitmap(surface, &fill, &tone, 1, 1, 1, true);
		}
		if (inset != 0) {
			nsfb_bbox_t start = { x, py, x + inset, py + 1 };
			nsfb_bbox_t end = { x + w - inset, py, x + w, py + 1 };

			nsfb_plot_bitmap(surface, &start, left, inset, 1, inset, true);
			nsfb_plot_bitmap(surface, &end, right, inset, 1, inset, true);
		}
	}
}

static int
fb_redraw_fill(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
	nsfb_bbox_t bbox;
	nsfb_t *nsfb;

	nsfb = fbtk_get_nsfb(widget);

	fbtk_get_bbox(widget, &bbox);

	nsfb_claim(nsfb, &bbox);

	/* clear background */
	if ((widget->bg & 0xFF000000) != 0) {
		/* transparent polygon filling isnt working so fake it */
		nsfb_plot_rectangle_fill(nsfb, &bbox, widget->bg);
	}

	nsfb_update(nsfb, &bbox);

	return 0;
}

/* exported function documented in fbtk.h */
fbtk_widget_t *
fbtk_create_fill(fbtk_widget_t *parent,
		 int x,
		 int y,
		 int width,
		 int height,
		 colour c)
{
	fbtk_widget_t *neww;

	neww = fbtk_widget_new(parent, FB_WIDGET_TYPE_FILL, x, y, width, height);
	neww->bg = c;
	neww->mapped = true;

	fbtk_set_handler(neww, FBTK_CBT_REDRAW, fb_redraw_fill, NULL);

	return neww;
}

/*
 * Local Variables:
 * c-basic-offset:8
 * End:
 */
