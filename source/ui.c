// Shouted words, meme slams, radio chatter, the endless fake social feed, and the widgets every menu uses.
#include "state.h"
const col PC[5]={WHITE,HEX(0xFF4898),HEX(0x40EAFF),HEX(0xFFD23C),HEX(0xFF4050)};
const char*const NAME[W_N]={"KAI","GRANDMA","CRASHOUT","LADY LATENCY","DJ GUTTERLINE","CEO OF NOTHING","THE ALGORITHM","PIGEON","MOTH-8","VIVI"};
const col NCOL[W_N]={HEX(0x40EAFF),HEX(0xFFC060),HEX(0xFF8A30),HEX(0x90D8FF),HEX(0xFFD23C),HEX(0xC080FF),HEX(0xFF4058),HEX(0xB8B0E0),HEX(0xFFB0E0),HEX(0xFF5CB0)};
float g_shake,g_flash; float g_popscale=1,g_popy=88; col g_flashc=WHITE;
static struct { char t[48]; int st; float big,life; } pops[4]; static struct { int id; float t,x,y,r,sz; } slam[5];
static struct { int who,mood; const char*t; float a; } say_[3]; static int sayn;
void shake(float a){ if(g_sv.shake)g_shake=MAX(g_shake,a); }
void add_energy(float e){ g_energy=clampf(g_energy+e,0,100); }
static uint8_t*mbyte(int id){ return id<256?&g_sv.meme[id>>3]:&g_sv.meme2[(id-256)>>3]; }
bool meme_has(int id){ return *mbyte(id)>>(id&7)&1; }
int meme_count(void){ int n=0; for(int i=0;i<MEMES;i++)n+=meme_has(i); return n; }
bool meme_get(int id){ if(meme_has(id))return false; *mbyte(id)|=1<<(id&7); int n=meme_count(); if(n>=100)ach(10); if(n>=MEMES)ach(11); return true; }
void ach(int id){ if(g_sv.ach>>id&1)return; g_sv.ach|=1u<<id; char b[48]; snprintf(b,48,"UNLOCKED: %s",ACH[id][0]); pop(b,P_GOLD,.62f); sfx(S_WIN,.5f,0,1.4f); g_sv.aura+=250; }
void pop(const char*t,int st,float big){ int o=0; for(int i=0;i<4;i++)if(pops[i].life<=0){o=i;break;} else if(pops[i].life<pops[o].life)o=i; snprintf(pops[o].t,48,"%s",t); pops[o].st=st; pops[o].big=big; pops[o].life=1.25f+.25f*big; }
// while playing, pictures land at the edges so the road and the swords stay visible
void pop_meme(int id){ int o=0; for(int i=0;i<5;i++)if(slam[i].t<=0){o=i;break;} else if(slam[i].t<slam[o].t)o=i; bool l=irnd(2),pl=g_popscale<1; slam[o].id=id; slam[o].t=pl?1.45f:1.7f; float e=pl?42+frnd()*8:62+frnd()*16; slam[o].x=l?e:400-e; slam[o].y=pl?72+frnd()*46:92+frnd()*46; slam[o].r=srnd()*.20f; slam[o].sz=pl?74+frnd()*10:94+frnd()*18; }
void random_meme(float ch){ int lv=g_sv.chaos; bool wee=g_hour>=3&&g_hour<4; if(!lv||frnd()>ch*(lv==1?.4f:lv==2?.75f:1.1f)*(wee?1.5f:1))return; int n=lv==3?1+(irnd(3)==0)+(irnd(9)==0)+wee:1; for(int i=0;i<n;i++){ int id=irnd(MEMES); for(int k=0,z=0;k<5&&z<9;k++)if(slam[k].t>0&&slam[k].id==id){ id=irnd(MEMES); k=-1; z++; } meme_get(id); pop_meme(id); }
	static const int V[]={S_THUD,S_THUD,S_THUD,S_V_CAT,S_V_FISH,S_V_BREAD,S_V_67,S_V_GRASS,S_V_OHIO,S_V_DOOR,S_V_DUCK,S_V_RATIO,S_V_NOODLE,S_V_SIDE,S_V_COOK,S_V_AURA,S_V_SHEESH,S_CRICKET,S_AIRHORN,S_WOMP,S_V_BRUH}; int v=V[irnd(LEN(V))]; sfx(v,v==S_AIRHORN||v==S_CRICKET?.35f:.8f,0,1); if(v!=S_THUD&&lv>=2)sfx(S_THUD,.5f,0,1); }
