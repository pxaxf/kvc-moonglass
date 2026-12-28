#include "model.h"
#include "plat.h"
Model g_md[MD_COUNT],g_mdlo[MD_COUNT]; MCmd g_mc[MAXMC]; int g_nmc; Fr g_bn[MAXBN]; int g_nbn; uint32_t g_matd[256*128],g_mats[256*128]; bool g_matnew; col g_tint=WHITE;
int lz4_unpack_file(const char*name,uint8_t**out);                               // from tex.h users
static const char*const mname[MD_COUNT]={"kai","crashout","latency","gutterline","ceo","algorithm","npc","car0","car1","car2","car3","car4","car5","van","taxi","truck","bike","coin","moai","vend","shard"};
void model_load(void){ if(g_md[0].nv)return;
	uint8_t*d=0; int n=lz4_unpack_file("models.bin",&d); if(n<=0)return; int cnt=*(int*)d,o=4;       // models follow each other: near version, then the far one
	for(int i=0;i<cnt;i++){ int id=0; while(id<MD_COUNT&&strncmp(mname[id],(char*)d+o,16))id++; static Model none; Model*m=id>=MD_COUNT?&none:i&1?&g_mdlo[id]:&g_md[id]; memcpy(m->name,d+o,16); int*h=(int*)(d+o+16); m->nv=h[0];m->ni=h[1];m->ng=h[2];m->nj=h[3]; o+=32; m->J=(float*)(d+o); o+=m->nj*4; m->g=(MGroup*)(d+o); o+=m->ng*12; m->v=(MV*)(d+o); o+=m->nv*24; m->idx=(uint16_t*)(d+o); o+=(m->ni*2+3)&~3; }
	plat_flush(d,n); }
void models_reset(void){ g_nmc=g_nbn=0; }
void draw_model(const Model*m,const Fr*b,int nb,unsigned hide,float flash,float spec){
	if(!m->nv||g_nbn+nb>MAXBN)return; int b0=g_nbn; memcpy(g_bn+b0,b,nb*sizeof(Fr)); g_nbn+=nb; MCmd*l=0;
	for(int i=0;i<m->ng;i++){ const MGroup*g=&m->g[i]; if(g->id>0&&hide>>g->id&1)continue; if(l&&l->idx+l->n==m->idx+g->first){ l->n+=g->count; continue; } if(g_nmc>=MAXMC)return; l=&g_mc[g_nmc++]; *l=(MCmd){m->v,m->idx+g->first,g->count,b0,nb,flash,spec,g_tint}; } }
Fr bind_fix(Fr m,V3 b){ m.p=mad(mad(mad(m.p,m.r,-b.x),m.u,-b.y),m.f,-b.z); return m; }
// ---------------------------------------------------------------- material spheres
static V3 c3(col c){ return v3((c&255)/255.f,((c>>8)&255)/255.f,((c>>16)&255)/255.f); }
static V3 env(V3 r,V3 a,V3 b,V3 sky,float sharp){                                 // a night street mirrored in paint: dark road, neon band on the horizon, lamp strips above
	float h=r.y; V3 o; float side=.5f+.5f*r.x; V3 neon=mix3(a,b,smooth(side*1.4f-.2f)); float band=expf(-(h-.02f)*(h-.02f)*(h>0?26:70)*sharp);
	o=h<0?mul(sky,.10f):mix3(mul(neon,.30f),mul(sky,.42f),smooth(h*2)); o=mad(o,neon,band*1.05f);
	float s1=smooth((fabsf(r.x+.18f)<.16f?1:0)*1.f),v=h>.50f&&h<.86f?1:0; float soft=clampf((.17f-fabsf(r.x+.2f))*12,0,1)*clampf((h-.42f)*9,0,1)*clampf((.93f-h)*9,0,1); (void)s1;(void)v; o=add(o,mul(v3(1,.97f,.95f),soft*.95f));
	float s2=clampf((.05f-fabsf(r.x-.42f))*30,0,1)*clampf((h-.30f)*9,0,1)*clampf((.8f-h)*9,0,1); o=mad(o,b,s2*.8f); return o; }
