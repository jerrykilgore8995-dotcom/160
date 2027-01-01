"""Reproduce the reduced 208 square-law state fit from reference node traces.

Run rt_reference_trace with step10/20/30 at 1kHz, -17.786034dBu before
step, threshold=.1, ratio=120, makeup=0, duration=.7, and these node
columns: a3 rmsac vcaac iv driver_in rmsc rmsout rectout drive.
The first 0.15s are omitted to fit the settled detector dynamics, not
the original solver's powered initialization transient.
"""
import sys,json
from pathlib import Path
import numpy as np
from scipy.optimize import least_squares
from scipy.signal import lfilter
p=Path(sys.argv[1]);fs=44100
traces=[np.fromfile(p/f'step{d}.bin',dtype=np.float64).reshape(-1,15)[6615:] for d in (10,20,30)]
def predict(a,K,tau,logscale,floor):
    power=np.exp(-a[:,4]/K)
    target=a[:,7]**2*np.exp(logscale)+floor
    alpha=-np.expm1(-1/fs/tau)
    y,_=lfilter([alpha],[1,alpha-1],target,zi=[(1-alpha)*power[0]])
    return -K*np.log(np.maximum(y,1e-30))
def residual(params):
    return np.concatenate([predict(a,*params)[::4]-a[::4,4] for a in traces])
r=least_squares(residual,[.02596,.03575,1.63,4e-5],bounds=([.024,.025,1.4,0],[.028,.05,1.8,.001]),max_nfev=60)
print(json.dumps(dict(log_slope_V=float(r.x[0]),tau_seconds=float(r.x[1]),power_scale=float(np.exp(r.x[2])),floor=float(r.x[3]),rms_mV=float(1000*np.sqrt(np.mean(r.fun**2)))),indent=2))
