// Offers one file to a phone in the same Wi-Fi: a tiny web server with a page
// that fetches the file and, for videos, makes an MP4 of it.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "stamp.h"

typedef struct {
	char     url[64];
	bool     seen;                         // a phone has opened the page
	uint64_t size, sent;                   // of the file
	bool     done;                         // sent to the end at least once
} SendState;

// kind: 0 video, 1 picture, 2 sound. Returns NULL, or why it does not work.
const char *send_open(const char *path, int kind, const Stamp *date, const char *when);
bool        send_poll(void);               // call often; true if something was transferred
void        send_state(SendState *s);
void        send_close(void);
