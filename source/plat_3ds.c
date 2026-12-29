// Nintendo 3DS side: citro3d renderer with one picture per eye, input, sound output, SD card.
#include <3ds.h>
#include <citro3d.h>
#include <sys/stat.h>
#include "game.h"
#include "tex.h"
#include "model.h"
#include "track.h"
#include "vshader_shbin.h"
#include "mshader_shbin.h"
Input in;
void *plat_alloc(size_t n){ return linearAlloc(n); } void plat_free(void*p){ linearFree(p); }
void plat_flush(void*p,size_t n){ GSPGPU_FlushDataCache(p,n); }
FILE*plat_open(const char*n){ char b[64]; snprintf(b,64,"romfs:/%s",n); return fopen(b,"rb"); }
void*plat_load(const char*n,int*s){ FILE*f=plat_open(n); if(!f)return 0; fseek(f,0,SEEK_END); int z=ftell(f); rewind(f); void*d=malloc(z); if(d)*s=fread(d,1,z,f); fclose(f); return d; }
#define SAVE "sdmc:/3ds/driftblade/save.bin"
static bool save_now_(const void*d,int n){ mkdir("sdmc:/3ds",0777); mkdir("sdmc:/3ds/driftblade",0777); FILE*f=fopen(SAVE ".new","wb"); if(!f)return false; bool ok=fwrite(d,1,n,f)==(size_t)n; ok&=fclose(f)==0; if(ok){ remove(SAVE); ok=rename(SAVE ".new",SAVE)==0; } return ok; }
const char*plat_music(void){ return "sdmc:/3ds/driftblade/music"; }
#define SVB 8192
static uint8_t svbuf[SVB],svwork[SVB]; static volatile int svlen; static LightLock svlock; static LightEvent svev; static Thread svthr; static volatile bool svrun;
void plat_save(const void*d,int n){ if(n>SVB)return; if(!svthr){ save_now_(d,n); return; } LightLock_Lock(&svlock); memcpy(svbuf,d,n); svlen=n; LightLock_Unlock(&svlock); LightEvent_Signal(&svev); }
static void svthread(void*u){ (void)u; for(;;){ bool stop=!svrun; LightLock_Lock(&svlock); int n=svlen; if(n)memcpy(svwork,svbuf,n); svlen=0; LightLock_Unlock(&svlock); if(n){ save_now_(svwork,n); continue; } if(stop)return; LightEvent_Wait(&svev); } }
static void save_start(void){ mkdir("sdmc:/3ds",0777); mkdir("sdmc:/3ds/driftblade",0777); mkdir(plat_music(),0777); LightLock_Init(&svlock); LightEvent_Init(&svev,RESET_ONESHOT); svrun=true; s32 pr=0x30; svcGetThreadPriority(&pr,CUR_THREAD_HANDLE); svthr=threadCreate(svthread,0,16*1024,pr+4,-2,false); }
void plat_save_wait(void){ if(!svthr)return; svrun=false; LightEvent_Signal(&svev); threadJoin(svthr,U64_MAX); threadFree(svthr); svthr=0; }
int plat_loadsave(void*d,int n){ FILE*f=fopen(SAVE,"rb"); if(!f)f=fopen(SAVE ".new","rb"); if(!f)return 0; n=fread(d,1,n,f); fclose(f); return n; }

int lz4_unpack_file(const char*n,uint8_t**o){ int z; uint8_t*f=plat_load(n,&z); if(!f)return 0; int u; memcpy(&u,f,4); *o=linearAlloc(u); int r=*o?lz4_block(f+8,z-8,*o,u):0; free(f); return r; }
#define MODEL_CULL GPU_CULL_FRONT_CCW
static C3D_Tex tex[TEX_N],mtex[2]; static shaderProgram_s mprog; static C3D_AttrInfo ai[2]; static int m_mvp,m_view,m_eye,m_fog,m_tint,m_bones; static C3D_RenderTarget*top[2],*bot; static DVLB_s*dvlb; static shaderProgram_s prog; static int u_mvp,u_fog; static u16*idx; static Vtx*dyn[2]; static int flip; static int lasttex;
static bool load_tex(int i){                                                                 // unpacks straight into the texture, only the one in video memory needs a copy
	int n; uint8_t*f=plat_load(tex_files[i],&n); TexFile t; if(!f||!tex_info(f,&t))return false; C3D_Tex*x=&tex[i];
	C3D_TexInitParams p={ t.w,t.h,t.levels-1,(GPU_TEXCOLOR)t.fmt,GPU_TEX_2D,i==TEX_CITY }; uint8_t*d=NULL; bool vr=false; if(p.onVram){ d=linearAlloc(t.size); vr=d&&C3D_TexInitWithParams(x,NULL,p); if(!vr&&d){ linearFree(d); d=NULL; } }
	if(!vr){ p.onVram=false; if(!C3D_TexInitWithParams(x,NULL,p))return false; } uint8_t*o=vr?d:C3D_Tex2DGetImagePtr(x,0,NULL); bool ok=tex_unpack(f,o,t.size); free(f); if(!ok)return false;
	if(vr){ GSPGPU_FlushDataCache(d,t.size); int q=0,bpp=t.fmt==0?4:2; for(int l=0;l<t.levels;l++){ C3D_TexLoadImage(x,d+q,GPU_TEXFACE_2D,l); q+=(t.w>>l)*(t.h>>l)*bpp; } linearFree(d); } C3D_TexFlush(x);
	C3D_TexSetFilter(&tex[i],GPU_LINEAR,GPU_LINEAR); if(t.levels>1)C3D_TexSetFilterMipmap(&tex[i],GPU_LINEAR); C3D_TexSetWrap(&tex[i],GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE); return true; }
