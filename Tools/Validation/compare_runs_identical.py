"""Compares every saved frame of two -translationCapture runs of the same path (SHA-256 per PNG).

Used to check that a new build draws Off and On exactly like an earlier build on the same camera path, frame times and
saved frames. Reports per condition and mode the frame count and the number of identical frames.

usage: python compare_runs_identical.py --new <run root> --reference <run root> [--modes Off,On] --out <json>
"""
import argparse, hashlib, json
from pathlib import Path

CONDS = ('fixed60', 'fixed300', 'fixedmean', 'recorded')


def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--new', required=True)
    ap.add_argument('--reference', required=True)
    ap.add_argument('--modes', default='Off,On')
    ap.add_argument('--out', required=True)
    a = ap.parse_args()
    new, ref = Path(a.new), Path(a.reference)
    out = {'new': str(new), 'reference': str(ref), 'conditions': {}}
    ok = True
    for cond in CONDS:
        for mode in a.modes.split(','):
            nf = sorted(p.name for p in (new / cond / mode).glob('frame_*.png'))
            rf = sorted(p.name for p in (ref / cond / mode).glob('frame_*.png'))
            same = sum(1 for n in nf if n in rf and sha(new / cond / mode / n) == sha(ref / cond / mode / n))
            good = nf == rf and same == len(nf) and len(nf) > 0
            ok = ok and good
            out['conditions'][f'{cond}/{mode}'] = {'frames': len(nf), 'reference_frames': len(rf), 'identical': same, 'pass': good}
            print(f'{cond}/{mode}: {same}/{len(nf)} identical (reference has {len(rf)})')
    camera_same = (new / 'camera.csv').read_bytes() == (ref / 'camera.csv').read_bytes()
    out['camera_csv_identical'] = camera_same
    out['pass'] = ok and camera_same
    print('camera.csv identical', camera_same, '| pass', out['pass'])
    Path(a.out).parent.mkdir(parents=True, exist_ok=True)
    Path(a.out).write_text(json.dumps(out, indent=1) + '\n', encoding='utf-8')


if __name__ == '__main__':
    main()
