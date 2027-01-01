"""Direct reproducible DLL A/B. No project DSP is changed."""
import ctypes as C, numpy as np, json, pathlib, sys, math, time
FS=44100; BLOCK=512; VPK=13.790836925122916
class Controls(C.Structure):
    _fields_=[("threshold",C.c_float),("ratio",C.c_float),("makeup",C.c_float)]
class Meters(C.Structure):
    _fields_=[("gr",C.c_float),("input",C.c_float),("output",C.c_float),("above",C.c_int)]
P=C.c_void_p; F=C.CFUNCTYPE; FP=C.POINTER(C.c_float)
class Api(C.Structure):
    _fields_=[("version",C.c_uint32),("latency",C.c_int),("create",F(P)),("destroy",F(None,P)),("prepare",F(C.c_int,P,C.c_double,C.c_int,C.c_int)),("stop",F(None,P)),("process",F(C.c_int,P,C.POINTER(FP),C.c_int,C.POINTER(Controls),C.c_int,C.c_int)),("failures",F(C.c_uint,P)),("readMeters",F(None,P,C.POINTER(Meters)))]
def pk(dbu): return .775*2**.5*10**(dbu/20)/VPK
def db(x): return float(20*np.log10(max(abs(x),1e-30)))
def dbu(x): return db(x*VPK/(.775*2**.5))
def amp(y,t,f): return 2*np.mean(y*np.exp(-2j*np.pi*f*t))
def emit(kind,model,**kw):
    print(json.dumps(dict(kind=kind,model=model,**kw),allow_nan=False),flush=True)
class Engine:
    def __init__(self,name,path):
        self.name=name;self.dll=C.CDLL(str(path.resolve()));self.dll.mkii_native_api.restype=C.POINTER(Api)
        self.api=self.dll.mkii_native_api().contents;assert self.api.version==3
        self.delay=1024 if self.api.latency==512 else self.api.latency
        self.p=self.api.create()
        if not self.p: raise RuntimeError("create failed")
    def reset(self):
        if not self.api.prepare(self.p,FS,1,BLOCK): raise RuntimeError("prepare failed")
    def render(self,x,threshold=3,ratio=1,makeup=0,reset=True,offline=True):
        if reset:self.reset()
        x=np.ascontiguousarray(np.pad(x,(0,self.delay)),dtype=np.float32);ctrl=Controls(threshold,ratio,makeup)
        ptrs=(FP*1)();times=[];errors=0;meters=[]
        start=time.perf_counter()
        for i in range(0,len(x),BLOCK):
            chunk=x[i:i+BLOCK];ptrs[0]=chunk.ctypes.data_as(FP)
            t=time.perf_counter();ok=self.api.process(self.p,ptrs,len(chunk),C.byref(ctrl),int(offline),0)
            times.append((time.perf_counter()-t)*1000)
            if not ok:errors+=1
            m=Meters();self.api.readMeters(self.p,C.byref(m));meters.append(m.gr)
        sec=time.perf_counter()-start
        y=x[self.delay:].astype(float)
        if not np.all(np.isfinite(y)): raise RuntimeError("nonfinite audio")
        return y,dict(failed=int(self.api.failures(self.p)),callback_errors=errors,render_seconds=sec,median_callback_ms=float(np.median(times)),max_callback_ms=max(times),meter_final_dB=float(np.mean(meters[-4:])))
    def close(self):self.api.destroy(self.p)
def tone(e,f,level,threshold=3,ratio=1,makeup=0,duration=.5,window=.2):
    t=np.arange(round(FS*duration))/FS;x=pk(level)*np.sin(2*np.pi*f*t)
    y,m=e.render(x,threshold,ratio,makeup)
    n=round(FS*window);guard=round(FS*.05);y=y[-n-guard:-guard];t=t[-n-guard:-guard];x=x[-n-guard:-guard]
    z=amp(y,t,f);h=[100*abs(amp(y,t,f*k)/z) for k in range(2,21) if k*f<FS/2]
    fundamental=np.real(z*np.exp(2j*np.pi*f*t))
    residual=y-y.mean()-fundamental
    return dict(f=f,input_dBu=level,threshold=threshold,ratio=ratio,makeup=makeup,gain_dB=db(abs(z)/pk(level)),output_dBu=dbu(abs(z)),phase_deg=float(np.angle(z*1j,deg=True)),THD_pct=float(np.linalg.norm(h)),THDN_pct=float(100*np.sqrt(np.mean(residual**2))/(abs(z)/2**.5)),harmonics_pct=h,**m)
