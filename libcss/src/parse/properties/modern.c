/* MIT licensed, part of LibCSS. Store balanced declaration values in the
 * stylesheet string table. The consumer interprets the individual grammar. */
#include <string.h>
#include "bytecode/opcodes.h"
#include "parse/properties/properties.h"
#include "parse/properties/utils.h"

/* Single-line fallback for engines without multi-line fragmentation.
 * Leave other clamp counts alone, including unresolved variables. */
css_error css__parse_single_line_clamp(css_language *c,
		const parserutils_vector *v, int32_t *ctx, css_style *result)
{
	int32_t pos = *ctx;
	const css_token *t = parserutils_vector_iterate(v, &pos);
	(void)c;
	if (!t || t->type != CSS_TOKEN_NUMBER || !t->idata ||
	    lwc_string_length(t->idata) != 1 || *lwc_string_data(t->idata) != '1')
		return CSS_INVALID;
	*ctx = pos;
	return css__stylesheet_style_appendOPV(result, CSS_PROP_WHITE_SPACE,
			0, WHITE_SPACE_NOWRAP);
}

static css_error parse_tokens(css_language *c, const parserutils_vector *v,
		int32_t *ctx, css_style *result, opcode_t prop)
{
	int32_t pos = *ctx;
	char value[2048];
	size_t used = 0;
	int depth = 0;
	const css_token *t;
	bool space = false;
	while ((t = parserutils_vector_iterate(v, &pos)) != NULL) {
		if (t->type == CSS_TOKEN_S || t->type == CSS_TOKEN_COMMENT) {
			space = used != 0;
			continue;
		}
		if (!t->idata || t->type == CSS_TOKEN_URI ||
		    t->type == CSS_TOKEN_INVALID_STRING ||
		    (t->type == CSS_TOKEN_STRING && prop != CSS_PROP_FONT_FEATURE_SETTINGS &&
		     prop != CSS_PROP_FONT_VARIATION_SETTINGS && prop != CSS_PROP_GRID_TEMPLATE_AREAS))
			return CSS_INVALID;
		const char *p = lwc_string_data(t->idata);
		size_t n = lwc_string_length(t->idata);
		if (t->type == CSS_TOKEN_CHAR && n == 1) {
			if (!depth && *p == '!') { pos--; break; }
			if (*p == '(') depth++;
			if (*p == ')' && --depth < 0) return CSS_INVALID;
			if (*p == ';' || *p == '{' || *p == '}') return CSS_INVALID;
		}
		if (t->type == CSS_TOKEN_FUNCTION) depth++;
		if (!used && t->type == CSS_TOKEN_IDENT) {
			bool equal = false;
#define GLOBAL(keyword, fn) \
	if (lwc_string_caseless_isequal(t->idata, c->strings[keyword], \
			&equal) == lwc_error_ok && equal) { \
		*ctx = pos; return css_stylesheet_style_##fn(result, prop); \
	}
			GLOBAL(INHERIT, inherit)
			GLOBAL(INITIAL, initial)
			GLOBAL(REVERT, revert)
			GLOBAL(UNSET, unset)
#undef GLOBAL
		}
		if (n > sizeof(value) - used || sizeof(value) - used - n < 3 ||
		    memchr(p, 0, n)) return CSS_INVALID;
		if (space) value[used++] = ' ';
		space = false;
		if (t->type == CSS_TOKEN_STRING) {
			if ((n != 4 && prop != CSS_PROP_GRID_TEMPLATE_AREAS) || memchr(p, '"', n)) return CSS_INVALID;
			value[used++] = '"';
		}
		if (t->type == CSS_TOKEN_HASH) value[used++] = '#';
		memcpy(value + used, p, n);
		used += n;
		if (t->type == CSS_TOKEN_STRING) value[used++] = '"';
		if (t->type == CSS_TOKEN_FUNCTION) value[used++] = '(';
		if (t->type == CSS_TOKEN_PERCENTAGE) value[used++] = '%';
	}
	if (!used || depth) return CSS_INVALID;
	lwc_string *s;
	uint32_t id;
	if (lwc_intern_string(value, used, &s) != lwc_error_ok) return CSS_NOMEM;
	css_error err = css__stylesheet_string_add(c->sheet, s, &id);
	if (err == CSS_OK)
		err = css__stylesheet_style_appendOPV(result, prop, 0, BACKGROUND_IMAGE_URI);
	if (err == CSS_OK) err = css__stylesheet_style_append(result, id);
	if (err == CSS_OK) *ctx = pos;
	return err;
}

