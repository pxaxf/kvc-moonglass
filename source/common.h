// KvC Driftblade - shared maths, colours and helpers. World space: x right, y up, z forward, metres.
#pragma once
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint8_t u8_; typedef uint32_t col;
typedef struct { float x, y, z; } V3;
typedef struct { V3 r, u, f, p; } Fr;              // a frame: right, up, forward, position

#ifndef M_PI
#define M_PI 3.14159265358979f
#endif
#define PI 3.14159265f
#define RGBA(r,g,b,a) ((col)((uint32_t)(r)|((uint32_t)(g)<<8)|((uint32_t)(b)<<16)|((uint32_t)(a)<<24)))
#define HEX(h) RGBA(((h)>>16)&255,((h)>>8)&255,(h)&255,255)
#define WHITE 0xFFFFFFFFu
#define LEN(a) ((int)(sizeof(a)/sizeof((a)[0])))
#define MIN(a,b) ((a)<(b)?(a):(b))
#define MAX(a,b) ((a)>(b)?(a):(b))

static inline V3 v3(float x,float y,float z){V3 v={x,y,z};return v;}
static inline V3 add(V3 a,V3 b){return v3(a.x+b.x,a.y+b.y,a.z+b.z);}
static inline V3 sub(V3 a,V3 b){return v3(a.x-b.x,a.y-b.y,a.z-b.z);}
static inline V3 mul(V3 a,float s){return v3(a.x*s,a.y*s,a.z*s);}
static inline V3 mad(V3 a,V3 b,float s){return v3(a.x+b.x*s,a.y+b.y*s,a.z+b.z*s);}
static inline float dot(V3 a,V3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static inline V3 cross(V3 a,V3 b){return v3(a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x);}
static inline float len(V3 a){return sqrtf(dot(a,a));}
static inline V3 norm(V3 a){float l=len(a);return l>1e-6f?mul(a,1.f/l):v3(0,0,1);}
static inline V3 mix3(V3 a,V3 b,float t){return add(mul(a,1-t),mul(b,t));}
static inline float clampf(float v,float a,float b){return v<a?a:v>b?b:v;}
static inline float mixf(float a,float b,float t){return a+(b-a)*t;}
static inline float smooth(float t){t=clampf(t,0,1);return t*t*(3-2*t);}
static inline float approach(float v,float to,float step){return v<to?MIN(v+step,to):MAX(v-step,to);}
static inline float wrapa(float a){for(int i=0;i<64&&a>PI;i++)a-=2*PI;for(int i=0;i<64&&a<-PI;i++)a+=2*PI;return a;}      // never loops forever
static inline V3 dirv(float yaw){return v3(sinf(yaw),0,cosf(yaw));}
static inline V3 fpt(const Fr*m,float x,float y,float z){return mad(mad(mad(m->p,m->r,x),m->u,y),m->f,z);}
static inline Fr fid(V3 p){Fr m={{1,0,0},{0,1,0},{0,0,1},p};return m;}
// local rotations, applied before m
static inline Fr rotY(Fr m,float a){float c=cosf(a),s=sinf(a);V3 r=m.r,f=m.f;m.r=mad(mul(r,c),f,-s);m.f=mad(mul(f,c),r,s);return m;}
static inline Fr rotX(Fr m,float a){float c=cosf(a),s=sinf(a);V3 u=m.u,f=m.f;m.f=mad(mul(f,c),u,s);m.u=mad(mul(u,c),f,-s);return m;}   // + tips the nose up
static inline Fr rotZ(Fr m,float a){float c=cosf(a),s=sinf(a);V3 r=m.r,u=m.u;m.r=mad(mul(r,c),u,s);m.u=mad(mul(u,c),r,-s);return m;}
static inline Fr mov(Fr m,float x,float y,float z){m.p=fpt(&m,x,y,z);return m;}
static inline Fr yawf(V3 p,float yaw){return rotY(fid(p),yaw);}

extern uint32_t g_seed;
static inline uint32_t rnd(void){g_seed^=g_seed<<13;g_seed^=g_seed>>17;g_seed^=g_seed<<5;return g_seed;}
static inline float frnd(void){return (rnd()&0xFFFFFF)/16777216.f;}
static inline float srnd(void){return frnd()*2-1;}
static inline int irnd(int n){return n>0?(int)(rnd()%(uint32_t)n):0;}

static inline col cmul(col c,float s){int r=(c&255)*s,g=((c>>8)&255)*s,b=((c>>16)&255)*s;return RGBA(MIN(r,255),MIN(g,255),MIN(b,255),c>>24);}
static inline col calpha(col c,float a){return (c&0xFFFFFF)|((uint32_t)(clampf(a,0,1)*255)<<24);}
static inline col cmix(col a,col b,float t){t=clampf(t,0,1);int r=(a&255)+((int)(b&255)-(int)(a&255))*t,g=((a>>8)&255)+((int)((b>>8)&255)-(int)((a>>8)&255))*t,l=((a>>16)&255)+((int)((b>>16)&255)-(int)((a>>16)&255))*t,A=(a>>24)+((int)(b>>24)-(int)(a>>24))*t;return RGBA(r,g,l,A);}