static void gfx_start(void){
	C3D_Init(C3D_DEFAULT_CMDBUF_SIZE*2); u32 tf=GX_TRANSFER_FLIP_VERT(0)|GX_TRANSFER_OUT_TILED(0)|GX_TRANSFER_RAW_COPY(0)|GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8)|GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8)|GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO);
	for(int i=0;i<2;i++){ top[i]=C3D_RenderTargetCreate(240,400,GPU_RB_RGBA8,GPU_RB_DEPTH24_STENCIL8); C3D_RenderTargetSetOutput(top[i],GFX_TOP,i?GFX_RIGHT:GFX_LEFT,tf); } bot=C3D_RenderTargetCreate(240,320,GPU_RB_RGBA8,-1); C3D_RenderTargetSetOutput(bot,GFX_BOTTOM,GFX_LEFT,tf);
	dvlb=DVLB_ParseFile((u32*)vshader_shbin,vshader_shbin_size); shaderProgramInit(&prog); shaderProgramSetVsh(&prog,&dvlb->DVLE[0]); C3D_BindProgram(&prog); u_mvp=shaderInstanceGetUniformLocation(prog.vertexShader,"mvp"); u_fog=shaderInstanceGetUniformLocation(prog.vertexShader,"fogp");
	C3D_AttrInfo*a=&ai[0]; AttrInfo_Init(a); AttrInfo_AddLoader(a,0,GPU_FLOAT,3); AttrInfo_AddLoader(a,1,GPU_FLOAT,2); AttrInfo_AddLoader(a,2,GPU_UNSIGNED_BYTE,4); C3D_SetAttrInfo(a);
	a=&ai[1]; AttrInfo_Init(a); AttrInfo_AddLoader(a,0,GPU_FLOAT,3); AttrInfo_AddLoader(a,1,GPU_BYTE,4); AttrInfo_AddLoader(a,2,GPU_UNSIGNED_BYTE,4); AttrInfo_AddLoader(a,3,GPU_UNSIGNED_BYTE,4);
	DVLB_s*md=DVLB_ParseFile((u32*)mshader_shbin,mshader_shbin_size); shaderProgramInit(&mprog); shaderProgramSetVsh(&mprog,&md->DVLE[0]);
