"""Compare a local pre-change Release run to the Phase A FORGE references."""
import csv
from hashlib import sha256
from pathlib import Path
import sys

root = Path(__file__).resolve().parents[3]
folder = root / 'docs/dsp/forge'
phase_h = '--phase-h' in sys.argv
args = [v for v in sys.argv[1:] if v!='--phase-h']
build = Path(args[0]) if args else root / 'build-release'


def read(path):
    with path.open(encoding='ascii', newline='') as stream:
        return list(csv.DictReader(stream))


for line in (folder/'BASELINE_0.9.83-A.sha256').read_text().splitlines():
    digest, name = line.split('  ', 1)
    if sha256((root/name).read_bytes().replace(b'\r\n', b'\n')).hexdigest()!=digest:
        raise ValueError(f'Historical reference changed: {name}')

ref = read(root/'docs/FORGE_RESPONSE.csv')
actual = read(build/'forge-Release.csv')
if len(ref)!=5318:
    raise ValueError('Unexpected response reference size')
changed = 0
for n,(old,new) in enumerate(zip(ref,actual,strict=True),1):
    expected = {k:v for k,v in old.items() if k not in ('before','coil_only','after')}
    expected['value'] = old['after']
    if phase_h and old["tube"]=="1" and old["wiring"]==old["split"]=="0" and old["probe"]!="load":
        # Keep identity and coverage strict. H's new levels are gated by RigXForgeRealtime.
        changed += expected["value"]!=new["value"]
        expected["value"] = new["value"]
    if expected!=new:
        raise ValueError(f'First response difference at data row {n}: {expected} vs {new}')
print(len(actual)-changed,'historical response rows reproduced,',changed,'new model values changed')
idle = read(build/'forge-idle-Release.csv')
if len(idle)!=72 or idle!=read(folder/'IDLE_0.9.83-A.csv'):
    raise ValueError('Idle values changed')
print(len(idle),'idle rows reproduced, worst residual',max(float(x['max_residual']) for x in idle))
for metric in ('error_db','error_deg'):
    items = [abs(float(x['value'])) for x in actual if x['probe']=='load' and x['metric']==metric]
    print(len(items),metric,'absolute maximum',max(items))
