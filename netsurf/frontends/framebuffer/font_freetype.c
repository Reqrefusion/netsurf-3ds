/*
 * Copyright 2005 James Bursa <bursa@users.sourceforge.net>
 *           2008 Vincent Sanders <vince@simtec.co.uk>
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

#include "3ds/svc.h"
#include <assert.h>

#include <unistd.h>

#include <ft2build.h>
#include FT_CACHE_H

#include "netsurf/inttypes.h"
#include "utils/filepath.h"
#include "utils/utf8.h"
#include "utils/log.h"
#include "utils/nsoption.h"
#include "netsurf/utf8.h"
#include "netsurf/layout.h"
#include "netsurf/browser.h"
#include "netsurf/plot_style.h"

#include "framebuffer/gui.h"
#include "framebuffer/font.h"
#include "framebuffer/findfile.h"

#include "css/utils.h"

/* glyph cache minimum size */
#define CACHE_MIN_SIZE (100 * 1024)

#define BOLD_WEIGHT 700

static FT_Library library; 
static FTC_Manager ft_cmanager;
static FTC_CMapCache ft_cmap_cache ;
static FTC_ImageCache ft_image_cache;

int ft_load_type;

/* Metrics only. Never retain a glyph owned by FreeType's evictable cache. */
struct fb_metrics {
	FTC_ScalerRec scaler;
	FT_Int32 mode;
	unsigned int known[4];
	int advance[128];
	/* Direct-mapped non-ASCII entries carry the full code point. */
	struct { uint32_t code; int width; } extra[128];
	unsigned used;
};
static struct fb_metrics metrics[32];

/* cache manager faceID data to create freetype faceid on demand */
typedef struct fb_faceid_s {
        char *fontfile; /* path to font */
        int index; /* index of font */
        int cidx; /* character map index for unicode */
#ifdef __3DS__
	FT_StreamRec stream;
#endif
} fb_faceid_t;


enum fb_face_e {
	FB_FACE_SANS_SERIF = 0,
	FB_FACE_SANS_SERIF_BOLD,
	FB_FACE_SANS_SERIF_ITALIC,
	FB_FACE_SANS_SERIF_ITALIC_BOLD,
	FB_FACE_SERIF,
	FB_FACE_SERIF_BOLD,
	FB_FACE_MONOSPACE,
	FB_FACE_MONOSPACE_BOLD,
	FB_FACE_CURSIVE,
	FB_FACE_FANTASY,
	FB_FACE_COUNT
};

/* defines for accesing the faces */
#define FB_FACE_DEFAULT 0

static fb_faceid_t *fb_faces[FB_FACE_COUNT];
/* Optional fallback face for scripts the DejaVu family does not cover
 * (Japanese/Chinese in the Nintendo NTLG face). */
static fb_faceid_t *fb_fallback_faces[2];

#ifdef __3DS__
/* FreeType seeks between the cmap, loca, metrics and glyph tables.
 * Share a bounded read cache across faces instead of issuing small
 * filesystem requests for each glyph. */
#define FONT_PAGE_BYTES 4096u
struct font_page {
	FT_Stream owner;
	unsigned long offset;
	unsigned used;
	unsigned char bytes[FONT_PAGE_BYTES];
};
static struct font_page font_pages[32][4];

static unsigned long font_read(FT_Stream stream, unsigned long offset,
		unsigned char *buffer, unsigned long count)
{
	static unsigned tick;
	if (count == 0)
		return offset > stream->size;
	if (offset >= stream->size)
		return 0;
	if (count > stream->size - offset)
		count = stream->size - offset;

	unsigned long copied = 0;
	while (copied < count) {
		unsigned long base = offset & ~(FONT_PAGE_BYTES - 1UL);
		unsigned set = ((base / FONT_PAGE_BYTES) ^
				((uintptr_t)stream >> 5)) % 32;
		struct font_page *page = &font_pages[set][0];
		for (unsigned i = 0; i < 4; i++) {
			struct font_page *entry = &font_pages[set][i];
			if (entry->owner == stream && entry->offset == base) {
				page = entry;
				break;
			}
			if (!entry->owner || entry->used < page->used)
				page = entry;
		}
		unsigned long size = stream->size - base;
		if (size > FONT_PAGE_BYTES)
			size = FONT_PAGE_BYTES;
		if (page->owner != stream || page->offset != base) {
			FILE *fp = stream->descriptor.pointer;
			page->owner = NULL;
			if (fseek(fp, base, SEEK_SET) ||
			    fread(page->bytes, 1, size, fp) != size)
				break;
			page->owner = stream;
			page->offset = base;
		}
		page->used = ++tick;
		unsigned long part = size - (offset - base);
		if (part > count - copied)
			part = count - copied;
		memcpy(buffer + copied, page->bytes + (offset - base), part);
		copied += part;
		offset += part;
	}
	return copied;
}

