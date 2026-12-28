// KvC Mooncast: what the 3DS and the PC say to each other. Little-endian, packed by hand.
//
// The 3DS listens on TCP MC_PORT and answers "where are you" on UDP MC_PORT.
// Every TCP message: u8 type, u8 flags, u16 zero, u32 length of what follows.
#pragma once
#include <stdint.h>

#define MC_VERSION   "1.0.1"
#define MC_PROTO     1
#ifndef MC_PORT
#define MC_PORT      8731
#endif
#define MC_ASK       "KvC Mooncast?"      // UDP question from the PC
#define MC_ANSWER    "KvC Mooncast!"      // answer: this, then u8 proto, u8 new3ds, u8 busy, u8 0

// 3DS -> PC
#define MS_HELLO     1   // u8 proto, u8 new3ds, u8[2]; sent on connect
#define MS_LOGIN     2   // u8 ok
#define MS_VIDEO     3   // McVideo, then McCell * cells, then their data
#define MS_AUDIO     4   // McAudio, then ADPCM (one nibble per channel and sample)
#define MS_STATUS    5   // McStatus
#define MS_PONG      6
// PC -> 3DS
#define MC_LOGIN     1   // u16 code
#define MC_OPTIONS   2   // McOptions
#define MC_ACK       3   // u32 frame
#define MC_PING      4

#define MV_FIRST     1   // flags of MS_VIDEO: first / last message of this frame
#define MV_LAST      2

typedef struct { uint32_t frame, ms; uint8_t screen, half, cells, quality; } McVideo;         // 12 bytes
typedef struct { uint8_t index, quality; uint16_t len; } McCell;                              //  4
typedef struct { uint32_t us; uint16_t samples, zero; int16_t pred[2]; uint8_t index[2], z[2]; } McAudio;   // 16
typedef struct { uint8_t state, battery, encode_ms, quality; uint16_t fps10[2]; uint32_t title_lo, title_hi; } McStatus;  // 16
typedef struct { uint8_t screens, fps, quality, half, audio, z[3]; } McOptions;               //  8
// screens: 0 both, 1 top, 2 bottom.  quality: 0 automatic, else 10..95

enum { ST_OK = 0, ST_NO_PICTURE, ST_LID, ST_APPLET, ST_MEMORY, ST_STARTING };

// The picture: a screen is cut into upright strips of 16 columns (half size: of 32,
// each 2x2 pixels made into one). A strip is coded on its own, lying on its side
// the way the 3DS keeps its screens: 16 rows of 240 (half: 120, padded to 128).
#define MC_STRIPS(cols, half) (((cols) / ((half) ? 32 : 16)) + ((half) && (cols) % 32 ? 1 : 0))
#define MC_MAX_STRIPS 25

#define MC_AUDIO_RATE 32728.498           // the 3DS's sound rate
