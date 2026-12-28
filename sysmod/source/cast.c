#include "cast.h"
#include "hw.h"
#include "strip_enc.h"
#include <string.h>

#define PX_CAP   (800 * 240 * 3)        // the largest top screen
#define ARENA    (72 * 1024)            // coded data of one worker for one picture
#define CELL_CAP 14000                  // one strip; also has to fit a message
#define SLOTS    2
#define WORKERS  2
#define STILL_Q  88                     // a strip that rests is sent once more in this quality
#define MS       (SYSCLOCK_ARM11 / 1000)

enum { FREE, READY, TAKEN };
typedef struct { CastFrame f; u8 *px; u8 *arena[WORKERS]; volatile int state; } Slot;
static Slot slot[SLOTS];
static volatile bool on, taking;        // taking: the engine is inside its loop body
static McOptions opt = { 0, 30, 0, 0, 1, {0} };
static volatile int hold = ST_STARTING, shown_state = ST_STARTING;
static volatile u64 hold_until;
static volatile bool again, no_memory;

// -------------------------------------------------------------- the current job
static struct {
	LightLock lock;
	u32 gen;
	bool open;
	int slot, n, left, cols, step;
	FbInfo fb;
	bool half;
	struct { u8 state, owner, force; u64 since, hash; const Quant *q; u64 old; } c[MC_MAX_STRIPS];   // state 0 waiting, 1 in work, 2 done
	u32 used[WORKERS];
} job;
static LightEvent wake[WORKERS], done, go;
static StripWork work[WORKERS];
static int workers;

// Everything a worker needs, copied while the job cannot change.
typedef struct {
	u32 gen, room; int i, slot, stride, step, cols, fmt; bool half, force;
	const u8 *px; u8 *dst; u64 old; const Quant *q;
} Task;
static Thread threads[WORKERS];
static volatile bool busy[WORKERS];       // may touch the big buffers

// The strip to do next. -1: nothing left; -2: others are still at it.
static int claim(int w, Task *t)
{
	int r = -1;
	LightLock_Lock(&job.lock);
	if (job.open && on) {
		u64 now = svcGetSystemTick();
		for (int i = 0; i < job.n && r < 0; i++) if (job.c[i].state == 0) r = i;
		// A game that needs its whole core never lets that core's worker finish:
		// the other one does the same strip again.
		for (int i = 0; i < job.n && r < 0; i++)
			if (job.c[i].state == 1) { if (job.c[i].owner != w && now - job.c[i].since > 8 * MS) r = i; else r = -2; }
		if (r >= 0) {
			job.c[r].state = 1; job.c[r].owner = (u8)w; job.c[r].since = now;
			const Slot *s = &slot[job.slot];
			const int wide = job.half ? 32 : 16, x = r * wide;
			*t = (Task){ .gen = job.gen, .room = ARENA - job.used[w], .i = r, .slot = job.slot, .stride = (int)job.fb.stride, .step = job.step,
			             .cols = job.cols - x < wide ? job.cols - x : wide, .fmt = (int)job.fb.fmt, .half = job.half, .force = job.c[r].force,
			             .px = s->px + (u32)(x * job.step) * job.fb.stride, .dst = s->arena[w] + job.used[w], .old = job.c[r].old, .q = job.c[r].q };
			busy[w] = true;
		}
	}
	LightLock_Unlock(&job.lock);
	return r;
}

static void do_strip(int w, const Task *t)
{
	u64 h = strip_hash(t->px, t->stride, t->cols * t->step);
	size_t len = 0;
	const bool coded = h != t->old || t->force;
	if (coded) len = strip_encode(&work[w], t->px, t->fmt, t->stride, t->step, t->cols, t->half, t->q,
	                              t->dst, t->room < CELL_CAP ? t->room : CELL_CAP);
	LightLock_Lock(&job.lock);
	busy[w] = false;
	if (job.open && job.gen == t->gen && job.c[t->i].state == 1) {
		job.c[t->i].state = 2;
		job.c[t->i].hash = coded && !len ? 0 : h;            // did not fit: next time
		slot[t->slot].f.c[t->i] = (CastCell){ .data = t->dst, .len = (u16)len, .quality = (u8)t->q->quality, .state = 2 };
		job.used[w] += (len + 7) & ~7u;
		if (--job.left == 0) LightEvent_Signal(&done);
	}
	LightLock_Unlock(&job.lock);
}