static void font_close(FT_Stream stream)
{
	for (unsigned i = 0; i < 32; i++)
		for (unsigned j = 0; j < 4; j++)
			if (font_pages[i][j].owner == stream)
				font_pages[i][j].owner = NULL;
	if (stream->descriptor.pointer) {
		fclose(stream->descriptor.pointer);
		stream->descriptor.pointer = NULL;
	}
}

static FT_Error font_open(FT_Library library, fb_faceid_t *id, FT_Face *face)
{
	FILE *file = fopen(id->fontfile, "rb");
	if (!file)
		return FT_Err_Cannot_Open_Resource;
	long length = fseek(file, 0, SEEK_END) ? -1 : ftell(file);
	if (length <= 0) {
		fclose(file);
		return FT_Err_Cannot_Open_Resource;
	}
	id->stream = (FT_StreamRec){ .size = (unsigned long)length,
			.read = font_read, .close = font_close };
	id->stream.descriptor.pointer = file;
	FT_Open_Args args = { .flags = FT_OPEN_STREAM, .stream = &id->stream };
	return FT_Open_Face(library, &args, id->index, face);
}
#endif

/**
 * map cache manager handle to face id
 */
static FT_Error
ft_face_requester(FTC_FaceID face_id,
		  FT_Library  library,
		  FT_Pointer request_data,
		  FT_Face *face )
{
        FT_Error error;
        fb_faceid_t *fb_face = (fb_faceid_t *)face_id;
        int cidx;

        if(access(fb_face->fontfile, F_OK) != 0){
                NSLOG(netsurf, INFO, "Could not find font, file %s doesn't exist",fb_face->fontfile);
                return 1;
        }

#ifdef __3DS__
        error = font_open(library, fb_face, face);
#else
        error = FT_New_Face(library, fb_face->fontfile, fb_face->index, face);
#endif
        if (error) {
                NSLOG(netsurf, INFO, "Could not find font (code %d)", error);
        } else {

                error = FT_Select_Charmap(*face, FT_ENCODING_UNICODE);
                if (error) {
                        NSLOG(netsurf, INFO,
                              "Could not select charmap (code %d)", error);
                        FT_Done_Face(*face);
                        *face = NULL;
                } else {
                        for (cidx = 0; cidx < (*face)->num_charmaps; cidx++) {
                                if ((*face)->charmap == (*face)->charmaps[cidx]) {
                                        fb_face->cidx = cidx;
                                        break;
                                }
                        }
                }
        }
        NSLOG(netsurf, INFO, "Loaded face from %s", fb_face->fontfile);
        

        return error;
}

/**
 * create new framebuffer face and cause it to be loaded to check its ok
 */
static fb_faceid_t *
fb_new_face(const char *option, const char *resname, const char *fontname)
{
        fb_faceid_t *newf;
        FT_Error error;
        FT_Face aface;
	char buf[PATH_MAX];

        newf = calloc(1, sizeof(fb_faceid_t));

        if (option != NULL) {
                newf->fontfile = strdup(option);
        } else {
		filepath_sfind(respaths, buf, fontname);
                newf->fontfile = strdup(buf);
        }
        NSLOG(netsurf,INFO,"Looking for font in %s",newf->fontfile);

        error = FTC_Manager_LookupFace(ft_cmanager, (FTC_FaceID)newf, &aface);
        if (error) {
                NSLOG(netsurf, INFO, "Could not find font face %s (code %d)",
                      fontname, error);
                free(newf->fontfile);
                free(newf);
                newf = NULL;
        }
        NSLOG(netsurf,INFO,"done!");

        return newf;
}

