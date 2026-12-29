#include "gfx.h"
#include "font_data.h"
#include "meme_names.h"

const int g_cap[B_N] = { 96, 6500, 1200, 4200, 2600, 3200 };
Bucket g_b[B_N]; Cam g_cam; float g_2dz; uint32_t g_seed = 0x1337BEEF; Lights g_light;
static Vtx dummy[4*64];
const UV UV_SOLID = { 1022/1024.f, 1022/1024.f, 1023/1024.f, 1023/1024.f };
UV city_uv(float x,float y,float w,float h){ UV r={(x+.5f)/1024,(y+.5f)/1024,(x+w-.5f)/1024,(y+h-.5f)/1024}; return r; }
UV meme_uv(int i,int*tex){ int t=0; i%=MEMES; while(t<SHEETS-1&&i>=meme_first[t+1])t++; i-=meme_first[t]; *tex=TEX_MEME+t; return city_uv((i&7)*128,(i>>3)*128,128,128); }
float g_day[4]={0,0,0,1};
UV cast_uv(int w,int m,int*tex){ int k=w*9+m; *tex=TEX_CAST+k/30; k%=30; return city_uv(k%6*170,k/6*204,170,204); }
UV fx_uv(int i){ float x=(i&3)*.25f,y=(i>>2)*.25f; UV r={x+.004f,y+.004f,x+.246f,y+.246f}; return r; }

void gfx_reset(void){ for(int i=0;i<B_N;i++){ g_b[i].n=0; g_b[i].nc=0; } g_2dz=0; }
Vtx *quads(int bi,int tex,int n){
	Bucket *b=&g_b[bi];
	if(b->n+n>b->cap) return dummy;
	Cmd *c=b->nc?&b->cmd[b->nc-1]:0;
	if(!c||c->mesh||c->tex!=tex){ if(b->nc>=LEN(b->cmd)) return dummy; c=&b->cmd[b->nc++]; c->mesh=0; c->tex=tex; c->first=b->n; c->count=0; }
	Vtx *v=b->v+b->n*4; b->n+=n; c->count+=n; return v;
}
void draw_mesh(int bi,const Mesh*m){ Bucket*b=&g_b[bi]; if(!m->quads||b->nc>=LEN(b->cmd))return; Cmd*c=&b->cmd[b->nc++]; c->mesh=m; c->tex=m->tex; c->first=0; c->count=m->quads; }

void cam_look(V3 eye,V3 at,float fov,float conv,float roll){
	Cam*c=&g_cam; c->eye=eye; c->f=norm(sub(at,eye)); c->r=norm(cross(v3(0,1,0),c->f)); c->u=cross(c->f,c->r);
	if(roll){ float co=cosf(roll),s=sinf(roll); V3 r=c->r,u=c->u; c->r=mad(mul(r,co),u,s); c->u=mad(mul(u,co),r,-s); }
	c->fy=1.f/tanf(fov*PI/360); c->conv=conv; c->near=.35f; c->far=900;
}
void eye_matrix(const Cam*c,float eye,float m[4][4]){
	float fx=c->fy/(400.f/240.f), o=eye*c->conv*.036f, n=c->near, f=c->far;       // o: half eye distance
	for(int i=0;i<4;i++){
		float r,u,w; if(i<3){ r=(&c->r.x)[i];u=(&c->u.x)[i];w=(&c->f.x)[i]; } else { r=-dot(c->r,c->eye);u=-dot(c->u,c->eye);w=-dot(c->f,c->eye); }
		m[0][i]=fx*(r+o/c->conv*w); if(i==3) m[0][i]-=fx*o;
		m[1][i]=c->fy*u;
		m[2][i]=n/(f-n)*w; if(i==3) m[2][i]-=f*n/(f-n);
		m[3][i]=w;
	}
}
bool cam_sees(V3 p,float rad){
	V3 d=sub(p,g_cam.eye); float z=dot(d,g_cam.f); if(z<-rad||z>g_cam.fog1+rad) return false;
	float t=1.f/(g_cam.fy*.6f); return fabsf(dot(d,g_cam.r))<z*t+rad*1.6f;
}

