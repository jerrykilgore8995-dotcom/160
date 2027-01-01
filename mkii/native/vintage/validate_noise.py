"""Input-referred noise from actual continuous MNA and independent runtime recording.
All densities one-sided. Runtime spectra exclude DC and integrate 20 Hz–20 kHz.
Run noise_probe 0 FILE, noise_probe 15 WAVE 8820 then this script.
"""
import sys, json, struct
from pathlib import Path
import numpy as np
from scipy.sparse import csc_matrix
from scipy.sparse.linalg import spsolve
from scipy.signal import periodogram, welch
from scipy.integrate import trapezoid

def dbu(v): return float(20*np.log10(max(v,1e-30)/.775))
def analyze(path, wave=None):
    with open(path,'rb') as f:
        n,out,minus=struct.unpack('=iii',f.read(12))
        fullscale,scale,eps=struct.unpack('=ddd',f.read(24))
        G=np.fromfile(f,count=n*n,dtype=np.float64).reshape(n,n)
        b0=np.fromfile(f,count=n,dtype=np.float64)
        G1=np.fromfile(f,count=n*n,dtype=np.float64).reshape(n,n)
        b1=np.fromfile(f,count=n,dtype=np.float64)
    C=(G1-G)/scale;bc=(b1-b0)/scale
    src=np.loadtxt(str(path)+'.csv',delimiter=',',ndmin=2)
    groups,a,b=src[:,:3].astype(int).T
    white,flicker=src[:,3:].T
    obs=np.zeros(n);obs[out]=1;obs[minus]=-1
    frequencies=np.geomspace(20,20000,351)
    def transfer(hz):
        w=2*np.pi*hz
        A=csc_matrix(G+1j*w*C)
        adj=spsolve(A.T,obs)
        gain=abs(adj@(b0+1j*w*bc))/fullscale
        return adj,gain
    _,gain=transfer(1000)
    spectra=[]
    for hz in frequencies:
        adj,_=transfer(hz)
        aa=np.where(a>=0,adj[np.maximum(a,0)],0)
        bb=np.where(b>=0,adj[np.maximum(b,0)],0)
        s=abs(aa-bb)**2*(white+flicker/hz)
        spectra.append([s[groups==i].sum() for i in (1,2,4,8)])
    power=trapezoid(np.array(spectra),frequencies,axis=0)
    result={'gain_1k_dB':float(20*np.log10(gain)),
            'linearized_PSD_source_counts':{k:int(np.sum(groups==i)) for i,k in zip((1,2,4,8),('johnson','excess','junction_channel','regulated_psu'))},
            'linearized_band_output_uV_rms':{k:float(v) for k,v in zip(('johnson','excess','junction_channel','regulated_psu'),np.sqrt(power)*1e6)},
            'linearized_band_EIN_dBu':dbu(np.sqrt(power.sum())/gain),
            'johnson_only_EIN_dBu':dbu(np.sqrt(power[0])/gain),
            'factory_typical_EIN_dBm':-78,
            'linearized_output_uV_rms_excludes_deterministic_ripple':float(np.sqrt(power.sum())*1e6)}
    if wave:
        x=np.fromfile(wave,dtype=np.float64)
        fs=44100
        f,p=periodogram(x,fs,window='hann',detrend='constant',scaling='density')
        mask=(f>=20)&(f<=20000)
        rms=np.sqrt(np.sum(p[mask])*fs/len(x))
        result['runtime_band_output_uV_rms']=float(rms*1e6)
        result['runtime_band_EIN_dBu']=dbu(rms/gain)
        # Fundamental and harmonics are discrete resolution bins. Record
        # each 120Hz component separately; don't call arbitrary broad noise hum.
        result['runtime_harmonic_uV_rms']={}
        for hz in (60,120,240,360,480,600):
            mask=np.abs(f-hz)<=fs/len(x)*1.01
            result['runtime_harmonic_uV_rms'][str(hz)]=float(np.sqrt(np.sum(p[mask])*fs/len(x))*1e6)
        result['runtime_samples']=len(x)
        result['runtime_vs_linearized_rms_error_percent']=float(100*(rms/np.sqrt(power.sum())-1))
    return result
def pink_test(path):
    f,p=welch(np.fromfile(path,dtype=np.float64),352800,nperseg=352800)
    result={}
    for lo in (20,200,2000):
        # Integrate endpoint-inclusive decade. Unit pink normalization is
        # ln(10) variance per decade before scaling by NI/sqrt(ln(10)).
        mask=(f>=lo)&(f<=10*lo)
        ratio=float(np.sqrt(trapezoid(p[mask],f[mask])/np.log(10)))
        result[str(lo)]=ratio
    return result

def psu_test(path):
    x=np.fromfile(path,dtype=np.float64)
    f,p=periodogram(x,44100,window='hann',detrend='constant',scaling='density')
    df=f[1];mask=(f>=20)&(f<=20000)
    rms=float(np.sqrt(np.sum(p[mask])*df))
    bins={}
    for hz in (60,120,240,360,480,600):
        bins[str(hz)]=float(np.sqrt(np.sum(p[abs(f-hz)<=1.01*df])*df)*1e6)
    return {'output_uV_rms':rms*1e6,'output_dBu':dbu(rms),'harmonic_uV_rms':bins}

if __name__=='__main__':
    import argparse
    ap=argparse.ArgumentParser()
    ap.add_argument('linearization',type=Path)
    ap.add_argument('runtime',type=Path,nargs='?')
    ap.add_argument('--pink',type=Path)
    ap.add_argument('--psu',type=Path)
    ap.add_argument('--check',action='store_true')
    a=ap.parse_args()
    result=analyze(a.linearization,a.runtime)
    if a.pink: result['pink_decade_RMS_ratio_to_IEC_target']=pink_test(a.pink)
    if a.psu: result['isolated_PSU']=psu_test(a.psu)
    print(json.dumps(result,indent=2))
    if a.check:
        assert a.runtime and a.pink, 'missing runtime or source PSD test'
        assert abs(result['runtime_vs_linearized_rms_error_percent'])<=5, result
        assert all(abs(v-1)<=.05 for v in result['pink_decade_RMS_ratio_to_IEC_target'].values()),result
