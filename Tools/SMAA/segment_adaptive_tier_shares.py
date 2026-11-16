"""Tolerance shares of the post-fix capture (modes/endfix-0p5.txt) per timeline segment, divided by
the edge pixels of the same segment. The edge counts come from the GPU edge dumps of the 24-frame
curve Samples (every 10th frame; still_pre 0-60, moving 61-180, still_post 181-239). The changed
pixels (>8/255 in some channel vs the same preset's Original) come from
analyze_adaptive_tier_presets.py (endfix-0p5/analysis/presets-<scene>.json).

usage: segment_adaptive_tier_shares.py"""
import json, sys
from pathlib import Path
import numpy as np
sys.path.insert(0, r'C:\Users\USER\Desktop\research\tmp\worktrees\c24-adaptive-tier\Tools\SMAA')
from analyze_adaptive_tier_preset_shares import dump
R = Path('D:/SMAAResearchCaptures/c24-adaptive-tier-20261115')
SAMPLE = {('U','bistro'):R/'ultra-curve/sample/bistro/20261116_152156', ('U','minecraft'):R/'ultra-curve/sample/minecraft/20261116_153154',
          ('H','bistro'):R/'curve-high/sample/bistro/20261116_165039', ('H','minecraft'):R/'curve-high/sample/minecraft/20261116_170142',
          ('M','bistro'):R/'curve-medium/sample/bistro/20261116_165609', ('M','minecraft'):R/'curve-medium/sample/minecraft/20261116_170630',
          ('L','bistro'):R/'curve-low/sample/bistro/20261116_165609', ('L','minecraft'):R/'curve-low/sample/minecraft/20261116_170948'}
BASE = {'U':'O-1X','H':'O-High','M':'O-Medium','L':'O-Low'}
pr = {'O-1X':'U','O-High':'H','O-Medium':'M','O-Low':'L'}
def seg(f): return 'still_pre' if f <= 60 else ('moving' if f <= 180 else 'still_post')
edges = {}
for (p, sc), cap in SAMPLE.items():
    if not cap.exists():
        cands = sorted((cap.parent).iterdir()); cap = cands[0]
    base = BASE[p] if (cap / BASE[p]).exists() else None
    if base is None:
        print('no base dir in', cap, [d.name for d in cap.iterdir()][:5]); continue
    acc = {}
    for f in range(0, 240, 10):
        e = dump(cap / base / f'frame_{f:05d}_edges.bin')[..., :2] > 0
        n = int((e[..., 0] | e[..., 1]).sum())
        for k in ('all', seg(f)): acc.setdefault(k, []).append(n)
    edges[(p, sc)] = {k: float(np.mean(v)) for k, v in acc.items()}
    print(p, sc, cap.name, base, {k: round(v) for k, v in edges[(p, sc)].items()})
for sc in ('bistro', 'minecraft'):
    d = json.load(open(R / f'endfix-0p5/analysis/presets-{sc}.json'))
    for k, v in d['pairs'].items():
        a, b = k.split(' vs ')
        if b not in pr or (pr[b], sc) not in edges: continue
        E = edges[(pr[b], sc)]
        s = {g: 100 * v[g]['changed8_per_frame'] / E[g] for g in ('all', 'still_pre', 'moving', 'still_post')}
        print(f"{sc:9} {k:24} all {s['all']:.3f}% pre {s['still_pre']:.3f}% moving {s['moving']:.3f}% post {s['still_post']:.3f}%")
