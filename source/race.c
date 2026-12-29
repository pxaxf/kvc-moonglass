// Street racing: arcade drift physics on the track's centre line, traffic, bikers, a rival, meme chips.
#include "state.h"
#include "model.h"
static const col CGLOW[]={HEX(0x28e6ff),HEX(0xff8a30),HEX(0xff2f9a),HEX(0x50f0c0),HEX(0xb070ff),HEX(0xff2850)},CLITE[]={HEX(0xff3560),HEX(0xff3a24),HEX(0xff2f8a),HEX(0xff3030),HEX(0xc070ff),HEX(0xffdc48)};
// body and wheels of any vehicle; J holds the wheel centres
static void vehicle(int id,const Fr*m,float steer,float wh,float spec){
	float d=len(sub(m->p,g_cam.eye)); const Model*md=d<(id==MD_CAR0?9.f:8.f)*(g_detail==2?1:g_detail==1?.75f:0)?&g_md[id]:&g_mdlo[id]; Fr b[5]; b[0]=*m; int n=MIN(4,md->nj/3); for(int i=0;i<n;i++){ V3 c=v3(md->J[i*3],md->J[i*3+1],md->J[i*3+2]); Fr w=mov(*m,c.x,c.y,c.z); if(c.z>0&&steer)w=rotY(w,steer); w=rotX(w,-wh); b[1+i]=bind_fix(w,c); } draw_model(md,b,1+n,0,0,spec); }
void car_draw(const Fr*m0,int st,float steer,float wh,float brake,float sl){
	Fr m=*m0; col g=CGLOW[st],L=CLITE[st]; float lamp=.85f+.55f*fmaxf(0,sinf(m.p.z*.15f+m.p.x*.15f)); vehicle(MD_CAR0+st,&m,steer*.45f,wh,lamp);      // passing street lamps sweep over the paint
	V3 c=fpt(&m,0,.06f,0),r=mul(m.r,2.5f),f=mul(m.f,3.6f); quad3(B_ADD,TEX_FX,add(sub(c,r),f),add(add(c,r),f),sub(add(c,r),f),sub(sub(c,r),f),fx_uv(FX_GLOW),calpha(g,.55f));
	c=fpt(&m,0,.05f,9); r=mul(m.r,3.6f); f=mul(m.f,7.5f); quad3(B_ADD,TEX_FX,add(sub(c,r),f),add(add(c,r),f),sub(add(c,r),f),sub(sub(c,r),f),fx_uv(FX_GLOW),RGBA(255,240,210,70));
	for(int s=-1;s<=1;s+=2) sprite(fpt(&m,s*.55f,.80f,-2.25f),.62f+brake*.7f,FX_GLOW,calpha(L,.32f+.4f*brake));
	if(sl>0){ float a=(1-sl)*3.4f-1.7f; V3 h=fpt(&m,0,1.25f,.2f);                       // diagonal swing: a glowing fan behind the blade
		#define SW(x,R) add(h,add(add(mul(m.r,sinf(x)*(R)),mul(m.f,cosf(x)*(R)*.8f)),mul(m.u,(.55f-.75f*sinf(x))*(R)*.33f)))
		for(int i=0;i<9;i++){ float x=a-i*.17f,y=a-(i+1)*.17f; if(y<-1.9f)break; float k=1-i/9.f,k2=1-(i+1)/9.f; col c=cmix(C_CYAN,WHITE,k*.6f); quad3c(B_ADD,TEX_FX,SW(x,4.4f),SW(y,4.4f),SW(y,1.5f),SW(x,1.5f),UV_SOLID,calpha(c,k*.95f),calpha(c,k2*.95f),calpha(C_CYAN,0),calpha(C_CYAN,.15f*k)); beam(SW(x,4.4f),SW(y,4.4f),.10f,calpha(WHITE,k),calpha(WHITE,k2)); }
		beam(h,SW(a,4.5f),.14f,WHITE,WHITE); beam(h,SW(a,4.5f),.38f,calpha(C_CYAN,.6f),calpha(C_CYAN,.6f)); sprite(SW(a,4.5f),.8f,FX_FLARE,C_CYAN); }
}
// ---------------------------------------------------------------- state
enum { V_VAN, V_TAXI, V_TRUCK, V_BIKE };
typedef struct { uint8_t on,kind,state,hue; float s,d,v,t; int meme; V3 p,vel; float a,b,wa,wb; } Car;   // state 0 driving, 1 flying, 2 cut in half
typedef struct { V3 p,v; float t,life,size; col c; uint8_t fx; } Part;
#define NC 14
#define NP 120
#define NCOIN 260
static Car car[NC]; static Part part[NP]; static int pn;
static struct { float s,d; uint8_t kind,got; } coin[NCOIN]; static int ncoin;
static struct { V3 a,b; float t; } skid[56]; static int skn; static V3 lastsk[2]; static bool sking;
static struct { V3 p; float yaw,vyaw,v,s,d,slip,wheel; int dr; float drt,drd,drpts,boost,steer,brake,slash,slashcd,hitcd,stun; } P;
static struct { float s,d,v,slip,wheel,lag,lost; } Rv;
typedef struct { float s,d,yaw,vyaw,v,tm; V3 p; int walls; } Hist; static Hist hi[32]; static int hin,hic; static float ghost_; static V3 ghostp; static float ghosty,chatt,lagcd; static bool late; static uint32_t rseed; static bool keepseed;
static const City *ct; static float limit,tm,count,cam_yaw,cam_y,cam_roll,bestdrift; static int score,walls,coins,likes0,phase; static float endt; static float spawn; static int lastplace; static float autos;
Result g_res;

