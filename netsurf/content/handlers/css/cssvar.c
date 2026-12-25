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

#include <ctype.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "css/cssvar.h"

/*
 * Tradeoff: NetSurf's core runs single-threaded, so a file-static variable map
 * reset on top-level HTML document creation lets stylesheets loaded later in
 * the same page reuse variables defined in earlier sheets without changing
 * libcss or threading an extra context through every stylesheet handle.
 */
#define CSSVAR_BUCKETS 2048
#define CSSVAR_MAX_ENTRIES 1536
#define CSSVAR_MAX_DEPTH 8

struct cssvar_entry {
	char *name;
	char *value;
	uint32_t hash;
	bool used;
};

static struct cssvar_entry var_table[CSSVAR_BUCKETS];
static size_t var_count = 0;

struct cssvar_buf {
	char *data;
	size_t len;
	size_t alloc;
};

static uint32_t fnv1a(const char *s, size_t len)
{
	uint32_t h = 2166136261u;
	for (size_t i = 0; i < len; i++) {
		h ^= (unsigned char)s[i];
		h *= 16777619u;
	}
	return h ? h : 1u;
}

void cssvar_reset(void)
{
	for (size_t i = 0; i < CSSVAR_BUCKETS; i++) {
		if (var_table[i].used) {
			free(var_table[i].name);
			free(var_table[i].value);
			var_table[i].name = NULL;
			var_table[i].value = NULL;
			var_table[i].hash = 0;
			var_table[i].used = false;
		}
	}
	var_count = 0;
}

static const char *cssvar_get(const char *name, size_t name_len, size_t *val_len)
{
	uint32_t h = fnv1a(name, name_len);
	size_t idx = h & (CSSVAR_BUCKETS - 1);

	for (size_t probe = 0; probe < CSSVAR_BUCKETS; probe++) {
		struct cssvar_entry *e = &var_table[idx];
		if (!e->used) {
			return NULL;
		}
		if (e->hash == h &&
		    strlen(e->name) == name_len &&
		    memcmp(e->name, name, name_len) == 0) {
			if (val_len != NULL) {
				*val_len = strlen(e->value);
			}
			return e->value;
		}
		idx = (idx + 1) & (CSSVAR_BUCKETS - 1);
	}
	return NULL;
}

static void cssvar_set_opt(const char *name, size_t name_len,
		const char *val, size_t val_len, bool overwrite)
{
	uint32_t h = fnv1a(name, name_len);
	size_t idx = h & (CSSVAR_BUCKETS - 1);

	for (size_t probe = 0; probe < CSSVAR_BUCKETS; probe++) {
		struct cssvar_entry *e = &var_table[idx];
		if (!e->used) {
			if (var_count >= CSSVAR_MAX_ENTRIES) {
				return;
			}
			char *n = malloc(name_len + 1);
			char *v = malloc(val_len + 1);
			if (n == NULL || v == NULL) {
				free(n);
				free(v);
				return;
			}
			memcpy(n, name, name_len);
			n[name_len] = '\0';
			memcpy(v, val, val_len);
			v[val_len] = '\0';
			e->name = n;
			e->value = v;
			e->hash = h;
			e->used = true;
			var_count++;
			return;
		}
		if (e->hash == h &&
		    strlen(e->name) == name_len &&
		    memcmp(e->name, name, name_len) == 0) {
			if (!overwrite) {
				return;
			}
			char *v = malloc(val_len + 1);
			if (v == NULL) {
				return;
			}
			memcpy(v, val, val_len);
			v[val_len] = '\0';
			free(e->value);
			e->value = v;
			return;
		}
		idx = (idx + 1) & (CSSVAR_BUCKETS - 1);
	}
}

static bool buf_append(struct cssvar_buf *b, const char *s, size_t n)
{
	if (n == 0) {
		return true;
	}
	if (b->len + n + 1 > b->alloc) {
		size_t next = b->alloc ? b->alloc * 2 : 1024;
		while (next < b->len + n + 1) {
			next *= 2;
		}
		char *p = realloc(b->data, next);
		if (p == NULL) {
			return false;
		}
		b->data = p;
		b->alloc = next;
	}
	memcpy(b->data + b->len, s, n);
	b->len += n;
	b->data[b->len] = '\0';
	return true;
}

static void trim_span(const char *s, size_t *start, size_t *end)
{
	size_t a = *start;
	size_t b = *end;
	while (a < b && isspace((unsigned char)s[a])) {
		a++;
	}
	while (b > a && isspace((unsigned char)s[b - 1])) {
		b--;
	}
	*start = a;
	*end = b;
}

static bool is_single_root_selector(const char *s, size_t a, size_t b)
{
	trim_span(s, &a, &b);
	size_t n = b - a;
	if (n == 5 && strncasecmp(s + a, ":root", 5) == 0) {
		return true;
	}
	if (n == 4 && strncasecmp(s + a, "html", 4) == 0) {
		return true;
	}
	if (n == 4 && strncasecmp(s + a, "body", 4) == 0) {
		return true;
	}
	return false;
}

static bool is_root_selector_list(const char *s, size_t a, size_t b)
{
	bool any = false;
	size_t i = a;
	while (i < b) {
		size_t comma = i;
		while (comma < b && s[comma] != ',') {
			comma++;
		}
		if (!is_single_root_selector(s, i, comma)) {
			return false;
		}
		any = true;
		i = comma + 1;
	}
	return any;
}