static uint32_t pk(V3 c){ return RGBA((int)(clampf(c.x,0,1)*255),(int)(clampf(c.y,0,1)*255),(int)(clampf(c.z,0,1)*255),255); }
void mat_build(col n1,col n2,col amb,col sky){
	static col last[4]; if(last[0]==n1&&last[1]==n2&&last[2]==amb&&last[3]==sky)return; last[0]=n1;last[1]=n2;last[2]=amb;last[3]=sky;
	V3 a=c3(n1),b=c3(n2),am=c3(amb),sk=add(c3(sky),v3(.12f,.10f,.2f)),W=v3(1,1,1); V3 key=norm(v3(-.35f,.75f,.62f)),lp=norm(v3(-.92f,.12f,-.10f)),lc=norm(v3(.92f,.05f,-.05f));
	for(int y=0;y<128;y++)for(int x=0;x<256;x++){ int m=(y>>6)*4+(x>>6); float nx=((x&63)+.5f-32)/30.f,ny=(32-(y&63)-.5f)/30.f,q=nx*nx+ny*ny; if(q>.999f){ float l=sqrtf(.999f/q); nx*=l;ny*=l;q=.999f; } float nz=sqrtf(1-q); V3 n=v3(nx,ny,nz);
		float k=MAX(0,dot(n,key)),hem=.5f+.5f*ny,rp=MAX(0,dot(n,lp)),rc=MAX(0,dot(n,lc)),fr=powf(1-nz,3); V3 r=v3(2*nz*nx,2*nz*ny,2*nz*nz-1); V3 base=add(mul(am,.46f+.72f*hem),mul(W,.70f*k)); V3 side=add(mul(a,rp),mul(b,rc)); V3 D,S=v3(0,0,0);
		switch(m){
		case 0: D=add(mul(base,.92f),mul(side,.55f)); S=add(mul(env(r,a,b,sk,1),.22f+.75f*fr),mul(add(mul(a,rp),mul(b,rc)),.45f*fr)); { float sp=powf(MAX(0,dot(r,key)),42); S=add(S,mul(W,sp*.75f)); } break;                              // gloss paint
		case 1: D=add(mul(env(r,a,b,sk,.5f),1.05f),add(mul(am,.28f+.30f*hem),mul(side,.35f))); D=add(D,mul(W,.35f*powf(k,3))); S=add(mul(env(r,a,b,sk,1),.10f+.35f*fr),mul(W,.55f*powf(MAX(0,dot(r,key)),24))); break; // metal
		case 2: D=add(mul(base,1.08f),mul(side,.80f)); S=mul(add(mul(a,rp),mul(b,rc)),.10f+.62f*fr); break;                                                                              // cloth
		case 3: { float w=clampf((dot(n,key)+.45f)/1.45f,0,1); D=add(add(mul(v3(.55f,.42f,.46f),.72f),mul(v3(.62f,.60f,.58f),smooth(w))),mul(side,.30f)); S=mul(add(mul(a,rp),mul(b,rc)),.35f*fr); } break;            // skin
		case 4: D=add(mul(am,.25f),mul(side,.2f)); S=add(mul(env(r,a,b,sk,1.4f),.42f+.75f*fr),mul(W,.9f*powf(MAX(0,dot(r,key)),90))); break;                                                    // glass
		case 5: D=W; break;                                                                                                                                                       // light
		case 6: D=add(mul(base,.95f),mul(side,.60f)); S=mul(add(mul(a,rp),mul(b,rc)),.12f+.55f*fr); break;                                                                                  // rubber
		default: { float bd=expf(-(ny-.30f-.10f*nx*nx)*(ny-.30f-.10f*nx*nx)*60); D=add(mul(base,.95f),mul(side,.60f)); S=add(mul(W,.38f*bd),mul(add(mul(a,rp),mul(b,rc)),.45f*fr)); } }                         // hair
		g_matd[y*256+x]=pk(D); g_mats[y*256+x]=pk(S); }
	g_matnew=true; }
