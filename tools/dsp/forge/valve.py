"""C1 static 6L6GC candidate. Volts in, amperes out. AB1 domain only."""
import math
from reference import CASES, ROOT, deck

FUNCTIONS = """.func emission(p,d) {0.362*pow(screen/400,1.43)*pow(d,2.4)*(1+(0.08+0.30*d*(1-d))*ln((max(p,0)+30)/(screen+30)))*(1-0.26*(d-0.46)*(1-d))}
.func ceiling(p) {0.31*pow(max(p,0)/75,1.35)}
.func blend(a,c) {a*c/pow(pow(a,8)+pow(c,8)+1e-40,0.125)}
.func plate(p,g) {blend(emission(p,drive(g)),ceiling(p))}
.func scr(p,g) {0.028*pow(screen/400,1.5)*pow(drive(g),3)*(1+1.6*exp(-max(p,0)/(0.18*screen))+0.11*(1-drive(g))+0.65*exp(-max(p,0)/60))}
"""


def valve(g, p, s):
    d = max(0, 1 + 400*g/(69*s))
    slope = .08 + .30*d*(1-d)
    a = .362*(s/400)**1.43*d**2.4*(1+slope*math.log((p+30)/(s+30)))
    a *= 1-.26*(d-.46)*(1-d)
    c = .31*(p/75)**1.35
    ip = a*c/(a**8+c**8+1e-40)**.125
    screen = .028*(s/400)**1.5*d**3*(1+1.6*math.exp(-p/(.18*s))
                                    +.11*(1-d)+.65*math.exp(-p/60))
    return ip, screen


if __name__ == "__main__":
    for case in CASES:
        for us in (1,2):
            (ROOT/f"C1_{case}_{us}u.cir").write_text(deck(case,us,FUNCTIONS),encoding="ascii")
