// Smooth, jointed models: loaded from romfs/models.bin, lit with material spheres, cut into real pieces.
#pragma once
#include "gfx.h"
typedef struct { float x,y,z; int8_t nx,ny,nz,mat; uint8_t r,g,b,a; uint8_t b0,b1,w,shell; } MV;          // 24 bytes
typedef struct { int first,count,id; } MGroup;                                                          // indices
typedef struct { char name[16]; int nv,ni,ng,nj; const float *J; const MGroup *g; const MV *v; const uint16_t *idx; } Model;
typedef struct { const MV *v; const uint16_t *idx; int n; short bone0,nb; float flash,spec; col tint; int nv; } MCmd;      // idx 0: plain triangles
enum { MD_KAI, MD_CRASH, MD_LATENCY, MD_DJ, MD_CEO, MD_ALGO, MD_NPC, MD_CAR0, MD_CAR1, MD_CAR2, MD_CAR3, MD_CAR4, MD_CAR5, MD_VAN, MD_TAXI, MD_TRUCK, MD_BIKE, MD_COIN, MD_MOAI, MD_VEND, MD_SHARD, MD_COUNT };
extern Model g_md[MD_COUNT], g_mdlo[MD_COUNT], g_mdcut[MD_COUNT];                                         // near, far, closed for cutting
#define NBONE 24
#define MAXMC 220
#define MAXBN 900
extern MCmd g_mc[MAXMC]; extern int g_nmc; extern Fr g_bn[MAXBN]; extern int g_nbn;
extern col g_tint;                                                                                      // multiplies the next models
void model_load(void);
void models_reset(void);
void draw_model(const Model *m, const Fr *bones, int nb, unsigned hide, float flash, float spec);         // bones are ready matrices; hide: bit per group id
// material spheres, 256x128 each: how much light a surface facing that way gets (diff) and what it mirrors (spec)
extern uint32_t g_matd[256*128], g_mats[256*128]; extern bool g_matnew;
void mat_build(col n1,col n2,col amb,col sky);
// skeletons
enum { BN_HIP,BN_ABD,BN_CHEST,BN_HEAD,BN_RPAD,BN_RUP,BN_RFORE,BN_RHAND,BN_RWEP,BN_LPAD,BN_LUP,BN_LFORE,BN_LHAND,BN_LWEP,BN_RTH,BN_RSH,BN_RFT,BN_LTH,BN_LSH,BN_LFT,BN_C0,BN_C1,BN_C2,BN_C3 };
enum { J_HIPY,J_HIPX,J_THIGH,J_SHIN,J_WAIST,J_NECK,J_HEAD,J_SHX,J_SHY,J_UPPER,J_FORE,J_SCALE,J_CHEAD,J_CY,J_CZ,J_CLEN,J_WB0,J_WB1,J_FACEY,J_FACEZ,J_FACEW,J_FACEH,J_FACEC,J_N };
Fr bind_fix(Fr m, V3 bind);                                                                               // frame -> matrix for vertices given in bind space
// real cutting
typedef struct { int first,count; Fr m; V3 mid,vel,rot; float life,size; bool still; const Model *src; Fr base; } Piece;                 // src: still whole, drawn from this model
#define NPIECE 56
extern Piece g_pc[NPIECE]; extern int g_npc;
bool pieces_reset(void);
Piece *piece_from_model(const Model *m, const Fr *bones, unsigned hide);                                  // freezes a posed model into something that can be cut
int  pieces_cut(V3 n, float d, float push);                                                               // plane dot(n,x)=d, returns how many were hit
void pieces_step(float dt); void pieces_draw(void);
