// One thread owns all sockets: it answers the PC's search, takes one viewer, checks the
// code, and sends sound and pictures, sound first. A picture is only begun while fewer
// than IN_FLIGHT others are still on their way, so that the delay cannot build up.
#include "net.h"
#include "cast.h"
#include "hw.h"
#include "sound.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define SOC_MEM   0x40000
#define IN_FLIGHT 2
#define TX        16384
#define MSG_DATA  9000                    // pictures are cut here, so that sound gets its turn
#define QUIET_MS  6000                    // no word from the PC for this long: it is gone

static int  srv = -1, udp = -1, cli = -1;
static volatile int state, code;
static volatile bool allowed = true;
static volatile u64 title;
static u32  ip;
static bool soc_up, logged_in, locked, closing;
static u8   tx[TX] __attribute__((aligned(4)));
static u32  tx_n, tx_at;
static u8   rx[64];
static u32  rx_n;
static CastFrame *frame;
static int  cell;
static u32  sent, acked, sent_first;
static u64  heard, next_status, next_try, block_until;
static McOptions opt;

static void nonblock(int fd) { fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK); }
static void drop(int *fd) { if (*fd >= 0) close(*fd); *fd = -1; }

// While someone watches, the console must not switch its radio to StreetPass.
static void hold_wifi(bool yes)
{
	if (yes && !locked && R_SUCCEEDED(ndmuInit())) {
		locked = R_SUCCEEDED(NDMU_EnterExclusiveState(NDM_EXCLUSIVE_STATE_INFRASTRUCTURE));
		if (locked) NDMU_LockState(); else ndmuExit();
	} else if (!yes && locked) {
		NDMU_UnlockState();
		NDMU_LeaveExclusiveState();
		ndmuExit();
		locked = false;
	}
}

static void hang_up(const char *why)
{
	if (cli < 0) return;
	mc_log("viewer gone: %s", why);
	drop(&cli);
	if (frame) { cast_done(frame); frame = NULL; }
	sound_on(false);
	cast_waiting(false);
	cast_stop();
	hold_wifi(false);
	logged_in = false;
	state = ip ? 1 : 0;
}

static u8 *message(int type, int flags, u32 len)
{
	tx[0] = (u8)type; tx[1] = (u8)flags; tx[2] = tx[3] = 0;
	memcpy(tx + 4, &len, 4);
	tx_n = 8 + len; tx_at = 0;
	return tx + 8;
}

// Sends what is waiting. false: the line is full (or gone).
static bool flush(void)
{
	while (tx_at < tx_n) {
		u32 n = tx_n - tx_at;
		int r = send(cli, tx + tx_at, n > 4096 ? 4096 : n, 0);
		if (r > 0) { tx_at += (u32)r; continue; }
		if (r < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) return false;
		hang_up("connection lost");
		return false;
	}
	return true;
}

static void on_message(int type, const u8 *p, u32 n)
{
	heard = osGetTime();
	if (type == MC_LOGIN && n >= 2 && !logged_in) {
		bool ok = (p[0] | p[1] << 8) == code;
		*message(MS_LOGIN, 0, 1) = ok;
		if (!ok) { closing = true; block_until = osGetTime() + 2000; return; }
		logged_in = true;
		sent = acked = sent_first = 0;
		next_status = 0;
		cast_options(&opt);
		cast_all_again();
		sound_on(opt.audio);
		hold_wifi(true);
		state = 2;
		mc_log("streaming, %lu KB of system memory left", (unsigned long)(osGetMemRegionFree(MEMREGION_SYSTEM) / 1024));
	} else if (type == MC_OPTIONS && n >= sizeof opt) {
		memcpy(&opt, p, sizeof opt);
		cast_options(&opt);
		if (logged_in) sound_on(opt.audio);
	} else if (type == MC_ACK && n >= 4) memcpy(&acked, p, 4);
}

static void receive(void)
{
	for (int i = 0; i < 8 && cli >= 0; i++) {
		int r = recv(cli, rx + rx_n, sizeof rx - rx_n, 0);
		if (r == 0) { hang_up("closed by the PC"); return; }
		if (r < 0) { if (errno != EAGAIN && errno != EWOULDBLOCK) hang_up("connection lost"); return; }
		rx_n += (u32)r;
		u32 at = 0;
		while (rx_n - at >= 8) {
			u32 len;
			memcpy(&len, rx + at + 4, 4);
			if (len > sizeof rx - 8) { hang_up("not a Mooncast viewer"); return; }
			if (rx_n - at < 8 + len) break;
			if (tx_at < tx_n && rx[at] == MC_LOGIN) break;    // its answer needs the buffer
			on_message(rx[at], rx + at + 8, len);
			at += 8 + len;
		}
		memmove(rx, rx + at, rx_n -= at);
	}
}

