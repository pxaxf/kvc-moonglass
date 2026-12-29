#include "track.h"
#include "meme_names.h"
#define S_(a) a,LEN(a)
static const Seg s0[]={{22,0,0,0},{18,60,0,0},{12,0,0,0},{16,-85,0,0},{14,0,0,SEG_OPEN},{14,110,0,0},{16,-70,0,0},{18,0,0,SEG_OPEN},{20,-120,0,0},{12,0,0,0},{16,90,0,0},{16,90,0,0},{20,0,0,SEG_OPEN},{14,-60,0,0},{12,60,0,0},{12,-60,0,0},{24,0,0,0},{20,100,0,0},{12,0,0,0},{18,-100,0,0},{30,0,0,0}};
static const Seg s1[]={{18,0,0,0},{14,-75,0,0},{12,80,0,0},{12,-80,0,0},{16,0,0,0},{16,130,0,0},{10,0,0,0},{16,-60,.02f,0},{16,0,.03f,SEG_BRIDGE},{16,-60,-.03f,0},{14,90,0,0},{12,-90,0,0},{12,90,0,0},{18,0,0,SEG_TUNNEL},{18,-140,0,0},{12,0,0,0},{14,75,0,0},{14,-75,0,0},{16,60,0,0},{14,0,0,0},{18,115,0,0},{12,0,0,0},{16,-90,0,0},{26,0,0,0}};
static const Seg s2[]={{16,0,-.03f,0},{16,70,-.06f,0},{16,-170,-.07f,0},{10,0,-.07f,0},{16,175,-.07f,0},{12,0,-.06f,0},{14,-60,-.06f,0},{14,65,-.06f,0},{16,-175,-.07f,0},{12,0,-.07f,0},{16,170,-.07f,0},{20,0,-.05f,SEG_TUNNEL},{14,-80,-.06f,0},{12,85,-.06f,0},{12,-80,-.06f,0},{14,0,-.07f,0},{16,175,-.07f,0},{12,0,-.06f,0},{16,-170,-.07f,0},{14,60,-.06f,0},{14,-60,-.05f,0},{16,90,-.04f,0},{28,0,-.02f,0}};
static const Seg s3[]={{26,0,0,0},{18,75,.02f,0},{16,0,.02f,0},{20,-130,0,0},{20,0,-.03f,SEG_TUNNEL},{26,100,-.02f,SEG_TUNNEL},{16,0,.03f,0},{16,-90,.03f,SEG_OPEN},{22,0,0,SEG_OPEN},{20,90,0,0},{18,-90,-.02f,0},{26,0,-.03f,0},{20,150,0,0},{16,0,0,SEG_TUNNEL},{18,-140,.02f,0},{20,0,0,SEG_OPEN},{18,60,0,0},{18,-60,0,0},{30,0,0,0}};
static const Seg s4[]={{20,0,0,0},{16,90,.03f,0},{14,-90,.03f,0},{16,0,.04f,0},{18,150,0,0},{14,-70,-.04f,0},{14,70,-.04f,0},{18,0,0,SEG_TUNNEL},{16,-160,0,0},{12,0,.03f,0},{14,85,.03f,0},{12,-85,0,0},{12,85,0,0},{12,-85,-.03f,0},{20,0,-.03f,SEG_TUNNEL},{18,165,0,0},{12,0,0,0},{16,-100,0,0},{16,100,.02f,0},{14,-60,0,0},{36,0,0,0}};
const City g_city[CITIES]={
 {"RUST HARBOR","container docks, 02:14, smells like soup",S_(s0),0,0,8.5f,HEX(0x2a1230),HEX(0x07051a),HEX(0x7a2350),HEX(0xFF7A28),HEX(0x28D8FF),HEX(0x6a6488),HEX(0xFFA050),HEX(0x3090FF),60,300,false,1,122,"CRAB-9000"},
 {"LANTERN DISTRICT","neon rain, 200 noodle shops, 0 parking spots",S_(s1),1,0,7.8f,HEX(0x240a3a),HEX(0x05030f),HEX(0x6a1866),HEX(0xFF2888),HEX(0x28E6FF),HEX(0x6a5a94),HEX(0xFF3C90),HEX(0x20C8FF),50,270,true,2,128,"TWINPING"},
 {"GRANDMA'S PASS","mountain touge, downhill only, no mercy",S_(s2),2,1,7.2f,HEX(0x0c1a34),HEX(0x02040f),HEX(0x1c4a6a),HEX(0xFFC83C),HEX(0x50F0C0),HEX(0x5c6c90),HEX(0xA8C8FF),HEX(0xFF9040),60,280,false,3,126,"NONNA'S EX"},
 {"SKYLINE EXPRESS","corporate airspace, toll: your soul",S_(s3),3,2,10.f,HEX(0x1a1050),HEX(0x04041a),HEX(0x5a30b0),HEX(0xA050FF),HEX(0x30F0FF),HEX(0x6a68a0),HEX(0xB060FF),HEX(0x40E0FF),80,340,false,1,134,"KEVIN (CORPO)"},
 {"THE FEED","you have been scrolling for 9 hours",S_(s4),4,2,8.6f,HEX(0x3a0420),HEX(0x0a0008),HEX(0xb01040),HEX(0xFF2850),HEX(0xFFE040),HEX(0x7a5470),HEX(0xFF3050),HEX(0xFFD040),50,280,false,2,122,"YOUR SHADOW"},
};
Samp *T; int T_n;
typedef struct { V3 p; float s; col c; uint8_t kind; } Lamp;
#define NM (2+SHEETS)
typedef struct { Mesh m[NM]; V3 c; Lamp lamp[14]; int nl; } Chunk;             // m: city, add, meme sheets 1-3
static Chunk ch[76]; static int nch; static Vtx *arena, *ap; static Vtx *tmp[NM]; static int tn[NM];
#define ARENA_Q 35200
#define TMAX 880
#define TMPQ 2400
static const int mt[NM]={TEX_CITY,TEX_FX,TEX_MEME,TEX_MEME2,TEX_MEME3,TEX_MEME4,TEX_MEME5}; static const int tcap[NM]={2400,900,500,500,500,500,500};
static Chunk *C; static const City *cy; static uint32_t sd;
static float R(void){ sd=sd*1664525u+1013904223u; return (sd>>8)/16777216.f; }
static int RI(int n){ return (int)(R()*n); }

