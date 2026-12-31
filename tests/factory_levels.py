"""Run from RigX with Python 3 and FFmpeg on PATH. Temporary renders stay local."""
import csv
import json
from pathlib import Path
import re
import statistics
import subprocess
import sys
import tempfile

def measure(raw):
    if raw.stat().st_size != 48000 * 4 * 2 * 4:
        raise ValueError(f"Unexpected render length for {raw}")
    run = subprocess.run(["ffmpeg", "-hide_banner", "-nostats", "-f", "f32le",
                          "-ar", "48000", "-ac", "2", "-i", str(raw),
                          "-af", "ebur128=peak=true", "-f", "null", "-"],
                         capture_output=True, text=True, check=True)
    summary = run.stderr.split("Summary:")[-1]
    loud = float(re.search(r"I:\s+([-\d.]+) LUFS", summary)[1])
    peak = float(re.search(r"Peak:\s+([-\d.]+) dBFS", summary)[1])
    if loud <= -70:
        raise ValueError(f"Below integrated gate for {raw}")
    return loud, peak

def main(exe, output):
    files = sorted(Path("assets/starter_pack/Factory").glob("*.rigx"))
    if len(files) != 25 or {int(f.name[:2]) for f in files} != set(range(1,26)):
        raise ValueError("Expected 25 numbered factory presets")
    rows = []
    with tempfile.TemporaryDirectory(dir=output.parent.resolve()) as tmp:
        subprocess.run([str(exe.resolve()), "--gain-render", tmp], check=True)
        for level in (-24, -12, -6):
            results = []
            for f in files:
                loud, peak = measure(Path(tmp) / f"{int(f.name[:2])}_{level}.f32")
                results.append((f.stem, loud, peak, json.loads(f.read_text(encoding="utf-8-sig"))["masterCeiling"]))
            centre = statistics.median(x[1] for x in results)
            for name, loud, peak, ceiling in results:
                rows.append([name, level, loud, peak, round(loud-centre, 1), ceiling])
            print(level, "dBFS input, median", centre, "LUFS, max", max(x[2] for x in results), "dBTP")
    with output.open("w", newline="", encoding="utf-8") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(["preset","input_peak_dbfs","integrated_lufs","true_peak_dbtp","delta_from_median_lu","master_ceiling"])
        w.writerows(rows)

if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit("python tests/factory_levels.py path/to/RigXTests.exe report.csv")
    main(Path(sys.argv[1]), Path(sys.argv[2]))
