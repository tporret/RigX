"""Verify reviewed HALO references without regenerating or rewriting them."""
from hashlib import sha256
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
MANIFEST = ROOT / 'docs/dsp/halo/BASELINE_0.9.82.sha256'


def digest(path):
    # A Windows checkout may convert Git LF text to CRLF.
    return sha256(path.read_bytes().replace(b'\r\n', b'\n')).hexdigest()


def verify():
    seen = set()
    for line in MANIFEST.read_text(encoding='ascii').splitlines():
        expected, name = line.split('  ', 1)
        path = (ROOT / name).resolve()
        if not path.is_relative_to(ROOT) or path in seen:
            raise ValueError(f'Invalid or duplicate baseline path {name}')
        if digest(path) != expected:
            raise ValueError(f'Changed HALO reference {name}. Review against the 0.9.82 sign-off.')
        seen.add(path)
    if len(seen) != 42:
        raise ValueError('Incomplete HALO baseline manifest')
    print(f'Verified {len(seen)} reviewed HALO reference files')


if __name__ == '__main__':
    verify()
