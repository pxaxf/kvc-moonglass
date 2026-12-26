"""HOME menu icon, banner and jingle."""
import os, wave, subprocess, numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter
import sys; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import gen_assets as G
R=G.ROOT; os.makedirs(f'{R}/meta',exist_ok=True)
def scene(w,h):
    S=4; im=Image.new('RGB',(w*S,h*S)); d=ImageDraw.Draw(im)
    for y in range(h*S): t=y/(h*S); d.line((0,y,w*S,y),fill=tuple(int(a*(1-t)+b*t) for a,b in zip((24,8,60),(255,40,136))))
    r=h*S*.36; cx,cy=w*S*.5,h*S*.46; d.ellipse((cx-r,cy-r,cx+r,cy+r),fill=(255,214,120))
    for i in range(6): y=cy+r*(-.05+.18*i); d.rectangle((cx-r,y,cx+r,y+S*(.5+i*.35)*h/48),fill=(200,40,130))
    d.polygon([(0,h*S),(0,h*S*.74),(w*S,h*S*.70),(w*S,h*S)],fill=(14,8,32))
    return im,d,S
def slash(im,p0,p1,wd):
    l=Image.new('RGB',im.size); d=ImageDraw.Draw(l); nx,ny=p1[1]-p0[1],p0[0]-p1[0]; n=(nx*nx+ny*ny)**.5; nx,ny=nx/n*wd,ny/n*wd; m=((p0[0]+p1[0])/2,(p0[1]+p1[1])/2); d.polygon([p0,(m[0]+nx,m[1]+ny),p1,(m[0]-nx*.3,m[1]-ny*.3)],fill=(60,235,255)); b=l.filter(ImageFilter.GaussianBlur(wd*1.4)); a=np.asarray(im,float)+np.asarray(b,float)*1.3; im=Image.fromarray(np.uint8(np.clip(a,0,255))); ImageDraw.Draw(im).polygon([p0,(m[0]+nx*.6,m[1]+ny*.6),p1,(m[0]-nx*.1,m[1]-ny*.1)],fill=(240,255,255)); return im
def car(d,x,y,s):
    P=lambda pts,f: d.polygon([(x+a*s,y+b*s) for a,b in pts],fill=f)
    P([(-20,0),(-19,-7),(-11,-9),(-5,-15),(7,-15),(13,-8),(20,-6),(21,0)],(90,42,208)); P([(-9,-9),(-4,-13.6),(5.5,-13.6),(10,-8.4)],(20,20,52)); P([(-20,-3),(21,-2.4),(21,-1.2),(-20,-1.8)],(255,40,136)); P([(-22,-12),(-14,-12.6),(-14,-11),(-22,-10.4)],(255,40,136)); P([(-20,-7),(-18,-7),(-18.6,-4.6),(-20.4,-4.6)],(255,60,80))
    for w in (-12,12): d.ellipse((x+(w-4.6)*s,y-4.6*s,x+(w+4.6)*s,y+4.6*s),fill=(18,16,30)); d.ellipse((x+(w-2.2)*s,y-2.2*s,x+(w+2.2)*s,y+2.2*s),fill=(40,230,255))
if __name__=='__main__':
    im,d,S=scene(48,48); car(d,24*S,40*S,S*.98); im=slash(im,(3*S,30*S),(46*S,6*S),1.7*S); im.resize((48,48),Image.LANCZOS).save(f'{R}/meta/icon.png')
    im,d,S=scene(256,128); car(d,128*S,114*S,S*1.75); im=slash(im,(8*S,92*S),(250*S,16*S),3*S); u=Image.open('/tmp/atlas_ui.png').crop((0,900,512,1012)); u=u.resize((236*S,int(236*S*112/512)),Image.LANCZOS); im=im.convert('RGBA'); im.alpha_composite(u,(10*S,30*S)); im.resize((256,128),Image.LANCZOS).save(f'{R}/meta/banner.png')
    w=wave.open('/tmp/race1.wav'); w.setpos(int(.0*32000)); n=int(2.9*32000); x=np.frombuffer(w.readframes(n),np.int16).reshape(-1,2)/32768; w.setpos(int(12.3*32000)); x=np.frombuffer(w.readframes(n),np.int16).reshape(-1,2)/32768; e=np.minimum(1,np.minimum(np.arange(n)/800,(n-np.arange(n))/12000))[:,None]
    o=wave.open(f'{R}/meta/banner.wav','wb'); o.setnchannels(2); o.setsampwidth(2); o.setframerate(32000); o.writeframes(np.int16(x*e*22000).tobytes()); o.close()