void quad3c(int b,int tex,V3 p0,V3 p1,V3 p2,V3 p3,UV t,col a,col bb,col c,col d){
	Vtx*v=quads(b,tex,1);
	v[0]=(Vtx){p0.x,p0.y,p0.z,t.u0,t.v0,a}; v[1]=(Vtx){p1.x,p1.y,p1.z,t.u1,t.v0,bb};
	v[2]=(Vtx){p2.x,p2.y,p2.z,t.u1,t.v1,c}; v[3]=(Vtx){p3.x,p3.y,p3.z,t.u0,t.v1,d};
}
void quad3(int b,int tex,V3 p0,V3 p1,V3 p2,V3 p3,UV t,col k){ quad3c(b,tex,p0,p1,p2,p3,t,k,k,k,k); }
void sprite2(int b,V3 p,float w,float h,float rot,int tex,UV uv,col k){
	V3 r=g_cam.r,u=g_cam.u; if(rot){ float c=cosf(rot),s=sinf(rot); V3 a=mad(mul(r,c),u,s); u=mad(mul(u,c),r,-s); r=a; }
	r=mul(r,w); u=mul(u,h);
	quad3(b,tex,add(sub(p,r),u),add(add(p,r),u),sub(add(p,r),u),sub(sub(p,r),u),uv,k);
}
void sprite(V3 p,float s,int fx,col k){ sprite2(B_ADD,p,s,s,0,TEX_FX,fx_uv(fx),k); }
void beam(V3 a,V3 b,float w,col ka,col kb){
	V3 s=mul(norm(cross(sub(b,a),sub(a,g_cam.eye))),w); UV t=fx_uv(FX_STREAK);
	quad3c(B_ADD,TEX_FX,sub(a,s),add(a,s),add(b,s),sub(b,s),t,ka,ka,kb,kb);
}

col shade(V3 n,col base,float glow){
	const Lights*l=&g_light; float a=MAX(0,dot(n,l->d1)),b=MAX(0,dot(n,l->d2)),t=.5f+.5f*n.y; float o[3];
	for(int i=0;i<3;i++){ int s=i*8; float bc=((base>>s)&255)/255.f, L=((l->amb>>s)&255)*(.45f+.75f*t)+((l->c1>>s)&255)*a+((l->c2>>s)&255)*b; o[i]=MIN(255,bc*L*(1-glow)+bc*255*glow); }
	return RGBA(o[0],o[1],o[2],255);
}
void boxuv(const Fr*m,V3 h,float tx,float tz,col k,float glow,int tex,UV fr){
	V3 c[8]; for(int i=0;i<8;i++){ float sx=i&1?1:-1,sy=i&2?1:-1,sz=i&4?1:-1; if(sy>0){sx*=tx;sz*=tz;} c[i]=fpt(m,sx*h.x,sy*h.y,sz*h.z); }
	static const u8_ F[6][4]={{7,6,4,5},{2,3,1,0},{3,7,5,1},{6,2,0,4},{6,7,3,2},{0,1,5,4}};   // +z -z +x -x +y -y
	V3 N[6]={m->f,mul(m->f,-1),m->r,mul(m->r,-1),m->u,mul(m->u,-1)};
	Vtx*v=quads(B_OPQ,tex,6);
	for(int f=0;f<6;f++){ V3 n=N[f]; float ta=(f<2?h.z*(1-tz):f<4?h.x*(1-tx):0)/(2*h.y+1e-4f); if(ta) n=norm(mad(n,m->u,ta));
		col q=shade(n,k,glow); UV t=f==0?fr:UV_SOLID; col q2=f<4?cmul(q,.62f):q;       // darker towards the bottom
		const u8_*F4=F[f]; float uu[4]={t.u0,t.u1,t.u1,t.u0},vv[4]={t.v0,t.v0,t.v1,t.v1};
		for(int i=0;i<4;i++){ V3 p=c[F4[i]]; *v++=(Vtx){p.x,p.y,p.z,uu[i],vv[i],i<2?q:(glow>.9f?q:q2)}; } }
}
void box(const Fr*m,V3 h,float tx,float tz,col k,float glow){ boxuv(m,h,tx,tz,k,glow,g_b[B_OPQ].nc&&!g_b[B_OPQ].cmd[g_b[B_OPQ].nc-1].mesh?g_b[B_OPQ].cmd[g_b[B_OPQ].nc-1].tex:TEX_CITY,UV_SOLID); }

// ---- 2D
static int uitex(int s){ Bucket*b=&g_b[s]; return b->nc?b->cmd[b->nc-1].tex:TEX_UI; }
static void q2(int s,int tex,float x0,float y0,float x1,float y1,float x2,float y2,float x3,float y3,UV t,col a,col b,col c,col d){
	quad3c(s,tex,v3(x0,y0,g_2dz),v3(x1,y1,g_2dz),v3(x2,y2,g_2dz),v3(x3,y3,g_2dz),t,a,b,c,d); }
