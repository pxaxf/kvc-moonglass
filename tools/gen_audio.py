"""Composes and renders the soundtrack, sound effects and robot voice. All melodies are original."""
import numpy as np, os, subprocess, struct, wave, sys
from scipy.signal import lfilter, butter, sosfilt, fftconvolve
SR=32000; ROOT=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..'); rg=np.random.default_rng(11)
hz=lambda n:440*2**((n-69)/12)
def env(n,a,d,s,r,g):                       # samples total, attack, decay, sustain level, release, gate (seconds)
    t=np.arange(n)/SR; e=np.where(t<a,t/max(a,1e-4),s+(1-s)*np.exp(-(t-a)/max(d,1e-4))); return e*np.where(t>g,np.exp(-(t-g)/max(r,1e-4)),1)
def saw(f,n,ph=0):
    out=np.zeros(n); t=np.arange(n)/SR*2*np.pi*f+ph; k=1
    while k*f<SR*.42 and k<48: out+=np.sin(t*k)/k*(1 if k<30 else .6); k+=1
    return out*.6
_c={}
def note(kind,m,dur):
    key=(kind,m,round(dur,4))
    if key in _c: return _c[key]
    g=dur*.92; n=int((dur+.35)*SR); f=hz(m); t=np.arange(n)/SR
    if kind=='lead': x=sum(saw(f*2**(c/1200),n,i*1.7) for i,c in enumerate((-13,-4,5,14)))*.4; x=x*env(n,.004,.25,.7,.09,g)
    elif kind=='pluck': x=(saw(f,n)+saw(f*1.006,n,1))*.5*env(n,.002,.12,.08,.06,g)
    elif kind=='bass': x=(saw(f,n)*.8+np.sin(2*np.pi*f*t)*.7)*env(n,.003,.18,.45,.03,g); x=np.tanh(x*1.6)*.7
    elif kind=='pad': x=sum(saw(f*2**(c/1200),n,i) for i,c in enumerate((-9,0,8)))*.3; x=lp(x,1500)*env(n,.12,1,.85,.25,g)
    elif kind=='808': x=np.tanh(np.sin(2*np.pi*(f*t+14*f*.012*(1-np.exp(-t/.03))))*2.6)*env(n,.002,.6,.5,.06,g)
    elif kind=='cow': x=(np.sign(np.sin(2*np.pi*f*t))+np.sign(np.sin(2*np.pi*f*1.483*t)))*.35; x=bp(x,f*.8,f*5)*env(n,.001,.11,.12,.05,g); x=np.tanh(x*2)*.7
    elif kind=='gtr': x=saw(f,n)+saw(f*1.498,n,.5)+saw(f*.5,n,1); x=np.tanh(x*4)*env(n,.002,.5,.6,.02,g); x=lp(x,3800)*.55
    elif kind=='choir': x=sum(np.sin(2*np.pi*f*k*t+3*np.sin(2*np.pi*5*t)*.02*k)*w for k,w in((1,1),(2,.6),(3,.5),(4,.15),(5,.2)))*.35*env(n,.07,1,.85,.2,g)
    elif kind=='ep': x=np.sin(2*np.pi*f*t+1.3*np.exp(-t/.3)*np.sin(2*np.pi*f*t*1))*env(n,.004,.6,.3,.2,g)*.7
    _c[key]=x; return x
def lp(x,f): return sosfilt(butter(2,min(f,SR*.45),'low',fs=SR,output='sos'),x)
def hp(x,f): return sosfilt(butter(2,f,'high',fs=SR,output='sos'),x)
def bp(x,a,b): return sosfilt(butter(2,[a,min(b,SR*.45)],'band',fs=SR,output='sos'),x)
nz=lambda n:rg.uniform(-1,1,n)
def drum(k):
    if k in _c: return _c[k]
    n=int(.4*SR); t=np.arange(n)/SR
    if k=='kick': x=np.sin(2*np.pi*(48*t+ 190*.028*(1-np.exp(-t/.028))))*np.exp(-t/.13)*1.15+hp(nz(n),2500)*np.exp(-t/.004)*.4; x=np.tanh(x*1.7)*.85
    if k=='snare': x=np.sin(2*np.pi*(185*t+4*(1-np.exp(-t/.02))))*np.exp(-t/.07)*.6+hp(nz(n),1400)*np.exp(-t/.09)*.65
    if k=='clap': x=bp(nz(n),900,5500)*(np.exp(-t/.09)+sum((np.exp(-np.clip(t-d,0,9)/.006)*(t>d)) for d in(0,.011,.023)))*.55
    if k=='hat': x=hp(nz(n),7500)*np.exp(-t/.022)*.5
    if k=='ohat': x=hp(nz(n),6800)*np.exp(-t/.11)*.42
    if k=='crash': n=int(1.8*SR); t=np.arange(n)/SR; x=hp(nz(n),4200)*np.exp(-t/.5)*.5
    _c[k]=x; return x
