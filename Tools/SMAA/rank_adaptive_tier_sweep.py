"""Joint ranking of the tier sweep over both scenes.

usage: rank_adaptive_tier_sweep.py <out.json> <sweep.json> [<sweep.json> ...]
A configuration is kept only if it is not worse than O-1X in either scene on the edge-band
reference MAE (delta <= 0) and on PSNR (delta >= -tol). Among the kept ones it lists the
cheapest by the mean cost of the two scenes, and the joint Pareto set over
(mean cost, worst-scene edge-band MAE delta).
"""
import json, sys
from pathlib import Path

TOL = 0.005  # dB
out = Path(sys.argv[1])
rows = {}
for p in sys.argv[2:]:
    for sc, o in json.loads(Path(p).read_text(encoding='utf-8')).items():
        for r in o['modes']:
            rows.setdefault(r['name'], {})[sc] = r
both = {n: v for n, v in rows.items() if 'bistro' in v and 'minecraft' in v}
table = []
for n, v in both.items():
    b, m = v['bistro'], v['minecraft']
    table.append(dict(name=n, cost_mean=(b['cost_rel_O'] + m['cost_rel_O']) / 2, cost_bistro=b['cost_rel_O'], cost_minecraft=m['cost_rel_O'],
                      band_bistro=b['edge_band_mae_delta_O'], band_minecraft=m['edge_band_mae_delta_O'],
                      psnr_bistro=b['psnr_delta_O'], psnr_minecraft=m['psnr_delta_O'],
                      worse_frames=b['edge_band_mae_delta_frames_worse'] + m['edge_band_mae_delta_frames_worse'],
                      band_worst=max(b['edge_band_mae_delta_O'], m['edge_band_mae_delta_O'])))
kept = [t for t in table if t['band_bistro'] <= 0 and t['band_minecraft'] <= 0 and t['psnr_bistro'] >= -TOL and t['psnr_minecraft'] >= -TOL]
front = [t['name'] for t in table if not any(o['cost_mean'] <= t['cost_mean'] and o['band_worst'] <= t['band_worst'] and (o['cost_mean'] < t['cost_mean'] or o['band_worst'] < t['band_worst']) for o in table)]
res = dict(tolerance_db=TOL, configs=len(table), kept=len(kept), cheapest_kept=sorted(kept, key=lambda t: t['cost_mean'])[:15],
           joint_pareto=sorted([t for t in table if t['name'] in front], key=lambda t: t['cost_mean']),
           anchors=[t for t in table if t['name'] in ('O-1X', 'A-1X', 'A-1X-NoReduce', 'U-S4-D2', 'U-S8-D4', 'U-S16-D8')])
out.write_text(json.dumps(res, indent=1), encoding='utf-8')
fmt = lambda t: (f"{t['name']:>30} cost mean {t['cost_mean']*100:6.2f}% (B {t['cost_bistro']*100:5.1f} M {t['cost_minecraft']*100:5.1f}) "
                 f"band B {t['band_bistro']:+.4f} M {t['band_minecraft']:+.4f} PSNR B {t['psnr_bistro']:+.4f} M {t['psnr_minecraft']:+.4f}")
print(f"{len(table)} configs in both scenes, {len(kept)} not worse than O-1X in either (PSNR tol {TOL} dB)")
print('cheapest kept:'); [print(' ', fmt(t)) for t in res['cheapest_kept']]
print('joint pareto (mean cost, worst-scene band delta):'); [print(' ', fmt(t)) for t in res['joint_pareto']]
print('anchors:'); [print(' ', fmt(t)) for t in res['anchors']]
