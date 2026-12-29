"""Anime characters drawn with cairo: line art, two-tone shading, big eyes, hair made of strands. All characters are original adults.
bust(name, mood, w, h) gives a half-length sprite, head(name or spec, mood, size) only the head (used in the memes)."""
import cairocffi as C, numpy as np, math, random
from PIL import Image
INK=(34,20,48)
def f3(c,a=1): return (c[0]/255,c[1]/255,c[2]/255,a)
def mix(a,b,t): return tuple(a[i]+(b[i]-a[i])*t for i in range(3))
def sh(c,k=.72,hue=(70,30,120)): return mix(tuple(v*k for v in c),hue,.16)            # shadow colour: darker, towards violet
def li(c,t=.45): return mix(c,(255,255,255),t)
class A:
    def __init__(s,w,h,scale,ox,oy,ss=4):
        s.w,s.h,s.ss=w,h,ss; s.sf=C.ImageSurface(C.FORMAT_ARGB32,int(w*ss),int(h*ss)); s.c=C.Context(s.sf); s.c.scale(ss,ss); s.c.translate(ox,oy); s.c.scale(scale,scale); s.c.set_line_join(C.LINE_JOIN_ROUND); s.c.set_line_cap(C.LINE_CAP_ROUND)
    def img(s,down=True):
        s.sf.flush(); a=np.frombuffer(bytes(s.sf.get_data()),np.uint8).reshape(s.sf.get_height(),-1,4)[:,:s.sf.get_width()][...,[2,1,0,3]].astype(float); al=a[...,3:]/255; rgb=np.where(al>0,a[...,:3]/np.maximum(al,1e-3),0); im=Image.fromarray(np.uint8(np.clip(np.dstack([rgb,a[...,3]]),0,255)),'RGBA')
        return im.resize((int(s.w),int(s.h)),Image.LANCZOS) if down else im
    # paths: list of points; smooth closed or open Catmull-Rom, sharp points marked with a third value 1
    def path(s,p,closed=True):
        n=len(p); c=s.c; c.move_to(p[0][0],p[0][1]); m=n if closed else n-1
        def g(i): return p[i%n] if closed else p[max(0,min(n-1,i))]
        for i in range(m):
            a,b,d,e=g(i-1),g(i),g(i+1),g(i+2); t=.18
            c1=(b[0],b[1]) if len(b)>2 else (b[0]+(d[0]-a[0])*t,b[1]+(d[1]-a[1])*t); c2=(d[0],d[1]) if len(d)>2 else (d[0]-(e[0]-b[0])*t,d[1]-(e[1]-b[1])*t); c.curve_to(*c1,*c2,d[0],d[1])
        if closed: c.close_path()
    def fill(s,p,col,a=1,ink=0,inkc=INK):
        s.path(p); 
        if ink: s.c.set_source_rgba(*f3(inkc)); s.c.set_line_width(ink*2); s.c.stroke_preserve()
        s.c.set_source_rgba(*f3(col,a)); s.c.fill()
    def cel(s,p,col,ink=1.5,dx=9,dy=-5,shade=None):                                     # filled shape with a hard shadow on its lower right
        s.fill(p,sh(col) if shade is None else shade,1,ink); s.c.save(); s.path(p); s.c.clip(); s.c.translate(-dx,dy); s.path(p); s.c.set_source_rgba(*f3(col)); s.c.fill(); s.c.restore()
    def line(s,p,w=1.4,col=INK,a=1): s.path(p,False); s.c.set_source_rgba(*f3(col,a)); s.c.set_line_width(w); s.c.stroke()
    def brush(s,p,w,col=INK):                                                            # stroke that is thick in the middle and thin at the ends
        q=[]; n=24; pts=[]
        for i in range(n+1): pts.append(cr(p,i/n))
        L=[];R=[]
        for i,(x,y) in enumerate(pts):
            a=pts[max(0,i-1)];b=pts[min(n,i+1)]; dx,dy=b[0]-a[0],b[1]-a[1]; l=math.hypot(dx,dy) or 1; k=w/2*math.sin(math.pi*min(1,max(0,i/n)))**.6; L.append((x-dy/l*k,y+dx/l*k)); R.append((x+dy/l*k,y-dx/l*k))
        s.c.move_to(*L[0]); [s.c.line_to(*v) for v in L[1:]+R[::-1]]; s.c.close_path(); s.c.set_source_rgba(*f3(col)); s.c.fill()
    def ell(s,x,y,rx,ry,col,a=1,ink=0,rot=0):
        c=s.c; c.save(); c.translate(x,y); c.rotate(rot); c.scale(rx,ry); c.new_path(); c.arc(0,0,1,0,2*math.pi); c.restore()
        if ink: c.set_source_rgba(*f3(INK)); c.set_line_width(ink*2); c.stroke_preserve()
        c.set_source_rgba(*f3(col,a)); c.fill()
def cr(p,t):
    n=len(p)-1; x=t*n; i=min(n-1,int(x)); f=x-i; g=lambda k:p[max(0,min(n,k))]; a,b,c,d=g(i-1),g(i),g(i+1),g(i+2)
    return tuple(.5*((2*b[k])+(-a[k]+c[k])*f+(2*a[k]-5*b[k]+4*c[k]-d[k])*f*f+(-a[k]+3*b[k]-3*c[k]+d[k])*f**3) for k in(0,1))
def lock(x0,y0,x1,y1,w,bend=0,w1=.62):                                                   # one pointed strand from root to tip
    dx,dy=x1-x0,y1-y0; l=math.hypot(dx,dy) or 1; nx,ny=-dy/l,dx/l; mx,my=x0+dx*.55+nx*bend,y0+dy*.55+ny*bend
    return [(x0+nx*w/2,y0+ny*w/2),(mx+nx*w*w1*.5,my+ny*w*w1*.5),(x1,y1,1),(mx-nx*w*w1*.5,my-ny*w*w1*.5),(x0-nx*w/2,y0-ny*w/2)]
def tuft(d,shapes,col,ink=1.7,strands=True,band=True,seed=1,ymin=-80,ymax=60,tip=None):  # hair: union outline, gradient, shine and strand lines
    c=d.c
    for p in shapes: d.path(p); c.set_source_rgba(*f3(INK)); c.set_line_width(ink*2); c.stroke()
    g=C.LinearGradient(0,ymin,0,ymax); g.add_color_stop_rgba(0,*f3(li(col,.10))); g.add_color_stop_rgba(.55,*f3(col)); g.add_color_stop_rgba(1,*f3(tip or sh(col,.8)))
    for p in shapes: d.path(p); c.set_source(g); c.fill()
    if strands:
        for p in shapes:
            if len(p)==5: a,b,t,m2,e=p; d.brush([((t[0]*.96+a[0]*.04),(t[1]*.96+a[1]*.04)),(m2[0],m2[1]),((e[0]*.8+m2[0]*.2),(e[1]*.8+m2[1]*.2))],1.5,sh(col,.55)); 
    if strands:
        for p in shapes:
            if len(p)==5:                                                               # shadow along one side of every strand
                a,b,t,m2,e=p; c.save(); d.path(p); c.clip(); cx,cy=(b[0]+m2[0])/2,(b[1]+m2[1])/2; d.path([(e[0],e[1]),(m2[0],m2[1]),(t[0],t[1],1),(cx*.6+m2[0]*.4,cy*.6+m2[1]*.4)]); c.set_source_rgba(*f3(sh(col,.66),.75)); c.fill(); c.restore()
def shine(d,shapes,col,y=-44,h=7,seed=3,x0=-50,x1=50):                                    # broken ring of light, following the strands
    c=d.c; r=random.Random(seed); c.save(); c.new_path()
    for p in shapes: d.path(p)
    c.set_fill_rule(C.FILL_RULE_WINDING); c.clip(); x=x0+4
    while x<x1-4:
        w=r.uniform(4,9); m=x+w/2; yy=y+(m/30)**2*3.4; k=1-abs(m)/70; u=h*r.uniform(.7,1.25)*k; lo=h*r.uniform(.8,1.9)*k; t=m*.10
        c.move_to(x,yy); c.curve_to(x+w*.2,yy-u*.9,x+w*.8,yy-u*.9,x+w,yy); c.curve_to(x+w*.85,yy+lo*.4,m+t+1,yy+lo*.8,m+t,yy+lo*1.5); c.curve_to(m+t-1,yy+lo*.8,x+w*.15,yy+lo*.4,x,yy); x+=w+(r.uniform(4,12) if r.random()<.22 else .2)
    c.set_source_rgba(*f3(li(col,.66),.88)); c.fill(); c.restore()
