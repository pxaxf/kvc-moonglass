"""Builds the texture sheets (romfs/*.tex, 3DS tiled order, with mipmaps) and source/font_data.h."""
import sys, os; sys.path.insert(0,os.path.dirname(__file__))
from PIL import Image, ImageDraw, ImageFont, ImageFilter
import numpy as np, random, math, struct
import memes
from memes import emoji, ink
import anime
ROOT=os.path.join(os.path.dirname(__file__),'..'); F=os.path.join(ROOT,'assets','fonts')
CJK='/usr/share/fonts/opentype/noto/NotoSansCJK-Black.ttc'
def ft(n,s): return ImageFont.truetype(n if '/' in n else os.path.join(F,n),int(s))
R=random.Random(42); SS=4
def cell(w=128,h=128,c=(0,0,0)): im=Image.new('RGB',(w*SS,h*SS),c); return im,ImageDraw.Draw(im)
def down(im): return im.resize((im.width//SS,im.height//SS),Image.LANCZOS)
def glow(im,r=5,k=1.0):
    b=im.filter(ImageFilter.GaussianBlur(r*SS)); return Image.fromarray(np.uint8(np.clip(np.asarray(im,float)+np.asarray(b,float)*k,0,255)))
PINK=(255,40,130);CY=(40,230,255);YE=(255,220,60);PU=(160,70,255);OR=(255,130,30);GR=(60,255,140);RE=(255,50,50);WH=(235,240,255)
def noise(im,a):
    n=np.asarray(im,float); n=n+np.random.default_rng(R.randrange(1<<30)).normal(0,a,n.shape[:2])[...,None]; return Image.fromarray(np.uint8(np.clip(n,0,255)))
def facade(cols,rows,base,pal,p,gap=.28,bands=None):
    im,d=cell(c=base); cw=128*SS/cols; rh=128*SS/rows
    for y in range(rows):
        for x in range(cols):
            on=R.random()<p; k=R.choice(pal); b=R.uniform(.45,1) if on else 1; c=tuple(int(v*b) for v in k) if on else tuple(int(v*1.5+8) for v in base)
            x0,y0=x*cw+cw*gap/2,y*rh+rh*gap/2; d.rectangle((x0,y0,x0+cw*(1-gap),y0+rh*(1-gap)),fill=c)
            if on and R.random()<.35: d.rectangle((x0,y0+rh*(1-gap)*.45,x0+cw*(1-gap)*R.uniform(.3,1),y0+rh*(1-gap)),fill=tuple(int(v*.35) for v in c))
    for (y,c) in bands or []: d.rectangle((0,y*SS,128*SS,(y+3)*SS),fill=c)
    return glow(im,2.5,.35)
def shop(sign,k,glyph):
    im,d=cell(c=(16,14,26)); d.rectangle((6*SS,44*SS,122*SS,128*SS),fill=tuple(int(v*.55+60) for v in k)); 
    for x in (6,36,64,92,120): d.rectangle((x*SS,44*SS,(x+3)*SS,128*SS),fill=(20,16,30))
    for i in range(4): e=(anime.emo(glyph,24*SS) or ink(emoji(glyph,24))).resize((24*SS,24*SS)); im.paste(e,((10+29*i)*SS,int(72*SS)),e)
    d=ImageDraw.Draw(im); d.rectangle((3*SS,8*SS,125*SS,38*SS),fill=(8,6,16),outline=k,width=2*SS); f=ft('Anton.ttf',22*SS)
    d.text((64*SS,23*SS),sign,font=f,fill=k,anchor='mm'); d.rectangle((0,38*SS,128*SS,44*SS),fill=tuple(int(v*.8) for v in k)); return glow(im,4,.55)
def vsign(t,k,k2,cjk=False):
    im,d=cell(64,128,(10,6,18)); d.rounded_rectangle((3*SS,3*SS,61*SS,125*SS),8*SS,outline=k2,width=2*SS); n=len(t); f=ft(CJK if cjk else 'Anton.ttf',min(108/n*(.92 if cjk else 1.0),44)*SS)
    for i,ch in enumerate(t): d.text((32*SS,(10+108/n*(i+.5))*SS),'|' if ch=='ー' else ch,font=f,fill=k,anchor='mm')
    return glow(glow(im,5,.8),2,.4)
def hsign(t,k,k2,e=None,cjk=False):
    im,d=cell(128,64,(10,6,18)); d.rounded_rectangle((3*SS,3*SS,125*SS,61*SS),8*SS,outline=k2,width=2*SS); x=66; w=112
    if e: q=anime.emo(e,44*SS) or ink(emoji(e,44)).resize((44*SS,44*SS)); im.paste(q,(8*SS,10*SS),q); x=88; w=66
    s=40*SS; ls=t.split('\n')
    while max(d.textlength(l,font=ft(CJK if cjk else 'Anton.ttf',s)) for l in ls)>w*SS or s*len(ls)>52*SS: s-=SS
    d.multiline_text((x*SS,32*SS),t,font=ft(CJK if cjk else 'Anton.ttf',s),fill=k,anchor='mm',align='center',spacing=2*SS); return glow(glow(im,5,.7),2,.4)
def road(kind):
    im,d=cell(c=(30,30,40)); im=noise(im,9); d=ImageDraw.Draw(im); W=128*SS
    def ln(x,w,c,y0=0,y1=128): d.rectangle((x*SS,y0*SS,(x+w)*SS,y1*SS),fill=c)
    if kind==0: ln(5,2,WH); ln(121,2,WH); ln(42,1.6,(200,205,220),0,64); ln(84,1.6,(200,205,220),0,64)
    if kind==1: ln(5,2.4,WH); ln(120.6,2.4,WH); ln(61.4,1.8,(255,190,40)); ln(64.8,1.8,(255,190,40)); [ln(8+R.random()*110,R.uniform(1,3),(22,22,30),R.random()*60,64+R.random()*60) for _ in range(9)]
    if kind==2:
        ln(3,3,CY); ln(122,3,PINK); ln(42,1.6,(120,90,220),0,64); ln(84,1.6,(120,90,220),0,64)
        for y in (0,32,64,96): d.rectangle((0,y*SS,W,(y+.7)*SS),fill=(56,48,92))
    return glow(im,2,.3) if kind==2 else im
def stripes(a,b,n=6):
    im,d=cell(c=a); w=128*SS/n
    for i in range(-n,n*2): d.polygon([(i*w*2,0),(i*w*2+w,0),(i*w*2+w+128*SS,128*SS),(i*w*2+128*SS,128*SS)],fill=b)
    return im
def chevron():
    im,d=cell(c=(16,8,20))
    for i in range(2):
        x=(12+58*i)*SS; d.polygon([(x,14*SS),(x+24*SS,14*SS),(x+50*SS,64*SS),(x+24*SS,114*SS),(x,114*SS),(x+26*SS,64*SS)],fill=OR if i else YE)
    return glow(im,5,.5)
def hexfloor():
    im,d=cell(c=(16,14,28)); r=18.5*SS
    for j in range(-1,6):
        for i in range(-1,6):
            cx=i*r*math.sqrt(3)+(j%2)*r*math.sqrt(3)/2; cy=j*r*1.5
            d.polygon([(cx+r*.92*math.cos(a),cy+r*.92*math.sin(a)) for a in [math.pi/6+k*math.pi/3 for k in range(6)]],outline=(70,60,130),fill=(22+R.randrange(10),19,40+R.randrange(16)),width=2*SS)
    return im
def container():
    im,d=cell(c=(60,40,50)); cs=[(170,50,60),(40,110,150),(190,130,40),(60,130,90)]
    for j in range(4):
        c=cs[j]; y=j*32
        for i in range(32): b=1 if i%2 else .72; d.rectangle((i*4*SS,y*SS,(i*4+4)*SS,(y+31)*SS),fill=tuple(int(v*b*.75) for v in c))
        d.rectangle((0,(y+30)*SS,128*SS,(y+32)*SS),fill=(20,14,20)); d.text((R.randrange(20,90)*SS,(y+15)*SS),R.choice(['KVC-7','BEANS','67','MOM']),font=ft('Anton.ttf',18*SS),fill=(230,220,210),anchor='mm')
    return im
def rock():
    im,d=cell(c=(30,30,44))
    for _ in range(170):
        x,y=R.random()*128,R.random()*128; s=R.uniform(6,20); b=R.uniform(.6,1.5); d.polygon([((x+s*math.cos(a)*R.uniform(.5,1))*SS,(y+s*.6*math.sin(a)*R.uniform(.5,1))*SS) for a in (0,1.2,2.4,3.6,4.9)],fill=tuple(int(v*b) for v in (34,34,50)))
    return noise(im,5)
def tree():
    im,d=cell(c=(8,14,20))
    for _ in range(420):
        x,y=R.random()*128,R.random()*128; b=.35+.9*(1-y/128)*R.uniform(.6,1); d.ellipse(((x-5)*SS,(y-4)*SS,(x+5)*SS,(y+4)*SS),fill=tuple(int(v*b) for v in (24,70,72)))
    return im
def torii():
    im,d=cell(c=(120,24,30)); [d.rectangle((0,y*SS,128*SS,(y+2)*SS),fill=(80,12,20)) for y in range(0,128,16)]; return im
def skyline():
    im,d=cell(1024,128,(0,0,0))
    for layer,(b,hm) in enumerate([((34,20,70),110),((22,14,48),78)]):
        x=0
        while x<1024:
            w=R.randrange(14,46); h=R.randrange(hm//3,hm); d.rectangle((x*SS,(128-h)*SS,(x+w)*SS,128*SS),fill=b)
            for _ in range(int(w*h/42)):
                wx,wy=x+R.randrange(2,max(3,w-2)),128-R.randrange(3,h); d.rectangle((wx*SS,wy*SS,(wx+1.6)*SS,(wy+1.1)*SS),fill=tuple(int(v*R.uniform(.3,.9)) for v in R.choice([PINK,CY,YE,WH,PU])))
            if R.random()<.3: d.rectangle(((x+w/2)*SS,(128-h-12)*SS,(x+w/2+1)*SS,(128-h)*SS),fill=(90,40,90)); d.ellipse(((x+w/2-1)*SS,(128-h-14)*SS,(x+w/2+2)*SS,(128-h-11)*SS),fill=RE)
            x+=w+R.randrange(0,5)
    return im
def moon():
    im,d=cell(); d.ellipse((6*SS,6*SS,122*SS,122*SS),fill=(255,214,190))
    for x,y,r in [(40,44,13),(80,34,8),(74,80,17),(44,88,8),(98,64,7)]: d.ellipse(((x-r)*SS,(y-r)*SS,(x+r)*SS,(y+r)*SS),fill=(236,186,170))
    return im
MOOD16=['flat','smile','angry','x','sleepy','shock','money','dead','spiral','love','cry','evil','shout','crazy','smug','think']
def faces():                                                         # what the visors show: glowing anime eyes
    im=Image.new('RGB',(1024,128)); 
    for j,(k,b) in enumerate([(CY,(4,20,34)),(RE,(36,4,10))]):
        for i,m in enumerate(MOOD16):
            d=anime.A(64,64,.60,32,25,4); sp=dict(skin=b,hair=k,eye=k,browc=k,brow=5,ew=16,eh=17,fem=True,slit=j,fang=j); 
            for q in(-1,1): anime.eye(d,q,sp,anime.MOODS[m],m)
            anime.mouth(d,anime.MOODS[m][5],sp); e=d.img(False); c,g=cell(64,64,b); a=np.asarray(e,float).copy(); dark=a[...,:3].max(2)<70; a[dark,:3]=k; e=Image.fromarray(np.uint8(a),'RGBA'); c.paste(e,(0,0),e); g=ImageDraw.Draw(c)
            for y in range(0,64,4): g.rectangle((0,y*SS,64*SS,(y+.7)*SS),fill=tuple(v//2 for v in b))
            im.paste(down(glow(c,2.5,.5)),(i*64,j*64))
    return im
CASTN=['kai','grandma','crashout','latency','dj','ceo','algo','pigeon','moth','vivi']; CM=['flat','smug','shout','shock','crazy','cry','laugh','smile','dead']
def cast():                                                          # half-length sprites for the story: 10 people, 9 moods, 170x204 each
    r=[Image.new('RGBA',(1024,1024),(34,20,48,0)) for _ in range(3)]
    for i,n in enumerate(CASTN):
        for m,mood in enumerate(CM): k=i*9+m; r[k//30].paste(anime.bust(n,mood),(k%6*170,k%30//6*204))
    for q in r: ImageDraw.Draw(q).rectangle((1018,1018,1023,1023),fill='white')
    return r
def city():
    A=Image.new('RGB',(1024,1024)); dk=(12,11,24); P=lambda im,x,y: A.paste(down(im) if im.width>1024 or im.width in(512,256) or im.height==512 else im,(x,y))
    w=[(255,210,140),(255,180,110),(190,225,255)]; n=[PINK,PU,CY]
    fs=[facade(8,12,dk,w,.45),facade(6,16,(14,10,28),w+n,.4),facade(4,12,(10,14,28),[CY,(120,200,255)],.7,.12),facade(12,16,(16,12,22),w,.55,.4),
        facade(8,10,(22,10,26),n,.35,.3,[(30,PINK),(94,CY)]),facade(3,14,(10,10,20),[(130,190,255),(90,140,255)],.75,.1),facade(10,14,(14,16,20),[GR,YE,w[0]],.35),facade(5,9,(20,14,18),[OR,w[0],RE],.45,.35,[(62,OR)])]
    for i,c in enumerate(fs): P(c,i*128,0)
    r1=[shop('NOODLES 24/7',RE,'🍜'),shop('BLADES + BOBA',CY,'🧋'),shop('KVC GARAGE',YE,'🔧'),container(),rock(),tree(),torii(),shop('PIGEON BANK',GR,'🐦')]
    for i,c in enumerate(r1): P(c,i*128,128)
    walk,d=cell(c=(40,38,56)); [d.rectangle((0,y*SS,128*SS,(y+1)*SS),fill=(26,24,40)) for y in range(0,128,32)]; [d.rectangle((x*SS,0,(x+1)*SS,128*SS),fill=(26,24,40)) for x in range(0,128,32)]
    pan,d=cell(c=(20,18,34)); d.rectangle((0,0,128*SS,8*SS),fill=PINK); d.rectangle((0,120*SS,128*SS,128*SS),fill=CY); [d.line((i*16*SS,8*SS,(i*16+16)*SS,120*SS),fill=(60,54,90),width=2*SS) for i in range(8)]
    r2=[road(0),road(1),road(2),noise(walk,5),stripes((30,24,10),YE),chevron(),hexfloor(),pan]
    for i,c in enumerate(r2): P(c,i*128,256)
    V=[('ラーメン',RE,YE,1),('電脳街',CY,PINK,1),('酒場',PINK,PU,1),('DRIFT',YE,RE,0),('夜',PU,CY,1),('薬局',GR,WH,1),('BRUH',WH,PINK,0),('刀剣屋',CY,CY,1),('SUSHI',OR,YE,0),('SIGMA',PU,YE,0),('温泉',PINK,WH,1),('67',YE,PINK,0),('KVC',CY,PU,0),('カラオケ',PINK,CY,1),('NO CAP',GR,PU,0),('猫',YE,OR,1)]
    for i,(t,a,b,j) in enumerate(V): P(vsign(t,a,b,j),i*64,384)
    H=[('NOODLE\nDISTRICT',RE,YE,'🍜',0),('TOUCH\nGRASS',GR,WH,'🌱',0),('FREE\nWI-FI*',CY,PINK,'📶',0),('LAUNDRY\n& SWORDS',CY,PU,'🧺',0),('AURA\nEXCHANGE',PU,YE,'💱',0),('COPIUM\n-50%',PINK,CY,'💊',0),('PIGEON\nCRIMES',WH,RE,'🐦',0),('NEED\nBRAKES?',YE,RE,'🛑',0),
       ('OPEN\nNEVER',RE,RE,None,0),('SKILL ISSUE\nLAW FIRM',YE,CY,None,0),('DOOMGRAM',PINK,PU,None,0),('電脳温泉',CY,PINK,None,1),('GRANDMA\nAPPROVED',GR,YE,'👵',0),('CAPY\nMOTORS',OR,WH,'🛞',0),('YOU ARE\nHERE (L)',WH,PINK,None,0),('DUCK\nTAX OFFICE',YE,GR,'🦆',0)]
    for i,(t,a,b,e,j) in enumerate(H): P(hsign(t,a,b,e,j),(i%8)*128,512+(i//8)*64)
    A.paste(down(skyline()),(0,640)); A.paste(faces(),(0,768)); A.paste(down(moon()),(0,896))
    rail,d=cell(c=(120,124,140)); [d.rectangle((0,y*SS,128*SS,(y+h)*SS),fill=c) for y,h,c in [(0,10,(180,186,205)),(34,22,(70,72,88)),(70,14,(170,176,195)),(100,28,(50,50,64))]]; P(rail,128,896)
    tun,d=cell(c=(26,24,40)); [d.rectangle((0,y*SS,128*SS,(y+2)*SS),fill=(16,14,26)) for y in range(0,128,21)]; d.rectangle((0,14*SS,128*SS,20*SS),fill=OR); P(glow(tun,5,.5),256,896)
    P(noise(cell(c=(34,34,46))[0],12),384,896)
    a=ImageDraw.Draw(A); a.rectangle((1018,1018,1023,1023),fill='white'); return A
def fx():
    n=1024; y,x=np.mgrid[0:256,0:256]/255*2-1; r=np.hypot(x,y); out=np.zeros((1024,1024,4)); out[...,:3]=1
    c=[np.clip(1-r,0,1)**2.2, np.exp(-(x*3.0)**2)*np.clip(1-abs(x),0,1), np.exp(-((r-.78)*9)**2)*(r<1), None, None, np.clip(1-r,0,1)**1.2*np.maximum(np.exp(-(x*14)**2),np.exp(-(y*14)**2)), None, None]
    rg=np.random.default_rng(5); s=np.zeros((256,256))
    for _ in range(60): a,b,q=rg.uniform(-.5,.5),rg.uniform(-.5,.5),rg.uniform(.15,.42); s+=np.clip(1-np.hypot(x-a,y-b)/q,0,1)**1.3*.16
    c[3]=np.clip(s,0,1)*np.clip(1.25-r*1.25,0,1)
    c[4]=np.exp(-((y-.55*(1-x*x)*.0)*7)**2)*np.clip(1-abs(x),0,1)**.6
    hx=np.maximum(abs(x),abs(x)*.5+abs(y)*.866); c[6]=np.exp(-((hx-.75)*14)**2)
    c[7]=np.clip(1-r,0,1)**3+.7*np.exp(-(y*30)**2)*np.clip(1-abs(x),0,1)**1.5
    for i,v in enumerate(c): out[(i//4)*256:(i//4)*256+256,(i%4)*256:(i%4)*256+256,3]=np.clip(v,0,1)
    out[-8:,-8:,3]=1; return Image.fromarray(np.uint8(out*255)).resize((256,256),Image.BOX)
def portrait(i):                                                     # 128x128 call pictures
    T=[((40,130,210),(26,10,70)),((190,70,150),(50,10,70)),((230,110,40),(70,14,20)),((60,190,230),(20,14,80)),((220,160,30),(70,30,10)),((150,70,220),(34,10,70)),((210,20,60),(36,0,18)),((90,160,130),(14,30,50))][i]; im=Image.new('RGBA',(512,512)); d=ImageDraw.Draw(im)
    for y in range(512): d.line((0,y,512,y),fill=tuple(int(T[0][k]*(1-y/512)+T[1][k]*y/512) for k in range(3))+(255,))
    for k in range(7): d.polygon([(-200+k*130,512),(-140+k*130,512),(160+k*130,0),(100+k*130,0)],fill=tuple(min(255,int(v*.80)) for v in T[0])+(255,)) if k%2 else None
    im=im.filter(ImageFilter.GaussianBlur(2)); n=CASTN[i]; k=3.1 if n in('grandma','ceo','dj') else 2.75; im.alpha_composite(anime.render(anime.CAST[n],'flat smug shout smug smug smug evil smug'.split()[i],512,512,k,256,236,True,1)); return im.convert('RGB').resize((128,128),Image.LANCZOS)
def outlined(txt,font,size,ow,fillc,grad=None):
    f=ft(font,size*SS); l,t,r,b=f.getbbox(txt,stroke_width=ow*SS); im=Image.new('RGBA',(r-l+8,b-t+8)); ImageDraw.Draw(im).text((4-l,4-t),txt,font=f,fill=fillc,stroke_width=int(ow*SS),stroke_fill=(0,0,0,255)); return im
def icons():
    """ping, burst, rollback, freeze, heart, play, next, car lag / 64 pixels each, white with alpha so the game can tint them"""
    import math
    S=8; out=Image.new('RGBA',(512,64),(0,0,0,0))
    def ic(i,fn):
        m=Image.new('L',(64*S,64*S)); d=ImageDraw.Draw(m); fn(d); m=m.resize((64,64),Image.LANCZOS); q=Image.new('RGBA',(64,64),(255,255,255,0)); q.putalpha(m); out.paste(q,(i*64,0))
    P=lambda *a:[(x*S,y*S) for x,y in a]
    def ping(d):
        d.ellipse([10*S,14*S,46*S,50*S],outline=255,width=5*S); d.line(P((28,22),(28,33),(36,38)),fill=255,width=4*S,joint='curve'); d.polygon(P((60,4),(38,30),(46,30),(34,60),(60,24),(51,24)),fill=0); d.polygon(P((60,6),(42,28),(49,28),(38,56),(58,26),(51,26)),fill=255)
    def burst(d):
        for k,(x,y) in enumerate(((6,8),(14,26),(22,44))): d.rounded_rectangle([x*S,y*S,(x+26)*S,(y+13)*S],3*S,fill=255); d.polygon(P((x+30,y+1),(x+39,y+6.5),(x+30,y+12)),fill=255)
    def roll(d):
        d.arc([10*S,10*S,54*S,54*S],-60,215,fill=255,width=6*S); a=math.radians(-60); x,y=32+19*math.cos(a),32+19*math.sin(a); d.polygon(P((x-15,y-1),(x+4,y-13),(x+5,y+11)),fill=255); d.line(P((32,20),(32,33),(41,38)),fill=255,width=4*S,joint='curve')
    def frz(d):
        for k in range(3):
            a=math.pi*k/3+math.pi/2; c,s=math.cos(a),math.sin(a); d.line(P((32-26*c,32-26*s),(32+26*c,32+26*s)),fill=255,width=5*S)
            for sg in(1,-1):
                bx,by=32+15*c*sg,32+15*s*sg
                for t in(.75,-.75): d.line(P((bx,by),(bx+10*math.cos(a+t+(0 if sg>0 else math.pi)),by+10*math.sin(a+t+(0 if sg>0 else math.pi)))),fill=255,width=4*S)
    def heart(d):
        d.ellipse([7*S,12*S,34*S,38*S],fill=255); d.ellipse([30*S,12*S,57*S,38*S],fill=255); d.polygon(P((9.5,32),(54.5,32),(32,57)),fill=255); d.rectangle([20*S,24*S,44*S,34*S],fill=255)
    def play(d): d.polygon(P((16,8),(54,32),(16,56)),fill=255)
    def nxt(d): d.polygon(P((8,10),(40,32),(8,54)),fill=255); d.rectangle([44*S,10*S,53*S,54*S],fill=255)
    def lagcar(d):
        d.rounded_rectangle([6*S,28*S,50*S,44*S],6*S,fill=255); d.polygon(P((14,29),(20,16),(38,16),(45,29)),fill=255); d.ellipse([11*S,38*S,23*S,50*S],fill=255); d.ellipse([34*S,38*S,46*S,50*S],fill=255)
        for y in(18,26,34): d.line(P((52,y),(62,y)),fill=255,width=3*S)
    for i,fn in enumerate((ping,burst,roll,frz,heart,play,nxt,lagcar)): ic(i,fn)
    return out
def ui():
    A=Image.new('RGBA',(1024,1024),(0,0,0,0)); x=y=1; rowh=0; out=[]; lhs=[]
    for name,size,ow in [('ChakraPetch-Bold.ttf',12,0),('ChakraPetch-Bold.ttf',16,0),('Anton.ttf',27,1.6),('Orbitron-Black.ttf',22,1.2)]:
        f=ft(name,size*SS); asc,desc=f.getmetrics(); g=[]; lhs.append((asc+desc)/SS)
        for c in range(32,127):
            ch=chr(c); adv=f.getlength(ch)/SS; bb=f.getbbox(ch,stroke_width=int(ow*SS))
            if bb[2]<=bb[0] or ch==' ': g.append((0,0,0,0,0,0,adv)); continue
            ox=math.floor(bb[0]/SS)-1; oy=math.floor(bb[1]/SS)-1; w=math.ceil(bb[2]/SS)+1-ox; h=math.ceil(bb[3]/SS)+1-oy
            im=Image.new('RGBA',(w*SS,h*SS),(255,255,255,0) if not ow else (0,0,0,0)); ImageDraw.Draw(im).text((-ox*SS,-oy*SS),ch,font=f,fill='white',stroke_width=int(ow*SS),stroke_fill=(10,4,20,255))
            a=np.asarray(im,float); al=a[...,3:]/255; pm=np.concatenate([a[...,:3]*al,a[...,3:]],2).reshape(h,SS,w,SS,4).mean((1,3)); q=pm.copy(); nz=pm[...,3]>0; q[...,:3]=0 if ow else 255; q[nz,:3]=pm[nz,:3]*255/pm[nz,3:]
            if x+w+1>1022: x=1; y+=rowh+1; rowh=0
            A.paste(Image.fromarray(np.uint8(np.clip(q,0,255)),'RGBA'),(x,y)); g.append((x,y,w,h,ox,oy,adv)); x+=w+1; rowh=max(rowh,h)
        out.append(g)
    print('font rows used',y+rowh); assert y+rowh<760
    for i in range(8): A.paste(portrait(i),(i*128,768))
    A.paste(icons(),(0,200))
    # logo, 512x112
    L=Image.new('RGBA',(2048,448)); t='DRIFTBLADE'; f=ft('Orbitron-Black.ttf',268); m=Image.new('L',L.size); w=f.getlength(t); ImageDraw.Draw(m).text((1024,224),t,font=f,fill=255,anchor='mm'); m=m.transform(m.size,Image.AFFINE,(1,.22,-50,0,1,0),Image.BICUBIC)
    st=m.filter(ImageFilter.MaxFilter(25)); g=np.zeros((448,2048,3)); yy=np.linspace(0,1,448)[:,None]; xx=np.linspace(0,1,2048)[None]; 
    for k in range(3): g[...,k]=np.where(yy<.5,mixc(WH,CY,yy*2)[k],mixc(PINK,(120,20,160),yy*2-1)[k])
    L.paste(Image.new('RGB',L.size,(12,4,26)),(0,0),st); L.paste(Image.fromarray(np.uint8(g)),(0,0),m); d=ImageDraw.Draw(L); d.polygon([(40,268),(2008,150),(2008,158),(40,286)],fill=(12,4,26,255)); d.polygon([(40,276),(2030,150),(40,280)],fill=(255,255,255,255))
    L=L.resize((512,112),Image.LANCZOS); A.paste(L,(0,900))
    sk=down(skyline()).convert('RGBA'); q=np.asarray(sk).copy(); q[...,3]=np.where(q[...,:3].max(2)>13,255,0); q[110:,:,:3]=q[110:,:,:3]*np.linspace(1,.6,18)[:,None,None]; A.paste(Image.fromarray(q),(0,610))
    mo=down(moon()).convert('RGBA'); ma=Image.new('L',(512,512)); ImageDraw.Draw(ma).ellipse((24,24,488,488),fill=255); mo.putalpha(ma.resize((128,128),Image.LANCZOS)); A.paste(mo,(896,470))
    ImageDraw.Draw(A).rectangle((1018,1018,1023,1023),fill='white')
    with open(os.path.join(ROOT,'source','font_data.h'),'w') as h:
        h.write('// Generated by tools/gen_assets.py\ntypedef struct { short x,y; signed char w,h,ox,oy; float adv; } Glyph;\nstatic const float font_lh[4]={%s};\nstatic const Glyph font_g[4][95]={\n'%','.join('%.2ff'%v for v in lhs))
        for g in out: h.write('{'+','.join('{%d,%d,%d,%d,%d,%d,%.2ff}'%t for t in g)+'},\n')
        h.write('};\n')
    return A
def mixc(a,b,t): t=np.clip(t,0,1); return [a[k]*(1-t)+b[k]*t for k in range(3)]
# ---- 3DS texture packing: 8x8 tiles in Z order, bottom row first
Z=[(sum(((i>>(2*b))&1)<<b for b in range(3)),sum(((i>>(2*b+1))&1)<<b for b in range(3))) for i in range(64)]
def tile(a):
    a=a[::-1]; h,w=a.shape[:2]; t=a.reshape(h//8,8,w//8,8,-1).swapaxes(1,2); return np.stack([t[:,:,y,x] for x,y in Z],2).reshape(-1,a.shape[2])
BAY=np.array([[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]])/16-.47
def pack(im,fmt,levels):
    out=b''; im=im.convert('RGBA')
    for l in range(levels):
        q=im if l==0 else im.resize((im.width>>l,im.height>>l),Image.BOX); a=np.asarray(q,float); B=np.tile(BAY,(q.height//4,q.width//4))[...,None]
        if l and fmt!='rgba8': a=a.copy(); a[-1,-1]=255
        def Q(v,bits): m=(1<<bits)-1; return np.uint32(np.clip(np.floor(v/255*m+.5+B[...,0]*.9),0,m))
        if fmt=='565': p=Q(a[...,0],5)<<11|Q(a[...,1],6)<<5|Q(a[...,2],5); s=tile(np.uint16(p)[...,None]).astype('<u2').tobytes()
        elif fmt=='4444': p=Q(a[...,0],4)<<12|Q(a[...,1],4)<<8|Q(a[...,2],4)<<4|np.uint32(np.clip(np.floor(a[...,3]/17+.5),0,15)); s=tile(np.uint16(p)[...,None]).astype('<u2').tobytes()
        else: s=tile(np.uint8(a)[...,::-1]).tobytes()
        out+=s
    return out
def etc(im,levels,alpha):                                            # ETC1, blocks in the console's order; with 4 bit alpha when asked
    import etcpak; out=b''
    for l in range(levels):
        q=im if l==0 else im.resize((im.width>>l,im.height>>l),Image.BOX); a=np.asarray(q.convert('RGBA'))[::-1].copy(); h,w=a.shape[:2]; al=a[...,3].copy(); a[...,3]=255
        if l: a[0,-1,:3]=255
        n=w//4*(h//4); c=np.frombuffer(etcpak.compress_etc1_rgb(a.tobytes(),w,h),np.uint8).reshape(h//4,w//4,8)[...,::-1]
        if alpha: t=np.clip(np.round(al/17),0,15).astype(np.uint8).reshape(h//4,4,w//4,4).transpose(0,2,3,1).reshape(h//4,w//4,16); c=np.concatenate([t[...,0::2]|t[...,1::2]<<4,c],2)
        c=c.reshape(h//8,2,w//8,2,-1).transpose(0,2,1,3,4); out+=c.tobytes()
    return out
def lz(b):
    import lz4.block; c=lz4.block.compress(b,mode='high_compression',compression=12,store_size=False); return struct.pack('<II',len(b),len(c))+c
def save(name,im,fmt,levels):
    with open(os.path.join(ROOT,'romfs',name+'.tex'),'wb') as f: f.write(struct.pack('<4sHHHH','KVTX'.encode(),im.width,im.height,{'565':3,'4444':4,'rgba8':0,'etc1':12,'etc1a4':13}[fmt],levels)+lz(etc(im,levels,fmt=='etc1a4') if fmt.startswith('etc') else pack(im,fmt,levels)))
    im.convert('RGBA').save('/tmp/atlas_%s.png'%name)
if __name__=='__main__':
    os.makedirs(os.path.join(ROOT,'romfs'),exist_ok=True); part=sys.argv[1:]
    import memes2, memes3
    if not part or 'city' in part: save('city',city(),'565',4)
    if not part or 'meme' in part:
        for n,q in zip(('meme','meme2','meme3','meme4','meme5'),[memes.sheet(),*memes2.sheets(),*memes3.sheets()]): ImageDraw.Draw(q).rectangle((1016,1016,1023,1023),fill='white'); save(n,q,'etc1',3)
        L=[memes.NAMES,memes2.N2,memes2.N3,memes3.N4,memes3.N5]; N=sum(L,[]); f=[0]
        for l in L: f.append(f[-1]+len(l))
        open(os.path.join(ROOT,'source','meme_names.h'),'w').write('// Generated by tools/gen_assets.py\n#define MEMES %d\n#define SHEETS 5\nstatic const int meme_first[6]={%s};\nstatic const char *const meme_name[MEMES]={%s};\n'%(len(N),','.join(map(str,f)),','.join('"%s"'%n for n in N)))
    if not part or 'cast' in part:
        for n,q in zip(('cast1','cast2','cast3'),cast()): save(n,q,'etc1a4',1)
    if not part or 'ui' in part: save('ui',ui(),'4444',1); save('fx',fx(),'rgba8',1)
    os.system('ls -la '+os.path.join(ROOT,'romfs'))
