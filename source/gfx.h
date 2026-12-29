// Frame recorder. The game records quads into buckets once; the platform draws them once per eye.
#pragma once
#include "common.h"
#include <stddef.h>

typedef struct { float x,y,z,u,v; col c; } Vtx;                 // 24 bytes, colour = r,g,b,a bytes
enum { TEX_CITY, TEX_MEME, TEX_MEME2, TEX_MEME3, TEX_MEME4, TEX_MEME5, TEX_UI, TEX_FX, TEX_CAST, TEX_CAST2, TEX_CAST3, TEX_N };
enum { B_SKY, B_OPQ, B_ALPHA, B_ADD, B_HUD, B_BOT, B_N };        // drawn in this order; B_BOT is the bottom screen
typedef struct { Vtx *v; int quads; uint8_t tex; } Mesh;         // static, world space
typedef struct { const Mesh *mesh; int first, count; uint8_t tex; } Cmd;
typedef struct { Vtx *v; int cap, n; Cmd cmd[96]; int nc; } Bucket;
typedef struct { V3 eye, r, u, f; float fy, conv, near, far; col fog; float fog0, fog1; col clear; } Cam;

extern Bucket g_b[B_N];
extern Cam g_cam;
extern const int g_cap[B_N];
extern float g_day[4];                                           // daylight added to the city (r,g,b) and how much of the neon glow is left
extern float g_2dz;                                              // depth of 2D things, in pixels: + pops out, - sinks in

void gfx_reset(void);                                            // start recording a frame
void cam_look(V3 eye, V3 at, float fovdeg, float conv, float roll);
Vtx *quads(int b, int tex, int n);                               // 4*n vertices, or a dummy area when full
void draw_mesh(int b, const Mesh *m);
void eye_matrix(const Cam *c, float eye, float m[4][4]);         // eye: -1..1, times the 3D slider
bool cam_sees(V3 p, float rad);

// 3D helpers
typedef struct { float u0,v0,u1,v1; } UV;
extern const UV UV_SOLID;                                        // white texel, present in every sheet
UV city_uv(float x,float y,float w,float h), fx_uv(int i);
UV cast_uv(int who,int mood,int*tex);                            // 170x204 story sprite
UV meme_uv(int id,int *tex);                                     // picture 0..MEMES-1: sheet and place
void quad3(int b,int tex,V3 a,V3 bb,V3 c,V3 d,UV uv,col k);       // a,b,c,d go round: tl,tr,br,bl
void quad3c(int b,int tex,V3 a,V3 bb,V3 c,V3 d,UV uv,col ka,col kb,col kc,col kd);
void sprite(V3 p,float size,int fx,col k);                       // glowing camera-facing quad
void sprite2(int b,V3 p,float w,float h,float rot,int tex,UV uv,col k);
void beam(V3 a,V3 b,float w,col ka,col kb);                      // glowing strip facing the camera
enum { FX_GLOW, FX_STREAK, FX_RING, FX_SMOKE, FX_SLASH, FX_SPARK, FX_HEX, FX_FLARE };

// lighting for moving things: one white-ish top light and two neon side lights
typedef struct { V3 d1,d2; col c1,c2,amb; } Lights;
extern Lights g_light;
col shade(V3 n, col base, float glow);
void box(const Fr *m, V3 h, float tx, float tz, col k, float glow);      // half sizes; the top is scaled by tx,tz
void boxuv(const Fr *m, V3 h, float tx, float tz, col k, float glow, int tex, UV front);

// 2D, pixels, origin top left. s: B_HUD (400x240) or B_BOT (320x240)
void rect(int s,float x,float y,float w,float h,col k);
void rectg(int s,float x,float y,float w,float h,col top,col bot);
void rectlr(int s,float x,float y,float w,float h,col l,col r);
void slant(int s,float x,float y,float w,float h,float sk,col l,col r);   // parallelogram
void img(int s,int tex,float x,float y,float w,float h,UV uv,col k);
void meme(int s,int id,float x,float y,float w,float h,col k);
void imgrot(int s,int tex,float cx,float cy,float w,float h,float rot,UV uv,col k);
void line2(int s,float x0,float y0,float x1,float y1,float w,col k);
void frame2(int s,float x,float y,float w,float h,float t,col k);
enum { F_SM, F_MD, F_BIG, F_TITLE, F_N };                        // small UI, UI, meme caps, display
float text(int s,int font,float x,float y,float scale,col k,const char *t);           // returns the width
float textw(int font,float scale,const char *t);
void textc(int s,int font,float cx,float y,float scale,col k,const char *t);          // centred
void textr(int s,int font,float rx,float y,float scale,col k,const char *t);
void textrot(int s,int font,float cx,float cy,float scale,float rot,col k,const char *t);
int  textwrap(int s,int font,float x,float y,float w,float scale,float lh,col k,const char *t,int maxch); // returns lines
float fontlh(int font);
