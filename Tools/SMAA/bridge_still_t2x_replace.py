"""Byte-for-byte bridge between two capture runs of the still-phase replacement harness (same scene).
For every mode folder present in both runs: number of the 240 frames whose PNG bytes are equal.
usage: bridge_still_t2x_replace.py <run dir A> <run dir B>
"""
import hashlib, sys
from pathlib import Path


def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


a, b = Path(sys.argv[1]), Path(sys.argv[2])
ok = True
for d in sorted(x for x in a.iterdir() if x.is_dir()):
    e = b / d.name
    if not e.is_dir():
        print('missing in B:', d.name); ok = False; continue
    same = sum(sha(d / f'frame_{f:05d}.png') == sha(e / f'frame_{f:05d}.png') for f in range(240))
    ok &= same == 240
    print(f'{same}/240', d.name[-40:])
print('PASS' if ok else 'FAIL')
