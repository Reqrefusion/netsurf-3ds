/*
 * Full-screen video player overlay for the NetSurf framebuffer frontend.
 *
 * The decoder itself lives in video_module.c and is UI-agnostic. This file
 * only builds the overlay: top-screen picture, bottom-screen transport, and
 * the button routing. It deliberately uses the existing fbtk tree so the
 * rest of NetSurf keeps working.
 *
 * Remote URLs are downloaded to the SD card with libcurl first (the bundled
 * FFmpeg has no TLS support), then played from the cache file.
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdarg.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <limits.h>
#include <math.h>
#include <sys/stat.h>

#include <curl/curl.h>

#include <libnsfb.h>
#include <libnsfb_plot.h>

#include "utils/errors.h"
#include "framebuffer/gui.h"
#include "framebuffer/fbtk.h"
#include "framebuffer/fbtk/widget.h"
#include "framebuffer/framebuffer.h"
#include "framebuffer/schedule.h"
#include "framebuffer/theme_3ds.h"
#include "video_module.h"
#include "video_player.h"

#define VP_W 400
#define VP_H 480
#define VP_TOP_H 240
#define VP_BOT_X 40
#define VP_BOT_W 320
#define VP_BOT_Y 240
#define VP_BOT_H 240

#define VP_BG 0xFF101010
#define VP_AUDIO_BG_TOP 0xFF362D26
#define VP_AUDIO_BG_BOT 0xFF201A16
#define VP_CHROME_TOP 0xFFF4F3F2
#define VP_CHROME_BOT 0xFFD9D6D2
#define VP_CHROME_EDGE 0xFFABA49D
#define VP_CHROME_RULE 0xFFC4BBB4
#define VP_PANEL 0xFFE8E8E8
#define VP_CARD 0xFFF5F5F5
#define VP_CARD_EDGE 0xFF939393
#define VP_CARD_SHADOW 0xFFBABABA
#define VP_BTN_TOP 0xFFFAF9F8
#define VP_BTN_BOT 0xFFE2DED9
#define VP_ACCENT 0xFFAB7527
#define VP_ACCENT_TOP 0xFFC48E3F
#define VP_ACCENT_BOT 0xFF8C5A1C
#define VP_ACCENT_RIM 0xFF7A4D16
#define VP_TEXT 0xFF322821
#define VP_MUTED 0xFF73665A
#define VP_TRACK 0xFFD9D4CF
#define VP_TRACK_RIM 0xFFB8B0A8
#define VP_WHITE 0xFFFFFFFF
#define VP_HEADER_H 34
#define VP_FOOTER_H 28
#define VP_FOOTER_Y (VP_BOT_H - VP_FOOTER_H)

#define VP_CACHE_DIR "sdmc:/3ds/video"
#define VP_CACHE_PREFIX "sdmc:/3ds/video/.netsurf-cache"
#define VP_LOG_PATH "sdmc:/3ds/video/video.log"

static void
vp_ensure_cache_dir(void)
{
    static bool dir_ready;

    if (dir_ready)
        return;
    mkdir("sdmc:/3ds", 0777);
    mkdir(VP_CACHE_DIR, 0777);
    dir_ready = true;
}

static struct gui_window *v_gw;
static VideoModule *v_vm;
static fbtk_widget_t *v_root;
static fbtk_widget_t *v_window;
static fbtk_widget_t *v_view;
static fbtk_widget_t *v_status;
static fbtk_widget_t *v_time;
static fbtk_widget_t *v_play;
static fbtk_widget_t *v_progress;
static fbtk_widget_t *v_title;
static fbtk_widget_t *v_hint;
static fbtk_widget_t *v_btn_back;
static fbtk_widget_t *v_btn_fwd;
static fbtk_widget_t *v_btn_close;
static fbtk_widget_t *v_btn_voldn;
static fbtk_widget_t *v_btn_volup;
static fbtk_widget_t *v_vol_label;
static fbtk_widget_t *v_vol_bar;
static fbtk_widget_t *v_btn_footer_back;
static double v_progress_frac;
static double v_seek_preview;
static bool v_seek_drag;
static bool v_controls_visible;
static int v_vol_pct_shown = -1;
static bool v_active;
static bool v_cache_used;
static char v_cache_path[64];
static char v_error[192];

enum {
    VP_ICON_CLOSE,
    VP_ICON_PLAYPAUSE,
    VP_ICON_BACK10,
    VP_ICON_FWD10,
    VP_ICON_VOLDN,
    VP_ICON_VOLUP,
    VP_ICON_FOOTER_BACK
};

struct vp_icon_btn {
    int kind;
};

static struct vp_icon_btn v_icon_close = { VP_ICON_CLOSE };
static struct vp_icon_btn v_icon_play = { VP_ICON_PLAYPAUSE };
static struct vp_icon_btn v_icon_back = { VP_ICON_BACK10 };
static struct vp_icon_btn v_icon_fwd = { VP_ICON_FWD10 };
static struct vp_icon_btn v_icon_voldn = { VP_ICON_VOLDN };
static struct vp_icon_btn v_icon_volup = { VP_ICON_VOLUP };
static struct vp_icon_btn v_icon_footer_back = { VP_ICON_FOOTER_BACK };

/* Remote download state. */
static bool v_loading;
static CURLM *v_multi;
static CURL *v_easy;
static FILE *v_dl_file;
static size_t v_dl_bytes;
static int v_dl_pct;
static char v_dl_path[64];
static nsfb_colour_t v_pixels[VP_W * VP_TOP_H];

static char v_time_shown[64];
static char v_title_text[64];
static char v_status_text[192];
static char v_vol_text[24];
static bool v_need_redraw;
static uint32_t v_last_frame_id;

static void vp_update_progress(void);

void
fb_video_log(const char *fmt, ...)
{
    va_list ap;
    FILE *f;

    vp_ensure_cache_dir();
    f = fopen(VP_LOG_PATH, "a");
    if (f != NULL) {
        va_start(ap, fmt);
        vfprintf(f, fmt, ap);
        va_end(ap);
        fputc('\n', f);
        fclose(f);
    }

    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
}