class Song:
    def __init__(s,bpm,bars): L=bars*16*60/bpm/4*SR; s.L=int(round(L/1024))*1024; s.st=s.L/(bars*16*SR); s.bars=bars; s.b={}
    def bus(s,n): return s.b.setdefault(n,np.zeros((s.L,2)))
    def add(s,bus,step,x,g=1,pan=0):
        i=int(step*s.st*SR)%s.L; b=s.bus(bus); k=np.arange(i,i+len(x))%s.L if i+len(x)>s.L else slice(i,i+len(x)); b[k,0]+=x*g*(1-max(0,pan)); b[k,1]+=x*g*(1+min(0,pan))
    def n(s,bus,kind,step,m,l,g=1,pan=0): s.add(bus,step,note(kind,m,l*s.st),g,pan)
    def seq(s,bus,kind,bar,txt,g=1,tr=0,pan=0):           # "note:len note:len", '.'=rest
        p=bar*16
        for w in txt.split():
            a,l=w.split(':'); l=float(l)
            if a!='.': s.n(bus,kind,p,int(a)+tr,l,g,pan)
            p+=l
    def dr(s,bar,k,pat,g=1):
        for i,c in enumerate(pat):
            if c!='.' and c!=' ': s.add('dr_'+k,bar*16+i*16/len(pat),drum(k),g*(1 if c=='x' else .5),{'hat':.25,'ohat':-.25}.get(k,0))
    def duck(s,bus,every=4,d=.55):
        b=s.bus(bus); p=int(every*s.st*SR); t=np.arange(s.L)%p/SR; b*= (1-d*np.exp(-t/.09))[:,None]
    def fx(s,bus,delay=0,fb=.35,rev=0):
        b=s.bus(bus)
        if delay:
            o=b.copy(); D=int(delay*s.st*SR); 
            for i in range(1,5): b+=np.roll(o[:,::-1] if i%2 else o,D*i,0)*fb**i
        if rev: n=int(.9*SR); ir=np.stack([nz(n),nz(n)],1)*np.exp(-np.arange(n)/SR/.24)[:,None]; w=np.stack([fftconvolve(np.concatenate([b[-n:,c],b[:,c]]),ir[:,c])[n:n+s.L] for c in(0,1)],1); b+=w*rev*.035
    def out(s,mix,name,loud=.2):
        m=sum(s.b[k]*g for k,g in ((k,mix.get(k,mix.get(k[:2],1))) for k in s.b)); m=hp(m.T,35).T; m=m/np.sqrt((m**2).mean())*loud; m=np.tanh(m*1.25)/1.05; write(name,m,2,SR)
def write(name,m,ch,sr):
    raw='/tmp/_a.raw'; np.int16(np.clip(m,-1,1)*32000).tofile(raw); subprocess.check_call(['/tmp/adpcm',raw,f'{ROOT}/romfs/{name}.adp',str(sr),str(ch)])
    with wave.open(f'/tmp/{name}.wav','wb') as w: w.setnchannels(ch); w.setsampwidth(2); w.setframerate(sr); w.writeframes(np.int16(np.clip(m,-1,1)*32000).tobytes())