static void puff(V3 p,V3 v,float life,float size,col c,int fx){ Part*q=&part[pn=(pn+1)%NP]; *q=(Part){p,v,0,life,size,c,fx}; }
static void sparks(V3 p,int n,col c){ for(int i=0;i<n;i++) puff(p,v3(srnd()*7,frnd()*6,srnd()*7),.25f+frnd()*.35f,.10f+.12f*frnd(),c,FX_SPARK); }
void race_start(int c){
	ct=&g_city[c]; if(!keepseed)rseed=g_seed; keepseed=false; g_seed=rseed; if(g_built!=c)track_build(c); set_lights(city_at(c,g_hour)); hin=hic=0; ghost_=0; chatt=14+frnd()*8; late=false; lagcd=0; memset(&Rv,0,sizeof Rv); memset(car,0,sizeof car); memset(part,0,sizeof part); memset(skid,0,sizeof skid); memset(&P,0,sizeof P); sking=false;
	Samp q=track_at(30); P.p=mad(q.p,q.r,2.6f); P.yaw=P.vyaw=q.yaw; P.s=30; P.d=2.6f; Rv.s=33; Rv.d=-2.6f; Rv.v=0; Rv.slip=0;
	limit=ct->limit; tm=0; count=3.6f; cam_yaw=q.yaw; cam_y=q.p.y; cam_roll=0; bestdrift=0; score=walls=coins=0; likes0=g_sv.stat[ST_LIKES]; phase=0; endt=0; spawn=4; lastplace=2; autos=0; g_energy=MAX(g_energy,30);
	ncoin=0; float L=track_len(); for(float s=130;s<L-120&&ncoin<NCOIN-8;){ float d=srnd()*(ct->hw-2.6f),d2=srnd()*(ct->hw-2.6f); int n=5+irnd(3); bool gold=frnd()<.28f; for(int i=0;i<n&&ncoin<NCOIN;i++){ coin[ncoin].s=s+i*5.5f; coin[ncoin].d=mixf(d,d2,smooth(i/(float)(n-1))); coin[ncoin].kind=gold&&i==n-1; coin[ncoin++].got=0; } s+=70+frnd()*60; }
	ui_reset(); music(ct->music); engine_sound(.6f,.4f,0); pieces_reset(); { const City*q=city_at(c,g_hour); mat_build(q->n1,q->n2,q->amb,q->skyb); }
}
// ---- save in the middle of a race
typedef struct { uint32_t seed; typeof(P) p; typeof(Rv) r; float tm,cy,yy,best,energy; int score,walls,coins,likes0,place; uint8_t got[(NCOIN+7)/8]; Car car[NC]; } RSave;
int race_save(void*d){ if(phase!=1)return 0; _Static_assert(sizeof(RSave)<=SNAPMAX,"snapshot too big"); RSave*o=d; memset(o,0,sizeof*o); o->seed=rseed;o->p=P;o->r=Rv;o->tm=tm;o->cy=cam_yaw;o->yy=cam_y;o->best=bestdrift;o->energy=g_energy;o->score=score;o->walls=walls;o->coins=coins;o->likes0=likes0;o->place=lastplace; for(int i=0;i<ncoin;i++)if(coin[i].got)o->got[i>>3]|=1<<(i&7); memcpy(o->car,car,sizeof car); return sizeof*o; }
bool race_load(const void*d,int n){ if(n!=sizeof(RSave))return false; const RSave*o=d; int c=g_ch; rseed=o->seed; keepseed=true; race_start(c); P=o->p;Rv=o->r;tm=o->tm;cam_yaw=o->cy;cam_y=o->yy;bestdrift=o->best;g_energy=o->energy;score=o->score;walls=o->walls;coins=o->coins;likes0=o->likes0;lastplace=o->place; for(int i=0;i<ncoin;i++)coin[i].got=o->got[i>>3]>>(i&7)&1; memcpy(car,o->car,sizeof car); for(int i=0;i<NC;i++)if(car[i].meme<0||car[i].meme>=MEMES)car[i].meme=0; phase=1; count=0; return P.s>=0&&P.s<=track_len(); }
static float vmax(void){ return 47.f+g_sv.up[UP_ENGINE]*2.2f; }
static int place(void){ return Rv.s>P.s?2:1; }
static void drift_end(bool bad){
	if(!P.dr) return; if(!bad&&P.drd>18){ int pts=(int)P.drpts; score+=pts; if(P.drd>bestdrift)bestdrift=P.drd; if(P.drd>=300)ach(0); P.boost=clampf(P.drt*.45f,.25f,1.5f); char b[64]; snprintf(b,64,"%s",J(J_DRIFT)); pop(b,P.drd>70?P_GOLD:P_CYAN,P.drd>70?1.f:.8f); if(P.drd>70){ sfx(irnd(3)?S_V_DRIFT:S_V_SHEESH,.8f,0,1); random_meme(.55f); } sfx(S_NITRO,.5f,0,1.2f); }
	P.dr=0; P.drt=P.drd=P.drpts=0; }
static void wallhit(float side,float sev){
	if(sev>2.2f&&P.hitcd<=0){ P.hitcd=.5f; walls++; g_sv.stat[ST_WALLS]++; if(g_sv.stat[ST_WALLS]>=25)ach(1); P.v*=clampf(1-sev*.028f,.45f,.95f); shake(MIN(1,sev*.07f)); sfx(S_CRASH,clampf(sev*.09f,.3f,1),side*.6f,.9f+frnd()*.2f); drift_end(true);
		if(sev>6){ pop(J(J_CRASH),P_RED,.9f); if(irnd(3)==0)sfx((int[]){S_V_WALL,S_V_BRUH,S_V_SKILL,S_WOMP}[irnd(4)],.8f,0,1); random_meme(.5f); if(irnd(3)==0)RADIO(R_WALL); } }
	V3 q=mad(P.p,dirv(P.yaw),.5f); Samp t=track_at(P.s); sparks(add(mad(q,t.r,side*1.0f),v3(0,.6f,0)),sev>2?8:1,RGBA(255,200,90,255)); }
static void demo_input(void){
	Samp a=track_at(P.s+P.v*.55f+6); V3 d=sub(mad(a.p,a.r,clampf(-a.k*60,-2.5f,2.5f)),P.p); float want=atan2f(d.x,d.z); float e=wrapa(want-(P.dr?P.vyaw+P.slip*.3f:P.yaw)); in.x=clampf(e*3.2f,-1,1); in.held=K_A; in.down=0;
	float k=0; for(float x=0;x<45;x+=9)k=MAX(k,fabsf(track_at(P.s+x).k)); float kn=0; for(float x=2;x<26;x+=6)kn+=track_at(P.s+x).k/4; bool hard=fabsf(kn)>.021f&&P.v>18; float vs=k>.004f?sqrtf((hard||P.dr?62.f:34.f)/k):99; if(P.v>vs+2&&!P.dr)in.held|=K_B; if(P.v>vs+7)in.held=K_B; if(hard||(P.dr&&fabsf(kn)>.010f)){ in.held|=K_R; if(!P.dr)in.x=kn>0?.6f:-.6f; else { float err=wrapa(want-P.vyaw)*P.dr; in.x=P.dr*clampf(err*3.f+(fabsf(kn)*P.v-1.1f)*.9f,-1,1); } } if(k<.006f&&g_energy>60)in.held|=K_L; for(int i=0;i<NC;i++)if(car[i].on&&car[i].kind==V_BIKE&&fabsf(car[i].s-P.s)<5&&P.slashcd<=0)in.down|=K_X; }

