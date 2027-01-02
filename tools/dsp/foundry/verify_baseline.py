"""Verify normalized FOUNDRY measurements and compare a fresh routing run."""
import csv
from hashlib import sha256
from math import isfinite
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
DATA = ROOT / "docs/dsp/foundry"


def require(condition, message):
    if not condition:
        raise SystemExit(message)


def routing(path):
    rows = {}
    with path.open(newline="", encoding="utf-8") as source:
        for row in csv.DictReader(source):
            key = int(row["host_hz"]), int(row["layout"]), row["probe"]
            require(key not in rows, f"Duplicate {key}")
            rows[key] = row
    return rows


def verify(current):
    manifest = DATA / "BASELINE_0.9.831.sha256"
    entries = manifest.read_text(encoding="ascii").splitlines()
    require(len(entries) == 9, "Expected nine FOUNDRY measurement files")
    seen = set()
    for entry in entries:
        expected, name = entry.split("  ", 1)
        path = ROOT / name
        require(path.parent == DATA and path not in seen, f"Unexpected entry {name}")
        seen.add(path)
        raw = path.read_bytes().replace(b"\r\n", b"\n")
        require(sha256(raw).hexdigest() == expected, f"Changed baseline {name}")
    reference = routing(DATA / "ROUTING_0.9.831-G.csv")
    actual = routing(current)
    require(len(reference) == 60 and actual.keys() == reference.keys(), "Routing coverage changed")
    for key, row in actual.items():
        for field in ("slots", "model_delay", "second_model_delay", "expected_delay",
                      "host_delay", "bypass_arrival"):
            require(row[field] == reference[key][field], f"{key} changed {field}")
        for field in ("max_error", "dry_error", "peak"):
            value = float(row[field] or 0)
            base = float(reference[key][field] or 0)
            require(isfinite(value) and abs(value - base) < 1e-6, f"{key} changed {field}")
    print(f"Verified {len(seen)} measurements and {len(actual)} routing cases")


if __name__ == "__main__":
    verify(Path(sys.argv[1]))