static void pack_status(void)
{
	McStatus s = { .state = (u8)cast_state(), .battery = (u8)hw_battery(), .title_lo = (u32)title, .title_hi = (u32)(title >> 32) };
	u16 f[2]; u8 e, q;
	cast_stats(f, &e, &q);
	s.fps10[0] = f[0]; s.fps10[1] = f[1]; s.encode_ms = e; s.quality = q;
	memcpy(message(MS_STATUS, 0, sizeof s), &s, sizeof s);
}

// As many strips as fit in one message.
static void pack_video(void)
{
	McVideo v = { .frame = frame->frame, .ms = frame->ms, .screen = frame->screen, .half = frame->half };
	McCell cells[MC_MAX_STRIPS];
	const u8 *from[MC_MAX_STRIPS];
	u32 n = 0, bytes = 0;
	const bool first = cell == 0;
	for (; cell < frame->n; cell++) {
		const CastCell *c = &frame->c[cell];
		if (!c->len) continue;
		if (n && bytes + c->len > MSG_DATA) break;
		cells[n] = (McCell){ (u8)cell, c->quality, c->len };
		from[n++] = c->data;
		bytes += c->len;
	}
	int more = 0;
	for (int i = cell; i < frame->n; i++) more |= frame->c[i].len;
	v.cells = (u8)n;
	u8 *o = message(MS_VIDEO, (first ? MV_FIRST : 0) | (more ? 0 : MV_LAST), sizeof v + n * sizeof *cells + bytes);
	memcpy(o, &v, sizeof v); o += sizeof v;
	memcpy(o, cells, n * sizeof *cells); o += n * sizeof *cells;
	for (u32 i = 0; i < n; i++) { memcpy(o, from[i], cells[i].len); o += cells[i].len; }
	if (!more) { sent = v.frame; cast_done(frame); frame = NULL; }
}

// Returns true if there was something to do.
static bool serve(void)
{
	receive();
	if (cli < 0) return false;
	u64 now = osGetTime();
	if (now - heard > QUIET_MS) { hang_up("silent"); return false; }
	if (!flush()) return false;
	if (closing) { svcSleepThread(100000000); hang_up("wrong code"); return false; }
	if (!logged_in || cli < 0) return false;
	if (cast_on() != cast_wanted() && now >= next_try) {
		if (cast_on()) { if (frame) { cast_done(frame); frame = NULL; } cast_stop(); }
		else if (!cast_start()) next_try = now + 1000;
	}
	for (int i = 0; i < 16; i++) {                            // until the line is full or all is said
		if (sound_ready()) {
			u32 n = sound_pack(tx + 8);
			message(MS_AUDIO, 0, n);
		} else if (now >= next_status) { next_status = now + 1000; pack_status(); }
		else {
			if (!frame && (s32)(sent - acked) < IN_FLIGHT && (frame = cast_next())) cell = 0;
			if (!frame) { cast_waiting(sent != acked && (s32)(sent - acked) >= IN_FLIGHT); return i > 0; }
			cast_waiting(true);
			pack_video();
		}
		if (!flush()) return false;
	}
	return true;
}

