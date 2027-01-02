"""Cross-rate check of the complete wet audio path, including resampling."""
import csv
import math
import sys

with open(sys.argv[1], newline="") as stream:
    rows = list(csv.DictReader(stream))
for voice in ("chorus", "vibrato"):
    points = {(int(r["sample_rate"]),int(r["input_hz"])):r for r in rows
              if r["voice"]==voice and r["depth_pct"]=="0"}
    if len(points)!=55:
        raise ValueError("Expected 11 frozen frequencies at each of five rates")
    for field, limit in [("left_carrier_db",.25),("left_phase_deg",5.)]:
        maximum = 0.
        for (rate,freq),row in points.items():
            delta = float(row[field])-float(points[192000,freq][field])
            if not math.isfinite(delta):
                raise ValueError("Nonfinite measurement")
            if field=="left_phase_deg":
                delta = math.remainder(delta,360)
            maximum=max(maximum,abs(delta))
        print(voice,field,maximum)
        if maximum>limit:
            raise ValueError(f"{voice} {field} exceeds {limit}")
