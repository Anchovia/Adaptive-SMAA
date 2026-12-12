"""Static-background flicker around moving objects in the object-motion capture.

A pixel counts in frame f when the supersampled reference is identical over f-2..f (nothing moved there)
but the mode's output changes by more than 8 levels between f-1 and f. Ping-pong pixels also return to
within 2 levels of frame f-2 (a period-2 alternation, the jitter phase showing through). Frames 100-179,
where every replacement variant runs the checked shader. Output per mode: mean and max per frame.

The analysis machine has a memory fault (Windows Memory Diagnostic, 2026-11-30): a decoded frame can
carry a single flipped bit. That moves these counts by at most one pixel in a frame.

usage: analyze_still_t2x_replace_phase_flicker.py <object-motion capture run dir> <out json>
"""
import json
import sys
from pathlib import Path

import numpy as np
from PIL import Image

from analyze_still_t2x_replace_phase import C37

MODES = ['T2X-R', 'final', 'swap', 'phase', 'warm', 'guard']
FRAMES = range(100, 180)


def main():
    run, out = Path(sys.argv[1]), Path(sys.argv[2])
    names = {'ref': 'SS-Reference', **{m: C37[m] for m in MODES if (run / C37[m]).is_dir()}}
    load = lambda m, f: np.asarray(Image.open(run / names[m] / f'frame_{f:05d}.png').convert('RGB'), np.int16)
    keep = {m: {f: load(m, f) for f in (FRAMES[0] - 2, FRAMES[0] - 1)} for m in names}
    res = {m: {'changed': [], 'ping_pong': []} for m in names if m != 'ref'}
    for f in FRAMES:
        for m in names:
            keep[m][f] = load(m, f)
        r = keep['ref']
        static = (np.abs(r[f] - r[f - 1]).max(2) == 0) & (np.abs(r[f - 1] - r[f - 2]).max(2) == 0)
        for m in res:
            a, b, c = keep[m][f], keep[m][f - 1], keep[m][f - 2]
            changed = static & (np.abs(a - b).max(2) > 8)
            res[m]['changed'].append(int(changed.sum()))
            res[m]['ping_pong'].append(int((changed & (np.abs(a - c).max(2) <= 2)).sum()))
        for m in names:
            keep[m].pop(f - 2)
    summary = {m: {k: {'mean': float(np.mean(v)), 'max': int(max(v))} for k, v in d.items()} for m, d in res.items()}
    for m, s in summary.items():
        print(m.ljust(6), 'changed', round(s['changed']['mean'], 1), 'ping-pong', round(s['ping_pong']['mean'], 1))
    out.write_text(json.dumps({'run': str(run), 'frames': [FRAMES[0], FRAMES[-1]], 'summary': summary, 'per_frame': res}, indent=1), encoding='utf-8')
    print('wrote', out)


if __name__ == '__main__':
    main()
