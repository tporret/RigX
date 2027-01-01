"""Extract common-grid volts, single-tube amperes and loaded half-primary volts."""
import csv
import sys
from extract_optics import transient

rows = transient(sys.argv[1], "bias", ["ga","gb","idle","quiet","mid","hot"], 500, 1e-5)
with open(sys.argv[2],"x",newline="",encoding="ascii") as out:
    writer=csv.writer(out,lineterminator="\n")
    writer.writerow("ms grid_a grid_b amps v0125 v3 v9".split())
    writer.writerows(rows)
