"""Independent AC and DC checks of the SSL-derived one-port SPICE circuits."""
import argparse, json, tempfile, math, cmath
from pathlib import Path
import numpy as np
from ngspice_runner import Spice
from ssl_cap_profiles import ta_parameters

def ta_dq(v):
    x=v*v
    return 1+(2*.0012*v+3*.000175*x+.000175*x*x/9)/(1+x/9)**2

def reverse_i(v):
    x=max(0.,-v)
    return -2e-7*x*x/(x+.25)

def reverse_g(v):
    x=max(0.,-v)
    return 2e-7*x*(x+.5)/(x+.25)**2

def expected(c,f,bias,ta):
    w=2*math.pi*f
    if ta:
        cm,esr,rl=ta_parameters(c)
        tau=.0005
        fractions=(.003,.007,.022)
        times=(.001,.1,100.)
        y=1/150e6+reverse_g(bias)+1j*w*cm*ta_dq(bias)
    else:
        cm=c
        esr=.00045/(2*math.pi*10000*c)
        tau=1/(2*math.pi*1500)
        rl=.00032*(1+(2*math.pi*1000*tau)**2)/(2*math.pi*1000*c)
        fractions=(.00015,.00010,.00025)
        times=(.001,.1,100.)
        y=1/2e11+1j*w*cm
    y+=sum(1j*w*cm*k/(1+1j*w*t) for k,t in zip(fractions,times))
    return esr+rl/(1+1j*w*tau)+1/y

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--output',type=Path)
    args=parser.parse_args()
    result=[]
    lib=Path(__file__).with_name('ssl_passives.inc').resolve()
    spice=Spice()
    with tempfile.TemporaryDirectory() as tmp:
        path=Path(tmp)/'fixture.cir'
        for name,c,ta in [('C12',.33e-6,False),('C21',4.7e-6,True),('C35',22e-6,True)]:
            for bias in ([0.,2.2,-.5] if ta else [0.]):
                cap=(f'CAP_SSL_TA CM={{{name}CM}} ESR={{{name}ESR}} RL={{{name}RL}}' if ta else 'CAP_SSL_MKP C=.33u')
                path.write_text(f'SSL passive validation\n.include {lib}\nV1 A 0 DC {bias} AC 1\nXD A 0 {cap}\n.end\n')
                spice.source(path);spice.cmd('op')
                measured_i=-float(spice.vec('i(v1)')[0])
                dielectric_v=float(spice.vec('v(xd.x)')[0])
                predicted_i=dielectric_v/(150e6 if ta else 2e11)+(reverse_i(dielectric_v) if ta else 0)
                assert abs(measured_i-predicted_i)<1e-10,(measured_i,predicted_i)
                spice.cmd('ac dec 20 20 20000')
                freqs=spice.vec('frequency').real
                measured=-1/spice.vec('i(v1)')
                oracle=np.array([expected(c,f,dielectric_v,ta) for f in freqs])
                err=float(np.max(abs(measured-oracle)/abs(oracle)))
                assert err<.0005,(name,bias,err)
                result.append(dict(cap=name,bias_V=bias,dielectric_V=dielectric_v,DC_current_A=measured_i,expected_DC_A=predicted_i,points=len(freqs),max_complex_relative_error_pct=100*err))
        # Confirm the whole compressor deck parses with behavioral charge and
        # reverse leakage installed. Independent full transient parity is separate.
        spice.source(Path(__file__).with_name('native_pass9_fixed_rail.cir'))
        assert not any('Error' in row for row in spice.log),spice.log[-10:]
    print(json.dumps(result,indent=2))
    if args.output:args.output.write_text(json.dumps(result,indent=2)+'\n')
if __name__=='__main__':main()
