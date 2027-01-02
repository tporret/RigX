"""C3 screen-current correction for fixed rails. Inherit the frozen C2 plate."""
import math
import valve_c2 as c2
from reference import CASES, ROOT, deck

PAIRS = {**CASES, "pair250": (250,250,-16,16,5000),
         "pair270": (270,270,-17.5,17.5,5000)}

FUNCTIONS = c2.FUNCTIONS.replace(".func scr(", ".func baseIg(") + """.func weight(d) {exp(-pow(abs(d-0.57)/0.17,2))}
.func scr(p,g) {baseIg(p,g)*(1+(1-screen/400)*weight(drive(g))*(1.03/(1+exp(12*(max(0,p)/screen-1.15)))-0.07))}
"""


def valve(g,p,s):
    ip, ig = c2.valve(g,p,s)
    d = max(0,1+400*g/(69*s))
    bias_weight = math.exp(-((d-.57)/.17)**2)
    partition = 1.03/(1+math.exp(12*(p/s-1.15)))-.07
    return ip, ig*(1+(1-s/400)*bias_weight*partition)


if __name__ == "__main__":
    for case in PAIRS:
        for us in (1,2):
            (ROOT/f"C3_{case}_{us}u.cir").write_text(
                deck(case,us,FUNCTIONS,"C3",PAIRS),encoding="ascii")
