// Shouted words, meme slams, the fake social feed, and small widgets.
#include "state.h"
const col PC[5]={WHITE,HEX(0xFF4898),HEX(0x40EAFF),HEX(0xFFD23C),HEX(0xFF4050)};
float g_shake,g_flash; float g_popscale=1; col g_flashc=WHITE;
static struct { char t[48]; int st; float big,life; } pops[4]; static struct { int id; float t,x,y,r,sz; } slam[5];
void shake(float a){ if(g_sv.shake)g_shake=MAX(g_shake,a); }
void add_energy(float e){ g_energy=clampf(g_energy+e,0,100); }
int meme_count(void){ int n=0; for(int i=0;i<MEMES;i++)n+=g_sv.meme[i>>3]>>(i&7)&1; return n; }
bool meme_get(int id){ if(g_sv.meme[id>>3]>>(id&7)&1)return false; g_sv.meme[id>>3]|=1<<(id&7); int n=meme_count(); if(n>=100)ach(10); if(n>=MEMES)ach(11); return true; }
void ach(int id){ if(g_sv.ach>>id&1)return; g_sv.ach|=1u<<id; char b[48]; snprintf(b,48,"UNLOCKED: %s",ACH[id][0]); pop(b,P_GOLD,.62f); sfx(S_WIN,.5f,0,1.4f); g_sv.aura+=250; }
void pop(const char*t,int st,float big){ int o=0; for(int i=0;i<4;i++)if(pops[i].life<=0){o=i;break;} else if(pops[i].life<pops[o].life)o=i; snprintf(pops[o].t,48,"%s",t); pops[o].st=st; pops[o].big=big; pops[o].life=1.25f+.25f*big; }
void pop_meme(int id){ int o=0; for(int i=0;i<5;i++)if(slam[i].t<=0){o=i;break;} else if(slam[i].t<slam[o].t)o=i; bool l=irnd(2); slam[o].id=id; slam[o].t=1.7f; slam[o].x=l?58+frnd()*14:342-frnd()*14; slam[o].y=92+frnd()*50; slam[o].r=srnd()*.22f; slam[o].sz=92+frnd()*16; }
void random_meme(float ch){ int lv=g_sv.chaos; if(!lv||frnd()>ch*(lv==1?.4f:lv==2?.75f:1.1f))return; int n=lv==3?1+(irnd(3)==0)+(irnd(9)==0):1; for(int i=0;i<n;i++){ int id=irnd(MEMES); for(int k=0;k<5;k++)if(slam[k].t>0&&slam[k].id==id){ id=irnd(MEMES); k=-1; } meme_get(id); pop_meme(id); }
	static const int V[]={S_THUD,S_THUD,S_THUD,S_V_CAT,S_V_FISH,S_V_BREAD,S_V_67,S_V_GRASS,S_V_OHIO,S_V_DOOR,S_V_DUCK,S_V_RATIO,S_V_NOODLE,S_V_SIDE,S_V_COOK,S_V_AURA,S_V_SHEESH,S_CRICKET,S_AIRHORN,S_WOMP,S_V_BRUH}; int v=V[irnd(LEN(V))]; sfx(v,v==S_AIRHORN||v==S_CRICKET?.35f:.8f,0,1); if(v!=S_THUD&&lv>=2)sfx(S_THUD,.5f,0,1); }
