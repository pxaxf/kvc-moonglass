// Test build: software renderer with the same buckets, matrices and textures as the console. Writes PPM pictures.
#include "../source/game.h"
#include "../source/tex.h"
#include <sys/stat.h>
#include <time.h>
Input in; static uint32_t *tx[TEX_N]; static int tw[TEX_N];
void*plat_alloc(size_t n){return calloc(1,n);} void plat_free(void*p){free(p);} void plat_flush(void*p,size_t n){(void)p;(void)n;}
FILE*plat_open(const char*n){char b[200];snprintf(b,200,"romfs/%s",n);return fopen(b,"rb");}
void*plat_load(const char*n,int*s){FILE*f=plat_open(n);if(!f)return 0;fseek(f,0,2);int z=ftell(f);rewind(f);void*d=malloc(z);*s=fread(d,1,z,f);fclose(f);return d;}
bool plat_save(const void*d,int n){FILE*f=fopen("/tmp/db_save.bin","wb");fwrite(d,1,n,f);fclose(f);return true;} int plat_loadsave(void*d,int n){FILE*f=fopen("/tmp/db_save.bin","rb");if(!f)return 0;n=fread(d,1,n,f);fclose(f);return n;}
static void load(void){ for(int i=0;i<TEX_N;i++){ int n; uint8_t*f=plat_load(tex_files[i],&n); TexFile t; if(!f||!tex_info(f,&t))abort(); uint8_t*d=malloc(t.size); if(!tex_unpack(f,d,t.size))abort(); tw[i]=t.w; tx[i]=malloc(t.w*t.h*4);
	for(int y=0;y<t.h;y++)for(int x=0;x<t.w;x++){ int yy=t.h-1-y,ti=(yy>>3)*(t.w>>3)+(x>>3),m=0; for(int b=0;b<3;b++)m|=((x>>b)&1)<<(2*b)|((yy>>b)&1)<<(2*b+1); int o=ti*64+m; uint32_t c; if(t.fmt==0){uint8_t*p=d+o*4;c=RGBA(p[3],p[2],p[1],p[0]);} else {uint16_t v=((uint16_t*)d)[o]; if(t.fmt==3)c=RGBA((v>>11)*255/31,((v>>5)&63)*255/63,(v&31)*255/31,255); else c=RGBA((v>>12)*17,((v>>8)&15)*17,((v>>4)&15)*17,(v&15)*17);} tx[i][y*t.w+x]=c; }
	free(d);free(f);} }
static float *fb,*zb; static int W,H; typedef struct{float x,y,z,w,u,v,r,g,b,a,k;}P;
static void tri(P*p,int tex,int mode){ // screen space, attributes over w
	float x0=MIN(p[0].x,MIN(p[1].x,p[2].x)),x1=MAX(p[0].x,MAX(p[1].x,p[2].x)),y0=MIN(p[0].y,MIN(p[1].y,p[2].y)),y1=MAX(p[0].y,MAX(p[1].y,p[2].y)); int X0=MAX(0,(int)x0),X1=MIN(W-1,(int)x1),Y0=MAX(0,(int)y0),Y1=MIN(H-1,(int)y1);
	float A=(p[1].x-p[0].x)*(p[2].y-p[0].y)-(p[2].x-p[0].x)*(p[1].y-p[0].y); if(fabsf(A)<1e-6f)return; A=1/A; int tn=tw[tex];
	for(int y=Y0;y<=Y1;y++)for(int x=X0;x<=X1;x++){ float px=x+.5f,py=y+.5f; float b=((px-p[0].x)*(p[2].y-p[0].y)-(p[2].x-p[0].x)*(py-p[0].y))*A,c=((p[1].x-p[0].x)*(py-p[0].y)-(px-p[0].x)*(p[1].y-p[0].y))*A,a=1-b-c; if(a<0||b<0||c<0)continue;
#define I(m) (a*p[0].m+b*p[1].m+c*p[2].m)
		float iw=I(w); int o=y*W+x; if(mode<4&&mode>0){ if(iw<=zb[o])continue; } float w=1/iw; float u=I(u)*w*tn-.5f,v=I(v)*w*tn-.5f; int iu=floorf(u),iv=floorf(v); float fu=u-iu,fv=v-iv; float t[4]={0}; for(int q=0;q<4;q++){ uint32_t c4=tx[tex][(int)clampf(iv+(q>>1),0,tn-1)*tn+(int)clampf(iu+(q&1),0,tn-1)]; float wt=((q&1)?fu:1-fu)*((q>>1)?fv:1-fv); for(int j=0;j<4;j++)t[j]+=((c4>>(8*j))&255)*wt/255; }
		float r=I(r)*w*t[0],g=I(g)*w*t[1],bb=I(b)*w*t[2],al=I(a)*w*t[3],k=I(k)*w; float*d=fb+o*3; float fr=(g_cam.fog&255)/255.f,fg=((g_cam.fog>>8)&255)/255.f,fbb=((g_cam.fog>>16)&255)/255.f;
		if(mode==1){ if(t[3]<.5f)continue; d[0]=r*k+fr*(1-k);d[1]=g*k+fg*(1-k);d[2]=bb*k+fbb*(1-k); zb[o]=iw; }
		else if(mode==3){ d[0]+=r*al*k;d[1]+=g*al*k;d[2]+=bb*al*k; }
		else { if(mode==2)al*=k; d[0]+=(r-d[0])*al;d[1]+=(g-d[1])*al;d[2]+=(bb-d[2])*al; } } }
