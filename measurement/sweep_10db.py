"""Matched 10 dB gain-reduction timing versus absolute input level.
Measures shipped runtime binaries, no DSP changes. The carrier is continuous
and identical at every level except scaling. Ratio-specific fixed step leaves
the baseline just below knee at nominal threshold. Threshold is then adjusted
using actual output gain relative to the uncompressed reference.
"""
from compare_mkii import *
from pathlib import Path
LEVELS=[-18,-12,-8,-4,0,4,8,12,18]
RATIOS=[120,4]
START,STOP,END=400,900,1400
t=np.arange(round(END*FS/1000))/FS
carrier=np.sin(2*np.pi*1000*t)
# Precompute per-cycle linear projections; 44.1 samples per cycle, so use
# exact fractional cycle boundaries rather than arbitrary 44-sample blocks.
projections=[]
for j in range(END):
    a=int(np.ceil(j*FS/1000)); b=int(np.ceil((j+1)*FS/1000))
    T=t[a:b];A=np.column_stack([np.sin(2*np.pi*1000*T),np.cos(2*np.pi*1000*T),np.ones(len(T))])
    projections.append((a,b,np.linalg.pinv(A)[:2]))
def env(y):
    return np.array([np.linalg.norm(p@y[a:b]) for a,b,p in projections])
def crossing(g,a,b,v,up):
    for i in range(a,b):
        if (g[i]>=v if up else g[i]<=v):
            return float(.5 if i==a else i-a-.5+(v-g[i-1])/(g[i]-g[i-1]))
    return None
def test(e,level,ratio):
    step=12 if ratio==120 else 16
    high=pk(level);base=high*10**(-step/20)
    x=carrier*np.where((t>=START/1000)&(t<STOP/1000),high,base)
    y0,m0=e.render(x,3,1,0)
    ref=env(y0)
    threshold=float(np.clip(.775*10**(level/20-10/(20*(1-1/ratio))),.01,3.))
    for attempt in range(6):
        y,m=e.render(x,threshold,ratio,0)
        g=20*np.log10(np.maximum(ref,1e-15)/np.maximum(env(y),1e-15))
        lo=float(np.mean(g[START-100:START-10]))
        hi=float(np.mean(g[STOP-120:STOP-10]))
        delta=hi-lo
        if abs(delta-10)<.03:break
        nextth=float(np.clip(threshold*10**((delta-10)/(20*(1-1/ratio))),.01,3.))
        if abs(nextth-threshold)<1e-7:break
        if attempt<5:threshold=nextth
    attack=crossing(g,START,STOP,lo+.63*delta,True)
    rel63=crossing(g,STOP,END-50,lo+.37*delta,False)
    rel90=crossing(g,STOP,END-50,lo+.10*delta,False)
    rel95=crossing(g,STOP,END-50,lo+.05*delta,False)
    ix=np.arange(STOP,END-50);sel=ix[(g[ix]<hi-.2*delta)&(g[ix]>hi-.7*delta)]
    # contiguous points only, avoid any late noise excursions
    if len(sel)>0:
        cuts=np.where(np.diff(sel)>1)[0]
        if len(cuts):sel=sel[:cuts[0]+1]
    slope=float(-np.polyfit((sel+.5-STOP)/1000,g[sel],1)[0]) if len(sel)>4 else None
    # Also report average recovery rate over the actual 63% fall.
    avg63=.63*delta/(rel63/1000) if rel63 and rel63>0 else None
    return dict(high_input_dBu=level,baseline_input_dBu=level-step,ratio=ratio,threshold_Vrms=threshold,GR_baseline_dB=lo,GR_plateau_dB=hi,GR_delta_dB=delta,attack63_ms=attack,release63_ms=rel63,release90_ms=rel90,release95_ms=rel95,central_release_dB_s=slope,average63_release_dB_s=avg63,attempts=attempt+1,reference_failures=m0["failed"],**m)
def main():
    for name,root in [("THAT",sys.argv[1]),("200_208",sys.argv[2])]:
        e=Engine(name,next(Path(root).rglob("160-native.dll")))
        for ratio in RATIOS:
            for level in LEVELS:
                try:emit("matched10",name,**test(e,level,ratio))
                except Exception as ex:emit("matched10_error",name,ratio=ratio,high_input_dBu=level,error=str(ex))
        e.close()
if __name__=="__main__":main()