def timing(e,step,ratio):
    # Same threshold, input levels, 1kHz carrier, step, 63% attack
    # and central (20-70%) dB/s regression as the vintage reference probe.
    th=.1;t=np.arange(round(.8*FS))/FS;high=pk(dbu(th*2**.5/VPK)+step);base=th*2**.5/VPK
    x=np.where((t>=.2)&(t<.35),high,base)*np.sin(2*np.pi*1000*t)
    y,m=e.render(x,th,ratio,0)
    g=[]
    for j in range(800):
        a=int(np.ceil(j*FS/1000));b=int(np.ceil((j+1)*FS/1000))
        T=t[a:b];A=np.column_stack([np.sin(2*np.pi*1000*T),np.cos(2*np.pi*1000*T),np.ones(len(T))])
        z=np.linalg.lstsq(A,y[a:b],rcond=None)[0];g.append(-db(np.linalg.norm(z[:2])/(high if 200<=j<350 else base)))
    g=np.array(g);lo=float(g[170:200].mean());hi=float(g[330:350].mean());d=hi-lo
    def cross(a,b,v,up):
        for i in range(a,b):
            if (g[i]>=v if up else g[i]<=v):
                return float(.5 if i==a else i-a-.5+(v-g[i-1])/(g[i]-g[i-1]))
        return None
    ix=np.arange(350,len(g));sel=ix[(g[ix]<hi-.2*d)&(g[ix]>hi-.7*d)]
    slope=float(-np.polyfit((sel+.5-350)/1000,g[sel],1)[0]) if len(sel)>4 else None
    return dict(step_dB=step,ratio=ratio,GR_delta_dB=d,attack_ms=cross(200,350,lo+.63*d,True),release63_ms=cross(350,len(g),lo+.37*d,False),central_release_dB_s=slope,**m)
def imd(e,compressed):
    t=np.arange(FS//2)/FS;p=pk(0);x=p*(.8*np.cos(2*np.pi*50*t)+.2*np.cos(2*np.pi*7000*t))
    th=.1254 if compressed else 3.;y,m=e.render(x,th,4,0);y=y[-11025:-2205];t=t[-11025:-2205]
    z=amp(y,t,7000);v=[amp(y,t,7000+50*i)/z for i in range(-12,13) if i!=0]
    a=[amp(y,t,7000+50*i)/z+np.conj(amp(y,t,7000-50*i)/z) for i in range(1,13)]
    return dict(compressed=compressed,sideband_rss_pct=float(100*np.linalg.norm(v)),AM_IMD_pct=float(100*np.linalg.norm(a)),**m)
def noise(e,makeup):
    y,m=e.render(np.zeros(round(FS*2.2)),3,1,makeup);y=y[FS:2*FS];dc=float(y.mean());y=y-dc;z=np.fft.rfft(y)/len(y);f=np.fft.rfftfreq(len(y),1/FS);band=(f>=20)&(f<=20000);rms=np.sqrt(2*np.sum(abs(z[band])**2))*VPK
    return dict(makeup=makeup,noise_uVrms=float(rms*1e6),noise_dBu=db(rms/.775),dc_mV=dc*VPK*1000,hum120_uVrms=float(2**.5*abs(z[120])*VPK*1e6),**m)
def main():
    for name,root in [("THAT",sys.argv[1]),("200_208",sys.argv[2])]:
        path=next(pathlib.Path(root).rglob("160-native.dll"));e=Engine(name,path)
        emit("config",name,delay_samples=e.delay,delay_ms=e.delay/FS*1000)
        tests=[]
        # a dense common response, level dependence, in-band THD/THD+N and harmonics
        for hz in [20,30,50,100,200,500,1000,2000,5000,7000,10000,15000,18000,20000]:
            tests.append(("response",lambda hz=hz:tone(e,hz,4)))
        for hz in [100,1000,5000,10000]:
            for level in [-18,-12,-8,-4,0,8,12,18]:
                tests.append(("level",lambda hz=hz,level=level:tone(e,hz,level)))
        # Both have the same controls, and a second test trims threshold/makeup
        # to attain target gain reduction and output instead.
        for hz in [50,100,200,500,1000,5000,10000]:
            tests.append(("limit_fixed",lambda hz=hz:tone(e,hz,14,1.228,120,0)))
            def matched(hz=hz):
                u=tone(e,hz,14);th=1.228
                for _ in range(3):
                    r=tone(e,hz,14,th,120,0)
                    gr=u["gain_dB"]-r["gain_dB"]
                    if abs(gr-10)<.15:break
                    th=float(np.clip(th*10**((gr-10)/20),.01,3))
                m=4-r["output_dBu"];out=tone(e,hz,14,th,120,m)
                return dict(target_GR_dB=10,achieved_GR_dB=gr,**out)
            tests.append(("limit_matched",matched))
        for ratio in [2,4,10,20,120]:
            for level in [-8,0,4,8,12,18]:
                tests.append(("curve",lambda ratio=ratio,level=level:tone(e,1000,level,.2,ratio,0)))
            for step in [10,20,30]:
                tests.append(("timing",lambda ratio=ratio,step=step:timing(e,step,ratio)))
        for comp in [False,True]:tests.append(("imd",lambda comp=comp:imd(e,comp)))
        for m in [-20,0,20]:tests.append(("noise",lambda m=m:noise(e,m)))
        for level in [20,22,24,26]:
            tests.append(("overload",lambda level=level:tone(e,1000,level,3,1,0)))
        for kind,fn in tests:
            try:emit(kind,name,**fn())
            except Exception as ex:emit(kind+"_error",name,error=str(ex))
        e.close()
if __name__=="__main__":main()
