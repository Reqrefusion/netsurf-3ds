/*
 * Copyright 2008 Vincent Sanders <vince@simtec.co.uk>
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

#ifndef NETSURF_FB_GUI_H
#define NETSURF_FB_GUI_H

#include <stdint.h>

struct fbtk_widget_s;
struct nsfb_event_s;
struct nsurl;
struct history_entry;

typedef struct fb_cursor_s fb_cursor_t;

#define FB_MAX_BOOKMARKS 64
#define FB_START_SHORTCUTS 4
#define FB_BOOKMARK_FILE "sdmc:/.netsurf/bookmarks.tsv"

/* bounding box */
typedef struct nsfb_bbox_s bbox_t;

struct gui_window {
	struct browser_window *bw;

	struct fbtk_widget_s *window;
	struct fbtk_widget_s *back;
	struct fbtk_widget_s *forward;
	struct fbtk_widget_s *history;
	struct fbtk_widget_s *stop;
	struct fbtk_widget_s *reload;
	struct fbtk_widget_s *close;
	struct fbtk_widget_s *url;
	struct fbtk_widget_s *status;
	struct fbtk_widget_s *throbber;
	struct fbtk_widget_s *hscroll;
	struct fbtk_widget_s *vscroll;
	struct fbtk_widget_s *browser;
	struct fbtk_widget_s *toolbar;
	struct fbtk_widget_s *url_bar;
	struct fbtk_widget_s *url_bar_text;
#ifdef __3DS__
	bool url_pressed;
#endif
	struct fbtk_widget_s *url_bar_favicon;
	struct fbtk_widget_s *page_top;
	struct fbtk_widget_s *bottom_right;