#ifdef HOST
static bool dumb(void){ static int v=-1; if(v<0)v=getenv("DUMB")!=0; return v; }
#else
#define dumb() false
#endif
static void step_player(float dt){
	Samp t=track_at(P.s); float st=clampf(in.x*1.08f,-1,1); if(in.held&K_LEFT)st=-1; if(in.held&K_RIGHT)st=1; if(phase!=1)st=phase==2?clampf(wrapa(t.yaw-P.yaw)*3-P.d*.1f,-1,1):0; P.steer+=(st-P.steer)*MIN(1,dt*11);
	bool gas=in.held&K_A,brk=in.held&K_B,dk=in.held&K_R,nit=(in.held&K_L)&&g_energy>1; if(phase==2){gas=false;brk=true;dk=nit=false;} if(phase==0){gas=brk=dk=nit=false;}
	if(P.stun>0){P.stun-=dt;gas=nit=false;}
	float vm=vmax(),ac=(12.5f+g_sv.up[UP_ENGINE])*(1-P.v/vm); if(gas)P.v+=ac*dt; else P.v-=(1.5f+P.v*.05f)*dt; if(brk)P.v-=(P.dr?9:24)*dt; P.v+=clampf(-(track_at(P.s+4).p.y-t.p.y)*1.2f,-1.5f,3.f)*dt;
	if(nit){ g_energy=MAX(0,g_energy-(26-g_sv.up[UP_BATTERY]*3)*dt); P.v+=(vm*1.38f-P.v)*1.3f*dt; if(in.down&K_L){ sfx(S_NITRO,1,0,1); if(irnd(2))pop(J(J_NITRO),P_CYAN,.8f); } }
	if(P.boost>0){ P.boost-=dt; P.v+=(vm*1.22f-P.v)*1.6f*dt; } P.v=clampf(P.v,0,vm*1.4f);
	float grip=1+g_sv.up[UP_TIRES]*.07f, as=g_sv.assist?.56f:.30f; float kv=clampf(t.k*P.v,-1.35f,1.35f);                                  // how fast the road turns
	if(!P.dr){ float yr=P.steer*(1.62f*grip)*clampf(P.v/14,0,1)/(1+P.v*.018f); P.yaw+=(yr+kv*as)*dt; P.vyaw+=kv*as*dt; P.vyaw+=wrapa(P.yaw-P.vyaw)*MIN(1,dt*8.5f*grip);
		if(phase==1&&P.v>15&&fabsf(P.steer)>.28f&&(((in.down&K_R))||(dk&&P.drt<=0)||((in.down&K_B)&&P.v>24))){ P.dr=P.steer>0?1:-1; P.yaw+=P.dr*.16f; P.drt=P.drd=P.drpts=0; sfx(S_WHOOSH,.5f,0,1.3f); } }
	else { float sl=wrapa(P.yaw-P.vyaw)*P.dr, in_=P.steer*P.dr;                                                      // in_: + steering into the corner
		float want=.42f+.42f*in_; if(!dk)want-=.10f; if(brk)want+=.1f; sl+=(want-sl)*MIN(1,dt*3.4f); sl=clampf(sl,-.05f,1.05f);
		float vr=P.dr*(.30f+2.05f*sl)*grip*(P.v>12?1:P.v/12)/(1+P.v*.0075f); P.vyaw+=(vr*.86f+kv*as*.55f)*dt; P.yaw=P.vyaw+sl*P.dr; P.v-=P.v*sl*sl*.13f*dt;
		P.drt+=dt; P.drd+=P.v*dt; float edge=ct->hw-1.f-fabsf(P.d); float mult=1; if(edge<1.2f&&P.d*P.dr>0){ mult=2; P.vyaw+=P.dr*.25f*dt; if(((int)(g_time*3))%4==0&&frnd()<.05f)pop("GUTTER LINE x2",P_GOLD,.6f); }
		P.drpts+=P.v*sl*dt*9*mult; add_energy((5+13*sl)*mult*dt);
		if(sl<.10f&&P.drt>.25f||P.v<11||(!dk&&!gas&&P.drt>.4f)) drift_end(P.v<11); }
	P.slip=wrapa(P.yaw-P.vyaw); P.wheel+=P.v*dt*3; P.brake=brk?1:0;
	V3 mv=mul(dirv(P.vyaw),P.v*dt); P.p=add(P.p,mv); float den=1-P.d*t.k; P.s+=dot(mv,t.f)/MAX(.3f,den); P.s=clampf(P.s,12,track_len()-6); t=track_at(P.s); V3 o=sub(P.p,t.p); P.s+=dot(o,t.f)*.5f; t=track_at(P.s); P.d=dot(sub(P.p,t.p),t.r);
	float lim=ct->hw-.55f; if(fabsf(P.d)>lim){ float sd=P.d>0?1:-1; float sev=P.v*sinf(wrapa(P.vyaw-t.yaw))*sd; P.p=mad(P.p,t.r,(sd*lim)-P.d); P.d=sd*lim; float rel=wrapa(P.vyaw-t.yaw); if(rel*sd>0){ P.vyaw=t.yaw-rel*.22f; P.yaw=P.vyaw+P.slip*.5f; if(!P.dr)P.yaw=P.vyaw; } wallhit(sd,MAX(0,sev)); P.v*=1-.35f*dt; }
	P.p.y=t.p.y; if(P.hitcd>0)P.hitcd-=dt;
	// tyre marks and smoke
	if(P.dr||(brk&&P.v>20)){ Fr m=yawf(P.p,P.yaw); V3 w[2]={fpt(&m,-.8f,.04f,-1.3f),fpt(&m,.8f,.04f,-1.3f)}; if(sking&&len(sub(w[0],lastsk[0]))>1.6f){ for(int i=0;i<2;i++){ skid[skn].a=lastsk[i];skid[skn].b=w[i];skid[skn].t=2.2f; skn=(skn+1)%LEN(skid);lastsk[i]=w[i]; } } if(!sking){lastsk[0]=w[0];lastsk[1]=w[1];sking=true;}
		if(frnd()<.5f){ int i=irnd(2); puff(add(w[i],v3(0,.42f,0)),add(mul(dirv(P.vyaw),P.v*.25f),v3(srnd(),1.4f+frnd(),srnd())),.6f,.38f+frnd()*.3f,calpha(cmix(WHITE,P.drd>120?C_GOLD:P.drd>60?C_PINK:C_CYAN,.55f),.34f),FX_SMOKE); } } else sking=false;
	if(nit||P.boost>0){ Fr m=yawf(P.p,P.yaw); for(int i=-1;i<=1;i+=2)puff(fpt(&m,i*.45f,.4f,-2.3f),add(mul(dirv(P.vyaw),P.v*.7f),v3(srnd()*.6f,srnd()*.4f,srnd()*.6f)),.16f,.42f,nit?RGBA(60,200,255,230):RGBA(255,150,60,220),FX_GLOW); }
	// sword out of the window
	if(P.slash>0)P.slash-=dt*3.6f; if(P.slashcd>0)P.slashcd-=dt; if((in.down&K_X)&&P.slashcd<=0&&phase==1){ P.slash=1;P.slashcd=.42f; sfx(S_SLASH1+irnd(3),.8f,0,1); }
	engine_sound(.75f+P.v/vm*1.5f+(nit?.35f:0)-(P.dr?.12f:0),phase==0?.35f:.42f,P.dr?clampf(.25f+P.slip*P.slip,0,.6f):brk&&P.v>18?.3f:0);
}
static void spawn_car(void){
	for(int i=0;i<NC;i++)if(!car[i].on){ Car*c=&car[i]; memset(c,0,sizeof*c); c->on=1; c->s=P.s+150+frnd()*50; if(c->s>track_len()-90){c->on=0;return;} int bikes=0; for(int j=0;j<NC;j++)bikes+=car[j].on&&car[j].kind==V_BIKE; c->kind=irnd(100)<(bikes<2?30:0)?V_BIKE:irnd(3); c->d=((int[]){-1,0,1}[irnd(3)])*ct->hw*.58f; c->v=c->kind==V_BIKE?30:13+frnd()*7; c->hue=irnd(4); c->meme=irnd(MEMES); return; } }