static void collect_declarations(const char *s, size_t a, size_t b, bool overwrite)
{
	size_t i = a;
	while (i < b) {
		/* Find end of declaration (';' at paren depth 0 outside strings/comments) */
		int pdepth = 0;
		char quote = 0;
		size_t decl_start = i;
		while (i < b) {
			char ch = s[i];
			if (quote != 0) {
				if (ch == '\\' && i + 1 < b) {
					i += 2;
					continue;
				}
				if (ch == quote) {
					quote = 0;
				}
			} else if (ch == '"' || ch == '\'') {
				quote = ch;
			} else if (ch == '/' && i + 1 < b && s[i + 1] == '*') {
				i += 2;
				while (i + 1 < b && !(s[i] == '*' && s[i + 1] == '/')) {
					i++;
				}
				i += (i + 1 < b) ? 2 : 1;
				continue;
			} else if (ch == '(') {
				pdepth++;
			} else if (ch == ')' && pdepth > 0) {
				pdepth--;
			} else if (ch == ';' && pdepth == 0) {
				break;
			}
			i++;
		}
		size_t decl_end = i;
		if (i < b && s[i] == ';') {
			i++;
		}

		/* Find first ':' */
		size_t colon = decl_start;
		while (colon < decl_end && s[colon] != ':') {
			colon++;
		}
		if (colon >= decl_end) {
			continue;
		}
		size_t ns = decl_start, ne = colon;
		trim_span(s, &ns, &ne);
		if (ne - ns < 3 || s[ns] != '-' || s[ns + 1] != '-') {
			continue;
		}

		size_t vs = colon + 1, ve = decl_end;
		trim_span(s, &vs, &ve);
		/* Strip trailing !important if present */
		if (ve - vs >= 10 &&
		    strncasecmp(s + ve - 9, "important", 9) == 0) {
			size_t k = ve - 9;
			while (k > vs && isspace((unsigned char)s[k - 1])) {
				k--;
			}
			if (k > vs && s[k - 1] == '!') {
				ve = k - 1;
				trim_span(s, &vs, &ve);
			}
		}
		if (ve > vs) {
			cssvar_set_opt(s + ns, ne - ns, s + vs, ve - vs, overwrite);
		}
	}
}

static void collect_root_vars(const char *s, size_t len)
{
	int brace_depth = 0;
	char quote = 0;
	size_t sel_start = 0;
	size_t block_start = 0;
	bool block_is_root = false;

	for (size_t i = 0; i < len; i++) {
		char ch = s[i];
		if (quote != 0) {
			if (ch == '\\' && i + 1 < len) {
				i++;
				continue;
			}
			if (ch == quote) {
				quote = 0;
			}
			continue;
		}
		if (ch == '"' || ch == '\'') {
			quote = ch;
			continue;
		}
		if (ch == '/' && i + 1 < len && s[i + 1] == '*') {
			i += 2;
			while (i + 1 < len && !(s[i] == '*' && s[i + 1] == '/')) {
				i++;
			}
			i++;
			continue;
		}
		if (ch == '{') {
			if (brace_depth == 0) {
				block_is_root = is_root_selector_list(s, sel_start, i);
				block_start = i + 1;
			}
			brace_depth++;
		} else if (ch == '}') {
			if (brace_depth == 1) {
				collect_declarations(s, block_start, i, block_is_root);
				block_is_root = false;
			}
			if (brace_depth > 0) {
				brace_depth--;
			}
			if (brace_depth == 0) {
				sel_start = i + 1;
			}
		} else if (ch == ';' && brace_depth == 0) {
			sel_start = i + 1;
		}
	}
}

static bool is_ident_char(char c)
{
	return isalnum((unsigned char)c) || c == '-' || c == '_';
}

static bool expand_vars_rec(const char *s, size_t len,
		struct cssvar_buf *out, int depth)
{
	char quote = 0;
	size_t i = 0;

	while (i < len) {
		char ch = s[i];
		if (quote != 0) {
			if (!buf_append(out, &ch, 1)) {
				return false;
			}
			if (ch == '\\' && i + 1 < len) {
				i++;
				if (!buf_append(out, &s[i], 1)) {
					return false;
				}
			} else if (ch == quote) {
				quote = 0;
			}
			i++;
			continue;
		}
		if (ch == '"' || ch == '\'') {
			quote = ch;
			if (!buf_append(out, &ch, 1)) {
				return false;
			}
			i++;
			continue;
		}
		if (ch == '/' && i + 1 < len && s[i + 1] == '*') {
			size_t cstart = i;
			i += 2;
			while (i + 1 < len && !(s[i] == '*' && s[i + 1] == '/')) {
				i++;
			}
			i += (i + 1 < len) ? 2 : (len - i);
			if (!buf_append(out, s + cstart, i - cstart)) {
				return false;
			}
			continue;
		}

		if (depth < CSSVAR_MAX_DEPTH &&
		    i + 4 <= len &&
		    (ch == 'v' || ch == 'V') &&
		    strncasecmp(s + i, "var(", 4) == 0 &&
		    (i == 0 || !is_ident_char(s[i - 1]))) {
			/* Scan matching ')' */
			size_t arg_start = i + 4;
			size_t j = arg_start;
			int pdepth = 1;
			char q2 = 0;
			size_t comma_pos = (size_t)-1;

			while (j < len && pdepth > 0) {
				char c2 = s[j];
				if (q2 != 0) {
					if (c2 == '\\' && j + 1 < len) {
						j += 2;
						continue;
					}
					if (c2 == q2) {
						q2 = 0;
					}
				} else if (c2 == '"' || c2 == '\'') {
					q2 = c2;
				} else if (c2 == '(') {
					pdepth++;
				} else if (c2 == ')') {
					pdepth--;
					if (pdepth == 0) {
						break;
					}
				} else if (c2 == ',' && pdepth == 1 &&
					   comma_pos == (size_t)-1) {
					comma_pos = j;
				}
				j++;
			}

			if (pdepth == 0) {
				size_t ns = arg_start;
				size_t ne = (comma_pos != (size_t)-1) ? comma_pos : j;
				trim_span(s, &ns, &ne);

				if (ne - ns >= 3 && s[ns] == '-' && s[ns + 1] == '-') {
					size_t val_len = 0;
					const char *val = cssvar_get(s + ns, ne - ns, &val_len);
					if (val != NULL) {
						if (!expand_vars_rec(val, val_len, out, depth + 1)) {
							return false;
						}
						i = j + 1;
						continue;
					}
					if (comma_pos != (size_t)-1) {
						size_t fs = comma_pos + 1;
						size_t fe = j;
						trim_span(s, &fs, &fe);
						if (!expand_vars_rec(s + fs, fe - fs, out, depth + 1)) {
							return false;
						}
						i = j + 1;
						continue;
					}
				}
			}
		}

		if (!buf_append(out, &ch, 1)) {
			return false;
		}
		i++;
	}
	return true;
}