#define UL(n) shaderInstanceGetUniformLocation(mprog.vertexShader,n)
	m_mvp=UL("mvp");m_view=UL("view");m_eye=UL("eye");m_fog=UL("fogp");m_tint=UL("tint");m_bones=UL("bones"); for(int i=0;i<2;i++){ C3D_TexInit(&mtex[i],256,128,GPU_RGBA8); C3D_TexSetFilter(&mtex[i],GPU_LINEAR,GPU_LINEAR); C3D_TexSetWrap(&mtex[i],GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE); }
	int mq=0,tot=0; for(int i=0;i<B_N;i++){ mq=MAX(mq,g_cap[i]); tot+=g_cap[i]; } idx=linearAlloc(mq*12); for(int i=0;i<mq;i++){ static const u8 q[6]={0,1,2,0,2,3}; for(int k=0;k<6;k++)idx[i*6+k]=i*4+q[k]; } GSPGPU_FlushDataCache(idx,mq*12); for(int i=0;i<2;i++)dyn[i]=linearAlloc(tot*4*sizeof(Vtx)); C3D_CullFace(GPU_CULL_NONE);
}
static void begin_record(void){ Vtx*v=dyn[flip]; for(int i=0;i<B_N;i++){ g_b[i].v=v; g_b[i].cap=g_cap[i]; v+=g_cap[i]*4; } gfx_reset(); models_reset(); }
static int daymode;
// stage 1: daylight on the city (picture x daylight + picture x lamps), and weaker neon glow by day
static void daylight(int b,const Cmd*c){ int m=c->mesh?b==B_OPQ&&c->tex==TEX_CITY?1:b==B_ADD?2:0:0; if(m==daymode)return; daymode=m; C3D_TexEnv*e=C3D_GetTexEnv(1); C3D_TexEnvInit(e); if(m==1){ C3D_TexEnvSrc(e,C3D_RGB,GPU_TEXTURE0,GPU_CONSTANT,GPU_PREVIOUS); C3D_TexEnvFunc(e,C3D_RGB,GPU_MULTIPLY_ADD); C3D_TexEnvColor(e,RGBA((int)(clampf(g_day[0],0,1)*255),(int)(clampf(g_day[1],0,1)*255),(int)(clampf(g_day[2],0,1)*255),255)); } if(m==2){ C3D_TexEnvSrc(e,C3D_Alpha,GPU_PREVIOUS,GPU_CONSTANT,0); C3D_TexEnvFunc(e,C3D_Alpha,GPU_MODULATE); C3D_TexEnvColor(e,RGBA(255,255,255,(int)(clampf(g_day[3],0,1)*255))); } }
static void state(int b){
	C3D_TexEnv*e=C3D_GetTexEnv(0); C3D_TexEnvInit(e); C3D_TexEnvSrc(e,C3D_Both,GPU_TEXTURE0,GPU_PRIMARY_COLOR,0); C3D_TexEnvFunc(e,C3D_Both,GPU_MODULATE); C3D_TexEnvInit(C3D_GetTexEnv(1)); C3D_TexEnvInit(C3D_GetTexEnv(2));
	daymode=-1; if(b==B_OPQ){ e=C3D_GetTexEnv(2); C3D_TexEnvInit(e); C3D_TexEnvSrc(e,C3D_RGB,GPU_PREVIOUS,GPU_CONSTANT,GPU_PRIMARY_COLOR); C3D_TexEnvOpRgb(e,GPU_TEVOP_RGB_SRC_COLOR,GPU_TEVOP_RGB_SRC_COLOR,GPU_TEVOP_RGB_SRC_ALPHA); C3D_TexEnvFunc(e,C3D_RGB,GPU_INTERPOLATE); C3D_TexEnvColor(e,g_cam.fog); }
	bool world=b>=B_OPQ&&b<=B_ADD; C3D_DepthTest(world,GPU_GREATER,b==B_OPQ?GPU_WRITE_ALL:GPU_WRITE_COLOR);
	if(b==B_OPQ)C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_ONE,GPU_ZERO,GPU_ONE,GPU_ZERO); else C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_SRC_ALPHA,b==B_ADD?GPU_ONE:GPU_ONE_MINUS_SRC_ALPHA,GPU_ONE,GPU_ZERO);
	float iv=1.f/(g_cam.fog1-g_cam.fog0); C3D_FVUnifSet(GPU_VERTEX_SHADER,u_fog,g_cam.fog0,world?iv:0,b==B_ADD?1:0,b==B_OPQ||b==B_ALPHA?1:0); lasttex=-1; }
