"""F1 raw LTspice replay and 5 ms envelope regression. SI units."""
import argparse
import csv
import math
from statistics import fmean
from read_pair import transient
from supply import ROOT, PROBES, RUNS, circuit
from valve_c3 import valve

ARCHIVE = ROOT.parents[2]/"docs/dsp/forge"
TICKS = range(0,900000,25)
FIELDS = ["ms","bp","bs","rail","bp_min","bp_max","plate_A","screen_A",
          "rect_A","choke_A","driver_A","sec_rms","power_W","gp_max","gn_max"]


def replay(rows,resistance):
    # Reintegrate the supply from measured current demands only.
    dt = 25e-6
    state = (*rows[0][:3],rows[0][13])
    worst = [0.]*4

    def rates(x,i,row):
        bp,bs,rail,h = x
        source = 305*math.sqrt(2)*abs(math.cos(2*math.pi*60*i*dt-.43))
        rect = max(0,source-2.1-bp)/resistance
        feed = (bs-rail)/1000
        return ((rect-bp/440000-row[11]-h)/35e-6,
                (h-row[12]-feed)/20e-6,(feed-row[14])/20e-6,
                (bp-bs-108*h)/4)

    for i in range(1,len(rows)):
        a = rates(state,i-1,rows[i-1])
        pred = [v+dt*r for v,r in zip(state,a)]
        b = rates(pred,i,rows[i])
        state = [v+dt*(r+s)/2 for v,r,s in zip(state,a,b)]
        for j,probe in enumerate((0,1,2,13)):
            worst[j] = max(worst[j],abs(state[j]-rows[i][probe]))
    print("Peak replay errors V,V,V,A",worst)
    if max(worst[:3])>.2 or worst[3]>.0005:
        raise ValueError("Supply integration")


def extract(folder,name):
    step = int(name.split("_")[1][:-1])
    rows = transient(folder,"F1_"+name,PROBES,900,step*1e-6,TICKS)
    if not name.startswith("fixed"):
        replay(rows,45 if name.startswith("stiff") else 85)
    errors = [0.,0.]
    for row in rows:
        bp,bs,rail,sp,sn,gp,gn,pri = row[:8]
        if not (200<=min(sp,sn)<=max(sp,sn)<=400 and abs(pri)/2<=min(bp,900-bp)):
            raise ValueError(("C3 range",row))
        if min(gp,gn)<-100 or max(gp,gn)>1.5:
            raise ValueError("Outside cutoff or overload sweep")
        for g,p,s in ((gp,bp-pri/2,sp),(gn,bp+pri/2,sn)):
            if g<-75 and valve(g,p,s)!=(0,0):
                raise ValueError("Below-cutoff conduction")
    for row in rows[::13]:
        bp,bs,rail,sp,sn,gp,gn,pri = row[:8]
        pos = valve(min(0,gp),bp-pri/2,sp)
        neg = valve(min(0,gn),bp+pri/2,sn)
        for k in (0,1):
            errors[k] = max(errors[k],abs(pos[k]+neg[k]-row[11+k]))
    print("Plate and screen residuals A",errors)
    if max(errors)>.0005:
        raise ValueError("Valve current mismatch")
    result = []
    for i in range(0,len(rows),200):
        x = list(zip(*rows[i:i+200]))
        result.append([i//40,*(fmean(col) for col in x[:3]),min(x[0]),max(x[0]),
                       *(fmean(x[k]) for k in (11,12,10,13,14)),
                       math.sqrt(fmean(v*v for v in x[8])),
                       fmean(v*a for v,a in zip(x[8],x[9])),max(x[5]),max(x[6])])
    return result


def mean(rows,start,end,col):
    return fmean(row[col] for row in rows[start//5:end//5])


def check(folder=None,capture=False):
    for s in range(200,401,5):
        for p in range(0,901,10):
            for g in range(-100,-74):
                if valve(g,p,s)!=(0,0):
                    raise ValueError("Cutoff sweep")
    data = {}
    for name in RUNS:
        stem = "F1_"+name
        if (ROOT/(stem+".cir")).read_text()!=circuit(name):
            raise ValueError("Stale supply deck")
        path = ARCHIVE/(stem+".csv")
        if folder:
            rows = extract(folder,name)
        else:
            with path.open() as stream:
                reader = csv.reader(stream)
                if next(reader)!=FIELDS:
                    raise ValueError("Envelope columns")
                rows = [list(map(float,r)) for r in reader]
        if len(rows)!=180 or any(len(r)!=len(FIELDS) or r[0]!=i*5 or
                not all(map(math.isfinite,r)) for i,r in enumerate(rows)):
            raise ValueError("Envelope samples")
        data[name] = rows
        print(name,"B+, screen, driver, RMS, W")
        for a,b in [(200,250),(250,275),(400,450),(500,550),(550,575),
                    (600,625),(650,675),(850,900)]:
            print(a,*(round(mean(rows,a,b,c),4) for c in (1,2,3,11,12)))
    coarse,dyn,fixed,stiff = (data[k] for k in RUNS)
    for a,b in zip(coarse,dyn):
        for j in range(1,len(FIELDS)):
            if abs(a[j]-b[j])>(.0001 if 6<=j<=10 else .01):
                raise ValueError(("Timestep",FIELDS[j]))
    for col in (1,2,3):
        idle = mean(dyn,200,250,col)
        drop = idle-mean(dyn,400,450,col)
        if abs(idle-mean(fixed,200,250,col))>.2 or not 15<drop<25:
            raise ValueError("Rail match or sag")
        if abs(mean(dyn,850,900,col)-idle)>1:
            raise ValueError("Recovery")
        if not 0<mean(stiff,200,250,col)-mean(stiff,400,450,col)<drop:
            raise ValueError("Source sensitivity")
    if not .90<mean(dyn,400,450,11)/mean(fixed,400,450,11)<.97:
        raise ValueError("Compression")
    if capture and folder:
        for name,rows in data.items():
            with (ARCHIVE/f"F1_{name}.csv").open("x",newline="") as stream:
                writer = csv.writer(stream)
                writer.writerow(FIELDS)
                writer.writerows(rows)


if __name__=="__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("folder",nargs="?")
    parser.add_argument("--capture",action="store_true")
    args = parser.parse_args()
    check(args.folder,args.capture)