static bool has_var_call(const char *s, size_t len)
{
	for (size_t i = 0; i + 4 <= len; i++) {
		if ((s[i] == 'v' || s[i] == 'V') &&
		    strncasecmp(s + i, "var(", 4) == 0) {
			return true;
		}
	}
	return false;
}

static bool needs_compat_rewrite(const char *s, size_t len)
{
	for (size_t i = 0; i + 4 <= len; i++) {
		if ((s[i] == 'm' || s[i] == 'M') &&
		    strncasecmp(s + i, "mask", 4) == 0) {
			return true;
		}
		if (i + 15 <= len &&
		    (s[i] == 's' || s[i] == 'S') &&
		    strncasecmp(s + i, "scrollbar-width", 15) == 0) {
			return true;
		}
	}
	return false;
}

/*
 * Degrade the mask shorthand to background images for URL-based icons. This
 * preserves image geometry but does not use the image as an alpha mask.
 * Only map positioning longhands following a mask in the same rule.
 */
static bool rewrite_mask_images(const char *s, size_t len, struct cssvar_buf *out)
{
	int brace_depth = 0;
	int pdepth = 0;
	char quote = 0;
	bool rule_had_mask[32];
	size_t i = 0;

	memset(rule_had_mask, 0, sizeof(rule_had_mask));

	while (i < len) {
		char ch = s[i];
		if (quote != 0) {
			if (!buf_append(out, &ch, 1)) return false;
			if (ch == '\\' && i + 1 < len) {
				i++;
				if (!buf_append(out, &s[i], 1)) return false;
			} else if (ch == quote) {
				quote = 0;
			}
			i++;
			continue;
		}
		if (ch == '"' || ch == '\'') {
			quote = ch;
			if (!buf_append(out, &ch, 1)) return false;
			i++;
			continue;
		}
		if (ch == '/' && i + 1 < len && s[i + 1] == '*') {
			size_t cstart = i;
			i += 2;
			while (i + 1 < len && !(s[i] == '*' && s[i + 1] == '/')) i++;
			i += (i + 1 < len) ? 2 : (len - i);
			if (!buf_append(out, s + cstart, i - cstart)) return false;
			continue;
		}
		if (ch == '(') {
			pdepth++;
		} else if (ch == ')' && pdepth > 0) {
			pdepth--;
		} else if (ch == '{') {
			brace_depth++;
			if (brace_depth < 32) {
				rule_had_mask[brace_depth] = false;
			}
		} else if (ch == '}') {
			if (brace_depth > 0 && brace_depth < 32 && rule_had_mask[brace_depth]) {
				if (!buf_append(out, ";background-color:transparent !important", 40)) return false;
				rule_had_mask[brace_depth] = false;
			}
			if (brace_depth > 0) brace_depth--;
		} else if (brace_depth > 0 && pdepth == 0 &&
			   (i == 0 || s[i - 1] == '{' || s[i - 1] == ';' || isspace((unsigned char)s[i - 1]))) {
			if (i + 18 <= len && strncasecmp(s + i, "-webkit-mask-image", 18) == 0) {
				size_t j = i + 18;
				while (j < len && isspace((unsigned char)s[j])) j++;
				if (j < len && s[j] == ':') {
					int pd = 0;
					char q = 0;
					while (j < len) {
						if (q != 0) {
							if (s[j] == '\\' && j + 1 < len) { j += 2; continue; }
							if (s[j] == q) q = 0;
						} else if (s[j] == '"' || s[j] == '\'') {
							q = s[j];
						} else if (s[j] == '(') {
							pd++;
						} else if (s[j] == ')' && pd > 0) {
							pd--;
						} else if ((s[j] == ';' || s[j] == '}') && pd == 0) {
							break;
						}
						j++;
					}
					if (j < len && s[j] == ';') j++;
					i = j;
					continue;
				}
			} else if (i + 10 <= len && strncasecmp(s + i, "mask-image", 10) == 0) {
				size_t j = i + 10;
				while (j < len && isspace((unsigned char)s[j])) j++;
				if (j < len && s[j] == ':') {
					size_t k = j + 1;
					while (k < len && isspace((unsigned char)s[k])) k++;
					if (k + 4 <= len && strncasecmp(s + k, "url(", 4) == 0) {
						size_t vend = k;
						int pd = 0;
						char q = 0;
						while (vend < len) {
							if (q != 0) {
								if (s[vend] == '\\' && vend + 1 < len) { vend += 2; continue; }
								if (s[vend] == q) q = 0;
							} else if (s[vend] == '"' || s[vend] == '\'') {
								q = s[vend];
							} else if (s[vend] == '(') {
								pd++;
							} else if (s[vend] == ')' && pd > 0) {
								pd--;
							} else if ((s[vend] == ';' || s[vend] == '}') && pd == 0) {
								break;
							}
							vend++;
						}
						if (!buf_append(out, "background-image:", 17)) return false;
						if (!buf_append(out, s + k, vend - k)) return false;
						if (!buf_append(out, " !important", 11)) return false;
						if (brace_depth < 32) {
							rule_had_mask[brace_depth] = true;
						}
						i = vend;
						continue;
					}
				}
			}
			if (i + 15 <= len && strncasecmp(s + i, "scrollbar-width", 15) == 0) {
				size_t j = i + 15;
				while (j < len && isspace((unsigned char)s[j])) j++;
				if (j < len && s[j] == ':') {
					size_t k = j + 1;
					while (k < len && isspace((unsigned char)s[k])) k++;
					if (k + 4 <= len && strncasecmp(s + k, "none", 4) == 0) {
						if (!buf_append(out, "overflow-x:hidden", 17)) return false;
						i = k + 4;
						continue;
					}
				}
			}
		}
		if (!buf_append(out, &ch, 1)) return false;
		i++;
	}
	return true;
}

