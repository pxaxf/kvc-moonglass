#include "cast.h"
#include "hw.h"
#include "strip_enc.h"
#include <string.h>

#define PX_CAP   (800 * 240 * 3)        // the largest top screen
#define ARENA    (72 * 1024)            // coded data of one worker for one picture
#define CELL_CAP 20000                  // one strip
#define SLOTS    2
#define WORKERS  2
#define BLOCKS   15
#define MS       (SYSCLOCK_ARM11 / 1000)

typedef struct {
	const u8 *data;
	u16 len, taken, mask;
	u8 quality, version, whole;
	volatile u8 state;                  // 0 waiting, 1 in work, 2 coded
	u8 owner;
	u64 since;
} Cell;
typedef struct {
	volatile bool active, coded;        // coded: no cell will change any more
	u32 frame, ms;
	int screen, n;
	bool half;
	Cell c[MC_MAX_STRIPS];
	u8 version[MC_MAX_STRIPS];          // of every strip after this picture
	u8 *px, *arena[WORKERS];
} Slot;
static Slot slot[SLOTS];
static volatile bool on, taking;        // taking: the engine is inside its loop body
static McOptions opt = { 0, 30, 0, 2, 1, {0} };
static bool half;                       // the size at the moment
static volatile int hold = ST_STARTING, shown_state = ST_STARTING;
static volatile u64 hold_until;
static volatile bool again, no_memory;
LightEvent cast_news;

// What the viewer has, per block. Changed under job.lock only.
static u32 seen[2][MC_MAX_STRIPS][BLOCKS];              // its number; 0: unknown
static u8  seen_q[2][MC_MAX_STRIPS][BLOCKS], still[2][MC_MAX_STRIPS][BLOCKS];
static u8  version[2][MC_MAX_STRIPS];
static u32 sent_in[2][MC_MAX_STRIPS], bad[2];
static volatile bool more[2];                           // look again soon even if the game draws nothing new

// -------------------------------------------------------------- the current job
static struct {
	LightLock lock;
	u32 gen;
	bool open;
	int slot, n, left, cols, step, fine_left;
	FbInfo fb;
	const Quant *q;
	u32 used[WORKERS], done_by[WORKERS];
	u32 bytes, blocks, fines;
} job;
static LightEvent wake[WORKERS], done, go;
static BlockWork work[WORKERS];
static int workers;
static Quant quant[4], fine_q;                          // quant: taking turns, a late worker may still read an old one
static Thread threads[WORKERS];
static volatile bool busy[WORKERS];                     // may touch the big buffers

// Everything a worker needs, copied while the job cannot change.
typedef struct {
	u32 gen, room; int i, slot, sc, stride, step, cols, fmt, fine; bool half;
	const u8 *px; u8 *dst; const Quant *q;
	u32 old[BLOCKS]; u16 rests;                     // rests: blocks to be sharpened if they did not change
} Task;

// The strip to do next. -1: nothing left; -2: others are still at it.
static int claim(int w, Task *t)
{
	int r = -1;
	LightLock_Lock(&job.lock);
	if (job.open && on) {
		Slot *s = &slot[job.slot];
		u64 now = svcGetSystemTick();
		for (int i = 0; i < job.n && r < 0; i++) if (s->c[i].state == 0) r = i;
		// A game that needs its whole core never lets that core's worker finish:
		// the other one does the same strip again.
		for (int i = 0; i < job.n && r < 0; i++)
			if (s->c[i].state == 1) { if (s->c[i].owner != w && now - s->c[i].since > 8 * MS) r = i; else r = -2; }
		if (r >= 0) {
			s->c[r].state = 1; s->c[r].owner = (u8)w; s->c[r].since = now;
			const int wide = s->half ? 32 : 16, x = r * wide, sc = s->screen;
			t->gen = job.gen; t->room = ARENA - job.used[w]; t->i = r; t->slot = job.slot; t->sc = sc;
			t->stride = (int)job.fb.stride; t->step = job.step; t->fmt = (int)job.fb.fmt; t->half = s->half;
			t->cols = job.cols - x < wide ? job.cols - x : wide;
			t->px = s->px + (u32)(x * job.step) * job.fb.stride;
			t->dst = s->arena[w] + job.used[w];
			t->q = job.q;
			t->fine = job.fine_left;
			memcpy(t->old, seen[sc][r], sizeof t->old);
			t->rests = 0;
			for (int m = 0; m < BLOCKS; m++) if (still[sc][r][m] >= 3 && seen_q[sc][r][m] < MC_FINE_Q) t->rests |= (u16)(1 << m);
			busy[w] = true;
		}
	}
	LightLock_Unlock(&job.lock);
	return r;
}

