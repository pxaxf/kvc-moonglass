#include "client.h"
#include "../common/strip_dec.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
typedef int socklen_t;
static bool again() { int e = WSAGetLastError(); return e == WSAEWOULDBLOCK || e == WSAEINPROGRESS; }
static void nonblock(intptr_t s) { u_long y = 1; ioctlsocket((SOCKET)s, FIONBIO, &y); }
#define CLOSE(s) closesocket((SOCKET)(s))
#define POLL WSAPoll
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
static bool again() { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINPROGRESS; }
static void nonblock(intptr_t s) { fcntl((int)s, F_SETFL, O_NONBLOCK); }
#define CLOSE(s) close((int)(s))
#define POLL poll
#endif

double now_s() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static void nap(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
template <class T> static T get(const uint8_t *p) { T v; memcpy(&v, p, sizeof v); return v; }

// ===================================================================== sound
static const int N = 160;                            // one block of the 3DS
static const double BLOCK_US = N * 1e6 / MC_AUDIO_RATE;
static const double LEAST = 0.09 * MC_AUDIO_RATE, MOST = 0.25 * MC_AUDIO_RATE;   // sound kept in hand: Wi-Fi is not even

static const int16_t steps[89] = { 7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,
	157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,
	2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,
	20350,22385,24623,27086,29794,32767 };
static const int8_t turn[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };

void Sound::reset()
{
	std::lock_guard<std::mutex> l(m);
	q.clear(); head = 0; pos = 0; playing = started = false; level = target = LEAST; fade = 0; out_us = 0;
	memset(tail, 0, sizeof tail);
}

double Sound::buffered_ms() { std::lock_guard<std::mutex> l(m); return have() * 1000. / MC_AUDIO_RATE; }

// Filling a lost block: the one before played backwards, faded into the next one played
// backwards, so that both ends meet their neighbours without a step. The idea and the rules
// for when to do it are 3DS Recorder's (tools/r3dconv/audio_place.h, MIT, (C) 2026 BolgarMaxym97).
static int pingpong(int i) { int k = i % (2 * N); return k < N ? N - 1 - k : k - N; }
static void conceal(const int16_t *prev, const int16_t *next, int blocks, std::vector<int16_t> &out)
{
	int len = N * blocks;
	for (int j = 0; j < len; j++) {
		double w = .5 - .5 * std::cos(3.14159265358979 * (j + .5) / len);
		int a = pingpong(j), b = N - 1 - pingpong(len - 1 - j);
		for (int c = 0; c < 2; c++) out.push_back((int16_t)std::lround((1 - w) * prev[2 * a + c] + w * next[2 * b + c]));
	}
}

void Sound::packet(const uint8_t *p, size_t n)
{
	if (n < sizeof(McAudio)) return;
	McAudio a = get<McAudio>(p);
	p += sizeof a; n -= sizeof a;
	int count = std::min<size_t>(a.samples, n);
	if (count < N || a.index[0] > 88 || a.index[1] > 88) return;
	std::vector<int16_t> s(count * 2);
	int pred[2] = { a.pred[0], a.pred[1] }, idx[2] = { a.index[0], a.index[1] };
	for (int i = 0; i < count; i++) for (int c = 0; c < 2; c++) {
		int k = c ? p[i] >> 4 : p[i] & 15, st = steps[idx[c]], v = st >> 3;
		if (k & 4) v += st;
		if (k & 2) v += st >> 1;
		if (k & 1) v += st >> 2;
		pred[c] = std::clamp(pred[c] + (k & 8 ? -v : v), -32768, 32767);
		idx[c] = std::clamp(idx[c] + turn[k & 7], 0, 88);
		s[2 * i + c] = (int16_t)pred[c];
	}
	std::lock_guard<std::mutex> l(m);
	last_packet = now_s();
	double gap = started ? (double)(int32_t)(a.us - last_us) : 1e9;
	double due = started ? (double)(int32_t)(a.us - (uint32_t)(int64_t)out_us) : 0;     // > 0: something is missing before this
	if (gap > 30000 || gap < -30000) {                  // a pause: the 3DS sends no silence
		if (started && gap < 500000 && have() > 0 && due > 0) {
			size_t z = (size_t)(due * MC_AUDIO_RATE / 1e6);
			for (int j = 0; j < N && z; j++, z--) {        // fade out what was there
				double w = .5 + .5 * std::cos(3.14159265358979 * (j + .5) / N);
				int k = pingpong(j);
				q.push_back((int16_t)(tail[2 * k] * w)); q.push_back((int16_t)(tail[2 * k + 1] * w));
			}
			q.insert(q.end(), z * 2, 0);
		}
		for (int j = 0; j < 80; j++) { double w = .5 - .5 * std::cos(3.14159265358979 * (j + .5) / 80); s[2 * j] = (int16_t)(s[2 * j] * w); s[2 * j + 1] = (int16_t)(s[2 * j + 1] * w); }
		out_us = a.us;
	} else if (due > 1.6 * BLOCK_US) {
		int k = std::min(8, (int)(due / BLOCK_US));
		conceal(tail, s.data(), k, q);
		out_us += k * BLOCK_US;
		filled += k;
	} else if (due < -8 * BLOCK_US) out_us = a.us;
	started = true;
	q.insert(q.end(), s.begin(), s.end());
	out_us += count * 1e6 / MC_AUDIO_RATE;
	if (out_us > 4294967296.) out_us -= 4294967296.;
	last_us = a.us + (uint32_t)((count - N) * 1e6 / MC_AUDIO_RATE);
	memcpy(tail, s.data() + (count - N) * 2, sizeof tail);
	// far too much waiting (the PC was busy, or a burst after a Wi-Fi gap): jump ahead
	if (have() > target * 3 + LEAST) { head = q.size() / 2 - (size_t)target; level = target; }
	if (head > 65536) { q.erase(q.begin(), q.begin() + head * 2); head = 0; }
}

void Sound::pull(int16_t *out, int frames)
{
	std::lock_guard<std::mutex> l(m);
	if (target < LEAST) target = LEAST;
	target = std::max(LEAST, target - frames * .0012);      // back down in about a minute
	if (!playing && have() >= target) { playing = true; level = have(); fade = 0; pos = 0; }
	level += (have() - level) * .02;
	// a hair faster or slower, so that both clocks stay together (at most 1 %)
	double ratio = MC_AUDIO_RATE / 48000. * (1 + std::clamp((level - target) / target * .02, -.01, .01));
	for (int i = 0; i < frames; i++, out += 2) {
		if (playing && have() < 5) { playing = false; underruns++; if (now_s() - last_packet < .4) target = std::min(MOST, target + .04 * MC_AUDIO_RATE); }
		if (!playing) { out[0] = out[1] = 0; continue; }
		if (fade < 1) fade = std::min(1., fade + 1 / 240.);
		// near the end with nothing following: fade away instead of stopping dead
		double end = have() < 200 ? have() / 200. : 1;
		const int16_t *s = &q[head * 2];
		double t = pos;
		for (int c = 0; c < 2; c++) {
			double a = s[c], b = s[2 + c], d = s[4 + c], e = s[6 + c];
			double v = b + .5 * t * (d - a + t * (2 * a - 5 * b + 4 * d - e + t * (3 * (b - d) + e - a)));
			out[c] = (int16_t)std::clamp(v * fade * end, -32768., 32767.);
		}
		pos += ratio;
		while (pos >= 1) { pos -= 1; head++; }
	}
}

// =================================================================== picture
void Client::video(const uint8_t *p, size_t n, int flags)
{
	if (n < sizeof(McVideo)) return;
	McVideo v = get<McVideo>(p);
	size_t at = sizeof v + v.cells * sizeof(McCell);
	if (v.screen > 1 || v.cells > MC_MAX_STRIPS || at > n) return;
	Screen &s = sc[v.screen];
	const int cols = v.screen ? 320 : 400, strips = MC_STRIPS(cols, v.half);
	if (!s.cols || s.half != (v.half != 0)) {
		s.cols = cols; s.half = v.half;
		s.y.assign(256 * 16 * MC_MAX_STRIPS, 16); s.cb.assign(128 * 8 * MC_MAX_STRIPS, 128); s.cr = s.cb;
		if (s.px.empty()) s.px.assign(cols * 240, 0);
	}
	int wide = v.half ? 32 : 16;
	for (int i = 0; i < v.cells; i++) {
		McCell c = get<McCell>(p + sizeof v + i * sizeof c);
		if (c.index >= strips || at + c.len > n) return;
		if (strip_decode(p + at, c.len, v.half ? 8 : 15, c.quality, &s.y[c.index * 16 * 256], &s.cb[c.index * 8 * 128], &s.cr[c.index * 8 * 128], 256))
			colour(v.screen, c.index * wide - 3, (c.index + 1) * wide + 3);       // the neighbours' edges blend into it
		at += c.len;
	}
	if (flags & MV_LAST) {
		{ std::lock_guard<std::mutex> l(pm); s.shown = s.px; s.serial++; }
		pictures[v.screen]++;
		send_message(MC_ACK, &v.frame, 4);
		say('p');
	}
}

// Planes -> pixels for the columns x0..x1-1, colour (and, at half size, brightness) smoothed.
void Client::colour(int k, int x0, int x1)
{
	Screen &s = sc[k];
	x0 = std::max(x0, 0); x1 = std::min(x1, s.cols);
	const int div = s.half ? 4 : 2, crows = s.cols / div, cw = 240 / div;
	auto at = [](int p, int div, int max, int &a, int &b, int &f) {          // in 1/8: which two samples, how much of the second
		int q = p * 2 + 1 - div;                                             // position in half pixels
		int i = q >= 0 ? q / (2 * div) : -1;
		f = (q - i * 2 * div) * 8 / (2 * div);
		a = std::clamp(i, 0, max - 1); b = std::clamp(i + 1, 0, max - 1);
	};
	int ya[240], yb[240], yf[240], ca[240], cb_[240], cf[240];
	for (int i = 0; i < 240; i++) { at(i, div, cw, ca[i], cb_[i], cf[i]); at(i, 2, 120, ya[i], yb[i], yf[i]); }
	for (int x = x0; x < x1; x++) {
		int r0, r1, rf, l0, l1, lf;
		at(x, div, crows, r0, r1, rf); at(x, 2, s.cols / 2, l0, l1, lf);
		const uint8_t *u0 = &s.cb[r0 * 128], *u1 = &s.cb[r1 * 128], *v0 = &s.cr[r0 * 128], *v1 = &s.cr[r1 * 128];
		const uint8_t *yy = &s.y[(s.half ? l0 : x) * 256], *yn = &s.y[(s.half ? l1 : x) * 256];
		uint32_t *o = &s.px[239 * s.cols + x];
		for (int i = 0; i < 240; i++, o -= s.cols) {
			auto mix = [&](const uint8_t *a, const uint8_t *b, int i0, int i1, int f, int g) {
				return ((a[i0] * (8 - f) + a[i1] * f) * (8 - g) + (b[i0] * (8 - f) + b[i1] * f) * g + 32) >> 6;
			};
			int u = mix(u0, u1, ca[i], cb_[i], cf[i], rf) - 128, v = mix(v0, v1, ca[i], cb_[i], cf[i], rf) - 128;
			int y = s.half ? mix(yy, yn, ya[i], yb[i], yf[i], lf) : yy[i];
			int r = y + ((359 * v + 128) >> 8), g = y - ((88 * u + 183 * v + 128) >> 8), b = y + ((454 * u + 128) >> 8);
			auto c8 = [](int c) { return (uint32_t)(c < 0 ? 0 : c > 255 ? 255 : c); };
			*o = 0xFF000000u | c8(r) << 16 | c8(g) << 8 | c8(b);
		}
	}
}

bool Client::picture(int k, uint32_t *dst, uint32_t &serial)
{
	std::lock_guard<std::mutex> l(pm);
	if (sc[k].shown.empty() || sc[k].serial == serial) return false;
	memcpy(dst, sc[k].shown.data(), sc[k].shown.size() * 4);
	serial = sc[k].serial;
	return true;
}

// ================================================================ connection
Client::Client()
{
#ifdef _WIN32
	WSADATA d;
	WSAStartup(MAKEWORD(2, 2), &d);
#endif
}
Client::~Client() { quit = true; hang = true; if (t1.joinable()) t1.join(); if (t2.joinable()) t2.join(); }
void Client::begin() { t1 = std::thread(&Client::search, this); t2 = std::thread(&Client::run, this); }
void Client::choose(const std::string &ip) { { std::lock_guard<std::mutex> l(m); want = ip; } hang = true; idle = false; }
void Client::enter_code(int c) { entered = c; }
void Client::disconnect() { idle = true; hang = true; }
void Client::options(const McOptions &o) { { std::lock_guard<std::mutex> l(m); opt = o; } opt_new = true; }
std::string Client::peer() { std::lock_guard<std::mutex> l(m); return now_ip; }
std::string Client::trouble() { std::lock_guard<std::mutex> l(m); return why; }
McStatus Client::status() { std::lock_guard<std::mutex> l(sm); return st; }
std::vector<Found> Client::found()
{
	std::lock_guard<std::mutex> l(m);
	double t = now_s();
	list.erase(std::remove_if(list.begin(), list.end(), [&](const Found &f) { return t - f.seen > 6; }), list.end());
	return list;
}

struct Net { uint32_t ip, mask; };                   // host order
static std::vector<Net> networks()
{
	std::vector<Net> r;
#ifdef _WIN32
	ULONG n = 32768;
	std::vector<uint8_t> b(n);
	auto *a = (IP_ADAPTER_ADDRESSES *)b.data();
	if (GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER, nullptr, a, &n) != NO_ERROR) return r;
	for (; a; a = a->Next) {
		if (a->OperStatus != IfOperStatusUp || a->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
		for (auto *u = a->FirstUnicastAddress; u; u = u->Next) {
			uint32_t ip = ntohl(((sockaddr_in *)u->Address.lpSockaddr)->sin_addr.s_addr);
			int bits = u->OnLinkPrefixLength;
			r.push_back({ ip, bits ? 0xFFFFFFFFu << (32 - bits) : 0 });
		}
	}
#else
	ifaddrs *a = nullptr;
	if (getifaddrs(&a)) return r;
	for (auto *i = a; i; i = i->ifa_next)
		if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && i->ifa_netmask)
			r.push_back({ ntohl(((sockaddr_in *)i->ifa_addr)->sin_addr.s_addr), ntohl(((sockaddr_in *)i->ifa_netmask)->sin_addr.s_addr) });
	freeifaddrs(a);
#endif
	return r;
}