void chat(int who,int mood,const char*t){ if(sayn>=3)return; say_[sayn].who=who;say_[sayn].mood=mood;say_[sayn].t=t;say_[sayn++].a=0; }
bool chat_busy(void){ return sayn>0; }
void ui_reset(void){ memset(pops,0,sizeof pops); memset(slam,0,sizeof slam); sayn=0; g_shake=g_flash=0; }
// ---------------------------------------------------------------- touch
bool g_tap; float g_tapx,g_tapy; static bool pen; static float px0,py0,pmv; static float toastt; static int nowt; static char toast[64];
static void touch_step(void){ g_tap=false; if(in.held&K_TOUCH){ if(!pen){ pen=true; px0=in.tx;py0=in.ty;pmv=0; } pmv=MAX(pmv,fabsf(in.tx-px0)+fabsf(in.ty-py0)); } else if(pen){ pen=false; if(pmv<14){ g_tap=true; g_tapx=px0; g_tapy=py0; } } }
bool tapped(float x,float y,float w,float h){ return g_tap&&g_tapx>=x&&g_tapx<x+w&&g_tapy>=y&&g_tapy<y+h; }
bool held_in(float x,float y,float w,float h){ return pen&&px0>=x&&px0<x+w&&py0>=y&&py0<y+h; }
int grid_step(const Grid*g,int n,int*sel){
	int o=*sel,s=o,c=g->cols; static int rep; int dx=((in.down&K_RIGHT)!=0)-((in.down&K_LEFT)!=0),dy=((in.down&K_DOWN)!=0)-((in.down&K_UP)!=0); if(fabsf(in.x)>.6f||fabsf(in.y)>.6f){ if(rep==0||(rep>22&&rep%7==0)){ if(fabsf(in.x)>fabsf(in.y))dx=in.x>0?1:-1; else dy=in.y<0?1:-1; } rep++; } else rep=0;
	if(c>1)s+=dx; if(dy){ int q=s+dy*c; if(q>=n)q=c==1?0:n-1; if(q<0)q=c==1?n-1:s; s=q; } if(s<0)s=n-1; if(s>=n)s=0;
	for(int i=0;i<n;i++)if(tapped(GX(g,i),GY(g,i),g->w,g->h)){ *sel=i; sfx(S_UIOK,.9f,0,1); return i; }
	if(s!=o){ *sel=s; sfx(S_UIMOVE,.8f,0,1); } if(in.down&K_A){ sfx(S_UIOK,.9f,0,1); return *sel; } return -1; }
void ui_step(void){ const float dt=1/60.f; touch_step(); for(int i=0;i<4;i++)if(pops[i].life>0)pops[i].life-=dt; for(int i=0;i<5;i++)if(slam[i].t>0)slam[i].t-=dt; g_shake*=.90f; if(g_shake<.01f)g_shake=0; if(g_flash>0)g_flash-=dt*2.2f;
	if(sayn){ if(say_[0].a==0)sfx(S_PING,.35f,0,1.5f); say_[0].a+=dt; if(say_[0].a>2.0f+strlen(say_[0].t)*.042f){ say_[0]=say_[1]; say_[1]=say_[2]; sayn--; } }
	if(nowt!=g_nowt){ nowt=g_nowt; if(g_now>=0){ snprintf(toast,64,"%s",track_name(g_now)); toastt=5; } } if(toastt>0)toastt-=dt; }
