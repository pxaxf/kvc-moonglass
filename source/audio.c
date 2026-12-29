// Sound: effects, engine loops, and music. Music comes from the player's own files on the SD card (MP3 or WAV),
// from tracks packed with the game, or from the built-in loops. A worker decodes ahead into a ring, the sound thread only copies.
#include "audio.h"
#include "plat.h"
#include <dirent.h>
#include <strings.h>
char *strcasestr(const char*,const char*);                         // newlib hides it in this mode
#define MINIMP3_IMPLEMENTATION
#define MINIMP3_NO_SIMD
#define MINIMP3_ONLY_MP3
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#include "minimp3.h"
#pragma GCC diagnostic pop
static const int st[89]={7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767};
static const int8_t ix[8]={-1,-1,-1,-1,2,4,6,8};
static const char *files[]={"title.adp","race1.adp","race2.adp","race3.adp","boss1.adp","boss2.adp","boss3.adp","garage.adp"};
float g_musvol=.75f,g_sfxvol=1;
static int16_t *bank; static uint32_t tab[S_COUNT][2];
static volatile float mspeed=1; static float mspd=1;
#define NV 10
typedef struct { const int16_t*d; uint32_t n; uint32_t pos,step; int vl,vr; } Voice;      // position 20.12
static Voice vo[NV]; static struct{short id;float v,p,r;} q[32]; static volatile int qh,qt;
static volatile float erpm,evol,escr; static float ev,es,er; static uint32_t ep,sp;

// ---------------------------------------------------------------- track list
typedef struct { char file[96]; char name[56]; bool sd; } Track;
static Track trk[MAXTRK]; int g_ntrk; bool g_radio=true; volatile int g_now=-1; volatile int g_nowt;     // g_nowt counts up whenever a new song starts
const char*track_name(int i){ return i>=0&&i<g_ntrk?trk[i].name:""; }
static void nice(char*o,const char*f){ int n=0; for(int i=0;f[i]&&n<54;i++){ unsigned char c=f[i]; if(c=='_')c=' '; o[n++]=c<32||c>126?'?':c; } o[n]=0; char*d=strrchr(o,'.'); if(d)*d=0; }
static void scan(void){
	g_ntrk=0; FILE*l=plat_open("radio.txt"); if(l){ char b[160]; while(g_ntrk<MAXTRK&&fgets(b,160,l)){ b[strcspn(b,"\r\n")]=0; char*t=strchr(b,'|'); if(!t)continue; *t++=0; Track*k=&trk[g_ntrk++]; snprintf(k->file,96,"%.90s",b); snprintf(k->name,56,"%.50s",t); k->sd=false; } fclose(l); }
	DIR*d=opendir(plat_music()); if(!d)return; struct dirent*e; while(g_ntrk<MAXTRK&&(e=readdir(d))){ const char*x=strrchr(e->d_name,'.'); if(e->d_name[0]=='.'||!x||(strcasecmp(x,".mp3")&&strcasecmp(x,".wav"))||strlen(e->d_name)>90)continue; Track*k=&trk[g_ntrk++]; snprintf(k->file,96,"%s",e->d_name); nice(k->name,e->d_name); k->sd=true; } closedir(d); }

// ---------------------------------------------------------------- worker: whatever is wanted becomes 32 kHz stereo in the ring
#define RN 32768
static int16_t *ring; static volatile uint32_t rw,rr; static volatile int want=M_NONE; static volatile bool fout,quiet=true; static volatile int skip; static int cur=-99,group=-1; static FILE*mf; static int kind;     // kind 0 none 1 loop 2 mp3 3 wav
static int blocks,blk; static uint8_t raw[1032]; static int16_t pcm[1152*2+4]; static int pn,srate; static double rpos; static int16_t last[2];
static mp3dec_t*mp; static uint8_t*mb; static int mbn; static long wleft,wstart,wlen; static int wbits,wch,wfmt; static uint32_t bag[(MAXTRK+31)/32];
static void put(int l,int r){ uint32_t w=rw&(RN-1); ring[w*2]=l; ring[w*2+1]=r; __sync_synchronize(); rw++; }
static bool once;
static bool dec_loop(void){ if(blk>=blocks||fread(raw,1,1032,mf)!=1032){ if(once)return false; fseek(mf,16,SEEK_SET); blk=0; if(fread(raw,1,1032,mf)!=1032)return false; } blk++;
	for(int c=0;c<2;c++){ const uint8_t*d=raw+c*516; int p=(int16_t)(d[0]|d[1]<<8),i=d[2]; if(i>88)i=88; int16_t*o=pcm+c; for(int k=0;k<1024;k++){ int n=k&1?d[4+(k>>1)]>>4:d[4+(k>>1)]&15,t=st[i],e=t>>3; if(n&4)e+=t; if(n&2)e+=t>>1; if(n&1)e+=t>>2; p+=n&8?-e:e; if(p>32767)p=32767; if(p<-32768)p=-32768; i+=ix[n&7]; if(i<0)i=0; if(i>88)i=88; *o=p; o+=2; } } pn=1024; return true; }