static void do_strip(int w, const Task *t)
{
	static const u8 bpps[5] = { 4, 3, 2, 2, 2 };
	const int n = MC_BLOCKS(t->half);
	u32 h[BLOCKS] = {0}, changed = 0, fine = 0;
	strip_hash(t->px, bpps[t->fmt], t->stride, t->step, t->cols, t->half, h);
	int fines = 0, mains = 0;
	for (int m = 0; m < n; m++) {
		if (h[m] != t->old[m]) { changed |= 1u << m; mains++; }
		else if ((t->rests >> m & 1) && fines < t->fine) { fine |= 1u << m; fines++; }
	}
	size_t len = 0;
	if (changed | fine) len = strip_encode(&work[w], t->px, t->fmt, t->stride, t->step, t->cols, t->half, changed, fine, t->q, &fine_q,
	                                       t->dst, t->room < CELL_CAP ? t->room : CELL_CAP);
	bool news = false;
	LightLock_Lock(&job.lock);
	busy[w] = false;
	Cell *c = &slot[t->slot].c[t->i];
	if (job.open && job.gen == t->gen && c->state == 1) {
		if (len) {
			c->data = t->dst; c->len = (u16)len; c->taken = 0;
			c->mask = (u16)(changed | fine); c->quality = (u8)t->q->quality;
			c->whole = (changed | fine) == (1u << n) - 1;
			c->version = ++version[t->sc][t->i];
			sent_in[t->sc][t->i] = slot[t->slot].frame;
			job.used[w] += (len + 7) & ~7u;
			job.fine_left -= fines;
			job.bytes += len; job.blocks += mains; job.fines += fines;
			news = true;
		}
		if (len || !(changed | fine)) for (int m = 0; m < n; m++) {
			u8 *st = &still[t->sc][t->i][m], *sq = &seen_q[t->sc][t->i][m];
			if (changed >> m & 1) { *st = 0; *sq = (u8)t->q->quality; } else if (*st < 250) ++*st;
			if (fine >> m & 1) *sq = MC_FINE_Q;
			seen[t->sc][t->i][m] = h[m];
		}                                                // else: it did not fit, and is still different next time
		job.done_by[w]++;
		__atomic_store_n(&c->state, 2, __ATOMIC_RELEASE);
		if (--job.left == 0) LightEvent_Signal(&done);
	}
	LightLock_Unlock(&job.lock);
	if (news) LightEvent_Signal(&cast_news);
}

static void worker(void *arg)
{
	int w = (int)(uintptr_t)arg;
	static Task tasks[WORKERS];
	Task *t = &tasks[w];
	for (;;) {
		LightEvent_Wait(&wake[w]);
		for (;;) {
			int i = claim(w, t);
			if (i == -1) break;
			if (i == -2) { svcSleepThread(1000000); continue; }
			do_strip(w, t);
		}
	}
}

// ------------------------------------------------------ how good, how often
static volatile u32 rate = 250000;       // bytes a second for pictures
static int  quality = 50;
static int  target10 = 300;              // pictures a second to aim for, times 10
static u32  cost = 60 << 8;              // bytes of one block at quality 70, times 256
static u32  last_blocks[2] = { 375, 300 };   // that changed in the last picture
static u16  fps10[2];
static u8   enc_ms;