static fb_faceid_t *
fb_new_face_path(const char *path)
{
	fb_faceid_t *newf;
	FT_Face aface;

	if (path == NULL || path[0] == '\0')
		return NULL;

	newf = calloc(1, sizeof(fb_faceid_t));
	if (newf == NULL)
		return NULL;
	newf->fontfile = strdup(path);
	if (newf->fontfile == NULL) {
		free(newf);
		return NULL;
	}
	if (FTC_Manager_LookupFace(ft_cmanager, (FTC_FaceID)newf,
			&aface) != 0) {
		free(newf->fontfile);
		free(newf);
		return NULL;
	}
	NSLOG(netsurf, INFO, "Loaded fallback font %s", path);
	return newf;
}

/* exported interface documented in framebuffer/font.h */
bool fb_font_init(void)
{
        FT_Error error;
        FT_ULong max_cache_size;
        FT_UInt max_faces = 16;
	fb_faceid_t *fb_face;

        /* freetype library initialise */
        error = FT_Init_FreeType( &library ); 
        if (error) {
                NSLOG(netsurf, INFO,
                      "Freetype could not initialised (code %d)", error);
                return false;
        }

        /* set the Glyph cache size up */
        max_cache_size = nsoption_int(fb_font_cachesize) * 1024; 

	if (max_cache_size < CACHE_MIN_SIZE) {
		max_cache_size = CACHE_MIN_SIZE;
	}

        /* cache manager initialise */
        error = FTC_Manager_New(library, 
                                max_faces, 
                                0, 
                                max_cache_size, 
                                ft_face_requester, 
                                NULL, 
                                &ft_cmanager);
        if (error) {
                NSLOG(netsurf, INFO,
                      "Freetype could not initialise cache manager (code %d)",
                      error);
                FT_Done_FreeType(library);
                return false;
        }

        error = FTC_CMapCache_New(ft_cmanager, &ft_cmap_cache);

        error = FTC_ImageCache_New(ft_cmanager, &ft_image_cache);

	/* need to obtain the generic font faces */

	/* Start with the sans serif font */
	fb_face = fb_new_face(nsoption_charp(fb_face_sans_serif),
			      "sans_serif.ttf",
			      NETSURF_FB_FONT_SANS_SERIF);
	if (fb_face == NULL) {
		/* The sans serif font is the default and must be found. */
                NSLOG(netsurf, INFO, "Could not find the default font");
                FTC_Manager_Done(ft_cmanager);
                FT_Done_FreeType(library);
                return false;
        } else {
		fb_faces[FB_FACE_SANS_SERIF] = fb_face;
	}

	/* Bold sans serif face */
	fb_face = fb_new_face(nsoption_charp(fb_face_sans_serif_bold),
                            "sans_serif_bold.ttf",
                            NETSURF_FB_FONT_SANS_SERIF_BOLD);
	if (fb_face == NULL) {
		/* seperate bold face unavailabe use the normal weight version */
		fb_faces[FB_FACE_SANS_SERIF_BOLD] = fb_faces[FB_FACE_SANS_SERIF];
	} else {
		fb_faces[FB_FACE_SANS_SERIF_BOLD] = fb_face;
	}

	/* Italic sans serif face */
	fb_face = fb_new_face(nsoption_charp(fb_face_sans_serif_italic),
			      "sans_serif_italic.ttf",
			      NETSURF_FB_FONT_SANS_SERIF_ITALIC);
	if (fb_face == NULL) {
		/* seperate italic face unavailabe use the normal weight version */
		fb_faces[FB_FACE_SANS_SERIF_ITALIC] = fb_faces[FB_FACE_SANS_SERIF];
	} else {
		fb_faces[FB_FACE_SANS_SERIF_ITALIC] = fb_face;
	}

	/* Bold italic sans serif face */
	fb_face = fb_new_face(nsoption_charp(fb_face_sans_serif_italic_bold), 
			      "sans_serif_italic_bold.ttf",
			      NETSURF_FB_FONT_SANS_SERIF_ITALIC_BOLD);
	if (fb_face == NULL) {
		/* seperate italic face unavailabe use the normal weight version */
		fb_faces[FB_FACE_SANS_SERIF_ITALIC_BOLD] = fb_faces[FB_FACE_SANS_SERIF];
	} else {
		fb_faces[FB_FACE_SANS_SERIF_ITALIC_BOLD] = fb_face;
	}

	/* serif face */
	fb_face = fb_new_face(nsoption_charp(fb_face_serif),
                            "serif.ttf",
			      NETSURF_FB_FONT_SERIF);
	if (fb_face == NULL) {
		/* serif face unavailabe use the default */
		fb_faces[FB_FACE_SERIF] = fb_faces[FB_FACE_SANS_SERIF];
	} else {
		fb_faces[FB_FACE_SERIF] = fb_face;
	}

	/* bold serif face*/
	fb_face = fb_new_face(nsoption_charp(fb_face_serif_bold),
			      "serif_bold.ttf",
			      NETSURF_FB_FONT_SERIF_BOLD);
	if (fb_face == NULL) {
		/* bold serif face unavailabe use the normal weight */
		fb_faces[FB_FACE_SERIF_BOLD] = fb_faces[FB_FACE_SERIF];
	} else {
		fb_faces[FB_FACE_SERIF_BOLD] = fb_face;
	}


	/* monospace face */
	fb_face = fb_new_face(nsoption_charp(fb_face_monospace),
			      "monospace.ttf",
			      NETSURF_FB_FONT_MONOSPACE);
	if (fb_face == NULL) {
		/* serif face unavailabe use the default */
		fb_faces[FB_FACE_MONOSPACE] = fb_faces[FB_FACE_SANS_SERIF];
	} else {
		fb_faces[FB_FACE_MONOSPACE] = fb_face;
	}

	/* bold monospace face*/
	fb_face = fb_new_face(nsoption_charp(fb_face_monospace_bold),
			      "monospace_bold.ttf",
			      NETSURF_FB_FONT_MONOSPACE_BOLD);
	if (fb_face == NULL) {
		/* bold serif face unavailabe use the normal weight */
		fb_faces[FB_FACE_MONOSPACE_BOLD] = fb_faces[FB_FACE_MONOSPACE];
	} else {
		fb_faces[FB_FACE_MONOSPACE_BOLD] = fb_face;
	}

	/* cursive face */
	fb_face = fb_new_face(nsoption_charp(fb_face_cursive),
			      "cursive.ttf",
			      NETSURF_FB_FONT_CURSIVE);
	if (fb_face == NULL) {
		/* cursive face unavailabe use the default */
		fb_faces[FB_FACE_CURSIVE] = fb_faces[FB_FACE_SANS_SERIF];
	} else {
		fb_faces[FB_FACE_CURSIVE] = fb_face;
	}

	/* fantasy face */
	fb_face = fb_new_face(nsoption_charp(fb_face_fantasy),
			      "fantasy.ttf",
			      NETSURF_FB_FONT_FANTASY);
	if (fb_face == NULL) {
		/* fantasy face unavailabe use the default */
		fb_faces[FB_FACE_FANTASY] = fb_faces[FB_FACE_SANS_SERIF];
	} else {
		fb_faces[FB_FACE_FANTASY] = fb_face;
	}

	/* Optional wide-script fallback. */
	{
		char buf[PATH_MAX];

		if (filepath_sfind(respaths, buf, "fallback.ttf") != NULL)
			fb_fallback_faces[0] = fb_new_face_path(buf);
		if (filepath_sfind(respaths, buf, "NanumGothic-Regular.ttf") != NULL)
			fb_fallback_faces[1] = fb_new_face_path(buf);
	}

        
        /* set the default render mode */
        if (nsoption_bool(fb_font_monochrome) == true)
                ft_load_type = FT_LOAD_MONOCHROME; /* faster but less pretty */
        else
                ft_load_type = 0;
        
        svcSleepThread(1000);

        return true;
}

