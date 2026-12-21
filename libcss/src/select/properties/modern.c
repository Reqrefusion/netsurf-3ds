/* MIT licensed, part of LibCSS. Reuse the one-string bytecode format
 * without URL resolution. The bit distinguishes initial from inherit. */
#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "select/properties/properties.h"
#include "select/properties/helpers.h"
#include "select/computed.h"

#define TOKEN_BIT(i) (UINT64_C(1) << ((i) % 64))

static css_error put_tokens(css_computed_style *style, unsigned i,
		bool specified, lwc_string *s)
{
	uint64_t bit = TOKEN_BIT(i);
	lwc_string *old = style->i.tokens[i];
	style->i.tokens[i] = s ? lwc_string_ref(s) : NULL;
	if (specified) style->i.token_set[i / 64] |= bit;
	else style->i.token_set[i / 64] &= ~bit;
	lwc_string_unref(old);
	return CSS_OK;
}

#define TOKEN_PROPERTY(name, code) \
static css_error store_##name(css_computed_style *s, uint8_t type, lwc_string *v) \
{ return put_tokens(s, code - CSS_PROP_BACKGROUND_SIZE, type != 0, v); } \
css_error css__cascade_##name(uint32_t opv, css_style *s, css_select_state *state) \
{ return css__cascade_uri_none(opv, s, state, store_##name); } \
css_error css__set_##name##_from_hint(const css_hint *hint, css_computed_style *s) \
{ (void)hint; return store_##name(s, 1, NULL); } \
css_error css__initial_##name(css_select_state *state) \
{ return store_##name(state->computed, 1, NULL); } \
css_error css__copy_##name(const css_computed_style *a, css_computed_style *b) \
{ \
	unsigned i = code - CSS_PROP_BACKGROUND_SIZE; \
	return put_tokens(b, i, (a->i.token_set[i / 64] & (TOKEN_BIT(i))) != 0, a->i.tokens[i]); \
} \
css_error css__compose_##name(const css_computed_style *parent, \
		const css_computed_style *child, css_computed_style *out) \
{ \
	unsigned i = code - CSS_PROP_BACKGROUND_SIZE; \
	return css__copy_##name((child->i.token_set[i / 64] & TOKEN_BIT(i)) ? child : parent, out); \
}

TOKEN_PROPERTY(background_size, CSS_PROP_BACKGROUND_SIZE)
TOKEN_PROPERTY(transform, CSS_PROP_TRANSFORM)
TOKEN_PROPERTY(transform_origin, CSS_PROP_TRANSFORM_ORIGIN)
TOKEN_PROPERTY(box_shadow, CSS_PROP_BOX_SHADOW)
TOKEN_PROPERTY(text_shadow, CSS_PROP_TEXT_SHADOW)
TOKEN_PROPERTY(transition, CSS_PROP_TRANSITION)
TOKEN_PROPERTY(transition_property, CSS_PROP_TRANSITION_PROPERTY)
TOKEN_PROPERTY(transition_duration, CSS_PROP_TRANSITION_DURATION)
TOKEN_PROPERTY(transition_delay, CSS_PROP_TRANSITION_DELAY)
TOKEN_PROPERTY(transition_timing_function, CSS_PROP_TRANSITION_TIMING_FUNCTION)
TOKEN_PROPERTY(pointer_events, CSS_PROP_POINTER_EVENTS)
TOKEN_PROPERTY(user_select, CSS_PROP_USER_SELECT)
TOKEN_PROPERTY(background_clip, CSS_PROP_BACKGROUND_CLIP)
TOKEN_PROPERTY(object_fit, CSS_PROP_OBJECT_FIT)
TOKEN_PROPERTY(object_position, CSS_PROP_OBJECT_POSITION)
TOKEN_PROPERTY(text_overflow, CSS_PROP_TEXT_OVERFLOW)
TOKEN_PROPERTY(word_break, CSS_PROP_WORD_BREAK)
TOKEN_PROPERTY(overflow_wrap, CSS_PROP_OVERFLOW_WRAP)
TOKEN_PROPERTY(aspect_ratio, CSS_PROP_ASPECT_RATIO)
TOKEN_PROPERTY(filter, CSS_PROP_FILTER)
TOKEN_PROPERTY(grid_template_columns, CSS_PROP_GRID_TEMPLATE_COLUMNS)
TOKEN_PROPERTY(grid_template_rows, CSS_PROP_GRID_TEMPLATE_ROWS)
TOKEN_PROPERTY(grid_column, CSS_PROP_GRID_COLUMN)
TOKEN_PROPERTY(grid_row, CSS_PROP_GRID_ROW)
TOKEN_PROPERTY(grid_auto_flow, CSS_PROP_GRID_AUTO_FLOW)
TOKEN_PROPERTY(grid_auto_rows, CSS_PROP_GRID_AUTO_ROWS)
TOKEN_PROPERTY(animation, CSS_PROP_ANIMATION)
TOKEN_PROPERTY(animation_name, CSS_PROP_ANIMATION_NAME)
TOKEN_PROPERTY(animation_duration, CSS_PROP_ANIMATION_DURATION)
TOKEN_PROPERTY(animation_delay, CSS_PROP_ANIMATION_DELAY)
TOKEN_PROPERTY(animation_timing_function, CSS_PROP_ANIMATION_TIMING_FUNCTION)
TOKEN_PROPERTY(animation_iteration_count, CSS_PROP_ANIMATION_ITERATION_COUNT)
TOKEN_PROPERTY(animation_direction, CSS_PROP_ANIMATION_DIRECTION)
TOKEN_PROPERTY(animation_fill_mode, CSS_PROP_ANIMATION_FILL_MODE)
TOKEN_PROPERTY(animation_play_state, CSS_PROP_ANIMATION_PLAY_STATE)
TOKEN_PROPERTY(touch_action, CSS_PROP_TOUCH_ACTION)
TOKEN_PROPERTY(appearance, CSS_PROP_APPEARANCE)
TOKEN_PROPERTY(will_change, CSS_PROP_WILL_CHANGE)
TOKEN_PROPERTY(clip_path, CSS_PROP_CLIP_PATH)
TOKEN_PROPERTY(fill, CSS_PROP_FILL)
TOKEN_PROPERTY(stroke, CSS_PROP_STROKE)
TOKEN_PROPERTY(stroke_width, CSS_PROP_STROKE_WIDTH)
TOKEN_PROPERTY(border_top_left_radius, CSS_PROP_BORDER_TOP_LEFT_RADIUS)
TOKEN_PROPERTY(border_top_right_radius, CSS_PROP_BORDER_TOP_RIGHT_RADIUS)
TOKEN_PROPERTY(border_bottom_right_radius, CSS_PROP_BORDER_BOTTOM_RIGHT_RADIUS)
TOKEN_PROPERTY(border_bottom_left_radius, CSS_PROP_BORDER_BOTTOM_LEFT_RADIUS)
TOKEN_PROPERTY(outline_offset, CSS_PROP_OUTLINE_OFFSET)
TOKEN_PROPERTY(scrollbar_width, CSS_PROP_SCROLLBAR_WIDTH)
TOKEN_PROPERTY(background_origin, CSS_PROP_BACKGROUND_ORIGIN)
TOKEN_PROPERTY(grid_area, CSS_PROP_GRID_AREA)
TOKEN_PROPERTY(backdrop_filter, CSS_PROP_BACKDROP_FILTER)
TOKEN_PROPERTY(text_rendering, CSS_PROP_TEXT_RENDERING)
TOKEN_PROPERTY(transform_style, CSS_PROP_TRANSFORM_STYLE)
TOKEN_PROPERTY(perspective, CSS_PROP_PERSPECTIVE)
TOKEN_PROPERTY(font_stretch, CSS_PROP_FONT_STRETCH)
TOKEN_PROPERTY(font_feature_settings, CSS_PROP_FONT_FEATURE_SETTINGS)
TOKEN_PROPERTY(font_variation_settings, CSS_PROP_FONT_VARIATION_SETTINGS)
TOKEN_PROPERTY(zoom, CSS_PROP_ZOOM)
TOKEN_PROPERTY(text_wrap, CSS_PROP_TEXT_WRAP)
TOKEN_PROPERTY(color_scheme, CSS_PROP_COLOR_SCHEME)
TOKEN_PROPERTY(justify_self, CSS_PROP_JUSTIFY_SELF)
TOKEN_PROPERTY(contain, CSS_PROP_CONTAIN)
TOKEN_PROPERTY(backface_visibility, CSS_PROP_BACKFACE_VISIBILITY)
TOKEN_PROPERTY(isolation, CSS_PROP_ISOLATION)
TOKEN_PROPERTY(resize, CSS_PROP_RESIZE)
TOKEN_PROPERTY(translate, CSS_PROP_TRANSLATE)
TOKEN_PROPERTY(rotate, CSS_PROP_ROTATE)
TOKEN_PROPERTY(scale, CSS_PROP_SCALE)
TOKEN_PROPERTY(scroll_behavior, CSS_PROP_SCROLL_BEHAVIOR)
TOKEN_PROPERTY(text_underline_offset, CSS_PROP_TEXT_UNDERLINE_OFFSET)
TOKEN_PROPERTY(text_decoration_color, CSS_PROP_TEXT_DECORATION_COLOR)
TOKEN_PROPERTY(text_decoration_style, CSS_PROP_TEXT_DECORATION_STYLE)
TOKEN_PROPERTY(text_decoration_thickness, CSS_PROP_TEXT_DECORATION_THICKNESS)
TOKEN_PROPERTY(grid_template_areas, CSS_PROP_GRID_TEMPLATE_AREAS)
TOKEN_PROPERTY(justify_items, CSS_PROP_JUSTIFY_ITEMS)
TOKEN_PROPERTY(mask_image, CSS_PROP_MASK_IMAGE)