static int
vp_clamp(int v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

static void
vp_fill_round(nsfb_t *nsfb, int x, int y, int w, int h, int r,
        nsfb_colour_t c)
{
    if (w < 2 || h < 2)
        return;
    fbtk_plot_rounded_gradient(nsfb, x, y, w, h, r, c, c);
}

static void
vp_draw_icon(nsfb_t *nsfb, const nsfb_bbox_t *bb, int kind,
        int cx, int cy, nsfb_colour_t c)
{
    nsfb_bbox_t b;
    nsfb_bbox_t line;
    nsfb_plot_pen_t pen;

    switch (kind) {
    case VP_ICON_PLAYPAUSE:
        if (v_vm != NULL && video_module_is_playing(v_vm)) {
            b = (nsfb_bbox_t) { cx - 8, cy - 10, cx - 2, cy + 10 };
            nsfb_plot_rectangle_fill(nsfb, &b, c);
            b = (nsfb_bbox_t) { cx + 2, cy - 10, cx + 8, cy + 10 };
            nsfb_plot_rectangle_fill(nsfb, &b, c);
        } else {
            int tri[6] = { cx - 7, cy - 11, cx - 7, cy + 11, cx + 10, cy };
            nsfb_plot_polygon(nsfb, tri, 3, c);
        }
        break;

    case VP_ICON_CLOSE:
        pen.stroke_type = NFSB_PLOT_OPTYPE_SOLID;
        pen.stroke_width = 2;
        pen.stroke_colour = c;
        pen.stroke_pattern = 0;
        line = (nsfb_bbox_t) { cx - 5, cy - 5, cx + 5, cy + 5 };
        nsfb_plot_line(nsfb, &line, &pen);
        line = (nsfb_bbox_t) { cx + 5, cy - 5, cx - 5, cy + 5 };
        nsfb_plot_line(nsfb, &line, &pen);
        break;

    case VP_ICON_FOOTER_BACK: {
        int tri[6] = { cx - 7, cy, cx, cy - 6, cx, cy + 6 };
        nsfb_plot_polygon(nsfb, tri, 3, c);
        b = (nsfb_bbox_t) { cx, cy - 2, cx + 8, cy + 2 };
        nsfb_plot_rectangle_fill(nsfb, &b, c);
        break;
    }

    case VP_ICON_BACK10: {
        int tri[6];

        /* Left-pointing double chevrons on the left, smooth "10" on the right. */
        tri[0] = cx - 18; tri[1] = cy;
        tri[2] = cx - 10; tri[3] = cy - 6;
        tri[4] = cx - 10; tri[5] = cy + 6;
        nsfb_plot_polygon(nsfb, tri, 3, c);
        tri[0] = cx - 10; tri[1] = cy;
        tri[2] = cx - 2;  tri[3] = cy - 6;
        tri[4] = cx - 2;  tri[5] = cy + 6;
        nsfb_plot_polygon(nsfb, tri, 3, c);
        fb_3ds_draw_label(nsfb, bb, cx + 1, cy - 9, cx + 22, cy + 9,
                13, c, "10", true);
        break;
    }

    case VP_ICON_FWD10: {
        int tri[6];

        /* Smooth "10" on the left, right-pointing double chevrons on the right. */
        fb_3ds_draw_label(nsfb, bb, cx - 22, cy - 9, cx - 1, cy + 9,
                13, c, "10", true);
        tri[0] = cx + 2;  tri[1] = cy - 6;
        tri[2] = cx + 2;  tri[3] = cy + 6;
        tri[4] = cx + 10; tri[5] = cy;
        nsfb_plot_polygon(nsfb, tri, 3, c);
        tri[0] = cx + 10; tri[1] = cy - 6;
        tri[2] = cx + 10; tri[3] = cy + 6;
        tri[4] = cx + 18; tri[5] = cy;
        nsfb_plot_polygon(nsfb, tri, 3, c);
        break;
    }

    case VP_ICON_VOLDN:
        b = (nsfb_bbox_t) { cx - 5, cy - 1, cx + 5, cy + 1 };
        nsfb_plot_rectangle_fill(nsfb, &b, c);
        break;

    case VP_ICON_VOLUP:
        b = (nsfb_bbox_t) { cx - 5, cy - 1, cx + 5, cy + 1 };
        nsfb_plot_rectangle_fill(nsfb, &b, c);
        b = (nsfb_bbox_t) { cx - 1, cy - 5, cx + 1, cy + 5 };
        nsfb_plot_rectangle_fill(nsfb, &b, c);
        break;

    default:
        break;
    }
}

static void
vp_draw_3ds_pill(nsfb_t *surface, int x, int y, int w, int h, bool down)
{
    int r = (h - 2) / 2;

    if (r > 20) r = 20;
    if (r < 4) r = 4;
    if (!down) {
        vp_fill_round(surface, x, y + 3, w, h - 3, r - 1, 0xFFD1D1D1);
        vp_fill_round(surface, x, y + 2, w, h - 3, r - 1, 0xFFB8B8B8);
    }
    vp_fill_round(surface, x, y + (down ? 1 : 0), w, h - 2, r, 0xFF777777);
    vp_fill_round(surface, x + 1, y + 1 + (down ? 1 : 0), w - 2, h - 4, r - 1,
            down ? 0xFFBCBCBC : 0xFFFFFFFF);
    fbtk_plot_rounded_gradient(surface, x + 1, y + 3 + (down ? 1 : 0),
            w - 2, h - 7, r > 2 ? r - 2 : 1,
            down ? 0xFFC8C8C8 : 0xFFE9E9E9, 0xFFE4E4E4);
}

static int
vp_chrome_draw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
    nsfb_t *nsfb = fbtk_get_nsfb(widget);
    nsfb_bbox_t bb, bar, rim;
    int cx, cy, cw, ch;

    (void)cbi;
    if (nsfb == NULL || !fbtk_get_bbox(widget, &bb))
        return 0;

    nsfb_plot_set_clip(nsfb, &bb);
    nsfb_plot_rectangle_fill(nsfb, &bb, VP_PANEL);

    /* Top header chrome bar matching the 3DS browser toolbar gradient. */
    bar = (nsfb_bbox_t) { bb.x0, bb.y0, bb.x1, bb.y0 + VP_HEADER_H };
    fbtk_plot_vertical_gradient(nsfb, &bar, VP_CHROME_TOP, VP_CHROME_BOT);
    rim = (nsfb_bbox_t) { bb.x0, bb.y0, bb.x1, bb.y0 + 1 };
    nsfb_plot_rectangle_fill(nsfb, &rim, VP_WHITE);
    rim = (nsfb_bbox_t) { bb.x0, bb.y0 + VP_HEADER_H - 1,
            bb.x1, bb.y0 + VP_HEADER_H };
    nsfb_plot_rectangle_fill(nsfb, &rim, VP_CHROME_EDGE);

    /* Authentic 3DS Internet Browser popup card frame (matching fb_3ds_menu_redraw). */
    cx = bb.x0 + 8;
    cy = bb.y0 + VP_HEADER_H + 7;
    cw = VP_BOT_W - 16;
    ch = VP_FOOTER_Y - VP_HEADER_H - 14;
    vp_fill_round(nsfb, cx, cy + 3, cw, ch - 3, 10, 0xFFBABABA);
    vp_fill_round(nsfb, cx, cy + 2, cw, ch - 2, 11, 0xFF727272);
    vp_fill_round(nsfb, cx, cy,     cw, ch - 2, 11, 0xFF939393);
    vp_fill_round(nsfb, cx + 1, cy + 1, cw - 2, ch - 4, 10, VP_CARD);

    /* Subtle divider above volume section inside the card when playing. */
    if (v_controls_visible) {
        rim = (nsfb_bbox_t) { bb.x0 + 20, bb.y0 + 158, bb.x1 - 20, bb.y0 + 159 };
        nsfb_plot_rectangle_fill(nsfb, &rim, 0xFFD5D5D5);
    }

    /* Bottom 28px toolbar chrome footer matching create_3ds_toolbar (divider at x=45). */
    bar = (nsfb_bbox_t) { bb.x0, bb.y0 + VP_FOOTER_Y, bb.x1, bb.y1 };
    fbtk_plot_vertical_gradient(nsfb, &bar, VP_CHROME_TOP, VP_CHROME_BOT);
    rim = (nsfb_bbox_t) { bb.x0, bb.y0 + VP_FOOTER_Y,
            bb.x1, bb.y0 + VP_FOOTER_Y + 1 };
    nsfb_plot_rectangle_fill(nsfb, &rim, VP_CHROME_EDGE);
    rim = (nsfb_bbox_t) { bb.x0, bb.y0 + VP_FOOTER_Y + 1,
            bb.x1, bb.y0 + VP_FOOTER_Y + 2 };
    nsfb_plot_rectangle_fill(nsfb, &rim, VP_WHITE);
    rim = (nsfb_bbox_t) { bb.x0 + 44, bb.y0 + VP_FOOTER_Y + 4,
            bb.x0 + 45, bb.y0 + VP_FOOTER_Y + 24 };
    nsfb_plot_rectangle_fill(nsfb, &rim, VP_CHROME_RULE);
    rim = (nsfb_bbox_t) { bb.x0 + 45, bb.y0 + VP_FOOTER_Y + 4,
            bb.x0 + 46, bb.y0 + VP_FOOTER_Y + 24 };
    nsfb_plot_rectangle_fill(nsfb, &rim, VP_WHITE);

    /* Header title in smooth 3DS system font. */
    fb_3ds_draw_label(nsfb, &bb, bb.x0 + 12, bb.y0 + 2, bb.x0 + 268,
            bb.y0 + VP_HEADER_H - 2, 14, VP_TEXT,
            v_title_text[0] != '\0' ? v_title_text : "Media", false);

    /* Footer hint in smooth 3DS system font. */
    fb_3ds_draw_label(nsfb, &bb, bb.x0 + 54, bb.y0 + VP_FOOTER_Y + 2,
            bb.x1 - 8, bb.y1 - 2, 12, VP_MUTED,
            "B Close   L/R Seek   U/D Boost", false);

    nsfb_plot_set_clip(nsfb, NULL);
    nsfb_update(nsfb, &bb);
    return 0;
}