# ------------------------------------------------------------------ face
FACE=[(-43,-34),(-44.5,-6),(-40,17),(-26.5,38),(-8,54),(0,57.5),(8,54),(26.5,38),(40,17),(44.5,-6),(43,-34),(0,-62)]
MOODS={ # open, iris, lid tilt, brow y, brow angle, mouth, extras
 'flat':(.72,1,0,0,.02,'line',''),'smile':(.95,1.05,0,-2,-.10,'smile','b'),'smug':(.55,.95,.12,-1,.22,'smirk',''),'angry':(.80,.78,.30,5,.50,'grit','v'),'shout':(1.05,.66,.25,4,.45,'shout','v'),
 'cry':(.80,1.15,-.15,-3,-.42,'wob','bt'),'shock':(1.25,.50,0,-9,-.12,'o','s'),'crazy':(1.25,.42,.05,-6,.16,'grin','dB'),'dead':(.50,.95,-.05,0,-.06,'flatlow','dn'),'laugh':(0,1,0,-6,-.12,'laugh','b'),
 'sleepy':(.30,1,-.08,2,-.05,'small',''),'love':(1.1,1.2,0,-5,-.15,'open','bh'),'disgust':(.48,.80,.18,3,.32,'yuck','S'),'cool':(.62,.95,.10,1,.10,'smirk','g'),'spiral':(1.1,1,0,-4,-.3,'wob','@'),'think':(.60,1,.05,-3,.25,'side',''),'pray':(0,1,0,-3,-.2,'small','b'),'evil':(.70,.70,.35,4,.5,'grin','d'),'x':(1,1,0,-2,-.2,'tongue','X'),'money':(1.1,1,0,-6,-.1,'grin','$'),'sick':(.5,.8,-.1,1,-.3,'wob','gS'),'puke':(0,1,0,2,-.35,'puke','GS')}
def eye(d,sx,sp,m,mood):
    op,ir,tilt,by,ba,mo,ex=m; c=d.c; X=sx*21.5; Y=8; W=sp.get('ew',14.6); H=sp.get('eh',16.5)*op; fem=sp.get('fem',True); col=sp['eye']; T=tilt+sp.get('tilt',0); lash=INK
    def up(k,y=0): return [(X-sx*W*1.02,Y+H*.30-T*-7+y+4*(1-op)*0),(X-sx*W*.55,Y-H*.72+T*5+y),(X+sx*W*.15,Y-H*.98+T*0+y),(X+sx*W*.85,Y-H*.55-T*7+y),(X+sx*W*1.22,Y+H*.12-T*9+y)]
    if op==0:                                                                           # closed, happy arcs
        d.brush([(X-W,Y+3),(X,Y-6),(X+W,Y+3)],4.6); 
        if fem: d.brush([(X+sx*W*.8,Y-1),(X+sx*W*1.35,Y-3)],2.4)
    elif 'X' in ex: d.brush([(X-10,Y-9),(X+10,Y+9)],5); d.brush([(X+10,Y-9),(X-10,Y+9)],5)
    elif '@' in ex or 'h' in ex or '$' in ex:
        d.ell(X,Y,W*1.05,H,(255,255,255),1,1.6)
        if '@' in ex: d.line([(X+math.cos(a)*a*1.0,Y+math.sin(a)*a*1.0) for a in np.linspace(0,12,60)],1.7,(60,40,110))
        elif 'h' in ex: d.fill([(X,Y+11,1),(X-12,Y-3),(X-6,Y-11),(X,Y-5,1),(X+6,Y-11),(X+12,Y-3)],(255,50,110),1,.8); d.ell(X-5,Y-5,2.4,1.8,(255,255,255))
        else: d.line([(X+7,Y-7),(X-4,Y-9),(X-6,Y-3),(X+5,Y+2),(X+5,Y+8),(X-7,Y+7)],3.2,(30,150,70)); d.line([(X,Y-12),(X,Y+12)],2.2,(30,150,70))
        d.brush(up(1),4.6)
    else:
        lo=[(X+sx*W*1.05,Y+H*.35-T*4),(X+sx*W*.5,Y+H*.92),(X-sx*W*.45,Y+H*.92),(X-sx*W*.95,Y+H*.42+T*2)]
        wh=up(1)+lo; d.fill(wh,(252,250,255)); c.save(); d.path(wh); c.clip(); iy=Y+1.0; rx=W*.70*ir; ry=max(H,sp.get('eh',16.5)*.72)*.86*ir
        if 'd' in ex and 'n' not in ex: rx*=.9
        c.save(); c.translate(X-sx*.6,iy); c.scale(rx,ry); c.new_path(); c.arc(0,0,1,0,7); c.restore(); g=C.LinearGradient(0,iy-ry,0,iy+ry); dead='n' in ex
        g.add_color_stop_rgba(0,*f3(sh(col,.34))); g.add_color_stop_rgba(.45,*f3(sh(col,.72) if dead else col)); g.add_color_stop_rgba(1,*f3(sh(col,.8) if dead else li(col,.55))); c.set_source(g); c.fill_preserve(); c.set_source_rgba(*f3(sh(col,.26))); c.set_line_width(1.5); c.stroke()
        if sp.get('slit'): d.fill([(X-sx*.6,iy-ry*.75,1),(X-sx*.6+2.4,iy),(X-sx*.6,iy+ry*.75,1),(X-sx*.6-2.4,iy)],(20,6,24))
        else: d.ell(X-sx*.6,iy-1,rx*.42,ry*.42,sh(col,.18))
        if not dead: d.ell(X-rx*.42,iy-ry*.44,rx*.36,ry*.30,(255,255,255)); d.ell(X+rx*.42,iy+ry*.46,rx*.17,ry*.15,(255,255,255),.95); d.ell(X,iy+ry*.62,rx*.5,ry*.2,li(col,.8),.55)
        d.fill([(X-W*1.4,Y-H*1.3),(X+W*1.4,Y-H*1.3),(X+W*1.4,Y-H*.62),(X,Y-H*.55),(X-W*1.4,Y-H*.62)],(90,70,130),.38); c.restore()
        d.brush(up(1),5.6 if fem else 4.6); d.line([lo[1],((lo[1][0]+lo[2][0])/2,lo[1][1]+.6),lo[2]],1.0,sh(sp['skin'],.5))
        if fem: ox,oy=up(1)[-1]; d.brush([(ox-sx*2,oy-1),(ox+sx*4.6,oy-6)],2.6); d.brush([(ox-sx*4,oy-4),(ox+sx*2.6,oy-10)],2.2)
        if op>.5: d.line([(X-sx*W*.6,Y-H*1.02-3+T*4),(X+sx*W*.2,Y-H*1.18-3),(X+sx*W*.95,Y-H*.72-4-T*6)],1.0,sh(sp['skin'],.55))
    bx=X; yy=-15+by-max(0,op-1)*8; bw=sp.get('brow',3.4); bc=sp.get('browc',sh(sp['hair'],.55)); a=ba; d.brush([(bx-sx*12,yy+a*13+0),(bx+sx*1,yy-3.6-abs(a)*0),(bx+sx*14,yy-a*9+2)],bw,bc)
def mouth(d,t,sp):
    c=d.c; y=37; R=(150,30,60); T=(255,120,140); wt=(255,255,255)
    def mth(p,teeth=0,tong=1,low=0):
        d.fill(p,R,1,1.4); c.save(); d.path(p); c.clip(); x0=min(v[0] for v in p);x1=max(v[0] for v in p);y0=min(v[1] for v in p);y1=max(v[1] for v in p)
        if tong: d.ell(0,y1+1,(x1-x0)*.32,(y1-y0)*.45,T)
        if teeth: d.fill([(x0-2,y0-3),(x1+2,y0-3),(x1+2,y0+teeth),(0,y0+teeth+1),(x0-2,y0+teeth)],wt)
        if low: d.fill([(x0-2,y1+3),(x1+2,y1+3),(x1+2,y1-low),(x0-2,y1-low)],wt)
        c.restore()
    if t=='line': d.brush([(-7,y),(0,y+.8),(7,y)],2.2)
    elif t=='small': d.brush([(-4,y),(0,y+1.5),(4,y)],2.2)
    elif t=='side': d.brush([(-2,y+1),(4,y-1),(9,y+1)],2.4)
    elif t=='flatlow': d.brush([(-8,y+1.5),(0,y-.5),(8,y+1.5)],2.2)
    elif t=='smile': mth([(-10,y-3,1),(0,y-1.5),(10,y-3,1),(6,y+6),(0,y+8),(-6,y+6)],2)
    elif t=='open': mth([(-8,y-3),(0,y-3.5),(8,y-3),(6,y+7),(0,y+10),(-6,y+7)],2)
    elif t=='smirk': d.brush([(-8,y+1),(1,y+2),(11,y-4)],2.8); d.brush([(10,y-6.5),(12,y-3.5)],1.6)
    elif t=='grit': mth([(-12,y+3,1),(0,y-3.5),(12,y+3,1),(9,y+7),(0,y+5),(-9,y+7)],3,0,3); [d.line([(x,y-3),(x,y+7)],.8,(120,90,130)) for x in(-7,-2.5,2.5,7)]; d.line([(-10,y+2.2),(0,y+.6),(10,y+2.2)],.9,(120,90,130))
    elif t=='shout': mth([(-14,y-5,1),(0,y-8),(14,y-5,1),(12,y+9),(0,y+13),(-12,y+9)],4)
    elif t=='wob': d.line([(-9,y+1),(-5,y-1.5),(-1,y+1.5),(3,y-1.5),(8,y+1.5)],2.0)
    elif t=='o': mth([(-4.5,y),(0,y-5),(4.5,y),(0,y+7)],0,0)
    elif t=='grin': mth([(-18,y-7,1),(-8,y-1),(8,y-1),(18,y-7,1),(11,y+8),(0,y+11),(-11,y+8)],6.5,0,5); [d.line([(x,y-3),(x*.9,y+9)],.8,(120,90,130)) for x in(-12,-8,-4,0,4,8,12)]; d.line([(-14,y+1),(0,y+4),(14,y+1)],1.0,(120,90,130))
    elif t=='laugh': mth([(-14,y-5,1),(0,y-3),(14,y-5,1),(9,y+9),(0,y+12),(-9,y+9)],3.5)
    elif t=='yuck': d.brush([(-9,y+4),(-1,y-2),(9,y+1)],2.8); d.brush([(-6,y+6),(-2,y+5)],1.4)
    elif t=='tongue': d.brush([(-8,y-1),(0,y+1),(8,y-1)],2.6); d.fill([(-1,y),(9,y-1),(9,y+10),(4,y+13),(-1,y+9)],T,1,1.2); d.line([(4,y+1),(4,y+8)],1,(200,60,90))
    elif t=='puke': mth([(-9,y-2),(0,y-4),(9,y-2),(6,y+6),(-6,y+6)],0,0); d.fill([(-7,y),(7,y),(10,y+20),(12,y+50),(-12,y+50),(-9,y+20)],(140,220,60),1,1.2)
    if sp.get('fang') and t in('smile','open','laugh','smirk','grin','shout'): fy=y-3 if t!='smirk' else y; d.fill([(5,fy,1),(9.5,fy-1,1),(7.4,fy+5.5,1)],wt,1,.7)