/* exported interface documented in framebuffer/font.h */
bool fb_font_finalise(void)
{
	memset(metrics, 0, sizeof(metrics));
	int i, j;

        FTC_Manager_Done(ft_cmanager);
        FT_Done_FreeType(library);

	for (i = 0; i < FB_FACE_COUNT; i++) {
		if (fb_faces[i] == NULL)
			continue;

		/* Unset any faces that duplicate this one */
		for (j = i + 1; j < FB_FACE_COUNT; j++) {
			if (fb_faces[i] == fb_faces[j])
				fb_faces[j] = NULL;
		}

		free(fb_faces[i]->fontfile);
		free(fb_faces[i]);

		fb_faces[i] = NULL;
	}

	for (size_t k = 0; k < sizeof(fb_fallback_faces) / sizeof(*fb_fallback_faces); k++) {
		if (fb_fallback_faces[k] == NULL)
			continue;
		free(fb_fallback_faces[k]->fontfile);
		free(fb_fallback_faces[k]);
		fb_fallback_faces[k] = NULL;
	}

        return true;
}

/**
 * fill freetype scalar
 */
static void fb_fill_scalar(const plot_font_style_t *fstyle, FTC_Scaler srec)
{
        int selected_face = FB_FACE_DEFAULT;

	switch (fstyle->family) {
                                
	case PLOT_FONT_FAMILY_SERIF:
		if (fstyle->weight >= BOLD_WEIGHT) {
                        selected_face = FB_FACE_SERIF_BOLD;
		} else {
                        selected_face = FB_FACE_SERIF;
                }
		break;

	case PLOT_FONT_FAMILY_MONOSPACE:
		if (fstyle->weight >= BOLD_WEIGHT) {
			selected_face = FB_FACE_MONOSPACE_BOLD;
		} else {
			selected_face = FB_FACE_MONOSPACE;
                }
		break;

	case PLOT_FONT_FAMILY_CURSIVE:
                selected_face = FB_FACE_CURSIVE;
		break;

	case PLOT_FONT_FAMILY_FANTASY:
                selected_face = FB_FACE_FANTASY;
		break;

	case PLOT_FONT_FAMILY_SANS_SERIF:
	default:
		if ((fstyle->flags & FONTF_ITALIC) || 
		    (fstyle->flags & FONTF_OBLIQUE)) {
			if (fstyle->weight >= BOLD_WEIGHT) {
                                selected_face = FB_FACE_SANS_SERIF_ITALIC_BOLD;
			} else {
                                selected_face = FB_FACE_SANS_SERIF_ITALIC;
			}
		} else {
			if (fstyle->weight >= BOLD_WEIGHT) {
                                selected_face = FB_FACE_SANS_SERIF_BOLD;
                        } else {
                                selected_face = FB_FACE_SANS_SERIF;
			}
                }
	}

        srec->face_id = (FTC_FaceID)fb_faces[selected_face];

	srec->width = srec->height = (fstyle->size * 64) / PLOT_STYLE_SCALE;
	/* Match compact handheld sans metrics for both measurement and paint. */
	if ((fstyle->flags & FONTF_WEB_TEXT) && fstyle->family == PLOT_FONT_FAMILY_SANS_SERIF)
		srec->width = srec->height * (fstyle->weight >= BOLD_WEIGHT ? 85 : 92) / 100;
	if ((fstyle->flags & FONTF_WEB_TEXT) && fstyle->stretch_percent >= 10 &&
	    fstyle->stretch_percent <= 400)
		srec->width = (srec->width * fstyle->stretch_percent + 50) / 100;
	srec->pixel = 0;

	srec->x_res = srec->y_res = browser_get_dpi();
}

