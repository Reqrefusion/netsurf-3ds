/*
 * Generic content handler for image/avif using FFmpeg + libdav1d.
 * Image cache handling is performed by the generic NetSurf image_cache.
 */

#ifdef WITH_AVIF

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>

#include "utils/utils.h"
#include "utils/log.h"
#include "utils/messages.h"
#include "netsurf/bitmap.h"
#include "content/llcache.h"
#include "content/content_protected.h"
#include "content/content_factory.h"
#include "desktop/gui_internal.h"
#include "desktop/bitmap.h"

#include "image/image_cache.h"
#include "image/avif.h"

struct avif_mem_io {
	const uint8_t *data;
	size_t size;
	size_t pos;
};

static int
avif_io_read(void *opaque, uint8_t *buf, int buf_size)
{
	struct avif_mem_io *io = opaque;
	size_t rem;

	if (io->pos >= io->size)
		return AVERROR_EOF;
	rem = io->size - io->pos;
	if ((size_t)buf_size > rem)
		buf_size = (int)rem;
	memcpy(buf, io->data + io->pos, (size_t)buf_size);
	io->pos += (size_t)buf_size;
	return buf_size;
}

static int64_t
avif_io_seek(void *opaque, int64_t offset, int whence)
{
	struct avif_mem_io *io = opaque;
	int64_t np;

	if (whence == AVSEEK_SIZE)
		return (int64_t)io->size;
	if (whence == SEEK_SET)
		np = offset;
	else if (whence == SEEK_CUR)
		np = (int64_t)io->pos + offset;
	else if (whence == SEEK_END)
		np = (int64_t)io->size + offset;
	else
		return AVERROR(EINVAL);

	if (np < 0)
		return AVERROR(EINVAL);
	if ((size_t)np > io->size)
		np = (int64_t)io->size;
	io->pos = (size_t)np;
	return np;
}

static uint32_t
avif_be32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) |
	       ((uint32_t)p[1] << 16) |
	       ((uint32_t)p[2] << 8)  |
	       ((uint32_t)p[3]);
}

/* Fast ISOBMFF 'ispe' (Image Spatial Extents) probe for instant width/height
 * during avif_convert() without decoding the AV1 bitstream yet. */
static bool
avif_probe_ispe(const uint8_t *data, size_t size, int *w_out, int *h_out)
{
	size_t i;

	if (data == NULL || size < 24)
		return false;
	if (memcmp(data + 4, "ftyp", 4) != 0)
		return false;

	for (i = 12; i + 20 <= size; i++) {
		if (data[i + 4] == 'i' && data[i + 5] == 's' &&
		    data[i + 6] == 'p' && data[i + 7] == 'e') {
			uint32_t box_sz = avif_be32(data + i);
			uint32_t ver_flags = avif_be32(data + i + 8);
			uint32_t w = avif_be32(data + i + 12);
			uint32_t h = avif_be32(data + i + 16);

			if (box_sz == 20 && ver_flags == 0 &&
			    w > 0 && w <= 16384 && h > 0 && h <= 16384) {
				*w_out = (int)w;
				*h_out = (int)h;
				return true;
			}
		}
	}
	return false;
}

static bool
avif_decode_stream_frame(AVFormatContext *fmt, int stream_idx, AVFrame *frm)
{
	AVStream *st;
	const AVCodec *codec;
	AVCodecContext *dec = NULL;
	AVPacket *pkt = NULL;
	bool ok = false;
	int ret;

	if (stream_idx < 0 || (unsigned)stream_idx >= fmt->nb_streams)
		return false;

	st = fmt->streams[stream_idx];
	codec = avcodec_find_decoder(st->codecpar->codec_id);
	if (codec == NULL)
		return false;

	dec = avcodec_alloc_context3(codec);
	if (dec == NULL)
		return false;

	if (avcodec_parameters_to_context(dec, st->codecpar) < 0)
		goto out;
	dec->thread_count = 1;
	dec->thread_type = 0;
	if (avcodec_open2(dec, codec, NULL) < 0)
		goto out;

	pkt = av_packet_alloc();
	if (pkt == NULL)
		goto out;

	avio_seek(fmt->pb, 0, SEEK_SET);
	avformat_seek_file(fmt, stream_idx, INT64_MIN, 0, INT64_MAX, 0);

	while (av_read_frame(fmt, pkt) >= 0) {
		if (pkt->stream_index == stream_idx) {
			ret = avcodec_send_packet(dec, pkt);
			av_packet_unref(pkt);
			if (ret >= 0 || ret == AVERROR(EAGAIN)) {
				ret = avcodec_receive_frame(dec, frm);
				if (ret == 0) {
					ok = true;
					break;
				}
			}
		} else {
			av_packet_unref(pkt);
		}
	}

	if (!ok) {
		avcodec_send_packet(dec, NULL);
		if (avcodec_receive_frame(dec, frm) == 0)
			ok = true;
	}

out:
	if (pkt != NULL)
		av_packet_free(&pkt);
	if (dec != NULL)
		avcodec_free_context(&dec);
	return ok;
}

