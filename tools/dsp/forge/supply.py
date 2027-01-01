"""F1 reduced AA864-derived supply feeding the E1 composite."""
from transformer import circuit as transformer
from reference import ROOT

RUNS = ("dynamic_10u","dynamic_5u","fixed_5u","stiff_5u")
PROBES = "bp bs rail sp sn gp gn pri sec amps rect draw screenload choke driver".split()


def circuit(name):
    variant,step = name.split("_")
    base = transformer("speaker",10)
    laws = base[base.index(".func drive"):base.index(".func tri")]
    for fn,args in (("drive","g"),("emit","p,d"),("plate","p,g"),
                    ("baseIg","p,g"),("scr","p,g")):
        laws = laws.replace(f"{fn}({args})",f"{fn}({args},s)")
    laws = laws.replace("screen","s").replace("emit(max(p,0),drive(g,s))",
        "emit(max(p,0),drive(g,s),s)").replace("orderK","(2+6*pow(s/400,8))")
    laws = laws.replace("blend(a,c)","blend(a,c,s)").replace("ceiling(p))","ceiling(p),s)")
    laws = "\n".join(line for line in laws.splitlines() if not line.startswith(".param"))
    front = base[base.index(".func tri"):base.index("Bpair")].replace("Vrail rail 0 410","")
    front = front.replace("Vdrive src 0 SINE(0 1 94)",
        "Bdrive src 0 V=V(env)*sin(2*pi*200*time)")
    load = base[base.index("Rprimary"):base.index(".save")]
    supply = """Vbp bp 0 382.57
Vbs bs 0 381.10
Vrail rail 0 372.4
Vrect rect 0 0
Vchoke choke 0 0""" if variant=="fixed" else f"""Brect rect 0 V=max(0,305*sqrt(2)*abs(cos(2*pi*60*time-0.43))-2.1-V(bp))/{45 if variant=='stiff' else 85}
Gcharge 0 bp rect 0 1
Cmain bp 0 35u
Rbleed bp 0 440k
Lch bp wire 4 Rser=0
Rch wire bs 108
Bchoke choke 0 V=V(wire,bs)/108
Cscreen bs 0 20u
Rdrop bs rail 1k
Cdriver rail 0 20u"""
    return f"""FORGE F1 {name}
{laws}
{supply}
Ipre rail 0 5m
Venv env 0 PWL(0 .1 250m .1 251m 2.2 450m 2.2 451m .1 550m .1 551m 2.2 575m 2.2 576m .1 600m .1 601m 2.2 625m 2.2 626m .1 650m .1 651m 2.2 675m 2.2 676m .1)
{front}Bdriver driver 0 V=V(rail,a)/82k+V(rail,b)/100k+5m
Rsg1 bs sp 470
Rsg2 bs sn 470
Bsg1 sp 0 I=scr(V(bp)-V(pri)/2,V(gp),max(1,V(sp)))
Bsg2 sn 0 I=scr(V(bp)+V(pri)/2,V(gn),max(1,V(sn)))
Bscreen screenload 0 V=(V(bs,sp)+V(bs,sn))/470
Bip ip 0 V=plate(V(bp)-V(pri)/2,V(gp),max(1,V(sp)))
Bin ineg 0 V=plate(V(bp)+V(pri)/2,V(gn),max(1,V(sn)))
Bdraw draw 0 V=V(ip)+V(ineg)
Gplates bp 0 draw 0 1
Gpair 0 pri ip ineg 0.5
{load}.nodeset V(bp)=380 V(bs)=378 V(sp)=377 V(sn)=377 V(rail)=370
.save {' '.join('V('+n+')' for n in PROBES)}
.tran 0 900m 0 {step}
.end
"""


if __name__=="__main__":
    for name in RUNS:
        (ROOT/f"F1_{name}.cir").write_text(circuit(name),encoding="ascii")