static FT_Int32 fb_load_mode(const plot_font_style_t *fstyle)
{
        FT_Int32 mode = ft_load_type;
	if ((fstyle->flags & FONTF_WEB_TEXT) && (fstyle->flags & FONTF_WEB_PRECISE))
		mode = FT_LOAD_NO_HINTING;
	else if (fstyle->flags & FONTF_WEB_TEXT)
		mode = FT_LOAD_TARGET_LIGHT;
	else if (fstyle->flags & FB_FONT_FLAG_ANTIALIAS)
		mode = FT_LOAD_TARGET_NORMAL;

	return mode;
}

static struct fb_metrics *fb_metrics_for(const plot_font_style_t *style)
{
	FTC_ScalerRec s;
	FT_Int32 mode = fb_load_mode(style);
	fb_fill_scalar(style, &s);
	/* Keep sizes and weights that alternate on a line from evicting
	 * each other. Typically the previous scaler matches immediately. */
	static unsigned tick, last;
	struct fb_metrics *oldest = &metrics[0];
	unsigned victim = 0;
	for (unsigned i = 0; i < 32; i++) {
		unsigned index = (last + i) % 32;
		struct fb_metrics *row = &metrics[index];
		if (row->scaler.face_id == s.face_id && row->mode == mode &&
		    row->scaler.width == s.width && row->scaler.height == s.height &&
		    row->scaler.x_res == s.x_res && row->scaler.y_res == s.y_res) {
			last = index;
			row->used = ++tick;
			return row;
		}
		if (row->used < oldest->used) {
			oldest = row;
			victim = index;
		}
	}
	memset(oldest, 0, sizeof(*oldest));
	last = victim;
	oldest->used = ++tick;
	oldest->scaler = s;
	oldest->mode = mode;
	return oldest;
}

