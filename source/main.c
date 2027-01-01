// KvC Moonglass - records video on a Nintendo 3DS with a mic on the audio jack.
// MIT licence, see LICENSE.
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include "camera.h"
#include "gallery.h"
#include "jackmic.h"
#include "mic.h"
#include "outside.h"
#include "photo.h"
#include "recorder.h"
#include "shared_config.h"
#include "ui.h"
#include "bg_bin.h"

#define LOW_SPACE (24ull * 1024 * 1024)

// The camera's picture (cw x ch), what of it becomes the video, and what is shown.
typedef struct { Mode m; int cw, ch; View cut; } Way;
static Way wide[] = {
	{ { 480, 240, 20, "480x240", true  }, 480, 240, { 0, 0, 480, 240, 0, 0 } },    // what the 3DS Camera records
	{ { 480, 240, 30, "480x240", true  }, 480, 240, { 0, 0, 480, 240, 0, 0 } },
	{ { 640, 480, 10, "640x480", false }, 640, 480, { 0, 0, 640, 480, 0, 0 } },    // 20 fps on New 3DS; too large for the 3DS Camera
};
// Multiples of 16, because the MP4 that the phone page makes cannot have other sizes.
static Way tall = { { 272, 480, 20, "272x480", false }, 640, 480, { 184, 0, 272, 480, 0, 0 } };
static Way turned[] = {                   // the console is held like a book: nothing gets lost but the edges
	{ { 240, 432, 20, "240x432", false }, 480, 240, { 24, 0, 432, 240, 1, 0 } },
	{ { 240, 432, 30, "240x432", false }, 480, 240, { 24, 0, 432, 240, 1, 0 } },
	{ { 368, 640, 10, "368x640", false }, 640, 480, { 0, 56, 640, 368, 1, 0 } },
};
#define NMODES 3

static const char *const sources[SRC_COUNT] = { "Top screen", "Both screens", "Back camera", "Selfie camera" };
static const char *const hotkeys[HK_COUNT] = { "L + SELECT", "R + SELECT", "X + SELECT" };

static int  mode_i, shape, source, hotkey;
static MicChoice mic_choice;
static bool front, mic_ok, camera_wanted, in_gallery, in_photo;

u32 __stacksize__ = 0x40000;              // the MP3 decoder needs more than the usual 32 KB
static aptHookCookie hook;

static const Way *way(void) { return shape == SHAPE_WIDE ? &wide[mode_i] : shape == SHAPE_TALL ? &tall : &turned[mode_i]; }

static void start_camera(void)
{
	const Way *w = way();
	View v = w->cut;
	// The selfie camera looks the other way, so its picture has to be turned the other way, too.
	if (shape_turned(shape)) v.turned = front ? 3 - shape_turned(shape) : shape_turned(shape);
	v.mirrored = front;
	camera_view(shape == SHAPE_WIDE && !front ? NULL : &v);
	camera_wanted = camera_start(front, w->cw, w->ch, w->m.fps);
}

static void start_capture(void)
{
	start_camera();
	if (mic_ok) mic_ok = mic_start();
}
static void stop_capture(void) { camera_stop(); mic_stop(); jackmic_release(); camera_wanted = false; }

// The HOME Menu needs the camera and mic for itself, so let go of them there.
static void on_apt(APT_HookType t, void *arg)
{
	(void)arg;
	if (in_photo) { if (t == APTHOOK_ONSUSPEND || t == APTHOOK_ONSLEEP) photo_pause(); return; }
	if (in_gallery) { if (t == APTHOOK_ONSUSPEND || t == APTHOOK_ONSLEEP) gallery_pause(); return; }
	if (t == APTHOOK_ONSUSPEND || t == APTHOOK_ONSLEEP) { if (camera_wanted) stop_capture(); }
	else if (t == APTHOOK_ONRESTORE || t == APTHOOK_ONWAKEUP) { if (!camera_wanted) start_capture(); }
}

