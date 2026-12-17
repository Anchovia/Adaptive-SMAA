"""Frame-by-frame comparison of two captured PNG sequences (decoded RGB).

For every frame_NNNNN.png present in both directories: whether the decoded RGB is equal, the number of pixels that differ
and the largest channel difference. Both directories must hold the same frame names.

usage: python compare_capture_frames.py --pair <name>=<dirA>,<dirB> [--pair ...] [--json out.json]
"""
import argparse
import json
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np
from PIL import Image


def load(p):
    with Image.open(p) as im:
        return np.asarray(im.convert('RGB'), dtype=np.int16)


def job(args):
    a, b = args
    d = np.abs(load(a) - load(b)).max(-1)
    return int((d > 0).sum()), int(d.max())


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--pair', action='append', required=True)
    ap.add_argument('--json')
    a = ap.parse_args()
    result = {}
    for spec in a.pair:
        name, dirs = spec.split('=', 1)
        da, db = (Path(x) for x in dirs.split(','))
        na = sorted(p.name for p in da.glob('frame_*.png'))
        nb = sorted(p.name for p in db.glob('frame_*.png'))
        with ProcessPoolExecutor(6) as ex:
            rows = list(ex.map(job, [(da / n, db / n) for n in na if n in nb]))
        r = dict(a=str(da), b=str(db), frames_a=len(na), frames_b=len(nb), same_names=na == nb, compared=len(rows),
                 frames_equal=sum(px == 0 for px, _ in rows), max_differ_pixels=max((px for px, _ in rows), default=0),
                 max_level=max((m for _, m in rows), default=0))
        r['pass_'] = r['same_names'] and r['frames_equal'] == r['compared'] == r['frames_a'] and r['frames_a'] > 0
        result[name] = r
        print(f'{name:40s} {"PASS" if r["pass_"] else "FAIL"}  equal {r["frames_equal"]}/{r["compared"]}  '
              f'max pixels {r["max_differ_pixels"]}  max level {r["max_level"]}')
    if a.json:
        Path(a.json).write_text(json.dumps(result, indent=1), encoding='utf-8')


if __name__ == '__main__':
    main()