static int
vp_label_draw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
    const char *text = fbtk_get_userpw(widget);
    nsfb_t *nsfb = fbtk_get_nsfb(widget);
    nsfb_bbox_t bb;
    bool centered = (widget == v_status);
    int size = (widget == v_status) ? 14 : 13;
    uint32_t ink = (widget == v_status) ? VP_TEXT : VP_MUTED;

    (void)cbi;
    if (nsfb == NULL || !fbtk_get_bbox(widget, &bb))
        return 0;

    nsfb_plot_set_clip(nsfb, &bb);
    nsfb_plot_rectangle_fill(nsfb, &bb, VP_CARD);
    if (text != NULL && text[0] != '\0') {
        fb_3ds_draw_label(nsfb, &bb, bb.x0, bb.y0, bb.x1, bb.y1,
                size, ink, text, centered);
    }
    nsfb_plot_set_clip(nsfb, NULL);
    nsfb_update(nsfb, &bb);
    return 0;
}

static void
vp_set_status(const char *text)
{
    snprintf(v_status_text, sizeof(v_status_text), "%s",
            text != NULL ? text : "");
    if (v_status != NULL)
        fbtk_request_redraw(v_status);
}

static int
vp_icon_draw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
    struct vp_icon_btn *btn = fbtk_get_userpw(widget);
    nsfb_t *nsfb = fbtk_get_nsfb(widget);
    fbtk_widget_t *root = fbtk_get_root_widget(widget);
    bool down = root != NULL && root->u.root.pressed == widget;
    nsfb_bbox_t bb;
    int kind;
    int w, h;

    (void)cbi;

    if (btn == NULL || nsfb == NULL || !fbtk_get_bbox(widget, &bb))
        return 0;
    kind = btn->kind;
    w = bb.x1 - bb.x0;
    h = bb.y1 - bb.y0;

    nsfb_plot_set_clip(nsfb, &bb);

    if (kind == VP_ICON_FOOTER_BACK) {
        nsfb_bbox_t bar = { bb.x0, VP_BOT_Y + VP_FOOTER_Y,
                bb.x1, VP_BOT_Y + VP_BOT_H };
        fbtk_plot_vertical_gradient(nsfb, &bar, VP_CHROME_TOP, VP_CHROME_BOT);
        vp_draw_icon(nsfb, &bb, kind, (bb.x0 + bb.x1) / 2,
                (bb.y0 + bb.y1) / 2, VP_TEXT);
    } else if (kind == VP_ICON_CLOSE) {
        nsfb_bbox_t bar = { bb.x0, VP_BOT_Y, bb.x1, VP_BOT_Y + VP_HEADER_H };
        fbtk_plot_vertical_gradient(nsfb, &bar, VP_CHROME_TOP, VP_CHROME_BOT);
        vp_draw_3ds_pill(nsfb, bb.x0, bb.y0, w, h, down);
        vp_draw_icon(nsfb, &bb, kind, (bb.x0 + bb.x1) / 2,
                (bb.y0 + bb.y1) / 2 + (down ? 0 : -1), VP_TEXT);
    } else {
        nsfb_plot_rectangle_fill(nsfb, &bb, VP_CARD);
        vp_draw_3ds_pill(nsfb, bb.x0, bb.y0, w, h, down);
        vp_draw_icon(nsfb, &bb, kind, (bb.x0 + bb.x1) / 2,
                (bb.y0 + bb.y1) / 2 + (down ? 0 : -1), VP_TEXT);
    }

    nsfb_plot_set_clip(nsfb, NULL);
    nsfb_update(nsfb, &bb);
    return 0;
}

static bool
vp_is_remote(const char *path)
{
    if (path == NULL)
        return false;
    return strncasecmp(path, "http://", 7) == 0 ||
           strncasecmp(path, "https://", 8) == 0;
}

static void
vp_format_time(char *out, size_t len)
{
    double pos = 0.0;
    double dur = 0.0;
    int pm, ps, dm, ds;

    if (v_vm != NULL) {
        pos = video_module_position(v_vm);
        dur = video_module_duration(v_vm);
    }
    if (pos < 0.0)
        pos = 0.0;
    if (dur > 0.0 && pos > dur)
        pos = dur;
    pm = (int)(pos / 60.0);
    ps = (int)pos % 60;
    dm = (int)(dur / 60.0);
    ds = (int)dur % 60;
    snprintf(out, len, "%d:%02d  /  %d:%02d", pm, ps, dm, ds);
}

static void
vp_update_time(void)
{
    char text[64];

    if (v_time == NULL)
        return;
    vp_format_time(text, sizeof(text));
    if (strcmp(text, v_time_shown) == 0)
        return;
    snprintf(v_time_shown, sizeof(v_time_shown), "%s", text);
    fbtk_request_redraw(v_time);
}

static void
vp_set_progress_frac(double frac)
{
    int old_px, new_px;

    if (v_progress == NULL)
        return;
    if (frac < 0.0)
        frac = 0.0;
    if (frac > 1.0)
        frac = 1.0;
    old_px = (int)((VP_BOT_W - 48) * v_progress_frac);
    new_px = (int)((VP_BOT_W - 48) * frac);
    if (new_px == old_px && frac > 0.0 && frac < 1.0 &&
            fabs(frac - v_progress_frac) < 0.004)
        return;
    v_progress_frac = frac;
    fbtk_request_redraw(v_progress);
}

