#include "audio.h"
#include "plat.h"
static const int st[89]={7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767};
static const int8_t ix[8]={-1,-1,-1,-1,2,4,6,8};
static const char *files[]={"title.adp","race1.adp","race2.adp","race3.adp","boss1.adp","boss2.adp","boss3.adp","garage.adp"};
float g_musvol=.75f,g_sfxvol=1;
static int16_t *bank; static uint32_t tab[S_COUNT][2];
static volatile int want=M_NONE; static int cur=M_NONE; static FILE *mf; static int blocks,blk; static float fade; static volatile float mspeed=1; static float mspd=1;
static uint8_t raw[1032]; static int16_t pcm[1025*2]; static uint32_t mpos; static bool have;
#define NV 10
typedef struct { const int16_t*d; uint32_t n; uint32_t pos,step; int vl,vr; } Voice;      // position 20.12
static Voice vo[NV]; static struct{short id;float v,p,r;} q[32]; static volatile int qh,qt;
static volatile float erpm,evol,escr; static float ev,es,er; static uint32_t ep,sp;

void audio_init(void){ int n; uint8_t*d=plat_load("sfx.bin",&n); if(!d)return; memcpy(tab,d+8,sizeof tab); bank=(int16_t*)(d+8+sizeof tab); }
void music(int id){ want=id; }
void music_speed(float s){ mspeed=s; }
void sfx(int id,float vol,float pan,float pitch){ int n=(qh+1)&31; if(n==qt)return; q[qh].id=id;q[qh].v=vol;q[qh].p=pan;q[qh].r=pitch; qh=n; }
void engine_sound(float r,float v,float s){ erpm=r;evol=v;escr=s; }
static void block(void){
	pcm[0]=pcm[2048];pcm[1]=pcm[2049];                          // one sample of overlap for interpolation
	if(fread(raw,1,1032,mf)!=1032||++blk>=blocks){ fseek(mf,16,SEEK_SET); blk=0; }
	for(int c=0;c<2;c++){ const uint8_t*d=raw+c*516; int p=(int16_t)(d[0]|d[1]<<8),i=d[2]; if(i>88)i=88; int16_t*o=pcm+2+c;
		for(int k=0;k<1024;k++){ int n=k&1?d[4+(k>>1)]>>4:d[4+(k>>1)]&15,t=st[i],e=t>>3; if(n&4)e+=t; if(n&2)e+=t>>1; if(n&1)e+=t>>2; p+=n&8?-e:e; if(p>32767)p=32767; if(p<-32768)p=-32768; i+=ix[n&7]; if(i<0)i=0; if(i>88)i=88; *o=p; o+=2; } }
}
void audio_mix(int16_t*out,int n){
	static int32_t mx[2*1024]; if(n>1024)n=1024; memset(mx,0,n*8);
	if(want!=cur){ fade-=n/8000.f; if(fade<=0||cur<0){ if(mf)fclose(mf); mf=0; cur=want; fade=0; if(cur>=0){ mf=plat_open(files[cur]); uint32_t h[4]; if(mf&&fread(h,4,4,mf)==4){ blocks=h[3]; blk=0; mpos=0; have=false; } } } }
	else if(fade<1) fade=MIN(1,fade+n/5000.f);
	mspd+=(mspeed-mspd)*.25f;
	if(mf){ int v=256*g_musvol*MAX(fade,0); uint32_t step=4096*mspd; if(!have){ block(); have=true; }
		for(int i=0;i<n;i++){ uint32_t p=mpos>>12; if(p>=1024){ block(); mpos-=1024<<12; p-=1024; } int f=mpos&4095; const int16_t*s=pcm+p*2;
			mx[i*2]+=(s[0]+(((s[2]-s[0])*f)>>12))*v>>8; mx[i*2+1]+=(s[1]+(((s[3]-s[1])*f)>>12))*v>>8; mpos+=step; } }
	if(bank){
		while(qt!=qh){ int id=q[qt].id; float v=q[qt].v*g_sfxvol,p=clampf(q[qt].p,-1,1); int b=0; for(int i=0;i<NV;i++){ if(!vo[i].d){b=i;break;} if(vo[i].n-(vo[i].pos>>12)<vo[b].n-(vo[b].pos>>12))b=i; }
			vo[b]=(Voice){bank+tab[id][0],tab[id][1],0,(uint32_t)(4096.f*SFX_RATE/MIX_RATE*q[qt].r),(int)(256*v*MIN(1,1-p)),(int)(256*v*MIN(1,1+p))}; qt=(qt+1)&31; }
		for(int k=0;k<NV;k++){ Voice*w=&vo[k]; if(!w->d)continue; for(int i=0;i<n;i++){ uint32_t p=w->pos>>12; if(p+1>=w->n){ w->d=0; break; } int f=w->pos&4095,s=w->d[p]+(((w->d[p+1]-w->d[p])*f)>>12); mx[i*2]+=s*w->vl>>8; mx[i*2+1]+=s*w->vr>>8; w->pos+=w->step; } }
		ev+=(evol*g_sfxvol-ev)*.2f; es+=(escr*g_sfxvol-es)*.3f; er+=(erpm-er)*.35f;
		if(ev>.01f){ const int16_t*d=bank+tab[S_ENGINE][0]; uint32_t L=tab[S_ENGINE][1]<<12,s=4096.f*SFX_RATE/MIX_RATE*er; int v=256*ev; for(int i=0;i<n;i++){ int a=d[ep>>12]*v>>8; mx[i*2]+=a; mx[i*2+1]+=a; ep+=s; if(ep>=L)ep-=L; } }
		if(es>.01f){ const int16_t*d=bank+tab[S_SCREECH][0]; uint32_t L=tab[S_SCREECH][1]<<12,s=4096.f*SFX_RATE/MIX_RATE*(.8f+.3f*es); int v=256*es; for(int i=0;i<n;i++){ int a=d[sp>>12]*v>>8; mx[i*2]+=a; mx[i*2+1]+=a; sp+=s; if(sp>=L)sp-=L; } }
	}
	for(int i=0;i<n*2;i++){ int s=mx[i]; if(s>24000)s=24000+((s-24000)>>2); if(s<-24000)s=-24000+((s+24000)>>2); out[i]=s>32767?32767:s<-32768?-32768:s; }
}

void audio_close(void){ if(mf)fclose(mf); mf=0; cur=want=M_NONE; }                       // before the files go away
