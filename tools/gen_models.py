"""Models of KvC Driftblade. Original designs, built from curves; see modelkit.py."""
import sys, os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from modelkit import *
import modelkit, subprocess
BN=dict(HIP=0,ABD=1,CHEST=2,HEAD=3,RPAD=4,RUP=5,RFORE=6,RHAND=7,RWEP=8,LPAD=9,LUP=10,LFORE=11,LHAND=12,LWEP=13,RTH=14,RSH=15,RFT=16,LTH=17,LSH=18,LFT=19,C0=20,C1=21,C2=22,C3=23)
LR={BN['R'+k]:BN['L'+k] for k in('PAD','UP','FORE','HAND','WEP','TH','SH','FT')}
JN="HIPY HIPX THIGH SHIN WAIST NECK HEAD SHX SHY UPPER FORE SCALE CHEAD CY CZ CLEN WB0 WB1 FACEY FACEZ FACEW FACEH FACEC".split()
class Fig(Model):
    """a jointed figure; j holds the joint distances the game uses for its poses"""
    def __init__(s,name,**j):
        d=dict(HIPY=.95,HIPX=.095,THIGH=.45,SHIN=.42,WAIST=.14,NECK=.53,HEAD=.13,SHX=.19,SHY=.46,UPPER=.27,FORE=.25,SCALE=1,CHEAD=-1,CY=.5,CZ=-.1,CLEN=.22,WB0=.2,WB1=1,FACEY=0,FACEZ=0,FACEW=0,FACEH=0,FACEC=0); d.update(j); s.j=d; super().__init__(name,[d[k] for k in JN])
        for k,v in d.items(): setattr(s,k,v)
        s.kneeY=s.HIPY-s.THIGH; s.ankY=s.kneeY-s.SHIN; s.shY=s.HIPY+s.SHY; s.elY=s.shY-s.UPPER; s.wrY=s.elY-s.FORE; s.nkY=s.HIPY+s.NECK; s.hdY=s.nkY+s.HEAD; s.H=V(s.SHX,s.wrY,0)
    def torso(s,st,col,**k):
        """st: (height, rx, rz, z)"""
        y0,y1=s.HIPY+.02,s.HIPY+s.WAIST*1.6
        s.tst=[(a[0],a[1],a[2],a[3] if len(a)>3 else 0,a[4] if len(a)>4 else 2.2) for a in st]
        def w(P): y=P[1]; m=s.HIPY+s.WAIST*.8; return (0,1,ss(y0-.03,m,y)) if y<m else (1,2,ss(m,y1+.06,y))
        return s.loft([(V(0,a[0],a[3] if len(a)>3 else 0),a[1],a[2],a[4] if len(a)>4 else 2.2) for a in st],col,w=w,**k)
    def front(s,x,y,back=False):
        T=np.array(s.tst); rx,rz,zc,n=(np.interp(y,T[:,0],T[:,i]) for i in(1,2,3,4)); d=rz*max(0,1-min(1,abs(x)/rx)**n)**(1/n); return zc-d if back else zc+d
    def decal(s,poly,off,th,col,back=False,**k):
        """a flat cut-out laid onto the torso"""
        P=[]; n=len(poly)
        for i in range(n):
            a,b=np.array(poly[i],float),np.array(poly[(i+1)%n],float); c=max(1,int(np.linalg.norm(b-a)/.05)); P+=[a+(b-a)*j/c for j in range(c)]
        q=s.extrude(P,th,col,**k); q['keep']=1
        for p in q['P']: p[2]=(-1 if back else 1)*p[2]+s.front(p[0],p[1],back)+(-off if back else off)
        return q
    def leg(s,st,col,**k):
        """st: (share of the leg from hip 0 over knee 1 to ankle 2, rx, rz, dz)"""
        Y=lambda t: s.HIPY-s.THIGH*t if t<=1 else s.kneeY-s.SHIN*(t-1); return s.loft([(V(s.HIPX+(a[4] if len(a)>4 else 0),Y(a[0]),a[3] if len(a)>3 else 0),a[1],a[2]) for a in st],col,w=lambda P:(14,15,ss(s.kneeY+.05,s.kneeY-.05,P[1])),**k)
    def arm(s,st,col,**k):
        Y=lambda t: s.shY-s.UPPER*t if t<=1 else s.elY-s.FORE*(t-1); return s.loft([(V(s.SHX+(a[4] if len(a)>4 else 0),Y(a[0]),a[3] if len(a)>3 else 0),a[1],a[2]) for a in st],col,w=lambda P:(5,6,ss(s.elY+.045,s.elY-.045,P[1])),**k)
    def fist(s,col,z=1.0,mat=RUBBER,g=1):
        c=s.H+V(0,-.035*z,.0); k=dict(mat=mat,bone=7,group=g); s.rbox(c,(.024*z,.044*z,.036*z),col,r=.018*z,**k)
        for i in range(4): x=c+V(.0,.030*z-.021*z*i,0); s.tube([x+V(.018*z,0,.024*z),x+V(.004*z,0,.052*z),x+V(-.026*z,0,.046*z),x+V(-.03*z,0,.022*z)],[.0125*z,.0125*z,.0115*z,.010*z],col,seg=6,**k)
        s.tube([c+V(-.01*z,.04*z,.0),c+V(-.03*z,.03*z,.035*z),c+V(-.012*z,.01*z,.062*z)],[.013*z,.013*z,.011*z],col,seg=6,**k)
    def shoe(s,col,sole,l=.27,w=.052,h=.085,**k):
        x=s.HIPX; a=s.ankY; z0=-l*.30; k=dict(bone=16,group=3,**k)
        s.loft([(V(x,.020+h*.42,z0),w*.72,h*.36,2.4),(V(x,.020+h*.52,z0+l*.18),w*.86,h*.52,2.4),(V(x,.020+h*.56,z0+l*.38),w*.86,h*.56,2.4),(V(x*1.02,.020+h*.40,z0+l*.62),w*1.0,h*.40,2.6),(V(x*1.04,.020+h*.27,z0+l*.86),w*.92,h*.27,2.6),(V(x*1.04,.020+h*.20,z0+l*.97),w*.62,h*.18,2.4)],col,seg=14,up=V(0,1,0),**k)
        k['mat']=RUBBER; s.loft([(V(x,.017,z0-.012),w*.78,.017,4),(V(x,.017,z0+l*.3),w*.92,.017,4),(V(x*1.03,.017,z0+l*.66),w*1.10,.017,4),(V(x*1.04,.019,z0+l*.99),w*.72,.018,4)],sole,seg=12,up=V(0,1,0),**k)
def cyl(m,c,ax,R,h,col,seg=16,bev=.15,**k):
    """disc or cylinder with bevelled rims, centred on c along ax"""
    ax=norm(ax); a=norm(np.cross(ax,V(0,0,1) if abs(ax[2])<.9 else V(1,0,0))); Rm=np.stack([a,ax,np.cross(a,ax)],1); b=min(h*.9,R*bev); return m.lathe([(0,-h),(R-b,-h),(R,-h+b),(R,h-b),(R-b,h),(0,h)],col,seg=seg,c=c,R=Rm,**k)
def line(m,pts,r,col,**k): k.setdefault('mat',EMIT); return m.tube(pts,r,col,seg=5,ao=0,**k)
def blade(m,bone,y0,L,w,th,col,edge,g=1,curve=.05,X=0,tip=.12,Z=0):
    """sword blade hanging down from the hand, edge forward"""
    n=8; f=lambda t:-curve*(t*t); bk=[(f(t)-w*.38,y0-L*t) for t in np.linspace(0,1-tip*.5,n)]; ed=[(f(t)+w*.62,y0-L*t) for t in np.linspace(0,1-tip,n)]; tipp=[(f(1)-w*.18,y0-L)]
    P=ed+tipp+bk[::-1]; m.extrude([(a,b) for a,b in P],th,col,bev=w*.30,O=V(X,0,Z),X=(0,0,1),Y=(0,1,0),mat=METAL,bone=bone,group=g,crease=30)
    m.extrude([(a+w*.02,b) for a,b in ed]+[(f(1)-w*.10,y0-L*1.004)]+[(a-w*.20,b) for a,b in ed[::-1]],th*.55,edge,O=V(X,0,Z),X=(0,0,1),Y=(0,1,0),mat=EMIT,bone=bone,group=g,ao=0)