static void draw(int b,float m[4][4],float eye){ for(int ci=0;ci<g_b[b].nc;ci++){ Cmd*c=&g_b[b].cmd[ci]; Vtx*v=c->mesh?c->mesh->v:g_b[b].v+c->first*4; for(int q=0;q<c->count;q++,v+=4){ P p[4]; for(int i=0;i<4;i++){ Vtx*s=v+i; P*o=p+i; if(b<=B_ADD){ o->x=m[0][0]*s->x+m[0][1]*s->y+m[0][2]*s->z+m[0][3]; o->y=m[1][0]*s->x+m[1][1]*s->y+m[1][2]*s->z+m[1][3]; o->w=m[3][0]*s->x+m[3][1]*s->y+m[3][2]*s->z+m[3][3]; } else { o->x=(s->x-eye*s->z*.6f)/(b==B_BOT?160:200)-1; o->y=1-s->y/120; o->w=1; }
		o->u=s->u;o->v=s->v;o->r=(s->c&255)/255.f;o->g=((s->c>>8)&255)/255.f;o->b=((s->c>>16)&255)/255.f;o->a=(s->c>>24)/255.f; o->k=b>=B_OPQ&&b<=B_ADD?1-clampf((o->w-g_cam.fog0)/(g_cam.fog1-g_cam.fog0),0,1):1; }
		for(int t=0;t<2;t++){ P in3[3]={p[0],p[1+t],p[2+t]},out[4]; int n=0; float nr=b<=B_ADD?g_cam.near:0; for(int i=0;i<3;i++){ P a=in3[i],e=in3[(i+1)%3]; if(a.w>=nr)out[n++]=a; if((a.w>=nr)!=(e.w>=nr)){ float k=(nr-a.w)/(e.w-a.w); P z; for(int j=0;j<11;j++)((float*)&z)[j]=((float*)&a)[j]+(((float*)&e)[j]-((float*)&a)[j])*k; out[n++]=z; } }
			for(int i=0;i<n;i++){ float iw=1/out[i].w; out[i].x=(out[i].x*iw*.5f+.5f)*W; out[i].y=(.5f-out[i].y*iw*.5f)*H; float*f=&out[i].u; for(int j=0;j<7;j++)f[j]*=iw; out[i].w=iw; }
			for(int i=2;i<n;i++){ P z[3]={out[0],out[i-1],out[i]}; tri(z,c->tex,b>=B_HUD?4:b); } } } } }
