// One thread owns all sockets: it answers the PC's search, takes one viewer, checks the
// code, and sends sound and pictures, sound first. Nothing it sends is ever confirmed or
// waited for. The PC reports 20 times a second how long packets wait in queues and what is
// missing; from that come the sending speed and the strips to repair in the next picture.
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
#define TX        2048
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
static u8   pk[MC_PACKET_MAX] __attribute__((aligned(4)));        // the packet that is to go next
static u32  pk_n;
static u16  session, seq;
static bool by_tcp, by_udp;               // how packets go; neither: not known yet
static struct sockaddr_in pc;             // where the PC waits for packets
static u32  pc_ip;
static u8   before[600];                  // the sound packet before, for lossy Wi-Fi
static u32  before_n;
static u32  kbps, knee;                   // sending speed, KB/s, and where queues began the last time
static s32  credit;                       // bytes that may go right now
static u64  credit_at, lossy_until, slow_until, stuck_since, end_at[2], polled;
static u32  sent_bytes, late;
static McReport last;
static u64  last_at;
static volatile bool app_open;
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
	pk_n = 0;
	sound_on(false);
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

// How fast to send: up while packets do not queue anywhere, down as soon as they do.
static void report(const McReport *r)
{
	if (r->magic != MC_REPORT_MAGIC || r->session != session || !logged_in) return;
	const u64 now = osGetTime();
	heard = now;
	for (int s = 0; s < 2; s++) cast_damaged(s, r->damaged[s], r->frame[s]);
	if (last_at && now - last_at < 30) return;
	const u32 span = last_at ? (u32)(now - last_at) : 50, came = (u16)(r->seq - last.seq), lost = (u16)(r->lost - last.lost);
	const u32 used = sent_bytes / (span ? span : 1);          // KB/s that we really sent
	if (lost && lost < 1000) lossy_until = now + 8000;
	late = r->delay > 45 ? late + 1 : 0;                      // a short late moment is only the radio's mood
	if ((late >= 4 || (came > 12 && lost < 1000 && lost * 100 > came * 12)) && now > slow_until) {
		knee = kbps < (u32)r->rate + 60 ? kbps : (u32)r->rate + 60;       // about what the Wi-Fi can do
		const u32 k = r->rate > kbps / 2 ? r->rate : kbps / 2;
		kbps = (k < kbps ? k : kbps) * 4 / 5;
		slow_until = now + 300;                           // until the effect can be seen
	} else if (r->delay > 20) { if (now > slow_until) kbps -= kbps / 25; }
	else if (r->delay < 14 && used * 2 > kbps && now > slow_until) {
		// quickly at first, carefully near the old limit, and bolder again the longer it goes well
		const u32 sec = (u32)(now - slow_until) / 1000;
		kbps += knee && kbps * 10 > knee * 8 ? 1 + (sec > 12 ? 12 : sec) / 2 : kbps / 25 + 2;
	}
	kbps = kbps < 110 ? 110 : kbps > 1500 ? 1500 : kbps;
	const u32 sound = opt.audio ? (now < lossy_until && kbps > 140 ? 70 : 38) : 0;
	cast_rate((kbps - sound) * 850);
	last = *r; last_at = now; sent_bytes = 0;
}

static void on_message(int type, const u8 *p, u32 n)
{
	heard = osGetTime();
	if (type == MC_REPORT && n >= sizeof(McReport)) { by_tcp = true; report((const McReport *)p); }   // asked for by a PC that UDP does not reach
	else if (type == MC_LOGIN && n >= 2 && !logged_in) {
		bool ok = (p[0] | p[1] << 8) == code;
		if (++session == 0) session = 1;
		u8 *a = message(MS_LOGIN, 0, 4);
		a[0] = ok; a[1] = 0; memcpy(a + 2, &session, 2);
		if (!ok) { closing = true; block_until = osGetTime() + 2000; return; }
		logged_in = true;
		seq = 0; pk_n = 0; before_n = 0; by_tcp = by_udp = false;
		kbps = 250; knee = 0; credit = 0; credit_at = osGetTime(); lossy_until = slow_until = stuck_since = last_at = 0; late = 0;
		memset(&last, 0, sizeof last);
		cast_rate(kbps * 1000);
		next_status = 0;
		if (app_open) cast_hold(ST_STARTING, 1500);       // it hides address and code meanwhile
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
	}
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
	cast_stats(&s);
	s.rate = (u16)kbps; s.udp = !by_tcp;
	memcpy(message(MS_STATUS, 0, sizeof s), &s, sizeof s);
}

// Puts the next packet into pk. Sound does not wait for its turn.
static bool next_packet(u64 now)
{
	int kind = 0, flags = 0;
	u32 n = 0;
	u8 *o = pk + sizeof(McPacket);
	if (sound_ready()) {
		u32 at = 0;
		if (now < lossy_until && kbps > 140 && before_n) { memcpy(o, before, before_n); at = before_n; flags = 1; }
		n = sound_pack(o + at);
		if (n) { before_n = n <= sizeof before ? n : 0; memcpy(before, o + at, before_n); n += at; kind = MP_AUDIO; }
	}
	if (!n && credit > 0) {
		n = cast_take(o, MC_PACKET_MAX - sizeof(McPacket), &kind);
		if (n) { if (kind == MP_END) end_at[((McFrame *)o)->screen] = now; }
		// nothing moves: say once more what should be there, in case the end got lost
		else for (int s = 0; s < 2 && !n; s++) if (now - end_at[s] > 200) { end_at[s] = now; n = cast_sync(s, o); kind = MP_END; }
	}
	if (!n) return false;
	const McPacket h = { (u8)kind, (u8)flags, session, ++seq, 0, (u32)(svcGetSystemTick() / (SYSCLOCK_ARM11 / 1000)) };
	memcpy(pk, &h, sizeof h);
	pk_n = n + sizeof h;
	return true;
}