# ================================================================ Kai
def kai(q):
    m=Fig('kai',WB0=.30,WB1=1.12,CHEAD=2,CY=.50,CZ=-.085,CLEN=.24); m.q=q*.72
    SUIT=hx(0x3d4680);DK=hx(0x20243f);WHI=hx(0xe6eaf6);CY=hx(0x35e8ff);PK=hx(0xff2f86);JK=hx(0x6a3cf0);JK2=hx(0x4426b4);GO=hx(0xffc95a);SK=hx(0xf6cdb4);HA=hx(0xdfe7ff)
    m.torso([(.865,.088,.080),(.91,.125,.098,-.004),(.97,.128,.098,-.004),(1.04,.112,.088),(1.11,.108,.084),(1.20,.128,.096,.004),(1.29,.150,.104,.006),(1.37,.152,.098,.002),(1.43,.115,.076,-.004),(1.47,.060,.056,-.004),(1.53,.050,.050,-.002)],SUIT,seg=18,mat=CLOTH)
    # jacket: open in front, thick hem
    def jf(u,v,o=0): a=math.radians(-222+264*u); y=1.115+.325*v; t=(y-1.1)/.34; rx=np.interp(t,[0,.3,.65,.9,1],[.143,.148,.166,.152,.112]); rz=np.interp(t,[0,.3,.65,.9,1],[.112,.114,.120,.106,.084]); return V((rx+o)*math.cos(a),y+(.018*math.sin(a*1) if v<.05 else 0),(rz+o)*math.sin(a))
    wt=lambda P:(1,2,ss(1.08,1.24,P[1])); m.plate(jf,18,6,.016,grad(JK2,JK,lambda P:(P[1]-1.1)/.25),mat=GLOSS,w=wt)
    for u in(0.0,1.0): m.tube([jf(u,v,.004) for v in np.linspace(0,1,6)],.009,PK,seg=6,mat=EMIT,ao=0,w=wt)
    m.plate(lambda u,v:jf(u,-.02+.09*v,.007),18,1,.012,DK,mat=CLOTH,w=wt)
    line(m,[jf(u,.55,.012) for u in np.linspace(.40,.60,5)],.0055,CY,bone=2)
    # chest plate, belt
    m.plate(lambda u,v:V((u-.5)*.165*(1-.25*(1-v)),1.235+.155*v,.108+.012*math.sin(v*3)-.55*((u-.5)*.165)**2*5),5,4,.018,WHI,mat=GLOSS,bone=2); m.extrude([(-.016,0),(0,.026),(.016,0),(0,-.040)],.007,CY,O=(0,1.325,.131),mat=EMIT,bone=2,ao=0)
    m.ring((0,.985,-.004),.124,.018,DK,seg=20,seg2=6,flat=1.5,mat=RUBBER,bone=0,f=None) if False else m.loft([(V(0,.965,-.004),.137,.106),(V(0,1.005,-.004),.131,.102)],DK,seg=18,cap=(0,0),mat=RUBBER,bone=0); m.rbox((0,.985,.105),(.030,.022,.010),GO,r=.008,mat=METAL,bone=0)
    a=[m.rbox((.108,.945,.052),(.024,.040,.030),JK2,r=.012,mat=CLOTH,bone=0,R=roty(.5))]; m.mirror(a)
    # hip plates
    a=[m.plate(lambda u,v:V((.150+.030*(1-v))*math.cos(math.radians(-52+104*u)),.985-.155*(1-v)-.02*math.cos((u-.5)*3),(.128+.028*(1-v))*math.sin(math.radians(-52+104*u))),5,4,.014,WHI,mat=GLOSS,w=lambda P:(0,14,.55*ss(.97,.84,P[1])))]; a.append(line(m,[V((.166+.026*(1-v))*1.0,.985-.155*(1-v),0) for v in(.15,.5,.85)],.0055,CY,w=lambda P:(0,14,.55*ss(.97,.84,P[1])))); m.mirror(a,LR)
    # legs
    L=[m.leg([(0,.082,.088,-.004),(.18,.080,.088,.002),(.5,.070,.080,.006),(.82,.056,.064,.006),(1,.052,.058,.004),(1.18,.052,.062,-.008),(1.42,.049,.062,-.014),(1.75,.036,.043,-.004),(2,.034,.040)],SUIT,seg=14,mat=CLOTH,group=3)]
    ky=m.kneeY; X=m.HIPX
    L.append(m.ball((X,ky+.004,.040),(.042,.052,.034),WHI,seg=12,rings=8,n=2.4,mat=GLOSS,bone=15,group=3)); L.append(m.plate(lambda u,v:V(X+(.047+.018*math.sin(v*2.6))*math.sin(math.radians(-78+156*u)),ky-.045-.285*(1-v),(.050+.020*math.sin(v*2.6))*math.cos(math.radians(-78+156*u))-.006),6,6,.015,WHI,mat=GLOSS,bone=15,group=3))
    L.append(line(m,[V(X,ky-.075,.074),V(X,ky-.15,.077),V(X,ky-.27,.062)],.0055,CY,bone=15,group=3)); L.append(m.loft([(V(X,ky-.36,-.002),.050,.056),(V(X,ky-.30,-.004),.055,.063)],DK,seg=14,cap=(0,0),mat=RUBBER,bone=15,group=3)); L.append(m.plate(lambda u,v:V(X+.012+.079*math.cos(math.radians(-62+124*u)),.70+.13*v,.006+.086*math.sin(math.radians(-62+124*u))),5,3,.013,JK,mat=GLOSS,bone=14,group=3))
    n=len(m.sh); m.shoe(WHI,DK,l=.275,w=.050,h=.095,mat=GLOSS); L+=m.sh[n:]; L.append(line(m,[V(X-.050,.05,.05),V(X-.053,.05,.10),V(X-.035,.045,.165),V(X+.005,.043,.180),V(X+.045,.045,.165),V(X+.058,.05,.10),V(X+.052,.05,.05)],.0048,PK,bone=16,group=3)); m.mirror(L,LR)
    # arms
    A=[m.arm([(-.10,.046,.050),(.12,.052,.056),(.45,.046,.050),(.85,.037,.041),(1,.036,.040),(1.25,.040,.043),(1.6,.033,.036),(2,.026,.030)],SUIT,seg=12,mat=CLOTH,group=1)]; S=m.SHX
    A.append(m.loft([(V(S,m.shY+.040,0),.055,.060),(V(S,m.shY-.02,0),.067,.070),(V(S,m.shY-.10,0),.063,.066),(V(S,m.shY-.17,0),.062,.065)],grad(JK2,JK,lambda P:(P[1]-1.22)/.15),seg=14,cap=(1,0),mat=GLOSS,group=1,w=lambda P:(4,5,ss(m.shY+.02,m.shY-.09,P[1])))); A.append(m.ring((S,m.shY-.17,0),.060,.008,PK,seg=16,seg2=5,mat=EMIT,ao=0,bone=5,group=1))
    A.append(m.plate(lambda u,v:V(S+.012+(.070+.012*(1-v))*math.cos(math.radians(-75+150*u))*math.sin(1.0+1.0*(1-v)),m.shY-.045+.105*v,(.082)*math.sin(math.radians(-75+150*u))*math.sin(1.0+1.0*(1-v))),7,5,.016,WHI,mat=GLOSS,bone=4,group=1)); A.append(line(m,[V(S+.094,m.shY-.03,z) for z in(-.030,0,.030)],.005,CY,bone=4,group=1))
    A.append(m.loft([(V(S,m.elY-.055,0),.049,.052,2.6),(V(S,m.elY-.12,.002),.050,.055,2.6),(V(S,m.wrY+.035,0),.036,.041,2.6)],WHI,seg=12,cap=(0,0),mat=GLOSS,bone=6,group=1)); A.append(line(m,[V(S+.050,m.elY-.075,.012),V(S+.050,m.elY-.12,.012),V(S+.038,m.wrY+.05,.010)],.005,CY,bone=6,group=1)); A.append(m.ring((S,m.wrY+.022,0),.030,.010,DK,seg=14,seg2=5,mat=RUBBER,bone=6,group=1)); n=len(m.sh); m.fist(DK,1.0); A+=m.sh[n:]; m.mirror(A,LR)
    # head
    hy=m.hdY; k=dict(bone=3,group=4)
    def face(p):
        x,y,z=p; 
        if y<0: t=-y/.118; x*=1-.44*t**1.7; z=z*(1-.18*t*t)+(.012*t if z>0 else .030*t)
        if z>.05: z*=1-.10*max(0,y/.118)
        return V(x,y,z)
    m.ball((0,hy,0),(.078,.118,.092),SK,seg=20,rings=16,f=face,mat=SKIN,**k); m.tube([V(0,hy-.012,.088),V(0,hy-.036,.103),V(0,hy-.046,.090)],[.006,.0095,.004],SK,seg=6,mat=SKIN,**k); m.tube([V(-.018,hy-.070,.0745),V(0,hy-.0695,.082),V(.020,hy-.067,.0735)],[.0015,.0032,.0015],hx(0x9a4a50),seg=5,mat=SKIN,**k); a=[m.ball((.078,hy-.012,-.004),(.010,.026,.017),SK,seg=8,rings=6,mat=SKIN,**k)]; m.mirror(a)
    vis=lambda u,v,o=0:V((.083+o)*math.sin(math.radians(-88+176*u)),hy+.004+.044*v-.010*math.cos(math.radians(-88+176*u)),(.099+o)*math.cos(math.radians(-88+176*u))); m.plate(vis,14,3,.014,hx(0x1a1440),mat=GLASS,**k); line(m,[vis(u,.52,.009) for u in np.linspace(.14,.86,9)],.0062,CY,**k); a=[cyl(m,(.090,hy+.018,.000),(1,0,0),.026,.011,DK,seg=14,mat=METAL,**k),m.ring((.102,hy+.018,.000),.015,.0045,PK,seg=12,seg2=5,R=rotz(math.pi/2),mat=EMIT,ao=0,**k)]; m.mirror(a)
    # hair
    hair=grad(HA,hx(0x8fd8ff),lambda P:max(0,(np.linalg.norm(P-V(0,hy+.03,0))-.115)/.10)); m.ball((0,hy+.022,-.010),(.089,.106,.099),hair,seg=18,rings=12,f=lambda p:p if p[1]>-.055 or p[2]<.02 else V(p[0],-.055,p[2]),mat=HAIR,**k) if False else m.ball((0,hy+.040,-.016),(.090,.090,.098),HA,seg=18,rings=12,mat=HAIR,**k)
    m.ball((0,hy-.004,-.036),(.078,.080,.066),HA*.92,seg=14,rings=9,mat=HAIR,**k)
    def strand(a,e,L,drop,w,tw=0,r0=.080):   # azimuth (0 = front), elevation of the root, length, how far it falls
        a=math.radians(a); e=math.radians(e); d=V(math.sin(a)*math.cos(e),math.sin(e),math.cos(a)*math.cos(e)); o=V(0,hy+.036,-.012); p0=o+d*V(r0,r0,r0*1.06)*.86; p1=o+d*r0*1.30+V(0,.018,0); dd=norm(V(math.sin(a+tw),0,math.cos(a+tw))); p2=p1+dd*L*.42+V(0,-drop*.42,0); p3=p1+dd*L*.80+V(0,-drop,0); m.tube([p0,p1,p2,p3],[w*.9,w*1.1,w*.75,.001],hair,seg=7,flat=.52,mat=HAIR,up=d,**k)
    for a,e,L,dr,w,t in [(-62,28,.020,.088,.030,.3),(-38,40,.034,.080,.031,.25),(-14,46,.040,.072,.030,.5),(10,48,.042,.060,.030,.3),(32,42,.036,.076,.031,-.1),(58,30,.022,.090,.030,-.3),(-84,20,.018,.115,.028,.1),(84,20,.018,.115,.028,-.1),
        (-150,80,.10,-.055,.036,.2),(150,80,.10,-.05,.036,-.2),(-75,60,.085,-.02,.036,-.3),(80,58,.085,-.02,.036,.3),(-115,42,.095,.01,.036,-.1),(118,40,.095,.0,.036,.1),(-150,58,.115,-.03,.038,0),(152,55,.115,-.035,.038,0),(180,40,.125,.0,.038,0),(-140,18,.085,.055,.034,.1),(140,18,.085,.055,.034,-.1),(180,8,.080,.075,.034,0),(-108,6,.045,.085,.028,0),(108,6,.045,.085,.028,0),(172,76,.120,-.045,.038,.3),(-165,62,.13,-.03,.036,-.2)]: strand(a,e,L,dr,w,t)
    # scarf: two wraps and two tails on the swinging chain
    m.loft([(V(.0,1.455,0),.088,.084),(V(0,1.485,.004),.098,.094),(V(0,1.515,.004),.086,.084)],PK,seg=16,cap=(1,1),mat=CLOTH,bone=2); m.loft([(V(.004,1.500,.002),.080,.080),(V(0,1.530,.004),.088,.088),(V(-.004,1.552,.002),.074,.076)],hx(0xd81f6c),seg=16,cap=(1,1),mat=CLOTH,bone=2)
    y0,z0,cl=m.HIPY+m.CY,m.CZ,m.CLEN; m.J[JN.index('CLEN')]=-cl
    def cw(P): t=max(0,(z0-P[2])/cl); i=min(int(t),2); return (20+i,21+i,ss(.35,1.0,t-i)) if t>.05 else (2,20,ss(0,.05,t))
    for sx,ln,dy in((-.045,3.3,.0),(.050,2.6,.012)): m.plate(lambda u,v:V(sx*(1+.5*v)+(u-.5)*(.085+.02*math.sin(v*5)),y0+dy-.012*v,z0+.02-cl*ln*v),3,11,.010,grad(PK,hx(0xff7ab4),lambda P:(z0-P[2])/(cl*3)),mat=CLOTH,w=cw,ao=.4)
    # scabbard and noodle box
    m.loft([(V(-.155,1.02,.10),.019,.028),(V(-.170,.93,-.06),.019,.028),(V(-.185,.82,-.26),.018,.026),(V(-.195,.70,-.46),.015,.022)],hx(0x201440),seg=10,mat=GLOSS,bone=0,up=V(0,1,0)); m.loft([(V(-.166,.955,-.015),.023,.033),(V(-.168,.94,-.045),.023,.033)],GO,seg=10,cap=(0,0),mat=METAL,bone=0,up=V(0,1,0))
    m.rbox((0,1.215,-.150),(.080,.085,.046),WHI,r=.026,mat=GLOSS,bone=2); m.rbox((0,1.215,-.150),(.0835,.012,.0495),PK,r=.010,mat=EMIT,bone=2,ao=0); m.rbox((0,1.308,-.150),(.042,.010,.016),DK,r=.008,mat=RUBBER,bone=2)
    # katana
    X=m.SHX; g=dict(bone=8,group=1); y=m.wrY-.035
    m.loft([(V(X,y+.115,0),.013,.017),(V(X,y,0),.0125,.016),(V(X,y-.105,0),.0135,.018)],hx(0x14122a),seg=10,mat=CLOTH,**g)
    for i in range(6): m.rbox((X,y+.095-.036*i,0),(.0145,.006,.012),PK,r=.004,R=rotx(.6*(-1)**i),mat=CLOTH,**g)
    m.lathe([(0,-.006),(.036,-.006),(.041,0),(.036,.006),(0,.006)],GO,seg=12,c=(X,y-.112,0),mat=METAL,**g); m.rbox((X,y-.128,0),(.008,.016,.019),GO,r=.005,mat=METAL,**g); blade(m,8,y-.135,.92,.040,.0065,hx(0xe8f2ff),CY,X=X)
    return m
# ================================================================ bosses
def stripes(a,b,ax,n): return lambda P,N:(a if math.sin((P@np.array(ax))*n)>0 else b)
def screen(m,col,rim,y,z,w,h,d,r=.05,**k):
    """rounded monitor head; the game draws the moving face on the bulging glass"""
    k=dict(bone=3,group=4,**k); m.rbox((0,y,z-d*.5),(w+.030,h+.030,d*.55),col,r=r,mid=2,mat=GLOSS,**k); m.rbox((0,y,z-.012),(w+.018,h+.018,.022),rim,r=.020,mid=2,mat=RUBBER,**k); m.rbox((0,y,z-.004),(w,h,.016),hx(0x0a0a16),r=.014,mid=3,f=lambda p:V(p[0],p[1],p[2]+.030*(1-(p[0]/w)**2)*(1-(p[1]/h)**2)),mat=GLASS,**k)
