"""Independent small-signal equivalent and E1 transient validation."""
import argparse
import cmath
import csv
import math
from statistics import fmean
from read_pair import transient
from inverter_linear import ac
from valve_c3 import valve
from transformer import ROOT, RUNS, PROBES, circuit

ARCHIVE = ROOT.parents[2]/"docs/dsp/forge"
N = math.sqrt(6600/8)


def speaker(f):
    return 7.44+2j*math.pi*f*.0007+7.44/1.18/(1/6.15+1j*(f/94-94/f))


def network(f,z):
    jw = 2j*math.pi*f
    mag = (jw+.01)*4*305
    branch = N*N*(.30+z)
    core = mag*branch/(mag+branch)
    primary = 160.5+jw*.0472+core
    return primary,core/(6600+primary)*z/(z+.30)/N


def incremental(f,z):
    # Linearize the pair around -37 V grid and 450 V plate. The series
    # source in network() is only a test impedance, remove it here.
    gm = (valve(-36.99,450,400)[0]-valve(-37.01,450,400)[0])/.02
    gp = (valve(-37,450.01,400)[0]-valve(-37,449.99,400)[0])/.02
    a,b = ac(f)
    zin,h = network(f,z)
    current = gm*(a-b)/2/(1+gp*zin/2)
    return current*(6600+zin)*h


def sweep():
    ref = abs(network(1000,8)[1])
    rise = abs(incremental(94,speaker(94))/incremental(94,8))
    if not 4 < rise < 4.2:
        raise ValueError("Incremental resonance gain")
    clean = stress_reference(False,True)
    driven = stress_reference(True,True)
    if abs(fundamental(clean)/(-1400j*network(20,8)[1])-1)>.005:
        raise ValueError("Linear integration")
    compression = 20*math.log10(abs(fundamental(driven)/fundamental(clean)))
    print("Core dB, H3 percent",compression,100*abs(fundamental(driven,3)/fundamental(driven)))
    if not compression<0 or not 5.5<max(stress_reference())<5.7:
        raise ValueError("Nonlinear reference")
    for f in (20,30,50,82,94,120,200,400,1000,2000,4000,8000,10000,20000,30000):
        z = speaker(f)
        p = network(f,z)[0]
        h = network(f,8)[1]
        db = 20*math.log10(abs(h)/ref)
        print(f,*(round(x,4) for x in (abs(z),abs(p),db,math.degrees(cmath.phase(h)))))
        if min(z.real,p.real)<=0 or (f>=30 and abs(db)>2):
            raise ValueError("Passivity or nominal response")
    if not abs(speaker(94))>40>abs(speaker(4000))>abs(speaker(400)):
        raise ValueError("Speaker resonance or inductive rise")


def fundamental(values,k=1):
    return 2*sum(x*cmath.exp(-2j*math.pi*k*i/500) for i,x in enumerate(values))/len(values)


def validate(case,rows):
    freq = 94 if case in ("speaker","resistor") else 20
    pri,core,flux,v,i = zip(*rows)
    z = speaker(freq) if case=="speaker" else 8
    volts = fundamental(v)
    measured = volts/fundamental(i)
    if abs(measured/z-1)>.005:
        raise ValueError(("Load",measured,z))
    # Flux still contains the turn-on transient. Check dLambda/dt locally
    # without assuming the end of the Fourier window wraps to its start.
    residual = max(abs((b-a)*500*freq - (u+w-.01*(a+b))/2)
                   for a,b,u,w in zip(flux,flux[1:],core,core[1:]))
    print("Flux residual V",residual)
    if residual>1:
        raise ValueError("Flux integration")
    if case=="linear" and abs(volts/(-1400j*network(freq,8)[1])-1)>.005:
        raise ValueError("Linear transfer")
    # Independent 25 us trapezoidal solution in report_load.py. Compare
    # total RMS because the reactive load produces measurable harmonics.
    expected = {"resistor":7.83551,"speaker":22.69606}
    if case in expected:
        rms = math.sqrt(fmean(x*x for x in v))
        if abs(rms/expected[case]-1)>.01:
            raise ValueError(("Loaded RMS",case,rms))
        if max(map(abs,pri))>=900:
            raise ValueError("C3 plate voltage outside 0-900 V domain")
    watts = fmean(a*b for a,b in zip(v,i))
    distortion = 100*math.hypot(*(abs(fundamental(v,k)) for k in range(2,11)))/abs(volts)
    print(case,"Z, V1 rms, W, THD, flux peak, primary peak",measured,
          abs(volts)/math.sqrt(2),watts,distortion,max(map(abs,flux)),max(map(abs,pri)))
    return abs(volts),distortion