static bool sockets(void)
{
	if (!soc_up) {
		static u32 *mem;
		bool there = true;
		if (R_SUCCEEDED(srvIsServiceRegistered(&there, "soc:U")) && !there) return false;
		if (!mem && !(mem = soc_alloc(SOC_MEM))) return false;
		Result r = socInit(mem, SOC_MEM);
		if (R_FAILED(r)) {
			static bool told;
			if (!told) mc_log("sockets not available: %08lX", (unsigned long)r);
			told = true;
			return false;
		}
		soc_up = true;
	}
	errno = 0;
	u32 me = (u32)gethostid();
	if (me == 0xFFFFFFFFu && errno == ENODEV) {               // the network service itself is gone: begin anew
		hang_up("the network service ended");
		drop(&srv); drop(&udp);
		socExit();
		soc_up = false; ip = 0; state = 0;
		mc_log("the network service ended, starting it again");
		return false;
	}
#ifdef CAST_TEST
	if (!me || me == 0xFFFFFFFFu) me = htonl(INADDR_LOOPBACK);        // an emulator without a network
#else
	if (me == 0xFFFFFFFFu || me == htonl(INADDR_LOOPBACK)) me = 0;
#endif
	if (me != ip) {                                           // Wi-Fi came, went, or changed
		hang_up("Wi-Fi changed");
		drop(&srv); drop(&udp);
		ip = me;
		state = ip ? 1 : 0;
	}
	if (!ip) return false;
	if (srv >= 0 && udp >= 0) return true;
	drop(&srv); drop(&udp);
	struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(MC_PORT) };
	a.sin_addr.s_addr = INADDR_ANY;
	int yes = 1;
	srv = socket(AF_INET, SOCK_STREAM, 0);
	udp = socket(AF_INET, SOCK_DGRAM, 0);
	if (srv >= 0) setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
	if (srv < 0 || udp < 0 || bind(srv, (struct sockaddr *)&a, sizeof a) || listen(srv, 2) || bind(udp, (struct sockaddr *)&a, sizeof a)) {
		static int told;
		if (told++ < 5) mc_log("cannot listen: %d", errno);
		drop(&srv); drop(&udp);
		return false;
	}
	nonblock(srv); nonblock(udp);
	mc_log("ready at %s", inet_ntoa((struct in_addr){ .s_addr = ip }));
	return true;
}

static void look_for_pc(void)
{
	u8 b[64];
	struct sockaddr_in from;
	for (int i = 0; i < 4; i++) {
		socklen_t n = sizeof from;
		int r = recvfrom(udp, b, sizeof b, 0, (struct sockaddr *)&from, &n);
		if (r < 0) { if (errno != EAGAIN && errno != EWOULDBLOCK) { drop(&udp); } break; }
		if (r < (int)sizeof MC_ASK - 1 || memcmp(b, MC_ASK, sizeof MC_ASK - 1)) continue;
		u8 o[sizeof MC_ANSWER + 3];
		memcpy(o, MC_ANSWER, sizeof MC_ANSWER - 1);
		u8 *t = o + sizeof MC_ANSWER - 1;
		t[0] = MC_PROTO; t[1] = hw_new3ds; t[2] = cli >= 0; t[3] = 0;
		sendto(udp, o, sizeof MC_ANSWER + 3, 0, (struct sockaddr *)&from, sizeof from);
	}
	struct sockaddr_in a;
	socklen_t n = sizeof a;
	int c = accept(srv, (struct sockaddr *)&a, &n);
	if (c < 0) { if (errno != EAGAIN && errno != EWOULDBLOCK) drop(&srv); return; }
	if (cli >= 0 || osGetTime() < block_until || !allowed) { close(c); return; }
	cli = c;
	nonblock(cli);
	int size = 0x8000, yes = 1;
	setsockopt(cli, SOL_SOCKET, SO_SNDBUF, &size, sizeof size);
	setsockopt(cli, IPPROTO_TCP, TCP_NODELAY, &yes, sizeof yes);
	rx_n = tx_n = tx_at = 0;
	logged_in = closing = false;
	next_try = 0;
	heard = osGetTime();
	u8 *h = message(MS_HELLO, 0, 4);
	h[0] = MC_PROTO; h[1] = hw_new3ds; h[2] = h[3] = 0;
	mc_log("a PC calls from %s", inet_ntoa(a.sin_addr));
}

static void thread(void *arg)
{
	(void)arg;
	u64 next_check = 0;
	bool ok = false;
	for (;;) {
		u64 now = osGetTime();
		if (!allowed) {
			hang_up("the console sleeps or turns off");
			svcSleepThread(100000000);
			next_check = 0;
			continue;
		}
		if (now >= next_check) { ok = sockets(); next_check = now + (cli >= 0 ? 3000 : ok ? 1000 : 2000); }
		if (!ok) { svcSleepThread(200000000); continue; }
		if (cli < 0 || (now & 63) == 0) look_for_pc();
		if (srv < 0 || udp < 0) { ok = false; next_check = 0; continue; }
		if (cli < 0) { svcSleepThread(50000000); continue; }
		if (!serve()) svcSleepThread(!logged_in ? 10000000 : hw_new3ds ? 1500000 : 3000000);
	}
}

void net_init(int c)
{
	code = c;
	opt = (McOptions){ 0, 30, 0, 0, 1, {0} };
	threadCreate(thread, NULL, 0x2000, 0x2C, 1, true);
}
void net_code(int c) { code = c; }
void net_allow(bool yes) { allowed = yes; }
int  net_state(void) { return state; }
u32  net_ip(void) { return ip; }
void net_title(u64 t) { title = t; }