static double
vp_seek_fraction(fbtk_widget_t *widget, int x)
{
    int width = fbtk_get_width(widget);
    double frac;

    if (width <= 0)
        return 0.0;
    frac = (double)x / (double)width;
    if (frac < 0.0) frac = 0.0;
    if (frac > 1.0) frac = 1.0;
    return frac;
}

static int
vp_seek_draw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
    nsfb_t *nsfb = fbtk_get_nsfb(widget);
    nsfb_bbox_t bb;
    nsfb_bbox_t b;
    double frac;
    int x, y, w, h, fillw, thumbx;

    (void)cbi;

    if (nsfb == NULL || !fbtk_get_bbox(widget, &bb))
        return 0;

    x = bb.x0;
    y = bb.y0;
    w = bb.x1 - bb.x0;
    h = bb.y1 - bb.y0;
    frac = v_seek_drag ? v_seek_preview : v_progress_frac;
    if (frac < 0.0) frac = 0.0;
    if (frac > 1.0) frac = 1.0;

    nsfb_plot_set_clip(nsfb, &bb);
    nsfb_plot_rectangle_fill(nsfb, &bb, VP_CARD);

    vp_fill_round(nsfb, x + 5, y + h / 2 - 4, w - 10, 8, 4, VP_TRACK_RIM);
    vp_fill_round(nsfb, x + 6, y + h / 2 - 3, w - 12, 6, 3, VP_TRACK);

    fillw = (int)((w - 12) * frac);
    if (fillw >= 4) {
        fbtk_plot_rounded_gradient(nsfb, x + 6, y + h / 2 - 3,
                fillw, 6, 3, VP_ACCENT_TOP, VP_ACCENT_BOT);
    } else if (fillw > 0) {
        b = (nsfb_bbox_t) { x + 6, y + h / 2 - 3,
                x + 6 + fillw, y + h / 2 + 3 };
        nsfb_plot_rectangle_fill(nsfb, &b, VP_ACCENT);
    }

    thumbx = x + 6 + fillw;
    vp_fill_round(nsfb, thumbx - 6, y + h / 2 - 6, 12, 12, 6, VP_CHROME_EDGE);
    vp_fill_round(nsfb, thumbx - 5, y + h / 2 - 5, 10, 10, 5, VP_WHITE);
    vp_fill_round(nsfb, thumbx - 3, y + h / 2 - 3, 6, 6, 3, VP_ACCENT);

    nsfb_plot_set_clip(nsfb, NULL);
    nsfb_update(nsfb, &bb);
    return 0;
}

static int
vp_seek_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
    if (v_vm == NULL)
        return 0;

    if (cbi->event->type == NSFB_EVENT_KEY_DOWN) {
        fbtk_tgrab_pointer(widget);
        v_seek_drag = true;
        v_seek_preview = vp_seek_fraction(widget, cbi->x);
        fbtk_request_redraw(widget);
        return 1;
    }

    if (cbi->event->type == NSFB_EVENT_KEY_UP) {
        double dur = video_module_duration(v_vm);

        fbtk_tgrab_pointer(widget);
        if (v_seek_drag && dur > 0.0)
            video_module_seek(v_vm, v_seek_preview * dur);
        v_seek_drag = false;
        v_need_redraw = true;
        vp_update_time();
        vp_update_progress();
        return 1;
    }
    return 0;
}

static int
vp_seek_move(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
    if (!v_seek_drag)
        return 0;
    v_seek_preview = vp_seek_fraction(widget, cbi->x);
    fbtk_request_redraw(widget);
    return 1;
}

static void
vp_update_progress(void)
{
    double pos = 0.0;
    double dur = 0.0;

    if (v_progress == NULL)
        return;
    if (v_vm != NULL) {
        pos = video_module_position(v_vm);
        dur = video_module_duration(v_vm);
    }
    if (dur <= 0.0)
        vp_set_progress_frac(0.0);
    else
        vp_set_progress_frac(pos / dur);
}

static size_t
vp_dl_write(char *ptr, size_t size, size_t nmemb, void *userdata)
{
    FILE *f = userdata;
    size_t written;

    written = fwrite(ptr, 1, size * nmemb, f);
    v_dl_bytes += written;
    return written;
}

static int
vp_dl_progress(void *clientp, curl_off_t dltotal, curl_off_t dlnow,
        curl_off_t ultotal, curl_off_t ulnow)
{
    char text[64];

    (void)clientp;
    (void)ultotal;
    (void)ulnow;

    if (v_status == NULL)
        return 0;

    if (dltotal > 0) {
        int pct = (int)((dlnow * 100) / dltotal);
        if (pct != v_dl_pct) {
            v_dl_pct = pct;
            snprintf(text, sizeof(text), "Downloading media... %d%%", pct);
            vp_set_status(text);
            vp_set_progress_frac((double)dlnow / (double)dltotal);
        }
    } else if (dlnow > 0) {
        int pct = (int)(dlnow / 1024);
        if (pct != v_dl_pct) {
            v_dl_pct = pct;
            snprintf(text, sizeof(text), "Downloading media... %d KB",
                    pct);
            vp_set_status(text);
        }
    }
    return 0;
}

static void
vp_download_stop(bool remove_file)
{
    if (v_easy != NULL) {
        if (v_multi != NULL)
            curl_multi_remove_handle(v_multi, v_easy);
        curl_easy_cleanup(v_easy);
        v_easy = NULL;
    }
    if (v_multi != NULL) {
        curl_multi_cleanup(v_multi);
        v_multi = NULL;
    }
    if (v_dl_file != NULL) {
        fclose(v_dl_file);
        v_dl_file = NULL;
    }
    v_loading = false;
    if (remove_file && v_dl_path[0] != '\0')
        remove(v_dl_path);
    v_dl_path[0] = '\0';
}

