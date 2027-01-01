"""E1 primary-referred differential transformer and free-air speaker bench."""
from math import pi
from inverter import circuit as driver
from reference import ROOT

N2 = 6600/8
RM = 7.44*6.15/1.18
LM = RM/(2*pi*94*6.15)
CM = 6.15/(2*pi*94*RM)
PROBES = "pri core flux sec amps".split()
RUNS = ("speaker","resistor","stress","linear")


def circuit(case,step):
    stress = case in ("stress","linear")
    if stress:
        front = """FORGE E1 isolated low frequency test
Vgen gen 0 SINE(0 1400 20)
Rgen gen pri 6600
"""
    else:
        front = driver("loaded_2u").split("Rload swing")[0].replace("FORGE D2","FORGE E1")
        start = front.index("Bdrive ")
        front = front[:start]+"Vdrive src 0 SINE(0 1 94)\n"+front[front.index("Cin src"):]
        front += """Bpair 0 pri I=(plate(supply-V(pri)/2,V(gp))-plate(supply+V(pri)/2,V(gn)))/2
"""
    load = "Rdummy out 0 6600"
    if case=="speaker":
        load = f"""Rcoil out coil {7.44*N2}
Lcoil coil mot {0.0007*N2} Rser=0
Rmot mot 0 {RM*N2}
Lmot mot 0 {LM*N2} Rser=0
Cmot mot 0 {CM/N2}"""
    sat = "0" if case=="linear" else "1"
    return front+f"""Rprimary pri leak 160.5
Lleak leak core 47.2m Rser=0
Gflux 0 flux core 0 1
Cflux flux 0 1
Rdrift flux 0 100
Bmag core 0 I=V(flux)/1220*(1+{sat}*pow(abs(V(flux))/5,8))
Rsecondary core out {0.30*N2}
{load}
Bvolts sec 0 V=V(out)/sqrt(825)
Bamps amps 0 V=V(core,out)/(0.30*sqrt(825))
.options plotwinsize=0 numdgt=15 reltol=1e-6
.save {' '.join('V('+n+')' for n in PROBES)}
.tran 0 500m 0 {step}u
.end
"""


if __name__=="__main__":
    for case in RUNS:
        for step in (20,10):
            (ROOT/f"E1_{case}_{step}u.cir").write_text(circuit(case,step),encoding="ascii")
