"""Compare matched copies on the same DI windows. No audio leaves the build tree."""
import csv
from pathlib import Path
import math
import statistics
import subprocess

root=Path('build-release/halo-J-di')
def windows(path):
    filters='asetnsamples=n=2400:p=0,astats=metadata=1:reset=1,ametadata=print:file=-'
    args=['-f','f32le','-ac','1','-ar','48000'] if path.suffix=='.f32' else []
    log=subprocess.check_output(['ffmpeg','-v','error',*args,'-i',path,'-af',filters,'-f','null','-'],text=True)
    def field(name):
        key='lavfi.astats.Overall.'+name+'='
        return [float(line[len(key):]) for line in log.splitlines() if line.startswith(key)]
    return field('RMS_level'),field('Peak_level')

rms,peak=windows(root/'input.f32')
active=[i for i,x in enumerate(rms) if -55<x<0]
q1,_,q3=statistics.quantiles([rms[i] for i in active],n=4)
sets={'quiet':[i for i in active if rms[i]<=q1],
      'loud':[i for i in active if rms[i]>=q3],
      'attack':[i for i in active if i and rms[i]-rms[i-1]>8],
      'decay':[i for i in active if i>=4 and rms[i-4]-rms[i]>6 and rms[i]<rms[i-1]]}
with (root/'windows.csv').open('w',newline='') as out:
    w=csv.writer(out)
    w.writerow('voice section count median_rms_delta_db median_peak_delta_db'.split())
    for path in sorted(root.glob('*-0.9.82-J.wav')):
        left=windows(path.with_name(path.name.replace('0.9.82-J','0.9.81')))
        right=windows(path)
        for kind,indices in sets.items():
            w.writerow([path.stem.removesuffix('-0.9.82-J'),kind,len(indices),*(round(statistics.median(b[i]-a[i] for i in indices),3)
                           for a,b in zip(left,right))])
