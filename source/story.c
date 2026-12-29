// The visual novel between races and fights: runs the command list made from story/story.txt.
#include "state.h"
#include "model.h"
#include "story_data.h"
enum { SM_SAY, SM_OPT, SM_END, SM_FIN, SM_CHAP, SM_GO };
enum { BG_STREET, BG_SHOP, BG_DOCK, BG_RAIN, BG_NIGHT, BG_OFFICE, BG_ROOF, BG_FEED };
static const uint8_t BGC[]={0,1,0,1,2,3,3,4};
static int mode,right=-1,rmood,lmood,lastsay,nopt,osel,goret; static bool left,autoplay; static float t,fade,gt; static int lg[4]; static int fast;
void backdrop(float a,float d,float h,V3 at,int c){ if(g_built!=100+c)arena_build(c); { const City*q=city_at(c,floorf(g_hour)); mat_build(q->n1,q->n2,q->amb,q->skyb); set_lights(q); } const City*q=city_at(c,g_hour); g_cam.fog=q->fog; g_cam.clear=q->skyb; g_cam.fog0=30; g_cam.fog1=110; V3 e=add(at,v3(sinf(a)*d,h,cosf(a)*d)); cam_look(e,at,52,d*.92f,0); sky_draw(q,g_time); arena_draw(g_time); }
int ends_found(void){ int n=0; for(int i=0;i<ENDS;i++)n+=g_sv.ends>>i&1; return n; }
int endings_n(void){ return ENDS; }
const char*ending_name(int i){ return g_sv.ends>>i&1?END_T[i][0]:"???"; }
static void pnl(int i,float y){ int S=B_HUD; bool ok=g_sv.ends>>i&1,bad=i<BADS; col k=bad?C_RED:C_GOLD; g_2dz=6; textc(S,F_BIG,200,y,.7f,k,bad?"BAD END":"FINALE"); g_2dz=9; textc(S,F_TITLE,200,y+26,1.35f*MIN(1,360/textw(F_TITLE,1.35f,ok?END_T[i][0]:"???")),WHITE,ok?END_T[i][0]:"???"); g_2dz=2; const char*q=ok?END_T[i][1]:"Not found yet. Be worse."; int n=textwrap(-1,F_MD,0,0,330,1.05f,21,WHITE,q,-1); (void)n; textwrap(S,F_MD,36,y+68,330,1.05f,21,HEX(0xe0d8ff),q,-1); }
void endings_draw_top(int i){ int S=B_HUD; cam_look(v3(0,1,-5),v3(0,1,0),50,5,0); g_cam.clear=HEX(0x05030f); bool ok=g_sv.ends>>i&1; rectg(S,-14,0,428,240,i<BADS?HEX(0x3a0818):HEX(0x3a2a08),HEX(0x05030f)); if(ok){ g_2dz=-3; cast_img(S,i<BADS?W_KAI:i==10?W_VIVI:i==11?W_ALGO:i==9?W_GRANDMA:W_KAI,i<BADS?MO_DEAD:MO_SMILE,210,10,250,RGBA(255,255,255,90),false); } pnl(i,38); }
// ---- running the list
static void settle(void){
	nopt=0; for(int guard=0;guard<400;guard++){ const Op*o=&ST[g_sv.pc]; switch(o->op){
		case OP_SAY: mode=SM_SAY; t=0; lastsay=g_sv.pc; if(o->a==W_KAI){ left=true; lmood=o->b; } else if(o->a<W_N){ if(right!=o->a)gt=0; right=o->a; rmood=o->b; } for(int i=3;i>0;i--)lg[i]=lg[i-1]; lg[0]=g_sv.pc; if(g_sv.pc%9==0)g_sv.pic=irnd(MEMES); meme_get(g_sv.pic); save_now(); return;
		case OP_OPT: mode=SM_OPT; t=0; osel=0; while(ST[g_sv.pc+nopt].op==OP_OPT)nopt++; g_sv.opc=g_sv.pc; memcpy(g_sv.ovar,g_sv.var,3); g_sv.oflag=g_sv.flag; save_now(); return;
		case OP_JUMP: g_sv.pc=o->n; break;
		case OP_ADD: { int8_t*v=&g_sv.var[o->a]; *v+=o->n; pop(o->a==0?(o->n>0?"DIGNITY +1":"DIGNITY -1"):o->a==1?(o->n>0?"GREED +1":"GREED -1"):o->n>0?"VIVI LIKED THAT":"VIVI WROTE THAT DOWN",o->a==2?P_PINK:o->a==1?P_GOLD:P_CYAN,.62f); g_sv.pc++; } break;
		case OP_SET: g_sv.flag|=1<<o->a; g_sv.pc++; break;
		case OP_IF: g_sv.pc=g_sv.var[o->a]>=o->b?o->n:g_sv.pc+1; break;
		case OP_BG: if(g_sv.bg!=o->a||guard==0)fade=1; g_sv.bg=o->a; right=-1; left=false; g_sv.pc++; break;
		case OP_MEME: g_sv.pic=o->n%MEMES; meme_get(g_sv.pic); g_sv.pc++; break;
		case OP_CHAPTER: g_ch=g_sv.city=o->a; if(o->a==0)g_hour=2.23f; mode=SM_CHAP; t=0; right=-1; left=false; sfx(S_BOOM,.6f,0,.8f); save_now(); return;
		case OP_RACE: case OP_FIGHT: g_ch=g_sv.city=o->a; mode=SM_GO; goret=o->op==OP_RACE?SR_RACE:SR_FIGHT; save_now(); return;
		case OP_END: mode=SM_END; t=0; g_sv.ends|=1<<o->a; ach(14); if((g_sv.ends&255)==255)ach(15); sfx(S_WOMP,1,0,1); sfx(S_V_DEAD,.8f,0,1); g_shake=1; save_now(); return;
		case OP_FIN: mode=SM_FIN; t=0; g_sv.ends|=1<<o->a; if((g_sv.ends>>8&15)==15)ach(16); g_sv.finished=1; sfx(S_WIN,1,0,1); sfx(S_AIRHORN,.5f,0,1); save_now(); return; } } }