void ui_reset(void){ memset(pops,0,sizeof pops); memset(slam,0,sizeof slam); g_shake=g_flash=0; }
void ui_step(void){ const float dt=1/60.f; for(int i=0;i<4;i++)if(pops[i].life>0)pops[i].life-=dt; for(int i=0;i<5;i++)if(slam[i].t>0)slam[i].t-=dt; g_shake*=.90f; if(g_shake<.01f)g_shake=0; if(g_flash>0)g_flash-=dt*2.2f; }
void ui_draw_pops(void){
	float dep=g_2dz; if(g_flash>0){ g_2dz=0; rect(B_HUD,-12,0,424,240,calpha(g_flashc,g_flash*.6f)); }
	for(int i=0;i<5;i++)if(slam[i].t>0){ float a=1.7f-slam[i].t,k=a<.12f?1+(1-a/.12f)*1.6f:slam[i].t<.18f?slam[i].t/.18f:1+.02f*sinf(a*22); g_2dz=11; float s=slam[i].sz*k; col al=calpha(WHITE,a<.06f?.5f:1); imgrot(B_HUD,TEX_UI,slam[i].x+3,slam[i].y+4,s+8,s+8,slam[i].r,UV_SOLID,RGBA(0,0,0,130)); imgrot(B_HUD,TEX_UI,slam[i].x,slam[i].y,s+6,s+6,slam[i].r,UV_SOLID,al); int tx; UV u=meme_uv(slam[i].id,&tx); imgrot(B_HUD,tx,slam[i].x,slam[i].y,s,s,slam[i].r,u,al); }
	float y=g_popscale<1?74:88; int shown=0; for(int q=0;q<4;q++){ int i=0; float best=-1; static bool used[4]; if(!q)memset(used,0,sizeof used); for(int k=0;k<4;k++)if(!used[k]&&pops[k].life>best){best=pops[k].life;i=k;} used[i]=true; if(pops[i].life<=0||shown++>=(g_popscale<1?2:3))continue; float T=1.25f+.25f*pops[i].big,a=T-pops[i].life,k=a<.1f?1.7f-a*7:1; g_2dz=6+4*pops[i].big; float sc=pops[i].big*k*g_popscale; float w=textw(F_BIG,sc,pops[i].t); if(w>380)sc*=380/w; textrot(B_HUD,F_BIG,200,y-a*8,sc,-.05f+.02f*(i&1),calpha(PC[pops[i].st],MIN(1,pops[i].life*4)),pops[i].t); y+=(30*pops[i].big+2)*g_popscale; }
	g_2dz=dep;
}
void bar(int s,float x,float y,float w,float h,float v,col a,col b){ rect(s,x-1,y-1,w+2,h+2,RGBA(0,0,0,190)); rect(s,x,y,w,h,RGBA(60,50,90,200)); v=clampf(v,0,1); if(v>0){ rectlr(s,x,y,w*v,h,a,cmix(a,b,v)); rect(s,x,y,w*v,1,RGBA(255,255,255,110)); } }
void panel(int s,float x,float y,float w,float h,col rim){ rectg(s,x,y,w,h,RGBA(20,12,44,235),RGBA(8,4,22,245)); frame2(s,x,y,w,h,1,rim); rect(s,x,y,14,3,rim); rect(s,x+w-14,y+h-3,14,3,rim); }
void key_hint(int s,float x,float y,const char*k,const char*t){ float w=textw(F_SM,.9f,k)+8; rect(s,x,y,w,14,C_CYAN); text(s,F_SM,x+4,y-1,.9f,HEX(0x081020),k); text(s,F_SM,x+w+5,y-1,.9f,WHITE,t); }
// ---------------------------------------------------------------- feed
typedef struct { int pic,user,txt,c1,c2,likes; float h,heart; bool liked; } Post;
static Post ps[8]; static int ph,pn; static float scr; static bool act,tdn; static float t0x,t0y,ly,mvd; static float fx_=92,fw_=228;
static void mk(Post*p){ memset(p,0,sizeof*p); p->pic=irnd(100)<62?irnd(MEMES):-1; p->user=irnd(LEN(P_USER)); p->txt=irnd(LEN(P_TEXT)); p->c1=irnd(LEN(P_COMM)); p->c2=irnd(LEN(P_COMM)); p->likes=irnd(9)==0?67:irnd(90000); p->h=p->pic>=0?172:86; }
static void fill(void){ if(!pn){ ph=0; pn=8; for(int i=0;i<8;i++)mk(&ps[i]); scr=0; } while(scr>ps[ph].h+4){ scr-=ps[ph].h+4; mk(&ps[ph]); ph=(ph+1)&7; } if(scr<0)scr=0; }
void feed_step(bool active){ act=active; fill(); for(int i=0;i<8;i++)if(ps[i].heart>0)ps[i].heart-=1/60.f; if(!active){tdn=false;return;}
	if((in.held&K_TOUCH)&&in.tx>fx_){ if(!tdn){tdn=true;t0x=in.tx;t0y=ly=in.ty;mvd=0;} scr+=ly-in.ty; mvd+=fabsf(in.ty-ly); ly=in.ty; } else { if(tdn&&mvd<9){ float y=22-scr; for(int i=0;i<8;i++){ Post*p=&ps[(ph+i)&7]; if(t0y>=y&&t0y<y+p->h){ p->heart=.8f; if(!p->liked){ p->liked=true; p->likes++; add_energy(5); g_sv.stat[ST_LIKES]++; if(g_sv.stat[ST_LIKES]>=100)ach(6); if(p->pic>=0)meme_get(p->pic); } sfx(S_LIKE,.8f,0,1); break; } y+=p->h+4; } } tdn=false; scr+=.42f; }
	fill(); }