void ui_draw_pops(void){
	float dep=g_2dz; if(g_flash>0){ g_2dz=0; rect(B_HUD,-12,0,424,240,calpha(g_flashc,g_flash*.6f)); }
	for(int i=0;i<5;i++)if(slam[i].t>0){ float T=g_popscale<1?1.45f:1.7f,a=T-slam[i].t,k=a<.12f?1+(1-MAX(0,a)/.12f)*1.6f:slam[i].t<.18f?slam[i].t/.18f:1+.02f*sinf(a*22); g_2dz=11; float s=slam[i].sz*k; col al=calpha(WHITE,a<.06f?.5f:1); imgrot(B_HUD,TEX_UI,slam[i].x+3,slam[i].y+4,s+8,s+8,slam[i].r,UV_SOLID,RGBA(0,0,0,130)); imgrot(B_HUD,TEX_UI,slam[i].x,slam[i].y,s+6,s+6,slam[i].r,UV_SOLID,al); int tx; UV u=meme_uv(slam[i].id,&tx); imgrot(B_HUD,tx,slam[i].x,slam[i].y,s,s,slam[i].r,u,al); }
	float y=g_popy; int shown=0; for(int q=0;q<4;q++){ int i=0; float best=-1; static bool used[4]; if(!q)memset(used,0,sizeof used); for(int k=0;k<4;k++)if(!used[k]&&pops[k].life>best){best=pops[k].life;i=k;} used[i]=true; if(pops[i].life<=0||shown++>=(g_popscale<1?2:3))continue; float T=1.25f+.25f*pops[i].big,a=T-pops[i].life,k=a<.1f?1.7f-a*7:1; g_2dz=6+4*pops[i].big; float sc=pops[i].big*k*g_popscale; float w=textw(F_BIG,sc,pops[i].t); if(w>380)sc*=380/w; textrot(B_HUD,F_BIG,200,y-a*8,sc,-.05f+.02f*(i&1),calpha(PC[pops[i].st],MIN(1,pops[i].life*4)),pops[i].t); y+=(30*pops[i].big+2)*g_popscale; }
	if(sayn){ g_2dz=5; float a=say_[0].a,L=2.0f+strlen(say_[0].t)*.042f,sl=MIN(1,a*6)*MIN(1,(L-a)*6),x=8-60*(1-sl); int w=say_[0].who; int ln=textwrap(-1,F_SM,0,0,150,1,13,WHITE,say_[0].t,-1); float h=MAX(44,16+ln*13),yy=200-h; rect(B_HUD,x-2,yy-2,204,h+4,RGBA(8,4,22,(int)(215*sl))); rect(B_HUD,x-2,yy-2,2,h+4,NCOL[w]); cast_face(B_HUD,w,(int)(a*7)&1&&a*30<strlen(say_[0].t)?MO_SHOUT:say_[0].mood,x+2,yy+h/2-21,42); text(B_HUD,F_SM,x+49,yy-1,.85f,NCOL[w],NAME[w]); textwrap(B_HUD,F_SM,x+49,yy+12,150,1,13,WHITE,say_[0].t,(int)(a*36)); }
	if(toastt>0){ float k=MIN(1,toastt*4)*MIN(1,(5-toastt)*4); rectlr(B_BOT,0,240-20*k,320,20,HEX(0x300860),C_PINK); icon(B_BOT,IC_PLAY,5,242-20*k,15,WHITE); text(B_BOT,F_SM,24,242-20*k,1,C_GOLD,"KUMOZO FM"); text(B_BOT,F_SM,96,242-20*k,1,WHITE,toast); }
	g_2dz=dep;
}
// ---------------------------------------------------------------- widgets
void icon(int s,int i,float x,float y,float z,col k){ img(s,TEX_UI,x,y,z,z,city_uv(i*64,200,64,64),k); }
void bar(int s,float x,float y,float w,float h,float v,col a,col b){ rect(s,x-1,y-1,w+2,h+2,RGBA(0,0,0,190)); rect(s,x,y,w,h,RGBA(60,50,90,200)); v=clampf(v,0,1); if(v>0){ rectlr(s,x,y,w*v,h,a,cmix(a,b,v)); rect(s,x,y,w*v,1,RGBA(255,255,255,110)); } }
void panel(int s,float x,float y,float w,float h,col rim){ rectg(s,x,y,w,h,RGBA(20,12,44,235),RGBA(8,4,22,245)); frame2(s,x,y,w,h,1,rim); rect(s,x,y,14,3,rim); rect(s,x+w-14,y+h-3,14,3,rim); }
float key_hint(int s,float x,float y,const char*k,const char*t){ float w=textw(F_SM,.95f,k)+8; rect(s,x,y,w,14,C_CYAN); text(s,F_SM,x+4,y-1,.95f,HEX(0x081020),k); text(s,F_SM,x+w+4,y-1,.95f,WHITE,t); return w+4+textw(F_SM,.95f,t); }
void button(float x,float y,float w,float h,const char*t,const char*sub,bool on,col k){ int Z=B_BOT; bool dn=held_in(x,y,w,h); if(dn){ x+=1;y+=1; } rect(Z,x+2,y+3,w,h,RGBA(0,0,0,120)); if(on||dn)rectg(Z,x,y,w,h,cmix(k,WHITE,.18f),cmul(k,.72f)); else rectg(Z,x,y,w,h,HEX(0x2c1c58),HEX(0x1a1038)); frame2(Z,x,y,w,h,on?2:1,on?WHITE:calpha(k,.75f));
	float sc=1; float tw=textw(F_MD,sc,t); if(tw>w-12)sc=(w-12)/tw; if(sub&&*sub){ textc(Z,F_MD,x+w/2,y+h/2-19*sc-1,sc,WHITE,t); float s2=.95f; tw=textw(F_SM,s2,sub); if(tw>w-8)s2*=(w-8)/tw; textc(Z,F_SM,x+w/2,y+h/2+2,s2,on?WHITE:C_DIM,sub); } else textc(Z,F_MD,x+w/2,y+h/2-10*sc,sc,WHITE,t); }
