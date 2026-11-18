"""Pixel checks of an output-preserving Adaptive variant capture (for example modes/tier-in-edges.txt).

Every mode whose name ends in the variant suffix must equal its twin without the suffix on all 240
frames, every A-*-Max mode (with or without the suffix) must equal the same preset's Original, and
every mode without the suffix that also exists in an earlier capture must equal it (same shaders,
rebuilt executable). Same logic as compare_adaptive_tier_metaclear.py with the suffix as an argument.

usage: compare_adaptive_tier_variant.py <scene> <capture run dir> <earlier run dir> <out json> [--suffix=-E3]
(write --suffix=-E4 with '=': argparse reads a separate '-E4' as an option)
"""
import argparse, json, sys
from pathlib import Path
import numpy as np
sys.path.insert(0, str(Path(__file__).resolve().parent))
from analyze_adaptive_tier_preset_shares import decode_rgb, read_stable, READ_RETRIES

ap = argparse.ArgumentParser()
ap.add_argument('scene'); ap.add_argument('cap'); ap.add_argument('prev'); ap.add_argument('out')
ap.add_argument('--suffix', default='-E3')
x = ap.parse_args()
scene, cap, prev, out, sfx = x.scene, Path(x.cap), Path(x.prev), Path(x.out), x.suffix
modes = sorted(p.name for p in cap.iterdir() if p.is_dir())
for m in modes:
    assert sorted(p.name for p in (cap / m).glob('frame_*.png')) == [f'frame_{f:05d}.png' for f in range(240)], m
orig = {'U': 'O-1X', 'H': 'O-High', 'M': 'O-Medium', 'L': 'O-Low'}
pairs = [(m, m[:-len(sfx)], 'variant twin') for m in modes if m.endswith(sfx)]
pairs += [(m, orig[m[2]], 'original') for m in modes if m.startswith('A-') and (m.endswith('-Max') or m.endswith('-Max' + sfx))]
for a, b, _ in pairs:
    assert b in modes, (a, b)
bridge = [m for m in modes if not m.endswith(sfx) and (prev / m).is_dir()]
res = dict(scene=scene, capture=str(cap), previous=str(prev), suffix=sfx, pairs={}, bridge={})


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
    print(f'{scene} {a:>15} vs {b:<12} ({kind:12}) identical {ident}/240 diff px {diff} max {mx}', flush=True)
for m in bridge:
    ident = diff = mx = 0
    for f in range(240):
        n, mm = same(cap / m / f'frame_{f:05d}.png', prev / m / f'frame_{f:05d}.png')
        ident += n == 0; diff += n; mx = max(mx, mm)
    res['bridge'][m] = dict(identical_frames=ident, diff_px=diff, max_diff=mx)
    print(f'{scene} {m:>15} vs earlier capture identical {ident}/240 diff px {diff} max {mx}', flush=True)
res['all_identical'] = all(v['identical_frames'] == 240 for v in list(res['pairs'].values()) + list(res['bridge'].values()))
res['read_retries'] = READ_RETRIES['count']
out.parent.mkdir(parents=True, exist_ok=True); out.write_text(json.dumps(res, indent=1), encoding='utf-8')
print(scene, 'all identical' if res['all_identical'] else 'DIFFERENCES FOUND')