static bool
vp_download_start(const char *url)
{
    const char *end;
    const char *dot;
    char ext[12] = ".mp4";

    vp_ensure_cache_dir();

    /* Preserve the URL's real extension (.mp3, .ogg, .webm, .ogv, .mp4, etc.)
     * so the backend dispatcher and FFmpeg demuxer probe accurately. */
    if (url != NULL) {
        end = strpbrk(url, "?#");
        if (end == NULL)
            end = url + strlen(url);
        dot = end;
        while (dot > url && dot[-1] != '/' && dot[-1] != '.')
            dot--;
        if (dot > url && dot[-1] == '.' && end > dot && (size_t)(end - dot) <= 5) {
            size_t i, n = (size_t)(end - dot);
            bool ok = true;
            for (i = 0; i < n; i++) {
                if (!isalnum((unsigned char)dot[i])) { ok = false; break; }
            }
            if (ok) {
                ext[0] = '.';
                for (i = 0; i < n; i++)
                    ext[1 + i] = (char)tolower((unsigned char)dot[i]);
                ext[1 + n] = '\0';
            }
        }
    }

    snprintf(v_dl_path, sizeof(v_dl_path), "%s%s", VP_CACHE_PREFIX, ext);
    remove(v_dl_path);

    v_dl_file = fopen(v_dl_path, "wb");
    if (v_dl_file == NULL) {
        snprintf(v_error, sizeof(v_error), "Cannot write to the SD card.");
        vp_set_status(v_error);
        fb_video_log("download: cannot create %s", v_dl_path);
        return false;
    }

    v_multi = curl_multi_init();
    v_easy = curl_easy_init();
    if (v_multi == NULL || v_easy == NULL) {
        vp_download_stop(true);
        snprintf(v_error, sizeof(v_error), "Could not start the download.");
        vp_set_status(v_error);
        return false;
    }

    curl_easy_setopt(v_easy, CURLOPT_URL, url);
    curl_easy_setopt(v_easy, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(v_easy, CURLOPT_MAXREDIRS, 5L);
    curl_easy_setopt(v_easy, CURLOPT_WRITEFUNCTION, vp_dl_write);
    curl_easy_setopt(v_easy, CURLOPT_WRITEDATA, v_dl_file);
    curl_easy_setopt(v_easy, CURLOPT_XFERINFOFUNCTION, vp_dl_progress);
    curl_easy_setopt(v_easy, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(v_easy, CURLOPT_USERAGENT,
            "Mozilla/5.0 (Nintendo 3DS) NetSurf/3.11");
    curl_easy_setopt(v_easy, CURLOPT_CONNECTTIMEOUT, 15L);
    curl_easy_setopt(v_easy, CURLOPT_LOW_SPEED_LIMIT, 1024L);
    curl_easy_setopt(v_easy, CURLOPT_LOW_SPEED_TIME, 20L);
    curl_easy_setopt(v_easy, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(v_easy, CURLOPT_SSL_VERIFYHOST, 0L);

    if (curl_multi_add_handle(v_multi, v_easy) != CURLM_OK) {
        vp_download_stop(true);
        snprintf(v_error, sizeof(v_error), "Could not start the download.");
        vp_set_status(v_error);
        return false;
    }

    v_dl_bytes = 0;
    v_dl_pct = -1;
    v_loading = true;
    vp_set_progress_frac(0.0);
    fbtk_set_mapping(v_progress, true);
    vp_set_status("Downloading media...");
    fb_video_log("download: %s -> %s", url, v_dl_path);
    return true;
}

static int
vp_render_view(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
    nsfb_t *nsfb = fbtk_get_nsfb(widget);
    nsfb_bbox_t box;
    int w = 0, h = 0, stride = 0;
    const uint8_t *src;

    (void)cbi;

    if (nsfb == NULL)
        return 0;

    box.x0 = 0;
    box.y0 = 0;
    box.x1 = VP_W;
    box.y1 = VP_TOP_H;
    nsfb_plot_set_clip(nsfb, &box);

    src = video_module_frame(v_vm, &w, &h, &stride);
    if (src != NULL && w > 0 && h > 0) {
        const uint8_t *pixels = src;
        int img_w = w;
        int img_h = h;
        int img_stride = stride;

        if (video_module_frame_format() == 1) {
            /* MVD outputs RGB565 (coded stride). Convert and aspect-fit into
             * one full-screen RGBA buffer for the normal blit path. */
            const uint16_t *rgb = (const uint16_t *)(const void *)src;
            int dw, dh, ox, oy, x, y;

            if (w * VP_TOP_H <= h * VP_W) {
                dh = VP_TOP_H;
                dw = (w * VP_TOP_H) / h;
            } else {
                dw = VP_W;
                dh = (h * VP_W) / w;
            }
            dw = vp_clamp(dw, 1, VP_W);
            dh = vp_clamp(dh, 1, VP_TOP_H);
            ox = (VP_W - dw) / 2;
            oy = (VP_TOP_H - dh) / 2;

            for (y = 0; y < VP_TOP_H; y++) {
                nsfb_colour_t *dst = v_pixels + (size_t)y * VP_W;

                if (y < oy || y >= oy + dh) {
                    for (x = 0; x < VP_W; x++)
                        dst[x] = 0xff000000;
                    continue;
                }
                {
                    int sy = (y - oy) * h / dh;
                    const uint16_t *row = rgb + (size_t)sy * stride;

                    for (x = 0; x < VP_W; x++) {
                        uint16_t v;
                        unsigned r, g, b;

                        if (x < ox || x >= ox + dw) {
                            dst[x] = 0xff000000;
                            continue;
                        }
                        v = row[(x - ox) * w / dw];
                        r = (v >> 11) & 31;
                        g = (v >> 5) & 63;
                        b = v & 31;
                        dst[x] = 0xff000000u |
                                ((((b << 3) | (b >> 2))) << 16) |
                                ((((g << 2) | (g >> 4))) << 8) |
                                ((r << 3) | (r >> 2));
                    }
                }
            }
            pixels = (const uint8_t *)v_pixels;
            img_w = VP_W;
            img_h = VP_TOP_H;
            img_stride = VP_W;
        }

        {
            int ox = (VP_W - img_w) / 2;
            int oy = (VP_TOP_H - img_h) / 2;
            uint8_t *fb = NULL;
            int fb_stride = 0;

            /* Clear only letterbox/pillarbox margins instead of the full 400x240 frame. */
            if (oy > 0) {
                nsfb_bbox_t bar = { 0, 0, VP_W, oy };
                nsfb_plot_rectangle_fill(nsfb, &bar, VP_BG);
                bar = (nsfb_bbox_t) { 0, oy + img_h, VP_W, VP_TOP_H };
                nsfb_plot_rectangle_fill(nsfb, &bar, VP_BG);
            }
            if (ox > 0) {
                nsfb_bbox_t bar = { 0, oy, ox, oy + img_h };
                nsfb_plot_rectangle_fill(nsfb, &bar, VP_BG);
                bar = (nsfb_bbox_t) { ox + img_w, oy, VP_W, oy + img_h };
                nsfb_plot_rectangle_fill(nsfb, &bar, VP_BG);
            }

            if (ox >= 0 && oy >= 0 && ox + img_w <= VP_W &&
                    oy + img_h <= VP_TOP_H &&
                    nsfb_get_buffer(nsfb, &fb, &fb_stride) &&
                    fb != NULL && fb_stride >= (ox + img_w) * 4) {
                uint8_t *dst = fb + (size_t)oy * (size_t)fb_stride +
                        (size_t)ox * 4;
                size_t row_bytes = (size_t)img_w * 4;
                size_t src_stride_bytes = (size_t)img_stride * 4;
                int y;

                for (y = 0; y < img_h; y++) {
                    memcpy(dst, pixels + (size_t)y * src_stride_bytes,
                            row_bytes);
                    dst += fb_stride;
                }
            } else {
                nsfb_bbox_t img;

                img.x0 = ox;
                img.y0 = oy;
                img.x1 = ox + img_w;
                img.y1 = oy + img_h;
                nsfb_plot_bitmap(nsfb, &img,
                        (const nsfb_colour_t *)(const void *)pixels,
                        img_w, img_h, img_stride, false);
            }
        }
    } else if (v_vm != NULL) {
        /* Audio-only playback: 3DS-styled top screen card with equalizer bars. */
        int cx = VP_W / 2;
        int cy = VP_TOP_H / 2;
        int heights[5] = { 26, 52, 70, 44, 30 };
        int i;

        nsfb_plot_rectangle_fill(nsfb, &box, VP_AUDIO_BG_BOT);
        vp_fill_round(nsfb, cx - 80, cy - 58, 160, 116, 14, VP_CHROME_EDGE);
        fbtk_plot_rounded_gradient(nsfb, cx - 78, cy - 56, 156, 112, 13,
                VP_CHROME_TOP, VP_CHROME_BOT);
        vp_fill_round(nsfb, cx - 72, cy - 50, 144, 100, 10, VP_CARD);
        for (i = 0; i < 5; i++) {
            int bh = heights[i];
            int bx = cx - 48 + i * 21;
            fbtk_plot_rounded_gradient(nsfb, bx, cy - bh / 2, 12, bh, 4,
                    VP_ACCENT_TOP, VP_ACCENT_BOT);
        }
    } else {
        nsfb_plot_rectangle_fill(nsfb, &box, VP_BG);
    }

    nsfb_plot_set_clip(nsfb, NULL);
    nsfb_update(nsfb, &box);
    return 0;
}

static int
vp_vol_bar_draw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
    nsfb_t *nsfb = fbtk_get_nsfb(widget);
    nsfb_bbox_t bb, b;
    float vol = 1.0f;
    int x, y, w, h, fillw, thumbx;

    (void)cbi;
    if (nsfb == NULL || !fbtk_get_bbox(widget, &bb))
        return 0;

    if (v_vm != NULL)
        vol = video_module_volume(v_vm);
    if (vol < 0.0f) vol = 0.0f;
    if (vol > 2.0f) vol = 2.0f;

    x = bb.x0;
    y = bb.y0;
    w = bb.x1 - bb.x0;
    h = bb.y1 - bb.y0;

    nsfb_plot_set_clip(nsfb, &bb);
    nsfb_plot_rectangle_fill(nsfb, &bb, VP_CARD);

    vp_fill_round(nsfb, x + 5, y + h / 2 - 3, w - 10, 6, 3, VP_TRACK_RIM);
    vp_fill_round(nsfb, x + 6, y + h / 2 - 2, w - 12, 4, 2, VP_TRACK);

    /* Subtle 100% center mark (normal hardware volume vs >100% boost). */
    b = (nsfb_bbox_t) { x + w / 2, y + h / 2 - 5, x + w / 2 + 1, y + h / 2 + 5 };
    nsfb_plot_rectangle_fill(nsfb, &b, VP_CHROME_EDGE);

    fillw = (int)((w - 12) * (vol / 2.0f));
    if (fillw >= 4) {
        fbtk_plot_rounded_gradient(nsfb, x + 6, y + h / 2 - 2,
                fillw, 4, 2, VP_ACCENT_TOP, VP_ACCENT_BOT);
    } else if (fillw > 0) {
        b = (nsfb_bbox_t) { x + 6, y + h / 2 - 2,
                x + 6 + fillw, y + h / 2 + 2 };
        nsfb_plot_rectangle_fill(nsfb, &b, VP_ACCENT);
    }

    thumbx = x + 6 + fillw;
    vp_fill_round(nsfb, thumbx - 5, y + h / 2 - 5, 10, 10, 5, VP_CHROME_EDGE);
    vp_fill_round(nsfb, thumbx - 4, y + h / 2 - 4, 8, 8, 4, VP_WHITE);
    vp_fill_round(nsfb, thumbx - 2, y + h / 2 - 2, 4, 4, 2, VP_ACCENT);

    nsfb_plot_set_clip(nsfb, NULL);
    nsfb_update(nsfb, &bb);
    return 0;
}

static void
vp_update_volume_bar(void)
{
    float vol = 1.0f;
    int pct;

    if (v_vm != NULL)
        vol = video_module_volume(v_vm);
    if (vol < 0.0f) vol = 0.0f;
    if (vol > 2.0f) vol = 2.0f;
    pct = (int)(vol * 100.0f + 0.5f);
    if (pct == v_vol_pct_shown)
        return;
    v_vol_pct_shown = pct;
    snprintf(v_vol_text, sizeof(v_vol_text), "Boost %d%%", pct);
    if (v_vol_label != NULL)
        fbtk_request_redraw(v_vol_label);
    if (v_vol_bar != NULL)
        fbtk_request_redraw(v_vol_bar);
}

static int
vp_vol_hot_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
    int width;
    double frac;

    if (cbi->event->type != NSFB_EVENT_KEY_UP || v_vm == NULL)
        return 0;

    width = fbtk_get_width(widget);
    if (width <= 0)
        return 0;

    frac = (double)cbi->x / (double)width;
    if (frac < 0.0) frac = 0.0;
    if (frac > 1.0) frac = 1.0;
    video_module_set_volume(v_vm, (float)(frac * 2.0));
    vp_update_volume_bar();
    return 1;
}

static int
vp_vol_up_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
    (void)widget;
    if (cbi->event->type != NSFB_EVENT_KEY_UP)
        return 0;
    if (v_vm != NULL)
        video_module_set_volume(v_vm,
                video_module_volume(v_vm) + 0.1f);
    vp_update_volume_bar();
    return 1;
}