void story_new(int ch){ static const int8_t V0[5]={0,1,1,2,2}; g_sv.pc=chap_pc[ch]; g_sv.started=1; g_sv.city=g_ch=ch; g_sv.snapkind=0; g_sv.flag=g_sv.oflag=0; for(int i=0;i<3;i++)g_sv.var[i]=ch?V0[ch]:0; g_sv.pic=irnd(MEMES); }
void story_enter(void){ g_story=true; if(g_sv.pc<0||g_sv.pc>=LEN(ST))g_sv.pc=0; g_ch=g_sv.city; right=-1; left=false; lastsay=-1; for(int i=0;i<4;i++)lg[i]=-1; autoplay=false; fade=1; ui_reset(); music(g_sv.bg==BG_NIGHT||g_sv.bg==BG_FEED||g_sv.bg==BG_OFFICE?M_TITLE:M_GARAGE);
	// who was in the picture: look back a few lines
	for(int i=MAX(0,g_sv.pc-6);i<g_sv.pc;i++){ if(ST[i].op==OP_BG){ right=-1; left=false; } if(ST[i].op==OP_SAY){ lastsay=i; if(ST[i].a==W_KAI){ left=true; lmood=ST[i].b; } else if(ST[i].a<W_N){ right=ST[i].a; rmood=ST[i].b; } } } settle(); }
void story_won(void){ g_sv.pc++; }
int story_at(void){ if(g_sv.pc<0||g_sv.pc>=LEN(ST))return SR_RUN; int o=ST[g_sv.pc].op; return o==OP_RACE?SR_RACE:o==OP_FIGHT?SR_FIGHT:SR_RUN; }
static Grid og={12,30,296,46,0,51,1};
int story_step(void){
	const float dt=1/60.f; t+=dt; gt+=dt; if(fade>0)fade-=dt*2.5f; if(in.down&K_START){ return SR_MENU; }
	switch(mode){
	case SM_GO: return goret;
	case SM_CHAP: if(t>3.4f||(t>.5f&&(in.down&K_A||g_tap))){ g_sv.pc++; fade=1; settle(); } break;
	case SM_SAY: { const Op*o=&ST[g_sv.pc]; int full=strlen(o->t),n=t*52; bool ff=(in.held&K_R)||held_in(112,206,96,30); fast=ff?fast+1:0; bool nx=(in.down&(K_A|K_X))||(g_tap&&!(g_tapy>200))||(fast>14&&fast%5==0);
		if((in.down&K_Y)||tapped(8,206,96,30)){ autoplay=!autoplay; sfx(S_UIMOVE,.8f,0,1.3f); } if(tapped(216,206,96,30))return SR_MENU;
		if(n<full&&n%3==0&&n!=(int)((t-dt)*52)&&!ff)sfx(S_UIMOVE,o->a==255?.12f:.24f,0,o->a==255?.5f:(const float[]){.80f,.62f,.45f,1.3f,.95f,.55f,.38f,1.7f,1.55f,1.15f}[o->a]);
		if(nx&&n<full&&!ff)t=99; else if(nx||(autoplay&&n>full&&t-full/52.f>.9f+full*.022f&&t<90)||(autoplay&&t>=99+.9f+full*.02f)){ g_sv.pc++; settle(); } } break;
	case SM_OPT: { og.h=nopt==2?74:nopt==3?56:44; og.dy=nopt==2?84:nopt==3?64:50; int c=grid_step(&og,nopt,&osel); if(t<.35f)c=-1; if(c>=0){ g_sv.pc=ST[g_sv.pc+c].n; settle(); } } break;
	case SM_END: if(t>1.f&&((in.down&K_A)||tapped(12,150,296,48))){ g_sv.pc=g_sv.opc; memcpy(g_sv.var,g_sv.ovar,3); g_sv.flag=g_sv.oflag; right=-1; left=false; lastsay=-1; fade=1; sfx(S_WHOOSH,1,0,.6f); for(int i=0;i<4;i++)lg[i]=-1; settle(); } else if(t>1.f&&((in.down&K_B)||tapped(12,204,296,30)))return SR_MENU; break;
	case SM_FIN: if(frnd()<.01f)random_meme(1); if(t>4&&((in.down&K_A)||g_tap||t>34)){ g_sv.started=0; g_sv.pc=0; g_sv.snapkind=0; save_now(); return SR_FIN; } break; }
	return SR_RUN; }
