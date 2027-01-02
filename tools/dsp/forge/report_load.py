"""Independent 94 Hz level sweep. Linear D2 drive, nonlinear C3 plates.
Trapezoidal linear magnetizing branch, all states primary-referred.
"""
from math import sin,cos,pi,sqrt
from inverter_linear import ac
from transformer import LM,CM,RM,N2
from valve_c3 import valve


def solve(reactive,level,us):
    dt = us*1e-6/2
    a,b = ac(94)
    r = N2*(.30+(7.44 if reactive else 8))
    coil = N2*.0007/dt if reactive else 0
    mot = N2/(1/RM+dt/LM+CM/dt) if reactive else 0
    z = r+coil+mot
    zk = 1/(1/z+dt/1220)
    zp = 160.5+.0472/dt+zk
    leak_hist = mag_hist = coil_hist = cap_hist = ind_hist = 0
    wave = []
    for k in range(1,500000//us+1):
        phase = 2*pi*94*k*2*dt
        x,y = level*sin(phase),level*cos(phase)
        g1 = -37+a.real*x+a.imag*y
        g2 = -37+b.real*x+b.imag*y
        offset = mot*(cap_hist-ind_hist)
        history = offset-coil_hist
        shift = zk*(history/z-mag_hist)
        bias = shift-leak_hist
        lo,hi = -900,900
        for _ in range(24):
            v = (lo+hi)/2
            i = (valve(g1,450-v/2,400)[0]-valve(g2,450+v/2,400)[0])/2
            if v>zp*i+bias:
                hi = v
            else:
                lo = v
        primary = (v-bias)/zp
        core = shift+zk*primary
        leak_hist = 2*.0472*primary/dt-leak_hist
        mag = mag_hist+core*dt/1220
        mag_hist = 2*mag-mag_hist
        secondary = primary-mag
        coil_hist = 2*coil*secondary-coil_hist
        vm = mot*secondary+offset
        cap_hist = 2*CM*vm/(dt*N2)-cap_hist
        ind_hist += 2*dt*vm/(LM*N2)
        if k*us>250000:
            wave.append((core-.30*N2*secondary)/sqrt(N2))
    return sqrt(sum(x*x for x in wave)/len(wave))


if __name__=="__main__":
    for step in (50,25):
        for amplitude in (.1,1):
            print(step,amplitude,*(solve(load,amplitude,step) for load in (False,True)))