#define TOKEN_PARSER(name, code) \
css_error css__parse_##name(css_language *c, const parserutils_vector *v, \
		int32_t *ctx, css_style *result) \
{ return parse_tokens(c, v, ctx, result, code); }

TOKEN_PARSER(background_dimensions, CSS_PROP_BACKGROUND_SIZE)
TOKEN_PARSER(transform, CSS_PROP_TRANSFORM)
TOKEN_PARSER(transform_origin, CSS_PROP_TRANSFORM_ORIGIN)
TOKEN_PARSER(box_shadow, CSS_PROP_BOX_SHADOW)
TOKEN_PARSER(text_shadow, CSS_PROP_TEXT_SHADOW)
TOKEN_PARSER(transition, CSS_PROP_TRANSITION)
TOKEN_PARSER(transition_property, CSS_PROP_TRANSITION_PROPERTY)
TOKEN_PARSER(transition_duration, CSS_PROP_TRANSITION_DURATION)
TOKEN_PARSER(transition_delay, CSS_PROP_TRANSITION_DELAY)
TOKEN_PARSER(transition_timing_function, CSS_PROP_TRANSITION_TIMING_FUNCTION)
TOKEN_PARSER(pointer_events, CSS_PROP_POINTER_EVENTS)
TOKEN_PARSER(user_select, CSS_PROP_USER_SELECT)
TOKEN_PARSER(background_clip, CSS_PROP_BACKGROUND_CLIP)
TOKEN_PARSER(object_fit, CSS_PROP_OBJECT_FIT)
TOKEN_PARSER(object_position, CSS_PROP_OBJECT_POSITION)
TOKEN_PARSER(text_overflow, CSS_PROP_TEXT_OVERFLOW)
TOKEN_PARSER(word_break, CSS_PROP_WORD_BREAK)
TOKEN_PARSER(overflow_wrap, CSS_PROP_OVERFLOW_WRAP)
TOKEN_PARSER(aspect_ratio, CSS_PROP_ASPECT_RATIO)
TOKEN_PARSER(filter, CSS_PROP_FILTER)
TOKEN_PARSER(grid_template_columns, CSS_PROP_GRID_TEMPLATE_COLUMNS)
TOKEN_PARSER(grid_template_rows, CSS_PROP_GRID_TEMPLATE_ROWS)
TOKEN_PARSER(grid_column, CSS_PROP_GRID_COLUMN)
TOKEN_PARSER(grid_row, CSS_PROP_GRID_ROW)
TOKEN_PARSER(grid_auto_flow, CSS_PROP_GRID_AUTO_FLOW)
TOKEN_PARSER(grid_auto_rows, CSS_PROP_GRID_AUTO_ROWS)
TOKEN_PARSER(animation, CSS_PROP_ANIMATION)
TOKEN_PARSER(animation_name, CSS_PROP_ANIMATION_NAME)
TOKEN_PARSER(animation_duration, CSS_PROP_ANIMATION_DURATION)
TOKEN_PARSER(animation_delay, CSS_PROP_ANIMATION_DELAY)
TOKEN_PARSER(animation_timing_function, CSS_PROP_ANIMATION_TIMING_FUNCTION)
TOKEN_PARSER(animation_iteration_count, CSS_PROP_ANIMATION_ITERATION_COUNT)
TOKEN_PARSER(animation_direction, CSS_PROP_ANIMATION_DIRECTION)
TOKEN_PARSER(animation_fill_mode, CSS_PROP_ANIMATION_FILL_MODE)
TOKEN_PARSER(animation_play_state, CSS_PROP_ANIMATION_PLAY_STATE)
TOKEN_PARSER(touch_action, CSS_PROP_TOUCH_ACTION)
TOKEN_PARSER(appearance, CSS_PROP_APPEARANCE)
TOKEN_PARSER(will_change, CSS_PROP_WILL_CHANGE)
TOKEN_PARSER(clip_path, CSS_PROP_CLIP_PATH)
TOKEN_PARSER(fill, CSS_PROP_FILL)
TOKEN_PARSER(stroke, CSS_PROP_STROKE)
TOKEN_PARSER(stroke_width, CSS_PROP_STROKE_WIDTH)
TOKEN_PARSER(border_top_left_radius, CSS_PROP_BORDER_TOP_LEFT_RADIUS)
TOKEN_PARSER(border_top_right_radius, CSS_PROP_BORDER_TOP_RIGHT_RADIUS)
TOKEN_PARSER(border_bottom_right_radius, CSS_PROP_BORDER_BOTTOM_RIGHT_RADIUS)
TOKEN_PARSER(border_bottom_left_radius, CSS_PROP_BORDER_BOTTOM_LEFT_RADIUS)
TOKEN_PARSER(outline_offset, CSS_PROP_OUTLINE_OFFSET)
TOKEN_PARSER(scrollbar_width, CSS_PROP_SCROLLBAR_WIDTH)
TOKEN_PARSER(background_origin, CSS_PROP_BACKGROUND_ORIGIN)
TOKEN_PARSER(grid_area, CSS_PROP_GRID_AREA)
TOKEN_PARSER(backdrop_filter, CSS_PROP_BACKDROP_FILTER)
TOKEN_PARSER(text_rendering, CSS_PROP_TEXT_RENDERING)
TOKEN_PARSER(transform_style, CSS_PROP_TRANSFORM_STYLE)
TOKEN_PARSER(perspective, CSS_PROP_PERSPECTIVE)
TOKEN_PARSER(font_stretch, CSS_PROP_FONT_STRETCH)
TOKEN_PARSER(font_feature_settings, CSS_PROP_FONT_FEATURE_SETTINGS)
TOKEN_PARSER(font_variation_settings, CSS_PROP_FONT_VARIATION_SETTINGS)
TOKEN_PARSER(zoom, CSS_PROP_ZOOM)
TOKEN_PARSER(text_wrap, CSS_PROP_TEXT_WRAP)
TOKEN_PARSER(color_scheme, CSS_PROP_COLOR_SCHEME)
TOKEN_PARSER(justify_self, CSS_PROP_JUSTIFY_SELF)
TOKEN_PARSER(contain, CSS_PROP_CONTAIN)
TOKEN_PARSER(backface_visibility, CSS_PROP_BACKFACE_VISIBILITY)
TOKEN_PARSER(isolation, CSS_PROP_ISOLATION)
TOKEN_PARSER(resize, CSS_PROP_RESIZE)
TOKEN_PARSER(translate, CSS_PROP_TRANSLATE)
TOKEN_PARSER(rotate, CSS_PROP_ROTATE)
TOKEN_PARSER(scale, CSS_PROP_SCALE)
TOKEN_PARSER(scroll_behavior, CSS_PROP_SCROLL_BEHAVIOR)
TOKEN_PARSER(text_underline_offset, CSS_PROP_TEXT_UNDERLINE_OFFSET)
TOKEN_PARSER(text_decoration_color, CSS_PROP_TEXT_DECORATION_COLOR)
TOKEN_PARSER(text_decoration_style, CSS_PROP_TEXT_DECORATION_STYLE)
TOKEN_PARSER(text_decoration_thickness, CSS_PROP_TEXT_DECORATION_THICKNESS)
TOKEN_PARSER(grid_template_areas, CSS_PROP_GRID_TEMPLATE_AREAS)
TOKEN_PARSER(justify_items, CSS_PROP_JUSTIFY_ITEMS)