static void load_config(void)
{
	Settings t = { recorder_gain(), mode_i, 0, SRC_TOP, HK_L_SELECT, -1, SHAPE_WIDE };
	settings_load(&t);
	recorder_set_gain(t.gain);
	if (t.mic >= 0 && t.mode >= 0 && t.mode < NMODES) mode_i = t.mode;   // 2.0 had other modes
	mic_choice = t.mic > 0 ? (MicChoice)t.mic : MIC_JACK;
	front = t.front == 1;
	shape = t.shape;
	source = t.source;
	hotkey = t.hotkey;
}

static void save_config(void)
{
	mkdir("sdmc:/3ds", 0777);
	mkdir(MG_DIR, 0777);
	FILE *f = fopen(MG_CONFIG, "w");
	if (!f) return;
	fprintf(f, "%d %d %d %d %d %d %d\n", recorder_gain(), mode_i, front ? 1 : 0, source, hotkey, mic_choice, shape);
	fclose(f);
}

// The 3DS's own mic is on for a moment meanwhile: keep it out of the meter.
static void jack_again(bool deep)
{
	recorder_mute_level(1000);
	jackmic_again(deep);
	recorder_mute_level(250);
}

static void log_jack(JackState j)
{
	mkdir("sdmc:/3ds", 0777);
	mkdir(MG_DIR, 0777);
	struct stat st;
	const char *path = MG_DIR "/app.log";
	FILE *f = fopen(path, stat(path, &st) == 0 && st.st_size > 32768 ? "w" : "a");
	if (!f) return;
	fprintf(f, MG_VERSION " choice %d, mic: %s, register %02X, detection %02X, result %08lX, plug %d\n",
	        mic_choice, j == JACK_ON ? "jack" : j == JACK_OFF ? "console decides" : "FAILED",
	        jackmic_register(), jackmic_detect(), (unsigned long)jackmic_error(), osIsHeadsetConnected());
	fclose(f);
}

static s64 free_bytes(void)
{
	struct statvfs v;
	if (statvfs("sdmc:/", &v) != 0) return -1;
	return (s64)v.f_bsize * v.f_bfree;
}

static int minutes_left(s64 space)
{
	if (space < 0) return -1;
	const Mode *m = &way()->m;
	u32 rate = recorder_bytes_per_sec();
	if (!rate) rate = m->w * m->h / 6 * m->fps + 65456;
	s64 usable = space - (s64)LOW_SPACE;
	return usable > 0 ? (int)(usable / rate / 60) : 0;
}

static Surface screen(gfxScreen_t s, int turn)
{
	return (Surface){ (u16 *)gfxGetFramebuffer(s, GFX_LEFT, NULL, NULL), s == GFX_TOP ? 400 : 320, turn };
}

static void present(gfxScreen_t s)
{
	Surface f = screen(s, 0);
	GSPGPU_FlushDataCache(f.px, f.w * 240 * 2);
	gfxScreenSwapBuffers(s, false);
}

static void fatal(const char *why)
{
	while (aptMainLoop()) {
		hidScanInput();
		if (hidKeysDown() & KEY_START) break;
		Surface t = screen(GFX_TOP, 0);
		ui_clear(t, 0xD6FD);
		ui_text_top(t, 20, 100, why);
		ui_text_top(t, 20, 124, "Press START to exit.");
		present(GFX_TOP);
		gspWaitForVBlank();
	}
}