def face(d,sp,mood):
    m=MOODS[mood]; ex=m[6]; sk=sp['skin']; c=d.c
    if 'g' in ex and 'S' in ex or 'G' in ex: sk=mix(sk,(130,210,120),.4)
    sp=dict(sp,skin=sk)
    if not sp.get('noear'):
        for k in(-1,1): d.cel([(k*42,-6),(k*51,-9),(k*53,3),(k*47,16),(k*41,17)],sk,1.4,0,-2); d.line([(k*46,-2),(k*49,2),(k*46,8)],1,sh(sk,.6))
    d.fill(FACE,sk,1,1.7); c.save(); d.path(FACE); c.clip(); d.fill([(47,-40),(40,-4),(36,20),(22,40),(2,54),(0,62),(60,62),(60,-40)],sh(sk,.86,(200,60,90)),.55)
    d.fill([(-60,-70),(60,-70),(60,-30),(44,-16),(30,-24),(14,-14),(0,-24),(-16,-14),(-30,-24),(-46,-14),(-60,-30)],sh(sk,.72,(140,40,110)),.55)                    # shadow of the bangs
    if 'd' in ex: g=C.LinearGradient(0,-40,0,26); g.add_color_stop_rgba(0,*f3((20,10,60),.85)); g.add_color_stop_rgba(1,*f3((20,10,60),0)); d.path(FACE); c.set_source(g); c.fill()
    if 'S' in ex or 's' in ex: [d.line([(x,-26),(x,-4+(x%3)*3)],1.2,(90,70,150),.55) for x in range(-30,34,8)]
    if 'b' in ex or 'B' in ex or sp.get('blush'):
        for k in(-1,1): d.ell(k*29,26,9,4.6,(255,90,110),.45); [d.line([(k*29+x+2,23.5),(k*29+x-1.5,28.5)],1.1,(235,60,90),.8) for x in(-5,0,5)]
    c.restore()
    d.line([(1.5,20),(3.4,24),(0,25.5)],1.3,sh(sk,.55)) if not sp.get('old') else d.brush([(-3,18),(5,25),(-3,27)],2)
    if sp.get('old'):
        for k in(-1,1): d.line([(k*12,27),(k*18,33),(k*17,41)],1.4,sh(sk,.6)); d.line([(k*30,20),(k*37,23)],1.1,sh(sk,.6)); d.line([(k*29,23),(k*35,27)],1.1,sh(sk,.6))
        d.line([(-14,-20),(0,-22),(14,-20)],1.1,sh(sk,.65))
    pre(d,sp)
    for k in(-1,1): eye(d,k,sp,m,mood)
    paint(d,sp)
    mouth(d,m[5],sp)
    if 't' in ex:
        for k in(-1,1): d.fill([(k*22,19),(k*27,20),(k*30,38),(k*27,52),(k*21,50),(k*20,34)],(150,215,255),.9,1,(70,130,220)); d.ell(k*24,44,1.8,3,(255,255,255))
    if 'v' in ex: 
        for a in range(4): q=a*math.pi/2+.4; X,Y=33,-34; d.line([(X+math.cos(q-.35)*9,Y+math.sin(q-.35)*9),(X+math.cos(q)*3.2,Y+math.sin(q)*3.2),(X+math.cos(q+.35)*9,Y+math.sin(q+.35)*9)],2.6,(230,20,50))
    if 's' in ex or 'S' in ex: d.fill([(40,-26,1),(46,-10),(41,-4),(35,-10)],(170,225,255),1,1.1,(60,120,210)); d.ell(39,-11,1.4,2.4,(255,255,255))
    f=sp.get('mark'); 
    if f=='bandage': c.save(); c.translate(-29,24); c.rotate(-.35); d.fill([(-11,-4.5),(11,-4.5),(11,4.5),(-11,4.5)],(245,214,180),1,1.2); [d.ell(x,0,.9,.9,(200,150,120)) for x in(-3,0,3)]; c.restore()
    if f=='scar': d.brush([(24,16),(29,26),(28,36)],2.4,(200,70,90)); d.line([(24,24),(32,23)],1.2,(200,70,90)); d.line([(24,30),(32,29)],1.2,(200,70,90))
    if f=='mole': d.ell(-15,31,1.5,1.5,INK)
    if f=='tri': [d.fill([(k*30,18,1),(k*36,18,1),(k*33,30,1)],(255,40,80),1,.8) for k in(-1,1)]
    if f=='stubble': r=random.Random(4); [d.ell(r.uniform(-24,24),r.uniform(40,52),.7,.7,sh(sk,.5),.8) for _ in range(46)]
# ------------------------------------------------------------------ hair
def cap(r=54,top=-72,side=-6): return [(-r+2,side),(-r-1,-28),(-r*.80,-56),(-r*.38,top),(r*.38,top),(r*.80,-56),(r+1,-28),(r-2,side),(r*.72,-30),(0,-36),(-r*.72,-30)]
def bangs(kind):
    if kind=='messy': return [lock(-40,-46,-47,2,22,5),lock(-28,-54,-31,4,24,4),lock(-12,-58,-16,-4,23,3),lock(4,-60,3,9,23,-4),lock(18,-58,20,-5,22,-4),lock(32,-52,33,5,22,-5),lock(42,-44,48,3,20,-5)]
    if kind=='side': return [lock(-20,-58,-46,8,34,10),lock(-10,-60,-26,-3,30,8),lock(4,-62,-4,-6,28,6),lock(18,-60,24,-2,30,-8),lock(30,-56,42,6,30,-10),lock(40,-46,50,10,22,-6)]
    if kind=='hime': return [lock(x*1.0,-54,x*1.02,-2+abs(x)*.05,17,0,.95) for x in(-40,-27,-14,0,14,27,40)]
    if kind=='curtain': return [lock(-4,-64,-49,10,30,16),lock(-6,-62,-34,-4,26,12),lock(4,-64,49,10,30,-16),lock(6,-62,34,-4,26,-12)]
    if kind=='eye': return [lock(-30,-54,-46,4,26,6),lock(-14,-60,-28,-2,26,5),lock(6,-62,6,16,30,-6),lock(18,-60,24,24,30,-7),lock(30,-54,38,14,26,-6),lock(42,-44,49,8,20,-5)]
    if kind=='slick': return [lock(26,-60,8,-10,13,-9),lock(30,-58,20,-18,9,-6)]
    if kind=='wild': return [lock(-42,-44,-54,8,24,6),lock(-30,-54,-36,-2,24,5),lock(-16,-60,-20,10,24,4),lock(0,-62,-3,-6,24,2),lock(14,-60,16,12,24,-4),lock(28,-55,32,-3,24,-5),lock(42,-44,54,9,24,-6)]
    return []
def spikes(n,r0,r1,a0,a1,w,seed=1,cy=-20,jit=.25):
    r=random.Random(seed); o=[]
    for i in range(n):
        a=a0+(a1-a0)*i/(n-1); q=r1*(1+r.uniform(-jit,jit)); o.append(lock(math.cos(a)*r0,cy+math.sin(a)*r0,math.cos(a+r.uniform(-.1,.1))*q,cy+math.sin(a)*q,w,r.uniform(-5,5)))
    return o
