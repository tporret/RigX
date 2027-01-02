"""G1 loop around F1, with ideal polarity reversal and isolated sense."""
from supply import circuit as supply
from reference import ROOT

SETTINGS = {"open":(0,0),"flat":(0,0),"presence":(1,0),"depth":(0,1),
            "both":(1,1),"edge":(.075,1)}
RUNS = [key+"_4u" for key in SETTINGS]+["edge_2u"]
PROBES = "sec fb bp bs pri gp gn".split()


def circuit(name):
    mode,step = name.split("_")
    p,d = SETTINGS[mode]
    base = supply("dynamic_5u").split(".save")[0]
    base = base.replace("FORGE F1 dynamic_5u","FORGE G1 "+name)
    base = base[:base.index("Venv")] + base[base.index(".func tri"):]
    base = base.replace("Bdrive src 0 V=V(env)*sin(2*pi*200*time)",
        "Bdrive src 0 V=if(time<450m,0.01*(sin(2*pi*96*time)+sin(2*pi*1000*time)+sin(2*pi*4000*time)),if(time<650m,2.2,0.1)*sin(2*pi*200*time))")
    loop = """CaHF a 0 68p
CbHF b 0 68p
"""
    if mode=="open":
        loop += "Rreturn fb 0 820"
    else:
        loop += """Epol sense 0 sec 0 -1
Rfilter sense lp 5600
Cfilter lp 0 10n
Ebuf send 0 lp 0 1
"""
        loop += "Rreturn fb send 820" if not d else """Rreturn fb depth 820
Rdepth depth send 2200
Cdepth depth send 1u"""
        if p:
            loop += f"\nCpresence fb 0 {680*p}n"
    return base.replace("Rreturn fb 0 820",loop)+f""".save {' '.join('V('+n+')' for n in PROBES)}
.tran 0 850m 0 {step}
.end
"""


if __name__=="__main__":
    for name in RUNS:
        (ROOT/f"G1_{name}.cir").write_text(circuit(name),encoding="ascii")