// false: the line is full
static bool send_packet(void)
{
	if (by_tcp) memcpy(message(MS_PACKET, 0, pk_n), pk, pk_n);
	else {
		int r = sendto(udp, pk, pk_n, 0, (struct sockaddr *)&pc, sizeof pc);
		if (r < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == ENOBUFS || errno == ENOMEM)) {
			const u64 now = osGetTime();
			if (!stuck_since) stuck_since = now;
			else if (now - stuck_since > 40) { kbps = kbps * 9 / 10 < 110 ? 110 : kbps * 9 / 10; stuck_since = now; }
			return false;
		}
		stuck_since = 0;                                  // any other failure: the packet is lost, as packets can be
	}
	credit -= (s32)pk_n + 40;
	sent_bytes += pk_n + 40;
	pk_n = 0;
	return true;
}

static void from_udp(void);

// Returns true if there was something to do.
static bool serve(void)
{
	u64 now = osGetTime();
	if (!logged_in || now - polled >= (hw_new3ds ? 4 : 8)) { polled = now; receive(); if (cli >= 0) from_udp(); }
	if (cli < 0) return false;
	now = osGetTime();                                        // `heard` may be newer than before
	if (now - heard > QUIET_MS) { hang_up("silent"); return false; }
	if (!flush()) return false;
	if (closing) { svcSleepThread(100000000); hang_up("wrong code"); return false; }
	if (!logged_in || cli < 0) return false;
	if (cast_on() != cast_wanted() && now >= next_try) {
		if (cast_on()) cast_stop();
		else if (!cast_start()) next_try = now + 1000;
	}
	if (now >= next_status) { next_status = now + 1000; pack_status(); if (!flush()) return false; }
	if (!by_udp && !by_tcp) return false;
	credit += (s32)((now - credit_at) * kbps * 5 / 4);         // pictures come in bursts; on average they stay below
	credit_at = now;
	if (credit > 4000) credit = 4000;
	bool any = false;
	for (int i = 0; i < 12; i++) {
		if (!pk_n && !next_packet(now)) break;
		if (!send_packet() || !flush()) break;
		any = true;
	}
	return any;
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

static void from_udp(void)
{
	u8 b[64] __attribute__((aligned(4)));
	struct sockaddr_in from;
	for (int i = 0; i < 6; i++) {
		socklen_t n = sizeof from;
		int r = recvfrom(udp, b, sizeof b, 0, (struct sockaddr *)&from, &n);
		if (r < 0) { if (errno != EAGAIN && errno != EWOULDBLOCK && cli < 0) drop(&udp); break; }
		if (r >= (int)sizeof(McReport) && logged_in && from.sin_addr.s_addr == pc_ip) {
			const McReport *p = (const McReport *)b;
			if (p->magic == MC_REPORT_MAGIC && p->session == session) { pc = from; if (!by_tcp) by_udp = true; report(p); }
			continue;
		}
		if (r < (int)sizeof MC_ASK - 1 || memcmp(b, MC_ASK, sizeof MC_ASK - 1)) continue;
		u8 o[sizeof MC_ANSWER + 3];
		memcpy(o, MC_ANSWER, sizeof MC_ANSWER - 1);
		u8 *t = o + sizeof MC_ANSWER - 1;
		t[0] = MC_PROTO; t[1] = hw_new3ds; t[2] = cli >= 0; t[3] = 0;
		sendto(udp, o, sizeof MC_ANSWER + 3, 0, (struct sockaddr *)&from, sizeof from);
	}
}

static void look_for_pc(void)
{
	if (cli < 0) from_udp();
	if (udp < 0) return;
	struct sockaddr_in a;
	socklen_t n = sizeof a;
	int c = accept(srv, (struct sockaddr *)&a, &n);
	if (c < 0) { if (errno != EAGAIN && errno != EWOULDBLOCK) drop(&srv); return; }
	if (cli >= 0 || osGetTime() < block_until || !allowed) { close(c); return; }
	cli = c;
	pc_ip = a.sin_addr.s_addr;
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
		if (serve()) continue;
		// until something was coded, or it is time to look around again
		if (!logged_in || cli < 0) svcSleepThread(10000000);
		else if (pk_n || credit <= 0) svcSleepThread(1500000);
		else LightEvent_WaitTimeout(&cast_news, hw_new3ds ? 1500000 : 3000000);
	}
}

void net_init(int c)
{
	code = c;
	opt = (McOptions){ 0, 30, 0, 2, 1, {0} };
	threadCreate(thread, NULL, 0x2000, 0x2C, 1, true);
}
void net_code(int c) { code = c; }
void net_allow(bool yes) { allowed = yes; }
int  net_state(void) { return state; }
u32  net_ip(void) { return ip; }
void net_title(u64 t) { title = t; }
void net_app_open(bool yes) { app_open = yes; }
