"""Makes finished models cheap for the graphics chip: triangle order for its small vertex cache, and a light version for the distance."""
import numpy as np, struct, ctypes, meshoptimizer as mo
VT=np.dtype([('p','<f4',3),('n','i1',3),('m','i1'),('c','u1',4),('b0','u1'),('b1','u1'),('w','u1'),('s','u1')])
def parse(b):
    nm,nv,ni,ng,nj=struct.unpack('<16sIIII',b[:32]); o=32; J=b[o:o+nj*4]; o+=nj*4; G=[struct.unpack('<IIi',b[o+i*12:o+i*12+12]) for i in range(ng)]; o+=ng*12
    return nm,J,G,np.frombuffer(b,VT,nv,o),np.frombuffer(b,'<u2',ni,o+nv*24).astype(np.uint32)
def pack(nm,J,parts,V):
    """parts: [(group id, indices)]; reorders triangles and vertices"""
    out=[];G=[];n=0
    for g,ix in parts:
        if not len(ix): continue
        d=np.zeros_like(ix); mo.optimize_vertex_cache_fifo(d,ix,len(ix),len(V),16) if CFIFO else mo.optimize_vertex_cache(d,ix,len(ix),len(V)); G.append((n,len(d),g)); out.append(d); n+=len(d)
    I=np.concatenate(out); order=list(dict.fromkeys(I.tolist())); mp=np.zeros(len(V),np.uint32); mp[order]=np.arange(len(order)); V=V[order]; I=mp[I]; assert len(V)<65535
    b=struct.pack('<16sIIII',nm,len(V),len(I),len(G),len(J)//4)+J+b''.join(struct.pack('<IIi',*g) for g in G)+V.tobytes()+I.astype('<u2').tobytes(); return b+b'\0'*(-len(b)%4)
CFIFO=False
def tidy(b,join=False):
    nm,J,G,V,I=parse(b); I=weld(V,I,.95,10) if join else I; return pack(nm,J,[(g,I[f:f+c].copy()) for f,c,g in G],V)
def weld(V,I,ang=.55,cd=40):
    """joins corners that differ only a little, so that far away models have few points"""
    key={}; mp=np.arange(len(V)); N=V['n']/127.; C=V['c'].astype(int); P=np.round(V['p'],4)
    for i in range(len(V)):
        k=(*P[i],V['m'][i],V['b0'][i],V['b1'][i]); L=key.setdefault(k,[])
        for j in L:
            if N[i]@N[j]>ang and abs(C[i]-C[j]).max()<cd: mp[i]=j; break
        else: L.append(i)
    return mp[I].astype(np.uint32)
def far(b,share,err=.03):
    nm,J,G,V,I=parse(b); I=weld(V,I); P=np.ascontiguousarray(V['p'],np.float32); A=np.ascontiguousarray(np.hstack([V['n']/127.,V['c'][:,:3]/255.]),np.float32); W=np.array([.35]*3+[.6]*3,np.float32); parts=[]
    for f,c,g in G:
        ix=I[f:f+c]; ix=ix.reshape(-1,3); ix=ix[(ix[:,0]!=ix[:,1])&(ix[:,1]!=ix[:,2])&(ix[:,0]!=ix[:,2])]; em=np.isin(V['m'][ix[:,0]],(4,5)); keep=ix[em].reshape(-1); ix=ix[~em].reshape(-1).copy(); d=np.zeros_like(ix)          # lights and glass stay whole
        Z=ctypes.c_size_t; k=mo.simplify_with_attributes(d,ix,P,A,W,index_count=Z(len(ix)),vertex_count=Z(len(P)),vertex_positions_stride=Z(12),vertex_attributes_stride=Z(24),attribute_count=Z(6),target_index_count=Z(max(36,int(len(ix)*share)//3*3)),target_error=ctypes.c_float(err),options=ctypes.c_uint(mo.SIMPLIFY_PRUNE)); parts.append((g,np.concatenate([d[:k],keep])))
    return pack(nm,J,parts,V)