#define MB 16384
static bool dec_mp3(void){ for(int tries=0;tries<64;tries++){ if(mbn<MB/2){ int n=fread(mb+mbn,1,MB-mbn,mf); if(n>0)mbn+=n; } if(mbn<4)return false; mp3dec_frame_info_t fi; int n=mp3dec_decode_frame(mp,mb,mbn,pcm,&fi); if(fi.frame_bytes<=0){ if(feof(mf))return false; memmove(mb,mb+mbn/2,mbn-mbn/2); mbn-=mbn/2; continue; } mbn-=fi.frame_bytes; memmove(mb,mb+fi.frame_bytes,mbn); if(n>0){ if(fi.channels==1)for(int i=n-1;i>=0;i--)pcm[i*2]=pcm[i*2+1]=pcm[i]; srate=fi.hz; pn=n; return true; } } return false; }
static bool open_wav(void){ uint8_t h[40]; if(fread(h,1,12,mf)!=12||memcmp(h,"RIFF",4)||memcmp(h+8,"WAVE",4))return false; wbits=0; for(int k=0;k<64;k++){ if(fread(h,1,8,mf)!=8)return false; uint32_t n=h[4]|h[5]<<8|h[6]<<16|(uint32_t)h[7]<<24; if(!memcmp(h,"fmt ",4)){ uint32_t m=MIN(n,40); if(fread(h,1,m,mf)!=m)return false; wfmt=h[0]|h[1]<<8; wch=h[2]|h[3]<<8; srate=h[4]|h[5]<<8|h[6]<<16; wbits=h[14]|h[15]<<8; if(wfmt==0xFFFE&&m>=26)wfmt=h[24]|h[25]<<8; fseek(mf,(n-m)+(n&1),SEEK_CUR); } else if(!memcmp(h,"data",4)){ wstart=ftell(mf); wlen=wleft=n; return wbits>=16&&wbits<=32&&wch>=1&&wch<=2&&srate>=8000&&(wfmt==1||(wfmt==3&&wbits==32)); } else fseek(mf,n+(n&1),SEEK_CUR); } return false; }
static bool dec_wav(void){ int bs=wbits/8,fr=bs*wch,n=MIN(1024,wleft/fr); if(n<=0)return false; static uint8_t*b; if(!b)b=malloc(1024*8); n=fread(b,fr,n,mf); if(n<=0)return false; wleft-=n*fr; for(int i=0;i<n;i++)for(int c=0;c<2;c++){ const uint8_t*p=b+i*fr+(c&(wch-1))*bs; int v; if(wfmt==3){ float f; memcpy(&f,p,4); v=clampf(f,-1,1)*32767; } else v=(int16_t)(p[bs-2]|p[bs-1]<<8); pcm[i*2+c]=v; } pn=n; return true; }
static void closef(void){ if(mf)fclose(mf); mf=0; kind=0; pn=0; }
static bool open_track(int i){ closef(); if(i<0||i>=g_ntrk)return false; char b[200]; if(trk[i].sd){ snprintf(b,200,"%s/%s",plat_music(),trk[i].file); mf=fopen(b,"rb"); } else mf=plat_open(trk[i].file); if(!mf)return false; const char*x=strrchr(trk[i].file,'.'); if(x&&!strcmp(x,".adp")){ uint32_t h[4]; if(fread(h,4,4,mf)!=4){ closef(); return false; } blocks=h[3]; blk=0; kind=1; once=true; srate=MIX_RATE; } else if(x&&!strcasecmp(x,".wav")){ if(!open_wav()){ closef(); return false; } kind=3; } else { if(!mp)mp=malloc(sizeof*mp); if(!mb)mb=malloc(MB); if(!mp||!mb){ closef(); return false; } mp3dec_init(mp); mbn=0; kind=2; uint8_t h[10]; if(fread(h,1,10,mf)==10&&!memcmp(h,"ID3",3))fseek(mf,10+((h[6]&127)<<21|(h[7]&127)<<14|(h[8]&127)<<7|(h[9]&127)),SEEK_SET); else rewind(mf); } rpos=0; g_now=i; g_nowt++; return true; }
static bool open_loop(int id){ closef(); g_now=-1; if(id<0)return true; mf=plat_open(files[id]); uint32_t h[4]; if(!mf||fread(h,4,4,mf)!=4){ closef(); return false; } blocks=h[3]; blk=0; kind=1; once=false; srate=MIX_RATE; rpos=0; return true; }
// songs whose file name holds "title", "race" or "boss" play there; the rest is shuffled without repeats
static int choose(int g){ static const char*const tag[]={"[title]","[race]","[boss]"}; int c[MAXTRK],n=0; for(int i=0;i<g_ntrk;i++)if(strcasestr(trk[i].file,tag[g]))c[n++]=i; if(!n)for(int k=0;k<2&&!n;k++){ for(int i=0;i<g_ntrk;i++)if(!(bag[i>>5]>>(i&31)&1)&&!strchr(trk[i].file,'[')&&(i!=g_now||g_ntrk==1))c[n++]=i; if(!n)memset(bag,0,sizeof bag); } if(!n)return g_ntrk?0:-1; static uint32_t s=0x9E3779B9; s^=s<<13;s^=s>>17;s^=s<<5; s+=rw; int i=c[s%n]; bag[i>>5]|=1u<<(i&31); return i; }
static int grp(int id){ return id<0?-1:id==M_TITLE||id==M_GARAGE?0:id>=M_BOSS1&&id<=M_BOSS3?2:1; }
static int asked=-1;
bool music_pump(void){                                                                         // called again and again, does a little work each time
	if(!ring)return false; int w=want; bool own=g_radio&&g_ntrk>0; int key=own&&w>=0?100+grp(w):w; int sk=skip;
	if(key!=cur||sk||asked>=0){ if(!quiet){ fout=true; return false; } int g=grp(w),pick=asked; asked=-1; skip=0; rr=rw; cur=key; group=g; last[0]=last[1]=0; if(own&&w>=0){ for(int t=0;t<4;t++){ if(open_track(pick>=0?pick:choose(g)))break; pick=-1; } if(!mf)open_loop(w); } else open_loop(w); fout=false; }
	if(rw-rr<RN-9000&&kind){ if(pn<=0||rpos>=pn){ if(pn>0){ rpos-=pn; last[0]=pcm[(pn-1)*2]; last[1]=pcm[(pn-1)*2+1]; } pn=0; bool ok=kind==1?dec_loop():kind==2?dec_mp3():dec_wav(); if(!ok){ for(int t=0;t<4;t++)if(open_track(choose(group<0?0:group)))break; if(!mf)open_loop(want); return mf!=0; } }
		double stp=srate/(double)MIX_RATE; while(rpos<pn&&rw-rr<RN-8){ int i=(int)rpos; int f=(rpos-i)*4096; int a0=i?pcm[i*2-2]:last[0],a1=i?pcm[i*2-1]:last[1]; put(a0+(((pcm[i*2]-a0)*f)>>12),a1+(((pcm[i*2+1]-a1)*f)>>12)); rpos+=stp; } return rw-rr<RN/2; }
	return false; }