static void Q4(int t,V3 a,V3 b,V3 c,V3 d,UV u,col ka,col kb,col kc,col kd){ if(tn[t]>=tcap[t])return; Vtx*v=tmp[t]+4*tn[t]++;
	v[0]=(Vtx){a.x,a.y,a.z,u.u0,u.v0,ka};v[1]=(Vtx){b.x,b.y,b.z,u.u1,u.v0,kb};v[2]=(Vtx){c.x,c.y,c.z,u.u1,u.v1,kc};v[3]=(Vtx){d.x,d.y,d.z,u.u0,u.v1,kd}; }
static void Q(int t,V3 a,V3 b,V3 c,V3 d,UV u,col k){ Q4(t,a,b,c,d,u,k,k,k,k); }
static void Qv(int t,V3 a,V3 b,V3 c,V3 d,UV u,col top,col bot){ Q4(t,a,b,c,d,u,top,top,bot,bot); }
static UV cell(int i){ return city_uv((i&7)*128,(i>>3)*128,128,128); }
static UV vsign(int i){ return city_uv((i&15)*64,384,64,128); }
static UV hsign(int i){ return city_uv((i&7)*128,512+((i>>3)&1)*64,128,64); }
static void lamp(V3 p,float s,col c,int kind){ if(C->nl<14)C->lamp[C->nl++]=(Lamp){p,s,c,kind}; }
static bool clear_of_road(V3 p,float d){ for(int j=0;j<T_n;j+=2){ float dx=p.x-T[j].p.x,dz=p.z-T[j].p.z,dy=p.y-T[j].p.y; if(dx*dx+dz*dz<d*d&&fabsf(dy)<40) return false; } return true; }
bool track_reserve(void){ if(!arena)arena=plat_alloc(ARENA_Q*4*sizeof(Vtx)); return arena!=0; }                                    // early, while the memory is still in one piece
static void flush_chunk(void){ for(int i=0;i<NM;i++){ int n=tn[i]; if(ap+4*n>arena+4*ARENA_Q){ printf("TRACK TOO BIG\n"); n=0; } memcpy(ap,tmp[i],n*4*sizeof(Vtx)); C->m[i]=(Mesh){ap,n,mt[i]}; ap+=4*n; tn[i]=0; } }
static void begin_mesh(void){
	track_reserve(); ap=arena; nch=0;
	for(int i=0;i<NM;i++){ tmp[i]=malloc(tcap[i]*4*sizeof(Vtx)); tn[i]=0; }
}
static void end_mesh(void){ for(int i=0;i<NM;i++){ free(tmp[i]); tmp[i]=0; } plat_flush(arena,(char*)ap-(char*)arena); }

// a rail or pole with a rounded section: n sides between two points, brighter on top
static void rod(V3 a,V3 b,float r,int n,col hi,col lo){ V3 d=norm(sub(b,a)),x=norm(cross(d,fabsf(d.y)>.9f?v3(1,0,0):v3(0,1,0))),y=cross(d,x); for(int i=0;i<n;i++){ float p=i*2*PI/n,q=(i+1)*2*PI/n; V3 u=add(mul(x,cosf(p)*r),mul(y,sinf(p)*r)),v=add(mul(x,cosf(q)*r),mul(y,sinf(q)*r)); col ku=cmix(lo,hi,.5f+.5f*u.y/r),kv=cmix(lo,hi,.5f+.5f*v.y/r); if(fabsf(d.y)>.9f){ ku=cmix(lo,hi,.5f+.5f*cosf(p));kv=cmix(lo,hi,.5f+.5f*cosf(q)); } Q4(0,add(a,u),add(a,v),add(b,v),add(b,u),UV_SOLID,ku,kv,kv,ku); } }
// guard rail between two road points: pressed steel profile with a glowing tube on top
static void guard(V3 a,V3 b,V3 ra,V3 rb,col nk){                                         // ra, rb: outwards
	static const float P[5][2]={{.08f,.16f},{.0f,.40f},{.13f,.54f},{.0f,.68f},{.08f,.86f}}; static const col K[5]={HEX(0x3a3658),HEX(0xc0bce4),HEX(0x4a4670),HEX(0xdcd8fa),HEX(0x6a6494)};
	for(int i=0;i<4;i++) Q4(0,add(mad(b,rb,P[i+1][0]),v3(0,P[i+1][1],0)),add(mad(a,ra,P[i+1][0]),v3(0,P[i+1][1],0)),add(mad(a,ra,P[i][0]),v3(0,P[i][1],0)),add(mad(b,rb,P[i][0]),v3(0,P[i][1],0)),UV_SOLID,K[i+1],K[i+1],K[i],K[i]);
	col w=cmix(nk,WHITE,.65f),m=cmix(nk,WHITE,.15f),d=cmul(nk,.55f); static const float T[4][2]={{.02f,.86f},{-.01f,.95f},{.06f,1.0f},{.15f,.90f}}; col C5[4]={d,w,w,m}; for(int i=0;i<3;i++) Q4(0,add(mad(b,rb,T[i+1][0]),v3(0,T[i+1][1],0)),add(mad(a,ra,T[i+1][0]),v3(0,T[i+1][1],0)),add(mad(a,ra,T[i][0]),v3(0,T[i][1],0)),add(mad(b,rb,T[i][0]),v3(0,T[i][1],0)),UV_SOLID,C5[i+1],C5[i+1],C5[i],C5[i]); }
