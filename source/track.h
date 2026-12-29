#pragma once
#include "plat.h"
#define STEP 6.f
#define CHUNK 12
typedef struct { V3 p, r, f; float yaw, k, bank; uint8_t flag; } Samp;        // one centre-line point every STEP metres
typedef struct { short n, turn; float grade; uint8_t flag; } Seg;            // samples, degrees (+ right), slope, SEG_*
enum { SEG_TUNNEL=1, SEG_OPEN=2, SEG_BRIDGE=4 };
typedef struct { const char *name, *sub; const Seg *seg; int nseg; int theme, road; float hw;
	col fog, skyt, skyb, n1, n2, amb, l1, l2; float fog0, fog1; bool rain; int music; float limit; const char *rival; } City;
#define CITIES 5
extern const City g_city[CITIES];
extern Samp *T; extern int T_n;
void track_build(int city);                       // also makes the scenery
bool track_reserve(void);
void track_draw(int si, int ahead);               // sample the camera is at, view distance in samples
void sky_draw(const City *c, float t);
Samp track_at(float s);                           // interpolated, s in metres
float track_len(void);
void arena_build(int city);                       // boss arena scenery, origin centred, radius ARENA_R
void arena_draw(float t);
extern int g_built;                              // what the scenery memory holds: city, or 100 + city for a boss arena
#define ARENA_R 17.f
void set_lights(const City *c);
extern float g_hour;                              // 0..24
const City *city_at(int c, float hour);           // colours at that hour, also sets g_day
float day_k(float hour), dusk_k(float hour);