def crash(q):
    w,h=.150,.115; m=Fig('crashout',HIPY=.80,HIPX=.165,THIGH=.36,SHIN=.33,WAIST=.13,NECK=.60,HEAD=.10,SHX=.40,SHY=.56,UPPER=.33,FORE=.33,SCALE=1.55,WB0=.7,WB1=1.35,FACEY=.90-.0,FACEZ=.30,FACEW=w,FACEH=h,FACEC=.034); m.q=q*.74
    OR=hx(0xf07018);OD=hx(0xa83c0c);DK=hx(0x24222e);ST=hx(0x8f94a8);YE=hx(0xffc21c);GL=hx(0xff8a28);BK=hx(0x17161d); HZ=stripes(YE,BK,(1,1,0),42); Y=m.HIPY
    m.torso([(Y-.08,.16,.13),(Y+.02,.215,.165),(Y+.12,.20,.155),(Y+.22,.23,.18),(Y+.34,.27,.20)],DK,seg=18,mat=RUBBER)
    m.ball((0,Y+.42,.01),(.355,.235,.255),grad(OD,OR,lambda P:(P[1]-Y-.2)/.35),seg=24,rings=14,n=2.7,mat=GLOSS,bone=2); m.sharp(m.plate(lambda u,v:V(.325*math.sin(math.radians(-66+132*(u+.045*v))),Y+.225+.115*v,.262*math.cos(math.radians(-66+132*(u+.045*v)))+.012),18,2,.030,lambda P,N:(YE if int(np.floor((math.degrees(math.atan2(P[0]/.325,(P[2]-.012)/.262))+66)/132*9-(P[1]-Y-.225)/.115*.40+20))%2 else BK),mat=GLOSS,bone=2,crease=20))
    m.lathe([(0,-.02),(.115,-.02),(.125,.0),(.120,.022),(.095,.030),(.088,.018),(0,.018)],ST,seg=22,c=(0,Y+.45,.262),R=rotx(-math.pi/2).T,mat=METAL,bone=2); cyl(m,(0,Y+.45,.285),(0,0,1),.082,.012,GL,seg=20,mat=EMIT,ao=0,bone=2)
    for i in range(3): m.rbox((0,Y+.45,.300),(.092,.010,.008),DK,r=.006,R=rotz(math.pi/3*i),mat=METAL,bone=2)
    a=[]
    # exhaust stacks and forks on the back
    for x,hh in((.13,.34),(.22,.26)): a.append(m.tube([V(x,Y+.44,-.22),V(x,Y+.56,-.29),V(x*1.05,Y+.60+hh*.5,-.30),V(x*1.15,Y+.60+hh,-.33)],[.040,.040,.038,.044],ST,seg=10,mat=METAL,bone=2)); a.append(cyl(m,(x*1.155,Y+.605+hh,-.332),(.1,1,-.1),.034,.010,GL,seg=10,mat=EMIT,ao=0,bone=2))
    a.append(m.extrude([(0,0),(.05,.0),(.055,.62),(.12,.70),(.38,.735),(.40,.765),(.10,.765),(.0,.70)],.034,YE,bev=.012,O=(.30,Y+.36,-.30),X=(0,0,1),Y=(0,1,0),mat=GLOSS,bone=2,crease=20)); m.mirror(a)
    # armoured skirt, legs like tree trunks
    for x in(-1,0,1): m.rbox((x*.135,Y-.055,.135-.03*abs(x)),(.060,.085,.030),OR if x else YE,r=.02,R=roty(.5*x),mat=GLOSS,bone=0,crease=25)
    m.loft([(V(0,Y+.0,0),.225,.180),(V(0,Y+.055,0),.222,.178)],BK,seg=18,cap=(0,0),mat=RUBBER,bone=0)
    L=[m.leg([(0,.115,.125),(.4,.120,.125),(.85,.095,.10),(1.1,.095,.10),(1.6,.10,.10),(2,.085,.085)],DK,seg=14,mat=RUBBER,group=3)]; X=m.HIPX; ky=m.kneeY
    L.append(m.plate(lambda u,v:V(X+.140*math.sin(math.radians(-85+170*u)),Y-.27+.20*v,.142*math.cos(math.radians(-85+170*u))),7,3,.030,OR,mat=GLOSS,bone=14,group=3)); L.append(m.ball((X,ky,.085),(.085,.085,.060),YE,seg=12,rings=8,n=2.8,mat=GLOSS,bone=15,group=3)); L.append(m.plate(lambda u,v:V(X+(.135+.02*(1-v))*math.sin(math.radians(-95+190*u)),ky-.33+.255*v,(.135+.02*(1-v))*math.cos(math.radians(-95+190*u))),8,3,.034,OR,mat=GLOSS,bone=15,group=3)); L.append(line(m,[V(X,ky-.11,.158),V(X,ky-.29,.176)],.009,GL,bone=15,group=3))
    L.append(m.rbox((X,.075,.045),(.130,.075,.205),DK,r=.05,mid=2,mat=RUBBER,bone=16,group=3)); L.append(m.rbox((X,.095,.165),(.105,.060,.105),OR,r=.04,mat=GLOSS,bone=16,group=3)); m.mirror(L,LR)
    # arms: domes, pistons, excavator fists
    S=m.SHX; A=[m.arm([(-.05,.10,.10),(.4,.095,.10),(.9,.075,.08),(1.1,.075,.08),(2,.075,.08)],DK,seg=12,mat=RUBBER,group=1)]
    A.append(m.ball((S+.035,m.shY+.035,0),(.185,.165,.185),OR,seg=20,rings=12,n=2.5,mat=GLOSS,bone=4,group=1)); A.append(m.ring((S+.035,m.shY-.02,0),.180,.022,BK,seg=22,seg2=6,flat=1.3,mat=RUBBER,bone=4,group=1)); A.append(m.plate(lambda u,v:V(S+.035+.196*math.sin(math.radians(10+80*v))*math.cos(math.radians(-50+100*u)),m.shY+.035+.178*math.cos(math.radians(10+80*v)),.196*math.sin(math.radians(10+80*v))*math.sin(math.radians(-50+100*u))),6,6,.02,YE,mat=GLOSS,bone=4,group=1,crease=20))
    for z in(-.07,.07): A.append(m.tube([V(S+.075,m.shY-.12,z),V(S+.07,m.elY+.03,z)],.022,ST,seg=8,smooth=0,mat=METAL,bone=5,group=1))
    A.append(m.loft([(V(S,m.elY+.01,0),.105,.115,2.8),(V(S,m.elY-.10,0),.140,.150,2.8),(V(S,m.elY-.25,0),.150,.160,2.8),(V(S,m.elY-.32,0),.125,.135,2.8)],grad(OR,OD,lambda P:(m.elY-P[1])/.4),seg=16,mat=GLOSS,bone=6,group=1)); A.append(m.ring((S,m.elY-.215,0),.150,.018,YE*.95,seg=20,seg2=5,flat=1.6,mat=GLOSS,bone=6,group=1)); A.append(line(m,[V(S+.148,m.elY-.10,.0),V(S+.158,m.elY-.19,.0)],.012,GL,bone=6,group=1)); n=len(m.sh); m.fist(DK,2.5,mat=RUBBER); A+=m.sh[n:]; m.mirror(A,LR)
    # head: monitor inside a roll cage
    y=m.hdY+.01; m.J[JN.index('FACEY')]=y; m.J[JN.index('FACEZ')]=.215; screen(m,OR,BK,y,.215,w,h,.24)
    a=[m.tube([V(.205,y-.15,.06),V(.215,y+.02,.20),V(.20,y+.165,.13),V(.17,y+.20,-.05)],.017,ST,seg=8,mat=METAL,bone=3,group=4),m.tube([V(.17,y+.12,.0),V(.27,y+.20,.03),V(.31,y+.33,.09)],[.042,.032,.002],YE,seg=10,mat=GLOSS,bone=3,group=4)]; m.mirror(a); m.tube([V(-.20,y+.165,.13),V(0,y+.185,.19),V(.20,y+.165,.13)],.017,ST,seg=8,mat=METAL,bone=3,group=4); m.rbox((0,y+.165,-.02),(.05,.028,.05),GL,r=.02,mat=EMIT,ao=0,bone=3,group=4)
    # hammer: an engine block on a pole
    X=S; g=dict(bone=8,group=1); y=m.wrY-.08; m.loft([(V(X,y+.42,0),.030,.030),(V(X,y-1.0,0),.030,.030)],ST,seg=10,mat=METAL,**g); m.rbox((X,y-1.12,0),(.135,.165,.27),DK,r=.03,mid=2,mat=GLOSS,**g)
    for z in(-.17,-.057,.057,.17):
        for j in range(3): m.rbox((X,y-1.30-.034*j,z),(.105,.009,.046),ST,r=.008,mat=METAL,**g)
        m.tube([V(X+.13,y-1.06,z),V(X+.20,y-1.05,z),V(X+.205,y-.97,z)],.022,hx(0xd0d4e2),seg=8,mat=METAL,**g)
    for sz in(-1,1): m.lathe([(0,-.03),(.13,-.03),(.145,.0),(.13,.03),(0,.03)],YE,seg=18,c=(X,y-1.12,sz*.29),R=rotx(math.pi/2),mat=GLOSS,crease=30,**g); cyl(m,(X,y-1.12,sz*.325),(0,0,1),.085,.010,GL,seg=16,mat=EMIT,ao=0,**g)
    return m
def latency(q):
    w,h=.080,.086; m=Fig('latency',HIPY=1.04,HIPX=.085,THIGH=.49,SHIN=.47,WAIST=.13,NECK=.50,HEAD=.125,SHX=.165,SHY=.43,UPPER=.27,FORE=.26,SCALE=1.10,WB0=.3,WB1=.95,CHEAD=3,CY=.70,CZ=-.09,CLEN=.27,FACEW=w,FACEH=h,FACEC=.028); m.q=q*.70
    WH=hx(0xf2f6ff);BL=hx(0x9fc8f0);DK=hx(0x2a3660);CY=hx(0x38ecff);PK=hx(0xff4fa6);HA=hx(0xbfeaff); Y=m.HIPY
    m.torso([(Y-.09,.085,.080),(Y-.03,.125,.105,-.004),(Y+.03,.118,.098,-.004),(Y+.11,.080,.068),(Y+.17,.076,.064),(Y+.25,.105,.084,.010),(Y+.32,.120,.100,.018),(Y+.40,.115,.082,.004),(Y+.44,.080,.056,-.004),(Y+.47,.040,.040,-.004),(Y+.54,.034,.035)],DK,seg=18,mat=RUBBER)
    # porcelain shell: bust, waist, collar
    m.plate(lambda u,v:V((.112+.022*math.sin(v*3.0))*math.sin(math.radians(-82+164*u)),Y+.225+.165*v-.03*abs(2*u-1)**2,(.094+.032*math.sin(v*2.8))*math.cos(math.radians(-82+164*u))+.012),12,6,.012,WH,mat=GLOSS,bone=2); m.plate(lambda u,v:V(.128*math.sin(math.radians(110+140*u)),Y+.22+.20*v,.098*math.cos(math.radians(110+140*u))-.002),9,4,.012,WH,mat=GLOSS,bone=2)
    line(m,[V(0,Y+.24,.119),V(0,Y+.30,.140),V(0,Y+.375,.128)],.0045,CY,bone=2); m.lathe([(.045,0),(.062,.05),(.082,.090),(.076,.092),(.055,.05),(.040,0)],BL,seg=18,c=(0,Y+.45,-.004),mat=GLOSS,bone=2); m.extrude([(-.018,0),(0,.020),(.018,0),(0,-.034)],.008,PK,O=(0,Y+.405,.103),mat=EMIT,ao=0,bone=2)
    a=[line(m,[V(.082,Y+.12,.03),V(.079,Y+.17,.03),V(.098,Y+.23,.04)],.004,CY,bone=1)]; m.mirror(a)
    # skirt: seven petals that open around the hips
    for i in range(7):
        c=math.radians(180/7+i*360/7); f=lambda u,v,c=c:(lambda a,r:V(r*math.sin(a),Y+.03-.36*v+.035*math.cos((u-.5)*math.pi)*(-v),r*.92*math.cos(a)))(c+(u-.5)*(.80-.34*v),.120+.155*v**.8); si=math.sin(c)
        wt=(lambda P,b=14 if si>0 else 17:(0,b,.45*ss(Y-.02,Y-.30,P[1]))) ; m.plate(f,5,6,.010,grad(WH,BL,lambda P:(Y-P[1])/.36),mat=GLOSS,w=wt); line(m,[f(u,.985)+V(0,-.004,0) for u in(.03,.25,.5,.75,.97)],.0045,CY,w=wt)
    m.loft([(V(0,Y+.02,-.003),.128,.108),(V(0,Y+.055,-.003),.118,.098)],PK,seg=18,cap=(0,0),mat=GLOSS,bone=0)
    L=[m.leg([(0,.072,.078),(.2,.072,.078),(.55,.060,.066,.004),(.9,.044,.050,.004),(1.05,.042,.048),(1.35,.043,.054,-.010),(1.7,.030,.036,-.004),(2,.024,.027)],DK,seg=12,mat=RUBBER,group=3)]; X=m.HIPX; ky=m.kneeY
    L.append(m.plate(lambda u,v:V(X+(.046+.012*math.sin(v*2.8))*math.sin(math.radians(-100+200*u)),ky-.40+.42*v,(.052+.016*math.sin(v*2.6))*math.cos(math.radians(-100+200*u))-.004),7,7,.010,WH,mat=GLOSS,bone=15,group=3)); L.append(m.plate(lambda u,v:V(X+(.058+.012*v)*math.sin(math.radians(-80+160*u)),ky+.06+.17*v,(.064+.010*v)*math.cos(math.radians(-80+160*u))+.003),6,3,.010,WH,mat=GLOSS,bone=14,group=3)); L.append(line(m,[V(X,ky-.02,.062),V(X,ky-.18,.066),V(X,ky-.36,.052)],.004,CY,bone=15,group=3))
    ay=m.ankY; L.append(m.loft([(V(X,ay+.03,-.01),.026,.030),(V(X,ay-.015,.012),.027,.036),(V(X,.045,.065),.027,.026),(V(X,.018,.125),.022,.014),(V(X,.012,.165),.008,.007)],WH,seg=10,mat=GLOSS,bone=16,group=3)); L.append(m.extrude([(-.045,ay+.03),(-.018,ay+.0),(-.020,.03),(-.036,0),(-.043,.03)],.006,CY,O=(X,0,0),X=(0,0,1),mat=EMIT,ao=0,bone=16,group=3)); m.mirror(L,LR)
    S=m.SHX; A=[m.arm([(-.08,.036,.038),(.15,.038,.040),(.6,.031,.034),(1,.026,.029),(1.3,.028,.031),(2,.019,.022)],DK,seg=10,mat=RUBBER,group=1),m.ball((S+.004,m.shY+.004,0),(.048,.050,.050),WH,seg=14,rings=9,mat=GLOSS,bone=4,group=1),m.loft([(V(S,m.shY-.075,0),.040,.043),(V(S,m.shY-.21,0),.034,.037)],WH,seg=12,cap=(0,0),mat=GLOSS,bone=5,group=1),m.loft([(V(S,m.elY-.02,0),.034,.038),(V(S,m.elY-.10,0),.040,.043),(V(S,m.elY-.235,0),.030,.032),(V(S,m.elY-.25,0),.044,.046)],WH,seg=12,cap=(0,0),mat=GLOSS,bone=6,group=1),m.ring((S,m.elY-.252,0),.043,.005,CY,seg=16,seg2=4,mat=EMIT,ao=0,bone=6,group=1)]
    n=len(m.sh); m.fist(DK,.82); A+=m.sh[n:]
    y=m.wrY-.03; g=dict(bone=8,group=1); A.append(m.loft([(V(S,y+.09,0),.012,.014),(V(S,y-.09,0),.012,.014)],WH,seg=8,mat=GLOSS,**g)); A.append(m.lathe([(0,-.012),(.026,-.012),(.030,0),(.022,.012),(0,.012)],PK,seg=12,c=(S,y-.10,0),mat=METAL,**g)); n=len(m.sh); blade(m,8,y-.12,.74,.046,.006,hx(0xe4f6ff),CY,X=S,curve=-.06,tip=.22); A+=m.sh[n:]; m.mirror(A,LR)
    # head: smooth egg with a round display, ear fins, hair ribbons on the chain
    hy=m.hdY; k=dict(bone=3,group=4); m.J[JN.index('FACEY')]=hy; m.J[JN.index('FACEZ')]=.088; m.ball((0,hy,-.004),(.092,.122,.104),WH,seg=20,rings=14,mat=GLOSS,**k); m.ball((0,hy,.026),(.086,.098,.078),hx(0x0a0c1c),seg=18,rings=12,n=2.3,mat=GLASS,**k)
    a=[m.extrude([(0,-.03),(.03,-.01),(.05,.12),(.02,.055),(.0,.04)],.008,WH,bev=.005,O=(.094,hy+.01,-.02),X=(.35,0,-1),Y=(.25,1,0),mat=GLOSS,**k),cyl(m,(.094,hy-.005,-.004),(1,0,0),.028,.010,PK,seg=14,mat=EMIT,ao=0,**k)]; m.mirror(a)
    m.ball((0,hy+.040,-.024),(.099,.094,.098),HA,seg=18,rings=10,mat=HAIR,**k); hg=grad(HA,hx(0x4fa8ff),lambda P:(hy+.1-P[1])/.9)
    for x,ln in((-.070,.0),(-.030,.012),(.018,.0),(.060,.014)): m.tube([V(x*.5,hy+.115,.035),V(x*.95,hy+.105,.085),V(x*1.25,hy+.060+ln,.106),V(x*1.45,hy+.028+ln,.098)],[.022,.028,.022,.002],HA,seg=7,flat=.5,mat=HAIR,**k)
    cy=Y+m.CY; 
    def cw(P): t=(cy-P[1])/m.CLEN; i=min(max(int(t),0),2); return (20+i,21+i,ss(.35,1.0,t-i)) if t>.12 else (3,20,ss(-.1,.12,t))
    for x,z,W,l in((-.085,-.05,.040,2.9),(-.050,-.095,.046,3.35),(0,-.105,.048,3.6),(.050,-.095,.046,3.35),(.085,-.05,.040,2.9)): m.tube([V(x*.7,hy+.06,z*.7-.02),V(x*1.1,hy-.05,z-.03),V(x*1.25,cy-m.CLEN*1.2,z-.05),V(x*1.55,cy-m.CLEN*2.2,z-.05),V(x*1.75,cy-m.CLEN*l*.93,z-.03)],[W*.8,W,W*.92,W*.72,.002],hg,seg=8,flat=.34,smooth=2,mat=HAIR,w=cw,ao=.5)
    a=[m.tube([V(.090,hy+.05,.03),V(.108,hy-.05,.045),V(.104,hy-.19,.050),V(.112,hy-.30,.04)],[.018,.022,.018,.002],hg,seg=7,flat=.5,mat=HAIR,**k)]; m.mirror(a); return m