// ---------------------------------------------------------------- cutting: every piece is a loose list of triangles in its own space
Piece g_pc[NPIECE]; int g_npc; static MV*pool; static int pp; 
#define POOL 78000
bool pieces_reset(void){ if(!pool)pool=plat_alloc(POOL*sizeof(MV)); g_npc=0; pp=0; return pool!=0; }
static bool gap(int a,int nv,int*next){ if(a+nv>POOL)return false; for(int i=0;i<g_npc;i++)if(g_pc[i].count&&g_pc[i].first<a+nv&&g_pc[i].first+g_pc[i].count>a){ *next=g_pc[i].first+g_pc[i].count; return false; } return true; }
static MV*room(int nv,int*first){                                                            // free space first, then close the gaps, and only then drop the oldest pieces
	if(!pool)pieces_reset(); if(nv>POOL)return 0;
	for(int pass=0;pass<2;pass++)for(int a=pass?0:pp,guard=0;guard<=NPIECE;guard++){ int nx=POOL; if(gap(a,nv,&nx)){ pp=a+nv; *first=a; return pool+a; } if(nx>=POOL)break; a=nx; }
	for(;;){ int end=0,ord[NPIECE],n=0; for(int i=0;i<g_npc;i++)if(g_pc[i].count){ int k=n++; for(;k>0&&g_pc[ord[k-1]].first>g_pc[i].first;k--)ord[k]=ord[k-1]; ord[k]=i; }
		for(int i=0;i<n;i++){ Piece*p=&g_pc[ord[i]]; if(p->first!=end){ memmove(pool+end,pool+p->first,p->count*sizeof(MV)); p->first=end; } end+=p->count; } plat_flush(pool,end*sizeof(MV));
		if(end+nv<=POOL){ pp=end+nv; *first=end; return pool+end; } int w=-1; float l=1e9f; for(int i=0;i<g_npc;i++)if(g_pc[i].count&&g_pc[i].life<l){ l=g_pc[i].life; w=i; } if(w<0)return 0; g_pc[w].count=0; g_pc[w].life=0; } }
static void settle(Piece*p){ V3 lo=v3(1e9f,1e9f,1e9f),hi=v3(-1e9f,-1e9f,-1e9f); MV*v=pool+p->first; for(int i=0;i<p->count;i++){ lo.x=MIN(lo.x,v[i].x);lo.y=MIN(lo.y,v[i].y);lo.z=MIN(lo.z,v[i].z);hi.x=MAX(hi.x,v[i].x);hi.y=MAX(hi.y,v[i].y);hi.z=MAX(hi.z,v[i].z); } p->mid=mul(add(lo,hi),.5f); p->size=len(sub(hi,lo)); }
static int crumb(int a,int b){ int w=-1; float m=1e9f; for(int i=0;i<g_npc;i++){ if(i==a||i==b||(g_pc[i].still&&g_pc[i].count))continue; float z=g_pc[i].count?g_pc[i].size:0; if(z<m){m=z;w=i;} } return w; }       // smallest loose piece
Piece*piece_from_model(const Model*m,const Fr*b,unsigned hide){
	int n=0; for(int i=0;i<m->ng;i++)if(!(m->g[i].id>0&&hide>>m->g[i].id&1))n+=m->g[i].count; int first; MV*o=room(n,&first); if(!o)return 0; if(g_npc>=NPIECE){ int w=crumb(-1,-1); if(w<0)return 0; g_pc[w]=g_pc[--g_npc]; } MV*s=o;
	static MV sk[9000]; int nv=MIN(m->nv,9000); for(int i=0;i<nv;i++){ const MV*v=&m->v[i]; float w=v->w/255.f; const Fr*A=&b[v->b0],*B=&b[v->b1]; V3 p=fpt(A,v->x,v->y,v->z),nn=add(add(mul(A->r,v->nx),mul(A->u,v->ny)),mul(A->f,v->nz)); if(v->w){ p=mix3(p,fpt(B,v->x,v->y,v->z),w); nn=mix3(nn,add(add(mul(B->r,v->nx),mul(B->u,v->ny)),mul(B->f,v->nz)),w); } nn=mul(norm(nn),127); sk[i]=*v; sk[i].x=p.x;sk[i].y=p.y;sk[i].z=p.z;sk[i].nx=nn.x;sk[i].ny=nn.y;sk[i].nz=nn.z;sk[i].b0=sk[i].b1=sk[i].w=0; }
	for(int i=0;i<m->ng;i++)if(!(m->g[i].id>0&&hide>>m->g[i].id&1))for(int k=0;k<m->g[i].count;k++)*s++=sk[m->idx[m->g[i].first+k]];
	Piece*p=&g_pc[g_npc++]; memset(p,0,sizeof*p); p->first=first; p->count=n; p->m=fid(v3(0,0,0)); p->life=6; settle(p); plat_flush(o,n*sizeof(MV)); return p; }
