"""Small modelling kit: every function adds one closed, smooth shell to a model. x right, y up, z forward, metres."""
import numpy as np, math, struct, ctypes, os
V=lambda *a: np.array(a,float)
GLOSS,METAL,CLOTH,SKIN,GLASS,EMIT,RUBBER,HAIR=range(8)
def norm(v): v=np.asarray(v,float); return v/np.maximum(np.linalg.norm(v,axis=-1,keepdims=True),1e-9)
def hx(h): return V((h>>16)&255,(h>>8)&255,h&255)
def rotx(a): c,s=math.cos(a),math.sin(a); return np.array([[1,0,0],[0,c,s],[0,-s,c]])      # + tips forward up
def roty(a): c,s=math.cos(a),math.sin(a); return np.array([[c,0,s],[0,1,0],[-s,0,c]])
def rotz(a): c,s=math.cos(a),math.sin(a); return np.array([[c,-s,0],[s,c,0],[0,0,1]])
class Model:
    def __init__(s,name,J=None): s.name=name; s.J=J or []; s.sh=[]; s.q=1.0
    def add(s,P,T,col,mat=GLOSS,bone=0,group=0,crease=55,bone2=None,w=None,ao=1.0):
        """P (n,3), T (m,3). bone or a pair with weight function w(P) = share of the second bone. col: colour or f(P,N)"""
        s.sh.append(dict(P=np.asarray(P,float),T=np.asarray(T,int),col=col,mat=mat,b=bone,b2=bone if bone2 is None else bone2,w=w,g=group,crease=crease,ao=ao)); return s.sh[-1]
    def seg(s,n,lo=3): return max(lo,int(round(n*s.q)))
    # ---- shapes
    def loft(s,st,col,seg=14,n=2.0,cap=(1,1),up=V(0,0,1),**k):
        """st: list of (centre, rx, rz[, exponent]); rings follow the path. cap: 0 flat, 1 round"""
        seg=s.seg(seg,5); C=np.array([a[0] for a in st],float); Rx=np.array([a[1] for a in st],float); Rz=np.array([a[2] for a in st],float); E=np.array([a[3] if len(a)>3 else n for a in st],float)
        m=len(C); Tn=norm(np.gradient(C,axis=0)) if m>2 else norm(np.repeat([C[-1]-C[0]],m,0))
        def caps(i,sg):
            r=min(Rx[i],Rz[i])*.75; o=[]
            for a in ((.5,.85) if s.q>.6 else (.6,)): o.append((C[i]+sg*Tn[i]*r*a,Rx[i]*math.sqrt(1-a*a),Rz[i]*math.sqrt(1-a*a),E[i],Tn[i]))
            o.append((C[i]+sg*Tn[i]*r,0,0,E[i],Tn[i])); return o
        R=[(C[i],Rx[i],Rz[i],E[i],Tn[i]) for i in range(m)]
        R=(caps(0,-1)[::-1] if cap[0] else [(C[0],0,0,E[0],Tn[0])])+R+(caps(-1,1) if cap[1] else [(C[-1],0,0,E[-1],Tn[-1])])
        P=[];T=[];rows=[]
        for c,a,b,e,t in R:
            z=norm(up-t*np.dot(up,t)); 
            if np.linalg.norm(up-t*np.dot(up,t))<.05: z=norm(V(0,1,0)-t*t[1])
            x=np.cross(z,t); 
            if a==0: rows.append([len(P)]); P.append(c); continue
            r=[]; 
            for j in range(seg): th=2*math.pi*j/seg; cs,sn=math.cos(th),math.sin(th); r.append(len(P)); P.append(c+x*a*math.copysign(abs(cs)**(2/e),cs)+z*b*math.copysign(abs(sn)**(2/e),sn))
            rows.append(r)
        for A,B in zip(rows,rows[1:]):
            for j in range(seg):
                j2=(j+1)%seg
                if len(A)==1: T.append((A[0],B[j],B[j2]))
                elif len(B)==1: T.append((A[j],B[0],A[j2]))
                else: T+= [(A[j],B[j],B[j2]),(A[j],B[j2],A[j2])]
        return s.add(P,T,col,**k)
    def tube(s,pts,rad,col,seg=8,flat=1.0,smooth=1,**k):
        """a strand: control points are splined, radius may be a list"""
        pts=np.array(pts,float); rad=np.broadcast_to(np.array(rad,float),(len(pts),)) if np.ndim(rad)==0 else np.array(rad,float)
        n=max(2,s.seg((len(pts)-1)*smooth*2+1)) if smooth else len(pts); t=np.linspace(0,len(pts)-1,n); P=np.array([_cr(pts,x) for x in t]); r=np.interp(t,range(len(rad)),rad)
        return s.loft([(p,max(a,.0008),max(a*flat,.0008)) for p,a in zip(P,r)],col,seg=seg,**k)
    def ball(s,c,r,col,seg=16,rings=10,n=2.0,R=None,f=None,**k):
        r=np.broadcast_to(np.array(r,float),(3,)); seg=s.seg(seg,6); rings=s.seg(rings,4); P=[V(0,-1,0)]; 
        for i in range(1,rings):
            a=-math.pi/2+math.pi*i/rings
            for j in range(seg): b=2*math.pi*j/seg; p=lambda x:math.copysign(abs(x)**(2/n),x); P.append(V(p(math.cos(a))*p(math.cos(b)),p(math.sin(a)),p(math.cos(a))*p(math.sin(b))))
        P.append(V(0,1,0)); T=[]; I=lambda i,j:1+(i-1)*seg+j%seg; e=len(P)-1
        for j in range(seg):
            T.append((0,I(1,j),I(1,j+1))); T.append((e,I(rings-1,j+1),I(rings-1,j)))
            for i in range(1,rings-1): T+=[(I(i,j),I(i+1,j),I(i+1,j+1)),(I(i,j),I(i+1,j+1),I(i,j+1))]
        P=np.array(P)*r; 
        if f: P=np.array([f(p) for p in P])
        if R is not None: P=P@np.asarray(R).T
        return s.add(P+np.array(c,float),T,col,**k)
    def rbox(s,c,h,col,r=.03,seg=2,mid=1,R=None,f=None,**k):
        """rounded box; f deforms points given in box space"""
        h=np.array(h,float); r=min(r,h.min()*.999); seg=2 if s.q>.6 else 1
        def ax(H): 
            e=[H-r+r*math.sin(math.pi/2*i/seg) for i in range(seg+1)] if seg>1 else [H-r,H]; m=[(H-r)*(2*i/mid-1) for i in range(1,mid)]; return np.array([-v for v in e[::-1]]+m+e)
        A=[ax(v) for v in h]; P=[];T=[]
        for a in range(3):
            b,d=(a+1)%3,(a+2)%3
            for sg in(-1,1):
                o=len(P); B,D=A[b],A[d]
                for u in B:
                    for v in D: q=np.zeros(3); q[a]=sg*h[a]; q[b]=u; q[d]=v; i=np.clip(q,-(h-r),h-r); w=q-i; P.append(i+norm(w)*r)
                for i in range(len(B)-1):
                    for j in range(len(D)-1): x=o+i*len(D)+j; q4=(x,x+len(D),x+len(D)+1,x+1); q4=q4 if sg>0 else q4[::-1]; T+=[(q4[0],q4[1],q4[2]),(q4[0],q4[2],q4[3])]
        P=np.array(P); 
        if f: P=np.array([f(p) for p in P])
        if R is not None: P=P@np.asarray(R).T
        return s.add(P+np.array(c,float),T,col,**k)
    def lathe(s,prof,col,seg=20,c=(0,0,0),R=None,**k):
        """prof: (radius, height) from bottom to top, turned round y; R turns the result"""
        seg=s.seg(seg,8); P=[];rows=[];T=[]
        for r,y in prof:
            if r<1e-5: rows.append([len(P)]); P.append(V(0,y,0)); continue
            rows.append(list(range(len(P),len(P)+seg))); P+=[V(r*math.cos(2*math.pi*j/seg),y,r*math.sin(2*math.pi*j/seg)) for j in range(seg)]
        for A,B in zip(rows,rows[1:]):
            for j in range(seg):
                q=(j+1)%seg
                if len(A)==1 and len(B)==1: continue
                if len(A)==1: T.append((A[0],B[j],B[q]))
                elif len(B)==1: T.append((A[j],B[0],A[q]))
                else: T+=[(A[j],B[j],B[q]),(A[j],B[q],A[q])]
        P=np.array(P); 
        if R is not None: P=P@np.asarray(R).T
        k.setdefault('crease',40); return s.add(P+np.array(c,float),T,col,**k)
    def ring(s,c,R0,r,col,seg=20,seg2=6,R=None,flat=1.0,arc=(0,2*math.pi),**k):
        seg=s.seg(seg,8); full=abs(arc[1]-arc[0]-2*math.pi)<1e-6; pts=[]; P=[];T=[]; n=seg if full else seg+1
        for i in range(n):
            a=arc[0]+(arc[1]-arc[0])*i/seg
            for j in range(seg2): b=2*math.pi*j/seg2; q=R0+r*math.cos(b); P.append(V(q*math.cos(a),r*flat*math.sin(b),q*math.sin(a)))
        for i in range(seg):
            for j in range(seg2): a,b,c2,d=i*seg2+j,((i+1)%n)*seg2+j,((i+1)%n)*seg2+(j+1)%seg2,i*seg2+(j+1)%seg2; T+=[(a,c2,b),(a,d,c2)]
        if not full:
            for i0,fl in((0,0),(seg,1)):
                for j in range(1,seg2-1): t=(i0*seg2,i0*seg2+j,i0*seg2+j+1); T.append(t if not fl else t[::-1])
        P=np.array(P)
        if R is not None: P=P@np.asarray(R).T
        return s.add(P+np.array(c,float),T,col,**k)
    def plate(s,f,nu,nv,th,col,edge=.35,**k):
        """a curved armour plate: f(u,v) for u,v in 0..1 is the middle surface, th its thickness; the rim is bevelled"""
        nu=s.seg(nu,2);nv=s.seg(nv,2); U=np.linspace(0,1,nu+1);W=np.linspace(0,1,nv+1); G=np.array([[f(u,v) for v in W] for u in U],float)
        du=np.gradient(G,axis=0);dv=np.gradient(G,axis=1); N=norm(np.cross(dv,du)); m=G.reshape(-1,3).mean(0)
        cu=G+N*th/2; lo=G-N*th/2; I=lambda i,j:i*(nv+1)+j; K=(nu+1)*(nv+1)
        # outer face pulled in a little at the rim, so that the edge catches light
        sh=G.copy(); e=edge*th*2; 
        def pull(A):
            B=A.copy(); B[0]+=norm(A[1]-A[0])*e; B[-1]+=norm(A[-2]-A[-1])*e; B[:,0]+=norm(A[:,1]-A[:,0])*e; B[:,-1]+=norm(A[:,-2]-A[:,-1])*e; return B
        P=np.concatenate([pull(cu).reshape(-1,3),G.reshape(-1,3),pull(lo).reshape(-1,3)]); T=[]
        for i in range(nu):
            for j in range(nv): a,b,c,d=I(i,j),I(i+1,j),I(i+1,j+1),I(i,j+1); T+=[(a,c,b),(a,d,c)]; T+=[(2*K+a,2*K+b,2*K+c),(2*K+a,2*K+c,2*K+d)]
        rim=[I(i,0) for i in range(nu)]+[I(nu,j) for j in range(nv)]+[I(i,nv) for i in range(nu,0,-1)]+[I(0,j) for j in range(nv,0,-1)]
        for a,b in zip(rim,rim[1:]+rim[:1]): T+=[(a,b,K+b),(a,K+b,K+a),(K+a,K+b,2*K+b),(K+a,2*K+b,2*K+a)]
        k.setdefault('crease',38); return s.add(P,_fix(P,T),col,**k)
    def sharp(s,q):
        """pattern colours are taken per triangle, so stripes keep crisp borders"""
        q['sharp']=1; q['keep']=1; return q
    def extrude(s,poly,d,col,bev=.0,O=(0,0,0),X=(1,0,0),Y=(0,1,0),sharp=False,**k):
        """flat outline (x,y) with thickness 2d along X x Y; bev insets the faces; sharp makes the faces meet like a blade"""
        p=np.array(poly,float); 
        if _area(p)<0: p=p[::-1]
        n=len(p); X,Y=norm(X),norm(Y); Z=np.cross(X,Y); a=p-np.roll(p,1,0); b=np.roll(p,-1,0)-p; na=norm(np.stack([a[:,1],-a[:,0]],1)); nb=norm(np.stack([b[:,1],-b[:,0]],1)); m=norm(na+nb); cs=np.maximum((m*na).sum(1),.4); ins=p-m*(bev/cs)[:,None]
        T0=_ears(ins); L=[]; 
        def put(q,z): return np.array(O,float)+q[:,:1]*X+q[:,1:]*Y+z*Z
        P=np.concatenate([put(ins,d),put(p,d*(.35 if bev else 1)),put(p,-d*(.35 if bev else 1)),put(ins,-d)]); T=[(i,j,l) for i,j,l in T0]+[(3*n+i,3*n+l,3*n+j) for i,j,l in T0]
        for i in range(n):
            j=(i+1)%n
            for r in range(3): a0,b0,c0,d0=r*n+i,r*n+j,(r+1)*n+j,(r+1)*n+i; T+=[(a0,c0,b0),(a0,d0,c0)]
        k.setdefault('crease',25); return s.add(P,_fix(P,T),col,**k)
    def xform(s,shells,R=np.eye(3),t=(0,0,0),about=(0,0,0)):
        for q in shells: q['P']=(q['P']-np.array(about))@np.asarray(R).T+np.array(about)+np.array(t)
    def mirror(s,shells,bmap=None):
        o=[]
        for q in shells:
            P=q['P']*V(-1,1,1); col=q['col']; w=q['w']; c2=(lambda P,N,col=col:col(P*V(-1,1,1),N*V(-1,1,1))) if callable(col) else col; b=lambda x:bmap.get(x,x) if bmap else x
            def w2(P,w=w):
                r=w(P*V(-1,1,1)); return (b(r[0]),b(r[1]),r[2]) if isinstance(r,tuple) else r
            if not w: w2=None
            o.append(s.add(P,q['T'][:,::-1],c2,q['mat'],b(q['b']),-q['g'] if q['g'] else 0,q['crease'],b(q['b2']),w2,q['ao']))
        return o
    # ---- output
    def build(s,ao=40,dist=.28,strength=.85,keep=1.0):
        """keep: share of the triangles that survives simplification"""
        VP=[];VN=[];VC=[];VM=[];VB=[];TR=[];TG=[]; off=0
        for si,q in enumerate(s.sh):
            P,T=q['P'],q['T']; P,inv=np.unique(np.round(P,5),axis=0,return_inverse=True); T=inv.reshape(-1)[T]; T=T[(T[:,0]!=T[:,1])&(T[:,1]!=T[:,2])&(T[:,0]!=T[:,2])]
            k2=q.get('keep',keep)
            if k2<1 and len(T)>40:
                import fast_simplification as F; P,T=F.simplify(P.astype(np.float32),T.astype(np.int32),target_reduction=1-max(k2,24/len(T)),agg=3); P=P.astype(float)
            fn=np.cross(P[T[:,1]]-P[T[:,0]],P[T[:,2]]-P[T[:,0]]); ar=np.linalg.norm(fn,axis=1); T=T[ar>1e-10]; fn=fn[ar>1e-10]; un=norm(fn); cth=math.cos(math.radians(q['crease']))
            vol=np.einsum('ij,ij->i',P[T[:,0]]-P.mean(0),fn).sum()
            if vol<0: T=T[:,::-1]; fn=-fn; un=-un
            adj=[[] for _ in P]; 
            for f,t in enumerate(T):
                for v in t: adj[v].append(f)
            key={}; vp=[];vn=[];vf=[]; nt=np.empty_like(T)
            for f,t in enumerate(T):
                for c,v in enumerate(t):
                    fs=[g for g in adj[v] if un[g]@un[f]>cth]; m=norm(sum(fn[g]/max(np.linalg.norm(fn[g])**.5,1e-6) for g in fs)); fc=tuple(np.round(q['col'](P[t].mean(0),un[f]))) if q.get('sharp') else None; hit=next((i for i in key.get((v,fc),()) if vn[i]@m>.978),None)
                    if hit is None: hit=len(vp); key.setdefault((v,fc),[]).append(hit); vp.append(P[v]); vn.append(m); vf.append(fc)
                    nt[f,c]=hit
            vp=np.array(vp);vn=np.array(vn); col=q['col']; col=np.array(vf,float) if q.get('sharp') else np.array([col(p,n) for p,n in zip(vp,vn)],float) if callable(col) else np.repeat([np.array(col,float)],len(vp),0)
            bw=[]
            for p in vp:
                x=q['w'](p) if q['w'] else 0
                bw.append((int(x[0]),int(x[1]),min(1,max(0,x[2]))) if isinstance(x,tuple) else (q['b'],q['b2'],min(1,max(0,x))))
            VP.append(vp);VN.append(vn);VC.append(col); VM+= [(q['mat'],q['ao'],si)]*len(vp); VB+=bw; TR.append(nt+off); TG+=[q['g']]*len(nt); off+=len(vp)
        P=np.concatenate(VP);N=np.concatenate(VN);C=np.concatenate(VC);T=np.concatenate(TR);G=np.array(TG); M=np.array(VM,float)
        A=np.ones(len(P),np.float32)
        if ao:
            L=ctypes.CDLL('/tmp/ao.so'); p=np.ascontiguousarray(P,np.float32);n=np.ascontiguousarray(N,np.float32);t=np.ascontiguousarray(P[T].reshape(-1),np.float32); F=ctypes.POINTER(ctypes.c_float); L.bake(p.ctypes.data_as(F),n.ctypes.data_as(F),len(P),t.ctypes.data_as(F),len(T),ao,ctypes.c_float(dist),A.ctypes.data_as(F))
        k=1-(1-A)*strength*M[:,1]; k=np.where(M[:,0]==EMIT,1,k); C=C*k[:,None]
        order=np.argsort(G,kind='stable'); T=T[order]; G=G[order]; s.stat=(len(P),len(T)); vb=bytearray()
        for i in range(len(P)): n=np.clip(np.round(N[i]*127),-127,127).astype(int); c=np.clip(np.round(C[i]),0,255).astype(int); b=VB[i]; vb+=struct.pack('<3f4b4B4B',*P[i],*n,int(M[i,0]),*c,255,b[0],b[1],int(round(b[2]*255)),int(M[i,2])%256)
        gr=[]; 
        for g in dict.fromkeys(G.tolist()): ix=np.where(G==g)[0]; gr.append((int(ix[0])*3,len(ix)*3,g if g>=0 else 8-g))
        return struct.pack('<16sIIII',s.name.encode(),len(P),len(T)*3,len(gr),len(s.J))+struct.pack('<%df'%len(s.J),*s.J)+b''.join(struct.pack('<IIi',*g) for g in gr)+bytes(vb)+T.astype('<u2').tobytes()+(b'\0\0' if len(T)%2 else b'')
