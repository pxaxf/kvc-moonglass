#include "send.h"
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
static uint32_t noise(void) { return (uint32_t)(svcGetSystemTick() * 2654435761u >> 7) ^ (uint32_t)osGetTime(); }
#else                                      // for tests on a PC
#include <time.h>
extern const uint8_t phone_bin[]; extern const uint32_t phone_bin_size;
static uint64_t now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000ull + t.tv_nsec / 1000000; }
static uint32_t noise(void) { return (uint32_t)now_ms() * 2654435761u; }
#endif

#define PORT  8080
#define CONNS 6
#define BLOCK 32768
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
} Conn;

static Conn     conn[CONNS];
static int      server = -1, src = -1;
static uint8_t *block;                     // piece of the file, shared
static uint32_t block_at, block_n;
static char     info[512], token[8];
static SendState st;
#ifdef __3DS__
static u32     *soc;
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
	memset(&st, 0, sizeof st);
	block_n = 0;
	src = open(path, O_RDONLY);
	off_t len = src < 0 ? -1 : lseek(src, 0, SEEK_END);
	if (len <= 0) { send_close(); return "This file cannot be opened."; }
	st.size = (uint32_t)len;
	if (!(block = malloc(BLOCK))) { send_close(); return "Not enough memory."; }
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

	// Only who has seen the QR code knows this part of the address.
	static const char abc[] = "abcdefghjkmnpqrstuvwxyz23456789";
	uint32_t r = noise();
	for (int i = 0; i < 6; i++, r = r * 1103515245u + 12345 + noise()) token[i] = abc[(r >> 16) % (sizeof abc - 1)];
	token[6] = 0;
	snprintf(st.url, sizeof st.url, "http://%s:%d/%s/", inet_ntoa(ip), PORT, token);

	char name[256], date[24] = "";
	const char *b = strrchr(path, '/');
	json(name, sizeof name, b ? b + 1 : path);
	if (stamp_ok(d)) snprintf(date, sizeof date, "%04u-%02u-%02u %02u-%02u-%02u", d->year % 10000u, d->month % 100u, d->day % 100u,
	                          d->hour % 100u, d->min % 100u, d->sec % 100u);
	snprintf(info, sizeof info, "{\"name\":\"%s\",\"when\":\"%s\",\"d\":\"%s\",\"size\":%lu,\"kind\":%d}", name, when, date, (unsigned long)st.size, kind);
	return NULL;
}

static void drop(Conn *c) { if (c->step != FREE) close(c->fd); memset(c, 0, sizeof *c); }

void send_close(void)
{
	for (int i = 0; i < CONNS; i++) drop(&conn[i]);
	if (server >= 0) close(server);
	if (src >= 0) close(src);
	server = src = -1;
	free(block); block = NULL;
#ifdef __3DS__
	if (soc) { socExit(); free(soc); soc = NULL; }
#endif
}

static void answer(Conn *c)
{
	char way[8] = "", path[64] = "";
	uint32_t from = 0, to = (uint32_t)st.size - 1;
	bool part = false;
	const char *type = "text/plain", *more = "", *code = "200 OK";
	c->buf[c->n] = 0;
	sscanf(c->buf, "%7s %63s", way, path);
	const bool head = !strcmp(way, "HEAD");
	const size_t t = strlen(token);
	const bool ours = path[0] == '/' && !strncmp(path + 1, token, t) && path[1 + t] == '/';
	const char *what = ours ? path + 2 + t : "?";
	c->mem = NULL; c->file = false; c->at = c->left = 0;

	if (strcmp(way, "GET") && !head) code = "405 Method Not Allowed";
	else if (!*what) {
		c->mem = phone_bin; c->left = phone_bin_size;
		type = "text/html; charset=utf-8"; more = "Content-Encoding: gzip\r\n";
		st.seen = true;
	} else if (!strcmp(what, "i")) { c->mem = (const uint8_t *)info; c->left = strlen(info); type = "application/json; charset=utf-8"; }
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
	} else code = "404 Not Found";

	c->head = snprintf(c->buf, sizeof c->buf, "HTTP/1.1 %s\r\nContent-Type: %s\r\n%sContent-Length: %lu\r\nCache-Control: no-store\r\nConnection: close\r\n",
	                   code, type, more, (unsigned long)c->left);
	if (c->file) c->head += snprintf(c->buf + c->head, sizeof c->buf - c->head, "Accept-Ranges: bytes\r\n");
	if (part) c->head += snprintf(c->buf + c->head, sizeof c->buf - c->head, "Content-Range: bytes %lu-%lu/%lu\r\n",
	                              (unsigned long)from, (unsigned long)to, (unsigned long)st.size);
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
			if (!block_n || c->at < block_at || c->at >= block_at + block_n) {
				block_at = c->at / BLOCK * BLOCK; block_n = 0;
				if (lseek(src, (off_t)block_at, SEEK_SET) < 0) return -1;
				ssize_t n = read(src, block, BLOCK);
				if (n <= 0 || c->at >= block_at + (uint32_t)n) return -1;
				block_n = (uint32_t)n;
			}
			uint32_t have = block_at + block_n - c->at;
			r = push(c, block + (c->at - block_at), have < c->left ? have : c->left, &k);
			if (k) { st.sent = c->at + k; if (st.sent >= st.size) st.done = true; }
		} else r = push(c, c->mem + c->at, c->left < 16384 ? c->left : 16384, &k);
		c->at += k; c->left -= k;
		return r;
	}
	shutdown(c->fd, SHUT_WR);              // wait until the phone has everything
	c->step = CLOSING;
	return 1;
}

bool send_poll(void)
{
	bool moved = false;
	uint64_t now = now_ms();
	if (server < 0) return false;
	int fd = accept(server, NULL, NULL);
	if (fd >= 0) {
		Conn *c = NULL;
		for (int i = 0; i < CONNS && !c; i++) if (conn[i].step == FREE) c = &conn[i];
		for (int i = 0; i < CONNS && !c; i++) if (conn[i].step != WRITING) { c = &conn[i]; drop(c); }
		if (!c) close(fd);
		else {
			int size = BLOCK;
			nonblock(fd);
			setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &size, sizeof size);
			*c = (Conn){ .step = READING, .fd = fd, .since = now };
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
	return moved;
}

void send_state(SendState *s) { *s = st; }