static nserror
avif_create(const content_handler *handler,
	    lwc_string *imime_type,
	    const struct http_parameter *params,
	    llcache_handle *llcache,
	    const char *fallback_charset,
	    bool quirks,
	    struct content **c)
{
	struct content *avif_c;
	nserror res;

	avif_c = calloc(1, sizeof(struct content));
	if (avif_c == NULL)
		return NSERROR_NOMEM;

	res = content__init(avif_c, handler, imime_type, params,
			    llcache, fallback_charset, quirks);
	if (res != NSERROR_OK) {
		free(avif_c);
		return res;
	}

	*c = avif_c;
	return NSERROR_OK;
}

static struct bitmap *
avif_cache_convert(struct content *c)
{
	const uint8_t *source_data;
	size_t source_size;
	struct avif_mem_io io;
	unsigned char *iobuf = NULL;
	AVIOContext *avio = NULL;
	AVFormatContext *fmt = NULL;
	AVFrame *color_frm = NULL;
	AVFrame *alpha_frm = NULL;
	struct SwsContext *sws = NULL;
	struct bitmap *bitmap = NULL;
	int vstream = -1;
	int astream = -1;
	unsigned i;
	uint8_t *pixels;
	size_t rowstride;
	bool has_alpha = false;
	bitmap_fmt_t avif_fmt = {
		.layout = BITMAP_LAYOUT_R8G8B8A8,
		.pma = false,
	};

	source_data = content__get_source_data(c, &source_size);
	if (source_data == NULL || source_size < 16)
		return NULL;

	io.data = source_data;
	io.size = source_size;
	io.pos = 0;

	iobuf = av_malloc(32 * 1024);
	if (iobuf == NULL)
		return NULL;

	avio = avio_alloc_context(iobuf, 32 * 1024, 0, &io,
				  avif_io_read, NULL, avif_io_seek);
	if (avio == NULL) {
		av_free(iobuf);
		return NULL;
	}

	fmt = avformat_alloc_context();
	if (fmt == NULL)
		goto cleanup;
	fmt->pb = avio;
	fmt->flags |= AVFMT_FLAG_CUSTOM_IO;

	if (avformat_open_input(&fmt, "memory.avif", NULL, NULL) < 0)
		goto cleanup;
	if (avformat_find_stream_info(fmt, NULL) < 0)
		goto cleanup;

	for (i = 0; i < fmt->nb_streams; i++) {
		if (fmt->streams[i]->codecpar->codec_type != AVMEDIA_TYPE_VIDEO)
			continue;
		if (vstream < 0)
			vstream = (int)i;
		else if (astream < 0)
			astream = (int)i;
	}
	if (vstream < 0)
		goto cleanup;

	color_frm = av_frame_alloc();
	if (color_frm == NULL)
		goto cleanup;
	if (!avif_decode_stream_frame(fmt, vstream, color_frm))
		goto cleanup;
	if (color_frm->width <= 0 || color_frm->height <= 0)
		goto cleanup;

	if (astream >= 0) {
		alpha_frm = av_frame_alloc();
		if (alpha_frm != NULL) {
			if (avif_decode_stream_frame(fmt, astream, alpha_frm) &&
			    alpha_frm->width == color_frm->width &&
			    alpha_frm->height == color_frm->height) {
				has_alpha = true;
			} else {
				av_frame_free(&alpha_frm);
			}
		}
	}

	if (color_frm->format == AV_PIX_FMT_RGBA ||
	    color_frm->format == AV_PIX_FMT_YUVA420P ||
	    color_frm->format == AV_PIX_FMT_YUVA444P) {
		has_alpha = true;
	}

	{
		int dst_w = color_frm->width;
		int dst_h = color_frm->height;
#ifdef __3DS__
		/* Cap decoded AVIF bitmaps to 480px max dimension on 3DS (400px screen):
		 * cuts RAM & per-frame scroll scaling work by 7x-16x while c->width/height
		 * keep the original CSS layout dimensions. */
		const int max_dim = 480;
		if (dst_w > max_dim || dst_h > max_dim) {
			if (dst_w >= dst_h) {
				dst_h = (dst_h * max_dim) / dst_w;
				dst_w = max_dim;
			} else {
				dst_w = (dst_w * max_dim) / dst_h;
				dst_h = max_dim;
			}
			if (dst_w < 1) dst_w = 1;
			if (dst_h < 1) dst_h = 1;
		}
#endif

		bitmap = guit->bitmap->create(dst_w, dst_h,
					      has_alpha ? BITMAP_NONE : BITMAP_OPAQUE);
		if (bitmap == NULL)
			goto cleanup;

		pixels = guit->bitmap->get_buffer(bitmap);
		if (pixels == NULL) {
			guit->bitmap->destroy(bitmap);
			bitmap = NULL;
			goto cleanup;
		}
		rowstride = guit->bitmap->get_rowstride(bitmap);

		sws = sws_getContext(color_frm->width, color_frm->height,
				     (enum AVPixelFormat)color_frm->format,
				     dst_w, dst_h,
				     AV_PIX_FMT_RGBA, SWS_POINT, NULL, NULL, NULL);
		if (sws == NULL) {
			guit->bitmap->destroy(bitmap);
			bitmap = NULL;
			goto cleanup;
		}

		{
			uint8_t *dst_planes[4] = { pixels, NULL, NULL, NULL };
			int dst_strides[4] = { (int)rowstride, 0, 0, 0 };
			sws_scale(sws, (const uint8_t * const *)color_frm->data,
				  color_frm->linesize, 0, color_frm->height,
				  dst_planes, dst_strides);
		}

		if (alpha_frm != NULL) {
			int y, x;
			int aw = alpha_frm->width;
			int ah = alpha_frm->height;
			enum AVPixelFormat af = (enum AVPixelFormat)alpha_frm->format;
			bool is_16 = (af == AV_PIX_FMT_GRAY10LE ||
				      af == AV_PIX_FMT_GRAY12LE ||
				      af == AV_PIX_FMT_GRAY16LE ||
				      af == AV_PIX_FMT_YUV420P10LE ||
				      af == AV_PIX_FMT_YUV420P12LE ||
				      af == AV_PIX_FMT_YUV444P10LE ||
				      af == AV_PIX_FMT_YUV444P12LE);
			int shift = (af == AV_PIX_FMT_GRAY10LE ||
				     af == AV_PIX_FMT_YUV420P10LE ||
				     af == AV_PIX_FMT_YUV444P10LE) ? 2 :
				    (af == AV_PIX_FMT_GRAY12LE ||
				     af == AV_PIX_FMT_YUV420P12LE ||
				     af == AV_PIX_FMT_YUV444P12LE) ? 4 : 8;

			for (y = 0; y < dst_h; y++) {
				int sy = (y * ah) / dst_h;
				uint8_t *dst_row = pixels + (size_t)y * rowstride;
				if (!is_16) {
					const uint8_t *a_row = alpha_frm->data[0] +
							(size_t)sy * (size_t)alpha_frm->linesize[0];
					if (dst_w == aw) {
						for (x = 0; x < dst_w; x++)
							dst_row[x * 4 + 3] = a_row[x];
					} else {
						for (x = 0; x < dst_w; x++)
							dst_row[x * 4 + 3] = a_row[(x * aw) / dst_w];
					}
				} else {
					const uint16_t *a_row = (const uint16_t *)(const void *)
							(alpha_frm->data[0] +
							(size_t)sy * (size_t)alpha_frm->linesize[0]);
					for (x = 0; x < dst_w; x++)
						dst_row[x * 4 + 3] = (uint8_t)(a_row[(x * aw) / dst_w] >> shift);
				}
			}
		}
	}

	if (!has_alpha)
		avif_fmt.pma = bitmap_fmt.pma;
	bitmap_format_to_client(bitmap, &avif_fmt);
	guit->bitmap->modified(bitmap);

cleanup:
	if (sws != NULL)
		sws_freeContext(sws);
	if (alpha_frm != NULL)
		av_frame_free(&alpha_frm);
	if (color_frm != NULL)
		av_frame_free(&color_frm);
	if (fmt != NULL)
		avformat_close_input(&fmt);
	if (avio != NULL) {
		av_freep(&avio->buffer);
		avio_context_free(&avio);
	}
	return bitmap;
}