int main(void)
{
	gfxInit(GSP_RGB565_OES, GSP_RGB565_OES, false);
	bool new3ds = false;
	APT_CheckNew3DS(&new3ds);
	osSetSpeedupEnable(true);
	if (new3ds) wide[2].m.fps = turned[2].m.fps = 20;
	hidSetRepeatParameters(20, 4);
	ui_set_backdrop((const u16 *)bg_bin);
	romfsInit();

	mic_ok = mic_setup();
	// New 3DS: a core of its own. Old 3DS: most of the shared system core.
	if (!new3ds) APT_SetAppCpuTimeLimit(70);
	const RecorderSetup rs = {
		.ring = (new3ds ? 16 : 6) * 1024 * 1024, .index = 130000, .jpeg = 400 * 1024, .stack = 0x8000,
		.media_cores = { new3ds ? 2 : 1, new3ds ? 1 : 0, new3ds ? 0 : -1 }, .media_prio = 0x2E,
		.writer_core = 0, .writer_prio = 0x2C,
		.quality = new3ds ? 82 : 75, .audio_div = 1, .dir = MG_VIDEOS,
	};
	if (!camera_setup() || !recorder_setup(&rs)) {
		fatal("Not enough memory to start.");
		goto out;
	}
	load_config();
	recorder_set_gain(recorder_gain());
	aptHook(&hook, on_apt, NULL);
	start_capture();

	char msg[96] = "";
	bool msg_err = false, was_active = false, was_saving = false, stopped_low = false;
	u64 msg_until = 0, next_space = 0, next_ui = 0;
	s64 space = -1;
	u32 seen = 0;
	bool page = false, outside_on = outside_running();
	JackState jack = JACK_OFF, logged = JACK_OFF;
	bool heard = false;                    // a voice on the jack
	u64  found_until = 0, retry_at = 0;
	int  retries = 0;
	u64  next_jack = 0, quiet_since = osGetTime();
	int  outside_job = 0;                  // 2: show "one moment", 1: do it

	while (aptMainLoop()) {
		hidScanInput();
		u32 down = hidKeysDown(), rep = hidKeysDownRepeat();
		u64 now = osGetTime();
		bool rec = recorder_active(), saving = recorder_saving();
		const int turn = page ? 0 : shape_turned(shape);     // that page is always read upright
		int go = -1;                               // another page
		down = ui_dpad(turn, down); rep = ui_dpad(turn, rep);

		Button b = BTN_NONE;
		if (rep & KEY_TOUCH) {
			touchPosition tp;
			hidTouchRead(&tp);
			int x = tp.px, y = tp.py;
			ui_point(turn, &x, &y);
			b = ui_hit(x, y, turn, page);
			if (down & KEY_TOUCH) { go = ui_hit_tab(x, y, turn); ui_press(x, y); next_ui = 0; }
			if (!(down & KEY_TOUCH) && b != BTN_GAIN_DOWN && b != BTN_GAIN_UP) b = BTN_NONE;
		}
		if (hidKeysUp() & KEY_TOUCH) { ui_press(-1, -1); next_ui = 0; }
		if (down & KEY_L) go = page ? TAB_PHOTO : TAB_GALLERY;
		if ((down & KEY_R) && !page) go = TAB_PHOTO;
		if (go == (page ? TAB_OUTSIDE : TAB_VIDEO)) go = -1;
		if (page) {
			if (down & KEY_A) b = BTN_SWITCH;
			if (down & KEY_X) b = BTN_SOURCE;
			if (down & KEY_Y) b = BTN_HOTKEY;
			if (down & KEY_B) go = TAB_VIDEO;
		} else {
			if (down & KEY_A) b = BTN_REC;
			if (down & KEY_X) b = BTN_CAMERA;
			if (down & KEY_Y) b = BTN_SHAPE;
			if (down & KEY_SELECT) b = BTN_AUTO;
			if (down & (KEY_LEFT | KEY_RIGHT)) b = BTN_MODE;
			if (down & KEY_B) b = BTN_MIC;
			if (rep & KEY_UP) b = BTN_GAIN_UP;
			if (rep & KEY_DOWN) b = BTN_GAIN_DOWN;
		}
		if (outside_job == 1) {
			outside_job = 0;
			save_config();                         // the module reads it when it starts
			const char *why = NULL;
			if (outside_on) { if (!outside_stop()) why = "It did not stop. Restart the 3DS."; }
			else why = outside_start();
			outside_on = outside_running();
			if (why) { snprintf(msg, sizeof msg, "%s", why); msg_err = true; msg_until = osGetTime() + 9000; }
			next_ui = 0;
		} else if (outside_job) outside_job--;

		if (now >= next_jack) {                    // also after plugging in or out
			next_jack = now + 700;
			jack = jackmic_step(mic_choice);
			if (jack != logged) { logged = jack; quiet_since = now; log_jack(jack); }
		}
		if (now >= next_space) {
			next_space = now + (rec ? 2000 : 5000);
			space = free_bytes();
			if (rec && space >= 0 && space < (s64)LOW_SPACE) { stopped_low = true; recorder_stop(); }
		}

		switch (b) {
		case BTN_REC:
			if (rec) { recorder_stop(); break; }
			if (saving) break;
			msg_err = true;
			msg_until = now + 5000;
			if (!mic_ok) snprintf(msg, sizeof msg, "No microphone. Close other apps, then restart.");
			else if (!camera_wanted || camera_error()) snprintf(msg, sizeof msg, "The camera did not start.");
			else if (space >= 0 && space < (s64)(LOW_SPACE * 2)) snprintf(msg, sizeof msg, "SD card is full.");
			else {
				msg_until = 0;
				stopped_low = false;
				recorder_start(&way()->m);
			}
			break;
		case BTN_GAIN_UP:   recorder_set_gain(recorder_gain() + 2); break;
		case BTN_GAIN_DOWN: recorder_set_gain(recorder_gain() - 2); break;
		case BTN_AUTO:      recorder_autogain(); break;
		case BTN_MIC:       if (!rec) {
				// jack -> jack, half plugged -> the 3DS's own
				mic_choice = mic_choice == MIC_JACK ? MIC_JACK_ALWAYS : mic_choice == MIC_JACK_ALWAYS ? MIC_OWN : MIC_JACK;
				recorder_mute_level(300);
				if (mic_choice == MIC_JACK_ALWAYS) { jack_again(false); log_jack(jack); }   // the plug is in by now
				heard = false; found_until = 0; retry_at = now + 5000; retries = 0;
				next_jack = 0; quiet_since = now; msg_until = 0;
			} break;
		case BTN_CAMERA:
		case BTN_SHAPE:
		case BTN_MODE:
			if (rec || saving) break;
			camera_stop();
			if (b == BTN_CAMERA) front = !front;
			else if (b == BTN_SHAPE) shape = (shape + 1) % SHAPE_COUNT;
			else if (shape != SHAPE_TALL) mode_i = (mode_i + (down & KEY_LEFT ? NMODES - 1 : 1)) % NMODES;
			start_camera();
			msg_err = false; msg_until = b == BTN_CAMERA ? msg_until : now + 4500;
			if (b == BTN_SHAPE && shape == SHAPE_TALL) snprintf(msg, sizeof msg, "Tall clips are in the Gallery, not the 3DS Camera.");
			else if (b == BTN_SHAPE && shape != SHAPE_WIDE)
				snprintf(msg, sizeof msg, "Hold the 3DS like a book, top screen on the %s.", shape == SHAPE_LEFT ? "left" : "right");
			else if (b == BTN_MODE && shape == SHAPE_TALL) snprintf(msg, sizeof msg, "Press Y once more: turned has more sizes.");
			else if (b == BTN_MODE && shape == SHAPE_WIDE && !way()->m.camera_app) snprintf(msg, sizeof msg, "These clips do not show up in the 3DS Camera.");
			else if (b != BTN_CAMERA) msg_until = 0;
			break;
		case BTN_SWITCH:  if (!outside_job) { outside_job = 4; msg_until = 0; next_ui = 0; } break;
		case BTN_SOURCE:  source = (source + 1) % SRC_COUNT; break;
		case BTN_HOTKEY:  hotkey = (hotkey + 1) % HK_COUNT; break;
		default: break;
		}
		if (go >= 0 && !rec && !saving) {
			ui_press(-1, -1);
			msg_until = 0; next_ui = 0;
			if (go == TAB_GALLERY || go == TAB_PHOTO) {     // these need neither this camera nor the mic
				stop_capture();
				while (go == TAB_GALLERY || go == TAB_PHOTO) {
					if (go == TAB_PHOTO) { in_photo = true; go = photo_run(new3ds ? 82 : 75, &shape); in_photo = false; }
					else { in_gallery = true; go = gallery_run(shape_turned(shape)); in_gallery = false; }
				}
				start_capture();
				hidSetRepeatParameters(20, 4);
				next_jack = 0; next_space = 0; quiet_since = osGetTime();
				logged = JACK_OFF;
				down = 0;                      // START closed the gallery, not the app
			}
			page = go == TAB_OUTSIDE;
			if (page) outside_on = outside_running();
			continue;
		}
		if (down & KEY_START) {
			if (rec) recorder_stop();
			else if (!saving) break;
		}

		rec = recorder_active(); saving = recorder_saving();
		if (rec != was_active) {
			aptSetHomeAllowed(!rec);
			aptSetSleepAllowed(!rec);
			was_active = rec;
			if (!rec) saving = was_saving = true;        // report even a very fast save
		}
		if (was_saving && !recorder_saving() && !rec) {
			saving = false;
			msg_err = recorder_error() != REC_OK || stopped_low;
			if (recorder_error() != REC_OK) snprintf(msg, sizeof msg, "SD card error. The clip may be incomplete.");
			else if (stopped_low) snprintf(msg, sizeof msg, "SD card is full. The clip was saved.");
			else snprintf(msg, sizeof msg, "Saved %s", recorder_path() + 5);
			msg_until = now + 8000;
			next_space = 0;
		}
		was_saving = saving;

		Level lv = recorder_level();
		// Until a voice was heard on the jack, noise does not count as sound.
		if (jack != JACK_ON) heard = false;
		else if (lv.hold > 1200 && !heard) { heard = true; found_until = now + 6000; retries = 0; log_jack(jack); }
		if (jack != JACK_ON || lv.hold > (heard ? 60 : 1200)) quiet_since = now;
		bool dead = jack == JACK_ON && now - quiet_since > 4000;
		if (dead) heard = false;
		if (dead && !rec && !saving && !page && now >= retry_at) {     // never during a recording
			retry_at = now + 4000;
			jack_again(retries++ % 2);
			if (retries <= 4) log_jack(jack);
		}
		const bool half = mic_choice == MIC_JACK_ALWAYS;
		const char *hint = page ? NULL : now < found_until && half && !rec ? "Sound found. Hold it there and tape it."
		                 : !dead ? NULL : half ? "Talk and pull the plug slowly out, about 3 mm."
		                 : now / 5000 % 2 ? "2 black rings? Press B: half plugged." : "3 black rings: push the plug all the way in.";
		UiState u = {
			.want_jack = mic_choice != MIC_OWN, .jack_half = half, .jack_on = jack == JACK_ON, .jack_failed = jack == JACK_FAILED, .mic_ok = mic_ok,
			.recording = rec, .saving = saving, .autogain = recorder_autogain_active(),
			.front_camera = front, .gain = recorder_gain(), .peak = lv.peak, .hold = lv.hold,
			.clip = lv.clip_ms > 0, .seconds = recorder_seconds(), .minutes_left = minutes_left(space),
			.dropped_pct = recorder_repeated_pct(), .mode = way()->m.name, .fps = way()->m.fps, .shape = shape,
			.message = now < msg_until ? msg : hint,
			.message_is_error = now < msg_until ? msg_err : dead,
			.outside_page = page, .outside_on = outside_on, .outside_busy = outside_job != 0,
			.version = MG_VERSION, .source = sources[source], .hotkey = hotkeys[hotkey],
		};

		Frame *f = camera_acquire(seen);
		if (f) {
			seen = f->seq;
			Surface t = screen(GFX_TOP, page ? 0 : shape_turned(shape));
			const View *v = &way()->cut;
			ui_draw_frame(t, f->px, f->w, f->h, (Part){ v->x, v->y, v->cw, v->ch });
			camera_release(f);
			ui_draw_overlay(t, &u);
			present(GFX_TOP);
		} else if (camera_error()) {
			Surface t = screen(GFX_TOP, 0);
			char e[48];
			snprintf(e, sizeof e, "Camera error %08lX", (unsigned long)camera_error());
			ui_clear(t, 0xD6FD);
			ui_text_top(t, 20, 108, e);
			present(GFX_TOP);
		}
		if (now >= next_ui) {
			next_ui = now + 45;
			ui_draw_bottom(screen(GFX_BOTTOM, page ? 0 : shape_turned(shape)), &u);
			present(GFX_BOTTOM);
		}
		gspWaitForVBlank();
	}

	aptUnhook(&hook);
	recorder_stop();
	while (recorder_active()) svcSleepThread(5000000);
	save_config();
	jackmic_release();
out:
	recorder_teardown();
	aptSetHomeAllowed(true);
	aptSetSleepAllowed(true);
	camera_teardown();
	mic_teardown();
	romfsExit();
	gfxExit();
	return 0;
}