// square touch button for a lag trick: icon, D-Pad direction, what it costs
void lag_button(float x,float y,int ic,const char*dir,int cost,bool act){ int Z=B_BOT; bool ok=g_energy>=cost; if(held_in(x,y,42,42)){ x+=1;y+=1; } rectg(Z,x,y,42,42,act?C_PINK:ok?HEX(0x243a78):HEX(0x1c1830),act?HEX(0x801050):HEX(0x100c20)); frame2(Z,x,y,42,42,1,act?WHITE:ok?C_CYAN:HEX(0x443c60)); icon(Z,ic,x+9,y+2,24,ok||act?WHITE:HEX(0x605880)); textc(Z,F_SM,x+21,y+26,.92f,ok?C_CYAN:C_DIM,dir); if(!ok)bar(Z,x+3,y+39,36,1,g_energy/cost,C_PINK,C_CYAN); }
void bottom_bg(const char*t,col k){ int Z=B_BOT; char b[16]; rectg(Z,0,0,320,240,HEX(0x140a2a),HEX(0x070412)); for(int i=0;i<9;i++)slant(Z,-40+i*44+fmodf(g_time*8,44),0,14,240,40,RGBA(120,50,200,14),RGBA(120,50,200,14)); rectlr(Z,0,0,320,20,HEX(0x6018a0),k); text(Z,F_MD,8,0,.95f,WHITE,t); clock_str(b); textr(Z,F_MD,314,0,.95f,WHITE,b); }
void clock_str(char*b){ int m=(int)(g_hour*60)%1440; snprintf(b,16,"%02d:%02d",m/60,m%60); }
void cast_img(int s,int who,int mood,float x,float y,float h,col k,bool flip){ int t; UV u=cast_uv(who,mood,&t); if(flip){ float q=u.u0;u.u0=u.u1;u.u1=q; } img(s,t,x,y,h*170/204,h,u,k); }
void cast_face(int s,int who,int mood,float x,float y,float z){ static const uint8_t F[W_N][3]={{42,46,88},{38,46,94},{42,46,88},{38,40,96},{38,40,96},{42,40,88},{34,36,104},{34,40,104},{38,44,94},{38,40,96}}; int t; UV u=cast_uv(who,mood,&t); float a=170/(u.u1-u.u0),b=204/(u.v1-u.v0); (void)a;(void)b; UV q={u.u0+F[who][0]/1024.f,u.v0+F[who][1]/1024.f,u.u0+(F[who][0]+F[who][2])/1024.f,u.v0+(F[who][1]+F[who][2])/1024.f}; rectg(s,x,y,z,z,cmul(NCOL[who],.55f),cmul(NCOL[who],.22f)); img(s,t,x,y,z,z,q,WHITE); frame2(s,x,y,z,z,1,NCOL[who]); }
// ---------------------------------------------------------------- feed: post number i always looks the same, so it scrolls both ways without end
typedef struct { int pic,user,cast,mood,txt,c1,c2,likes; } Post;
static uint32_t fseed=1; static int fi; static float fs,fv,fidle,fl; static int fmode; static bool fpen,fdrag; static float fy0,fly,fvel; static float fx_=0,fw_=320; static int jump; static struct { int i; float t; } heart_; static int liked[96]; static int likn; static float refr;
static uint32_t hsh(uint32_t a){ a^=a>>16; a*=0x7feb352d; a^=a>>15; a*=0x846ca68b; a^=a>>16; return a; }
static Post post(int i){ uint32_t h=hsh(i*2654435761u^fseed*977u),g=hsh(h+77),q=hsh(g+13); Post p; p.cast=h%100<24?(int)((i*7+(g&1)*3)%W_N):-1; p.mood=(g>>8)%9; p.pic=p.cast<0&&(h>>8)%100<70?(int)((g>>4)%MEMES):-1; p.user=(h>>16)%LEN(P_USER); p.txt=p.cast>=0?(int)((q>>3)%LEN(P_CAST[0])):(int)((q>>3)%LEN(P_TEXT)); p.c1=(q>>10)%LEN(P_COMM); p.c2=(q>>18)%LEN(P_COMM); p.likes=q%9==0?67:(int)(g%90000); return p; }
static const char*ptext(const Post*p){ return p->cast>=0?P_CAST[p->cast][p->txt]:P_TEXT[p->txt]; }
static float picsz(void){ return fw_>300?150:124; }
static float ph(int i){ static struct{ int i; uint32_t s; float w,h; } c[32]; int k=i&31; if(c[k].i==i&&c[k].s==fseed&&c[k].w==fw_&&c[k].h>0)return c[k].h; Post p=post(i); float h; if(p.pic>=0)h=26+picsz()+22; else { float tx=p.cast>=0?50:10; h=(p.cast>=0?MAX(68,24+textwrap(-1,F_SM,0,0,fw_-tx-14,1.12f,16,WHITE,ptext(&p),-1)*16+8):26+textwrap(-1,F_SM,0,0,fw_-tx-14,1.2f,17,WHITE,ptext(&p),-1)*17+6)+22; } c[k].i=i;c[k].s=fseed;c[k].w=fw_;c[k].h=h; return h; }
#define GAP 6
static bool is_liked(int i){ for(int k=0;k<96;k++)if(liked[k]==i+1)return true; return false; }
void take_likes(int n){ g_sv.stat[ST_LIKES]+=n; if(g_sv.stat[ST_LIKES]>=100)ach(6); }
static void like(int i){ heart_.i=i; heart_.t=.8f; sfx(S_LIKE,.8f,0,1); if(is_liked(i))return; liked[likn++%96]=i+1; add_energy(5); take_likes(1); Post p=post(i); if(p.pic>=0)meme_get(p.pic); }
static void norm_(void){ while(fs>ph(fi)+GAP){ fs-=ph(fi)+GAP; fi++; } while(fs<0&&fi>0){ fi--; fs+=ph(fi)+GAP; } }
static void move(float d){ if(fi==0&&fs<=0&&d<0)d*=.45f; fs+=d; g_sv.scrolled+=fabsf(d)*.00019f; if(g_sv.scrolled>=42.195f)ach(13); norm_(); }
#define TOP 24
static int post_at(float ty){ float y=TOP-fs; for(int i=fi;y<240&&i<fi+9;i++){ if(ty>=y&&ty<y+ph(i))return i; y+=ph(i)+GAP; } return -1; }
void feed_step(int mode){
	fmode=mode; if(fseed==1)fseed=rnd()|2; if(heart_.t>0)heart_.t-=1/60.f; if(refr>0)refr-=1/60.f; if(mode==FEED_OFF){ fpen=false; return; } fidle+=1/60.f;
	bool t=(in.held&K_TOUCH)&&in.ty>=0; if(t&&!fpen&&in.tx>=fx_&&in.ty>TOP-4){ fpen=true; fdrag=false; fy0=fly=in.ty; fvel=0; jump=0; fl=fabsf(fv); fv=0; }
	else if(t&&fpen){ float d=fly-in.ty; if(!fdrag&&fabsf(in.ty-fy0)>7)fdrag=true; if(fdrag){ move(d); fvel=fvel*.55f+d*.45f; } fly=in.ty; fidle=0; }
	else if(fpen){ fpen=false; if(fdrag)fv=clampf(fvel*1.25f,-34,34); else if(mode==FEED_PHONE&&fi>2&&fy0>208&&px0>fx_+fw_-62){ fi=0; fs=0; fv=0; } else if(fl<2.5f){ int i=post_at(fy0); if(i>=0)like(i); } if(fi==0&&fs<-34){ fseed+=977; fi=0; fs=-20; memset(liked,0,sizeof liked); refr=1.2f; sfx(S_WHOOSH,.6f,0,1.4f); } }
	if(!fpen){ if(fi==0&&fs<0){ fs*=.80f; fv=0; if(fs>-.4f)fs=0; } else if(fabsf(fv)>.05f){ move(fv); fv*=fabsf(fv)>9?.972f:.955f; fidle=0; if(fi==0&&fs<0)fv=0; } else fv=0;
		if(mode==FEED_PHONE){ if(in.down&K_DOWN)jump=1; if(in.down&K_UP)jump=-1; if(jump){ if(jump>0){ float d=ph(fi)+GAP-fs; float s=MAX(2,d*.24f); if(d<=s+.5f){ fi++; fs=0; jump=0; } else fs+=s; } else { if(fs<1&&fi>0){ fi--; fs=ph(fi)+GAP; } float s=MAX(2,fs*.24f); if(fs<=s+.5f){ fs=0; jump=0; } else fs-=s; } fidle=0; g_sv.scrolled+=.0012f; } if(fabsf(in.y)>.25f){ move(-in.y*fabsf(in.y)*11); fidle=0; } if(in.down&K_A)like(post_at(110)); }
		else if(fidle>3.5f)move(.38f); } }                                      // left alone for a while it keeps scrolling by itself, like a real one