static void num(char*b,int n){ if(n>999)snprintf(b,16,"%d.%dK",n/1000,n/100%10); else snprintf(b,16,"%d",n); }
void feed_draw(float x,float w){ int Z=B_BOT; fx_=x;fw_=w; fill(); rectg(Z,x,0,w,240,HEX(0x120a26),HEX(0x080614)); float y=22-scr; char b[64];
	for(int i=0;i<8&&y<240;i++){ Post*p=&ps[(ph+i)&7]; if(y+p->h>22){ rect(Z,x+3,y,w-6,p->h,HEX(0x1c1236)); col uc[5]={C_PINK,C_CYAN,C_GOLD,HEX(0xa060ff),HEX(0x50ff90)}; rect(Z,x+7,y+4,12,12,uc[p->user%5]); text(Z,F_SM,x+23,y+2,.9f,WHITE,P_USER[p->user]); num(b,p->likes);
			if(p->pic>=0){ meme(Z,p->pic,x+6,y+19,128,128,WHITE); float cx=x+138; text(Z,F_SM,cx,y+20,.8f,C_DIM,"top comments"); textwrap(Z,F_SM,cx,y+34,w-146,.85f,13,WHITE,P_COMM[p->c1],-1); textwrap(Z,F_SM,cx,y+74,w-146,.85f,13,HEX(0xc0b8e0),P_COMM[p->c2],-1); text(Z,F_SM,cx,y+116,.85f,p->liked?C_GOLD:C_DIM,p->liked?"+energy":"tap = like"); text(Z,F_SM,x+7,y+150,.95f,p->liked?C_PINK:WHITE,p->liked?"<3":"<3"); text(Z,F_SM,x+24,y+150,.9f,WHITE,b); textr(Z,F_SM,x+w-8,y+150,.8f,C_DIM,"sponsored by the wall"); if(p->heart>0){ float k=p->heart>.6f?(.8f-p->heart)/.2f:1; textrot(Z,F_BIG,x+70,y+82,2.2f*k,-.1f,calpha(C_PINK,MIN(1,p->heart*2)),"<3"); } }
			else { textwrap(Z,F_SM,x+7,y+19,w-14,1.02f,14.5f,WHITE,P_TEXT[p->txt],-1); text(Z,F_SM,x+7,y+68,.9f,p->liked?C_PINK:WHITE,"<3"); text(Z,F_SM,x+24,y+68,.9f,WHITE,b); textr(Z,F_SM,x+w-8,y+68,.85f,C_DIM,P_COMM[p->c1]); if(p->heart>0)textrot(Z,F_BIG,x+w/2,y+40,1.6f,-.1f,calpha(C_PINK,MIN(1,p->heart*2)),"<3"); } }
		y+=p->h+4; }
	rectlr(Z,x,0,w,20,HEX(0x6018a0),HEX(0xff2888)); text(Z,F_MD,x+7,0,.9f,WHITE,"DOOMGRAM"); snprintf(b,64,"%d/%d memes",meme_count(),MEMES); textr(Z,F_SM,x+w-6,3,.9f,WHITE,b); }
