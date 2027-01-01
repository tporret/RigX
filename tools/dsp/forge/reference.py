"""FORGE B1, fixed-bias AB1 pair. SI units. No production dependencies."""
from pathlib import Path

ROOT = Path(__file__).resolve().parent
# B+, screen, bias, peak per grid, plate-to-plate load
CASES = {"calibration": (450, 400, -37, 35, 5600),
         "holdout6600": (360, 270, -22.5, 22.5, 6600),
         "holdout3800": (360, 270, -22.5, 22.5, 3800)}
NODES = "gp gn ap an ip ineg sp sn sec".split()


def deck(case, step, functions=None, version="C1", cases=CASES):
    b, s, bias, peak, r = cases[case]
    version = "B1" if functions is None else version
    if functions is None:
        functions = f""".func plate(p,g) {{0.362*pow(screen/400,1.43)*pow(drive(g),2.4)*(1-exp(-pow(max(p,0)/(0.133*screen),2)))*(1+0.0003*(p-screen))}}
.func scr(p,g) {{0.028*pow(screen/400,1.5)*pow(drive(g),3)*(1+1.6*exp(-max(p,0)/(0.15*screen)))}}
"""
    return f"""FORGE {version} reduced 6L6GC pair {case} (current probes in V/A)
.param supply={b} screen={s} raa={r}
.func drive(g) {{max(0,1+g*400/(69*screen))}}
{functions}Vp gp 0 SINE({bias} {peak} 1k)
Vn gn 0 SINE({bias} {-peak} 1k)
Rload swing 0 {{raa/4}}
Bpair 0 swing I=plate(supply-V(swing),V(gp))-plate(supply+V(swing),V(gn))
Bap ap 0 V=supply-V(swing)
Ban an 0 V=supply+V(swing)
Bip ip 0 V=plate(V(ap),V(gp))
Bin ineg 0 V=plate(V(an),V(gn))
Bsp sp 0 V=scr(V(ap),V(gp))
Bsn sn 0 V=scr(V(an),V(gn))
Bsec sec 0 V=2*V(swing)/sqrt(raa/8)
.options plotwinsize=0 numdgt=15 reltol=1e-7
.save {' '.join('V('+n+')' for n in NODES)}
.tran 0 4m 0 {step}u
.end
"""


if __name__ == "__main__":
    for name in CASES:
        for us in (2, 1):
            (ROOT / f"{name}_{us}u.cir").write_text(deck(name, us), encoding="ascii")