def _cr(p,x):
    i=min(int(x),len(p)-2); t=x-i; a=p[max(i-1,0)];b=p[i];c=p[i+1];d=p[min(i+2,len(p)-1)]; return .5*((2*b)+(c-a)*t+(2*a-5*b+4*c-d)*t*t+(3*b-a-3*c+d)*t**3)
def _area(p): return .5*np.sum(p[:,0]*np.roll(p[:,1],-1)-np.roll(p[:,0],-1)*p[:,1])
def _ears(p):
    I=list(range(len(p))); T=[]; cr=lambda a,b,c:(p[b][0]-p[a][0])*(p[c][1]-p[a][1])-(p[b][1]-p[a][1])*(p[c][0]-p[a][0]); g=0
    while len(I)>3 and g<4000:
        ok=False
        for k in range(len(I)):
            a,b,c=I[k-1],I[k],I[(k+1)%len(I)]; g+=1
            if cr(a,b,c)<=1e-12: continue
            if any(cr(a,b,q)>=0 and cr(b,c,q)>=0 and cr(c,a,q)>=0 for q in I if q not in(a,b,c)): continue
            T.append((a,b,c)); I.pop(k); ok=True; break
        if not ok: I.pop(0)
    if len(I)==3: T.append(tuple(I))
    return T
def _fix(P,T): return np.array(T,int)
def ss(a,b,x): t=min(1,max(0,(x-a)/(b-a))); return t*t*(3-2*t)
def grad(a,b,f): return lambda P,N:(lambda t:np.asarray(a)*(1-t)+np.asarray(b)*t)(min(1,max(0,f(P))))
