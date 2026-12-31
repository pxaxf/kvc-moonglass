#include "photo.h"
#include "camera.h"
#include "dcim.h"
#include "jpeg.h"
#include "mpo.h"
#include "shared_config.h"
#include "stamp.h"
#include "ui.h"
#include <3ds.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>

#define W 640
#define H 480
#define JPEG_CAP (900 * 1024)

// ------------------------------------------------------------------ settings
enum { S_CAMERA, S_TIMER, S_SCENE, S_BRIGHT, S_CONTRAST, S_SHARP, S_WHITE, S_FILTER, S_LOW, S_NOISE, S_EDGES, S_QUALITY, S_COUNT };
enum { CAM_BACK, CAM_SELFIE, CAM_3D };

static const char *const v_camera[]  = { "Back", "Selfie", "3D" };
static const char *const v_timer[]   = { "Off", "3 s", "10 s" };
static const char *const v_scene[]   = { "Normal", "Portrait", "Landscape", "Night", "Text" };
static const char *const v_white[]   = { "Auto", "Light bulb", "Neon tube", "Daylight", "Cloudy", "Shade" };
static const char *const v_filter[]  = { "None", "Black/white", "Sepia", "Negative", "Film tint", "Sepia 2" };
static const char *const v_onoff[]   = { "Off", "On" };
static const char *const v_edges[]   = { "Dark", "Normal", "Bright" };
static const char *const v_quality[] = { "Normal", "Best" };

// names: NULL = a number from lo to hi
static const struct { const char *label; const char *const *names; int lo, hi, normal; } def[S_COUNT] = {
	[S_CAMERA]   = { "Camera",        v_camera,  0, 2, 0 },
	[S_TIMER]    = { "Self-timer",    v_timer,   0, 2, 0 },
	[S_SCENE]    = { "Scene",         v_scene,   0, 4, 0 },
	[S_BRIGHT]   = { "Brightness",    NULL,     -5, 5, 0 },
	[S_CONTRAST] = { "Contrast",      NULL,     -5, 5, 0 },
	[S_SHARP]    = { "Sharpness",     NULL,     -4, 4, 0 },
	[S_WHITE]    = { "White balance", v_white,   0, 5, 0 },
	[S_FILTER]   = { "Filter",        v_filter,  0, 5, 0 },
	[S_LOW]      = { "Low light",     v_onoff,   0, 1, 0 },
	[S_NOISE]    = { "Less noise",    v_onoff,   0, 1, 1 },
	[S_EDGES]    = { "Corners",       v_edges,   0, 2, 1 },
	[S_QUALITY]  = { "Quality",       v_quality, 0, 1, 1 },
};
_Static_assert(S_COUNT == UI_PHOTO_TILES, "one tile for each setting");
static int  val[S_COUNT];
static bool swapped;                       // left and right eye exchanged

static void normal(void) { for (int i = 0; i < S_COUNT; i++) val[i] = def[i].normal; swapped = false; }

static void load(void)
{
	normal();
	FILE *f = fopen(MG_DIR "/photo.txt", "r");
	if (!f) return;
	int v;
	for (int i = 0; i < S_COUNT && fscanf(f, "%d", &v) == 1; i++) if (v >= def[i].lo && v <= def[i].hi) val[i] = v;
	if (fscanf(f, "%d", &v) == 1) swapped = v == 1;
	fclose(f);
}

static void save(void)
{
	mkdir("sdmc:/3ds", 0777);
	mkdir(MG_DIR, 0777);
	FILE *f = fopen(MG_DIR "/photo.txt", "w");
	if (!f) return;
	for (int i = 0; i < S_COUNT; i++) fprintf(f, "%d ", val[i]);
	fprintf(f, "%d\n", swapped);
	fclose(f);
}

// -------------------------------------------------------------------- camera
// Two pictures for each eye: one is being filled while the other is shown.
static struct {
	bool   open, failed;
	u32    select, unit;
	int    eyes, fill;
	Handle error[2], got[2];
	bool   have[2];
	u64    since;
	Result result;
} cam;
static u8 *buf[2][2];
static const u32 port[2] = { PORT_CAM1, PORT_CAM2 };
#define PORTS (cam.eyes == 2 ? PORT_BOTH : PORT_CAM1)