static void draw(int b){ if(!g_b[b].nc)return; state(b); for(int i=0;i<g_b[b].nc;i++){ Cmd*c=&g_b[b].cmd[i]; daylight(b,c); if(c->tex!=lasttex){ C3D_TexBind(0,&tex[c->tex]); lasttex=c->tex; } const Vtx*v=c->mesh?c->mesh->v:g_b[b].v+c->first*4; C3D_BufInfo*bi=C3D_GetBufInfo(); BufInfo_Init(bi); BufInfo_Add(bi,v,sizeof(Vtx),3,0x210); C3D_SetBufInfo(bi); C3D_DrawElements(GPU_TRIANGLES,c->count*6,C3D_UNSIGNED_SHORT,idx); } }
static void set2d(float w,float eye){ C3D_Mtx t; Mtx_Zeros(&t); t.r[0].y=-1/120.f; t.r[0].w=1; t.r[1].x=-2/w; t.r[1].z=2/w*eye*.6f; t.r[1].w=1; t.r[2].w=-.5f; t.r[3].w=1; C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,u_mvp,&t); }
static void set3d(float eye){ float m[4][4]; eye_matrix(&g_cam,eye,m); C3D_Mtx t; for(int i=0;i<4;i++){ C3D_FVec*r=&t.r[i]; const float*s=i==0?m[1]:i==1?m[0]:m[i]; float g=i==1?-1:1; r->x=s[0]*g; r->y=s[1]*g; r->z=s[2]*g; r->w=s[3]*g; } C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,u_mvp,&t); }
static void upload_materials(void){ if(!g_matnew)return; g_matnew=false; for(int t=0;t<2;t++){ u32*o=mtex[t].data; const uint32_t*src=t?g_mats:g_matd; for(int y=0;y<128;y++)for(int x=0;x<256;x++){ int yy=127-y,m=0; for(int b=0;b<3;b++)m|=((x>>b)&1)<<(2*b)|((yy>>b)&1)<<(2*b+1); o[((yy>>3)*32+(x>>3))*64+m]=__builtin_bswap32(src[y*256+x]); } C3D_TexFlush(&mtex[t]); } }
static void draw_models(float s){
	if(!g_nmc)return; C3D_BindProgram(&mprog); C3D_SetAttrInfo(&ai[1]); C3D_TexBind(0,&mtex[0]); C3D_TexBind(1,&mtex[1]); C3D_DepthTest(true,GPU_GREATER,GPU_WRITE_ALL); C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_ONE,GPU_ZERO,GPU_ONE,GPU_ZERO); C3D_CullFace(MODEL_CULL);
	float m[4][4]; eye_matrix(&g_cam,s,m); C3D_FVec*u=C3D_FVUnifWritePtr(GPU_VERTEX_SHADER,m_mvp,4); for(int i=0;i<4;i++){ const float*q=i==0?m[1]:i==1?m[0]:m[i]; float g=i==1?-1:1; u[i]=FVec4_New(q[0]*g,q[1]*g,q[2]*g,q[3]*g); }
	C3D_FVUnifSet(GPU_VERTEX_SHADER,m_view,g_cam.r.x,g_cam.r.y,g_cam.r.z,0); C3D_FVUnifSet(GPU_VERTEX_SHADER,m_view+1,g_cam.u.x,g_cam.u.y,g_cam.u.z,0); C3D_FVUnifSet(GPU_VERTEX_SHADER,m_view+2,g_cam.f.x,g_cam.f.y,g_cam.f.z,0); C3D_FVUnifSet(GPU_VERTEX_SHADER,m_eye,g_cam.eye.x,g_cam.eye.y,g_cam.eye.z,1); C3D_FVUnifSet(GPU_VERTEX_SHADER,m_fog,g_cam.fog0,1.f/(g_cam.fog1-g_cam.fog0),0,0);
	C3D_TexEnv*e=C3D_GetTexEnv(0); C3D_TexEnvInit(e); C3D_TexEnvSrc(e,C3D_RGB,GPU_TEXTURE0,GPU_PRIMARY_COLOR,0); C3D_TexEnvFunc(e,C3D_RGB,GPU_MODULATE);
	e=C3D_GetTexEnv(2); C3D_TexEnvInit(e); C3D_TexEnvSrc(e,C3D_RGB,GPU_PREVIOUS,GPU_CONSTANT,GPU_PRIMARY_COLOR); C3D_TexEnvOpRgb(e,GPU_TEVOP_RGB_SRC_COLOR,GPU_TEVOP_RGB_SRC_COLOR,GPU_TEVOP_RGB_SRC_ALPHA); C3D_TexEnvFunc(e,C3D_RGB,GPU_INTERPOLATE); C3D_TexEnvColor(e,g_cam.fog);
	int lb=-1; for(int i=0;i<g_nmc;i++){ MCmd*c=&g_mc[i]; if(c->bone0!=lb){ lb=c->bone0; u=C3D_FVUnifWritePtr(GPU_VERTEX_SHADER,m_bones,c->nb*3); for(int k=0;k<c->nb;k++){ const Fr*f=&g_bn[c->bone0+k]; u[k*3]=FVec4_New(f->r.x,f->u.x,f->f.x,f->p.x); u[k*3+1]=FVec4_New(f->r.y,f->u.y,f->f.y,f->p.y); u[k*3+2]=FVec4_New(f->r.z,f->u.z,f->f.z,f->p.z); } C3D_FVUnifSet(GPU_VERTEX_SHADER,m_tint,(c->tint&255)/255.f,((c->tint>>8)&255)/255.f,((c->tint>>16)&255)/255.f,clampf(c->flash,0,1));
			int sp=clampf(c->spec,0,1)*255; e=C3D_GetTexEnv(1); C3D_TexEnvInit(e); C3D_TexEnvSrc(e,C3D_RGB,GPU_TEXTURE1,GPU_CONSTANT,GPU_PREVIOUS); C3D_TexEnvFunc(e,C3D_RGB,GPU_MULTIPLY_ADD); C3D_TexEnvColor(e,RGBA(sp,sp,sp,255)); }
		C3D_BufInfo*bi=C3D_GetBufInfo(); BufInfo_Init(bi); BufInfo_Add(bi,c->v,sizeof(MV),4,0x3210); C3D_SetBufInfo(bi); if(c->idx)C3D_DrawElements(GPU_TRIANGLES,c->n,C3D_UNSIGNED_SHORT,c->idx); else C3D_DrawArrays(GPU_TRIANGLES,0,c->n); }
	C3D_CullFace(GPU_CULL_NONE); C3D_BindProgram(&prog); C3D_SetAttrInfo(&ai[0]); C3D_TexEnvInit(C3D_GetTexEnv(2)); lasttex=-1; set3d(s); }
