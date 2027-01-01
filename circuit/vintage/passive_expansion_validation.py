"""Independent impedance and leakage comparison for the expanded MKII pass."""
import argparse, json, tempfile, math
from pathlib import Path
import numpy as np
from ngspice_runner import Spice
from ssl_cap_validation import expected, reverse_i

def ceramic_z(c,f,v,family):
    w=2*math.pi*f
    if family=='N750':
        return 1/(2*math.pi*1e6*c*(400+20*c/1e-12))+1/(1/1e10+1j*w*c)
    x=v*v
    d=1+x/2500.
    dq=1-.00004*(3*x+x*x/2500.)/(d*d)
    return 1+1/(1/1e10+1j*w*.975*c*dq+1j*w*.05*c/(1+1j*f/1000))

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--output',type=Path)
    args=parser.parse_args()
    lib=Path(__file__).with_name('ssl_passives.inc').resolve()
    fixtures=[
        ('C11',330e-9,'MKP',[0.,5.]),
        ('C32',1e-9,'MKP',[0.,15.]),
        ('C15',22e-6,'TA',[0.,.138,2.2,-.5]),
        ('C27',22e-6,'TA',[0.,11.36]),
        ('C28',22e-6,'TA',[0.,11.15]),
        ('C14',22e-12,'N750',[0.,10.]),
        ('C25',10e-12,'N750',[0.,10.]),
        ('C23',100e-12,'Y5P',[0.,10.,-10.,25.,-25.]),
        ('C22',150e-12,'Y5P',[0.,10.,-10.,25.,-25.])]
    result=[]
    spice=Spice()
    with tempfile.TemporaryDirectory() as tmp:
        f=Path(tmp)/'fixture.cir'
        for name,c,family,biases in fixtures:
            cap=(f'CAP_SSL_TA CM={{{name}CM}} ESR={{{name}ESR}} RL={{{name}RL}}' if family=='TA' else
                f'CAP_SSL_MKP C={c:.17g}' if family=='MKP' else f'CAP_DISC_{family} C={c:.17g}')
            for bias in biases:
                f.write_text(f'MKII expanded capacitor validation\n.include {lib}\nV1 A 0 DC {bias} AC 1\nXD A 0 {cap}\n.end\n')
                spice.source(f);spice.cmd('op')
                measured_i=-float(spice.vec('i(v1)')[0])
                v=float(spice.vec('v(xd.x)')[0])
                leakage=150e6 if family=='TA' else 2e11 if family=='MKP' else 1e10
                predicted_i=v/leakage+(reverse_i(v) if family=='TA' else 0)
                assert abs(measured_i-predicted_i)<1e-10,(name,bias,measured_i,predicted_i)
                spice.cmd('ac dec 20 20 1000000' if family in ('N750','Y5P') else 'ac dec 20 20 20000')
                freqs=spice.vec('frequency').real
                z=-1/spice.vec('i(v1)')
                oracle=np.array([expected(c,fr,v,family=='TA') if family in ('TA','MKP') else ceramic_z(c,fr,v,family) for fr in freqs])
                error=float(np.max(abs(z-oracle)/abs(oracle)))
                assert error<.0005,(name,bias,error)
                result.append(dict(cap=name,family=family,nominal_F=c,bias_V=bias,dielectric_V=v,DC_current_A=measured_i,expected_DC_A=predicted_i,points=len(freqs),max_complex_relative_error_pct=100*error))
        spice.source(Path(__file__).with_name('native_pass9_fixed_rail.cir'))
        assert not any('Error' in row for row in spice.log),spice.log[-10:]
    print(json.dumps(result,indent=2))
    if args.output:args.output.write_text(json.dumps(result,indent=2)+'\n')
if __name__=='__main__':main()