static void frame(const char*fn,float slider,int scr){ W=scr?320:400;H=240; fb=calloc(W*H*3,4);zb=calloc(W*H,4); float m[4][4]; if(!scr){ for(int i=0;i<W*H;i++)for(int j=0;j<3;j++)fb[i*3+j]=((g_cam.clear>>(8*j))&255)/255.f; eye_matrix(&g_cam,slider,m); for(int b=0;b<=B_HUD;b++)draw(b,m,slider); } else draw(B_BOT,m,0);
	FILE*f=fopen(fn,"wb");fprintf(f,"P6 %d %d 255\n",W,H);for(int i=0;i<W*H*3;i++)fputc((int)(clampf(fb[i],0,1)*255+.5f),f);fclose(f);free(fb);free(zb); }
static void shot(const char*n){ char b[200]; snprintf(b,200,"%s_t.ppm",n); frame(b,0,0); snprintf(b,200,"%s_b.ppm",n); frame(b,0,1); if(getenv("STEREO")){ snprintf(b,200,"%s_l.ppm",n);frame(b,-1,0);snprintf(b,200,"%s_r.ppm",n);frame(b,1,0);} }
int maxq[B_N];
void dbg(int,int);
static void rec(void){ gfx_reset(); game_draw(); for(int b=0;b<B_N;b++){ int n=0; for(int i=0;i<g_b[b].nc;i++)n+=g_b[b].cmd[i].count; if(n>maxq[b])maxq[b]=n; if(g_b[b].nc>=LEN(g_b[b].cmd)||g_b[b].n>=g_b[b].cap-2) fprintf(stderr,"bucket %d full: %d quads %d cmds\n",b,g_b[b].n,g_b[b].nc); } }
// script: lines "frames keys x y tx ty" and "shot name" on stdin
int main(int c,char**v){ load(); for(int i=0;i<B_N;i++)g_b[i].v=calloc((g_b[i].cap=g_cap[i])*4,sizeof(Vtx)); audio_init(); if(c>1&&!strcmp(v[1],"demo"))g_demo=true; game_init(); gfx_reset(); char ln[200]; static int16_t au[1200]; FILE*wav=getenv("WAV")?fopen(getenv("WAV"),"wb"):0; int tick=0;
	while(fgets(ln,200,stdin)&&!g_quit){ char k[64]="",n[100]=""; int fr=0; float x=0,y=0,tx=0,ty=0; if(sscanf(ln,"shot %99s",n)==1){ rec(); shot(n); continue; } if(sscanf(ln,"seed %d",&fr)==1){ g_seed=fr*7919+1; continue; } { int q,z; if(sscanf(ln,"go %d %d",&q,&z)==2){ dbg(q,z); continue; } }
		if(ln[0]=='#'){ fputs(ln,stdout); continue; }
		if(sscanf(ln,"%d %63s %f %f %f %f",&fr,k,&x,&y,&tx,&ty)<1)continue; uint32_t h=0; for(char*q=k;*q;q++)switch(*q){case'a':h|=K_A;break;case'b':h|=K_B;break;case'x':h|=K_X;break;case'y':h|=K_Y;break;case'l':h|=K_L;break;case'r':h|=K_R;break;case'u':h|=K_UP;break;case'd':h|=K_DOWN;break;case'<':h|=K_LEFT;break;case'>':h|=K_RIGHT;break;case's':h|=K_START;break;case'e':h|=K_SELECT;break;case't':h|=K_TOUCH;break;}
		for(int i=0;i<fr;i++){ in.down=h&~in.held; in.up=in.held&~h; in.held=h; in.x=x;in.y=y;in.tx=tx;in.ty=ty; game_step(); if((tick++&31)==0||getenv("REC"))rec(); audio_mix(au,533); if(wav)fwrite(au,4,533,wav); } }
	if(wav)fclose(wav); printf("max quads: sky %d opaque %d alpha %d add %d hud %d bottom %d\n",maxq[0],maxq[1],maxq[2],maxq[3],maxq[4],maxq[5]); return 0; }