static void worker(void *arg)
{
	int w = (int)(uintptr_t)arg;
	Task t = {0};
	for (;;) {
		LightEvent_Wait(&wake[w]);
		for (;;) {
			int i = claim(w, &t);
			if (i == -1) break;
			if (i == -2) { svcSleepThread(1000000); continue; }
			do_strip(w, &t);
		}
	}
}

// ------------------------------------------------------------------ the engine
static u64 seen[2][MC_MAX_STRIPS];      // what the viewer has
static u8  seen_q[2][MC_MAX_STRIPS], still[2][MC_MAX_STRIPS];
static Quant quant[3];                  // 0, 1: taking turns; 2: STILL_Q
static int  qi, quality = 60;
static u32  frame_no, last_pa[2];
static u64  due[2], last_shot[2], changed[2], stat_from;
static u64  waited, waiting_since;
static u32  frames[2], enc_ticks, enc_n;
static u16  fps10[2];
static u8   enc_ms;
static FbInfo last_fb[2];

static void set_quality(int q)
{
	if (q == quant[qi].quality) return;
	quant_set(&quant[qi ^ 1], q);
	qi ^= 1;
}

// Once a second: the figures for the viewer, and a quality that suits the Wi-Fi.
static void every_second(u64 now)
{
	u64 span = now - stat_from;
	if (span < SYSCLOCK_ARM11) return;
	for (int s = 0; s < 2; s++) { fps10[s] = (u16)((u64)frames[s] * 10 * SYSCLOCK_ARM11 / span); frames[s] = 0; }
	enc_ms = enc_n ? (u8)(enc_ticks / enc_n / MS > 255 ? 255 : enc_ticks / enc_n / MS) : 0;
	enc_ticks = enc_n = 0;
	int pct = (int)(waited * 100 / span), most = hw_new3ds ? 85 : 75;
	waited = 0;
	stat_from = now;
	if (opt.quality) { quality = opt.quality; return; }
	// Fewer pictures a second are worse than less detail, down to a point.
	int f = fps10[0] > fps10[1] ? fps10[0] : fps10[1], enough = (opt.fps < 30 ? opt.fps : 30) * 8;
	if (pct > 20) quality -= f < enough / 2 ? 10 : f < enough ? 4 : 0; else if (pct < 8) quality += 3;
	quality = quality < 38 ? 38 : quality > most ? most : quality;
}

static bool wanted(int sc) { return opt.screens == 0 || opt.screens == sc + 1; }

// Which screen's turn it is, or -1. The bottom one is asked half as often if both are shown.
static int pick(u64 now)
{
	int best = -1; s64 late = 0;
	for (int s = 0; s < 2; s++) {
		if (!wanted(s) || now < due[s]) continue;
		s64 l = (s64)(now - due[s]) * (s ? 1 : 2) + 1;
		if (best < 0 || l > late) { best = s; late = l; }
	}
	return best;
}

static bool usable(int sc, const FbInfo *fb, u64 now)
{
	if (!fb->pa) return false;
	const FbInfo *l = &last_fb[sc];
	if (fb->fmt != l->fmt || fb->stride != l->stride || fb->cols != l->cols || (fb->pa < 0x20000000u) != (l->pa < 0x20000000u))
		changed[sc] = now;                              // may still be setting the screen up
	last_fb[sc] = *fb;
	return now - changed[sc] >= SYSCLOCK_ARM11 / 5 && fb->cols * fb->stride <= PX_CAP;
}