def dj(q):
    w,h=.098,.080; m=Fig('gutterline',HIPY=.93,HIPX=.115,THIGH=.43,SHIN=.41,WAIST=.14,NECK=.56,HEAD=.125,SHX=.245,SHY=.48,UPPER=.29,FORE=.27,SCALE=1.32,WB0=.35,WB1=1.25,CHEAD=0,CY=.16,CZ=-.16,CLEN=.22,FACEW=w,FACEH=h,FACEC=.034); m.q=q*.72
    YE=hx(0xffc628);DK=hx(0x1d1a2a);RE=hx(0xe8342c);CR=hx(0xf4e6c4);BR=hx(0x5c3a1c);GO=hx(0xffb63a);GL=hx(0xffe04a);TE=hx(0x2ad8b8);NV=hx(0x26304e); Y=m.HIPY
    m.torso([(Y-.06,.14,.115),(Y+.02,.155,.125),(Y+.14,.145,.115),(Y+.26,.175,.135),(Y+.38,.195,.140),(Y+.45,.15,.105),(Y+.50,.070,.066),(Y+.56,.058,.058)],DK,seg=18,mat=CLOTH)
    # haori: open coat with wide sleeves, wave hem
    hem=lambda P,N:(CR if (P[1]-Y+.02)*9+.35*math.sin(math.atan2(P[0],P[2])*9)<.55 else YE*(.85+.2*ss(Y,Y+.5,P[1])))
    def cf(u,v,o=0): a=math.radians(-232+284*u); y=Y-.10+.58*v; rx=np.interp(v,[0,.35,.75,.93,1],[.225,.185,.232,.205,.125]); rz=np.interp(v,[0,.35,.75,.93,1],[.200,.150,.168,.135,.090]); return V((rx+o)*math.cos(a),y,(rz+o)*math.sin(a))
    wt=lambda P:(0,1,ss(Y-.02,Y+.12,P[1])) if P[1]<Y+.12 else (1,2,ss(Y+.12,Y+.28,P[1])); m.sharp(m.plate(cf,24,10,.018,hem,mat=CLOTH,w=wt,crease=50))
    for u in(0,1): m.tube([cf(u,v,.005) for v in np.linspace(0,1,7)],.017,DK,seg=6,mat=CLOTH,w=wt)
    m.loft([(V(0,Y+.02,0),.168,.142),(V(0,Y+.075,0),.166,.138)],RE,seg=18,cap=(0,0),mat=CLOTH,w=lambda P:.5,bone=0,bone2=1); a=[m.tube([V(.0,Y+.05,.142),V(.05,Y+.08,.165),V(.075,Y+.05,.150),V(.03,Y+.035,.150)],[.014,.022,.018,.010],RE,seg=7,flat=.6,mat=CLOTH,bone=0)]; m.mirror(a)
    # turntable on the chest
    R=rotx(-math.pi/2).T; m.lathe([(0,-.014),(.098,-.014),(.104,0),(.098,.012),(0,.012)],DK,seg=26,c=(0,Y+.33,.158),R=R,mat=GLOSS,bone=2)
    for r in(.084,.066,.050): m.ring((0,Y+.33,.171),r,.0028,hx(0x55506a),seg=24,seg2=4,R=rotx(math.pi/2),mat=GLOSS,bone=2)
    cyl(m,(0,Y+.33,.172),(0,0,1),.034,.006,GL,seg=18,mat=EMIT,ao=0,bone=2); m.tube([V(.105,Y+.42,.165),V(.09,Y+.37,.190),V(.045,Y+.325,.186)],.006,CR,seg=6,mat=METAL,bone=2)
    # speaker towers on the back
    a=[]; bx=dict(bone=2)
    a.append(m.rbox((.225,Y+.52,-.225),(.125,.205,.105),DK,r=.035,mid=2,R=rotz(-.16)@roty(-.25),mat=GLOSS,**bx)); Rr=rotz(-.16)@roty(-.25)
    for yy,r in((.075,.088),(-.105,.058)):
        for sg in(1,-1):
            c=V(.225,Y+.52,-.225)+Rr@V(0,yy,sg*.105); Q=Rr@(rotx(-math.pi/2).T if sg>0 else rotx(math.pi/2).T); a.append(m.lathe([(r*.98,0),(r*1.05,.012),(r,.020),(r*.86,.012),(r*.40,-.026),(0,-.026)],hx(0x3a3650),seg=20,c=c,R=Q,mat=METAL,**bx)); a.append(m.ball(c+Rr@V(0,0,sg*-.012),(r*.36,r*.36,r*.30),GL,seg=12,rings=8,mat=EMIT,ao=0,**bx)); a.append(m.ring(c+Rr@V(0,0,sg*.016),r*.98,.006,TE if yy<0 else YE,seg=20,seg2=4,R=Q,mat=EMIT,ao=0,**bx))
    m.mirror(a)
    # hakama
    L=[]; X=m.HIPX; 
    pl=lambda P,N:NV*(.72+.42*(math.sin(math.atan2(P[0]-X,P[2])*7)>0)); L.append(m.leg([(-.05,.115,.120),(.3,.130,.135),(.8,.135,.145),(1.2,.142,.155),(1.62,.150,.168),(1.72,.146,.164)],pl,seg=20,cap=(1,0),mat=CLOTH,group=3)); L.append(m.leg([(1.3,.055,.06),(2,.042,.046)],DK,seg=10,mat=CLOTH,group=3)); ay=m.ankY; L.append(m.loft([(V(X,ay+.02,-.02),.045,.052),(V(X,.055,.03),.048,.046),(V(X,.050,.12),.040,.026)],CR,seg=10,mat=CLOTH,bone=16,group=3)); L.append(m.rbox((X,.030,.035),(.055,.010,.135),BR,r=.008,mat=CLOTH,bone=16,group=3))
    for z in(-.04,.085): L.append(m.rbox((X,.012,z),(.05,.014,.014),BR,r=.005,mat=CLOTH,bone=16,group=3))
    L.append(m.tube([V(X-.03,.065,.02),V(X,.085,.09),V(X+.03,.065,.02)],.008,RE,seg=5,mat=CLOTH,bone=16,group=3)); m.mirror(L,LR)
    S=m.SHX; sl=lambda P,N:(CR if P[1]<m.elY-.095 else YE*(.88+.15*ss(m.elY,m.shY,P[1]))); A=[m.arm([(0,.05,.05),(1,.046,.048),(1.4,.046,.050),(2,.034,.038)],DK,seg=10,mat=CLOTH,group=1),m.arm([(-.14,.075,.085),(.1,.090,.095),(.6,.088,.100),(1.0,.090,.130,-.02),(1.35,.092,.165,-.045),(1.50,.090,.172,-.05)],sl,seg=16,cap=(1,0),mat=CLOTH,group=1)]; m.sharp(A[-1])
    A.append(m.loft([(V(S,m.elY-.17,0),.045,.049),(V(S,m.wrY+.03,0),.037,.041)],GO,seg=12,cap=(0,0),mat=METAL,bone=6,group=1)); n=len(m.sh); m.fist(DK,1.15); A+=m.sh[n:]; m.mirror(A,LR)
    # head: screen under a huge straw hat, headphones
    y=m.hdY; k=dict(bone=3,group=4); m.J[JN.index('FACEY')]=y; m.J[JN.index('FACEZ')]=.125; screen(m,DK,hx(0x0e0c16),y,.125,w,h,.20,r=.045); st=lambda P,N:CR*(.80+.16*(math.sin(math.atan2(P[0],P[2])*26)>0))*(.75+.25*min(1,np.hypot(P[0],P[2])/.2))
    m.lathe([(0,.215),(.055,.198),(.20,.112),(.345,.030),(.352,.018),(.342,.014),(.20,.088),(.10,.130),(0,.150)][::-1],st,seg=30,c=(0,y+.045,-.01),mat=CLOTH,crease=50,**k); m.ring((0,y+.066,-.01),.346,.008,GL,seg=30,seg2=5,mat=EMIT,ao=0,**k); m.ring((0,y+.158,-.01),.158,.010,RE,seg=24,seg2=5,flat=1.6,mat=CLOTH,**k)
    a=[cyl(m,(.142,y+.0,.02),(1,0,0),.062,.028,RE,seg=18,mat=GLOSS,**k),cyl(m,(.172,y+.0,.02),(1,0,0),.036,.006,GL,seg=16,mat=EMIT,ao=0,**k)]; m.mirror(a); m.tube([V(-.145,y+.03,.02),V(-.11,y+.125,.0),V(0,y+.15,-.01),V(.11,y+.125,.0),V(.145,y+.03,.02)],.014,DK,seg=7,mat=RUBBER,**k)
    cy,cz=Y+m.CY,m.CZ
    def cw(P): t=(cy-P[1])/m.CLEN; i=min(max(int(t),0),2); return (20+i,21+i,ss(.35,1.0,t-i)) if t>.1 else (0,20,ss(-.1,.1,t))
    for x in(-.10,.10): m.plate(lambda u,v,x=x:V(x*(1+.5*v)+(u-.5)*(.17+.06*v),cy-m.CLEN*3.2*v,cz-.03*v-.02*math.cos((u-.5)*math.pi)),4,9,.012,lambda P,N:(CR if (cy-m.CLEN*3.2+.09+.02*math.sin(P[0]*60))>P[1] else YE*.9),mat=CLOTH,w=cw,ao=.6)
    X=S; g=dict(bone=8,group=1); yy=m.wrY-.05; m.loft([(V(X,yy+.17,0),.017,.021),(V(X,yy-.14,0),.017,.021)],RE,seg=10,mat=CLOTH,**g)
    for i in range(7): m.rbox((X,yy+.14-.042*i,0),(.019,.007,.015),GO,r=.004,R=rotx(.6*(-1)**i),mat=METAL,**g)
    m.lathe([(0,-.008),(.050,-.008),(.056,0),(.050,.008),(0,.008)],GO,seg=8,c=(X,yy-.15,0),mat=METAL,**g); blade(m,8,yy-.17,1.10,.054,.009,hx(0xf6ecd0),GL,X=X,curve=.09); return m
