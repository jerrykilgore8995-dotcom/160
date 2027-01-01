"""Physical 208 charging-current sensitivity bench. No runtime parameter changes."""
import argparse, json, tempfile
from pathlib import Path
import numpy as np
from concurrent.futures import ProcessPoolExecutor, as_completed
from ngspice_runner import Spice
base=Path('dbx208_pass8_stray_candidate.cir').read_text()
# representative perturbations: no fitted step-dependent currents or altered board RC
variants={'stock':base,
 'bf_low':base.replace('BF=112.8','BF=70'),
 'bf_high':base.replace('BF=112.8','BF=200'),
 'low_IKF':base.replace('IKF=.1209','IKF=.01209'),
 'high_IKF':base.replace('IKF=.1209','IKF=1.209'),
 'low_ISE':base.replace('ISE=99.086f','ISE=33.0287f'),
 'high_ISE':base.replace('ISE=99.086f','ISE=297.258f'),
 'low_Rseries':base.replace('RC=10 CJC','RC=3 CJC'),
 'high_Rseries':base.replace('RC=10 CJC','RC=30 CJC'),
 'no_stray':base.replace('CLOG_STRAY=8p','CLOG_STRAY=0.1p'),
 'more_stray':base.replace('CLOG_STRAY=8p','CLOG_STRAY=16p'),
 'array_Qout':base.replace('QOUT OUT OUT CAP D208Q','QOUT OUT OUT CAP CA3083'),
 'log_ideality95':base.replace('BF=112.8 ISE','BF=112.8 NF=.95 ISE'),
 'log_ideality105':base.replace('BF=112.8 ISE','BF=112.8 NF=1.05 ISE'),
 'C15_ideal':base}
def go(item):
    name,change,folder=item;d=Path(folder); a=.55*.1*np.sqrt(2); b=a*10**(change/20);t0=.1;t1=.2;end=.31
    c='XC15 0 CAP CAP_SSL_TA CM={C15CM} ESR={C15ESR} RL={C15RL}' if name!='C15_ideal' else 'C15 CAP 0 22u'
    p=d/f'{name}_{change}.fixture'
    p.write_text(f'''isolated physical 208 sensitivity {name} {change}
.include {d/name}.cir
.include models.lib
.include period_board_models.lib
.include passives.lib
.include ssl_passives.inc
VP VP 0 15
VN VN 0 -15
VCAR CAR 0 DC 1 SIN(0 1 1000 0 0 90)
VENV ENV 0 PWL(0 {a} {t0-1e-6} {a} {t0} {b} {t1-1e-6} {b} {t1} {a} {end} {a})
BSRC SRC 0 V={{v(CAR)*v(ENV)}}
R38 SRC IN 23.2k
R35 VP OUT 909k
R36 VP TRIM 38300
R37 0 SYM 1.5meg
D19 OUT 0 D4148
{c}
X208 IN OUT CAP TRIM SYM VP VN 0 DBX208
.save all @q.x208.q11[ic] @q.x208.q12[ic] @q.x208.qout[ic] @q.x208.q14[ic] @q.x208.q15[ic] @q.x208.q13[ic]
.options method=gear reltol=3e-4 abstol=1e-11 vntol=1e-5 trtol=7 itl4=100
.end
''')
    try:
        s=Spice();s.source(p);s.cmd('op')
        if abs(s.vec('v(in)')[0])>.01 or abs(s.vec('v(x208.log)')[0])>3:return dict(name=name,step=change,error='invalid operating point')
        s.cmd(f'tran 25u {end} 0 25u')
        t=s.vec('time')
        if t[-1]<end*.999:return dict(name=name,step=change,error='nonconvergence',end=float(t[-1]))
        ts=np.arange(int(end*1000)*50)/50000;tc=ts.reshape(-1,50).mean(1)
        cycle=lambda name:np.interp(ts,t,s.vec(name)).reshape(-1,50).mean(1)
        r=cycle('v(out)')
        low=float(np.mean(r[(tc>t0-.02)&(tc<t0)]));high=float(np.mean(r[(tc>t1-.02)&(tc<t1)]))
        ix=np.flatnonzero((tc>t0)&(tc<t1)&(r<=low+.63*(high-low)));j=int(ix[0]) if len(ix) else 0
        attack=float(np.interp(low+.63*(high-low),r[j-1:j+1][::-1],tc[j-1:j+1][::-1])-t0) if j else None
        result=dict(name=name,step=change,attack_ms=1000*attack if attack else None,detector_step_dB=(low-high)/.006)
        if name=='stock':
            nodes={'cap_V':'v(cap)','log_V':'v(x208.log)','log2_V':'v(x208.log2)','q11_A':'@q.x208.q11[ic]','q12_A':'@q.x208.q12[ic]','qout_A':'@q.x208.qout[ic]','q14_A':'@q.x208.q14[ic]','q15_A':'@q.x208.q15[ic]','q13_A':'@q.x208.q13[ic]'}
            result['cycles']={}
            for key,v in nodes.items():
                try:
                    arr=cycle(v)
                    result['cycles'][key]=[float(arr[np.argmin(abs(tc-(t0+x*.001)))]) for x in (-2,.5,1.5,2.5,4.5,6.5,9.5,14.5,24.5)]
                except Exception as exc: result['current_error']=str(exc)
        return result
    except Exception as e:return dict(name=name,step=change,error=str(e))
if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--output',type=Path,required=True)
    parser.add_argument('--workers',type=int,default=5)
    args=parser.parse_args()
    # Run from circuit/vintage so ngspice resolves the original includes.
    with tempfile.TemporaryDirectory() as folder:
        d=Path(folder)
        for k,v in variants.items():(d/(k+'.cir')).write_text(v)
        jobs=[(k,20,folder) for k in variants]+[(k,db,folder) for k in ('stock','bf_low','bf_high','low_IKF','low_ISE','high_ISE','array_Qout','log_ideality95','log_ideality105','C15_ideal') for db in (10,30)]
        result=[]
        with ProcessPoolExecutor(max_workers=args.workers) as pool:
            for fut in as_completed([pool.submit(go,j) for j in jobs]):
                r=fut.result();result.append(r);print(json.dumps(r),flush=True)
        args.output.write_text(json.dumps(sorted(result,key=lambda r:(r['name'],r['step'])),indent=2)+'\n')
