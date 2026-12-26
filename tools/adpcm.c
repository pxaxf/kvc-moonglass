// IMA ADPCM packer: raw s16 (interleaved) in, blocks out. Block = per channel {s16 pred, u8 idx, u8 0} + per channel 1024 samples packed.
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
static const int st[89]={7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767};
static const int ix[8]={-1,-1,-1,-1,2,4,6,8};
int main(int c,char**v){ FILE*f=fopen(v[1],"rb"),*o=fopen(v[2],"wb"); int rate=atoi(v[3]),ch=atoi(v[4]); fseek(f,0,2); int n=ftell(f)/2/ch; rewind(f); int16_t*s=malloc(n*2*ch); fread(s,2*ch,n,f);
 int bl=n/1024; uint32_t h[4]={0x4144564B,rate,ch,bl}; fwrite(h,4,4,o); int P[2]={0},I[2]={0};
 for(int b=0;b<bl;b++) for(int k=0;k<ch;k++){ uint8_t d[4+512]; if(!b)P[k]=s[k]; d[0]=P[k];d[1]=P[k]>>8;d[2]=I[k];d[3]=0;
  for(int i=0;i<1024;i++){ int x=s[(b*1024+i)*ch+k],df=x-P[k],q=0,t=st[I[k]],e=t>>3; if(df<0){q=8;df=-df;} if(df>=t){q|=4;df-=t;e+=t;} if(df>=t>>1){q|=2;df-=t>>1;e+=t>>1;} if(df>=t>>2){q|=1;e+=t>>2;}
   P[k]+=q&8?-e:e; if(P[k]>32767)P[k]=32767; if(P[k]<-32768)P[k]=-32768; I[k]+=ix[q&7]; if(I[k]<0)I[k]=0; if(I[k]>88)I[k]=88; if(i&1)d[4+i/2]|=q<<4; else d[4+i/2]=q; }
  fwrite(d,1,516,o); }
 return 0; }
