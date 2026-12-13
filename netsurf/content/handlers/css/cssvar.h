/*
 * Copyright 2026 NetSurf 3DS contributors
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

#ifndef NETSURF_CSS_CSSVAR_H
#define NETSURF_CSS_CSSVAR_H

#include <stddef.h>

/**
 * Reset the shared CSS custom property map.
 * Call when a new top-level HTML document begins loading.
 */
void cssvar_reset(void);

/**
 * Collect top-level :root/html/body custom properties from a stylesheet and
 * expand var(--name[, fallback]) references.
 *
 * \param input     Raw stylesheet text
 * \param len       Byte length of input
 * \param out_buf   Receives newly allocated output buffer (caller frees), or
 *                  NULL if no substitution was needed
 * \param out_len   Receives byte length of *out_buf
 * \return true on success (check *out_buf != NULL), false on OOM
 */
bool cssvar_resolve_stylesheet(const char *input, size_t len,
		char **out_buf, size_t *out_len);

/**
 * Expand var(--name[, fallback]) references in an inline style attribute
 * using the current document's custom property map.
 */
bool cssvar_resolve_inline(const char *input, size_t len,
		char **out_buf, size_t *out_len);

#endif