def back(sp):
    k=sp.get('back','short'); P=math.pi
    if k=='short': return spikes(9,40,62,P*.92,P*2.08,30,2,-18,.10)+[lock(-46,-6,-50,34,16,-4),lock(46,-6,50,34,16,4)]
    if k=='spiky': return spikes(13,38,86,P*.93,P*2.07,30,5,-16,.16)+[lock(-46,0,-54,30,18,-4),lock(46,0,54,30,18,4)]
    if k=='mohawk': return spikes(9,30,92,P*1.28,P*1.72,24,3,-16,.10)
    if k=='bob': return [[(-52,-30),(-60,10),(-56,46),(-44,56,1),(-34,40),(34,40),(44,56,1),(56,46),(60,10),(52,-30),(0,-74)]]
    if k=='long': return [[(-52,-34),(-66,20),(-72,80),(-64,140),(-20,150),(20,150),(64,140),(72,80),(66,20),(52,-34),(0,-76)],lock(-60,60,-82,146,30,-8),lock(60,60,82,146,30,8),lock(-40,90,-52,170,30,-4),lock(40,90,52,170,30,4)]
    if k=='wavy': return [[(-52,-34),(-70,6),(-62,36),(-78,70),(-66,104),(-80,140),(0,150),(80,140),(66,104),(78,70),(62,36),(70,6),(52,-34),(0,-76)]]
    if k=='twin': o=spikes(7,40,60,P*.95,P*2.05,30,2,-18,.06); 
    if k=='twin':
        for s in(-1,1): o+=[[(s*46,-46),(s*74,-52),(s*98,-10),(s*104,60),(s*92,120),(s*98,150,1),(s*76,120),(s*72,60),(s*66,8),(s*48,-28)],lock(s*80,60,s*112,140,22,s*6)]
        return o
    if k=='pony': return spikes(7,40,60,P*.95,P*2.05,30,2,-18,.06)+[[(10,-70),(50,-96),(92,-60),(98,10),(84,80),(92,120,1),(66,84),(66,10),(56,-40),(30,-52)],lock(80,30,110,96,20,6)]
    if k=='bun': return [[(-50,-30),(-56,0),(-50,20),(50,20),(56,0),(50,-30),(0,-72)]]
    if k=='slick': return [[(-50,-30),(-54,0),(-49,16),(49,16),(54,0),(50,-30),(24,-74),(-24,-74)]]
    if k=='feather': return spikes(11,38,74,P*.90,P*2.10,34,7,-16,.10)+[lock(-46,4,-62,44,24,-6),lock(46,4,62,44,24,6)]
    return []
def front(sp):
    k=sp.get('back','short'); S=[] if k=='mohawk' else [cap()]
    S+=bangs(sp.get('bang','messy')); sd=sp.get('side',34)
    if sd: S+=[lock(-46,-34,-50,sd,17,-3,.8),lock(46,-34,50,sd,17,3,.8)]
    if sp.get('ahoge'): S+=[lock(2,-70,26,-98,10,-12)]
    return S
def hair_front(d,sp):
    S=front(sp); c=sp['hair']; tuft(d,S,c,tip=sp.get('tip')); shine(d,S[:1]+S[1:],c,sp.get('shy',-46))
    s2=sp.get('streak')
    if s2:
        st=bangs(sp.get('bang','messy')); i=sp.get('si',1)
        if st: tuft(d,[st[i]],s2,.0); 
    if sp.get('back')=='mohawk': d.c.save(); d.path(FACE); d.c.restore()
def ears(d,sp):
    k=sp.get('ears'); h=sp['hair']
    if k in('cat','fox','wolf'):
        L=34 if k=='cat' else 46
        for s in(-1,1): d.cel([(s*14,-62),(s*(40 if k=='cat' else 46),-62-L,1),(s*52,-36)],h,1.7,4,-2); d.fill([(s*24,-60),(s*(39 if k=='cat' else 44),-62-L*.68,1),(s*46,-44)],(255,150,170))
    if k=='horse':
        for s in(-1,1): d.cel([(s*20,-64),(s*22,-92),(s*32,-108,1),(s*40,-86),(s*38,-58)],h,1.7,4,-2); d.fill([(s*26,-70),(s*31,-98,1),(s*35,-72)],(230,170,150))
    if k=='bunny':
        for s in(-1,1): d.cel([(s*12,-64),(s*14,-112),(s*26,-128),(s*36,-106),(s*32,-58)],(250,246,255),1.7,5,-2); d.fill([(s*19,-70),(s*21,-108),(s*28,-116),(s*30,-70)],(255,160,180))
    if k=='bear':
        for s in(-1,1): d.cel([(s*26,-56),(s*28,-82),(s*46,-86),(s*56,-66),(s*48,-46)],h,1.7,4,-2); d.ell(s*42,-67,7,7,(230,170,140))
    if k=='devil':
        for s in(-1,1): d.cel([(s*22,-62),(s*34,-88),(s*28,-112,1),(s*52,-92),(s*44,-54)],(200,30,60),1.7,4,-2)
    if k=='moth':
        for s in(-1,1):
            d.line([(s*12,-66),(s*30,-104),(s*62,-118)],3.4); 
            for i in range(9): t=.25+i*.08; x,y=cr([(s*12,-66),(s*30,-104),(s*62,-118)],t); d.line([(x,y),(x+s*4-10*s*0,y-13+i*.4)],3.0,(60,44,30)); d.line([(x,y),(x+s*9,y+9-i*.4)],3.0,(60,44,30)); d.line([(x,y),(x+s*3,y-11+i*.4)],1.4,(235,200,140)); d.line([(x,y),(x+s*7.4,y+7.4-i*.4)],1.4,(235,200,140))
def extras(d,sp,mood):
    for e in sp.get('acc',()):
        c=d.c
        if e=='visor': d.cel([(-50,-44),(0,-52),(50,-44),(50,-26),(0,-34),(-50,-26)],(24,30,60),1.7,6,-3); d.line([(-44,-36),(0,-44),(44,-36)],3.4,(60,235,255)); d.line([(-44,-36),(0,-44),(44,-36)],1.2,(230,255,255))
        if e=='phones':
            d.line([(-52,-10),(-50,-58),(0,-84),(50,-58),(52,-10)],8); d.line([(-52,-10),(-50,-58),(0,-84),(50,-58),(52,-10)],4.6,sp.get('ac',(255,200,40)))
            for s in(-1,1): d.cel([(s*44,-16),(s*60,-18),(s*66,2),(s*60,22),(s*44,20)],sp.get('ac',(255,200,40)),1.7,5,-2); d.ell(s*56,2,5,9,(30,24,50))
        if e=='shades':
            for s in(-1,1): d.fill([(s*3,-3),(s*22,-6),(s*42,-4),(s*39,14),(s*24,20),(s*8,14)],(18,12,34),1,1.6); d.fill([(s*22-14,-2),(s*22-4,-3),(s*22-12,12),(s*22-17,8)],(255,255,255),.28)
            d.line([(-6,-1),(0,-3),(6,-1)],3)
        if e=='glasses':
            for s in(-1,1): d.path([(s*7,-4),(s*22,-7),(s*38,-4),(s*38,16),(s*22,21),(s*7,16)]); c.set_source_rgba(*f3((190,230,255),.22)); c.fill_preserve(); c.set_source_rgba(*f3(sp.get('gc',INK))); c.set_line_width(2.2); c.stroke()
            d.line([(-7,3),(0,0),(7,3)],2.0,sp.get('gc',INK))
        if e=='halo':
            d.c.save(); d.c.translate(0,-26); 
            for i in range(12): a=i*math.pi/6+.13; x,y=math.cos(a)*88,math.sin(a)*88; d.ell(x,y,11,7.5,(255,240,244),1,1.8,a); d.ell(x,y,5,5.6,(255,30,70)); d.ell(x,y,2,4.4,(30,0,10))
            d.c.restore()
        if e=='crown': d.cel([(-22,-68,1),(-28,-96,1),(-12,-82,1),(0,-104,1),(12,-82,1),(28,-96,1),(22,-68,1)],(255,205,60),1.7,5,-2); d.ell(0,-78,4,4,(255,40,90),1,1)
        if e=='hachi': d.cel([(-51,-46),(0,-56),(51,-46),(51,-32),(0,-41),(-51,-32)],(245,245,250),1.6,5,-2); d.ell(0,-48,5.5,5.5,(230,30,50))
        if e=='hardhat': d.cel([(-54,-40),(-50,-70),(-24,-94),(24,-94),(50,-70),(54,-40),(62,-36),(60,-30),(0,-40),(-60,-30),(-62,-36)],(255,190,40),1.8,8,-3); d.line([(0,-95),(0,-44)],5,(230,150,20)); d.line([(-22,-91),(-20,-46)],1.6,sh((255,190,40),.7)); d.line([(22,-91),(20,-46)],1.6,sh((255,190,40),.7))
        if e=='cig': d.line([(7,38),(24,43)],4.4); d.line([(7,38),(24,43)],2.4,(250,248,240)); d.ell(24.5,43.2,1.7,1.7,(255,110,30)); d.line([(26,40),(30,30),(25,20),(31,8)],1.8,(230,230,245),.7)
        if e=='pipe': d.brush([(6,38),(26,44)],3.4); d.cel([(22,38),(34,38),(33,52),(24,52)],(120,60,40),1.4,2,-1)
        if e=='mask': d.cel([(-40,16),(0,10),(40,16),(33,36),(14,53),(0,57),(-14,53),(-33,36)],sp.get('mc',(30,30,48)),1.6,6,-2); d.line([(0,13),(0,52)],1.2,sh(sp.get('mc',(30,30,48)),.6))
        if e=='pins': [d.fill([(-40+i*7,-34+i*3),(-32+i*7,-38+i*3),(-30+i*7,-35+i*3),(-38+i*7,-31+i*3)],(255,220,60),1,1) for i in range(2)]
        if e=='bow': 
            for s in(-1,1): d.cel([(s*3,-74),(s*26,-92),(s*32,-74),(s*26,-60)],sp.get('ac',(255,60,120)),1.6,3,-2)
            d.ell(0,-75,5,6,sp.get('ac',(255,60,120)),1,1.4)
        if e=='eyepatch': d.fill([(9,-4),(24,-8),(36,0),(34,16),(22,22),(11,14)],(240,240,248),1,1.6); d.line([(10,-2),(-48,-30)],1.6); d.line([(34,2),(50,-14)],1.6)
        ex_acc(d,e)
        if e=='glitch':
            for x,y,w,k in((-60,-20,22,(40,230,255)),(38,-8,26,(255,40,130)),(-52,30,18,(255,40,130)),(44,40,20,(40,230,255)),(-20,-88,26,(40,230,255))): d.fill([(x,y,1),(x+w,y,1),(x+w,y+4,1),(x,y+4,1)],k,.9)
