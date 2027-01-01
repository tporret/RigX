"""Draw the archived LTspice trace without third-party plotting packages."""
import csv
from math import log10
from pathlib import Path

folder=Path(__file__).resolve().parents[3]/"docs/dsp/halo"
with (folder/"OPTICS_TRANSIENT.csv").open() as stream:
    reader=csv.reader(stream)
    next(reader)
    data=[list(map(float,row)) for row in reader]

svg=['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1080 670" width="1080" height="670">',
     '<title>HALO estimated lamp and four photocell transient responses</title>',
     '<rect width="1080" height="670" fill="#111b23"/>',
     '<g font-family="Segoe UI,Arial,sans-serif" fill="#dae6ed">']
def label(x,y,s,size=15,color="#dae6ed"):
    svg.append(f'<text x="{x}" y="{y}" font-size="{size}" fill="{color}">{s}</text>')
def line(x,y,a,b):
    svg.append(f'<path d="M{x} {y}L{a} {b}" stroke="#31404c"/>')
def plot(col,color,y):
    points=' '.join(f'{95+row[0]*.92:.2f},{y(row[col]):.2f}' for row in data)
    svg.append(f'<polyline fill="none" stroke="{color}" stroke-width="2.3" points="{points}"/>')
label(45,42,"HALO   /   Lamp and photocell recovery",26)
label(45,71,"LTspice transient   •   Estimated model   •   Shaded intervals show full and 65% drive",16,"#a8c1c9")
for start,end in [(50,350),(700,825)]:
    for top,height in [(128,155),(371,211)]:
        svg.append(f'<rect x="{95+.92*start}" y="{top}" width="{.92*(end-start)}" height="{height}" fill="#1c3641"/>')
for t in range(0,1001,100):
    x=95+.92*t
    for hi,lo in [(128,283),(371,582)]:line(x,hi,x,lo)
    label(x-10,607,t)
label(480,643,"Time (ms)")
label(45,109,"Normalized response",17)
label(665,109,"Filament",16,"#5de8d4")
label(790,109,"Slow exposure memory",16,"#f5bc68")
for v in (0,.5,1):
    y=283-155*v
    label(54,y+5,v)
    line(95,y,1015,y)
plot(1,"#5de8d4",lambda v:283-155*v)
plot(2,"#f5bc68",lambda v:283-155*v)
label(45,341,"Resistance (log scale)",17)
def resistance(v):return 582-211*log10(v/5000)/3
for v,name in [(5000,'5 kΩ'),(10000,'10 kΩ'),(100000,'100 kΩ'),(1000000,'1 MΩ'),(5000000,'5 MΩ')]:
    y=resistance(v)
    label(24,y+5,name)
    line(95,y,1015,y)
for i,c in enumerate(("#5de8d4","#f5bc68","#a3b2ff","#ff8da1")):
    label(620+100*i,341,f"Cell {i+1}",16,c)
    plot(i+3,c,resistance)
svg.append("</g></svg>")
(folder/"OPTICS.svg").write_bytes("\n".join(svg).encode())

