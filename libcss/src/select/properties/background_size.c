/*
 * This file is part of LibCSS
 * Licensed under the MIT License,
 *		  http://www.opensource.org/licenses/mit-license.php
 * Copyright 2009 John-Mark Bell <jmb@netsurf-browser.org>
 */

#include <strings.h>
#include <libcss/computed.h>

uint8_t css_computed_background_size(const css_computed_style *style)
{
	const char *v = css_computed_tokens(style, CSS_PROP_BACKGROUND_SIZE);
	if (v && !strcasecmp(v, "cover")) return CSS_BACKGROUND_SIZE_COVER;
	if (v && !strcasecmp(v, "contain")) return CSS_BACKGROUND_SIZE_CONTAIN;
	return CSS_BACKGROUND_SIZE_AUTO;
}