def hood(d,h):                                                                       # animal hoodie: ring round the face with a little animal on top
    c=d.c; col=h['c']; k=h.get('k','')
    O=[(0,-86),(38,-78),(62,-48),(68,-6),(62,34),(44,58),(0,68),(-44,58),(-62,34),(-68,-6),(-62,-48),(-38,-78)]; I=[(0,-42),(30,-34),(45,-8),(43,20),(28,44),(0,57),(-28,44),(-43,20),(-45,-8),(-30,-34)]
    if k in('ears','bear'):
        for s in(-1,1): d.cel([(s*30,-70),(s*36,-98),(s*58,-96),(s*62,-68),(s*52,-52)],col,1.8,4,-2); d.ell(s*46,-80,6,7,h.get('c2',(255,170,180)))
    if k=='horn':
        for s in(-1,1): d.cel([(s*24,-76),(s*36,-100),(s*28,-118,1),(s*50,-98),(s*44,-66)],(236,224,200),1.7,4,-2); d.cel([(s*50,-58),(s*82,-62),(s*78,-44),(s*58,-42)],col,1.6,4,-2)
    if k=='fin': d.cel([(-22,-78),(6,-128,1),(18,-108),(22,-78)],col,1.8,5,-2)
    if k=='spikes': [d.cel([(x-11,-80+abs(x)*.3),(x,-104+abs(x)*.35,1),(x+11,-80+abs(x)*.3)],h.get('c2',(255,200,80)),1.7,3,-1) for x in(-44,-22,0,22,44)]
    if k=='tent':
        for i,x in enumerate((-60,-40,40,60)): d.cel([(x*.8,40),(x*1.1,50),(x*1.35,84),(x*1.2,96),(x*1.05,84),(x*.7,56)],col,1.6,3,-1)
    if k=='shell': d.cel([(30,-90),(72,-110),(108,-76),(100,-26),(60,-14),(40,-50)],h.get('c2',(200,120,90)),1.8,8,-3); d.line([(66,-62),(80,-76),(88,-58),(70,-44),(56,-60),(76,-92)],2.2,sh(h.get('c2',(200,120,90)),.6))
    if k=='stalk':
        for s in(-1,1): d.line([(s*22,-76),(s*30,-110)],7); d.line([(s*22,-76),(s*30,-110)],4,col); d.ell(s*31,-114,9,9,(255,255,255),1,1.7); d.ell(s*33,-113,4,5,INK)
    if k=='crest': d.cel([(-6,-82),(-16,-108,1),(0,-96),(8,-114,1),(14,-94),(26,-104,1),(20,-78)],h.get('c2',(255,80,60)),1.6,3,-1)
    c.set_fill_rule(C.FILL_RULE_EVEN_ODD); c.new_path(); d.path(O); d.path(I); c.set_source_rgba(*f3(INK)); c.set_line_width(3.6); c.stroke_preserve(); c.set_source_rgba(*f3(sh(col))); c.fill(); c.save(); c.new_path(); d.path(O); d.path(I); c.clip(); c.translate(-10,-4); d.path(O); c.set_source_rgba(*f3(col)); c.fill(); c.restore(); c.set_fill_rule(C.FILL_RULE_WINDING)
    if h.get('b'): d.cel([(-30,60),(0,52),(30,60),(20,68),(-20,68)],h['b'],1.2,2,-1)
    if k!='stalk':
        for s in(-1,1): d.ell(s*22,-62,6.4 if k!='frog' else 0.1,7.4 if k!='frog' else .1,(255,255,255) if h.get('w') else INK,1,1 if h.get('w') else 0); d.ell(s*22+(2 if not h.get('w') else 1),-64 if not h.get('w') else -61,2.0 if not h.get('w') else 3,2.4 if not h.get('w') else 4,(255,255,255) if not h.get('w') else INK)
    if k=='frog':
        for s in(-1,1): d.cel([(s*14,-72),(s*18,-98),(s*38,-102),(s*48,-82),(s*42,-64)],col,1.8,4,-2); d.ell(s*31,-83,9,9.5,(255,255,255)); d.ell(s*31,-82,4,6,INK)
    n=h.get('n')
    if n=='beak': d.cel([(-16,-54),(0,-60),(16,-54),(10,-44),(0,-41),(-10,-44)],(255,170,40),1.6,4,-1); d.line([(-13,-51),(0,-49),(13,-51)],1.2)
    if n=='snout': d.cel([(-20,-52),(0,-60),(20,-52),(16,-42),(0,-39),(-16,-42)],h.get('c2',(255,190,190)),1.6,4,-1); [d.ell(s*7,-50,2.2,3,INK) for s in(-1,1)]
    if n=='teeth': [d.fill([(x-5,-41+abs(x)*.12,1),(x+5,-41+abs(x)*.12,1),(x,-30+abs(x)*.16,1)],(255,255,255),1,1) for x in(-30,-18,-6,6,18,30)]
    if n=='nose': d.ell(0,-52,4,3,INK); [d.line([(s*8,-51),(s*24,-54+y)],1.1) for s in(-1,1) for y in(0,5)]
def paint(d,sp):                                                                         # make-up and odd skins, on top of the face
    k=sp.get('paint')
    if k=='clown': d.ell(0,24,8.5,8.5,(240,30,50),1,1.4); d.ell(-3,21,2.4,2.4,(255,200,210)); [d.fill([(s*21,-14,1),(s*25,-6),(s*21,1,1),(s*17,-6)],(60,120,255)) or d.fill([(s*21,24,1),(s*25,31),(s*21,40,1),(s*17,31)],(60,120,255)) for s in(-1,1)]
    if k=='raccoon': pass
    if k=='robot': [d.line([(s*42,14),(s*30,18),(s*24,30),(s*26,44)],1.5,(60,220,255)) or d.ell(s*27,20,2,2,(60,220,255)) for s in(-1,1)]; d.line([(-8,-26),(0,-22),(8,-26)],1.6,(60,220,255))
    if k=='skull': d.line([(0,42),(0,56)],1.1); [d.line([(s*x,37),(s*x*1.02,45)],1.4) for s in(-1,1) for x in(9,14,19,24)]; d.line([(-28,36),(-12,40),(0,41),(12,40),(28,36)],1.4)
    if k=='moai': [d.line([(s*30,-20),(s*34,10),(s*30,40)],1.6,(110,110,120)) for s in(-1,1)]; d.cel([(-7,-10),(7,-10),(9,22),(0,28),(-9,22)],sp['skin'],1.2,4,-1); d.ell(-14,-28,2,1.2,(130,130,140)); d.ell(12,48,3,1.6,(130,130,140))
    if k=='whisk': [d.line([(s*26,26+y),(s*44,23+y*1.7)],1.2) for s in(-1,1) for y in(0,5)]
def pre(d,sp):                                                                           # fur patches under the eyes, drawn before them
    if sp.get('paint')=='raccoon': [d.fill([(s*4,4),(s*20,-10),(s*40,-2),(s*42,20),(s*28,26),(s*10,18)],(90,80,100),.75) for s in(-1,1)]
    if sp.get('paint')=='skull': [d.ell(s*21.5,8,18,19,(40,30,60),.92) for s in(-1,1)]
    if sp.get('paint')=='panda': pass
