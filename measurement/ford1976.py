"""1976 Studio Sound dbx 160 test reproduction, using shipped native DSP ABI.
Published unit: 105 ms approximation to 'just over 100 ms', 1 kHz.
Unknown levels/ratio/tail are explicitly swept instead of assumed.
All internal gain measurements are latency-aligned input/output comparisons.
"""
from compare_mkii import *
from pathlib import Path
from collections import Counter
import os

def emit(kind,model,**kw):
    row=dict(kind=kind,model=model,**kw)
    full=json.dumps(row,allow_nan=False)
    path=os.environ.get("FORD_FULL_JSONL")
    if path:
        with open(path,"a") as f:f.write(full+"\n")
    for k in ["attack_trace","release_trace"]:row.pop(k,None)
    if "harmonics_pct" in row:
        h=row.pop("harmonics_pct");row["K2_pct"]=h[0] if len(h)>0 else None;row["K3_pct"]=h[1] if len(h)>1 else None
    for k in ["render_seconds","median_callback_ms","max_callback_ms"]:row.pop(k,None)
    print(json.dumps(row,allow_nan=False),flush=True)
FREQ=[20,30,50,100,200,500,1000,2000,5000,10000,15000,20000]
def rendered(e,x,th=3,r=1,m=0):
    y,meta=e.render(x,th,r,m)
    if meta['failed'] or meta['callback_errors']:
        # Keep diagnostic flags in output but do not silently treat failed solves as valid.
        state["failures"]+=meta["failed"]+meta["callback_errors"]
    return y,meta
state={"failures":0}
def steady(e,f,level,th=3,r=1,m=0):
    return tone(e,f,level,th,r,m,duration=.36,window=.2)
def calibrate(e,level,r,depth,ref=None):
    if ref is None:ref=steady(e,1000,level)
    th=float(np.clip(.775*10**((level-depth/(1-1/r))/20),.01,3))
    for i in range(7):
        a=steady(e,1000,level,th,r)
        g=ref["gain_dB"]-a["gain_dB"]
        if abs(g-depth)<.035:break
        nxt=float(np.clip(th*10**((g-depth)/20/(1-1/r)),.01,3))
        if abs(nxt-th)<1e-8:break
        if i<6:th=nxt
    return th,g
def env(y,f=1000,cycles=1):
    # Least-squares sinusoid amplitude every integral carrier cycle, no window smearing.
    w=cycles/f; count=int(len(y)/FS/w); idx=np.rint(np.arange(count+1)*w*FS).astype(int)
    out=[]
    for a,b in zip(idx[:-1],idx[1:]):
        t=np.arange(a,b)/FS
        A=np.column_stack([np.sin(2*np.pi*f*t),np.cos(2*np.pi*f*t),np.ones(len(t))])
        z=np.linalg.lstsq(A,y[a:b],rcond=None)[0]
        out.append(np.linalg.norm(z[:2]))
    return (np.arange(count)+.5)*w,np.asarray(out)
def crossing(t,y,v,up):
    ix=np.flatnonzero((t>=0)&((y>=v) if up else (y<=v)))
    if not len(ix):return None
    i=ix[0]
    if i==0 or t[i-1]<0 or y[i]==y[i-1]:return float(t[i]*1000)
    return float((t[i-1]+(v-y[i-1])/(y[i]-y[i-1])*(t[i]-t[i-1]))*1000)
