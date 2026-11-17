"""Diagonal tiers that fit in what given orthogonal tiers leave of a per-bin tolerance limit.

Per bin and scene, the orthogonal tier's share (orthogonal curve, share at that tier's N; 0 at the
preset maximum) is subtracted from the limit, and the bin needs the smallest tested diagonal N whose
diagonal-curve share stays within that remainder for it and every larger tested N. A tier takes the
largest need of its bins (179-255 merged into the top tier and not counted). The orthogonal and
diagonal changes are assumed to add, which the curves do not test; the result must be checked by capture.

usage: fit_adaptive_tier_diag_budget.py --ortho-curve <curve-*-%s.json> --diag-curve <curve-%s.json>
         --bounds 19,51 --steps 3,8,20 --ortho-max 32 --diag-max 16 --limit 0.01
(%s is replaced by the scene name.)
"""
import argparse, json


def main():
    ap = argparse.ArgumentParser()
    for a in ('--ortho-curve', '--diag-curve', '--bounds', '--steps'):
        ap.add_argument(a, required=True)
    ap.add_argument('--ortho-max', type=int, required=True); ap.add_argument('--diag-max', type=int, required=True)
    ap.add_argument('--limit', type=float, required=True)
    x = ap.parse_args()
    bounds = [int(v) for v in x.bounds.split(',')]; steps = [int(v) for v in x.steps.split(',')]
    tier_diag = [1] * len(steps)
    for scene in ('bistro', 'minecraft'):
        oc = json.load(open(x.ortho_curve % scene, encoding='utf-8'))['curve']
        dc = json.load(open(x.diag_curve % scene, encoding='utf-8'))['curve']
        for b in oc:
            t = sum(int(b.split('-')[1]) > u for u in bounds)
            n = steps[t]
            osh = 0.0 if n >= x.ortho_max else oc[b]['share'][str(n)]
            rest = x.limit - osh
            ds = sorted((int(k), v) for k, v in dc[b]['share'].items())
            need = next((d for i, (d, _) in enumerate(ds) if all(v <= rest for _, v in ds[i:])), x.diag_max)
            if b != '179-255':
                tier_diag[t] = max(tier_diag[t], need)
            print(f'{scene:9} {b:8} tier {t} ortho N {n:2d} share {osh * 100:6.3f}%  left {rest * 100:6.3f}%  diag need {need}')
    print('diagonal tiers', tier_diag)


if __name__ == '__main__':
    main()