static int
vp_vol_down_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
    (void)widget;
    if (cbi->event->type != NSFB_EVENT_KEY_UP)
        return 0;
    if (v_vm != NULL)
        video_module_set_volume(v_vm,
                video_module_volume(v_vm) - 0.1f);
    vp_update_volume_bar();
    return 1;
}

static void
vp_set_play_label(void)
{
    if (v_play != NULL)
        fbtk_request_redraw(v_play);
}

static int
vp_play_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
    (void)widget;
    if (cbi->event->type != NSFB_EVENT_KEY_UP)
        return 0;
    if (v_vm != NULL)
        video_module_toggle(v_vm);
    v_need_redraw = true;
    vp_set_play_label();
    vp_update_time();
    return 1;
}

static int
vp_back_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
    (void)widget;
    if (cbi->event->type != NSFB_EVENT_KEY_UP)
        return 0;
    if (v_vm != NULL)
        video_module_seek(v_vm,
                video_module_position(v_vm) - 10.0);
    v_need_redraw = true;
    vp_update_time();
    vp_update_progress();
    return 1;
}

static int
vp_forward_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
    (void)widget;
    if (cbi->event->type != NSFB_EVENT_KEY_UP)
        return 0;
    if (v_vm != NULL)
        video_module_seek(v_vm,
                video_module_position(v_vm) + 10.0);
    v_need_redraw = true;
    vp_update_time();
    vp_update_progress();
    return 1;
}

static int
vp_close_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
    (void)widget;
    if (cbi->event->type == NSFB_EVENT_KEY_UP)
        fb_video_close();
    return 1;
}

static fbtk_widget_t *
vp_icon_button(fbtk_widget_t *parent, int x, int y, int w, int h,
        struct vp_icon_btn *icon, fbtk_callback cb)
{
    fbtk_widget_t *button;

    button = fbtk_create_user(parent, x, y, w, h, icon);
    if (button == NULL)
        return NULL;
    fbtk_set_handler(button, FBTK_CBT_REDRAW, vp_icon_draw, NULL);
    fbtk_set_handler(button, FBTK_CBT_CLICK, cb, NULL);
    return button;
}