/* Resolve fallback identically for measuring and drawing. */
static FT_UInt fb_glyph_index(FTC_Scaler scaler, uint32_t ucs4)
{
	fb_faceid_t *fb_face = (fb_faceid_t *)scaler->face_id;
	FT_UInt glyph_index;
	glyph_index = FTC_CMapCache_Lookup(ft_cmap_cache, scaler->face_id,
			fb_face->cidx, ucs4);

	for (size_t k = 0; glyph_index == 0 &&
	     k < sizeof(fb_fallback_faces) / sizeof(*fb_fallback_faces); k++) {
		fb_faceid_t *fb_fallback_face = fb_fallback_faces[k];
		FT_UInt fallback_index;
		if (!fb_fallback_face)
			continue;

		fallback_index = FTC_CMapCache_Lookup(ft_cmap_cache,
				(FTC_FaceID)fb_fallback_face,
				fb_fallback_face->cidx, ucs4);
		if (fallback_index != 0) {
			glyph_index = fallback_index;
			scaler->face_id = (FTC_FaceID)fb_fallback_face;
		}
	}

	return glyph_index;
}

/* exported interface documented in framebuffer/freetype_font.h */
FT_Glyph fb_getglyph(const plot_font_style_t *fstyle, uint32_t ucs4)
{
        FT_UInt glyph_index;
        FTC_ScalerRec srec;
        FT_Glyph glyph;
        FT_Error error;
        FT_Int32 mode = fb_load_mode(fstyle);
        fb_fill_scalar(fstyle, &srec);

        glyph_index = fb_glyph_index(&srec, ucs4);
        // 3DS has problem here...
        error = FTC_ImageCache_LookupScaler(ft_image_cache, 
                                            &srec, 
                                            FT_LOAD_RENDER | 
                                            FT_LOAD_FORCE_AUTOHINT | 
                                            mode,
                                            glyph_index, 
                                            &glyph, 
                                            NULL);

	// trec.face_id = srec.face_id;
	// if (srec.pixel) {
	// 	trec.width = srec.width;
	// 	trec.height = srec.height;
	// } else {
	// 	/* Convert from 1/64 pts to pixels */
	// 	trec.width = srec.width * nscss_screen_dpi / 64 / srec.x_res;
	// 	trec.height = srec.height * nscss_screen_dpi / 64 / srec.y_res;
	// }
	// trec.flags = FT_LOAD_RENDER | FT_LOAD_FORCE_AUTOHINT | ft_load_type;

	// error = FTC_ImageCache_Lookup(ft_image_cache,
	// 			      &trec,
	// 			      glyph_index,
	// 			      &glyph,
	// 			      NULL);

	if (error != 0)
		return NULL;

        return glyph;
}


static inline int fb_advance(const plot_font_style_t *style,
		struct fb_metrics *row, uint32_t cp)
{
	unsigned mask = 1u << (cp & 31);
	if (cp < 128 && (row->known[cp >> 5] & mask))
		return row->advance[cp];

	unsigned slot = cp % 128;
	if (cp >= 128 && row->extra[slot].code == cp)
		return row->extra[slot].width;

	/* Keep the same size and hinting flags as drawing. Advance is
	 * in 26.6 units on the slot, versus 16.16 on an FT_Glyph. */
	FTC_ScalerRec scaler = row->scaler;
	FT_UInt index = fb_glyph_index(&scaler, cp);
	FT_Size size;
	int advance;
	if (FTC_Manager_LookupSize(ft_cmanager, &scaler, &size) == 0 &&
	    FT_Load_Glyph(size->face, index,
			FT_LOAD_FORCE_AUTOHINT | row->mode) == 0) {
		advance = size->face->glyph->advance.x >> 6;
	} else {
		FT_Glyph glyph = fb_getglyph(style, cp);
		if (!glyph)
			return 0;
		advance = glyph->advance.x >> 16;
	}
	if (cp < 128) {
		row->advance[cp] = advance;
		row->known[cp >> 5] |= mask;
	} else {
		row->extra[slot].code = cp;
		row->extra[slot].width = advance;
	}
	return advance;
}

