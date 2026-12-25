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
#define VP_PANEL FB_3DS_MENU_BG
#define VP_PANEL_DARK FB_3DS_MENU_HEADER
#define VP_ACCENT FB_3DS_ACCENT
#define VP_TEXT FB_3DS_MENU_TEXT
#define VP_MUTED FB_3DS_STATUS_MUTED
#define VP_BUTTON FB_3DS_BUTTON_BG
#define VP_BUTTON_EDGE FB_3DS_BUTTON_BORDER
#define VP_TOOL_FACE FB_3DS_STATUS_BG
#define VP_TOOL_INK FB_3DS_STATUS_PRIMARY
#define VP_TRACK FB_3DS_BUTTON_BORDER
#define VP_WHITE 0xFFFFFFFF

#define VP_CACHE_DIR "sdmc:/3ds/video"
#define VP_CACHE_PREFIX "sdmc:/3ds/video/.netsurf-cache"
#define VP_LOG_PATH "sdmc:/3ds/video/video.log"

static void
vp_ensure_cache_dir(void)
{
    mkdir("sdmc:/3ds", 0777);
    mkdir(VP_CACHE_DIR, 0777);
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
static fbtk_widget_t *v_vol_track;
static fbtk_widget_t *v_vol_fill;
static fbtk_widget_t *v_vol_hot;
static double v_progress_frac;
static double v_seek_preview;
static bool v_seek_drag;
static bool v_controls_visible;
static int v_vol_width = -1;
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
    VP_ICON_VOLUP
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

/* Remote download state. */
static bool v_loading;
static CURLM *v_multi;
static CURL *v_easy;
static FILE *v_dl_file;
static size_t v_dl_bytes;
static int v_dl_pct;
static char v_dl_path[64];
static nsfb_colour_t v_pixels[VP_W * VP_TOP_H];

static char v_time_shown[64];static bool v_need_redraw;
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

static const uint8_t vp_digit[10][5] = {
    { 7, 5, 5, 5, 7 },
    { 2, 6, 2, 2, 7 },
    { 7, 1, 7, 4, 7 },
    { 7, 1, 7, 1, 7 },
    { 5, 5, 7, 1, 1 },
    { 7, 4, 7, 1, 7 },
    { 7, 4, 7, 5, 7 },
    { 7, 1, 2, 2, 2 },
    { 7, 5, 7, 5, 7 },
    { 7, 5, 7, 1, 7 }
};

static void
vp_fill_round(nsfb_t *nsfb, int x, int y, int w, int h, int r,
        nsfb_colour_t c)
{
    nsfb_bbox_t b;

    if (w < 2 || h < 2)
        return;
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    if (r < 1) r = 1;

    b = (nsfb_bbox_t) { x + r, y, x + w - r, y + h };
    nsfb_plot_rectangle_fill(nsfb, &b, c);
    b = (nsfb_bbox_t) { x, y + r, x + w, y + h - r };
    nsfb_plot_rectangle_fill(nsfb, &b, c);
    b = (nsfb_bbox_t) { x, y, x + 2 * r, y + 2 * r };
    nsfb_plot_ellipse_fill(nsfb, &b, c);
    b = (nsfb_bbox_t) { x + w - 2 * r, y, x + w, y + 2 * r };
    nsfb_plot_ellipse_fill(nsfb, &b, c);
    b = (nsfb_bbox_t) { x, y + h - 2 * r, x + 2 * r, y + h };
    nsfb_plot_ellipse_fill(nsfb, &b, c);
    b = (nsfb_bbox_t) { x + w - 2 * r, y + h - 2 * r, x + w, y + h };
    nsfb_plot_ellipse_fill(nsfb, &b, c);
}

static void
vp_draw_digit(nsfb_t *nsfb, int x, int y, int d, int s, nsfb_colour_t c)
{
    int row, col;
    nsfb_bbox_t b;

    if (d < 0 || d > 9)
        return;
    for (row = 0; row < 5; row++) {
        for (col = 0; col < 3; col++) {
            if ((vp_digit[d][row] & (4 >> col)) == 0)
                continue;
            b = (nsfb_bbox_t) { x + col * s, y + row * s,
                    x + (col + 1) * s, y + (row + 1) * s };
            nsfb_plot_rectangle_fill(nsfb, &b, c);
        }
    }
}

static void
vp_draw_icon(nsfb_t *nsfb, int kind, int cx, int cy, nsfb_colour_t c)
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
        line = (nsfb_bbox_t) { cx - 7, cy - 7, cx + 7, cy + 7 };
        nsfb_plot_line(nsfb, &line, &pen);
        line = (nsfb_bbox_t) { cx + 7, cy - 7, cx - 7, cy + 7 };
        nsfb_plot_line(nsfb, &line, &pen);
        break;

    case VP_ICON_BACK10:
    case VP_ICON_FWD10: {
        int dir = (kind == VP_ICON_BACK10) ? -1 : 1;
        int tri[6];

        tri[0] = cx - 18 * dir; tri[1] = cy - 8;
        tri[2] = cx - 18 * dir; tri[3] = cy + 8;
        tri[4] = cx - 8 * dir;  tri[5] = cy;
        nsfb_plot_polygon(nsfb, tri, 3, c);
        tri[0] = cx - 8 * dir;  tri[1] = cy - 8;
        tri[2] = cx - 8 * dir;  tri[3] = cy + 8;
        tri[4] = cx + 2 * dir;  tri[5] = cy;
        nsfb_plot_polygon(nsfb, tri, 3, c);
        vp_draw_digit(nsfb, cx + 5, cy - 5, 1, 2, c);
        vp_draw_digit(nsfb, cx + 13, cy - 5, 0, 2, c);
        break;
    }

    case VP_ICON_VOLDN:
        b = (nsfb_bbox_t) { cx - 7, cy - 1, cx + 7, cy + 1 };
        nsfb_plot_rectangle_fill(nsfb, &b, c);
        break;

    case VP_ICON_VOLUP:
        b = (nsfb_bbox_t) { cx - 7, cy - 1, cx + 7, cy + 1 };
        nsfb_plot_rectangle_fill(nsfb, &b, c);
        b = (nsfb_bbox_t) { cx - 1, cy - 7, cx + 1, cy + 7 };
        nsfb_plot_rectangle_fill(nsfb, &b, c);
        break;

    default:
        break;
    }
}

