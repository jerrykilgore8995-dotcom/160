"""Actual five-transistor detector, energized peak initial bias; factory RC untouched.
Carrier-cycle averaging and 63% attack/central release regression."""
from pathlib import Path
from ngspice_runner import Spice
import numpy as np,sys,json,os
profile=os.environ.get("TIMING_PROFILE","ssl_tantalum")
cap="XC15 0 CAP CAP_PHYS C=21.89u ESR=1 RLEAK=1g CDA=.11u RDA=1.818181818meg" if profile=="tantalum" else "C15 CAP 0 22u"
if profile=="ssl_tantalum":cap="XC15 0 CAP CAP_SSL_TA CM={C15CM} ESR={C15ESR} RL={C15RL}"
assert profile in {"ssl_tantalum","tantalum","ideal"}
step=float(sys.argv[1]);base=float(sys.argv[2]) if len(sys.argv)>2 else -20
module=sys.argv[3] if len(sys.argv)>3 else 'dbx208_pass8_stray_candidate.cir'
f=float(sys.argv[4]) if len(sys.argv)>4 else 1000.;a=.55*10**(base/20)*np.sqrt(2);b=a*10**(step/20);t0=.10;t1=.20;end=.52
s=Spice();p=Path(f'rms_pass9_step_{step:g}_{base:g}_{f:g}_{profile}_scratch.cir')
p.write_text(f'''208 detector timing - component equations
.include {module}
.include models.lib
.include period_board_models.lib
.include passives.lib
.include ssl_passives.inc
VP VP 0 15
VN VN 0 -15
VCAR CAR 0 DC 1 SIN(0 1 {f} 0 0 90)
VENV ENV 0 PWL(0 {a} {t0-1e-6} {a} {t0} {b} {t1-1e-6} {b} {t1} {a} {end} {a})
BSRC SRC 0 V={{v(CAR)*v(ENV)}}
R38 SRC IN 23.2k
R35 VP OUT 909k
R36 VP TRIM 38300
R37 0 SYM 1.5meg
D19 OUT 0 D4148
{cap}
X208 IN OUT CAP TRIM SYM VP VN 0 DBX208
.options method=gear reltol=3e-4 abstol=1e-11 vntol=1e-5 trtol=7 itl4=100
.end
''')
s.source(p);s.cmd('op')
op={n:float(s.vec('v('+n+')')[0]) for n in ['in','out','cap','x208.log','x208.log2']}
print('OP',op,flush=True);assert abs(op['in'])<.01 and abs(op['x208.log'])<3 and abs(op['x208.log2'])<5
s.cmd(f'tran 25u {end} 0 25u');t=s.vec('time');assert t[-1]>=end*.999,(t[-1],s.log[-10:])
# use a fixed sample grid only for envelope averaging; no analytic timing curve
ts=np.arange(int(end*f)*50)/(f*50);tc=ts.reshape(-1,50).mean(1)
r=np.interp(ts,t,s.vec('v(out)')).reshape(-1,50).mean(1)
low=float(np.mean(r[(tc>t0-.02)&(tc<t0)]));high=float(np.mean(r[(tc>t1-.02)&(tc<t1)]))
ix=np.flatnonzero((tc>t0)&(tc<t1)&(r<=low+.63*(high-low)));j=int(ix[0]) if len(ix) else 0
attack=float(np.interp(low+.63*(high-low),r[j-1:j+1][::-1],tc[j-1:j+1][::-1])-t0) if j else None
sel=(tc>t1)&(r>high+.2*(low-high))&(r<high+.7*(low-high))
release=float(np.polyfit(tc[sel],r[sel],1)[0]/.006) if np.sum(sel)>4 else None
print(json.dumps(dict(profile=profile,step_dB=step,base_dB=base,hz=f,mean_low=low,mean_high=high,detector_delta_dB=(low-high)/.006,attack_ms=attack*1000 if attack is not None else None,release_dB_per_s=release,end=float(t[-1]),last_20ms=float(r[tc>end-.02].mean()),prestep_drift_mV=float(1000*(r[(tc>t0-.01)&(tc<t0)].mean()-r[(tc>t0-.02)&(tc<t0-.01)].mean())))),flush=True)