static bool
avif_convert(struct content *c)
{
	const uint8_t *data;
	size_t data_size;
	int width = 0;
	int height = 0;

	data = content__get_source_data(c, &data_size);
	if (data == NULL || data_size < 16)
		return false;

	if (!avif_probe_ispe(data, data_size, &width, &height)) {
		/* Fallback: decode once if ISOBMFF box layout was unusual. */
		struct bitmap *bm = avif_cache_convert(c);
		if (bm == NULL) {
			NSLOG(netsurf, INFO, "avif_convert failed:%p", c);
			return false;
		}
		width = guit->bitmap->get_width(bm);
		height = guit->bitmap->get_height(bm);
		c->width = width;
		c->height = height;
		c->size = (size_t)width * (size_t)height * 4;
		image_cache_add(c, bm, avif_cache_convert);
		content_set_ready(c);
		content_set_done(c);
		return true;
	}

	c->width = width;
	c->height = height;
#ifdef __3DS__
	{
		int sw = width, sh = height;
		const int max_dim = 480;
		if (sw > max_dim || sh > max_dim) {
			if (sw >= sh) {
				sh = (int)(((int64_t)sh * max_dim + sw / 2) / sw);
				sw = max_dim;
			} else {
				sw = (int)(((int64_t)sw * max_dim + sh / 2) / sh);
				sh = max_dim;
			}
			if (sw < 1) sw = 1;
			if (sh < 1) sh = 1;
		}
		c->size = (size_t)sw * (size_t)sh * 4;
	}
#else
	c->size = (size_t)width * (size_t)height * 4;
#endif

	image_cache_add(c, NULL, avif_cache_convert);
	content_set_ready(c);
	content_set_done(c);
	return true;
}