static void launch(Car*c,int st){ Samp t=track_at(c->s); c->state=st; c->t=0; c->p=add(mad(t.p,t.r,c->d),v3(0,1,0)); c->a=t.yaw; c->b=0; V3 d=dirv(P.vyaw); c->vel=add(add(mul(d,P.v*(st==1?1.15f:.55f)),v3(0,st==1?9+frnd()*5:5,0)),mul(t.r,(c->d>P.d?1:-1)*(3+frnd()*5))); c->wa=srnd()*6; c->wb=3+frnd()*6;
	if(st==2){ static const uint8_t VM[]={MD_VAN,MD_TAXI,MD_TRUCK,MD_BIKE}; const Model*md=&g_mdcut[VM[c->kind]]; Fr b[5]; Fr m=yawf(mad(t.p,t.r,c->d),t.yaw); for(int i=0;i<5;i++)b[i]=m; Piece*p=piece_from_model(md,b,0); if(p){ p->vel=c->vel; V3 q=fpt(&p->m,p->mid.x,p->mid.y,p->mid.z); V3 n=norm(add(add(v3(0,1,0),mul(t.r,srnd()*.9f)),mul(t.f,srnd()*.4f))); pieces_cut(n,dot(n,q),4.5f); n=norm(add(add(mul(t.r,1),v3(0,srnd()*.6f,0)),mul(t.f,srnd()*.5f))); pieces_cut(n,dot(n,q),3.f); } c->on=0; } }