static bool has_at_layer(const char *s, size_t len)
{
	for (size_t i = 0; i + 6 <= len; i++) {
		if (s[i] == '@' && strncasecmp(s + i, "@layer", 6) == 0 &&
		    (i + 6 == len || !is_ident_char(s[i + 6]))) {
			return true;
		}
	}
	return false;
}

/*
 * Unwrap CSS Cascade Layers (@layer) before variable collection and libcss
 * parsing. libcss does not support @layer and drops the entire block, which
 * discards all rules and :root tokens on sites using Primer/Tailwind v4.
 * - "@layer a, b;" statement -> dropped
 * - "@layer [name] { ... }" block -> wrapper braces removed, inner rules kept
 */
static bool unwrap_css_layers(const char *s, size_t len, struct cssvar_buf *out)
{
	char quote = 0;
	bool is_layer_brace[64];
	int depth = 0;
	size_t i = 0;

	memset(is_layer_brace, 0, sizeof(is_layer_brace));

	while (i < len) {
		char ch = s[i];
		if (quote != 0) {
			if (!buf_append(out, &ch, 1)) return false;
			if (ch == '\\' && i + 1 < len) {
				i++;
				if (!buf_append(out, &s[i], 1)) return false;
			} else if (ch == quote) {
				quote = 0;
			}
			i++;
			continue;
		}
		if (ch == '"' || ch == '\'') {
			quote = ch;
			if (!buf_append(out, &ch, 1)) return false;
			i++;
			continue;
		}
		if (ch == '/' && i + 1 < len && s[i + 1] == '*') {
			size_t cstart = i;
			i += 2;
			while (i + 1 < len && !(s[i] == '*' && s[i + 1] == '/')) i++;
			i += (i + 1 < len) ? 2 : (len - i);
			if (!buf_append(out, s + cstart, i - cstart)) return false;
			continue;
		}
		if (ch == '@' && i + 6 <= len &&
		    strncasecmp(s + i, "@layer", 6) == 0 &&
		    (i + 6 == len || !is_ident_char(s[i + 6]))) {
			size_t j = i + 6;
			while (j < len && s[j] != '{' && s[j] != ';') {
				if (s[j] == '/' && j + 1 < len && s[j + 1] == '*') {
					j += 2;
					while (j + 1 < len && !(s[j] == '*' && s[j + 1] == '/')) j++;
					j += (j + 1 < len) ? 2 : (len - j);
					continue;
				}
				j++;
			}
			if (j < len && s[j] == ';') {
				i = j + 1;
				continue;
			}
			if (j < len && s[j] == '{') {
				if (depth < 64) {
					is_layer_brace[depth] = true;
				}
				depth++;
				i = j + 1;
				continue;
			}
		}
		if (ch == '{') {
			if (depth < 64) {
				is_layer_brace[depth] = false;
			}
			depth++;
			if (!buf_append(out, &ch, 1)) return false;
			i++;
			continue;
		}
		if (ch == '}') {
			if (depth > 0) {
				depth--;
				if (depth < 64 && is_layer_brace[depth]) {
					is_layer_brace[depth] = false;
					i++;
					continue;
				}
			}
			if (!buf_append(out, &ch, 1)) return false;
			i++;
			continue;
		}
		if (!buf_append(out, &ch, 1)) return false;
		i++;
	}
	return true;
}

static bool needs_selector_l4_rewrite(const char *s, size_t len)
{
	for (size_t i = 0; i < len; i++) {
		if (s[i] == ':') {
			if ((i + 5 <= len && strncasecmp(s + i, ":not(", 5) == 0) ||
			    (i + 4 <= len && strncasecmp(s + i, ":is(", 4) == 0) ||
			    (i + 7 <= len && strncasecmp(s + i, ":where(", 7) == 0) ||
			    (i + 13 <= len && strncasecmp(s + i, ":focus-within", 13) == 0) ||
			    (i + 14 <= len && strncasecmp(s + i, ":focus-visible", 14) == 0)) {
				return true;
			}
		}
	}
	return false;
}

static size_t find_matching_paren(const char *s, size_t open_pos, size_t end)
{
	int pd = 1;
	char q = 0;
	for (size_t i = open_pos + 1; i < end; i++) {
		char c = s[i];
		if (q != 0) {
			if (c == '\\' && i + 1 < end) { i++; continue; }
			if (c == q) q = 0;
		} else if (c == '"' || c == '\'') {
			q = c;
		} else if (c == '(') {
			pd++;
		} else if (c == ')') {
			pd--;
			if (pd == 0) return i;
		}
	}
	return end;
}