static MV lerpv(const MV*a,const MV*b,float t){ MV o=*a; o.x+=(b->x-a->x)*t;o.y+=(b->y-a->y)*t;o.z+=(b->z-a->z)*t; o.nx=a->nx+(b->nx-a->nx)*t;o.ny=a->ny+(b->ny-a->ny)*t;o.nz=a->nz+(b->nz-a->nz)*t; o.r=a->r+((int)b->r-a->r)*t;o.g=a->g+((int)b->g-a->g)*t;o.b=a->b+((int)b->b-a->b)*t; return o; }
static bool cut1(int pi,V3 n,float d,float push){
	Piece P=g_pc[pi]; V3 nl=v3(dot(n,P.m.r),dot(n,P.m.u),dot(n,P.m.f)); float dl=d-dot(n,P.m.p);                          // the plane in the piece's own space
	const MV*v=pool+P.first; int na=0,nb=0,x=0; for(int i=0;i<P.count;i+=3){ int s=0; for(int k=0;k<3;k++)s+=nl.x*v[i+k].x+nl.y*v[i+k].y+nl.z*v[i+k].z>dl; if(s==3)na++; else if(!s)nb++; else x++; } if(!na&&!x)return false; if(!nb&&!x)return false; if(x<3)return false;
	static MV*A,*B; if(!A){A=malloc(30000*sizeof(MV));B=malloc(30000*sizeof(MV));} if(P.count>28000)return false; int ca=0,cb=0;
	static V3 sum[256]; static int cnt[256]; static struct{V3 a,b;uint8_t s;} sg[3000]; int ns=0; memset(sum,0,sizeof sum); memset(cnt,0,sizeof cnt);
	for(int i=0;i<P.count;i+=3){ const MV*t=v+i; float e[3]; int s=0; for(int k=0;k<3;k++){ e[k]=nl.x*t[k].x+nl.y*t[k].y+nl.z*t[k].z-dl; s+=e[k]>0; } if(s==3||s==0){ if(s&&ca<29990){ memcpy(A+ca,t,72);ca+=3; } else if(!s&&cb<29990){ memcpy(B+cb,t,72);cb+=3; } continue; }
		int o=0; for(int k=0;k<3;k++)if((e[k]>0)==(s==1))o=k; const MV*p=t+o,*q=t+(o+1)%3,*r=t+(o+2)%3; float eo=e[o],eq=e[(o+1)%3],er=e[(o+2)%3]; MV m1=lerpv(p,q,eo/(eo-eq)),m2=lerpv(p,r,eo/(eo-er)); MV*X=s==1?A:B,*Y=s==1?B:A; int*cx=s==1?&ca:&cb,*cy=s==1?&cb:&ca; if(*cx>29980||*cy>29980)continue; X[(*cx)++]=*p;X[(*cx)++]=m1;X[(*cx)++]=m2; Y[(*cy)++]=m1;Y[(*cy)++]=*q;Y[(*cy)++]=*r; Y[(*cy)++]=m1;Y[(*cy)++]=*r;Y[(*cy)++]=m2;
		if(ns<3000){ sg[ns].a=v3(m1.x,m1.y,m1.z);sg[ns].b=v3(m2.x,m2.y,m2.z);sg[ns].s=t->shell; sum[t->shell]=add(sum[t->shell],add(sg[ns].a,sg[ns].b)); cnt[t->shell]+=2; ns++; } }
	V3 cn=mul(nl,127); for(int i=0;i<ns;i++){ int s=sg[i].s; V3 c=mul(sum[s],1.f/cnt[s]); if(len(sub(sg[i].a,sg[i].b))<1e-5f)continue; for(int side=0;side<2;side++){ MV*X=side?A:B; int*cx=side?&ca:&cb; if(*cx>29990)continue; float g=side?-1:1; V3 q[3]={c,sg[i].a,sg[i].b}; for(int k=0;k<3;k++){ MV m={q[k].x,q[k].y,q[k].z,cn.x*g,cn.y*g,cn.z*g,5,255,k?120:215,k?30:120,255,0,0,0,s}; X[(*cx)++]=m; } } }      // molten cut faces, a fan per shell
	if(ca<9||cb<9)return false; int f1,f2; g_pc[pi].count=0; MV*o=room(ca+cb,&f1); if(!o)return false; for(pi=0;pi<g_npc;pi++)if(g_pc[pi].count==0)break; if(pi>=g_npc){ if(g_npc>=NPIECE)return false; pi=g_npc++; } memcpy(o,A,ca*sizeof(MV)); memcpy(o+ca,B,cb*sizeof(MV)); f2=f1+ca; plat_flush(o,(ca+cb)*sizeof(MV)); int pj; if(g_npc<NPIECE)pj=g_npc++; else { pj=crumb(pi,-1); if(pj<0||g_pc[pj].size>P.size){ P.count=0; g_pc[pi].count=0; if(ca>cb){ g_pc[pi]=P; g_pc[pi].first=f1; g_pc[pi].count=ca; } else { g_pc[pi]=P; g_pc[pi].first=f2; g_pc[pi].count=cb; } settle(&g_pc[pi]); return true; } }
	Piece a=P,b=P; a.first=f1;a.count=ca;b.first=f2;b.count=cb; settle(&a); settle(&b); V3 bv=P.still?v3(0,0,0):P.vel; a.vel=add(bv,add(mul(n,push*(.5f+frnd()*.5f)),v3(0,.35f+frnd()*.6f,0))); b.vel=add(bv,add(mul(n,-push*(.5f+frnd()*.5f)),v3(0,.2f,0))); a.rot=mul(v3(srnd(),srnd(),srnd()),1.3f); b.rot=mul(v3(srnd(),srnd(),srnd()),1.3f); a.life=b.life=5+frnd()*2; a.still=b.still=false; g_pc[pi]=a; g_pc[pj]=b; return true; }
