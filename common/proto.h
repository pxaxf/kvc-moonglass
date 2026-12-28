// KvC Mooncast: what the 3DS and the PC say to each other. Little-endian, packed by hand.
//
// The 3DS listens on TCP MC_PORT (login, options, status) and on UDP MC_PORT. Pictures and
// sound go to the PC as single UDP packets, and nobody waits for a confirmation: the 3DS's
// radio sleeps between beacons, so anything sent to it can take 0.1 s to arrive.
// Every TCP message: u8 type, u8 flags, u16 zero, u32 length of what follows.
#pragma once
#include <stdint.h>

#define MC_VERSION   "1.1.0"
#define MC_PROTO     2
#ifndef MC_PORT
#define MC_PORT      8731
#endif
#define MC_ASK       "KvC Mooncast?"      // UDP question from the PC
#define MC_ANSWER    "KvC Mooncast!"      // answer: this, then u8 proto, u8 new3ds, u8 busy, u8 0

// TCP, 3DS -> PC
#define MS_HELLO     1   // u8 proto, u8 new3ds, u8[2]; sent on connect
#define MS_LOGIN     2   // u8 ok, u8 0, u16 session
#define MS_STATUS    5   // McStatus
#define MS_PACKET    7   // a packet as below, for a PC that UDP does not reach
// TCP, PC -> 3DS
#define MC_LOGIN     1   // u16 code
#define MC_OPTIONS   2   // McOptions
#define MC_PING      4
#define MC_REPORT    5   // McReport, while there is no UDP

// Packets 3DS -> PC: McPacket, then by kind
#define MP_VIDEO     1   // McPart and data, repeated: strips, or pieces of them
#define MP_END       2   // McEnd: this picture is complete; also sent now and then while nothing moves
#define MP_AUDIO     3   // McAudio and data; flag 1: the previous one once more in front of it
#define MC_PACKET_MAX 1380

typedef struct { uint8_t kind, flags; uint16_t session, seq, zero; uint32_t ms; } McPacket;                    // 12 bytes
typedef struct { uint8_t index, quality, version, whole; uint16_t mask, len, off, n; } McPart;                  // 12
//  mask: which blocks of the strip follow (whole: all). len: the strip's data, of which n bytes from off on are here.
typedef struct { uint32_t frame, ms; uint8_t screen, half, strips, zero; } McFrame;                             // 12, first in MP_VIDEO and MP_END
typedef struct { uint8_t version[26]; uint8_t z[2]; } McEnd;                                                    // 28, after McFrame
typedef struct { uint32_t us; uint16_t samples, no; int16_t pred[2]; uint8_t index[2], z[2]; } McAudio;         // 16
typedef struct { uint8_t state, battery, encode_ms, quality; uint16_t fps10[2]; uint16_t rate, target10; uint8_t share[2], udp, z; uint32_t title_lo, title_hi; } McStatus;   // 24
typedef struct { uint8_t screens, fps, quality, half, audio, z[3]; } McOptions;                                 //  8; half: 2 automatic
// screens: 0 both, 1 top, 2 bottom.  quality: 0 automatic, else 10..95

// PC -> 3DS, UDP, about 20 times a second: how the packets arrive, and which strips are damaged
#define MC_REPORT_MAGIC 0x52434D4Bu
typedef struct {
	uint32_t magic; uint16_t session, seq;        // seq: the highest that arrived
	uint16_t lost, delay;                         // lost since login; ms that packets wait in queues at the moment
	uint16_t rate, zero;                          // KB/s that arrive
	uint32_t frame[2], damaged[2];                // per screen: up to this picture these strips are damaged
} McReport;                                       // 32

enum { ST_OK = 0, ST_NO_PICTURE, ST_LID, ST_APPLET, ST_MEMORY, ST_STARTING };

// The picture: a screen is cut into upright strips of 16 columns (half size: of 32,
// each 2x2 pixels made into one). A strip lies on its side the way the 3DS keeps its
// screens: 16 rows of 240 (half: 120, padded to 128), which is 15 (half: 8) blocks of 16x16.
#define MC_STRIPS(cols, half) (((cols) / ((half) ? 32 : 16)) + ((half) && (cols) % 32 ? 1 : 0))
#define MC_BLOCKS(half) ((half) ? 8 : 15)
#define MC_MAX_STRIPS 25
#define MC_FINE_Q     88                  // a block that rests is sent once more in this quality

#define MC_AUDIO_RATE 32728.498           // the 3DS's sound rate
