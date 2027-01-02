"""FORGE J. Separate absolute engineering flags from change detection."""
import argparse
import cmath
import csv
import math
from hashlib import sha256
from pathlib import Path

DOC = Path(__file__).resolve().parents[3] / "docs/dsp/forge"
BASE = DOC / "SCIENCE_0.9.83-J.csv"
RATES = (44100, 48000, 88200, 96000, 192000)


def verify_archive():
    manifest = DOC / "BASELINE_0.9.83.sha256"
    for line in manifest.read_text(encoding="ascii").splitlines():
        digest, name = line.split("  ", 1)
        content = (DOC.parents[2] / name).read_bytes().replace(b"\r\n", b"\n")
        if sha256(content).hexdigest() != digest:
            raise ValueError(f"FORGE reference changed: {name}")


def read(path):
    data = {}
    with path.open(newline="") as f:
        rows = csv.reader(f)
        if next(rows) != ["rate","test","hz","setting","metric","value"]:
            raise ValueError("wrong schema")
        for rate, test, hz, setting, metric, value in rows:
            key = int(rate), test, int(hz), float(setting), metric
            if key in data or not all(map(math.isfinite, (float(setting), float(value)))):
                raise ValueError(key)
            data[key] = float(value)
    return data


def compare(actual, expected):
    if actual.keys() != expected.keys():
        raise ValueError(("coverage changed", actual.keys() ^ expected.keys()))
    errors = []
    for key, ref in expected.items():
        x, metric = actual[key], key[-1]
        if metric == "phase_deg":
            error, limit = abs(math.remainder(x-ref, 360)), .5
        elif metric.endswith(("_dbc","_dbfs")):
            # Do not score movement below the measurement floor.
            error, limit = abs(max(-110,x)-max(-110,ref)), 1.
        elif metric == "gain_db":
            error, limit = abs(x-ref), .05
        else:
            error, limit = abs(x-ref), .01*max(abs(ref), .01)
        if error > limit:
            errors.append((key, ref, x))
    if errors:
        raise ValueError((len(errors), "regressions", errors[:5]))
    print(len(actual), "baseline checks passed")


def report(d, output):
    failed = []
    with (DOC/"G1_feedback.csv").open() as f:
        refs = list(csv.DictReader(f))
    with output.open("w",newline="") as f:
        w = csv.writer(f)
        w.writerow(["rate","reference","hz","gain_error_db","phase_error_deg"])
        for rate in RATES:
            gain, phase = [], []
            for row in refs:
                name = row["run"]
                mode = name.split("_")[0]
                for hz in (96,1000,4000):
                    z = complex(*(d[rate,mode,hz,0,k] for k in ("real","imag")))
                    ref = complex(*(float(row[f"{hz}_{k}"]) for k in ("real","imag")))
                    ratio = z/ref
                    g = 20*math.log10(abs(ratio))
                    p = math.degrees(cmath.phase(ratio))
                    w.writerow([rate,name,hz,g,p])
                    if name.endswith("_4u"):
                        gain.append(abs(g))
                        phase.append(abs(p))
            if len(gain)!=18 or max(gain)>.5 or max(phase)>5:
                failed.append((rate,"G1"))
            print(rate,"G1 >0.5 dB / >5 deg:",sum(g>.5 for g in gain),
                  sum(p>5 for p in phase),"of 18, maxima",round(max(gain),3),round(max(phase),2))
    drift, dc, folds = [], [], []
    for key,x in d.items():
        rate, test, hz, a, metric = key
        if test=="sweep" and metric=="gain_db" and rate!=192000:
            drift.append((abs(x-d[192000,test,hz,a,metric]),rate,hz,a))
        if metric=="dc_dbfs":
            dc.append((x,rate,test,a))
        if test.startswith("fold_") and rate!=384000:
            folds.append((x,rate,hz,a,d[384000,test,hz,a,metric]))
    print("Gain drift >0.25 dB",sum(e[0]>.25 for e in drift),"of",len(drift),"worst",max(drift))
    print("DC >= -90 dBFS",sum(e[0]>=-90 for e in dc),"of",len(dc),"worst",max(dc))
    if len(drift)!=144 or max(drift)[0]>.25 or len(dc)!=80 or max(dc)[0]>=-90:
        failed.append("drift or DC")
    for level in (.125,.75):
        print("Fold RSS dBc, rate, Hz, peak, 384k control",max(e for e in folds if e[3]==level))
    return failed


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("measurements",type=Path)
    parser.add_argument("--report-only",action="store_true")
    args = parser.parse_args()
    verify_archive()
    values = read(args.measurements)
    failed = report(values,args.measurements.with_suffix(".g1.csv"))
    if not args.report_only:
        compare(values,read(BASE))
        if failed:
            raise ValueError(("engineering limits",failed))
