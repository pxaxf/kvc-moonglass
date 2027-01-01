#include "camera.h"
#include "jpeg.h"
#include "mem.h"
#include <string.h>

#ifdef MOONGLASS_MODULE
#define CAMERA_CORE 1
#define NFRAMES 3                         // filling, newest, encoding
#define MAX_BYTES (480 * 240 * 2)
#else
#define CAMERA_CORE 0
#define NFRAMES 4                         // ... and one on screen
#define MAX_BYTES (640 * 480 * 2)
#endif

LightEvent camera_frame_event;

static Frame     frames[NFRAMES];
static LightLock lock;
static int       newest = -1;
static u32       seq;
static Thread    thread;
static Handle    stop_event;
static volatile Result last_error;
static struct { u32 select; int w, h; CAMU_Size size; CAMU_FrameRate rate; } cfg;

static View view;
static bool cut;
void camera_view(const View *v) { cut = v != NULL; if (v) view = *v; }

static size_t encode_yuyv(Frame *f, u8 *dst, size_t cap)
{
	return cut ? view_encode(f->px, f->w, f->h, &view, dst, cap) : jpeg_encode_yuyv(f->px, f->w, f->h, dst, cap);
}

static int pick_free(void)
{
	int n = -1;
	LightLock_Lock(&lock);
	for (int i = 0; i < NFRAMES; i++)
		if (i != newest && frames[i].refs == 0) { n = i; break; }
	LightLock_Unlock(&lock);
	return n < 0 ? 0 : n;                 // cannot happen: one buffer more than users
}

static Result configure(u32 *unit)
{
	Result r;
	// 480x240, the 3DS Camera's own video size: the middle of the full picture
	r = cfg.w == 480 ? CAMU_SetDetailSize(cfg.select, 480, 240, 0, 80, 639, 399, CONTEXT_A)
	                 : CAMU_SetSize(cfg.select, cfg.size, CONTEXT_A);
	if (R_FAILED(r)) return r;
	if (R_FAILED(r = CAMU_SetOutputFormat(cfg.select, OUTPUT_YUV_422, CONTEXT_A))) return r;
	if (R_FAILED(r = CAMU_SetFrameRate(cfg.select, cfg.rate))) return r;
	CAMU_SetNoiseFilter(cfg.select, true);
	CAMU_SetAutoExposure(cfg.select, true);
	CAMU_SetAutoWhiteBalance(cfg.select, true);
	if (R_FAILED(r = CAMU_SetTrimming(PORT_CAM1, false))) return r;
	if (R_FAILED(r = CAMU_GetMaxBytes(unit, cfg.w, cfg.h))) return r;
	if (R_FAILED(r = CAMU_SetTransferBytes(PORT_CAM1, *unit, cfg.w, cfg.h))) return r;
	if (R_FAILED(r = CAMU_Activate(cfg.select))) return r;
	return 0;
}

