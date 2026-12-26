#include "send.h"
#include "seal.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <malloc.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <unistd.h>
#ifdef __3DS__
#include <3ds.h>
#include "phone_bin.h"
#define now_ms osGetTime
static bool randomness(uint8_t *p, size_t n)               // the generator that is also used for HTTPS
{
	if (R_FAILED(sslcInit(0))) return false;
	bool ok = R_SUCCEEDED(sslcGenerateRandomData(p, n));
	sslcExit();
	return ok;
}
#else                                      // for tests on a PC
#include <time.h>
extern const uint8_t phone_bin[]; extern const uint32_t phone_bin_size;
static uint64_t now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000ull + t.tv_nsec / 1000000; }
static bool randomness(uint8_t *p, size_t n) { FILE *f = fopen("/dev/urandom", "rb"); bool ok = f && fread(p, 1, n, f) == n; if (f) fclose(f); return ok; }
#endif

#define PORT  8080
#define CONNS 16                           // a phone uses three
#define SLOTS 12                           // sealed pieces kept in memory
#define PHONES 8
#define WIRE  (SEAL_BLOCK + SEAL_TAG)      // a piece as it is sent
#define SOC_MEM 0x100000

typedef enum { FREE, READING, WRITING, CLOSING } Step;
typedef struct {
	Step     step;
	int      fd, n, head, head_at;
	uint64_t since;                        // last time that something happened
	char     buf[1024];                    // the request, then the answer's header
	const uint8_t *mem;                    // body from memory, or
	bool     file;                         // from the file
	uint32_t at, left;
	uint32_t ip;
	bool     stay;                         // the phone wants to ask for more
} Conn;

static Conn     conn[CONNS];
static int      server = -1, src = -1;
static struct { uint8_t *p; uint32_t no, n, used; } slot[SLOTS];     // n = 0: empty
static uint32_t used, size, wire;          // the file's size, plain and sealed
static uint8_t  key[SEAL_KEY], info[768];
static uint32_t info_n;
static char     token[8], url[112];
static struct { uint32_t ip; uint64_t sent; } phone[PHONES];
static int      phones;
static uint64_t total, tick_sent, tick;
static uint32_t rate;
#ifdef __3DS__
static u32     *soc;
static bool     quiet;                     // StreetPass and SpotPass are paused
#endif

static void nonblock(int fd) { fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK); }

static void json(char *o, size_t cap, const char *s)       // text for between quotes
{
	size_t n = 0;
	for (; *s && n + 7 < cap; s++) {
		unsigned char c = (unsigned char)*s;
		if (c == '"' || c == '\\') { o[n++] = '\\'; o[n++] = (char)c; }
		else if (c < 32) n += (size_t)snprintf(o + n, cap - n, "\\u%04x", c);
		else o[n++] = (char)c;
	}
	o[n] = 0;
}

const char *send_open(const char *path, int kind, const Stamp *d, const char *when)
{
	const char *why = "The Wi-Fi connection could not be started.";
	struct in_addr ip = { 0 };
	phones = 0; total = tick_sent = 0; tick = now_ms(); rate = used = 0;
	memset(phone, 0, sizeof phone);
	src = open(path, O_RDONLY);
	off_t len = src < 0 ? -1 : lseek(src, 0, SEEK_END);
	if (len <= 0 || len > 0x7FFFFFFF) { send_close(); return len > 0 ? "This file is too large." : "This file cannot be opened."; }
	size = (uint32_t)len;
	wire = size + (size + SEAL_BLOCK - 1) / SEAL_BLOCK * SEAL_TAG;
	for (int i = 0; i < SLOTS; i++) if (!(slot[i].p = malloc(WIRE))) { send_close(); return "Not enough memory."; }
	uint8_t rnd[6];
	if (!randomness(key, sizeof key) || !randomness(rnd, sizeof rnd)) { send_close(); return "A safe key could not be made."; }
#ifdef __3DS__
	if (!(soc = memalign(0x1000, SOC_MEM))) { send_close(); return "Not enough memory."; }
	if (R_FAILED(socInit(soc, SOC_MEM))) { free(soc); soc = NULL; send_close(); return why; }
	ip.s_addr = (in_addr_t)gethostid();
#else
	ip.s_addr = htonl(INADDR_LOOPBACK);
#endif
	if (!ip.s_addr || ip.s_addr == 0xFFFFFFFFu
#ifdef __3DS__
	    || ip.s_addr == htonl(INADDR_LOOPBACK)
#endif
	   ) { send_close(); return "The 3DS is not connected to a Wi-Fi network."; }

	server = socket(AF_INET, SOCK_STREAM, 0);
	struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(PORT) };
	a.sin_addr.s_addr = ip.s_addr;
	int yes = 1;
	if (server >= 0) setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
	if (server < 0 || bind(server, (struct sockaddr *)&a, sizeof a) != 0 || listen(server, CONNS) != 0) { send_close(); return why; }
	nonblock(server);
