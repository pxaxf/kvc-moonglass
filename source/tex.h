// .tex reader (LZ4 block inside), shared by the console and the test build
#pragma once
#include "common.h"
typedef struct { int w,h,fmt,levels,size; uint8_t *data; } TexFile;
static int lz4_block(const uint8_t*s,int n,uint8_t*d,int cap){ const uint8_t*e=s+n; uint8_t*o=d,*oe=d+cap;
	while(s<e){ int t=*s++,l=t>>4; if(l==15){int b;do{b=*s++;l+=b;}while(b==255);} if(o+l>oe)return -1; memcpy(o,s,l);o+=l;s+=l; if(s>=e)break; int f=s[0]|s[1]<<8;s+=2; l=(t&15)+4; if(l==19){int b;do{b=*s++;l+=b;}while(b==255);} if(f==0||f>o-d||o+l>oe)return -1; const uint8_t*m=o-f; if(f>=l){ memcpy(o,m,l); o+=l; } else while(l--)*o++=*m++; }
	return o-d; }
static bool tex_info(const uint8_t*f,TexFile*t){ if(memcmp(f,"KVTX",4))return false; const uint16_t*h=(const uint16_t*)(f+4); t->w=h[0];t->h=h[1];t->fmt=h[2];t->levels=h[3]; memcpy(&t->size,f+12,4); return true; }
static bool tex_unpack(const uint8_t*f,void*dst,int cap){ int n; memcpy(&n,f+16,4); return lz4_block(f+20,n,dst,cap)>0; }
static const char*const tex_files[]={"city.tex","meme.tex","meme2.tex","meme3.tex","meme4.tex","meme5.tex","ui.tex","fx.tex","cast1.tex","cast2.tex","cast3.tex"};