static bool expand_single_selector_once(const char *s, size_t a, size_t b,
		struct cssvar_buf *out, bool *changed)
{
	/* First pass inside selector: lower :focus-within/:focus-visible and :not(a,b)
	 * and expand one :is(...)/:where(...) occurrence into comma-separated selectors. */
	size_t i = a;
	char q = 0;
	while (i < b) {
		char c = s[i];
		if (q != 0) {
			if (c == '\\' && i + 1 < b) { i += 2; continue; }
			if (c == q) q = 0;
			i++;
			continue;
		}
		if (c == '"' || c == '\'') { q = c; i++; continue; }
		if (c == ':') {
			size_t fn_len = 0;
			if (i + 4 <= b && strncasecmp(s + i, ":is(", 4) == 0) {
				fn_len = 4;
			} else if (i + 7 <= b && strncasecmp(s + i, ":where(", 7) == 0) {
				fn_len = 7;
			}
			if (fn_len > 0) {
				size_t open_p = i + fn_len - 1;
				size_t close_p = find_matching_paren(s, open_p, b);
				if (close_p < b) {
					/* Split inner selector list by top-level commas */
					size_t p = open_p + 1;
					int alts = 0;
					while (p <= close_p && alts < 16) {
						size_t seg_start = p;
						int pd = 0;
						char sq = 0;
						while (p < close_p) {
							char sc = s[p];
							if (sq != 0) {
								if (sc == '\\' && p + 1 < close_p) { p += 2; continue; }
								if (sc == sq) sq = 0;
							} else if (sc == '"' || sc == '\'') {
								sq = sc;
							} else if (sc == '(') {
								pd++;
							} else if (sc == ')' && pd > 0) {
								pd--;
							} else if (sc == ',' && pd == 0) {
								break;
							}
							p++;
						}
						size_t seg_end = p;
						trim_span(s, &seg_start, &seg_end);
						if (alts > 0) {
							if (!buf_append(out, ",", 1)) return false;
						}
						if (!buf_append(out, s + a, i - a)) return false;
						if (!buf_append(out, s + seg_start, seg_end - seg_start)) return false;
						if (!buf_append(out, s + close_p + 1, b - (close_p + 1))) return false;
						alts++;
						if (p < close_p && s[p] == ',') p++;
						else break;
					}
					*changed = true;
					return true;
				}
			}
		}
		i++;
	}

	/* No :is()/:where() found: copy selector while rewriting :focus-within/:focus-visible and :not(a,b) */
	i = a;
	q = 0;
	while (i < b) {
		char c = s[i];
		if (q != 0) {
			if (!buf_append(out, &c, 1)) return false;
			if (c == '\\' && i + 1 < b) {
				i++;
				if (!buf_append(out, &s[i], 1)) return false;
			} else if (c == q) {
				q = 0;
			}
			i++;
			continue;
		}
		if (c == '"' || c == '\'') {
			q = c;
			if (!buf_append(out, &c, 1)) return false;
			i++;
			continue;
		}
		if (c == ':' && i + 13 <= b && strncasecmp(s + i, ":focus-within", 13) == 0 &&
		    (i + 13 == b || !is_ident_char(s[i + 13]))) {
			if (!buf_append(out, ":focus", 6)) return false;
			i += 13;
			continue;
		}
		if (c == ':' && i + 14 <= b && strncasecmp(s + i, ":focus-visible", 14) == 0 &&
		    (i + 14 == b || !is_ident_char(s[i + 14]))) {
			if (!buf_append(out, ":focus", 6)) return false;
			i += 14;
			continue;
		}
		if (c == ':' && i + 5 <= b && strncasecmp(s + i, ":not(", 5) == 0) {
			size_t open_p = i + 4;
			size_t close_p = find_matching_paren(s, open_p, b);
			if (close_p < b) {
				/* Check if inner has top-level comma */
				bool has_comma = false;
				int pd = 0;
				char sq = 0;
				for (size_t k = open_p + 1; k < close_p; k++) {
					char sc = s[k];
					if (sq != 0) {
						if (sc == '\\' && k + 1 < close_p) { k++; continue; }
						if (sc == sq) sq = 0;
					} else if (sc == '"' || sc == '\'') {
						sq = sc;
					} else if (sc == '(') {
						pd++;
					} else if (sc == ')' && pd > 0) {
						pd--;
					} else if (sc == ',' && pd == 0) {
						has_comma = true;
						break;
					}
				}
				if (has_comma) {
					size_t p = open_p + 1;
					while (p < close_p) {
						size_t seg_start = p;
						pd = 0;
						sq = 0;
						while (p < close_p) {
							char sc = s[p];
							if (sq != 0) {
								if (sc == '\\' && p + 1 < close_p) { p += 2; continue; }
								if (sc == sq) sq = 0;
							} else if (sc == '"' || sc == '\'') {
								sq = sc;
							} else if (sc == '(') {
								pd++;
							} else if (sc == ')' && pd > 0) {
								pd--;
							} else if (sc == ',' && pd == 0) {
								break;
							}
							p++;
						}
						size_t seg_end = p;
						trim_span(s, &seg_start, &seg_end);
						if (seg_end > seg_start) {
							if (!buf_append(out, ":not(", 5)) return false;
							/* Lower :focus-within/:focus-visible inside :not() item */
							size_t slen = seg_end - seg_start;
							if ((slen == 13 && strncasecmp(s + seg_start, ":focus-within", 13) == 0) ||
							    (slen == 14 && strncasecmp(s + seg_start, ":focus-visible", 14) == 0)) {
								if (!buf_append(out, ":focus", 6)) return false;
							} else {
								if (!buf_append(out, s + seg_start, slen)) return false;
							}
							if (!buf_append(out, ")", 1)) return false;
						}
						if (p < close_p && s[p] == ',') p++;
					}
					i = close_p + 1;
					continue;
				}
			}
		}
		if (!buf_append(out, &c, 1)) return false;
		i++;
	}
	return true;
}

static bool rewrite_selector_list(const char *s, size_t a, size_t b, struct cssvar_buf *out)
{
	/* Do not touch at-rule headers like @media, @keyframes, @supports */
	size_t ts = a, te = b;
	trim_span(s, &ts, &te);
	if (ts < te && s[ts] == '@') {
		return buf_append(out, s + a, b - a);
	}
	if (!needs_selector_l4_rewrite(s + a, b - a)) {
		return buf_append(out, s + a, b - a);
	}

	struct cssvar_buf cur = { NULL, 0, 0 };
	if (!buf_append(&cur, s + a, b - a)) {
		free(cur.data);
		return false;
	}

	for (int pass = 0; pass < 3; pass++) {
		struct cssvar_buf next = { NULL, 0, 0 };
		bool changed = false;
		size_t p = 0;
		while (p < cur.len) {
			size_t seg_start = p;
			int pd = 0;
			char q = 0;
			while (p < cur.len) {
				char c = cur.data[p];
				if (q != 0) {
					if (c == '\\' && p + 1 < cur.len) { p += 2; continue; }
					if (c == q) q = 0;
				} else if (c == '"' || c == '\'') {
					q = c;
				} else if (c == '(') {
					pd++;
				} else if (c == ')' && pd > 0) {
					pd--;
				} else if (c == ',' && pd == 0) {
					break;
				}
				p++;
			}
			if (seg_start > 0) {
				if (!buf_append(&next, ",", 1)) {
					free(cur.data);
					free(next.data);
					return false;
				}
			}
			if (!expand_single_selector_once(cur.data, seg_start, p, &next, &changed)) {
				free(cur.data);
				free(next.data);
				return false;
			}
			if (p < cur.len && cur.data[p] == ',') p++;
		}
		free(cur.data);
		cur = next;
		if (!changed) break;
	}

	bool ok = buf_append(out, cur.data, cur.len);
	free(cur.data);
	return ok;
}