static void camera_thread(void *arg)
{
	(void)arg;
	const u32 bytes = cfg.w * cfg.h * 2;
	Handle ev[3] = { stop_event, 0, 0 };  // stop, buffer error, frame received
	u32 unit = 0;
	int cur = -1;

	Result r = camInit();
	if (R_FAILED(r)) { last_error = r; return; }
	r = configure(&unit);
	if (R_SUCCEEDED(r)) r = CAMU_GetBufferErrorInterruptEvent(&ev[1], PORT_CAM1);

	bool restart = true;
	while (R_SUCCEEDED(r)) {
		if (restart) {
			if (ev[2]) { svcCloseHandle(ev[2]); ev[2] = 0; }
			CAMU_StopCapture(PORT_CAM1);
			if (R_FAILED(r = CAMU_ClearBuffer(PORT_CAM1))) break;
		}
		if (!ev[2]) {
			cur = pick_free();
			if (R_FAILED(r = CAMU_SetReceiving(&ev[2], frames[cur].px, PORT_CAM1, bytes, (s16)unit))) break;
		}
		if (restart) {
			if (R_FAILED(r = CAMU_StartCapture(PORT_CAM1))) break;
			restart = false;
		}

		s32 which = -1;
		Result w = svcWaitSynchronizationN(&which, ev, 3, false, 1000000000LL);
		if (R_FAILED(w)) { r = w; break; }
		if (w != 0 || which == 1) { restart = true; continue; }  // timeout or overrun
		if (which == 0) break;

		svcCloseHandle(ev[2]); ev[2] = 0;
		LightLock_Lock(&lock);
		frames[cur].tick = svcGetSystemTick();
		frames[cur].seq = ++seq;
		frames[cur].w = cfg.w;
		frames[cur].h = cfg.h;
		newest = cur;
		LightLock_Unlock(&lock);
		LightEvent_Signal(&camera_frame_event);
	}

	CAMU_StopCapture(PORT_CAM1);
	bool busy = false;
	for (int i = 0; i < 200 && R_SUCCEEDED(CAMU_IsBusy(&busy, PORT_CAM1)) && busy; i++)
		svcSleepThread(1000000);
	CAMU_ClearBuffer(PORT_CAM1);
	CAMU_Activate(SELECT_NONE);
	if (ev[2]) svcCloseHandle(ev[2]);
	if (ev[1]) svcCloseHandle(ev[1]);
	camExit();
	last_error = R_FAILED(r) ? r : 0;
}

bool camera_setup(void)
{
	LightLock_Init(&lock);
	LightEvent_Init(&camera_frame_event, RESET_ONESHOT);
	for (int i = 0; i < NFRAMES; i++)
	{
		if (!(frames[i].px = big_alloc(MAX_BYTES))) return false;
		frames[i].encode = encode_yuyv;
		frames[i].refs = 0;
	}
	return R_SUCCEEDED(svcCreateEvent(&stop_event, RESET_STICKY));
}

void camera_teardown(void)
{
	camera_stop();
	for (int i = 0; i < NFRAMES; i++) { big_free(frames[i].px); frames[i].px = NULL; }
	if (stop_event) svcCloseHandle(stop_event);
	stop_event = 0;
}

bool camera_start(bool front, int w, int h, int fps)
{
	if (thread) return true;
	cfg.select = front ? SELECT_IN1 : SELECT_OUT1;
	cfg.w = w; cfg.h = h;
	cfg.size = w == 640 ? SIZE_VGA : SIZE_CTR_TOP_LCD;
	// the variable rates let the camera expose longer in dim rooms
	cfg.rate = fps >= 30 ? FRAME_RATE_30_TO_10 : fps >= 15 ? FRAME_RATE_20_TO_10 : FRAME_RATE_10;
	last_error = 0;
	newest = -1;
	svcClearEvent(stop_event);
	thread = threadCreate(camera_thread, NULL, 0x2000, 0x1A, CAMERA_CORE, false);
	return thread != NULL;
}

void camera_stop(void)
{
	if (!thread) return;
	svcSignalEvent(stop_event);
	threadJoin(thread, U64_MAX);
	threadFree(thread);
	thread = NULL;
	LightLock_Lock(&lock);
	newest = -1;
	LightLock_Unlock(&lock);
}

u8 *camera_buffer(int i) { return i < NFRAMES ? frames[i].px : NULL; }
Result camera_error(void) { return last_error; }

Frame *camera_acquire(u32 last_seq)
{
	Frame *f = NULL;
	LightLock_Lock(&lock);
	if (newest >= 0 && frames[newest].seq != last_seq) { f = &frames[newest]; f->refs++; }
	LightLock_Unlock(&lock);
	return f;
}

void camera_release(Frame *f)
{
	if (!f) return;
	LightLock_Lock(&lock);
	f->refs--;
	LightLock_Unlock(&lock);
}
