"""Solve the continuous linearized physical MNA equations, no time-step filter."""
import sys, struct, json, numpy as np
from scipy.sparse import csc_matrix
from scipy.sparse.linalg import spsolve
def main():
    with open(sys.argv[1],'rb') as f:
        n,out,minus=struct.unpack('=iii',f.read(12))
        fullscale,scale,eps=struct.unpack('=ddd',f.read(24))
        G=np.fromfile(f,count=n*n,dtype=np.float64).reshape(n,n)
        b0=np.fromfile(f,count=n,dtype=np.float64)
        G1=np.fromfile(f,count=n*n,dtype=np.float64).reshape(n,n)
        b1=np.fromfile(f,count=n,dtype=np.float64)
    C=(G1-G)/scale;bc=(b1-b0)/scale
    # Report raw analog transfer, differential output / normalized source.
    result=[]
    for hz in (20,50,100,200,500,1000,2000,5000,10000,15000,20000):
        w=2*np.pi*hz
        y=spsolve(csc_matrix(G+1j*w*C),b0+1j*w*bc)
        value=(y[out]-y[minus])/fullscale
        result.append(dict(hz=hz,gain_dB=float(20*np.log10(abs(value))),phase_deg=float(np.angle(value,deg=True))))
    print(json.dumps(result,indent=2))
if __name__=='__main__':main()