static bool rewrite_selectors_l4(const char *s, size_t len, struct cssvar_buf *out)
{
	/* Tracks nested rule blocks (@media/@supports/@container) vs declaration blocks. */
	bool is_container_block[64];
	int depth = 0;
	char quote = 0;
	size_t sel_start = 0;
	size_t i = 0;

	memset(is_container_block, 0, sizeof(is_container_block));

	while (i < len) {
		char ch = s[i];
		if (quote != 0) {
			if (ch == '\\' && i + 1 < len) { i += 2; continue; }
			if (ch == quote) quote = 0;
			i++;
			continue;
		}
		if (ch == '"' || ch == '\'') {
			quote = ch;
			i++;
			continue;
		}
		if (ch == '/' && i + 1 < len && s[i + 1] == '*') {
			i += 2;
			while (i + 1 < len && !(s[i] == '*' && s[i + 1] == '/')) i++;
			i += (i + 1 < len) ? 2 : (len - i);
			continue;
		}
		bool in_selector_ctx = (depth == 0) || (depth > 0 && depth <= 64 && is_container_block[depth - 1]);
		if (ch == '{') {
			if (in_selector_ctx) {
				size_t ts = sel_start, te = i;
				trim_span(s, &ts, &te);
				bool is_at_container = (ts < te && s[ts] == '@' &&
					((te - ts >= 6 && strncasecmp(s + ts, "@media", 6) == 0) ||
					 (te - ts >= 9 && strncasecmp(s + ts, "@supports", 9) == 0) ||
					 (te - ts >= 10 && strncasecmp(s + ts, "@container", 10) == 0)));
				if (!rewrite_selector_list(s, sel_start, i, out)) return false;
				if (!buf_append(out, "{", 1)) return false;
				if (depth < 64) is_container_block[depth] = is_at_container;
				depth++;
				sel_start = i + 1;
			} else {
				if (depth < 64) is_container_block[depth] = false;
				depth++;
			}
			i++;
			continue;
		}
		if (ch == '}') {
			if (!in_selector_ctx) {
				if (!buf_append(out, s + sel_start, i - sel_start + 1)) return false;
			} else {
				if (!buf_append(out, s + sel_start, i - sel_start + 1)) return false;
			}
			if (depth > 0) depth--;
			sel_start = i + 1;
			i++;
			continue;
		}
		if (ch == ';' && in_selector_ctx) {
			if (!buf_append(out, s + sel_start, i - sel_start + 1)) return false;
			sel_start = i + 1;
			i++;
			continue;
		}
		i++;
	}
	if (sel_start < len) {
		if (!buf_append(out, s + sel_start, len - sel_start)) return false;
	}
	return true;
}

static bool has_calc_call(const char *s, size_t len)
{
	for (size_t i = 0; i + 5 <= len; i++) {
		if ((s[i] == 'c' || s[i] == 'C') &&
		    strncasecmp(s + i, "calc(", 5) == 0 &&
		    (i == 0 || !is_ident_char(s[i - 1]))) {
			return true;
		}
	}
	return false;
}

struct calc_val {
	double v;
	const char *unit;
	size_t ulen;
	bool ok;
};

struct calc_parser {
	const char *s;
	size_t pos;
	size_t end;
};

static void calc_skip_ws(struct calc_parser *p)
{
	while (p->pos < p->end && isspace((unsigned char)p->s[p->pos])) p->pos++;
}

static struct calc_val calc_parse_sum(struct calc_parser *p);

static struct calc_val calc_parse_value(struct calc_parser *p)
{
	struct calc_val fail = { 0, NULL, 0, false };
	calc_skip_ws(p);
	if (p->pos >= p->end) return fail;
	if (p->s[p->pos] == '(') {
		p->pos++;
		struct calc_val r = calc_parse_sum(p);
		calc_skip_ws(p);
		if (!r.ok || p->pos >= p->end || p->s[p->pos] != ')') return fail;
		p->pos++;
		return r;
	}
	/* Parse optional sign + number + optional unit */
	size_t start = p->pos;
	if (p->s[p->pos] == '+' || p->s[p->pos] == '-') p->pos++;
	size_t num_start = p->pos;
	bool has_digit = false;
	while (p->pos < p->end && isdigit((unsigned char)p->s[p->pos])) { has_digit = true; p->pos++; }
	if (p->pos < p->end && p->s[p->pos] == '.') {
		p->pos++;
		while (p->pos < p->end && isdigit((unsigned char)p->s[p->pos])) { has_digit = true; p->pos++; }
	}
	if (!has_digit || p->pos == num_start) return fail;
	size_t num_end = p->pos;
	char tmp[64];
	size_t nlen = num_end - start;
	if (nlen >= sizeof(tmp)) return fail;
	memcpy(tmp, p->s + start, nlen);
	tmp[nlen] = '\0';
	char *endp = NULL;
	double v = strtod(tmp, &endp);
	if (endp == tmp || !isfinite(v)) return fail;

	size_t ustart = p->pos;
	while (p->pos < p->end && (isalpha((unsigned char)p->s[p->pos]) || p->s[p->pos] == '%')) p->pos++;
	struct calc_val r = { v, p->s + ustart, p->pos - ustart, true };
	return r;
}