// ---------------------------------------------------------------- watchdog and the simple way of drawing
#define VERS "1.1.0"
#define FREEZE "sdmc:/3ds/driftblade/freeze-" VERS ".txt"
static volatile int wd_stage,wd_beat; static volatile bool wd_run; static bool simple; static Thread wthr; int dbg_state(void);        // stage 1: waiting for the graphics chip, 2: the game itself
static void wd_log(const char*why){ mkdir("sdmc:/3ds",0777); mkdir("sdmc:/3ds/driftblade",0777); FILE*f=fopen(FREEZE,"w"); if(!f)return; bool n3=false; APT_CheckNew3DS(&n3); fprintf(f,"KvC Driftblade " VERS "\n%s\nscene %d, frame %d, %s 3DS, detail %d, simple %d\nmodels %d, bones %d, pieces %d, command buffer %.2f\nfree: linear %d K, vram %d K\n",why,dbg_state(),wd_beat,n3?"New":"old",g_detail,simple,g_nmc,g_nbn,g_npc,C3D_GetCmdBufUsage(),(int)linearSpaceFree()/1024,(int)vramSpaceFree()/1024); fclose(f); }
static void wd_thread(void*u){ (void)u; int last=-1,n=0; while(wd_run){ svcSleepThread(250000000LL); if(wd_beat!=last||!wd_stage){ last=wd_beat; n=0; continue; } n++;
		if(wd_stage==1&&n==32){ wd_log("graphics chip stopped answering"); if(R_SUCCEEDED(ptmSysmInit())){ PTMSYSM_RebootAsync(0); ptmSysmExit(); } } if(wd_stage==2&&n==160)wd_log("game loop stopped"); } }
static Vtx*sv[2]; static int svn; static u16*sidx; static int sfirst[MAXMC];
#define SVMAX 21000
static bool simple_start(void){ for(int i=0;i<2;i++)if(!sv[i])sv[i]=linearAlloc(SVMAX*sizeof(Vtx)); if(!sidx){ sidx=linearAlloc(SVMAX*2); if(sidx){ for(int i=0;i<SVMAX;i++)sidx[i]=i; GSPGPU_FlushDataCache(sidx,SVMAX*2); } } return sv[0]&&sv[1]&&sidx; }
static void simple_build(void){ svn=0; Vtx*o=sv[flip]; for(int i=0;i<g_nmc;i++){ MCmd*c=&g_mc[i]; sfirst[i]=-1; int nv=c->idx?c->nv:c->n; if(svn+nv>SVMAX)continue; sfirst[i]=svn; const Fr*B=&g_bn[c->bone0]; float fl=clampf(c->flash,0,1); int tr=c->tint&255,tg=(c->tint>>8)&255,tb=(c->tint>>16)&255; int sp=clampf(c->spec,0,1)*255;
		for(int k=0;k<nv;k++){ const MV*v=&c->v[k]; const Fr*a=&B[v->b0]; V3 p=fpt(a,v->x,v->y,v->z),n=add(add(mul(a->r,v->nx),mul(a->u,v->ny)),mul(a->f,v->nz)); if(v->w){ float w=v->w/255.f; const Fr*b=&B[v->b1]; p=mix3(p,fpt(b,v->x,v->y,v->z),w); n=mix3(n,add(add(mul(b->r,v->nx),mul(b->u,v->ny)),mul(b->f,v->nz)),w); }
			n=norm(n); int mx=(v->mat&3)*64+32+(int)(dot(n,g_cam.r)*29),my=(v->mat>>2)*64+32-(int)(dot(n,g_cam.u)*29); u32 d=g_matd[(my&127)*256+(mx&255)],q=g_mats[(my&127)*256+(mx&255)]; int C[3]={v->r*tr/255,v->g*tg/255,v->b*tb/255}; for(int j=0;j<3;j++){ C[j]+=(255-C[j])*fl; C[j]=C[j]*(int)((d>>(j*8))&255)/255+(int)((q>>(j*8))&255)*sp/255; if(C[j]>255)C[j]=255; }
			o[svn+k]=(Vtx){p.x,p.y,p.z,UV_SOLID.u0,UV_SOLID.v0,RGBA(C[0],C[1],C[2],255)}; } svn+=nv; } GSPGPU_FlushDataCache(o,svn*sizeof(Vtx)); }
