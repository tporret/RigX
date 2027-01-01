"""Independent ideal transformer load-line solution and LTspice comparison."""
import cmath
import csv
import math
import argparse
from statistics import fmean
from reference import CASES, NODES, ROOT, deck

# ET-T1515A p. 2, pair mA at idle and full drive, output W, THD %
TARGET = {"calibration": (116, 5.6, 210, 22, 55, 1.8),
          "holdout6600": (88, 5, 132, 15, 26.5, 2),
          "holdout3800": (88, 5, 140, 11, 18, 2)}


def solve(case, i, model=None, level=1.0, cases=CASES):
    b, s, bias, peak, r = cases[case]
    v = level * peak * math.sin(math.tau*i/1000)
    gp, gn = bias+v, bias-v

    def currents(g, p):
        d = max(0, 1+g*400/(69*s))
        knee = -math.expm1(-(p/(.133*s))**2)
        plate = .362*(s/400)**1.43*d**2.4*knee*(1+.0003*(p-s))
        screen = .028*(s/400)**1.5*d**3*(1+1.6*math.exp(-p/(.15*s)))
        return plate, screen

    if model is not None:
        def currents(g, p):
            return model(g, p, s)

    lo, hi = -b, b
    for _ in range(44):
        u = (lo+hi)/2
        ip, sp = currents(gp, b-u)
        ine, sn = currents(gn, b+u)
        if u > r*(ip-ine)/4:
            hi = u
        else:
            lo = u
    return gp, gn, b-u, b+u, ip, ine, sp, sn, 2*u/math.sqrt(r/8)


def metrics(rows):
    gp, gn, ap, an, ip, ine, sp, sn, sec = zip(*rows)
    h = [abs(sum(x*cmath.exp(-1j*math.tau*k*i/1000) for i,x in enumerate(sec)))
         * 2/len(sec) for k in range(1, 11)]
    return dict(idlePlate_mA=1000*(ip[0]+ine[0]), idleScreen_mA=1000*(sp[0]+sn[0]),
                plate_mA=1000*(fmean(ip)+fmean(ine)), screen_mA=1000*(fmean(sp)+fmean(sn)),
                fundamental_W=h[0]**2/16, thd_pct=100*math.hypot(*h[1:])/h[0],
                gridMin_V=min(gp), gridMax_V=max(gp), plateMin_V=min(ap), plateMax_V=max(ap),
                secondaryRms_V=math.sqrt(fmean(x*x for x in sec)),
                **{f"H{k}_pct":100*x/h[0] for k,x in enumerate(h[1:],2)})


def gates(case, m, targets=TARGET):
    return [key for i,key in enumerate(m) if i in (0,1,4) and
            abs(m[key]/targets[case][i]-1) > {0:.05,1:.15,4:.10}[i]]


def analytic(case):
    for step in (1,2):
        if (ROOT/f"{case}_{step}u.cir").read_text() != deck(case,step):
            raise ValueError("Stale deck")
    rows = [solve(case,i) for i in range(1000)]
    b, s, bias, peak, r = CASES[case]
    for i,(gp,gn,ap,an,ip,ine,sp,sn,sec) in enumerate(rows):
        if (abs(ap+an-2*b)>1e-8 or min(ip,ine,sp,sn,ap,an)<0 or
                abs(sec+rows[(i+500)%1000][-1])>1e-8 or
                abs(sec**2/8 - (b-ap)*(ip-ine))>1e-7):
            raise ValueError("Pair symmetry or power balance")
    if abs(rows[0][-1])>1e-8 or rows[250][-1]<=0 or rows[250][2]>=b:
        raise ValueError("Grid-to-secondary polarity")
    return rows

ARCHIVE = ROOT.parents[2]/"docs/dsp/forge"


def compare(a,b):
    return max(max(abs(x-y) for x,y in zip(col,other))/max(map(abs,col))
               for col,other in zip(zip(*a),zip(*b)))


def check(folder=None):
    from read_pair import transient
    for case in CASES:
        ref = analytic(case)
        path = ARCHIVE/f"{case}_B1.csv"
        if folder:
            fine, coarse = [transient(folder,f"{case}_{step}u",NODES,4,step*1e-6)
                            for step in (1,2)]
            print(case,compare(ref*2,fine),compare(fine,coarse))
            if max(compare(ref*2,fine),compare(fine,coarse)) > .001:
                raise ValueError("Waveform disagreement")
            for label, rows in [("1us",fine),("2us",coarse)]:
                print(label, *[round(x,6) for x in metrics(rows).values()])
        with path.open() as stream:
            reader = csv.reader(stream)
            if next(reader)!=["us",*NODES]:
                raise ValueError("Probe mismatch")
            data = [tuple(map(float,row)) for row in reader]
        if ([r[0] for r in data]!=list(range(2000,3000,10)) or
                any(len(r)!=10 or not all(map(math.isfinite,r)) for r in data) or
                compare(ref[::10],[r[1:] for r in data])>.001):
            raise ValueError("Archived waveform mismatch")
        if folder and compare(fine[:1000:10],[r[1:] for r in data])>.001:
            raise ValueError("New LTspice run differs from archive")
        for rows in ([ref,fine,coarse] if folder else [ref]):
            failed = gates(case,metrics(rows))
            if failed:
                raise ValueError((case,failed))
        print(case,"idle and power gates passed")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("folder", nargs="?")
    check(parser.parse_args().folder)
