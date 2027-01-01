"""Physical differential port characterization from native MNA linearization.

The independent 1976 bridge measured 43.9k || 0.86nF at 1592Hz;
the nominal output specification is 25 ohms (review sample: 26.3).
Remove the external 2x100-ohm source and 600-ohm load analytically.
"""
import argparse
import json
import struct
from pathlib import Path
import numpy as np
from scipy.sparse import csc_matrix
from scipy.sparse.linalg import spsolve

def characterize(linearization, node_map):
    with open(linearization, 'rb') as f:
        n, out, minus = struct.unpack('=iii', f.read(12))
        fullscale, scale, eps = struct.unpack('=ddd', f.read(24))
        G = np.fromfile(f, dtype=np.float64, count=n*n).reshape(n,n)
        b0 = np.fromfile(f, dtype=np.float64, count=n)
        G1 = np.fromfile(f, dtype=np.float64, count=n*n).reshape(n,n)
        b1 = np.fromfile(f, dtype=np.float64, count=n)
    C, bc = (G1-G)/scale, (b1-b0)/scale
    nodes = {name: int(i) for i,name in
             (line.split() for line in Path(node_map).read_text().splitlines())}
    obs = np.zeros(n); obs[out] = 1; obs[minus] = -1
    rows = []
    for hz in (20,100,1000,1592,5000,10000,20000):
        w = 2*np.pi*hz
        A = csc_matrix(G+1j*w*C)
        v = spsolve(A,b0+1j*w*bc)
        vin = v[nodes['p35']]-v[nodes['p34']]
        yin = (fullscale-vin)/(200*vin)
        zl = obs@spsolve(A,obs)
        zo = 1/(1/zl-1/600)
        transfer = obs@v/fullscale
        rows.append(dict(hz=hz,
            input_parallel_R_ohm=float(1/yin.real),
            input_parallel_C_pF=float(yin.imag/w*1e12),
            input_abs_Z_ohm=float(abs(1/yin)),
            output_R_ohm=float(zo.real),output_X_ohm=float(zo.imag),
            output_abs_Z_ohm=float(abs(zo)),
            gain_dB=float(20*np.log10(abs(transfer))),
            phase_deg=float(np.angle(transfer,deg=True))))
    one = next(r for r in rows if r['hz']==1000)
    bridge = next(r for r in rows if r['hz']==1592)
    hwin = 1/(1/43900+2j*np.pi*1592*.86e-9)
    def err(x,y): return 100*(x/y-1)
    return dict(reference_source='Studio Sound Feb. 1976, pp. 40, 42; dbx 160/161 owner manual',
        response=rows,
        error_percent=dict(
            bridge_input_R=err(bridge['input_parallel_R_ohm'],43900),
            bridge_input_C=err(bridge['input_parallel_C_pF'],860),
            bridge_input_abs_Z=err(bridge['input_abs_Z_ohm'],abs(hwin)),
            nominal_output_abs_Z_1k=err(one['output_abs_Z_ohm'],25),
            review_output_abs_Z_1592=err(bridge['output_abs_Z_ohm'],26.3)))

def main():
    p=argparse.ArgumentParser()
    p.add_argument('linearization',type=Path)
    p.add_argument('node_map',type=Path)
    p.add_argument('--check',action='store_true')
    a=p.parse_args()
    result=characterize(a.linearization,a.node_map)
    print(json.dumps(result,indent=2))
    if a.check:
        errors=result['error_percent']
        assert all(abs(errors[k])<=5 for k in errors), errors

if __name__=='__main__': main()
