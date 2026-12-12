"""Frame-by-frame comparison of two modes of an -improvedSmaaCapture / -improvedSmaaMicro run.

For each pair given as A=B (mode folder names) it reports how many frames are byte-identical PNGs, and for the
others the decoded RGB difference: pixels that differ, pixels differing by 5 or more, the largest channel difference
and the frames where they occur. A second capture root (--capture2) compares the same mode across two runs.

usage: python compare_capture_modes.py --capture <dir> --pair O-T2X-R=O-FR [--pair ...] [--capture2 <dir>] [--out json]
"""
import argparse, hashlib, json
from pathlib import Path
import numpy as np
from PIL import Image


def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--capture', required=True)
    ap.add_argument('--capture2')
    ap.add_argument('--pair', action='append', required=True)
    ap.add_argument('--out')
    a = ap.parse_args()
    c1 = Path(a.capture)
    c2 = Path(a.capture2) if a.capture2 else c1
    result = {}
    for pair in a.pair:
        ma, mb = pair.split('=')
        fa = sorted((c1 / ma).glob('frame_*.png'))
        fb = sorted((c2 / mb).glob('frame_*.png'))
        assert [p.name for p in fa] == [p.name for p in fb] and fa, (pair, len(fa), len(fb))
        same, rows = 0, []
        for pa, pb in zip(fa, fb):
            if digest(pa) == digest(pb):
                same += 1
                continue
            x = np.asarray(Image.open(pa).convert('RGB')).astype(np.int16)
            y = np.asarray(Image.open(pb).convert('RGB')).astype(np.int16)
            d = np.abs(x - y).max(axis=2)
            rows.append({'frame': int(pa.stem.split('_')[1]), 'pixels': int((d > 0).sum()), 'pixels_ge5': int((d >= 5).sum()),
                         'max': int(d.max()), 'mean': float(np.abs(x - y).mean())})
        r = {'frames': len(fa), 'identical': same, 'different': len(rows)}
        if rows:
            r['max'] = max(q['max'] for q in rows)
            r['mean_pixels'] = float(np.mean([q['pixels'] for q in rows]))
            r['worst'] = sorted(rows, key=lambda q: -q['max'])[:5]
            r['first_frames'] = [q['frame'] for q in rows[:10]]
        result[pair] = r
        print(pair, {k: v for k, v in r.items() if k != 'worst'})
    if a.out:
        Path(a.out).write_text(json.dumps(result, indent=1) + '\n', encoding='utf-8')


if __name__ == '__main__':
    main()
