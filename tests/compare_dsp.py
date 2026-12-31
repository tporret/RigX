"""Compare two complete RigXDspBench reports. Timing is informational."""
import csv
import math
import sys

def load(path):
    data = {}
    with open(path, newline="", encoding="utf-8") as stream:
        rows = csv.reader(stream)
        if next(rows) != "processor,rate,block,hz,metric,value".split(","):
            raise ValueError("Unexpected header in " + path)
        for node, rate, block, hz, metric, raw in rows:
            key = node, rate, block, hz, metric
            value = float(raw)
            if key in data or not math.isfinite(value):
                raise ValueError(f"Invalid row {key}")
            data[key] = value
    if not data:
        raise ValueError("Empty report")
    return data

def compare(before, after):
    if before.keys() != after.keys():
        raise ValueError(f"Different measurement sets: {len(before.keys() ^ after.keys())} unmatched")
    changed = 0
    for key, a in before.items():
        b = after[key]
        metric = key[-1]
        if metric.endswith("_us"):
            continue
        if metric.endswith(("_dbc", "_dbfs")):
            a, b = max(a, -130), max(b, -130)
        delta = b - a
        if metric == "phase_deg":
            delta = (delta + 180) % 360 - 180
        limit = 1e-7 if metric in ("dc_linear", "block_max_error") else .01
        if abs(delta) > limit:
            print(*key, f"{a:.9g} -> {b:.9g} ({delta:+.6g})")
            changed += 1
    print(f"{len(before)} matched rows, {changed} changes for review. Timing excluded.")
    return int(changed > 0)

if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit("Usage: python tests/compare_dsp.py baseline.csv candidate.csv")
    sys.exit(compare(load(sys.argv[1]), load(sys.argv[2])))
