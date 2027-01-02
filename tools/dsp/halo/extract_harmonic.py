"""Check the LTspice grid nodes independently by nodal impedances."""
import csv
import math
from pathlib import Path
import re
import sys
from reference import raw_points, FREQ, require

folder = Path(sys.argv[1])
require((folder/'harmonic.cir').read_text()==Path(__file__).with_name('harmonic.cir').read_text(), 'deck changed')
log=(folder/'harmonic.log').read_text()
require('Total elapsed time' in log and not re.search(r'^\s*(fatal )?error[: ]',log,re.M|re.I),'bad log')
rows=[]
worst=0
for f,(hz,values) in zip(FREQ,raw_points(folder/'harmonic.raw'),strict=True):
    require(math.isclose(f,hz,rel_tol=1e-8),hz)
    s=2j*math.pi*hz
    r=500000
    path=r+1/(s*5e-9)
    tap=1/(1+220000*(s*10e-9+1/path))
    bass=tap*r/path
    treble=r/(r+1/(s*250e-12))
    row=[hz]
    for name,target in zip(('bass','treble','sum','diff'),(bass,treble,bass+treble,bass-treble)):
        actual=values[name]
        error=abs(actual-target)
        require(error<1e-6,(hz,name,actual,target))
        worst=max(error,worst)
        row.extend((actual.real,actual.imag))
    rows.append(row)
print(len(rows),'frequencies, max complex error',worst)
with open(sys.argv[2],'x',newline='',encoding='ascii') as out:
    writer=csv.writer(out,lineterminator='\n')
    writer.writerow('hz bass_re bass_im treble_re treble_im sum_re sum_im diff_re diff_im'.split())
    writer.writerows(rows)
