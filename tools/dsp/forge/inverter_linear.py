"""Independent DC and linearized AC check of D1, units V, A, ohm."""
import math
from functools import lru_cache

RETURN = 1/(1/100+1/820)


def triode(v,h):
    return .00228*max(0,h+max(v,0)/65+.65)**1.5


@lru_cache(maxsize=32)
def dc(rail=410, rt=RETURN):
    def leg(total,r):
        lo, hi = 0,rail
        for _ in range(50):
            a = (lo+hi)/2
            if triode(a-total*(22470+rt),-470*total) > (rail-a)/r:
                hi = a
            else:
                lo = a
        return a

    lo, hi = 0,.01
    for _ in range(50):
        total = (lo+hi)/2
        a,b = leg(total,82000),leg(total,100000)
        if (rail-a)/82000+(rail-b)/100000 > total:
            lo = total
        else:
            hi = total
    return dict(a=a,b=b,k=total*(22470+rt),tail=total*(22000+rt))


def ac(freq,rail=410,series=820,shunt=0,inject=False,cap=0,rt=RETURN):
    # Unknowns g1,g2,k,tail,fb,a,b. Eliminate the two series RC loads.
    bias = dc(rail,rt)
    j = 2j*math.pi*freq
    load = 220000+1/(j*1e-7)
    gm = [.00342*((rail-bias[n])/r/.00228)**(1/3)
          for n,r in (("a",82000),("b",100000))]

    def residual(x,stim):
        src,send = (0,stim) if inject else (stim,0)
        g,h,k,t,f,a,b = x
        ia = gm[0]*(g-k+(a-k)/65)
        ib = gm[1]*(h-k+(b-k)/65)
        return [(g-t)/1e6+(g-src)*j*5e-10,
                (h-t)/1e6+(h-f)*j*1e-7,
                (k-t)/470-ia-ib,
                (2*t-g-h)/1e6+(t-k)/470+(t-f)/22000,
                f*(.01+shunt)+(f-send)/series+(f-t)/22000+(f-h)*j*1e-7,
                a/82000+a/load+ia+j*cap*a,b/100000+b/load+ib+j*cap*b]

    cols = [residual([int(i==k) for i in range(7)],0) for k in range(7)]
    rows = [list(row) for row in zip(*cols,residual([0]*7,-1))]
    for i in range(7):
        pivot = max(range(i,7),key=lambda k:abs(rows[k][i]))
        rows[i],rows[pivot] = rows[pivot],rows[i]
        rows[i] = [v/rows[i][i] for v in rows[i]]
        for k in range(7):
            if k!=i:
                rows[k] = [v-rows[k][i]*u for v,u in zip(rows[k],rows[i])]
    return tuple(row[-1]*220000/load for row in rows[-2:])
