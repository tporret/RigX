"""Convert the clean LTspice shunt transient to dark-normalized gains."""
import csv
from pathlib import Path
import sys
from extract_optics import transient

rows = transient(sys.argv[1],"tremolo",["light","cell","ohms","q","h","d","f"],400,5e-6)
with Path(sys.argv[2]).open("x",newline="",encoding="ascii") as out:
    writer=csv.writer(out,lineterminator="\n")
    writer.writerow("ms light exposure resistance_ohm gain25 gain50 gain65 gain100".split())
    for ms,light,exposure,resistance,*voltages in rows:
        writer.writerow([ms,light,exposure,1e6*resistance,
                         *(v/base for v,base in zip(voltages,rows[0][4:]))])