static void simple_draw(void){ if(!svn)return; state(B_OPQ); C3D_TexBind(0,&tex[TEX_CITY]); C3D_CullFace(MODEL_CULL); for(int i=0;i<g_nmc;i++){ if(sfirst[i]<0)continue; MCmd*c=&g_mc[i]; C3D_BufInfo*bi=C3D_GetBufInfo(); BufInfo_Init(bi); BufInfo_Add(bi,sv[flip]+sfirst[i],sizeof(Vtx),3,0x210); C3D_SetBufInfo(bi); C3D_DrawElements(GPU_TRIANGLES,c->n,C3D_UNSIGNED_SHORT,c->idx?c->idx:sidx); } C3D_CullFace(GPU_CULL_NONE); }
static void render(float depth){
	if(simple)simple_build();
	upload_materials();
	for(int i=0;i<B_N;i++)if(g_b[i].n)GSPGPU_FlushDataCache(g_b[i].v,g_b[i].n*4*sizeof(Vtx));
	wd_beat++; wd_stage=1;
#ifdef HANGTEST
	if(!simple&&wd_beat>300)for(;;)svcSleepThread(1000000);
#endif
	C3D_FrameBegin(C3D_FRAME_SYNCDRAW); wd_beat++; wd_stage=2; u32 k=g_cam.clear; u32 cl=(k&255)<<24|((k>>8)&255)<<16|((k>>16)&255)<<8|255;
	for(int e=0;e<(depth>0?2:1);e++){ C3D_RenderTargetClear(top[e],C3D_CLEAR_ALL,cl,0); C3D_FrameDrawOn(top[e]); float s=(e?1:-1)*depth; set3d(s); for(int b=B_SKY;b<=B_ADD;b++){ draw(b); if(b==B_OPQ){ if(simple)simple_draw(); else draw_models(s); } } set2d(400,s); draw(B_HUD); }
	C3D_RenderTargetClear(bot,C3D_CLEAR_COLOR,0x000000FF,0); C3D_FrameDrawOn(bot); set2d(320,0); draw(B_BOT); C3D_FrameEnd(0); flip^=1; }
// ---------------------------------------------------------------- sound: DSP, or CSND when the console has no DSP firmware dump
#define AF 1024
static Thread athr; static volatile bool arun; static LightEvent aev; static ndspWaveBuf wb[3]; static s16*abuf; static int amode; static s16*ringL,*ringR; static u32 rpos; static u64 csnd0;
#define RING 8192
static void acb(void*u){ (void)u; LightEvent_Signal(&aev); }
static void athread(void*u){ (void)u; static s16 t[512*2];
	while(arun){ if(amode==1){ for(int i=0;i<3;i++)if(wb[i].status==NDSP_WBUF_DONE||wb[i].status==NDSP_WBUF_FREE){ s16*b=abuf+i*AF*2; audio_mix(b,AF); DSP_FlushDataCache(b,AF*4); ndspChnWaveBufAdd(0,&wb[i]); } LightEvent_Wait(&aev); }
		else { u32 play=(u32)((svcGetSystemTick()-csnd0)*(67027964.0/(int)(67027964.0/MIX_RATE))/SYSCLOCK_ARM11)&(RING-1); u32 fill=(rpos-play)&(RING-1); while(fill<2560){ audio_mix(t,512); for(int i=0;i<512;i++){ u32 q=(rpos+i)&(RING-1); ringL[q]=t[i*2]; ringR[q]=t[i*2+1]; } GSPGPU_FlushDataCache(ringL+rpos,1024); GSPGPU_FlushDataCache(ringR+rpos,1024); rpos=(rpos+512)&(RING-1); fill+=512; } svcSleepThread(8000000); } } }