static void
vp_set_controls_visible(bool show)
{
    v_controls_visible = show;
    if (v_play != NULL) fbtk_set_mapping(v_play, show);
    if (v_btn_back != NULL) fbtk_set_mapping(v_btn_back, show);
    if (v_btn_fwd != NULL) fbtk_set_mapping(v_btn_fwd, show);
    if (v_btn_voldn != NULL) fbtk_set_mapping(v_btn_voldn, show);
    if (v_btn_volup != NULL) fbtk_set_mapping(v_btn_volup, show);
    if (v_time != NULL) fbtk_set_mapping(v_time, show);
    if (v_vol_label != NULL) fbtk_set_mapping(v_vol_label, show);
    if (v_vol_bar != NULL) fbtk_set_mapping(v_vol_bar, show);
    if (show)
        vp_update_volume_bar();
    if (v_window != NULL)
        fbtk_request_redraw(v_window);
}

static bool
vp_build_overlay(struct gui_window *gw)
{
    fbtk_widget_t *chrome;

    v_time_shown[0] = '\0';
    v_progress_frac = 0.0;
    v_seek_preview = 0.0;
    v_seek_drag = false;
    v_vol_pct_shown = -1;
    v_need_redraw = true;
    v_last_frame_id = 0;
    v_controls_visible = false;

    v_root = fbtk_get_root_widget(gw->window);
    if (v_root == NULL)
        v_root = gw->window;

    v_window = fbtk_create_window(v_root, 0, 0, VP_W, VP_H, VP_BG);
    if (v_window == NULL)
        return false;
    /* fbtk draws the last sibling first, so a widget created last needs a
     * negative z-order to end up on top of the page window. */
    fbtk_set_zorder(v_window, -1000);

    v_view = fbtk_create_user(v_window, 0, 0, VP_W, VP_TOP_H, NULL);
    fbtk_set_handler(v_view, FBTK_CBT_REDRAW, vp_render_view, NULL);

    /* Lower-screen 3DS chrome backdrop: gradient header, rounded card, 28px footer. */
    chrome = fbtk_create_user(v_window, VP_BOT_X, VP_BOT_Y,
            VP_BOT_W, VP_BOT_H, NULL);
    fbtk_set_handler(chrome, FBTK_CBT_REDRAW, vp_chrome_draw, NULL);

    snprintf(v_title_text, sizeof(v_title_text), "Media");
    snprintf(v_vol_text, sizeof(v_vol_text), "Boost 100%%");
    snprintf(v_status_text, sizeof(v_status_text), "Opening media...");

    v_btn_close = vp_icon_button(v_window, VP_BOT_X + 274,
            VP_BOT_Y + 4, 38, 26, &v_icon_close, vp_close_click);

    v_progress = fbtk_create_user(v_window, VP_BOT_X + 18,
            VP_BOT_Y + 48, VP_BOT_W - 36, 18, NULL);
    fbtk_set_handler(v_progress, FBTK_CBT_REDRAW, vp_seek_draw, NULL);
    fbtk_set_handler(v_progress, FBTK_CBT_CLICK, vp_seek_click, NULL);
    fbtk_set_handler(v_progress, FBTK_CBT_POINTERMOVE, vp_seek_move, NULL);
    fbtk_set_mapping(v_progress, false);

    v_time = fbtk_create_user(v_window, VP_BOT_X + 22, VP_BOT_Y + 67,
            VP_BOT_W - 44, 18, v_time_shown);
    fbtk_set_handler(v_time, FBTK_CBT_REDRAW, vp_label_draw, NULL);

    v_btn_back = vp_icon_button(v_window, VP_BOT_X + 34,
            VP_BOT_Y + 102, 70, 36, &v_icon_back, vp_back_click);
    v_play = vp_icon_button(v_window, VP_BOT_X + 118,
            VP_BOT_Y + 98, 84, 44, &v_icon_play, vp_play_click);
    v_btn_fwd = vp_icon_button(v_window, VP_BOT_X + 216,
            VP_BOT_Y + 102, 70, 36, &v_icon_fwd, vp_forward_click);

    v_vol_label = fbtk_create_user(v_window, VP_BOT_X + 18,
            VP_BOT_Y + 169, 80, 18, v_vol_text);
    fbtk_set_handler(v_vol_label, FBTK_CBT_REDRAW, vp_label_draw, NULL);

    v_vol_bar = fbtk_create_user(v_window, VP_BOT_X + 100,
            VP_BOT_Y + 169, 132, 18, NULL);
    fbtk_set_handler(v_vol_bar, FBTK_CBT_REDRAW, vp_vol_bar_draw, NULL);
    fbtk_set_handler(v_vol_bar, FBTK_CBT_CLICK, vp_vol_hot_click, NULL);

    v_btn_voldn = vp_icon_button(v_window, VP_BOT_X + 238,
            VP_BOT_Y + 165, 30, 26, &v_icon_voldn, vp_vol_down_click);
    v_btn_volup = vp_icon_button(v_window, VP_BOT_X + 272,
            VP_BOT_Y + 165, 30, 26, &v_icon_volup, vp_vol_up_click);

    v_status = fbtk_create_user(v_window, VP_BOT_X + 20,
            VP_BOT_Y + 106, VP_BOT_W - 40, 24, v_status_text);
    fbtk_set_handler(v_status, FBTK_CBT_REDRAW, vp_label_draw, NULL);

    /* Bottom 28px toolbar footer: left Back button (44px, aligned with toolbar). */
    v_btn_footer_back = vp_icon_button(v_window, VP_BOT_X,
            VP_BOT_Y + VP_FOOTER_Y + 2, 44, VP_FOOTER_H - 2,
            &v_icon_footer_back, vp_close_click);
    v_title = NULL;
    v_hint = NULL;

    /* Map only after all children exist, then request one child so fbtk sets
     * the window's "redraw children" flag as well. */
    fbtk_set_mapping(v_window, true);
    fbtk_request_redraw(v_window);
    vp_set_controls_visible(false);

    return true;
}

static void
vp_set_title(const char *path)
{
    char title[64];
    char *cut;
    const char *base;
    size_t len;

    if (path == NULL) {
        snprintf(v_title_text, sizeof(v_title_text), "Media");
        return;
    }

    base = strrchr(path, '/');
    base = base != NULL ? base + 1 : path;
    snprintf(title, sizeof(title), "%s", base);

    cut = strpbrk(title, "?#");
    if (cut != NULL)
        *cut = '\0';
    cut = strrchr(title, '.');
    if (cut != NULL)
        *cut = '\0';

    len = strlen(title);
    if (len > 26) {
        title[26] = '.';
        title[27] = '.';
        title[28] = '.';
        title[29] = '\0';
    }
    snprintf(v_title_text, sizeof(v_title_text), "%s",
            title[0] != '\0' ? title : "Media");
}

