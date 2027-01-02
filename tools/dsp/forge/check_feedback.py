"""G1 transient and archived complex gain checks."""
import argparse
import cmath
import csv
import math
from statistics import fmean
from feedback import response
from loop_decks import PROBES, ROOT, RUNS, SETTINGS, circuit
from read_pair import transient

FREQ = (96,1000,4000)
FILE = ROOT.parents[2]/"docs/dsp/forge/G1_feedback.csv"
FIELDS = ["run",*[f"{f}_{part}" for f in FREQ for part in ("real","imag")],
          "bp_light","bp_loud","bs_light","bs_loud","loud_rms","final_rms",
          "primary_peak","grid_max","hf_residual"]


def measure(folder,name):
    step = int(name.split("_")[1][:-1])
    rows = transient(folder,"G1_"+name,PROBES,850,step*1e-6,range(0,850000,10))
    sec,fb,bp,bs,pri,gp,gn = zip(*rows)
    if any(abs(v)/2>min(b,900-b) for b,v in zip(bp,pri)):
        raise ValueError((name,"plate domain"))
    def gain(f):
        return 2j*sum(v*cmath.exp(-2j*math.pi*f*i/100000)
                      for i,v in enumerate(sec[20000:45000],20000))/250
    def rms(x):
        return math.sqrt(fmean(v*v for v in x))
    # Late probe second difference highlights residual high-frequency ringing.
    return [*[a for f in FREQ for a in (gain(f).real,gain(f).imag)],
            *[fmean(x[a:a+5000]) for x in (bp,bs) for a in (40000,60000)],
            rms(sec[60000:65000]),rms(sec[80000:]),max(map(abs,pri)),
            max(max(gp),max(gn)),rms([a-2*b+c for a,b,c in
                                      zip(sec[80000:],sec[80001:],sec[80002:])])]


def check(folder=None,capture=False):
    if folder:
        data = {n:measure(folder,n) for n in RUNS}
    else:
        with FILE.open() as stream:
            reader = csv.reader(stream)
            if next(reader)!=FIELDS:
                raise ValueError("Columns")
            data = {row[0]:list(map(float,row[1:])) for row in reader}
    if list(data)!=RUNS:
        raise ValueError("Run list")
    for name,row in data.items():
        if (ROOT/f"G1_{name}.cir").read_text()!=circuit(name):
            raise ValueError("Stale deck")
        if len(row)!=len(FIELDS)-1 or not all(map(math.isfinite,row)):
            raise ValueError("Invalid metrics")
        mode = name.split("_")[0]
        errors = []
        gains = []
        for i,f in enumerate(FREQ):
            loop,src,_ = response(f,*SETTINGS[mode])
            h = complex(*row[2*i:2*i+2])
            gains.append(abs(h))
            errors.append(abs(h/(src if mode=="open" else src/(1+loop))-1))
        print(name,*[round(x,5) for x in gains+errors+row[6:]],flush=True)
        if max(errors)>.05 or row[-1]>.01:
            raise ValueError((name,"Gain, phase or ringing"))
    def mag(mode,i):
        return abs(complex(*data[mode+"_4u"][2*i:2*i+2]))
    if not (mag("flat",1)<mag("open",1) and mag("depth",0)>1.5*mag("flat",0)
            and mag("presence",2)>1.4*mag("flat",2)):
        raise ValueError("Polarity or voicing")
    def sag(mode):
        row = data[mode+"_4u"]
        return row[6]-row[7]
    if not 0<sag("flat")<sag("depth")<sag("open"):
        raise ValueError("Equal-input sag ordering")
    for x,y in zip(data["edge_2u"],data["edge_4u"]):
        if abs(x-y)>.005*max(1,abs(x)):
            raise ValueError(("Timestep",x,y))
    if folder and capture:
        with FILE.open("x",newline="") as stream:
            writer = csv.writer(stream)
            writer.writerow(FIELDS)
            for name,row in data.items():
                writer.writerow([name,*row])


if __name__=="__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("folder",nargs="?")
    parser.add_argument("--capture",action="store_true")
    args = parser.parse_args()
    check(args.folder,args.capture)