def ceo(q):
    w,h=.105,.088; m=Fig('ceo',HIPY=1.00,HIPX=.105,THIGH=.47,SHIN=.45,WAIST=.15,NECK=.60,HEAD=.13,SHX=.245,SHY=.525,UPPER=.30,FORE=.28,SCALE=1.32,WB0=.4,WB1=1.2,CHEAD=2,CY=.52,CZ=-.15,CLEN=.33,FACEW=w,FACEH=h,FACEC=.034); m.q=q*.74
    PU=hx(0x4c30a8);PD=hx(0x32206e);VI=hx(0xa050ff);WH=hx(0xf4f2ff);GO=hx(0xffc83c);DK=hx(0x15101f);MG=hx(0xff38c8);CY=hx(0x48e8ff); Y=m.HIPY; pin=lambda P,N:PU*(1.35 if abs(math.sin((P[0]+.3*P[2])*95))>.985 else 1.0)
    m.torso([(Y-.08,.12,.105),(Y+.02,.150,.120),(Y+.12,.138,.108),(Y+.24,.165,.122),(Y+.36,.200,.128),(Y+.47,.215,.112),(Y+.535,.150,.085),(Y+.565,.070,.066),(Y+.62,.055,.055)],pin,seg=20,mat=CLOTH)
    # shirt, tie, lapels, coat front
    Q=lambda L:[(x,Y+y) for x,y in L]; m.decal(Q([(0,.19),(.030,.30),(.056,.42),(.060,.555),(-.060,.555),(-.056,.42),(-.030,.30)]),.004,.006,WH,mat=CLOTH,bone=2); m.decal(Q([(-.016,.535),(.016,.535),(.030,.29),(0,.215),(-.030,.29)]),.013,.007,MG,bev=.003,mat=GLOSS,bone=2); m.decal(Q([(-.004,.50),(.004,.50),(.006,.29),(0,.26),(-.006,.29)]),.021,.003,hx(0xffc0f0),mat=EMIT,ao=0,bone=2); m.rbox((0,Y+.545,m.front(0,Y+.545)+.014),(.022,.018,.014),MG,r=.009,mat=GLOSS,bone=2)
    a=[m.decal(Q([(.004,.15),(.034,.30),(.058,.42),(.062,.555),(.085,.565),(.135,.485),(.100,.462),(.125,.425),(.060,.28)]),.012,.009,VI*.70,bev=.005,mat=GLOSS,bone=2)]; a.append(m.plate(lambda u,v:V(.158+.045*math.sin(math.radians(-60+120*u))*0+(.150+.06*(1-v))*math.cos(math.radians(-88+176*u))-.150+.0,Y+.05-.27*(1-v),(.128+.05*(1-v))*math.sin(math.radians(-88+176*u))),8,4,.014,PD*1.15,mat=CLOTH,w=lambda P:(0,14,.5*ss(Y-.02,Y-.25,P[1])))); m.mirror(a,LR)
    for i in range(2): cyl(m,(0,Y+.135-.055*i,m.front(0,Y+.135-.055*i)+.004),(0,0,1),.011,.006,GO,seg=10,mat=METAL,bone=1)
    a=[m.rbox((-.120,Y+.40,m.front(.12,Y+.40)+.006),(.026,.008,.006),CY,r=.004,mat=EMIT,ao=0,bone=2)]
    L=[m.leg([(0,.082,.090),(.3,.080,.088),(.85,.064,.070),(1.1,.060,.066),(1.6,.056,.064),(1.93,.060,.070)],PD,seg=14,mat=CLOTH,group=3)]; X=m.HIPX; n=len(m.sh); m.shoe(DK,hx(0x3a2a20),l=.30,w=.046,h=.080,mat=GLOSS); L+=m.sh[n:]; L.append(line(m,[V(X-.045,.034,-.05),V(X-.045,.034,.08),V(X,.030,.215),V(X+.050,.034,.08),V(X+.045,.034,-.05)],.004,VI,bone=16,group=3)); m.mirror(L,LR)
    S=m.SHX; A=[m.arm([(-.13,.066,.072),(.05,.076,.080),(.5,.064,.068),(1,.054,.058),(1.4,.052,.056),(1.80,.046,.050)],pin,seg=14,mat=CLOTH,group=1),m.loft([(V(S,m.wrY+.055,0),.050,.053),(V(S,m.wrY+.005,0),.048,.051)],WH,seg=14,cap=(0,0),mat=CLOTH,bone=6,group=1),cyl(m,(S+.050,m.wrY+.03,0),(1,0,0),.012,.006,GO,seg=8,mat=METAL,bone=6,group=1)]
    # sharp golden epaulettes with coin cannons
    A.append(m.plate(lambda u,v:V(S-.05+.19*u,m.shY+.085-.085*u*u+.03*u,(-.105+.21*v)*(1-.30*u)),6,4,.026,GO,mat=METAL,bone=4,group=1)); 
    for z in(-.05,0,.05): A.append(m.tube([V(S+.10,m.shY+.045,z),V(S+.155,m.shY-.02,z*1.1),V(S+.160,m.shY-.075,z*1.1)],[.012,.010,.004],GO,seg=5,mat=METAL,bone=4,group=1))
    n=len(m.sh); m.fist(WH,1.10,mat=CLOTH); A+=m.sh[n:]; m.mirror(A,LR)
    a=[]
    for gid,sg in((5,1),(6,-1)):
        c=V(sg*.215,Y+.70,-.10); g=dict(bone=2,group=gid); m.lathe([(0,-.17),(.050,-.17),(.062,-.13),(.062,.10),(.074,.115),(.074,.15),(.056,.16),(.044,.12),(0,.12)],PD,seg=18,c=c,R=rotx(math.pi/2-.10).T@np.diag([1,1,1]),mat=GLOSS,**g); m.ring(c+V(0,.012,.150),.064,.008,VI,seg=18,seg2=5,R=rotx(math.pi/2-.10),mat=EMIT,ao=0,**g); m.ring(c+V(0,0,.0),.064,.007,GO,seg=18,seg2=5,R=rotx(math.pi/2-.10),mat=METAL,**g); m.tube([c+V(0,-.05,-.04),c+V(-sg*.03,-.14,-.05),V(sg*.12,Y+.48,-.09)],[.022,.020,.026],DK,seg=8,mat=METAL,**g)
    # head: thin monitor on a collar, floating crown
    y=m.hdY; k=dict(bone=3,group=4); m.J[JN.index('FACEY')]=y; m.J[JN.index('FACEZ')]=.105; screen(m,DK,hx(0x0c0814),y,.105,w,h,.13,r=.040); m.ring((0,y,.098),1,.001,DK,seg=8,seg2=3,**k) if False else None
    for s1,s2 in(((-w-.026,-h-.026),(w+.026,-h-.026)),((-w-.026,h+.026),(w+.026,h+.026))): line(m,[V(s1[0]*.92,y+s1[1],.092),V(s2[0]*.92,y+s2[1],.092)],.0045,VI,**k)
    m.plate(lambda u,v:V((.098+.030*v)*math.sin(math.radians(40+280*u)),Y+.545+.095*v,(.090+.030*v)*math.cos(math.radians(40+280*u))-.004),14,3,.014,PD*1.2,mat=CLOTH,bone=2)
    cy=y+h+.095; m.lathe([(.088,0),(.094,.012),(.094,.034),(.086,.040),(.080,.030),(.080,.006)],GO,seg=24,c=(0,cy,-.03),mat=METAL,crease=30,**k)
    for i in range(6): a0=2*math.pi*i/6; d=V(math.sin(a0),0,math.cos(a0)); m.tube([V(0,cy+.03,-.03)+d*.086,V(0,cy+.075,-.03)+d*.092,V(0,cy+.118,-.03)+d*.106],[.020,.013,.002],GO,seg=6,mat=METAL,**k); m.ball(V(0,cy+.122,-.03)+d*.107,.011,MG,seg=8,rings=6,mat=EMIT,ao=0,**k); m.ball(V(0,cy+.022,-.03)+d*.094,(.010,.010,.010),VI,seg=8,rings=6,mat=EMIT,ao=0,**k)
    # cape
    c0,cz=Y+m.CY,m.CZ
    def cw(P): t=(c0-P[1])/m.CLEN; i=min(max(int(t),0),2); return (20+i,21+i,ss(.35,1.0,t-i)) if t>.15 else (2,20,ss(-.02,.15,t))
    f=lambda u,v:V((u-.5)*(.40+.34*v),c0+.02-m.CLEN*3.0*v-.03*math.cos((u-.5)*math.pi*4)*v,cz+.05*(1-v)**4+.11*(2*u-1)**2*(1-.3*v)-.05*v+.018*math.cos((u-.5)*22)*v); m.plate(f,14,10,.012,lambda P,N:PD if N[2]<0 else VI*.75,mat=CLOTH,w=cw,ao=.6); m.tube([f(u,.995) for u in np.linspace(0,1,13)],.007,VI,seg=5,mat=EMIT,ao=0,w=cw)
    a=[cyl(m,(.165,Y+.515,.045),(.3,.5,1),.030,.010,GO,seg=14,mat=METAL,bone=2)]; m.mirror(a)
    X=S; g=dict(bone=8,group=1); yy=m.wrY-.04; m.loft([(V(X,yy+.12,0),.017,.017),(V(X,yy-1.05,0),.014,.014)],DK,seg=10,mat=GLOSS,**g); m.ball((X,yy+.165,0),(.048,.048,.048),VI,seg=14,rings=10,mat=GLASS,**g); m.ball((X,yy+.165,0),(.030,.030,.030),MG,seg=10,rings=8,mat=EMIT,ao=0,**g)
    for i in range(5): a0=2*math.pi*i/5; d=V(math.cos(a0),0,math.sin(a0)); m.tube([V(X,yy+.10,0)+d*.014,V(X,yy+.135,0)+d*.050,V(X,yy+.19,0)+d*.040],[.008,.008,.002],GO,seg=5,mat=METAL,**g)
    m.lathe([(.020,-.02),(.026,0),(.020,.02)],GO,seg=12,c=(X,yy-.08,0),mat=METAL,**g); m.lathe([(0,-1.20),(.020,-1.05),(.026,-1.0),(.018,-.95),(0,-.95)],GO,seg=10,c=(X,yy,0),mat=METAL,**g); blade(m,8,yy-.98,.30,.05,.008,hx(0xf0e6ff),VI,X=X,curve=0); return m
def algo(q):
    m=Fig('algorithm',HIPY=1.02,HIPX=.115,THIGH=.48,SHIN=.46,WAIST=.16,NECK=.62,HEAD=.12,SHX=.27,SHY=.54,UPPER=.33,FORE=.32,SCALE=1.55,WB0=.15,WB1=.62,CHEAD=0,CY=.10,CZ=-.13,CLEN=.30); m.q=q*.72
    BK=hx(0x2c1828);BL=hx(0x561c30);RE=hx(0xff2850);RD=hx(0x9c1030);GO=hx(0xffd24a);BO=hx(0xd8c8d0);ME=hx(0x6a5668); Y=m.HIPY
    m.torso([(Y-.08,.10,.095),(Y+.0,.135,.110),(Y+.08,.095,.080),(Y+.16,.070,.062),(Y+.26,.095,.080),(Y+.40,.155,.110),(Y+.50,.170,.105),(Y+.56,.100,.075),(Y+.60,.055,.055),(Y+.66,.045,.045)],BK,seg=18,mat=RUBBER)
    # ribs around a burning core
    m.ball((0,Y+.375,.075),(.068,.080,.055),RE,seg=16,rings=10,mat=EMIT,ao=0,bone=2); a=[]
    for i in range(4): yy=Y+.27+.068*i; r=.135+.022*i; a.append(m.tube([V(.010,yy-.030,-.105),V(r*.95,yy-.005,-.05),V(r*1.03,yy+.01,.045),V(r*.62,yy+.004,.135),V(.028,yy-.016,.160)],[.017,.019,.018,.014,.004],BL if i%2 else RD,seg=7,flat=.75,mat=GLOSS,bone=2))
    a.append(m.plate(lambda u,v:V(.035+.175*u,Y+.545-.03*u-.075*v,.135-.10*u*u-.01*v),5,2,.022,BL,mat=GLOSS,bone=2)); a.append(m.extrude([(.0,-.02),(.16,.10),(.27,.26),(.13,.15),(.02,.07)],.012,RD,bev=.010,O=(.075,Y+.56,-.09),X=(1,.1,-.35),Y=(0,1,-.15),mat=GLOSS,bone=2)); m.mirror(a)
    for i in range(6): m.ball((0,Y+.08+.075*i,-.088-.018*math.sin(i*.6)),(.026,.026,.036),BO if i%2 else ME,seg=8,rings=6,n=2.6,mat=METAL,w=lambda P:(1,2,ss(Y+.12,Y+.30,P[1])))
    # shoulders: stacked blades
    S=m.SHX; A=[m.arm([(-.06,.050,.052),(.3,.046,.050),(1,.034,.038),(1.25,.040,.046),(2,.026,.030)],BK,seg=12,mat=RUBBER,group=1)]
    for i in range(3): A.append(m.plate(lambda u,v,i=i:V(S-.03+(.13+.055*i)*math.sin(math.radians(20+75*v)),m.shY+.02-.055*i+(.115+.02*i)*math.cos(math.radians(20+75*v)),(-.5+u)*(.24-.05*v)),5,5,.020,(RD,BL,BK*1.4)[i],mat=GLOSS,bone=4,group=1)); A.append(m.tube([V(S+.085+.055*i,m.shY+.10-.060*i,-.02),V(S+.16+.065*i,m.shY+.19-.085*i,-.05),V(S+.20+.075*i,m.shY+.33-.13*i,-.09)],[.026,.018,.001],BO,seg=7,mat=METAL,bone=4,group=1))
    A.append(m.loft([(V(S,m.elY+.01,0),.048,.054),(V(S,m.elY-.09,.0),.056,.066),(V(S,m.wrY+.04,0),.036,.042)],BL,seg=12,mat=GLOSS,bone=6,group=1)); A.append(m.extrude([(-.04,.05),(-.17,.17),(-.09,-.02),(-.15,.0),(-.07,-.12),(-.03,-.20)],.010,RD,bev=.008,O=(S,m.elY-.05,-.01),X=(0,0,1),mat=GLOSS,bone=6,group=1)); A.append(line(m,[V(S+.052,m.elY-.03,.012),V(S+.058,m.elY-.10,.014),V(S+.036,m.wrY+.05,.010)],.007,RE,bone=6,group=1))
    A.append(m.rbox(m.H+V(0,-.03,0),(.032,.046,.046),BK,r=.022,mat=RUBBER,bone=7,group=1))
    for i in range(4): z=.040-.027*i; c=m.H+V(.004,-.065,z); A.append(m.tube([c,c+V(.022,-.075,.006+z*.3),c+V(.006,-.17,z*.5),c+V(-.055,-.40-.05*(i in(1,2)),z*.6)],[.015,.014,.013,.001],lambda P,N:RE if P[1]<m.wrY-.20 else ME,seg=6,mat=METAL,bone=8,group=1)); A.append(line(m,[c+V(.010,-.16,z*.5+.002),c+V(-.03,-.30,z*.55),c+V(-.055,-.405-.05*(i in(1,2)),z*.6)],.005,RE,bone=8,group=1))
    m.mirror(A,LR)
    for gid,sg in((5,1),(6,-1)):
        g=dict(bone=2,group=gid); c=V(sg*.30,Y+.80,-.20); m.lathe([(0,-.10),(.055,-.10),(.075,-.06),(.075,.06),(.060,.10),(.045,.07),(0,.07)],BK,seg=16,c=c,R=rotx(math.pi/2).T,mat=GLOSS,**g); m.ball(c+V(0,0,.070),(.044,.044,.030),RE,seg=12,rings=8,mat=EMIT,ao=0,**g); m.ring(c+V(0,0,.09),.066,.009,GO,seg=16,seg2=5,R=rotx(math.pi/2),mat=METAL,**g); m.tube([c+V(0,-.05,-.03),c+V(-sg*.05,-.18,-.02),V(sg*.10,Y+.48,-.10)],[.022,.018,.024],ME,seg=7,mat=METAL,**g)
    L=[m.leg([(0,.080,.086),(.4,.070,.078),(.9,.048,.054),(1.1,.044,.050),(1.4,.048,.058,-.010),(2,.030,.034)],BK,seg=12,mat=RUBBER,group=3)]; X=m.HIPX; ky=m.kneeY
    L.append(m.plate(lambda u,v:V(X+.092*math.sin(math.radians(-85+170*u)),ky+.08+.30*v,.096*math.cos(math.radians(-85+170*u))),6,5,.018,BL,mat=GLOSS,bone=14,group=3)); L.append(m.extrude([(.03,-.40),(.075,-.05),(.15,.13),(.06,.10),(.02,.03),(.0,-.30)],.034,RD,bev=.022,O=(X,ky,.012),X=(0,0,1),mat=GLOSS,bone=15,group=3)); L.append(line(m,[V(X+.038,ky-.05,.05),V(X+.036,ky-.20,.045),V(X+.025,ky-.36,.035)],.006,RE,bone=15,group=3))
    ay=m.ankY; L.append(m.loft([(V(X,ay+.02,-.03),.036,.044),(V(X,.045,.04),.044,.036),(V(X,.030,.13),.036,.022),(V(X,.015,.215),.006,.006)],BL,seg=10,mat=GLOSS,bone=16,group=3)); L.append(m.tube([V(X,ay+.0,-.05),V(X,.05,-.10),V(X,.005,-.15)],[.022,.016,.001],BO,seg=6,mat=METAL,bone=16,group=3)); m.mirror(L,LR)
    # torn robe on the chain, front cloth
    c0,cz=Y+m.CY,m.CZ
    def cw(P): t=(c0-P[1])/m.CLEN; i=min(max(int(t),0),2); return (20+i,21+i,ss(.35,1.0,t-i)) if t>.1 else (0,20,ss(-.1,.1,t))
    for x,l,wd in((-.15,2.5,.12),(-.055,3.2,.13),(.055,2.9,.13),(.15,2.6,.12)): 
        f=lambda u,v,x=x,l=l,wd=wd:V(x*(1+.7*v)+(u-.5)*wd*(1-v**3*.93),c0-m.CLEN*l*v,cz+.10*(x/.15)**2-.06*v+.02*math.cos((u-.5)*math.pi)); m.plate(f,4,9,.012,grad(BL,RD,lambda P:(c0-P[1])/(m.CLEN*3)),mat=CLOTH,w=cw,ao=.6); line(m,[f(.5,v)+V(0,0,-.012) for v in np.linspace(.35,.97,6)],.006,RE,w=cw)
    m.plate(lambda u,v:V((u-.5)*.15*(1-.5*v),Y+.0-.42*v,.118+.015*math.cos((u-.5)*3)),4,6,.012,RD,mat=CLOTH,w=lambda P:(0,14 if P[0]>0 else 17,.35*ss(Y-.05,Y-.35,P[1]))); m.loft([(V(0,Y-.01,0),.142,.120),(V(0,Y+.045,0),.128,.108)],GO,seg=18,cap=(0,0),mat=METAL,bone=0)
    # head: hooded skull with one enormous eye
    y=m.hdY; k=dict(bone=3,group=4); m.ball((0,y+.01,-.01),(.105,.128,.118),BK,seg=18,rings=12,f=lambda p:V(p[0]*(1-.35*max(0,-p[1]/.128)),p[1],p[2]),mat=GLOSS,**k); m.lathe([(.062,-.02),(.086,-.015),(.092,.010),(.078,.030),(.066,.022)],ME,seg=22,c=(0,y+.012,.098),R=rotx(-math.pi/2).T,mat=METAL,**k); m.ball((0,y+.012,.092),(.070,.070,.050),lambda P,N:(lambda r:hx(0x140008) if r<.020 else GO if r<.030 else RE if r<.050 else hx(0xffe8ea))(math.hypot(P[0],P[1]-y-.012)),seg=24,rings=16,mat=GLOSS,ao=0,keep=1,**{a:b for a,b in k.items()}) if False else None
    e=m.ball((0,y+.012,.096),(.074,.050,.074),lambda P,N:(lambda r:hx(0x1a0008) if r<.020 else GO if r<.034 else RE if r<.056 else hx(0xffe4e8))(math.hypot(P[0],P[1]-y-.012)),seg=30,rings=20,R=rotx(math.pi/2),mat=EMIT,ao=0,**k); e['keep']=1; e['sharp']=1
    a=[m.plate(lambda u,v:V(.012+.115*u,y+.085-.055*u+.05*v,.110-.065*u*u-.05*v),5,3,.018,RD,mat=GLOSS,**k)]
    for i,(x,yy,z,dx,dy,dz) in enumerate(((.05,.11,.02,.06,.24,-.10),(.085,.07,-.01,.16,.17,-.12),(.095,.02,-.03,.20,.05,-.13))): a.append(m.tube([V(x,y+yy,z),V(x+dx*.55,y+yy+dy*.35,z+dz*.5),V(x+dx,y+yy+dy,z+dz)],[.024,.018,.001],BO if i!=1 else RD,seg=7,mat=METAL,**k))
    a.append(m.tube([V(.03,y-.085,.085),V(.05,y-.12,.075),V(.035,y-.175,.085)],[.013,.011,.001],BO,seg=6,mat=METAL,**k)); m.mirror(a)
    # halo
    m.ring((0,Y+.86,-.24),.42,.012,GO,seg=40,seg2=6,R=rotx(math.pi/2),mat=EMIT,ao=0,bone=2); 
    for i in range(12): a0=2*math.pi*i/12+.13; d=V(math.sin(a0),math.cos(a0),0); m.tube([V(0,Y+.86,-.24)+d*.43,V(0,Y+.86,-.24)+d*(.52 if i%2 else .60)],[.020,.001],RD if i%2 else GO,seg=5,smooth=0,mat=METAL,bone=2)
    return m