// layered fir with drooping skirts
static void fir(V3 p,float h){ int L=3,n=5; float tw=R()*3; rod(add(p,v3(0,-.6f,0)),add(p,v3(0,h*.3f,0)),.16f,4,HEX(0x4a4458),HEX(0x201c30)); for(int l=0;l<L;l++){ float y0=h*(.14f+.26f*l),y1=y0+h*(.42f-.05f*l),r=h*(.27f-.07f*l); col lo=cmul(HEX(0x2c7a74),.55f+.14f*l),hi=cmul(HEX(0x6ad0b0),.42f+.13f*l); for(int i=0;i<n;i++){ float a=tw+l*.5f+i*2*PI/n,b=a+2*PI/n,m=a+PI/n; V3 A=add(p,v3(sinf(a)*r,y0,cosf(a)*r)),B=add(p,v3(sinf(b)*r,y0,cosf(b)*r)),M=add(p,v3(sinf(m)*r*1.10f,y0-h*.035f,cosf(m)*r*1.10f)),T=add(p,v3(0,y1,0)); float li=.72f+.42f*sinf(m+.8f); Q4(0,T,B,M,A,UV_SOLID,cmul(hi,li),cmul(lo,li*1.1f),cmul(lo,li*.7f),cmul(lo,li*.9f)); } } }
// a picture on a post, facing back along the road
static void billboard(V3 base,V3 right,float w,float h,float lift,int id,col rim){
	int t; UV u=meme_uv(id,&t); V3 up=v3(0,1,0),a=add(mad(base,right,-w/2),mul(up,lift)),b=mad(a,right,w),c=mad(b,up,h),d=mad(a,up,h);
	V3 n=cross(right,up); V3 e=mul(right,.35f),f=mul(up,.35f),k=mul(n,.12f);
	Q(0,add(add(sub(d,e),f),k),add(add(add(c,e),f),k),add(sub(add(b,e),f),k),add(sub(sub(a,e),f),k),UV_SOLID,rim);
	Q(2+t-TEX_MEME,d,c,b,a,u,WHITE);
	if(lift>1.f) for(int s=-1;s<=1;s+=2){ V3 p=mad(add(base,k),right,s*w*.38f); Q(0,add(mad(p,right,-.15f),mul(up,lift)),add(mad(p,right,.15f),mul(up,lift)),mad(p,right,.15f),mad(p,right,-.15f),UV_SOLID,HEX(0x2a2840)); }
	Q4(1,mad(d,right,-w*.3f),mad(c,right,w*.3f),add(mad(b,right,w*.5f),v3(0,-lift,0)),add(mad(a,right,-w*.5f),v3(0,-lift,0)),fx_uv(FX_GLOW),calpha(rim,.10f),calpha(rim,.10f),calpha(rim,.16f),calpha(rim,.16f));
}
static void building(V3 p,V3 r,V3 f,int side,float w,float dep,float h,int fac,col tint,int shop){
	V3 in=mul(r,-(float)side); V3 a=mad(p,f,w*.5f*side),b=mad(p,f,-w*.5f*side); (void)in; V3 bk=mul(r,side*dep);     // a is on the left when seen from the road
	float y=0; UV u=cell(fac); int lv=0;
	if(shop>=0){ V3 up=v3(0,5,0); Q(0,add(a,up),add(b,up),b,a,cell(shop),WHITE); y=5; }
	while(y<h){ float hh=MIN(22,h-y); V3 l=v3(0,y,0),t=v3(0,y+hh,0); UV q=u; q.v0=u.v1-(u.v1-u.v0)*hh/22; if(lv&1){ float x=q.u0;q.u0=q.u1;q.u1=x; }
		float d0=clampf(1.05f-y/90,.35f,1),d1=clampf(1.05f-(y+hh)/90,.35f,1); col kb=cmix(WHITE,tint,.35f),k1=cmul(kb,d1),k0=cmul(kb,d0),s1=cmul(kb,d1*.6f),s0=cmul(kb,d0*.6f);
		Qv(0,add(a,t),add(b,t),add(b,l),add(a,l),q,k1,k0); UV s=q; s.u1=s.u0+(s.u1-s.u0)*clampf(dep/w,.3f,1);
		bool na=side<0;                                                          // which end faces the traffic
		if(na||lv==0||h<30) Qv(0,add(add(a,bk),t),add(a,t),add(a,l),add(add(a,bk),l),s,s1,s0);
		if(!na||lv==0||h<30) Qv(0,add(b,t),add(add(b,bk),t),add(add(b,bk),l),add(b,l),s,s1,s0);
		y+=hh; lv++; }
	V3 toR=mul(r,-(float)side); col lt=cmix(tint,WHITE,.35f),dk=HEX(0x1a1730);                    // ledges, awning, neon edges, roof
	for(float ly=shop>=0?5.f:9.f;ly<MIN(h,46);ly+=shop>=0?h:11.f){ V3 o=mad(v3(0,ly,0),toR,.55f),u0=v3(0,ly-.28f,0),u1=v3(0,ly+.22f,0); Qv(0,add(a,u1),add(b,u1),add(b,o),add(a,o),UV_SOLID,HEX(0x4a4570),HEX(0x8a84b8)); Qv(0,add(a,o),add(b,o),add(b,u0),add(a,u0),UV_SOLID,cmix(tint,dk,.35f),dk); }
	if(shop>=0){ int n=6; for(int k=0;k<n;k++){ V3 p0=mix3(a,b,k/(float)n),p1=mix3(a,b,(k+1)/(float)n); col k0=k&1?HEX(0xf0ecff):tint; Qv(0,add(p0,v3(0,3.62f,0)),add(p1,v3(0,3.62f,0)),add(mad(p1,toR,1.25f),v3(0,3.05f,0)),add(mad(p0,toR,1.25f),v3(0,3.05f,0)),UV_SOLID,cmul(k0,.55f),cmul(k0,.95f)); Q(0,add(mad(p0,toR,1.25f),v3(0,3.05f,0)),add(mad(p1,toR,1.25f),v3(0,3.05f,0)),add(mad(p1,toR,1.25f),v3(0,2.84f,0)),add(mad(p0,toR,1.25f),v3(0,2.84f,0)),UV_SOLID,cmul(k0,.7f)); } }
	if(h>16&&R()<.6f){ V3 E=side<0?a:b; E=mad(E,toR,.06f); V3 g=mad(E,f,side<0?.0f:.0f); rod(add(g,v3(0,shop>=0?5.4f:1,0)),add(g,v3(0,h,0)),.10f,3,lt,tint); }
	if(h<44){ float w2=w*(.45f+R()*.25f),h2=2.5f+R()*4.5f; V3 c=mad(mad(p,bk,.45f/1.f*(1/MAX(.01f,1.f))*.9f),f,(R()-.5f)*(w-w2)*.8f); V3 a2=mad(c,f,w2*.5f*side),b2=mad(c,f,-w2*.5f*side),t0=v3(0,h,0),t1=v3(0,h+h2,0); UV z=u; z.v0=u.v1-(u.v1-u.v0)*h2/22; Qv(0,add(a2,t1),add(b2,t1),add(b2,t0),add(a2,t0),z,cmul(WHITE,.6f),cmul(WHITE,.75f)); V3 en=side<0?a2:b2; Qv(0,add(add(en,mul(bk,.4f)),t1),add(en,t1),add(en,t0),add(add(en,mul(bk,.4f)),t0),UV_SOLID,HEX(0x2a2648),HEX(0x3a3560));
		if(R()<.5f){ V3 q=add(mix3(a2,b2,R()),v3(0,h+h2,0)); rod(q,add(q,v3(0,3+R()*5,0)),.07f,3,HEX(0xb0acd8),HEX(0x3a3658)); } else { V3 q=add(mad(mix3(a,b,.2f+.6f*R()),bk,.25f),v3(0,h,0)); rod(add(q,v3(0,.8f,0)),add(q,v3(0,2.9f,0)),1.0f,7,HEX(0x9a7a68),HEX(0x3a2a34)); for(int k=0;k<7;k++){ float x0=k*2*PI/7,x1=(k+1)*2*PI/7; V3 ap=add(q,v3(0,3.7f,0)); Q4(0,ap,ap,add(q,v3(cosf(x1)*1.15f,2.85f,sinf(x1)*1.15f)),add(q,v3(cosf(x0)*1.15f,2.85f,sinf(x0)*1.15f)),UV_SOLID,HEX(0x8a6a70),HEX(0x8a6a70),HEX(0x4a3a48),HEX(0x4a3a48)); } } }
	if(R()<.5f){ V3 t=v3(0,h,0); Q(0,add(a,add(t,v3(0,.5f,0))),add(b,add(t,v3(0,.5f,0))),add(b,t),add(a,t),UV_SOLID,tint); }
}
static float lot[2];
static void scenery(int i,int side){
	Samp*s=&T[i]; int th=cy->theme; V3 r=s->r,f=s->f; float hw=cy->hw; col n1=cy->n1,n2=cy->n2; int S=side<0?0:1;
	if(s->flag&SEG_TUNNEL) return;
	lot[S]-=STEP; if(lot[S]>0) return;
	V3 e=mad(s->p,r,side*(hw+2.6f));
	if(th==2){                                                                 // mountain: rock on one side, trees and the valley on the other
		bool rock=(s->k>0?1:-1)==side||(fabsf(s->k)<.002f&&side<0); lot[S]=rock?STEP*2-.1f:STEP*2;
		if(i+2>=T_n) return; Samp*q=&T[i+2]; V3 a=e,b=mad(q->p,q->r,side*(hw+2.6f));
		if(rock){ float h=9+R()*8; V3 o=mul(r,side*(3+R()*3)),o2=mul(o,2.4f); UV u=cell(12); if(!clear_of_road(add(e,o2),hw+4)) return;
			Qv(0,add(add(a,o),v3(0,h*.5f,0)),add(add(b,o),v3(0,h*.5f,0)),b,a,u,HEX(0xb0b8d8),HEX(0xf0f0ff)); Qv(0,add(add(a,o2),v3(0,h,0)),add(add(b,o2),v3(0,h,0)),add(add(b,o),v3(0,h*.5f,0)),add(add(a,o),v3(0,h*.5f,0)),u,HEX(0x6a7298),HEX(0xb0b8d8)); }
		for(int k=0;k<(rock?1:2);k++){ V3 t=mad(mad(e,r,side*(rock?9+R()*3:1.5f+R()*10)),f,R()*12); if(!clear_of_road(t,hw+3.5f)) continue; float h=5+R()*5,w=h*.36f; t.y+=rock?9:-1.5f-R()*2; (void)w; fir(t,h*1.15f); }
		if(i%26==side+1){ V3 t=mad(e,r,side*1.2f); billboard(t,r,5.5f,5.5f,2.2f,RI(MEMES),R()<.5f?n1:n2); }
		return;
	}
	float w=th==3?20+R()*14:th==1?9+R()*5:12+R()*8, dep=th==3?18:8+R()*8, set=th==3?9+R()*16:th==0?R()*3:.3f+R()*.8f;
	if(s->flag&SEG_OPEN){ lot[S]=30; if(R()<.75f){ V3 t=mad(e,r,side*3); if(clear_of_road(t,hw+3)) billboard(t,r,8,8,3.5f,RI(MEMES),R()<.5f?n1:n2); } return; }
	V3 p=mad(mad(e,r,side*set),f,w*.5f-STEP*.5f); float drop=th==3?-30:0; V3 out=mul(r,side);
	bool ok=false; for(int tr=0;tr<3&&!ok;tr++){ ok=true; for(int c=0;c<6&&ok;c++){ V3 q=mad(mad(p,f,((c%3)-1)*w*.5f),out,c<3?0:dep); if(!clear_of_road(q,hw+(c<3?1.6f:3.f))) ok=false; } if(!ok){ w*=.62f; dep*=.7f; p=mad(mad(e,r,side*(set+1)),f,w*.5f-STEP*.5f); } }
	lot[S]=w+(R()<.2f?4:0); if(!ok){ lot[S]=STEP; return; }
	p.y+=drop; col tint=R()<.5f?n1:n2;
	if(th==0&&R()<.5f){ float h=5+5*RI(3); UV u=cell(11); for(float y=0;y<h;y+=5.2f){ V3 a=mad(p,f,w/2*side),b=mad(p,f,-w/2*side),l=v3(0,y,0),t=v3(0,y+5.2f,0),bk=mul(out,dep); Qv(0,add(a,t),add(b,t),add(b,l),add(a,l),u,HEX(0xd8d8f0),WHITE); V3 e0=side>0?b:add(a,bk),e1=side>0?add(b,bk):a; Qv(0,add(e0,t),add(e1,t),add(e1,l),add(e0,l),u,HEX(0x9088b0),HEX(0xa8a0c0)); } }
	else { float h=th==3?50+R()*70:th==1?12+R()*26:th==4?18+R()*50:10+R()*24; int fac=th==0?(int[]){3,7,5,3}[RI(4)]:th==1?(int[]){0,1,4,7,6}[RI(5)]:th==3?(int[]){2,5,2,0,4}[RI(5)]:(int[]){4,1,2,7}[RI(4)];
		int shop=(th==1&&R()<.85f)||(th==4&&R()<.4f)?(int[]){8,9,10,15}[RI(4)]:-1; building(p,r,f,side,w,dep,h,fac,tint,shop);
		float fy=th==3?38:shop>=0?6:4;
		if(R()<(th==3?.35f:.9f)){ float sh=th==3?16:6+R()*3,sw=sh*.5f; V3 q=add(mad(mad(p,f,-w*.5f+.2f),out,-.2f),v3(0,fy+R()*2,0)); V3 o=mul(out,-sw); V3 q0=side>0?add(q,o):q,q1=side>0?q:add(q,o); Q(0,add(q0,v3(0,sh,0)),add(q1,v3(0,sh,0)),q1,q0,vsign(RI(16)),WHITE); lamp(add(mad(q,o,.5f),v3(0,sh*.5f,0)),sh*.8f,calpha(tint,.22f),0); }
		if(R()<.65f){ float bw=MIN(w*.8f,th==3?16:8),bh=bw*.5f; V3 q=add(mad(p,out,-.25f),v3(0,fy+1+R()*2,0)); V3 a=mad(q,f,-bw/2*side),b=mad(q,f,bw/2*side); if(R()<(th==4?.9f:.45f)){ int t; UV u=meme_uv(RI(MEMES),&t); bh=bw; Q(2+t-TEX_MEME,add(b,v3(0,bh,0)),add(a,v3(0,bh,0)),a,b,u,WHITE); } else Q(0,add(b,v3(0,bh,0)),add(a,v3(0,bh,0)),a,b,hsign(RI(16)),WHITE); }
	}
}
static void ground(int i){
	Samp*a=&T[i],*b=&T[i+1]; float hw=cy->hw; UV u=cell(16+cy->road); col n1=cy->n1,n2=cy->n2; V3 al=mad(a->p,a->r,-hw),ar=mad(a->p,a->r,hw),bl=mad(b->p,b->r,-hw),br=mad(b->p,b->r,hw);
	bool tun=a->flag&SEG_TUNNEL; col rk=cy->rain?HEX(0xb8b0e0):HEX(0xe8e4f4); if(tun)rk=HEX(0xffd8b0); if(i&1){ float t=u.v0;u.v0=u.v1;u.v1=t; }
	Q(0,bl,br,ar,al,u,rk);
	for(int s=-1;s<=1;s+=2){ V3 e0=s<0?al:ar,e1=s<0?bl:br; V3 w0=add(e0,v3(0,.14f,0)),w1=add(e1,v3(0,.14f,0)); float sw=tun?2.7f:cy->theme==3?3.6f:cy->theme==2?3.4f:6.5f; V3 o0=mad(w0,a->r,s*sw),o1=mad(w1,b->r,s*sw); col nk=s<0?n1:n2;
		// gutter line, walkway, barrier, neon tube
		Q(0,w1,mad(w1,b->r,s*.35f),mad(w0,a->r,s*.35f),w0,UV_SOLID,(i&1)?HEX(0xd8d8e8):HEX(0xc02040));
		Q(0,mad(w1,b->r,s*.35f),o1,o0,mad(w0,a->r,s*.35f),cell(19),tun?HEX(0xd0a890):HEX(0xb0a8d0));
		V3 r0=mad(e0,a->r,s*.95f),r1=mad(e1,b->r,s*.95f); V3 h0=v3(0,.35f,0),h1=v3(0,.95f,0),h2=v3(0,1.07f,0);
		(void)h0;(void)h1;(void)h2; { bool st=fabsf(a->k)<.005f&&fabsf(b->k)<.005f&&(i&~1)+2<T_n&&fabsf(T[(i&~1)+1].k)<.005f&&fabsf(T[i&~1].k)<.005f; if(!st)guard(r0,r1,mul(a->r,s),mul(b->r,s),nk); else if(!(i&1)){ Samp*c=&T[i+2]; guard(r0,mad(c->p,c->r,s*(hw+.95f)),mul(a->r,s),mul(c->r,s),nk); } } if(i%3==0)rod(mad(r0,a->r,s*.17f),add(mad(r0,a->r,s*.17f),v3(0,.84f,0)),.05f,4,HEX(0x9a94c0),HEX(0x2a2640));
		{ UV g=fx_uv(FX_STREAK); g.v0=g.v1=(g.v0+g.v1)/2; V3 up=v3(0,.05f,0); Q(1,add(mad(e1,b->r,s*1.5f),up),add(mad(e1,b->r,-s*4),up),add(mad(e0,a->r,-s*4),up),add(mad(e0,a->r,s*1.5f),up),g,calpha(nk,cy->rain?.42f:.26f)); }
		if(tun){ V3 t0=mad(e0,a->r,s*2.7f),t1=mad(e1,b->r,s*2.7f),H=v3(0,6.6f,0); Qv(0,add(t1,H),add(t0,H),t0,t1,cell(58),HEX(0xffe0c0),HEX(0xc09080)); }
	}
	if(tun){ V3 H=v3(0,6.6f,0); V3 a0=add(mad(al,a->r,-2.7f),H),a1=add(mad(ar,a->r,2.7f),H),b0=add(mad(bl,b->r,-2.7f),H),b1=add(mad(br,b->r,2.7f),H); Q(0,b0,b1,a1,a0,cell(59),HEX(0xb08068));
		if(i%3==0){ V3 m0=add(a->p,v3(0,6.5f,0)); V3 q=mad(m0,a->f,3); Q(0,mad(q,a->r,-1.2f),mad(q,a->r,1.2f),mad(m0,a->r,1.2f),mad(m0,a->r,-1.2f),UV_SOLID,HEX(0xffd890)); lamp(m0,3,RGBA(255,170,80,90),0); }
		if(!(T[MAX(0,i-1)].flag&SEG_TUNNEL)){ V3 p=a->p; float W=hw+2.7f; Q(0,add(mad(p,a->r,-W-8),v3(0,11,0)),add(mad(p,a->r,W+8),v3(0,11,0)),add(mad(p,a->r,W+8),v3(0,6.6f,0)),add(mad(p,a->r,-W-8),v3(0,6.6f,0)),cell(20),WHITE);
			for(int s=-1;s<=1;s+=2) Q(0,add(mad(p,a->r,s*W),v3(0,6.6f,0)),add(mad(p,a->r,s*(W+8)),v3(0,6.6f,0)),mad(p,a->r,s*(W+8)),mad(p,a->r,s*W),cell(20),HEX(0xa0a0a0)); } }
	else if(cy->theme==3||(a->flag&SEG_BRIDGE)){ if(i%6==0) for(int s=-1;s<=1;s+=2){ V3 p=mad(a->p,a->r,s*(hw+3.2f)); Q(0,add(p,v3(0,0,0)),add(mad(p,a->r,s*1.2f),v3(0,0,0)),add(mad(p,a->r,s*1.2f),v3(0,-30,0)),add(p,v3(0,-30,0)),UV_SOLID,HEX(0x201c40)); } }
}
static void furniture(int i){
	Samp*s=&T[i]; float hw=cy->hw; bool tun=s->flag&SEG_TUNNEL; V3 up=v3(0,1,0); if(tun) return;
	if(i%7==3&&cy->theme!=2){ int sd2=(i/7)&1?1:-1; V3 p=mad(s->p,s->r,sd2*(hw+1.8f)); float h=7.5f; V3 q=add(p,mul(up,h)),t=mad(q,s->r,-sd2*3.2f); { col hi=HEX(0x8a86b4),lo=HEX(0x24203c); rod(p,add(p,v3(0,.7f,0)),.17f,6,hi,lo); rod(p,add(p,v3(0,h-1.4f,0)),.085f,6,hi,lo); V3 e0=add(p,v3(0,h-1.4f,0)); for(int k=0;k<4;k++){ float x=(k+1)/4.f*PI/2; V3 e1=add(mad(p,s->r,-sd2*1.5f*(1-cosf(x))),v3(0,h-1.4f+1.55f*sinf(x),0)); rod(e0,e1,.07f,4,hi,lo); e0=e1; } V3 hd=add(t,v3(0,.12f,0)); rod(e0,hd,.06f,4,hi,lo); V3 z=mul(s->f,.22f),w=mul(s->r,.62f); Q(0,add(add(hd,w),z),add(sub(hd,w),z),sub(sub(hd,w),z),sub(add(hd,w),z),UV_SOLID,HEX(0xfff6e0)); V3 u2=v3(0,.16f,0); for(int q2=-1;q2<=1;q2+=2)Q4(0,add(add(hd,mul(w,.7f)),u2),add(sub(hd,mul(w,.7f)),u2),add(sub(hd,w),mul(z,q2)),add(add(hd,w),mul(z,q2)),UV_SOLID,hi,hi,lo,lo); } col c=(i/7)&2?cy->n1:HEX(0xffe8c8); lamp(t,2.6f,calpha(c,.75f),1); V3 g=add(mad(s->p,s->r,-sd2*0.f+sd2*(hw-3)),v3(0,.06f,0)); Q(1,add(sub(g,mul(s->r,6)),mul(s->f,7)),add(add(g,mul(s->r,6)),mul(s->f,7)),sub(add(g,mul(s->r,6)),mul(s->f,7)),sub(sub(g,mul(s->r,6)),mul(s->f,7)),fx_uv(FX_GLOW),calpha(c,.30f)); }
	float k=0; for(int j=0;j<5&&i+j<T_n;j++)k+=T[i+j].k; k/=5;
	if(fabsf(k)>.012f&&i%2==0){ float o=k>0?-1:1; V3 p=add(mad(s->p,s->r,o*(hw+1.2f)),v3(0,1.2f,0)); V3 d=mul(norm(mad(s->f,s->r,-o*.8f)),1.5f); d=mul(s->r,1.5f); d=norm(mad(mul(s->r,1),s->f,o*.9f)); UV u=cell(21); if(k<0){ float t=u.u0;u.u0=u.u1;u.u1=t; }
		Q(0,add(mad(p,d,-1.3f),v3(0,1.6f,0)),add(mad(p,d,1.3f),v3(0,1.6f,0)),mad(p,d,1.3f),mad(p,d,-1.3f),u,WHITE); }
	if(i>8&&i%(cy->theme==4?16:34)==12){                                      // gantry over the road
		float W=hw+2,H=6.3f; V3 l=mad(s->p,s->r,-W),r=mad(s->p,s->r,W); for(int q=0;q<2;q++){ V3 p=q?r:l; V3 x=mul(s->r,.25f); Q(0,add(sub(p,x),v3(0,H+1,0)),add(add(p,x),v3(0,H+1,0)),add(p,x),sub(p,x),cell(20),HEX(0xb0b0b0)); }
		Q(0,add(l,v3(0,H+.8f,0)),add(r,v3(0,H+.8f,0)),add(r,v3(0,H,0)),add(l,v3(0,H,0)),cell(23),WHITE);
		if(cy->theme==1&&R()<.6f){ UV u=cell(14); Q(0,add(mad(l,s->r,-2),v3(0,H+2.4f,0)),add(mad(r,s->r,2),v3(0,H+2.4f,0)),add(mad(r,s->r,1),v3(0,H+1.2f,0)),add(mad(l,s->r,-1),v3(0,H+1.2f,0)),u,HEX(0xffb0a0)); }
		int n=3; for(int j=0;j<n;j++){ V3 p=mad(s->p,s->r,(j-1)*hw*.68f); p.y+=H+1; billboard(mad(p,s->f,-.3f),s->r,hw*.56f,hw*.56f,.1f,RI(MEMES),j&1?cy->n1:cy->n2); } }
}
int g_built=-1; float g_hour=2.23f;
void track_build(int c){ g_built=c;
	cy=&g_city[c]; sd=48879+c*977; int n=0; for(int i=0;i<cy->nseg;i++)n+=cy->seg[i].n*(i&&i<cy->nseg-1?2:1); if(!T)T=malloc(sizeof(Samp)*TMAX); T_n=n; if(n>TMAX)abort();
	float yaw=0; V3 p=v3(0,0,0); int j=0; float gr=0;
	for(int z=0;z<cy->nseg*2-2;z++){ bool m=z>=cy->nseg-1; int s=m?z-cy->nseg+2:z; const Seg*q=&cy->seg[s]; float turn=q->turn*(m?-1:1);/* out, then mirrored */ for(int i=0;i<q->n;i++,j++){
		float t=(i+.5f)/q->n,e=MIN(MIN(t,1-t)/.25f,1); e=smooth(e); float dy=turn*PI/180/q->n*e/.75f;            // eased curvature
		gr+=(q->grade-gr)*.25f; Samp*o=&T[j]; o->p=p; o->yaw=yaw+dy*.5f; o->f=dirv(o->yaw); o->r=v3(o->f.z,0,-o->f.x); o->k=dy/STEP; o->flag=q->flag; p=mad(p,o->f,STEP); p.y+=gr*STEP; yaw+=dy; } }
	begin_mesh(); lot[0]=lot[1]=0;
	for(int i=0;i<T_n-1;i++){ if(i%CHUNK==0){ if(i)flush_chunk(); C=&ch[nch++]; C->nl=0; C->c=T[MIN(i+CHUNK/2,T_n-1)].p; } ground(i); furniture(i); scenery(i,-1); scenery(i,1); }
	flush_chunk(); end_mesh();
#ifdef HOST
	float md=1e9f; int mi=0,mj=0; for(int a=0;a<T_n;a++)for(int b=a+18;b<T_n;b++){ V3 d=sub(T[a].p,T[b].p); if(fabsf(d.y)>9)continue; float l=hypotf(d.x,d.z); if(l<md){md=l;mi=a;mj=b;} } printf("track %d: %d samples %.0f m, %d quads, closest strands %.0f m (%d,%d)\n",c,T_n,T_n*STEP,(int)(ap-arena)/4,md,mi,mj);
#endif
}
float track_len(void){ return (T_n-1)*STEP; }
Samp track_at(float s){ float x=clampf(s/STEP,0,T_n-1.001f); int i=x; float t=x-i; Samp a=T[i],b=T[i+1]; a.p=mix3(a.p,b.p,t); a.yaw+=wrapa(b.yaw-a.yaw)*t; a.f=dirv(a.yaw); a.r=v3(a.f.z,0,-a.f.x); a.k=mixf(a.k,b.k,t); return a; }
static void draw_chunk(Chunk*k){ for(int m=0;m<NM;m++) draw_mesh(m==1?B_ADD:B_OPQ,&k->m[m]);
	for(int i=0;i<k->nl;i++){ Lamp*l=&k->lamp[i]; float d=len(sub(l->p,g_cam.eye)); if(d>150||!cam_sees(l->p,4))continue; float f=clampf((150-d)/60,0,1); sprite(l->p,l->s*(l->kind?1:1),l->kind?FX_FLARE:FX_GLOW,calpha(l->c,(l->c>>24)/255.f*f*g_day[3])); } }