// ---- picture
static void scene(void){
	int b=g_sv.bg,c=BGC[b]; float a=2.6f+sinf(g_time*.15f)*.18f; if(b==BG_ROOF)backdrop(a+.8f,7.5f,5.f,v3(0,2.4f,0),c); else if(b==BG_DOCK)backdrop(PI+.25f*sinf(g_time*.2f),6.f,1.1f,v3(0,1.6f,0),c); else backdrop(a+(b==BG_RAIN?1.3f:b==BG_NIGHT?2.f:0),5.4f,1.35f,v3(.3f,1.25f,0),c);
	if(b==BG_STREET||b==BG_RAIN||b==BG_NIGHT){ Fr m=yawf(v3(-.2f,0,-.6f),b==BG_NIGHT?.6f:2.2f); car_draw(&m,0,.3f,0,0,0); }
	if((c==1&&b!=BG_SHOP))for(int i=0;i<40;i++){ float x=fmodf(i*73.7f,428)-14,y=fmodf(i*41.3f+g_time*430,250); g_2dz=(i%5)*3-4; rect(B_HUD,x,y,1,13,RGBA(170,200,255,80)); }
	if(b==BG_SHOP){ g_2dz=-2; rectg(B_HUD,-14,0,428,240,RGBA(70,22,10,150),RGBA(30,8,6,215)); g_2dz=2; for(int i=0;i<4;i++){ float x=50+i*100+sinf(g_time+i)*3; rect(B_HUD,x-1,0,2,18+i%2*10,RGBA(20,8,8,255)); float y=30+i%2*10; img(B_HUD,TEX_FX,x-44,y-44,88,88,fx_uv(FX_GLOW),RGBA(255,170,70,(int)(120+14*sinf(g_time*5+i*2)))); rectg(B_HUD,x-10,y-12,20,24,HEX(0xff6a3a),HEX(0xc02818)); rect(B_HUD,x-7,y-14,14,2,HEX(0x401010)); rect(B_HUD,x-7,y+12,14,2,HEX(0x401010)); } }
	if(b==BG_FEED)for(int i=0;i<9;i++){ float z=fmodf(i*.111f+g_time*.045f,1),s=22+z*62; g_2dz=-6+z*12; meme(B_HUD,(i*37+(int)(g_time*.045f+i*.111f)*11)%MEMES,fmodf(i*137.5f,400)-s/2+(fmodf(i*137.5f,400)-200)*z*.7f,fmodf(i*61.f,170)-s/2,s,s,calpha(WHITE,.55f*sinf(z*PI))); }
	if(b==BG_OFFICE){ g_2dz=-3; rectg(B_HUD,-14,0,428,240,RGBA(20,20,60,90),RGBA(8,8,30,170)); for(int i=0;i<6;i++)rect(B_HUD,i*80-4,0,5,240,RGBA(10,8,26,230)); rect(B_HUD,-14,64,428,4,RGBA(10,8,26,230)); } }
