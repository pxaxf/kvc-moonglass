"""Draws the first 60 meme pictures (128x128 each): own anime characters (anime.py), objects from Noto Color Emoji (OFL) inked over, own text."""
from PIL import Image, ImageDraw, ImageFont, ImageFilter, ImageEnhance, ImageChops
import numpy as np, os, random, math
A=os.path.join(os.path.dirname(__file__),'..','assets','fonts'); EM='/usr/share/fonts/truetype/noto/NotoColorEmoji.ttf'
S=4; W=128*S
_f=ImageFont.truetype(EM,109)
def emoji(ch,size,rot=0,flip=False):
    im=Image.new('RGBA',(140,140)); ImageDraw.Draw(im).text((2,6),ch,font=_f,embedded_color=True); b=im.getbbox(); im=im.crop(b)
    m=max(im.size); q=Image.new('RGBA',(m,m)); q.paste(im,((m-im.width)//2,(m-im.height)//2)); im=q
    if flip: im=im.transpose(Image.FLIP_LEFT_RIGHT)
    im=im.resize((int(size*S),)*2,Image.LANCZOS)
    return im.rotate(rot,expand=True,resample=Image.BICUBIC) if rot else im
import anime
def ink(im,k=1.0):                                                    # object with a drawn outline and flat colours, to sit next to the characters
    p=int(max(3,im.width*.022)); q=Image.new('RGBA',(im.width+4*p,)*2); q.paste(im,(2*p,2*p)); a=q.getchannel('A'); rgb=q.convert('RGB').filter(ImageFilter.ModeFilter(max(3,im.width//60|1))); rgb=ImageEnhance.Color(rgb).enhance(1.15)
    n=np.asarray(rgb,float); n=np.round(n/36)*36; o=a.filter(ImageFilter.MaxFilter(p*2//2*2+1)); r=Image.new('RGBA',q.size,(34,20,48,0)); r.putalpha(o); f=Image.fromarray(np.uint8(np.clip(n,0,255))).convert('RGBA'); f.putalpha(a); r.alpha_composite(f); return r
def put(c,ch,x,y,size,rot=0,flip=False):
    if anime.EMO.get(ch) or anime.EMO.get(ch.replace('\ufe0f','')):
        if size>=52 and c.width==W:                                    # large: half-length figure down to the lower edge
            w=int(size*S*1.9); top=max(0,int((y-size*.66)*S)); k=size/128*S*.70; h=W-top; e=anime.emo_bust(ch,w,h,k,w/2,(y-size*.02)*S-top,math.radians(rot)*.5); 
        else: e=anime.emo(ch,int(size*S*1.08)); top=int(y*S-e.height/2); w=e.width; e=e.rotate(rot,resample=Image.BICUBIC) if rot else e
        if flip: e=e.transpose(Image.FLIP_LEFT_RIGHT)
        L=Image.new('RGBA',c.size,(0,0,0,0)); L.paste(e,(int(x*S-w/2),top)); c.alpha_composite(L); return
    e=ink(emoji(ch,size,0,flip)); e=e.rotate(rot,expand=True,resample=Image.BICUBIC) if rot else e; c.alpha_composite(e,(max(0,int(x*S-e.width/2)),max(0,int(y*S-e.height/2)))) if x*S-e.width/2>=0 and y*S-e.height/2>=0 else c.paste(e,(int(x*S-e.width/2),int(y*S-e.height/2)),e)
def fnt(n,s): return ImageFont.truetype(os.path.join(A,n),int(s*S))
def fit(d,t,font,mx,mw,mn=8):
    s=mx
    while s>mn and max(d.textlength(l,font=fnt(font,s)) for l in t.split('\n'))>mw*S: s-=.5
    return s
def cap(c,t,y,mx=24,anchor='top',fill='white'):
    if not t: return
    d=ImageDraw.Draw(c); s=fit(d,t,'Anton.ttf',mx,122); f=fnt('Anton.ttf',s); ls=t.split('\n'); lh=s*1.18
    if anchor=='bot': y=y-lh*len(ls)
    for i,l in enumerate(ls): d.text((64*S,(y+i*lh)*S),l,font=f,fill=fill,anchor='mt',stroke_width=int(s*.09*S)+S//2,stroke_fill='black')
def bg(a,b,kind='v'):
    a=np.array(a,float);b=np.array(b,float); y,x=np.mgrid[0:W,0:W]/W
    t={'v':y,'r':np.clip(np.hypot(x-.5,y-.5)*1.5,0,1),'d':(x+y)/2,'rays':(np.sin(np.arctan2(y-.5,x-.5)*14)>0)*.8+.1}[kind][...,None]
    return Image.fromarray(np.uint8(np.clip(a*(1-t)+b*t,0,255))).convert('RGBA')
def fry(im,k=1):
    a=im.convert('RGB'); a=ImageEnhance.Color(a).enhance(1+2.2*k); a=ImageEnhance.Contrast(a).enhance(1+.9*k); a=ImageEnhance.Sharpness(a.resize((256,256))).enhance(5).resize((W,W))
    n=np.asarray(a,float); n+=np.random.default_rng(3).normal(0,22*k,n.shape); n*=np.array([1.25,1.02,.75]); return Image.fromarray(np.uint8(np.clip(n,0,255))).convert('RGBA')
def flare(c,x,y,r=26,k=(255,60,40)):
    g=np.zeros((W,W,3)); Y,X=np.mgrid[0:W,0:W]; d=np.hypot(X-x*S,Y-y*S); v=np.exp(-(d/(r*S*.45))**2)+.8*np.exp(-np.abs(Y-y*S)/(1.6*S))*np.exp(-np.abs(X-x*S)/(r*S))
    n=np.asarray(c.convert('RGB'),float)+v[...,None]*np.array(k)*1.6; return Image.fromarray(np.uint8(np.clip(n,0,255))).convert('RGBA')
def pic(ems,top='',bot='',c0=(40,60,120),c1=(10,10,30),kind='v',fr=0,fl=None,mx=24):
    c=bg(c0,c1,kind)
    for e in ems: put(c,*e)
    if fr: c=fry(c,fr)
    for f in fl or []: c=flare(c,*f)
    cap(c,top,3,mx); cap(c,bot,125,mx,'bot'); return c
def post(txt,ems,c0=(70,80,110),c1=(25,25,45),h=44,sz=13,**k):      # the white-bar caption style
    c=bg(c0,c1,k.get('kind','v'))
    for e in ems: put(c,*e)
    if k.get('fr'): c=fry(c,k['fr'])
    for f in k.get('fl',[]): c=flare(c,*f)
    d=ImageDraw.Draw(c); d.rectangle((0,0,W,h*S),fill='white'); s=fit(d,txt,'ChakraPetch-Bold.ttf',sz,120,7); f=fnt('ChakraPetch-Bold.ttf',s)
    ls=txt.split('\n'); y0=(h-len(ls)*s*1.12)/2
    for i,l in enumerate(ls): d.text((5*S,(y0+i*s*1.12)*S),l,font=f,fill='black')
    return c
def rows(items,bgc=('white',)):                                      # reaction left, text right
    c=Image.new('RGBA',(W,W),'white'); d=ImageDraw.Draw(c); n=len(items); h=128/n
    cols=[(255,196,80),(120,220,255),(255,140,200),(170,255,150),(190,150,255)]
    for i,(e,t) in enumerate(items):
        d.rectangle((0,i*h*S,min(56,h*1.2)*S,(i+1)*h*S),fill=cols[i%5]); put(c,e,min(56,h*1.2)/2,i*h+h/2,min(h*.88,50)); d=ImageDraw.Draw(c)
        x=min(56,h*1.2)+4; s=fit(d,t,'ChakraPetch-Bold.ttf',15,128-x-3,7); f=fnt('ChakraPetch-Bold.ttf',s); ls=t.split('\n'); y0=i*h+(h-len(ls)*s*1.12)/2
        for j,l in enumerate(ls): d.text((x*S,(y0+j*s*1.12)*S),l,font=f,fill='black')
        d.line((0,(i+1)*h*S,W,(i+1)*h*S),fill='black',width=S)
    return c
def chart(title,bars,k=(255,60,120)):
    c=Image.new('RGBA',(W,W),'white'); d=ImageDraw.Draw(c); s=fit(d,title,'ChakraPetch-Bold.ttf',12,120,7); d.multiline_text((4*S,4*S),title,font=fnt('ChakraPetch-Bold.ttf',s),fill='black')
    n=len(bars); y=36
    for t,v in bars:
        d.text((4*S,y*S),t,font=fnt('ChakraPetch-Bold.ttf',9.5),fill=(40,40,40)); d.rectangle((4*S,(y+12)*S,(4+max(v,.012)*118)*S,(y+20)*S),fill=k); y+=88/n
    return c
def pie(title,parts):
    c=Image.new('RGBA',(W,W),'white'); d=ImageDraw.Draw(c); s=fit(d,title,'ChakraPetch-Bold.ttf',12,120,7); d.multiline_text((4*S,3*S),title,font=fnt('ChakraPetch-Bold.ttf',s),fill='black')
    a=-90; col=[(255,50,110),(40,200,255),(255,200,40)]
    for i,(t,v) in enumerate(parts):
        d.pieslice((8*S,34*S,70*S,96*S),a,a+v*3.6,fill=col[i]); a+=v*3.6; d.rectangle((6*S,(100+i*9)*S,12*S,(106+i*9)*S),fill=col[i]); d.text((15*S,(98+i*9)*S),t,font=fnt('ChakraPetch-Bold.ttf',8.5),fill='black')
    return c
def pack(title,es):
    c=Image.new('RGBA',(W,W),'white'); cap(c,title,2,15)
    for i,e in enumerate(es): put(c,e,24+40*(i%3),50+42*(i//3),34)
    return c
def moai(n=1,**k): return [('🗿',64,66,86)] if n==1 else [('🗿',26+38*i,70,46) for i in range(n)]
R=random.Random(7)
M=[
 pic(moai(),'BRUH','',(120,20,20),(20,0,0),'r',1,[(47,52),(80,52)]),
 pic([('💀',64,66,82)],'','SKILL ISSUE',(20,20,20),(90,90,90),'r',.6),
 post("me: I'll just drift one corner\nalso me at 3am:",[('🚗',64,92,62,18),('🔥',20,104,30),('🔥',104,70,24)],h=36),
 pic([('🐈',64,72,84)],'CAT.','that is the whole post',(250,170,190),(120,80,200)),
 pic([('🦝',64,74,80),('🗑️',108,100,34)],'HE IS','ONE OF US',(60,90,60),(10,30,20)),
 pic([('🐒',64,70,80)],'MONKE','DOES NOT PAY RENT',(60,160,60),(10,40,10),'rays'),
 rows([('🙅','braking'),('😎','drifting into\na noodle shop')]),
 rows([('🧠','walk'),('🤔','drive'),('🤯','drift'),('🌌','sword out of\ncar window')]),
 pie("reasons I crashed",[("the wall was there",50),("the wall was also there",45),("skill issue",5)]),
 chart("things scarier\nthan the final boss",[("sharks",.2),("ghosts",.3),("mom: we need to talk",1)]),
 post("POV: you said\n'one more run'",[('💀',64,86,66),('🕒',106,60,28)],c0=(30,30,60),h=34),
 pic([('🐸',64,72,74),('🍵',100,102,34)],'NONE OF','MY BUSINESS THO',(200,230,200),(60,120,60)),
 pic([('🤡',64,70,80)],'LEARNS THE PARRY','PARRIES THE WALL',(255,220,90),(230,60,90),'rays'),
 pic([('🗿',64,68,78),('🍷',104,92,36)],'AURA','+1000',(60,0,90),(0,0,0),'r'),
 pic([('🫠',64,68,82)],'AURA','-9999',(250,120,60),(120,10,30)),
 post("nobody:\nabsolutely nobody:\ncyber grandma:",[('👵',50,92,56),('⚔️',92,92,46)],h=46,sz=12),
 pic([('🐕',64,78,82),('🔥',18,40,30),('🔥',108,46,34),('🔥',24,108,28)],'ENGINE IS ON FIRE','VERY WARM. MUCH FINE.',(255,170,60),(160,30,10),mx=18),
 pic([('🥖',64,68,100,-35)],'LEGALLY','A KATANA',(200,220,255),(90,110,180)),
 pic([('🐟',64,66,86)],'FISH','.',(80,200,255),(0,40,120)),
 pic([('🚪',64,70,84)],'DOOR','(sold separately)',(230,230,210),(130,130,110)),
 pack('TOUGE STARTER PACK',['🚗','🍜','🌧️','🧦','😮‍💨','📼']),
 pack('BOSS STARTER PACK',['🤖','📢','💢','🎻','🦵','💥']),
 pic([('👁️',40,64,46),('👁️',88,64,46),('👄',64,100,42)],'IT','SAW THE DRIFT',(250,200,170),(240,150,120)),
 pic([('🍜',64,74,84)],'THE NOODLES','ARE NON NEGOTIABLE',(255,90,60),(80,0,30),'rays'),
 rows([('😐','a normal boss'),('🥵','a boss that\ntalks too much')]),
 post("they asked for\nmy password.\nI said ramen123",[('🧑‍💻',64,88,66)],h=46,c0=(0,90,70),c1=(0,20,20)),
 pic([('🐦',64,72,76),('🚬',86,78,26,-10)],'PIGEON','HAS SEEN THINGS',(120,120,130),(40,40,50)),
 pic([('🧍',64,72,80)],'*STANDS THERE*','MENACINGLY-ISH',(180,90,220),(50,10,80),'rays'),
 pic([('📉',64,68,82)],'MY LAP TIMES','WHEN SOMEONE WATCHES',(250,250,250),(180,200,220),mx=19),
 pic([('🦆',64,72,80),('🔪',100,82,40,40)],'PEACE WAS','NEVER ON THE MENU',(120,190,120),(40,80,60)),
 post("sir this is a\nboss fight",[('🍔',40,90,44),('🤖',88,86,58)],h=34),
 pic([('💅',64,68,82)],'IT IS GIVING','SCRAP METAL',(255,150,210),(200,40,140)),
 pic([('👨‍🍳',64,70,84)],'LET HIM','COOK',(255,240,220),(220,150,80)),
 pic([('👨‍🍳',64,72,66),('🔥',26,92,46),('🔥',100,92,46),('🚒',64,112,30)],'WHO LET HIM','COOK',(80,20,0),(250,90,0),fr=.7),
 pic([('🌽',64,68,88,20)],'CORN','(real) (not clickbait)',(255,240,120),(230,160,20)),
 pic([('🧱',30,74,46),('🧱',64,74,46),('🧱',98,74,46),('🚗',64,46,34,170)],'BRAKES?','WALL.',(160,200,255),(90,90,120)),
 post("my brain at 180 km/h:",[('🐒',46,78,56),('🥁',92,92,48)],h=22,c0=(250,210,90),c1=(240,140,60)),
 pic([('6️⃣',38,70,56),('7️⃣',92,70,56)],'NO CONTEXT','NONE WHATSOEVER',(20,20,60),(120,0,120)),
 pic([('🌽',28,60,40),('🚜',74,78,72)],'ONLY IN','DISTRICT OHI-0',(30,30,30),(140,0,0),'r',.8,[(90,64,20)]),
 pic([('🧍‍♂️',40,74,60),('🌱',90,86,50)],'TOUCH','GRASS',(120,210,255),(70,180,80)),
 rows([('👶','left turn'),('🧑','right turn'),('🧙','sideways')]),
 chart("time spent",[("boss fights",.15),("driving",.2),("reading this feed",1)],(120,80,255)),
 pic([('🐐',64,70,84)],'DRIFT','GOAT',(255,220,100),(150,80,0),'rays'),
 pic([('🥔',64,70,84)],'CERTIFIED','POTATO GRAPHICS',(150,220,160),(60,110,70)),
 post("'how was your day?'\nmy day:",[('🤖',36,88,46),('⚔️',66,74,30),('🏎️',94,92,46),('💥',66,104,26)],h=32,sz=12.5),
 pic([('🐢',64,74,80),('💨',18,82,30)],'RIVAL WITH','ZERO UPGRADES',(100,200,180),(20,80,80)),
 pic([('😭',64,70,84)],'POV','YOU ARE THE BOSS',(60,100,220),(10,10,60)),
 pic([('🪑',64,70,80)],'CHAIR','now with drift mode',(240,220,250),(150,120,190)),
 pic([('🐙',64,70,80),('🎧',64,42,56)],'EIGHT ARMS','ZERO PARRIES',(90,0,140),(10,0,40)),
 pic([('🧀',64,70,84)],'CHEESE STRATEGY','ENGAGED',(120,170,255),(40,60,160),'rays'),
 pic([('👴',64,72,78),('🔊',106,40,34)],'BACK IN MY DAY','WE DRIFTED UPHILL',(210,190,150),(120,90,60),mx=19),
 pic([('🛒',64,72,84,-14)],'STAGE 1','TURBO KIT',(240,240,240),(150,160,180)),
 pic([('🦭',64,74,86)],'HE','ROUND',(160,220,255),(60,120,200)),
 pic([('🕳️',64,84,86),('🚗',64,56,40,-60)],'SHORTCUT','(emotional)',(150,150,150),(60,60,60)),
 post("gf: he's probably thinking\nabout other girls\nhim:",[('🚗',40,88,46),('⚔️',88,90,50),('🍜',64,62,26)],h=44,sz=11),
 pic([('🌝',64,68,96)],'THE MOON','KNOWS YOUR LAP TIME',(10,10,40),(0,0,10),fr=.4),
 pic([('🫵',64,70,86)],'YOU JUST LOST','THE GAME',(255,60,60),(90,0,0),'rays'),
 pic([('🐌',64,72,82),('🏁',104,96,34)],'SLOW IS SMOOTH','SMOOTH IS LAST',(190,230,150),(90,130,60),mx=20),
 pic([('🦖',64,70,86)],'RAWR MEANS','PAY YOUR TOLLS',(255,170,90),(140,40,90)),
 pic([('🍞',64,72,84)],'BREAD','is watching the road',(90,60,30),(230,190,130)),
]
assert len(M)==60, len(M)
NAMES=["Bruh Stone","Skill Issue","One More Corner","Cat.","One Of Us","Monke Economics","Hotline Drift","Galaxy Brain","Crash Report","Fear Chart","One More Run","Green Tea","Wall Parry","Aura +1000","Aura -9999","Absolutely Nobody","Very Warm","Baguetana","Fish","Door","Touge Pack","Boss Pack","It Saw","Noodle Law","Yapper","ramen123","Pigeon","Menacing-ish","Lap Shame","Duck Policy","Wrong Restaurant","It Is Giving","Let Him Cook","Who Let Him","Corn","Wall.","180 km/h Brain","No Context","Ohi-0","Grass","Evolution","Screen Time","Goat","Potato Mode","How Was Your Day","Rival Turtle","Boss POV","Chair","Octo L","Cheese Strat","Uphill Both Ways","Stage 1 Turbo","He Round","Shortcut","Him:","Moon Knows","The Game","Last Place","Toll Dino","Bread"]
def sheet():
    c=Image.new('RGB',(1024,1024),(20,10,30))
    for i,m in enumerate(M): c.paste(m.convert('RGB').resize((128,128),Image.LANCZOS),((i%8)*128,(i//8)*128))
    return c
if __name__=='__main__': sheet().save('/tmp/memes.png')