void rectg(int s,float x,float y,float w,float h,col a,col b){ q2(s,uitex(s),x,y,x+w,y,x+w,y+h,x,y+h,UV_SOLID,a,a,b,b); }
void rect(int s,float x,float y,float w,float h,col k){ rectg(s,x,y,w,h,k,k); }
void rectlr(int s,float x,float y,float w,float h,col a,col b){ q2(s,uitex(s),x,y,x+w,y,x+w,y+h,x,y+h,UV_SOLID,a,b,b,a); }
void slant(int s,float x,float y,float w,float h,float k,col a,col b){ q2(s,uitex(s),x+k,y,x+w+k,y,x+w,y+h,x,y+h,UV_SOLID,a,b,b,a); }
void img(int s,int tex,float x,float y,float w,float h,UV t,col k){ q2(s,tex,x,y,x+w,y,x+w,y+h,x,y+h,t,k,k,k,k); }
void meme(int s,int id,float x,float y,float w,float h,col k){ int t; UV u=meme_uv(id,&t); img(s,t,x,y,w,h,u,k); }
void imgrot(int s,int tex,float cx,float cy,float w,float h,float a,UV t,col k){
	float c=cosf(a),n=sinf(a); w*=.5f;h*=.5f;
#define R(X,Y) cx+(X)*c-(Y)*n,cy+(X)*n+(Y)*c
	q2(s,tex,R(-w,-h),R(w,-h),R(w,h),R(-w,h),t,k,k,k,k);
}
void line2(int s,float x0,float y0,float x1,float y1,float w,col k){ float dx=x1-x0,dy=y1-y0,l=sqrtf(dx*dx+dy*dy); if(l<.01f)return; dx*=w*.5f/l;dy*=w*.5f/l;
	q2(s,uitex(s),x0+dy,y0-dx,x1+dy,y1-dx,x1-dy,y1+dx,x0-dy,y0+dx,UV_SOLID,k,k,k,k); }
void frame2(int s,float x,float y,float w,float h,float t,col k){ rect(s,x,y,w,t,k);rect(s,x,y+h-t,w,t,k);rect(s,x,y+t,t,h-2*t,k);rect(s,x+w-t,y+t,t,h-2*t,k); }
float fontlh(int f){ return font_lh[f]; }
float textw(int f,float sc,const char*t){ float x=0; for(;*t;t++){ int c=(u8_)*t; if(c<32||c>126)c='?'; x+=font_g[f][c-32].adv; } return x*sc; }
static float txt(int s,int f,float x,float y,float sc,float rot,col k,const char*t){
	float X=0,co=rot?cosf(rot):1,si=rot?sinf(rot):0; int n=strlen(t); if(!n)return 0;
	for(;*t;t++){ int c=(u8_)*t; if(c<32||c>126)c='?'; const Glyph*g=&font_g[f][c-32];
		if(g->w){ float a=(X+g->ox)*sc,b=g->oy*sc,w=g->w*sc,h=g->h*sc; UV u={g->x/1024.f,g->y/1024.f,(g->x+g->w)/1024.f,(g->y+g->h)/1024.f};
			if(rot){
#undef R
#define R(A,B) x+(A)*co-(B)*si,y+(A)*si+(B)*co
				q2(s,TEX_UI,R(a,b),R(a+w,b),R(a+w,b+h),R(a,b+h),u,k,k,k,k);
			} else { float px=x+a,py=y+b; q2(s,TEX_UI,px,py,px+w,py,px+w,py+h,px,py+h,u,k,k,k,k); } }
		X+=g->adv; }
	return X*sc;
}
float text(int s,int f,float x,float y,float sc,col k,const char*t){ return txt(s,f,floorf(x+.5f),floorf(y+.5f),sc,0,k,t); }
void textc(int s,int f,float cx,float y,float sc,col k,const char*t){ text(s,f,cx-textw(f,sc,t)*.5f,y,sc,k,t); }
void textr(int s,int f,float rx,float y,float sc,col k,const char*t){ text(s,f,rx-textw(f,sc,t),y,sc,k,t); }
void textrot(int s,int f,float cx,float cy,float sc,float rot,col k,const char*t){ float w=textw(f,sc,t)*.5f,h=font_lh[f]*sc*.5f,c=cosf(rot),n=sinf(rot); txt(s,f,cx-w*c+h*n,cy-w*n-h*c,sc,rot?rot:1e-5f,k,t); }
int textwrap(int s,int f,float x,float y,float w,float sc,float lh,col k,const char*t,int maxch){
	char ln[160]; int lines=0,done=0; if(maxch<0)maxch=99999;
	while(*t){ int n=0,last=-1; while(t[n]&&t[n]!='\n'&&n<158){ ln[n]=t[n]; ln[n+1]=0; if(t[n]==' ')last=n; if(textw(f,sc,ln)>w&&last>0){ n=last; break; } n++; }
		ln[n]=0; if(s>=0&&done<maxch){ int left=maxch-done; if(left<n)ln[left]=0; text(s,f,x,y+lines*lh,sc,k,ln); }
		done+=n+1; lines++; t+=n; if(*t==' '||*t=='\n')t++; }
	return lines;
}
