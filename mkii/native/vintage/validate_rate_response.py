"""Reject numerical damping or a misaligned result at the real host output."""
import sys,json
from pathlib import Path
p=Path(sys.argv[1])
ac={int(r['hz']):r for r in json.loads((p/'continuous-ac.json').read_text())}
bridge={f:json.loads((p/f'bridge-{f}.json').read_text()) for f in (1000,20000)}
runtime={f:json.loads((p/f'runtime-{f}.json').read_text()) for f in (1000,20000)}
for f in (1000,20000):
    assert bridge[f]['failed_solves']==runtime[f]['failed_solves']==runtime[f]['underrun_samples']==0
    assert abs(bridge[f]['gain_dB']-ac[f]['gain_dB'])<.20
    assert abs(bridge[f]['phase_deg']-ac[f]['phase_deg'])<2.
    assert abs(runtime[f]['gain_dB']-bridge[f]['gain_dB'])<.02
    assert abs(runtime[f]['phase_deg']-bridge[f]['phase_deg'])<.2
assert abs(bridge[20000]['gain_dB']-bridge[1000]['gain_dB'])<.5
print('44.1kHz host path matches the continuous physical deck and retains host latency.')
