"""D2 loaded AA864-derived driver into the fixed-rail C3 bench."""
from reference import ROOT, deck
from valve_c3 import FUNCTIONS

PROBES = "src g1 g2 k tail a b gp gn sec".split()
RUNS = ("loaded_2u","loaded_1u","control_1u")


def circuit(name):
    variant, step = name.split("_")
    pair = deck("calibration",1,FUNCTIONS,"C3")
    laws = pair[pair.index(".param supply"):pair.index("Vp gp")]
    laws = laws.replace("max(0,1+g*", "max(0,1+min(g,0)*")
    conductance = "200u" if variant=="loaded" else "0"
    return f"""FORGE D2 long tail {name}
{laws}.func tri(v,h) {{0.00228*pow(max(0,h+max(v,0)/65+0.65),1.5)}}
Vrail rail 0 410
Vbias bias 0 -37
Bdrive src 0 V=if(time<10m,0.2,if(time<30m,6,0.2))*sin(2*pi*1000*time)
Cin src g1 500p
Rg1 g1 tail 1Meg
Rg2 g2 tail 1Meg
Cref g2 fb 100n
Rk k tail 470
Rt tail fb 22k
Rf fb 0 100
Rreturn fb 0 820
Ra rail a 82k
Rb rail b 100k
Ba a k I=tri(V(a,k),V(g1,k))
Bb b k I=tri(V(b,k),V(g2,k))
Bg1 g1 k I=max(0,V(g1,k))/10k
Bg2 g2 k I=max(0,V(g2,k))/10k
Ca a x 100n
Cb b y 100n
Rx x bias 220k
Ry y bias 220k
Rs1 x gp 1500
Rs2 y gn 1500
Bload1 gp 0 I={conductance}*max(0,V(gp))
Bload2 gn 0 I={conductance}*max(0,V(gn))
Rload swing 0 {{raa/4}}
Bpair 0 swing I=plate(supply-V(swing),V(gp))-plate(supply+V(swing),V(gn))
Bsec sec 0 V=2*V(swing)/sqrt(raa/8)
.options plotwinsize=0 numdgt=15 reltol=1e-6
.save {' '.join('V('+n+')' for n in PROBES)}
.tran 0 350m 0 {step}
.end
"""


if __name__ == "__main__":
    for name in RUNS:
        (ROOT/f"D2_{name}.cir").write_text(circuit(name),encoding="ascii")