static void person(int who,int mood,bool l,bool talk){ float h=talk?238:228,w=h*170/204; float bob=talk&&mode==SM_SAY&&t*52<strlen(ST[g_sv.pc].t)?fabsf(sinf(t*16))*3:0; float in_=smooth(MIN(1,gt*5)); if(l)in_=1; float x=l?-8:400-w+8+(1-in_)*60,y=224-h-bob; if(mood==MO_CRAZY||mood==MO_SHOUT)if(talk){ x+=srnd()*1.4f; y+=srnd()*1.2f; } g_2dz=talk?9:1; float k=talk?1:.55f; cast_img(B_HUD,who,mood,x,y,h,RGBA((int)(255*k),(int)(250*k),(int)(255*MIN(1,k*1.15f)),(int)(255*in_)),false); }
void story_draw(void){
	int S=B_HUD,Z=B_BOT; char b[64];
	if(mode==SM_CHAP){ cam_look(v3(0,1,-5),v3(0,1,0),50,5,0); g_cam.clear=HEX(0x05030f); rectg(S,-14,0,428,240,HEX(0x0a0618),HEX(0x04020a)); static const char*const T[]={"ORDER 67","LAG","SPILT TEA","SYNERGY","YOU MAY ALSO LIKE"}; float k=MIN(1,t*3); g_2dz=2; slant(S,-20,92,440*k,62,0,C_PINK,HEX(0x401080)); snprintf(b,64,"CHAPTER %d",g_ch+1); g_2dz=5; textc(S,F_SM,200,66,1.2f,C_CYAN,b); g_2dz=10; if(t>.2f)textc(S,F_TITLE,200,102,1.7f,WHITE,T[g_ch]); g_2dz=2; if(t>.6f)textc(S,F_MD,200,166,1,C_DIM,g_city[g_ch].name); bottom_bg("CHAPTER",C_PINK); textc(Z,F_BIG,160,86,1,WHITE,g_city[g_ch].name); textwrap(Z,F_MD,40,130,240,1,20,C_DIM,g_city[g_ch].sub,-1); return; }
	if(mode==SM_END){ int e=ST[g_sv.pc].a; cam_look(v3(0,1,-5),v3(0,1,0),50,5,0); g_cam.clear=HEX(0x200008); float k=MIN(1,t*2); rectg(S,-14,0,428,240,cmul(HEX(0x7a0c20),k),HEX(0x080206)); g_2dz=-4; cast_img(S,W_KAI,MO_DEAD,214,14,250,RGBA(255,200,200,(int)(120*k)),false); for(int i=0;i<8;i++)rect(S,-14,fmodf(i*37+g_time*50,260)-10,428,2,RGBA(255,60,90,24)); if(t>.35f)pnl(e,34); g_2dz=1; if(t>1.2f)textc(S,F_SM,200,216,1,C_DIM,"the timeline did not like that"); snprintf(b,64,"BAD END %d / %d",e+1,BADS); bottom_bg(b,C_RED); meme(Z,(e*41+17)%MEMES,104,28,112,112,WHITE); button(12,150,296,48,"REWIND TIME","back to the last choice",t>1,C_PINK); button(12,204,296,30,"MAIN MENU",0,false,C_CYAN); return; }
	if(mode==SM_FIN){ int e=ST[g_sv.pc].a; scene(); g_2dz=-1; rectg(S,-14,0,428,240,RGBA(5,2,20,130),RGBA(5,2,20,220)); g_2dz=3; static const uint8_t W3[4][3]={{W_KAI,W_PIGEON,W_MOTH},{W_VIVI,W_KAI,W_GRANDMA},{W_KAI,W_VIVI,W_PIGEON},{W_KAI,W_ALGO,W_KAI}}; const uint8_t*w=W3[e-BADS]; int mo=e==11?MO_CRAZY:e==10?MO_SMUG:MO_SMILE; float a=MIN(1,t); cast_img(S,w[1],mo,-4,66,190,RGBA(255,255,255,(int)(255*a)),false); cast_img(S,w[2],mo,246,66,190,RGBA(255,255,255,(int)(255*a)),false); g_2dz=7; cast_img(S,w[0],mo,112,42,212,RGBA(255,255,255,(int)(255*a)),false);
		g_2dz=1; rectg(S,-14,130,428,110,RGBA(5,2,20,0),RGBA(5,2,20,250)); if(t<9){ g_2dz=9; textc(S,F_TITLE,200,146,1.25f*MIN(1,370/textw(F_TITLE,1.25f,END_T[e][0])),C_GOLD,END_T[e][0]); g_2dz=3; textwrap(S,F_MD,30,184,340,1,19,WHITE,END_T[e][1],-1); }
		else { static const char*const E[]={"KAI  courier, defendant","VIVI  the reason for the freezer","GRANDMA  lap record since 1987","MOTH-8  ate the credits lamp","CRASHOUT  forklift certified, hugged","LADY LATENCY  will appear shortly","DJ GUTTERLINE  asleep (day 9)","THE HORSE  back in the walls","THE DUCK  was the secret","made by K VIBECODED for KUMOZO","go outside. it is right there."}; for(int i=0;i<LEN(E);i++){ float y=236+i*26-(t-9)*20; if(y<150||y>236)continue; g_2dz=5; textc(S,F_MD,200,y,1,calpha(WHITE,clampf((y-150)/20,0,1)),E[i]); } }
		feed_draw(0,320); return; }
	scene(); const Op*o=mode==SM_SAY?&ST[g_sv.pc]:lastsay>=0?&ST[lastsay]:0; int who=o?o->a:255; g_2dz=-1; rectg(S,-14,0,428,240,RGBA(4,2,16,30),RGBA(4,2,16,140));
	bool lt=who==W_KAI; if(left&&!lt)person(W_KAI,lmood,true,false); if(right>=0&&lt)person(right,rmood,false,false); if(right>=0&&!lt)person(right,rmood,false,who==right); if(left&&lt)person(W_KAI,lmood,true,true);
	if(o){ col k=who<W_N?NCOL[who]:HEX(0xa098d0); int cps=mode==SM_SAY?(int)(t*52):-1; float sc=1.02f,lh=18; int n=textwrap(-1,F_MD,0,0,368,sc,lh,WHITE,o->t,-1); float h=MAX(62,14+n*lh); float y=236-h; g_2dz=3; rectg(S,-14,y,428,h+4,RGBA(14,8,34,232),RGBA(6,3,18,248)); rect(S,-14,y,428,2,k); if(who<W_N){ float w=textw(F_MD,1,NAME[who])+18,x=lt?14:386-w; g_2dz=6; slant(S,x,y-18,w,20,5,k,cmul(k,.7f)); text(S,F_MD,x+11,y-19,1,HEX(0x0a0618),NAME[who]); } g_2dz=4; textwrap(S,F_MD,16,y+6,368,sc,lh,who==255?HEX(0xd8d0f8):WHITE,o->t,cps); if(mode==SM_SAY&&cps>(int)strlen(o->t)){ float q=sinf(g_time*6)*2; textr(S,F_BIG,388,212+q,.5f,k,"v"); } }
	{ clock_str(b); g_2dz=2; rect(S,346,4,48,16,RGBA(6,3,18,170)); textc(S,F_MD,370,2,.95f,WHITE,b); }
	if(mode==SM_OPT){ bottom_bg("YOUR MOVE",C_PINK); for(int i=0;i<nopt;i++){ const char*q=ST[g_sv.pc+i].t; float a=smooth(clampf(t*5-i*.6f,0,1)); button(og.x+(1-a)*330,GY(&og,i),og.w,og.h,q,0,i==osel,(col[]){C_PINK,HEX(0x9040ff),HEX(0x2080ff),HEX(0xff8020)}[i]); } }
	else { bottom_bg("COURT TRANSCRIPT",HEX(0x6040c0)); if(g_sv.pic>=0){ rect(Z,6,26,96,96,WHITE); meme(Z,g_sv.pic,8,28,92,92,WHITE); textc(Z,F_SM,54,123,.9f,C_DIM,"unrelated"); } float y=200; for(int i=1;i<4&&y>24;i++){ if(lg[i]<0||ST[lg[i]].op!=OP_SAY)break; const Op*q=&ST[lg[i]]; int n=textwrap(-1,F_SM,0,0,200,1,13,WHITE,q->t,-1); y-=n*13+16; if(y<24)break; col k=q->a<W_N?NCOL[q->a]:HEX(0x9088b8); text(Z,F_SM,110,y,.9f,k,q->a<W_N?NAME[q->a]:"-"); textwrap(Z,F_SM,110,y+12,200,1,13,cmix(HEX(0xc8c0e8),HEX(0x605888),(i-1)*.45f),q->t,-1); }
		button(8,206,96,30,autoplay?"AUTO: ON":"Y  AUTO",0,autoplay,C_CYAN); button(112,206,96,30,"R  SKIP",0,fast>14,C_PINK); button(216,206,96,30,"START",0,false,HEX(0x8070c0)); }
	if(fade>0){ g_2dz=0; rect(S,-14,0,428,240,RGBA(0,0,0,(int)(255*MIN(1,fade)))); } }