# ------------------------------------------------------------------ bodies
def neck(d,sk): d.cel([(-14,36),(-15,64),(-30,76),(30,76),(15,64),(14,36)],sk,1.5,6,0); d.fill([(-13,46),(0,60),(14,46),(14,62),(4,68),(-10,62)],sh(sk,.68,(140,40,110)),.8)
def body(d,sp):
    k=sp.get('out','hoodie'); c1=sp['c1']; c2=sp['c2']; sk=sp['skin']; w=sp.get('sw',62); c=d.c; T=[(-w*.42,64),(-w*.86,76),(-w,96),(-w-5,190),(w+5,190),(w,96),(w*.86,76),(w*.42,64),(0,72)]
    if k!='poncho': neck(d,sk)
    def arms(): [d.line([(s*w*.70,112),(s*w*.66,150),(s*w*.70,190)],1.6,sh(c1,.45)) for s in(-1,1)]
    if k=='hoodie':
        d.cel([(-40,56),(-52,74),(-40,90),(0,98),(40,90),(52,74),(40,56),(26,74),(0,82),(-26,74)],sh(c1,.85),1.7); d.cel(T,c1,1.8,12,-3); d.cel([(-32,62),(-40,76),(-24,92),(0,98),(24,92),(40,76),(32,62),(20,80),(0,86),(-20,80)],li(c1,.12),1.6)
        [d.line([(s*10,92),(s*12,120)],2.6,c2) for s in(-1,1)]; [d.ell(s*12,122,2.6,3.6,c2,1,1) for s in(-1,1)]; arms()
    if k=='jacket':                                                                      # courier: scarf, high collar, stripes
        d.cel(T,c1,1.8,12,-3); d.cel([(-16,74),(-20,190),(20,190),(16,74),(0,82)],(34,32,52),1.5,6,0); d.line([(0,84),(0,190)],1.6,(120,120,150)); arms()
        for s in(-1,1): d.cel([(s*14,70),(s*34,60),(s*44,72),(s*24,112),(s*18,96)],sh(c1,.86),1.6,4,-2); d.fill([(s*w*.74,86),(s*w*.98,92),(s*(w+1),108),(s*w*.76,100)],c2,1,1.3); d.fill([(s*w*.76,106),(s*(w+1),114),(s*(w+2),120),(s*w*.76,112)],c2,1,1.0)
        d.cel([(-30,52),(-38,66),(-22,80),(4,84),(26,78),(38,64),(30,52),(0,66)],c2,1.7,8,-3); d.cel([(18,74),(32,72),(40,120),(34,148),(24,130),(20,100)],c2,1.6,5,-2)
    if k=='suit':
        d.cel(T,c1,1.8,12,-3); d.cel([(-20,68),(0,120,1),(20,68),(0,80)],(245,245,252),1.5,4,-1); d.cel([(-5,82),(5,82),(8,120),(0,134),(-8,120)],c2,1.4,3,-1); arms()
        for s in(-1,1): d.cel([(s*16,66),(s*34,70),(s*40,92),(s*30,98),(s*4,142,1),(s*12,100)],li(c1,.12),1.6,4,-2)
        d.fill([(-38,120),(-24,118),(-23,126),(-37,128)],c2,1,1.2)
    if k=='vest':                                                                       # forklift man
        d.cel(T,(70,66,80),1.8,10,-3); 
        for s in(-1,1): d.cel([(s*14,70),(s*w*.80,76),(s*w*.80,190),(s*10,190),(s*8,110)],c1,1.7,6,-2); d.fill([(s*9.5,136),(s*w*.80,132),(s*w*.80,146),(s*9.5,150)],(240,250,200),1,1.2)
        d.line([(-26,84),(26,84)],0.01)
    if k=='dress':
        for s in(-1,1): d.cel([(s*26,70),(s*w*.86,76),(s*w*.98,92),(s*(w-4),190),(s*w*.62,190),(s*w*.60,110)],sk,1.6,5,-2)
        d.cel([(-w*.62,104),(-24,96),(0,108,1),(24,96),(w*.62,104),(w*.56,140),(w*.66,190),(-w*.66,190),(-w*.56,140)],c1,1.8,9,-3); [d.line([(s*24,97),(s*30,72)],3.4,c1) for s in(-1,1)]; d.cel([(-15,56),(0,62),(15,56),(16,66),(0,72),(-16,66)],c2,1.4,3,-1)
        for s in(-1,1): d.cel([(s*(w-2),120),(s*(w+16),130),(s*(w+22),190),(s*(w-10),190)],c1,1.6,5,-2)
    if k=='kimono':
        d.cel(T,c1,1.8,12,-3); d.cel([(-26,64),(4,112),(10,190),(-10,190),(-22,112),(-38,72)],li(c1,.25),1.6,4,-2); d.cel([(26,64),(-8,118),(-14,136),(2,136),(24,104),(38,72)],c2,1.6,4,-2); d.cel([(-w*.8,150),(w*.8,150),(w*.8,178),(-w*.8,178)],c2,1.6,4,-2); arms()
        r=random.Random(3); [[d.ell(x+math.cos(a)*3.4,y+math.sin(a)*3.4,2.4,2.4,li(c2,.4)) for a in np.arange(0,6.2,1.256)] for x,y in((-46,100),(48,112),(-50,132),(40,92),(52,140))]
    if k=='trench':
        d.cel(T,c1,1.8,12,-3); d.cel([(-14,72),(0,80),(14,72),(10,190),(-10,190)],(60,54,70),1.4,4,0)
        for s in(-1,1): d.cel([(s*10,66),(s*40,52),(s*54,72),(s*30,104),(s*14,124),(s*12,96)],li(c1,.12),1.7,5,-2); [d.ell(s*20,y,2.8,2.8,(40,30,40),1,1) for y in(138,158)]
        arms()
    if k=='idol':
        d.cel(T,c1,1.8,12,-3); d.cel([(-24,98),(0,106),(24,98),(26,190),(-26,190)],(40,30,60),1.5,5,0); d.cel([(-5,104),(5,104),(9,122),(0,132),(-9,122)],c2,1.3,3,-1); arms()
        F=[(-46,70),(-54,84),(-38,90),(-36,102),(-20,98),(-12,110),(0,102),(12,110),(20,98),(36,102),(38,90),(54,84),(46,70),(30,56),(0,66),(-30,56)]; d.cel(F,(252,246,240),1.8,7,-3)
    if k=='armor':
        d.cel(T,c1,1.8,12,-3); d.cel([(-30,72),(0,84),(30,72),(36,110),(0,150),(-36,110)],sh(c1,.55),1.6,5,-2); d.ell(0,112,10,10,c2,1,2); d.ell(0,112,5,5,(255,250,240))
        for s in(-1,1): d.cel([(s*36,60),(s*(w+10),66),(s*(w+22),92,1),(s*(w+4),104),(s*44,92)],li(c1,.12),1.8,7,-3); d.line([(s*46,82),(s*(w+12),84)],2,c2); d.cel([(s*(w-4),108),(s*(w+16),112),(s*(w+12),190),(s*(w-8),190)],c1,1.6,5,-2)
    if k=='tracksuit':
        d.cel(T,c1,1.8,12,-3); d.line([(0,80),(0,190)],1.8,c2); arms(); [d.line([(s*w*.80,80),(s*(w-3),110),(s*(w),190)],3.0,c2) for s in(-1,1)]; d.cel([(-24,60),(-28,74),(0,86),(28,74),(24,60),(0,74)],c1,1.6,5,-2)
    if k=='headless': pass
    if sp.get('chain'): d.line([(-22,80),(0,112),(22,80)],4.2); d.line([(-22,80),(0,112),(22,80)],2.4,(255,215,70)); d.ell(0,116,7,7,(255,215,70),1,1.4)
