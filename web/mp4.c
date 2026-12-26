// The converter in the phone's browser, built to WebAssembly by build.sh and
// carried in phone.html. Several workers turn JPEG pictures into H.264, two
// seconds each; the page itself adds AAC sound and writes the MP4 file.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#define MINIH264_IMPLEMENTATION
#define H264E_ENABLE_NEON 0
#define H264E_ENABLE_SSE2 0
#include "minih264e.h"
#include "minimp4.h"
#include "voAAC.h"
#include "cmnMemory.h"
#include "../source/jpegdec.h"
#include "../source/seal.h"

#define API(name) __attribute__((export_name(#name))) name
__attribute__((import_module("env"), import_name("out"))) void out(double at, const void *p, int n);

// Room for what the page hands over; valid until the next call.
uint8_t *API(room)(int n)
{
	static uint8_t *p; static int have;
	if (n > have) { free(p); have = n + n / 2; if (!(p = malloc(have))) have = 0; }
	return p;
}

int API(open_piece)(const uint8_t *key_and_data, int n, int kind, int number)
{
	return unseal(key_and_data, (uint32_t)kind, (uint32_t)number, (uint8_t *)key_and_data + SEAL_KEY, (size_t)n);
}

// ------------------------------------------------------------ in the workers
static int w, h;
static uint8_t *yuv, *keep;
static H264E_persist_t *enc; static H264E_scratch_t *tmp;

int API(begin)(int width, int height)          // the next picture starts afresh
{
	H264E_create_param_t c = { .width = width, .height = height, .vbv_size_bytes = 1500000 / 8 };
	if (width != w || height != h) {
		int a = 0, b = 0;
		w = width; h = height;
		if (H264E_sizeof(&c, &a, &b)) return 1;
		free(yuv); free(keep); free(enc); free(tmp);
		yuv = calloc(1, w * h * 3 / 2); keep = calloc(1, w * h * 3 / 2);
		enc = aligned_alloc(64, (a + 63) & ~63); tmp = aligned_alloc(64, (b + 63) & ~63);
		if (!yuv || !keep || !enc || !tmp) return 2;
		memset(keep, 16, w * h); memset(keep + w * h, 128, w * h / 2);
	}
	return H264E_init(enc, &c);
}

// Encodes a JPEG, or the picture before again if n = 0 or the JPEG is damaged.
int API(picture)(const uint8_t *jpeg, int n)
{
	const int q = w * h;
	if (n && jpeg_planes(jpeg, n, yuv, yuv + q, yuv + q + q / 4, w, h)) memcpy(keep, yuv, q * 3 / 2);
	else memcpy(yuv, keep, q * 3 / 2);
	H264E_io_yuv_t io = { { yuv, yuv + q, yuv + q + q / 4 }, { w, w / 2, w / 2 } };
	H264E_run_param_t r = { .encode_speed = SPEED, .qp_min = 24, .qp_max = 24, .desired_frame_bytes = 1 << 16 };
	uint8_t *data; int size;
	if (H264E_encode(enc, tmp, &r, &io, &data, &size)) return 1;
	out(0, data, size);
	return 0;
}

// ---------------------------------------------------------------- in the page
static int step, nch, track, npk;
static MP4E_mux_t *mux; static mp4_h26x_writer_t wr;
static VO_AUDIO_CODECAPI aac; static VO_HANDLE ah; static VO_MEM_OPERATOR mem; static VO_CODEC_INIT_USERDATA ud;
static int16_t pcm[1024 * 2];

static int put(int64_t at, const void *p, size_t n, void *t) { (void)t; out((double)at, p, (int)n); return 0; }

int16_t *API(samples)(void) { return pcm; }          // 1024 per channel, interleaved

int API(start)(int width, int height, double fps, int rate, int channels)
{
	static const int rates[13] = { 96000, 88200, 64000, 48000, 44100, 32000, 24000, 22050, 16000, 12000, 11025, 8000, 7350 };
	step = (int)(90000 / fps + .5); nch = channels; npk = 0;
	if (!(mux = MP4E_open(0, 0, NULL, put)) || mp4_h26x_write_init(&wr, mux, width, height, 0)) return 3;
	if (!rate) return 0;

	int ri = 0;
	while (ri < 13 && rates[ri] != rate) ri++;
	if (ri == 13) return 4;
	MP4E_track_t t = { .object_type_indication = MP4_OBJECT_TYPE_AUDIO_ISO_IEC_14496_3, .language = "und",
	                   .track_media_kind = e_audio, .time_scale = rate, .default_duration = 1024 };
	t.u.a.channelcount = nch; t.u.a.samplerate_hz = rate;
	track = MP4E_add_track(mux, &t);
	uint8_t dsi[2] = { 2 << 3 | ri >> 1, (ri & 1) << 7 | nch << 3 };
	MP4E_set_dsi(mux, track, dsi, 2);
	voGetAACEncAPI(&aac);
	mem.Alloc = cmnMemAlloc; mem.Copy = cmnMemCopy; mem.Free = cmnMemFree; mem.Set = cmnMemSet; mem.Check = cmnMemCheck;
	ud.memflag = VO_IMF_USERMEMOPERATOR; ud.memData = &mem;
	aac.Init(&ah, VO_AUDIO_CodingAAC, &ud);
	int per = rate <= 16000 ? 64000 : rate <= 32000 ? 96000 : 128000;
	AACENC_PARAM p = { .sampleRate = rate, .bitRate = per * nch, .nChannels = (short)nch, .adtsUsed = 0 };
	return aac.SetParam(ah, VO_PID_AAC_ENCPARAM, &p) == VO_ERR_NONE ? 0 : 5;
}

int API(video)(const uint8_t *nal, int n) { return mp4_h26x_write_nal(&wr, nal, n, step) != MP4E_STATUS_OK; }

// The encoder is DELAY samples late: the page starts with 2048 - DELAY zeros
// and the first two packets are left out, so that sound and picture fit.
int API(sound)(void)
{
	static uint8_t o[8192];
	VO_CODECBUFFER in = { .Buffer = (uint8_t *)pcm, .Length = 1024 * 2 * nch }, res = { .Buffer = o, .Length = sizeof o };
	VO_AUDIO_OUTPUTINFO info;
	aac.SetInputData(ah, &in);
	if (aac.GetOutputData(ah, &res, &info) != VO_ERR_NONE) return 1;
	if (npk++ < 2) return 0;
	return MP4E_put_sample(mux, track, o, res.Length, 1024, MP4E_SAMPLE_RANDOM_ACCESS) != MP4E_STATUS_OK;
}

int API(finish)(void) { int e = MP4E_close(mux); mp4_h26x_write_close(&wr); return e; }
