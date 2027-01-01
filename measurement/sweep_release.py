"""A/B two exact published VST3 packages' VCA control paths.
True zero input cannot be measured by an output-envelope ratio, so query
the native gain-reduction meter, aligned to the package's real latency.
Quarter-millisecond blocks (11 samples) reduce the error from the
runtime's MAX-per-block GR meter. Fit 10-70% recovery and first 63% cross.
A finite tail uses the identical step formula as the preceding circuit sweep.
"""
from compare_mkii import *
from pathlib import Path
import argparse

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

def run(name,path):
    e=MeterEngine(name,path)
    emit('config',name,delay_samples=e.delay,delay_ms=e.delay/FS*1000)
    try:
        for dep in DEPTHS:
            th,achieved,attempts=e.calibrate(dep)
            # Preserve matched per-depth threshold, but restore detector
            # charge with a fresh settled high tone between tails.
            for tail in (-100,-2):
                if tail!=-100:e.settle(.45,HIGH,th)
                r=e.release(dep,tail,th)
                emit('release',name,**r,calibration_plateau_dB=achieved,calibration_attempts=attempts)
    finally:e.close()

def main():
    for name,root in [('THAT',sys.argv[1]),('200_208_22uF',sys.argv[2])]:
        if root=='-':continue
        p=Path(root)
        run(name,p if p.is_file() else next(p.rglob('160-native.dll')))
if __name__=='__main__':main()