def transient(e,level,r,depth,th,calgr,tail):
    # lower level is defined relative to the actual threshold control; also test silence.
    high=pk(level); low=0 if tail is None else th*2**.5/VPK*10**(tail/20)
    t=np.arange(round(FS*1.0))/FS; onset=.250; end=.355
    x=np.where((t>=onset)&(t<end),high,low)*np.sin(2*np.pi*1000*t)
    a,ma=rendered(e,x,3,1,0); b,mb=rendered(e,x,th,r,0)
    tt,aa=env(a);_,bb=env(b)
    gain=bb/np.maximum(aa,1e-15)
    gr=-20*np.log10(np.maximum(gain,1e-15))
    inside=(tt>=onset)&(tt<end)
    if tail is None: base=0.
    else:base=float(np.median(gr[(tt>=onset-.05)&(tt<onset-.005)]))
    plateau=float(np.median(gr[(tt>=end-.025)&(tt<end-.003)]))
    actual=plateau-base
    at=tt[inside]-onset; ag=gr[inside]; al=gain[inside]
    initial=10**(-base/20); final=10**(-plateau/20)
    excess=(al-final)/max(initial-final,1e-12)
    resid20=float(np.interp(.020,at,excess)); drop20=float(100*(1-resid20))
    attlin=crossing(at,excess,.30,False)
    att63=crossing(at,ag,base+.63*actual,True)
    d={"level_dBu":level,"ratio":r,"depth_target":depth,"threshold_Vrms":th,"steady_GR_dB":calgr,
       "burst_ms":105,"tail_dB_relative_knob":tail,"actual_burst_GR_dB":actual,"baseline_GR_dB":base,
       "attack_excess_reduced_pct_at_20ms":drop20,"attack70_linear_excess_ms":attlin,"attack63_GR_dB_ms":att63,
       "failed":ma["failed"]+mb["failed"],"callback_errors":ma["callback_errors"]+mb["callback_errors"]}
    if tail is not None:
        ix=tt>=end
        rt=tt[ix]-end; rg=gr[ix]
        f=float(np.median(rg[rt>.56])); start=plateau; delta=start-f
        central=(rg<start-.2*delta)&(rg>start-.7*delta)&(rt>.003)
        slopes=[]
        for j in range(3,len(rt)-10):
            if rg[j]<start-.03*delta and rg[j+10]>f+.05*delta:
                slopes.append(-np.polyfit(rt[j:j+11],rg[j:j+11],1)[0])
        d.update(release_final_GR_dB=f,release_depth_dB=delta,
                 release_central_dB_s=float(-np.polyfit(rt[central],rg[central],1)[0]) if central.sum()>=4 else None,
                 release_max_10ms_dB_s=float(max(slopes)) if slopes else None,
                 release63_GR_dB_ms=crossing(rt,rg,start-.63*delta,False),
                 release95_GR_dB_ms=crossing(rt,rg,start-.95*delta,False),
                 release_trace=[round(float(v),4) for v in rg[:min(400,len(rg))]])
    d["attack_trace"]=[round(float(v),4) for v in ag]
    return d
def imd_test(e,level,depth):
    t=np.arange(round(FS*.55))/FS;p=pk(level)
    x=p*(.8*np.cos(2*np.pi*50*t)+.2*np.cos(2*np.pi*7000*t))
    sl=slice(-round(.25*FS),-round(.05*FS))
    tt=t[sl]
    ref,refm=rendered(e,x);rz=amp(ref[sl],tt,7000)
    r=4.;th=3.
    if depth:
        equiv_rms=.775*10**(level/20)*np.sqrt(.8**2+.2**2)
        th=float(np.clip(equiv_rms*10**(-depth/(20*(1-1/r))),.01,3))
        for i in range(7):
            y,m=rendered(e,x,th,r);z=amp(y[sl],tt,7000);gr=db(abs(rz/z))
            if abs(gr-depth)<.035:break
            nxt=float(np.clip(th*10**((gr-depth)/(20*(1-1/r))),.01,3))
            if i<6:th=nxt
            if abs(nxt-th)<1e-8 and i==6:break
    else:y,m=ref,refm;z=rz;gr=0.
    v=[amp(y[sl],tt,7000+50*i)/z for i in range(-12,13) if i]
    am=[amp(y[sl],tt,7000+50*i)/z+np.conj(amp(y[sl],tt,7000-50*i)/z) for i in range(1,13)]
    return dict(level_dBm_equivalent_peak=level,GR_target=depth,GR_carrier_dB=gr,ratio=r if depth else 1,threshold=th,
                IMD_am_rms_pct=float(100*np.linalg.norm(am)/2**.5),
                IMD_am_peak_equiv_pct=float(100*np.linalg.norm(am)),
                sideband_rss_pct=float(100*np.linalg.norm(v)),failed=m["failed"],callback_errors=m["callback_errors"])