static int
vp_icon_draw(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
    struct vp_icon_btn *btn = fbtk_get_userpw(widget);
    nsfb_t *nsfb = fbtk_get_nsfb(widget);
    nsfb_bbox_t bb;
    nsfb_colour_t face, edge, ink;
    int kind;

    (void)cbi;

    if (btn == NULL || nsfb == NULL || !fbtk_get_bbox(widget, &bb))
        return 0;
    kind = btn->kind;

    nsfb_plot_set_clip(nsfb, &bb);
    nsfb_plot_rectangle_fill(nsfb, &bb, VP_PANEL);

    if (kind == VP_ICON_PLAYPAUSE || kind == VP_ICON_BACK10 ||
            kind == VP_ICON_FWD10) {
        face = VP_TOOL_FACE;
        edge = FB_3DS_TOOL_FACE;
        ink = VP_TOOL_INK;
    } else if (kind == VP_ICON_CLOSE) {
        face = VP_PANEL_DARK;
        edge = VP_BUTTON_EDGE;
        ink = VP_MUTED;
    } else {
        face = VP_BUTTON;
        edge = VP_BUTTON_EDGE;
        ink = VP_TEXT;
    }

    if (kind == VP_ICON_PLAYPAUSE) {
        nsfb_bbox_t circle = { bb.x0 + 2, bb.y0 + 2, bb.x1 - 2, bb.y1 - 2 };
        nsfb_plot_ellipse_fill(nsfb, &circle, face);
    } else {
        vp_fill_round(nsfb, bb.x0 + 1, bb.y0 + 1,
                bb.x1 - bb.x0 - 2, bb.y1 - bb.y0 - 2, 7, edge);
        vp_fill_round(nsfb, bb.x0 + 2, bb.y0 + 2,
                bb.x1 - bb.x0 - 4, bb.y1 - bb.y0 - 6, 6, face);
    }

    vp_draw_icon(nsfb, kind, (bb.x0 + bb.x1) / 2,
            (bb.y0 + bb.y1) / 2 - 1, ink);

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
    fbtk_set_text(v_time, text);
}