nserror
fb_font_width(const plot_font_style_t *fstyle,
                         const char *string, size_t length,
                         int *width)
{
        uint32_t ucs4;
        size_t nxtchr = 0;
        struct fb_metrics *row = fb_metrics_for(fstyle);

        *width = 0;
        while (nxtchr < length) {
                ucs4 = (uint8_t)string[nxtchr] < 128 ? (uint8_t)string[nxtchr] :
                        utf8_to_ucs4(string + nxtchr, length - nxtchr);
                nxtchr = (uint8_t)string[nxtchr] < 128 ? nxtchr + 1 :
                        utf8_next(string, length, nxtchr);


                *width += fb_advance(fstyle, row, ucs4);
        }
	return NSERROR_OK;
}


/* exported interface documented in framebuffer/freetype_font.h */
nserror
fb_font_position(const plot_font_style_t *fstyle,
		const char *string, size_t length,
		int x, size_t *char_offset, int *actual_x)
{
        uint32_t ucs4;
        size_t nxtchr = 0;
        struct fb_metrics *row = fb_metrics_for(fstyle);
        int prev_x = 0;

        *actual_x = 0;
        while (nxtchr < length) {
                ucs4 = (uint8_t)string[nxtchr] < 128 ? (uint8_t)string[nxtchr] :
                        utf8_to_ucs4(string + nxtchr, length - nxtchr);


                *actual_x += fb_advance(fstyle, row, ucs4);
                if (*actual_x > x)
                        break;

                prev_x = *actual_x;
                nxtchr = (uint8_t)string[nxtchr] < 128 ? nxtchr + 1 :
                        utf8_next(string, length, nxtchr);
        }

        /* choose nearest of previous and last x */
        if (abs(*actual_x - x) > abs(prev_x - x))
                *actual_x = prev_x;

        *char_offset = nxtchr;
	return NSERROR_OK;
}


/**
 * Find where to split a string to make it fit a width.
 *
 * \param  fstyle       style for this text
 * \param  string       UTF-8 string to measure
 * \param  length       length of string, in bytes
 * \param  x            width available
 * \param  char_offset  updated to offset in string of actual_x, [1..length]
 * \param  actual_x     updated to x coordinate of character closest to x
 * \return  true on success, false on error and error reported
 *
 * On exit, char_offset indicates first character after split point.
 *
 * Note: char_offset of 0 should never be returned.
 *
 *   Returns:
 *     char_offset giving split point closest to x, where actual_x <= x
 *   else
 *     char_offset giving split point closest to x, where actual_x > x
 *
 * Returning char_offset == length means no split possible
 */
static nserror
fb_font_split(const plot_font_style_t *fstyle,
		const char *string, size_t length,
		int x, size_t *char_offset, int *actual_x)
{
        uint32_t ucs4;
        size_t nxtchr = 0;
        int last_space_x = 0;
        int last_space_idx = 0;
        struct fb_metrics *row = fb_metrics_for(fstyle);

        *actual_x = 0;
        while (nxtchr < length) {
                ucs4 = (uint8_t)string[nxtchr] < 128 ? (uint8_t)string[nxtchr] :
                        utf8_to_ucs4(string + nxtchr, length - nxtchr);


                if (ucs4 == 0x20) {
                        last_space_x = *actual_x;
                        last_space_idx = nxtchr;
                }

                *actual_x += fb_advance(fstyle, row, ucs4);
                if (*actual_x > x && last_space_idx != 0) {
                        /* string has exceeded available width and we've
                         * found a space; return previous space */
                        *actual_x = last_space_x;
                        *char_offset = last_space_idx;
                        return NSERROR_OK;
                }

                nxtchr = (uint8_t)string[nxtchr] < 128 ? nxtchr + 1 :
                        utf8_next(string, length, nxtchr);
        }

        *char_offset = nxtchr;

	return NSERROR_OK;
}

static struct gui_layout_table layout_table = {
	.width = fb_font_width,
	.position = fb_font_position,
	.split = fb_font_split,
};

struct gui_layout_table *framebuffer_layout_table = &layout_table;


struct gui_utf8_table *framebuffer_utf8_table = NULL;

/*
 * Local Variables:
 * c-basic-offset:8
 * End:
 */