static void apply(void)                    // can be done while the picture runs
{
	const u32 s = cam.select;
	// The scene sets several of the others, so it comes first.
	CAMU_SetPhotoMode(s, (CAMU_PhotoMode)val[S_SCENE]);
	CAMU_SetAutoExposure(s, true);
	CAMU_SetExposure(s, (s8)val[S_BRIGHT]);
	if (val[S_CONTRAST] || !val[S_SCENE]) CAMU_SetContrast(s, (CAMU_Contrast)(CONTRAST_NORMAL + val[S_CONTRAST]));
	if (val[S_SHARP] || !val[S_SCENE]) CAMU_SetSharpness(s, (s8)val[S_SHARP]);
	CAMU_SetAutoWhiteBalance(s, val[S_WHITE] == 0);
	CAMU_SetWhiteBalance(s, (CAMU_WhiteBalance)val[S_WHITE]);
	CAMU_SetEffect(s, (CAMU_Effect)val[S_FILTER], CONTEXT_A);
	CAMU_SetNoiseFilter(s, val[S_NOISE]);
	CAMU_SetLensCorrection(s, (CAMU_LensCorrection)val[S_EDGES]);
	CAMU_SetFrameRate(s, val[S_LOW] || val[S_SCENE] == PHOTO_MODE_NIGHTVIEW ? FRAME_RATE_15_TO_2 : FRAME_RATE_15_TO_10);
}

static Result receive(void)
{
	Result r = 0;
	for (int e = 0; e < cam.eyes && R_SUCCEEDED(r); e++) {
		if (cam.got[e]) { svcCloseHandle(cam.got[e]); cam.got[e] = 0; }
		cam.have[e] = false;
		r = CAMU_SetReceiving(&cam.got[e], buf[e][cam.fill], port[e], W * H * 2, (s16)cam.unit);
	}
	cam.since = osGetTime();
	return r;
}

static Result restart(void)
{
	Result r;
	CAMU_StopCapture(PORTS);
	if (R_FAILED(r = CAMU_ClearBuffer(PORTS))) return r;
	if (R_FAILED(r = receive())) return r;
	return CAMU_StartCapture(PORTS);
}

static void cam_close(void)
{
	if (!cam.open) return;
	bool busy = false;
	CAMU_StopCapture(PORTS);
	for (int e = 0; e < cam.eyes; e++)
		for (int i = 0; i < 200 && R_SUCCEEDED(CAMU_IsBusy(&busy, port[e])) && busy; i++) svcSleepThread(1000000);
	CAMU_ClearBuffer(PORTS);
	// leave nothing behind for the video camera
	CAMU_SetPhotoMode(cam.select, PHOTO_MODE_NORMAL);
	CAMU_SetExposure(cam.select, 0);
	CAMU_SetContrast(cam.select, CONTRAST_NORMAL);
	CAMU_SetSharpness(cam.select, 0);
	CAMU_SetWhiteBalance(cam.select, WHITE_BALANCE_AUTO);
	CAMU_SetEffect(cam.select, EFFECT_NONE, CONTEXT_A);
	CAMU_SetLensCorrection(cam.select, LENS_CORRECTION_NORMAL);
	CAMU_Activate(SELECT_NONE);
	for (int e = 0; e < 2; e++) {
		if (cam.got[e]) svcCloseHandle(cam.got[e]);
		if (cam.error[e]) svcCloseHandle(cam.error[e]);
		cam.got[e] = cam.error[e] = 0;
	}
	camExit();
	cam.open = false;
}

static Result cam_open(void)
{
	Result r = camInit();
	if (R_FAILED(r)) return r;
	cam.open = true;
	cam.fill = 0;
	cam.eyes = val[S_CAMERA] == CAM_3D ? 2 : 1;
	cam.select = val[S_CAMERA] == CAM_3D ? SELECT_OUT1_OUT2 : val[S_CAMERA] == CAM_SELFIE ? SELECT_IN1 : SELECT_OUT1;
	if (R_FAILED(r = CAMU_SetSize(cam.select, SIZE_VGA, CONTEXT_A))) return r;
	if (R_FAILED(r = CAMU_SetOutputFormat(cam.select, OUTPUT_YUV_422, CONTEXT_A))) return r;
	apply();
	if (R_FAILED(r = CAMU_GetMaxBytes(&cam.unit, W, H))) return r;
	for (int e = 0; e < cam.eyes; e++) {
		if (R_FAILED(r = CAMU_SetTrimming(port[e], false))) return r;
		if (R_FAILED(r = CAMU_SetTransferBytes(port[e], cam.unit, W, H))) return r;
	}
	if (R_FAILED(r = CAMU_Activate(cam.select))) return r;
	for (int e = 0; e < cam.eyes; e++) if (R_FAILED(r = CAMU_GetBufferErrorInterruptEvent(&cam.error[e], port[e]))) return r;
	if (cam.eyes == 2) CAMU_SynchronizeVsyncTiming(SELECT_OUT1, SELECT_OUT2);
	return restart();
}

