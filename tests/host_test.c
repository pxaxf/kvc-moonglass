// Runs the portable parts on a PC: encodes a synthetic clip to an .avi.
//   make -C tests && tests/host_test out.avi
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../source/adpcm.h"
#include "../source/avi.h"
#include "../source/dcim.h"
#include "../source/jpeg.h"
#include "../source/level.h"
#include "../source/media.h"
#include "../source/seal.h"
#include "../source/mpo.h"
#include "../source/view.h"

static uint8_t clampb(double v) { return v < 0 ? 0 : v > 255 ? 255 : (uint8_t)v; }

static void frame(uint8_t *d, int w, int h, int t)
{
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x += 2) {
			double v = 110 + 60 * sin((x + t * 6) * 0.03) + 40 * cos(y * 0.05);
			int box = (x > (t * 8) % w && x < (t * 8) % w + 40 && y > 80 && y < 120);
			uint8_t *p = d + (y * w + x) * 2;
			p[0] = box ? 235 : clampb(v);
			p[2] = box ? 235 : clampb(v + ((x ^ y) & 15) * 2);
			p[1] = clampb(128 + 90 * sin(x * 0.01));
			p[3] = clampb(128 + 90 * cos(y * 0.02));
		}
}

int main(int argc, char **argv)
{
	int w = argc > 2 ? atoi(argv[2]) : 400, h = argc > 3 ? atoi(argv[3]) : 240;
	int q = argc > 4 ? atoi(argv[4]) : 80;
	const int fps = 20, frames = 60, spf = AVI_AUDIO_RATE / fps;
	FILE *f = fopen(argc > 1 ? argv[1] : "out.avi", "wb");
	if (!f) return 1;

	uint8_t *yuv = malloc(w * h * 2), *jpg = malloc(w * h * 2), hdr[AVI_HEADER_SIZE], ck[8];
	int16_t *pcm = malloc(spf * 2);
	AviIndexEntry *idx = malloc(sizeof *idx * frames * 2);
	AviInfo a = { .width = w, .height = h, .fps = fps };
	jpeg_init(q);
	avi_build_header(hdr, &a);
	fwrite(hdr, 1, sizeof hdr, f);

	uint32_t total = 0;
	for (int i = 0; i < frames; i++) {
		for (int k = 0; k < spf; k++)
			pcm[k] = (int16_t)(12000 * sin(2 * M_PI * 440 * (i * spf + k) / AVI_AUDIO_RATE));
		frame(yuv, w, h, i);
		size_t n = (i % 10 == 9) ? 0 : jpeg_encode_yuyv(yuv, w, h, jpg, w * h * 2);  // 0 = repeated frame
		if (i == 0) { FILE *r = fopen("frame0.yuv", "wb"); fwrite(yuv, 1, w * h * 2, r); fclose(r);
		              r = fopen("frame0.jpg", "wb"); fwrite(jpg, 1, n, r); fclose(r); }
		avi_chunk_header(ck, AVI_CK_VIDEO, n);
		fwrite(ck, 1, 8, f); fwrite(jpg, 1, n, f); if (n & 1) fputc(0, f);
		idx[a.index_entries++] = (AviIndexEntry){ AVI_CK_VIDEO, 0x10, a.movi_bytes + 4, n };
		a.movi_bytes += 8 + n + (n & 1); a.frames++; total += n;
		if (n > a.max_video) a.max_video = n;

		avi_chunk_header(ck, AVI_CK_AUDIO, spf * 2);
		fwrite(ck, 1, 8, f); fwrite(pcm, 2, spf, f);
		idx[a.index_entries++] = (AviIndexEntry){ AVI_CK_AUDIO, 0x10, a.movi_bytes + 4, spf * 2 };
		a.movi_bytes += 8 + spf * 2; a.samples += spf; a.max_audio = spf * 2;
	}
	avi_chunk_header(ck, AVI_CK_INDEX, a.index_entries * 16);
	fwrite(ck, 1, 8, f); fwrite(idx, 16, a.index_entries, f);
	avi_build_header(hdr, &a);
	fseek(f, 0, SEEK_SET); fwrite(hdr, 1, sizeof hdr, f); fclose(f);
	printf("%dx%d q%d: %d frames, average %u bytes\n", w, h, q, a.frames, total / frames);

	// a too-small buffer must be refused, never overrun
	memset(jpg, 0xA5, w * h * 2);
	for (int i = 0; i < w * h * 2; i++) yuv[i] = rand();
	size_t cap = 20000;
	if (jpeg_encode_yuyv(yuv, w, h, jpg, cap) != 0) { puts("FAIL: overflow not refused"); return 1; }
	for (int i = cap; i < w * h * 2; i++) if (jpg[i] != 0xA5) { puts("FAIL: wrote past end"); return 1; }

	// AUTO gain must settle for a quiet and for a hot source (0.5 dB per step assumed)
	for (double src = 60; src <= 6000; src *= 100) {
		AutoGain g; autogain_start(&g); int gain = 40, pk = 0; int16_t s[654];
		while (g.active) {
			pk = 0;
			for (int k = 0; k < 654; k++) {
				double v = src * pow(10, gain * 0.5 / 20) * sin(k * 0.2);
				s[k] = v > 32767 ? 32767 : v < -32768 ? -32768 : v;
				if (abs(s[k]) > pk) pk = abs(s[k]);
			}
			gain = autogain_step(&g, s, 654, gain);
		}
		printf("autogain: source %.0f -> gain %d, peak %d\n", src, gain, pk);
		if (pk < 6000 || pk > 14500) { puts("FAIL: autogain"); return 1; }
	}
	// sound for the 3DS Camera: tone in, blocks out as a .wav body for ffmpeg to judge
	{
		enum { N = 32728 * 3 };
		static int16_t in[N], out[N]; static uint8_t blk[ADPCM_BLOCK];
		for (int div = 1; div <= 2; div++) {
			int n = N / div, m = 0;
			for (int i = 0; i < n; i++) in[i] = (int16_t)(12000 * sin(2 * M_PI * 440 * i * div / 32728.498) + (div == 1 ? 6000 * sin(2 * M_PI * 14000 * i / 32728.498) : 0));
			Resampler r; resample_init(&r, div);
			for (int i = 0; i < n; i += 500) m += resample(&r, in + i, n - i < 500 ? n - i : 500, out + m);
			char name[16]; snprintf(name, sizeof name, "tone%d.adpcm", div);
			FILE *g = fopen(name, "wb"); Adpcm c = {0}; int blocks = 0;
			for (; (blocks + 1) * ADPCM_SAMPLES <= m; blocks++) { adpcm_block(&c, out + blocks * ADPCM_SAMPLES, blk); fwrite(blk, 1, sizeof blk, g); }
			fclose(g);
			printf("resampled 3 s: %d samples (48000 wanted), %d blocks\n", m, blocks);
			if (abs(m - 48000) > 3) { puts("FAIL: resampler"); return 1; }
		}
	}
	// dates: into new pictures, into a clip without one, and out again; and the player
	{
		const Stamp day = { 2026, 12, 24, 18, 5, 9 }; Stamp got = { 0 };
		uint8_t x[EXIF_SIZE + 16]; memset(x, 0xA5, sizeof x);
		exif_build(x, &day, 480, 240);
		for (int i = 0; i < 16; i++) if (x[EXIF_SIZE + i] != 0xA5) { puts("FAIL: Exif too long"); return 1; }
		if (!exif_find(x, EXIF_SIZE, &got) || memcmp(&got, &day, sizeof day)) { puts("FAIL: Exif date"); return 1; }
		const char *why = "", *clip = argc > 1 ? argv[1] : "out.avi";
		static uint16_t px[2][400 * 240];
		for (int pass = 0; pass < 2; pass++) {
			Media *v = media_open(clip, M_VIDEO, &why); int at;
			if (!v) { printf("FAIL: %s\n", why); return 1; }
			if (media_frames(v) != frames || media_seconds(v) != 3 || !media_draw(v, 9, (Canvas){ px[pass], 400, 240 }, 0, &at) || at != 8) { puts("FAIL: player picture"); return 1; }
			media_draw(v, 0, (Canvas){ px[pass], 400, 240 }, 0, NULL);
			if (media_date(v, &got) != (pass == 1)) { puts("FAIL: date of clip"); return 1; }
			int n = 0, k; while ((k = media_sound(v, pcm, spf))) n += k;
			if (n != frames * spf) { puts("FAIL: player sound"); return 1; }
			media_close(v);
			if (avi_add_date(clip, &day) != !pass) { puts("FAIL: adding a date"); return 1; }
		}
		if (memcmp(px[0], px[1], sizeof px[0])) { puts("FAIL: the picture changed"); return 1; }
	}
	// encryption: RFC 8439 cipher against the reference library, and changed data is refused
	{
		static const uint8_t want[21] = { 128, 3, 36, 68, 55, 97, 230, 105, 8, 88, 126, 191, 191, 119, 85, 157, 25, 110, 16, 58, 56 };
		uint8_t key[SEAL_KEY], b[21] = "Moong";
		for (int i = 0; i < SEAL_KEY; i++) key[i] = (uint8_t)(i * 7 + 1);
		seal(key, SEAL_FILE, 3, b, 5);
		if (memcmp(b, want, sizeof b)) { puts("FAIL: encryption"); return 1; }
		b[2] ^= 1;
		if (unseal(key, SEAL_FILE, 3, b, 5)) { puts("FAIL: changed data accepted"); return 1; }
		b[2] ^= 1;
		if (unseal(key, SEAL_FILE, 4, b, 5) || !unseal(key, SEAL_FILE, 3, b, 5) || memcmp(b, "Moong", 5)) { puts("FAIL: decryption"); return 1; }
	}
	// a 3D photo: the second picture is found again, a damaged directory is refused
	{
		static uint8_t f[4096] = { 0xFF, 0xD8 };
		uint32_t at = 0, n = 0;
		mpf_build(f + 2, false, 1000, 600, 2);
		f[1000] = 0xFF; f[1001] = 0xD8;
		if (!mpf_second(f, 1600, &at, &n) || at != 1000 || n != 600) { puts("FAIL: 3D photo"); return 1; }
		if (mpf_second(f, 1599, &at, &n)) { puts("FAIL: cut 3D photo"); return 1; }
		for (int i = 4; i < 2 + MPF_SIZE; i++) for (int v = 0; v < 256; v += 51) {
			uint8_t was = f[i]; f[i] = (uint8_t)v;
			if (mpf_second(f, 1600, &at, &n) && (at > 1600 || n > 1600 - at)) { puts("FAIL: damaged 3D photo"); return 1; }
			f[i] = was;
		}
	}
	// cut and turned pictures: every pixel comes from the right place, also beyond the edge
	{
		enum { W = 64, H = 48 };
		static uint8_t cam[W * H * 2], rows[640 * 2 * 16], jpg2[60000];
		for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { cam[(y * W + x) * 2] = (uint8_t)(y * 3 + x); cam[(y * W + x) * 2 + 1] = 128; }
		const View v[8] = { { 20, 0, 24, 48, 0, 0 }, { 0, 6, 64, 36, 1, 0 }, { 0, 6, 64, 36, 2, 0 }, { 16, 0, 48, 48, 2, 0 },
		                    { 20, 0, 24, 48, 0, 1 }, { 0, 6, 64, 36, 1, 1 }, { 0, 6, 64, 36, 2, 1 }, { 0, 0, 64, 48, 0, 1 } };
		for (int i = 0; i < 8; i++) {
			const int w = view_w(&v[i]), h = view_h(&v[i]);
			for (int row = 0; row < h; row++) {
				view_rows(cam, W, H, &v[i], row, 1, w, rows);
				for (int x = 0; x < w; x++) {
					int sx = v[i].turned == 0 ? v[i].x + x : v[i].turned == 1 ? v[i].x + v[i].cw - 1 - row : v[i].x + row;
					const int sy = v[i].turned == 0 ? v[i].y + row : v[i].turned == 1 ? v[i].y + x : v[i].y + v[i].ch - 1 - x;
					if (v[i].mirrored) sx = W - 1 - sx;
					if (rows[x * 2] != (uint8_t)(sy * 3 + sx)) { puts("FAIL: turned picture"); return 1; }
				}
			}
			jpeg_init(80);
			jpeg_set_stamp(NULL);
			size_t n = view_encode(cam, W, H, &v[i], jpg2, sizeof jpg2);
			int jw, jh;
			if (!n || !jpeg_size(jpg2, n, &jw, &jh) || jw != w || jh != h) { puts("FAIL: size of a turned picture"); return 1; }
			// shown in all three directions, never outside of the screen
			FILE *o = fopen("turned.jpg", "wb");
			fwrite(jpg2, 1, n, o); fclose(o);
			const char *bad;
			Media *m = media_open("turned.jpg", M_PICTURE, &bad);
			uint16_t *px = malloc(400 * 240 * 2);
			for (int t = 0; t < 3; t++) if (!m || !media_draw_turned(m, 0, (Canvas){ px, 400, 240 }, 0, t, true)) { puts("FAIL: showing a turned picture"); return 1; }
			if (media_tall(m) != (h > w)) { puts("FAIL: tall"); return 1; }
			free(px); media_close(m); remove("turned.jpg");
		}
	}
	// camera folder naming
	{
		char p[64];
		if (system("rm -rf dcimtest")) return 1;
		if (!dcim_next(p, sizeof p, "AVI") || strcmp(p, "dcimtest/100NIN03/HNI_0001.AVI")) { printf("FAIL: %s\n", p); return 1; }
		if (system("touch dcimtest/100NIN03/HNI_0041.JPG dcimtest/100NIN03/HNI_0007.MPO; mkdir dcimtest/100APPLE")) return 1;
		if (!dcim_next(p, sizeof p, "AVI") || strcmp(p, "dcimtest/100NIN03/HNI_0042.AVI")) { printf("FAIL: %s\n", p); return 1; }
		if (system("for i in $(seq -w 1 100); do touch dcimtest/100NIN03/HNI_0$i.JPG; done")) return 1;
		if (!dcim_next(p, sizeof p, "AVI") || strcmp(p, "dcimtest/101NIN03/HNI_0101.AVI")) { printf("FAIL: %s\n", p); return 1; }
		if (system("rm -rf dcimtest")) return 1;
	}
	puts("OK");
	return 0;
}
