"""Compare new results against versioned, read-only baselines. No refresh mode."""
import csv
import math
from pathlib import Path
import sys

ROOT=Path(__file__).resolve().parents[3]/'docs/dsp/halo'
BASE=ROOT/'qualification'
# Absolute tolerances. Spectral bins below -110 dBc are numerical-floor probes.
LIMITS={'left_carrier_db':.05,'left_phase_deg':.5,'left_rms_dbfs':.05,
        'left_peak_dbfs':.1,'left_dc':1e-5,'mono_max_error':1e-6,'power_max_error':1e-6,
        'gain_db':.1,'phase_deg':.5,'group_samples':.1,'carrier_db':.05,
        'thd_dbc':1.,'imd3_dbc':1.,'fold3_dbc':1.,'control96_dbc':1.,'dc_dbfs':1.,'dbc':1.}

CURRENT=ROOT/'optimization'
TRIMS={'chorus':.55,'vibrato':.375,'bias':1.}

def phase_i_checks(run):
    """Retain Phase I voicing and require a real reduction in folded energy."""
    for name in ('response.csv','spectrum.csv'):
        with (BASE/name).open() as prior,(run/name).open() as actual:
            for x,y in zip(csv.DictReader(prior),csv.DictReader(actual),strict=True):
                voice=x['voice']
                if voice not in TRIMS:
                    continue
                field='gain_db' if name=='response.csv' else 'carrier_db'
                delta=float(y[field])-float(x[field])-20*math.log10(TRIMS[voice])
                if abs(delta)>(.02 if field=='gain_db' else .1):
                    raise ValueError((voice,field,'gain after trim',delta))
                if field=='gain_db':
                    phase=math.remainder(float(y['phase_deg'])-float(x['phase_deg']),360)
                    if abs(phase)>.1:
                        raise ValueError((voice,'phase shift',phase))
                elif float(x['peak'])==.9:
                    improvement=float(x['fold3_dbc'])-float(y['fold3_dbc'])
                    if improvement<18 or abs(float(y['thd_dbc'])-float(x['thd_dbc']))>1:
                        raise ValueError((voice,'fold or harmonic regression',improvement))
                    print(voice,'fold reduction dB',round(improvement,2))

def compare(ref,run):
    with ref.open(newline='') as a,run.open(newline='') as b:
        old,new=csv.DictReader(a),csv.DictReader(b)
        if old.fieldnames!=new.fieldnames:
            raise ValueError(f'{run} schema changed')
        count=0
        for count,(x,y) in enumerate(zip(old,new,strict=True),1):
            for field in x:
                u,v=x[field],y[field]
                if field not in LIMITS or not u:
                    if u!=v:
                        raise ValueError((run,count,field,u,v))
                    continue
                left,right=float(u),float(v)
                if not all(map(math.isfinite,(left,right))):
                    raise ValueError((run,count,field,u,v))
                if field.endswith('dbc') or field=='dc_dbfs':
                    left,right=max(left,-110),max(right,-110)
                delta=right-left
                if field.endswith('phase_deg'):
                    delta=math.remainder(delta,360)
                if abs(delta)>LIMITS[field]:
                    raise ValueError((run,count,field,u,v,LIMITS[field]))
        if not count:
            raise ValueError('Empty fixture')
        print(run.name,count,'rows passed')

if __name__=='__main__':
    compare(CURRENT/'audio.csv',Path(sys.argv[1]))
    for file in ('partials.csv','response.csv','spectrum.csv','sidebands.csv','waves.csv'):
        compare((BASE if file=='waves.csv' else CURRENT)/file,Path(sys.argv[2])/file)
    phase_i_checks(Path(sys.argv[2]))