// Asks "KvC Mooncast?" into every network this PC is in. Routers that keep broadcasts
// from the Wi-Fi are common, so after a while every address nearby is asked as well.
void Client::search()
{
	int s = -1, round = 0;
	while (!quit) {
		if (ph == Phase::Streaming) { nap(300); round = 0; continue; }
		if (s < 0) {
			s = (int)socket(AF_INET, SOCK_DGRAM, 0);
			if (s < 0) { nap(1000); continue; }
			int y = 1;
			setsockopt(s, SOL_SOCKET, SO_BROADCAST, (const char *)&y, sizeof y);
			nonblock(s);
		}
		auto ask = [&](uint32_t host) {
			sockaddr_in to{};
			to.sin_family = AF_INET; to.sin_port = htons(MC_PORT); to.sin_addr.s_addr = htonl(host);
			sendto(s, MC_ASK, sizeof MC_ASK - 1, 0, (sockaddr *)&to, sizeof to);
		};
		ask(0xFFFFFFFFu);
		for (const Net &n : networks()) {
			if (n.ip >> 24 == 127) { ask(n.ip); continue; }
			ask(n.ip | ~n.mask);
			if (round % 4 == 2) for (uint32_t i = 1; i < 255; i++) { ask((n.ip & 0xFFFFFF00u) | i); if (i % 32 == 0) nap(5); }
		}
		round++;
		for (double end = now_s() + 1; now_s() < end && !quit; nap(20)) {
			uint8_t b[64]; char t[INET_ADDRSTRLEN];
			sockaddr_in from{}; socklen_t fl = sizeof from;
			int r = (int)recvfrom(s, (char *)b, sizeof b, 0, (sockaddr *)&from, &fl);
			const int k = sizeof MC_ANSWER - 1;
			if (r < k + 4 || memcmp(b, MC_ANSWER, k)) continue;
			Found f{ inet_ntop(AF_INET, &from.sin_addr, t, sizeof t), b[k + 1] != 0, b[k + 2] != 0, now_s() };
			{
				std::lock_guard<std::mutex> l(m);
				auto i = std::find_if(list.begin(), list.end(), [&](const Found &o) { return o.ip == f.ip; });
				if (i == list.end()) list.push_back(f); else *i = f;
			}
			say('s');
		}
	}
	if (s >= 0) CLOSE(s);
}