// Size of a picture by quality, 25..85 in steps of 5, 256 = that at 70 (measured on game pictures)
static const u16 size_at[13] = { 125, 142, 156, 169, 182, 193, 207, 223, 238, 256, 282, 315, 366 };
static int size_of(int q)
{
	if (q <= 25) return size_at[0];
	if (q >= 85) return size_at[12];
	int i = (q - 25) / 5, f = (q - 25) % 5;
	return size_at[i] + (size_at[i + 1] - size_at[i]) * f / 5;
}

// Before a picture: the best quality that keeps it within its share of the Wi-Fi.
static void plan(int sc)
{
	const u32 total = (sc ? 300 : 375) * (half ? 104 : 375) / 375;
	// how many pictures share the second: those of a screen that hardly changes count nothing
	const bool other = opt.screens == 0 && last_blocks[!sc] > 40;
	int all10 = other ? target10 * 5 / 3 : target10;
	const int real10 = (fps10[0] + fps10[1]) * 5 / 4;       // the game or the processor may be slower than the plan
	if (last_blocks[sc] > total / 3 && real10 > 50 && real10 < all10) all10 = real10 > all10 / 2 ? real10 : all10 / 2;
	const u32 budget = rate * 10 / (u32)all10;
	u32 blocks = last_blocks[sc] + last_blocks[sc] / 8;
	if (blocks < total / 2) blocks = total / 2;             // a new scene may come at any time
	if (blocks > total) blocks = total;
	const u32 want = (u32)(((u64)budget << 16) / ((u64)cost * blocks + 1));       // size factor, 256 = quality 70
	int q = 25;
	// detail costs time as well: with a busy processor speed comes first
	const int most_q = enc_ms > 30 && real10 < opt.fps * 10 ? 64 : hw_new3ds ? 85 : 82;
	while (q < most_q && (u32)size_of(q + 1) <= want) q++;
	if (opt.quality) { quality = opt.quality; job.fine_left = 24; return; }
	// Below about 45 the picture falls apart: better fewer pictures. Above 60 there is room for more.
	const int most = opt.fps * 10, least = most < 150 ? most : 150;
	if (q < 45) target10 -= target10 / 24 + 1; else if (q > 58) target10 += target10 / 40 + 1;
	target10 = target10 < least ? least : target10 > most ? most : target10;
	quality = q < 35 ? 35 : q;
	// what is left over sharpens the parts that rest
	const u32 used = (u32)(((u64)cost * size_of(quality) >> 8) * last_blocks[sc] >> 8), spare = budget > used ? budget - used : 0;
	u32 fine = spare / ((cost * 3 / 2 >> 8) + 1);
	job.fine_left = (int)(fine < 6 ? 6 : fine > 120 ? 120 : fine);
}

static void learn(int sc)
{
	last_blocks[sc] = job.blocks;
	if (job.blocks < 12) return;
	const u32 f = (u32)size_of(quality), weight = job.blocks * f + job.fines * 400;
	const u32 c = (u32)(((u64)job.bytes << 16) / weight);
	cost = (cost + c) / 2;
	if (cost < 8 << 8) cost = 8 << 8;
}

// Automatic size, looked at once a second: half as soon as the full size would only give a
// slide show, full again when Wi-Fi and processor have had room for it for a while.
static void choose_size(int fps10_all, int enc_ms_now)
{
	static int bad_for, good_for, patience = 6;
	static u32 since;                                       // seconds at this size
	if (opt.half != 2) { bad_for = good_for = 0; patience = 6; return; }
	since++;
	const u32 changing = last_blocks[0] + last_blocks[1], all = half ? 104 + 83 : 375 + 300;
	if (!half) {
		// much changes, and it is too much for the Wi-Fi or for the processor
		const bool moving = changing > all / 5, slow = fps10_all < (opt.fps < 28 ? opt.fps * 6 : 200);
		bad_for = moving && slow && (quality <= 38 || enc_ms_now > 32) ? bad_for + 1 : 0;
		if (bad_for < 2) return;
		if (since < 15) patience = patience < 60 ? patience * 2 : 120;    // the last try at full size was too early
		else if (since > 90) patience = 6;
		half = true;
	} else {
		// what the full size would need, at a passable 48 and 20 pictures a second
		const u32 need = (u32)(((u64)cost * size_of(48) >> 8) * (changing * 18 / 5) >> 8) * 20;
		good_for = need < rate && enc_ms_now * 10 / 3 < 45 ? good_for + 1 : 0;
		if (good_for < patience) return;
		half = false;
	}
	bad_for = good_for = 0; since = 0;
	target10 = opt.fps * 10 < 240 ? opt.fps * 10 : 240;
	again = true;
}

