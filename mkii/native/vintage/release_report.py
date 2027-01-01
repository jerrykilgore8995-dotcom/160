"""Evaluate the timing probe's logged, drive-derived dB GR.
Fit the 10–70% recovery interval (not 95% settling); report first 63%
crossing and actual plateau, with finite-tail controls kept separate.
"""
import json
import sys
from pathlib import Path
import numpy as np

def measure(path):
    info=json.loads(path.with_suffix('.json').read_text())
    a=np.fromfile(path,dtype=np.float64).reshape(-1,7)
    assert len(a)>500 and np.isfinite(a).all()
    hi=float(a[a[:,0]<-.001,1].mean())
    lo=float(a[-40:,1].mean())
    depth=hi-lo
    mask=(a[:,0]>0)&(a[:,1]>lo+.3*depth)&(a[:,1]<lo+.9*depth)
    assert np.sum(mask)>=2
    rate=float(-np.polyfit(a[mask,0],a[mask,1],1)[0])
    target=lo+.37*depth
    i=np.flatnonzero((a[:,0]>0)&(a[:,1]<=target))[0]
    ts=float(np.interp(target,a[i-1:i+1,1][::-1],a[i-1:i+1,0][::-1]))
    return dict(**info,actual_GR_dB=hi,final_GR_dB=lo,
                release_dB_per_s=rate,recovery63_ms=1000*ts,
                nominal63_ms=1000*.63*depth/120,
                slope_error_percent=100*(rate/120-1))

if __name__=='__main__':
    p=Path(sys.argv[1])
    report={str(t):{str(d):measure(p/f'tail{t}_{d}.bin') for d in (1,3,5,10,20,30,40)} for t in (-100,-2)}
    for t,rows in report.items():
        for d,r in rows.items():
            assert r['failed_solves']==0 and abs(r['actual_GR_dB']-float(d))<.05
            if '--check' in sys.argv and t=='-100':
                assert abs(r['slope_error_percent'])<=5
    print(json.dumps(report,indent=2))
