"""Pixel checks of the MetaClear capture (modes/metaclear.txt).

Every -NC mode (tier-target clear skipped) must equal its cleared twin on all 240 frames, the
A-*-Max modes must equal the same preset's Original, and the cleared modes must equal the same
modes of the earlier endfix-0p5 capture (same shaders, rebuilt executable).

usage: compare_adaptive_tier_metaclear.py <scene> <metaclear run dir> <endfix-0p5 run dir> <out json>
"""
import json, sys
from pathlib import Path
import numpy as np
sys.path.insert(0, str(Path(__file__).resolve().parent))
from analyze_adaptive_tier_preset_shares import decode_rgb, read_stable, READ_RETRIES

scene, cap, prev, out = sys.argv[1], Path(sys.argv[2]), Path(sys.argv[3]), Path(sys.argv[4])
modes = sorted(p.name for p in cap.iterdir() if p.is_dir())
pairs = [(m, m[:-3], 'no-clear twin') for m in modes if m.endswith('-NC')]
orig = {'U': 'O-1X', 'H': 'O-High', 'M': 'O-Medium', 'L': 'O-Low'}
pairs += [(m, orig[m[2]], 'original') for m in modes if m.endswith('-Max') or m.endswith('-Max-NC')]
bridge = [m for m in modes if not m.endswith('-NC') and (prev / m).is_dir()]
res = dict(scene=scene, capture=str(cap), previous=str(prev), pairs={}, bridge={})
def same(p, q):
    if read_stable(p) == read_stable(q):
        return 0, 0
    d = np.abs(decode_rgb(p).astype(np.int16) - decode_rgb(q)).max(axis=2)
    return int((d > 0).sum()), int(d.max())
for a, b, kind in pairs:
    ident = diff = mx = 0
    for f in range(240):
        n, m = same(cap / a / f'frame_{f:05d}.png', cap / b / f'frame_{f:05d}.png')
        ident += n == 0; diff += n; mx = max(mx, m)
    res['pairs'][f'{a} vs {b}'] = dict(kind=kind, identical_frames=ident, diff_px=diff, max_diff=mx)
    print(f'{scene} {a:>12} vs {b:<10} ({kind:13}) identical {ident}/240 diff px {diff} max {mx}', flush=True)
for m in bridge:
    ident = diff = mx = 0
    for f in range(240):
        n, mm = same(cap / m / f'frame_{f:05d}.png', prev / m / f'frame_{f:05d}.png')
        ident += n == 0; diff += n; mx = max(mx, mm)
    res['bridge'][m] = dict(identical_frames=ident, diff_px=diff, max_diff=mx)
    print(f'{scene} {m:>12} vs endfix-0p5 identical {ident}/240 diff px {diff} max {mx}', flush=True)
res['read_retries'] = READ_RETRIES['count']
out.parent.mkdir(parents=True, exist_ok=True); out.write_text(json.dumps(res, indent=1), encoding='utf-8')