#ifdef __3DS__
	if (R_SUCCEEDED(ndmuInit())) {         // they share the antenna; not important if this fails
		quiet = R_SUCCEEDED(NDMU_SuspendDaemons(NDM_DAEMON_MASK_CEC | NDM_DAEMON_MASK_BOSS));
		if (!quiet) ndmuExit();
	}
#endif

	static const char abc[] = "abcdefghjkmnpqrstuvwxyz23456789x";
	static const char b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
	for (int i = 0; i < 6; i++) token[i] = abc[rnd[i] & 31];
	token[6] = 0;
	int n = snprintf(url, sizeof url, "http://%s:%d/%s/#", inet_ntoa(ip), PORT, token);
	for (int bit = 0; bit < SEAL_KEY * 8; bit += 6) {
		unsigned v = 0;
		for (int i = 0; i < 6; i++) { int k = bit + i; v = v << 1 | (k < SEAL_KEY * 8 ? key[k >> 3] >> (7 - (k & 7)) & 1 : 0); }
		url[n++] = b64[v];
	}
	url[n] = 0;

	char name[256], date[24] = "";
	const char *b = strrchr(path, '/');
	json(name, sizeof name, b ? b + 1 : path);
	if (stamp_ok(d)) snprintf(date, sizeof date, "%04u-%02u-%02u %02u-%02u-%02u", d->year % 10000u, d->month % 100u, d->day % 100u,
	                          d->hour % 100u, d->min % 100u, d->sec % 100u);
	memset(info, 0, sizeof info);
	snprintf((char *)info, sizeof info - SEAL_TAG, "{\"name\":\"%s\",\"when\":\"%s\",\"d\":\"%s\",\"size\":%lu,\"kind\":%d}",
	         name, when, date, (unsigned long)size, kind);
	info_n = (uint32_t)strlen((char *)info);
	seal(key, SEAL_INFO, 0, info, info_n);
	info_n += SEAL_TAG;
	return NULL;
}

static void drop(Conn *c) { if (c->step != FREE) close(c->fd); memset(c, 0, sizeof *c); }

void send_close(void)
{
	for (int i = 0; i < CONNS; i++) drop(&conn[i]);
	if (server >= 0) close(server);
	if (src >= 0) close(src);
	server = src = -1;
	for (int i = 0; i < SLOTS; i++) { free(slot[i].p); slot[i].p = NULL; slot[i].n = 0; }
	memset(key, 0, sizeof key);            // the code on the photo of the screen is worthless now
	memset(url, 0, sizeof url);
#ifdef __3DS__
	if (soc) { socExit(); free(soc); soc = NULL; }
	if (quiet) { NDMU_ResumeDaemons(NDM_DAEMON_MASK_CEC | NDM_DAEMON_MASK_BOSS); ndmuExit(); quiet = false; }
#endif
}

static int who(uint32_t ip)                // the phone's number, -1 if there are too many
{
	for (int i = 0; i < phones; i++) if (phone[i].ip == ip) return i;
	if (phones == PHONES) return -1;
	phone[phones].ip = ip;
	return phones++;
}

// The sealed piece with this number, from memory or from the card. -1 = cannot be read.
static int piece(uint32_t no)
{
	int old = 0;
	for (int i = 0; i < SLOTS; i++) {
		if (slot[i].n && slot[i].no == no) { slot[i].used = ++used; return i; }
		if (!slot[i].n || (slot[old].n && slot[i].used < slot[old].used)) old = i;
	}
	uint32_t at = no * SEAL_BLOCK, want = size - at < SEAL_BLOCK ? size - at : SEAL_BLOCK, got = 0;
	slot[old].n = 0;
	if (lseek(src, (off_t)at, SEEK_SET) != (off_t)at) return -1;
	while (got < want) {
		ssize_t k = read(src, slot[old].p + got, want - got);
		if (k <= 0) return -1;
		got += (uint32_t)k;
	}
	seal(key, SEAL_FILE, no, slot[old].p, want);
	slot[old].no = no; slot[old].n = want + SEAL_TAG; slot[old].used = ++used;
	return old;
}

