"""G1 reduced small-signal loop. F1 light-drive rail means held fixed."""
import cmath
import math
from inverter_linear import ac
from check_transformer import speaker, network, N
from valve_c3 import valve


def operating(g,p):
    s = 381.12
    for _ in range(10):
        ip,ig = valve(g,p,s)
        s = 381.12-470*ig
    return ip


GM = (operating(-36.99,382.56)-operating(-37.01,382.56))/.02
GP = (operating(-37,382.57)-operating(-37,382.55))/.02


def response(f,p=0,d=0,resistive=False):
    j = 2j*math.pi*f
    z = 8 if resistive else speaker(f)
    zin,h = network(f,z)
    scale = GM/2*(6600+zin)*h/(1+GP*zin/2)
    series = 820+2200*d/(1+j*2200*d*1e-6)
    def gain(inject):
        a,b = ac(f,372.46,series,j*p*680e-9,inject,68e-12,
                 1/(.01+1/(820+2200*d)))
        return (a-b)*scale
    loop = gain(True)/(1+j*56e-6)
    source = gain(False)
    mag = (j+.01)*1220
    branch = 2/GP+160.5+j*.0472
    zo = .3+mag*branch/(mag+branch)/N**2
    return loop,source,zo


def margin(p,d,resistive):
    # Positive frequencies plus conjugate symmetry. Multiple crossings at
    # the bass resonance require following every crossing, in both directions.
    prev = None
    pm = 180
    closest = math.inf
    rotation = 0
    gain_margin = math.inf
    crossings = []
    for i in range(-50,351):
        f = 10**(i/50)
        t = response(f,p,d,resistive)[0]
        closest = min(closest,abs(1+t))
        if prev is not None:
            rotation += cmath.phase((1+t)/(1+prev))
            if (abs(prev)-1)*(abs(t)-1)<=0:
                lo,hi = f/10**.02,f
                for _ in range(14):
                    mid = math.sqrt(lo*hi)
                    point = response(mid,p,d,resistive)[0]
                    if (abs(point)-1)*(abs(prev)-1)>0:
                        lo = mid
                    else:
                        hi = mid
                crossings.append(mid)
                pm = min(pm,180-abs(math.degrees(cmath.phase(point))))
            if prev.imag*t.imag<0:
                real = prev.real-prev.imag*(t.real-prev.real)/(t.imag-prev.imag)
                if real<0:
                    gain_margin = min(gain_margin,-20*math.log10(-real))
        prev = t
    if abs(rotation/math.pi)>.05 or pm<45 or closest<.5 or gain_margin<6:
        raise ValueError((p,d,resistive,pm,closest,rotation,gain_margin))
    return pm,closest,gain_margin,crossings


def sweep():
    for resistive in (False,True):
        checks = [(margin(p,d,resistive),p,d) for p in (0,.025,.05,.075,.1,.15,.25,.5,.75,1)
                  for d in (0,.25,.5,.75,1)]
        print("resistive",resistive,"minimum PM",min(checks),
              "distance",min(r[0][1] for r in checks),"GM",min(r[0][2] for r in checks))
    def impedance(f,p,d):
        t,_,z = response(f,p,d)
        return abs(z/(1+t*(1+z/speaker(f))))
    if not (impedance(94,0,0)<impedance(94,0,1)<abs(response(94)[2])
            and impedance(4000,0,0)<impedance(4000,1,0)):
        raise ValueError("Output damping")
    for f in (94,96,200,1000,4000):
        for p,d in ((0,0),(1,0),(0,1),(1,1)):
            t,x,zo = response(f,p,d)
            # Remove the speaker divider from measured return ratio.
            zout = zo/(1+t*(1+zo/speaker(f)))
            print(f,p,d,*(round(abs(v),4) for v in (x,x/(1+t),zo,zout)))


if __name__=="__main__":
    sweep()