static void mthread(void*u); static Thread mthr; static volatile bool mrun;
static void audio_start(void){
	audio_init(); LightEvent_Init(&aev,RESET_ONESHOT); if(R_SUCCEEDED(ndspInit())){ amode=1; ndspSetOutputMode(NDSP_OUTPUT_STEREO); ndspChnReset(0); ndspChnSetInterp(0,NDSP_INTERP_LINEAR); ndspChnSetRate(0,MIX_RATE); ndspChnSetFormat(0,NDSP_FORMAT_STEREO_PCM16); float m[12]={0}; m[0]=m[1]=1; ndspChnSetMix(0,m); abuf=linearAlloc(AF*4*3); memset(abuf,0,AF*4*3); for(int i=0;i<3;i++){ wb[i].data_vaddr=abuf+i*AF*2; wb[i].nsamples=AF; wb[i].status=NDSP_WBUF_FREE; } ndspSetCallback(acb,0); }
	else if(R_SUCCEEDED(csndInit())){ amode=2; ringL=linearAlloc(RING*2); ringR=linearAlloc(RING*2); memset(ringL,0,RING*2); memset(ringR,0,RING*2); GSPGPU_FlushDataCache(ringL,RING*2); GSPGPU_FlushDataCache(ringR,RING*2); csndPlaySound(8,SOUND_REPEAT|SOUND_FORMAT_16BIT,MIX_RATE,1,-1,ringL,ringL,RING*2); csndPlaySound(9,SOUND_REPEAT|SOUND_FORMAT_16BIT,MIX_RATE,1,1,ringR,ringR,RING*2); csndExecCmds(true); csnd0=svcGetSystemTick(); rpos=1024; }
	if(amode){ arun=true; s32 pr=0x30; svcGetThreadPriority(&pr,CUR_THREAD_HANDLE); athr=threadCreate(athread,0,32*1024,pr-2,-2,false); mrun=true; mthr=threadCreate(mthread,0,64*1024,pr-1,-2,false); } }
static Thread mthr; static volatile bool mrun; static void mthread(void*u){ (void)u; while(mrun)svcSleepThread(music_pump()?1000000:12000000); }
static void audio_stop(void){ if(mthr){ mrun=false; threadJoin(mthr,U64_MAX); threadFree(mthr); mthr=0; } if(!amode)return; arun=false; LightEvent_Signal(&aev); threadJoin(athr,U64_MAX); threadFree(athr); if(amode==1)ndspExit(); else { CSND_SetPlayState(8,0); CSND_SetPlayState(9,0); csndExecCmds(false); csndExit(); } }