def stress_reference(nonlinear=True,voltage=False):
    """Independent RK4 integration of primary current and flux linkage."""
    dt = 5e-6
    def rates(t,current,linkage):
        mag = linkage/1220*(1+nonlinear*(linkage/5)**8)
        core = (current-mag)*825*8.3
        drop = 1400*math.sin(40*math.pi*t)-6760.5*current-core
        return drop/.0472,core-linkage/100

    current = linkage = 0
    result = []
    for index in range(100000):
        t = dt*index
        if index>=60000 and index%20==0:
            mag = linkage/1220*(1+nonlinear*(linkage/5)**8)
            result.append((current-mag)*8*N if voltage else linkage)
        a,b = rates(t,current,linkage)
        c,d = rates(t+dt/2,current+a*dt/2,linkage+b*dt/2)
        e,g = rates(t+dt/2,current+c*dt/2,linkage+d*dt/2)
        h,j = rates(t+dt,current+e*dt,linkage+g*dt)
        current += dt*(a+2*c+2*e+h)/6
        linkage += dt*(b+2*d+2*g+j)/6
    return result


def check(folder,capture):
    sweep()
    stats = {}
    pending = []
    for case in RUNS:
        f = 94 if case in ("speaker","resistor") else 20
        ticks = [500000-(2000-i)*1e6/(500*f) for i in range(2000)]
        traces = []
        for step in (20,10):
            stem = f"E1_{case}_{step}u"
            if (ROOT/(stem+".cir")).read_text()!=circuit(case,step):
                raise ValueError("Stale deck")
            path = ARCHIVE/(stem+".csv")
            if folder:
                rows = transient(folder,stem,PROBES,500,step*1e-6,ticks)
            else:
                with path.open() as stream:
                    reader = csv.reader(stream)
                    if next(reader)!=["us",*PROBES]:
                        raise ValueError("Probe names")
                    rows = [tuple(map(float,r[1:])) for t,r in zip(ticks,reader,strict=True)
                            if abs(float(r[0])-t)<.001]
            if len(rows)!=2000 or any(len(r)!=5 or not all(map(math.isfinite,r)) for r in rows):
                raise ValueError("Invalid samples")
            stats[case] = validate(case,rows)
            if case in ("stress","linear") and step==10:
                reference = stress_reference(case=="stress")
                error = max(abs(r[2]-v) for r,v in zip(rows,reference,strict=True))
                print("RK4 flux error",error)
                if error>.01:
                    raise ValueError("Core mismatch")
            traces.append(rows)
            if folder and capture:
                pending.append((path,ticks,rows))
        worst = max(max(abs(x-y) for x,y in zip(a,b))/max(map(abs,b))
                    for a,b in zip(*(zip(*trace) for trace in traces)))
        print("step delta",worst)
        if worst>.005:
            raise ValueError("Step convergence")
    if not (stats["stress"][0]<stats["linear"][0] and stats["stress"][1]>stats["linear"][1]):
        raise ValueError("Core compression")
    if any(path.exists() for path,_,_ in pending):
        raise FileExistsError("Preserving previous E1 archive")
    for path,ticks,rows in pending:
        with path.open("x",newline="") as stream:
            writer = csv.writer(stream)
            writer.writerow(["us",*PROBES])
            for t,r in zip(ticks,rows):
                writer.writerow([f"{t:.6f}",*(f"{v:.10g}" for v in r)])


if __name__=="__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("folder",nargs="?")
    parser.add_argument("--capture",action="store_true")
    parser.add_argument("--sweep",action="store_true")
    args = parser.parse_args()
    if args.sweep:
        sweep()
    else:
        check(args.folder,args.capture)
