"""Builds the texture sheets (romfs/*.tex, 3DS tiled order, with mipmaps) and source/font_data.h."""
import sys, os; sys.path.insert(0,os.path.dirname(__file__))
from PIL import Image, ImageDraw, ImageFont, ImageFilter
import numpy as np, random, math, struct
import memes
from memes import emoji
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
    for i in range(4): e=emoji(glyph,20); im.paste(e.resize((20*SS,20*SS)),((12+29*i)*SS,int(74*SS)),e.resize((20*SS,20*SS)))
    d=ImageDraw.Draw(im); d.rectangle((3*SS,8*SS,125*SS,38*SS),fill=(8,6,16),outline=k,width=2*SS); f=ft('Anton.ttf',22*SS)
    d.text((64*SS,23*SS),sign,font=f,fill=k,anchor='mm'); d.rectangle((0,38*SS,128*SS,44*SS),fill=tuple(int(v*.8) for v in k)); return glow(im,4,.55)
def vsign(t,k,k2,cjk=False):
    im,d=cell(64,128,(10,6,18)); d.rounded_rectangle((3*SS,3*SS,61*SS,125*SS),8*SS,outline=k2,width=2*SS); n=len(t); f=ft(CJK if cjk else 'Anton.ttf',min(108/n*(.92 if cjk else 1.0),44)*SS)
    for i,ch in enumerate(t): d.text((32*SS,(10+108/n*(i+.5))*SS),'|' if ch=='ー' else ch,font=f,fill=k,anchor='mm')
    return glow(glow(im,5,.8),2,.4)