// ------------------------------------------------------------------ the engine
static int  qi;
static u32  frame_no, last_pa[2];
static u64  due[2], last_shot[2], changed_at[2], stat_from;
static u32  frames[2], enc_ticks, enc_n;
static u8   share[2];
static FbInfo last_fb[2];

static void every_second(u64 now)
{
	u64 span = now - stat_from;
	if (span < SYSCLOCK_ARM11) return;
	for (int s = 0; s < 2; s++) { fps10[s] = (u16)((u64)frames[s] * 10 * SYSCLOCK_ARM11 / span); frames[s] = 0; }
	enc_ms = enc_n ? (u8)(enc_ticks / enc_n / MS > 255 ? 255 : enc_ticks / enc_n / MS) : 0;
	enc_ticks = enc_n = 0;
	const u32 all = job.done_by[0] + job.done_by[1];
	for (int w = 0; w < WORKERS; w++) { share[w] = all ? (u8)(job.done_by[w] * 100 / all) : 0; job.done_by[w] = 0; }
	stat_from = now;
	choose_size(fps10[0] + fps10[1], enc_ms);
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
		changed_at[sc] = now;                           // may still be setting the screen up
	last_fb[sc] = *fb;
	return now - changed_at[sc] >= SYSCLOCK_ARM11 / 5 && fb->cols * fb->stride <= PX_CAP;
}

static void encode(int sc, int si, const FbInfo *fb, u64 now)
{
	Slot *s = &slot[si];
	const int cols = sc ? 320 : 400, n = MC_STRIPS(cols, half);
	plan(sc);
	if (quality != quant[qi].quality) { qi = (qi + 1) & 3; quant_set(&quant[qi], quality); }

	LightLock_Lock(&job.lock);
	job.gen++;
	job.slot = si; job.n = job.left = n; job.cols = cols; job.step = fb->cols == 800 ? 2 : 1;
	job.fb = *fb; job.q = &quant[qi];
	job.used[0] = job.used[1] = job.bytes = job.blocks = job.fines = 0;
	s->frame = ++frame_no; s->ms = (u32)(now / MS); s->screen = sc; s->half = half; s->n = n;
	for (int i = 0; i < n; i++) {
		if (bad[sc] >> i & 1) memset(seen[sc][i], 0, sizeof seen[sc][i]);        // it did not arrive: whole again
		s->c[i].state = 0; s->c[i].len = s->c[i].taken = 0;
	}
	bad[sc] = 0;
	more[sc] = false;
	s->coded = false;
	__atomic_store_n(&s->active, true, __ATOMIC_RELEASE);
	job.open = true;
	LightLock_Unlock(&job.lock);
	LightEvent_Clear(&done);
	for (int w = 0; w < workers; w++) LightEvent_Signal(&wake[w]);
	for (int t = 0; t < 60 && on; t++) if (LightEvent_WaitTimeout(&done, 5000000) == 0 || !job.left) break;

	LightLock_Lock(&job.lock);
	job.open = false;                                       // whoever is late now is late for nothing
	bool any = false, rest = false;
	for (int i = 0; i < n; i++) {
		any |= s->c[i].state == 2 && s->c[i].len;
		for (int m = 0; m < MC_BLOCKS(half); m++) rest |= seen_q[sc][i][m] < MC_FINE_Q;
	}
	memcpy(s->version, version[sc], sizeof s->version);
	LightLock_Unlock(&job.lock);
	learn(sc);
	if (rest) more[sc] = true;
	enc_ticks += (u32)(svcGetSystemTick() - now); enc_n++;
	if (any) { frames[sc]++; __atomic_store_n(&s->coded, true, __ATOMIC_RELEASE); LightEvent_Signal(&cast_news); }
	else __atomic_store_n(&s->active, false, __ATOMIC_RELEASE);
}