void Client::run()
{
	double after = 0;                                    // a short break after a failure
	while (!quit) {
		std::string ip;
		{ std::lock_guard<std::mutex> l(m); ip = want; }
		if (ip.empty() && !idle && now_s() > after) for (auto &f : found()) if (!f.busy) { ip = f.ip; break; }
		if (ip.empty() || idle) { nap(50); continue; }
		hang = false;
		{ std::lock_guard<std::mutex> l(m); now_ip = ip; }
		set_phase(Phase::Connecting);
		session(ip);
		{ std::lock_guard<std::mutex> l(m); if (want == ip) want.clear(); }
		sound.reset();
		rate = 0;
		after = now_s() + 1.5;
		set_phase(Phase::Searching);
	}
}

bool Client::send_message(int type, const void *p, uint32_t n)
{
	uint8_t b[64] = { (uint8_t)type };
	memcpy(b + 4, &n, 4);
	if (n) memcpy(b + 8, p, n);
	size_t at = 0;
	for (int tries = 0; at < 8 + n; ) {
		int r = (int)send(sock, (const char *)b + at, (int)(8 + n - at), 0);
		if (r > 0) { at += r; continue; }
		if (!again() || ++tries > 200) return false;
		nap(2);
	}
	return true;
}

bool Client::session(const std::string &ip)
{
	auto fail = [&](const char *t) { std::lock_guard<std::mutex> l(m); why = t; if (sock >= 0) CLOSE(sock); sock = -1; return false; };
	sockaddr_in to{};
	to.sin_family = AF_INET; to.sin_port = htons(MC_PORT);
	if (inet_pton(AF_INET, ip.c_str(), &to.sin_addr) != 1) return fail("That is not an address like 192.168.1.23.");
	sock = (intptr_t)socket(AF_INET, SOCK_STREAM, 0);
	if (sock < 0) return fail("Windows did not open a connection.");
	int y = 1, big = 1 << 19;
	setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, (const char *)&y, sizeof y);
	setsockopt(sock, SOL_SOCKET, SO_RCVBUF, (const char *)&big, sizeof big);
	nonblock(sock);
	if (connect(sock, (sockaddr *)&to, sizeof to) && !again()) return fail("The 3DS did not answer.");
	std::vector<uint8_t> b;
	size_t used = 0;
	b.resize(1 << 17);
	double start = now_s(), heard = start, ping = start, tick = start;
	uint64_t bytes = 0;
	bool up = false, hello = false, in = false, asked = false;
	int tried = 0;
	while (!quit && !hang) {
		pollfd f{};
		f.fd = sock;
		f.events = up ? POLLIN : POLLOUT;
		POLL(&f, 1, 20);
		double t = now_s();
		if (!up) {
			if (f.revents & (POLLERR | POLLHUP)) return fail("The 3DS did not answer. Is Mooncast switched on there?");
			if (f.revents & POLLOUT) { up = true; heard = t; }
			else if (t - start > 5) return fail("The 3DS did not answer. Is Mooncast switched on there?");
			continue;
		}
		for (;;) {
			int r = (int)recv(sock, (char *)b.data() + used, (int)(b.size() - used), 0);
			if (r == 0) {
				if (tried && !in) { wrong = true; code = 0; return fail("wrong code"); }
				return fail(hello ? "The 3DS ended the connection." : "The 3DS is busy with another viewer. Trying again.");
			}
			if (r < 0) { if (!again()) return fail("The connection was lost."); break; }
			used += r; bytes += r; heard = t;
			size_t at = 0;
			while (used - at >= 8) {
				uint32_t len = get<uint32_t>(&b[at + 4]);
				if (len > 100000) return fail("The 3DS sent something unexpected.");
				if (used - at < 8 + len) break;
				const uint8_t *p = &b[at + 8];
				switch (b[at]) {
				case MS_HELLO:
					if (len < 4 || p[0] != MC_PROTO) return fail("The versions on 3DS and PC do not match. Please update both.");
					hello = true;
					break;
				case MS_LOGIN:
					if (len && p[0]) {
						in = true; wrong = false;
						code = tried;
						{ std::lock_guard<std::mutex> l(sm); st = McStatus{}; st.state = ST_STARTING; }
						set_phase(Phase::Streaming);
					} else { wrong = true; code = 0; return fail("wrong code"); }
					break;
				case MS_VIDEO: video(p, len, b[at + 1]); break;
				case MS_AUDIO: sound.packet(p, len); break;
				case MS_STATUS: if (len >= sizeof(McStatus)) { { std::lock_guard<std::mutex> l(sm); st = get<McStatus>(p); } say('s'); } break;
				}
				at += 8 + len;
			}
			if (at) { memmove(b.data(), b.data() + at, used - at); used -= at; }
		}
		if (hello && !tried) {
			int c = code ? code.load() : entered.exchange(-1);
			if (c > 0) {
				tried = c;
				{ std::lock_guard<std::mutex> l(m); send_message(MC_OPTIONS, &opt, sizeof opt); opt_new = false; }
				uint8_t w[2] = { (uint8_t)c, (uint8_t)(c >> 8) };
				send_message(MC_LOGIN, w, 2);
			} else if (!asked) { asked = true; set_phase(Phase::NeedCode); }
		}
		if (in && opt_new.exchange(false)) { std::lock_guard<std::mutex> l(m); send_message(MC_OPTIONS, &opt, sizeof opt); }
		if (t - ping > 1) { ping = t; if (hello && !send_message(MC_PING, nullptr, 0)) return fail("The connection was lost."); }
		if (t - tick >= 1) { rate = bytes / 1024. / (t - tick); bytes = 0; tick = t; }
		if (in && t - heard > 5) return fail("Nothing came from the 3DS for 5 seconds.");
		if (!hello && t - start > 6) return fail("The 3DS did not answer.");
	}
	return fail("");
}