static struct calc_val calc_parse_product(struct calc_parser *p)
{
	struct calc_val left = calc_parse_value(p);
	if (!left.ok) return left;
	for (;;) {
		calc_skip_ws(p);
		if (p->pos >= p->end) break;
		char op = p->s[p->pos];
		if (op != '*' && op != '/') break;
		p->pos++;
		struct calc_val right = calc_parse_value(p);
		if (!right.ok) { left.ok = false; return left; }
		if (op == '*') {
			if (left.ulen > 0 && right.ulen > 0) { left.ok = false; return left; }
			left.v *= right.v;
			if (left.ulen == 0) { left.unit = right.unit; left.ulen = right.ulen; }
		} else {
			if (right.ulen > 0 || right.v == 0.0) { left.ok = false; return left; }
			left.v /= right.v;
		}
		if (!isfinite(left.v)) { left.ok = false; return left; }
	}
	return left;
}

static struct calc_val calc_parse_sum(struct calc_parser *p)
{
	struct calc_val left = calc_parse_product(p);
	if (!left.ok) return left;
	for (;;) {
		calc_skip_ws(p);
		if (p->pos >= p->end) break;
		char op = p->s[p->pos];
		if (op != '+' && op != '-') break;
		p->pos++;
		struct calc_val right = calc_parse_product(p);
		if (!right.ok) { left.ok = false; return left; }
		/* Only fold addition/subtraction when units match (or one is 0) */
		if (left.ulen == right.ulen &&
		    (left.ulen == 0 || strncasecmp(left.unit, right.unit, left.ulen) == 0)) {
			left.v = (op == '+') ? (left.v + right.v) : (left.v - right.v);
		} else if (right.v == 0.0) {
			/* x +/- 0 = x */
		} else if (left.v == 0.0) {
			left.v = (op == '+') ? right.v : -right.v;
			left.unit = right.unit;
			left.ulen = right.ulen;
		} else {
			left.ok = false;
			return left;
		}
		if (!isfinite(left.v)) { left.ok = false; return left; }
	}
	return left;
}

/*
 * Fold constant single-unit calc() expressions such as calc(20em * -1),
 * calc(1rem * 2 + (15rem + 2rem) * 2 + 31rem), or calc(10px / 2) into plain
 * CSS lengths/numbers so libcss properties and @media queries accept them.
 */
static bool simplify_simple_calcs(const char *s, size_t len, struct cssvar_buf *out)
{
	char quote = 0;
	size_t i = 0;

	while (i < len) {
		char ch = s[i];
		if (quote != 0) {
			if (!buf_append(out, &ch, 1)) return false;
			if (ch == '\\' && i + 1 < len) {
				i++;
				if (!buf_append(out, &s[i], 1)) return false;
			} else if (ch == quote) {
				quote = 0;
			}
			i++;
			continue;
		}
		if (ch == '"' || ch == '\'') {
			quote = ch;
			if (!buf_append(out, &ch, 1)) return false;
			i++;
			continue;
		}
		if (ch == '/' && i + 1 < len && s[i + 1] == '*') {
			size_t cstart = i;
			i += 2;
			while (i + 1 < len && !(s[i] == '*' && s[i + 1] == '/')) i++;
			i += (i + 1 < len) ? 2 : (len - i);
			if (!buf_append(out, s + cstart, i - cstart)) return false;
			continue;
		}
		if ((ch == 'c' || ch == 'C') && i + 5 <= len &&
		    strncasecmp(s + i, "calc(", 5) == 0 &&
		    (i == 0 || !is_ident_char(s[i - 1]))) {
			size_t open_p = i + 4;
			size_t close_p = find_matching_paren(s, open_p, len);
			if (close_p < len) {
				struct calc_parser cp = { s, open_p + 1, close_p };
				struct calc_val cv = calc_parse_sum(&cp);
				calc_skip_ws(&cp);
				if (cv.ok && cp.pos == close_p) {
					char numbuf[64];
					int nlen = snprintf(numbuf, sizeof(numbuf), "%.6g", cv.v);
					if (nlen > 0 && (size_t)nlen < sizeof(numbuf)) {
						if (!buf_append(out, numbuf, (size_t)nlen)) return false;
						if (cv.ulen > 0 && !buf_append(out, cv.unit, cv.ulen)) return false;
						i = close_p + 1;
						continue;
					}
				}
			}
		}
		if (!buf_append(out, &ch, 1)) return false;
		i++;
	}
	return true;
}

static bool has_media_range(const char *s, size_t len)
{
	for (size_t i = 0; i + 6 <= len; i++) {
		if (s[i] == '@' && strncasecmp(s + i, "@media", 6) == 0 &&
		    (i + 6 == len || !is_ident_char(s[i + 6]))) {
			size_t j = i + 6;
			while (j < len && s[j] != '{' && s[j] != ';') {
				if (s[j] == '<' || s[j] == '>') return true;
				j++;
			}
		}
	}
	return false;
}

/*
 * Lower CSS Media Queries Level 4 range syntax inside @media headers:
 *   (width <= X)  -> (max-width: X)
 *   (width < X)   -> (max-width: X)
 *   (width >= X)  -> (min-width: X)
 *   (width > X)   -> (min-width: X)
 *   (height <= X) -> (max-height: X)   etc.
 */