static void
vp_set_progress_frac(double frac)
{
    if (v_progress == NULL)
        return;
    if (frac < 0.0)
        frac = 0.0;
    if (frac > 1.0)
        frac = 1.0;
    if (fabs(frac - v_progress_frac) < 0.0005)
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
    nsfb_plot_rectangle_fill(nsfb, &bb, VP_PANEL);

    b = (nsfb_bbox_t) { x + 4, y + h / 2 - 3, x + w - 4, y + h / 2 + 3 };
    nsfb_plot_rectangle_fill(nsfb, &b, VP_TRACK);

    fillw = (int)((w - 8) * frac);
    if (fillw < 1) fillw = 1;
    b = (nsfb_bbox_t) { x + 4, y + h / 2 - 3,
            x + 4 + fillw, y + h / 2 + 3 };
    nsfb_plot_rectangle_fill(nsfb, &b, VP_ACCENT);

    thumbx = x + 4 + fillw;
    b = (nsfb_bbox_t) { thumbx - 5, y + h / 2 - 5,
            thumbx + 5, y + h / 2 + 5 };
    nsfb_plot_ellipse_fill(nsfb, &b, VP_WHITE);
    b = (nsfb_bbox_t) { thumbx - 3, y + h / 2 - 3,
            thumbx + 3, y + h / 2 + 3 };
    nsfb_plot_ellipse_fill(nsfb, &b, VP_ACCENT);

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
            snprintf(text, sizeof(text), "Downloading video... %d%%", pct);
            fbtk_set_text(v_status, text);
            vp_set_progress_frac((double)dlnow / (double)dltotal);
        }
    } else if (dlnow > 0) {
        int pct = (int)(dlnow / 1024);
        if (pct != v_dl_pct) {
            v_dl_pct = pct;
            snprintf(text, sizeof(text), "Downloading video... %d KB",
                    pct);
            fbtk_set_text(v_status, text);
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
        fbtk_set_text(v_status, v_error);
        fb_video_log("download: cannot create %s", v_dl_path);
        return false;
    }

    v_multi = curl_multi_init();
    v_easy = curl_easy_init();
    if (v_multi == NULL || v_easy == NULL) {
        vp_download_stop(true);
        snprintf(v_error, sizeof(v_error), "Could not start the download.");
        fbtk_set_text(v_status, v_error);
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
        fbtk_set_text(v_status, v_error);
        return false;
    }

    v_dl_bytes = 0;
    v_dl_pct = -1;
    v_loading = true;
    vp_set_progress_frac(0.0);
    fbtk_set_mapping(v_progress, true);
    fbtk_set_text(v_status, "Downloading video...");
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
    nsfb_plot_rectangle_fill(nsfb, &box, VP_BG);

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

            if (ox == 0 && img_w == VP_W && oy >= 0 &&
                    oy + img_h <= VP_TOP_H &&
                    nsfb_get_buffer(nsfb, &fb, &fb_stride) &&
                    fb != NULL && fb_stride >= img_w * 4) {
                uint8_t *dst = fb + (size_t)oy * (size_t)fb_stride;
                int y;

                for (y = 0; y < img_h; y++) {
                    memcpy(dst, pixels + (size_t)y * (size_t)img_w * 4,
                            (size_t)img_w * 4);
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
        /* Audio-only playback: draw a clean centered audio card + bars on the top screen. */
        int cx = VP_W / 2;
        int cy = VP_TOP_H / 2;
        int heights[5] = { 24, 48, 64, 40, 28 };
        int i;

        vp_fill_round(nsfb, cx - 72, cy - 52, 144, 104, 14, VP_PANEL_DARK);
        vp_fill_round(nsfb, cx - 68, cy - 48, 136, 96, 12, VP_PANEL);
        for (i = 0; i < 5; i++) {
            int bh = heights[i];
            int bx = cx - 44 + i * 20;
            nsfb_bbox_t bar = { bx, cy - bh / 2, bx + 10, cy + bh / 2 };
            nsfb_plot_rectangle_fill(nsfb, &bar, VP_ACCENT);
        }
    }

    nsfb_plot_set_clip(nsfb, NULL);
    nsfb_update(nsfb, &box);
    return 0;
}

static void
vp_update_volume_bar(void)
{
    float vol = 1.0f;
    int w;
    int pct;

    if (v_vol_fill == NULL)
        return;
    if (v_vm != NULL)
        vol = video_module_volume(v_vm);
    if (vol < 0.0f) vol = 0.0f;
    if (vol > 1.0f) vol = 1.0f;
    pct = (int)(vol * 100.0f + 0.5f);
    if (v_vol_label != NULL) {
        char text[24];

        snprintf(text, sizeof(text), "Vol %d%%", pct);
        fbtk_set_text(v_vol_label, text);
    }
    w = (int)(vol * 150.0f);
    w = vp_clamp(w, 1, 150);
    if (w == v_vol_width)
        return;
    v_vol_width = w;
    fbtk_set_pos_and_size(v_vol_fill, VP_BOT_X + 92, VP_BOT_Y + 168,
            w, 4);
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
    video_module_set_volume(v_vm, (float)frac);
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
    if (v_vol_track != NULL) fbtk_set_mapping(v_vol_track, show);
    if (v_vol_fill != NULL) fbtk_set_mapping(v_vol_fill, show);
    if (show)
        vp_update_volume_bar();
}

static bool
vp_build_overlay(struct gui_window *gw)
{
    fbtk_widget_t *fill;

    v_time_shown[0] = '\0';
    v_progress_frac = 0.0;
    v_seek_preview = 0.0;
    v_seek_drag = false;
    v_vol_width = -1;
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

    /* The lower screen holds the transport controls. */
    fill = fbtk_create_fill(v_window, VP_BOT_X, VP_BOT_Y,
            VP_BOT_W, VP_BOT_H, VP_PANEL);
    (void)fill;
    fbtk_create_fill(v_window, VP_BOT_X, VP_BOT_Y, VP_BOT_W, 2,
            VP_ACCENT);
    fbtk_create_fill(v_window, VP_BOT_X, VP_BOT_Y + VP_BOT_H - 2,
            VP_BOT_W, 2, VP_BUTTON_EDGE);

    v_title = fbtk_create_text(v_window, VP_BOT_X + 16, VP_BOT_Y + 8,
            236, 20, VP_PANEL, VP_TEXT, false);
    fbtk_set_text(v_title, "Video");

    v_btn_close = vp_icon_button(v_window, VP_BOT_X + 272,
            VP_BOT_Y + 8, 32, 28, &v_icon_close, vp_close_click);

    v_progress = fbtk_create_user(v_window, VP_BOT_X + 16,
            VP_BOT_Y + 38, VP_BOT_W - 32, 14, NULL);
    fbtk_set_handler(v_progress, FBTK_CBT_REDRAW, vp_seek_draw, NULL);
    fbtk_set_handler(v_progress, FBTK_CBT_CLICK, vp_seek_click, NULL);
    fbtk_set_handler(v_progress, FBTK_CBT_POINTERMOVE, vp_seek_move, NULL);
    fbtk_set_mapping(v_progress, false);

    v_time = fbtk_create_text(v_window, VP_BOT_X + 16, VP_BOT_Y + 52,
            VP_BOT_W - 32, 18, VP_PANEL, VP_TEXT, false);

    v_btn_back = vp_icon_button(v_window, VP_BOT_X + 48,
            VP_BOT_Y + 78, 56, 48, &v_icon_back, vp_back_click);
    v_play = vp_icon_button(v_window, VP_BOT_X + 116,
            VP_BOT_Y + 70, 88, 88, &v_icon_play, vp_play_click);
    v_btn_fwd = vp_icon_button(v_window, VP_BOT_X + 216,
            VP_BOT_Y + 78, 56, 48, &v_icon_fwd, vp_forward_click);

    v_vol_label = fbtk_create_text(v_window, VP_BOT_X + 16,
            VP_BOT_Y + 163, 72, 18, VP_PANEL, VP_MUTED, false);
    fbtk_set_text(v_vol_label, "Volume");

    v_vol_track = fbtk_create_fill(v_window, VP_BOT_X + 92,
            VP_BOT_Y + 167, 150, 6, VP_TRACK);
    v_vol_fill = fbtk_create_fill(v_window, VP_BOT_X + 92,
            VP_BOT_Y + 168, 1, 4, VP_ACCENT);
    fbtk_set_mapping(v_vol_fill, false);

    v_vol_hot = fbtk_create_user(v_window, VP_BOT_X + 92,
            VP_BOT_Y + 163, 150, 14, NULL);
    fbtk_set_handler(v_vol_hot, FBTK_CBT_CLICK, vp_vol_hot_click, NULL);

    v_btn_voldn = vp_icon_button(v_window, VP_BOT_X + 248,
            VP_BOT_Y + 159, 28, 24, &v_icon_voldn, vp_vol_down_click);
    v_btn_volup = vp_icon_button(v_window, VP_BOT_X + 280,
            VP_BOT_Y + 159, 28, 24, &v_icon_volup, vp_vol_up_click);

    v_status = fbtk_create_text(v_window, VP_BOT_X + 16,
            VP_BOT_Y + 187, VP_BOT_W - 32, 22, VP_PANEL, VP_TEXT, false);
    fbtk_set_text(v_status, "Opening video...");

    v_hint = fbtk_create_text(v_window, VP_BOT_X + 16,
            VP_BOT_Y + 212, VP_BOT_W - 32, 18, VP_PANEL, VP_MUTED, false);
    fbtk_set_text(v_hint, "B Close   L/R Seek   U/D Volume");

    /* Map only after all children exist, then request one child so fbtk sets
     * the window's "redraw children" flag as well. */
    fbtk_set_mapping(v_window, true);
    fbtk_request_redraw(v_time);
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

    if (v_title == NULL)
        return;
    if (path == NULL) {
        fbtk_set_text(v_title, "Video");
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
    fbtk_set_text(v_title, title[0] != '\0' ? title : "Video");
}

static bool
vp_attach(const char *path)
{
    v_vm = video_module_open(path);
    if (v_vm == NULL) {
        const char *err = video_module_error(NULL);
        snprintf(v_error, sizeof(v_error),
                "%s", (err != NULL && err[0] != '\0') ? err : "Could not open media.");
        fbtk_set_text(v_status, v_error);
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
    fbtk_set_text(v_status, "");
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
        fbtk_set_text(v_status, v_error);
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
    v_vol_track = NULL;
    v_vol_fill = NULL;
    v_vol_hot = NULL;
    v_controls_visible = false;
    v_vol_width = -1;

    if (v_root != NULL)
        fbtk_request_redraw(v_root);
    if (v_gw != NULL)
        fbtk_set_focus(v_gw->browser);
    v_root = NULL;
    v_gw = NULL;
}