	struct fbtk_widget_s *menu;
	struct fbtk_widget_s *menu_url;
	struct fbtk_widget_s *menu_status;
	struct fbtk_widget_s *menu_find;
	struct fbtk_widget_s *menu_add_label;
	struct fbtk_widget_s *menu_add_icon;
	struct fbtk_widget_s *menu_wrap_icon;
	struct fbtk_widget_s *menu_mobile_icon;
	struct fbtk_widget_s *menu_wrap_label;
	struct fbtk_widget_s *menu_mobile_label;
	struct fbtk_widget_s *menu_wrap_toggle;
	struct fbtk_widget_s *menu_mobile_toggle;
	struct fbtk_widget_s *menu_address_bar;
	struct fbtk_widget_s *menu_actions;
	struct fbtk_widget_s *start_panel;
	bool start_page_shown;
	bool home_list_history;
	struct fbtk_widget_s *new_tab_shortcuts;
	struct fbtk_widget_s *scroll_up;
	struct fbtk_widget_s *scroll_down;
	struct fbtk_widget_s *menu_button;
	struct fbtk_widget_s *zoom_in;
	struct fbtk_widget_s *zoom_out;
	struct fbtk_widget_s *bookmarks_window;
	struct fbtk_widget_s *bookmark_list;
	struct fbtk_widget_s *bookmark_tab;
	struct fbtk_widget_s *history_tab;
	struct fbtk_widget_s *bookmark_status;
	struct fbtk_widget_s *bookmark_action;
	struct fbtk_widget_s *bookmark_fade_layer;
	uint32_t *bookmark_fade_pixels;
	uint64_t bookmark_fade_started;
	unsigned int bookmark_fade_ms;
	bool bookmark_fade_target_ready;
	int start_bookmarks[FB_START_SHORTCUTS];
	int bookmark_scroll;
	int saved_focus;
	int bookmark_grabbed;
	int bookmark_start_x;
	int bookmark_start_y;
	int bookmark_last_y;
	bool bookmark_tracking;
	bool bookmark_moved;
	bool bookmark_reorder;
	bool bookmark_edit_tap;
	bool bookmark_history;
	struct fbtk_widget_s *history_confirmation;
	struct fbtk_widget_s *bookmark_edit_window;
	struct fbtk_widget_s *bookmark_edit_title;
	struct fbtk_widget_s *bookmark_edit_url;
	struct fbtk_widget_s *settings_window;
	struct fbtk_widget_s *settings_list;
	struct fbtk_widget_s *settings_help;
	const char *settings_notice;
	int settings_help_topic;
	int settings_confirmation;
	int settings_scroll;
	int settings_touch_x;
	int settings_touch_y;
	int settings_scroll_start;
	bool settings_drag;
	bool settings_drag_thumb;
	struct fbtk_widget_s *info_window;
	struct fbtk_widget_s *info_title;
	struct fbtk_widget_s *info_url;
	struct fbtk_widget_s *info_security;
	struct fbtk_widget_s *clock;
	struct fbtk_widget_s *connection_label;
	struct fbtk_widget_s *loading_strip;
	struct fbtk_widget_s *signal_bars;
	struct fbtk_widget_s *history_strip;
	struct fbtk_widget_s *minimap;
	struct fbtk_widget_s *security_badge;
	struct fbtk_widget_s *settings_wrap;
	struct fbtk_widget_s *context_panel;
	struct fbtk_widget_s *context_action;
	struct fbtk_widget_s *context_status;
	struct fbtk_widget_s *image_preview;
	struct fbtk_widget_s *find_bar;
	struct fbtk_widget_s *find_field;
	struct fbtk_widget_s *find_status;
	struct fbtk_widget_s *find_prev;
	struct fbtk_widget_s *find_next;
	struct gui_download_window *download;
	struct fbtk_widget_s *download_panel;
	struct fbtk_widget_s *download_name;
	struct fbtk_widget_s *download_status;
	struct fbtk_widget_s *download_cancel;
	struct fbtk_widget_s *tabs_panel;
	struct fbtk_widget_s *tabs_popup;
	struct fbtk_widget_s *tabs_list;
	struct fbtk_widget_s *url_slide;
	uint32_t *url_frames;
	uint32_t *pending_page;
	bool network_error;
	uint64_t url_started;
	bool url_ready;
	struct fbtk_widget_s *tabs_add;
	int tabs_focus;
	int tabs_pressed;
	int tabs_press_x;
	int tabs_press_y;
	bool tabs_pressed_close;
	char *page_video_url;
	int page_video_count;
	struct nsurl *context_image_url;
	struct nsurl *context_link;
	int context_image_x;
	int context_image_y;
	char *context_selection;
	uint64_t last_tap_time;
	int last_tap_x;
	int last_tap_y;
	bool stylus_down;
	uint64_t touch_start;
	bool home_pressed;
	int home_x, home_y;
	bool text_wrap;
	float page_default_scale;
	bool viewport_zoom_locked;
	int layout_width;
	struct hlcache_handle *layout_content;
	uint64_t start_globe_last;
	unsigned int start_globe_phase;
	bool start_globe_animating;
	int zoom_scroll_x;
	int zoom_scroll_y;
	bool zoom_scroll_pending;
	struct fbtk_widget_s *status_indicators;
	int wifi_level;
	bool network_connected;
	int battery_level;
	bool battery_charging;
	struct fbtk_widget_s *search_engine_button;
	bool menu_visible;
	bool toolbar_hidden;
	bool menu_address_mode;
	bool menu_search_selection;
	bool overlay_visible;
	bool link_selected;
#ifdef __3DS__
	bool pad_a_canceled;
	unsigned int page_arrows;
	struct fbtk_widget_s *page_editor;
	struct dom_node *page_edit_node;
#endif
	int link_index;
	int link_x;
	int link_y;
	int link_w;
	int link_h;

	int throbber_index;

	struct gui_window *next;
	struct gui_window *prev;
};


extern struct gui_window *window_list;

#ifdef __3DS__
struct nsfb_s;
struct nsfb_bbox_s;
bool gui_3ds_handle_control(const struct nsfb_event_s *event);
void gui_3ds_cancel_address_input(void);
void gui_3ds_url_guide(struct fbtk_widget_s *widget);
void gui_3ds_keyboard_motion(bool language, bool opening);
void gui_3ds_key_sound(bool cancel);
bool gui_3ds_toolbar_touch(struct fbtk_widget_s *target, bool down);
void fb_3ds_draw_label(struct nsfb_s *surface, const struct nsfb_bbox_s *visible,
		int x0, int y0, int x1, int y1, int size,
		uint32_t ink, const char *label, bool centered);
#endif

void gui_resize(struct fbtk_widget_s *root, int width, int height);

#endif /* NETSURF_FB_GUI_H */

/*
 * Local Variables:
 * c-basic-offset:8
 * End:
 */