static bool rewrite_media_ranges(const char *s, size_t len, struct cssvar_buf *out)
{
	char quote = 0;
	size_t i = 0;
	while (i < len) {
		char ch = s[i];
		if (quote != 0) {
			if (!buf_append(out, &ch, 1)) return false;
			if (ch == '\\' && i + 1 < len) {
				i++;
				if (!buf_append(out, &s[i], 1)) return false;
			} else if (ch == quote) {
				quote = 0;
			}
			i++;
			continue;
		}
		if (ch == '"' || ch == '\'') {
			quote = ch;
			if (!buf_append(out, &ch, 1)) return false;
			i++;
			continue;
		}
		if (ch == '/' && i + 1 < len && s[i + 1] == '*') {
			size_t cstart = i;
			i += 2;
			while (i + 1 < len && !(s[i] == '*' && s[i + 1] == '/')) i++;
			i += (i + 1 < len) ? 2 : (len - i);
			if (!buf_append(out, s + cstart, i - cstart)) return false;
			continue;
		}
		if (ch == '@' && i + 6 <= len && strncasecmp(s + i, "@media", 6) == 0 &&
		    (i + 6 == len || !is_ident_char(s[i + 6]))) {
			size_t hdr_end = i + 6;
			while (hdr_end < len && s[hdr_end] != '{' && s[hdr_end] != ';') hdr_end++;
			/* Rewrite (...) range expressions inside [i, hdr_end) */
			size_t p = i;
			while (p < hdr_end) {
				if (s[p] == '(') {
					size_t cp = find_matching_paren(s, p, hdr_end);
					if (cp < hdr_end) {
						size_t a = p + 1, b = cp;
						trim_span(s, &a, &b);
						const char *prop = NULL;
						size_t plen = 0;
						if (b - a > 5 && strncasecmp(s + a, "width", 5) == 0 &&
						    !is_ident_char(s[a + 5])) {
							prop = "width"; plen = 5;
						} else if (b - a > 6 && strncasecmp(s + a, "height", 6) == 0 &&
							   !is_ident_char(s[a + 6])) {
							prop = "height"; plen = 6;
						}
						if (prop != NULL) {
							size_t k = a + plen;
							while (k < b && isspace((unsigned char)s[k])) k++;
							const char *prefix = NULL;
							if (k < b && s[k] == '<') {
								prefix = "max-";
								k += (k + 1 < b && s[k + 1] == '=') ? 2 : 1;
							} else if (k < b && s[k] == '>') {
								prefix = "min-";
								k += (k + 1 < b && s[k + 1] == '=') ? 2 : 1;
							}
							if (prefix != NULL) {
								size_t vs = k, ve = b;
								trim_span(s, &vs, &ve);
								if (!buf_append(out, "(", 1)) return false;
								if (!buf_append(out, prefix, 4)) return false;
								if (!buf_append(out, prop, plen)) return false;
								if (!buf_append(out, ":", 1)) return false;
								if (!buf_append(out, s + vs, ve - vs)) return false;
								if (!buf_append(out, ")", 1)) return false;
								p = cp + 1;
								continue;
							}
						}
					}
				}
				if (!buf_append(out, &s[p], 1)) return false;
				p++;
			}
			i = hdr_end;
			continue;
		}
		if (!buf_append(out, &ch, 1)) return false;
		i++;
	}
	return true;
}

bool cssvar_resolve_stylesheet(const char *input, size_t len,
		char **out_buf, size_t *out_len)
{
	*out_buf = NULL;
	*out_len = 0;

	if (input == NULL || len == 0) {
		return true;
	}

	const char *cur = input;
	size_t cur_len = len;
	char *owned = NULL;

	if (has_at_layer(cur, cur_len)) {
		struct cssvar_buf layer_out = { NULL, 0, 0 };
		if (!unwrap_css_layers(cur, cur_len, &layer_out)) {
			free(layer_out.data);
			return false;
		}
		free(owned);
		owned = layer_out.data;
		cur = owned;
		cur_len = layer_out.len;
	}

	collect_root_vars(cur, cur_len);

	if (has_var_call(cur, cur_len)) {
		struct cssvar_buf var_out = { NULL, 0, 0 };
		if (!expand_vars_rec(cur, cur_len, &var_out, 0)) {
			free(owned);
			free(var_out.data);
			return false;
		}
		free(owned);
		owned = var_out.data;
		cur = owned;
		cur_len = var_out.len;
	}

	if (has_calc_call(cur, cur_len)) {
		struct cssvar_buf calc_out = { NULL, 0, 0 };
		if (!simplify_simple_calcs(cur, cur_len, &calc_out)) {
			free(owned);
			free(calc_out.data);
			return false;
		}
		free(owned);
		owned = calc_out.data;
		cur = owned;
		cur_len = calc_out.len;
	}

	if (has_media_range(cur, cur_len)) {
		struct cssvar_buf mr_out = { NULL, 0, 0 };
		if (!rewrite_media_ranges(cur, cur_len, &mr_out)) {
			free(owned);
			free(mr_out.data);
			return false;
		}
		free(owned);
		owned = mr_out.data;
		cur = owned;
		cur_len = mr_out.len;
	}

	if (needs_compat_rewrite(cur, cur_len)) {
		struct cssvar_buf mask_out = { NULL, 0, 0 };
		if (!rewrite_mask_images(cur, cur_len, &mask_out)) {
			free(owned);
			free(mask_out.data);
			return false;
		}
		free(owned);
		owned = mask_out.data;
		cur = owned;
		cur_len = mask_out.len;
	}

	if (needs_selector_l4_rewrite(cur, cur_len)) {
		struct cssvar_buf sel_out = { NULL, 0, 0 };
		if (!rewrite_selectors_l4(cur, cur_len, &sel_out)) {
			free(owned);
			free(sel_out.data);
			return false;
		}
		free(owned);
		owned = sel_out.data;
		cur = owned;
		cur_len = sel_out.len;
	}

	if (owned != NULL) {
		*out_buf = owned;
		*out_len = cur_len;
	}
	return true;
}

bool cssvar_resolve_inline(const char *input, size_t len,
		char **out_buf, size_t *out_len)
{
	*out_buf = NULL;
	*out_len = 0;

	if (input == NULL || len == 0 || !has_var_call(input, len)) {
		return true;
	}

	struct cssvar_buf out = { NULL, 0, 0 };
	if (!expand_vars_rec(input, len, &out, 0)) {
		free(out.data);
		return false;
	}
	*out_buf = out.data;
	*out_len = out.len;
	return true;
}
