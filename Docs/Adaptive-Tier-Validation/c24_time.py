# Paired timing of the selected-temporal cases with the data-derived Ultra tiers (+Tier05, and with
# --tiers also +Tier1p and +Tier1pRGBA8, the 1% tiers with the tier in an RGBA8 edge target).
# Run from the worktree root: python Docs/Adaptive-Tier-Validation/c24_time.py [<out json>]
#   [--labels cases-smoke,cases-bench] [--tiers Tier05]   (defaults: the 2026-11-17 run)
# Example for the 2026-11-18 run: --labels e4-smoke,e4-bench --tiers Tier05,Tier1p,Tier1pRGBA8
# Every change is computed per repeat against a mode of the same process, then averaged; the
# interval is a Student-t 95% interval over the repeats (no multiple-comparison correction).
import argparse, json, sys
sys.path.insert(0, 'Tools/SMAA')
import analyze_color_blend_performance as a

ap = argparse.ArgumentParser()
ap.add_argument('out', nargs='?')
ap.add_argument('--labels', default='cases-smoke,cases-bench')
ap.add_argument('--tiers', default='Tier05')
args = ap.parse_args()
labels, tiers = args.labels.split(','), args.tiers.split(',')

runs = json.load(open('tmp/color-blend-preservation-runs.json', encoding='utf-8-sig'))
if isinstance(runs, dict):
    runs = [runs]
sel = {(r['phase'], r['scene']): r for r in runs if r['label'] in labels}
SEL = 'ET2X-R-PreviousRawEdge-CatmullRomRGB-Fixed080-EncodedGamma2Blend+OPT-NeighborhoodNoDepth+PresentHistory+NoVelocityAlpha'
SELOFF = SEL.replace('ET2X-R-', 'ET2X-')
base = {'T2X-R': ('O-T2X-R', 'A-T2X-R'), 'ET2X-R': ('ABL-' + SEL, 'A-ABL-' + SEL),
        '19/21': ('ABL-' + SEL + '+VelocityInEdge', 'A-ABL-' + SEL + '+VelocityInEdge'),
        'T2X': ('O-T2X', 'A-T2X'), 'ET2X': ('ABL-' + SELOFF, 'A-ABL-' + SELOFF)}
modes = {}
for k, (o, s) in base.items():
    modes[f'O {k}'] = o; modes[f'A {k}'] = s
    for t in tiers:
        modes[f'A {k} +{t}'] = s + '+' + t
pairs = []
for k in base:
    pairs += [(f'A {k}', f'O {k}')]
    for t in tiers:
        pairs += [(f'A {k} +{t}', f'O {k}'), (f'A {k} +{t}', f'A {k}')]
    if 'Tier05' in tiers and 'Tier1p' in tiers:
        pairs += [(f'A {k} +Tier1p', f'A {k} +Tier05')]
    if 'Tier1p' in tiers and 'Tier1pRGBA8' in tiers:
        pairs += [(f'A {k} +Tier1pRGBA8', f'A {k} +Tier1p')]
METRICS = ['SMAA', 'SF_Spatial', 'SR_CameraVelocity', 'SR_Resolve', 'WholeFrame'] + [f'{m}@{h}' for m in ('SMAA', 'WholeFrame') for h in ('still', 'moving')]
out = {}
for (ph, s), r in sorted(sel.items()):
    print(ph, s, r['executable_sha256'][:12], r.get('gpu_before'), r['report'][-30:])
    if ph != 'Benchmark':
        continue
    rows = a.rows(r['report']); reps = sorted({k[1] for k in rows})
    absolute = {k: {met: a.ci([rows[(m, i, met)]['mean'] for i in reps]) for met in METRICS} for k, m in modes.items()}
    paired = {}
    for x, c in pairs:
        key = f'{x} vs {c}'; paired[key] = {}
        for met in METRICS:
            if any(rows[(modes[c], i, met)]['mean'] == 0 for i in reps):
                continue  # no camera-velocity scope without reprojection
            pct = [100 * (rows[(modes[x], i, met)]['mean'] / rows[(modes[c], i, met)]['mean'] - 1) for i in reps]
            d = [rows[(modes[x], i, met)]['mean'] - rows[(modes[c], i, met)]['mean'] for i in reps]
            paired[key][met] = dict(percent=a.ci(pct), delta_ms=a.ci(d))
    out[s] = dict(report=r['report'], executable_sha256=r['executable_sha256'], repeats=len(reps), absolute=absolute, paired=paired)
    for k in modes:
        print(f'  {k:>22}', ' '.join(f"{met}={absolute[k][met]['mean']:.6f}" for met in ['SMAA', 'SF_Spatial', 'SR_Resolve', 'WholeFrame']))
    for key, p in paired.items():
        f = lambda met: f"{met} {p[met]['percent']['mean']:+.2f}% [{p[met]['percent']['ci95'][0]:+.2f},{p[met]['percent']['ci95'][1]:+.2f}]"
        print(f'   {key:>44}:', ' | '.join(f(m) for m in ['SMAA', 'SF_Spatial', 'SMAA@still', 'SMAA@moving', 'WholeFrame']))
if args.out:
    json.dump(out, open(args.out, 'w', encoding='utf-8'), indent=1)