def npc(q):
    w,h=.118,.088; m=Fig('npc',HIPY=.50,HIPX=.095,THIGH=.22,SHIN=.20,WAIST=.10,NECK=.355,HEAD=.150,SHX=.205,SHY=.31,UPPER=.20,FORE=.19,SCALE=1.22,WB0=.2,WB1=.72,FACEW=w,FACEH=h,FACEC=.034); m.q=q*.85
    WH=hx(0xe4e6f4);GR=hx(0x7c80a4);DK=hx(0x262838);RE=hx(0xff4468); Y=m.HIPY; m.ball((0,Y+.17,0),(.175,.215,.150),grad(GR,WH,lambda P:(P[1]-Y+.02)/.22),seg=18,rings=12,n=2.4,mat=GLOSS,w=lambda P:(0,2,ss(Y-.02,Y+.16,P[1]))); m.loft([(V(0,Y+.33,0),.055,.055),(V(0,Y+.42,0),.050,.050)],DK,seg=10,cap=(0,0),mat=RUBBER,bone=2); m.loft([(V(0,Y+.10,0),.182,.156,2.4),(V(0,Y+.135,0),.183,.157,2.4)],DK,seg=16,cap=(0,0),mat=RUBBER,bone=1); cyl(m,(0,Y+.24,.140),(0,0,1),.036,.012,DK,seg=12,mat=METAL,bone=2); cyl(m,(0,Y+.24,.150),(0,0,1),.022,.008,RE,seg=10,mat=EMIT,ao=0,bone=2)
    L=[m.leg([(0,.045,.045),(1,.036,.038),(2,.036,.038)],DK,seg=8,mat=RUBBER,group=3),m.ball((m.HIPX,.055,.03),(.070,.058,.105),WH,seg=12,rings=7,n=2.6,mat=GLOSS,bone=16,group=3),m.loft([(V(m.HIPX,m.kneeY-.02,0),.050,.052),(V(m.HIPX,m.kneeY-.14,0),.058,.060)],GR,seg=10,cap=(1,0),mat=GLOSS,bone=15,group=3)]; m.mirror(L,LR)
    S=m.SHX; A=[m.arm([(0,.036,.036),(2,.030,.030)],DK,seg=8,mat=RUBBER,group=1),m.ball((S,m.shY,0),(.062,.062,.062),WH,seg=12,rings=8,mat=GLOSS,bone=4,group=1),m.loft([(V(S,m.elY-.03,0),.042,.044),(V(S,m.wrY+.02,0),.050,.052)],WH,seg=10,mat=GLOSS,bone=6,group=1),m.ball(m.H+V(0,-.03,0),(.045,.048,.048),DK,seg=10,rings=7,mat=RUBBER,bone=7,group=1)]; m.mirror(A,LR)
    y=m.hdY; m.J[JN.index('FACEY')]=y; m.J[JN.index('FACEZ')]=.115; screen(m,WH,DK,y,.115,w,h,.20,r=.065); k=dict(bone=3,group=4); m.tube([V(0,y+.11,-.01),V(.01,y+.17,-.01),V(-.01,y+.22,-.015)],.007,DK,seg=5,mat=METAL,**k); m.ball((-.01,y+.235,-.015),.020,RE,seg=10,rings=7,mat=EMIT,ao=0,**k); a=[cyl(m,(w+.035,y,-.0),(1,0,0),.042,.014,GR,seg=12,mat=GLOSS,**k)]; m.mirror(a)
    X=S; g=dict(bone=8,group=1); yy=m.wrY-.03; m.tube([V(X,yy+.12,0),V(X,yy-.50,0),V(X,yy-.57,.02),V(X,yy-.60,.09)],.021,hx(0xa8acc0),seg=8,mat=METAL,**g); m.lathe([(.024,-.03),(.032,-.03),(.032,.03),(.024,.03)],hx(0x8a8ea6),seg=8,c=(X,yy-.36,0),mat=METAL,**g); return m
# ================================================================ cars
def wheel(m,x,z,r,w,bone,rim,glow,sp=5,lo=False):
    m.J=list(m.J)+[x,r,z]
    s=1 if x>0 else -1; R=rotz(-s*math.pi/2); c=(x,r,z); RB=hx(0x1c1b26); k=dict(bone=bone)
    m.lathe([(r*.66,-w*.5),(r*.90,-w*.5),(r*.985,-w*.36),(r,-w*.15),(r,w*.15),(r*.985,w*.36),(r*.90,w*.5),(r*.70,w*.5),(r*.66,w*.40)],RB,seg=22,c=c,R=R,mat=RUBBER,crease=50,**k)
    m.lathe([(0,w*.10),(r*.60,w*.10),(r*.62,w*.42),(r*.69,w*.47),(r*.70,w*.30)],hx(0x2a2a38),seg=22,c=c,R=R,mat=METAL,**k)
    m.ring(np.array(c)+V(s*w*.47,0,0),r*.675,r*.020,glow,seg=22,seg2=4,R=R,mat=EMIT,ao=0,**k)
    for i in range(sp):
        a=2*math.pi*i/sp; d=V(0,math.cos(a),math.sin(a)); t=V(0,-math.sin(a),math.cos(a)); 
        P=[(-.055*r,.10*r),(.055*r,.10*r),(.085*r,.62*r),(.02*r,.65*r),(-.02*r,.65*r),(-.085*r,.62*r)]; m.extrude(P,w*.055,rim,bev=r*.022,O=np.array(c)+V(s*w*.36,0,0),X=t,Y=d,mat=METAL,**k)
    cyl(m,np.array(c)+V(s*w*.38,0,0),(1,0,0),r*.17,w*.09,rim,seg=12,mat=METAL,**k)
