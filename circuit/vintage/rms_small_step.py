"""Measure the published 208 small-signal time constant in the physical SPICE circuit."""
from pathlib import Path
import tempfile
from ngspice_runner import Spice
import numpy as np,json
a=.55*.1*np.sqrt(2)
for db in [.5,1]:
 b=a*10**(db/20); t0=.4;t1=.75;end=.76
 fd=tempfile.NamedTemporaryFile(suffix='.cir',delete=False);fd.close();p=Path(fd.name)
 p.write_text(f'''Physical 208 small step
.include dbx208_pass8_stray_candidate.cir
.include models.lib
.include period_board_models.lib
.include passives.lib
.include ssl_passives.inc
VP VP 0 15
VN VN 0 -15
VCAR CAR 0 DC 1 SIN(0 1 1000 0 0 90)
VENV ENV 0 PWL(0 {a} {t0-1e-6} {a} {t0} {b} {t1} {b})
BSRC SRC 0 V={{v(CAR)*v(ENV)}}
R38 SRC IN 23.2k
R35 VP OUT 909k
R36 VP TRIM 38300
R37 0 SYM 1.5meg
D19 OUT 0 D4148
XC15 0 CAP CAP_SSL_TA CM={{C15CM}} ESR={{C15ESR}} RL={{C15RL}}
X208 IN OUT CAP TRIM SYM VP VN 0 DBX208
.options method=gear reltol=3e-4 abstol=1e-11 vntol=1e-5 trtol=7 itl4=100
.end
''')
 s=Spice();s.source(p);p.unlink();s.cmd('op');s.cmd(f'tran 25u {end} 0 25u');t=s.vec('time')
 ts=np.arange(int(end*1000)*50)/50000;tc=ts.reshape(-1,50).mean(1)
 r=np.interp(ts,t,s.vec('v(out)')).reshape(-1,50).mean(1)
 low=np.mean(r[(tc>t0-.04)&(tc<t0)]);high=np.mean(r[(tc>t1-.04)&(tc<t1)])
 ix=np.flatnonzero((tc>t0)&(tc<t1)&(r<=low+.63212056*(high-low)));j=int(ix[0])
 attack=np.interp(low+.63212056*(high-low),r[j-1:j+1][::-1],tc[j-1:j+1][::-1])-t0
 print(json.dumps(dict(step_dB=db,attack_ms=1000*attack,mean_low=float(low),mean_high=float(high),actual_step_dB=(low-high)/.006,end=float(t[-1]))),flush=True)
