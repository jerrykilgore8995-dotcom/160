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

DEPTHS=(1,3,5,10,20,30,40)
HIGH=pk(12)
RATIO=120.
SUB=11   # 0.2494 ms at 44.1 kHz
class MeterEngine(Engine):
    def __init__(self,name,path):
        super().__init__(name,path)
        self.reset()
        self.position=0
        self.callback_errors=0
        self.ptrs=(FP*1)()
    def process(self,n,amp,threshold,ratio=RATIO):
        t=(np.arange(n)+self.position)/FS
        x=np.ascontiguousarray(amp*np.sin(2*np.pi*1000*t),dtype=np.float32)
        self.ptrs[0]=x.ctypes.data_as(FP)
        c=Controls(threshold,ratio,0)
        ok=self.api.process(self.p,self.ptrs,n,C.byref(c),1,0)
        self.callback_errors+=int(not ok);self.position+=n
        m=Meters();self.api.readMeters(self.p,C.byref(m))
        if not ok or not np.isfinite(x).all() or not math.isfinite(m.gr):
            raise RuntimeError(f'bad native call, position {self.position}')
        return m.gr,x
    def settle(self,seconds,amp,threshold):
        n=round(seconds*FS)
        for j in range(0,n,BLOCK):
            self.process(min(BLOCK,n-j),amp,threshold)
    def capture(self,n,amp,th,sub=SUB):
        rows=[]
        for j in range(0,n,sub):
            size=min(sub,n-j)
            gr,_=self.process(size,amp,th)
            rows.append(((self.position-size/2-self.delay)/FS,gr))
        return np.array(rows)
    def plateau(self,th):
        # Ensure new threshold has arrived at meter after both host and
        # old worker latency; RMS input is held constant while calibrating.
        self.settle(.07,HIGH,th)
        a=self.capture(round(.025*FS),HIGH,th)
        return float(np.mean(a[:,1]))
    def calibrate(self,depth,guess=None):
        th=float(np.clip(guess if guess is not None else .775*10**(12/20-depth/(20*.97)),.01,3))
        self.settle(.28,HIGH,th)
        for k in range(8):
            g=self.plateau(th)
            if abs(g-depth)<.022:return th,g,k+1
            nextth=float(np.clip(th*10**((g-depth)/20),.01,3))
            if abs(nextth-th)<1e-8:break
            if k<7:th=nextth
        return th,g,k+1
    def release(self,depth,tail,th):
        # Pre-roll has been continuously fed a tone at the matched depth.
        a=self.capture(round(.025*FS),HIGH,th)
        onset=self.position/FS
        low=0. if tail==-100 else HIGH*10**((-depth/.97+tail)/20)
        b=self.capture(round(.55*FS)+self.delay,low,th)
        rows=np.concatenate((a,b));rows[:,0]-=onset
        y=rows[:,1];t=rows[:,0]
        plateau=float(np.mean(y[(t>=-.024)&(t<=-.002)]))
        final=float(np.mean(y[t>.50]));actual=plateau-final
        if actual<=0:raise RuntimeError(f'nonpositive GR depth {actual}')
        # 11-sample segments report the maximum, almost exactly the
        # early edge of a monotonic release. Shift release timestamps
        # by half a segment to estimate that physical sample time.
        tm=t-SUB/(2*FS)
        mask=(tm>=0)&(y>final+.3*actual)&(y<final+.9*actual)
        if sum(mask)<4:raise RuntimeError('too few release samples')
        slope=float(-np.polyfit(tm[mask],y[mask],1)[0])
        ix=np.flatnonzero((tm>=0)&(y<=final+.37*actual))
        if not len(ix):raise RuntimeError('no 63% crossing')
        i=ix[0];cross=float(np.interp(final+.37*actual,y[i-1:i+1][::-1],tm[i-1:i+1][::-1]))
        return dict(depth_dB=depth,ratio=RATIO,input_dBu=12,tail_relative_to_knee_dB=tail,threshold_Vrms=th,
                    GR_plateau_dB=plateau,GR_final_dB=final,GR_delta_dB=actual,release_dB_s=slope,
                    release63_ms=cross*1000,avg63_dB_s=.63*actual/cross,ideal63_ms=.63*actual/120*1000,
                    rate_error_pct=(slope/120-1)*100,failed=int(self.api.failures(self.p)),callback_errors=self.callback_errors,
                    latency_samples=self.delay,measurement_block_samples=SUB)


def main():
    p=pathlib.Path(sys.argv[1])
    e=Engine('calibrated',p)
    result={'latency_samples':e.delay,'ratios':[],'factory':[],'timing':[],'frequency_response':[],'thd':[],'imd':[],'noise':[],'release_to_silence':[]}
    for ratio in [2,3,4,6,10,20,120]:
        levels=[20*np.log10(.03/.775)+u for u in [10,20,30]]
        a=[tone(e,1000,x,.03,ratio,0,duration=.36,window=.2) for x in levels]
        q=1/np.polyfit(levels,[s['output_dBu'] for s in a],1)[0]
        assert all(not x['failed'] and not x['callback_errors'] for x in a)
        assert abs(q/ratio-1)<.05,(ratio,q)
        result['ratios'].append({'setting':ratio,'measured':float(q),'output_change_dB':a[-1]['output_dBu']-a[0]['output_dBu']})
    for ratio,lo,hi in [(4,-26,14),(120,-36,14)]:
        a=tone(e,100,lo,.01,ratio,0,duration=.36,window=.2);b=tone(e,100,hi,.01,ratio,0,duration=.36,window=.2)
        delta=b['output_dBu']-a['output_dBu']
        assert (abs(delta-10)<.5 if ratio==4 else abs(delta)<2),(ratio,delta)
        result['factory'].append({'setting':ratio,'output_change_dB':delta})
    for x in [10,20,30]:
        a=timing(e,x,120);result['timing'].append(a)
        expected={10:15.5446,20:6.6515,30:2.8817}[x];assert abs(a['attack_ms']/expected-1)<.05
    for f in [20,30,50,100,200,500,1000,2000,5000,7000,10000,15000,18000,20000]:
        a=tone(e,f,4);result['frequency_response'].append(a)
    for f in [100,1000,5000,10000]:
        for lv in [-18,-12,-8,-4,0,4,8,12,18]:
            result['thd'].append(tone(e,f,lv))
    for comp in [False,True]:result['imd'].append(imd(e,comp))
    for m in [-20,0,20]:result['noise'].append(noise(e,m))
    e.close()
    e=MeterEngine('calibrated',p)
    for dep in DEPTHS:
        th,achieved,attempts=e.calibrate(dep)
        r=e.release(dep,-100,th)
        assert abs(r['release_dB_s']/120-1)<.05, r
        result['release_to_silence'].append(r)
    e.close()
    for section in ['frequency_response','thd','imd','noise','timing','release_to_silence']:
        assert all(not x.get('failed',0) and not x.get('callback_errors',0) for x in result[section])
    assert result['latency_samples']==128
    pathlib.Path(sys.argv[2]).write_text(json.dumps(result,indent=2,allow_nan=False))
    print('PASS: ratios, factory calibration, attack, release to silence, 128 samples latency, native errors=0')
if __name__=='__main__':main()
