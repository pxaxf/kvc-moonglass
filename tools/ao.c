// Baked ambient occlusion: for every vertex, how much of its hemisphere is blocked nearby. Brute force, one shared library call.
#include <math.h>
#include <stdlib.h>
void bake(const float*P,const float*N,int nv,const float*T,int nt,int rays,float maxd,float*out){
	float *D=malloc(rays*12); for(int i=0;i<rays;i++){ float z=1-2*(i+.5f)/rays,r=sqrtf(1-z*z),a=i*2.399963f; D[i*3]=r*cosf(a);D[i*3+1]=r*sinf(a);D[i*3+2]=z; }
	float*B=malloc(nt*16); for(int t=0;t<nt;t++){ const float*q=T+t*9; float c[3]={0}; for(int k=0;k<3;k++)c[k]=(q[k]+q[3+k]+q[6+k])/3; float r=0; for(int j=0;j<3;j++){ float d=0; for(int k=0;k<3;k++)d+=(q[j*3+k]-c[k])*(q[j*3+k]-c[k]); if(d>r)r=d; } B[t*4]=c[0];B[t*4+1]=c[1];B[t*4+2]=c[2];B[t*4+3]=sqrtf(r); }
	#pragma omp parallel for schedule(dynamic,64)
	for(int i=0;i<nv;i++){ const float*n=N+i*3; float o[3]; for(int k=0;k<3;k++)o[k]=P[i*3+k]+n[k]*.006f; int*L=malloc(nt*4),nl=0; for(int t=0;t<nt;t++){ float dx=B[t*4]-o[0],dy=B[t*4+1]-o[1],dz=B[t*4+2]-o[2],r=maxd+B[t*4+3]; if(dx*dx+dy*dy+dz*dz<r*r&&dx*n[0]+dy*n[1]+dz*n[2]>-B[t*4+3])L[nl++]=t; }
		float sum=0,hit=0; for(int j=0;j<rays;j++){ const float*d=D+j*3; float w=d[0]*n[0]+d[1]*n[1]+d[2]*n[2]; if(w<=.05f)continue; sum+=w; float best=maxd; for(int l=0;l<nl;l++){ const float*q=T+L[l]*9; float e1[3],e2[3],p[3],s[3],Q[3]; for(int k=0;k<3;k++){e1[k]=q[3+k]-q[k];e2[k]=q[6+k]-q[k];s[k]=o[k]-q[k];} p[0]=d[1]*e2[2]-d[2]*e2[1];p[1]=d[2]*e2[0]-d[0]*e2[2];p[2]=d[0]*e2[1]-d[1]*e2[0]; float det=e1[0]*p[0]+e1[1]*p[1]+e1[2]*p[2]; if(fabsf(det)<1e-12f)continue; det=1/det; float u=(s[0]*p[0]+s[1]*p[1]+s[2]*p[2])*det; if(u<0||u>1)continue; Q[0]=s[1]*e1[2]-s[2]*e1[1];Q[1]=s[2]*e1[0]-s[0]*e1[2];Q[2]=s[0]*e1[1]-s[1]*e1[0]; float v=(d[0]*Q[0]+d[1]*Q[1]+d[2]*Q[2])*det; if(v<0||u+v>1)continue; float tt=(e2[0]*Q[0]+e2[1]*Q[1]+e2[2]*Q[2])*det; if(tt>.004f&&tt<best)best=tt; } hit+=w*(1-best/maxd); }
		out[i]=sum>0?1-hit/sum:1; free(L); }
	free(D);free(B); }