void track_draw(int si,int ahead){ int a=MAX(0,si/CHUNK-1),b=MIN(nch-1,(si+ahead)/CHUNK); for(int i=a;i<=b;i++) if(i<=si/CHUNK+1||cam_sees(ch[i].c,60)) draw_chunk(&ch[i]); }

void set_lights(const City*c){ g_light.d1=norm(v3(-.8f,.45f,-.35f)); g_light.d2=norm(v3(.85f,.3f,-.1f)); g_light.c1=c->l1; g_light.c2=c->l2; g_light.amb=c->amb; }
// ---- the clock: one city day takes twelve minutes
float day_k(float h){ return smooth(clampf((h-5.2f)/2.2f,0,1))*(1-smooth(clampf((h-18.2f)/2.2f,0,1))); }                       // 0 night, 1 day
float dusk_k(float h){ float a=1-fabsf(h-6.4f)/1.7f,b=1-fabsf(h-19.0f)/1.9f; return smooth(clampf(MAX(a,b),0,1)); }
const City*city_at(int c,float h){                                                                                         // the city's colours at that hour
	static City o; o=g_city[c]; float d=day_k(h),k=dusk_k(h); static const col DT[]={HEX(0x3c78c8),HEX(0x6a70b8),HEX(0x4a94e0),HEX(0x5a8ce8),HEX(0x8a2038)},DB[]={HEX(0xe8c8a8),HEX(0xd8b8d8),HEX(0xd4ecf4),HEX(0xf0d0f0),HEX(0xf08070)}; col sb=DB[c],stp=DT[c]; if(o.rain){ sb=cmix(sb,HEX(0x9a98b8),.55f); stp=cmix(stp,HEX(0x606488),.6f); }
	o.skyt=cmix(o.skyt,stp,d*.95f); o.skyb=cmix(o.skyb,sb,d*.92f); o.fog=cmix(o.fog,sb,d*.80f); o.skyb=cmix(o.skyb,HEX(0xff7a48),k*.62f); o.fog=cmix(o.fog,HEX(0xc05868),k*.45f); o.skyt=cmix(o.skyt,HEX(0x4a2a80),k*.45f);
	o.amb=cmix(o.amb,HEX(0xc8c8e0),d*.75f); o.fog1*=1+.12f*d; float r=o.rain?.6f:1; g_day[0]=(.62f*d+.30f*k)*r; g_day[1]=(.62f*d+.13f*k)*r; g_day[2]=(.70f*d+.12f*k)*r; g_day[3]=1-.72f*d; return &o; }
