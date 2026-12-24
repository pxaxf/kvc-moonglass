#include "avi.h"
#include <stdio.h>
#include <string.h>

typedef struct { uint8_t *b; uint32_t n; } W;
static void u16le(W *w, uint32_t v) { w->b[w->n++] = v; w->b[w->n++] = v >> 8; }
static void u32le(W *w, uint32_t v) { u16le(w, v & 0xFFFF); u16le(w, v >> 16); }
static void tag(W *w, const char *s) { memcpy(w->b + w->n, s, 4); w->n += 4; }

void avi_chunk_header(uint8_t *out, uint32_t id, uint32_t size)
{
	W w = { out, 0 };
	u32le(&w, id); u32le(&w, size);
}

void avi_build_header(uint8_t *out, const AviInfo *a)
{
	memset(out, 0, AVI_HEADER_SIZE);
	W w = { out, 0 };
	const uint32_t rate = a->rate ? (uint32_t)a->rate : AVI_AUDIO_RATE;
	const uint32_t idx = a->index_entries ? 8 + a->index_entries * 16 : 0;
	const uint32_t img = (uint32_t)(a->width * a->height * 2);

	tag(&w, "RIFF"); u32le(&w, AVI_HEADER_SIZE - 8 + a->movi_bytes + idx); tag(&w, "AVI ");

	const uint32_t strl_v = 4 + 8 + 56 + 8 + 40, fmt = a->block ? 20 : 18, strl_a = 4 + 8 + 56 + 8 + fmt;
	const uint32_t align = a->block ? a->block : 2;
	const uint32_t bytes = a->block ? rate * a->block / a->block_samples : rate * 2;
	tag(&w, "LIST"); u32le(&w, 4 + 8 + 56 + 8 + strl_v + 8 + strl_a); tag(&w, "hdrl");

	tag(&w, "avih"); u32le(&w, 56);
	u32le(&w, 1000000 / a->fps);
	u32le(&w, a->max_video * a->fps + bytes);
	u32le(&w, 0);
	u32le(&w, (a->index_entries ? 0x10 : 0) | 0x100);   // HASINDEX | ISINTERLEAVED
	u32le(&w, a->frames);
	u32le(&w, 0);
	u32le(&w, 2);
	u32le(&w, a->max_video > a->max_audio ? a->max_video : a->max_audio);
	u32le(&w, a->width); u32le(&w, a->height);
	for (int i = 0; i < 4; i++) u32le(&w, 0);

	tag(&w, "LIST"); u32le(&w, strl_v); tag(&w, "strl");
	tag(&w, "strh"); u32le(&w, 56);
	tag(&w, "vids"); tag(&w, "MJPG");
	u32le(&w, 0); u32le(&w, 0); u32le(&w, 0);
	u32le(&w, 1); u32le(&w, a->fps);
	u32le(&w, 0); u32le(&w, a->frames);
	u32le(&w, a->max_video); u32le(&w, 0xFFFFFFFFu); u32le(&w, 0);
	u16le(&w, 0); u16le(&w, 0); u16le(&w, a->width); u16le(&w, a->height);
	tag(&w, "strf"); u32le(&w, 40);
	u32le(&w, 40); u32le(&w, a->width); u32le(&w, a->height);
	u16le(&w, 1); u16le(&w, 24); tag(&w, "MJPG"); u32le(&w, img);
	for (int i = 0; i < 4; i++) u32le(&w, 0);

	tag(&w, "LIST"); u32le(&w, strl_a); tag(&w, "strl");
	tag(&w, "strh"); u32le(&w, 56);
	tag(&w, "auds"); u32le(&w, 0);
	u32le(&w, 0); u32le(&w, 0); u32le(&w, 0);
	u32le(&w, a->block ? (uint32_t)a->block_samples : align); u32le(&w, a->block ? rate : bytes);
	u32le(&w, 0); u32le(&w, a->block ? a->samples / a->block_samples : a->samples);
	u32le(&w, a->max_audio); u32le(&w, 0xFFFFFFFFu); u32le(&w, align);
	u32le(&w, 0); u32le(&w, 0);
	tag(&w, "strf"); u32le(&w, fmt);
	u16le(&w, a->block ? 0x11 : 1); u16le(&w, 1);
	u32le(&w, rate); u32le(&w, bytes);
	u16le(&w, align); u16le(&w, a->block ? 4 : 16); u16le(&w, a->block ? 2 : 0);
	if (a->block) u16le(&w, a->block_samples);

	if (stamp_ok(&a->stamp)) {               // for players on a PC
		const Stamp *s = &a->stamp;
		tag(&w, "LIST"); u32le(&w, 4 + 8 + 20); tag(&w, "INFO");
		tag(&w, "ICRD"); u32le(&w, 20);
		snprintf((char *)w.b + w.n, 20, "%04u-%02u-%02u %02u:%02u:%02u", s->year % 10000u, s->month % 100u, s->day % 100u,
		         s->hour % 100u, s->min % 100u, s->sec % 100u);
		w.n += 20;
	}
	tag(&w, "JUNK"); u32le(&w, AVI_HEADER_SIZE - 12 - (w.n + 4));
	w.n = AVI_HEADER_SIZE - 12;
	tag(&w, "LIST"); u32le(&w, 4 + a->movi_bytes); tag(&w, "movi");
}
