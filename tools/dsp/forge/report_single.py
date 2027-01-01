"""Single-ended A1 load lines, ET-T1515A page 2. Independent driven checks."""
import math
from statistics import fmean
from valve_c3 import valve

# B+, screen, grid peak (also bias magnitude), AC load, sheet Ip and Is in mA
EXAMPLES = [(250,250,14,2500,79,7.3),(300,200,12.5,4500,55,4.7),
            (350,250,18,4200,66,7)]


def loaded(b,s,peak,r,count):
    # An ideal transformer carries the AC component only. Solve the unknown
    # DC plate current so the average plate voltage equals the fixed supply.
    grids = [peak*(math.sin(math.tau*i/count)-1) for i in range(count)]

    def cycle(dc):
        top = b+r*dc
        for g in grids:
            lo,hi = 0,top
            for _ in range(32):
                p = (lo+hi)/2
                ip,ig = valve(g,p,s)
                if p+r*ip > top:
                    hi = p
                else:
                    lo = p
            yield ip,ig,p

    lo,hi = 0,.12
    for _ in range(27):
        dc = (lo+hi)/2
        if fmean(ip for ip,_,_ in cycle(dc))>dc:
            lo = dc
        else:
            hi = dc
    ip,ig,p = zip(*cycle(dc))
    if abs(fmean(p)-b)>.0001 or max(p)>900:
        raise ValueError("Unresolved load line")
    return 1000*fmean(ip),1000*fmean(ig)


if __name__ == "__main__":
    for b,s,peak,r,plate,screen in EXAMPLES:
        a = loaded(b,s,peak,r,128)
        z = loaded(b,s,peak,r,256)
        if max(abs(x-y) for x,y in zip(a,z))>.001:
            raise ValueError("Sampling error")
        print(b,"V, plate and screen mA",z,"sheet",plate,screen)
