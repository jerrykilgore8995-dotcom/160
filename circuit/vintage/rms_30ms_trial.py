"""Diagnostic 30ms time-constant trial. Does not alter the production deck."""
import argparse, json, tempfile
from pathlib import Path
import numpy as np
from ngspice_runner import Spice
from ssl_cap_profiles import ta_parameters
from concurrent.futures import ProcessPoolExecutor,as_completed
def run(job):
    cn,R,db,folder=job
    t0,t1,end=(.4,.75,.76) if db<2 else (.1,.2,.52)
    a=.55*.1*np.sqrt(2);b=a*10**(db/20)
    cm,esr,rl=ta_parameters(cn*1e-6)
    p=Path(folder)/f'c{cn:g}-r{R:g}-s{db:g}.cir'
    p.write_text(f'''208 small signal time constant trial, physical C15 and R35
.include dbx208_pass8_stray_candidate.cir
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
R35 VP OUT {R}k
R36 VP TRIM 38300
R37 0 SYM 1.5meg
D19 OUT 0 D4148
XC15 0 CAP CAP_SSL_TA CM={cm:.17g} ESR={esr:.17g} RL={rl:.17g}
X208 IN OUT CAP TRIM SYM VP VN 0 DBX208
.options method=gear reltol=3e-4 abstol=1e-11 vntol=1e-5 trtol=7 itl4=100
.end
''')
    s=Spice();s.source(p);s.cmd('op')
    assert abs(s.vec('v(in)')[0])<.01 and abs(s.vec('v(x208.log)')[0])<3
    s.cmd(f'tran 25u {end} 0 25u'); t=s.vec('time');assert t[-1]>=end*.999
    ts=np.arange(int(end*1000)*50)/50000;tc=ts.reshape(-1,50).mean(1)
    r=np.interp(ts,t,s.vec('v(out)')).reshape(-1,50).mean(1)
    win=.04 if db<2 else .02
    low=np.mean(r[(tc>t0-win)&(tc<t0)]);high=np.mean(r[(tc>t1-win)&(tc<t1)])
    f=.63212056 if db<2 else .63;target=low+f*(high-low)
    ix=np.flatnonzero((tc>t0)&(tc<t1)&(r<=target)); j=int(ix[0])
    attack=np.interp(target,r[j-1:j+1][::-1],tc[j-1:j+1][::-1])-t0
    sel=(tc>t1)&(r>high+.2*(low-high))&(r<high+.7*(low-high))
    rel=float(np.polyfit(tc[sel],r[sel],1)[0]/.006) if np.sum(sel)>4 else None
    return dict(C15_uF=cn,R35_kohm=R,step_dB=db,attack_ms=attack*1000,detector_step_dB=(low-high)/.006,release_dB_per_s=rel,end_s=float(t[-1]))
if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--output',type=Path,required=True)
    parser.add_argument('--workers',type=int,default=6)
    args=parser.parse_args()
    # Run from circuit/vintage for netlist include resolution.
    with tempfile.TemporaryDirectory() as folder:
        jobs=[(c,r,d,folder) for c,r in [(18.6,909),(22,768)] for d in (.25,.5,1,10,20,30)]
        result=[]
        with ProcessPoolExecutor(max_workers=args.workers) as exe:
            for fut in as_completed([exe.submit(run,j) for j in jobs]):
                row=fut.result();result.append(row);print(json.dumps(row),flush=True)
        args.output.write_text(json.dumps(sorted(result,key=lambda x:(x['C15_uF'],x['step_dB'])),indent=2)+'\n')
