/*
 * Copyright 2026 NetSurf 3DS port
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
 * NintendoWare layout (BFLYT) reader and fbtk mapping.
 *
 * This is the first stage of the original 3DS browser layout engine:
 * the equivalents of LayoutResource::load (0x223CFA), Layout::create
 * (0x25B3B0), PaneHelper (name lookup) and the AnimatorSet skeleton.
 *
 * A BFLYT file is parsed into a flat pane array with parent/child/sibling
 * links.  The pane tree is then mapped onto fbtk widgets: PICT panes become
 * owned/drawn boxes, TEXT panes become text widgets, WINDOW panes become
 * container windows, and PAN/BOUND/PART panes are grouping nodes.
 *
 * Animations (BFLAN) are only *read* at this stage: lyt_flan_read_info()
 * extracts the animation name and target count, and lyt_animator_set is a
 * model of the original AnimatorSet (insert/at/setCurrent).  Nothing is
 * played yet.
 */

#ifndef NETSURF_FB_LYT_H
#define NETSURF_FB_LYT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** Maximum panes kept for one layout. The largest original layout
 * (Kbd/Swkbd Keytop_50on) has 251 panes. */
#define LYT_MAX_PANES 320
#define LYT_MAX_MATERIALS 128
#define LYT_MAX_TEXTURES 128
#define LYT_MAX_FONTS 32
#define LYT_MAX_GROUPS 64
#define LYT_MAX_GROUP_MEMBERS 32
#define LYT_MAX_DEPTH 64
#define LYT_NAME_LEN 40
#define LYT_TEXT_LEN 96
#define LYT_MAX_ANIMATORS 32

/** Pane kinds found in the original layouts. */
enum lyt_pane_type {
	LYT_PANE_PAN = 0, /**< pan1: plain grouping pane */
	LYT_PANE_PICT,    /**< pic1: picture (material + vertex colours) */
	LYT_PANE_TEXT,    /**< txt1: text box */
	LYT_PANE_WINDOW,  /**< wnd1: window frame (nine-slice) */
	LYT_PANE_BOUND,   /**< bnd1: touch bound */
	LYT_PANE_PART,    /**< prt1: reference to another layout */
	LYT_PANE_USER,    /**< usd1: user data pane */
	LYT_PANE_UNKNOWN
};

/** Anchor bits decoded from the pane origin nibble.
 *
 * The exact meaning of the origin field is not documented in the
 * original code.  This is an empirical model that reproduces the
 * measured TopBar URL row (see work/agents/layout-engine.md):
 *   X: bit1 -> right edge, bit0 -> left edge, otherwise the centre.
 *   Y: bit2 -> top edge, bit1 -> middle, otherwise bottom.
 */
enum lyt_x_anchor {
	LYT_X_CENTER = 0,
	LYT_X_LEFT,
	LYT_X_RIGHT
};

enum lyt_y_anchor {
	LYT_Y_BOTTOM = 0,
	LYT_Y_MIDDLE,
	LYT_Y_TOP
};

/** Straight RGBA colour as stored in BFLYT. */
struct lyt_colour {
	uint8_t r;
	uint8_t g;
	uint8_t b;
	uint8_t a;
};

struct lyt_texture_ref {
	uint16_t texture;
	uint8_t wrap_s;
	uint8_t wrap_t;
};

/** Material: name, colours and first texture stage. */
struct lyt_material {
	char name[LYT_NAME_LEN];
	struct lyt_colour foreground;
	struct lyt_colour background;
	uint32_t flags;
	int texture_count;
	struct lyt_texture_ref textures[4];
};

/** One pane of the layout. */
struct lyt_pane {
	enum lyt_pane_type type;
	char name[LYT_NAME_LEN];
	bool visible;
	bool transmit_alpha;
	uint8_t origin;
	uint8_t alpha;
	int group; /**< grp1 index or -1 */

	float x, y, z;
	float rot[3];
	float scale[2];
	float width, height;

	int parent;
	int first_child;
	int next_sibling;

	int material;
	struct lyt_colour vertex_colour[4];

	/* txt1 */
	char text[LYT_TEXT_LEN];
	uint16_t text_length;
	uint16_t text_restricted;
	uint16_t font_index;
	uint8_t text_align;
	uint8_t line_align;
	uint8_t text_flags;
	struct lyt_colour font_top;
	struct lyt_colour font_bottom;
	float font_size[2];
	float char_spacing;
	float line_spacing;

	/* wnd1 */
	uint8_t frame_count;
};

/** Selection group (grp1): named set of member panes. */
struct lyt_group {
	char name[LYT_NAME_LEN];
	int member_count;
	int members[LYT_MAX_GROUP_MEMBERS];
};

/** A parsed layout. */
struct lyt_layout {
	char name[64];
	uint32_t version;
	float width;
	float height;
	uint8_t draw_from_center;

	int pane_count;
	int material_count;
	int texture_count;
	int font_count;
	int group_count;
	int root; /**< first top level pane or -1 */

	struct lyt_pane panes[LYT_MAX_PANES];
	struct lyt_material materials[LYT_MAX_MATERIALS];
	char textures[LYT_MAX_TEXTURES][LYT_NAME_LEN];
	char fonts[LYT_MAX_FONTS][LYT_NAME_LEN];
	struct lyt_group groups[LYT_MAX_GROUPS];
};