int pieces_cut(V3 n,float d,float push){ int h=0,N=g_npc; static uint8_t done[NPIECE]; memset(done,0,sizeof done); int q[NPIECE],k=0; for(int i=0;i<N;i++){ Piece*p=&g_pc[i]; if(p->life<=0||p->size<(g_npc>NPIECE-14?.45f:.12f))continue; V3 c=fpt(&p->m,p->mid.x,p->mid.y,p->mid.z); if(fabsf(dot(n,c)-d)<p->size*.55f)q[k++]=p->first; } for(int i=0;i<k;i++)for(int j=0;j<g_npc;j++)if(g_pc[j].count&&g_pc[j].first==q[i]){ h+=cut1(j,n,d,push); break; } for(int i=0;i<g_npc;i++)if(!g_pc[i].count){ g_pc[i]=g_pc[--g_npc]; i--; } return h; }
void pieces_step(float dt){ if(dt<=0)return; for(int i=0;i<g_npc;i++){ Piece*p=&g_pc[i]; if(p->still)continue; p->life-=dt; if(p->life<=0||!p->count){ g_pc[i]=g_pc[--g_npc]; i--; continue; } p->vel.y-=10.5f*dt; V3 c=add(fpt(&p->m,p->mid.x,p->mid.y,p->mid.z),mul(p->vel,dt)); V3 w=mul(p->rot,dt); V3*ax[3]={&p->m.r,&p->m.u,&p->m.f}; for(int k=0;k<3;k++){ float l=len(*ax[k]); *ax[k]=mul(norm(add(*ax[k],cross(w,*ax[k]))),l); } p->m.p=v3(0,0,0); V3 o=fpt(&p->m,p->mid.x,p->mid.y,p->mid.z); 
		float low=1e9f; const MV*v=pool+p->first; int st=MAX(3,p->count/90); for(int k=0;k<p->count;k+=st){ float y=p->m.r.y*v[k].x+p->m.u.y*v[k].y+p->m.f.y*v[k].z; low=MIN(low,y); } float g=c.y-o.y+low; if(g<.02f){ c.y-=g-.02f; if(p->vel.y<0)p->vel.y*=-.24f; float f=1-MIN(1,6*dt); p->vel.x*=f;p->vel.z*=f; p->rot=mul(p->rot,1-MIN(1,5*dt)); } p->m.p=sub(c,o); } }
void pieces_draw(void){ for(int i=0;i<g_npc;i++){ Piece*p=&g_pc[i]; if(!p->count)continue; V3 c=fpt(&p->m,p->mid.x,p->mid.y,p->mid.z); if(!cam_sees(c,p->size))continue; if(p->still&&p->life>50){ V3 q=sub(c,g_cam.eye); float z=dot(q,g_cam.f); if(z<5.2f&&z>-1&&fabsf(dot(q,g_cam.r))<2.4f)continue; } Fr m=p->m; if(p->life<.5f&&!p->still){ float k=p->life*2; V3 o=c; m.r=mul(m.r,k);m.u=mul(m.u,k);m.f=mul(m.f,k); m.p=v3(0,0,0); m.p=sub(o,fpt(&m,p->mid.x,p->mid.y,p->mid.z)); } if(g_nmc>=MAXMC||g_nbn>=MAXBN)return; g_bn[g_nbn]=m; g_mc[g_nmc++]=(MCmd){pool+p->first,0,p->count,g_nbn++,1,0,1,WHITE}; } }