static void answer(Conn *c)
{
	char way[8] = "", path[64] = "";
	uint32_t from = 0, to = wire - 1;
	bool part = false;
	const char *type = "text/plain", *more = "", *code = "200 OK";
	c->buf[c->n] = 0;
	sscanf(c->buf, "%7s %63s", way, path);
	const bool head = !strcmp(way, "HEAD");
	const size_t t = strlen(token);
	const bool ours = path[0] == '/' && !strncmp(path + 1, token, t) && path[1 + t] == '/';
	const char *what = ours ? path + 2 + t : "?";
	c->mem = NULL; c->file = false; c->at = c->left = 0;
	c->stay = strstr(c->buf, " HTTP/1.1\r\n") && !strcasestr(c->buf, "\r\nConnection: close");

	if (strcmp(way, "GET") && !head) code = "405 Method Not Allowed";
	else if (!*what) {
		c->mem = phone_bin; c->left = phone_bin_size;
		type = "text/html; charset=utf-8"; more = "Content-Encoding: gzip\r\nReferrer-Policy: no-referrer\r\n";
		who(c->ip);
	} else if (!strcmp(what, "i")) { c->mem = info; c->left = info_n; type = "application/octet-stream"; }
	else if (!strcmp(what, "f")) {
		for (char *l = strstr(c->buf, "\r\n"); l; l = strstr(l + 2, "\r\n")) {
			if (strncasecmp(l + 2, "Range: bytes=", 13)) continue;
			char *e;
			unsigned long long a = strtoull(l + 15, &e, 10), z = to;
			if (e == l + 15 || *e != '-') break;          // "the last n bytes": send everything instead
			if (e[1] >= '0' && e[1] <= '9') z = strtoull(e + 1, NULL, 10);
			if (z < to) to = (uint32_t)z;
			if (a > to) { code = "416 Range Not Satisfiable"; break; }
			from = (uint32_t)a; part = true;
			break;
		}
		if (code[0] == '2') { c->file = true; c->at = from; c->left = to - from + 1; type = "application/octet-stream"; }
		if (part) code = "206 Partial Content";
	} else {
		static const char gone[] = "This link has ended. Scan the new code on the 3DS.";
		c->mem = (const uint8_t *)gone; c->left = sizeof gone - 1;
		code = "404 Not Found";
	}

	c->head = snprintf(c->buf, sizeof c->buf, "HTTP/1.1 %s\r\nContent-Type: %s\r\n%sContent-Length: %lu\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nConnection: %s\r\n",
	                   code, type, more, (unsigned long)c->left, c->stay ? "keep-alive" : "close");
	if (c->file) c->head += snprintf(c->buf + c->head, sizeof c->buf - c->head, "Accept-Ranges: bytes\r\n");
	if (part) c->head += snprintf(c->buf + c->head, sizeof c->buf - c->head, "Content-Range: bytes %lu-%lu/%lu\r\n",
	                              (unsigned long)from, (unsigned long)to, (unsigned long)wire);
	c->head += snprintf(c->buf + c->head, sizeof c->buf - c->head, "\r\n");
	c->head_at = 0;
	if (head) c->left = 0;
	c->step = WRITING;
}

// 1 = something moved, 0 = not now, -1 = this connection is over
static int push(Conn *c, const void *p, uint32_t n, uint32_t *took)
{
	ssize_t k = send(c->fd, p, n, 0);
	if (k > 0) { *took = (uint32_t)k; return 1; }
	return k < 0 && (errno == EAGAIN || errno == EWOULDBLOCK) ? 0 : -1;
}