// The number of the buffers that hold a new picture, or -1. Never waits.
static int cam_poll(void)
{
	bool all = true, bad = osGetTime() - cam.since > 3000;
	for (int e = 0; e < cam.eyes; e++) {
		if (svcWaitSynchronization(cam.error[e], 0) == 0) bad = true;
		if (!cam.have[e] && svcWaitSynchronization(cam.got[e], 0) == 0) cam.have[e] = true;
		all &= cam.have[e];
	}
	if (!all) { if (bad) cam.result = restart(); return -1; }
	const int full = cam.fill;
	cam.fill ^= 1;
	cam.result = bad ? restart() : receive();
	return full;
}

void photo_pause(void) { cam_close(); }

// ------------------------------------------------------------------- picture
static char saved[80];

static size_t small_picture(const u8 *px, u8 *out, size_t cap)
{
	enum { TW = 160, TH = 120 };
	u8 *t = malloc(TW * 128 * 2);
	if (!t) return 0;
	for (int y = 0; y < 128; y++) {
		const u8 *s = px + (y < TH ? y : TH - 1) * 4 * W * 2;
		u8 *d = t + y * TW * 2;
		for (int x = 0; x < TW; x += 2, s += 16, d += 4) {     // eight pixels become two
			d[0] = (u8)((s[0] + s[2] + s[4] + s[6]) >> 2);
			d[1] = (u8)((s[1] + s[5] + s[9] + s[13]) >> 2);
			d[2] = (u8)((s[8] + s[10] + s[12] + s[14]) >> 2);
			d[3] = (u8)((s[3] + s[7] + s[11] + s[15]) >> 2);
		}
	}
	jpeg_init(80);
	jpeg_begin(TW, TH, out, cap);
	for (int y = 0; y < 128; y += 16) jpeg_strip(t + y * TW * 2);
	free(t);
	return jpeg_end();
}

// Writes what the 3DS Camera would: HNI_nnnn.JPG, or .MPO with both eyes.
static const char *store(const u8 *px[2], int eyes)
{
	enum { JFIF = 20, THUMB = 30000 };     // start of our JPEGs, replaced by Exif
	static const u8 soi[2] = { 0xFF, 0xD8 };
	const char *why = "Not enough memory for the picture.";
	char path[64];
	u8 *jpg[2] = { 0 }, *head[2] = { 0 }, *thumb = malloc(THUMB);
	size_t n[2] = { 0 }, x[2] = { 0 };
	const Stamp now = stamp_now();
	FILE *f = NULL;
	jpeg_set_stamp(NULL);
	for (int e = 0; e < eyes; e++) {
		if (!thumb || !(jpg[e] = malloc(JPEG_CAP)) || !(head[e] = malloc(THUMB + 1024))) goto out;
		size_t tn = small_picture(px[e], thumb, THUMB);
		jpeg_init(val[S_QUALITY] ? 95 : 85);
		n[e] = jpeg_encode_yuyv(px[e], W, H, jpg[e], JPEG_CAP);
		if (!n[e]) { jpeg_init(75); n[e] = jpeg_encode_yuyv(px[e], W, H, jpg[e], JPEG_CAP); }
		x[e] = exif_build_photo(head[e], THUMB + 1024, &now, W, H, thumb, tn);
		if (!tn || !n[e] || !x[e]) { why = "The picture could not be made."; goto out; }
		n[e] -= JFIF;
	}
	why = "SD card error. The picture was not saved.";
	if (!dcim_next(path, sizeof path, eyes == 2 ? "MPO" : "JPG") || !(f = fopen(path, "wb"))) goto out;
	bool ok = true;
	u32 size[2];
	for (int e = 0; e < eyes; e++) size[e] = (u32)(sizeof soi + x[e] + MPF_SIZE + n[e]);
	for (int e = 0; e < eyes; e++) {
		ok &= fwrite(soi, 1, sizeof soi, f) == sizeof soi && fwrite(head[e], 1, x[e], f) == x[e];
		if (eyes == 2) {
			u8 m[MPF_SIZE];
			mpf_build(m, e == 1, size[0], size[1], (u32)(sizeof soi + x[0]));
			ok &= fwrite(m, 1, sizeof m, f) == sizeof m;
		}
		ok &= fwrite(jpg[e] + JFIF, 1, n[e], f) == n[e];
	}
	ok &= fclose(f) == 0;
	if (ok) { why = NULL; snprintf(saved, sizeof saved, "Saved %s", path + 5); }
	else remove(path);
out:
	for (int e = 0; e < 2; e++) { free(jpg[e]); free(head[e]); }
	free(thumb);
	return why;
}