void music(int id){ want=id; }
void music_next(void){ if(g_radio&&g_ntrk)skip=1; }
void music_play(int i){ asked=i; }
int  music_kind(void){ return kind; }
void music_speed(float s){ mspeed=s; }
void audio_init(void){ int n; uint8_t*d=plat_load("sfx.bin",&n); if(d){ memcpy(tab,d+8,sizeof tab); bank=(int16_t*)(d+8+sizeof tab); } ring=calloc(RN*2,2); scan(); }
void sfx(int id,float vol,float pan,float pitch){ int n=(qh+1)&31; if(n==qt)return; q[qh].id=id;q[qh].v=vol;q[qh].p=pan;q[qh].r=pitch; qh=n; }
void engine_sound(float r,float v,float s){ erpm=r;evol=v;escr=s; }
void audio_mix(int16_t*out,int n){
	static int32_t mx[2*1024]; static float fade=0; static uint32_t fr; if(n>1024)n=1024; memset(mx,0,n*8);
	mspd+=(mspeed-mspd)*.25f; uint32_t step=4096*mspd; bool data=rw-rr>1500;
	if(ring){ if(fout){ if(fade<=0||!data)quiet=true; } else { if(data)quiet=false; }
		for(int i=0;i<n;i++){ if(fout)fade=MAX(0,fade-1/6000.f); else if(!quiet)fade=MIN(1,fade+1/4000.f); if(quiet||rw-rr<3)break; uint32_t p=rr&(RN-1),p2=(rr+1)&(RN-1); int v=256*g_musvol*fade; mx[i*2]+=(ring[p*2]+(((ring[p2*2]-ring[p*2])*(int)fr)>>12))*v>>8; mx[i*2+1]+=(ring[p*2+1]+(((ring[p2*2+1]-ring[p*2+1])*(int)fr)>>12))*v>>8; fr+=step; rr+=fr>>12; fr&=4095; } if(fout&&fade<=0)quiet=true; }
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
void audio_close(void){ closef(); cur=want=M_NONE; }                       // before the files go away