static void num(char*b,int n){ if(n>999)snprintf(b,16,"%d.%dK",n/1000,n/100%10); else snprintf(b,16,"%d",n); }
void feed_draw(float x,float w){ int Z=B_BOT; fx_=x;fw_=w; norm_(); rectg(Z,x,0,w,240,HEX(0x120a26),HEX(0x080614)); float y=TOP-fs; char b[64];
	if(fi==0&&fs<-4){ textc(Z,F_SM,x+w/2,TOP+MIN(12,-fs*.3f)-8,1,fs<-34?C_GOLD:C_DIM,fs<-34?"let go for fresh slop":"pull for fresh slop"); }
	for(int i=fi;i<fi+9&&y<240;i++){ float h=ph(i); if(y+h>18){ Post p=post(i); bool lk=is_liked(i); float X=x+4,W=w-8; bool foc=fmode==FEED_PHONE&&post_at(110)==i; rectg(Z,X,y,W,h,HEX(foc?0x2c1c56:0x201440),HEX(0x160e30)); if(foc)rect(Z,X,y,2,h,C_CYAN); num(b,p.likes+lk);
			static const char*const AGO[]={"now","2 min","6 min","1 h","67 min","tomorrow","1987"}; textr(Z,F_SM,X+W-6,y+3,.9f,C_DIM,AGO[(p.likes^i)%7]);
			if(p.pic>=0){ float P=picsz(); meme(Z,(p.user*37+11)%MEMES,X+5,y+4,17,17,WHITE); text(Z,F_SM,X+27,y+4,1,WHITE,P_USER[p.user]); meme(Z,p.pic,X+5,y+25,P,P,WHITE); float cx=X+P+11,cw=W-P-15; int n=textwrap(Z,F_SM,cx,y+26,cw,.95f,13,WHITE,P_COMM[p.c1],-1); rect(Z,cx,y+30+n*13,cw-4,1,HEX(0x40306c)); textwrap(Z,F_SM,cx,y+34+n*13,cw,.95f,13,HEX(0xc8c0e8),P_COMM[p.c2],-1); if(lk)text(Z,F_SM,cx,y+25+P-14,.95f,C_GOLD,"+energy"); }
			else if(p.cast>=0){ cast_face(Z,p.cast,p.mood,X+6,y+6,38); text(Z,F_SM,X+50,y+3,1,NCOL[p.cast],NAME[p.cast]); textwrap(Z,F_SM,X+50,y+19,W-56,1.12f,16,WHITE,ptext(&p),-1); }
			else { meme(Z,(p.user*37+11)%MEMES,X+5,y+4,17,17,WHITE); text(Z,F_SM,X+27,y+4,1,HEX(0xd8d0f8),P_USER[p.user]); textwrap(Z,F_SM,X+8,y+25,W-14,1.2f,17,WHITE,ptext(&p),-1); }
			icon(Z,IC_HEART,X+7,y+h-19,15,lk?C_PINK:HEX(0x8078a8)); text(Z,F_SM,X+26,y+h-18,1,lk?WHITE:C_DIM,b); if(p.pic<0){ float cw=textw(F_SM,.95f,P_COMM[p.c1]); if(cw<W-76)textr(Z,F_SM,X+W-6,y+h-18,.95f,C_DIM,P_COMM[p.c1]); } else textr(Z,F_SM,X+W-6,y+h-18,.85f,HEX(0x605888),"sponsored by the wall");
			if(heart_.t>0&&heart_.i==i){ float k=heart_.t>.6f?(.8f-heart_.t)/.2f:1; icon(Z,IC_HEART,X+W/2-32*k,y+h/2-32*k,64*k,calpha(C_PINK,MIN(1,heart_.t*2))); } }
		y+=h+GAP; }
	rectlr(Z,x,0,w,20,HEX(0x6018a0),HEX(0xff2888)); text(Z,F_MD,x+7,0,.95f,WHITE,"DOOMGRAM"); char c[16]; clock_str(c); textr(Z,F_MD,x+w-6,0,.95f,WHITE,c); if(w>300){ snprintf(b,64,"%.2f m scrolled",g_sv.scrolled); textc(Z,F_SM,x+w/2+20,3,.95f,HEX(0xffd0f0),b); } if(refr>0)textc(Z,F_SM,x+w/2,24,1,C_GOLD,"fresh slop delivered");
	if(fi>2&&fmode==FEED_PHONE){ rect(Z,x+w-58,212,52,22,C_PINK); textc(Z,F_SM,x+w-32,215,1,WHITE,"TO TOP"); } }