def car(q,name='car0',body=hx(0x5b2be0),trim=hx(0xff2f86),glow=hx(0x28e6ff),tail=hx(0xff3560),L=2.12,hw=.93,sh=.725,hood=.69,deck=.88,roof=1.25,ws=(.86,.10),rw=(-.62,-1.62),wing=1,wr=.33,nose=.46,sp=5,stripe=True,flare=.045,head='slit'):
    m=Model(name); m.q=q*.8; DK=hx(0x15131f); zf,zr=1.30,-1.27; k=dict(bone=0)
    def top(z): return np.interp(z,[-L,-L*.93,-1.2,-.5,.6,1.25,L*.86,L],[deck-.06,deck,deck+.005,deck-.01,hood+.10,hood+.045,nose+.10,nose])
    def shd(z): return np.interp(z,[-L,-1.3,-.3,.8,1.4,L*.9,L],[sh+.02,sh+.06,sh-.02,sh-.03,sh+.01,nose+.04,nose-.05])
    def wid(z): return hw*np.interp(z,[-L,-L*.93,-1.3,-.3,.6,1.35,L*.85,L*.96,L],[.84,.95,1.0,.955,.955,1.0,.94,.80,.62])
    def low(z): return np.interp(z,[-L,-L*.9,-1.6,1.6,L*.92,L],[.34,.27,.185,.185,.20,.27])
    zs=sorted(set(np.round(np.concatenate([np.linspace(-L,L,18 if q>.6 else 9)]+([zc+(wr+.048)*np.array([-1.12,-1,-.82,-.5,0,.5,.82,1,1.12]) for zc in(zf,zr)] if q>.6 else [zc+(wr+.048)*np.array([-1.05,-.7,0,.7,1.05]) for zc in(zf,zr)])),3))); P=[];T=[]
    def prof(z):
        W,b,s,t=wid(z),low(z),shd(z),top(z); fl=0; ar=0
        for zc in(zf,zr):
            d=abs(z-zc); R=wr+.045
            if d<R: ar=max(ar,min(wr+math.sqrt(R*R-d*d),min(s,t)-.035))
            fl=max(fl,flare*max(0,1-(d/(R*1.35))**2))
        pts=[(W*.80,b),(W*.955,b+.012),(W*.985+fl*.6,b+.09),(W*.965+fl,(b+s)*.50),(W*.985+fl,s-.055),(W*.990+fl*.8,s-.012),(W*.945+fl*.3,s+.026),(W*.80,mixn(s,t,.62)+.012),(W*.55,t+.004),(W*.27,t+.018),(0,t+.022)]
        o=[]; 
        for i,(x,y) in enumerate(pts):
            if ar and i<=5 and y<ar: y=ar+.004*i; x=(W*.80 if i==0 else max(x,W*.985+fl))
            o.append((x,y))
        return o
    n=None
    for z in zs:
        h=prof(z); r=[V(x,y,z) for x,y in h]+[V(-x,y,z) for x,y in h[-2::-1]]; n=len(r); P+=r
    for i in range(len(zs)-1):
        for j in range(n): a,b=i*n+j,i*n+(j+1)%n; T+=[(a,b,b+n),(a,b+n,a+n)]
    for i,z in((0,zs[0]),(len(zs)-1,zs[-1])):
        c=len(P); P.append(np.mean(P[i*n:(i+1)*n],0)+V(0,0,-.02 if i==0 else .03)); T+=[(c,i*n+(j+1)%n,i*n+j) if i==0 else (c,i*n+j,i*n+(j+1)%n) for j in range(n)]
    m.add(P,T,lambda p,N: DK if N[1]<-.6 or p[1]<.20 else np.clip(body*(.82+.25*(p[1]-.3)),0,255),GLOSS,crease=46,**k)
    # cabin: one glass canopy, body coloured roof and pillars
    z0,z1=ws; z2,z3=rw; G=[(z0,top(z0)+.005,.74,.66,0),(mixn(z0,z1,.5),mixn(top(z0),roof,.62),.72,.60,1),(z1,roof-.030,.70,.545,1),(mixn(z1,z2,.5),roof,.695,.53,1),(z2,roof-.035,.69,.53,1),(mixn(z2,z3,.5),mixn(roof,top(z3),.50),.70,.55,1),(z3,top(z3)+.006,.72,.60,0)]; base=lambda z:shd(z)+.0
    def cab(z,o=0):
        zz=[g[0] for g in G][::-1]; y=np.interp(z,zz,[g[1] for g in G][::-1]); a=np.interp(z,zz,[g[2] for g in G][::-1])*hw/.93; b=np.interp(z,zz,[g[3] for g in G][::-1])*hw/.93; by=top(z)-.02; h=max(y-by,.004); return [V(a+o,by,z),V(mixn(a,b,.45)+o,by+h*.50,z),V(mixn(a,b,.86)+o,by+h*.86,z),V(b*.93+o*.4,by+h*.97+o*.6,z),V(b*.55,by+h*1.0+.012+o,z),V(0,by+h*1.0+.018+o,z)]
    cz=np.linspace(z3+.01,z0-.01,15 if q>.6 else 8); rows=[]; P=[];T=[]
    for z in cz: h=cab(z); r=h+[V(-p[0],p[1],p[2]) for p in h[-2::-1]]; rows.append(len(P)); P+=r; n=len(r)
    for i in range(len(cz)-1):
        for j in range(n): a,b=i*n+j,i*n+(j+1)%n; T+=[(a,b,b+n),(a,b+n,a+n)]
    T+=[(0,j+1,j) for j in range(1,n-1)]+[(len(P)-n,len(P)-n+j,len(P)-n+j+1) for j in range(1,n-1)]; m.add(P,T,hx(0x1c1a34),GLASS,crease=60,**k)
    rz=np.linspace(z2-.03,z1+.02,7); m.plate(lambda u,v:(lambda h,x:V(np.interp(abs(x),[0,.55,.93,1],[h[5][0],h[4][0],h[3][0],h[2][0]+.004])*(1 if x>0 else -1),np.interp(abs(x),[0,.55,.93,1],[h[5][1],h[4][1],h[3][1],h[2][1]])+.006,h[0][2]))(cab(mixn(rz[0],rz[-1],v)),2*u-1),10,5,.012,body*1.05,mat=GLOSS,edge=.2,**k)
    pil=lambda A,B:m.tube([cab(z)[i]+V(.004,.002,0) for z,i in(A,mid2(A,B),B)],[.024,.022,.024],body*1.0,seg=6,flat=.8,mat=GLOSS,**k)
    a=[pil((z0-.02,0),(z1+.02,2)),pil((z2-.02,2),(z3+.03,0)),pil((mixn(z1,z2,.55),2),(mixn(z1,z2,.75),0))]; m.mirror(a)
    # panel gaps, handles, mirrors, skirts, crease light
    a=[]; S=lambda z,i,o=.002:V(prof(z)[i][0]+o,prof(z)[i][1],z)
    for z in(.70,-.42): a.append(m.tube([S(z,2),S(z,3),S(z,4),S(z,6)],.0045,DK,seg=4,mat=RUBBER,ao=0,**k))
    a.append(m.rbox((S(-.28,4)+V(.004,.0,0)),(.007,.012,.065),DK,r=.006,mat=METAL,**k)); a.append(m.rbox((hw*.93+.085,top(.62)+.095,.60),(.075,.042,.050),body,r=.034,mat=GLOSS,R=roty(.18),**k)); a.append(m.tube([V(hw*.86,top(.62)+.03,.60),V(hw*.93+.05,top(.62)+.07,.61)],.014,DK,seg=6,mat=RUBBER,**k))
    a.append(m.loft([(V(hw*.93,.200,z),.055,.045,3.4) for z in(-.80,-.3,.3,.84)],DK,seg=8,up=V(0,1,0),mat=GLOSS,**k)); a.append(line(m,[V(hw*.985+.002,.205,z) for z in(-.76,0,.80)],.010,glow,**k))
    if stripe: a.append(line(m,[S(z,5,.004) for z in np.linspace(-L*.90,L*.80,14)],.0095,trim,**k))
    m.mirror(a)
    # nose: slim lamps, intake, splitter
    a=[]
    if head=='slit': a.append(m.tube([V(.27,nose-.030,L+.006),V(.45*hw,nose-.022,L+.012),V(.66*hw,nose-.002,L-.006),V(.84*hw,nose+.030,L*.945),V(.93*hw,nose+.055,L*.88)],[.020,.036,.040,.036,.018],DK,seg=8,flat=.7,mat=GLASS,**k)); a.append(m.tube([V(.33,nose-.022,L+.022),V(.50*hw,nose-.012,L+.026),V(.68*hw,nose+.010,L+.010),V(.85*hw,nose+.042,L*.945+.014)],[.009,.017,.017,.008],hx(0xf4fbff),seg=6,mat=EMIT,ao=0,**k)); a.append(line(m,[V(.86*hw,nose+.01,L*.935),V(.80*hw,.36,L*.962),V(.66*hw,.27,L+.0)],.010,glow,**k)); a.append(m.rbox((.76*hw,.325,L*.955),(.075,.050,.06),DK,r=.03,R=roty(.45),mat=RUBBER,**k))
    else: 
        for x in(.46,.70): z=L*(.985 if x<.5 else .955); a.append(cyl(m,(x*hw/.93,nose-.02,z),(.0 if x<.5 else .25,.05,1),.082,.045,DK,seg=16,mat=METAL,**k)); a.append(m.ball((x*hw/.93,nose-.02,z+.032),(.062,.062,.030),hx(0xfff4d8),seg=12,rings=8,mat=EMIT,ao=0,**k)); a.append(m.ring((x*hw/.93,nose-.02,z+.040),.072,.007,glow,seg=16,seg2=4,R=rotx(math.pi/2),mat=EMIT,ao=0,**k))
    m.mirror(a); m.rbox((0,.325,L+.000),(hw*.50,.062,.045),DK,r=.035,mat=RUBBER,mid=4,f=lambda p:V(p[0]*(1-1.2*(p[1]+.0)),p[1],p[2]-.10*(p[0]/hw)**2),**k)
    for yy in(.300,.345): m.tube([V(x*hw,yy,L+.050-.10*x*x) for x in(-.44,-.2,0,.2,.44)],.006,hx(0x5a5670),seg=5,mat=METAL,ao=0,**k)
    m.extrude([(-.05,.0),(0,.03),(.05,0),(0,-.018)],.008,trim,O=(0,nose-.045,L+.026),X=(1,0,0),Y=(0,1,-.2),mat=EMIT,ao=0,**k); m.rbox((0,.205,L*.95),(hw*.86,.014,.12),DK,r=.012,mat=GLOSS,mid=5,f=lambda p:V(p[0],p[1],p[2]-.26*(p[0]/hw)**2),**k)
    line(m,[V(x*hw,.225,L*.95+.115-.26*x*x) for x in(-.75,-.4,0,.4,.75)],.0065,trim,**k)
    # hood vents, tail: light bar, diffuser, exhausts, wing
    a=[m.extrude([(-.015,-.15),(.05,-.11),(.05,.10),(-.015,.15)],.008,DK,bev=.006,O=(.34,top(1.12)+.014,1.12),X=(1,-.03,0),Y=(0,-.10,1),mat=RUBBER,**k)]; m.mirror(a)
    ty=mixn(sh,deck,.45); m.rbox((0,ty,-L-.004),(hw*.80,.040,.030),DK,r=.022,mid=5,f=lambda p:V(p[0],p[1],p[2]+.13*(p[0]/hw)**2),mat=GLASS,**k); m.rbox((0,ty,-L-.022),(hw*.755,.018,.022),tail,r=.012,mid=5,f=lambda p:V(p[0],p[1],p[2]+.13*(p[0]/hw)**2),mat=EMIT,ao=0,**k); m.rbox((0,ty-.155,-L-.004),(.23,.050,.022),hx(0x2b2740),r=.016,mat=GLOSS,**k); m.rbox((0,ty-.155,-L-.016),(.13,.034,.016),hx(0xf0e8ff),r=.01,mat=EMIT,ao=0,**k)
    a=[m.rbox((hw*.80,ty-.20,-L+.085),(.050,.085,.045),DK,r=.022,R=roty(.55),mat=RUBBER,**k),m.rbox((hw*.80,ty-.20,-L+.052),(.030,.010,.030),tail,r=.008,R=roty(.55),mat=EMIT,ao=0,**k)]; m.mirror(a)
    m.rbox((0,.315,-L+.045),(hw*.70,.085,.07),DK,r=.03,mid=4,f=lambda p:V(p[0],p[1],p[2]+.10*(p[0]/hw)**2+(.05 if p[1]<0 else 0)),mat=RUBBER,**k)
    for x in(-.3,-.1,.1,.3): m.extrude([(0,.21),(.17,.24),(.14,.36),(0,.36)],.008,hx(0x2a2738),O=(x,0,-L-.03),X=(0,0,1),Y=(0,1,0),mat=GLOSS,**k)
    a=[m.lathe([(.030,-.05),(.050,-.055),(.056,-.04),(.056,.06),(.03,.06)],hx(0xb8bccf),seg=14,c=(hw*.56,.315,-L-.03),R=rotx(math.pi/2),mat=METAL,**k),cyl(m,(hw*.56,.315,-L-.045),(0,0,1),.036,.012,hx(0xff7a30),seg=12,mat=EMIT,ao=0,**k)]; m.mirror(a)
    if wing: 
        wy=deck+(.24 if wing==1 else .045); wz=-L+.18; af=[(-.15,.004),(-.05,-.014),(.10,-.006),(.13,.004),(.08,.020),(-.04,.020)]
        P=[];T=[]; xs=np.linspace(-1,1,13 if q>.6 else 7); n=len(af)
        for x in xs: P+=[V(x*hw*(.97 if wing==1 else .80),wy+y+.035*(1-x*x),wz+z+.05*x*x) for z,y in af]
        for i in range(len(xs)-1):
            for j in range(n): a,b=i*n+j,i*n+(j+1)%n; T+=[(a,b,b+n),(a,b+n,a+n)]
        T+=[(0,j+1,j) for j in range(1,n-1)]+[(len(P)-n,len(P)-n+j,len(P)-n+j+1) for j in range(1,n-1)]; m.add(P,T,trim,GLOSS,crease=50,**k)
        a=[] if wing!=1 else [m.extrude([(-.17,-.05),(.14,-.06),(.12,.06),(-.17,.07)],.010,body,bev=.008,O=(hw*.98,wy+.02,wz+.05),X=(0,0,1),Y=(0,1,0),mat=GLOSS,**k)]
        if wing==1: a.append(m.extrude([(-.03,0),(.10,0),(.06,wy-deck+.04),(-.05,wy-deck+.04)],.012,DK,bev=.006,O=(hw*.52,deck-.02,wz-.01),X=(0,0,1),Y=(0,1,0),mat=GLOSS,**k))
        m.mirror(a)
    for i,(x,z) in enumerate(((-hw+.10,zf),(hw-.10,zf),(-hw+.10,zr),(hw-.10,zr))): wheel(m,x,z,wr,.24,1+i,hx(0xd9deee),glow,sp)
    return m
def rivals(i):
    P=[dict(name='car1',body=hx(0xf0621c),trim=hx(0xffd23c),glow=hx(0xff8a30),tail=hx(0xff3a24),L=2.20,hw=.98,sh=.80,hood=.80,deck=.93,roof=1.30,ws=(.70,-.02),rw=(-.70,-1.55),wing=2,nose=.62,head='round',flare=.06,sp=6),
       dict(name='car2',body=hx(0xe6f0fb),trim=hx(0x28d8ff),glow=hx(0xff2f9a),tail=hx(0xff2f8a),L=2.02,hw=.90,sh=.70,hood=.66,deck=.84,roof=1.18,ws=(.98,.16),rw=(-.45,-1.70),wing=1,nose=.42,sp=7),
       dict(name='car3',body=hx(0xf2c428),trim=hx(0x2a2230),glow=hx(0x50f0c0),tail=hx(0xff3030),L=1.98,hw=.90,sh=.76,hood=.74,deck=.92,roof=1.30,ws=(.70,.10),rw=(-.85,-1.72),wing=2,nose=.60,head='round',sp=8),
       dict(name='car4',body=hx(0x1b1a2c),trim=hx(0xa860ff),glow=hx(0xb070ff),tail=hx(0xc070ff),L=2.32,hw=.97,sh=.78,hood=.75,deck=.94,roof=1.33,ws=(.80,.10),rw=(-.88,-1.72),wing=0,nose=.56,sp=10),
       dict(name='car5',body=hx(0x2a0610),trim=hx(0xff2850),glow=hx(0xff2850),tail=hx(0xffdc48),L=2.18,hw=.95,sh=.72,hood=.68,deck=.88,roof=1.19,ws=(.92,.12),rw=(-.60,-1.72),wing=1,nose=.44,sp=5)][i]; return lambda q:car(q,**P)
def shellbody(m,st,col,n=5,**k): return m.loft([(V(0,(a+b)/2,z),w,(b-a)/2,n) for z,w,a,b in st],col,seg=20,up=V(0,1,0),cap=(0,0),crease=50,**k)
def van(q):
    m=Model('van'); m.q=q*.8; W=hx(0xe8e6f6);DK=hx(0x1a1826);RE=hx(0xff3048);CY=hx(0x40e8ff); k=dict(bone=0); H=2.02
    shellbody(m,[(-2.12,.78,.40,1.90),(-2.09,.87,.33,1.98),(-2.0,.93,.29,H+.01),(-1.0,.94,.28,H+.03),(.3,.94,.28,H+.02),(.75,.94,.28,1.94),(1.25,.93,.28,1.50),(1.55,.92,.29,1.12),(1.98,.89,.32,1.0),(2.10,.82,.36,.92),(2.15,.70,.42,.84)],lambda P,N:DK if P[1]<.42 else W*(.86+.14*min(1,P[1])),mat=GLOSS,**k)
    m.plate(lambda u,v:V((u-.5)*1.62*(1-.10*v),1.13+.72*v,1.60-.70*v-.10*(2*u-1)**2+.03),6,3,.02,hx(0x15142a),mat=GLASS,**k); a=[m.plate(lambda u,v:V(.952-.03*v,1.12+.58*v,.30+.98*u*(1-.42*v)),4,2,.02,hx(0x15142a),mat=GLASS,**k)]
    a.append(m.tube([V(.70,.86,2.06),V(.84,.90,1.96),V(.89,.94,1.80)],[.030,.034,.018],hx(0xfaf6e8),seg=7,mat=EMIT,ao=0,**k)); a.append(m.rbox((.82,1.02,-2.06),(.045,.20,.05),RE,r=.03,mat=EMIT,ao=0,**k)); a.append(line(m,[V(.950,.58,z) for z in(-1.8,-.5,.8,1.6)],.012,CY,**k)); a.append(m.rbox((1.02,1.18,1.18),(.05,.11,.05),DK,r=.04,mat=GLOSS,**k)); m.mirror(a)
    m.rbox((0,.40,2.08),(.80,.10,.09),DK,r=.05,mat=RUBBER,**k); m.rbox((0,.40,-2.08),(.84,.10,.07),DK,r=.05,mat=RUBBER,**k); m.rbox((0,H+.10,-.6),(.55,.07,.8),DK,r=.05,mat=GLOSS,**k)
    for i,(x,z) in enumerate(((-.82,1.38),(.82,1.38),(-.82,-1.32),(.82,-1.32))): wheel(m,x,z,.34,.22,1+i,hx(0xb8bccc),hx(0x8088a8),5)
    return m