// Where the next picture may go, or -1. Not while the one before would keep it waiting: a
// picture that waits is an old picture.
static int free_slot(void)
{
	int f = -1; u32 left = 0;
	for (int i = 0; i < SLOTS; i++) {
		if (!__atomic_load_n(&slot[i].active, __ATOMIC_ACQUIRE)) { f = i; continue; }
		for (int k = 0; k < slot[i].n; k++) left += slot[i].c[k].len - slot[i].c[k].taken;
	}
	return left > rate / 50 ? -1 : f;                       // more than 20 ms of sending
}

static void step(void)
{
	u64 now = svcGetSystemTick();
	if (hold_until && now >= hold_until) { hold_until = 0; hold = ST_OK; }
	if (hold != ST_OK) { shown_state = hold; svcSleepThread(20000000); return; }
	every_second(now);
	if (again) {
		again = false;
		LightLock_Lock(&job.lock);
		memset(seen, 0, sizeof seen); memset(still, 0, sizeof still); memset(seen_q, 0, sizeof seen_q);
		LightLock_Unlock(&job.lock);
		memset(last_pa, 0, sizeof last_pa);
		last_blocks[0] = half ? 104 : 375; last_blocks[1] = half ? 83 : 300;
	}
	int sc = pick(now), si = sc < 0 ? -1 : free_slot();
	if (si < 0) { svcSleepThread(hw_new3ds ? 1000000 : 2000000); return; }

	FbInfo fb = hw_fb(sc);
	if (!usable(sc, &fb, now)) {
		due[sc] = now + 20 * MS;
		if (now - last_shot[0] > SYSCLOCK_ARM11 && now - last_shot[1] > SYSCLOCK_ARM11) shown_state = ST_NO_PICTURE;
		return;
	}
	// The same buffer still shown: nothing new was drawn, as a rule. Look anyway every 100 ms,
	// or sooner if something of the picture is still to be sharpened or repaired.
	const u64 since = now - last_shot[sc];
	if (fb.pa == last_pa[sc] && since < (more[sc] ? 50 : 100) * MS) { due[sc] = now + 3 * MS; return; }
	if (!hw_fb_copy(&fb, slot[si].px, fb.cols * fb.stride)) {
		due[sc] = now + 30 * MS;
		if (now - last_shot[0] > SYSCLOCK_ARM11 && now - last_shot[1] > SYSCLOCK_ARM11) shown_state = ST_NO_PICTURE;
		return;
	}
	shown_state = ST_OK;
	last_pa[sc] = fb.pa;
	last_shot[sc] = now;
	// a little early, then wait for the game's next picture (see above)
	const u64 period = (u64)SYSCLOCK_ARM11 * 10 / (u32)target10;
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

// ------------------------------------------------------------------ taking away
static u8  end_of[2][sizeof(McFrame) + sizeof(McEnd)];
static bool end_there[2];

u32 cast_take(u8 *out, u32 cap, int *kind)
{
	Slot *s = NULL;
	for (int i = 0; i < SLOTS; i++)
		if (__atomic_load_n(&slot[i].active, __ATOMIC_ACQUIRE) && (!s || (s32)(slot[i].frame - s->frame) < 0)) s = &slot[i];
	if (!s) return 0;
	const bool coded = __atomic_load_n(&s->coded, __ATOMIC_ACQUIRE);        // before looking at the cells
	const McFrame f = { s->frame, s->ms, (u8)s->screen, s->half, (u8)s->n, 0 };
	memcpy(out, &f, sizeof f);
	u32 at = sizeof f;
	for (int i = 0; i < s->n; i++) {
		Cell *c = &s->c[i];
		if (__atomic_load_n(&c->state, __ATOMIC_ACQUIRE) != 2 || c->taken >= c->len) continue;
		const u32 left = c->len - c->taken, whole = cap - sizeof f - sizeof(McPart);
		if (at + sizeof(McPart) + 64 > cap) break;
		const u32 room = cap - at - sizeof(McPart);
		if (left > room && at > sizeof f && left <= whole) continue;      // fits whole into the next packet
		const McPart p = { (u8)i, c->quality, c->version, c->whole, c->mask, c->len, c->taken, (u16)(left < room ? left : room) };
		memcpy(out + at, &p, sizeof p); at += sizeof p;
		memcpy(out + at, c->data + c->taken, p.n); at += p.n;
		c->taken += p.n;
	}
	if (at > sizeof f) { *kind = MP_VIDEO; return at; }
	if (!coded) return 0;
	McEnd e = {0};
	memcpy(e.version, s->version, sizeof s->version);
	memcpy(out + at, &e, sizeof e); at += sizeof e;
	memcpy(end_of[s->screen], out, at);
	end_there[s->screen] = true;
	__atomic_store_n(&s->active, false, __ATOMIC_RELEASE);
	*kind = MP_END;
	return at;
}

u32 cast_sync(int sc, u8 *out)
{
	if (!end_there[sc]) return 0;
	memcpy(out, end_of[sc], sizeof end_of[sc]);
	return sizeof end_of[sc];
}

void cast_damaged(int sc, u32 strips, u32 frame)
{
	if (!strips) return;
	LightLock_Lock(&job.lock);
	for (int i = 0; i < MC_MAX_STRIPS; i++)
		if ((strips >> i & 1) && (s32)(sent_in[sc][i] - frame) <= 0) { bad[sc] |= 1u << i; more[sc] = true; }   // else: newer is on its way
	LightLock_Unlock(&job.lock);
}

// ------------------------------------------------------------------- interface
void cast_init(void)
{
	strip_init();
	for (int i = 0; i < 4; i++) quant_set(&quant[i], quality);
	quant_set(&fine_q, MC_FINE_Q);
	LightLock_Init(&job.lock);
	LightEvent_Init(&cast_news, RESET_ONESHOT);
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
		slot[i].active = slot[i].coded = false;
		if (!(slot[i].px = big_alloc(PX_CAP + 16))) return big_free_all(), false;
		for (int w = 0; w < WORKERS; w++) if (!(slot[i].arena[w] = big_alloc(ARENA))) return big_free_all(), false;
	}
	no_memory = false;
	hw_forget_app();
	memset(due, 0, sizeof due); memset(last_shot, 0, sizeof last_shot); memset(last_fb, 0, sizeof last_fb);
	end_there[0] = end_there[1] = false;
	bad[0] = bad[1] = 0;
	half = opt.half == 1;
	again = true; stat_from = svcGetSystemTick(); shown_state = ST_STARTING;
	frames[0] = frames[1] = 0;
	on = true;
	LightEvent_Signal(&go);
	return true;
}

// Waits until no thread can touch the memory any more. The network thread calls it, so nothing is being taken.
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
	slot[0].active = slot[1].active = false;
	big_free_all();
}

void cast_options(const McOptions *o)
{
	McOptions n = *o;
	if (n.screens > 2) n.screens = 0;
	if (n.fps < 5 || n.fps > 60) n.fps = 30;
	if (n.quality && (n.quality < 10 || n.quality > 95)) n.quality = 0;
	if (n.half > 2) n.half = 2;
	bool redo = n.half != opt.half || n.screens != opt.screens;
	if (n.fps != opt.fps || n.quality) target10 = n.fps * 10;
	opt = n;
	if (opt.half < 2) half = opt.half;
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
void cast_rate(u32 r) { rate = r < 20000 ? 20000 : r; }

void cast_stats(McStatus *s)
{
	s->fps10[0] = fps10[0]; s->fps10[1] = fps10[1];
	s->encode_ms = enc_ms; s->quality = (u8)quality; s->target10 = (u16)target10;
	s->share[0] = share[0]; s->share[1] = share[1];
}
