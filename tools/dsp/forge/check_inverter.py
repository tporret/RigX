"""Compare loaded D2 transient, step refinement and conduction control."""
import argparse
import cmath
from valve_c3 import valve
import csv
import math
from statistics import fmean
from inverter import PROBES, RUNS, ROOT, circuit
from inverter_linear import ac, dc, triode
from read_pair import transient

TICKS = range(0,350000,20)
FOLDER = ROOT.parents[2]/"docs/dsp/forge"


def tone(x, harmonic=1):
    return 2j*sum(v*cmath.exp(-1j*math.tau*harmonic*i/50)
                  for i,v in enumerate(x))/len(x)


def charge_check(rows,loaded):
    # Reintegrate current in each coupling cap from the grid side.
    for plate,grid in ((5,7),(6,8)):
        integral = previous = worst = 0
        for i,row in enumerate(rows):
            ig = max(0,row[grid])/5000 if loaded else 0
            x = row[grid]+1500*ig
            current = (x+37)/220000+ig
            if i:
                integral += (previous+current)*.5*20e-6/100e-9
            previous = current
            error = integral+x-row[plate]+37+rows[0][plate]
            worst = max(worst,abs(error))
        if worst>.1:
            raise ValueError(("Coupling capacitor charge",grid,worst))
        print("Charge residual V",grid,worst)


def measure(rows):
    data = dict(zip(PROBES,zip(*rows)))
    for node,value in dc().items():
        if abs(data[node][0]-value)>.02:
            raise ValueError(("DC",node,data[node][0],value))
    # Reconstruct the secondary from the two measured grid traces.
    for *_,gp,gn,sec in rows[::53]:
        lo,hi = -450,450
        for _ in range(36):
            u = (lo+hi)/2
            diff = valve(min(0,gp),450-u,400)[0]-valve(min(0,gn),450+u,400)[0]
            if u>1400*diff:
                hi = u
            else:
                lo = u
        if abs(sec-2*u/math.sqrt(700))>.1:
            raise ValueError(("secondary",gp,gn,sec,u))
    stats = {}
    for node,expected in zip(("gp","gn"),ac(1000)):
        x = data[node]
        gain = tone(x[300:500])/.2
        if abs(gain/expected-1)>.02:
            raise ValueError(("gain",node,gain,expected))
        burst = x[1250:1500]
        stats[node] = (abs(gain),math.degrees(cmath.phase(gain)),min(burst),max(burst),
                       abs(tone(burst))/6,fmean(x[1550:1600])+37,fmean(x[-100:])+37)
    sec = data["sec"]
    stats["secondary"] = tuple(abs(tone(sec[i:i+50])) for i in (400,1400,1550,2000,4000,8900,17400))
    nominal = abs(tone(sec[400:450]))
    cycles = [abs(tone(sec[i:i+50]))/nominal for i in range(1500,len(sec),50)]
    stats["minimum ratio"] = min(cycles)
    stats["settling ms after burst"] = 1+max(
        (i for i,x in enumerate(cycles) if abs(x-1)>.01),default=-1)
    return stats


def check(folder=None,capture=False):
    for v,g,ma in [(100,-1,3),(170,-1,8.5),(200,-1,11.5),(250,-2,10)]:
        if abs(triode(v,g)*1000/ma-1)>.12:
            raise ValueError("ECC81 current")
    traces = {}
    results = {}
    for name in RUNS:
        stem = "D2_"+name
        if (ROOT/(stem+".cir")).read_text()!=circuit(name):
            raise ValueError("Deck changed")
        path = FOLDER/(stem+".csv")
        if folder:
            rows = transient(folder,stem,PROBES,350,int(name[-2])*1e-6,TICKS)
            traces[name] = rows
        else:
            with path.open() as stream:
                reader = csv.reader(stream)
                if next(reader)!=["us",*PROBES]:
                    raise ValueError("Probe mismatch")
                traces[name] = [tuple(map(float,r[1:])) for t,r in zip(TICKS,reader,strict=True)
                                if int(r[0])==t]
        rows = traces[name]
        if len(rows)!=len(TICKS) or any(len(r)!=len(PROBES) or not all(map(math.isfinite,r)) for r in rows):
            raise ValueError("Invalid waveform")
        charge_check(rows,name.startswith('loaded'))
        results[name] = measure(rows)
        print(name,results[name])
    coarse,fine,control = (traces[n] for n in RUNS)
    loaded = results["loaded_1u"]
    open_grid = results["control_1u"]
    if not (loaded["minimum ratio"] < .8 < open_grid["minimum ratio"]
            and loaded["settling ms after burst"] < 320):
        raise ValueError("Blocking and recovery")
    for key in ("gp","gn"):
        if not loaded[key][4] < open_grid[key][4] < loaded[key][0]:
            raise ValueError("Overload compression")
    for i in (7,8,9):
        diff = max(abs(a[i]-b[i]) for a,b in zip(coarse,fine))
        print(PROBES[i],"step delta V",diff)
        if diff>.5:
            raise ValueError("Step mismatch")
    for i in (7,8):
        if max(r[i] for r in control)<1 or max(r[i] for r in fine)>=max(r[i] for r in control):
            raise ValueError("Grid loading")
        if fmean(r[i] for r in fine[1550:1600]) >= fmean(r[i] for r in control[1550:1600])-1:
            raise ValueError("Missing bias shift")
        if abs(fmean(r[i] for r in fine[-100:])+37)>.5:
            raise ValueError("Incomplete recovery")
    if capture and folder:
        for name,rows in traces.items():
            with (FOLDER/f"D2_{name}.csv").open("x",newline="") as out:
                writer = csv.writer(out)
                writer.writerow(["us",*PROBES])
                for t,r in zip(TICKS,rows):
                    writer.writerow([t,*(f"{v:.9g}" for v in r)])


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("folder",nargs="?")
    parser.add_argument("--capture",action="store_true")
    args = parser.parse_args()
    check(args.folder,args.capture)
