"""Compare keyed response tables. Differences describe change, not hardware accuracy."""
import argparse
import csv
import math
from pathlib import Path

KEY = ("sample_rate", "block", "voice", "depth_pct", "input_hz")
FIELDS = ("left_carrier_db", "left_phase_deg", "left_rms_dbfs",
          "left_peak_dbfs", "left_dc", "mono_max_error", "power_max_error")


def read(path):
    rows = {}
    with path.open(encoding="utf-8-sig", newline="") as f:
        reader = csv.DictReader(f)
        if reader.fieldnames != list(KEY + FIELDS):
            raise ValueError(f"{path}: unexpected columns")
        for row in reader:
            key = tuple(row[k] for k in KEY)
            if key in rows or not all(key) or None in row:
                raise ValueError(f"{path}: duplicate or malformed key {key}")
            values = {}
            for name in FIELDS:
                text = row[name]
                if text == "" and name in FIELDS[-2:]:
                    continue
                if not text or not math.isfinite(float(text)):
                    raise ValueError(f"{path}: invalid {name} at {key}")
                values[name] = float(text)
            rows[key] = values
    if not rows:
        raise ValueError(f"{path}: empty table")
    return rows


def compare(before, after):
    if before.keys() != after.keys():
        raise ValueError("Different measurement grids")
    worst = {}
    for key, ref in before.items():
        new = after[key]
        if ref.keys() != new.keys():
            raise ValueError(f"Missing measurement at {key}")
        for name, value in ref.items():
            if name == "left_phase_deg" and min(ref["left_carrier_db"], new["left_carrier_db"]) < -60:
                continue
            delta = new[name] - value
            if name == "left_phase_deg":
                delta = math.remainder(delta, 360)
            if name not in worst or abs(delta) > worst[name][0]:
                worst[name] = (abs(delta), key)
    return worst


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("--exact", action="store_true", help="require identical numeric values")
    args = parser.parse_args()
    a, b = read(args.reference), read(args.candidate)
    print(f"{len(a)} rows. Maximum absolute changes")
    for field, (error, key) in compare(a, b).items():
        print(field, f"{error:.9g}", *key)
    if args.exact and a != b:
        raise SystemExit("Measurements differ")