def anoise(e,makeup):
    # Repeatable spectral RMS measurement with physical-voltage scaling.
    # Weighting is analog IEC A/ITU-R 468 *RMS*, NOT a quasi-peak meter.
    g=steady(e,1000,-20,3,1,makeup)["gain_dB"]
    y,m=rendered(e,np.zeros(round(FS*2.5)),3,1,makeup)
    y=y[FS:2*FS];dc=float(y.mean());z=np.fft.rfft(y-dc)/len(y);f=np.fft.rfftfreq(len(y),1/FS)
    band=(f>=20)&(f<=20000)
    def ratio(w):
        rms=float(np.sqrt(2*np.sum(abs(z[band]*w[band])**2))*VPK)
        return db(rms/.775)
    # Analog transfer functions normalized at 1 kHz.
    a=12194**2*f**4/((f*f+20.6**2)*np.sqrt((f*f+107.7**2)*(f*f+737.9**2))*(f*f+12194**2))
    h1=-4.737338981378384e-24*f**6+2.043828333606125e-15*f**4-1.363894795463638e-7*f*f+1
    h2=1.306612257412824e-19*f**5-2.118150887518656e-11*f**3+5.559488023498642e-4*f
    cc=1.246332637532143e-4*f/np.sqrt(h1*h1+h2*h2)
    ow=ratio(np.ones_like(f));oa=ratio(a/a[1000]);oc=ratio(cc/cc[1000])
    return dict(makeup_knob_dB=makeup,actual_gain_dB=g,output_unweighted_dBu=ow,output_A_dBu=oa,output_CCIR468_RMS_dBu=oc,EIN_unweighted_dBu=ow-g,EIN_A_dBu=oa-g,EIN_CCIR468_RMS_dBu=oc-g,dc_mV=dc*VPK*1000,failed=m["failed"],callback_errors=m["callback_errors"])
def run(name,path):
    e=Engine(name,path)
    emit('config',name,delay_samples=e.delay,fs=FS)
    refs={}
    try:
        # Figure 5: silence-to-burst. Figure 6: finite lower tone, uncertain ratio and tail.
        for level,r in [(4,2),(4,2.5),(4,4),(4,10),(4,120),(12,120),(-18,120)]:
            th,g=calibrate(e,level,r,10)
            for tail in [None,0,-2,-6,-12]:
                emit("ford_timing",name,**transient(e,level,r,10,th,g,tail))
        # Fixed 1 kHz calibration, same exact controls over the full frequency sweep.
        for f in FREQ:
            a=steady(e,f,4);refs[f]=a;emit('ford_fr',name,depth_target=0,**a)
        for depth in [10,20,30]:
            th,g=calibrate(e,4,4,depth,refs[1000])
            for f in FREQ:
                a=steady(e,f,4,th,4);emit("ford_fr",name,depth_target=depth,achieved_GR_at_1k=g,**a)
        # Figure 2 level can be misread from OCR; run both signs at 1:1.
        for level in [-20,20]:
            for f in FREQ:
                emit("ford_harmonic",name,depth_target=0,**steady(e,f,level))
        # Figure 3: 10:1 on the knob, fixed GR at 1k, fixed controls over f.
        for depth in [10,20,30]:
            th,g=calibrate(e,4,10,depth,refs[1000])
            for f in FREQ:
                emit("ford_harmonic",name,depth_target=depth,achieved_GR_at_1k=g,**steady(e,f,4,th,10))
        for level in [-30,-20,-10,0]:
            emit("ford_imd",name,**imd_test(e,level,0))
        emit("ford_imd",name,**imd_test(e,0,10))
        for m in [-20,0,20]:
            emit("ford_noise",name,**anoise(e,m))
        # Figure 4: nominal 4:1, threshold markings and multiple level points; ratios at 30mV.
        for th,r in [(0.01,4),(.03,4),(.3,4),(3,4),(.03,1),(.03,2),(.03,3),(.03,6),(.03,10),(.03,20),(.03,120)]:
            knee=db(th/.775)
            for offset in [-10,0,10,20,30]:
                level=knee+offset
                if level>22:continue
                actual=steady(e,1000,level,th,r)
                emit("ford_curve",name,threshold_nominal_V=th,level_from_nominal_threshold_dB=offset,**actual)
        # Knob-range and headroom proxies, not electrical load or impedance tests.
        for gain in [-20,0,20]:
            emit("ford_makeup",name,**steady(e,1000,-20,3,1,gain))
        for level in [18,20,21,22,23,24,25,26]:
            emit("ford_headroom",name,**steady(e,1000,level))
    finally:e.close()
if __name__=='__main__':
    for name,root in [('THAT',sys.argv[1]),('200_208_22uF',sys.argv[2])]:
        if root=='-':continue
        p=Path(root);run(name,p if p.is_file() else next(p.rglob('160-native.dll')))