static void encode(int sc, int si, const FbInfo *fb, u64 now)
{
	Slot *s = &slot[si];
	const int cols = sc ? 320 : 400, n = MC_STRIPS(cols, opt.half);
	int better = 0, refresh = (int)(now / SYSCLOCK_ARM11) % (n * 2);
	static u32 refreshed[2];
	const u32 second = (u32)(now / SYSCLOCK_ARM11);

	LightLock_Lock(&job.lock);
	job.gen++;
	job.slot = si; job.n = job.left = n; job.cols = cols; job.step = fb->cols == 800 ? 2 : 1;
	job.fb = *fb; job.half = opt.half;
	job.used[0] = job.used[1] = 0;
	for (int i = 0; i < n; i++) {
		job.c[i].state = 0; job.c[i].old = seen[sc][i]; job.c[i].force = 0; job.c[i].q = &quant[qi];
		s->f.c[i].len = 0; s->f.c[i].state = 0;
		if (still[sc][i] >= 4 && seen_q[sc][i] < STILL_Q && better < 3) { job.c[i].force = 1; job.c[i].q = &quant[2]; better++; }
		if (i == refresh && refreshed[sc] != second) { job.c[i].force = 1; job.c[i].q = &quant[2]; }
	}
	refreshed[sc] = second;
	job.open = true;
	LightLock_Unlock(&job.lock);
	LightEvent_Clear(&done);
	for (int w = 0; w < workers; w++) LightEvent_Signal(&wake[w]);
	for (int t = 0; t < 60 && on; t++) if (LightEvent_WaitTimeout(&done, 5000000) == 0 || !job.left) break;
	LightLock_Lock(&job.lock);
	job.open = false;                                       // whoever is late now is late for nothing
	LightLock_Unlock(&job.lock);

	int out = 0;
	for (int i = 0; i < n; i++) {
		if (job.c[i].state != 2) { s->f.c[i].len = 0; continue; }
		bool same = job.c[i].hash == job.c[i].old;
		still[sc][i] = same ? (still[sc][i] < 250 ? still[sc][i] + 1 : 250) : 0;
		seen[sc][i] = job.c[i].hash;
		if (s->f.c[i].len) { seen_q[sc][i] = s->f.c[i].quality; out++; }
	}
	enc_ticks += (u32)(svcGetSystemTick() - now); enc_n++;
	if (!out) return;
	frames[sc]++;
	s->f.frame = ++frame_no; s->f.ms = (u32)(now / MS); s->f.screen = (u8)sc; s->f.half = opt.half; s->f.n = (u8)n;
	__atomic_store_n(&s->state, READY, __ATOMIC_RELEASE);
}

static void step(void)
{
	u64 now = svcGetSystemTick();
	if (hold_until && now >= hold_until) { hold_until = 0; hold = ST_OK; }
	if (hold != ST_OK) { shown_state = hold; svcSleepThread(20000000); return; }
	if (again) {
		again = false;
		memset(seen, 0, sizeof seen); memset(still, 0, sizeof still); memset(last_pa, 0, sizeof last_pa);
	}
	every_second(now);
	set_quality(quality);
	int sc = pick(now), si = slot[0].state == FREE ? 0 : slot[1].state == FREE ? 1 : -1;
	if (sc < 0 || si < 0) { svcSleepThread(hw_new3ds ? 1000000 : 2000000); return; }
	const u64 period = SYSCLOCK_ARM11 / (opt.fps ? opt.fps : 30);

	FbInfo fb = hw_fb(sc);
	if (!usable(sc, &fb, now)) {
		due[sc] = now + 20 * MS;
		if (now - last_shot[0] > SYSCLOCK_ARM11 && now - last_shot[1] > SYSCLOCK_ARM11) shown_state = ST_NO_PICTURE;
		return;
	}
	// The same buffer still shown: nothing new was drawn, as a rule. Look anyway every 100 ms.
	if (fb.pa == last_pa[sc] && now - last_shot[sc] < SYSCLOCK_ARM11 / 10) { due[sc] = now + 3 * MS; return; }
	if (!hw_fb_copy(&fb, slot[si].px, fb.cols * fb.stride)) {
		due[sc] = now + 30 * MS;
		if (now - last_shot[0] > SYSCLOCK_ARM11 && now - last_shot[1] > SYSCLOCK_ARM11) shown_state = ST_NO_PICTURE;
		return;
	}
	shown_state = ST_OK;
	last_pa[sc] = fb.pa;
	last_shot[sc] = now;
	// a little early, then wait for the game's next picture (see above)
	due[sc] = now + (sc && wanted(0) && !hw_new3ds ? period * 3 / 2 : period) - 6 * MS;
	encode(sc, si, &fb, now);
}

static void engine(void *arg)
{
	(void)arg;
	for (;;) {
		taking = true;
		__sync_synchronize();
		if (on) { step(); continue; }
		taking = false;
		__sync_synchronize();
		LightEvent_Wait(&go);
	}
}

