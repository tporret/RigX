"""Extract the optical transient fixture from a clean LTspice desktop run."""
from pathlib import Path
import bisect
import csv
import math
import re
import struct
import sys

def transient(folder, deck, probes, duration_ms, max_step):
    prefix = Path(folder) / deck
    if prefix.with_suffix(".cir").read_bytes().replace(b"\r",b"") != Path(__file__).with_name(deck+".cir").read_bytes().replace(b"\r",b""):
        raise ValueError("Different circuit")
    log = prefix.with_suffix(".log").read_text()
    if re.search(r"^\s*(fatal )?error[: ]", log, re.I|re.M) or "Total elapsed time" not in log:
        raise ValueError("Failed or incomplete simulation")
    raw = prefix.with_suffix(".raw").read_bytes()
    header, marker, body = raw.partition("Binary:\n".encode("utf-16-le"))
    lines = header.decode("utf-16-le").lower().splitlines()
    if not marker or "flags: real double forward nocompression" not in lines:
        raise ValueError("Expected uncompressed double transient")
    offset = lines.index("variables:")+1
    names = [line.split()[1] for line in lines[offset:]]
    required = ["time"]+[f"v({probe})" for probe in probes]
    if sorted(names) != sorted(required):
        raise ValueError(names)
    rows = list(struct.iter_unpack(f"<{len(names)}d",body))
    times = [r[0] for r in rows]
    if len(rows)!=int(next(x for x in lines if x.startswith("no. points:")).split(":")[1]):
        raise ValueError("Incomplete waveform")
    if not all(math.isfinite(v) for row in rows for v in row) or times[0]!=0 or times[-1]<duration_ms/1000-1e-8:
        raise ValueError("Invalid waveform")
    if not all(0<b-a<max_step*1.01 for a,b in zip(times,times[1:])):
        raise ValueError("Invalid step size")
    result = []
    for ms in range(duration_ms+1):
        t = ms/1000
        i = max(1,min(len(rows)-1,bisect.bisect_left(times,t)))
        fraction = (t-times[i-1])/(times[i]-times[i-1])
        vals = [a+(b-a)*fraction for a,b in zip(rows[i-1][1:],rows[i][1:])]
        result.append([ms,*(vals[names.index(k)-1] for k in required[1:])])
    return result

def extract(folder):
    rows = transient(folder,"optics",["lamp","memory","r1","r2","r3","r4"],1000,1e-5)
    return [[*row[:3],*(x*1e6 for x in row[3:])] for row in rows]

if __name__=="__main__":
    data=extract(sys.argv[1])
    with Path(sys.argv[2]).open("x",newline="",encoding="ascii") as f:
        writer=csv.writer(f,lineterminator="\n")
        writer.writerow("ms lamp memory ohm1 ohm2 ohm3 ohm4".split())
        writer.writerows(data)