int main(void){
	osSetSpeedupEnable(true); gfxInitDefault(); gfxSet3D(true); romfsInit(); model_load(); bool ok=g_md[0].nv&&track_reserve()&&pieces_reset(); if(ok)gfx_start(); if(ok){ FILE*ff=fopen(FREEZE,"r"); if(ff){ fclose(ff); simple=simple_start(); g_detail=0; } wd_run=true; s32 pr=0x30; svcGetThreadPriority(&pr,CUR_THREAD_HANDLE); wthr=threadCreate(wd_thread,0,16*1024,pr-3,-2,false); } ok=ok&&load_tex(TEX_UI); if(ok&&dyn[1])for(int i=0,k=1;i<TEX_N&&ok;i++){ if(i==TEX_UI)continue; begin_record(); boot_draw(k++/(float)TEX_N); render(0); ok&=load_tex(i); } if(!ok||!dyn[1]){
#ifdef DEMO
		FILE*lf=fopen("sdmc:/3ds/driftblade_test.txt","w"); if(lf){ fprintf(lf,"LOAD FAILED models %d linear free %d\n",g_md[0].nv,(int)linearSpaceFree()); for(int i=0;i<TEX_N;i++)fprintf(lf,"%d %p\n",i,tex[i].data); fclose(lf); }
#endif
		errorConf e; errorInit(&e,ERROR_TEXT_WORD_WRAP,CFG_LANGUAGE_EN); errorText(&e,"Not enough memory for the memes. Restart the console and try again."); errorDisp(&e); goto end; }
	u8 model=0; if(R_SUCCEEDED(cfguInit())){ CFGU_GetSystemModel(&model); cfguExit(); } bool flat=model==3||model==5;                 // the 2DS models have no 3D screen
#ifdef DEMO
	g_demo=true;
#endif
	g_seed^=(u32)svcGetSystemTick()*2654435761u; if(!g_seed)g_seed=1; save_start(); begin_record(); audio_start(); game_init(); u64 last=svcGetSystemTick(); float acc=0,slow=0;
#ifdef DEMO
	double wsum=0; float wmax=0; int wn=0; int fr=0; u64 t00=last,t0f=last; mkdir("sdmc:/3ds",0777); FILE*lg=fopen("sdmc:/3ds/driftblade_test.txt","w");
#endif
	while(wd_stage=0,aptMainLoop()&&!g_quit){ wd_beat++; wd_stage=2;
#ifdef EXITTEST
		if(wd_beat>1500)g_quit=true;
#endif
		hidScanInput(); u32 h=hidKeysHeld(),d=hidKeysDown(); circlePosition cp; hidCircleRead(&cp); touchPosition tp; hidTouchRead(&tp); static const u32 mp[][2]={{KEY_A,K_A},{KEY_B,K_B},{KEY_X,K_X},{KEY_Y,K_Y},{KEY_L|KEY_ZL,K_L},{KEY_R|KEY_ZR,K_R},{KEY_DUP,K_UP},{KEY_DDOWN,K_DOWN},{KEY_DLEFT,K_LEFT},{KEY_DRIGHT,K_RIGHT},{KEY_START,K_START},{KEY_SELECT,K_SELECT},{KEY_TOUCH,K_TOUCH}};
		uint32_t H=0,D=0; for(int i=0;i<LEN(mp);i++){ if(h&mp[i][0])H|=mp[i][1]; if(d&mp[i][0])D|=mp[i][1]; } in.up=in.held&~H; in.held=H; in.down=D; float x=cp.dx/148.f,y=cp.dy/148.f; if(fabsf(x)<.10f)x=0; if(fabsf(y)<.10f)y=0; in.x=clampf(x,-1,1); in.y=clampf(y,-1,1); if(H&K_TOUCH){ in.tx=tp.px; in.ty=tp.py; }
		u64 now=svcGetSystemTick(); float dt=(now-last)*(60.f/SYSCLOCK_ARM11); last=now; if(dt>8)dt=1; acc+=dt; int n=(int)(acc+.5f); acc-=n; if(n<1)n=1; if(n>4){n=4;acc=0;}
		slow+=((dt>1.5f)-slow)*.015f; if(slow>.5f&&g_detail>0){ g_detail--; slow=0; }
		Input keep=in; for(int i=0;i<n;i++){ in=keep; if(i)in.down=0; game_step(); } in=keep;
		begin_record(); game_draw();
#ifdef DEMO
		{ float w=(svcGetSystemTick()-now)*1000.f/SYSCLOCK_ARM11; wsum+=w; wmax=MAX(wmax,w); fr++; if(++wn==300){ int q[6]; for(int b=0;b<6;b++){ q[b]=0; for(int i=0;i<g_b[b].nc;i++)q[b]+=g_b[b].cmd[i].count; } extern int dbg_state(void); fprintf(lg,"cmd %.2f simple %d gpu %.1f ",C3D_GetCmdBufUsage(),simple,C3D_GetDrawingTime()); fprintf(lg,"%4.0fs state %2d cpu avg %.1f ms max %.1f ms, %.1f fps, detail %d, quads %d %d %d %d %d %d, linear free %d K\n",(now-t00)/(double)SYSCLOCK_ARM11,dbg_state(),wsum/wn,wmax,wn*(double)SYSCLOCK_ARM11/(double)(now-t0f),g_detail,q[0],q[1],q[2],q[3],q[4],q[5],(int)linearSpaceFree()/1024); fflush(lg); t0f=now; wsum=0;wmax=0;wn=0; } }
#endif
		float sl=flat?0:osGet3DSliderState(); if(sl<.03f)sl=0; render(sl*plat_depth());
	}
#ifdef DEMO
	fclose(lg);
#endif
	wd_stage=0; game_leave(); plat_save_wait(); audio_stop();
end:	wd_stage=0; wd_run=false; if(wthr){ threadJoin(wthr,U64_MAX); threadFree(wthr); }
	audio_close();
#ifdef DEMO
	{ FILE*lf=fopen("sdmc:/3ds/driftblade_end.txt","w"); if(lf){ fputs("clean end\n",lf); fclose(lf); } }
#endif
	C3D_Fini(); romfsExit(); gfxExit(); return 0;
}