// ------------------------------------------------------------------- interface
void cast_init(void)
{
	strip_init();
	quant_set(&quant[0], quality); quant_set(&quant[1], quality); quant_set(&quant[2], STILL_Q);
	LightLock_Init(&job.lock);
	LightEvent_Init(&done, RESET_ONESHOT);
	LightEvent_Init(&go, RESET_ONESHOT);
	for (int w = 0; w < WORKERS; w++) LightEvent_Init(&wake[w], RESET_ONESHOT);
	// The lowest priority there is: the time that system modules and the game leave unused.
	// Old 3DS: both cores. New 3DS: core 2, which games leave alone, and the system core.
	const int cores[WORKERS] = { 1, hw_new3ds ? 2 : 0 };
	for (int w = 0; w < WORKERS; w++)
		if ((threads[workers] = threadCreate(worker, (void *)(uintptr_t)workers, 0x2000, 0x3F, cores[w], false))) workers++;
	threadCreate(engine, NULL, 0x1800, 0x2E, 1, true);
	mc_log("%d workers", workers);
}

bool cast_start(void)
{
	if (on) return true;
	no_memory = true;
	for (int i = 0; i < SLOTS; i++) {
		slot[i].state = FREE;
		if (!(slot[i].px = big_alloc(PX_CAP + 16))) return big_free_all(), false;
		for (int w = 0; w < WORKERS; w++) if (!(slot[i].arena[w] = big_alloc(ARENA))) return big_free_all(), false;
	}
	no_memory = false;
	hw_forget_app();
	memset(due, 0, sizeof due); memset(last_shot, 0, sizeof last_shot); memset(last_fb, 0, sizeof last_fb);
	again = true; waited = waiting_since = 0; stat_from = svcGetSystemTick(); shown_state = ST_STARTING;
	frames[0] = frames[1] = 0;
	on = true;
	LightEvent_Signal(&go);
	return true;
}

// Waits until no thread can touch the memory any more.
void cast_stop(void)
{
	if (!on) return;
	on = false;
	__sync_synchronize();
	while (taking) svcSleepThread(1000000);
	// A worker may be in the middle of a strip and get no time from the game: let it finish first.
	for (int w = 0; w < workers; w++) {
		if (!busy[w]) continue;
		svcSetThreadPriority(threadGetHandle(threads[w]), 0x20);
		while (busy[w]) svcSleepThread(1000000);
		svcSetThreadPriority(threadGetHandle(threads[w]), 0x3F);
	}
	big_free_all();
}

void cast_options(const McOptions *o)
{
	McOptions n = *o;
	if (n.screens > 2) n.screens = 0;
	if (n.fps < 5 || n.fps > 60) n.fps = 30;
	if (n.quality && (n.quality < 10 || n.quality > 95)) n.quality = 0;
	n.half = n.half != 0;
	bool redo = n.half != opt.half || n.screens != opt.screens;
	opt = n;
	if (n.quality) quality = n.quality;
	if (redo) again = true;
}

void cast_hold(int reason, int ms)
{
	hold_until = ms > 0 ? svcGetSystemTick() + (u64)ms * MS : 0;
	hold = reason;
	if (reason != ST_OK) hw_forget_app();
}
void cast_all_again(void) { again = true; }
int  cast_state(void) { return on ? shown_state : hold != ST_OK ? hold : no_memory ? ST_MEMORY : ST_STARTING; }
bool cast_on(void) { return on; }
bool cast_wanted(void) { return hold != ST_APPLET && hold != ST_LID && hold != ST_MEMORY; }

CastFrame *cast_next(void)
{
	int b = -1;
	for (int i = 0; i < SLOTS; i++)
		if (__atomic_load_n(&slot[i].state, __ATOMIC_ACQUIRE) == READY && (b < 0 || (s32)(slot[i].f.frame - slot[b].f.frame) < 0)) b = i;
	if (b < 0) return NULL;
	slot[b].state = TAKEN;
	return &slot[b].f;
}
void cast_done(CastFrame *f) { __atomic_store_n(&((Slot *)f)->state, FREE, __ATOMIC_RELEASE); }

void cast_waiting(bool yes)
{
	u64 now = svcGetSystemTick();
	if (yes && !waiting_since) waiting_since = now;
	else if (waiting_since) { waited += now - waiting_since; waiting_since = yes ? now : 0; }
}

void cast_stats(u16 f[2], u8 *e, u8 *q) { f[0] = fps10[0]; f[1] = fps10[1]; *e = enc_ms; *q = (u8)quality; }
