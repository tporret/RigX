"""Offline frozen-light bridge. No plug-in dependencies or third-party modules."""
import argparse
import cmath
import csv
import math
from pathlib import Path
import struct

HERE = Path(__file__).resolve().parent
DECK = HERE / "univibe.cir"
# DAFx-19 Table 1, in SI units. Alpha drives emitter, minus beta collector.
CP = (15e-9, 220e-9, 470e-12, 4.7e-9)
A = (1.01, .98, .97, .95)
B = (1.11, 1.09, 1.10, 1.09)
BLOCK, SERIES = 1e-6, 4700
CASES = {
    "bright": (12700, 6860, 7690, 6220),
    "mean": (405000, 233000, 290000, 240000),
    "dark": (2790000, 2590000, 3320000, 4160000),
    "hold": (48000, 92000, 135000, 67000),
    "alt": (405000, 233000, 290000, 240000),
}
FREQ = [10**(1+i/40) for i in range(161)]


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def analytic(f, cases=CASES):
    s = 2j*math.pi*f
    result = {}
    for case, resistances in cases.items():
        wet = 1
        for i, resistance in enumerate(resistances):
            cp = 470e-9 if case == "alt" and i == 2 else CP[i]
            ke = BLOCK/(BLOCK+cp)
            pole = 1/((resistance+SERIES)*cp*ke)
            wet *= (A[i]*ke-B[i]*(1-ke+s/pole))/(1+s/pole)
            result[case+str(i+1)] = wet
        result[case+"ch"] = (1+wet)/2
    return result


def read_deck(path):
    # Read the actual SPICE components, without substituting the analytic parameters.
    parts = []
    for line in path.read_text(encoding="ascii").splitlines()[1:]:
        if not line or line[0] in ".*":
            continue
        name, p, n, *args = line.lower().split()
        kind = name[0]
        require(kind in "vrce", name)
        if kind == "v":
            require(args[:1] == ["ac"] and n == "0", name)
        if kind == "e":
            require(n == "0" and args[1] == "0", name)
        parts.append((kind, p, n, args[0], float(args[-1])))
    return parts


def nodal(parts, f):
    # Solve KCL on the passive nodes with the ideal source constraints.
    # Sparse elimination, independent of bridge order or filter decomposition.
    rows = {}
    sources = {}
    for k, p, n, control, value in parts:
        if k in "ve":
            sources[p] = (control if k == "e" else None, value)
            continue
        y = value*2j*math.pi*f if k == "c" else 1/value
        for node, other in ((p,n),(n,p)):
            if node == "0":
                continue
            row = rows.setdefault(node, {})
            row[node] = row.get(node, 0)+y
            if other != "0":
                row[other] = row.get(other, 0)-y
    rhs = dict.fromkeys(rows, 0j)
    for node, (control, gain) in sources.items():
        rows[node] = {node: 1}
        rhs[node] = 0j if control else gain
        if control:
            rows[node][control] = -gain
    names = list(rows)
    for i, col in enumerate(names):
        pivot = rows[col][col]
        for node in names[i+1:]:
            row = rows[node]
            if col not in row:
                continue
            factor = row.pop(col)/pivot
            for key, val in rows[col].items():
                if key != col:
                    row[key] = row.get(key,0)-factor*val
            rhs[node] -= factor*rhs[col]
    x = {}
    for node in reversed(names):
        row = rows[node]
        x[node] = (rhs[node]-sum(v*x[k] for k,v in row.items() if k != node))/row[node]
    return x


def raw_points(path):
    # LTspice normal (not FastAccess) binary AC, complex doubles, point-major.
    data = path.read_bytes()
    encoding = "utf-16-le" if data[1:2] == b"\0" else "ascii"
    marker = "Binary:\n".encode(encoding)
    if marker not in data:
        marker = "Binary:\r\n".encode(encoding)
    header, sep, body = data.partition(marker)
    require(sep, "Expected binary LTspice raw")
    lines = header.decode(encoding).lower().splitlines()
    def field(key):
        return next(line.split(":",1)[1].strip() for line in lines if line.startswith(key+":"))
    flags = field("flags").split()
    require("complex" in flags and not {"fastaccess","stepped"} & set(flags), flags)
    n = int(field("no. variables"))
    start = next(i for i,v in enumerate(lines) if v.strip()=="variables:")+1
    names = [line.split()[1] for line in lines[start:start+n]]
    require(names[0]=="frequency" and len(set(names))==n, names)
    fmt = struct.Struct("<"+"dd"*n)
    require(len(body)==fmt.size*len(FREQ) and int(field("no. points"))==len(FREQ), "AC grid size")
    for point in fmt.iter_unpack(body):
        yield point[0], {key[2:-1]: complex(point[2*i],point[2*i+1])
                         for i,key in enumerate(names) if key.startswith("v(")}


def check(points, output, tolerance):
    rows = []
    worst = 0
    for expected, (freq, values) in zip(FREQ, points, strict=True):
        require(math.isclose(freq, expected, rel_tol=1e-8), freq)
        for node, target in analytic(freq).items():
            actual = values[node]
            error = abs(actual-target)
            require(error < tolerance, (node,freq,actual,target,error))
            worst = max(error,worst)
            rows.append((freq,node,actual.real,actual.imag,20*math.log10(abs(actual)),
                         math.degrees(cmath.phase(actual)),error))
    if output:
        with output.open("w", newline="", encoding="ascii") as stream:
            writer = csv.writer(stream, lineterminator="\n")
            writer.writerow("hz node real imag gain_db phase_deg abs_complex_error".split())
            writer.writerows(rows)
    print(f"{len(rows)} complex comparisons passed, max error {worst:.4g}")
    for key in CASES:
        audio = [r for r in rows if r[1]==key+"ch" and 40<=r[0]<=16000]
        dip = min(audio, key=lambda r:r[4])
        print(f"{key}: lowest sampled chorus gain {dip[4]:.3f} dB at {dip[0]:.2f} Hz")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--raw", type=Path)
    parser.add_argument("--csv", type=Path)
    args = parser.parse_args()
    if args.raw:
        check(raw_points(args.raw), args.csv, 1e-5)
    else:
        parts = read_deck(DECK)
        check(((f,nodal(parts,f)) for f in FREQ), args.csv, 1e-8)