static nserror
avif_clone(const struct content *old, struct content **new_c)
{
	struct content *avif_c;
	nserror res;

	avif_c = calloc(1, sizeof(struct content));
	if (avif_c == NULL)
		return NSERROR_NOMEM;

	res = content__clone(old, avif_c);
	if (res != NSERROR_OK) {
		content_destroy(avif_c);
		return res;
	}

	if ((old->status == CONTENT_STATUS_READY) ||
	    (old->status == CONTENT_STATUS_DONE)) {
		if (!avif_convert(avif_c)) {
			content_destroy(avif_c);
			return NSERROR_CLONE_FAILED;
		}
	}

	*new_c = avif_c;
	return NSERROR_OK;
}

static const content_handler avif_content_handler = {
	.create = avif_create,
	.data_complete = avif_convert,
	.destroy = image_cache_destroy,
	.redraw = image_cache_redraw,
	.clone = avif_clone,
	.get_internal = image_cache_get_internal,
	.type = image_cache_content_type,
	.is_opaque = image_cache_is_opaque,
	.no_share = false,
};

static const char *avif_types[] = {
	"image/avif",
	"image/avif-sequence"
};

CONTENT_FACTORY_REGISTER_TYPES(nsavif, avif_types, avif_content_handler);

#endif /* WITH_AVIF */
