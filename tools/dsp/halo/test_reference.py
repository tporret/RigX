"""Run with Python 3.10+. Synthetic raw data exercises file handling only."""
import csv
import struct
import tempfile
import unittest
from pathlib import Path

import reference as ref


class BridgeTests(unittest.TestCase):
    def test_limits(self):
        for i in range(4):
            node = "mean"+str(i+1)
            previous = "mean"+str(i)
            for f, expected in [(0, (ref.A[i]*ref.BLOCK-ref.B[i]*ref.CP[i])/(ref.BLOCK+ref.CP[i])),
                                (1e14, -ref.B[i])]:
                h = ref.analytic(f)
                self.assertLess(abs(h[node]/h.get(previous, 1)-expected), 1e-8)

    def test_deck(self):
        parts = ref.read_deck(ref.DECK)
        ref.check(((f, ref.nodal(parts,f)) for f in ref.FREQ), None, 1e-8)

    def test_archived_ltspice(self):
        fixture = ref.HERE.parents[2]/"docs/dsp/halo/LTSPICE_AC.csv"
        grid = {}
        with fixture.open(encoding="ascii", newline="") as stream:
            for row in csv.DictReader(stream):
                point = grid.setdefault(float(row["hz"]), {})
                self.assertNotIn(row["node"], point)
                point[row["node"]] = complex(float(row["real"]),float(row["imag"]))
        self.assertTrue(all(len(point)==25 for point in grid.values()))
        ref.check(grid.items(), None, 1e-5)

    def test_mutations(self):
        parts = ref.read_deck(ref.DECK)
        for node, wrong in [('cmean1', 1.11), ('cmean3', 470e-9)]:
            broken = list(parts)
            for i, (kind,p,n,c,v) in enumerate(parts):
                if p==node and kind==('e' if node=='cmean1' else 'c'):
                    broken[i] = (kind,p,n,c,wrong)
            self.assertGreater(abs(ref.nodal(broken,500)['mean4']-ref.analytic(500)['mean4']), .1)

    def test_raw_reader(self):
        names = ['frequency']+['v('+n+')' for n in reversed(ref.analytic(10))]
        header = ('Title: synthetic reader test\nFlags: complex forward\n'
                  f'No. Variables: {len(names)}\nNo. Points: {len(ref.FREQ)}\nVariables:\n')
        header += ''.join(f'{i}\t{name}\tvoltage\n' for i,name in enumerate(names))+'Binary:\n'
        data = bytearray()
        for f in ref.FREQ:
            values = ref.analytic(f)
            for value in [complex(f)]+[values[n[2:-1]] for n in names[1:]]:
                data.extend(struct.pack('<dd',value.real,value.imag))
        with tempfile.TemporaryDirectory() as d:
            path = Path(d)/'synthetic.raw'
            for encoding in ['ascii','utf-16-le']:
                path.write_bytes(header.encode(encoding)+data)
                ref.check(ref.raw_points(path), None, 1e-5)
                path.write_bytes(path.read_bytes()[:-1])
                with self.assertRaises(ValueError):
                    list(ref.raw_points(path))


if __name__ == '__main__':
    unittest.main()