void feed_top(void){ int S=B_HUD; int i=post_at(110); if(i<0)i=fi; Post p=post(i); g_cam.clear=HEX(0x0a0618); cam_look(v3(0,1,-5),v3(0,1,0),50,5,0); rectg(S,-14,0,428,240,HEX(0x2a1060),HEX(0x06030f)); for(int k=0;k<10;k++)slant(S,-60+k*50+fmodf(g_time*14,50),0,18,240,50,RGBA(255,60,160,12),RGBA(255,60,160,12));
	if(p.pic>=0){ g_2dz=7; rect(S,16,16,208,208,WHITE); meme(S,p.pic,20,20,200,200,WHITE); g_2dz=2; text(S,F_MD,238,16,1,C_PINK,P_USER[p.user]); float y=42; for(int k=0;k<5;k++){ int c=k==0?p.c1:k==1?p.c2:(p.c1*7+k*31+p.c2)%LEN(P_COMM); meme(S,(c*53+7)%MEMES,238,y+1,20,20,WHITE); int n=textwrap(S,F_SM,264,y,130,1,13,k?HEX(0xd0c8f0):WHITE,P_COMM[c],-1); y+=MAX(24,n*13+8); if(y>196)break; } }
	else if(p.cast>=0){ g_2dz=8; cast_img(S,p.cast,p.mood,8,8,232,WHITE,false); g_2dz=3; panel(S,196,34,196,150,NCOL[p.cast]); text(S,F_MD,206,38,1,NCOL[p.cast],NAME[p.cast]); textwrap(S,F_MD,206,60,178,1,19,WHITE,ptext(&p),-1); }
	else { g_2dz=4; panel(S,30,50,340,130,C_PINK); text(S,F_MD,44,56,1,C_CYAN,P_USER[p.user]); textwrap(S,F_MD,44,84,312,1.15f,23,WHITE,ptext(&p),-1); }
	g_2dz=1; float x=238; if(p.pic<0)x=206; x+=key_hint(S,x,214,"A","like")+8; x+=key_hint(S,x,214,"DPAD","jump")+8; key_hint(S,x,214,"B","back"); }