S=lambda **k:k
SK=(255,226,206); TAN=(238,190,152); PALE=(248,232,240); DK=(168,112,84)
CAST={
 'kai':S(bs=.86,skin=SK,hair=(226,232,250),eye=(60,190,255),fem=False,brow=3.8,bang='messy',back='spiky',streak=(90,225,255),si=4,side=20,acc=('visor',),mark='scar',out='jacket',c1=(64,68,120),c2=(235,50,110),ah=1,browc=(120,126,170)),
 'grandma':S(skin=(246,214,196),hair=(214,206,228),eye=(255,70,160),fem=False,brow=3.6,bang='curtain',back='bun',side=0,old=1,acc=('glasses','cig'),gc=(255,60,150),out='kimono',c1=(120,60,150),c2=(255,190,90),ew=11.5,eh=9.5,sw=56,browc=(150,140,170)),
 'crashout':S(bs=.86,skin=TAN,hair=(255,120,40),eye=(255,70,50),fem=False,brow=5.6,bang='wild',back='spiky',side=24,mark='bandage',acc=('hardhat',),out='vest',c1=(255,130,40),c2=(240,250,200),sw=74,ew=12.5,eh=12),
 'latency':S(skin=PALE,hair=(150,214,255),eye=(120,90,255),bang='hime',back='long',side=64,mark='mole',acc=('glitch',),out='dress',c1=(70,90,190),c2=(40,230,255),tip=(90,110,255),sw=54,tilt=.06),
 'dj':S(skin=DK,hair=(255,210,70),eye=(255,180,40),fem=False,brow=4,bang='',back='mohawk',side=0,mark='stubble',acc=('phones',),ac=(255,60,130),out='tracksuit',c1=(40,36,60),c2=(255,205,50),chain=1,sw=66,ew=12.5,eh=12),
 'ceo':S(skin=SK,hair=(74,44,120),eye=(190,90,255),fem=False,brow=3.4,bang='slick',back='slick',side=10,acc=('glasses',),gc=(255,215,90),out='suit',c1=(50,38,78),c2=(190,70,255),ew=12.5,eh=11,tilt=.12,sw=64),
 'algo':S(skin=(244,226,232),hair=(64,14,34),eye=(255,30,70),bang='eye',back='wavy',side=70,streak=(255,40,80),si=3,mark='tri',acc=('halo',),out='armor',c1=(120,18,44),c2=(255,60,90),slit=1,tilt=.10,sw=60),
 'pigeon':S(skin=SK,hair=(140,150,178),eye=(255,140,40),fem=False,brow=3.2,bang='side',back='feather',tip=(110,190,160),side=34,out='trench',c1=(150,140,150),c2=(110,190,160),ew=12.5,eh=11.5),
 'moth':S(bs=.84,skin=SK,hair=(248,240,226),eye=(255,170,60),bang='hime',back='twin',side=50,ears='moth',out='idol',c1=(240,120,170),c2=(255,210,90),fang=1,blush=1,tip=(235,190,150),sw=54),
 'vivi':S(skin=SK,hair=(44,38,64),eye=(255,80,150),bang='eye',back='bob',side=46,streak=(255,70,150),si=2,acc=('pins',),out='hoodie',c1=(58,54,84),c2=(255,80,150),tip=(220,50,130),sw=56),
}
def render(sp,mood,w,h,scale,ox,oy,body_=True,ss=4,tilt=0):
    d=A(w,h,scale,ox,oy,ss); d.c.save()
    if sp.get('wings'): wings(d)
    if 'halo' in sp.get('acc',()): extras(d,dict(sp,acc=('halo',)),mood)
    if tilt: d.c.rotate(tilt)
    B=back(sp) if not sp.get('hood') else []; tuft(d,B,sh(sp['hair'],.80),strands=True,ymin=-80,ymax=140 if len(B)<9 else 40,tip=sh(sp['tip'],.9) if sp.get('tip') else None)
    if tilt: d.c.restore(); d.c.save()
    if body_: body(d,sp)
    if tilt: d.c.rotate(tilt)
    if sp.get('ears') in('cat','fox','wolf','bear','horse','bunny'): ears(d,sp)
    sm=sp
    if sp.get('back')=='mohawk': d.fill([(-46,-14),(-47,-34),(-36,-58),(0,-68),(36,-58),(47,-34),(46,-14)],sp['skin'],1,1.7)
    face(d,sm,mood)
    if sp.get('back')=='mohawk':
        for s in(-1,1): d.fill([(s*46,-10),(s*46,-36),(s*34,-56),(s*16,-60),(s*24,-40),(s*40,-22)],sh(sp['hair'],.62),.55)
        tuft(d,[lock(-8,-52,-16,-26,16,2),lock(6,-54,8,-22,18,-2),lock(0,-60,-2,-30,18,0)],sp['hair'])
    else: hair_front(d,sm)
    if sp.get('ears') in('moth','devil'): ears(d,sp)
    if sp.get('hood'): hood(d,sp['hood'])
    extras(d,dict(sp,acc=tuple(a for a in sp.get('acc',()) if a!='halo')),mood); d.c.restore(); return d.img()
def bust(name,mood,w=170,h=204,scale=None):
    sp=CAST[name] if isinstance(name,str) else name; k=scale or sp.get('bs',.94); return render(sp,mood,w,h,k,w/2,h-(204-88)*k/.94*1.0-(0 if k>.9 else 0))
def head(name,mood,size=128,scale=None,ss=4,tilt=0):
    sp=CAST[name] if isinstance(name,str) else name; k=size/128*(scale or .82); return render(sp,mood,size,size,k,size/2,size*.565,False,ss,tilt)
# ------------------------------------------------------------------ extras of the meme world: what used to be emojis
def hd(c,k='',n='',eye=(90,60,140),hair=(90,70,80),w=0,c2=None,skin=SK,**o):
    h=dict(c=c,k=k,n=n,w=w); 
    if c2: h['c2']=c2
    return S(skin=skin,hair=hair,eye=eye,back='short',side=0,bang=o.pop('bang','messy'),hood=h,noear=1,**o)