def taxi(q): 
    m=car(q*.55,'taxi',body=hx(0xf6c21c),trim=hx(0x1a1820),glow=hx(0xffe070),tail=hx(0xff3040),L=2.15,hw=.92,sh=.84,hood=.82,deck=.98,roof=1.44,ws=(.72,.10),rw=(-.92,-1.62),wing=0,nose=.66,head='round',flare=.02,sp=8,stripe=False); k=dict(bone=0); m.rbox((0,1.53,-.35),(.26,.075,.10),hx(0xfff0b8),r=.05,mat=EMIT,ao=0,**k); a=[]
    for i in range(9):
        z=-1.45+.34*i; a.append(m.rbox((.945 if abs(z)<1 else .965,.64 if i%2 else .585,z),(.012,.028,.085),hx(0x17151f),r=.006,mat=GLOSS,ao=0,**k))
    m.mirror(a); return m
def truck(q):
    m=Model('truck'); m.q=q*.8; W=hx(0xeceaf8);DK=hx(0x1a1826);GR=hx(0x8c88b0);RE=hx(0xff3048);AM=hx(0xffb040); k=dict(bone=0)
    shellbody(m,[(1.74,.96,.50,2.38),(1.85,1.02,.42,2.48),(2.6,1.02,.40,2.44),(3.02,1.0,.42,1.95),(3.18,.96,.46,1.30),(3.24,.88,.52,1.10)],lambda P,N:DK if P[1]<.62 else W,mat=GLOSS,**k); m.plate(lambda u,v:V((u-.5)*1.78*(1-.06*v),1.40+.76*v,3.20-.34*v-.10*(2*u-1)**2),6,3,.03,hx(0x15142a),mat=GLASS,**k)
    m.rbox((0,2.05,-.80),(1.14,1.18,2.42),GR,r=.12,mid=2,mat=GLOSS,**k)
    for z in np.linspace(-2.8,1.2,6): a=[m.rbox((1.145,2.05,z),(.022,1.06,.040),GR*1.18,r=.02,mat=GLOSS,**k)]; m.mirror(a)
    a=[line(m,[V(1.15,3.16,z) for z in(-3.1,-1,1.5)],.02,AM,**k),m.tube([V(.62,.92,3.24),V(.82,.94,3.20),V(.96,.98,3.02)],[.05,.055,.03],hx(0xfaf6e8),seg=7,mat=EMIT,ao=0,**k),m.rbox((.92,.78,-3.22),(.14,.055,.04),RE,r=.03,mat=EMIT,ao=0,**k),m.rbox((1.16,1.75,2.55),(.06,.24,.05),DK,r=.045,mat=GLOSS,**k),m.rbox((.92,.52,-.2),(.05,.14,1.1),DK,r=.04,mat=RUBBER,**k)]; m.mirror(a)
    m.rbox((0,.72,-.6),(.80,.12,2.6),DK,r=.05,mat=RUBBER,**k); m.rbox((0,.60,3.20),(.98,.14,.10),DK,r=.06,mat=RUBBER,**k); m.rbox((0,.60,-3.22),(1.05,.08,.06),DK,r=.04,mat=RUBBER,**k)
    for i,(x,z) in enumerate(((-.86,2.45),(.86,2.45),(-.86,-2.0),(.86,-2.0))): wheel(m,x,z,.46,.30,1+i,hx(0xb8bccc),hx(0xffb040),6)
    return m
def bike(q):
    m=Model('bike'); m.q=q*.85; DK=hx(0x1b1926);RE=hx(0xff2c4a);BK=hx(0x3a1830);ST=hx(0x9094ac);VI=hx(0x5a30c8); k=dict(bone=0)
    m.loft([(V(0,.70,-.95),.05,.05),(V(0,.76,-.72),.13,.09),(V(0,.76,-.40),.17,.11),(V(0,.78,-.10),.18,.17),(V(0,.78,.25),.19,.20),(V(0,.80,.55),.17,.18),(V(0,.72,.86),.11,.14),(V(0,.62,1.04),.03,.06)],VI,seg=14,up=V(0,1,0),mat=GLOSS,**k); m.loft([(V(0,.44,-.35),.12,.14),(V(0,.42,.05),.15,.17),(V(0,.44,.42),.12,.14)],DK,seg=10,up=V(0,1,0),mat=METAL,**k)
    m.plate(lambda u,v:V((u-.5)*.26*(1-.4*v),.93+.20*v,.72-.26*v-.12*(2*u-1)**2),4,3,.012,hx(0x2a1840),mat=GLASS,**k); line(m,[V(-.10,.70,.97),V(0,.68,1.05),V(.10,.70,.97)],.022,hx(0xf8f4ff),**k); m.rbox((0,.80,-.93),(.10,.022,.03),RE,r=.016,mat=EMIT,ao=0,**k)
    a=[line(m,[V(.185,.78,-.4),V(.20,.80,.1),V(.175,.74,.7)],.012,RE,**k),m.tube([V(.09,.55,.60),V(.10,.33,.78)],.028,ST,seg=7,smooth=0,mat=METAL,**k),m.tube([V(.08,.48,-.35),V(.10,.33,-.72)],.032,ST,seg=7,smooth=0,mat=METAL,**k),m.tube([V(.14,.36,.10),V(.18,.38,-.45),V(.19,.52,-.85)],[.035,.045,.055],ST,seg=8,mat=METAL,**k),m.tube([V(.10,.95,.52),V(.27,.98,.42)],.018,DK,seg=6,smooth=0,mat=RUBBER,**k)]
    # rider, tucked in
    a.append(m.tube([V(.10,.90,-.28),V(.24,.80,.12),V(.18,.52,-.12),V(.16,.34,-.18),V(.17,.30,.02)],[.095,.080,.060,.050,.045],DK,seg=9,mat=CLOTH,**k)); a.append(m.ball((.245,.80,.12),(.060,.070,.060),BK,seg=10,rings=7,mat=GLOSS,**k)); a.append(m.tube([V(.17,1.38,.10),V(.30,1.18,.22),V(.27,1.00,.42)],[.068,.052,.040],BK,seg=9,mat=CLOTH,**k)); a.append(m.ball((.18,1.40,.08),(.085,.075,.085),RE*.8,seg=10,rings=7,mat=GLOSS,**k)); m.mirror(a)
    m.loft([(V(0,.90,-.32),.15,.13),(V(0,1.05,-.22),.14,.12),(V(0,1.24,-.06),.18,.135),(V(0,1.40,.08),.16,.11),(V(0,1.47,.14),.07,.07)],BK,seg=14,mat=CLOTH,**k); m.ball((0,1.62,.22),(.125,.140,.150),DK,seg=16,rings=11,mat=GLOSS,**k); m.ball((0,1.62,.275),(.108,.070,.110),RE,seg=14,rings=8,mat=GLASS,**k); line(m,[V(-.10,1.615,.335),V(0,1.61,.388),V(.10,1.615,.335)],.010,RE,**k)
    for i in range(4): m.extrude([(-.05,0),(.05,0),(-.03,.12)],.014,RE,bev=.008,O=(0,1.745-.012*i*i,.24-.07*i),X=(0,0,1),mat=EMIT,ao=0,**k)
    wheel(m,.0001,.80,.33,.13,1,hx(0xb8bccc),RE,5); wheel(m,.0001,-.75,.34,.17,2,hx(0xb8bccc),RE,5); return m
def shard(q):
    m=Model('shard'); m.q=q; m.extrude([(-.10,-.05),(.03,-.09),(.11,.01),(.02,.08),(-.07,.06)],.016,hx(0xb8b0d0),bev=.012,mat=METAL); return m
def coin(q):
    m=Model('coin'); m.q=q*.8; GO=hx(0xffcf3a); R=rotx(math.pi/2); m.lathe([(0,-.030),(.235,-.030),(.250,-.052),(.290,-.052),(.312,-.030),(.312,.030),(.290,.052),(.250,.052),(.235,.030),(0,.030)],GO,seg=26,R=R,mat=METAL,crease=30)
    st=[(.17*(1 if i%2==0 else .46)*math.sin(math.pi*i/5),.17*(1 if i%2==0 else .46)*math.cos(math.pi*i/5)) for i in range(10)]; m.extrude(st,.050,hx(0xfff0a0),bev=.014,mat=EMIT,ao=0); return m
def moai(q):
    m=Model('moai'); m.q=q*.8; ST=hx(0xa49c8e); g=lambda P,N:ST*(.86+.18*math.sin(P[0]*23+P[1]*17)*math.sin(P[2]*19+P[1]*7)); k=dict(mat=CLOTH)
    m.loft([(V(0,.0,0),.62,.50,3),(V(0,.30,0),.58,.46,3),(V(0,.62,0),.46,.38,2.6),(V(0,.85,-.02),.36,.32,2.4)],g,seg=20,cap=(0,1),**k); m.loft([(V(0,.72,.02),.36,.34,2.6),(V(0,.95,.05),.42,.42,2.8),(V(0,1.30,.0),.42,.38,2.8),(V(0,1.75,-.04),.42,.36,2.8),(V(0,2.05,-.08),.40,.36,2.6),(V(0,2.40,-.12),.36,.32,2.6),(V(0,2.52,-.14),.30,.27,2.6)],g,seg=20,**k)
    m.rbox((0,1.98,.30),(.42,.10,.15),g,r=.08,mid=2,f=lambda p:V(p[0],p[1]-.05*(p[0]/.42)**2,p[2]-.10*(p[0]/.42)**2),**k); m.loft([(V(0,1.98,.36),.085,.08),(V(0,1.70,.44),.095,.10),(V(0,1.44,.50),.135,.12),(V(0,1.36,.44),.12,.08)],g,seg=12,**k); m.rbox((0,1.17,.40),(.20,.045,.07),g,r=.04,**k); m.rbox((0,1.07,.39),(.18,.045,.07),g,r=.04,**k); m.rbox((0,.90,.34),(.24,.10,.12),g,r=.08,**k)
    a=[m.ball((.20,1.80,.27),(.11,.075,.08),ST*.42,seg=10,rings=7,mat=CLOTH),m.ball((.20,1.79,.325),(.028,.022,.022),hx(0x40f0ff),seg=8,rings=6,mat=EMIT,ao=0),m.rbox((.43,1.62,-.02),(.055,.34,.10),g,r=.045,**k)]; m.mirror(a); return m
def vend(q):
    m=Model('vend'); m.q=q*.8; BO=hx(0xd02850);DK=hx(0x16142a);WH=hx(0xeafcff);CY=hx(0x38e8ff); m.rbox((0,1.03,0),(.62,1.0,.44),BO,r=.10,mid=2,mat=GLOSS); m.rbox((0,.05,0),(.58,.06,.40),DK,r=.03,mat=RUBBER); m.rbox((-.10,1.30,.43),(.46,.58,.03),DK,r=.05,mat=RUBBER); C=[hx(0xff5088),hx(0x50e8ff),hx(0xffd23c),hx(0x70ff90),hx(0xb070ff)]
    for r in range(3):
        m.rbox((-.10,.88+.37*r,.445),(.42,.012,.03),WH,r=.008,mat=EMIT,ao=0)
        for i in range(5): cyl(m,(-.42+.16*i,.99+.37*r,.455),(0,1,0),.052,.090,C[(i+r*2)%5],seg=10,mat=METAL if False else GLOSS)
    m.rbox((-.10,1.30,.505),(.46,.58,.010),hx(0x20304c),r=.009,mat=GLASS) if False else None
    m.rbox((.485,1.30,.43),(.075,.34,.03),hx(0x2a2848),r=.025,mat=GLOSS); m.rbox((.485,1.50,.462),(.050,.06,.012),CY,r=.01,mat=EMIT,ao=0)
    for i in range(6): m.ball((.462+.046*(i%2),1.36-.055*(i//2),.462),(.016,.016,.010),C[i%5],seg=7,rings=5,mat=EMIT,ao=0)
    m.rbox((-.10,.42,.43),(.40,.13,.03),DK,r=.05,mat=RUBBER); m.rbox((0,2.02,.38),(.56,.045,.08),CY,r=.04,mat=EMIT,ao=0); a=[line(m,[V(.625,.2,.40),V(.635,1.0,.42),V(.625,1.85,.40)],.018,hx(0xff7ab0))]; m.mirror(a); return m
def mixn(a,b,t): return a+(b-a)*t
def mid2(A,B): return (mixn(A[0],B[0],.5),1)
KEEP=dict(kai=.62,car0=.55,car1=.5,car2=.5,car3=.5,car4=.5,car5=.5,van=.4,taxi=.5,truck=.4,bike=.5)
ALL=[('kai',kai),('crashout',crash),('latency',latency),('gutterline',dj),('ceo',ceo),('algorithm',algo),('npc',npc),('car0',lambda q:car(q))]+[('car%d'%(i+1),rivals(i)) for i in range(5)]+[('van',van),('taxi',taxi),('truck',truck),('bike',bike),('coin',coin),('moai',moai),('vend',vend),('shard',shard)]
def write(ms,path):
    import lz4.block; b=struct.pack('<I',len(ms)); 
    for x in ms: b+=x
    c=lz4.block.compress(b,mode='high_compression',compression=12,store_size=False); open(path,'wb').write(struct.pack('<II',len(b),len(c))+c); print(path,len(b),'->',len(c))
FAR=dict(shard=1,coin=.6,npc=.6,moai=.5,vend=.35,bike=.6,taxi=.45,van=.5,truck=.4)
import struct
if __name__=='__main__':
    if not os.path.exists('/tmp/ao.so'): subprocess.check_call(['gcc','-O3','-march=native','-ffast-math','-fopenmp','-shared','-fPIC','-o','/tmp/ao.so',os.path.join(os.path.dirname(os.path.abspath(__file__)),'ao.c'),'-lm'])
    only=sys.argv[1:]; out=[]
    for n,f in ALL:
        for lod in(1.0,.36):
            c=f'/tmp/mdl_{n}_{lod}.bin'
            if (only and n not in only or os.environ.get('PACK')) and os.path.exists(c): out.append(open(c,'rb').read()); continue
            m=f(lod); m.name=n; b=m.build(ao=48 if lod==1 else 20,keep=KEEP.get(n,.62) if lod==1 else .42); print(n,lod,m.stat); open(c,'wb').write(b); out.append(b)
    import optmesh as O; fin=[]
    for hi,cut in zip(out[::2],out[1::2]): nocut=hi[:3]==b'car' or hi[:4]==b'coin'; fin+=[O.tidy(hi,True),struct.pack('<16sIIII',hi[:16],0,0,0,0) if nocut else O.tidy(cut),O.far(hi,FAR.get(hi[:16].split(b'\0')[0].decode(),.36))]       # near, the closed one for cutting, distance
    write(fin,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','romfs','models.bin'))
