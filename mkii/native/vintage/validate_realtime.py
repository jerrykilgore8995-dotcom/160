"""Compare optimized 44.1kHz probes to the frozen original 200/208 reference.
All amplitude comparisons use linear ratios, not ratios of dB values.
THD for the unity matrix is K2/K3 combined, as measured by rate_response_probe.
Limiting fixture includes K2-K20. Reports individual harmonics separately.
"""
import sys,json,math
from pathlib import Path
import numpy as np
from scipy.signal import periodogram
p=Path(sys.argv[1])
reference=Path(__file__).resolve().parents[3]/'circuit/vintage/REALTIME_REFERENCE.json'
r=json.loads(reference.read_text())
load=lambda key:json.loads((p/(key+'.json')).read_text())
def pct(actual,target):return 100*(actual/target-1) if target else None
def magnitude(a,b):return pct(10**(a/20),10**(b/20))
def within(v):return v is None or abs(v)<=5
results={'reference_commit':r['reference_commit'],'response':{},'timing':{},'imd':{},'limiting_thd':{},'noise':{},'program':{}}
gate=[]
def add(name,condition):gate.append((name,bool(condition)))
for k,x in r['unity_matrix'].items():
 y=load(k); h=math.hypot(x['K2_pct'],x['K3_pct']); hy=math.hypot(y['K2_pct'],y['K3_pct'])
 row=dict(hz=x['hz'],input_dBu=x['input_dBu'],reference=x,optimized=y,
          amplitude_error_percent=magnitude(y['gain_dB'],x['gain_dB']),
          phase_error_deg=y['phase_deg']-x['phase_deg'],K2_error_percent=pct(y['K2_pct'],x['K2_pct']),K3_error_percent=pct(y['K3_pct'],x['K3_pct']),THD_K2_K3_error_percent=pct(hy,h))
 results['response'][k]=row
 add(k,within(row['amplitude_error_percent']) and abs(row['phase_error_deg'])<=max(.1,.05*abs(x['phase_deg'])) and within(row['THD_K2_K3_error_percent']) and y['failed_solves']==0)
for k,x in r['timing'].items():
 y=load('timing'+k)
 row={'reference':x,'optimized':y,'attack_error_percent':pct(y['attack_ms'],x['attack_ms']),
      'release_error_percent':pct(y['central_release_dB_per_s'],x['central_release_dB_per_s']),'GR_delta_error_percent':pct(y['GR_delta_dB'],x['GR_delta_dB'])}
 results['timing'][k]=row
 add('timing'+k,all(within(row[q]) for q in ('attack_error_percent','release_error_percent','GR_delta_error_percent')) and y['failed_solves']==0)
for k,x in r['imd'].items():
 y=load('imd'+k);row={'reference':x,'optimized':y,'RSS_error_percent':pct(y['sideband_RSS_pct'],x['sideband_RSS_pct']),'AM_error_percent':pct(y['AM_IMD_pct'],x['AM_IMD_pct'])}
 results['imd'][k]=row;add('imd'+k,within(row['RSS_error_percent']) and within(row['AM_error_percent']) and y['failed_solves']==0)
for k,x in r['limiting_thd'].items():
 y=load('thd'+k)
 row={'reference':x,'optimized':y,'THD_error_percent':pct(y['THD_pct'],x['THD_pct']),'K2_error_percent':pct(y['K2_pct'],x['K2_pct']),'K3_error_percent':pct(y['K3_pct'],x['K3_pct'])}
 results['limiting_thd'][k]=row;add('thd'+k,within(row['THD_error_percent']) and y['failed_solves']==0)
for db,key in [(-20,'min'),(0,'linear'),(20,'max')]:
 a=np.fromfile(p/f'noise_{db}.bin',dtype=np.float64)
 f,S=periodogram(a,44100,window='hann',scaling='density')
 mask=(f>=20)&(f<=20000);v=1e6*math.sqrt(np.sum(S[mask])*44100/len(a))
 target=r['noise_linearized'][key]['linearized_output_uV_rms_excludes_deterministic_ripple']
 err=pct(v,target)
 results['noise'][str(db)]={'reference_linearized_uV_RMS':target,'optimized_runtime_uV_RMS':v,'error_percent':err}
 add('noise'+str(db),within(err))
for k,x in r['holdout_program'].items():
 a=np.fromfile(p/f'program_{k}.bin',dtype=np.float64).reshape(-1,3)
 y=float(np.sqrt(np.mean(a[:,1]**2)));gr=float(np.sqrt(np.mean(a[:,2]**2)))
 row={'output_RMS_error_percent':pct(y,x['output_RMS']),'GR_RMS_error_percent':pct(gr,x['GR_RMS']),'frames':len(a)}
 results['program'][k]=row
 add('program'+k,within(row['output_RMS_error_percent']) and within(row['GR_RMS_error_percent']) and len(a)==x['frames'])
results['benchmark']=load('benchmark');add('benchmark_p99',results['benchmark']['p99_ms']<results['benchmark']['deadline_ms'] and results['benchmark']['failed_solves']==0)
results['checks']=dict(gate)
results['pass_count']=sum(v for _,v in gate);results['total_count']=len(gate)
print(json.dumps(results,indent=2))
if '--check' in sys.argv and not all(v for _,v in gate):sys.exit(1)