static int serve(Conn *c)
{
	uint32_t k = 0;
	int r;
	if (c->step == READING || c->step == CLOSING) {
		char bin[256];
		bool rd = c->step == READING;
		ssize_t n = recv(c->fd, rd ? c->buf + c->n : bin, rd ? sizeof c->buf - 1 - c->n : sizeof bin, 0);
		if (n == 0) return -1;
		if (n < 0) return errno == EAGAIN || errno == EWOULDBLOCK ? 0 : -1;
		if (!rd) return 1;
		c->n += (int)n;
		c->buf[c->n] = 0;
		if (strstr(c->buf, "\r\n\r\n")) answer(c);
		else if (c->n >= (int)sizeof c->buf - 1) {        // very long header: the start is enough,
			char *l = strstr(c->buf, "\r\n");             // but the rest must be read, too
			int keep = l ? (int)(l - c->buf) + 2 : 0;
			if (!keep || keep > 200) return -1;
			char *range = strcasestr(c->buf + keep - 2, "\r\nRange: ");
			char *end = range ? strstr(range + 2, "\r\n") : NULL;
			if (end) { memmove(c->buf + keep, range + 2, end - range); keep += (int)(end - range); }
			memmove(c->buf + keep, c->buf + c->n - 64, 64); // may hold the start of something
			c->n = keep + 64;
		}
		return 1;
	}
	if (c->head_at < c->head) {
		r = push(c, c->buf + c->head_at, c->head - c->head_at, &k);
		c->head_at += (int)k;
		return r;
	}
	if (c->left) {
		if (c->file) {
			int i = piece(c->at / WIRE);
			if (i < 0) return -1;
			uint32_t in = c->at % WIRE;
			if (in >= slot[i].n) return -1;
			uint32_t have = slot[i].n - in;
			r = push(c, slot[i].p + in, have < c->left ? have : c->left, &k);
			int p = k ? who(c->ip) : -1;
			if (p >= 0) phone[p].sent += k;
			total += k;
		} else r = push(c, c->mem + c->at, c->left < 16384 ? c->left : 16384, &k);
		c->at += k; c->left -= k;
		return r;
	}
	if (c->stay) { c->step = READING; c->n = 0; return 1; }
	shutdown(c->fd, SHUT_WR);              // wait until the phone has everything
	c->step = CLOSING;
	return 1;
}

bool send_poll(void)
{
	bool moved = false;
	uint64_t now = now_ms();
	if (server < 0) return false;
	struct sockaddr_in from = { 0 };
	socklen_t fl = sizeof from;
	int fd = accept(server, (struct sockaddr *)&from, &fl);
	if (fd >= 0) {
		Conn *c = NULL;
		for (int i = 0; i < CONNS && !c; i++) if (conn[i].step == FREE) c = &conn[i];
		if (!c) {                          // full: the one that has been quiet for longest has to go
			for (int i = 0; i < CONNS; i++) if (conn[i].step != WRITING && (!c || conn[i].since < c->since)) c = &conn[i];
			if (c) drop(c);
		}
		if (!c) close(fd);
		else {
			int room = 32768;
			nonblock(fd);
			setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &room, sizeof room);
			*c = (Conn){ .step = READING, .fd = fd, .since = now, .ip = from.sin_addr.s_addr };
			moved = true;
		}
	}
	for (int i = 0; i < CONNS; i++) {
		Conn *c = &conn[i];
		if (c->step == FREE) continue;
		int r = serve(c);
		if (r > 0) { c->since = now; moved = true; }
		else if (r < 0 || now - c->since > (c->step == CLOSING ? 3000u : 20000u)) drop(c);
	}
	if (!moved) {                          // use the pause to prepare what comes next
		int busy = 0;
		for (int i = 0; i < CONNS; i++) busy += conn[i].step == WRITING && conn[i].file;
		for (int i = 0; i < CONNS && busy * 2 <= SLOTS; i++) {
			if (conn[i].step != WRITING || !conn[i].file || !conn[i].left) continue;
			uint32_t no = conn[i].at / WIRE + 1;
			bool have = no * (uint64_t)SEAL_BLOCK >= size;
			for (int k = 0; k < SLOTS; k++) have |= slot[k].n && slot[k].no == no;
			if (!have) return piece(no) >= 0;
		}
	}
	if (now - tick >= 1000) {
		rate = (uint32_t)((total - tick_sent) * 1000 / (now - tick));
		tick = now; tick_sent = total;
	}
	return moved;
}

void send_state(SendState *s)
{
	uint64_t have = 0;
	int open = 0;
	memset(s, 0, sizeof *s);
	snprintf(s->url, sizeof s->url, "%s", url);
	s->phones = phones; s->rate = rate;
	for (int i = 0; i < phones; i++) {
		if (phone[i].sent >= wire) s->finished++;
		else { have += phone[i].sent; open++; }
	}
	s->part = open && wire ? (double)have / ((double)wire * open) : phones ? 1 : 0;
}