/** Integer rectangle in screen pixels. */
struct lyt_rect {
	int x;
	int y;
	int width;
	int height;
};

/* ------------------------------------------------------------------ */
/* Parsing                                                            */
/* ------------------------------------------------------------------ */

/**
 * Parse a BFLYT image from memory.
 *
 * Tolerates layouts without a RootPane, layouts with more than one top
 * level pane, and unknown sections.  Returns false only when the file is
 * not a FLYT image at all.
 */
bool lyt_parse(struct lyt_layout *layout, const uint8_t *data, size_t length);

/** Parse a BFLYT file from disk. */
bool lyt_load_file(struct lyt_layout *layout, const char *path);

/* ------------------------------------------------------------------ */
/* Queries (the PaneHelper equivalent)                                 */
/* ------------------------------------------------------------------ */

/** Find a pane by name; returns the pane index or -1. */
int lyt_find_pane(const struct lyt_layout *layout, const char *name);

/** Find a group by name; returns the group index or -1. */
int lyt_find_group(const struct lyt_layout *layout, const char *name);

/** Material of a pane, or NULL. */
const struct lyt_material *lyt_pane_material(const struct lyt_layout *layout,
		int pane);

/** Texture name used by a material, or NULL. */
const char *lyt_material_texture(const struct lyt_layout *layout,
		const struct lyt_material *material);

/** Anchor model for an origin nibble. */
void lyt_pane_anchor(uint8_t origin, enum lyt_x_anchor *xa,
		enum lyt_y_anchor *ya);

/**
 * Compute the pane rectangle in layout pixels.
 *
 * For sub-panes of a sheet (for example the TopBar URL row) pass the
 * height of the visible sheet as \a surface_height; panes anchored to the
 * bottom are measured from its bottom edge.
 */
struct lyt_rect lyt_pane_rect(const struct lyt_layout *layout, int pane,
		int surface_height);

/** Demo fill colour of a pane (material colour, alpha flattened). */
uint32_t lyt_pane_fill(const struct lyt_layout *layout, int pane);

/* ------------------------------------------------------------------ */
/* Animations: read only, no playback                                  */
/* ------------------------------------------------------------------ */

struct lyt_anim_info {
	char name[LYT_NAME_LEN];
	int group_count;
	int target_count;
};

/**
 * Read the metadata of a BFLAN animation.
 *
 * Only the pat1 (animation name and groups) and pai1 (target entries)
 * headers are read.  Nothing is applied to a layout.
 */
bool lyt_flan_read_info(const uint8_t *data, size_t length,
		struct lyt_anim_info *info);

/** AnimatorSet model: an ordered set of animation names.
 *
 * Mirrors AnimatorSet::insert (0x259C90), AnimatorSet::at (0x25A33A) and
 * AnimatorSet::setCurrent (0x259D6C).  Binding an AnimHandle to a pane is
 * the next stage; the names are kept here so BFLAN playback can be added
 * without changing the layout reader.
 */
struct lyt_animator_set {
	int count;
	int current;
	char names[LYT_MAX_ANIMATORS][LYT_NAME_LEN];
};

void lyt_animator_set_init(struct lyt_animator_set *set);
int lyt_animator_set_insert(struct lyt_animator_set *set, const char *name);
bool lyt_animator_set_set_current(struct lyt_animator_set *set, int index);
const char *lyt_animator_set_at(const struct lyt_animator_set *set, int index);

/* ------------------------------------------------------------------ */
/* fbtk mapping                                                       */
/* ------------------------------------------------------------------ */

struct fbtk_widget_s;

/** Widgets created for one layout, indexed by pane. */
struct lyt_widget_map {
	struct fbtk_widget_s *root;
	struct fbtk_widget_s *pane_widget[LYT_MAX_PANES];
};

/**
 * Build fbtk widgets for a layout.
 *
 * PICT -> owned widget drawing its box, TEXT -> text widget,
 * WINDOW -> container window.  PAN/BOUND/PART panes are grouping nodes
 * (no widget of their own) except BOUND, which becomes a transparent
 * touch target.
 *
 * @param layout parsed layout
 * @param parent fbtk parent widget
 * @param x horizontal offset of the layout origin in the parent
 * @param y vertical offset of the layout origin in the parent
 * @param surface_height height of the sheet the layout is placed on
 * @param map updated with the created widgets
 */
bool lyt_build_fbtk(const struct lyt_layout *layout, struct fbtk_widget_s *parent,
		int x, int y, int surface_height, struct lyt_widget_map *map);

/** Widget created for a named pane, or NULL. */
struct fbtk_widget_s *lyt_find_widget(const struct lyt_layout *layout,
		const struct lyt_widget_map *map, const char *pane_name);

/* ------------------------------------------------------------------ */
/* Built-in layouts for the stage 1 demonstration                     */
/* ------------------------------------------------------------------ */

enum lyt_builtin {
	LYT_BUILTIN_TOPBAR = 0, /**< TopBar.bflyt (27 panes) */
	LYT_BUILTIN_CONFIG,     /**< Config.bflyt (16 panes) */
	LYT_BUILTIN_TOPBAR_ANIM,/**< TopBar_Invalid.bflan */
	LYT_BUILTIN_COUNT
};

/** Raw bytes of an embedded original resource. */
const uint8_t *lyt_builtin_data(enum lyt_builtin id, size_t *length);

#endif