// ---------------------------------------------------------------- the screen
static Surface screen(gfxScreen_t s, gfx3dSide_t side) { return (Surface){ (u16 *)gfxGetFramebuffer(s, side, NULL, NULL), s == GFX_TOP ? 400 : 320 }; }

static void present_top(void)
{
	GSPGPU_FlushDataCache(screen(GFX_TOP, GFX_LEFT).px, 400 * 240 * 2);
	if (gfxIs3D()) GSPGPU_FlushDataCache(screen(GFX_TOP, GFX_RIGHT).px, 400 * 240 * 2);
	gfxScreenSwapBuffers(GFX_TOP, gfxIs3D());
}

static int photos_left(void)
{
	struct statvfs v;
	if (statvfs("sdmc:/", &v) != 0) return -1;
	s64 n = ((s64)v.f_bsize * v.f_bfree - 8 * 1024 * 1024) / ((val[S_QUALITY] ? 260 : 130) * 1024 * (val[S_CAMERA] == CAM_3D ? 2 : 1));
	return n < 0 ? 0 : n > 9999 ? 9999 : (int)n;
}

void photo_run(int video_quality)
{
	int sel = 0, shoot = 0, left = photos_left();
	u64 at = 0, hold = 0, msg_until = 0, next_ui = 0, retry = 0;
	char msg[96] = "";
	bool msg_err = false;
	load();
	for (int i = 0; i < 4; i++) buf[i / 2][i % 2] = camera_buffer(i);
	memset(&cam, 0, sizeof cam);

	while (aptMainLoop()) {
		hidScanInput();
		const u32 down = hidKeysDown(), rep = hidKeysDownRepeat();
		u64 now = osGetTime();
		int step = 0, touched = PHOTO_NONE;
		if (down & KEY_TOUCH) { touchPosition tp; hidTouchRead(&tp); touched = ui_hit_photo(tp.px, tp.py); }
		if ((down & (KEY_B | KEY_START)) || touched == PHOTO_BACK) {
			if (!at) break;
			at = 0; next_ui = 0;                   // only stops the self-timer
		}
		if (touched >= 0) { sel = touched; step = 1; }
		if (rep & KEY_X) step = 1;
		if (rep & KEY_Y) step = -1;
		if (rep & KEY_RIGHT) sel = (sel + 1) % S_COUNT;
		if (rep & KEY_LEFT)  sel = (sel + S_COUNT - 1) % S_COUNT;
		if (rep & KEY_DOWN)  sel = (sel + 3) % S_COUNT;
		if (rep & KEY_UP)    sel = (sel + S_COUNT - 3) % S_COUNT;
		if (rep || touched != PHOTO_NONE) next_ui = 0;

		bool reopen = false;
		if (!at && !shoot && (step || (down & KEY_SELECT))) {
			const int was = val[S_CAMERA];
			if (down & KEY_SELECT) {
				normal();
				val[S_CAMERA] = was;
				snprintf(msg, sizeof msg, "All settings are back to normal.");
				msg_err = false; msg_until = now + 3000;
			} else {
				const int n = def[sel].hi - def[sel].lo + 1;
				val[sel] = def[sel].lo + (val[sel] - def[sel].lo + step + n) % n;
				msg_until = 0;
				if (sel == S_CAMERA && val[S_CAMERA] == CAM_3D) {
					snprintf(msg, sizeof msg, "3D looks wrong? L swaps the eyes. Slider up!");
					msg_err = false; msg_until = now + 7000;
				}
			}
			if (val[S_CAMERA] != was) reopen = true;
			else if (cam.open) apply();
			left = photos_left();
		}
		if ((down & KEY_L) && val[S_CAMERA] == CAM_3D && !at && !shoot) { swapped = !swapped; hold = 0; }
		if (((down & (KEY_A | KEY_R)) || touched == PHOTO_SHOOT) && !at && !shoot && cam.open && now >= hold) {
			msg_until = 0;
			if (!left) { snprintf(msg, sizeof msg, "SD card is full."); msg_err = true; msg_until = now + 5000; }
			else if (val[S_TIMER]) at = now + (val[S_TIMER] == 1 ? 3000 : 10000);
			else shoot = 2;                        // the picture after the next: begun after the button
		}
		if (at && now >= at) { at = 0; shoot = 2; }

		if (reopen) cam_close();
		if (!cam.open && now >= retry) {
			gfxSet3D(val[S_CAMERA] == CAM_3D);
			cam.result = cam_open();
			if (R_FAILED(cam.result)) {
				snprintf(msg, sizeof msg, "The camera did not start (%08lX).", (unsigned long)cam.result);
				msg_err = true; msg_until = now + 4000;
				cam_close();
				retry = now + 2000;
			}
			shoot = 0; at = 0;
		}

		int n = cam.open ? cam_poll() : -1;
		if (cam.open && R_FAILED(cam.result)) { cam_close(); retry = now + 500; }
		if (n >= 0 && now >= hold) {
			// OUT1, on port 1, is the right one of the two outer cameras
			const int l = cam.eyes == 2 && !swapped ? 1 : 0;
			const u8 *px[2] = { buf[cam.eyes == 2 ? l : 0][n], buf[cam.eyes == 2 ? !l : 0][n] };
			const bool mirror = val[S_CAMERA] == CAM_SELFIE;
			for (int e = 0; e < cam.eyes; e++) {
				Surface t = screen(GFX_TOP, e ? GFX_RIGHT : GFX_LEFT);
				ui_draw_frame(t, px[e], W, H, mirror);
				if (at) ui_draw_count(t, (int)((at - now + 999) / 1000));
			}
			present_top();
			if (shoot && !--shoot) {
				CAMU_PlayShutterSound(SHUTTER_SOUND_TYPE_NORMAL);
				ui_draw_wait(screen(GFX_BOTTOM, GFX_LEFT), "Saving");
				GSPGPU_FlushDataCache(screen(GFX_BOTTOM, GFX_LEFT).px, 320 * 240 * 2);
				gfxScreenSwapBuffers(GFX_BOTTOM, false);
				const char *why = store(px, cam.eyes);
				snprintf(msg, sizeof msg, "%s", why ? why : saved);
				msg_err = why != NULL;
				hold = osGetTime() + 900;          // keep it on the screen for a moment
				msg_until = osGetTime() + 6000;
				left = photos_left();
				next_ui = 0;
			}
		}

		now = osGetTime();
		if (now >= next_ui) {
			next_ui = now + 250;
			static char num[S_COUNT][8];
			char foot[48];
			PhotoView v = { .sel = sel, .waiting = at != 0, .message = now < msg_until ? msg : foot, .message_is_error = now < msg_until && msg_err };
			if (at) snprintf(foot, sizeof foot, "B  Stop the self-timer");
			else if (left >= 0) snprintf(foot, sizeof foot, "Space for about %d photos", left);
			else snprintf(foot, sizeof foot, "SELECT  All back to normal");
			for (int i = 0; i < S_COUNT; i++) {
				snprintf(num[i], sizeof num[i], val[i] ? "%+d" : "0", val[i]);
				v.tile[i] = (PhotoTile){ def[i].label, def[i].names ? def[i].names[val[i]] : num[i], val[i] != def[i].normal };
			}
			Surface b = screen(GFX_BOTTOM, GFX_LEFT);
			ui_draw_photo(b, &v);
			GSPGPU_FlushDataCache(b.px, 320 * 240 * 2);
			gfxScreenSwapBuffers(GFX_BOTTOM, false);
		}
		gspWaitForVBlank();
	}
	cam_close();
	gfxSet3D(false);
	jpeg_init(video_quality);
	save();
}