CH={'m':(0,3,7),'M':(0,4,7)}
def euro(name,bpm,key,prog,A,B,cow=None):
    s=Song(bpm,32)
    for bar in range(32):
        r,q=prog[(bar//1)%len(prog)]; root=key+r; full=bar>=4; brk=16<=bar<20
        if not brk: s.dr(bar,'kick','x...x...x...x...')
        if full and not brk: s.dr(bar,'clap','....x.......x...'); s.dr(bar,'ohat','..x...x...x...x.'); s.dr(bar,'hat','x.xxx.xxx.xxx.xx',.6)
        if bar in(15,31): s.dr(bar,'snare','x.x.x.x.xxxxxxxx',.8)
        if bar%8==0: s.dr(bar,'crash','x',.8)
        for i in range(16):
            if i%4!=0: s.n('bass','bass',bar*16+i,root-24+(12 if i%4==2 else 0),1,.9)
        for k in CH[q]:
            for i in ((2,6,10,14) if not brk else (0,)): s.n('pad','pluck' if not brk else 'pad',bar*16+i,root+k+(12 if k<4 else 0),1.6 if not brk else 15,.35)
        for i in range(16): s.n('arp','pluck',bar*16+i,root+12+CH[q][(i*2+bar)%3]+(12 if i%4==3 else 0),1,.22,.4 if i%2 else -.4)
    for st,p in ((4,A),(8,B),(12,B),(16,A),(20,B),(24,A),(28,B)):
        for i,l in enumerate(p): s.seq('lead','lead',st+i,l,.8,key-60); 
        if st in(20,28,12): [s.seq('lead2','lead',st+i,l,.4,key-60+12) for i,l in enumerate(p)]
    if cow: [s.seq('cow','cow',b+i,l,.6,key-60) for b in(0,16) for i,l in enumerate(cow)]
    s.duck('pad');s.duck('bass',4,.35);s.fx('lead',3,.32,1);s.fx('arp',3,.3,1);s.fx('pad',0,0,1)
    s.out({'dr_kick':1.0,'dr_clap':.75,'dr_ohat':.7,'dr_hat':.55,'dr_snare':.6,'dr_crash':.5,'bass':.62,'pad':.75,'arp':.6,'lead':.62,'lead2':.5,'cow':.6},name)
def make_music():
    euro('race1',156,57,[(0,'m'),(-4,'M'),(3,'M'),(-2,'M')],
      ['72:3 76:3 79:2 81:3 79:3 76:2','72:3 74:3 76:2 74:4 71:4','79:3 76:3 74:2 76:3 79:3 84:2','83:3 79:3 76:2 74:6 .:2'],
      ['84:2 83:2 81:2 79:2 81:4 76:4','81:2 79:2 76:2 74:2 76:4 72:4','74:2 76:2 79:2 81:2 84:3 83:3 81:2','83:2 .:1 83:1 81:2 79:2 83:6 .:2'])
    euro('race2',162,54,[(0,'m'),(5,'m'),(-2,'M'),(3,'M')],
      ['72:2 75:2 79:4 77:2 75:2 77:4','72:2 75:2 77:4 75:2 74:2 72:4','70:2 74:2 77:4 79:2 77:2 74:4','75:3 79:3 82:2 84:6 .:2'],
      ['84:3 82:3 79:2 82:2 79:2 77:4','80:3 77:3 75:2 77:2 75:2 72:4','77:3 79:3 82:2 79:2 77:2 74:4','79:1 .:1 79:1 .:1 82:2 84:2 87:6 .:2'],
      ['72:2 72:1 75:3 72:2 79:2 77:2 75:4','72:2 72:1 75:3 72:2 70:2 67:2 70:4','72:2 72:1 75:3 72:2 79:2 77:2 82:4','84:3 82:3 79:2 77:3 75:3 74:2'])
    # drift phonk
    s=Song(138,32); mel=['65:3 65:1 68:2 65:2 72:3 70:3 68:2','65:3 65:1 68:2 65:2 63:3 60:3 63:2','65:3 65:1 68:2 72:2 75:3 72:3 70:2','68:2 70:2 68:2 65:2 63:4 60:4']
    for b in range(32):
        r=[53,53,49,51][b%4]; brk=16<=b<20
        if b>=4 and not brk: s.dr(b,'kick','x..x..x...x..x..'); s.dr(b,'clap','....x.......x...'); s.dr(b,'hat','xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx' if b%4==3 else 'x.x.x.x.x.xxx.x.',.8)
        if b>=4: s.seq('bass','808',b,f'{r-12}:3 {r-12}:3 {r-12}:4 {r}:3 {r-12}:3' if not brk else f'{r-12}:16',.9)
        s.seq('cow','cow',b,mel[b%4],.8,12 if b%8>=4 else 0)
        if 8<=b<16 or b>=20: s.seq('lead','lead',b,mel[(b+1)%4],.45,12)
        for k in(0,3,7): s.n('pad','choir',b*16,r+12+k,15.5,.3)
        if b%8==0: s.dr(b,'crash','x')
    s.fx('cow',3,.4,1);s.fx('pad',0,0,1.5);s.fx('lead',2,.3,1);s.duck('pad',8,.4)
    s.out({'dr_kick':1,'dr_clap':.8,'dr_hat':.5,'dr_crash':.5,'bass':.6,'cow':.75,'pad':.6,'lead':.4},'race3')
    # bosses
    def boss(name,bpm,key,riff,A,brkbeat,choir=False,dnb=False):
        s=Song(bpm,32)
        for b in range(32):
            q=16<=b<20; rr=riff[b%len(riff)]
            if not q: s.dr(b,'kick',brkbeat[0]); s.dr(b,'snare',brkbeat[1]); s.dr(b,'hat','x.x.x.x.x.x.x.x.' if not dnb else 'x.xxx.x.x.xxx.xx',.7)
            if b%4==3 and not q: s.dr(b,'snare','..........x.xxxx',.7)
            if b%8==0: s.dr(b,'crash','x')
            s.seq('gtr','gtr',b,rr,.6,key-40); s.seq('bass','bass',b,rr,.8,key-52+12)
            if b>=4: [s.n('arp','pluck',b*16+i,key+24+(0,3,7,10,12,10,7,3)[(i+b)%8],1,.3,.5*(-1)**i) for i in range(16)]
            if (8<=b<16) or b>=20: s.seq('lead','lead',b,A[b%4],.7,key-40)
            if choir or q: [s.n('ch','choir',b*16,key+24+k+(0,-4,3,-2)[b%4],15.5,.4) for k in(0,3,7)]
        s.fx('lead',3,.3,1);s.fx('arp',3,.35,1);s.duck('arp',4,.4)
        if 'ch' in s.b: s.fx('ch',0,0,1.6)
        s.out({'dr_kick':1.05,'dr_snare':.85,'dr_hat':.5,'dr_crash':.5,'gtr':.62,'bass':.5,'arp':.45,'lead':.55,'ch':.65},name)
    boss('boss1',148,40,['40:2 40:1 40:1 43:2 40:2 40:1 40:1 46:2 45:2 43:2','40:2 40:1 40:1 43:2 40:2 47:3 46:3 43:2','40:2 40:1 40:1 43:2 40:2 40:1 40:1 46:2 45:2 43:2','38:4 39:4 40:1 .:1 40:1 .:1 40:2 .:2'],
      ['64:4 67:2 71:2 70:4 67:4','64:4 67:2 71:2 74:6 .:2','76:4 74:2 71:2 70:4 67:4','66:4 67:4 71:8'],('x.x...x.x.x...x.','....x.......x...'))
    boss('boss2',172,38,['38:3 38:3 41:2 38:2 45:2 44:4','38:3 38:3 41:2 36:8','38:3 38:3 41:2 38:2 48:2 45:4','43:3 41:3 38:2 36:8'],
      ['62:6 65:2 69:8','67:3 65:3 62:2 60:8','62:6 69:2 74:8','72:3 69:3 67:2 69:8'],('x.....x...x.....','....x.......x...'),dnb=True)
    boss('boss3',156,36,['36:1 36:1 .:1 36:1 36:1 .:1 36:2 39:2 36:2 42:2 41:2','36:1 36:1 .:1 36:1 36:1 .:1 36:2 44:4 43:4','36:1 36:1 .:1 36:1 36:1 .:1 36:2 39:2 36:2 46:2 44:2','35:4 .:2 35:2 36:1 36:1 36:1 36:1 36:4'],
      ['72:3 71:3 67:2 68:4 63:4','60:3 63:3 67:2 72:8','75:3 74:3 72:2 71:4 67:4','68:4 71:4 72:8'],('x.x.x...x.x.x.x.','....x.......x..x'),choir=True)
    # title: slow synthwave
    s=Song(100,16); pr=[(57,'m'),(53,'M'),(60,'M'),(55,'M')]
    for b in range(16):
        r,q=pr[(b//1)%4]
        s.dr(b,'kick','x.......x.......'); s.dr(b,'clap','....x.......x...',.8); s.dr(b,'hat','..x...x...x...x.')
        for i in range(8): s.n('bass','bass',b*16+i*2,r-24,1.8,.7)
        for k in CH[q]: s.n('pad','pad',b*16,r+k,15.5,.5)
        for i in range(16): s.n('arp','pluck',b*16+i,r+12+CH[q][i%3]+12*(i%4==0),1,.3,.4*(-1)**i)
        if b>=4: s.seq('lead','lead',b,['76:6 74:2 72:4 71:4','69:6 72:2 76:8','79:6 76:2 74:4 72:4','74:10 71:6'][b%4],.5)
    s.fx('arp',3,.4,1.4);s.fx('lead',3,.4,1.6);s.fx('pad',0,0,1.5);s.duck('pad',8,.4); s.out({'dr_kick':.9,'dr_clap':.6,'dr_hat':.4,'bass':.5,'pad':.9,'arp':.6,'lead':.5},'title',.16)
    # garage: lo-fi
    s=Song(82,16); pr=[(53,(0,4,7,11,14)),(52,(0,3,7,10,14)),(50,(0,3,7,10,14)),(55,(0,4,7,10,14))]
    for b in range(16):
        r,c=pr[b%4]; s.dr(b,'kick','x.....x..x......',.8); s.dr(b,'snare','....x.......x...',.45); s.dr(b,'hat','x.x.x.x.x.x.x.xo',.5)
        for k in c: s.n('ep','ep',b*16+.2,r+k,9,.35); s.n('ep','ep',b*16+10,r+k,5,.25)
        s.seq('bass','ep',b,f'{r-12}:6 {r-12}:3 {r-5}:4 {r-12}:3',1); s.seq('lead','ep',b,['76:4 74:2 72:2 69:8','71:4 74:4 67:8','72:2 74:2 77:4 76:8','74:6 71:2 67:8'][b%4],.45)
    s.fx('ep',0,0,1);s.fx('lead',3,.4,1.5); s.out({'dr_kick':.8,'dr_snare':.6,'dr_hat':.25,'ep':.9,'bass':.8,'lead':.8},'garage',.13)
# ---- effects
def T(d): return np.arange(int(d*SR))/SR
def sweep(a,b,t,k=1): f=a+(b-a)*(t/t[-1])**k; return 2*np.pi*np.cumsum(f)/SR
def sfx():
    S={}; t=T(.22); S['slash1']=bp(nz(len(t)),1800,9000)*np.exp(-((t-.05)/.045)**2)*1.2+np.sin(sweep(2600,900,t))*np.exp(-t/.05)*.12
    S['slash2']=bp(nz(len(t)),1100,7000)*np.exp(-((t-.06)/.05)**2)*1.3; t=T(.35); S['slash3']=bp(nz(len(t)),700,6000)*np.exp(-((t-.09)/.07)**2)*1.5
    t=T(.25); S['hit1']=np.tanh((np.sin(sweep(220,60,t,.5))*np.exp(-t/.06)+hp(nz(len(t)),1500)*np.exp(-t/.03)*.8)*1.8); t=T(.4); S['hit2']=np.tanh((np.sin(sweep(160,38,t,.5))*np.exp(-t/.12)+bp(nz(len(t)),600,5000)*np.exp(-t/.06))*2)
    t=T(.6); S['parry']=sum(np.sin(2*np.pi*f*t)*np.exp(-t/d) for f,d in((2130,.16),(3370,.12),(5210,.08),(1240,.1)))*.3+hp(nz(len(t)),4000)*np.exp(-t/.012)*.6
    t=T(1.1); S['perfect']=sum(np.sin(2*np.pi*f*t)*np.exp(-t/d) for f,d in((1760,.4),(2640,.35),(3520,.3),(5280,.2)))*.24+np.sin(sweep(120,40,t,.5))*np.exp(-t/.15)*.7
    t=T(.3); S['dodge']=bp(nz(len(t)),500,2600)*np.sin(np.pi*t/t[-1])**2*.9; t=T(.9); S['boom']=np.tanh((np.sin(sweep(110,28,t,.4))*np.exp(-t/.28)*1.4+lp(nz(len(t)),1400)*np.exp(-t/.16))*2)
    t=T(.5); S['laser']=np.sign(np.sin(sweep(1500,180,t,.6)))*np.exp(-t/.17)*.4; t=T(.16); S['shot']=np.tanh((np.sin(sweep(900,120,t,.5))+nz(len(t))*.5)*2)*np.exp(-t/.04)*.6
    t=T(1.0); f=62; k=np.round(f*1.0)/1.0; S['engine']=np.tanh(sum(np.sin(2*np.pi*k*m*t+m*m)*a for m,a in((1,.7),(2,1),(3,.5),(4,.7),(6,.4),(8,.3),(11,.15)))*.8)*.6
    n=len(T(.6)); x=nz(n*2); y=bp(x,900,2600)[n//2:n//2+n]; w=np.linspace(0,1,2000); y[:2000]=y[:2000]*w+bp(x,900,2600)[n//2+n:n//2+n+2000]*(1-w); S['screech']=y*(1+.4*np.sin(2*np.pi*20/ .6*.6*T(.6)[:n]))*.8+np.sin(2*np.pi*1100*T(.6)[:n])*.12
    t=T(1.0); S['nitro']=(bp(nz(len(t)),300,5000)*.8+np.sin(sweep(90,420,t))*.4)*np.minimum(t/.04,1)*np.exp(-t/.4); t=T(.7); S['crash']=np.tanh((nz(len(t))*np.exp(-t/.12)+np.sin(sweep(140,40,t,.5))*np.exp(-t/.12)+sum(np.sin(2*np.pi*f*t)*np.exp(-t/.14) for f in(830,1370,2210))*.25)*1.7)
    t=T(.35); S['whoosh']=bp(nz(len(t)),300,1800)*np.exp(-((t-.14)/.08)**2)*1.3; t=T(.32); S['coin']=(np.sign(np.sin(2*np.pi*np.where(t<.07,1318,1976)*t))*.25)*np.exp(-t/.13)
    t=T(.06); S['uimove']=np.sin(2*np.pi*1400*t)*np.exp(-t/.015)*.5; t=T(.2); S['uiok']=np.sin(2*np.pi*np.where(t<.06,880,1320)*t)*np.exp(-t/.08)*.5; S['uiback']=np.sin(2*np.pi*np.where(t<.06,880,587)*t)*np.exp(-t/.08)*.5
    t=T(.3); S['beep']=np.sin(2*np.pi*660*t)*np.exp(-t/.12)*.6; t=T(.7); S['go']=(np.sin(2*np.pi*1320*t)+.5*np.sin(2*np.pi*1980*t))*np.exp(-t/.25)*.45
    t=T(1.7); S['thud']=np.tanh((np.sin(sweep(86,40,t,.25))*np.exp(-t/.5)*1.5+lp(nz(len(t)),300)*np.exp(-t/.08)*2)*1.6)*.95
    def horn(f,d): t=T(d); return np.tanh(sum(saw(f*r,len(t)) for r in(1,1.26,1.5))*.9)*np.minimum(t/.01,1)*np.minimum((t[-1]-t)/.03,1)*.55
    S['airhorn']=np.concatenate([horn(470,.13),np.zeros(1200),horn(470,.13),np.zeros(1200),horn(470,.6)])
    t=T(.12); S['like']=np.sin(sweep(500,1500,t))*np.exp(-t/.05)*.7; t=T(.35); S['ping']=(np.sin(2*np.pi*1568*t)+.6*np.sin(2*np.pi*2093*t)*(t>.08))*np.exp(-t/.12)*.4
    t=T(.8); S['slice']=hp(nz(len(t)),2500)*np.exp(-t/.05)*.8+np.sin(sweep(3800,1500,t))*np.exp(-t/.2)*.25+np.sin(2*np.pi*70*t)*np.exp(-t/.1)*.6
    t=T(1.2); S['charge']=np.sign(np.sin(sweep(80,900,t,1.6)))*.2*np.minimum(t/.1,1)*np.minimum((t[-1]-t)/.05,1); t=T(.8); S['alarm']=np.sign(np.sin(2*np.pi*np.where((t*5).astype(int)%2,740,988)*t))*.22
    w=[]; 
    for f,d in((311,.28),(294,.28),(277,.28),(261,.8)): t=T(d); w.append(np.tanh(saw(f*.5*1,len(t))*(1.2)+0)*np.minimum(t/.02,1)*np.exp(-t/(d*1.2))*(1+.3*np.sin(2*np.pi*6*t))*.6)
    S['womp']=lp(np.concatenate(w),1400); t=T(1.4); S['cricket']=np.sin(2*np.pi*4300*t)*(np.sin(2*np.pi*32*t)>0)*(np.sin(2*np.pi*2.2*t)>.2)*.3
    t=T(1.6); S['win']=sum(np.concatenate([np.zeros(int(i*.09*SR)),note('lead',m,.7)])[:len(t)] if len(np.concatenate([np.zeros(int(i*.09*SR)),note('lead',m,.7)]))>=len(t) else np.pad(np.concatenate([np.zeros(int(i*.09*SR)),note('lead',m,.7)]),(0,len(t)-len(np.concatenate([np.zeros(int(i*.09*SR)),note('lead',m,.7)])))) for i,m in enumerate((69,73,76,81)))*.4
    return S
VO=[('v_bruh','bruh',30,110),('v_skill','skill issue',45,140),('v_cook','let him cook',35,150),('v_drift','nice drift',60,170),('v_side','why are we sideways',70,180),('v_67','six seven',60,170),('v_grass','touch grass',35,140),('v_aura','aura plus one thousand',25,150),('v_dead','you died. how embarrassing',45,150),('v_cat','cat.',50,130),('v_fish','fish.',20,110),('v_bread','bread.',60,110),('v_yeet','yeet',75,140),('v_brakes','no brakes detected',50,170),('v_blade','blade mode',20,140),('v_parry','perfect parry',50,170),('v_title','drift blade',15,120),('v_l','that is an L',45,150),('v_w','massive W',55,150),('v_noodle','the noodles are getting cold',70,170),('v_ratio','ratio',40,130),('v_rip','data rip',25,140),('v_sheesh','sheeeesh',70,110),('v_ohio','only in ohio',40,150),('v_door','this is a door',50,150),('v_wall','congratulations. you found the wall',50,165),('v_cancel','cancelled',20,130),('v_duck','the duck requires tax',45,160)]
def voices():
    S={}
    for i,(n,t,p,sp) in enumerate(VO):
        subprocess.check_call(['espeak-ng','-v','en-us+f3' if p>55 else 'en-us+m3','-p',str(p),'-s',str(sp),'-a','180','-w','/tmp/_v.wav',t])
        w=wave.open('/tmp/_v.wav'); x=np.frombuffer(w.readframes(w.getnframes()),np.int16)/32768; r=w.getframerate(); x=np.interp(np.arange(int(len(x)*SR/r))/SR*r,np.arange(len(x)),x)
        i0=np.where(abs(x)>.01)[0]; x=x[max(0,i0[0]-200):i0[-1]+1500]; tt=np.arange(len(x))/SR; y=np.tanh(hp(x,180)*(1+.25*np.sign(np.sin(2*np.pi*90*tt)))*3.2)*.85; d=int(.07*SR); y=np.concatenate([y,np.zeros(d*3)])
        for k in(1,2): y[d*k:]+=y[:-d*k]*.22**k
        S[n]=y
    return S
if __name__=='__main__':
    subprocess.check_call(['gcc','-O2','-w','-o','/tmp/adpcm',f'{ROOT}/tools/adpcm.c']); os.makedirs(f'{ROOT}/romfs',exist_ok=True)
    make_music(); S=sfx(); S.update(voices()); R2=24000; names=list(S); data=b''; tab=[]
    for n in names:
        x=S[n]; x=lp(x,11000) if n not in('engine','screech') else x; m=int(len(x)*R2/SR); y=np.interp(np.arange(m)*SR/R2,np.arange(len(x)),x); pk=abs(y).max(); y=y/pk*(.9 if n[0:2]=='v_' or pk>.8 else max(pk,.35)); y=np.int16(np.clip(y,-1,1)*32000); tab.append((len(data)//2,len(y))); data+=y.tobytes()
    open(f'{ROOT}/romfs/sfx.bin','wb').write(struct.pack('<II',0x5846564B,len(names))+b''.join(struct.pack('<II',*t) for t in tab)+data)
    open(f'{ROOT}/source/sfx_ids.h','w').write('// Generated by tools/gen_audio.py\nenum { '+', '.join('S_'+n.upper() for n in names)+', S_COUNT };\n#define SFX_RATE 24000\n')
    print(len(names),'sounds',len(data))