static void step_traffic(float dt){
	if(phase==1&&(spawn-=dt)<=0){ spawn_car(); spawn=1.1f+frnd()*1.2f; }
	for(int i=0;i<NC;i++){ Car*c=&car[i]; if(!c->on)continue; c->t+=dt;
		if(c->state){ c->vel.y-=20*dt; c->p=mad(c->p,c->vel,dt); c->a+=c->wa*dt; c->b+=c->wb*dt; if(c->t>2.2f)c->on=0; if(c->state==1&&frnd()<.3f)puff(c->p,v3(0,1,0),.4f,.6f,RGBA(255,140,50,200),FX_GLOW); continue; }
		float dsd=c->s-P.s; if(dsd<-40||c->s>track_len()-30){ c->on=0; continue; }
		if(c->kind==V_BIKE){ float ts=dsd>22?P.v*.72f+3:P.v+(1.5f-dsd)*1.4f; if(dsd>22&&dsd<90)ts=MIN(ts,30); c->v+=(ts-c->v)*MIN(1,dt*2.5f); if(fabsf(dsd)<16){ float side=c->d>P.d?1:-1; float td=clampf(P.d+side*2.9f,-ct->hw+1,ct->hw-1); c->d=approach(c->d,td,5*dt); }
			if(fabsf(dsd)<4){ c->b+=dt; if(c->b>1.5f){ if(fabsf(c->d-P.d)<3.6f&&P.hitcd<=0){ P.hitcd=.6f; P.v*=.72f; g_energy=MAX(0,g_energy-12); shake(.6f); sfx(S_HIT2,1,0,1); pop("HE HIT YOU WITH A PIPE",P_RED,.7f); } c->b=-1.2f; } } else c->b=0; }
		c->s+=c->v*dt;
		float lo=c->kind==V_TRUCK?5.2f:c->kind==V_BIKE?3.2f:4.4f; dsd=c->s-P.s; float dd=c->d-P.d;
		if(P.slash>.35f&&dsd>-3.5f&&dsd<7&&fabsf(dd)<4.4f){ launch(c,2); score+=c->kind==V_BIKE?1500:700; add_energy(c->kind==V_BIKE?22:10); sfx(S_SLICE,1,dd*.2f,1); sfx(S_HIT2,.7f,0,1); pop(J(J_SLASH),P_PINK,.9f); shake(.25f); Samp t=track_at(P.s+dsd); { V3 sp=add(mad(t.p,t.r,c->d),v3(0,1,0)); sparks(sp,18,RGBA(255,170,60,255)); } random_meme(.3f); continue; }
		if(fabsf(dsd)<lo&&fabsf(dd)<1.75f&&phase==1){ bool strong=(in.held&K_L&&g_energy>1)||P.boost>0||P.v-c->v>26; launch(c,1); sfx(S_CRASH,1,0,1); shake(strong?.5f:.8f); g_sv.stat[ST_YEET]++; if(g_sv.stat[ST_YEET]>=30)ach(7); if(strong){ score+=900; pop(J(J_YEET),P_GOLD,1); if(irnd(2))sfx(S_V_YEET,.9f,0,1); P.v*=.93f; } else { P.v*=.62f; drift_end(true); pop(J(J_CRASH),P_RED,.8f); } Samp t=track_at(c->s); sparks(add(mad(t.p,t.r,c->d),v3(0,1,0)),16,RGBA(255,200,90,255)); random_meme(.35f); continue; }
		if(c->kind!=V_BIKE&&c->a==0&&dsd<0&&dsd>-4){ c->a=1; if(fabsf(dd)<3.1f&&P.v-c->v>10){ score+=300; add_energy(5); sfx(S_WHOOSH,.9f,dd*.3f,1); pop(J(J_NEAR),P_WHITE,.6f); } }
	}
}
// ---- D-Pad: the two lag tricks for the road
static void lagtricks(float dt){
	if(lagcd>0)lagcd-=dt; if(ghost_>0)ghost_-=dt; static int k; if(phase==1&&++k%6==0){ hi[hin]=(Hist){P.s,P.d,P.yaw,P.vyaw,P.v,tm,P.p,walls}; hin=(hin+1)%32; if(hic<32)hic++; }
	if(phase!=1||lagcd>0)return; bool u=(in.down&K_UP)||tapped(3,112,42,42),d=(in.down&K_DOWN)||tapped(47,112,42,42);
	if(u){ if(g_energy<40){ pop("NEED 40 ENERGY",P_RED,.6f); sfx(S_UIBACK,.7f,0,1); } else if(Rv.lag<=0){ g_energy-=40; lagcd=.6f; Rv.lag=2.2f; Rv.lost=0; pop("HIS WIFI JUST DIED",P_CYAN,.9f); sfx(S_LASER,.8f,0,.4f); sfx(S_WHOOSH,.7f,0,.5f); } }
	else if(d){ if(g_energy<30){ pop("NEED 30 ENERGY",P_RED,.6f); sfx(S_UIBACK,.7f,0,1); } else if(hic>=8){ int b=MIN(hic,26); Hist*h=&hi[(hin-b+64)%32]; g_energy-=30; lagcd=1; ghost_=.8f; ghostp=P.p; ghosty=P.yaw; float back=tm-h->tm; P.p=h->p;P.s=h->s;P.d=h->d;P.yaw=h->yaw;P.vyaw=h->vyaw;P.v=MAX(h->v,16);P.dr=0;P.drt=P.drd=P.drpts=0; walls=h->walls; tm=MAX(0,tm-back); hic=0; hin=0; cam_yaw=P.vyaw; sking=false; P.hitcd=.8f; for(int i=0;i<NC;i++)if(car[i].on&&fabsf(car[i].s-P.s)<16)car[i].on=0; pop("ROLLBACK. NOTHING HAPPENED.",P_PINK,.85f); sfx(S_WHOOSH,1,0,.6f); sfx(S_V_BRUH,.7f,0,1); g_flash=.5f; g_flashc=C_PINK; ach(17); } } }
static void step_rival(float dt){ if(phase==0)return; if(Rv.lag>0){ Rv.lost+=Rv.v*dt; Rv.lag-=dt; if(Rv.lag<=0){ Rv.s=MIN(Rv.s+Rv.lost*.35f,track_len()-20); pop("RUBBERBANDED",P_WHITE,.6f); sfx(S_WHOOSH,.6f,0,1.7f); } return; } Samp t=track_at(Rv.s+Rv.v*.5f); int c=ct-g_city; float vt=MIN(46.f+c*1.1f,sqrtf((30.f+c*2)/MAX(.004f,fabsf(t.k)))); float gap=Rv.s-P.s; vt*=gap>70?.80f:gap>25?.93f:gap<-90?1.36f:gap<-35?1.2f:gap<-12?1.08f:1; if(phase==2)vt=0; Rv.v+=clampf(vt-Rv.v,-16*dt,9*dt); Rv.s=MIN(Rv.s+Rv.v*dt,track_len()-14); float want=clampf(t.k*150,-ct->hw+2,ct->hw-2); for(int i=0;i<NC;i++)if(car[i].on&&!car[i].state&&car[i].s>Rv.s&&car[i].s<Rv.s+26&&fabsf(car[i].d-want)<2.6f)want=car[i].d>0?car[i].d-4.5f:car[i].d+4.5f; if(fabsf(gap)<5&&fabsf(want-P.d)<2.2f)want=P.d+(Rv.d>P.d?2.3f:-2.3f); Rv.d=approach(Rv.d,clampf(want,-ct->hw+1.2f,ct->hw-1.2f),4.5f*dt); Rv.slip+=(clampf(t.k*24,-.85f,.85f)-Rv.slip)*MIN(1,4*dt); Rv.wheel+=Rv.v*dt*3;
	if(fabsf(gap)<4.1f&&fabsf(Rv.d-P.d)<1.8f&&P.hitcd<=0&&phase==1){ P.hitcd=.35f; float s=P.d>Rv.d?1:-1; Samp q=track_at(P.s); P.p=mad(P.p,q.r,s*.4f); Rv.d-=s*.8f; if(gap>0)P.v*=.9f; else Rv.v*=.9f; sfx(S_HIT2,.7f,0,1.2f); shake(.25f); } }
