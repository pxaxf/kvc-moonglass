// Offers one file to phones in the same Wi-Fi: a tiny web server with a page
// that fetches the file and, for videos, makes an MP4 of it.
//
// The address ends in "#" and a random key. Browsers never send that part, so
// the key reaches only who scans the code. Name and file leave the 3DS
// encrypted and signed with it, and both address and key are new every time.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "stamp.h"

typedef struct {
	char     url[112];
	int      phones, finished;             // that opened the page / that have the whole file
	double   part;                         // 0 .. 1, of the phones that are not finished
	uint32_t rate;                         // bytes per second, all together
} SendState;

// kind: 0 video, 1 picture, 2 sound. Returns NULL, or why it does not work.
const char *send_open(const char *path, int kind, const Stamp *date, const char *when);
bool        send_poll(void);               // call often; true if something was transferred
void        send_state(SendState *s);
void        send_close(void);
