"""Extract stable reduced linear dynamics from the actual physical Jacobian.

Uses complex vector fitting, with a stable-pole check and independently
sampled complex response validation. Poles in rad/s, residues in rad/s;
the C++ realization uses the same BDF2 as the full physical solver.
"""
import sys,json,struct
from pathlib import Path
import numpy as np
from scipy.sparse import csc_matrix
from scipy.sparse.linalg import spsolve

def read(p):
 with open(p,'rb') as f:
    n,out,minus=struct.unpack('=iii',f.read(12))
    full,scale,eps=struct.unpack('=ddd',f.read(24))
    G=np.fromfile(f,count=n*n).reshape(n,n); b=np.fromfile(f,count=n)
    G1=np.fromfile(f,count=n*n).reshape(n,n); b1=np.fromfile(f,count=n)
 return G,(G1-G)/scale,b,(b1-b)/scale,full,out,minus

def response(p,nodes,hz):
 G,C,b,bc,full,out,minus=read(p)
 rows=[]
 for f in hz:
    s=2j*np.pi*f; v=spsolve(csc_matrix(G+s*C),b+s*bc)
    u=v[nodes['vcaac']]/full
    det=v[nodes['rmsac']]/full
    y=(v[out]-v[minus])/full
    rows.append((u,det,y/u))
 return np.array(rows)

# Complex SK/vector fitting. Conjugate data are included, and final
# residues are symmetrized by the real-system constraint.
def fit(f,h,order=12):
 scale=2*np.pi*1000
 s=1j*f/1000
 s=np.r_[s,np.conj(s)]; h=np.r_[h,np.conj(h)]
 w=1/np.maximum(abs(h),np.max(abs(h))*1e-3)
 p=-np.geomspace(.002,1000,order).astype(complex)
 def ls(A,b):
    cols=np.linalg.norm(A,axis=0);return np.linalg.lstsq(A/cols,b,rcond=1e-12)[0]/cols
 for i in range(10):
    D=1/(s[:,None]-p)
    A=np.c_[D,np.ones(len(s)),-h[:,None]*D]
    sol=ls(A*w[:,None],h*w)
    new=np.linalg.eigvals(np.diag(p)-np.ones((len(p),1))*sol[order+1:])
    new=np.array(sorted((complex(-abs(x.real),x.imag) for x in new),key=lambda a:(a.real,a.imag)))
    p=new
 # symmetrize pole locations
 for k,z in enumerate(p):
    if abs(z.imag)<max(1e-7,1e-6*abs(z.real)):p[k]=z.real
    elif z.imag>0:
        n=np.argmin(abs(p-z.conjugate())); center=(z+p[n].conjugate())*.5
        p[k]=center;p[n]=center.conjugate()
 D=1/(s[:,None]-p); c=ls(np.c_[D,np.ones(len(s))]*w[:,None],h*w)
 d=c[-1].real; r=c[:-1].copy()
 for k,z in enumerate(p):
    if z.imag==0:r[k]=r[k].real
    elif z.imag>0:
        n=np.argmin(abs(p-z.conjugate()));center=(r[k]+r[n].conjugate())*.5
        r[k]=center;r[n]=center.conjugate()
 assert max(p.real)<0
 return {'direct':float(d),'poles':[[float(z.real*scale),float(z.imag*scale)] for z in p],
         'residues':[[float(z.real*scale),float(z.imag*scale)] for z in r]}
def evalfit(m,hz):
 p=np.array([complex(*a) for a in m['poles']])
 r=np.array([complex(*a) for a in m['residues']])
 return m['direct']+np.sum(r/(2j*np.pi*np.array(hz)[:,None]-p),axis=1)

def main():
 p=Path(sys.argv[1]); nodes={n:int(i) for i,n in map(str.split,Path(sys.argv[2]).read_text().splitlines())}
 f=np.geomspace(.2,300000,650); test=np.geomspace(20,20000,231)
 h=response(p,nodes,f); ht=response(p,nodes,test)
 result={}
 for i,k in enumerate(('audio_pre','detector_pre','audio_post')):
    best=None
    for order in (6,8,10,12,14,16,18):
        m=fit(f,h[:,i],order)
        q=evalfit(m,test);err=np.max(abs(q/ht[:,i]-1))
        if best is None or err<best[0]:best=(err,m)
        if err<.0003:break
    err,m=best;m['complex_relative_error_max_20_to_20k']=float(err)
    print(k,err,'order',len(m['poles']),flush=True);result[k]=m
 Path(sys.argv[3]).write_text(json.dumps(result,indent=2))
if __name__=='__main__':main()
