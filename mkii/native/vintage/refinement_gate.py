"""Regression gates for the user's accepted 10/20/30 dB circuit timing."""
import json
import sys
from pathlib import Path
p=Path(sys.argv[1])
baseline=Path(__file__).resolve().parents[3]/'circuit/vintage/RATE_AND_TIMING_VALIDATION.json'
prior=json.loads(baseline.read_text())['full_timing_after']
for r in prior:
    db=int(r['input_step_dB'])
    new=json.loads((p/f'host-timing-{db}.json').read_text())
    assert new['failed_solves']==0, new
    assert abs(new['attack_ms']-r['attack_ms'])<=.05, new
    assert abs(new['central_release_dB_per_s']-r['central_release_dB_per_s'])<=.5, new
    assert abs(new['GR_delta_dB']-r['GR_delta_dB'])<=.05, new
noise=json.loads((p/'noise-validation.json').read_text())
# Typical EIN figure is not a guaranteed production acceptance limit.
# Compare RMS voltage, not arithmetic division of negative decibels.
err=abs(10**((noise['runtime_band_EIN_dBu']+78)/20)-1)
assert err<=.10, noise
print('Accepted timing preserved; equivalent-input-noise voltage within 10% of -78dBm typical.')