static bool
vp_attach(const char *path)
{
    v_vm = video_module_open(path);
    if (v_vm == NULL) {
        const char *err = video_module_error(NULL);
        snprintf(v_error, sizeof(v_error),
                "%s", (err != NULL && err[0] != '\0') ? err : "Could not open media.");
        fbtk_set_mapping(v_status, true);
        vp_set_status(v_error);
        fbtk_set_mapping(v_progress, false);
        vp_set_controls_visible(false);
        vp_set_play_label();
        fb_video_log("player: open failed: %s",
                video_module_error(NULL));
        return false;
    }

    fb_video_log("player: opened %s (%.1f s)",
            path, video_module_duration(v_vm));
    v_need_redraw = true;
    vp_set_status("");
    fbtk_set_mapping(v_status, false);
    fbtk_set_mapping(v_progress, true);
    vp_set_controls_visible(true);
    vp_set_play_label();
    vp_update_time();
    vp_update_progress();
    vp_update_volume_bar();
    return true;
}

static bool
vp_download_poll(void)
{
    CURLMsg *msg;
    int queued;
    int running = 0;

    if (!v_loading || v_multi == NULL)
        return false;

    curl_multi_perform(v_multi, &running);

    while ((msg = curl_multi_info_read(v_multi, &queued)) != NULL) {
        CURLcode res;
        long code = 0;
        size_t bytes = v_dl_bytes;
        char path[sizeof(v_dl_path)];

        if (msg->msg != CURLMSG_DONE)
            continue;

        res = msg->data.result;
        curl_easy_getinfo(v_easy, CURLINFO_RESPONSE_CODE, &code);
        snprintf(path, sizeof(path), "%s", v_dl_path);
        vp_download_stop(false);

        fb_video_log("download: done res=%d http=%ld bytes=%lu",
                (int)res, code, (unsigned long)bytes);

        if (res == CURLE_OK &&
                (code == 0 || code == 200 || code == 206) &&
                bytes > 0) {
            if (vp_attach(path)) {
                v_cache_used = true;
                snprintf(v_cache_path, sizeof(v_cache_path), "%s", path);
                return false;
            }
            remove(path);
            return false;
        }

        remove(path);
        if (res != CURLE_OK) {
            snprintf(v_error, sizeof(v_error),
                    "Download failed: %s", curl_easy_strerror(res));
        } else if (code != 0 && code != 200 && code != 206) {
            snprintf(v_error, sizeof(v_error),
                    "Download failed (HTTP %ld).", code);
        } else {
            snprintf(v_error, sizeof(v_error),
                    "Downloaded file was empty.");
        }
        fbtk_set_mapping(v_status, true);
        vp_set_status(v_error);
        fbtk_set_mapping(v_progress, false);
        return false;
    }

    return v_loading;
}

static void
vp_tick(void *pw)
{
    (void)pw;

    if (!v_active)
        return;

    if (v_loading)
        vp_download_poll();

    if (v_vm != NULL) {
        uint32_t id;

        video_module_update(v_vm);
        if (video_module_is_ended(v_vm))
            vp_set_play_label();
        id = video_module_frame_id(v_vm);
        if (id != v_last_frame_id || v_need_redraw) {
            if (v_view != NULL)
                fbtk_request_redraw(v_view);
            v_last_frame_id = id;
            v_need_redraw = false;
        }
    } else if (v_need_redraw) {
        if (v_view != NULL)
            fbtk_request_redraw(v_view);
        v_need_redraw = false;
    }
    vp_update_time();
    if (!v_loading)
        vp_update_progress();

    if (v_active)
        framebuffer_schedule(16, vp_tick, NULL);
}

bool
fb_video_open(struct gui_window *gw, const char *path)
{
    if (v_active)
        fb_video_close();

    v_gw = gw;
    v_error[0] = '\0';
    fb_video_log("player: open request '%s'", path != NULL ? path : "(null)");

    if (!vp_build_overlay(gw)) {
        fb_video_log("player: overlay creation failed");
        return false;
    }
    vp_set_title(path);

    v_active = true;

    /* Hide the page, status strip and toolbar while the player owns both
     * screens. This also stops the page from repainting over the overlay. */
    if (gw->window != NULL)
        fbtk_set_mapping(gw->window, false);

    if (vp_is_remote(path)) {
        if (!vp_download_start(path)) {
            /* v_error already displayed on the overlay. */
        }
    } else {
        vp_attach(path);
    }

    fbtk_request_redraw(v_window);
    framebuffer_schedule(16, vp_tick, NULL);
    return true;
}

bool
fb_video_active(void)
{
    return v_active;
}

bool
fb_video_handle_control(const nsfb_event_t *event)
{
    if (!v_active || event->type != NSFB_EVENT_KEY_DOWN)
        return false;

    switch (event->value.keycode) {
    case NSFB_KEY_BROWSER_MENU:
    case NSFB_KEY_BROWSER_BACK:
    case NSFB_KEY_ESCAPE:
        fb_video_close();
        return true;
    case NSFB_KEY_RETURN:
        if (v_vm != NULL)
            video_module_toggle(v_vm);
        v_need_redraw = true;
        vp_set_play_label();
        return true;
    case NSFB_KEY_LEFT:
        if (v_vm != NULL)
            video_module_seek(v_vm,
                    video_module_position(v_vm) - 10.0);
        v_need_redraw = true;
        return true;
    case NSFB_KEY_RIGHT:
        if (v_vm != NULL)
            video_module_seek(v_vm,
                    video_module_position(v_vm) + 10.0);
        v_need_redraw = true;
        return true;
    case NSFB_KEY_UP:
        if (v_vm != NULL)
            video_module_set_volume(v_vm,
                    video_module_volume(v_vm) + 0.1f);
        vp_update_volume_bar();
        return true;
    case NSFB_KEY_DOWN:
        if (v_vm != NULL)
            video_module_set_volume(v_vm,
                    video_module_volume(v_vm) - 0.1f);
        vp_update_volume_bar();
        return true;
    default:
        return true;
    }
}

void
fb_video_close(void)
{
    if (!v_active && v_vm == NULL && v_window == NULL)
        return;

    fb_video_log("player: close");
    v_active = false;

    vp_download_stop(true);

    if (v_vm != NULL) {
        video_module_close(v_vm);
        v_vm = NULL;
    }
    if (v_cache_used) {
        if (v_cache_path[0] != '\0')
            remove(v_cache_path);
        v_cache_path[0] = '\0';
        v_cache_used = false;
    }
    if (v_window != NULL) {
        fbtk_destroy_widget(v_window);
        v_window = NULL;
    }

    if (v_gw != NULL && v_gw->window != NULL) {
        fbtk_set_mapping(v_gw->window, true);
        if (v_gw->browser != NULL)
            fbtk_request_redraw(v_gw->browser);
    }

    v_view = NULL;
    v_status = NULL;
    v_time = NULL;
    v_play = NULL;
    v_progress = NULL;
    v_title = NULL;
    v_hint = NULL;
    v_btn_back = NULL;
    v_btn_fwd = NULL;
    v_btn_close = NULL;
    v_btn_voldn = NULL;
    v_btn_volup = NULL;
    v_vol_label = NULL;
    v_vol_bar = NULL;
    v_btn_footer_back = NULL;
    v_controls_visible = false;
    v_vol_pct_shown = -1;

    if (v_root != NULL)
        fbtk_request_redraw(v_root);
    if (v_gw != NULL)
        fbtk_set_focus(v_gw->browser);
    v_root = NULL;
    v_gw = NULL;
}
