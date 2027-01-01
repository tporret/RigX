"""Offline C2 pentode law, nonpositive grid and 200-400 V screen."""
import math
from reference import CASES, ROOT, deck

FUNCTIONS = """.param orderK=2+6*pow(screen/400,8)
.func emit(p,d) {0.362*pow(screen/400,1.43)*pow(d,2.4)*((1+(0.08+0.30*d*(1-d))*ln((max(p,0)+30)/(screen+30)))*(1-0.26*(d-0.46)*(1-d))+0.26*pow(1-d,2)*(p-screen)/screen)}
.func ceiling(p) {0.31*pow(max(p,0)/75,1.35)}
.func blend(a,c) {a*c/pow(pow(max(0,a),orderK)+pow(c,orderK)+1e-40,1/orderK)}
.func plate(p,g) {blend(emit(max(p,0),drive(g)),ceiling(p))}
.func scr(p,g) {0.028*pow(screen/400,1.5)*pow(drive(g),3)*(1+1.6*exp(-max(p,0)/(0.18*screen))+0.11*(1-drive(g))+0.65*exp(-max(p,0)/60)+2.6*(1-screen/400)*exp(-max(p,0)/55))}
"""


def valve(g,p,s):
    d = max(0,1+400*g/(69*s))
    slope = .08+.30*d*(1-d)
    shape = (1+slope*math.log((p+30)/(s+30)))*(1-.26*(d-.46)*(1-d))
    shape += .26*(1-d)**2*(p-s)/s
    a = .362*(s/400)**1.43*d**2.4*shape
    c = .31*(p/75)**1.35
    n = 2+6*(s/400)**8
    ip = a*c/(a**n+c**n+1e-40)**(1/n)
    screen = .028*(s/400)**1.5*d**3*(1+1.6*math.exp(-p/(.18*s))
                 +.11*(1-d)+.65*math.exp(-p/60)+2.6*(1-s/400)*math.exp(-p/55))
    return ip,screen


if __name__ == "__main__":
    for case in CASES:
        for us in (1,2):
            (ROOT/f"C2_{case}_{us}u.cir").write_text(deck(case,us,FUNCTIONS,"C2"),encoding="ascii")