int race_step(void){
	const float dt=1/60.f; if(g_demo){ demo_input(); if(dumb()){ in.held&=~K_L; in.down&=~K_X; if(!P.dr&&frnd()<.5f)in.held&=~K_R; in.x=clampf(in.x+sinf(g_time*2.3f)*.25f,-1,1); } else if(phase==1&&irnd(500)==0)in.down|=irnd(3)?K_UP:K_DOWN; } tm+=phase==1?dt:0;
	if(phase==0){ float a=count; count-=dt; if((int)a!=(int)count&&count>0&&count<3)sfx(S_BEEP,.9f,0,1); if(count<=0){ phase=1; sfx(S_GO,1,0,1); sfx(S_AIRHORN,.5f,0,1); pop("SEND IT",P_GOLD,1.2f); RADIO(R_START); P.boost=in.held&K_A?.6f:0; } }
	pieces_step(dt); lagtricks(dt); step_player(dt); step_traffic(dt); step_rival(dt);
	for(int i=0;i<ncoin;i++)if(!coin[i].got&&fabsf(coin[i].s-P.s)<2.4f&&fabsf(coin[i].d-P.d)<1.8f){ coin[i].got=1; if(coin[i].kind){ int id=irnd(MEMES); for(int k=0;k<MEMES&&meme_has(id);k++)id=(id+1)%MEMES; meme_get(id); pop_meme(id); score+=1000; add_energy(12); sfx(S_WIN,.6f,0,1.2f); } else { coins++; score+=50; add_energy(1.5f); sfx(S_COIN,.45f,0,1+.02f*(coins%12)); } }
	for(int i=0;i<NP;i++){ Part*q=&part[i]; if(q->t>=q->life)continue; q->t+=dt; q->p=mad(q->p,q->v,dt); if(q->fx==FX_SPARK)q->v.y-=16*dt; } for(int i=0;i<LEN(skid);i++)if(skid[i].t>0)skid[i].t-=dt;
	if(phase==1){ int p=place(); if(p!=lastplace&&tm>4){ if(p==1){ pop("OVERTAKE. HE'S HIM.",P_GOLD,.8f); sfx(S_AIRHORN,.5f,0,1); if(irnd(2))RADIO(R_AHEAD); } else { pop("L + OVERTAKEN",P_RED,.8f); if(irnd(2))RADIO(R_BEHIND); } } lastplace=p;
		autos-=dt; if(autos<=0){ autos=7+frnd()*9; random_meme(.8f); }
		if((chatt-=dt)<=0){ chatt=20+frnd()*14; RADIO(R_MID); } if(!late&&limit-tm<10&&limit-tm>9){ late=true; RADIO(R_LATE); } float left=limit-tm; if(left<10&&(int)(left+dt)!=(int)left)sfx(S_ALARM,.3f,0,1); if(left<=0){ phase=3; endt=0; engine_sound(.6f,.2f,0); sfx(S_V_DEAD,1,0,1); sfx(S_WOMP,.9f,0,1); }
		if(P.s>track_len()-60){ phase=2; endt=0; drift_end(false); g_res=(Result){0}; g_res.win=place()==1; if(g_demo)printf("gap %+.0f m, ",P.s-Rv.s); score+=(int)(MAX(0,limit-tm)*150)+(g_res.win?4000:0); g_res.time=tm; g_res.walls=walls; g_res.score=score; g_res.drift=(int)bestdrift; g_res.place=place(); g_res.likes=g_sv.stat[ST_LIKES]-likes0; if(!walls)ach(2); int x=score; g_res.rank=x>38000?'S':x>27000?'A':x>18000?'B':x>10000?'C':'D'; int c=ct-g_city; if(g_sv.best[c]<=0||tm<g_sv.best[c])g_sv.best[c]=tm; pop(g_res.win?"MASSIVE W":"SECOND. FIRST LOSER.",g_res.win?P_GOLD:P_PINK,1.2f); sfx(g_res.win?S_V_W:S_V_L,1,0,1); sfx(S_WIN,.7f,0,1); } }
	if(phase>=2){ endt+=dt; if(phase==3)P.v*=.97f; if(endt>(phase==2?3.f:2.6f)){ engine_sound(1,0,0); return phase==2?R_WON:R_LOST; } }
	float ty=P.vyaw+P.slip*.38f; cam_yaw+=wrapa(ty-cam_yaw)*MIN(1,dt*7); cam_y+=(P.p.y-cam_y)*MIN(1,dt*9); cam_roll+=(-P.slip*.09f-P.steer*.015f-cam_roll)*MIN(1,dt*5);
	feed_step(FEED_GAME); return R_RUN;
}
// ---------------------------------------------------------------- picture
static void draw_vehicle(Car*c){
	Samp t=track_at(c->s); Fr m; if(c->state){ m=yawf(c->p,c->a); m=rotX(m,c->b); m=mov(m,0,-1,0); } else m=yawf(mad(t.p,t.r,c->d),t.yaw); if(!cam_sees(m.p,6))return; float far=dot(sub(m.p,g_cam.eye),g_cam.f);
	static const col vc[]={HEX(0xc84878),HEX(0x3890b0),HEX(0xb08830),HEX(0x7860c0)}; col b=vc[c->hue]; int nh=c->state==2?2:1;
	static const uint8_t VM[]={MD_VAN,MD_TAXI,MD_TRUCK,MD_BIKE}; (void)b; (void)nh;
	if(c->state!=2){ if(c->kind!=V_TAXI&&c->kind!=V_BIKE)g_tint=cmix(vc[c->hue],WHITE,.45f); Fr q=m; if(c->kind==V_BIKE&&!c->state)q=rotZ(m,.06f*sinf(g_time*3+c->hue)); vehicle(VM[c->kind],&q,0,c->s*3,1); g_tint=WHITE;
		if(c->kind==V_BIKE&&!c->state){ float sw=clampf(c->b*2-1,0,2)*.9f; float sd=P.d>c->d?1:-1; V3 h0=fpt(&m,sd*.32f,1.15f,.3f),h1=fpt(&m,sd*(.55f+sw*.7f),2.3f-sw*.9f,.3f); beam(h0,h1,.08f,WHITE,C_RED); if(c->b>.7f)sprite(h1,.8f,FX_FLARE,C_GOLD); }
		if((c->kind==V_VAN||c->kind==V_TRUCK)&&far<120){ int tx; UV u=meme_uv(c->meme,&tx); float w=c->kind==V_TRUCK?.98f:.60f,y0=c->kind==V_TRUCK?1.04f:.62f,z=c->kind==V_TRUCK?-3.245f:-2.145f; quad3(B_OPQ,tx,fpt(&m,-w,y0+2*w,z),fpt(&m,w,y0+2*w,z),fpt(&m,w,y0,z),fpt(&m,-w,y0,z),u,WHITE); } }
	if(c->state!=1||1){ if(c->kind!=V_BIKE&&!c->state) for(int s=-1;s<=1;s+=2)sprite(fpt(&m,s*.7f,.75f,c->kind==V_TRUCK?-3.35f:-2.3f),.6f,FX_GLOW,RGBA(255,50,60,150)); }
}
void race_draw(void){
	Samp t=track_at(P.s); float sp=P.v/vmax(); const City*dc=city_at(ct-g_city,g_hour); static float tun; tun+=(((t.flag&SEG_TUNNEL)?1:0)-tun)*.08f; for(int i=0;i<3;i++)g_day[i]*=1-.6f*tun; g_day[3]+=(1-g_day[3])*tun; set_lights(dc); g_cam.fog=dc->fog; g_cam.clear=dc->skyb; g_cam.fog0=dc->fog0; g_cam.fog1=dc->fog1*(g_detail==2?1:g_detail==1?.8f:.62f);
	V3 cp=P.p; cp.y=cam_y; float cy_=cam_yaw,dist=5.7f+sp*.7f,hi=2.1f; if(phase==0){ float k=smooth(count/3.6f); cy_+=k*2.6f; dist+=k*1.5f; hi-=k*.9f; } if(phase==2){ float k=smooth(endt/1.6f); cy_+=k*2.4f; hi-=k*1.1f; }
	V3 d=dirv(cy_); V3 eye=add(mad(cp,d,-dist),v3(0,hi,0)); V3 at=add(mad(cp,d,7),v3(0,phase==1?.95f:1.f,0)); if(phase!=1)at=add(mad(cp,d,phase==0?mixf(7,0,smooth(count/3.6f)):7-7*smooth(endt)),v3(0,1,0)); eye=add(eye,v3(srnd()*g_shake*.22f,srnd()*g_shake*.16f,srnd()*g_shake*.22f));
	float e2=dot(sub(eye,t.p),t.r),lm=ct->hw+1.2f; if(fabsf(e2)>lm&&(t.flag&SEG_TUNNEL||ct->theme==2)) eye=mad(eye,t.r,(e2>0?lm:-lm)-e2);
	cam_look(eye,at,58+sp*14+(P.boost>0||((in.held&K_L)&&g_energy>1&&phase==1)?7:0),8,cam_roll);
	sky_draw(dc,g_time); int si=P.s/STEP; track_draw(MAX(0,si-2),(int)(g_cam.fog1/STEP)+2);
	Fr m=yawf(P.p,P.yaw); m=rotZ(m,-P.steer*.03f+(P.dr?P.slip*.07f:0)); m=rotX(m,P.brake?-.015f:.008f); car_draw(&m,0,P.dr?-P.slip*1.1f:P.steer,P.wheel,P.brake,MAX(0,P.slash));
	{ Samp q=track_at(Rv.s); Fr r=yawf(mad(q.p,q.r,Rv.d),q.yaw+Rv.slip); if(cam_sees(r.p,4)&&Rv.s>P.s-14&&!(Rv.lag>0&&((int)(g_time*18)%3==0))){ if(Rv.lag>0){ int fr=(int)(Rv.lag*20)%8; for(int i=0;i<3;i++){ float a=(fr+i*2.7f)*PI/4; sprite(add(r.p,v3(cosf(a)*.7f,2.9f+sinf(a)*.7f,0)),.42f-.09f*i,FX_GLOW,WHITE); } r.p.x+=srnd()*.12f; } car_draw(&r,1+(int)(ct-g_city),-Rv.slip,Rv.wheel,0,0); if(fabsf(Rv.slip)>.25f&&frnd()<.4f)puff(fpt(&r,srnd()*.8f,.2f,-1.6f),v3(srnd(),1,srnd()),.5f,.6f,RGBA(255,255,255,60),FX_SMOKE); } }
	if(ghost_>0&&((int)(ghost_*30)&1)){ Fr g=yawf(ghostp,ghosty); g_tint=C_PINK; vehicle(MD_CAR0,&g,0,0,1); g_tint=WHITE; }
	for(int i=0;i<NC;i++)if(car[i].on)draw_vehicle(&car[i]);
	pieces_draw();
	for(int i=0;i<ncoin;i++)if(!coin[i].got&&coin[i].s>P.s-8&&coin[i].s<P.s+110){ Samp q=track_at(coin[i].s); V3 p=add(mad(q.p,q.r,coin[i].d),v3(0,1.f+.12f*sinf(g_time*4+i),0)); if(!cam_sees(p,1))continue; if(coin[i].kind){ int tx; UV u=meme_uv(i*7,&tx); sprite2(B_OPQ,p,.75f,.75f,.15f*sinf(g_time*3),tx,u,WHITE); sprite(p,1.7f,FX_GLOW,calpha(C_GOLD,.6f)); } else { float w=fabsf(cosf(g_time*5+i*.4f)); Fr f=yawf(p,g_time*3.4f+i*.4f); (void)w; draw_model(coin[i].s<P.s+30?&g_md[MD_COIN]:&g_mdlo[MD_COIN],&f,1,0,0,1.3f); sprite(p,.62f,FX_GLOW,calpha(C_GOLD,.28f)); } }
	for(int i=0;i<LEN(skid);i++)if(skid[i].t>0){ V3 a=skid[i].a,b=skid[i].b; V3 s=mul(norm(cross(v3(0,1,0),sub(b,a))),.16f); col k=calpha(HEX(0x08060c),MIN(1,skid[i].t)*.6f); quad3(B_ALPHA,TEX_FX,sub(a,s),add(a,s),add(b,s),sub(b,s),UV_SOLID,k); }
	for(int i=0;i<NP;i++){ Part*q=&part[i]; if(q->t>=q->life)continue; float k=q->t/q->life; if(q->fx==FX_SMOKE)sprite2(B_ALPHA,q->p,q->size*(1+k*2.4f),q->size*(1+k*2.4f),i,TEX_FX,fx_uv(FX_SMOKE),calpha(q->c,(q->c>>24)/255.f*(1-k))); else if(q->fx==FX_SPARK)beam(q->p,mad(q->p,q->v,.045f),q->size*.5f,q->c,calpha(q->c,0)); else sprite(q->p,q->size*(1-k*.6f),q->fx,calpha(q->c,(q->c>>24)/255.f*(1-k))); }
	if(ct->rain&&!(t.flag&SEG_TUNNEL)) for(int i=0;i<46;i++){ float z=1.5f+(i%12)*1.1f; float ph=fmodf(i*.377f+g_time*2.6f,1.f); V3 p=mad(mad(mad(g_cam.eye,g_cam.f,z),g_cam.r,(fmodf(i*.618f,1.f)*2-1)*z*1.3f),g_cam.u,(1-ph*2)*z*.8f); V3 v=add(v3(.05f,-.55f,0),mul(dirv(P.vyaw),-P.v*.012f)); beam(p,add(p,v),.012f+z*.0012f,RGBA(170,200,255,70),RGBA(170,200,255,10)); }
	if(sp>.92f) for(int i=0;i<14;i++){ float a=i*2.4f+floorf(g_time*20)*1.7f,ph=fmodf(i*.31f+g_time*3,1.f); V3 p=mad(mad(mad(g_cam.eye,g_cam.f,10-ph*7),g_cam.r,cosf(a)*3.6f),g_cam.u,sinf(a)*2.3f); beam(p,mad(p,g_cam.f,2.4f),.02f,RGBA(200,230,255,90),RGBA(200,230,255,0)); }
	// ---- top screen display
	int S=B_HUD; char b[64]; g_2dz=1.5f;
	if(phase==1||phase==3){
		slant(S,4,3,146,35,6,RGBA(10,6,24,215),RGBA(10,6,24,190)); slant(S,300,3,98,34,6,RGBA(10,6,24,190),RGBA(10,6,24,215)); snprintf(b,64,"%d",place()); text(S,F_TITLE,16,5,1.25f,place()==1?C_GOLD:C_PINK,b); text(S,F_MD,place()==1?33:43,5,.8f,WHITE,place()==1?"st":"nd"); snprintf(b,64,"%+d m",(int)(P.s-Rv.s)); text(S,F_SM,72,5,1.05f,WHITE,b); text(S,F_SM,70,20,.95f,HEX(0xc0b8e8),ct->rival);
		float left=MAX(0,limit-tm); snprintf(b,64,"%05.2f",left); slant(S,158,4,88,26,6,RGBA(10,6,24,200),RGBA(10,6,24,200)); textc(S,F_TITLE,203,5,.9f,left<10&&((int)(g_time*6)&1)?C_RED:WHITE,b);
		snprintf(b,64,"%06d",score); textr(S,F_TITLE,394,4,.75f,WHITE,b); { char q[24]; clock_str(b); snprintf(q,24,"AURA   %s",b); textr(S,F_SM,394,22,.95f,HEX(0xc8c0f0),q); }
		slant(S,290,196,106,40,6,RGBA(10,6,24,170),RGBA(10,6,24,215)); snprintf(b,64,"%d",(int)(P.v*3.75f)); textr(S,F_TITLE,366,196,1.25f,WHITE,b); text(S,F_SM,369,210,.85f,C_DIM,"km/h"); bar(S,296,226,96,6,P.v/(vmax()*1.35f),C_CYAN,C_PINK);
		slant(S,2,205,124,31,6,RGBA(10,6,24,200),RGBA(10,6,24,170)); text(S,F_SM,10,205,1,C_CYAN,"ENERGY"); bar(S,8,222,110,9,g_energy/100,C_PINK,C_CYAN);
		slant(S,140,232,120,4,0,RGBA(255,255,255,50),RGBA(255,255,255,50)); rect(S,140+120*P.s/track_len()-2,229,4,9,C_CYAN); rect(S,140+120*Rv.s/track_len()-1,230,3,7,C_RED);
		if(P.dr&&P.drt>.2f){ g_2dz=5; snprintf(b,64,"%d m",(int)P.drd); col k=P.drd>120?C_GOLD:P.drd>60?C_PINK:C_CYAN; textc(S,F_BIG,200,30,.62f+.10f*MIN(1,P.drt),k,b); snprintf(b,64,"+%d",(int)P.drpts); textr(S,F_MD,176,33,.8f,WHITE,b); }
	}
	if(phase==0){ g_2dz=9; int n=ceilf(count); if(count<3){ snprintf(b,64,"%d",n); textc(S,F_TITLE,200,70,3.2f*(1-.25f*(n-count)),n==1?C_PINK:WHITE,b); } g_2dz=3; slant(S,14,186,250,44,12,RGBA(10,6,24,220),RGBA(10,6,24,0)); text(S,F_TITLE,30,187,.95f,WHITE,ct->name); text(S,F_SM,28,212,1,C_CYAN,ct->sub); }
	if(phase==3){ g_2dz=6; rect(S,0,90,400,56,RGBA(20,0,10,200)); textc(S,F_BIG,200,96,1.2f,C_RED,"TIME'S UP. SO IS YOUR AURA."); }
	if(phase==2){ g_2dz=6; textc(S,F_TITLE,200,196,1.1f,C_CYAN,"ARRIVED"); }
	g_2dz=0;
	// ---- lower screen: left strip with the map and the lag tricks, right the feed
	feed_draw(92,228); int B=B_BOT; rect(B,0,0,92,240,HEX(0x0a0818)); rect(B,91,0,1,240,C_PINK);
	{ float x0=1e9f,x1=-1e9f,z0=1e9f,z1=-1e9f; for(int i=0;i<T_n;i+=6){ V3 p=T[i].p; x0=MIN(x0,p.x);x1=MAX(x1,p.x);z0=MIN(z0,p.z);z1=MAX(z1,p.z); } float sc=MIN(76/(x1-x0),82/(z1-z0)); 
#define MX(p) 46+((p).x-(x0+x1)/2)*sc
#define MY(p) 62-((p).z-(z0+z1)/2)*sc
		for(int i=0;i+6<T_n;i+=6)line2(B,MX(T[i].p),MY(T[i].p),MX(T[i+6].p),MY(T[i+6].p),2.4f,i*STEP<P.s?HEX(0x5a2a70):C_CYAN); V3 e=T[T_n-1].p; rect(B,MX(e)-3,MY(e)-3,6,6,C_GOLD); Samp q=track_at(Rv.s); rect(B,MX(q.p)-2,MY(q.p)-2,4,4,C_RED); rect(B,MX(P.p)-3,MY(P.p)-3,6,6,WHITE); }
	snprintf(b,64,"%d chips",coins); textc(B,F_SM,46,2,1,C_GOLD,b);
	lag_button(3,112,IC_CAR,"UP",40,Rv.lag>0); lag_button(47,112,IC_ROLL,"DOWN",30,ghost_>0);
	{ static const char*const H[5][2]={{"A","gas"},{"B","brake"},{"R","drift"},{"L","nitro"},{"X","slash"}}; for(int i=0;i<5;i++)key_hint(B,6,160+i*16,H[i][0],H[i][1]); }
}
