"""Feed each optical snapshot to the Phase B bridge, without time-varying audio."""
import csv
import math
import sys
from pathlib import Path
from reference import DECK, CASES, analytic, nodal, read_deck, require


def summarize(source, output):
    with source.open(newline="") as f:
        rows = list(csv.DictReader(f))
    deck = read_deck(DECK)
    groups = {}
    for row in rows:
        key = float(row["hz"]),float(row["depth"])
        groups.setdefault(key,[]).append(row)
    require(set(groups)=={(r,d) for r in (.1,.5,1,2,4,8,12,15) for d in (0,.5,1)}, "coverage")
    metrics = []
    worst = 0
    for (rate,depth), group in sorted(groups.items()):
        require(len(group)==80, "one cycle at 80 phases")
        gains = []
        cells = []
        for i,row in enumerate(group):
            require(abs(float(row["phase"])-i/80)<1e-9, "phase grid")
            values = tuple(float(row[f"ohm{k}"]) for k in range(1,5))
            cells.append(values)
            for r,lo,hi in zip(values,CASES["bright"],CASES["dark"]):
                require(lo<=r<=hi,"cell bounds")
            # Reuse the mean branch wiring with the four instantaneous cell values.
            parts = [(k,p,n,c,values[int(p[-1])-1] if p.startswith("rmean") else v)
                     for k,p,n,c,v in deck]
            solved = nodal(parts,1000)
            expected = analytic(1000, {"mean":values})
            worst = max(worst,*(abs(solved[node]-h) for node,h in expected.items()))
            gains.append(20*math.log10(abs(solved["meanch"])))
        spans = [(min(v),max(v)) for v in zip(*cells)]
        for lo,hi in spans:
            require(hi/lo>1.01 if depth else hi/lo<1.000001, "depth behavior")
        metrics.append([rate,depth,*(v for pair in spans for v in pair),min(gains),max(gains)])
    require(worst<1e-8, "bridge mismatch")
    print(f"{len(rows)} snapshots, maximum bridge error {worst:.5g}")
    with output.open("w", newline="") as f:
        w=csv.writer(f,lineterminator="\n")
        w.writerow(["hz","depth"]+[f"cell{i}_{bound}_ohm" for i in range(1,5)
                   for bound in ("min","max")]+["chorus_1khz_min_db","chorus_1khz_max_db"])
        w.writerows(metrics)


if __name__=="__main__":
    summarize(Path(sys.argv[1]),Path(sys.argv[2]))