X={
 'cat':S(skin=SK,hair=(255,170,70),eye=(110,220,90),bang='messy',back='bob',side=30,ears='cat',slit=1,fang=1,paint='whisk'),'bcat':S(skin=PALE,hair=(44,40,58),eye=(255,220,60),bang='hime',back='bob',side=40,ears='cat',slit=1,fang=1,paint='whisk'),
 'raccoon':S(skin=SK,hair=(128,124,138),eye=(200,130,50),fem=False,bang='messy',back='short',tip=(60,54,70),side=26,ears='bear',paint='raccoon',fang=1),'monkey':S(skin=TAN,hair=(130,80,50),eye=(110,60,30),fem=False,bang='wild',back='spiky',side=22,ears='bear'),
 'dog':S(skin=SK,hair=(230,170,90),eye=(120,70,30),bang='side',back='short',side=30,ears='wolf',fang=1),'fox':S(skin=SK,hair=(255,130,40),eye=(255,190,40),bang='side',back='long',tip=(255,240,220),side=44,ears='fox',slit=1,fang=1),
 'horse':S(skin=TAN,hair=(110,64,44),eye=(60,30,30),fem=False,bang='curtain',back='long',side=50,ears='horse',ew=12,eh=12),'cow':hd((248,246,250),'horn','snout',c2=(255,170,180),eye=(80,60,60)),'goat':hd((240,236,228),'horn','',eye=(255,190,50),hair=(230,226,220),slit=1,fem=False),
 'frog':hd((110,200,90),'frog','',eye=(60,150,60)),'penguin':hd((50,56,84),'','beak',w=1,eye=(60,120,220)),'duck':hd((255,220,70),'crest','beak',eye=(220,130,20),c2=(255,200,40),hair=(250,220,140)),'goose':hd((250,250,252),'','beak',eye=(60,60,80),hair=(230,230,240)),'pigeon2':None,
 'turtle':hd((120,200,120),'shell','',c2=(150,110,70),eye=(50,130,80)),'snail':hd((230,210,160),'stalk','',eye=(150,110,60)),'seal':hd((200,214,230),'','nose',eye=(30,30,50),hair=(220,226,240)),'dino':hd((120,210,110),'spikes','teeth',eye=(250,120,40)),'octo':hd((210,80,150),'tent','',w=1,eye=(120,40,160)),
 'shark':hd((90,140,190),'fin','teeth',w=1,eye=(40,110,190)),'shrimp':hd((255,140,110),'stalk','',eye=(230,70,60)),'fish':hd((90,190,240),'fin','',w=1,eye=(30,120,200)),'worm':hd((230,150,150),'','',eye=(160,60,80),fem=False,mark='stubble'),'crow':CAST['pigeon'],
 'skull':S(skin=(240,238,234),hair=(60,54,80),eye=(255,60,70),fem=False,bang='eye',back='short',side=26,paint='skull'),'clown':S(skin=(250,246,250),hair=(255,60,60),eye=(60,200,120),fem=False,bang='curtain',back='feather',side=30,paint='clown'),
 'robot':S(skin=(214,224,238),hair=(236,110,60),eye=(60,240,255),bang='side',back='bob',side=34,paint='robot',acc=('phones',),ac=(80,90,130),out='armor',c1=(90,100,140),c2=(60,220,255)),'moai':S(skin=(168,170,178),hair=(120,122,132),eye=(90,92,104),fem=False,brow=6,bang='slick',back='slick',side=0,paint='moai',ew=12,eh=9),
 'baby':S(skin=SK,hair=(250,210,120),eye=(80,170,240),bang='slick',back='slick',side=0,blush=1,ahoge=1,ew=16,eh=18),'old':S(skin=(240,208,186),hair=(210,210,220),eye=(110,130,150),fem=False,brow=6,bang='slick',back='slick',side=0,old=1,mark='stubble',ew=11,eh=9),
 'guy':S(skin=SK,hair=(80,60,60),eye=(100,80,70),fem=False,bang='messy',back='short',side=24),'beard':S(skin=TAN,hair=(90,56,40),eye=(110,80,50),fem=False,brow=5,bang='curtain',back='long',side=46,mark='stubble',ew=12,eh=11),'blond':S(skin=SK,hair=(255,222,110),eye=(70,160,230),bang='side',back='twin',side=44),'ginger':S(skin=SK,hair=(240,96,60),eye=(80,190,120),bang='curtain',back='wavy',side=56),'pink':S(skin=SK,hair=(255,140,190),eye=(230,70,150),bang='hime',back='long',side=60,ahoge=1),
 'bald':S(skin=SK,hair=(230,196,176),eye=(80,120,200),fem=False,bang='slick',back='slick',side=0,ew=12,eh=12),'chef':S(skin=SK,hair=(60,44,50),eye=(200,90,50),fem=False,bang='side',back='short',side=26,acc=('chef',)),'wizard':S(skin=SK,hair=(226,226,246),eye=(150,90,255),fem=False,bang='curtain',back='long',side=60,acc=('wiz',)),'cop':S(skin=SK,hair=(50,60,110),eye=(60,110,220),bang='side',back='pony',side=34,acc=('cap',)),
 'student':S(skin=SK,hair=(40,36,52),eye=(90,130,230),fem=False,bang='eye',back='spiky',side=30),'hacker':S(skin=SK,hair=(70,160,120),eye=(90,240,150),bang='messy',back='bob',side=36,acc=('phones','glasses'),ac=(70,240,150),gc=(70,240,150)),'villain':S(skin=PALE,hair=(90,30,110),eye=(255,60,120),fem=False,bang='slick',back='spiky',side=20,ears='devil',slit=1,fang=1,tilt=.12),
 'devil':S(skin=(236,190,200),hair=(60,20,50),eye=(255,220,40),bang='wild',back='spiky',side=30,ears='devil',slit=1,fang=1),'ghost':S(skin=(226,236,255),hair=(200,220,255),eye=(110,150,255),bang='hime',back='long',side=66,tilt=-.05),'model':S(skin=TAN,hair=(255,230,150),eye=(255,100,170),bang='curtain',back='wavy',side=60,acc=('shades',)),
 'moon':S(skin=(255,240,200),hair=(255,214,90),eye=(40,40,110),bang='side',back='long',side=54,mark='mole'),'dmoon':S(skin=(70,66,110),hair=(30,26,60),eye=(255,220,90),bang='eye',back='wavy',side=60,slit=1,fang=1),'maid':S(skin=SK,hair=(130,90,200),eye=(200,90,240),bang='hime',back='twin',side=44,acc=('hachi',)),
 'nurse':S(skin=SK,hair=(255,170,200),eye=(240,80,120),bang='side',back='bob',side=36,mark='bandage',acc=('eyepatch',)),
}
X['pigeon2']=CAST['pigeon']
EMO={'🐈':('cat','flat'),'🐈\u200d⬛':('bcat','smug'),'🦝':('raccoon','smile'),'🐒':('monkey','laugh'),'🐕':('dog','smile'),'🐕\u200d🦺':('dog','dead'),'🦊':('fox','smug'),'🐴':('horse','crazy'),'🐄':('cow','smile'),'🐐':('goat','cool'),'🐸':('frog','flat'),'🐧':('penguin','dead'),'🦆':('duck','evil'),'🪿':('goose','evil'),'🐦':('pigeon2','dead'),'🐦\u200d⬛':('pigeon2','smug'),'🐢':('turtle','sleepy'),'🐌':('snail','sleepy'),'🦭':('seal','smile'),'🦖':('dino','laugh'),'🐙':('octo','cry'),'🦈':('shark','cry'),'🦐':('shrimp','angry'),'🐟':('fish','flat'),'🪱':('worm','cool'),
 '💀':('skull','dead'),'🤡':('clown','crazy'),'🤖':('robot','angry'),'🗿':('moai','flat'),'👶':('baby','shock'),'👴':('old','angry'),'👵':('GRANDMA','crazy'),'🧑':('guy','smug'),'🧍':('guy','flat'),'🧍\u200d♂️':('guy','dead'),'🧔':('beard','flat'),'👱':('blond','smile'),'👱\u200d♀️':('blond','smile'),'👩\u200d🦰':('ginger','smug'),'🧑\u200d🦳':('pink','smile'),'🧑\u200d🦲':('bald','shock'),'👨\u200d🍳':('chef','smug'),'🧙':('wizard','smug'),'🧙\u200d♂️':('wizard','smug'),'🧑\u200d💻':('hacker','cry'),'🧑\u200d✈️':('cop','cool'),'🧑\u200d🎓':('student','cool'),'🧑\u200d🏫':('hacker','crazy'),'👨\u200d💼':('CEO','flat'),'🦹':('villain','evil'),'😈':('devil','evil'),'👻':('ghost','smile'),'👦':('student','cry'),
 '🙅':('ginger','disgust'),'😎':('model','smug'),'🤔':('guy','think'),'🧠':('guy','flat'),'🤯':('ginger','shock'),'🌌':('GHOST2','love'),'🫠':('pink','spiral'),'🥵':('devil','cry'),'😐':('guy','flat'),'😭':('blond','cry'),'🙂':('guy','smile'),'😀':('pink','laugh'),'😮\u200d💨':('beard','sleepy'),'🌝':('moon','smug'),'🌚':('dmoon','crazy'),'💅':('model','cool'),'🕺':('DJ','laugh'),'🚶':('guy','cry'),'😴':('pink','sleepy'),'🧎':('student','cry'),'🙌':('beard','laugh'),'🤓':('hacker','smug'),'🏃':('student','shout'),'🏃\u200d♀️':('ginger','shout'),'🧗':('student','shock'),'🗣️':('ginger','shout'),'🗣':('ginger','shout'),'😳':('blond','shock'),'🥲':('student','cry'),'🏋️':('beard','shout'),'👀':('pink','shock'),'🤐':('skull','smug'),'👁️':None}
def ex_acc(d,e):                                                                         # hats
    if e=='chef': d.cel([(-44,-50),(-46,-70),(-62,-88),(-46,-114),(-18,-112),(0,-126),(18,-112),(46,-114),(62,-88),(46,-70),(44,-50),(0,-60)],(252,250,255),1.8,9,-3)
    if e=='wiz': d.cel([(-78,-44),(-46,-62),(-26,-104),(6,-138,1),(30,-100),(46,-62),(78,-44),(0,-50)],(90,60,190),1.8,9,-3); d.ell(6,-84,5,5,(255,220,80)); d.ell(-14,-70,3,3,(255,220,80))
    if e=='cap': d.cel([(-52,-46),(-58,-74),(0,-94),(58,-74),(52,-46),(0,-56)],(40,56,120),1.8,8,-3); d.fill([(-46,-46),(0,-56),(46,-46),(34,-36),(0,-44),(-34,-36)],(20,24,50),1,1.4); d.ell(0,-70,6,6,(255,210,80),1,1.2)
def wings(d):
    for s in(-1,1):
        d.cel([(s*20,100),(s*70,40),(s*128,26),(s*134,70),(s*104,106),(s*122,132),(s*96,168),(s*50,160)],(214,178,120),1.8,8,-3); d.ell(s*100,64,13,13,(90,50,70),1,1.4); d.ell(s*100,64,6,6,(255,210,90)); d.ell(s*88,136,8,8,(90,50,70),1,1.2)
OUT=['hoodie','jacket','tracksuit','trench','suit','hoodie']
def dress_up(sp,n):                                                                      # clothes for the meme people
    if 'out' in sp: return sp
    r=random.Random(n); q=dict(sp)
    if sp.get('hood'): q.update(out='hoodie',c1=sp['hood']['c'],c2=(255,255,255)); return q
    pal=[(70,90,170),(190,60,90),(60,130,110),(120,80,170),(210,130,50),(70,70,90)]; q.update(out=r.choice(OUT),c1=r.choice(pal),c2=r.choice([(255,220,90),(255,90,150),(90,230,255),(245,245,250)])); return q
def emo_bust(ch,w,h,scale,ox,oy,tilt=0):
    e=EMO.get(ch) or EMO.get(ch.replace('\ufe0f',''))
    if not e: return None
    n,m=e; sp=CAST.get(n.lower()) or X.get(n) or X['ghost']; return render(dress_up(sp,n+ch),m,w,h,scale,ox,oy,True,2,tilt)
_h={}
def emo(ch,size):                                                                        # emoji -> drawn head, or None
    e=EMO.get(ch) or EMO.get(ch.replace('\ufe0f',''))
    if not e: return None
    n,m=e; sp=CAST.get(n.lower()) or X.get(n) or X['ghost']; k=(n,m,int(size))
    if k not in _h: tall=sp.get('hood') or sp.get('ears') or sp.get('acc'); _h[k]=head(sp,m,int(size),.72 if tall or sp.get('back') in('spiky','twin','mohawk') else .84,2)
    return _h[k]
if __name__=='__main__':
    import sys; ms=['flat','smug','angry','crazy','cry','shock']; W=Image.new('RGB',(170*len(CAST),204*3),(70,50,110))
    for i,n in enumerate(CAST):
        for j in range(3): q=bust(n,ms[(i+j*2)%6]); W.paste(q,(i*170,j*204),q)
    W.save('/tmp/cast.png'); K=[k for k in EMO if EMO[k]]; W=Image.new('RGB',(12*150,-(-len(K)//12)*150),(70,50,110))
    for i,k in enumerate(K): q=emo(k,150); W.paste(q,((i%12)*150,(i//12)*150),q)
    W.save('/tmp/emo.png'); print(len(K))