def hsign(t,k,k2,e=None,cjk=False):
    im,d=cell(128,64,(10,6,18)); d.rounded_rectangle((3*SS,3*SS,125*SS,61*SS),8*SS,outline=k2,width=2*SS); x=66; w=112
    if e: q=emoji(e,44).resize((44*SS,44*SS)); im.paste(q,(8*SS,10*SS),q); x=88; w=66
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
def faces():
    im=Image.new('RGB',(1024,128)); 
    E=[('o','o','-'),('^','^','w'),('>','<','A'),('x','x','~'),('-','-','_'),('O','O','o'),('$','$','D'),('L','L',''),('@','@','?'),('♥','♥','u'),('T','T','n'),('6','7',''),('!','!','!'),('W','W',''),('#','#','='),('•','•','3')]
    for j,(k,b) in enumerate([(CY,(4,20,34)),(RE,(36,4,10))]):
        for i,(l,r,m) in enumerate(E):
            c,d=cell(64,64,b); f=ft('/usr/share/fonts/opentype/noto/NotoSansCJK-Black.ttc',26*SS)
            d.text((19*SS,24*SS),l,font=f,fill=k,anchor='mm'); d.text((45*SS,24*SS),r,font=f,fill=k,anchor='mm'); d.text((32*SS,47*SS),m,font=f,fill=k,anchor='mm')
            for y in range(0,64,4): d.rectangle((0,y*SS,64*SS,(y+.8)*SS),fill=tuple(v//2 for v in b))
            im.paste(down(glow(c,3,.7)),(i*64,j*64))
    return im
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
def rendered(i):                                                     # portraits made from the 3D models (host/driftblade_host portraits)
    p=os.path.join(ROOT,'assets','portraits','p%d.png'%i)
    if not os.path.exists(p): return None
    T=[((40,130,210),(26,10,70)),0,((200,80,30),(60,12,20)),((30,150,190),(20,10,70)),((190,130,20),(60,24,10)),((130,50,200),(28,8,60)),((190,10,50),(30,0,14))][i]; im=Image.new('RGBA',(512,512)); d=ImageDraw.Draw(im)
    for y in range(512): d.line((0,y,512,y),fill=tuple(int(T[0][k]*(1-y/512)+T[1][k]*y/512) for k in range(3))+(255,))
    for k in range(7): d.polygon([(-200+k*130,512),(-140+k*130,512),(160+k*130,0),(100+k*130,0)],fill=tuple(min(255,int(v*.78)) for v in T[0])+(255,)) if k%2 else None
    im=im.filter(ImageFilter.GaussianBlur(3)); im.alpha_composite(Image.open(p).convert('RGBA').resize((512,512),Image.LANCZOS)); return im.convert('RGB').resize((128,128),Image.LANCZOS)
def portrait(i):                                                     # 128x128 codec faces
    im=Image.new('RGB',(512,512)); d=ImageDraw.Draw(im); T=[((20,60,110),(8,8,30)),((110,50,120),(20,8,40)),((120,40,20),(30,6,8)),((20,100,110),(4,14,30)),((100,60,10),(20,10,4)),((90,20,90),(16,4,24)),((110,0,30),(8,0,8)),((40,90,40),(6,16,10))][i]
    for y in range(512): d.line((0,y,512,y),fill=tuple(int(T[0][k]*(1-y/512)+T[1][k]*y/512) for k in range(3)))
    def el(x,y,rx,ry,c,**k): d.ellipse((x-rx,y-ry,x+rx,y+ry),fill=c,**k)
    def po(p,c): d.polygon(p,fill=c)
    if i==0:   # Kai: hood, visor, scar light
        po([(60,512),(110,400),(256,370),(402,400),(452,512)],(26,28,48)); po([(200,400),(256,470),(312,400)],(230,60,110))
        el(256,250,112,140,(232,190,165)); po([(130,250),(120,130),(190,60),(270,36),(350,70),(396,150),(384,260),(350,170),(300,210),(270,140),(230,200),(190,150),(150,220)],(236,240,255)); po([(150,200),(180,110),(210,190)],(120,220,255))
        po([(150,240),(362,240),(350,292),(270,300),(256,284),(242,300),(162,292)],(14,16,30)); d.line((160,262,352,262),fill=CY,width=9); d.line((225,345,285,338),fill=(120,60,60),width=7); d.line((330,300,346,350),fill=PINK,width=7)
    if i==1:   # Grandma.exe
        q=emoji('👵',92).resize((400,400)); im.paste(q,(56,80),q); d=ImageDraw.Draw(im); d.rectangle((150,215,362,262),fill=(20,10,40)); d.line((160,238,352,238),fill=PINK,width=12); [d.line((0,y,512,y),fill=(255,150,230) if y%32==0 else T[1],width=1) for y in range(0,512,16)]
    if i in(2,3,4,5,6):
        k=[OR,CY,YE,PU,RE][i-2]; b=[(70,40,34),(26,50,70),(80,66,30),(48,26,70),(24,8,16)][i-2]
        po([(20,512),(80,390),(256,350),(432,390),(492,512)],b); po([(40,512),(96,410),(150,400),(120,512)],k); po([(472,512),(416,410),(362,400),(392,512)],k)
        if i==2: [po([(x,120),(x+44,120),(x+22+(x-234)*.25,30)],k) for x in (130,234,338)]
        if i==3: po([(110,140),(60,420),(130,380)],(200,240,255)); po([(402,140),(452,420),(382,380)],(200,240,255))
        if i==4: po([(80,150),(256,40),(432,150)],(200,60,40)); d.rectangle((80,150,432,166),fill=(255,220,100))
        if i==5: po([(150,110),(180,20),(256,80),(332,20),(362,110)],YE)
        if i==6: [el(256+190*math.cos(a),220+190*math.sin(a),24,24,RE) for a in [k*math.pi/5 for k in range(10)]]
        d.rounded_rectangle((116,120,396,380),34,fill=tuple(min(255,int(v*1.6)) for v in b),outline=k,width=9); d.rounded_rectangle((142,146,370,340),20,fill=(6,6,16))
        t=[('>','<','A'),('-','^','v'),('•','•','ω'),('$','$','D'),('◉','◉','')][i-2]; f=ft(CJK,120); d.text((200,228),t[0],font=f,fill=k,anchor='mm'); d.text((312,228),t[1],font=f,fill=k,anchor='mm'); d.text((256,300),t[2],font=ft(CJK,76),fill=k,anchor='mm')
    if i==7: q=emoji('🐦',96).resize((420,420)); im.paste(q,(46,70),q)
    im=glow(im.resize((512,512)),3,.25); return im.resize((128,128),Image.LANCZOS)
def outlined(txt,font,size,ow,fillc,grad=None):
    f=ft(font,size*SS); l,t,r,b=f.getbbox(txt,stroke_width=ow*SS); im=Image.new('RGBA',(r-l+8,b-t+8)); ImageDraw.Draw(im).text((4-l,4-t),txt,font=f,fill=fillc,stroke_width=int(ow*SS),stroke_fill=(0,0,0,255)); return im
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
    for i in range(8): A.paste((rendered(i) if i<7 else None) or portrait(i),(i*128,768))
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
def lz(b):
    import lz4.block; c=lz4.block.compress(b,mode='high_compression',compression=12,store_size=False); return struct.pack('<II',len(b),len(c))+c
def save(name,im,fmt,levels):
    with open(os.path.join(ROOT,'romfs',name+'.tex'),'wb') as f: f.write(struct.pack('<4sHHHH','KVTX'.encode(),im.width,im.height,{'565':3,'4444':4,'rgba8':0}[fmt],levels)+lz(pack(im,fmt,levels)))
    im.convert('RGBA').save('/tmp/atlas_%s.png'%name)
if __name__=='__main__':
    os.makedirs(os.path.join(ROOT,'romfs'),exist_ok=True)
    save('city',city(),'565',4); s=memes.sheet(); ImageDraw.Draw(s).rectangle((1018,1018,1023,1023),fill='white'); save('meme',s,'565',3)
    import memes2; a,b=memes2.sheets()
    for n,q in (('meme2',a),('meme3',b)): ImageDraw.Draw(q).rectangle((1018,1018,1023,1023),fill='white'); save(n,q,'565',3)
    N=memes.NAMES+memes2.N2+memes2.N3; assert len(N)==60+len(memes2.N2)+len(memes2.N3)
    open(os.path.join(ROOT,'source','meme_names.h'),'w').write('// Generated by tools/gen_assets.py\n#define MEMES %d\nstatic const int meme_first[4]={0,60,%d,%d};\nstatic const char *const meme_name[MEMES]={%s};\n'%(len(N),60+len(memes2.N2),len(N),','.join('"%s"'%n for n in N)))
    save('ui',ui(),'4444',1); save('fx',fx(),'rgba8',1)
    os.system('ls -la '+os.path.join(ROOT,'romfs'))