void sky_draw(const City*c,float t){
	V3 e=g_cam.eye; float R1=700; col mid=cmix(c->skyb,c->skyt,.55f); int N=10; float h=g_hour,dk=day_k(h),k2=dusk_k(h);
	for(int i=0;i<N;i++){ float a=i*2*PI/N,b=(i+1)*2*PI/N; V3 p=v3(sinf(a)*R1,0,cosf(a)*R1),q=v3(sinf(b)*R1,0,cosf(b)*R1); p=add(p,e);q=add(q,e);
		quad3c(B_SKY,TEX_CITY,add(p,v3(0,620,0)),add(q,v3(0,620,0)),add(q,v3(0,150,0)),add(p,v3(0,150,0)),UV_SOLID,c->skyt,c->skyt,mid,mid);
		quad3c(B_SKY,TEX_CITY,add(p,v3(0,150,0)),add(q,v3(0,150,0)),add(q,v3(0,-20,0)),add(p,v3(0,-20,0)),UV_SOLID,mid,mid,c->skyb,c->skyb);
		quad3c(B_SKY,TEX_CITY,add(p,v3(0,-20,0)),add(q,v3(0,-20,0)),add(q,v3(0,-420,0)),add(p,v3(0,-420,0)),UV_SOLID,c->skyb,c->skyb,c->fog,c->fog); }
	Cam sv=g_cam; float ni=(1-dk)*(c->rain?.35f:1);
	if(ni>.05f)for(int i=0;i<26;i++){ float a=i*2.399f,y=.16f+.62f*fmodf(i*.618f,1); V3 d=v3(sinf(a)*(1-y*y*.4f),y,cosf(a)*(1-y*y*.4f)); if(dot(d,sv.f)<.3f)continue; sprite2(B_SKY,mad(e,norm(d),660),3.2f+2*(i%3),3.2f+2*(i%3),0,TEX_FX,fx_uv(FX_GLOW),RGBA(255,250,255,(int)(255*ni*(.55f+.4f*sinf(t*1.7f+i*2))))); }
	// moon by night, sun by day, both cross the sky ahead of the player
	for(int s=0;s<2;s++){ float q=s?(h-5.4f)/13.6f:(h<12?h+5.f:h-19.f)/11.2f; if(q<-.03f||q>1.03f)continue; float el=sinf(clampf(q,0,1)*PI); V3 md=norm(v3(-.95f+1.9f*q,.05f+.50f*el,1)); V3 m=mad(e,md,640),r=norm(cross(v3(0,1,0),md)),u=cross(md,r); float z=(c->theme==2?92:62)*(1+.35f*(1-el)); g_cam.r=r;g_cam.u=u;
		if(s){ col sc=cmix(HEX(0xfff4d0),HEX(0xff8a4a),k2); float a=c->rain?.35f:1; sprite2(B_SKY,m,z*3.4f,z*3.4f,0,TEX_FX,fx_uv(FX_GLOW),calpha(sc,.45f*a)); sprite2(B_SKY,m,z*1.25f,z*1.25f,0,TEX_FX,fx_uv(FX_GLOW),calpha(sc,a)); sprite2(B_SKY,m,z*.9f,z*.9f,0,TEX_FX,fx_uv(FX_GLOW),calpha(WHITE,a)); }
		else { sprite2(B_SKY,m,z*2.6f,z*2.6f,0,TEX_FX,fx_uv(FX_GLOW),calpha(cmix(c->skyb,WHITE,.3f),.35f*(1-dk))); sprite2(B_SKY,m,z,z,0,TEX_UI,city_uv(896,470,128,128),calpha(WHITE,1-dk*.8f)); } }
	g_cam=sv;
	for(int i=0;i<4;i++) for(int h2=0;h2<4;h2++){ float a=(i*4+h2)*2*PI/16,b=(i*4+h2+1)*2*PI/16; float R2=560,H=c->theme==3?150:c->theme==2?46:110,Y=c->theme==2?-70:-26; V3 p=add(e,v3(sinf(a)*R2,Y,cosf(a)*R2)),q=add(e,v3(sinf(b)*R2,Y,cosf(b)*R2)); UV uv=city_uv(h2*256,610,256,127); col k=cmix(cmix(WHITE,c->skyb,.25f),c->fog,dk*.35f);
		quad3(B_SKY,TEX_UI,add(p,v3(0,H,0)),add(q,v3(0,H,0)),q,p,uv,k); }
}
// ---- boss arena: ring of scenery around the origin
void arena_build(int c){ g_built=100+c;
	cy=&g_city[c]; sd=2766+c*31; begin_mesh(); C=&ch[nch++]; C->nl=0; C->c=v3(0,0,0); float R0=ARENA_R; UV hx=cell(22);
	for(int x=-4;x<4;x++) for(int z=-4;z<4;z++){ float q=6; V3 a=v3(x*q,0,z*q); float d=hypotf((x+.5f)*q,(z+.5f)*q); if(d>R0+9)continue; col k=cmix(WHITE,cy->n1,clampf(d/30,0,.6f)); Q(0,add(a,v3(0,0,q)),add(a,v3(q,0,q)),add(a,v3(q,0,0)),a,hx,k); }
	int N=28; for(int i=0;i<N;i++){ float a=i*2*PI/N,b=(i+1)*2*PI/N; V3 p=v3(sinf(a),0,cosf(a)),q=v3(sinf(b),0,cosf(b)); col nk=i&1?cy->n1:cy->n2; V3 A=mul(p,R0+.6f),B=mul(q,R0+.6f),h=v3(0,1.1f,0),h2=v3(0,1.3f,0);
		(void)h;(void)h2; { V3 a0=A,b0=B; for(int z=0;z<2;z++){ V3 m0=mix3(a0,b0,z*.5f),m1=mix3(a0,b0,z*.5f+.5f); m0=mul(norm(m0),R0+.6f); m1=mul(norm(m1),R0+.6f); guard(m0,m1,norm(m0),norm(m1),nk); if(z)rod(mul(norm(m0),R0+.8f),add(mul(norm(m0),R0+.8f),v3(0,.84f,0)),.06f,4,HEX(0x9a94c0),HEX(0x2a2640)); } }
		UV g=fx_uv(FX_STREAK); g.v0=g.v1=(g.v0+g.v1)/2; if(tn[1]>=tcap[1])break; Vtx*v=tmp[1]+4*tn[1]++; for(int j=0;j<4;j++){ float rr=j==0||j==3?1:-1; V3 w=(j==0||j==1)?p:q; float rad=R0+rr*4; v[j]=(Vtx){w.x*rad,.04f,w.z*rad,rr>0?g.u1:g.u0,g.v0,calpha(nk,.5f)}; }
		// outside: buildings and boards
		float bw=10.5f; V3 r=p,f=v3(-p.z,0,p.x); V3 bp=mul(p,R0+7+R()*4); int th=cy->theme;
		if(i%2==0){ if(th==2){ V3 a1=mad(bp,f,-6),b1=mad(bp,f,6); Qv(0,add(a1,v3(0,12,0)),add(b1,v3(0,12,0)),b1,a1,cell(12),HEX(0x8088b0),WHITE); } else building(bp,r,f,1,bw,6,16+R()*30,(int[]){0,1,2,4,5,7}[RI(6)],nk,th==1?8+RI(3):-1); }
		else { V3 bb=mul(p,R0+4.5f); V3 fr=v3(p.z,0,-p.x); billboard(bb,fr,5.2f,5.2f,2.4f,RI(MEMES),nk); V3 q2=add(mul(p,R0+6),v3(0,9,0)); if(th!=2) Q(0,add(mad(q2,fr,-2),v3(0,8,0)),add(mad(q2,fr,2),v3(0,8,0)),mad(q2,fr,2),mad(q2,fr,-2),vsign(RI(16)),WHITE); }
		if(i%4==0) lamp(add(mul(p,R0+2),v3(0,7,0)),5,calpha(nk,.5f),1);
	}
	flush_chunk(); end_mesh();
}
void arena_draw(float t){ (void)t; draw_chunk(&ch[0]); }
