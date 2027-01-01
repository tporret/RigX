"""Check C1 through C3 valve surfaces, drive sweep and optional raw desktop simulations."""
import argparse
import csv
import math
from check_pair import ARCHIVE, solve, metrics, compare, gates
from reference import ROOT, CASES, NODES, deck
from read_pair import transient
import valve as c1
import valve_c2 as c2
import valve_c3 as c3
from check_pair import TARGET

# ET-T1515A p.2, single tube A1 pentode, V and mA
STATIC = [(250,250,-14,72,5), (300,200,-12.5,48,2.5), (350,250,-18,54,2.5)]


def surfaces(valve, refined):
    for p,s,g,plate,screen in STATIC:
        ip, ig = valve(g,p,s)
        gm = (valve(g+.01,p,s)[0]-valve(g-.01,p,s)[0])/.02
        rp = .02/(valve(g,p+.01,s)[0]-valve(g,p-.01,s)[0])
        print("A1 plate V, plate mA, screen mA, gm mS, rp kOhm",
              p,1000*ip,1000*ig,1000*gm,rp/1000)
        if refined and abs(rp/{250:22500,300:35000,350:33000}[p]-1) > .05:
            raise ValueError("Incremental plate resistance")
        if not (0 < gm < math.inf and 0 < rp < math.inf):
            raise ValueError("Invalid incremental response")
        if abs(1000*ip/plate-1) > .05 or abs(1000*ig/screen-1) > .15:
            raise ValueError(("Static current",p,s,g))
    for s in (200,250,270,300,350,400):
        for g in range(-75,1):
            prev, last = 0, math.inf
            for p in range(0,901,5):
                ip, ig = valve(g,p,s)
                if not (prev <= ip < .5 and 0 <= ig <= last and
                        (p or ip == 0) and (g > -69*s/400 or ip == ig == 0)):
                    raise ValueError(("Surface",p,s,g))
                prev, last = ip, ig


def run(folder=None, capture=False, version="C1"):
    model = {"C1":c1,"C2":c2,"C3":c3}[version]
    valve = model.valve
    surfaces(valve, model is not c1)
    cases = c3.PAIRS if model is c3 else CASES
    targets = {**TARGET, "pair250":(120,10,140,16,14.5,2),
               "pair270":(134,11,155,17,17.5,2)}

    def validate(case, m):
        failed = gates(case,m,targets)
        if model is not c1:
            t = targets[case]
            if case in CASES and abs(m["thd_pct"]-t[5])>.2:
                failed.append("AB1 THD")
            if abs(m["screen_mA"]/t[3]-1)>.10:
                failed.append("Driven screen")
            if model is c3 and abs(m["idleScreen_mA"]/t[1]-1)>.10:
                failed.append("Idle screen")
        if failed:
            raise ValueError((case,failed))

    for case in cases:
        for step in (1,2):
            if (ROOT/f"{version}_{case}_{step}u.cir").read_text()!=deck(case,step,model.FUNCTIONS,version,cases):
                raise ValueError("Valve deck mismatch")
        power = 0
        for level in (.25,.5,.75,1):
            ref = [solve(case,i,valve,level,cases) for i in range(1000)]
            m = metrics(ref)
            if not power < m["fundamental_W"] or not all(map(math.isfinite,m.values())):
                raise ValueError("Drive sweep")
            power = m["fundamental_W"]
            print(case,level,*[round(v,5) for v in list(m.values())[:6]])
        validate(case,m)
        if model is c3:
            for i, row in enumerate(ref):
                prior = solve(case,i,c2.valve,cases=cases)
                if row[:6]!=prior[:6] or row[-1]!=prior[-1]:
                    raise ValueError("C2 plate path changed")
        path = ARCHIVE/f"{case}_{version}.csv"
        if folder:
            fine, coarse = [transient(folder,f"{version}_{case}_{us}u",NODES,4,us*1e-6)
                            for us in (1,2)]
            errors = compare(ref*2,fine),compare(fine,coarse)
            print("relative errors",*errors)
            for rows in (fine,coarse):
                validate(case,metrics(rows))
            if max(errors)>.001:
                raise ValueError("LTspice mismatch")
            print(metrics(fine))
            if capture:
                with path.open("x",newline="") as out:
                    writer = csv.writer(out)
                    writer.writerow(["us",*NODES])
                    for i in range(0,1000,10):
                        writer.writerow([2000+i,*(f"{v:.10g}" for v in fine[i])])
        with path.open() as stream:
            reader = csv.reader(stream)
            if next(reader)!=["us",*NODES]:
                raise ValueError("Unexpected probes")
            data = [tuple(map(float,row)) for row in reader]
        if ([r[0] for r in data]!=list(range(2000,3000,10)) or
                any(len(r)!=10 or not all(map(math.isfinite,r)) for r in data) or
                compare(ref[::10],[r[1:] for r in data])>.001):
            raise ValueError("Valve fixture mismatch")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("folder", nargs="?")
    parser.add_argument("--capture",action="store_true")
    parser.add_argument("--model",choices=["C1","C2","C3"],default="C1")
    args = parser.parse_args()
    run(args.folder,args.capture,args.model)
